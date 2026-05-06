#pragma once

#include "hala_container.h"
#include "hala_mempool.h"
#include "hala_memory.h"
#include "hala_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HALA_ROBOTICS_KINEMATICS_ABI_VERSION 0x00010000u
#define HALA_ROBOTICS_KINEMATICS_OBJECT_VERSION 1u
#define HALA_ROBOTICS_KINEMATICS_VERSION_SEMANTICS "hala.robotics.kinematics.foundation.v1"
#define HALA_ROBOTICS_KINEMATICS_MAX_JOINTS 64
#define HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS 6
#define HALA_ROBOTICS_KINEMATICS_JOINT_NUMERIC_COLS 8
#define HALA_ROBOTICS_KINEMATICS_LABEL_CAP 48
#define HALA_ROBOTICS_KINEMATICS_SUMMARY_CAP 256
#define HALA_ROBOTICS_KINEMATICS_PACKET_ID "P1-ROBOTICS-KINEMATICS-020"
#define HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID "reciprocal_nonzero_jacobian_condition"
#define HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CONDITION_METRIC_ID "min_reciprocal_nonzero_jacobian_condition"
#define HALA_ROBOTICS_KINEMATICS_PACKAGE_ENTRY_MAX 6
#define HALA_ROBOTICS_KINEMATICS_REFERENCE_MAX 4
#define HALA_ROBOTICS_KINEMATICS_DIAGNOSTIC_TAG_MAX 12
#define HALA_ROBOTICS_KINEMATICS_ROUTE_PACKAGE_MAX 6
#define HALA_ROBOTICS_KINEMATICS_ROUTE_OBJECT_MAX 6
#define HALA_ROBOTICS_KINEMATICS_FOUNDATION_GATE_MAX 10
#define HALA_ROBOTICS_KINEMATICS_FOUNDATION_BLOCKING_ITEM_MAX HALA_ROBOTICS_KINEMATICS_FOUNDATION_GATE_MAX
#define HALA_ROBOTICS_KINEMATICS_FOUNDATION_PUBLIC_SAMPLE_MAX 8
#define HALA_ROBOTICS_KINEMATICS_FOUNDATION_TEMPLATE_ASSET_MAX 8
#define HALA_ROBOTICS_VERSION_PACK(major, minor, patch) \
    ((((uint32_t)(major) & 0xFFu) << 24) | (((uint32_t)(minor) & 0xFFu) << 16) | ((uint32_t)(patch) & 0xFFFFu))

typedef enum {
    HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE = 20,
    HALA_ROBOTICS_KINEMATICS_STAGE_FIRST_BATCH = 30,
    HALA_ROBOTICS_KINEMATICS_STAGE_CROSS_MODULE = 40,
    HALA_ROBOTICS_KINEMATICS_STAGE_PERFORMANCE = 50
} hala_robotics_kinematics_stage_t;

typedef enum {
    HALA_ROBOTICS_KINEMATICS_CAP_INTERNAL = 0,
    HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION = 1,
    HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC = 2
} hala_robotics_kinematics_capability_level_t;

typedef enum {
    HALA_ROBOTICS_KINEMATICS_JOINT_REVOLUTE = 0,
    HALA_ROBOTICS_KINEMATICS_JOINT_PRISMATIC = 1
} hala_robotics_kinematics_joint_type_t;

typedef enum {
    HALA_ROBOTICS_KINEMATICS_DH_STANDARD = 0,
    HALA_ROBOTICS_KINEMATICS_DH_MODIFIED = 1
} hala_robotics_kinematics_dh_convention_t;

typedef enum {
    HALA_ROBOTICS_KINEMATICS_SAMPLE_TEACHING = 0,
    HALA_ROBOTICS_KINEMATICS_SAMPLE_DYNAMICS_REPLAY = 1,
    HALA_ROBOTICS_KINEMATICS_SAMPLE_SENSOR_LOADING = 2
} hala_robotics_kinematics_sample_kind_t;

typedef enum {
    HALA_ROBOTICS_KINEMATICS_PACKAGE_RESULT_OBJECT = 0,
    HALA_ROBOTICS_KINEMATICS_PACKAGE_CACHE = 1,
    HALA_ROBOTICS_KINEMATICS_PACKAGE_SCENARIO = 2
} hala_robotics_kinematics_package_kind_t;

typedef enum {
    HALA_ROBOTICS_KINEMATICS_GATE_FUNCTIONALITY = 0,
    HALA_ROBOTICS_KINEMATICS_GATE_NUMERICAL_STABILITY = 1,
    HALA_ROBOTICS_KINEMATICS_GATE_PERFORMANCE = 2
} hala_robotics_kinematics_gate_dimension_t;

enum {
    HALA_ROBOTICS_KINEMATICS_FLOW_MODELING = 1u << 0,
    HALA_ROBOTICS_KINEMATICS_FLOW_SENSOR_LOADING = 1u << 1,
    HALA_ROBOTICS_KINEMATICS_FLOW_PLANNING_CONTROL = 1u << 2,
    HALA_ROBOTICS_KINEMATICS_FLOW_DESKTOP_SHELL = 1u << 3,
    HALA_ROBOTICS_KINEMATICS_FLOW_TASK_SCHEDULER = 1u << 4,
    HALA_ROBOTICS_KINEMATICS_FLOW_PROJECT_WORKSPACE = 1u << 5,
    HALA_ROBOTICS_KINEMATICS_FLOW_ROS2_REFERENCE = 1u << 6
};

enum {
    HALA_ROBOTICS_KINEMATICS_ASSET_RESULT_OBJECT_PACKAGE = 1u << 0,
    HALA_ROBOTICS_KINEMATICS_ASSET_CACHE_PACKAGE = 1u << 1,
    HALA_ROBOTICS_KINEMATICS_ASSET_SCENARIO_PACKAGE = 1u << 2
};

enum {
    HALA_ROBOTICS_KINEMATICS_INTEGRATION_DESKTOP = 1u << 0,
    HALA_ROBOTICS_KINEMATICS_INTEGRATION_SCHEDULER = 1u << 1,
    HALA_ROBOTICS_KINEMATICS_INTEGRATION_WORKSPACE = 1u << 2
};

enum {
    HALA_ROBOTICS_KINEMATICS_DIAG_FUNCTIONALITY_PASS = 1u << 0,
    HALA_ROBOTICS_KINEMATICS_DIAG_STABILITY_PASS = 1u << 1,
    HALA_ROBOTICS_KINEMATICS_DIAG_PERFORMANCE_PASS = 1u << 2,
    HALA_ROBOTICS_KINEMATICS_DIAG_LIMIT_MARGIN_LOW = 1u << 3,
    HALA_ROBOTICS_KINEMATICS_DIAG_ROTATION_DRIFT = 1u << 4,
    HALA_ROBOTICS_KINEMATICS_DIAG_WORKFLOW_MISSING = 1u << 5,
    HALA_ROBOTICS_KINEMATICS_DIAG_INTEGRATION_MISSING = 1u << 6,
    HALA_ROBOTICS_KINEMATICS_DIAG_ASSET_MISSING = 1u << 7,
    HALA_ROBOTICS_KINEMATICS_DIAG_CONDITION_LOW = 1u << 8,
    HALA_ROBOTICS_KINEMATICS_DIAG_RUNTIME_BUDGET_EXCEEDED = 1u << 9,
    HALA_ROBOTICS_KINEMATICS_DIAG_FUNCTIONALITY_REGRESSION = 1u << 10
};

typedef enum {
    HALA_ROBOTICS_KINEMATICS_JOINT_COL_A = 0,
    HALA_ROBOTICS_KINEMATICS_JOINT_COL_ALPHA = 1,
    HALA_ROBOTICS_KINEMATICS_JOINT_COL_D = 2,
    HALA_ROBOTICS_KINEMATICS_JOINT_COL_THETA_OFFSET = 3,
    HALA_ROBOTICS_KINEMATICS_JOINT_COL_LOWER_LIMIT = 4,
    HALA_ROBOTICS_KINEMATICS_JOINT_COL_UPPER_LIMIT = 5,
    HALA_ROBOTICS_KINEMATICS_JOINT_COL_NOMINAL_VELOCITY = 6,
    HALA_ROBOTICS_KINEMATICS_JOINT_COL_NOMINAL_ACCELERATION = 7
} hala_robotics_kinematics_joint_column_t;

typedef struct {
    hala_obj_pool_t* object_pool;
    hala_obj_pool_t* joint_table_pool;
    hala_page_pool_t* cache_page_pool;
} hala_robotics_kinematics_workspace_t;

typedef struct {
    uint32_t abi_version;
    uint32_t semantic_version;
    hala_robotics_kinematics_dh_convention_t convention;
    int32_t joint_count;
    uint32_t workflow_mask;
    hala_dense_desc_t numeric_desc;
    hala_dense_desc_t joint_type_desc;
    hala_dense_desc_t joint_name_desc;
    hala_dense_desc_t link_name_desc;
    double* numeric_data;
    int32_t* joint_type_data;
    uint8_t* joint_name_data;
    uint8_t* link_name_data;
    hala_obj_pool_t* owner_pool;
} hala_robotics_kinematics_joint_table_t;

typedef struct {
    uint32_t abi_version;
    uint32_t semantic_version;
    hala_robotics_kinematics_stage_t stage;
    uint32_t workflow_mask;
    uint32_t integration_mask;
    uint32_t asset_mask;
    char object_id[HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    char robot_name[HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    char base_frame[HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    char tool_frame[HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    hala_robotics_kinematics_joint_table_t* joint_table;
    hala_dense_desc_t home_desc;
    hala_dense_desc_t cache_desc;
    double* home_values;
    double* transform_cache;
    void* cache_page_base;
    hala_robotics_kinematics_workspace_t workspace;
} hala_robotics_kinematics_object_t;

typedef struct {
    uint32_t abi_version;
    uint64_t record_serial;
    char robot_name[HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    char frame_from[HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    char frame_to[HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    int32_t joint_count;
    uint32_t diagnostic_mask;
    double position_norm;
    double orientation_angle;
    double min_limit_margin;
    double condition_estimate;
    int64_t capture_time_us;
    hala_dense_desc_t joint_value_desc;
    hala_dense_desc_t transform_desc;
    hala_dense_desc_t position_desc;
    hala_dense_desc_t quaternion_desc;
    double* joint_values;
    double transform[16];
    double position[3];
    double quaternion[4];
} hala_robotics_kinematics_pose_record_t;

typedef struct {
    double min_functionality_ratio;
    double max_position_error;
    double max_orientation_error;
    double min_limit_margin;
    double min_condition_estimate;
    double max_runtime_us;
} hala_robotics_kinematics_acceptance_gate_t;

typedef struct {
    uint32_t abi_version;
    hala_robotics_kinematics_sample_kind_t sample_kind;
    uint32_t asset_mask;
    uint32_t workflow_mask;
    uint32_t integration_mask;
    char case_name[HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    char package_path[96];
    char explanation_template[HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    int32_t joint_count;
    double joint_values[HALA_ROBOTICS_KINEMATICS_MAX_JOINTS];
    double expected_position[3];
    double expected_quaternion[4];
    double position_tolerance;
    double orientation_tolerance;
    double min_condition_estimate;
    double runtime_budget_us;
} hala_robotics_kinematics_acceptance_case_t;

typedef struct {
    uint32_t abi_version;
    int32_t case_count;
    int32_t passed_case_count;
    double max_position_error;
    double max_orientation_error;
    double min_limit_margin;
    double min_condition_estimate;
    double max_runtime_us;
    uint32_t diagnostic_mask;
    bool passes_functionality;
    bool passes_numerical_stability;
    bool passes_performance;
} hala_robotics_kinematics_acceptance_summary_t;

typedef struct {
    uint32_t abi_version;
    int32_t max_iterations;
    double position_tolerance;
    double orientation_tolerance;
    double damping;
    double max_step_norm;
    bool clamp_to_limits;
} hala_robotics_kinematics_inverse_options_t;

typedef struct {
    uint32_t abi_version;
    bool converged;
    int32_t iteration_count;
    double residual_norm;
    double position_error;
    double orientation_error;
    double condition_estimate;
    double min_limit_margin;
} hala_robotics_kinematics_inverse_summary_t;

typedef struct {
    uint32_t abi_version;
    uint32_t semantic_version;
    hala_robotics_kinematics_stage_t stage;
    uint32_t direct_service_mask;
    uint32_t integration_mask;
    uint32_t asset_mask;
    hala_robotics_kinematics_capability_level_t object_level;
    hala_robotics_kinematics_capability_level_t joint_table_level;
    hala_robotics_kinematics_capability_level_t pose_record_level;
    hala_robotics_kinematics_capability_level_t explain_report_level;
    hala_robotics_kinematics_capability_level_t acceptance_level;
    hala_robotics_kinematics_capability_level_t inverse_kinematics_level;
    hala_robotics_kinematics_capability_level_t avx2_batch_level;
    hala_robotics_kinematics_capability_level_t avx512_collision_level;
    hala_robotics_kinematics_capability_level_t cuda_batch_level;
    bool external_bridge_required;
    char reference_workflow[HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    char bridge_scope[HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    char replacement_plan[96];
    char exit_condition[96];
} hala_robotics_kinematics_stage_manifest_t;

typedef struct {
    uint32_t abi_version;
    uint32_t semantic_version;
    hala_robotics_kinematics_stage_t stage;
    uint32_t diagnostic_mask;
    uint32_t workflow_mask;
    uint32_t integration_mask;
    uint32_t asset_mask;
    hala_robotics_kinematics_capability_level_t public_contract_level;
    double functionality_score;
    double functionality_threshold;
    double numerical_stability_score;
    double numerical_stability_threshold;
    double condition_score;
    double condition_threshold;
    double performance_score;
    double performance_threshold;
    bool passes_functionality;
    bool passes_numerical_stability;
    bool passes_performance;
    bool ready_for_freeze;
    char summary[HALA_ROBOTICS_KINEMATICS_SUMMARY_CAP];
    char bridge_scope[HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    char replacement_plan[96];
    char exit_condition[96];
    char public_template_name[HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    char diagnostic_tags[HALA_ROBOTICS_KINEMATICS_DIAGNOSTIC_TAG_MAX][HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    int32_t diagnostic_tag_count;
} hala_robotics_kinematics_explain_report_t;

typedef struct {
    const char* object_id;
    const char* display_name;
    const char* asset_path;
    hala_robotics_kinematics_capability_level_t commitment;
    const char* const* required_by_workflows;
    size_t required_by_workflow_count;
} hala_robotics_kinematics_formal_object_t;

typedef struct {
    const char* pack_id;
    const char* asset_path;
    const char* const* contained_assets;
    size_t contained_asset_count;
    const char* const* reuse_workflows;
    size_t reuse_workflow_count;
    hala_robotics_kinematics_capability_level_t commitment;
} hala_robotics_kinematics_formal_asset_pack_t;

typedef struct {
    const char* workflow_id;
    const char* display_name;
    const char* const* required_objects;
    size_t required_object_count;
    const char* const* outputs;
    size_t output_count;
    hala_robotics_kinematics_capability_level_t commitment;
} hala_robotics_kinematics_workflow_contract_t;

typedef struct {
    const char* gate_id;
    hala_robotics_kinematics_gate_dimension_t dimension;
    const char* metric_id;
    const char* comparator;
    double threshold;
    const char* unit;
    const char* const* evidence_assets;
    size_t evidence_asset_count;
} hala_robotics_kinematics_acceptance_contract_t;

typedef struct {
    const char* template_id;
    const char* scenario;
    const char* workflow_id;
    const char* asset_path;
    hala_robotics_kinematics_capability_level_t commitment;
    const char* reference_profile;
} hala_robotics_kinematics_template_asset_t;

typedef struct {
    const char* deliverable_id;
    const char* category;
    const char* asset_path;
    hala_robotics_kinematics_stage_t stage;
    hala_robotics_kinematics_capability_level_t commitment;
    const char* const* audience;
    size_t audience_count;
} hala_robotics_kinematics_stage_deliverable_t;

typedef struct {
    const char* bridge_id;
    const char* upstream;
    const char* scope;
    hala_robotics_kinematics_capability_level_t commitment;
    const char* replacement_plan;
    const char* exit_condition;
} hala_robotics_kinematics_external_bridge_t;

typedef struct {
    const char* capability_id;
    hala_robotics_kinematics_capability_level_t current_commitment;
    hala_robotics_kinematics_capability_level_t target_commitment;
    hala_robotics_kinematics_stage_t target_stage;
    const char* condition;
} hala_robotics_kinematics_promotion_rule_t;

typedef struct {
    const char* capability_id;
    hala_robotics_kinematics_capability_level_t commitment_level;
    bool public_contract;
    bool internal_only;
    bool validation_only;
    hala_robotics_kinematics_stage_t current_stage;
    bool has_promotion_target;
    hala_robotics_kinematics_stage_t promotion_target_stage;
    bool has_promotion_target_commitment;
    hala_robotics_kinematics_capability_level_t promotion_target_commitment;
    const char* promotion_condition;
} hala_robotics_kinematics_capability_contract_t;

typedef struct {
    const char* reuse_id;
    const char* foundation_owner;
    const char* foundation_asset;
    const char* reuse_kind;
    const char* purpose;
    const char* const* required_objects;
    size_t required_object_count;
    const char* const* workflow_lanes;
    size_t workflow_lane_count;
    const char* const* diagnostic_tags;
    size_t diagnostic_tag_count;
    const char* writeback_target;
    hala_robotics_kinematics_capability_level_t commitment;
} hala_robotics_kinematics_shared_foundation_reuse_point_t;

typedef struct {
    const char* route_id;
    const char* display_name;
    const char* target;
    const char* const* package_kinds;
    size_t package_kind_count;
    const char* const* required_objects;
    size_t required_object_count;
    hala_robotics_kinematics_capability_level_t commitment;
    const char* project_space_family;
    const char* scheduler_lane;
    bool public_route;
} hala_robotics_kinematics_workspace_entry_route_t;

typedef struct {
    const char* handoff_id;
    const char* entry_id;
    const char* route_id;
    const char* target;
    const char* project_space_family;
    const char* scheduler_lane;
    hala_robotics_kinematics_stage_t stage;
    hala_robotics_kinematics_capability_level_t commitment;
    const char* const* package_kinds;
    size_t package_kind_count;
    const char* const* required_objects;
    size_t required_object_count;
    const char* const* public_sample_ids;
    size_t public_sample_count;
    const char* const* diagnostic_tags;
    size_t diagnostic_tag_count;
    bool ready_for_freeze;
} hala_robotics_kinematics_workspace_handoff_t;

typedef struct {
    const char* sample_id;
    const char* sample_name;
    const char* title;
    hala_robotics_kinematics_sample_kind_t sample_kind;
    const char* workflow_role;
    const char* template_id;
    const char* reference_profile;
    const char* asset_path;
    const char* result_package_path;
    const char* cache_package_path;
    const char* scenario_package_path;
    const char* const* integration_targets;
    size_t integration_target_count;
    const char* const* required_objects;
    size_t required_object_count;
    hala_robotics_kinematics_capability_level_t commitment;
} hala_robotics_kinematics_public_sample_contract_t;

typedef struct {
    const char* sample_id;
    const char* sample_name;
    const char* template_id;
    const char* asset_path;
    bool ready_for_freeze;
    const char* bridge_scope;
    const char* const* entry_targets;
    size_t entry_target_count;
    const char* result_package_path;
    const char* cache_package_path;
    const char* scenario_package_path;
} hala_robotics_kinematics_public_sample_inventory_t;

typedef struct {
    const char* key;
    const char* value;
} hala_robotics_kinematics_alignment_entry_t;

typedef struct {
    const char* ros2_scope;
    const char* matlab_scope;
    const char* isaac_sim_scope;
    const char* replacement_plan;
    const char* exit_condition;
} hala_robotics_kinematics_external_bridge_policy_t;

typedef struct {
    const char* profile_id;
    hala_robotics_kinematics_stage_t stage;
    const char* hardware_lane;
    double per_case_runtime_us_budget;
    double single_pose_capture_target_us;
    size_t batch_forward_reference_size;
    const char* condition_metric_id;
    double rotation_drift_budget;
    const char* const* coverage;
    size_t coverage_count;
} hala_robotics_kinematics_performance_baseline_t;

typedef struct {
    const char* lane_id;
    hala_robotics_kinematics_capability_level_t status;
    const char* promotion_condition;
} hala_robotics_kinematics_hardware_promotion_lane_t;

typedef struct {
    const char* profile_id;
    hala_robotics_kinematics_stage_t stage;
    const hala_robotics_kinematics_hardware_promotion_lane_t* lanes;
    size_t lane_count;
    const char* reference_lane;
} hala_robotics_kinematics_hardware_promotion_profile_t;

typedef struct {
    const char* plan_id;
    const char* scope;
    const char* const* references;
    size_t reference_count;
    const char* replacement_plan;
    const char* exit_condition;
} hala_robotics_kinematics_bridge_exit_plan_t;

typedef struct {
    const char* condition_metric_id;
    const char* condition_estimate_formula;
    double condition_estimate_min;
    double condition_estimate_max;
    double condition_low_warning_threshold;
    const char* condition_estimate_note;
} hala_robotics_kinematics_result_interpretation_t;

typedef struct {
    const char* packet_id;
    const char* version_semantics;
    hala_robotics_kinematics_stage_t stage;
    hala_robotics_kinematics_stage_manifest_t stage_manifest;
    const char* const* frozen_objects;
    size_t frozen_object_count;
    const char* const* public_capabilities;
    size_t public_capability_count;
    const char* const* internal_validation_capabilities;
    size_t internal_validation_capability_count;
    const hala_robotics_kinematics_formal_object_t* formal_objects;
    size_t formal_object_count;
    const hala_robotics_kinematics_formal_asset_pack_t* formal_asset_packs;
    size_t formal_asset_pack_count;
    const hala_robotics_kinematics_workflow_contract_t* workflows;
    size_t workflow_count;
    const hala_robotics_kinematics_acceptance_contract_t* acceptance_gates;
    size_t acceptance_gate_count;
    const hala_robotics_kinematics_acceptance_case_t* acceptance_cases;
    size_t acceptance_case_count;
    const hala_robotics_kinematics_template_asset_t* template_assets;
    size_t template_asset_count;
    const hala_robotics_kinematics_stage_deliverable_t* stage_deliverables;
    size_t stage_deliverable_count;
    const hala_robotics_kinematics_external_bridge_t* external_bridges;
    size_t external_bridge_count;
    const hala_robotics_kinematics_promotion_rule_t* promotion_rules;
    size_t promotion_rule_count;
    const hala_robotics_kinematics_capability_contract_t* capability_contracts;
    size_t capability_contract_count;
    const hala_robotics_kinematics_shared_foundation_reuse_point_t* shared_foundation_reuse_points;
    size_t shared_foundation_reuse_point_count;
    const hala_robotics_kinematics_public_sample_contract_t* public_sample_contracts;
    size_t public_sample_contract_count;
    const hala_robotics_kinematics_public_sample_inventory_t* public_sample_inventory;
    size_t public_sample_inventory_count;
    const char* workspace_entry_id;
    const hala_robotics_kinematics_workspace_entry_route_t* workspace_entry_routes;
    size_t workspace_entry_route_count;
    const char* const* runtime_alignment;
    size_t runtime_alignment_count;
    const char* const* integration_targets;
    size_t integration_target_count;
    const char* const* reference_profiles;
    size_t reference_profile_count;
    const char* const* foundation_backflow_targets;
    size_t foundation_backflow_target_count;
    const hala_robotics_kinematics_alignment_entry_t* shared_foundation_alignment;
    size_t shared_foundation_alignment_count;
    const hala_robotics_kinematics_alignment_entry_t* reference_alignment;
    size_t reference_alignment_count;
    hala_robotics_kinematics_external_bridge_policy_t external_bridge_policy;
    hala_robotics_kinematics_result_interpretation_t result_interpretation;
    const char* const* asset_paths;
    size_t asset_path_count;
    const char* const* hardware_evaluation_lanes;
    size_t hardware_evaluation_lane_count;
} hala_robotics_kinematics_foundation_packet_t;

typedef struct {
    uint32_t abi_version;
    hala_robotics_kinematics_stage_t current_stage;
    hala_robotics_kinematics_stage_t promotion_target;
    double frozen_object_coverage_ratio;
    double workflow_coverage_ratio;
    double public_sample_contract_coverage_ratio;
    double public_sample_acceptance_pass_ratio;
    double workspace_route_coverage_ratio;
    double shared_reuse_coverage_ratio;
    double bridge_exit_coverage_ratio;
    double hardware_lane_coverage_ratio;
    double promotion_rule_coverage_ratio;
    double min_condition_estimate;
    double min_performance_score;
    const char* gate_ids[HALA_ROBOTICS_KINEMATICS_FOUNDATION_GATE_MAX];
    bool gate_statuses[HALA_ROBOTICS_KINEMATICS_FOUNDATION_GATE_MAX];
    int32_t gate_count;
    const char* blocking_items[HALA_ROBOTICS_KINEMATICS_FOUNDATION_BLOCKING_ITEM_MAX];
    int32_t blocking_item_count;
    bool promotion_ready;
    char summary[HALA_ROBOTICS_KINEMATICS_SUMMARY_CAP];
} hala_robotics_kinematics_foundation_readiness_t;

typedef struct {
    char package_name[HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    hala_robotics_kinematics_package_kind_t package_kind;
    char package_path[96];
    uint32_t workflow_mask;
    uint32_t integration_mask;
    uint32_t asset_mask;
    const hala_robotics_kinematics_object_t* object_handle;
    const hala_robotics_kinematics_acceptance_case_t* acceptance_case;
    const hala_robotics_kinematics_explain_report_t* report;
    hala_robotics_kinematics_acceptance_gate_t acceptance_gate;
    char entry_targets[HALA_ROBOTICS_KINEMATICS_PACKAGE_ENTRY_MAX][HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    int32_t entry_target_count;
    char reference_alignment[HALA_ROBOTICS_KINEMATICS_REFERENCE_MAX][HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    int32_t reference_alignment_count;
    char diagnostic_tags[HALA_ROBOTICS_KINEMATICS_DIAGNOSTIC_TAG_MAX][HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    int32_t diagnostic_tag_count;
    char bridge_scope[HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    char replacement_plan[96];
    char exit_condition[96];
} hala_robotics_kinematics_package_t;

typedef struct {
    uint32_t abi_version;
    const hala_robotics_kinematics_public_sample_contract_t* contract;
    const hala_robotics_kinematics_acceptance_case_t* acceptance_case;
    hala_robotics_kinematics_pose_record_t pose_record;
    hala_robotics_kinematics_acceptance_summary_t acceptance_summary;
    hala_robotics_kinematics_explain_report_t explain_report;
    hala_robotics_kinematics_package_t result_package;
    hala_robotics_kinematics_package_t cache_package;
    hala_robotics_kinematics_package_t scenario_package;
    bool ready_for_freeze;
} hala_robotics_kinematics_public_sample_package_t;

typedef struct {
    uint32_t abi_version;
    const char* entry_id;
    const hala_robotics_kinematics_foundation_packet_t* foundation_packet;
    hala_robotics_kinematics_stage_manifest_t stage_manifest;
    const hala_robotics_kinematics_workspace_entry_route_t* route_contracts;
    size_t route_contract_count;
    const hala_robotics_kinematics_public_sample_contract_t* public_sample_contracts;
    size_t public_sample_contract_count;
    const hala_robotics_kinematics_public_sample_inventory_t* public_sample_inventory;
    size_t public_sample_inventory_count;
    const char* public_sample_assets[HALA_ROBOTICS_KINEMATICS_FOUNDATION_PUBLIC_SAMPLE_MAX];
    size_t public_sample_asset_count;
    hala_robotics_kinematics_public_sample_package_t
        public_sample_packages[HALA_ROBOTICS_KINEMATICS_FOUNDATION_PUBLIC_SAMPLE_MAX];
    size_t public_sample_package_count;
    const char* template_assets[HALA_ROBOTICS_KINEMATICS_FOUNDATION_TEMPLATE_ASSET_MAX];
    size_t template_asset_count;
    const char* const* integration_targets;
    size_t integration_target_count;
    const char* asset_path;
    hala_robotics_kinematics_foundation_readiness_t readiness;
    hala_robotics_kinematics_result_interpretation_t result_interpretation;
} hala_robotics_kinematics_foundation_workspace_entry_t;

typedef struct {
    uint32_t abi_version;
    bool foundation_ready;
    const char* foundation_asset_path;
    const hala_robotics_kinematics_foundation_packet_t* foundation_packet;
    hala_robotics_kinematics_stage_manifest_t stage_manifest;
    hala_robotics_kinematics_foundation_readiness_t foundation_readiness;
    hala_robotics_kinematics_foundation_workspace_entry_t workspace_entry;
    const hala_robotics_kinematics_public_sample_contract_t* public_sample_contracts;
    size_t public_sample_contract_count;
    const hala_robotics_kinematics_public_sample_package_t* public_sample_packages;
    size_t public_sample_package_count;
    const hala_robotics_kinematics_workspace_entry_route_t* route_contracts;
    size_t route_contract_count;
    const hala_robotics_kinematics_shared_foundation_reuse_point_t* shared_foundation_reuse_points;
    size_t shared_foundation_reuse_point_count;
    const char* const* foundation_backflow_targets;
    size_t foundation_backflow_target_count;
    const hala_robotics_kinematics_alignment_entry_t* shared_foundation_alignment;
    size_t shared_foundation_alignment_count;
    const hala_robotics_kinematics_alignment_entry_t* reference_alignment;
    size_t reference_alignment_count;
    hala_robotics_kinematics_external_bridge_policy_t external_bridge_policy;
    hala_robotics_kinematics_result_interpretation_t result_interpretation;
    const char* const* hardware_evaluation_lanes;
    size_t hardware_evaluation_lane_count;
} hala_robotics_kinematics_foundation_manifest_t;

typedef struct {
    const char* asset_id;
    const char* asset_path;
} hala_robotics_kinematics_asset_document_t;

HALA_EXPORT void hala_robotics_kinematics_workspace_default(
    hala_robotics_kinematics_workspace_t* workspace);

HALA_EXPORT hala_obj_pool_config_t hala_robotics_kinematics_object_pool_config(void);
HALA_EXPORT hala_obj_pool_config_t hala_robotics_kinematics_joint_table_pool_config(void);
HALA_EXPORT hala_page_pool_config_t hala_robotics_kinematics_cache_page_pool_config(void);
HALA_EXPORT hala_status_t hala_robotics_kinematics_workspace_capture_memory_stats(
    const hala_robotics_kinematics_workspace_t* workspace,
    hala_frag_stats_t* out_stats);
HALA_EXPORT hala_status_t hala_robotics_kinematics_object_capture_memory_stats(
    const hala_robotics_kinematics_object_t* object_handle,
    hala_frag_stats_t* out_stats);

HALA_EXPORT const char* hala_robotics_kinematics_stage_name(
    hala_robotics_kinematics_stage_t stage);
HALA_EXPORT const char* hala_robotics_kinematics_sample_kind_name(
    hala_robotics_kinematics_sample_kind_t sample_kind);
HALA_EXPORT const char* hala_robotics_kinematics_package_kind_name(
    hala_robotics_kinematics_package_kind_t package_kind);
HALA_EXPORT const char* hala_robotics_kinematics_joint_column_name(
    hala_robotics_kinematics_joint_column_t column);
HALA_EXPORT const char* hala_robotics_kinematics_joint_column_unit(
    hala_robotics_kinematics_joint_column_t column,
    hala_robotics_kinematics_joint_type_t joint_type);
HALA_EXPORT const char* hala_robotics_kinematics_diagnostic_tag(
    uint32_t diagnostic_bit);
HALA_EXPORT const hala_robotics_kinematics_foundation_packet_t* hala_robotics_kinematics_foundation_packet(void);
HALA_EXPORT size_t hala_robotics_kinematics_frozen_object_count(void);
HALA_EXPORT const char* hala_robotics_kinematics_frozen_object_at(size_t index);
HALA_EXPORT size_t hala_robotics_kinematics_public_capability_count(void);
HALA_EXPORT const char* hala_robotics_kinematics_public_capability_at(size_t index);
HALA_EXPORT size_t hala_robotics_kinematics_internal_validation_capability_count(void);
HALA_EXPORT const char* hala_robotics_kinematics_internal_validation_capability_at(size_t index);
HALA_EXPORT size_t hala_robotics_kinematics_formal_object_count(void);
HALA_EXPORT const hala_robotics_kinematics_formal_object_t* hala_robotics_kinematics_formal_object_at(
    size_t index);
HALA_EXPORT const hala_robotics_kinematics_formal_object_t* hala_robotics_kinematics_formal_object_find(
    const char* object_id);
HALA_EXPORT size_t hala_robotics_kinematics_formal_asset_pack_count(void);
HALA_EXPORT const hala_robotics_kinematics_formal_asset_pack_t* hala_robotics_kinematics_formal_asset_pack_at(
    size_t index);
HALA_EXPORT const hala_robotics_kinematics_formal_asset_pack_t* hala_robotics_kinematics_formal_asset_pack_find(
    const char* pack_id);
HALA_EXPORT size_t hala_robotics_kinematics_workflow_count(void);
HALA_EXPORT const hala_robotics_kinematics_workflow_contract_t* hala_robotics_kinematics_workflow_at(
    size_t index);
HALA_EXPORT const hala_robotics_kinematics_workflow_contract_t* hala_robotics_kinematics_workflow_contract_find(
    const char* workflow_id);
HALA_EXPORT size_t hala_robotics_kinematics_acceptance_gate_count(void);
HALA_EXPORT const hala_robotics_kinematics_acceptance_contract_t* hala_robotics_kinematics_acceptance_gate_at(
    size_t index);
HALA_EXPORT const hala_robotics_kinematics_acceptance_contract_t* hala_robotics_kinematics_acceptance_gate_find(
    const char* gate_id);
HALA_EXPORT size_t hala_robotics_kinematics_acceptance_case_count(void);
HALA_EXPORT const hala_robotics_kinematics_acceptance_case_t* hala_robotics_kinematics_acceptance_case_at(
    size_t index);
HALA_EXPORT const hala_robotics_kinematics_acceptance_case_t* hala_robotics_kinematics_acceptance_case_find(
    const char* case_name);
HALA_EXPORT size_t hala_robotics_kinematics_template_asset_count(void);
HALA_EXPORT const hala_robotics_kinematics_template_asset_t* hala_robotics_kinematics_template_asset_at(
    size_t index);
HALA_EXPORT const hala_robotics_kinematics_template_asset_t* hala_robotics_kinematics_template_asset_find(
    const char* template_id);
HALA_EXPORT size_t hala_robotics_kinematics_stage_deliverable_count(void);
HALA_EXPORT const hala_robotics_kinematics_stage_deliverable_t* hala_robotics_kinematics_stage_deliverable_at(
    size_t index);
HALA_EXPORT const hala_robotics_kinematics_stage_deliverable_t* hala_robotics_kinematics_stage_deliverable_find(
    const char* deliverable_id);
HALA_EXPORT size_t hala_robotics_kinematics_external_bridge_count(void);
HALA_EXPORT const hala_robotics_kinematics_external_bridge_t* hala_robotics_kinematics_external_bridge_at(
    size_t index);
HALA_EXPORT const hala_robotics_kinematics_external_bridge_t* hala_robotics_kinematics_external_bridge_find(
    const char* bridge_id);
HALA_EXPORT size_t hala_robotics_kinematics_promotion_rule_count(void);
HALA_EXPORT const hala_robotics_kinematics_promotion_rule_t* hala_robotics_kinematics_promotion_rule_at(
    size_t index);
HALA_EXPORT const hala_robotics_kinematics_promotion_rule_t* hala_robotics_kinematics_promotion_rule_find(
    const char* capability_id);
HALA_EXPORT size_t hala_robotics_kinematics_capability_contract_count(void);
HALA_EXPORT const hala_robotics_kinematics_capability_contract_t* hala_robotics_kinematics_capability_contract_at(
    size_t index);
HALA_EXPORT const hala_robotics_kinematics_capability_contract_t* hala_robotics_kinematics_capability_contract_find(
    const char* capability_id);
HALA_EXPORT size_t hala_robotics_kinematics_shared_foundation_reuse_point_count(void);
HALA_EXPORT const hala_robotics_kinematics_shared_foundation_reuse_point_t* hala_robotics_kinematics_shared_foundation_reuse_point_at(
    size_t index);
HALA_EXPORT const hala_robotics_kinematics_shared_foundation_reuse_point_t* hala_robotics_kinematics_shared_foundation_reuse_point_find(
    const char* reuse_id);
HALA_EXPORT const char* hala_robotics_kinematics_workspace_entry_id(void);
HALA_EXPORT size_t hala_robotics_kinematics_workspace_entry_route_count(void);
HALA_EXPORT const hala_robotics_kinematics_workspace_entry_route_t* hala_robotics_kinematics_workspace_entry_route_at(
    size_t index);
HALA_EXPORT const hala_robotics_kinematics_workspace_entry_route_t* hala_robotics_kinematics_workspace_entry_route_find(
    const char* route_id);
HALA_EXPORT size_t hala_robotics_kinematics_workspace_handoff_count(void);
HALA_EXPORT const hala_robotics_kinematics_workspace_handoff_t* hala_robotics_kinematics_workspace_handoff_at(
    size_t index);
HALA_EXPORT const hala_robotics_kinematics_workspace_handoff_t* hala_robotics_kinematics_workspace_handoff_find(
    const char* handoff_id);
HALA_EXPORT const hala_robotics_kinematics_workspace_handoff_t* hala_robotics_kinematics_workspace_handoff_for_target(
    const char* target);
HALA_EXPORT bool hala_robotics_kinematics_workspace_handoff_ready(
    const hala_robotics_kinematics_workspace_handoff_t* handoff);
HALA_EXPORT size_t hala_robotics_kinematics_public_sample_contract_count(void);
HALA_EXPORT const hala_robotics_kinematics_public_sample_contract_t* hala_robotics_kinematics_public_sample_contract_at(
    size_t index);
HALA_EXPORT const hala_robotics_kinematics_public_sample_contract_t* hala_robotics_kinematics_public_sample_contract_find(
    const char* sample_id);
HALA_EXPORT size_t hala_robotics_kinematics_public_sample_inventory_count(void);
HALA_EXPORT const hala_robotics_kinematics_public_sample_inventory_t* hala_robotics_kinematics_public_sample_inventory_at(
    size_t index);
HALA_EXPORT const hala_robotics_kinematics_public_sample_inventory_t* hala_robotics_kinematics_public_sample_inventory_find(
    const char* sample_id);
HALA_EXPORT size_t hala_robotics_kinematics_public_sample_package_count(void);
HALA_EXPORT const hala_robotics_kinematics_public_sample_package_t* hala_robotics_kinematics_public_sample_package_at(
    size_t index);
HALA_EXPORT const hala_robotics_kinematics_public_sample_package_t* hala_robotics_kinematics_public_sample_package_find(
    const char* sample_id);
HALA_EXPORT size_t hala_robotics_kinematics_shared_foundation_alignment_count(void);
HALA_EXPORT const hala_robotics_kinematics_alignment_entry_t* hala_robotics_kinematics_shared_foundation_alignment_at(
    size_t index);
HALA_EXPORT size_t hala_robotics_kinematics_reference_alignment_count(void);
HALA_EXPORT const hala_robotics_kinematics_alignment_entry_t* hala_robotics_kinematics_reference_alignment_at(
    size_t index);
HALA_EXPORT const hala_robotics_kinematics_external_bridge_policy_t* hala_robotics_kinematics_external_bridge_policy(void);
HALA_EXPORT size_t hala_robotics_kinematics_runtime_alignment_count(void);
HALA_EXPORT const char* hala_robotics_kinematics_runtime_alignment_at(size_t index);
HALA_EXPORT size_t hala_robotics_kinematics_integration_target_count(void);
HALA_EXPORT const char* hala_robotics_kinematics_integration_target_at(size_t index);
HALA_EXPORT size_t hala_robotics_kinematics_reference_profile_count(void);
HALA_EXPORT const char* hala_robotics_kinematics_reference_profile_at(size_t index);
HALA_EXPORT size_t hala_robotics_kinematics_foundation_backflow_target_count(void);
HALA_EXPORT const char* hala_robotics_kinematics_foundation_backflow_target_at(size_t index);
HALA_EXPORT size_t hala_robotics_kinematics_asset_path_count(void);
HALA_EXPORT const char* hala_robotics_kinematics_asset_path_at(size_t index);
HALA_EXPORT size_t hala_robotics_kinematics_asset_document_count(void);
HALA_EXPORT const hala_robotics_kinematics_asset_document_t* hala_robotics_kinematics_asset_document_at(
    size_t index);
HALA_EXPORT const hala_robotics_kinematics_asset_document_t* hala_robotics_kinematics_asset_document_find(
    const char* asset_id);
HALA_EXPORT int hala_robotics_kinematics_asset_document_read(
    const char* asset_id,
    char* buffer,
    size_t buffer_size);
HALA_EXPORT int hala_robotics_kinematics_foundation_json_read(
    char* buffer,
    size_t buffer_size);
HALA_EXPORT int hala_robotics_kinematics_workspace_entry_json_read(
    char* buffer,
    size_t buffer_size);
HALA_EXPORT size_t hala_robotics_kinematics_hardware_evaluation_lane_count(void);
HALA_EXPORT const char* hala_robotics_kinematics_hardware_evaluation_lane_at(size_t index);
HALA_EXPORT const hala_robotics_kinematics_performance_baseline_t* hala_robotics_kinematics_performance_baseline(
    void);
HALA_EXPORT size_t hala_robotics_kinematics_performance_baseline_coverage_count(void);
HALA_EXPORT const char* hala_robotics_kinematics_performance_baseline_coverage_at(size_t index);
HALA_EXPORT const hala_robotics_kinematics_hardware_promotion_profile_t* hala_robotics_kinematics_hardware_promotion_profile(
    void);
HALA_EXPORT size_t hala_robotics_kinematics_hardware_promotion_lane_count(void);
HALA_EXPORT const hala_robotics_kinematics_hardware_promotion_lane_t* hala_robotics_kinematics_hardware_promotion_lane_at(
    size_t index);
HALA_EXPORT const hala_robotics_kinematics_hardware_promotion_lane_t* hala_robotics_kinematics_hardware_promotion_lane_find(
    const char* lane_id);
HALA_EXPORT const hala_robotics_kinematics_bridge_exit_plan_t* hala_robotics_kinematics_bridge_exit_plan(
    void);
HALA_EXPORT size_t hala_robotics_kinematics_bridge_exit_reference_count(void);
HALA_EXPORT const char* hala_robotics_kinematics_bridge_exit_reference_at(size_t index);
HALA_EXPORT const hala_robotics_kinematics_result_interpretation_t* hala_robotics_kinematics_result_interpretation(
    void);
HALA_EXPORT hala_status_t hala_robotics_kinematics_foundation_readiness_build(
    hala_robotics_kinematics_foundation_readiness_t* out_readiness);
HALA_EXPORT int hala_robotics_kinematics_foundation_readiness_format(
    const hala_robotics_kinematics_foundation_readiness_t* readiness,
    char* buffer,
    size_t buffer_size);
HALA_EXPORT hala_status_t hala_robotics_kinematics_foundation_workspace_entry_build(
    hala_robotics_kinematics_foundation_workspace_entry_t* out_entry);
HALA_EXPORT void hala_robotics_kinematics_foundation_workspace_entry_release(
    hala_robotics_kinematics_foundation_workspace_entry_t* entry);
HALA_EXPORT hala_status_t hala_robotics_kinematics_foundation_workspace_entry_validate(
    const hala_robotics_kinematics_foundation_workspace_entry_t* entry);
HALA_EXPORT hala_status_t hala_robotics_kinematics_foundation_manifest_build(
    hala_robotics_kinematics_foundation_manifest_t* out_manifest);
HALA_EXPORT void hala_robotics_kinematics_foundation_manifest_release(
    hala_robotics_kinematics_foundation_manifest_t* manifest);
HALA_EXPORT hala_status_t hala_robotics_kinematics_foundation_manifest_validate(
    const hala_robotics_kinematics_foundation_manifest_t* manifest);
HALA_EXPORT int hala_robotics_kinematics_foundation_manifest_format(
    const hala_robotics_kinematics_foundation_manifest_t* manifest,
    char* buffer,
    size_t buffer_size);
HALA_EXPORT bool hala_robotics_kinematics_foundation_freeze_ready(void);

HALA_EXPORT void hala_robotics_kinematics_manifest_default(
    hala_robotics_kinematics_stage_manifest_t* manifest);

HALA_EXPORT void hala_robotics_kinematics_acceptance_gate_default(
    hala_robotics_kinematics_acceptance_gate_t* gate);

HALA_EXPORT hala_status_t hala_robotics_kinematics_joint_table_create(
    const hala_robotics_kinematics_workspace_t* workspace,
    int32_t joint_count,
    hala_robotics_kinematics_dh_convention_t convention,
    hala_robotics_kinematics_joint_table_t** out_table);

HALA_EXPORT void hala_robotics_kinematics_joint_table_destroy(
    hala_robotics_kinematics_joint_table_t* table);

HALA_EXPORT hala_status_t hala_robotics_kinematics_joint_table_set_row(
    hala_robotics_kinematics_joint_table_t* table,
    int32_t joint_index,
    hala_robotics_kinematics_joint_type_t joint_type,
    double a,
    double alpha,
    double d,
    double theta_offset,
    double lower_limit,
    double upper_limit,
    double nominal_velocity,
    double nominal_acceleration,
    const char* joint_name,
    const char* link_name);

HALA_EXPORT hala_status_t hala_robotics_kinematics_object_create(
    const hala_robotics_kinematics_workspace_t* workspace,
    const char* object_id,
    const char* robot_name,
    const char* base_frame,
    const char* tool_frame,
    hala_robotics_kinematics_joint_table_t* joint_table,
    const double* home_values,
    hala_robotics_kinematics_object_t** out_object);

HALA_EXPORT void hala_robotics_kinematics_object_destroy(
    hala_robotics_kinematics_object_t* object_handle);

HALA_EXPORT hala_status_t hala_robotics_kinematics_object_validate(
    const hala_robotics_kinematics_object_t* object_handle);

HALA_EXPORT hala_status_t hala_robotics_kinematics_forward(
    hala_robotics_kinematics_object_t* object_handle,
    const double* joint_values,
    double out_transform[16]);

/*
 * joint_value_batch is a contiguous [sample_count][joint_count] array.
 * out_transforms is a contiguous [sample_count][16] array of row-major 4x4 transforms.
 */
HALA_EXPORT hala_status_t hala_robotics_kinematics_forward_batch(
    hala_robotics_kinematics_object_t* object_handle,
    const double* joint_value_batch,
    size_t sample_count,
    double* out_transforms);

HALA_EXPORT hala_status_t hala_robotics_kinematics_jacobian(
    const hala_robotics_kinematics_object_t* object_handle,
    const double* joint_values,
    double out_jacobian[HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS][HALA_ROBOTICS_KINEMATICS_MAX_JOINTS],
    double out_transform[16]);

HALA_EXPORT hala_status_t hala_robotics_kinematics_end_effector_velocity(
    const hala_robotics_kinematics_object_t* object_handle,
    const double* joint_values,
    const double* joint_velocities,
    double out_twist[HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS]);

HALA_EXPORT hala_status_t hala_robotics_kinematics_joint_velocities_from_twist(
    const hala_robotics_kinematics_object_t* object_handle,
    const double* joint_values,
    const double desired_twist[HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS],
    double damping,
    double* out_joint_velocities);

HALA_EXPORT void hala_robotics_kinematics_inverse_options_default(
    hala_robotics_kinematics_inverse_options_t* options);

HALA_EXPORT hala_status_t hala_robotics_kinematics_inverse_solve(
    hala_robotics_kinematics_object_t* object_handle,
    const double target_transform[16],
    const double* seed_joint_values,
    const hala_robotics_kinematics_inverse_options_t* options,
    double* out_joint_values,
    hala_robotics_kinematics_inverse_summary_t* out_summary);

HALA_EXPORT const char* hala_robotics_kinematics_condition_metric_id(void);

HALA_EXPORT hala_status_t hala_robotics_kinematics_condition_estimate(
    const hala_robotics_kinematics_object_t* object_handle,
    const double* joint_values,
    double* out_condition_estimate);

HALA_EXPORT void hala_robotics_kinematics_pose_record_reset(
    hala_robotics_kinematics_pose_record_t* record);

HALA_EXPORT void hala_robotics_kinematics_pose_record_release(
    hala_robotics_kinematics_pose_record_t* record);

HALA_EXPORT hala_status_t hala_robotics_kinematics_capture_pose(
    hala_robotics_kinematics_object_t* object_handle,
    const double* joint_values,
    hala_robotics_kinematics_pose_record_t* out_record);

HALA_EXPORT hala_status_t hala_robotics_kinematics_acceptance_run(
    hala_robotics_kinematics_object_t* object_handle,
    const hala_robotics_kinematics_acceptance_case_t* cases,
    int32_t case_count,
    const hala_robotics_kinematics_acceptance_gate_t* gate,
    hala_robotics_kinematics_acceptance_summary_t* out_summary);

HALA_EXPORT hala_status_t hala_robotics_kinematics_report_build(
    const hala_robotics_kinematics_object_t* object_handle,
    const hala_robotics_kinematics_acceptance_gate_t* gate,
    const hala_robotics_kinematics_acceptance_summary_t* summary,
    hala_robotics_kinematics_explain_report_t* out_report);

HALA_EXPORT int hala_robotics_kinematics_report_format(
    const hala_robotics_kinematics_explain_report_t* report,
    char* buffer,
    size_t buffer_size);

HALA_EXPORT hala_status_t hala_robotics_kinematics_sample_teaching(
    const hala_robotics_kinematics_workspace_t* workspace,
    hala_robotics_kinematics_object_t** out_object,
    hala_robotics_kinematics_acceptance_case_t* out_case);

HALA_EXPORT hala_status_t hala_robotics_kinematics_sample_planning_control(
    const hala_robotics_kinematics_workspace_t* workspace,
    hala_robotics_kinematics_object_t** out_object,
    hala_robotics_kinematics_acceptance_case_t* out_case);

HALA_EXPORT hala_status_t hala_robotics_kinematics_sample_dynamics(
    const hala_robotics_kinematics_workspace_t* workspace,
    hala_robotics_kinematics_object_t** out_object,
    hala_robotics_kinematics_acceptance_case_t* out_case);

HALA_EXPORT hala_status_t hala_robotics_kinematics_sample_sensor_loading(
    const hala_robotics_kinematics_workspace_t* workspace,
    hala_robotics_kinematics_object_t** out_object,
    hala_robotics_kinematics_acceptance_case_t* out_case);

HALA_EXPORT hala_status_t hala_robotics_kinematics_sample_by_index(
    const hala_robotics_kinematics_workspace_t* workspace,
    size_t index,
    hala_robotics_kinematics_object_t** out_object,
    hala_robotics_kinematics_acceptance_case_t* out_case);

HALA_EXPORT hala_status_t hala_robotics_kinematics_run_acceptance_case_by_index(
    const hala_robotics_kinematics_workspace_t* workspace,
    size_t index,
    const hala_robotics_kinematics_acceptance_gate_t* gate,
    hala_robotics_kinematics_acceptance_summary_t* out_summary,
    hala_robotics_kinematics_explain_report_t* out_report);

HALA_EXPORT void hala_robotics_kinematics_package_reset(
    hala_robotics_kinematics_package_t* package_info);
HALA_EXPORT void hala_robotics_kinematics_public_sample_package_reset(
    hala_robotics_kinematics_public_sample_package_t* package_info);
HALA_EXPORT void hala_robotics_kinematics_public_sample_package_release(
    hala_robotics_kinematics_public_sample_package_t* package_info);
HALA_EXPORT hala_status_t hala_robotics_kinematics_public_sample_package_build(
    const hala_robotics_kinematics_workspace_t* workspace,
    size_t index,
    hala_robotics_kinematics_public_sample_package_t* out_package);

HALA_EXPORT hala_status_t hala_robotics_kinematics_result_package_init(
    hala_robotics_kinematics_package_t* out_package,
    const char* package_name,
    const hala_robotics_kinematics_object_t* object_handle,
    const hala_robotics_kinematics_acceptance_case_t* acceptance_case,
    const hala_robotics_kinematics_explain_report_t* report,
    const hala_robotics_kinematics_acceptance_gate_t* gate);

HALA_EXPORT hala_status_t hala_robotics_kinematics_cache_package_init(
    hala_robotics_kinematics_package_t* out_package,
    const char* package_name,
    const hala_robotics_kinematics_object_t* object_handle,
    const hala_robotics_kinematics_acceptance_case_t* acceptance_case,
    const hala_robotics_kinematics_explain_report_t* report,
    const hala_robotics_kinematics_acceptance_gate_t* gate);

HALA_EXPORT hala_status_t hala_robotics_kinematics_scenario_package_init(
    hala_robotics_kinematics_package_t* out_package,
    const char* package_name,
    const hala_robotics_kinematics_object_t* object_handle,
    const hala_robotics_kinematics_acceptance_case_t* acceptance_case,
    const hala_robotics_kinematics_explain_report_t* report,
    const hala_robotics_kinematics_acceptance_gate_t* gate);

#ifdef __cplusplus
}
#endif
