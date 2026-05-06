#pragma once

#include "../../include/hala_container.h"
#include "../../include/hala_runtime.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define HALA_GRAPH_FREEZE_SCHEMA_VERSION 1u
#define HALA_GRAPH_FREEZE_ABI_VERSION 1u
#define HALA_GRAPH_TEXT_MAX 96
#define HALA_GRAPH_NAME_MAX 64
#define HALA_GRAPH_ID_MAX 64
#define HALA_GRAPH_TAG_MAX 32
#define HALA_GRAPH_TRACE_MAX 16
#define HALA_GRAPH_ENTRYPOINT_MAX 8
#define HALA_GRAPH_ACCEPTANCE_METRIC_MAX 8
#define HALA_GRAPH_LONG_TEXT_MAX 192
#define HALA_GRAPH_PATH_MAX 512

typedef enum {
    HALA_GRAPH_OBJECT_WAREHOUSE = 1,
    HALA_GRAPH_OBJECT_REPLAY_SET = 2,
    HALA_GRAPH_OBJECT_PATH_TASK = 3,
    HALA_GRAPH_OBJECT_COMMUNITY_REPORT = 4,
    HALA_GRAPH_OBJECT_FLOW_BENCHMARK = 5
} hala_graph_object_kind_t;

typedef enum {
    HALA_GRAPH_CONTRACT_INTERNAL_VALIDATION = 0,
    HALA_GRAPH_CONTRACT_FROZEN_SEMANTICS = 1,
    HALA_GRAPH_CONTRACT_MAINLINE_READY = 2
} hala_graph_contract_state_t;

typedef enum {
    HALA_GRAPH_FORMAT_NONE = 0,
    HALA_GRAPH_FORMAT_GRAPHML = 1,
    HALA_GRAPH_FORMAT_GEXF = 2,
    HALA_GRAPH_FORMAT_CSR_BINARY = 3,
    HALA_GRAPH_FORMAT_CSC_BINARY = 4,
    HALA_GRAPH_FORMAT_NODE_TABLE = 5,
    HALA_GRAPH_FORMAT_EDGE_TABLE = 6
} hala_graph_format_t;

typedef enum {
    HALA_GRAPH_ATTR_EMPTY = 0,
    HALA_GRAPH_ATTR_FLOAT64 = 1,
    HALA_GRAPH_ATTR_INT64 = 2,
    HALA_GRAPH_ATTR_TEXT_UTF8 = 3,
    HALA_GRAPH_ATTR_BOOL = 4
} hala_graph_attr_type_t;

typedef enum {
    HALA_GRAPH_EVENT_ADD_EDGE = 1,
    HALA_GRAPH_EVENT_REMOVE_EDGE = 2,
    HALA_GRAPH_EVENT_UPDATE_EDGE_WEIGHT = 3,
    HALA_GRAPH_EVENT_SET_NODE_ATTR = 4,
    HALA_GRAPH_EVENT_SET_EDGE_ATTR = 5
} hala_graph_event_kind_t;

typedef enum {
    HALA_GRAPH_PATH_BFS = 1,
    HALA_GRAPH_PATH_DIJKSTRA = 2,
    HALA_GRAPH_PATH_MULTI_SOURCE_DIJKSTRA = 3
} hala_graph_path_algorithm_t;

typedef enum {
    HALA_GRAPH_COMMUNITY_LABEL_PROPAGATION = 1,
    HALA_GRAPH_COMMUNITY_SCC = 2
} hala_graph_community_algorithm_t;

typedef enum {
    HALA_GRAPH_FLOW_EDMONDS_KARP = 1
} hala_graph_flow_algorithm_t;

typedef struct {
    uint32_t schema_version;
    uint32_t revision;
    uint32_t lineage_revision;
    hala_graph_object_kind_t object_kind;
    hala_graph_format_t source_format;
    int32_t directed;
    int32_t dynamic_graph;
    int32_t multi_attribute;
    char object_id[HALA_GRAPH_ID_MAX];
    char project_id[HALA_GRAPH_ID_MAX];
    char workspace_id[HALA_GRAPH_ID_MAX];
    char object_name[HALA_GRAPH_NAME_MAX];
    char stage[HALA_GRAPH_TAG_MAX];
    char scenario[HALA_GRAPH_NAME_MAX];
    char created_at[HALA_GRAPH_TAG_MAX];
    char updated_at[HALA_GRAPH_TAG_MAX];
    char producer[HALA_GRAPH_TAG_MAX];
} hala_graph_metadata_t;

typedef struct {
    uint32_t step_index;
    char stage[HALA_GRAPH_TAG_MAX];
    char input_object_id[HALA_GRAPH_ID_MAX];
    char output_object_id[HALA_GRAPH_ID_MAX];
    char note[HALA_GRAPH_TEXT_MAX];
} hala_graph_version_step_t;

typedef struct {
    int32_t step_count;
    hala_graph_version_step_t steps[HALA_GRAPH_TRACE_MAX];
} hala_graph_version_trace_t;

typedef struct {
    hala_status_t status;
    char phase[HALA_GRAPH_TAG_MAX];
    char tag[HALA_GRAPH_TAG_MAX];
    char message[HALA_GRAPH_TEXT_MAX];
    int64_t timestamp_us;
    int32_t node;
    int32_t edge;
} hala_graph_diagnostic_t;

typedef struct {
    char name[HALA_GRAPH_TAG_MAX];
    hala_graph_attr_type_t type;
    char unit[16];
    char encoding[16];
    char precision[16];
} hala_graph_attr_field_t;

typedef struct {
    hala_graph_attr_type_t type;
    union {
        double f64;
        int64_t i64;
        int32_t b32;
        char text[HALA_GRAPH_TEXT_MAX];
    } data;
} hala_graph_attr_value_t;

typedef struct {
    int32_t field_count;
    int64_t row_count;
    hala_graph_attr_field_t* fields;
    hala_graph_attr_value_t* values;
} hala_graph_attr_table_t;

typedef struct {
    int32_t node_id;
    int32_t active;
} hala_graph_node_record_t;

typedef struct {
    int32_t src;
    int32_t dst;
    double weight;
    int32_t active;
    int64_t time_begin;
    int64_t time_end;
} hala_graph_edge_record_t;

typedef struct {
    int32_t same_direction;
    int32_t same_node_count;
    int32_t same_edge_count;
    double weight_l1_delta;
    double compression_ratio_delta;
    char fingerprint_lhs[32];
    char fingerprint_rhs[32];
} hala_graph_compare_t;

typedef struct {
    char name[HALA_GRAPH_NAME_MAX];
    double value;
} hala_graph_acceptance_metric_t;

typedef struct {
    char workflow_id[HALA_GRAPH_ID_MAX];
    char status[HALA_GRAPH_TAG_MAX];
    int32_t entrypoint_count;
    char entrypoints[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_NAME_MAX];
} hala_graph_workflow_lane_t;

typedef struct {
    char key[HALA_GRAPH_NAME_MAX];
    char value[HALA_GRAPH_LONG_TEXT_MAX];
} hala_graph_text_entry_t;

typedef struct {
    char object_id[HALA_GRAPH_ID_MAX];
    char display_name[HALA_GRAPH_NAME_MAX];
    hala_graph_object_kind_t object_kind;
    char asset_path[HALA_GRAPH_LONG_TEXT_MAX];
    char scenario[HALA_GRAPH_NAME_MAX];
    int32_t workflow_count;
    char required_workflows[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_ID_MAX];
    int32_t integration_target_count;
    char integration_targets[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_NAME_MAX];
    int32_t public_asset;
} hala_graph_formal_object_t;

typedef struct {
    char case_id[HALA_GRAPH_ID_MAX];
    char stage[HALA_GRAPH_TAG_MAX];
    char scenario[HALA_GRAPH_NAME_MAX];
    int32_t required_object_count;
    char required_objects[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_ID_MAX];
    int32_t workflow_lane_count;
    char workflow_lanes[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_ID_MAX];
    int32_t threshold_count;
    hala_graph_acceptance_metric_t thresholds[HALA_GRAPH_ACCEPTANCE_METRIC_MAX];
    char asset_path[HALA_GRAPH_LONG_TEXT_MAX];
    int32_t public_asset;
} hala_graph_acceptance_case_t;

typedef struct {
    char bridge_id[HALA_GRAPH_ID_MAX];
    char scope[HALA_GRAPH_LONG_TEXT_MAX];
    char allowed_stage[HALA_GRAPH_TAG_MAX];
    char replacement_plan[HALA_GRAPH_LONG_TEXT_MAX];
    char exit_condition[HALA_GRAPH_LONG_TEXT_MAX];
    char validation_reference[HALA_GRAPH_ID_MAX];
} hala_graph_bridge_plan_t;

typedef struct {
    char template_id[HALA_GRAPH_ID_MAX];
    char display_name[HALA_GRAPH_NAME_MAX];
    char scenario[HALA_GRAPH_NAME_MAX];
    char workflow_lane[HALA_GRAPH_ID_MAX];
    char asset_path[HALA_GRAPH_LONG_TEXT_MAX];
    char primary_object_id[HALA_GRAPH_ID_MAX];
    int32_t required_object_count;
    char required_objects[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_ID_MAX];
    int32_t public_asset;
} hala_graph_template_asset_t;

typedef struct {
    char deliverable_id[HALA_GRAPH_ID_MAX];
    char category[HALA_GRAPH_TAG_MAX];
    char asset_path[HALA_GRAPH_LONG_TEXT_MAX];
    char stage[HALA_GRAPH_TAG_MAX];
    char summary[HALA_GRAPH_LONG_TEXT_MAX];
    int32_t public_asset;
} hala_graph_stage_deliverable_t;

typedef struct {
    char checklist_id[HALA_GRAPH_ID_MAX];
    char area[HALA_GRAPH_TAG_MAX];
    char objective[HALA_GRAPH_LONG_TEXT_MAX];
    int32_t deliverable_count;
    char deliverables[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_NAME_MAX];
    char completion_signal[HALA_GRAPH_LONG_TEXT_MAX];
    char status[HALA_GRAPH_TAG_MAX];
    int32_t owner_workflow_count;
    char owner_workflows[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_ID_MAX];
    int32_t evidence_asset_count;
    char evidence_assets[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_LONG_TEXT_MAX];
} hala_graph_stage_checklist_t;

typedef struct {
    char contract_id[HALA_GRAPH_ID_MAX];
    char display_name[HALA_GRAPH_NAME_MAX];
    char scenario[HALA_GRAPH_NAME_MAX];
    char table_role[HALA_GRAPH_TAG_MAX];
    char storage_format[HALA_GRAPH_TAG_MAX];
    uint32_t schema_version;
    uint32_t metadata_version;
    int32_t object_scope_count;
    char object_ids[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_ID_MAX];
    int32_t key_column_count;
    char key_columns[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_NAME_MAX];
    int32_t required_consumer_count;
    char required_consumers[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_NAME_MAX];
    int32_t field_count;
    hala_graph_attr_field_t fields[HALA_GRAPH_ENTRYPOINT_MAX];
} hala_graph_table_contract_t;

typedef struct {
    char lane_id[HALA_GRAPH_ID_MAX];
    char display_name[HALA_GRAPH_NAME_MAX];
    char target_capability[HALA_GRAPH_NAME_MAX];
    char target_stage[HALA_GRAPH_TAG_MAX];
    char scheduler_lane[HALA_GRAPH_ID_MAX];
    char acceleration_path[HALA_GRAPH_LONG_TEXT_MAX];
    char stable_fallback[HALA_GRAPH_LONG_TEXT_MAX];
    char promotion_gate[HALA_GRAPH_LONG_TEXT_MAX];
} hala_graph_hardware_plan_t;

typedef struct {
    char sample_id[HALA_GRAPH_ID_MAX];
    char display_name[HALA_GRAPH_NAME_MAX];
    char scenario[HALA_GRAPH_NAME_MAX];
    int32_t workflow_lane_count;
    char workflow_lanes[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_ID_MAX];
    char asset_path[HALA_GRAPH_LONG_TEXT_MAX];
    int32_t object_count;
    char object_ids[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_ID_MAX];
    int32_t package_kind_count;
    char package_kinds[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_NAME_MAX];
    int32_t integration_target_count;
    char integration_targets[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_NAME_MAX];
    int32_t public_asset;
} hala_graph_public_sample_t;

typedef struct {
    char capability_id[HALA_GRAPH_NAME_MAX];
    hala_graph_contract_state_t current_state;
    hala_graph_contract_state_t target_state;
    char target_stage[HALA_GRAPH_TAG_MAX];
    char condition[HALA_GRAPH_LONG_TEXT_MAX];
} hala_graph_promotion_rule_t;

typedef struct {
    char capability_id[HALA_GRAPH_ID_MAX];
    char display_name[HALA_GRAPH_NAME_MAX];
    int32_t covered_capability_count;
    char covered_capabilities[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_NAME_MAX];
    hala_graph_contract_state_t commitment_state;
    char current_stage[HALA_GRAPH_TAG_MAX];
    char mainline_decision_stage[HALA_GRAPH_TAG_MAX];
    char disposition[HALA_GRAPH_TAG_MAX];
    int32_t served_workflow_count;
    char served_workflows[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_ID_MAX];
    int32_t evidence_asset_count;
    char evidence_assets[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_LONG_TEXT_MAX];
    int32_t integration_target_count;
    char integration_targets[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_NAME_MAX];
    char summary[HALA_GRAPH_LONG_TEXT_MAX];
} hala_graph_capability_commitment_t;

typedef struct {
    char role_id[HALA_GRAPH_ID_MAX];
    char display_name[HALA_GRAPH_NAME_MAX];
    char working_mode[HALA_GRAPH_LONG_TEXT_MAX];
    int32_t served_workflow_count;
    char served_workflows[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_ID_MAX];
    int32_t required_capability_count;
    char required_capabilities[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_NAME_MAX];
    int32_t evidence_asset_count;
    char evidence_assets[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_LONG_TEXT_MAX];
    char summary[HALA_GRAPH_LONG_TEXT_MAX];
} hala_graph_user_role_profile_t;

typedef struct {
    char route_id[HALA_GRAPH_ID_MAX];
    char display_name[HALA_GRAPH_NAME_MAX];
    char target[HALA_GRAPH_NAME_MAX];
    int32_t package_kind_count;
    char package_kinds[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_NAME_MAX];
    int32_t required_object_count;
    char required_objects[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_ID_MAX];
    int32_t workflow_lane_count;
    char workflow_lanes[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_ID_MAX];
    char scheduler_lane[HALA_GRAPH_ID_MAX];
    char project_space_family[HALA_GRAPH_NAME_MAX];
    int32_t public_asset;
} hala_graph_workspace_route_t;

typedef struct {
    char return_id[HALA_GRAPH_ID_MAX];
    char source_object_id[HALA_GRAPH_ID_MAX];
    char target_object_id[HALA_GRAPH_ID_MAX];
    char target_asset_path[HALA_GRAPH_LONG_TEXT_MAX];
    char artifact_kind[HALA_GRAPH_NAME_MAX];
    char workflow_lane[HALA_GRAPH_ID_MAX];
    int32_t require_lineage;
    int32_t require_diagnostics;
    int32_t integration_target_count;
    char integration_targets[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_NAME_MAX];
    char summary[HALA_GRAPH_LONG_TEXT_MAX];
} hala_graph_formal_asset_return_path_t;

typedef struct {
    char relation_id[HALA_GRAPH_ID_MAX];
    char role[HALA_GRAPH_TAG_MAX];
    char contract[HALA_GRAPH_LONG_TEXT_MAX];
    char note[HALA_GRAPH_LONG_TEXT_MAX];
} hala_graph_module_relationship_t;

typedef struct {
    char object_id[HALA_GRAPH_ID_MAX];
    hala_graph_object_kind_t object_kind;
    char asset_path[HALA_GRAPH_LONG_TEXT_MAX];
    char scenario[HALA_GRAPH_NAME_MAX];
    int32_t public_asset;
} hala_graph_asset_entry_t;

typedef struct {
    char asset_path[HALA_GRAPH_LONG_TEXT_MAX];
    char archived_path[HALA_GRAPH_PATH_MAX];
} hala_graph_archived_asset_t;

typedef struct {
    char case_id[HALA_GRAPH_ID_MAX];
    int32_t passed;
    int32_t metric_count;
    hala_graph_acceptance_metric_t metrics[HALA_GRAPH_ACCEPTANCE_METRIC_MAX];
} hala_graph_acceptance_result_t;

typedef struct {
    char stage[HALA_GRAPH_TAG_MAX];
    char focus[HALA_GRAPH_LONG_TEXT_MAX];
} hala_graph_phase_progression_step_t;

typedef struct {
    char packet_id[HALA_GRAPH_ID_MAX];
    char stage_name[HALA_GRAPH_TAG_MAX];
    int32_t ready;
    int32_t acceptance_all_passed;
    int32_t workspace_ready;
    int32_t asset_inventory_ready;
    int32_t bundle_assets_ready;
    int32_t route_contract_ready;
    int32_t public_sample_ready;
    int32_t stage_checklist_ready;
    int32_t table_contract_coverage_ready;
    int32_t formal_asset_return_ready;
    int32_t hardware_plan_ready;
    int32_t missing_delivery_category_count;
    char missing_delivery_categories[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_NAME_MAX];
    int32_t pending_first_usable_promotion_count;
    char pending_first_usable_promotion_ids[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_NAME_MAX];
    int32_t public_capability_count;
    int32_t internal_validation_capability_count;
    int32_t formal_object_count;
    int32_t acceptance_case_count;
    int32_t bridge_plan_count;
    int32_t stage_deliverable_count;
    int32_t stage_checklist_count;
    int32_t template_asset_count;
    int32_t public_sample_count;
    int32_t route_contract_count;
    int32_t formal_asset_return_path_count;
    int32_t hardware_plan_count;
} hala_graph_freeze_readiness_report_t;

typedef struct {
    char packet_id[HALA_GRAPH_ID_MAX];
    char current_stage[HALA_GRAPH_TAG_MAX];
    char target_stage[HALA_GRAPH_TAG_MAX];
    char target_stage_focus[HALA_GRAPH_LONG_TEXT_MAX];
    char status[HALA_GRAPH_TAG_MAX];
    int32_t ready;
    int32_t foundation_ready;
    int32_t acceptance_all_passed;
    int32_t public_capability_count;
    int32_t internal_validation_capability_count;
    int32_t deliverable_count;
    int32_t integration_target_count;
    int32_t hardware_lane_count;
    int32_t pending_promotion_count;
    char pending_promotion_capability_ids[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_NAME_MAX];
    int32_t blocking_bridge_count;
    char blocking_bridge_ids[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_ID_MAX];
    int32_t missing_delivery_category_count;
    char missing_delivery_categories[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_NAME_MAX];
    int32_t blocking_reason_count;
    char blocking_reasons[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_LONG_TEXT_MAX];
} hala_graph_first_usable_readiness_report_t;

typedef struct {
    char capability_id[HALA_GRAPH_ID_MAX];
    hala_graph_contract_state_t current_state;
    hala_graph_contract_state_t target_state;
    char target_stage[HALA_GRAPH_TAG_MAX];
    char status[HALA_GRAPH_TAG_MAX];
    int32_t ready;
    int32_t metric_count;
    hala_graph_acceptance_metric_t metrics[HALA_GRAPH_ACCEPTANCE_METRIC_MAX];
    char condition[HALA_GRAPH_LONG_TEXT_MAX];
    char summary[HALA_GRAPH_LONG_TEXT_MAX];
} hala_graph_first_usable_promotion_gate_t;

typedef struct {
    uint32_t abi_version;
    char entry_id[HALA_GRAPH_ID_MAX];
    char packet_id[HALA_GRAPH_ID_MAX];
    char stage_name[HALA_GRAPH_TAG_MAX];
    char version_semantics[HALA_GRAPH_ID_MAX];
    char template_bundle_asset_path[HALA_GRAPH_PATH_MAX];
    char public_sample_bundle_asset_path[HALA_GRAPH_PATH_MAX];
    char acceptance_manifest_asset_path[HALA_GRAPH_PATH_MAX];
    char table_contract_asset_path[HALA_GRAPH_PATH_MAX];
    char hardware_plan_asset_path[HALA_GRAPH_PATH_MAX];
    const hala_graph_workspace_route_t* route_contracts;
    int32_t route_contract_count;
    const hala_graph_template_asset_t* template_assets;
    int32_t template_asset_count;
    const hala_graph_public_sample_t* public_samples;
    int32_t public_sample_count;
    const hala_graph_stage_checklist_t* stage_checklist;
    int32_t stage_checklist_count;
    const hala_graph_formal_asset_return_path_t* formal_asset_return_paths;
    int32_t formal_asset_return_path_count;
    const hala_graph_table_contract_t* table_contracts;
    int32_t table_contract_count;
    const hala_graph_hardware_plan_t* hardware_plans;
    int32_t hardware_plan_count;
    int32_t integration_target_count;
    const char* integration_targets[HALA_GRAPH_ENTRYPOINT_MAX];
    int32_t frozen_asset_count;
    int32_t present_asset_count;
    int32_t asset_inventory_ready;
    int32_t bundle_assets_ready;
    int32_t route_contract_ready;
    int32_t public_sample_ready;
    int32_t stage_checklist_ready;
    int32_t table_contract_coverage_ready;
    int32_t formal_asset_return_ready;
    int32_t hardware_plan_ready;
    int32_t acceptance_ready;
    int32_t workspace_ready;
    hala_graph_diagnostic_t* diagnostics;
    int32_t diagnostic_count;
    int32_t diagnostic_capacity;
} hala_graph_freeze_workspace_entry_t;

typedef struct {
    hala_graph_metadata_t meta;
    hala_graph_version_trace_t trace;
    hala_graph_diagnostic_t* diagnostics;
    int32_t diagnostic_count;
    int32_t diagnostic_capacity;
    int32_t node_count;
    int64_t edge_count;
    int64_t edge_capacity;
    int64_t active_edge_count;
    hala_graph_node_record_t* nodes;
    hala_graph_edge_record_t* edges;
    hala_graph_attr_table_t node_attrs;
    hala_graph_attr_table_t edge_attrs;
    hala_sparse_desc_t csr;
    hala_sparse_desc_t csc;
    int64_t* csr_indptr;
    int64_t* csr_indices;
    double* csr_weights;
    int64_t* csc_indptr;
    int64_t* csc_indices;
    double* csc_weights;
    double compression_ratio;
} hala_graph_store_t;

typedef struct {
    char object_id[HALA_GRAPH_ID_MAX];
    int32_t node_count;
    int64_t edge_count;
    int64_t active_edge_count;
    int64_t csr_slot_count;
    int64_t csc_slot_count;
    int64_t storage_bytes;
    int64_t dense_baseline_bytes;
    double compression_ratio;
    double bytes_per_active_edge;
    int32_t diagnostic_count;
    int32_t ready;
} hala_graph_storage_snapshot_t;

typedef struct {
    hala_graph_event_kind_t kind;
    int64_t timestamp_us;
    int32_t node;
    int32_t src;
    int32_t dst;
    double weight;
    int32_t field_index;
    hala_graph_attr_value_t value;
} hala_graph_replay_event_t;

typedef struct {
    hala_graph_metadata_t meta;
    hala_graph_metadata_t result_meta;
    hala_graph_version_trace_t trace;
    hala_graph_diagnostic_t* diagnostics;
    int32_t diagnostic_count;
    int32_t diagnostic_capacity;
    int64_t event_count;
    int64_t event_capacity;
    hala_graph_replay_event_t* events;
} hala_graph_replay_set_t;

typedef struct {
    hala_graph_metadata_t meta;
    hala_graph_version_trace_t trace;
    hala_graph_diagnostic_t* diagnostics;
    int32_t diagnostic_count;
    int32_t diagnostic_capacity;
    hala_graph_path_algorithm_t algorithm;
    hala_status_t status;
    int32_t source_count;
    int32_t target;
    int32_t* sources;
    double* distances;
    int32_t* parents;
    int64_t push_count;
    int64_t pop_count;
    int64_t relax_count;
    char benchmark_group[HALA_GRAPH_NAME_MAX];
    int32_t execution_chain_count;
    char execution_chain[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_ID_MAX];
} hala_graph_path_task_t;

typedef struct {
    hala_graph_metadata_t meta;
    hala_graph_version_trace_t trace;
    hala_graph_diagnostic_t* diagnostics;
    int32_t diagnostic_count;
    int32_t diagnostic_capacity;
    hala_graph_flow_algorithm_t algorithm;
    hala_status_t status;
    int32_t source;
    int32_t sink;
    double max_flow_value;
    double min_cut_value;
    int32_t source_partition_count;
    int32_t sink_partition_count;
    int32_t* source_partition_nodes;
    int32_t* sink_partition_nodes;
    int64_t push_count;
    int64_t pop_count;
    int64_t relax_count;
    int64_t augment_count;
    char benchmark_group[HALA_GRAPH_NAME_MAX];
    int32_t execution_chain_count;
    char execution_chain[HALA_GRAPH_ENTRYPOINT_MAX][HALA_GRAPH_ID_MAX];
} hala_graph_flow_benchmark_t;

typedef struct {
    hala_graph_metadata_t meta;
    hala_graph_version_trace_t trace;
    hala_graph_diagnostic_t* diagnostics;
    int32_t diagnostic_count;
    int32_t diagnostic_capacity;
    hala_graph_community_algorithm_t algorithm;
    hala_status_t status;
    int32_t node_count;
    int32_t community_count;
    int32_t scc_count;
    int32_t* membership;
    int32_t bridge_count;
    int32_t* bridge_src;
    int32_t* bridge_dst;
    double modularity;
    int64_t iteration_count;
} hala_graph_community_report_t;

typedef struct {
    const char* capability;
    hala_graph_contract_state_t state;
    const char* object_type;
    const char* dependency;
    const char* note;
} hala_graph_capability_contract_t;

typedef struct {
    double correctness_floor;
    int64_t min_nodes;
    int64_t min_edges;
    double min_compression_ratio;
    double max_bytes_per_edge;
} hala_graph_acceptance_threshold_t;

HALA_EXPORT void hala_graph_metadata_init(
    hala_graph_metadata_t* meta,
    hala_graph_object_kind_t object_kind);

HALA_EXPORT hala_status_t hala_graph_version_trace_append(
    hala_graph_version_trace_t* trace,
    const char* stage,
    const char* input_object_id,
    const char* output_object_id,
    const char* note);

HALA_EXPORT hala_status_t hala_graph_attr_table_init(
    hala_graph_attr_table_t* table,
    int64_t row_count,
    int32_t field_count);

HALA_EXPORT void hala_graph_attr_table_release(hala_graph_attr_table_t* table);

HALA_EXPORT hala_status_t hala_graph_attr_table_define_field(
    hala_graph_attr_table_t* table,
    int32_t field_index,
    const char* name,
    hala_graph_attr_type_t type,
    const char* unit,
    const char* encoding,
    const char* precision);

HALA_EXPORT hala_status_t hala_graph_attr_table_resize_rows(
    hala_graph_attr_table_t* table,
    int64_t row_count);

HALA_EXPORT hala_status_t hala_graph_attr_table_set_float(
    hala_graph_attr_table_t* table,
    int64_t row,
    int32_t field_index,
    double value);

HALA_EXPORT hala_status_t hala_graph_attr_table_set_int(
    hala_graph_attr_table_t* table,
    int64_t row,
    int32_t field_index,
    int64_t value);

HALA_EXPORT hala_status_t hala_graph_attr_table_set_bool(
    hala_graph_attr_table_t* table,
    int64_t row,
    int32_t field_index,
    int32_t value);

HALA_EXPORT hala_status_t hala_graph_attr_table_set_text(
    hala_graph_attr_table_t* table,
    int64_t row,
    int32_t field_index,
    const char* value);

HALA_EXPORT const hala_graph_attr_value_t* hala_graph_attr_table_get(
    const hala_graph_attr_table_t* table,
    int64_t row,
    int32_t field_index);

HALA_EXPORT hala_status_t hala_graph_store_init(
    hala_graph_store_t* store,
    const hala_graph_metadata_t* meta,
    int32_t node_count,
    int64_t edge_capacity,
    int32_t directed);

HALA_EXPORT void hala_graph_store_release(hala_graph_store_t* store);

HALA_EXPORT hala_status_t hala_graph_store_reserve_edges(
    hala_graph_store_t* store,
    int64_t edge_capacity);

HALA_EXPORT hala_status_t hala_graph_store_add_edge(
    hala_graph_store_t* store,
    int32_t src,
    int32_t dst,
    double weight,
    int64_t time_begin,
    int64_t time_end,
    int64_t* edge_index_out);

HALA_EXPORT hala_status_t hala_graph_store_finalize(hala_graph_store_t* store);

HALA_EXPORT hala_status_t hala_graph_store_storage_snapshot(
    const hala_graph_store_t* store,
    hala_graph_storage_snapshot_t* out);

HALA_EXPORT hala_status_t hala_graph_store_export_graphml(
    const hala_graph_store_t* store,
    const char* path);

HALA_EXPORT hala_status_t hala_graph_store_export_gexf(
    const hala_graph_store_t* store,
    const char* path);

HALA_EXPORT hala_status_t hala_graph_store_import_graphml(
    hala_graph_store_t* store,
    const char* path);

HALA_EXPORT hala_status_t hala_graph_store_import_gexf(
    hala_graph_store_t* store,
    const char* path);

HALA_EXPORT hala_status_t hala_graph_store_export_csr_binary(
    const hala_graph_store_t* store,
    const char* path);

HALA_EXPORT hala_status_t hala_graph_store_export_csc_binary(
    const hala_graph_store_t* store,
    const char* path);

HALA_EXPORT hala_status_t hala_graph_store_import_csr_binary(
    hala_graph_store_t* store,
    const char* path);

HALA_EXPORT hala_status_t hala_graph_store_import_csc_binary(
    hala_graph_store_t* store,
    const char* path);

HALA_EXPORT hala_status_t hala_graph_store_fingerprint(
    const hala_graph_store_t* store,
    char* buffer,
    size_t buffer_size);

HALA_EXPORT hala_status_t hala_graph_store_compare(
    const hala_graph_store_t* lhs,
    const hala_graph_store_t* rhs,
    hala_graph_compare_t* out);

HALA_EXPORT hala_status_t hala_graph_replay_init(
    hala_graph_replay_set_t* replay,
    const hala_graph_metadata_t* meta,
    int64_t event_capacity);

HALA_EXPORT void hala_graph_replay_release(hala_graph_replay_set_t* replay);

HALA_EXPORT hala_status_t hala_graph_replay_add_event(
    hala_graph_replay_set_t* replay,
    hala_graph_event_kind_t kind,
    int64_t timestamp_us,
    int32_t node,
    int32_t src,
    int32_t dst,
    double weight,
    int32_t field_index,
    const hala_graph_attr_value_t* value);

HALA_EXPORT hala_status_t hala_graph_replay_set_result_metadata(
    hala_graph_replay_set_t* replay,
    const hala_graph_metadata_t* meta);

HALA_EXPORT hala_status_t hala_graph_replay_apply(
    const hala_graph_replay_set_t* replay,
    hala_graph_store_t* store,
    int64_t upto_timestamp_us);

HALA_EXPORT hala_status_t hala_graph_path_task_init(
    hala_graph_path_task_t* task,
    const hala_graph_metadata_t* meta,
    hala_graph_path_algorithm_t algorithm);

HALA_EXPORT void hala_graph_path_task_release(hala_graph_path_task_t* task);

HALA_EXPORT hala_status_t hala_graph_path_task_run(
    hala_graph_path_task_t* task,
    const hala_graph_store_t* store,
    const int32_t* sources,
    int32_t source_count,
    int32_t target);

HALA_EXPORT hala_status_t hala_graph_flow_benchmark_init(
    hala_graph_flow_benchmark_t* benchmark,
    const hala_graph_metadata_t* meta,
    hala_graph_flow_algorithm_t algorithm);

HALA_EXPORT void hala_graph_flow_benchmark_release(
    hala_graph_flow_benchmark_t* benchmark);

HALA_EXPORT hala_status_t hala_graph_flow_benchmark_run(
    hala_graph_flow_benchmark_t* benchmark,
    const hala_graph_store_t* store,
    int32_t source,
    int32_t sink);

HALA_EXPORT hala_status_t hala_graph_community_report_init(
    hala_graph_community_report_t* report,
    const hala_graph_metadata_t* meta,
    hala_graph_community_algorithm_t algorithm);

HALA_EXPORT void hala_graph_community_report_release(
    hala_graph_community_report_t* report);

HALA_EXPORT hala_status_t hala_graph_community_report_run(
    hala_graph_community_report_t* report,
    const hala_graph_store_t* store);

HALA_EXPORT int32_t hala_graph_freeze_contract_count(void);

HALA_EXPORT const hala_graph_capability_contract_t* hala_graph_freeze_contract_at(
    int32_t index);

HALA_EXPORT const hala_graph_acceptance_threshold_t* hala_graph_freeze_thresholds(void);

HALA_EXPORT const char* hala_graph_freeze_packet_id(void);

HALA_EXPORT const char* hala_graph_freeze_stage_name(void);

HALA_EXPORT const char* hala_graph_freeze_version_semantics(void);

HALA_EXPORT int32_t hala_graph_freeze_public_capability_count(void);

HALA_EXPORT const char* hala_graph_freeze_public_capability_at(int32_t index);

HALA_EXPORT int32_t hala_graph_freeze_internal_capability_count(void);

HALA_EXPORT const char* hala_graph_freeze_internal_capability_at(int32_t index);

HALA_EXPORT int32_t hala_graph_freeze_workflow_count(void);

HALA_EXPORT const hala_graph_workflow_lane_t* hala_graph_freeze_workflow_at(
    int32_t index);

HALA_EXPORT int32_t hala_graph_freeze_alignment_count(void);

HALA_EXPORT const hala_graph_text_entry_t* hala_graph_freeze_alignment_at(
    int32_t index);

HALA_EXPORT int32_t hala_graph_freeze_formal_object_count(void);

HALA_EXPORT const hala_graph_formal_object_t* hala_graph_freeze_formal_object_at(
    int32_t index);

HALA_EXPORT const hala_graph_formal_object_t* hala_graph_freeze_formal_object_by_id(
    const char* object_id);

HALA_EXPORT int32_t hala_graph_freeze_formal_object_count_for_kind(
    hala_graph_object_kind_t object_kind);

HALA_EXPORT const hala_graph_formal_object_t* hala_graph_freeze_formal_object_for_kind_at(
    hala_graph_object_kind_t object_kind,
    int32_t index);

HALA_EXPORT int32_t hala_graph_freeze_acceptance_case_count(void);

HALA_EXPORT const hala_graph_acceptance_case_t* hala_graph_freeze_acceptance_case_at(
    int32_t index);

HALA_EXPORT hala_status_t hala_graph_freeze_acceptance_result_at(
    int32_t index,
    hala_graph_acceptance_result_t* out);

HALA_EXPORT hala_status_t hala_graph_freeze_acceptance_result_by_case(
    const char* case_id,
    hala_graph_acceptance_result_t* out);

HALA_EXPORT int32_t hala_graph_freeze_bridge_plan_count(void);

HALA_EXPORT const hala_graph_bridge_plan_t* hala_graph_freeze_bridge_plan_at(
    int32_t index);

HALA_EXPORT int32_t hala_graph_freeze_template_asset_count(void);

HALA_EXPORT const hala_graph_template_asset_t* hala_graph_freeze_template_asset_at(
    int32_t index);

HALA_EXPORT int32_t hala_graph_freeze_stage_deliverable_count(void);

HALA_EXPORT const hala_graph_stage_deliverable_t* hala_graph_freeze_stage_deliverable_at(
    int32_t index);

HALA_EXPORT int32_t hala_graph_freeze_stage_checklist_count(void);

HALA_EXPORT const hala_graph_stage_checklist_t* hala_graph_freeze_stage_checklist_at(
    int32_t index);

HALA_EXPORT int32_t hala_graph_freeze_table_contract_count(void);

HALA_EXPORT const hala_graph_table_contract_t* hala_graph_freeze_table_contract_at(
    int32_t index);

HALA_EXPORT const hala_graph_table_contract_t* hala_graph_freeze_table_contract_by_id(
    const char* contract_id);

HALA_EXPORT const hala_graph_table_contract_t* hala_graph_freeze_table_contract_for_warehouse(
    const char* object_id,
    const char* table_role);

HALA_EXPORT hala_status_t hala_graph_freeze_table_contracts_for_warehouse(
    const char* object_id,
    const hala_graph_table_contract_t** contracts,
    int32_t contract_capacity,
    int32_t* contract_count);

HALA_EXPORT int32_t hala_graph_freeze_table_contracts_ready_for_warehouse(
    const char* object_id);

HALA_EXPORT int32_t hala_graph_freeze_public_sample_count(void);

HALA_EXPORT const hala_graph_public_sample_t* hala_graph_freeze_public_sample_at(
    int32_t index);

HALA_EXPORT const hala_graph_public_sample_t* hala_graph_freeze_public_sample_by_id(
    const char* sample_id);

HALA_EXPORT const hala_graph_formal_object_t*
hala_graph_freeze_public_sample_formal_object_at(
    const char* sample_id,
    int32_t index);

HALA_EXPORT const hala_graph_asset_entry_t* hala_graph_freeze_public_sample_asset_entry_at(
    const char* sample_id,
    int32_t index);

HALA_EXPORT int32_t hala_graph_freeze_promotion_rule_count(void);

HALA_EXPORT const hala_graph_promotion_rule_t* hala_graph_freeze_promotion_rule_at(
    int32_t index);

HALA_EXPORT int32_t hala_graph_freeze_capability_commitment_count(void);

HALA_EXPORT const hala_graph_capability_commitment_t* hala_graph_freeze_capability_commitment_at(
    int32_t index);

HALA_EXPORT int32_t hala_graph_freeze_user_role_profile_count(void);

HALA_EXPORT const hala_graph_user_role_profile_t* hala_graph_freeze_user_role_profile_at(
    int32_t index);

HALA_EXPORT int32_t hala_graph_freeze_asset_index_count(void);

HALA_EXPORT const hala_graph_asset_entry_t* hala_graph_freeze_asset_index_at(
    int32_t index);

HALA_EXPORT int32_t hala_graph_freeze_frozen_asset_count(void);

HALA_EXPORT const char* hala_graph_freeze_frozen_asset_path_at(int32_t index);

HALA_EXPORT int32_t hala_graph_freeze_frozen_asset_name_count(void);

HALA_EXPORT const char* hala_graph_freeze_frozen_asset_name_at(int32_t index);

HALA_EXPORT const char* hala_graph_freeze_frozen_asset_path_by_name(
    const char* asset_name);

HALA_EXPORT hala_status_t hala_graph_freeze_load_frozen_asset_text(
    const char* asset_name,
    char* buffer,
    size_t buffer_size,
    size_t* out_text_size);

HALA_EXPORT hala_status_t hala_graph_freeze_archive_assets(
    const char* root_path,
    hala_graph_archived_asset_t* archived_assets,
    int32_t archived_capacity,
    int32_t* archived_count);

HALA_EXPORT int32_t hala_graph_freeze_integration_target_count(void);

HALA_EXPORT const char* hala_graph_freeze_integration_target_at(int32_t index);

HALA_EXPORT int32_t hala_graph_freeze_hardware_lane_count(void);

HALA_EXPORT const char* hala_graph_freeze_hardware_lane_at(int32_t index);

HALA_EXPORT int32_t hala_graph_freeze_hardware_plan_count(void);

HALA_EXPORT const hala_graph_hardware_plan_t* hala_graph_freeze_hardware_plan_at(
    int32_t index);

HALA_EXPORT int32_t hala_graph_freeze_external_policy_count(void);

HALA_EXPORT const hala_graph_text_entry_t* hala_graph_freeze_external_policy_at(
    int32_t index);

HALA_EXPORT int32_t hala_graph_freeze_phase_progression_count(void);

HALA_EXPORT const hala_graph_phase_progression_step_t* hala_graph_freeze_phase_progression_at(
    int32_t index);

HALA_EXPORT int32_t hala_graph_freeze_workspace_route_count(void);

HALA_EXPORT const hala_graph_workspace_route_t* hala_graph_freeze_workspace_route_at(
    int32_t index);

HALA_EXPORT const hala_graph_workspace_route_t* hala_graph_freeze_workspace_route_by_id(
    const char* route_id);

HALA_EXPORT hala_status_t hala_graph_freeze_workspace_routes_for_target(
    const char* target,
    const hala_graph_workspace_route_t** routes,
    int32_t route_capacity,
    int32_t* route_count);

HALA_EXPORT hala_status_t hala_graph_freeze_workspace_routes_for_object(
    const char* object_id,
    const hala_graph_workspace_route_t** routes,
    int32_t route_capacity,
    int32_t* route_count);

HALA_EXPORT hala_status_t hala_graph_freeze_workspace_routes_for_workflow(
    const char* workflow_lane,
    const hala_graph_workspace_route_t** routes,
    int32_t route_capacity,
    int32_t* route_count);

HALA_EXPORT int32_t hala_graph_freeze_formal_asset_return_path_count(void);

HALA_EXPORT const hala_graph_formal_asset_return_path_t*
hala_graph_freeze_formal_asset_return_path_at(int32_t index);

HALA_EXPORT const hala_graph_formal_asset_return_path_t*
hala_graph_freeze_formal_asset_return_path_by_id(const char* return_id);

HALA_EXPORT const hala_graph_formal_asset_return_path_t*
hala_graph_freeze_formal_asset_return_path_for_target_object(
    const char* target_object_id);

HALA_EXPORT hala_status_t hala_graph_freeze_formal_asset_return_paths_for_source_object(
    const char* source_object_id,
    const hala_graph_formal_asset_return_path_t** paths,
    int32_t path_capacity,
    int32_t* path_count);

HALA_EXPORT hala_status_t hala_graph_freeze_formal_asset_return_paths_for_workflow(
    const char* workflow_lane,
    const hala_graph_formal_asset_return_path_t** paths,
    int32_t path_capacity,
    int32_t* path_count);

HALA_EXPORT int32_t hala_graph_freeze_module_relationship_count(void);

HALA_EXPORT const hala_graph_module_relationship_t* hala_graph_freeze_module_relationship_at(
    int32_t index);

HALA_EXPORT int32_t hala_graph_freeze_packet_diagnostic_count(void);

HALA_EXPORT const hala_graph_diagnostic_t* hala_graph_freeze_packet_diagnostic_at(
    int32_t index);

HALA_EXPORT const char* hala_graph_freeze_workspace_entry_id(void);

HALA_EXPORT hala_status_t hala_graph_freeze_workspace_entry_build(
    hala_graph_freeze_workspace_entry_t* entry);

HALA_EXPORT hala_status_t hala_graph_freeze_workspace_entry_validate(
    const hala_graph_freeze_workspace_entry_t* entry);

HALA_EXPORT void hala_graph_freeze_workspace_entry_release(
    hala_graph_freeze_workspace_entry_t* entry);

HALA_EXPORT hala_status_t hala_graph_freeze_readiness_report_get(
    hala_graph_freeze_readiness_report_t* report);

HALA_EXPORT hala_status_t hala_graph_first_usable_readiness_report_get(
    hala_graph_first_usable_readiness_report_t* report);

HALA_EXPORT int32_t hala_graph_freeze_first_usable_promotion_gate_count(void);

HALA_EXPORT hala_status_t hala_graph_freeze_first_usable_promotion_gate_at(
    int32_t index,
    hala_graph_first_usable_promotion_gate_t* gate);

HALA_EXPORT hala_status_t hala_graph_freeze_first_usable_promotion_gate_by_capability(
    const char* capability_id,
    hala_graph_first_usable_promotion_gate_t* gate);

HALA_EXPORT hala_status_t hala_graph_freeze_load_builtin_warehouse(
    const char* object_id,
    hala_graph_store_t* store);

HALA_EXPORT hala_status_t hala_graph_freeze_load_builtin_replay_set(
    const char* object_id,
    hala_graph_replay_set_t* replay);

HALA_EXPORT hala_status_t hala_graph_freeze_load_builtin_path_task(
    const char* object_id,
    hala_graph_path_task_t* task);

HALA_EXPORT hala_status_t hala_graph_freeze_load_builtin_flow_benchmark(
    const char* object_id,
    hala_graph_flow_benchmark_t* benchmark);

HALA_EXPORT hala_status_t hala_graph_freeze_load_builtin_community_report(
    const char* object_id,
    hala_graph_community_report_t* report);

HALA_EXPORT hala_status_t hala_graph_freeze_build_knowledge_graph_sample(
    hala_graph_store_t* store);

HALA_EXPORT hala_status_t hala_graph_freeze_build_transport_replay_sample(
    hala_graph_store_t* store,
    hala_graph_replay_set_t* replay);

HALA_EXPORT hala_status_t hala_graph_freeze_build_transport_replayed_sample(
    hala_graph_store_t* store);

HALA_EXPORT hala_status_t hala_graph_freeze_build_path_task_sample(
    const hala_graph_store_t* store,
    hala_graph_path_task_t* task);

HALA_EXPORT hala_status_t hala_graph_freeze_build_max_flow_benchmark_sample(
    const hala_graph_store_t* store,
    hala_graph_flow_benchmark_t* benchmark);

HALA_EXPORT hala_status_t hala_graph_freeze_build_community_network_sample(
    hala_graph_store_t* store);

HALA_EXPORT hala_status_t hala_graph_freeze_build_community_report_sample(
    const hala_graph_store_t* store,
    hala_graph_community_report_t* report);

HALA_EXPORT int hala_graph_freeze_run_self_test(void);

#ifdef __cplusplus
}
#endif
