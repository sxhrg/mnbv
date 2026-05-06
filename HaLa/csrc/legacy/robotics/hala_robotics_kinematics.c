#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_robotics_kinematics.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(values) (sizeof(values) / sizeof((values)[0]))
#define HALA_ROBOTICS_KINEMATICS_STATUS(value) ((hala_status_t)(value))

static const char HALA_ROBOTICS_KINEMATICS_REFERENCE_WORKFLOW_ID[] = "ros2_workflow_reference";
static const char HALA_ROBOTICS_KINEMATICS_REFERENCE_SCOPE[] = "workflow_references_and_thresholds_only";
static const char HALA_ROBOTICS_KINEMATICS_REFERENCE_REPLACEMENT[] = "self_hosted_formal_objects_and_samples";
static const char HALA_ROBOTICS_KINEMATICS_REFERENCE_EXIT[] = "no_external_runtime_or_format_dependency";
static const char HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC[] = HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID;
static const char HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ID[] =
    "workspace_entry.robotics_kinematics_foundation";
static const double HALA_ROBOTICS_KINEMATICS_CONDITION_WARNING_THRESHOLD = 0.12;

static volatile int32_t g_hala_robotics_pose_serial = 0;
static volatile int32_t g_hala_robotics_public_sample_package_cache_state = 0;
static size_t g_hala_robotics_public_sample_package_cache_count = 0u;
static hala_robotics_kinematics_public_sample_package_t
    g_hala_robotics_public_sample_package_cache[HALA_ROBOTICS_KINEMATICS_FOUNDATION_PUBLIC_SAMPLE_MAX];

typedef struct {
    const char* object_id;
    const char* robot_name;
    const char* base_frame;
    const char* tool_frame;
    hala_robotics_kinematics_dh_convention_t convention;
    const hala_robotics_kinematics_joint_type_t* joint_types;
    const double* rows;
    const char* const* joint_names;
    const char* const* link_names;
    int32_t joint_count;
    const double* home_values;
} hala_robotics_kinematics_sample_spec_t;

static const char* const HALA_ROBOTICS_KINEMATICS_PUBLIC_CAPABILITIES[] = {
    "formal_kinematics_object",
    "formal_joint_parameter_table",
    "formal_pose_record",
    "formal_explain_report",
    "formal_asset_pack_contracts",
    "foundation_stage_deliverables",
    "workflow_robot_modeling_and_task_boundary_confirmation",
    "workflow_scene_asset_and_sensor_loading",
    "workflow_planning_strategy_and_control_configuration",
    "kinematics_foundation_packet",
    "kinematics_acceptance_suite",
    "kinematics_workspace_entry_routes",
    "kinematics_workspace_handoffs",
    "kinematics_result_cache_scenario_packages"
};

static const char* const HALA_ROBOTICS_KINEMATICS_INTERNAL_CAPABILITIES[] = {
    "ros2_workflow_reference",
    "matlab_robotics_system_toolbox_capability_threshold",
    "isaac_sim_result_interpretation_threshold",
    "avx2_batch_forward_kinematics_evaluation",
    "avx512_collision_batch_evaluation",
    "cuda_perception_trajectory_batch_evaluation",
    "external_bridge_exit_plan"
};

static const char* const HALA_ROBOTICS_KINEMATICS_RUNTIME_ALIGNMENT[] = {
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core"
};

static const char* const HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS[] = {
    "desktop_workspace",
    "task_scheduler",
    "project_engineering_space"
};

static const char* const HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILES[] = {
    "ros2_workflow_reference",
    "matlab_robotics_system_toolbox_capability_threshold",
    "isaac_sim_result_interpretation_threshold"
};

static const char* const HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS[] = {
    "kinematics_object",
    "joint_parameter_table",
    "pose_record",
    "explain_report"
};

#define HALA_ROBOTICS_KINEMATICS_ASSET_PATH_FOUNDATION_JSON \
    "rsrc/hala-robotics/assets/robotics_kinematics_foundation_freeze.json"
#define HALA_ROBOTICS_KINEMATICS_ASSET_PATH_WORKSPACE_ENTRY_JSON \
    "rsrc/hala-robotics/assets/robotics_kinematics_workspace_entry.json"
#define HALA_ROBOTICS_KINEMATICS_ASSET_PATH_SAMPLE_TEACHING \
    "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json"
#define HALA_ROBOTICS_KINEMATICS_ASSET_PATH_SAMPLE_DYNAMICS \
    "rsrc/hala-robotics/freeze-stage/dynamics_replay_3r.json"
#define HALA_ROBOTICS_KINEMATICS_ASSET_PATH_SAMPLE_SENSOR_LOADING \
    "rsrc/hala-robotics/freeze-stage/sensor_mount_rp.json"
#define HALA_ROBOTICS_KINEMATICS_ASSET_PATH_TEMPLATE_TEACHING \
    "rsrc/hala-robotics/templates/robotics_kinematics_teaching_template.json"
#define HALA_ROBOTICS_KINEMATICS_ASSET_PATH_TEMPLATE_SENSOR_LOADING \
    "rsrc/hala-robotics/templates/robotics_kinematics_sensor_loading_template.json"
/* Preserve the legacy planning-control symbol as a compatibility alias, but freeze the
 * public contract on the canonical dynamics-replay template asset path. */
#define HALA_ROBOTICS_KINEMATICS_ASSET_PATH_TEMPLATE_PLANNING_CONTROL \
    "rsrc/hala-robotics/templates/robotics_kinematics_dynamics_replay_template.json"
#define HALA_ROBOTICS_KINEMATICS_ASSET_PATH_PERFORMANCE_BASELINE \
    "rsrc/hala-robotics/performance-profiles/foundation_frozen_cpu_baseline.json"
#define HALA_ROBOTICS_KINEMATICS_ASSET_PATH_HARDWARE_PROMOTION \
    "rsrc/hala-robotics/performance-profiles/hardware_promotion_evaluation.json"
#define HALA_ROBOTICS_KINEMATICS_ASSET_PATH_EXTERNAL_BRIDGE_EXIT \
    "rsrc/hala-robotics/bridge-plans/external_reference_exit.json"

static const char* const HALA_ROBOTICS_KINEMATICS_ASSET_PATHS[] = {
    HALA_ROBOTICS_KINEMATICS_ASSET_PATH_FOUNDATION_JSON,
    HALA_ROBOTICS_KINEMATICS_ASSET_PATH_WORKSPACE_ENTRY_JSON,
    HALA_ROBOTICS_KINEMATICS_ASSET_PATH_SAMPLE_TEACHING,
    HALA_ROBOTICS_KINEMATICS_ASSET_PATH_SAMPLE_DYNAMICS,
    HALA_ROBOTICS_KINEMATICS_ASSET_PATH_SAMPLE_SENSOR_LOADING,
    HALA_ROBOTICS_KINEMATICS_ASSET_PATH_TEMPLATE_TEACHING,
    HALA_ROBOTICS_KINEMATICS_ASSET_PATH_TEMPLATE_SENSOR_LOADING,
    HALA_ROBOTICS_KINEMATICS_ASSET_PATH_TEMPLATE_PLANNING_CONTROL,
    HALA_ROBOTICS_KINEMATICS_ASSET_PATH_PERFORMANCE_BASELINE,
    HALA_ROBOTICS_KINEMATICS_ASSET_PATH_HARDWARE_PROMOTION,
    HALA_ROBOTICS_KINEMATICS_ASSET_PATH_EXTERNAL_BRIDGE_EXIT
};

static const hala_robotics_kinematics_asset_document_t HALA_ROBOTICS_KINEMATICS_ASSET_DOCUMENTS[] = {
    {"foundation_packet", HALA_ROBOTICS_KINEMATICS_ASSET_PATH_FOUNDATION_JSON},
    {"workspace_entry", HALA_ROBOTICS_KINEMATICS_ASSET_PATH_WORKSPACE_ENTRY_JSON},
    {"sample_teaching", HALA_ROBOTICS_KINEMATICS_ASSET_PATH_SAMPLE_TEACHING},
    {"sample_planning_control", HALA_ROBOTICS_KINEMATICS_ASSET_PATH_SAMPLE_DYNAMICS},
    {"sample_sensor_loading", HALA_ROBOTICS_KINEMATICS_ASSET_PATH_SAMPLE_SENSOR_LOADING},
    {"template_teaching", HALA_ROBOTICS_KINEMATICS_ASSET_PATH_TEMPLATE_TEACHING},
    {"template_sensor_loading", HALA_ROBOTICS_KINEMATICS_ASSET_PATH_TEMPLATE_SENSOR_LOADING},
    {"template_planning_control", HALA_ROBOTICS_KINEMATICS_ASSET_PATH_TEMPLATE_PLANNING_CONTROL},
    {"performance_baseline", HALA_ROBOTICS_KINEMATICS_ASSET_PATH_PERFORMANCE_BASELINE},
    {"hardware_promotion", HALA_ROBOTICS_KINEMATICS_ASSET_PATH_HARDWARE_PROMOTION},
    {"external_bridge_exit", HALA_ROBOTICS_KINEMATICS_ASSET_PATH_EXTERNAL_BRIDGE_EXIT}
};

static const char* const HALA_ROBOTICS_KINEMATICS_PERFORMANCE_BASELINE_COVERAGE[] = {
    "teaching_planar_2r",
    "dynamics_replay_3r",
    "sensor_mount_rp"
};

static const hala_robotics_kinematics_performance_baseline_t HALA_ROBOTICS_KINEMATICS_PERFORMANCE_BASELINE = {
    "foundation_frozen_cpu_baseline",
    HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE,
    "self_hosted_c11_reference",
    5000.0,
    2000.0,
    256u,
    HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID,
    1.0e-9,
    HALA_ROBOTICS_KINEMATICS_PERFORMANCE_BASELINE_COVERAGE,
    HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_PERFORMANCE_BASELINE_COVERAGE)
};

static const hala_robotics_kinematics_hardware_promotion_lane_t HALA_ROBOTICS_KINEMATICS_HARDWARE_PROMOTION_LANES[] = {
    {
        "avx2_batch_forward_kinematics",
        HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION,
        "promote only when AVX2 materially improves batch forward kinematics or local planning latency"
    },
    {
        "avx512_collision_batch",
        HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION,
        "promote only when AVX-512 materially improves multi-sensor fusion and collision batch throughput"
    },
    {
        "cuda_perception_trajectory_batch",
        HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION,
        "promote only when CUDA materially improves perception and trajectory batch workloads in public workflows"
    }
};

static const hala_robotics_kinematics_hardware_promotion_profile_t HALA_ROBOTICS_KINEMATICS_HARDWARE_PROMOTION_PROFILE = {
    "hardware_promotion_evaluation",
    HALA_ROBOTICS_KINEMATICS_STAGE_PERFORMANCE,
    HALA_ROBOTICS_KINEMATICS_HARDWARE_PROMOTION_LANES,
    HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_HARDWARE_PROMOTION_LANES),
    "self_hosted_c11_reference"
};

static const char* const HALA_ROBOTICS_KINEMATICS_BRIDGE_EXIT_REFERENCES[] = {
    "ROS 2 workflow",
    "MATLAB Robotics System Toolbox",
    "Isaac Sim"
};

static const hala_robotics_kinematics_bridge_exit_plan_t HALA_ROBOTICS_KINEMATICS_BRIDGE_EXIT_PLAN = {
    "robotics_kinematics_external_reference_exit",
    "workflow references and interpretation thresholds only",
    HALA_ROBOTICS_KINEMATICS_BRIDGE_EXIT_REFERENCES,
    HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_BRIDGE_EXIT_REFERENCES),
    "keep public workflows, result packages, cache packages, and regression samples on self-owned implementations",
    "formal objects and public samples run end-to-end without external-library or external-format assumptions"
};

static const hala_robotics_kinematics_result_interpretation_t HALA_ROBOTICS_KINEMATICS_RESULT_INTERPRETATION = {
    HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID,
    "smallest_nonzero_singular_value_over_largest_singular_value_of_geometric_jacobian",
    0.0,
    1.0,
    0.12,
    "joint-limit margin remains a separate frozen metric and is not folded into condition_estimate"
};

static const char* const HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANES[] = {
    "self_hosted_c11_reference",
    "avx2_batch_forward_kinematics",
    "avx512_collision_batch",
    "cuda_perception_trajectory_batch"
};

static const char* const HALA_ROBOTICS_KINEMATICS_FOUNDATION_GATE_IDS[] = {
    "formal_object_coverage",
    "workflow_coverage",
    "public_sample_contracts_frozen",
    "public_samples_accepted",
    "workspace_route_coverage",
    "shared_foundation_reuse",
    "bridge_exit_ready",
    "hardware_lane_inventory",
    "promotion_rule_inventory",
    "stage_manifest_alignment"
};

static const char* const HALA_ROBOTICS_KINEMATICS_PROMOTION_RULE_IDS[] = {
    "inverse_kinematics",
    "avx2_batch_forward_kinematics",
    "avx512_collision_batch",
    "cuda_perception_trajectory_batch"
};

static const char* const HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL[] = {
    "robot_modeling_and_task_boundary_confirmation",
    "scene_asset_and_sensor_loading",
    "planning_strategy_and_control_configuration"
};

static const char* const HALA_ROBOTICS_KINEMATICS_WORKFLOW_MODELING[] = {
    "robot_modeling_and_task_boundary_confirmation",
    "planning_strategy_and_control_configuration"
};

static const char* const HALA_ROBOTICS_KINEMATICS_WORKFLOW_SENSOR[] = {
    "scene_asset_and_sensor_loading",
    "planning_strategy_and_control_configuration"
};

static const char* const HALA_ROBOTICS_KINEMATICS_OBJECTS_MODELING[] = {
    "kinematics_object",
    "joint_parameter_table",
    "pose_record",
    "explain_report"
};

static const char* const HALA_ROBOTICS_KINEMATICS_OBJECTS_SENSOR[] = {
    "kinematics_object",
    "joint_parameter_table",
    "pose_record"
};

static const char* const HALA_ROBOTICS_KINEMATICS_OBJECTS_PLANNING[] = {
    "kinematics_object",
    "joint_parameter_table",
    "pose_record",
    "explain_report"
};

static const char* const HALA_ROBOTICS_KINEMATICS_OUTPUTS_MODELING[] = {
    "robot_and_task_result_object_package",
    "planning_and_perception_cache_package"
};

static const char* const HALA_ROBOTICS_KINEMATICS_OUTPUTS_SENSOR[] = {
    "planning_and_perception_cache_package",
    "industry_scene_and_regression_package"
};

static const char* const HALA_ROBOTICS_KINEMATICS_OUTPUTS_PLANNING[] = {
    "robot_and_task_result_object_package",
    "planning_and_perception_cache_package",
    "industry_scene_and_regression_package"
};

static const char* const HALA_ROBOTICS_KINEMATICS_GATE_OBJECT_COVERAGE_EVIDENCE[] = {
    "robot_and_task_result_object_package/kinematics_object",
    "planning_and_perception_cache_package/joint_parameter_table",
    "planning_and_perception_cache_package/pose_record",
    "robot_and_task_result_object_package/explain_report"
};

static const char* const HALA_ROBOTICS_KINEMATICS_GATE_WORKFLOW_COVERAGE_EVIDENCE[] = {
    "robot_modeling_and_task_boundary_confirmation",
    "scene_asset_and_sensor_loading",
    "planning_strategy_and_control_configuration"
};

static const char* const HALA_ROBOTICS_KINEMATICS_GATE_POSE_ACCURACY_EVIDENCE[] = {
    "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json",
    "rsrc/hala-robotics/freeze-stage/dynamics_replay_3r.json",
    "rsrc/hala-robotics/freeze-stage/sensor_mount_rp.json"
};

static const char* const HALA_ROBOTICS_KINEMATICS_GATE_CONDITION_EVIDENCE[] = {
    "planning_and_perception_cache_package/pose_record"
};

static const char* const HALA_ROBOTICS_KINEMATICS_GATE_RUNTIME_EVIDENCE[] = {
    "rsrc/hala-robotics/performance-profiles/foundation_frozen_cpu_baseline.json",
    "rsrc/hala-robotics/performance-profiles/hardware_promotion_evaluation.json"
};

static const hala_robotics_kinematics_formal_object_t HALA_ROBOTICS_KINEMATICS_FORMAL_OBJECTS[] = {
    {
        "kinematics_object",
        "Kinematics Object",
        "robot_and_task_result_object_package/kinematics_object",
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
        sizeof(HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL) / sizeof(HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL[0])
    },
    {
        "joint_parameter_table",
        "Joint Parameter Table",
        "planning_and_perception_cache_package/joint_parameter_table",
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
        sizeof(HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL) / sizeof(HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL[0])
    },
    {
        "pose_record",
        "Pose Record",
        "planning_and_perception_cache_package/pose_record",
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        HALA_ROBOTICS_KINEMATICS_WORKFLOW_SENSOR,
        sizeof(HALA_ROBOTICS_KINEMATICS_WORKFLOW_SENSOR) / sizeof(HALA_ROBOTICS_KINEMATICS_WORKFLOW_SENSOR[0])
    },
    {
        "explain_report",
        "Explain Report",
        "robot_and_task_result_object_package/explain_report",
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        HALA_ROBOTICS_KINEMATICS_WORKFLOW_MODELING,
        sizeof(HALA_ROBOTICS_KINEMATICS_WORKFLOW_MODELING) / sizeof(HALA_ROBOTICS_KINEMATICS_WORKFLOW_MODELING[0])
    }
};

static const char* const HALA_ROBOTICS_KINEMATICS_RESULT_PACK_ASSETS[] = {
    "robot_and_task_result_object_package/kinematics_object",
    "robot_and_task_result_object_package/explain_report",
    "robotics/task-results"
};

static const char* const HALA_ROBOTICS_KINEMATICS_RESULT_PACK_REUSE[] = {
    "robot_modeling_and_task_boundary_confirmation",
    "planning_strategy_and_control_configuration"
};

static const char* const HALA_ROBOTICS_KINEMATICS_CACHE_PACK_ASSETS[] = {
    "planning_and_perception_cache_package/joint_parameter_table",
    "planning_and_perception_cache_package/pose_record",
    "robotics/planning-cache"
};

static const char* const HALA_ROBOTICS_KINEMATICS_CACHE_PACK_REUSE[] = {
    "scene_asset_and_sensor_loading",
    "planning_strategy_and_control_configuration"
};

static const char* const HALA_ROBOTICS_KINEMATICS_SCENARIO_PACK_ASSETS[] = {
    "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json",
    "rsrc/hala-robotics/freeze-stage/dynamics_replay_3r.json",
    "rsrc/hala-robotics/freeze-stage/sensor_mount_rp.json"
};

static const hala_robotics_kinematics_formal_asset_pack_t HALA_ROBOTICS_KINEMATICS_FORMAL_ASSET_PACKS[] = {
    {
        "robot_and_task_result_object_package",
        "robot_and_task_result_object_package",
        HALA_ROBOTICS_KINEMATICS_RESULT_PACK_ASSETS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_RESULT_PACK_ASSETS),
        HALA_ROBOTICS_KINEMATICS_RESULT_PACK_REUSE,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_RESULT_PACK_REUSE),
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC
    },
    {
        "planning_and_perception_cache_package",
        "planning_and_perception_cache_package",
        HALA_ROBOTICS_KINEMATICS_CACHE_PACK_ASSETS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_CACHE_PACK_ASSETS),
        HALA_ROBOTICS_KINEMATICS_CACHE_PACK_REUSE,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_CACHE_PACK_REUSE),
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC
    },
    {
        "industry_scene_and_regression_package",
        "industry_scene_and_regression_package",
        HALA_ROBOTICS_KINEMATICS_SCENARIO_PACK_ASSETS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_SCENARIO_PACK_ASSETS),
        HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL),
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC
    }
};

static const hala_robotics_kinematics_workflow_contract_t HALA_ROBOTICS_KINEMATICS_WORKFLOWS[] = {
    {
        "robot_modeling_and_task_boundary_confirmation",
        "Robot Modeling And Task Boundary Confirmation",
        HALA_ROBOTICS_KINEMATICS_OBJECTS_MODELING,
        sizeof(HALA_ROBOTICS_KINEMATICS_OBJECTS_MODELING) / sizeof(HALA_ROBOTICS_KINEMATICS_OBJECTS_MODELING[0]),
        HALA_ROBOTICS_KINEMATICS_OUTPUTS_MODELING,
        sizeof(HALA_ROBOTICS_KINEMATICS_OUTPUTS_MODELING) / sizeof(HALA_ROBOTICS_KINEMATICS_OUTPUTS_MODELING[0]),
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC
    },
    {
        "scene_asset_and_sensor_loading",
        "Scene Asset And Sensor Loading",
        HALA_ROBOTICS_KINEMATICS_OBJECTS_SENSOR,
        sizeof(HALA_ROBOTICS_KINEMATICS_OBJECTS_SENSOR) / sizeof(HALA_ROBOTICS_KINEMATICS_OBJECTS_SENSOR[0]),
        HALA_ROBOTICS_KINEMATICS_OUTPUTS_SENSOR,
        sizeof(HALA_ROBOTICS_KINEMATICS_OUTPUTS_SENSOR) / sizeof(HALA_ROBOTICS_KINEMATICS_OUTPUTS_SENSOR[0]),
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC
    },
    {
        "planning_strategy_and_control_configuration",
        "Planning Strategy And Control Configuration",
        HALA_ROBOTICS_KINEMATICS_OBJECTS_PLANNING,
        sizeof(HALA_ROBOTICS_KINEMATICS_OBJECTS_PLANNING) / sizeof(HALA_ROBOTICS_KINEMATICS_OBJECTS_PLANNING[0]),
        HALA_ROBOTICS_KINEMATICS_OUTPUTS_PLANNING,
        sizeof(HALA_ROBOTICS_KINEMATICS_OUTPUTS_PLANNING) / sizeof(HALA_ROBOTICS_KINEMATICS_OUTPUTS_PLANNING[0]),
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC
    }
};

static const hala_robotics_kinematics_acceptance_contract_t HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_GATES[] = {
    {
        "formal_object_coverage",
        HALA_ROBOTICS_KINEMATICS_GATE_FUNCTIONALITY,
        "formal_object_coverage_ratio",
        ">=",
        1.0,
        "ratio",
        HALA_ROBOTICS_KINEMATICS_GATE_OBJECT_COVERAGE_EVIDENCE,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_GATE_OBJECT_COVERAGE_EVIDENCE)
    },
    {
        "workflow_coverage",
        HALA_ROBOTICS_KINEMATICS_GATE_FUNCTIONALITY,
        "required_workflow_coverage_ratio",
        ">=",
        1.0,
        "ratio",
        HALA_ROBOTICS_KINEMATICS_GATE_WORKFLOW_COVERAGE_EVIDENCE,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_GATE_WORKFLOW_COVERAGE_EVIDENCE)
    },
    {
        "pose_accuracy",
        HALA_ROBOTICS_KINEMATICS_GATE_NUMERICAL_STABILITY,
        "position_and_orientation_error",
        "<=",
        1.0e-9,
        "si",
        HALA_ROBOTICS_KINEMATICS_GATE_POSE_ACCURACY_EVIDENCE,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_GATE_POSE_ACCURACY_EVIDENCE)
    },
    {
        "condition_margin",
        HALA_ROBOTICS_KINEMATICS_GATE_NUMERICAL_STABILITY,
        HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CONDITION_METRIC_ID,
        ">=",
        0.10,
        "ratio",
        HALA_ROBOTICS_KINEMATICS_GATE_CONDITION_EVIDENCE,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_GATE_CONDITION_EVIDENCE)
    },
    {
        "runtime_budget",
        HALA_ROBOTICS_KINEMATICS_GATE_PERFORMANCE,
        "per_case_runtime_us",
        "<=",
        5000.0,
        "us",
        HALA_ROBOTICS_KINEMATICS_GATE_RUNTIME_EVIDENCE,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_GATE_RUNTIME_EVIDENCE)
    }
};

static const hala_robotics_kinematics_template_asset_t HALA_ROBOTICS_KINEMATICS_TEMPLATE_ASSETS[] = {
    {
        "robotics_kinematics_teaching",
        "robotics_kinematics_teaching_sample",
        "robot_modeling_and_task_boundary_confirmation",
        "rsrc/hala-robotics/templates/robotics_kinematics_teaching_template.json",
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        "ros2_workflow_reference"
    },
    {
        "robotics_kinematics_sensor_mount",
        "scene_sensor_loading_pose_capture",
        "scene_asset_and_sensor_loading",
        "rsrc/hala-robotics/templates/robotics_kinematics_sensor_loading_template.json",
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        "isaac_sim_result_interpretation_threshold"
    },
    {
        "robotics_kinematics_dynamics_replay",
        "dynamics_modeling_research_reproduction",
        "planning_strategy_and_control_configuration",
        HALA_ROBOTICS_KINEMATICS_ASSET_PATH_TEMPLATE_PLANNING_CONTROL,
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        "matlab_robotics_system_toolbox_capability_threshold"
    },
    {
        "robotics_kinematics_hardware_promotion",
        "avx2_avx512_cuda_hardware_promotion_evaluation",
        "planning_strategy_and_control_configuration",
        "rsrc/hala-robotics/performance-profiles/hardware_promotion_evaluation.json",
        HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION,
        "matlab_robotics_system_toolbox_capability_threshold"
    },
    {
        "robotics_kinematics_external_reference_exit",
        "external_reference_exit_plan",
        "scene_asset_and_sensor_loading",
        "rsrc/hala-robotics/bridge-plans/external_reference_exit.json",
        HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION,
        "ros2_workflow_reference"
    }
};

static const char* const HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALL[] = {
    "robotics_algorithm_engineer",
    "robotics_application_researcher"
};

static const char* const HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALGORITHM_ONLY[] = {
    "robotics_algorithm_engineer"
};

static const hala_robotics_kinematics_stage_deliverable_t HALA_ROBOTICS_KINEMATICS_STAGE_DELIVERABLES[] = {
    {
        "foundation_function_contracts",
        "function",
        "robot_and_task_result_object_package",
        HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE,
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALL,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALL)
    },
    {
        "foundation_performance_baseline",
        "performance",
        "rsrc/hala-robotics/performance-profiles/foundation_frozen_cpu_baseline.json",
        HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE,
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALGORITHM_ONLY,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALGORITHM_ONLY)
    },
    {
        "foundation_diagnostic_contracts",
        "diagnostics",
        "runtime.error_model",
        HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE,
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALL,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALL)
    },
    {
        "foundation_reference_documentation",
        "documentation",
        "rsrc/hala-robotics/assets/robotics_kinematics_foundation_freeze.json",
        HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE,
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALL,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALL)
    },
    {
        "foundation_template_assets",
        "templates",
        "rsrc/hala-robotics/templates",
        HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE,
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALL,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALL)
    },
    {
        "foundation_public_samples",
        "public_samples",
        "rsrc/hala-robotics/freeze-stage",
        HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE,
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALL,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALL)
    },
    {
        "foundation_workspace_entry",
        "integration",
        "rsrc/hala-robotics/assets/robotics_kinematics_workspace_entry.json",
        HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE,
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALL,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALL)
    }
};

static const hala_robotics_kinematics_external_bridge_t HALA_ROBOTICS_KINEMATICS_EXTERNAL_BRIDGES[] = {
    {
        "ros2_workflow_reference_bridge",
        "ROS 2",
        "workflow organization, migration wording, and teaching-sample layout only",
        HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION,
        "keep self-owned formal objects and preserve ROS 2 references in templates only",
        "public workflows and teaching assets run end-to-end without ROS 2-specific assumptions"
    },
    {
        "matlab_capability_threshold_bridge",
        "MATLAB Robotics System Toolbox",
        "capability thresholds, template wording, and result-interpretation thresholds only",
        HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION,
        "retain self-owned acceptance gates and keep MATLAB numbers only as benchmark evidence",
        "frozen acceptance cases and reports remain stable on self-developed implementations"
    },
    {
        "isaac_sim_result_interpretation_bridge",
        "Isaac Sim",
        "sensor-loading interpretation standards and scenario-template wording only",
        HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION,
        "move public pose-capture explanations and templates to self-owned interpretation rules",
        "public sensor-loading workflows explain results without Isaac Sim bridge text"
    }
};

static const hala_robotics_kinematics_promotion_rule_t HALA_ROBOTICS_KINEMATICS_PROMOTION_RULES[] = {
    {
        "inverse_kinematics",
        HALA_ROBOTICS_KINEMATICS_CAP_INTERNAL,
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        HALA_ROBOTICS_KINEMATICS_STAGE_FIRST_BATCH,
        "promote only after frozen objects, public samples, and report interpretation stay stable across long-term regression"
    },
    {
        "avx2_batch_forward_kinematics",
        HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION,
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        HALA_ROBOTICS_KINEMATICS_STAGE_PERFORMANCE,
        "promote only when AVX2 materially improves user-visible batch-forward or local-planning latency"
    },
    {
        "avx512_collision_batch",
        HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION,
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        HALA_ROBOTICS_KINEMATICS_STAGE_PERFORMANCE,
        "promote only when AVX-512 materially improves multi-sensor fusion and collision-batch throughput"
    },
    {
        "cuda_perception_trajectory_batch",
        HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION,
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        HALA_ROBOTICS_KINEMATICS_STAGE_PERFORMANCE,
        "promote only when CUDA materially improves perception and trajectory batch workloads in formal user flows"
    }
};

#define HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_PUBLIC(capability_id_value) \
    { capability_id_value, HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC, true, false, false, \
      HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE, false, \
      HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE, false, HALA_ROBOTICS_KINEMATICS_CAP_INTERNAL, "" }

#define HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_VALIDATION(capability_id_value) \
    { capability_id_value, HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION, false, false, true, \
      HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE, false, \
      HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE, false, HALA_ROBOTICS_KINEMATICS_CAP_INTERNAL, "" }

#define HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_INTERNAL_PROMOTION( \
    capability_id_value, target_stage_value, condition_value) \
    { capability_id_value, HALA_ROBOTICS_KINEMATICS_CAP_INTERNAL, false, true, false, \
      HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE, true, target_stage_value, true, \
      HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC, condition_value }

#define HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_VALIDATION_PROMOTION( \
    capability_id_value, target_stage_value, condition_value) \
    { capability_id_value, HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION, false, false, true, \
      HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE, true, target_stage_value, true, \
      HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC, condition_value }

static const hala_robotics_kinematics_capability_contract_t HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACTS[] = {
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_PUBLIC("formal_kinematics_object"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_PUBLIC("formal_joint_parameter_table"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_PUBLIC("formal_pose_record"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_PUBLIC("formal_explain_report"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_PUBLIC("formal_asset_pack_contracts"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_PUBLIC("foundation_stage_deliverables"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_PUBLIC(
        "workflow_robot_modeling_and_task_boundary_confirmation"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_PUBLIC("workflow_scene_asset_and_sensor_loading"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_PUBLIC(
        "workflow_planning_strategy_and_control_configuration"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_PUBLIC("kinematics_foundation_packet"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_PUBLIC("kinematics_acceptance_suite"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_PUBLIC("kinematics_workspace_entry_routes"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_PUBLIC("kinematics_workspace_handoffs"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_PUBLIC("kinematics_result_cache_scenario_packages"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_VALIDATION("ros2_workflow_reference"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_VALIDATION(
        "matlab_robotics_system_toolbox_capability_threshold"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_VALIDATION(
        "isaac_sim_result_interpretation_threshold"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_VALIDATION(
        "avx2_batch_forward_kinematics_evaluation"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_VALIDATION("avx512_collision_batch_evaluation"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_VALIDATION(
        "cuda_perception_trajectory_batch_evaluation"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_VALIDATION("external_bridge_exit_plan"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_INTERNAL_PROMOTION(
        "inverse_kinematics",
        HALA_ROBOTICS_KINEMATICS_STAGE_FIRST_BATCH,
        "promote only after frozen objects, public samples, and report interpretation stay stable across long-term regression"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_VALIDATION_PROMOTION(
        "avx2_batch_forward_kinematics",
        HALA_ROBOTICS_KINEMATICS_STAGE_PERFORMANCE,
        "promote only when AVX2 materially improves user-visible batch-forward or local-planning latency"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_VALIDATION_PROMOTION(
        "avx512_collision_batch",
        HALA_ROBOTICS_KINEMATICS_STAGE_PERFORMANCE,
        "promote only when AVX-512 materially improves multi-sensor fusion and collision-batch throughput"),
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_VALIDATION_PROMOTION(
        "cuda_perception_trajectory_batch",
        HALA_ROBOTICS_KINEMATICS_STAGE_PERFORMANCE,
        "promote only when CUDA materially improves perception and trajectory batch workloads in formal user flows")
};

#undef HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_PUBLIC
#undef HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_VALIDATION
#undef HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_INTERNAL_PROMOTION
#undef HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACT_VALIDATION_PROMOTION

static const char* const HALA_ROBOTICS_KINEMATICS_REUSE_RUNTIME_OBJECTS[] = {
    "pose_record",
    "explain_report"
};

static const char* const HALA_ROBOTICS_KINEMATICS_REUSE_RUNTIME_DIAGNOSTICS[] = {
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "robotics.kinematics.condition_low",
    "robotics.kinematics.runtime_budget_exceeded"
};

static const char* const HALA_ROBOTICS_KINEMATICS_REUSE_POOL_OBJECTS[] = {
    "kinematics_object",
    "joint_parameter_table",
    "pose_record"
};

static const char* const HALA_ROBOTICS_KINEMATICS_REUSE_POOL_DIAGNOSTICS[] = {
    "memory.object_pool",
    "runtime.diagnostic_tags"
};

static const char* const HALA_ROBOTICS_KINEMATICS_REUSE_TENSOR_OBJECTS[] = {
    "joint_parameter_table",
    "pose_record"
};

static const char* const HALA_ROBOTICS_KINEMATICS_REUSE_TENSOR_DIAGNOSTICS[] = {
    "array.tensor_sparse_container",
    "runtime.diagnostic_tags"
};

static const char* const HALA_ROBOTICS_KINEMATICS_REUSE_NUMERIC_OBJECTS[] = {
    "pose_record",
    "explain_report"
};

static const char* const HALA_ROBOTICS_KINEMATICS_REUSE_NUMERIC_DIAGNOSTICS[] = {
    "numeric.special_function_core",
    "robotics.kinematics.rotation_drift",
    "robotics.kinematics.condition_low"
};

static const hala_robotics_kinematics_shared_foundation_reuse_point_t HALA_ROBOTICS_KINEMATICS_SHARED_REUSE_POINTS[] = {
    {
        "kinematics_runtime_diagnostic_reuse",
        "02_unified_runtime_and_error_model",
        "runtime.error_model",
        "diagnostic_contract",
        "Reuse the shared runtime error semantics and diagnostic tags for pose capture, acceptance execution, explanation reports, and package publication.",
        HALA_ROBOTICS_KINEMATICS_REUSE_RUNTIME_OBJECTS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_REUSE_RUNTIME_OBJECTS),
        HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL),
        HALA_ROBOTICS_KINEMATICS_REUSE_RUNTIME_DIAGNOSTICS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_REUSE_RUNTIME_DIAGNOSTICS),
        "doc02.runtime.error_model",
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC
    },
    {
        "kinematics_object_pool_reuse",
        "02_unified_memory_allocation_and_object_pool",
        "memory.object_pool",
        "allocation_contract",
        "Reuse the shared object pool and page pool contract for kinematics objects, joint parameter tables, and transform cache pages.",
        HALA_ROBOTICS_KINEMATICS_REUSE_POOL_OBJECTS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_REUSE_POOL_OBJECTS),
        HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL),
        HALA_ROBOTICS_KINEMATICS_REUSE_POOL_DIAGNOSTICS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_REUSE_POOL_DIAGNOSTICS),
        "doc02.memory.object_pool",
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC
    },
    {
        "kinematics_tensor_container_reuse",
        "02_array_tensor_and_sparse_container",
        "array.tensor_sparse_container",
        "tensor_contract",
        "Reuse shared dense tensor descriptors for joint numeric tables, pose transforms, position vectors, and quaternion payloads.",
        HALA_ROBOTICS_KINEMATICS_REUSE_TENSOR_OBJECTS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_REUSE_TENSOR_OBJECTS),
        HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL),
        HALA_ROBOTICS_KINEMATICS_REUSE_TENSOR_DIAGNOSTICS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_REUSE_TENSOR_DIAGNOSTICS),
        "doc02.array.tensor_sparse_container",
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC
    },
    {
        "kinematics_numeric_condition_reuse",
        "02_numeric_and_special_function_core",
        "numeric.special_function_core",
        "numeric_metric_contract",
        "Reuse shared numeric helpers for condition-estimate normalization, quaternion stabilization, and report-threshold interpretation.",
        HALA_ROBOTICS_KINEMATICS_REUSE_NUMERIC_OBJECTS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_REUSE_NUMERIC_OBJECTS),
        HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL),
        HALA_ROBOTICS_KINEMATICS_REUSE_NUMERIC_DIAGNOSTICS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_REUSE_NUMERIC_DIAGNOSTICS),
        "doc02.numeric.special_function_core",
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC
    }
};

static const char* const HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGETS[] = {
    "doc02.runtime.error_model",
    "doc02.memory.object_pool",
    "doc02.array.tensor_sparse_container",
    "doc02.numeric.special_function_core"
};

static const char* const HALA_ROBOTICS_KINEMATICS_ROUTE_PACKAGE_KINDS[] = {
    "robot_and_task_result_object_package",
    "planning_and_perception_cache_package",
    "industry_scene_and_regression_package"
};

static const char* const HALA_ROBOTICS_KINEMATICS_ROUTE_REQUIRED_OBJECTS[] = {
    "kinematics_object",
    "joint_parameter_table",
    "pose_record",
    "explain_report"
};

static const hala_robotics_kinematics_workspace_entry_route_t HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES[] = {
    {
        "robotics.kinematics.desktop_workspace_entry",
        "Desktop Workspace Entry",
        "desktop_workspace",
        HALA_ROBOTICS_KINEMATICS_ROUTE_PACKAGE_KINDS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ROUTE_PACKAGE_KINDS),
        HALA_ROBOTICS_KINEMATICS_ROUTE_REQUIRED_OBJECTS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ROUTE_REQUIRED_OBJECTS),
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        "hala_robotics",
        "hala.robotics.kinematics.foundation",
        true
    },
    {
        "robotics.kinematics.task_scheduler_entry",
        "Task Scheduler Entry",
        "task_scheduler",
        HALA_ROBOTICS_KINEMATICS_ROUTE_PACKAGE_KINDS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ROUTE_PACKAGE_KINDS),
        HALA_ROBOTICS_KINEMATICS_ROUTE_REQUIRED_OBJECTS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ROUTE_REQUIRED_OBJECTS),
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        "hala_robotics",
        "hala.robotics.kinematics.foundation",
        true
    },
    {
        "robotics.kinematics.project_engineering_space_entry",
        "Project Engineering Space Entry",
        "project_engineering_space",
        HALA_ROBOTICS_KINEMATICS_ROUTE_PACKAGE_KINDS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ROUTE_PACKAGE_KINDS),
        HALA_ROBOTICS_KINEMATICS_ROUTE_REQUIRED_OBJECTS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ROUTE_REQUIRED_OBJECTS),
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        "hala_robotics",
        "hala.robotics.kinematics.foundation",
        true
    }
};

static const hala_robotics_kinematics_public_sample_contract_t HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[] = {
    {
        "robotics_kinematics_teaching_case_v1",
        "teaching_planar_2r",
        "Robot Kinematics Teaching Example",
        HALA_ROBOTICS_KINEMATICS_SAMPLE_TEACHING,
        "teaching",
        "robotics_kinematics_teaching",
        "ros2_workflow_reference",
        "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json",
        "robotics/task-results/teaching_planar_2r",
        "robotics/planning-cache/teaching_planar_2r",
        "robotics/regression-samples/teaching_planar_2r",
        HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS),
        HALA_ROBOTICS_KINEMATICS_ROUTE_REQUIRED_OBJECTS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ROUTE_REQUIRED_OBJECTS),
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC
    },
    {
        "robotics_kinematics_dynamics_case_v1",
        "dynamics_replay_3r",
        "Dynamics Modeling Research Reproduction",
        HALA_ROBOTICS_KINEMATICS_SAMPLE_DYNAMICS_REPLAY,
        "research_reproduction",
        "robotics_kinematics_dynamics_replay",
        "matlab_robotics_system_toolbox_capability_threshold",
        "rsrc/hala-robotics/freeze-stage/dynamics_replay_3r.json",
        "robotics/task-results/dynamics_replay_3r",
        "robotics/planning-cache/dynamics_replay_3r",
        "robotics/regression-samples/dynamics_replay_3r",
        HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS),
        HALA_ROBOTICS_KINEMATICS_ROUTE_REQUIRED_OBJECTS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ROUTE_REQUIRED_OBJECTS),
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC
    },
    {
        "robotics_kinematics_sensor_case_v1",
        "sensor_mount_rp",
        "Scene Sensor Loading Pose Capture",
        HALA_ROBOTICS_KINEMATICS_SAMPLE_SENSOR_LOADING,
        "public_sample",
        "robotics_kinematics_sensor_mount",
        "isaac_sim_result_interpretation_threshold",
        "rsrc/hala-robotics/freeze-stage/sensor_mount_rp.json",
        "robotics/task-results/sensor_mount_rp",
        "robotics/planning-cache/sensor_mount_rp",
        "robotics/regression-samples/sensor_mount_rp",
        HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS),
        HALA_ROBOTICS_KINEMATICS_ROUTE_REQUIRED_OBJECTS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ROUTE_REQUIRED_OBJECTS),
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC
    }
};

static const char* const HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_IDS[] = {
    "robotics_kinematics_teaching_case_v1",
    "robotics_kinematics_dynamics_case_v1",
    "robotics_kinematics_sensor_case_v1"
};

static const char* const HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFF_DIAGNOSTICS[] = {
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
    "robotics.kinematics.workspace_entry_ready"
};

static const hala_robotics_kinematics_workspace_handoff_t HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFFS[] = {
    {
        "robotics.kinematics.desktop_workspace_handoff",
        HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ID,
        "robotics.kinematics.desktop_workspace_entry",
        "desktop_workspace",
        "hala_robotics",
        "hala.robotics.kinematics.foundation",
        HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE,
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        HALA_ROBOTICS_KINEMATICS_ROUTE_PACKAGE_KINDS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ROUTE_PACKAGE_KINDS),
        HALA_ROBOTICS_KINEMATICS_ROUTE_REQUIRED_OBJECTS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ROUTE_REQUIRED_OBJECTS),
        HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_IDS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_IDS),
        HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFF_DIAGNOSTICS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFF_DIAGNOSTICS),
        true
    },
    {
        "robotics.kinematics.task_scheduler_handoff",
        HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ID,
        "robotics.kinematics.task_scheduler_entry",
        "task_scheduler",
        "hala_robotics",
        "hala.robotics.kinematics.foundation",
        HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE,
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        HALA_ROBOTICS_KINEMATICS_ROUTE_PACKAGE_KINDS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ROUTE_PACKAGE_KINDS),
        HALA_ROBOTICS_KINEMATICS_ROUTE_REQUIRED_OBJECTS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ROUTE_REQUIRED_OBJECTS),
        HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_IDS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_IDS),
        HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFF_DIAGNOSTICS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFF_DIAGNOSTICS),
        true
    },
    {
        "robotics.kinematics.project_engineering_space_handoff",
        HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ID,
        "robotics.kinematics.project_engineering_space_entry",
        "project_engineering_space",
        "hala_robotics",
        "hala.robotics.kinematics.foundation",
        HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE,
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        HALA_ROBOTICS_KINEMATICS_ROUTE_PACKAGE_KINDS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ROUTE_PACKAGE_KINDS),
        HALA_ROBOTICS_KINEMATICS_ROUTE_REQUIRED_OBJECTS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ROUTE_REQUIRED_OBJECTS),
        HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_IDS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_IDS),
        HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFF_DIAGNOSTICS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFF_DIAGNOSTICS),
        true
    }
};

static const hala_robotics_kinematics_alignment_entry_t HALA_ROBOTICS_KINEMATICS_SHARED_FOUNDATION_ALIGNMENT[] = {
    { "error_model", "runtime.error_model" },
    { "diagnostic_tags", "runtime.diagnostic_tags" },
    { "memory_pool", "memory.object_pool" },
    { "tensor_sparse_container", "array.tensor_sparse_container" },
    { "numeric_core", "numeric.special_function_core" }
};

static const hala_robotics_kinematics_alignment_entry_t HALA_ROBOTICS_KINEMATICS_REFERENCE_ALIGNMENT[] = {
    { "workflow_reference", "ROS 2 workflow" },
    { "capability_threshold", "MATLAB Robotics System Toolbox" },
    { "result_interpretation", "Isaac Sim" }
};

static const hala_robotics_kinematics_external_bridge_policy_t HALA_ROBOTICS_KINEMATICS_EXTERNAL_BRIDGE_POLICY = {
    "workflow_reference_only",
    "capability_threshold_only",
    "result_interpretation_only",
    "keep all public workflows, object packages, cache packages, and workspace routes on self-owned implementations",
    "desktop workspace, task scheduler, and project engineering space all ingest hala-owned packages without external bridge metadata"
};

static hala_robotics_kinematics_foundation_packet_t g_hala_robotics_kinematics_packet;
static bool g_hala_robotics_kinematics_packet_ready = false;

static const hala_robotics_kinematics_joint_type_t HALA_ROBOTICS_KINEMATICS_SAMPLE_2R_TYPES[] = {
    HALA_ROBOTICS_KINEMATICS_JOINT_REVOLUTE,
    HALA_ROBOTICS_KINEMATICS_JOINT_REVOLUTE
};

static const double HALA_ROBOTICS_KINEMATICS_SAMPLE_2R_ROWS[] = {
    1.0, 0.0, 0.0, 0.0, -M_PI, M_PI, 2.0, 4.0,
    1.0, 0.0, 0.0, 0.0, -M_PI, M_PI, 2.0, 4.0
};

static const char* const HALA_ROBOTICS_KINEMATICS_SAMPLE_2R_JOINT_NAMES[] = {
    "joint_shoulder",
    "joint_elbow"
};

static const char* const HALA_ROBOTICS_KINEMATICS_SAMPLE_2R_LINK_NAMES[] = {
    "link_upper",
    "link_forearm"
};

static const double HALA_ROBOTICS_KINEMATICS_SAMPLE_2R_HOME[] = {0.0, 0.0};

static const hala_robotics_kinematics_joint_type_t HALA_ROBOTICS_KINEMATICS_SAMPLE_3R_TYPES[] = {
    HALA_ROBOTICS_KINEMATICS_JOINT_REVOLUTE,
    HALA_ROBOTICS_KINEMATICS_JOINT_REVOLUTE,
    HALA_ROBOTICS_KINEMATICS_JOINT_REVOLUTE
};

static const double HALA_ROBOTICS_KINEMATICS_SAMPLE_3R_ROWS[] = {
    0.4, 0.0, 0.2, 0.0, -M_PI, M_PI, 1.5, 3.0,
    0.3, 0.0, 0.0, 0.0, -M_PI, M_PI, 1.5, 3.0,
    0.2, 0.0, 0.0, 0.0, -M_PI, M_PI, 1.5, 3.0
};

static const char* const HALA_ROBOTICS_KINEMATICS_SAMPLE_3R_JOINT_NAMES[] = {
    "joint_base",
    "joint_mid",
    "joint_tip"
};

static const char* const HALA_ROBOTICS_KINEMATICS_SAMPLE_3R_LINK_NAMES[] = {
    "link_base",
    "link_mid",
    "link_tip"
};

static const double HALA_ROBOTICS_KINEMATICS_SAMPLE_3R_HOME[] = {0.0, 0.0, 0.0};

static const hala_robotics_kinematics_joint_type_t HALA_ROBOTICS_KINEMATICS_SAMPLE_SENSOR_TYPES[] = {
    HALA_ROBOTICS_KINEMATICS_JOINT_REVOLUTE,
    HALA_ROBOTICS_KINEMATICS_JOINT_PRISMATIC
};

static const double HALA_ROBOTICS_KINEMATICS_SAMPLE_SENSOR_ROWS[] = {
    0.5, 0.0, 0.2, 0.0, -M_PI, M_PI, 1.0, 2.0,
    0.2, 0.0, 0.1, 0.0, 0.0, 0.5, 0.4, 0.8
};

static const char* const HALA_ROBOTICS_KINEMATICS_SAMPLE_SENSOR_JOINT_NAMES[] = {
    "joint_pan",
    "joint_lift"
};

static const char* const HALA_ROBOTICS_KINEMATICS_SAMPLE_SENSOR_LINK_NAMES[] = {
    "link_mount",
    "link_sensor"
};

static const double HALA_ROBOTICS_KINEMATICS_SAMPLE_SENSOR_HOME[] = {0.0, 0.1};

static const hala_robotics_kinematics_sample_spec_t HALA_ROBOTICS_KINEMATICS_SAMPLE_SPECS[] = {
    {
        "teaching_planar_2r",
        "TeachingPlanar2R",
        "world",
        "tool0",
        HALA_ROBOTICS_KINEMATICS_DH_STANDARD,
        HALA_ROBOTICS_KINEMATICS_SAMPLE_2R_TYPES,
        HALA_ROBOTICS_KINEMATICS_SAMPLE_2R_ROWS,
        HALA_ROBOTICS_KINEMATICS_SAMPLE_2R_JOINT_NAMES,
        HALA_ROBOTICS_KINEMATICS_SAMPLE_2R_LINK_NAMES,
        2,
        HALA_ROBOTICS_KINEMATICS_SAMPLE_2R_HOME
    },
    {
        "dynamics_replay_3r",
        "DynamicsReplay3R",
        "world",
        "tool0",
        HALA_ROBOTICS_KINEMATICS_DH_STANDARD,
        HALA_ROBOTICS_KINEMATICS_SAMPLE_3R_TYPES,
        HALA_ROBOTICS_KINEMATICS_SAMPLE_3R_ROWS,
        HALA_ROBOTICS_KINEMATICS_SAMPLE_3R_JOINT_NAMES,
        HALA_ROBOTICS_KINEMATICS_SAMPLE_3R_LINK_NAMES,
        3,
        HALA_ROBOTICS_KINEMATICS_SAMPLE_3R_HOME
    },
    {
        "sensor_mount_rp",
        "SensorMountRP",
        "world",
        "camera_optical",
        HALA_ROBOTICS_KINEMATICS_DH_STANDARD,
        HALA_ROBOTICS_KINEMATICS_SAMPLE_SENSOR_TYPES,
        HALA_ROBOTICS_KINEMATICS_SAMPLE_SENSOR_ROWS,
        HALA_ROBOTICS_KINEMATICS_SAMPLE_SENSOR_JOINT_NAMES,
        HALA_ROBOTICS_KINEMATICS_SAMPLE_SENSOR_LINK_NAMES,
        2,
        HALA_ROBOTICS_KINEMATICS_SAMPLE_SENSOR_HOME
    }
};

static const hala_robotics_kinematics_acceptance_case_t HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CASES[] = {
    {
        HALA_ROBOTICS_KINEMATICS_ABI_VERSION,
        HALA_ROBOTICS_KINEMATICS_SAMPLE_TEACHING,
        HALA_ROBOTICS_KINEMATICS_ASSET_RESULT_OBJECT_PACKAGE |
            HALA_ROBOTICS_KINEMATICS_ASSET_CACHE_PACKAGE |
            HALA_ROBOTICS_KINEMATICS_ASSET_SCENARIO_PACKAGE,
        HALA_ROBOTICS_KINEMATICS_FLOW_MODELING |
            HALA_ROBOTICS_KINEMATICS_FLOW_SENSOR_LOADING |
            HALA_ROBOTICS_KINEMATICS_FLOW_PLANNING_CONTROL,
        HALA_ROBOTICS_KINEMATICS_INTEGRATION_DESKTOP |
            HALA_ROBOTICS_KINEMATICS_INTEGRATION_SCHEDULER |
            HALA_ROBOTICS_KINEMATICS_INTEGRATION_WORKSPACE,
        "teaching_planar_2r",
        "robotics/task-results/teaching_planar_2r",
        "robotics_kinematics_teaching",
        2,
        { M_PI / 4.0, -M_PI / 4.0 },
        { 1.7071067811865475, 0.7071067811865476, 0.0 },
        { 1.0, 0.0, 0.0, 0.0 },
        1.0e-9,
        1.0e-9,
        0.19,
        2000.0
    },
    {
        HALA_ROBOTICS_KINEMATICS_ABI_VERSION,
        HALA_ROBOTICS_KINEMATICS_SAMPLE_DYNAMICS_REPLAY,
        HALA_ROBOTICS_KINEMATICS_ASSET_RESULT_OBJECT_PACKAGE |
            HALA_ROBOTICS_KINEMATICS_ASSET_CACHE_PACKAGE |
            HALA_ROBOTICS_KINEMATICS_ASSET_SCENARIO_PACKAGE,
        HALA_ROBOTICS_KINEMATICS_FLOW_MODELING |
            HALA_ROBOTICS_KINEMATICS_FLOW_SENSOR_LOADING |
            HALA_ROBOTICS_KINEMATICS_FLOW_PLANNING_CONTROL,
        HALA_ROBOTICS_KINEMATICS_INTEGRATION_DESKTOP |
            HALA_ROBOTICS_KINEMATICS_INTEGRATION_SCHEDULER |
            HALA_ROBOTICS_KINEMATICS_INTEGRATION_WORKSPACE,
        "dynamics_replay_3r",
        "robotics/task-results/dynamics_replay_3r",
        "robotics_kinematics_dynamics_replay",
        3,
        { 0.0, M_PI / 2.0, -M_PI / 2.0 },
        { 0.6, 0.3, 0.2 },
        { 1.0, 0.0, 0.0, 0.0 },
        1.0e-9,
        1.0e-9,
        0.10,
        2500.0
    },
    {
        HALA_ROBOTICS_KINEMATICS_ABI_VERSION,
        HALA_ROBOTICS_KINEMATICS_SAMPLE_SENSOR_LOADING,
        HALA_ROBOTICS_KINEMATICS_ASSET_RESULT_OBJECT_PACKAGE |
            HALA_ROBOTICS_KINEMATICS_ASSET_CACHE_PACKAGE |
            HALA_ROBOTICS_KINEMATICS_ASSET_SCENARIO_PACKAGE,
        HALA_ROBOTICS_KINEMATICS_FLOW_MODELING |
            HALA_ROBOTICS_KINEMATICS_FLOW_SENSOR_LOADING |
            HALA_ROBOTICS_KINEMATICS_FLOW_PLANNING_CONTROL,
        HALA_ROBOTICS_KINEMATICS_INTEGRATION_DESKTOP |
            HALA_ROBOTICS_KINEMATICS_INTEGRATION_SCHEDULER |
            HALA_ROBOTICS_KINEMATICS_INTEGRATION_WORKSPACE,
        "sensor_mount_rp",
        "robotics/task-results/sensor_mount_rp",
        "robotics_kinematics_sensor_mount",
        2,
        { M_PI / 2.0, 0.15 },
        { 0.0, 0.7, 0.45 },
        { 0.7071067811865476, 0.0, 0.0, 0.7071067811865476 },
        1.0e-9,
        1.0e-9,
        0.80,
        2000.0
    }
};

static const hala_robotics_kinematics_public_sample_inventory_t HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_INVENTORY[] = {
    {
        "robotics_kinematics_teaching_case_v1",
        "teaching_planar_2r",
        "robotics_kinematics_teaching",
        "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json",
        true,
        HALA_ROBOTICS_KINEMATICS_REFERENCE_SCOPE,
        HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS),
        "robotics/task-results/teaching_planar_2r",
        "robotics/planning-cache/teaching_planar_2r",
        "robotics/regression-samples/teaching_planar_2r"
    },
    {
        "robotics_kinematics_dynamics_case_v1",
        "dynamics_replay_3r",
        "robotics_kinematics_dynamics_replay",
        "rsrc/hala-robotics/freeze-stage/dynamics_replay_3r.json",
        true,
        HALA_ROBOTICS_KINEMATICS_REFERENCE_SCOPE,
        HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS),
        "robotics/task-results/dynamics_replay_3r",
        "robotics/planning-cache/dynamics_replay_3r",
        "robotics/regression-samples/dynamics_replay_3r"
    },
    {
        "robotics_kinematics_sensor_case_v1",
        "sensor_mount_rp",
        "robotics_kinematics_sensor_mount",
        "rsrc/hala-robotics/freeze-stage/sensor_mount_rp.json",
        true,
        HALA_ROBOTICS_KINEMATICS_REFERENCE_SCOPE,
        HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS),
        "robotics/task-results/sensor_mount_rp",
        "robotics/planning-cache/sensor_mount_rp",
        "robotics/regression-samples/sensor_mount_rp"
    }
};

static const hala_robotics_kinematics_foundation_packet_t HALA_ROBOTICS_KINEMATICS_PACKET = {
    .packet_id = HALA_ROBOTICS_KINEMATICS_PACKET_ID,
    .version_semantics = HALA_ROBOTICS_KINEMATICS_VERSION_SEMANTICS,
    .stage = HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE,
    .stage_manifest = {
        .abi_version = HALA_ROBOTICS_KINEMATICS_ABI_VERSION,
        .semantic_version = HALA_ROBOTICS_VERSION_PACK(1, 0, 0),
        .stage = HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE,
        .direct_service_mask = HALA_ROBOTICS_KINEMATICS_FLOW_MODELING |
                               HALA_ROBOTICS_KINEMATICS_FLOW_SENSOR_LOADING |
                               HALA_ROBOTICS_KINEMATICS_FLOW_PLANNING_CONTROL,
        .integration_mask = HALA_ROBOTICS_KINEMATICS_INTEGRATION_DESKTOP |
                            HALA_ROBOTICS_KINEMATICS_INTEGRATION_SCHEDULER |
                            HALA_ROBOTICS_KINEMATICS_INTEGRATION_WORKSPACE,
        .asset_mask = HALA_ROBOTICS_KINEMATICS_ASSET_RESULT_OBJECT_PACKAGE |
                      HALA_ROBOTICS_KINEMATICS_ASSET_CACHE_PACKAGE |
                      HALA_ROBOTICS_KINEMATICS_ASSET_SCENARIO_PACKAGE,
        .object_level = HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        .joint_table_level = HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        .pose_record_level = HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        .explain_report_level = HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        .acceptance_level = HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC,
        .inverse_kinematics_level = HALA_ROBOTICS_KINEMATICS_CAP_INTERNAL,
        .avx2_batch_level = HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION,
        .avx512_collision_level = HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION,
        .cuda_batch_level = HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION,
        .external_bridge_required = false,
        .reference_workflow = "ros2_workflow_reference",
        .bridge_scope = "workflow_references_and_thresholds_only",
        .replacement_plan = "self_hosted_formal_objects_and_samples",
        .exit_condition = "no_external_runtime_or_format_dependency",
    },
    .frozen_objects = HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS,
    .frozen_object_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS),
    .public_capabilities = HALA_ROBOTICS_KINEMATICS_PUBLIC_CAPABILITIES,
    .public_capability_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_PUBLIC_CAPABILITIES),
    .internal_validation_capabilities = HALA_ROBOTICS_KINEMATICS_INTERNAL_CAPABILITIES,
    .internal_validation_capability_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_INTERNAL_CAPABILITIES),
    .formal_objects = HALA_ROBOTICS_KINEMATICS_FORMAL_OBJECTS,
    .formal_object_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_FORMAL_OBJECTS),
    .formal_asset_packs = HALA_ROBOTICS_KINEMATICS_FORMAL_ASSET_PACKS,
    .formal_asset_pack_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_FORMAL_ASSET_PACKS),
    .workflows = HALA_ROBOTICS_KINEMATICS_WORKFLOWS,
    .workflow_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_WORKFLOWS),
    .acceptance_gates = HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_GATES,
    .acceptance_gate_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_GATES),
    .acceptance_cases = HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CASES,
    .acceptance_case_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CASES),
    .template_assets = HALA_ROBOTICS_KINEMATICS_TEMPLATE_ASSETS,
    .template_asset_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_TEMPLATE_ASSETS),
    .stage_deliverables = HALA_ROBOTICS_KINEMATICS_STAGE_DELIVERABLES,
    .stage_deliverable_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_STAGE_DELIVERABLES),
    .external_bridges = HALA_ROBOTICS_KINEMATICS_EXTERNAL_BRIDGES,
    .external_bridge_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_EXTERNAL_BRIDGES),
    .promotion_rules = HALA_ROBOTICS_KINEMATICS_PROMOTION_RULES,
    .promotion_rule_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_PROMOTION_RULES),
    .capability_contracts = HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACTS,
    .capability_contract_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACTS),
    .shared_foundation_reuse_points = HALA_ROBOTICS_KINEMATICS_SHARED_REUSE_POINTS,
    .shared_foundation_reuse_point_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_SHARED_REUSE_POINTS),
    .public_sample_contracts = HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS,
    .public_sample_contract_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS),
    .public_sample_inventory = HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_INVENTORY,
    .public_sample_inventory_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_INVENTORY),
    .workspace_entry_id = HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ID,
    .workspace_entry_routes = HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES,
    .workspace_entry_route_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES),
    .runtime_alignment = HALA_ROBOTICS_KINEMATICS_RUNTIME_ALIGNMENT,
    .runtime_alignment_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_RUNTIME_ALIGNMENT),
    .integration_targets = HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
    .integration_target_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS),
    .reference_profiles = HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILES,
    .reference_profile_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILES),
    .foundation_backflow_targets = HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGETS,
    .foundation_backflow_target_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGETS),
    .shared_foundation_alignment = HALA_ROBOTICS_KINEMATICS_SHARED_FOUNDATION_ALIGNMENT,
    .shared_foundation_alignment_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_SHARED_FOUNDATION_ALIGNMENT),
    .reference_alignment = HALA_ROBOTICS_KINEMATICS_REFERENCE_ALIGNMENT,
    .reference_alignment_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_REFERENCE_ALIGNMENT),
    .external_bridge_policy = {
        .ros2_scope = "workflow_reference_only",
        .matlab_scope = "capability_threshold_only",
        .isaac_sim_scope = "result_interpretation_only",
        .replacement_plan = "keep all public workflows, object packages, cache packages, and workspace routes on self-owned implementations",
        .exit_condition = "desktop workspace, task scheduler, and project engineering space all ingest hala-owned packages without external bridge metadata",
    },
    .result_interpretation = {
        .condition_metric_id = HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID,
        .condition_estimate_formula =
            "smallest_nonzero_singular_value_over_largest_singular_value_of_geometric_jacobian",
        .condition_estimate_min = 0.0,
        .condition_estimate_max = 1.0,
        .condition_low_warning_threshold = 0.12,
        .condition_estimate_note =
            "joint-limit margin remains a separate frozen metric and is not folded into condition_estimate",
    },
    .asset_paths = HALA_ROBOTICS_KINEMATICS_ASSET_PATHS,
    .asset_path_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ASSET_PATHS),
    .hardware_evaluation_lanes = HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANES,
    .hardware_evaluation_lane_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANES)
};

static size_t hala_robotics_kinematics_scalar_size(hala_scalar_type_t scalar_type) {
    switch (scalar_type) {
        case HALA_SCALAR_F64: return sizeof(double);
        case HALA_SCALAR_IDX32: return sizeof(int32_t);
        case HALA_SCALAR_U8: return sizeof(uint8_t);
        default: return 0u;
    }
}

static void hala_robotics_kinematics_dense_desc_init(
    hala_dense_desc_t* desc,
    void* data,
    hala_scalar_type_t scalar_type,
    int32_t ndim,
    const int64_t* shape)
{
    int32_t i;
    size_t elem_size;

    if (desc == NULL) {
        return;
    }

    memset(desc, 0, sizeof(*desc));
    elem_size = hala_robotics_kinematics_scalar_size(scalar_type);
    desc->data = data;
    desc->ndim = ndim;
    desc->scalar_type = scalar_type;
    desc->elem_size = (uint32_t)elem_size;
    desc->layout = HALA_LAYOUT_ROW_MAJOR;
    desc->device_kind = HALA_DEVICE_CPU;
    desc->device_id = -1;
    desc->flags = HALA_TFLAG_CONTIGUOUS | HALA_TFLAG_WRITEABLE;
    desc->numel = 1;

    for (i = 0; i < ndim; ++i) {
        desc->shape[i] = shape[i];
        desc->numel *= shape[i];
    }

    if (ndim > 0) {
        desc->strides[ndim - 1] = (int64_t)elem_size;
        for (i = ndim - 2; i >= 0; --i) {
            desc->strides[i] = desc->strides[i + 1] * desc->shape[i + 1];
        }
    }
}

static void* hala_robotics_kinematics_pool_alloc(hala_obj_pool_t* pool, size_t size) {
    void* ptr;
    if (pool != NULL) {
        ptr = hala_obj_pool_alloc(pool);
        if (ptr != NULL) {
            memset(ptr, 0, size);
        }
        return ptr;
    }
    return hala_calloc(1u, size);
}

static void hala_robotics_kinematics_pool_free(hala_obj_pool_t* pool, void* ptr) {
    if (ptr == NULL) {
        return;
    }
    if (pool != NULL) {
        hala_obj_pool_free(pool, ptr);
        return;
    }
    hala_free(ptr);
}

static void hala_robotics_kinematics_copy_bounded(char* dst, size_t cap, const char* src) {
    size_t index;

    if (dst == NULL || cap == 0u) {
        return;
    }

    memset(dst, 0, cap);
    if (src == NULL) {
        return;
    }

    for (index = 0u; index + 1u < cap && src[index] != '\0'; ++index) {
        dst[index] = src[index];
    }
    dst[index] = '\0';
}

static void hala_robotics_kinematics_label_copy(uint8_t* base, int32_t row, const char* text) {
    uint8_t* dst;

    if (base == NULL) {
        return;
    }

    dst = base + ((size_t)row * HALA_ROBOTICS_KINEMATICS_LABEL_CAP);
    hala_robotics_kinematics_copy_bounded(
        (char*)dst,
        HALA_ROBOTICS_KINEMATICS_LABEL_CAP,
        text);
}

static void hala_robotics_kinematics_string_copy(char* dst, size_t cap, const char* src) {
    hala_robotics_kinematics_copy_bounded(dst, cap, src);
}

static bool hala_robotics_kinematics_string_has_text(const char* text) {
    return text != NULL && text[0] != '\0';
}

static const char* hala_robotics_kinematics_public_template_name_fallback(const char* object_id)
{
    if (object_id != NULL) {
        if (strstr(object_id, "teaching") != NULL) {
            return "robotics_kinematics_teaching";
        }
        if (strstr(object_id, "sensor") != NULL) {
            return "robotics_kinematics_sensor_mount";
        }
    }
    return "robotics_kinematics_dynamics_replay";
}

static const char* hala_robotics_kinematics_public_template_name_for_object(const char* object_id)
{
    size_t limit = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_SAMPLE_SPECS);
    size_t index;

    if (limit > HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CASES)) {
        limit = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CASES);
    }
    if (!hala_robotics_kinematics_string_has_text(object_id)) {
        return hala_robotics_kinematics_public_template_name_fallback(object_id);
    }

    for (index = 0u; index < limit; ++index) {
        const char* sample_object_id = HALA_ROBOTICS_KINEMATICS_SAMPLE_SPECS[index].object_id;
        const char* case_name = HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CASES[index].case_name;
        const char* template_name = HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CASES[index].explanation_template;

        if (!hala_robotics_kinematics_string_has_text(template_name)) {
            continue;
        }
        if ((sample_object_id != NULL && strcmp(sample_object_id, object_id) == 0) ||
            (case_name != NULL && strcmp(case_name, object_id) == 0)) {
            return template_name;
        }
    }

    return hala_robotics_kinematics_public_template_name_fallback(object_id);
}

static bool hala_robotics_kinematics_value_is_finite(double value) {
    return isfinite(value) != 0;
}

static void hala_robotics_kinematics_tag_copy(
    char dst[HALA_ROBOTICS_KINEMATICS_LABEL_CAP],
    const char* src)
{
    hala_robotics_kinematics_string_copy(dst, HALA_ROBOTICS_KINEMATICS_LABEL_CAP, src);
}

static void hala_robotics_kinematics_tag_push(
    char tags[][HALA_ROBOTICS_KINEMATICS_LABEL_CAP],
    int32_t* count,
    int32_t capacity,
    const char* tag)
{
    int32_t i;

    if (tags == NULL || count == NULL || capacity <= 0 || !hala_robotics_kinematics_string_has_text(tag)) {
        return;
    }

    for (i = 0; i < *count; ++i) {
        if (strncmp(tags[i], tag, HALA_ROBOTICS_KINEMATICS_LABEL_CAP) == 0) {
            return;
        }
    }

    if (*count >= capacity) {
        return;
    }

    hala_robotics_kinematics_tag_copy(tags[*count], tag);
    *count += 1;
}

static double hala_robotics_kinematics_clamp(double value, double lo, double hi) {
    if (value < lo) {
        return lo;
    }
    if (value > hi) {
        return hi;
    }
    return value;
}

static double hala_robotics_kinematics_vec3_norm(const double v[3]) {
    return sqrt((v[0] * v[0]) + (v[1] * v[1]) + (v[2] * v[2]));
}

static double hala_robotics_kinematics_vec6_norm(const double v[6]) {
    return sqrt((v[0] * v[0]) +
                (v[1] * v[1]) +
                (v[2] * v[2]) +
                (v[3] * v[3]) +
                (v[4] * v[4]) +
                (v[5] * v[5]));
}

static void hala_robotics_kinematics_vec3_sub(double out[3], const double lhs[3], const double rhs[3]) {
    out[0] = lhs[0] - rhs[0];
    out[1] = lhs[1] - rhs[1];
    out[2] = lhs[2] - rhs[2];
}

static void hala_robotics_kinematics_vec3_cross(double out[3], const double lhs[3], const double rhs[3]) {
    out[0] = (lhs[1] * rhs[2]) - (lhs[2] * rhs[1]);
    out[1] = (lhs[2] * rhs[0]) - (lhs[0] * rhs[2]);
    out[2] = (lhs[0] * rhs[1]) - (lhs[1] * rhs[0]);
}

static void hala_robotics_kinematics_mat4_identity(double out[16]) {
    memset(out, 0, 16u * sizeof(double));
    out[0] = 1.0;
    out[5] = 1.0;
    out[10] = 1.0;
    out[15] = 1.0;
}

static void hala_robotics_kinematics_mat4_copy(double dst[16], const double src[16]) {
    memcpy(dst, src, 16u * sizeof(double));
}

static void hala_robotics_kinematics_mat4_mul(double out[16], const double a[16], const double b[16]) {
    int32_t i;
    int32_t j;
    int32_t k;
    double tmp[16];

    for (i = 0; i < 4; ++i) {
        for (j = 0; j < 4; ++j) {
            double value = 0.0;
            for (k = 0; k < 4; ++k) {
                value += a[(i * 4) + k] * b[(k * 4) + j];
            }
            tmp[(i * 4) + j] = value;
        }
    }

    memcpy(out, tmp, sizeof(tmp));
}

static void hala_robotics_kinematics_joint_transform_standard(
    double out[16],
    double a,
    double alpha,
    double d,
    double theta)
{
    const double ct = cos(theta);
    const double st = sin(theta);
    const double ca = cos(alpha);
    const double sa = sin(alpha);

    out[0] = ct;
    out[1] = -st * ca;
    out[2] = st * sa;
    out[3] = a * ct;

    out[4] = st;
    out[5] = ct * ca;
    out[6] = -ct * sa;
    out[7] = a * st;

    out[8] = 0.0;
    out[9] = sa;
    out[10] = ca;
    out[11] = d;

    out[12] = 0.0;
    out[13] = 0.0;
    out[14] = 0.0;
    out[15] = 1.0;
}

static void hala_robotics_kinematics_joint_transform_modified(
    double out[16],
    double a,
    double alpha,
    double d,
    double theta)
{
    const double ct = cos(theta);
    const double st = sin(theta);
    const double ca = cos(alpha);
    const double sa = sin(alpha);

    out[0] = ct;
    out[1] = -st;
    out[2] = 0.0;
    out[3] = a;

    out[4] = st * ca;
    out[5] = ct * ca;
    out[6] = -sa;
    out[7] = -sa * d;

    out[8] = st * sa;
    out[9] = ct * sa;
    out[10] = ca;
    out[11] = ca * d;

    out[12] = 0.0;
    out[13] = 0.0;
    out[14] = 0.0;
    out[15] = 1.0;
}

static void hala_robotics_kinematics_transform_to_quaternion(const double transform[16], double out_quaternion[4]) {
    const double trace = transform[0] + transform[5] + transform[10];

    if (trace > 0.0) {
        const double s = sqrt(trace + 1.0) * 2.0;
        out_quaternion[0] = 0.25 * s;
        out_quaternion[1] = (transform[9] - transform[6]) / s;
        out_quaternion[2] = (transform[2] - transform[8]) / s;
        out_quaternion[3] = (transform[4] - transform[1]) / s;
    } else if (transform[0] > transform[5] && transform[0] > transform[10]) {
        const double s = sqrt(1.0 + transform[0] - transform[5] - transform[10]) * 2.0;
        out_quaternion[0] = (transform[9] - transform[6]) / s;
        out_quaternion[1] = 0.25 * s;
        out_quaternion[2] = (transform[1] + transform[4]) / s;
        out_quaternion[3] = (transform[2] + transform[8]) / s;
    } else if (transform[5] > transform[10]) {
        const double s = sqrt(1.0 + transform[5] - transform[0] - transform[10]) * 2.0;
        out_quaternion[0] = (transform[2] - transform[8]) / s;
        out_quaternion[1] = (transform[1] + transform[4]) / s;
        out_quaternion[2] = 0.25 * s;
        out_quaternion[3] = (transform[6] + transform[9]) / s;
    } else {
        const double s = sqrt(1.0 + transform[10] - transform[0] - transform[5]) * 2.0;
        out_quaternion[0] = (transform[4] - transform[1]) / s;
        out_quaternion[1] = (transform[2] + transform[8]) / s;
        out_quaternion[2] = (transform[6] + transform[9]) / s;
        out_quaternion[3] = 0.25 * s;
    }

    {
        const double norm = sqrt((out_quaternion[0] * out_quaternion[0]) +
                                 (out_quaternion[1] * out_quaternion[1]) +
                                 (out_quaternion[2] * out_quaternion[2]) +
                                 (out_quaternion[3] * out_quaternion[3]));
        if (norm > 0.0) {
            out_quaternion[0] /= norm;
            out_quaternion[1] /= norm;
            out_quaternion[2] /= norm;
            out_quaternion[3] /= norm;
        }
    }
}

static double hala_robotics_kinematics_rotation_drift(const double transform[16]) {
    double c0[3];
    double c1[3];
    double c2[3];
    double drift;

    c0[0] = transform[0];
    c0[1] = transform[4];
    c0[2] = transform[8];

    c1[0] = transform[1];
    c1[1] = transform[5];
    c1[2] = transform[9];

    c2[0] = transform[2];
    c2[1] = transform[6];
    c2[2] = transform[10];

    drift = fabs((c0[0] * c0[0]) + (c0[1] * c0[1]) + (c0[2] * c0[2]) - 1.0);
    drift += fabs((c1[0] * c1[0]) + (c1[1] * c1[1]) + (c1[2] * c1[2]) - 1.0);
    drift += fabs((c2[0] * c2[0]) + (c2[1] * c2[1]) + (c2[2] * c2[2]) - 1.0);
    drift += fabs((c0[0] * c1[0]) + (c0[1] * c1[1]) + (c0[2] * c1[2]));
    drift += fabs((c0[0] * c2[0]) + (c0[1] * c2[1]) + (c0[2] * c2[2]));
    drift += fabs((c1[0] * c2[0]) + (c1[1] * c2[1]) + (c1[2] * c2[2]));
    return drift;
}

static double hala_robotics_kinematics_joint_limit_margin(
    const hala_robotics_kinematics_joint_table_t* table,
    const double* joint_values)
{
    int32_t joint_index;
    double best_margin = 1.0e300;

    if (table == NULL || joint_values == NULL) {
        return -1.0;
    }

    for (joint_index = 0; joint_index < table->joint_count; ++joint_index) {
        const double lower = table->numeric_data[(joint_index * HALA_ROBOTICS_KINEMATICS_JOINT_NUMERIC_COLS) +
                                                 HALA_ROBOTICS_KINEMATICS_JOINT_COL_LOWER_LIMIT];
        const double upper = table->numeric_data[(joint_index * HALA_ROBOTICS_KINEMATICS_JOINT_NUMERIC_COLS) +
                                                 HALA_ROBOTICS_KINEMATICS_JOINT_COL_UPPER_LIMIT];
        const double value = joint_values[joint_index];
        const double margin = HALA_MIN(value - lower, upper - value);

        if (margin < best_margin) {
            best_margin = margin;
        }
    }

    return best_margin;
}

static double hala_robotics_kinematics_quaternion_error(const double lhs[4], const double rhs[4]) {
    double dot = fabs((lhs[0] * rhs[0]) +
                      (lhs[1] * rhs[1]) +
                      (lhs[2] * rhs[2]) +
                      (lhs[3] * rhs[3]));

    dot = hala_robotics_kinematics_clamp(dot, -1.0, 1.0);
    return 2.0 * acos(dot);
}

static void hala_robotics_kinematics_pose_error(
    const double target[16],
    const double current[16],
    double out_position_error[3],
    double out_orientation_error[3])
{
    double rotation_error[9];
    double trace_value;
    double angle;

    out_position_error[0] = target[3] - current[3];
    out_position_error[1] = target[7] - current[7];
    out_position_error[2] = target[11] - current[11];

    rotation_error[0] = (target[0] * current[0]) + (target[1] * current[1]) + (target[2] * current[2]);
    rotation_error[1] = (target[0] * current[4]) + (target[1] * current[5]) + (target[2] * current[6]);
    rotation_error[2] = (target[0] * current[8]) + (target[1] * current[9]) + (target[2] * current[10]);
    rotation_error[3] = (target[4] * current[0]) + (target[5] * current[1]) + (target[6] * current[2]);
    rotation_error[4] = (target[4] * current[4]) + (target[5] * current[5]) + (target[6] * current[6]);
    rotation_error[5] = (target[4] * current[8]) + (target[5] * current[9]) + (target[6] * current[10]);
    rotation_error[6] = (target[8] * current[0]) + (target[9] * current[1]) + (target[10] * current[2]);
    rotation_error[7] = (target[8] * current[4]) + (target[9] * current[5]) + (target[10] * current[6]);
    rotation_error[8] = (target[8] * current[8]) + (target[9] * current[9]) + (target[10] * current[10]);

    trace_value = rotation_error[0] + rotation_error[4] + rotation_error[8];
    angle = acos(hala_robotics_kinematics_clamp((trace_value - 1.0) * 0.5, -1.0, 1.0));
    if (angle < 1.0e-8) {
        out_orientation_error[0] = 0.0;
        out_orientation_error[1] = 0.0;
        out_orientation_error[2] = 0.0;
    } else if (fabs(angle - M_PI) < 1.0e-6) {
        double basis[9];
        double column_norms[3];
        int32_t axis_index = 0;
        double axis_norm;

        basis[0] = rotation_error[0] + 1.0;
        basis[1] = rotation_error[1];
        basis[2] = rotation_error[2];
        basis[3] = rotation_error[3];
        basis[4] = rotation_error[4] + 1.0;
        basis[5] = rotation_error[5];
        basis[6] = rotation_error[6];
        basis[7] = rotation_error[7];
        basis[8] = rotation_error[8] + 1.0;

        column_norms[0] = sqrt((basis[0] * basis[0]) + (basis[3] * basis[3]) + (basis[6] * basis[6]));
        column_norms[1] = sqrt((basis[1] * basis[1]) + (basis[4] * basis[4]) + (basis[7] * basis[7]));
        column_norms[2] = sqrt((basis[2] * basis[2]) + (basis[5] * basis[5]) + (basis[8] * basis[8]));
        if (column_norms[1] > column_norms[axis_index]) {
            axis_index = 1;
        }
        if (column_norms[2] > column_norms[axis_index]) {
            axis_index = 2;
        }

        out_orientation_error[0] = basis[axis_index];
        out_orientation_error[1] = basis[3 + axis_index];
        out_orientation_error[2] = basis[6 + axis_index];
        axis_norm = hala_robotics_kinematics_vec3_norm(out_orientation_error);
        if (axis_norm > 1.0e-12) {
            out_orientation_error[0] = (angle * out_orientation_error[0]) / axis_norm;
            out_orientation_error[1] = (angle * out_orientation_error[1]) / axis_norm;
            out_orientation_error[2] = (angle * out_orientation_error[2]) / axis_norm;
        } else {
            out_orientation_error[0] = 0.0;
            out_orientation_error[1] = 0.0;
            out_orientation_error[2] = 0.0;
        }
    } else {
        const double scale = angle / (2.0 * sin(angle));
        out_orientation_error[0] = scale * (rotation_error[7] - rotation_error[5]);
        out_orientation_error[1] = scale * (rotation_error[2] - rotation_error[6]);
        out_orientation_error[2] = scale * (rotation_error[3] - rotation_error[1]);
    }
}

static bool hala_robotics_kinematics_transform_is_valid(const double transform[16]) {
    int32_t index;

    if (transform == NULL) {
        return false;
    }

    for (index = 0; index < 16; ++index) {
        if (!hala_robotics_kinematics_value_is_finite(transform[index])) {
            return false;
        }
    }

    if (fabs(transform[12]) > 1.0e-9 ||
        fabs(transform[13]) > 1.0e-9 ||
        fabs(transform[14]) > 1.0e-9 ||
        fabs(transform[15] - 1.0) > 1.0e-9) {
        return false;
    }

    return hala_robotics_kinematics_rotation_drift(transform) <= 1.0e-6;
}

static void hala_robotics_kinematics_joint_values_project_to_limits(
    const hala_robotics_kinematics_joint_table_t* table,
    double* joint_values)
{
    int32_t joint_index;

    if (table == NULL || joint_values == NULL) {
        return;
    }

    for (joint_index = 0; joint_index < table->joint_count; ++joint_index) {
        const size_t base = (size_t)joint_index * HALA_ROBOTICS_KINEMATICS_JOINT_NUMERIC_COLS;
        const double lower = table->numeric_data[base + HALA_ROBOTICS_KINEMATICS_JOINT_COL_LOWER_LIMIT];
        const double upper = table->numeric_data[base + HALA_ROBOTICS_KINEMATICS_JOINT_COL_UPPER_LIMIT];
        joint_values[joint_index] = hala_robotics_kinematics_clamp(joint_values[joint_index], lower, upper);
    }
}

static bool hala_robotics_kinematics_solve_linear_system(
    const double matrix[6][6],
    const double rhs[6],
    int32_t dimension,
    double out_solution[6])
{
    double augmented[6][7];
    int32_t pivot;
    int32_t row;
    int32_t col;

    if (dimension <= 0 || dimension > 6) {
        return false;
    }

    for (row = 0; row < dimension; ++row) {
        for (col = 0; col < dimension; ++col) {
            augmented[row][col] = matrix[row][col];
        }
        augmented[row][dimension] = rhs[row];
    }

    for (pivot = 0; pivot < dimension; ++pivot) {
        int32_t best_row = pivot;
        double best_magnitude = fabs(augmented[pivot][pivot]);

        for (row = pivot + 1; row < dimension; ++row) {
            const double magnitude = fabs(augmented[row][pivot]);
            if (magnitude > best_magnitude) {
                best_magnitude = magnitude;
                best_row = row;
            }
        }

        if (best_magnitude < 1.0e-15) {
            return false;
        }

        if (best_row != pivot) {
            for (col = pivot; col <= dimension; ++col) {
                const double tmp = augmented[pivot][col];
                augmented[pivot][col] = augmented[best_row][col];
                augmented[best_row][col] = tmp;
            }
        }

        {
            const double pivot_value = augmented[pivot][pivot];
            for (col = pivot; col <= dimension; ++col) {
                augmented[pivot][col] /= pivot_value;
            }
        }

        for (row = 0; row < dimension; ++row) {
            if (row != pivot) {
                const double factor = augmented[row][pivot];
                if (fabs(factor) > 0.0) {
                    for (col = pivot; col <= dimension; ++col) {
                        augmented[row][col] -= factor * augmented[pivot][col];
                    }
                }
            }
        }
    }

    for (row = 0; row < dimension; ++row) {
        out_solution[row] = augmented[row][dimension];
    }
    for (; row < 6; ++row) {
        out_solution[row] = 0.0;
    }
    return true;
}

static void hala_robotics_kinematics_symmetric_eigenvalues6(const double input[6][6], double out_values[6]) {
    double matrix[6][6];
    int32_t i;
    int32_t j;
    int32_t iter;

    for (i = 0; i < 6; ++i) {
        for (j = 0; j < 6; ++j) {
            matrix[i][j] = input[i][j];
        }
    }

    for (iter = 0; iter < 64; ++iter) {
        int32_t p = 0;
        int32_t q = 1;
        double max_offdiag = fabs(matrix[p][q]);

        for (i = 0; i < 6; ++i) {
            for (j = i + 1; j < 6; ++j) {
                double magnitude = fabs(matrix[i][j]);
                if (magnitude > max_offdiag) {
                    max_offdiag = magnitude;
                    p = i;
                    q = j;
                }
            }
        }

        if (max_offdiag < 1.0e-12) {
            break;
        }

        {
            const double app = matrix[p][p];
            const double aqq = matrix[q][q];
            const double apq = matrix[p][q];
            const double tau = (aqq - app) / (2.0 * apq);
            const double t = (tau >= 0.0 ? 1.0 : -1.0) / (fabs(tau) + sqrt(1.0 + (tau * tau)));
            const double c = 1.0 / sqrt(1.0 + (t * t));
            const double s = t * c;

            for (i = 0; i < 6; ++i) {
                if (i != p && i != q) {
                    const double aip = matrix[i][p];
                    const double aiq = matrix[i][q];
                    matrix[i][p] = (c * aip) - (s * aiq);
                    matrix[p][i] = matrix[i][p];
                    matrix[i][q] = (s * aip) + (c * aiq);
                    matrix[q][i] = matrix[i][q];
                }
            }

            matrix[p][p] = app - (t * apq);
            matrix[q][q] = aqq + (t * apq);
            matrix[p][q] = 0.0;
            matrix[q][p] = 0.0;
        }
    }

    for (i = 0; i < 6; ++i) {
        out_values[i] = matrix[i][i];
    }
}

static hala_status_t hala_robotics_kinematics_geometric_jacobian(
    const hala_robotics_kinematics_object_t* object_handle,
    const double* joint_values,
    double out_jacobian[6][HALA_ROBOTICS_KINEMATICS_MAX_JOINTS],
    double out_transform[16])
{
    const hala_robotics_kinematics_joint_table_t* table;
    double cumulative[16];
    double local[16];
    double origins[HALA_ROBOTICS_KINEMATICS_MAX_JOINTS][3];
    double axes[HALA_ROBOTICS_KINEMATICS_MAX_JOINTS][3];
    double end_position[3];
    int32_t joint_index;

    if (object_handle == NULL || object_handle->joint_table == NULL || joint_values == NULL || out_jacobian == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    table = object_handle->joint_table;
    if (table->joint_count <= 0 || table->joint_count > HALA_ROBOTICS_KINEMATICS_MAX_JOINTS) {
        return HALA_ERR_SHAPE;
    }

    memset(out_jacobian, 0, sizeof(double) * 6u * HALA_ROBOTICS_KINEMATICS_MAX_JOINTS);
    hala_robotics_kinematics_mat4_identity(cumulative);

    for (joint_index = 0; joint_index < table->joint_count; ++joint_index) {
        const size_t base = (size_t)joint_index * HALA_ROBOTICS_KINEMATICS_JOINT_NUMERIC_COLS;
        const double a = table->numeric_data[base + HALA_ROBOTICS_KINEMATICS_JOINT_COL_A];
        const double alpha = table->numeric_data[base + HALA_ROBOTICS_KINEMATICS_JOINT_COL_ALPHA];
        const double d0 = table->numeric_data[base + HALA_ROBOTICS_KINEMATICS_JOINT_COL_D];
        const double theta_offset = table->numeric_data[base + HALA_ROBOTICS_KINEMATICS_JOINT_COL_THETA_OFFSET];
        double d = d0;
        double theta = theta_offset;

        if (!hala_robotics_kinematics_value_is_finite(joint_values[joint_index])) {
            return HALA_ERR_INVALID_ARG;
        }

        origins[joint_index][0] = cumulative[3];
        origins[joint_index][1] = cumulative[7];
        origins[joint_index][2] = cumulative[11];
        axes[joint_index][0] = cumulative[2];
        axes[joint_index][1] = cumulative[6];
        axes[joint_index][2] = cumulative[10];

        if (table->joint_type_data[joint_index] == HALA_ROBOTICS_KINEMATICS_JOINT_REVOLUTE) {
            theta += joint_values[joint_index];
        } else {
            d += joint_values[joint_index];
        }

        if (table->convention == HALA_ROBOTICS_KINEMATICS_DH_MODIFIED) {
            hala_robotics_kinematics_joint_transform_modified(local, a, alpha, d, theta);
        } else {
            hala_robotics_kinematics_joint_transform_standard(local, a, alpha, d, theta);
        }
        hala_robotics_kinematics_mat4_mul(cumulative, cumulative, local);
    }

    end_position[0] = cumulative[3];
    end_position[1] = cumulative[7];
    end_position[2] = cumulative[11];

    for (joint_index = 0; joint_index < table->joint_count; ++joint_index) {
        if (table->joint_type_data[joint_index] == HALA_ROBOTICS_KINEMATICS_JOINT_REVOLUTE) {
            double delta[3];
            double linear_component[3];

            hala_robotics_kinematics_vec3_sub(delta, end_position, origins[joint_index]);
            hala_robotics_kinematics_vec3_cross(linear_component, axes[joint_index], delta);
            out_jacobian[0][joint_index] = linear_component[0];
            out_jacobian[1][joint_index] = linear_component[1];
            out_jacobian[2][joint_index] = linear_component[2];
            out_jacobian[3][joint_index] = axes[joint_index][0];
            out_jacobian[4][joint_index] = axes[joint_index][1];
            out_jacobian[5][joint_index] = axes[joint_index][2];
        } else {
            out_jacobian[0][joint_index] = axes[joint_index][0];
            out_jacobian[1][joint_index] = axes[joint_index][1];
            out_jacobian[2][joint_index] = axes[joint_index][2];
            out_jacobian[3][joint_index] = 0.0;
            out_jacobian[4][joint_index] = 0.0;
            out_jacobian[5][joint_index] = 0.0;
        }
    }

    if (out_transform != NULL) {
        hala_robotics_kinematics_mat4_copy(out_transform, cumulative);
    }
    return HALA_OK;
}

static double hala_robotics_kinematics_condition_estimate_internal(
    const hala_robotics_kinematics_object_t* object_handle,
    const double* joint_values)
{
    const hala_robotics_kinematics_joint_table_t* table;
    double jacobian[6][HALA_ROBOTICS_KINEMATICS_MAX_JOINTS];
    double gram[6][6];
    double eigenvalues[6];
    double max_eigenvalue = 0.0;
    double min_eigenvalue = 1.0e300;
    double tolerance;
    hala_status_t status;
    int32_t joint_index;
    int32_t row;
    int32_t col;

    if (object_handle == NULL || object_handle->joint_table == NULL || joint_values == NULL) {
        return 0.0;
    }

    table = object_handle->joint_table;
    if (table->joint_count <= 0 || table->joint_count > HALA_ROBOTICS_KINEMATICS_MAX_JOINTS) {
        return 0.0;
    }

    memset(gram, 0, sizeof(gram));
    status = hala_robotics_kinematics_geometric_jacobian(object_handle, joint_values, jacobian, NULL);
    if (status != HALA_OK) {
        return 0.0;
    }

    for (joint_index = 0; joint_index < table->joint_count; ++joint_index) {
        for (row = 0; row < 6; ++row) {
            for (col = 0; col < 6; ++col) {
                gram[row][col] += jacobian[row][joint_index] * jacobian[col][joint_index];
            }
        }
    }

    hala_robotics_kinematics_symmetric_eigenvalues6(gram, eigenvalues);
    for (row = 0; row < 6; ++row) {
        const double eigenvalue = eigenvalues[row] > 0.0 ? eigenvalues[row] : 0.0;
        if (eigenvalue > max_eigenvalue) {
            max_eigenvalue = eigenvalue;
        }
    }

    if (max_eigenvalue <= 1.0e-18) {
        return 0.0;
    }

    tolerance = HALA_MAX(max_eigenvalue * 1.0e-12, 1.0e-18);
    for (row = 0; row < 6; ++row) {
        const double eigenvalue = eigenvalues[row] > 0.0 ? eigenvalues[row] : 0.0;
        if (eigenvalue > tolerance && eigenvalue < min_eigenvalue) {
            min_eigenvalue = eigenvalue;
        }
    }

    if (min_eigenvalue == 1.0e300) {
        return 0.0;
    }

    return hala_robotics_kinematics_clamp(sqrt(min_eigenvalue / max_eigenvalue), 0.0, 1.0);
}

static hala_status_t hala_robotics_kinematics_forward_internal(
    hala_robotics_kinematics_object_t* object_handle,
    const double* joint_values,
    double out_transform[16])
{
    int32_t joint_index;
    double current[16];
    double local[16];
    hala_robotics_kinematics_joint_table_t* table;

    if (object_handle == NULL || joint_values == NULL || out_transform == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    table = object_handle->joint_table;
    if (table == NULL) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_STATE);
    }

    hala_robotics_kinematics_mat4_identity(current);
    if (object_handle->transform_cache != NULL) {
        hala_robotics_kinematics_mat4_identity(object_handle->transform_cache);
    }

    for (joint_index = 0; joint_index < table->joint_count; ++joint_index) {
        const double* row = table->numeric_data + ((size_t)joint_index * HALA_ROBOTICS_KINEMATICS_JOINT_NUMERIC_COLS);
        const double a = row[HALA_ROBOTICS_KINEMATICS_JOINT_COL_A];
        const double alpha = row[HALA_ROBOTICS_KINEMATICS_JOINT_COL_ALPHA];
        double d = row[HALA_ROBOTICS_KINEMATICS_JOINT_COL_D];
        double theta = row[HALA_ROBOTICS_KINEMATICS_JOINT_COL_THETA_OFFSET];

        if (!hala_robotics_kinematics_value_is_finite(joint_values[joint_index])) {
            return HALA_ERR_INVALID_ARG;
        }

        if (table->joint_type_data[joint_index] == HALA_ROBOTICS_KINEMATICS_JOINT_REVOLUTE) {
            theta += joint_values[joint_index];
        } else {
            d += joint_values[joint_index];
        }

        if (table->convention == HALA_ROBOTICS_KINEMATICS_DH_STANDARD) {
            hala_robotics_kinematics_joint_transform_standard(local, a, alpha, d, theta);
        } else {
            hala_robotics_kinematics_joint_transform_modified(local, a, alpha, d, theta);
        }

        hala_robotics_kinematics_mat4_mul(current, current, local);
        if (object_handle->transform_cache != NULL) {
            hala_robotics_kinematics_mat4_copy(object_handle->transform_cache + ((size_t)(joint_index + 1) * 16u), current);
        }
    }

    hala_robotics_kinematics_mat4_copy(out_transform, current);
    return HALA_OK;
}

static hala_status_t hala_robotics_kinematics_inverse_residual_eval(
    hala_robotics_kinematics_object_t* object_handle,
    const double target_transform[16],
    const double* joint_values,
    double out_error[6],
    double* out_position_error,
    double* out_orientation_error,
    double* out_condition_estimate,
    double* out_min_limit_margin)
{
    hala_status_t status;
    double current_transform[16];
    double position_error[3];
    double orientation_error[3];

    if (object_handle == NULL || target_transform == NULL || joint_values == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_robotics_kinematics_forward_internal(object_handle, joint_values, current_transform);
    if (status != HALA_OK) {
        return status;
    }

    hala_robotics_kinematics_pose_error(target_transform, current_transform, position_error, orientation_error);

    if (out_error != NULL) {
        out_error[0] = position_error[0];
        out_error[1] = position_error[1];
        out_error[2] = position_error[2];
        out_error[3] = orientation_error[0];
        out_error[4] = orientation_error[1];
        out_error[5] = orientation_error[2];
    }
    if (out_position_error != NULL) {
        *out_position_error = hala_robotics_kinematics_vec3_norm(position_error);
    }
    if (out_orientation_error != NULL) {
        *out_orientation_error = hala_robotics_kinematics_vec3_norm(orientation_error);
    }
    if (out_condition_estimate != NULL) {
        *out_condition_estimate = hala_robotics_kinematics_condition_estimate_internal(object_handle, joint_values);
    }
    if (out_min_limit_margin != NULL) {
        *out_min_limit_margin = hala_robotics_kinematics_joint_limit_margin(object_handle->joint_table, joint_values);
    }

    return HALA_OK;
}

void hala_robotics_kinematics_workspace_default(hala_robotics_kinematics_workspace_t* workspace) {
    if (workspace == NULL) {
        return;
    }
    memset(workspace, 0, sizeof(*workspace));
}

hala_obj_pool_config_t hala_robotics_kinematics_object_pool_config(void) {
    hala_obj_pool_config_t config;
    memset(&config, 0, sizeof(config));
    config.object_size = sizeof(hala_robotics_kinematics_object_t);
    config.alignment = HALA_ALIGNMENT;
    config.slab_capacity = 32;
    config.max_slabs = 0;
    config.zero_on_alloc = true;
    config.name = "hala_robotics_kinematics_object";
    return config;
}

hala_obj_pool_config_t hala_robotics_kinematics_joint_table_pool_config(void) {
    hala_obj_pool_config_t config;
    memset(&config, 0, sizeof(config));
    config.object_size = sizeof(hala_robotics_kinematics_joint_table_t);
    config.alignment = HALA_ALIGNMENT;
    config.slab_capacity = 32;
    config.max_slabs = 0;
    config.zero_on_alloc = true;
    config.name = "hala_robotics_kinematics_joint_table";
    return config;
}

hala_page_pool_config_t hala_robotics_kinematics_cache_page_pool_config(void) {
    hala_page_pool_config_t config = hala_page_pool_config_default();
    config.initial_pages = 1;
    config.max_pages = 8;
    config.zero_on_alloc = true;
    return config;
}

hala_status_t hala_robotics_kinematics_workspace_capture_memory_stats(
    const hala_robotics_kinematics_workspace_t* workspace,
    hala_frag_stats_t* out_stats)
{
    const hala_obj_pool_t* pools[2];
    size_t pool_count = 0u;

    if (workspace == NULL || out_stats == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    if (workspace->object_pool != NULL) {
        pools[pool_count++] = workspace->object_pool;
    }
    if (workspace->joint_table_pool != NULL &&
        workspace->joint_table_pool != workspace->object_pool) {
        pools[pool_count++] = workspace->joint_table_pool;
    }

    hala_frag_stats_capture(
        out_stats,
        workspace->cache_page_pool,
        (pool_count > 0u) ? pools : NULL,
        pool_count,
        NULL,
        NULL);
    return HALA_OK;
}

hala_status_t hala_robotics_kinematics_object_capture_memory_stats(
    const hala_robotics_kinematics_object_t* object_handle,
    hala_frag_stats_t* out_stats)
{
    if (object_handle == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    return hala_robotics_kinematics_workspace_capture_memory_stats(
        &object_handle->workspace,
        out_stats);
}

static void hala_robotics_kinematics_fill_diagnostic_tags(
    uint32_t diagnostic_mask,
    char tags[][HALA_ROBOTICS_KINEMATICS_LABEL_CAP],
    int32_t* count,
    int32_t capacity)
{
    static const uint32_t known_bits[] = {
        HALA_ROBOTICS_KINEMATICS_DIAG_FUNCTIONALITY_PASS,
        HALA_ROBOTICS_KINEMATICS_DIAG_STABILITY_PASS,
        HALA_ROBOTICS_KINEMATICS_DIAG_PERFORMANCE_PASS,
        HALA_ROBOTICS_KINEMATICS_DIAG_LIMIT_MARGIN_LOW,
        HALA_ROBOTICS_KINEMATICS_DIAG_ROTATION_DRIFT,
        HALA_ROBOTICS_KINEMATICS_DIAG_WORKFLOW_MISSING,
        HALA_ROBOTICS_KINEMATICS_DIAG_INTEGRATION_MISSING,
        HALA_ROBOTICS_KINEMATICS_DIAG_ASSET_MISSING,
        HALA_ROBOTICS_KINEMATICS_DIAG_CONDITION_LOW,
        HALA_ROBOTICS_KINEMATICS_DIAG_RUNTIME_BUDGET_EXCEEDED,
        HALA_ROBOTICS_KINEMATICS_DIAG_FUNCTIONALITY_REGRESSION
    };
    size_t i;

    if (tags == NULL || count == NULL) {
        return;
    }

    *count = 0;
    for (i = 0; i < sizeof(known_bits) / sizeof(known_bits[0]); ++i) {
        const char* tag;
        if ((diagnostic_mask & known_bits[i]) == 0u) {
            continue;
        }
        tag = hala_robotics_kinematics_diagnostic_tag(known_bits[i]);
        if (tag != NULL) {
            hala_robotics_kinematics_tag_push(tags, count, capacity, tag);
        }
    }
}

static FILE* hala_robotics_kinematics_fopen_read(const char* path) {
    FILE* file = NULL;

    if (path == NULL || path[0] == '\0') {
        return NULL;
    }

#if defined(_MSC_VER)
    if (fopen_s(&file, path, "rb") != 0) {
        file = NULL;
    }
#else
    file = fopen(path, "rb");
#endif
    return file;
}

static FILE* hala_robotics_kinematics_asset_document_open(
    const char* asset_path)
{
    static const char* const prefixes[] = {
        "",
        "../",
        "../../",
        "../../../",
    };
    size_t index;
    FILE* file;

    if (asset_path == NULL || asset_path[0] == '\0') {
        return NULL;
    }

    for (index = 0u; index < HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(prefixes); ++index) {
        const char* prefix = prefixes[index];

        if (prefix[0] == '\0') {
            file = hala_robotics_kinematics_fopen_read(asset_path);
        } else {
            char candidate[512];
            const int written = snprintf(candidate, sizeof(candidate), "%s%s", prefix, asset_path);
            if (written <= 0 || (size_t)written >= sizeof(candidate)) {
                continue;
            }
            file = hala_robotics_kinematics_fopen_read(candidate);
        }

        if (file != NULL) {
            return file;
        }
    }

    return NULL;
}

static int hala_robotics_kinematics_asset_document_read_path(
    const char* asset_path,
    char* buffer,
    size_t buffer_size)
{
    FILE* file;
    size_t used = 0u;
    int next_byte;

    if (asset_path == NULL || buffer == NULL || buffer_size == 0u) {
        return -1;
    }

    buffer[0] = '\0';
    file = hala_robotics_kinematics_asset_document_open(asset_path);
    if (file == NULL) {
        return -1;
    }

    while ((next_byte = fgetc(file)) != EOF) {
        if (used + 1u >= buffer_size) {
            fclose(file);
            buffer[0] = '\0';
            return -1;
        }
        buffer[used++] = (char)next_byte;
    }
    if (ferror(file)) {
        fclose(file);
        buffer[0] = '\0';
        return -1;
    }

    buffer[used] = '\0';
    fclose(file);
    return (int)used;
}

const char* hala_robotics_kinematics_stage_name(hala_robotics_kinematics_stage_t stage) {
    switch (stage) {
        case HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE: return "foundation_freeze";
        case HALA_ROBOTICS_KINEMATICS_STAGE_FIRST_BATCH: return "first_batch";
        case HALA_ROBOTICS_KINEMATICS_STAGE_CROSS_MODULE: return "cross_module";
        case HALA_ROBOTICS_KINEMATICS_STAGE_PERFORMANCE: return "performance";
        default: return "unknown";
    }
}

const char* hala_robotics_kinematics_sample_kind_name(hala_robotics_kinematics_sample_kind_t sample_kind) {
    switch (sample_kind) {
        case HALA_ROBOTICS_KINEMATICS_SAMPLE_TEACHING: return "teaching";
        case HALA_ROBOTICS_KINEMATICS_SAMPLE_DYNAMICS_REPLAY: return "dynamics_replay";
        case HALA_ROBOTICS_KINEMATICS_SAMPLE_SENSOR_LOADING: return "sensor_loading";
        default: return "unknown";
    }
}

const char* hala_robotics_kinematics_package_kind_name(hala_robotics_kinematics_package_kind_t package_kind) {
    switch (package_kind) {
        case HALA_ROBOTICS_KINEMATICS_PACKAGE_RESULT_OBJECT: return "result_object_package";
        case HALA_ROBOTICS_KINEMATICS_PACKAGE_CACHE: return "cache_package";
        case HALA_ROBOTICS_KINEMATICS_PACKAGE_SCENARIO: return "scenario_package";
        default: return "unknown";
    }
}

const char* hala_robotics_kinematics_joint_column_name(hala_robotics_kinematics_joint_column_t column) {
    switch (column) {
        case HALA_ROBOTICS_KINEMATICS_JOINT_COL_A: return "a";
        case HALA_ROBOTICS_KINEMATICS_JOINT_COL_ALPHA: return "alpha";
        case HALA_ROBOTICS_KINEMATICS_JOINT_COL_D: return "d";
        case HALA_ROBOTICS_KINEMATICS_JOINT_COL_THETA_OFFSET: return "theta_offset";
        case HALA_ROBOTICS_KINEMATICS_JOINT_COL_LOWER_LIMIT: return "lower_limit";
        case HALA_ROBOTICS_KINEMATICS_JOINT_COL_UPPER_LIMIT: return "upper_limit";
        case HALA_ROBOTICS_KINEMATICS_JOINT_COL_NOMINAL_VELOCITY: return "nominal_velocity";
        case HALA_ROBOTICS_KINEMATICS_JOINT_COL_NOMINAL_ACCELERATION: return "nominal_acceleration";
        default: return "unknown";
    }
}

const char* hala_robotics_kinematics_joint_column_unit(
    hala_robotics_kinematics_joint_column_t column,
    hala_robotics_kinematics_joint_type_t joint_type)
{
    switch (column) {
        case HALA_ROBOTICS_KINEMATICS_JOINT_COL_A:
        case HALA_ROBOTICS_KINEMATICS_JOINT_COL_D:
            return "m";
        case HALA_ROBOTICS_KINEMATICS_JOINT_COL_ALPHA:
        case HALA_ROBOTICS_KINEMATICS_JOINT_COL_THETA_OFFSET:
            return "rad";
        case HALA_ROBOTICS_KINEMATICS_JOINT_COL_LOWER_LIMIT:
        case HALA_ROBOTICS_KINEMATICS_JOINT_COL_UPPER_LIMIT:
            return joint_type == HALA_ROBOTICS_KINEMATICS_JOINT_PRISMATIC ? "m" : "rad";
        case HALA_ROBOTICS_KINEMATICS_JOINT_COL_NOMINAL_VELOCITY:
            return joint_type == HALA_ROBOTICS_KINEMATICS_JOINT_PRISMATIC ? "m/s" : "rad/s";
        case HALA_ROBOTICS_KINEMATICS_JOINT_COL_NOMINAL_ACCELERATION:
            return joint_type == HALA_ROBOTICS_KINEMATICS_JOINT_PRISMATIC ? "m/s^2" : "rad/s^2";
        default:
            return "unknown";
    }
}

const char* hala_robotics_kinematics_diagnostic_tag(uint32_t diagnostic_bit) {
    switch (diagnostic_bit) {
        case HALA_ROBOTICS_KINEMATICS_DIAG_FUNCTIONALITY_PASS: return "robotics.kinematics.functionality_pass";
        case HALA_ROBOTICS_KINEMATICS_DIAG_STABILITY_PASS: return "robotics.kinematics.stability_pass";
        case HALA_ROBOTICS_KINEMATICS_DIAG_PERFORMANCE_PASS: return "robotics.kinematics.performance_pass";
        case HALA_ROBOTICS_KINEMATICS_DIAG_LIMIT_MARGIN_LOW: return "robotics.kinematics.limit_margin_low";
        case HALA_ROBOTICS_KINEMATICS_DIAG_ROTATION_DRIFT: return "robotics.kinematics.rotation_drift";
        case HALA_ROBOTICS_KINEMATICS_DIAG_WORKFLOW_MISSING: return "robotics.kinematics.workflow_missing";
        case HALA_ROBOTICS_KINEMATICS_DIAG_INTEGRATION_MISSING: return "robotics.kinematics.integration_missing";
        case HALA_ROBOTICS_KINEMATICS_DIAG_ASSET_MISSING: return "robotics.kinematics.asset_missing";
        case HALA_ROBOTICS_KINEMATICS_DIAG_CONDITION_LOW: return "robotics.kinematics.condition_low";
        case HALA_ROBOTICS_KINEMATICS_DIAG_RUNTIME_BUDGET_EXCEEDED: return "robotics.kinematics.runtime_budget_exceeded";
        case HALA_ROBOTICS_KINEMATICS_DIAG_FUNCTIONALITY_REGRESSION: return "robotics.kinematics.functionality_regression";
        default: return NULL;
    }
}

const hala_robotics_kinematics_foundation_packet_t* hala_robotics_kinematics_foundation_packet(void) {
    return &HALA_ROBOTICS_KINEMATICS_PACKET;
}

size_t hala_robotics_kinematics_frozen_object_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS);
}

const char* hala_robotics_kinematics_frozen_object_at(size_t index) {
    if (index >= hala_robotics_kinematics_frozen_object_count()) {
        return NULL;
    }
    return HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS[index];
}

size_t hala_robotics_kinematics_public_capability_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_PUBLIC_CAPABILITIES);
}

const char* hala_robotics_kinematics_public_capability_at(size_t index) {
    if (index >= hala_robotics_kinematics_public_capability_count()) {
        return NULL;
    }
    return HALA_ROBOTICS_KINEMATICS_PUBLIC_CAPABILITIES[index];
}

size_t hala_robotics_kinematics_internal_validation_capability_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_INTERNAL_CAPABILITIES);
}

const char* hala_robotics_kinematics_internal_validation_capability_at(size_t index) {
    if (index >= hala_robotics_kinematics_internal_validation_capability_count()) {
        return NULL;
    }
    return HALA_ROBOTICS_KINEMATICS_INTERNAL_CAPABILITIES[index];
}

size_t hala_robotics_kinematics_formal_object_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_FORMAL_OBJECTS);
}

const hala_robotics_kinematics_formal_object_t* hala_robotics_kinematics_formal_object_at(size_t index) {
    if (index >= hala_robotics_kinematics_formal_object_count()) {
        return NULL;
    }
    return &HALA_ROBOTICS_KINEMATICS_FORMAL_OBJECTS[index];
}

size_t hala_robotics_kinematics_formal_asset_pack_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_FORMAL_ASSET_PACKS);
}

const hala_robotics_kinematics_formal_asset_pack_t* hala_robotics_kinematics_formal_asset_pack_at(size_t index) {
    if (index >= hala_robotics_kinematics_formal_asset_pack_count()) {
        return NULL;
    }
    return &HALA_ROBOTICS_KINEMATICS_FORMAL_ASSET_PACKS[index];
}

size_t hala_robotics_kinematics_workflow_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_WORKFLOWS);
}

const hala_robotics_kinematics_workflow_contract_t* hala_robotics_kinematics_workflow_at(size_t index) {
    if (index >= hala_robotics_kinematics_workflow_count()) {
        return NULL;
    }
    return &HALA_ROBOTICS_KINEMATICS_WORKFLOWS[index];
}

size_t hala_robotics_kinematics_acceptance_gate_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_GATES);
}

const hala_robotics_kinematics_acceptance_contract_t* hala_robotics_kinematics_acceptance_gate_at(size_t index) {
    if (index >= hala_robotics_kinematics_acceptance_gate_count()) {
        return NULL;
    }
    return &HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_GATES[index];
}

size_t hala_robotics_kinematics_acceptance_case_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CASES);
}

const hala_robotics_kinematics_acceptance_case_t* hala_robotics_kinematics_acceptance_case_at(size_t index) {
    if (index >= hala_robotics_kinematics_acceptance_case_count()) {
        return NULL;
    }
    return &HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CASES[index];
}

size_t hala_robotics_kinematics_template_asset_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_TEMPLATE_ASSETS);
}

const hala_robotics_kinematics_template_asset_t* hala_robotics_kinematics_template_asset_at(size_t index) {
    if (index >= hala_robotics_kinematics_template_asset_count()) {
        return NULL;
    }
    return &HALA_ROBOTICS_KINEMATICS_TEMPLATE_ASSETS[index];
}

size_t hala_robotics_kinematics_stage_deliverable_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_STAGE_DELIVERABLES);
}

const hala_robotics_kinematics_stage_deliverable_t* hala_robotics_kinematics_stage_deliverable_at(size_t index) {
    if (index >= hala_robotics_kinematics_stage_deliverable_count()) {
        return NULL;
    }
    return &HALA_ROBOTICS_KINEMATICS_STAGE_DELIVERABLES[index];
}

size_t hala_robotics_kinematics_external_bridge_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_EXTERNAL_BRIDGES);
}

const hala_robotics_kinematics_external_bridge_t* hala_robotics_kinematics_external_bridge_at(size_t index) {
    if (index >= hala_robotics_kinematics_external_bridge_count()) {
        return NULL;
    }
    return &HALA_ROBOTICS_KINEMATICS_EXTERNAL_BRIDGES[index];
}

size_t hala_robotics_kinematics_promotion_rule_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_PROMOTION_RULES);
}

const hala_robotics_kinematics_promotion_rule_t* hala_robotics_kinematics_promotion_rule_at(size_t index) {
    if (index >= hala_robotics_kinematics_promotion_rule_count()) {
        return NULL;
    }
    return &HALA_ROBOTICS_KINEMATICS_PROMOTION_RULES[index];
}

size_t hala_robotics_kinematics_capability_contract_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACTS);
}

const hala_robotics_kinematics_capability_contract_t* hala_robotics_kinematics_capability_contract_at(
    size_t index)
{
    if (index >= hala_robotics_kinematics_capability_contract_count()) {
        return NULL;
    }
    return &HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACTS[index];
}

size_t hala_robotics_kinematics_shared_foundation_reuse_point_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_SHARED_REUSE_POINTS);
}

const hala_robotics_kinematics_shared_foundation_reuse_point_t* hala_robotics_kinematics_shared_foundation_reuse_point_at(size_t index) {
    if (index >= hala_robotics_kinematics_shared_foundation_reuse_point_count()) {
        return NULL;
    }
    return &HALA_ROBOTICS_KINEMATICS_SHARED_REUSE_POINTS[index];
}

const char* hala_robotics_kinematics_workspace_entry_id(void) {
    return HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ID;
}

size_t hala_robotics_kinematics_workspace_entry_route_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES);
}

const hala_robotics_kinematics_workspace_entry_route_t* hala_robotics_kinematics_workspace_entry_route_at(size_t index) {
    if (index >= hala_robotics_kinematics_workspace_entry_route_count()) {
        return NULL;
    }
    return &HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES[index];
}

size_t hala_robotics_kinematics_workspace_handoff_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFFS);
}

const hala_robotics_kinematics_workspace_handoff_t* hala_robotics_kinematics_workspace_handoff_at(
    size_t index)
{
    if (index >= hala_robotics_kinematics_workspace_handoff_count()) {
        return NULL;
    }
    return &HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFFS[index];
}

size_t hala_robotics_kinematics_public_sample_contract_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS);
}

const hala_robotics_kinematics_public_sample_contract_t* hala_robotics_kinematics_public_sample_contract_at(size_t index) {
    if (index >= hala_robotics_kinematics_public_sample_contract_count()) {
        return NULL;
    }
    return &HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[index];
}

size_t hala_robotics_kinematics_public_sample_inventory_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_INVENTORY);
}

const hala_robotics_kinematics_public_sample_inventory_t* hala_robotics_kinematics_public_sample_inventory_at(size_t index) {
    if (index >= hala_robotics_kinematics_public_sample_inventory_count()) {
        return NULL;
    }
    return &HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_INVENTORY[index];
}

static bool hala_robotics_kinematics_atomic_cas_i32(
    volatile int32_t* target,
    int32_t expected,
    int32_t desired)
{
#ifdef HALA_MSVC
    return _InterlockedCompareExchange((long volatile*)target, (long)desired, (long)expected) ==
           (long)expected;
#else
    return __atomic_compare_exchange_n(
        target,
        &expected,
        desired,
        false,
        __ATOMIC_SEQ_CST,
        __ATOMIC_SEQ_CST);
#endif
}

static void hala_robotics_kinematics_atomic_store_i32(volatile int32_t* target, int32_t value) {
#ifdef HALA_MSVC
    (void)_InterlockedExchange((long volatile*)target, (long)value);
#else
    __atomic_store_n(target, value, __ATOMIC_SEQ_CST);
#endif
}

static void hala_robotics_kinematics_public_sample_package_cache_release(void) {
    size_t index;

    for (index = 0u; index < g_hala_robotics_public_sample_package_cache_count; ++index) {
        hala_robotics_kinematics_public_sample_package_release(
            &g_hala_robotics_public_sample_package_cache[index]);
    }
    memset(
        g_hala_robotics_public_sample_package_cache,
        0,
        sizeof(g_hala_robotics_public_sample_package_cache));
    g_hala_robotics_public_sample_package_cache_count = 0u;
}

static hala_status_t hala_robotics_kinematics_public_sample_package_cache_build(void) {
    const size_t contract_count = hala_robotics_kinematics_public_sample_contract_count();
    const size_t inventory_count = hala_robotics_kinematics_public_sample_inventory_count();
    const size_t case_count = hala_robotics_kinematics_acceptance_case_count();
    size_t index;
    hala_status_t status;

    hala_robotics_kinematics_public_sample_package_cache_release();

    if (contract_count != inventory_count || contract_count != case_count) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_STATE);
    }
    if (contract_count > HALA_ROBOTICS_KINEMATICS_FOUNDATION_PUBLIC_SAMPLE_MAX) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_RESOURCE);
    }

    for (index = 0u; index < contract_count; ++index) {
        status = hala_robotics_kinematics_public_sample_package_build(
            NULL,
            index,
            &g_hala_robotics_public_sample_package_cache[index]);
        if (status != HALA_OK) {
            hala_robotics_kinematics_public_sample_package_cache_release();
            return status;
        }
        g_hala_robotics_public_sample_package_cache_count += 1u;
    }

    return HALA_OK;
}

static hala_status_t hala_robotics_kinematics_public_sample_package_cache_ensure(void) {
    int32_t state;
    hala_status_t status;

    for (;;) {
        state = HALA_ATOMIC_LOAD(&g_hala_robotics_public_sample_package_cache_state);
        if (state == 2) {
            return HALA_OK;
        }
        if (state == 0 &&
            hala_robotics_kinematics_atomic_cas_i32(
                &g_hala_robotics_public_sample_package_cache_state,
                0,
                1)) {
            status = hala_robotics_kinematics_public_sample_package_cache_build();
            hala_robotics_kinematics_atomic_store_i32(
                &g_hala_robotics_public_sample_package_cache_state,
                status == HALA_OK ? 2 : 0);
            return status;
        }
    }
}

size_t hala_robotics_kinematics_public_sample_package_count(void) {
    if (hala_robotics_kinematics_public_sample_package_cache_ensure() != HALA_OK) {
        return 0u;
    }
    return g_hala_robotics_public_sample_package_cache_count;
}

const hala_robotics_kinematics_public_sample_package_t* hala_robotics_kinematics_public_sample_package_at(size_t index) {
    if (hala_robotics_kinematics_public_sample_package_cache_ensure() != HALA_OK) {
        return NULL;
    }
    if (index >= g_hala_robotics_public_sample_package_cache_count) {
        return NULL;
    }
    return &g_hala_robotics_public_sample_package_cache[index];
}

#define HALA_ROBOTICS_KINEMATICS_DEFINE_FIND_BY_FIELD(function_name, type_name, array_name, field_name) \
    const type_name* function_name(const char* lookup_id) { \
        size_t index; \
        if (lookup_id == NULL || lookup_id[0] == '\0') { \
            return NULL; \
        } \
        for (index = 0u; index < HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(array_name); ++index) { \
            if ((array_name)[index].field_name != NULL && strcmp((array_name)[index].field_name, lookup_id) == 0) { \
                return &(array_name)[index]; \
            } \
        } \
        return NULL; \
    }

HALA_ROBOTICS_KINEMATICS_DEFINE_FIND_BY_FIELD(
    hala_robotics_kinematics_formal_object_find,
    hala_robotics_kinematics_formal_object_t,
    HALA_ROBOTICS_KINEMATICS_FORMAL_OBJECTS,
    object_id)

HALA_ROBOTICS_KINEMATICS_DEFINE_FIND_BY_FIELD(
    hala_robotics_kinematics_formal_asset_pack_find,
    hala_robotics_kinematics_formal_asset_pack_t,
    HALA_ROBOTICS_KINEMATICS_FORMAL_ASSET_PACKS,
    pack_id)

HALA_ROBOTICS_KINEMATICS_DEFINE_FIND_BY_FIELD(
    hala_robotics_kinematics_workflow_contract_find,
    hala_robotics_kinematics_workflow_contract_t,
    HALA_ROBOTICS_KINEMATICS_WORKFLOWS,
    workflow_id)

HALA_ROBOTICS_KINEMATICS_DEFINE_FIND_BY_FIELD(
    hala_robotics_kinematics_acceptance_gate_find,
    hala_robotics_kinematics_acceptance_contract_t,
    HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_GATES,
    gate_id)

HALA_ROBOTICS_KINEMATICS_DEFINE_FIND_BY_FIELD(
    hala_robotics_kinematics_acceptance_case_find,
    hala_robotics_kinematics_acceptance_case_t,
    HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CASES,
    case_name)

HALA_ROBOTICS_KINEMATICS_DEFINE_FIND_BY_FIELD(
    hala_robotics_kinematics_template_asset_find,
    hala_robotics_kinematics_template_asset_t,
    HALA_ROBOTICS_KINEMATICS_TEMPLATE_ASSETS,
    template_id)

HALA_ROBOTICS_KINEMATICS_DEFINE_FIND_BY_FIELD(
    hala_robotics_kinematics_stage_deliverable_find,
    hala_robotics_kinematics_stage_deliverable_t,
    HALA_ROBOTICS_KINEMATICS_STAGE_DELIVERABLES,
    deliverable_id)

HALA_ROBOTICS_KINEMATICS_DEFINE_FIND_BY_FIELD(
    hala_robotics_kinematics_external_bridge_find,
    hala_robotics_kinematics_external_bridge_t,
    HALA_ROBOTICS_KINEMATICS_EXTERNAL_BRIDGES,
    bridge_id)

HALA_ROBOTICS_KINEMATICS_DEFINE_FIND_BY_FIELD(
    hala_robotics_kinematics_promotion_rule_find,
    hala_robotics_kinematics_promotion_rule_t,
    HALA_ROBOTICS_KINEMATICS_PROMOTION_RULES,
    capability_id)

HALA_ROBOTICS_KINEMATICS_DEFINE_FIND_BY_FIELD(
    hala_robotics_kinematics_capability_contract_find,
    hala_robotics_kinematics_capability_contract_t,
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACTS,
    capability_id)

HALA_ROBOTICS_KINEMATICS_DEFINE_FIND_BY_FIELD(
    hala_robotics_kinematics_shared_foundation_reuse_point_find,
    hala_robotics_kinematics_shared_foundation_reuse_point_t,
    HALA_ROBOTICS_KINEMATICS_SHARED_REUSE_POINTS,
    reuse_id)

HALA_ROBOTICS_KINEMATICS_DEFINE_FIND_BY_FIELD(
    hala_robotics_kinematics_workspace_entry_route_find,
    hala_robotics_kinematics_workspace_entry_route_t,
    HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES,
    route_id)

HALA_ROBOTICS_KINEMATICS_DEFINE_FIND_BY_FIELD(
    hala_robotics_kinematics_workspace_handoff_find,
    hala_robotics_kinematics_workspace_handoff_t,
    HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFFS,
    handoff_id)

HALA_ROBOTICS_KINEMATICS_DEFINE_FIND_BY_FIELD(
    hala_robotics_kinematics_workspace_handoff_for_target,
    hala_robotics_kinematics_workspace_handoff_t,
    HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFFS,
    target)

HALA_ROBOTICS_KINEMATICS_DEFINE_FIND_BY_FIELD(
    hala_robotics_kinematics_public_sample_contract_find,
    hala_robotics_kinematics_public_sample_contract_t,
    HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS,
    sample_id)

HALA_ROBOTICS_KINEMATICS_DEFINE_FIND_BY_FIELD(
    hala_robotics_kinematics_public_sample_inventory_find,
    hala_robotics_kinematics_public_sample_inventory_t,
    HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_INVENTORY,
    sample_id)

HALA_ROBOTICS_KINEMATICS_DEFINE_FIND_BY_FIELD(
    hala_robotics_kinematics_hardware_promotion_lane_find,
    hala_robotics_kinematics_hardware_promotion_lane_t,
    HALA_ROBOTICS_KINEMATICS_HARDWARE_PROMOTION_LANES,
    lane_id)

#undef HALA_ROBOTICS_KINEMATICS_DEFINE_FIND_BY_FIELD

const hala_robotics_kinematics_public_sample_package_t* hala_robotics_kinematics_public_sample_package_find(
    const char* sample_id)
{
    size_t index;
    const hala_robotics_kinematics_public_sample_package_t* package_info;

    if (sample_id == NULL || sample_id[0] == '\0') {
        return NULL;
    }
    if (hala_robotics_kinematics_public_sample_package_cache_ensure() != HALA_OK) {
        return NULL;
    }

    for (index = 0u; index < g_hala_robotics_public_sample_package_cache_count; ++index) {
        package_info = &g_hala_robotics_public_sample_package_cache[index];
        if (package_info->contract != NULL &&
            package_info->contract->sample_id != NULL &&
            strcmp(package_info->contract->sample_id, sample_id) == 0) {
            return package_info;
        }
    }

    return NULL;
}

size_t hala_robotics_kinematics_shared_foundation_alignment_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_SHARED_FOUNDATION_ALIGNMENT);
}

const hala_robotics_kinematics_alignment_entry_t* hala_robotics_kinematics_shared_foundation_alignment_at(size_t index) {
    if (index >= hala_robotics_kinematics_shared_foundation_alignment_count()) {
        return NULL;
    }
    return &HALA_ROBOTICS_KINEMATICS_SHARED_FOUNDATION_ALIGNMENT[index];
}

size_t hala_robotics_kinematics_reference_alignment_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_REFERENCE_ALIGNMENT);
}

const hala_robotics_kinematics_alignment_entry_t* hala_robotics_kinematics_reference_alignment_at(size_t index) {
    if (index >= hala_robotics_kinematics_reference_alignment_count()) {
        return NULL;
    }
    return &HALA_ROBOTICS_KINEMATICS_REFERENCE_ALIGNMENT[index];
}

const hala_robotics_kinematics_external_bridge_policy_t* hala_robotics_kinematics_external_bridge_policy(void) {
    return &HALA_ROBOTICS_KINEMATICS_EXTERNAL_BRIDGE_POLICY;
}

size_t hala_robotics_kinematics_runtime_alignment_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_RUNTIME_ALIGNMENT);
}

const char* hala_robotics_kinematics_runtime_alignment_at(size_t index) {
    if (index >= hala_robotics_kinematics_runtime_alignment_count()) {
        return NULL;
    }
    return HALA_ROBOTICS_KINEMATICS_RUNTIME_ALIGNMENT[index];
}

size_t hala_robotics_kinematics_integration_target_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS);
}

const char* hala_robotics_kinematics_integration_target_at(size_t index) {
    if (index >= hala_robotics_kinematics_integration_target_count()) {
        return NULL;
    }
    return HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS[index];
}

size_t hala_robotics_kinematics_reference_profile_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILES);
}

const char* hala_robotics_kinematics_reference_profile_at(size_t index) {
    if (index >= hala_robotics_kinematics_reference_profile_count()) {
        return NULL;
    }
    return HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILES[index];
}

size_t hala_robotics_kinematics_foundation_backflow_target_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGETS);
}

const char* hala_robotics_kinematics_foundation_backflow_target_at(size_t index) {
    if (index >= hala_robotics_kinematics_foundation_backflow_target_count()) {
        return NULL;
    }
    return HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGETS[index];
}

size_t hala_robotics_kinematics_asset_path_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ASSET_PATHS);
}

const char* hala_robotics_kinematics_asset_path_at(size_t index) {
    if (index >= hala_robotics_kinematics_asset_path_count()) {
        return NULL;
    }
    return HALA_ROBOTICS_KINEMATICS_ASSET_PATHS[index];
}

size_t hala_robotics_kinematics_asset_document_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ASSET_DOCUMENTS);
}

const hala_robotics_kinematics_asset_document_t* hala_robotics_kinematics_asset_document_at(size_t index) {
    if (index >= hala_robotics_kinematics_asset_document_count()) {
        return NULL;
    }
    return &HALA_ROBOTICS_KINEMATICS_ASSET_DOCUMENTS[index];
}

const hala_robotics_kinematics_asset_document_t* hala_robotics_kinematics_asset_document_find(
    const char* asset_id)
{
    size_t index;
    const char* normalized_asset_id = asset_id;

    if (asset_id == NULL || asset_id[0] == '\0') {
        return NULL;
    }
    if (strcmp(asset_id, "sample_dynamics") == 0) {
        normalized_asset_id = "sample_planning_control";
    }

    for (index = 0u; index < HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_ASSET_DOCUMENTS); ++index) {
        if (strcmp(HALA_ROBOTICS_KINEMATICS_ASSET_DOCUMENTS[index].asset_id, normalized_asset_id) == 0) {
            return &HALA_ROBOTICS_KINEMATICS_ASSET_DOCUMENTS[index];
        }
    }

    return NULL;
}

int hala_robotics_kinematics_asset_document_read(
    const char* asset_id,
    char* buffer,
    size_t buffer_size)
{
    const hala_robotics_kinematics_asset_document_t* asset_document =
        hala_robotics_kinematics_asset_document_find(asset_id);

    if (asset_document == NULL) {
        return -1;
    }
    return hala_robotics_kinematics_asset_document_read_path(asset_document->asset_path, buffer, buffer_size);
}

int hala_robotics_kinematics_foundation_json_read(char* buffer, size_t buffer_size) {
    return hala_robotics_kinematics_asset_document_read_path(
        HALA_ROBOTICS_KINEMATICS_ASSET_PATH_FOUNDATION_JSON,
        buffer,
        buffer_size);
}

int hala_robotics_kinematics_workspace_entry_json_read(char* buffer, size_t buffer_size) {
    return hala_robotics_kinematics_asset_document_read_path(
        HALA_ROBOTICS_KINEMATICS_ASSET_PATH_WORKSPACE_ENTRY_JSON,
        buffer,
        buffer_size);
}

size_t hala_robotics_kinematics_hardware_evaluation_lane_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANES);
}

const char* hala_robotics_kinematics_hardware_evaluation_lane_at(size_t index) {
    if (index >= hala_robotics_kinematics_hardware_evaluation_lane_count()) {
        return NULL;
    }
    return HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANES[index];
}

const hala_robotics_kinematics_performance_baseline_t* hala_robotics_kinematics_performance_baseline(void) {
    return &HALA_ROBOTICS_KINEMATICS_PERFORMANCE_BASELINE;
}

size_t hala_robotics_kinematics_performance_baseline_coverage_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_PERFORMANCE_BASELINE_COVERAGE);
}

const char* hala_robotics_kinematics_performance_baseline_coverage_at(size_t index) {
    if (index >= hala_robotics_kinematics_performance_baseline_coverage_count()) {
        return NULL;
    }
    return HALA_ROBOTICS_KINEMATICS_PERFORMANCE_BASELINE_COVERAGE[index];
}

const hala_robotics_kinematics_hardware_promotion_profile_t* hala_robotics_kinematics_hardware_promotion_profile(
    void)
{
    return &HALA_ROBOTICS_KINEMATICS_HARDWARE_PROMOTION_PROFILE;
}

size_t hala_robotics_kinematics_hardware_promotion_lane_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_HARDWARE_PROMOTION_LANES);
}

const hala_robotics_kinematics_hardware_promotion_lane_t* hala_robotics_kinematics_hardware_promotion_lane_at(
    size_t index)
{
    if (index >= hala_robotics_kinematics_hardware_promotion_lane_count()) {
        return NULL;
    }
    return &HALA_ROBOTICS_KINEMATICS_HARDWARE_PROMOTION_LANES[index];
}

const hala_robotics_kinematics_bridge_exit_plan_t* hala_robotics_kinematics_bridge_exit_plan(void) {
    return &HALA_ROBOTICS_KINEMATICS_BRIDGE_EXIT_PLAN;
}

size_t hala_robotics_kinematics_bridge_exit_reference_count(void) {
    return HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_BRIDGE_EXIT_REFERENCES);
}

const char* hala_robotics_kinematics_bridge_exit_reference_at(size_t index) {
    if (index >= hala_robotics_kinematics_bridge_exit_reference_count()) {
        return NULL;
    }
    return HALA_ROBOTICS_KINEMATICS_BRIDGE_EXIT_REFERENCES[index];
}

const hala_robotics_kinematics_result_interpretation_t* hala_robotics_kinematics_result_interpretation(void) {
    return &HALA_ROBOTICS_KINEMATICS_RESULT_INTERPRETATION;
}

static bool hala_robotics_kinematics_string_array_contains(
    const char* const* values,
    size_t value_count,
    const char* target)
{
    size_t index;
    if (values == NULL || target == NULL) {
        return false;
    }
    for (index = 0u; index < value_count; ++index) {
        if (values[index] != NULL && strcmp(values[index], target) == 0) {
            return true;
        }
    }
    return false;
}

static bool hala_robotics_kinematics_string_array_equals(
    const char* const* values,
    size_t value_count,
    const char* const* expected,
    size_t expected_count)
{
    size_t index;

    if (value_count != expected_count) {
        return false;
    }
    if ((value_count > 0u && values == NULL) || (expected_count > 0u && expected == NULL)) {
        return false;
    }

    for (index = 0u; index < value_count; ++index) {
        if (values[index] == NULL || expected[index] == NULL ||
            strcmp(values[index], expected[index]) != 0) {
            return false;
        }
    }

    return true;
}

bool hala_robotics_kinematics_workspace_handoff_ready(
    const hala_robotics_kinematics_workspace_handoff_t* handoff)
{
    size_t index;
    const hala_robotics_kinematics_workspace_entry_route_t* route;

    if (handoff == NULL ||
        !hala_robotics_kinematics_string_has_text(handoff->handoff_id) ||
        !hala_robotics_kinematics_string_has_text(handoff->entry_id) ||
        !hala_robotics_kinematics_string_has_text(handoff->route_id) ||
        !hala_robotics_kinematics_string_has_text(handoff->target) ||
        !hala_robotics_kinematics_string_has_text(handoff->project_space_family) ||
        !hala_robotics_kinematics_string_has_text(handoff->scheduler_lane) ||
        !handoff->ready_for_freeze ||
        handoff->stage != HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE ||
        handoff->commitment != HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC ||
        strcmp(handoff->entry_id, HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ID) != 0) {
        return false;
    }

    route = hala_robotics_kinematics_workspace_entry_route_find(handoff->route_id);
    if (route == NULL ||
        strcmp(route->target, handoff->target) != 0 ||
        strcmp(route->project_space_family, handoff->project_space_family) != 0 ||
        strcmp(route->scheduler_lane, handoff->scheduler_lane) != 0 ||
        route->commitment != handoff->commitment ||
        !route->public_route) {
        return false;
    }

    if (!hala_robotics_kinematics_string_array_equals(
            handoff->package_kinds,
            handoff->package_kind_count,
            route->package_kinds,
            route->package_kind_count) ||
        !hala_robotics_kinematics_string_array_equals(
            handoff->required_objects,
            handoff->required_object_count,
            route->required_objects,
            route->required_object_count) ||
        !hala_robotics_kinematics_string_array_equals(
            handoff->public_sample_ids,
            handoff->public_sample_count,
            HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_IDS,
            HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_IDS)) ||
        !hala_robotics_kinematics_string_array_equals(
            handoff->diagnostic_tags,
            handoff->diagnostic_tag_count,
            HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFF_DIAGNOSTICS,
            HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(
                HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFF_DIAGNOSTICS))) {
        return false;
    }

    for (index = 0u; index < handoff->public_sample_count; ++index) {
        const hala_robotics_kinematics_public_sample_contract_t* contract =
            hala_robotics_kinematics_public_sample_contract_find(handoff->public_sample_ids[index]);
        if (contract == NULL ||
            !hala_robotics_kinematics_string_array_contains(
                contract->integration_targets,
                contract->integration_target_count,
                handoff->target)) {
            return false;
        }
    }

    return true;
}

static bool hala_robotics_kinematics_tag_array_equals(
    const char values[][HALA_ROBOTICS_KINEMATICS_LABEL_CAP],
    int32_t value_count,
    const char* const* expected,
    size_t expected_count)
{
    size_t index;

    if (value_count < 0 || (size_t)value_count != expected_count || expected == NULL) {
        return false;
    }

    for (index = 0u; index < expected_count; ++index) {
        if (expected[index] == NULL ||
            strncmp(values[index], expected[index], HALA_ROBOTICS_KINEMATICS_LABEL_CAP) != 0) {
            return false;
        }
    }

    return true;
}

static double hala_robotics_kinematics_safe_ratio(size_t numerator, size_t denominator) {
    if (denominator == 0u) {
        return 0.0;
    }
    return (double)numerator / (double)denominator;
}

static bool hala_robotics_kinematics_external_bridge_ready(
    const hala_robotics_kinematics_external_bridge_t* bridge)
{
    return bridge != NULL &&
           bridge->bridge_id != NULL && bridge->bridge_id[0] != '\0' &&
           bridge->upstream != NULL && bridge->upstream[0] != '\0' &&
           bridge->scope != NULL && bridge->scope[0] != '\0' &&
           bridge->replacement_plan != NULL && bridge->replacement_plan[0] != '\0' &&
           bridge->exit_condition != NULL && bridge->exit_condition[0] != '\0';
}

static bool hala_robotics_kinematics_capability_contracts_ready(void)
{
    size_t index;
    size_t offset;
    const hala_robotics_kinematics_capability_contract_t* contract;
    const hala_robotics_kinematics_promotion_rule_t* rule;

    if (hala_robotics_kinematics_capability_contract_count() !=
        hala_robotics_kinematics_public_capability_count() +
            hala_robotics_kinematics_internal_validation_capability_count() +
            hala_robotics_kinematics_promotion_rule_count()) {
        return false;
    }

    for (index = 0u; index < hala_robotics_kinematics_public_capability_count(); ++index) {
        const char* capability_id = hala_robotics_kinematics_public_capability_at(index);
        contract = hala_robotics_kinematics_capability_contract_at(index);
        if (capability_id == NULL || contract == NULL ||
            strcmp(contract->capability_id, capability_id) != 0 ||
            contract->commitment_level != HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC ||
            !contract->public_contract ||
            contract->internal_only ||
            contract->validation_only ||
            contract->current_stage != HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE ||
            contract->has_promotion_target ||
            contract->has_promotion_target_commitment ||
            !hala_robotics_kinematics_string_has_text(contract->capability_id) ||
            contract->promotion_condition == NULL ||
            contract->promotion_condition[0] != '\0') {
            return false;
        }
    }

    offset = hala_robotics_kinematics_public_capability_count();
    for (index = 0u; index < hala_robotics_kinematics_internal_validation_capability_count(); ++index) {
        const char* capability_id = hala_robotics_kinematics_internal_validation_capability_at(index);
        contract = hala_robotics_kinematics_capability_contract_at(offset + index);
        if (capability_id == NULL || contract == NULL ||
            strcmp(contract->capability_id, capability_id) != 0 ||
            contract->commitment_level != HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION ||
            contract->public_contract ||
            contract->internal_only ||
            !contract->validation_only ||
            contract->current_stage != HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE ||
            contract->has_promotion_target ||
            contract->has_promotion_target_commitment ||
            contract->promotion_condition == NULL ||
            contract->promotion_condition[0] != '\0') {
            return false;
        }
    }

    offset += hala_robotics_kinematics_internal_validation_capability_count();
    for (index = 0u; index < hala_robotics_kinematics_promotion_rule_count(); ++index) {
        rule = hala_robotics_kinematics_promotion_rule_at(index);
        contract = hala_robotics_kinematics_capability_contract_at(offset + index);
        if (rule == NULL || contract == NULL ||
            strcmp(contract->capability_id, rule->capability_id) != 0 ||
            contract->commitment_level != rule->current_commitment ||
            contract->public_contract ||
            contract->internal_only != (rule->current_commitment == HALA_ROBOTICS_KINEMATICS_CAP_INTERNAL) ||
            contract->validation_only != (rule->current_commitment == HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION) ||
            contract->current_stage != HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE ||
            !contract->has_promotion_target ||
            contract->promotion_target_stage != rule->target_stage ||
            !contract->has_promotion_target_commitment ||
            contract->promotion_target_commitment != rule->target_commitment ||
            contract->promotion_condition == NULL ||
            strcmp(contract->promotion_condition, rule->condition) != 0) {
            return false;
        }
    }

    return true;
}

static bool hala_robotics_kinematics_stage_manifest_alignment_ready(
    const hala_robotics_kinematics_stage_manifest_t* manifest)
{
    const hala_robotics_kinematics_promotion_rule_t* inverse_rule;
    const hala_robotics_kinematics_promotion_rule_t* avx2_rule;
    const hala_robotics_kinematics_promotion_rule_t* avx512_rule;
    const hala_robotics_kinematics_promotion_rule_t* cuda_rule;

    if (manifest == NULL) {
        return false;
    }

    inverse_rule = hala_robotics_kinematics_promotion_rule_find("inverse_kinematics");
    avx2_rule = hala_robotics_kinematics_promotion_rule_find("avx2_batch_forward_kinematics");
    avx512_rule = hala_robotics_kinematics_promotion_rule_find("avx512_collision_batch");
    cuda_rule = hala_robotics_kinematics_promotion_rule_find("cuda_perception_trajectory_batch");

    return manifest->stage == HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE &&
           manifest->direct_service_mask == (HALA_ROBOTICS_KINEMATICS_FLOW_MODELING |
                                             HALA_ROBOTICS_KINEMATICS_FLOW_SENSOR_LOADING |
                                             HALA_ROBOTICS_KINEMATICS_FLOW_PLANNING_CONTROL) &&
           manifest->integration_mask == (HALA_ROBOTICS_KINEMATICS_INTEGRATION_DESKTOP |
                                          HALA_ROBOTICS_KINEMATICS_INTEGRATION_SCHEDULER |
                                          HALA_ROBOTICS_KINEMATICS_INTEGRATION_WORKSPACE) &&
           manifest->asset_mask == (HALA_ROBOTICS_KINEMATICS_ASSET_RESULT_OBJECT_PACKAGE |
                                    HALA_ROBOTICS_KINEMATICS_ASSET_CACHE_PACKAGE |
                                    HALA_ROBOTICS_KINEMATICS_ASSET_SCENARIO_PACKAGE) &&
           manifest->object_level == HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC &&
           manifest->joint_table_level == HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC &&
           manifest->pose_record_level == HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC &&
           manifest->explain_report_level == HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC &&
           manifest->acceptance_level == HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC &&
           manifest->inverse_kinematics_level == HALA_ROBOTICS_KINEMATICS_CAP_INTERNAL &&
           manifest->avx2_batch_level == HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION &&
           manifest->avx512_collision_level == HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION &&
           manifest->cuda_batch_level == HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION &&
           !manifest->external_bridge_required &&
           strcmp(manifest->reference_workflow, HALA_ROBOTICS_KINEMATICS_REFERENCE_WORKFLOW_ID) == 0 &&
           strcmp(manifest->bridge_scope, HALA_ROBOTICS_KINEMATICS_REFERENCE_SCOPE) == 0 &&
           strcmp(manifest->replacement_plan, HALA_ROBOTICS_KINEMATICS_REFERENCE_REPLACEMENT) == 0 &&
           strcmp(manifest->exit_condition, HALA_ROBOTICS_KINEMATICS_REFERENCE_EXIT) == 0 &&
           inverse_rule != NULL && inverse_rule->current_commitment == manifest->inverse_kinematics_level &&
           avx2_rule != NULL && avx2_rule->current_commitment == manifest->avx2_batch_level &&
           avx512_rule != NULL && avx512_rule->current_commitment == manifest->avx512_collision_level &&
           cuda_rule != NULL && cuda_rule->current_commitment == manifest->cuda_batch_level &&
           hala_robotics_kinematics_capability_contracts_ready() &&
           HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_WORKFLOWS) ==
               HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL) &&
           hala_robotics_kinematics_formal_asset_pack_count() == 3u &&
           hala_robotics_kinematics_reference_profile_count() ==
               HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILES);
}

static bool hala_robotics_kinematics_foundation_readiness_push_gate(
    hala_robotics_kinematics_foundation_readiness_t* readiness,
    const char* gate_id,
    bool passed)
{
    size_t gate_index;

    if (readiness == NULL || gate_id == NULL) {
        return false;
    }

    gate_index = (size_t)readiness->gate_count;
    if (gate_index >= HALA_ROBOTICS_KINEMATICS_FOUNDATION_GATE_MAX) {
        return false;
    }

    readiness->gate_ids[gate_index] = gate_id;
    readiness->gate_statuses[gate_index] = passed;
    readiness->gate_count += 1;

    if (!passed) {
        const size_t blocking_index = (size_t)readiness->blocking_item_count;
        if (blocking_index >= HALA_ROBOTICS_KINEMATICS_FOUNDATION_BLOCKING_ITEM_MAX) {
            return false;
        }
        readiness->blocking_items[blocking_index] = gate_id;
        readiness->blocking_item_count += 1;
    }

    return true;
}

static bool hala_robotics_kinematics_shared_reuse_point_ready(
    const hala_robotics_kinematics_shared_foundation_reuse_point_t* point)
{
    size_t index;
    if (point == NULL || point->writeback_target == NULL || point->writeback_target[0] == '\0') {
        return false;
    }
    if (!hala_robotics_kinematics_string_array_contains(
            HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGETS,
            HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGETS),
            point->writeback_target)) {
        return false;
    }
    for (index = 0u; index < point->workflow_lane_count; ++index) {
        if (!hala_robotics_kinematics_string_array_contains(
                HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
                HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL),
                point->workflow_lanes[index])) {
            return false;
        }
    }
    for (index = 0u; index < point->required_object_count; ++index) {
        if (!hala_robotics_kinematics_string_array_contains(
                HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS,
                HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS),
                point->required_objects[index])) {
            return false;
        }
    }
    return true;
}

static bool hala_robotics_kinematics_workspace_route_ready(
    const hala_robotics_kinematics_workspace_entry_route_t* route)
{
    size_t index;
    if (route == NULL || route->target == NULL || route->package_kind_count == 0u) {
        return false;
    }
    if (route->project_space_family == NULL || route->project_space_family[0] == '\0' ||
        route->scheduler_lane == NULL || route->scheduler_lane[0] == '\0') {
        return false;
    }
    if (!hala_robotics_kinematics_string_array_contains(
            HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
            HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS),
            route->target)) {
        return false;
    }
    for (index = 0u; index < route->required_object_count; ++index) {
        if (!hala_robotics_kinematics_string_array_contains(
                HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS,
                HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS),
                route->required_objects[index])) {
            return false;
        }
    }
    return true;
}

static bool hala_robotics_kinematics_public_sample_contract_ready(
    const hala_robotics_kinematics_public_sample_contract_t* contract)
{
    size_t index;
    if (contract == NULL ||
        contract->sample_id == NULL || contract->sample_id[0] == '\0' ||
        contract->sample_name == NULL || contract->sample_name[0] == '\0' ||
        contract->template_id == NULL || contract->template_id[0] == '\0' ||
        contract->reference_profile == NULL || contract->reference_profile[0] == '\0' ||
        contract->asset_path == NULL || contract->asset_path[0] == '\0' ||
        contract->result_package_path == NULL || contract->result_package_path[0] == '\0' ||
        contract->cache_package_path == NULL || contract->cache_package_path[0] == '\0' ||
        contract->scenario_package_path == NULL || contract->scenario_package_path[0] == '\0') {
        return false;
    }
    if (!hala_robotics_kinematics_string_array_contains(
            HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILES,
            HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILES),
            contract->reference_profile)) {
        return false;
    }
    for (index = 0u; index < contract->integration_target_count; ++index) {
        if (!hala_robotics_kinematics_string_array_contains(
                HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
                HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS),
                contract->integration_targets[index])) {
            return false;
        }
    }
    for (index = 0u; index < contract->required_object_count; ++index) {
        if (!hala_robotics_kinematics_string_array_contains(
                HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS,
                HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS),
                contract->required_objects[index])) {
            return false;
        }
    }
    return true;
}

static bool hala_robotics_kinematics_external_bridge_policy_ready(
    const hala_robotics_kinematics_external_bridge_policy_t* policy)
{
    return policy != NULL &&
           policy->ros2_scope != NULL && policy->ros2_scope[0] != '\0' &&
           policy->matlab_scope != NULL && policy->matlab_scope[0] != '\0' &&
           policy->isaac_sim_scope != NULL && policy->isaac_sim_scope[0] != '\0' &&
           policy->replacement_plan != NULL && policy->replacement_plan[0] != '\0' &&
           policy->exit_condition != NULL && policy->exit_condition[0] != '\0';
}

static bool hala_robotics_kinematics_stage_manifest_equals(
    const hala_robotics_kinematics_stage_manifest_t* lhs,
    const hala_robotics_kinematics_stage_manifest_t* rhs)
{
    if (lhs == NULL || rhs == NULL) {
        return false;
    }

    return lhs->abi_version == rhs->abi_version &&
           lhs->semantic_version == rhs->semantic_version &&
           lhs->stage == rhs->stage &&
           lhs->direct_service_mask == rhs->direct_service_mask &&
           lhs->integration_mask == rhs->integration_mask &&
           lhs->asset_mask == rhs->asset_mask &&
           lhs->object_level == rhs->object_level &&
           lhs->joint_table_level == rhs->joint_table_level &&
           lhs->pose_record_level == rhs->pose_record_level &&
           lhs->explain_report_level == rhs->explain_report_level &&
           lhs->acceptance_level == rhs->acceptance_level &&
           lhs->inverse_kinematics_level == rhs->inverse_kinematics_level &&
           lhs->avx2_batch_level == rhs->avx2_batch_level &&
           lhs->avx512_collision_level == rhs->avx512_collision_level &&
           lhs->cuda_batch_level == rhs->cuda_batch_level &&
           lhs->external_bridge_required == rhs->external_bridge_required &&
           strcmp(lhs->reference_workflow, rhs->reference_workflow) == 0 &&
           strcmp(lhs->bridge_scope, rhs->bridge_scope) == 0 &&
           strcmp(lhs->replacement_plan, rhs->replacement_plan) == 0 &&
           strcmp(lhs->exit_condition, rhs->exit_condition) == 0;
}

static bool hala_robotics_kinematics_external_bridge_policy_equals(
    const hala_robotics_kinematics_external_bridge_policy_t* lhs,
    const hala_robotics_kinematics_external_bridge_policy_t* rhs)
{
    if (lhs == NULL || rhs == NULL) {
        return false;
    }

    return strcmp(lhs->ros2_scope, rhs->ros2_scope) == 0 &&
           strcmp(lhs->matlab_scope, rhs->matlab_scope) == 0 &&
           strcmp(lhs->isaac_sim_scope, rhs->isaac_sim_scope) == 0 &&
           strcmp(lhs->replacement_plan, rhs->replacement_plan) == 0 &&
           strcmp(lhs->exit_condition, rhs->exit_condition) == 0;
}

static bool hala_robotics_kinematics_result_interpretation_ready(
    const hala_robotics_kinematics_result_interpretation_t* interpretation)
{
    return interpretation != NULL &&
           interpretation->condition_metric_id != NULL &&
           strcmp(interpretation->condition_metric_id, HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID) == 0 &&
           interpretation->condition_estimate_formula != NULL &&
           interpretation->condition_estimate_formula[0] != '\0' &&
           interpretation->condition_estimate_min == 0.0 &&
           interpretation->condition_estimate_max == 1.0 &&
           interpretation->condition_low_warning_threshold == HALA_ROBOTICS_KINEMATICS_CONDITION_WARNING_THRESHOLD &&
           interpretation->condition_estimate_note != NULL &&
           strstr(interpretation->condition_estimate_note, "condition_estimate") != NULL;
}

static bool hala_robotics_kinematics_result_interpretation_equals(
    const hala_robotics_kinematics_result_interpretation_t* lhs,
    const hala_robotics_kinematics_result_interpretation_t* rhs)
{
    return hala_robotics_kinematics_result_interpretation_ready(lhs) &&
           hala_robotics_kinematics_result_interpretation_ready(rhs) &&
           strcmp(lhs->condition_metric_id, rhs->condition_metric_id) == 0 &&
           strcmp(lhs->condition_estimate_formula, rhs->condition_estimate_formula) == 0 &&
           lhs->condition_estimate_min == rhs->condition_estimate_min &&
           lhs->condition_estimate_max == rhs->condition_estimate_max &&
           lhs->condition_low_warning_threshold == rhs->condition_low_warning_threshold &&
           strcmp(lhs->condition_estimate_note, rhs->condition_estimate_note) == 0;
}

static bool hala_robotics_kinematics_foundation_readiness_ready(
    const hala_robotics_kinematics_foundation_readiness_t* readiness)
{
    size_t index;

    if (readiness == NULL || readiness->abi_version != HALA_ROBOTICS_KINEMATICS_ABI_VERSION) {
        return false;
    }

    if (readiness->current_stage != HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE ||
        readiness->promotion_target != HALA_ROBOTICS_KINEMATICS_STAGE_FIRST_BATCH) {
        return false;
    }
    if (fabs(readiness->frozen_object_coverage_ratio - 1.0) > 1e-12 ||
        fabs(readiness->workflow_coverage_ratio - 1.0) > 1e-12 ||
        fabs(readiness->public_sample_contract_coverage_ratio - 1.0) > 1e-12 ||
        fabs(readiness->public_sample_acceptance_pass_ratio - 1.0) > 1e-12 ||
        fabs(readiness->workspace_route_coverage_ratio - 1.0) > 1e-12 ||
        fabs(readiness->shared_reuse_coverage_ratio - 1.0) > 1e-12 ||
        fabs(readiness->bridge_exit_coverage_ratio - 1.0) > 1e-12 ||
        fabs(readiness->hardware_lane_coverage_ratio - 1.0) > 1e-12 ||
        fabs(readiness->promotion_rule_coverage_ratio - 1.0) > 1e-12) {
        return false;
    }
    if (!hala_robotics_kinematics_value_is_finite(readiness->min_condition_estimate) ||
        readiness->min_condition_estimate < 0.10 ||
        readiness->min_condition_estimate > 1.0) {
        return false;
    }
    if (!hala_robotics_kinematics_value_is_finite(readiness->min_performance_score) ||
        readiness->min_performance_score <= 0.0 ||
        readiness->min_performance_score > 1.0) {
        return false;
    }
    if (readiness->gate_count != (int32_t)HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(
            HALA_ROBOTICS_KINEMATICS_FOUNDATION_GATE_IDS) ||
        readiness->blocking_item_count != 0 ||
        !readiness->promotion_ready ||
        !hala_robotics_kinematics_string_has_text(readiness->summary)) {
        return false;
    }

    for (index = 0u; index < (size_t)readiness->gate_count; ++index) {
        if (readiness->gate_ids[index] == NULL ||
            strcmp(readiness->gate_ids[index], HALA_ROBOTICS_KINEMATICS_FOUNDATION_GATE_IDS[index]) != 0 ||
            !readiness->gate_statuses[index]) {
            return false;
        }
    }

    return true;
}

static bool hala_robotics_kinematics_package_contract_ready(
    const hala_robotics_kinematics_package_t* package,
    hala_robotics_kinematics_package_kind_t expected_kind,
    const char* expected_path,
    const hala_robotics_kinematics_acceptance_case_t* expected_case,
    const hala_robotics_kinematics_explain_report_t* expected_report)
{
    static const char* const HALA_ROBOTICS_KINEMATICS_PACKAGE_FIXED_DIAGNOSTICS[] = {
        "runtime.error_model",
        "runtime.diagnostic_tags",
        "memory.object_pool",
        "array.tensor_sparse_container",
        "numeric.special_function_core",
        "dual_role_ready"
    };

    if (package == NULL || expected_path == NULL || expected_case == NULL || expected_report == NULL) {
        return false;
    }

    if (!hala_robotics_kinematics_string_has_text(package->package_name) ||
        strcmp(package->package_path, expected_path) != 0 ||
        package->package_kind != expected_kind ||
        package->object_handle != NULL ||
        package->acceptance_case != expected_case ||
        package->report != expected_report) {
        return false;
    }
    if (!hala_robotics_kinematics_tag_array_equals(
            package->entry_targets,
            package->entry_target_count,
            HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
            HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS))) {
        return false;
    }
    if ((size_t)package->reference_alignment_count !=
            HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_REFERENCE_ALIGNMENT) ||
        strncmp(package->reference_alignment[0], HALA_ROBOTICS_KINEMATICS_REFERENCE_ALIGNMENT[0].value,
                HALA_ROBOTICS_KINEMATICS_LABEL_CAP) != 0 ||
        strncmp(package->reference_alignment[1], HALA_ROBOTICS_KINEMATICS_REFERENCE_ALIGNMENT[1].value,
                HALA_ROBOTICS_KINEMATICS_LABEL_CAP) != 0 ||
        strncmp(package->reference_alignment[2], HALA_ROBOTICS_KINEMATICS_REFERENCE_ALIGNMENT[2].value,
                HALA_ROBOTICS_KINEMATICS_LABEL_CAP) != 0) {
        return false;
    }
    if (package->diagnostic_tag_count < (int32_t)HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(
            HALA_ROBOTICS_KINEMATICS_PACKAGE_FIXED_DIAGNOSTICS)) {
        return false;
    }
    if (!hala_robotics_kinematics_tag_array_equals(
            package->diagnostic_tags,
            (int32_t)HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(
                HALA_ROBOTICS_KINEMATICS_PACKAGE_FIXED_DIAGNOSTICS),
            HALA_ROBOTICS_KINEMATICS_PACKAGE_FIXED_DIAGNOSTICS,
            HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_PACKAGE_FIXED_DIAGNOSTICS))) {
        return false;
    }
    if (!hala_robotics_kinematics_string_has_text(expected_case->explanation_template) ||
        !hala_robotics_kinematics_string_has_text(expected_report->public_template_name) ||
        strcmp(expected_report->public_template_name, expected_case->explanation_template) != 0) {
        return false;
    }
    if (strcmp(package->bridge_scope, expected_report->bridge_scope) != 0 ||
        strcmp(package->replacement_plan, expected_report->replacement_plan) != 0 ||
        strcmp(package->exit_condition, expected_report->exit_condition) != 0) {
        return false;
    }

    return true;
}

static bool hala_robotics_kinematics_public_sample_package_ready(
    const hala_robotics_kinematics_public_sample_package_t* package,
    size_t index)
{
    const hala_robotics_kinematics_public_sample_contract_t* contract =
        hala_robotics_kinematics_public_sample_contract_at(index);
    const hala_robotics_kinematics_acceptance_case_t* acceptance_case =
        hala_robotics_kinematics_acceptance_case_at(index);

    if (package == NULL || contract == NULL || acceptance_case == NULL) {
        return false;
    }

    if (package->abi_version != HALA_ROBOTICS_KINEMATICS_ABI_VERSION ||
        package->contract != contract ||
        package->acceptance_case != acceptance_case ||
        package->pose_record.abi_version != HALA_ROBOTICS_KINEMATICS_ABI_VERSION ||
        package->acceptance_summary.abi_version != HALA_ROBOTICS_KINEMATICS_ABI_VERSION ||
        package->explain_report.abi_version != HALA_ROBOTICS_KINEMATICS_ABI_VERSION ||
        package->ready_for_freeze != package->explain_report.ready_for_freeze ||
        !package->ready_for_freeze ||
        package->explain_report.public_contract_level != HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC) {
        return false;
    }
    if (!hala_robotics_kinematics_string_has_text(contract->template_id) ||
        !hala_robotics_kinematics_string_has_text(acceptance_case->explanation_template) ||
        !hala_robotics_kinematics_string_has_text(package->explain_report.public_template_name) ||
        strcmp(contract->template_id, acceptance_case->explanation_template) != 0 ||
        strcmp(package->explain_report.public_template_name, contract->template_id) != 0) {
        return false;
    }

    return hala_robotics_kinematics_package_contract_ready(
               &package->result_package,
               HALA_ROBOTICS_KINEMATICS_PACKAGE_RESULT_OBJECT,
               contract->result_package_path,
               acceptance_case,
               &package->explain_report) &&
           hala_robotics_kinematics_package_contract_ready(
               &package->cache_package,
               HALA_ROBOTICS_KINEMATICS_PACKAGE_CACHE,
               contract->cache_package_path,
               acceptance_case,
               &package->explain_report) &&
           hala_robotics_kinematics_package_contract_ready(
               &package->scenario_package,
               HALA_ROBOTICS_KINEMATICS_PACKAGE_SCENARIO,
               contract->scenario_package_path,
               acceptance_case,
               &package->explain_report);
}

hala_status_t hala_robotics_kinematics_foundation_readiness_build(
    hala_robotics_kinematics_foundation_readiness_t* out_readiness)
{
    hala_robotics_kinematics_workspace_t workspace;
    hala_robotics_kinematics_acceptance_gate_t gate;
    hala_robotics_kinematics_acceptance_summary_t summary;
    hala_robotics_kinematics_explain_report_t report;
    hala_robotics_kinematics_stage_manifest_t manifest;
    bool first_sample = true;
    size_t covered_frozen_objects = 0u;
    size_t covered_workflows = 0u;
    size_t ready_sample_contracts = 0u;
    size_t accepted_public_samples = 0u;
    size_t ready_workspace_routes = 0u;
    size_t ready_shared_reuse_points = 0u;
    size_t ready_bridges = 0u;
    size_t covered_hardware_lanes = 0u;
    size_t covered_promotion_rules = 0u;
    size_t index;
    bool gate_passed;

    if (out_readiness == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    memset(out_readiness, 0, sizeof(*out_readiness));
    out_readiness->abi_version = HALA_ROBOTICS_KINEMATICS_ABI_VERSION;
    out_readiness->current_stage = HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE;
    out_readiness->promotion_target = HALA_ROBOTICS_KINEMATICS_STAGE_FIRST_BATCH;

    for (index = 0u; index < hala_robotics_kinematics_formal_object_count(); ++index) {
        const hala_robotics_kinematics_formal_object_t* object = hala_robotics_kinematics_formal_object_at(index);
        if (object != NULL &&
            hala_robotics_kinematics_string_array_contains(
                HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS,
                HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS),
                object->object_id)) {
            covered_frozen_objects += 1u;
        }
    }

    for (index = 0u; index < HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_WORKFLOWS); ++index) {
        const hala_robotics_kinematics_workflow_contract_t* workflow = &HALA_ROBOTICS_KINEMATICS_WORKFLOWS[index];
        if (workflow != NULL &&
            hala_robotics_kinematics_string_array_contains(
                HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
                HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL),
                workflow->workflow_id)) {
            covered_workflows += 1u;
        }
    }

    for (index = 0u; index < hala_robotics_kinematics_public_sample_contract_count(); ++index) {
        if (hala_robotics_kinematics_public_sample_contract_ready(
                hala_robotics_kinematics_public_sample_contract_at(index))) {
            ready_sample_contracts += 1u;
        }
    }

    for (index = 0u; index < hala_robotics_kinematics_workspace_entry_route_count(); ++index) {
        if (hala_robotics_kinematics_workspace_route_ready(
                hala_robotics_kinematics_workspace_entry_route_at(index))) {
            ready_workspace_routes += 1u;
        }
    }

    for (index = 0u; index < hala_robotics_kinematics_shared_foundation_reuse_point_count(); ++index) {
        if (hala_robotics_kinematics_shared_reuse_point_ready(
                hala_robotics_kinematics_shared_foundation_reuse_point_at(index))) {
            ready_shared_reuse_points += 1u;
        }
    }

    for (index = 0u; index < hala_robotics_kinematics_external_bridge_count(); ++index) {
        if (hala_robotics_kinematics_external_bridge_ready(
                hala_robotics_kinematics_external_bridge_at(index))) {
            ready_bridges += 1u;
        }
    }

    for (index = 0u; index < HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANES); ++index) {
        if (hala_robotics_kinematics_string_array_contains(
                HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANES,
                hala_robotics_kinematics_hardware_evaluation_lane_count(),
                HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANES[index])) {
            covered_hardware_lanes += 1u;
        }
    }

    for (index = 0u; index < HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_PROMOTION_RULE_IDS); ++index) {
        const hala_robotics_kinematics_promotion_rule_t* rule =
            hala_robotics_kinematics_promotion_rule_find(HALA_ROBOTICS_KINEMATICS_PROMOTION_RULE_IDS[index]);
        if (rule != NULL) {
            covered_promotion_rules += 1u;
        }
        if (index == 0u && rule != NULL) {
            out_readiness->promotion_target = rule->target_stage;
        }
    }

    hala_robotics_kinematics_workspace_default(&workspace);
    hala_robotics_kinematics_acceptance_gate_default(&gate);
    for (index = 0u; index < hala_robotics_kinematics_acceptance_case_count(); ++index) {
        memset(&summary, 0, sizeof(summary));
        memset(&report, 0, sizeof(report));
        if (hala_robotics_kinematics_run_acceptance_case_by_index(
                &workspace,
                index,
                &gate,
                &summary,
                &report) != HALA_OK) {
            return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_STATE);
        }
        if (report.ready_for_freeze) {
            accepted_public_samples += 1u;
        }
        if (first_sample || summary.min_condition_estimate < out_readiness->min_condition_estimate) {
            out_readiness->min_condition_estimate = summary.min_condition_estimate;
        }
        if (first_sample || report.performance_score < out_readiness->min_performance_score) {
            out_readiness->min_performance_score = report.performance_score;
        }
        first_sample = false;
    }

    out_readiness->frozen_object_coverage_ratio = hala_robotics_kinematics_safe_ratio(
        covered_frozen_objects,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS));
    out_readiness->workflow_coverage_ratio = hala_robotics_kinematics_safe_ratio(
        covered_workflows,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL));
    out_readiness->public_sample_contract_coverage_ratio = hala_robotics_kinematics_safe_ratio(
        ready_sample_contracts,
        hala_robotics_kinematics_public_sample_contract_count());
    out_readiness->public_sample_acceptance_pass_ratio = hala_robotics_kinematics_safe_ratio(
        accepted_public_samples,
        hala_robotics_kinematics_acceptance_case_count());
    out_readiness->workspace_route_coverage_ratio = hala_robotics_kinematics_safe_ratio(
        ready_workspace_routes,
        hala_robotics_kinematics_workspace_entry_route_count());
    out_readiness->shared_reuse_coverage_ratio = hala_robotics_kinematics_safe_ratio(
        ready_shared_reuse_points,
        hala_robotics_kinematics_shared_foundation_reuse_point_count());
    out_readiness->bridge_exit_coverage_ratio = hala_robotics_kinematics_safe_ratio(
        ready_bridges,
        hala_robotics_kinematics_external_bridge_count());
    out_readiness->hardware_lane_coverage_ratio = hala_robotics_kinematics_safe_ratio(
        covered_hardware_lanes,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANES));
    out_readiness->promotion_rule_coverage_ratio = hala_robotics_kinematics_safe_ratio(
        covered_promotion_rules,
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_PROMOTION_RULE_IDS));

    hala_robotics_kinematics_manifest_default(&manifest);

    gate_passed = out_readiness->frozen_object_coverage_ratio >= 1.0;
    if (!hala_robotics_kinematics_foundation_readiness_push_gate(
            out_readiness, HALA_ROBOTICS_KINEMATICS_FOUNDATION_GATE_IDS[0], gate_passed)) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_RESOURCE);
    }
    gate_passed = out_readiness->workflow_coverage_ratio >= 1.0;
    if (!hala_robotics_kinematics_foundation_readiness_push_gate(
            out_readiness, HALA_ROBOTICS_KINEMATICS_FOUNDATION_GATE_IDS[1], gate_passed)) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_RESOURCE);
    }
    gate_passed = out_readiness->public_sample_contract_coverage_ratio >= 1.0;
    if (!hala_robotics_kinematics_foundation_readiness_push_gate(
            out_readiness, HALA_ROBOTICS_KINEMATICS_FOUNDATION_GATE_IDS[2], gate_passed)) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_RESOURCE);
    }
    gate_passed = out_readiness->public_sample_acceptance_pass_ratio >= 1.0;
    if (!hala_robotics_kinematics_foundation_readiness_push_gate(
            out_readiness, HALA_ROBOTICS_KINEMATICS_FOUNDATION_GATE_IDS[3], gate_passed)) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_RESOURCE);
    }
    gate_passed = out_readiness->workspace_route_coverage_ratio >= 1.0;
    if (!hala_robotics_kinematics_foundation_readiness_push_gate(
            out_readiness, HALA_ROBOTICS_KINEMATICS_FOUNDATION_GATE_IDS[4], gate_passed)) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_RESOURCE);
    }
    gate_passed = out_readiness->shared_reuse_coverage_ratio >= 1.0;
    if (!hala_robotics_kinematics_foundation_readiness_push_gate(
            out_readiness, HALA_ROBOTICS_KINEMATICS_FOUNDATION_GATE_IDS[5], gate_passed)) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_RESOURCE);
    }
    gate_passed = out_readiness->bridge_exit_coverage_ratio >= 1.0 &&
                  hala_robotics_kinematics_external_bridge_policy_ready(
                      hala_robotics_kinematics_external_bridge_policy());
    if (!hala_robotics_kinematics_foundation_readiness_push_gate(
            out_readiness, HALA_ROBOTICS_KINEMATICS_FOUNDATION_GATE_IDS[6], gate_passed)) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_RESOURCE);
    }
    gate_passed = out_readiness->hardware_lane_coverage_ratio >= 1.0;
    if (!hala_robotics_kinematics_foundation_readiness_push_gate(
            out_readiness, HALA_ROBOTICS_KINEMATICS_FOUNDATION_GATE_IDS[7], gate_passed)) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_RESOURCE);
    }
    gate_passed = out_readiness->promotion_rule_coverage_ratio >= 1.0;
    if (!hala_robotics_kinematics_foundation_readiness_push_gate(
            out_readiness, HALA_ROBOTICS_KINEMATICS_FOUNDATION_GATE_IDS[8], gate_passed)) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_RESOURCE);
    }
    gate_passed = hala_robotics_kinematics_stage_manifest_alignment_ready(&manifest);
    if (!hala_robotics_kinematics_foundation_readiness_push_gate(
            out_readiness, HALA_ROBOTICS_KINEMATICS_FOUNDATION_GATE_IDS[9], gate_passed)) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_RESOURCE);
    }

    out_readiness->promotion_ready = out_readiness->blocking_item_count == 0;
    snprintf(out_readiness->summary,
             sizeof(out_readiness->summary),
             "stage=%s promotion_target=%s gates=%d blocked=%d ready=%s cond=%.6f perf=%.6f",
             hala_robotics_kinematics_stage_name(out_readiness->current_stage),
             hala_robotics_kinematics_stage_name(out_readiness->promotion_target),
             out_readiness->gate_count,
             out_readiness->blocking_item_count,
             out_readiness->promotion_ready ? "true" : "false",
             out_readiness->min_condition_estimate,
             out_readiness->min_performance_score);

    return HALA_OK;
}

int hala_robotics_kinematics_foundation_readiness_format(
    const hala_robotics_kinematics_foundation_readiness_t* readiness,
    char* buffer,
    size_t buffer_size)
{
    int written;
    int32_t index;
    size_t used = 0u;

    if (readiness == NULL || buffer == NULL || buffer_size == 0u) {
        return -1;
    }

    buffer[0] = '\0';
    written = snprintf(buffer + used,
                       buffer_size - used,
                       "hala.robotics.kinematics.foundation_readiness\n"
                       "stage=%s\n"
                       "promotion_target=%s\n"
                       "frozen_object_coverage=%.6f\n"
                       "workflow_coverage=%.6f\n"
                       "public_sample_contract_coverage=%.6f\n"
                       "public_sample_acceptance=%.6f\n"
                       "workspace_route_coverage=%.6f\n"
                       "shared_reuse_coverage=%.6f\n"
                       "bridge_exit_coverage=%.6f\n"
                       "hardware_lane_coverage=%.6f\n"
                       "promotion_rule_coverage=%.6f\n"
                       "min_condition_estimate=%.6f\n"
                       "min_performance_score=%.6f\n"
                       "promotion_ready=%s\n"
                       "summary=%s\n",
                       hala_robotics_kinematics_stage_name(readiness->current_stage),
                       hala_robotics_kinematics_stage_name(readiness->promotion_target),
                       readiness->frozen_object_coverage_ratio,
                       readiness->workflow_coverage_ratio,
                       readiness->public_sample_contract_coverage_ratio,
                       readiness->public_sample_acceptance_pass_ratio,
                       readiness->workspace_route_coverage_ratio,
                       readiness->shared_reuse_coverage_ratio,
                       readiness->bridge_exit_coverage_ratio,
                       readiness->hardware_lane_coverage_ratio,
                       readiness->promotion_rule_coverage_ratio,
                       readiness->min_condition_estimate,
                       readiness->min_performance_score,
                       readiness->promotion_ready ? "true" : "false",
                       readiness->summary);
    if (written < 0 || (size_t)written >= (buffer_size - used)) {
        return -1;
    }
    used += (size_t)written;

    for (index = 0; index < readiness->gate_count; ++index) {
        written = snprintf(buffer + used,
                           buffer_size - used,
                           "gate[%d]=%s:%s\n",
                           (int)index,
                           readiness->gate_ids[index],
                           readiness->gate_statuses[index] ? "pass" : "fail");
        if (written < 0 || (size_t)written >= (buffer_size - used)) {
            return -1;
        }
        used += (size_t)written;
    }

    for (index = 0; index < readiness->blocking_item_count; ++index) {
        written = snprintf(buffer + used,
                           buffer_size - used,
                           "blocking[%d]=%s\n",
                           (int)index,
                           readiness->blocking_items[index]);
        if (written < 0 || (size_t)written >= (buffer_size - used)) {
            return -1;
        }
        used += (size_t)written;
    }

    return (int)used;
}

void hala_robotics_kinematics_foundation_workspace_entry_release(
    hala_robotics_kinematics_foundation_workspace_entry_t* entry)
{
    size_t index;

    if (entry == NULL) {
        return;
    }

    if (entry->abi_version == HALA_ROBOTICS_KINEMATICS_ABI_VERSION &&
        entry->public_sample_package_count <= HALA_ROBOTICS_KINEMATICS_FOUNDATION_PUBLIC_SAMPLE_MAX) {
        for (index = 0u; index < entry->public_sample_package_count; ++index) {
            hala_robotics_kinematics_public_sample_package_release(&entry->public_sample_packages[index]);
        }
    }

    memset(entry, 0, sizeof(*entry));
}

hala_status_t hala_robotics_kinematics_foundation_workspace_entry_build(
    hala_robotics_kinematics_foundation_workspace_entry_t* out_entry)
{
    size_t index;
    hala_status_t status;

    if (out_entry == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    if (out_entry->abi_version == HALA_ROBOTICS_KINEMATICS_ABI_VERSION) {
        hala_robotics_kinematics_foundation_workspace_entry_release(out_entry);
    } else {
        memset(out_entry, 0, sizeof(*out_entry));
    }
    out_entry->abi_version = HALA_ROBOTICS_KINEMATICS_ABI_VERSION;
    out_entry->entry_id = HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ID;
    out_entry->foundation_packet = hala_robotics_kinematics_foundation_packet();
    hala_robotics_kinematics_manifest_default(&out_entry->stage_manifest);
    out_entry->route_contracts = HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES;
    out_entry->route_contract_count = HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES);
    out_entry->public_sample_contracts = HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS;
    out_entry->public_sample_contract_count =
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS);
    out_entry->public_sample_inventory = HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_INVENTORY;
    out_entry->public_sample_inventory_count =
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_INVENTORY);
    out_entry->integration_targets = HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS;
    out_entry->integration_target_count =
        HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS);
    out_entry->asset_path = HALA_ROBOTICS_KINEMATICS_ASSET_PATHS[1];
    out_entry->result_interpretation = out_entry->foundation_packet->result_interpretation;

    if (out_entry->public_sample_contract_count > HALA_ROBOTICS_KINEMATICS_FOUNDATION_PUBLIC_SAMPLE_MAX) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_RESOURCE);
    }

    for (index = 0u; index < out_entry->public_sample_contract_count; ++index) {
        out_entry->public_sample_assets[out_entry->public_sample_asset_count++] =
            HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[index].asset_path;
        status = hala_robotics_kinematics_public_sample_package_build(
            NULL,
            index,
            &out_entry->public_sample_packages[out_entry->public_sample_package_count]);
        if (status != HALA_OK) {
            hala_robotics_kinematics_foundation_workspace_entry_release(out_entry);
            return status;
        }
        out_entry->public_sample_package_count += 1u;
    }

    for (index = 0u; index < HALA_ROBOTICS_KINEMATICS_ARRAY_COUNT(HALA_ROBOTICS_KINEMATICS_TEMPLATE_ASSETS); ++index) {
        if (HALA_ROBOTICS_KINEMATICS_TEMPLATE_ASSETS[index].commitment != HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC) {
            continue;
        }
        if (out_entry->template_asset_count >= HALA_ROBOTICS_KINEMATICS_FOUNDATION_TEMPLATE_ASSET_MAX) {
            return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_RESOURCE);
        }
        out_entry->template_assets[out_entry->template_asset_count++] =
            HALA_ROBOTICS_KINEMATICS_TEMPLATE_ASSETS[index].asset_path;
    }

    status = hala_robotics_kinematics_foundation_readiness_build(&out_entry->readiness);
    if (status != HALA_OK) {
        hala_robotics_kinematics_foundation_workspace_entry_release(out_entry);
        return status;
    }

    status = hala_robotics_kinematics_foundation_workspace_entry_validate(out_entry);
    if (status != HALA_OK) {
        hala_robotics_kinematics_foundation_workspace_entry_release(out_entry);
    }
    return status;
}

hala_status_t hala_robotics_kinematics_foundation_workspace_entry_validate(
    const hala_robotics_kinematics_foundation_workspace_entry_t* entry)
{
    size_t index;
    size_t public_template_count = 0u;
    const hala_robotics_kinematics_foundation_packet_t* packet;

    if (entry == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    packet = hala_robotics_kinematics_foundation_packet();
    if (packet == NULL) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_STATE);
    }
    if (entry->abi_version != HALA_ROBOTICS_KINEMATICS_ABI_VERSION ||
        entry->entry_id == NULL ||
        strcmp(entry->entry_id, HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ID) != 0 ||
        entry->foundation_packet != packet ||
        !hala_robotics_kinematics_stage_manifest_alignment_ready(&entry->stage_manifest) ||
        !hala_robotics_kinematics_stage_manifest_equals(&entry->stage_manifest, &packet->stage_manifest) ||
        entry->route_contracts != packet->workspace_entry_routes ||
        entry->route_contract_count != packet->workspace_entry_route_count ||
        entry->public_sample_contracts != packet->public_sample_contracts ||
        entry->public_sample_contract_count != packet->public_sample_contract_count ||
        entry->public_sample_inventory != packet->public_sample_inventory ||
        entry->public_sample_inventory_count != packet->public_sample_inventory_count ||
        entry->integration_targets != packet->integration_targets ||
        entry->integration_target_count != packet->integration_target_count ||
        entry->asset_path == NULL ||
        strcmp(entry->asset_path, HALA_ROBOTICS_KINEMATICS_ASSET_PATHS[1]) != 0 ||
        !hala_robotics_kinematics_result_interpretation_equals(
            &entry->result_interpretation,
            &packet->result_interpretation) ||
        entry->public_sample_asset_count != packet->public_sample_contract_count ||
        entry->public_sample_package_count != packet->public_sample_contract_count ||
        !hala_robotics_kinematics_foundation_readiness_ready(&entry->readiness)) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_STATE);
    }

    for (index = 0u; index < entry->public_sample_asset_count; ++index) {
        if (entry->public_sample_assets[index] == NULL ||
            strcmp(entry->public_sample_assets[index], packet->public_sample_contracts[index].asset_path) != 0 ||
            !hala_robotics_kinematics_public_sample_package_ready(&entry->public_sample_packages[index], index)) {
            return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_STATE);
        }
    }

    for (index = 0u; index < packet->template_asset_count; ++index) {
        if (packet->template_assets[index].commitment != HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC) {
            continue;
        }
        if (public_template_count >= entry->template_asset_count ||
            entry->template_assets[public_template_count] == NULL ||
            strcmp(entry->template_assets[public_template_count],
                   packet->template_assets[index].asset_path) != 0) {
            return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_STATE);
        }
        public_template_count += 1u;
    }
    if (entry->template_asset_count != public_template_count) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_STATE);
    }

    return HALA_OK;
}

void hala_robotics_kinematics_foundation_manifest_release(
    hala_robotics_kinematics_foundation_manifest_t* manifest)
{
    if (manifest == NULL) {
        return;
    }

    if (manifest->abi_version == HALA_ROBOTICS_KINEMATICS_ABI_VERSION) {
        hala_robotics_kinematics_foundation_workspace_entry_release(&manifest->workspace_entry);
    }

    memset(manifest, 0, sizeof(*manifest));
}

hala_status_t hala_robotics_kinematics_foundation_manifest_build(
    hala_robotics_kinematics_foundation_manifest_t* out_manifest)
{
    hala_status_t status;
    const hala_robotics_kinematics_foundation_packet_t* packet;

    if (out_manifest == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    if (out_manifest->abi_version == HALA_ROBOTICS_KINEMATICS_ABI_VERSION) {
        hala_robotics_kinematics_foundation_manifest_release(out_manifest);
    } else {
        memset(out_manifest, 0, sizeof(*out_manifest));
    }
    out_manifest->abi_version = HALA_ROBOTICS_KINEMATICS_ABI_VERSION;

    packet = hala_robotics_kinematics_foundation_packet();
    if (packet == NULL) {
        hala_robotics_kinematics_foundation_manifest_release(out_manifest);
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_STATE);
    }

    out_manifest->foundation_asset_path = HALA_ROBOTICS_KINEMATICS_ASSET_PATH_FOUNDATION_JSON;
    out_manifest->foundation_packet = packet;
    out_manifest->stage_manifest = packet->stage_manifest;
    status = hala_robotics_kinematics_foundation_readiness_build(&out_manifest->foundation_readiness);
    if (status != HALA_OK) {
        hala_robotics_kinematics_foundation_manifest_release(out_manifest);
        return status;
    }

    status = hala_robotics_kinematics_foundation_workspace_entry_build(&out_manifest->workspace_entry);
    if (status != HALA_OK) {
        hala_robotics_kinematics_foundation_manifest_release(out_manifest);
        return status;
    }

    if (out_manifest->workspace_entry.foundation_packet != packet ||
        out_manifest->workspace_entry.public_sample_contracts != packet->public_sample_contracts ||
        out_manifest->workspace_entry.public_sample_contract_count != packet->public_sample_contract_count ||
        out_manifest->workspace_entry.route_contracts != packet->workspace_entry_routes ||
        out_manifest->workspace_entry.route_contract_count != packet->workspace_entry_route_count ||
        out_manifest->workspace_entry.readiness.promotion_ready !=
            out_manifest->foundation_readiness.promotion_ready) {
        hala_robotics_kinematics_foundation_manifest_release(out_manifest);
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_STATE);
    }

    out_manifest->foundation_ready = out_manifest->foundation_readiness.promotion_ready;
    out_manifest->public_sample_contracts = packet->public_sample_contracts;
    out_manifest->public_sample_contract_count = packet->public_sample_contract_count;
    out_manifest->public_sample_packages = out_manifest->workspace_entry.public_sample_packages;
    out_manifest->public_sample_package_count = out_manifest->workspace_entry.public_sample_package_count;
    out_manifest->route_contracts = out_manifest->workspace_entry.route_contracts;
    out_manifest->route_contract_count = out_manifest->workspace_entry.route_contract_count;
    out_manifest->shared_foundation_reuse_points = packet->shared_foundation_reuse_points;
    out_manifest->shared_foundation_reuse_point_count = packet->shared_foundation_reuse_point_count;
    out_manifest->foundation_backflow_targets = packet->foundation_backflow_targets;
    out_manifest->foundation_backflow_target_count = packet->foundation_backflow_target_count;
    out_manifest->shared_foundation_alignment = packet->shared_foundation_alignment;
    out_manifest->shared_foundation_alignment_count = packet->shared_foundation_alignment_count;
    out_manifest->reference_alignment = packet->reference_alignment;
    out_manifest->reference_alignment_count = packet->reference_alignment_count;
    out_manifest->external_bridge_policy = packet->external_bridge_policy;
    out_manifest->result_interpretation = packet->result_interpretation;
    out_manifest->hardware_evaluation_lanes = packet->hardware_evaluation_lanes;
    out_manifest->hardware_evaluation_lane_count = packet->hardware_evaluation_lane_count;
    status = hala_robotics_kinematics_foundation_manifest_validate(out_manifest);
    if (status != HALA_OK) {
        hala_robotics_kinematics_foundation_manifest_release(out_manifest);
    }
    return status;
}

hala_status_t hala_robotics_kinematics_foundation_manifest_validate(
    const hala_robotics_kinematics_foundation_manifest_t* manifest)
{
    const hala_robotics_kinematics_foundation_packet_t* packet;

    if (manifest == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    packet = hala_robotics_kinematics_foundation_packet();
    if (packet == NULL) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_STATE);
    }

    if (manifest->abi_version != HALA_ROBOTICS_KINEMATICS_ABI_VERSION ||
        !manifest->foundation_ready ||
        manifest->foundation_asset_path == NULL ||
        strcmp(manifest->foundation_asset_path, HALA_ROBOTICS_KINEMATICS_ASSET_PATH_FOUNDATION_JSON) != 0 ||
        manifest->foundation_packet != packet ||
        !hala_robotics_kinematics_stage_manifest_alignment_ready(&manifest->stage_manifest) ||
        !hala_robotics_kinematics_stage_manifest_equals(&manifest->stage_manifest, &packet->stage_manifest) ||
        !hala_robotics_kinematics_foundation_readiness_ready(&manifest->foundation_readiness) ||
        manifest->foundation_ready != manifest->foundation_readiness.promotion_ready ||
        manifest->public_sample_contracts != packet->public_sample_contracts ||
        manifest->public_sample_contract_count != packet->public_sample_contract_count ||
        manifest->public_sample_packages != manifest->workspace_entry.public_sample_packages ||
        manifest->public_sample_package_count != manifest->workspace_entry.public_sample_package_count ||
        manifest->route_contracts != manifest->workspace_entry.route_contracts ||
        manifest->route_contract_count != manifest->workspace_entry.route_contract_count ||
        manifest->shared_foundation_reuse_points != packet->shared_foundation_reuse_points ||
        manifest->shared_foundation_reuse_point_count != packet->shared_foundation_reuse_point_count ||
        !hala_robotics_kinematics_string_array_equals(
            manifest->foundation_backflow_targets,
            manifest->foundation_backflow_target_count,
            packet->foundation_backflow_targets,
            packet->foundation_backflow_target_count) ||
        manifest->shared_foundation_alignment != packet->shared_foundation_alignment ||
        manifest->shared_foundation_alignment_count != packet->shared_foundation_alignment_count ||
        manifest->reference_alignment != packet->reference_alignment ||
        manifest->reference_alignment_count != packet->reference_alignment_count ||
        !hala_robotics_kinematics_external_bridge_policy_equals(
            &manifest->external_bridge_policy,
            &packet->external_bridge_policy) ||
        !hala_robotics_kinematics_result_interpretation_equals(
            &manifest->result_interpretation,
            &packet->result_interpretation) ||
        !hala_robotics_kinematics_string_array_equals(
            manifest->hardware_evaluation_lanes,
            manifest->hardware_evaluation_lane_count,
            packet->hardware_evaluation_lanes,
            packet->hardware_evaluation_lane_count)) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_STATE);
    }

    if (hala_robotics_kinematics_foundation_workspace_entry_validate(&manifest->workspace_entry) != HALA_OK ||
        !hala_robotics_kinematics_stage_manifest_equals(
            &manifest->workspace_entry.stage_manifest,
            &manifest->stage_manifest) ||
        manifest->workspace_entry.readiness.current_stage != manifest->foundation_readiness.current_stage ||
        manifest->workspace_entry.readiness.promotion_target != manifest->foundation_readiness.promotion_target ||
        manifest->workspace_entry.readiness.gate_count != manifest->foundation_readiness.gate_count ||
        manifest->workspace_entry.readiness.blocking_item_count !=
            manifest->foundation_readiness.blocking_item_count ||
        manifest->workspace_entry.readiness.promotion_ready !=
            manifest->foundation_readiness.promotion_ready ||
        !hala_robotics_kinematics_result_interpretation_equals(
            &manifest->workspace_entry.result_interpretation,
            &manifest->result_interpretation)) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_STATE);
    }

    return HALA_OK;
}

int hala_robotics_kinematics_foundation_manifest_format(
    const hala_robotics_kinematics_foundation_manifest_t* manifest,
    char* buffer,
    size_t buffer_size)
{
    int written;
    size_t used = 0u;

    if (manifest == NULL || buffer == NULL || buffer_size == 0u) {
        return -1;
    }

    if (manifest->abi_version != HALA_ROBOTICS_KINEMATICS_ABI_VERSION ||
        manifest->foundation_packet == NULL ||
        manifest->foundation_asset_path == NULL ||
        manifest->workspace_entry.abi_version != HALA_ROBOTICS_KINEMATICS_ABI_VERSION ||
        manifest->workspace_entry.foundation_packet != manifest->foundation_packet ||
        manifest->workspace_entry.entry_id == NULL ||
        manifest->workspace_entry.asset_path == NULL) {
        return -1;
    }

    written = snprintf(buffer + used,
                       buffer_size - used,
                       "packet_id=%s\n"
                       "version=%s\n"
                       "stage=%s\n"
                       "foundation_asset_path=%s\n"
                       "foundation_ready=%s\n"
                       "workspace_entry=%s\n"
                       "workspace_asset=%s\n"
                       "promotion_target=%s\n"
                       "route_contracts=%u\n"
                       "public_sample_contracts=%u\n"
                       "public_sample_packages=%u\n"
                       "shared_foundation_reuse_points=%u\n"
                       "foundation_backflow_targets=%u\n"
                       "shared_foundation_alignment=%u\n"
                       "reference_alignment=%u\n"
                       "condition_metric_id=%s\n"
                       "hardware_evaluation_lanes=%u\n"
                       "readiness_summary=%s\n",
                       manifest->foundation_packet->packet_id,
                       manifest->foundation_packet->version_semantics,
                       hala_robotics_kinematics_stage_name(manifest->foundation_packet->stage),
                       manifest->foundation_asset_path,
                       manifest->foundation_ready ? "true" : "false",
                       manifest->workspace_entry.entry_id,
                       manifest->workspace_entry.asset_path,
                       hala_robotics_kinematics_stage_name(
                           manifest->foundation_readiness.promotion_target),
                       (unsigned)manifest->route_contract_count,
                       (unsigned)manifest->public_sample_contract_count,
                       (unsigned)manifest->public_sample_package_count,
                       (unsigned)manifest->shared_foundation_reuse_point_count,
                       (unsigned)manifest->foundation_backflow_target_count,
                       (unsigned)manifest->shared_foundation_alignment_count,
                       (unsigned)manifest->reference_alignment_count,
                       manifest->result_interpretation.condition_metric_id,
                       (unsigned)manifest->hardware_evaluation_lane_count,
                       manifest->foundation_readiness.summary);
    if (written < 0 || (size_t)written >= (buffer_size - used)) {
        return -1;
    }
    used += (size_t)written;

    return (int)used;
}

bool hala_robotics_kinematics_foundation_freeze_ready(void) {
    hala_robotics_kinematics_foundation_readiness_t readiness;
    return hala_robotics_kinematics_foundation_readiness_build(&readiness) == HALA_OK &&
           readiness.promotion_ready;
}

void hala_robotics_kinematics_manifest_default(hala_robotics_kinematics_stage_manifest_t* manifest) {
    if (manifest == NULL) {
        return;
    }

    *manifest = HALA_ROBOTICS_KINEMATICS_PACKET.stage_manifest;
}

void hala_robotics_kinematics_acceptance_gate_default(hala_robotics_kinematics_acceptance_gate_t* gate) {
    if (gate == NULL) {
        return;
    }

    gate->min_functionality_ratio = 1.0;
    gate->max_position_error = 1.0e-9;
    gate->max_orientation_error = 1.0e-9;
    gate->min_limit_margin = 1.0e-3;
    gate->min_condition_estimate = 0.10;
    gate->max_runtime_us = 5000.0;
}

hala_status_t hala_robotics_kinematics_joint_table_create(
    const hala_robotics_kinematics_workspace_t* workspace,
    int32_t joint_count,
    hala_robotics_kinematics_dh_convention_t convention,
    hala_robotics_kinematics_joint_table_t** out_table)
{
    hala_status_t status = HALA_OK;
    hala_robotics_kinematics_joint_table_t* table = NULL;
    int64_t shape_numeric[2];
    int64_t shape_joint_type[1];
    int64_t shape_label[2];
    hala_obj_pool_t* pool = NULL;

    if (out_table == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    *out_table = NULL;

    if (joint_count <= 0 || joint_count > HALA_ROBOTICS_KINEMATICS_MAX_JOINTS) {
        return HALA_ERR_INVALID_ARG;
    }
    if (convention != HALA_ROBOTICS_KINEMATICS_DH_STANDARD &&
        convention != HALA_ROBOTICS_KINEMATICS_DH_MODIFIED) {
        return HALA_ERR_INVALID_ARG;
    }

    if (workspace != NULL) {
        pool = workspace->joint_table_pool;
    }

    table = (hala_robotics_kinematics_joint_table_t*)hala_robotics_kinematics_pool_alloc(pool, sizeof(*table));
    if (table == NULL) {
        return HALA_ERR_ALLOC;
    }
    table->owner_pool = pool;
    table->abi_version = HALA_ROBOTICS_KINEMATICS_ABI_VERSION;
    table->semantic_version = HALA_ROBOTICS_VERSION_PACK(1, 0, 0);
    table->convention = convention;
    table->joint_count = joint_count;
    table->workflow_mask = HALA_ROBOTICS_KINEMATICS_FLOW_MODELING |
                           HALA_ROBOTICS_KINEMATICS_FLOW_SENSOR_LOADING |
                           HALA_ROBOTICS_KINEMATICS_FLOW_PLANNING_CONTROL;

    table->numeric_data = (double*)hala_calloc((size_t)joint_count * HALA_ROBOTICS_KINEMATICS_JOINT_NUMERIC_COLS, sizeof(double));
    table->joint_type_data = (int32_t*)hala_calloc((size_t)joint_count, sizeof(int32_t));
    table->joint_name_data = (uint8_t*)hala_calloc((size_t)joint_count, HALA_ROBOTICS_KINEMATICS_LABEL_CAP);
    table->link_name_data = (uint8_t*)hala_calloc((size_t)joint_count, HALA_ROBOTICS_KINEMATICS_LABEL_CAP);

    if (table->numeric_data == NULL || table->joint_type_data == NULL ||
        table->joint_name_data == NULL || table->link_name_data == NULL) {
        status = HALA_ERR_ALLOC;
        goto cleanup;
    }

    shape_numeric[0] = joint_count;
    shape_numeric[1] = HALA_ROBOTICS_KINEMATICS_JOINT_NUMERIC_COLS;
    shape_joint_type[0] = joint_count;
    shape_label[0] = joint_count;
    shape_label[1] = HALA_ROBOTICS_KINEMATICS_LABEL_CAP;

    hala_robotics_kinematics_dense_desc_init(&table->numeric_desc, table->numeric_data, HALA_SCALAR_F64, 2, shape_numeric);
    hala_robotics_kinematics_dense_desc_init(&table->joint_type_desc, table->joint_type_data, HALA_SCALAR_IDX32, 1, shape_joint_type);
    hala_robotics_kinematics_dense_desc_init(&table->joint_name_desc, table->joint_name_data, HALA_SCALAR_U8, 2, shape_label);
    hala_robotics_kinematics_dense_desc_init(&table->link_name_desc, table->link_name_data, HALA_SCALAR_U8, 2, shape_label);

    *out_table = table;
    return HALA_OK;

cleanup:
    hala_robotics_kinematics_joint_table_destroy(table);
    return status;
}

void hala_robotics_kinematics_joint_table_destroy(hala_robotics_kinematics_joint_table_t* table) {
    if (table == NULL) {
        return;
    }

    hala_free(table->numeric_data);
    hala_free(table->joint_type_data);
    hala_free(table->joint_name_data);
    hala_free(table->link_name_data);
    table->numeric_data = NULL;
    table->joint_type_data = NULL;
    table->joint_name_data = NULL;
    table->link_name_data = NULL;
    hala_robotics_kinematics_pool_free(table->owner_pool, table);
}

hala_status_t hala_robotics_kinematics_joint_table_set_row(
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
    const char* link_name)
{
    double* row;

    if (table == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (joint_index < 0 || joint_index >= table->joint_count) {
        return HALA_ERR_INDEX;
    }
    if (joint_type != HALA_ROBOTICS_KINEMATICS_JOINT_REVOLUTE &&
        joint_type != HALA_ROBOTICS_KINEMATICS_JOINT_PRISMATIC) {
        return HALA_ERR_INVALID_ARG;
    }
    if (upper_limit < lower_limit) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!hala_robotics_kinematics_value_is_finite(a) ||
        !hala_robotics_kinematics_value_is_finite(alpha) ||
        !hala_robotics_kinematics_value_is_finite(d) ||
        !hala_robotics_kinematics_value_is_finite(theta_offset) ||
        !hala_robotics_kinematics_value_is_finite(lower_limit) ||
        !hala_robotics_kinematics_value_is_finite(upper_limit) ||
        !hala_robotics_kinematics_value_is_finite(nominal_velocity) ||
        !hala_robotics_kinematics_value_is_finite(nominal_acceleration)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (nominal_velocity < 0.0 || nominal_acceleration < 0.0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!hala_robotics_kinematics_string_has_text(joint_name) ||
        !hala_robotics_kinematics_string_has_text(link_name)) {
        return HALA_ERR_INVALID_ARG;
    }

    row = table->numeric_data + ((size_t)joint_index * HALA_ROBOTICS_KINEMATICS_JOINT_NUMERIC_COLS);
    row[HALA_ROBOTICS_KINEMATICS_JOINT_COL_A] = a;
    row[HALA_ROBOTICS_KINEMATICS_JOINT_COL_ALPHA] = alpha;
    row[HALA_ROBOTICS_KINEMATICS_JOINT_COL_D] = d;
    row[HALA_ROBOTICS_KINEMATICS_JOINT_COL_THETA_OFFSET] = theta_offset;
    row[HALA_ROBOTICS_KINEMATICS_JOINT_COL_LOWER_LIMIT] = lower_limit;
    row[HALA_ROBOTICS_KINEMATICS_JOINT_COL_UPPER_LIMIT] = upper_limit;
    row[HALA_ROBOTICS_KINEMATICS_JOINT_COL_NOMINAL_VELOCITY] = nominal_velocity;
    row[HALA_ROBOTICS_KINEMATICS_JOINT_COL_NOMINAL_ACCELERATION] = nominal_acceleration;
    table->joint_type_data[joint_index] = (int32_t)joint_type;
    hala_robotics_kinematics_label_copy(table->joint_name_data, joint_index, joint_name);
    hala_robotics_kinematics_label_copy(table->link_name_data, joint_index, link_name);
    return HALA_OK;
}

hala_status_t hala_robotics_kinematics_object_create(
    const hala_robotics_kinematics_workspace_t* workspace,
    const char* object_id,
    const char* robot_name,
    const char* base_frame,
    const char* tool_frame,
    hala_robotics_kinematics_joint_table_t* joint_table,
    const double* home_values,
    hala_robotics_kinematics_object_t** out_object)
{
    hala_robotics_kinematics_object_t* object_handle = NULL;
    hala_status_t status = HALA_OK;
    int64_t shape_home[1];
    int64_t shape_cache[3];
    hala_obj_pool_t* object_pool = NULL;
    hala_page_pool_t* cache_pool = NULL;

    if (out_object == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    *out_object = NULL;
    if (joint_table == NULL || home_values == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (joint_table->joint_count <= 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!hala_robotics_kinematics_string_has_text(object_id) ||
        !hala_robotics_kinematics_string_has_text(robot_name) ||
        !hala_robotics_kinematics_string_has_text(base_frame) ||
        !hala_robotics_kinematics_string_has_text(tool_frame)) {
        return HALA_ERR_INVALID_ARG;
    }
    {
        int32_t joint_index;
        for (joint_index = 0; joint_index < joint_table->joint_count; ++joint_index) {
            const double lower = joint_table->numeric_data[(joint_index * HALA_ROBOTICS_KINEMATICS_JOINT_NUMERIC_COLS) +
                                                           HALA_ROBOTICS_KINEMATICS_JOINT_COL_LOWER_LIMIT];
            const double upper = joint_table->numeric_data[(joint_index * HALA_ROBOTICS_KINEMATICS_JOINT_NUMERIC_COLS) +
                                                           HALA_ROBOTICS_KINEMATICS_JOINT_COL_UPPER_LIMIT];
            if (!hala_robotics_kinematics_value_is_finite(home_values[joint_index]) ||
                home_values[joint_index] < lower ||
                home_values[joint_index] > upper) {
                return HALA_ERR_INVALID_ARG;
            }
        }
    }

    if (workspace != NULL) {
        object_pool = workspace->object_pool;
        cache_pool = workspace->cache_page_pool;
    }

    object_handle = (hala_robotics_kinematics_object_t*)hala_robotics_kinematics_pool_alloc(object_pool, sizeof(*object_handle));
    if (object_handle == NULL) {
        return HALA_ERR_ALLOC;
    }

    object_handle->workspace.object_pool = object_pool;
    object_handle->workspace.joint_table_pool = workspace != NULL ? workspace->joint_table_pool : NULL;
    object_handle->workspace.cache_page_pool = cache_pool;
    object_handle->abi_version = HALA_ROBOTICS_KINEMATICS_ABI_VERSION;
    object_handle->semantic_version = HALA_ROBOTICS_VERSION_PACK(1, 0, 0);
    object_handle->stage = HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE;
    object_handle->workflow_mask = HALA_ROBOTICS_KINEMATICS_FLOW_MODELING |
                                   HALA_ROBOTICS_KINEMATICS_FLOW_SENSOR_LOADING |
                                   HALA_ROBOTICS_KINEMATICS_FLOW_PLANNING_CONTROL |
                                   HALA_ROBOTICS_KINEMATICS_FLOW_ROS2_REFERENCE;
    object_handle->integration_mask = HALA_ROBOTICS_KINEMATICS_INTEGRATION_DESKTOP |
                                      HALA_ROBOTICS_KINEMATICS_INTEGRATION_SCHEDULER |
                                      HALA_ROBOTICS_KINEMATICS_INTEGRATION_WORKSPACE;
    object_handle->asset_mask = HALA_ROBOTICS_KINEMATICS_ASSET_RESULT_OBJECT_PACKAGE |
                                HALA_ROBOTICS_KINEMATICS_ASSET_CACHE_PACKAGE |
                                HALA_ROBOTICS_KINEMATICS_ASSET_SCENARIO_PACKAGE;
    object_handle->joint_table = joint_table;
    hala_robotics_kinematics_string_copy(object_handle->object_id, sizeof(object_handle->object_id), object_id);
    hala_robotics_kinematics_string_copy(object_handle->robot_name, sizeof(object_handle->robot_name), robot_name);
    hala_robotics_kinematics_string_copy(object_handle->base_frame, sizeof(object_handle->base_frame), base_frame);
    hala_robotics_kinematics_string_copy(object_handle->tool_frame, sizeof(object_handle->tool_frame), tool_frame);

    object_handle->home_values = (double*)hala_calloc((size_t)joint_table->joint_count, sizeof(double));
    if (object_handle->home_values == NULL) {
        status = HALA_ERR_ALLOC;
        goto cleanup;
    }
    memcpy(object_handle->home_values, home_values, (size_t)joint_table->joint_count * sizeof(double));

    if (cache_pool != NULL) {
        object_handle->cache_page_base = hala_page_pool_acquire(cache_pool);
        if (object_handle->cache_page_base == NULL) {
            status = HALA_ERR_ALLOC;
            goto cleanup;
        }
        object_handle->transform_cache = (double*)object_handle->cache_page_base;
    } else {
        object_handle->transform_cache = (double*)hala_calloc((size_t)(joint_table->joint_count + 1) * 16u, sizeof(double));
        if (object_handle->transform_cache == NULL) {
            status = HALA_ERR_ALLOC;
            goto cleanup;
        }
    }

    shape_home[0] = joint_table->joint_count;
    shape_cache[0] = joint_table->joint_count + 1;
    shape_cache[1] = 4;
    shape_cache[2] = 4;
    hala_robotics_kinematics_dense_desc_init(&object_handle->home_desc, object_handle->home_values, HALA_SCALAR_F64, 1, shape_home);
    hala_robotics_kinematics_dense_desc_init(&object_handle->cache_desc, object_handle->transform_cache, HALA_SCALAR_F64, 3, shape_cache);

    *out_object = object_handle;
    return HALA_OK;

cleanup:
    if (object_handle != NULL) {
        if (cache_pool != NULL && object_handle->cache_page_base != NULL) {
            hala_page_pool_release(cache_pool, object_handle->cache_page_base);
            object_handle->cache_page_base = NULL;
        } else {
            hala_free(object_handle->transform_cache);
        }
        hala_free(object_handle->home_values);
        hala_robotics_kinematics_pool_free(object_pool, object_handle);
    }
    return status;
}

void hala_robotics_kinematics_object_destroy(hala_robotics_kinematics_object_t* object_handle) {
    if (object_handle == NULL) {
        return;
    }

    if (object_handle->workspace.cache_page_pool != NULL && object_handle->cache_page_base != NULL) {
        hala_page_pool_release(object_handle->workspace.cache_page_pool, object_handle->cache_page_base);
    } else {
        hala_free(object_handle->transform_cache);
    }
    object_handle->transform_cache = NULL;
    object_handle->cache_page_base = NULL;

    hala_free(object_handle->home_values);
    object_handle->home_values = NULL;

    if (object_handle->joint_table != NULL) {
        hala_robotics_kinematics_joint_table_destroy(object_handle->joint_table);
        object_handle->joint_table = NULL;
    }

    hala_robotics_kinematics_pool_free(object_handle->workspace.object_pool, object_handle);
}

hala_status_t hala_robotics_kinematics_object_validate(const hala_robotics_kinematics_object_t* object_handle) {
    uint32_t required_flow;
    uint32_t required_integration;
    uint32_t required_assets;
    int32_t joint_index;

    if (object_handle == NULL || object_handle->joint_table == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (object_handle->abi_version != HALA_ROBOTICS_KINEMATICS_ABI_VERSION) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_ABI);
    }
    if (object_handle->joint_table->abi_version != HALA_ROBOTICS_KINEMATICS_ABI_VERSION) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_ABI);
    }
    if (object_handle->joint_table->joint_count <= 0 ||
        object_handle->joint_table->joint_count > HALA_ROBOTICS_KINEMATICS_MAX_JOINTS) {
        return HALA_ERR_SHAPE;
    }
    if (object_handle->home_values == NULL || object_handle->transform_cache == NULL ||
        object_handle->joint_table->numeric_data == NULL ||
        object_handle->joint_table->joint_type_data == NULL ||
        object_handle->joint_table->joint_name_data == NULL ||
        object_handle->joint_table->link_name_data == NULL) {
        return HALA_ERR_ALLOC;
    }
    if (!hala_robotics_kinematics_string_has_text(object_handle->object_id) ||
        !hala_robotics_kinematics_string_has_text(object_handle->robot_name) ||
        !hala_robotics_kinematics_string_has_text(object_handle->base_frame) ||
        !hala_robotics_kinematics_string_has_text(object_handle->tool_frame)) {
        return HALA_ERR_INVALID_ARG;
    }

    required_flow = HALA_ROBOTICS_KINEMATICS_FLOW_MODELING |
                    HALA_ROBOTICS_KINEMATICS_FLOW_SENSOR_LOADING |
                    HALA_ROBOTICS_KINEMATICS_FLOW_PLANNING_CONTROL;
    required_integration = HALA_ROBOTICS_KINEMATICS_INTEGRATION_DESKTOP |
                           HALA_ROBOTICS_KINEMATICS_INTEGRATION_SCHEDULER |
                           HALA_ROBOTICS_KINEMATICS_INTEGRATION_WORKSPACE;
    required_assets = HALA_ROBOTICS_KINEMATICS_ASSET_RESULT_OBJECT_PACKAGE |
                      HALA_ROBOTICS_KINEMATICS_ASSET_CACHE_PACKAGE |
                      HALA_ROBOTICS_KINEMATICS_ASSET_SCENARIO_PACKAGE;

    if ((object_handle->workflow_mask & required_flow) != required_flow) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_STATE);
    }
    if ((object_handle->integration_mask & required_integration) != required_integration) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_STATE);
    }
    if ((object_handle->asset_mask & required_assets) != required_assets) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_STATE);
    }
    if (object_handle->joint_table->numeric_desc.shape[0] != object_handle->joint_table->joint_count ||
        object_handle->joint_table->numeric_desc.shape[1] != HALA_ROBOTICS_KINEMATICS_JOINT_NUMERIC_COLS) {
        return HALA_ERR_SHAPE;
    }
    if (object_handle->home_desc.shape[0] != object_handle->joint_table->joint_count ||
        object_handle->cache_desc.shape[0] != (object_handle->joint_table->joint_count + 1) ||
        object_handle->cache_desc.shape[1] != 4 ||
        object_handle->cache_desc.shape[2] != 4) {
        return HALA_ERR_SHAPE;
    }
    if (object_handle->joint_table->convention != HALA_ROBOTICS_KINEMATICS_DH_STANDARD &&
        object_handle->joint_table->convention != HALA_ROBOTICS_KINEMATICS_DH_MODIFIED) {
        return HALA_ERR_INVALID_ARG;
    }

    for (joint_index = 0; joint_index < object_handle->joint_table->joint_count; ++joint_index) {
        const double lower = object_handle->joint_table->numeric_data[(joint_index * HALA_ROBOTICS_KINEMATICS_JOINT_NUMERIC_COLS) +
                                                                      HALA_ROBOTICS_KINEMATICS_JOINT_COL_LOWER_LIMIT];
        const double upper = object_handle->joint_table->numeric_data[(joint_index * HALA_ROBOTICS_KINEMATICS_JOINT_NUMERIC_COLS) +
                                                                      HALA_ROBOTICS_KINEMATICS_JOINT_COL_UPPER_LIMIT];
        const char* joint_name = (const char*)(object_handle->joint_table->joint_name_data +
            ((size_t)joint_index * HALA_ROBOTICS_KINEMATICS_LABEL_CAP));
        const char* link_name = (const char*)(object_handle->joint_table->link_name_data +
            ((size_t)joint_index * HALA_ROBOTICS_KINEMATICS_LABEL_CAP));
        int32_t column;
        if (!hala_robotics_kinematics_string_has_text(joint_name) ||
            !hala_robotics_kinematics_string_has_text(link_name)) {
            return HALA_ERR_INVALID_ARG;
        }
        for (column = 0; column < HALA_ROBOTICS_KINEMATICS_JOINT_NUMERIC_COLS; ++column) {
            const double value = object_handle->joint_table->numeric_data[(joint_index * HALA_ROBOTICS_KINEMATICS_JOINT_NUMERIC_COLS) + column];
            if (!hala_robotics_kinematics_value_is_finite(value)) {
                return HALA_ERR_INVALID_ARG;
            }
        }
        if (upper < lower) {
            return HALA_ERR_INVALID_ARG;
        }
        if (object_handle->joint_table->joint_type_data[joint_index] != HALA_ROBOTICS_KINEMATICS_JOINT_REVOLUTE &&
            object_handle->joint_table->joint_type_data[joint_index] != HALA_ROBOTICS_KINEMATICS_JOINT_PRISMATIC) {
            return HALA_ERR_INVALID_ARG;
        }
        if (object_handle->home_values[joint_index] < lower ||
            object_handle->home_values[joint_index] > upper ||
            !hala_robotics_kinematics_value_is_finite(object_handle->home_values[joint_index])) {
            return HALA_ERR_INVALID_ARG;
        }
    }

    return HALA_OK;
}

hala_status_t hala_robotics_kinematics_forward(
    hala_robotics_kinematics_object_t* object_handle,
    const double* joint_values,
    double out_transform[16])
{
    hala_status_t status = hala_robotics_kinematics_object_validate(object_handle);
    if (status != HALA_OK) {
        return status;
    }
    return hala_robotics_kinematics_forward_internal(object_handle, joint_values, out_transform);
}

hala_status_t hala_robotics_kinematics_forward_batch(
    hala_robotics_kinematics_object_t* object_handle,
    const double* joint_value_batch,
    size_t sample_count,
    double* out_transforms)
{
    hala_status_t status;
    size_t sample_index;
    size_t joint_stride;

    if (object_handle == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_robotics_kinematics_object_validate(object_handle);
    if (status != HALA_OK) {
        return status;
    }

    if (sample_count == 0u) {
        return HALA_OK;
    }
    if (joint_value_batch == NULL || out_transforms == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    joint_stride = (size_t)object_handle->joint_table->joint_count;
    if ((joint_stride != 0u && sample_count > ((size_t)-1) / joint_stride) ||
        sample_count > ((size_t)-1) / 16u) {
        return HALA_ERR_SHAPE;
    }

    for (sample_index = 0u; sample_index < sample_count; ++sample_index) {
        status = hala_robotics_kinematics_forward_internal(
            object_handle,
            joint_value_batch + (sample_index * joint_stride),
            out_transforms + (sample_index * 16u));
        if (status != HALA_OK) {
            return status;
        }
    }

    return HALA_OK;
}

hala_status_t hala_robotics_kinematics_jacobian(
    const hala_robotics_kinematics_object_t* object_handle,
    const double* joint_values,
    double out_jacobian[HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS][HALA_ROBOTICS_KINEMATICS_MAX_JOINTS],
    double out_transform[16])
{
    hala_status_t status;
    if (object_handle == NULL || joint_values == NULL || out_jacobian == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    status = hala_robotics_kinematics_object_validate(object_handle);
    if (status != HALA_OK) {
        return status;
    }
    return hala_robotics_kinematics_geometric_jacobian(object_handle, joint_values, out_jacobian, out_transform);
}

hala_status_t hala_robotics_kinematics_end_effector_velocity(
    const hala_robotics_kinematics_object_t* object_handle,
    const double* joint_values,
    const double* joint_velocities,
    double out_twist[HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS])
{
    hala_status_t status;
    const hala_robotics_kinematics_joint_table_t* table;
    double jacobian[HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS][HALA_ROBOTICS_KINEMATICS_MAX_JOINTS];
    int32_t row;
    int32_t joint_index;

    if (object_handle == NULL || joint_values == NULL || joint_velocities == NULL || out_twist == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_robotics_kinematics_object_validate(object_handle);
    if (status != HALA_OK) {
        return status;
    }

    table = object_handle->joint_table;
    for (joint_index = 0; joint_index < table->joint_count; ++joint_index) {
        if (!hala_robotics_kinematics_value_is_finite(joint_velocities[joint_index])) {
            return HALA_ERR_INVALID_ARG;
        }
    }

    status = hala_robotics_kinematics_geometric_jacobian(object_handle, joint_values, jacobian, NULL);
    if (status != HALA_OK) {
        return status;
    }

    for (row = 0; row < HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS; ++row) {
        double value = 0.0;
        for (joint_index = 0; joint_index < table->joint_count; ++joint_index) {
            value += jacobian[row][joint_index] * joint_velocities[joint_index];
        }
        out_twist[row] = value;
    }

    return HALA_OK;
}

hala_status_t hala_robotics_kinematics_joint_velocities_from_twist(
    const hala_robotics_kinematics_object_t* object_handle,
    const double* joint_values,
    const double desired_twist[HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS],
    double damping,
    double* out_joint_velocities)
{
    hala_status_t status;
    const hala_robotics_kinematics_joint_table_t* table;
    double jacobian[HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS][HALA_ROBOTICS_KINEMATICS_MAX_JOINTS];
    double normal_matrix[HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS][HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS];
    double right_hand_side[HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS];
    double joint_normal_matrix[HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS][HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS];
    double joint_right_hand_side[HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS];
    int32_t row;
    int32_t col;
    int32_t joint_index;

    if (object_handle == NULL || joint_values == NULL || desired_twist == NULL || out_joint_velocities == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (!hala_robotics_kinematics_value_is_finite(damping) || damping < 0.0) {
        return HALA_ERR_INVALID_ARG;
    }

    status = hala_robotics_kinematics_object_validate(object_handle);
    if (status != HALA_OK) {
        return status;
    }

    for (row = 0; row < HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS; ++row) {
        if (!hala_robotics_kinematics_value_is_finite(desired_twist[row])) {
            return HALA_ERR_INVALID_ARG;
        }
    }

    table = object_handle->joint_table;
    status = hala_robotics_kinematics_geometric_jacobian(object_handle, joint_values, jacobian, NULL);
    if (status != HALA_OK) {
        return status;
    }

    /*
     * Prefer the smaller joint-space normal system when the Jacobian has no
     * redundant columns; fall back to damped task-space inversion if that
     * exact solve becomes singular.
     */
    if (table->joint_count <= HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS) {
        memset(joint_normal_matrix, 0, sizeof(joint_normal_matrix));
        memset(joint_right_hand_side, 0, sizeof(joint_right_hand_side));

        for (joint_index = 0; joint_index < table->joint_count; ++joint_index) {
            for (row = 0; row < HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS; ++row) {
                joint_right_hand_side[joint_index] += jacobian[row][joint_index] * desired_twist[row];
            }
            for (col = 0; col < table->joint_count; ++col) {
                double value = 0.0;
                for (row = 0; row < HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS; ++row) {
                    value += jacobian[row][joint_index] * jacobian[row][col];
                }
                joint_normal_matrix[joint_index][col] = value;
            }
        }

        if (hala_robotics_kinematics_solve_linear_system(
                joint_normal_matrix,
                joint_right_hand_side,
                table->joint_count,
                joint_right_hand_side)) {
            for (joint_index = 0; joint_index < table->joint_count; ++joint_index) {
                out_joint_velocities[joint_index] = joint_right_hand_side[joint_index];
            }
            return HALA_OK;
        }
    }

    for (row = 0; row < HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS; ++row) {
        right_hand_side[row] = desired_twist[row];
        for (col = 0; col < HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS; ++col) {
            double value = 0.0;
            for (joint_index = 0; joint_index < table->joint_count; ++joint_index) {
                value += jacobian[row][joint_index] * jacobian[col][joint_index];
            }
            if (row == col) {
                value += damping * damping;
            }
            normal_matrix[row][col] = value;
        }
    }

    if (!hala_robotics_kinematics_solve_linear_system(
            normal_matrix,
            right_hand_side,
            HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS,
            right_hand_side)) {
        return HALA_ERR_SINGULAR;
    }

    for (joint_index = 0; joint_index < table->joint_count; ++joint_index) {
        double value = 0.0;
        for (row = 0; row < HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS; ++row) {
            value += jacobian[row][joint_index] * right_hand_side[row];
        }
        out_joint_velocities[joint_index] = value;
    }

    return HALA_OK;
}

void hala_robotics_kinematics_inverse_options_default(
    hala_robotics_kinematics_inverse_options_t* options)
{
    if (options == NULL) {
        return;
    }

    memset(options, 0, sizeof(*options));
    options->abi_version = HALA_ROBOTICS_KINEMATICS_ABI_VERSION;
    options->max_iterations = 96;
    options->position_tolerance = 1.0e-6;
    options->orientation_tolerance = 1.0e-6;
    options->damping = 1.0e-3;
    options->max_step_norm = 0.35;
    options->clamp_to_limits = true;
}

hala_status_t hala_robotics_kinematics_inverse_solve(
    hala_robotics_kinematics_object_t* object_handle,
    const double target_transform[16],
    const double* seed_joint_values,
    const hala_robotics_kinematics_inverse_options_t* options,
    double* out_joint_values,
    hala_robotics_kinematics_inverse_summary_t* out_summary)
{
    hala_robotics_kinematics_inverse_options_t effective_options;
    hala_robotics_kinematics_inverse_summary_t local_summary;
    hala_robotics_kinematics_inverse_summary_t* summary_ptr = out_summary != NULL ? out_summary : &local_summary;
    hala_status_t status;
    const hala_robotics_kinematics_joint_table_t* table;
    double jacobian[6][HALA_ROBOTICS_KINEMATICS_MAX_JOINTS];
    double error_vector[6];
    double normal_matrix[6][6];
    double right_hand_side[6];
    double q[HALA_ROBOTICS_KINEMATICS_MAX_JOINTS];
    double q_trial[HALA_ROBOTICS_KINEMATICS_MAX_JOINTS];
    double best_q[HALA_ROBOTICS_KINEMATICS_MAX_JOINTS];
    double step[HALA_ROBOTICS_KINEMATICS_MAX_JOINTS];
    double best_position_error = 0.0;
    double best_orientation_error = 0.0;
    double best_condition_estimate = 0.0;
    double best_min_limit_margin = 0.0;
    double best_residual = 1.0e300;
    int32_t joint_count;
    int32_t iteration;

    if (object_handle == NULL || target_transform == NULL || out_joint_values == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_robotics_kinematics_object_validate(object_handle);
    if (status != HALA_OK) {
        return status;
    }
    if (!hala_robotics_kinematics_transform_is_valid(target_transform)) {
        return HALA_ERR_INVALID_ARG;
    }

    hala_robotics_kinematics_inverse_options_default(&effective_options);
    if (options != NULL) {
        effective_options = *options;
        if (effective_options.abi_version == 0u) {
            effective_options.abi_version = HALA_ROBOTICS_KINEMATICS_ABI_VERSION;
        }
    }
    if (effective_options.max_iterations <= 0 ||
        !hala_robotics_kinematics_value_is_finite(effective_options.position_tolerance) ||
        !hala_robotics_kinematics_value_is_finite(effective_options.orientation_tolerance) ||
        !hala_robotics_kinematics_value_is_finite(effective_options.damping) ||
        !hala_robotics_kinematics_value_is_finite(effective_options.max_step_norm) ||
        effective_options.position_tolerance < 0.0 ||
        effective_options.orientation_tolerance < 0.0 ||
        effective_options.damping < 0.0 ||
        effective_options.max_step_norm < 0.0) {
        return HALA_ERR_INVALID_ARG;
    }

    memset(summary_ptr, 0, sizeof(*summary_ptr));
    summary_ptr->abi_version = HALA_ROBOTICS_KINEMATICS_ABI_VERSION;

    table = object_handle->joint_table;
    joint_count = table->joint_count;

    if (seed_joint_values != NULL) {
        for (iteration = 0; iteration < joint_count; ++iteration) {
            if (!hala_robotics_kinematics_value_is_finite(seed_joint_values[iteration])) {
                return HALA_ERR_INVALID_ARG;
            }
            q[iteration] = seed_joint_values[iteration];
        }
    } else {
        memcpy(q, object_handle->home_values, (size_t)joint_count * sizeof(double));
    }
    if (effective_options.clamp_to_limits) {
        hala_robotics_kinematics_joint_values_project_to_limits(table, q);
    }

    memcpy(best_q, q, (size_t)joint_count * sizeof(double));

    for (iteration = 0; iteration < effective_options.max_iterations; ++iteration) {
        double position_error;
        double orientation_error;
        double residual_norm;
        bool converged;
        bool accepted_step = false;
        int32_t row;
        int32_t col;
        int32_t joint_index;

        status = hala_robotics_kinematics_inverse_residual_eval(
            object_handle,
            target_transform,
            q,
            error_vector,
            &position_error,
            &orientation_error,
            &summary_ptr->condition_estimate,
            &summary_ptr->min_limit_margin);
        if (status != HALA_OK) {
            return status;
        }

        residual_norm = hala_robotics_kinematics_vec6_norm(error_vector);
        if (residual_norm < best_residual) {
            best_residual = residual_norm;
            best_position_error = position_error;
            best_orientation_error = orientation_error;
            best_condition_estimate = summary_ptr->condition_estimate;
            best_min_limit_margin = summary_ptr->min_limit_margin;
            memcpy(best_q, q, (size_t)joint_count * sizeof(double));
        }

        summary_ptr->iteration_count = iteration + 1;
        summary_ptr->residual_norm = residual_norm;
        summary_ptr->position_error = position_error;
        summary_ptr->orientation_error = orientation_error;

        converged = position_error <= effective_options.position_tolerance &&
                    orientation_error <= effective_options.orientation_tolerance;
        if (converged) {
            summary_ptr->converged = true;
            memcpy(out_joint_values, q, (size_t)joint_count * sizeof(double));
            return HALA_OK;
        }

        status = hala_robotics_kinematics_geometric_jacobian(object_handle, q, jacobian, NULL);
        if (status != HALA_OK) {
            return status;
        }

        for (row = 0; row < 6; ++row) {
            right_hand_side[row] = error_vector[row];
            for (col = 0; col < 6; ++col) {
                double value = 0.0;
                for (joint_index = 0; joint_index < joint_count; ++joint_index) {
                    value += jacobian[row][joint_index] * jacobian[col][joint_index];
                }
                if (row == col) {
                    value += effective_options.damping * effective_options.damping;
                }
                normal_matrix[row][col] = value;
            }
        }

        if (!hala_robotics_kinematics_solve_linear_system(
                normal_matrix,
                right_hand_side,
                6,
                right_hand_side)) {
            break;
        }

        for (joint_index = 0; joint_index < joint_count; ++joint_index) {
            double value = 0.0;
            for (row = 0; row < 6; ++row) {
                value += jacobian[row][joint_index] * right_hand_side[row];
            }
            step[joint_index] = value;
        }

        if (effective_options.max_step_norm > 0.0) {
            double step_norm = 0.0;
            for (joint_index = 0; joint_index < joint_count; ++joint_index) {
                step_norm += step[joint_index] * step[joint_index];
            }
            step_norm = sqrt(step_norm);
            if (step_norm > effective_options.max_step_norm && step_norm > 0.0) {
                const double scale = effective_options.max_step_norm / step_norm;
                for (joint_index = 0; joint_index < joint_count; ++joint_index) {
                    step[joint_index] *= scale;
                }
            }
        }

        {
            double step_norm = 0.0;
            for (joint_index = 0; joint_index < joint_count; ++joint_index) {
                step_norm += step[joint_index] * step[joint_index];
            }
            if (sqrt(step_norm) < 1.0e-12) {
                break;
            }
        }

        for (col = 0; col < 6; ++col) {
            const double alpha = 1.0 / (double)(1u << col);
            double trial_position_error;
            double trial_orientation_error;
            double trial_residual;

            for (joint_index = 0; joint_index < joint_count; ++joint_index) {
                q_trial[joint_index] = q[joint_index] + (alpha * step[joint_index]);
            }
            if (effective_options.clamp_to_limits) {
                hala_robotics_kinematics_joint_values_project_to_limits(table, q_trial);
            }

            status = hala_robotics_kinematics_inverse_residual_eval(
                object_handle,
                target_transform,
                q_trial,
                NULL,
                &trial_position_error,
                &trial_orientation_error,
                NULL,
                NULL);
            if (status != HALA_OK) {
                return status;
            }

            trial_residual = sqrt((trial_position_error * trial_position_error) +
                                  (trial_orientation_error * trial_orientation_error));
            if (trial_residual + 1.0e-12 < residual_norm || col == 5) {
                memcpy(q, q_trial, (size_t)joint_count * sizeof(double));
                accepted_step = true;
                break;
            }
        }

        if (!accepted_step) {
            break;
        }
    }

    memcpy(out_joint_values, best_q, (size_t)joint_count * sizeof(double));
    summary_ptr->converged = false;
    summary_ptr->iteration_count = iteration < effective_options.max_iterations
        ? (iteration + 1)
        : effective_options.max_iterations;
    summary_ptr->residual_norm = best_residual;
    summary_ptr->position_error = best_position_error;
    summary_ptr->orientation_error = best_orientation_error;
    summary_ptr->condition_estimate = best_condition_estimate;
    summary_ptr->min_limit_margin = best_min_limit_margin;
    return HALA_OK;
}

const char* hala_robotics_kinematics_condition_metric_id(void) {
    return HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC;
}

hala_status_t hala_robotics_kinematics_condition_estimate(
    const hala_robotics_kinematics_object_t* object_handle,
    const double* joint_values,
    double* out_condition_estimate)
{
    hala_status_t status;

    if (object_handle == NULL || joint_values == NULL || out_condition_estimate == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_robotics_kinematics_object_validate(object_handle);
    if (status != HALA_OK) {
        return status;
    }

    *out_condition_estimate = hala_robotics_kinematics_condition_estimate_internal(object_handle, joint_values);
    return HALA_OK;
}

void hala_robotics_kinematics_pose_record_reset(hala_robotics_kinematics_pose_record_t* record) {
    int64_t shape_transform[2] = {4, 4};
    int64_t shape_position[1] = {3};
    int64_t shape_quaternion[1] = {4};

    if (record == NULL) {
        return;
    }

    memset(record, 0, sizeof(*record));
    record->abi_version = HALA_ROBOTICS_KINEMATICS_ABI_VERSION;
    hala_robotics_kinematics_dense_desc_init(&record->transform_desc, record->transform, HALA_SCALAR_F64, 2, shape_transform);
    hala_robotics_kinematics_dense_desc_init(&record->position_desc, record->position, HALA_SCALAR_F64, 1, shape_position);
    hala_robotics_kinematics_dense_desc_init(&record->quaternion_desc, record->quaternion, HALA_SCALAR_F64, 1, shape_quaternion);
}

void hala_robotics_kinematics_pose_record_release(hala_robotics_kinematics_pose_record_t* record) {
    if (record == NULL) {
        return;
    }

    hala_free(record->joint_values);
    hala_robotics_kinematics_pose_record_reset(record);
}

hala_status_t hala_robotics_kinematics_capture_pose(
    hala_robotics_kinematics_object_t* object_handle,
    const double* joint_values,
    hala_robotics_kinematics_pose_record_t* out_record)
{
    hala_status_t status;
    int64_t shape_joint_values[1];
    double drift;

    if (object_handle == NULL || joint_values == NULL || out_record == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    if (out_record->abi_version == HALA_ROBOTICS_KINEMATICS_ABI_VERSION && out_record->joint_values != NULL) {
        hala_free(out_record->joint_values);
    }
    hala_robotics_kinematics_pose_record_reset(out_record);
    out_record->record_serial = (uint64_t)HALA_ATOMIC_INC(&g_hala_robotics_pose_serial);
    out_record->abi_version = HALA_ROBOTICS_KINEMATICS_ABI_VERSION;
    out_record->joint_count = object_handle->joint_table->joint_count;
    out_record->joint_values = (double*)hala_calloc((size_t)out_record->joint_count, sizeof(double));
    if (out_record->joint_values == NULL) {
        hala_robotics_kinematics_pose_record_reset(out_record);
        return HALA_ERR_ALLOC;
    }
    memcpy(out_record->joint_values, joint_values, (size_t)out_record->joint_count * sizeof(double));
    shape_joint_values[0] = out_record->joint_count;
    hala_robotics_kinematics_dense_desc_init(&out_record->joint_value_desc, out_record->joint_values, HALA_SCALAR_F64, 1, shape_joint_values);

    status = hala_robotics_kinematics_forward(object_handle, joint_values, out_record->transform);
    if (status != HALA_OK) {
        hala_robotics_kinematics_pose_record_release(out_record);
        return status;
    }

    hala_robotics_kinematics_string_copy(out_record->robot_name, sizeof(out_record->robot_name), object_handle->robot_name);
    hala_robotics_kinematics_string_copy(out_record->frame_from, sizeof(out_record->frame_from), object_handle->base_frame);
    hala_robotics_kinematics_string_copy(out_record->frame_to, sizeof(out_record->frame_to), object_handle->tool_frame);
    out_record->position[0] = out_record->transform[3];
    out_record->position[1] = out_record->transform[7];
    out_record->position[2] = out_record->transform[11];
    out_record->position_norm = hala_robotics_kinematics_vec3_norm(out_record->position);
    hala_robotics_kinematics_transform_to_quaternion(out_record->transform, out_record->quaternion);
    out_record->orientation_angle = 2.0 * acos(hala_robotics_kinematics_clamp(out_record->quaternion[0], -1.0, 1.0));
    out_record->min_limit_margin = hala_robotics_kinematics_joint_limit_margin(object_handle->joint_table, joint_values);
    drift = hala_robotics_kinematics_rotation_drift(out_record->transform);
    out_record->condition_estimate = hala_robotics_kinematics_condition_estimate_internal(object_handle, joint_values);
    out_record->capture_time_us = hala_time_now_us();
    out_record->diagnostic_mask = 0u;

    if (out_record->min_limit_margin < 1.0e-3) {
        out_record->diagnostic_mask |= HALA_ROBOTICS_KINEMATICS_DIAG_LIMIT_MARGIN_LOW;
    }
    if (drift > 1.0e-9) {
        out_record->diagnostic_mask |= HALA_ROBOTICS_KINEMATICS_DIAG_ROTATION_DRIFT;
    }
    if (out_record->condition_estimate < HALA_ROBOTICS_KINEMATICS_CONDITION_WARNING_THRESHOLD) {
        out_record->diagnostic_mask |= HALA_ROBOTICS_KINEMATICS_DIAG_CONDITION_LOW;
    }

    return HALA_OK;
}

hala_status_t hala_robotics_kinematics_acceptance_run(
    hala_robotics_kinematics_object_t* object_handle,
    const hala_robotics_kinematics_acceptance_case_t* cases,
    int32_t case_count,
    const hala_robotics_kinematics_acceptance_gate_t* gate,
    hala_robotics_kinematics_acceptance_summary_t* out_summary)
{
    hala_status_t status;
    int32_t case_index;

    if (object_handle == NULL || cases == NULL || gate == NULL || out_summary == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (case_count <= 0) {
        return HALA_ERR_INVALID_ARG;
    }

    status = hala_robotics_kinematics_object_validate(object_handle);
    if (status != HALA_OK) {
        return status;
    }

    memset(out_summary, 0, sizeof(*out_summary));
    out_summary->abi_version = HALA_ROBOTICS_KINEMATICS_ABI_VERSION;
    out_summary->case_count = case_count;
    out_summary->min_limit_margin = 1.0e300;
    out_summary->min_condition_estimate = 1.0e300;

    for (case_index = 0; case_index < case_count; ++case_index) {
        hala_robotics_kinematics_pose_record_t record;
        double position_delta[3];
        double position_error;
        double orientation_error;
        double runtime_us;
        int64_t t0;
        int64_t t1;
        bool functionality_pass;

        if (cases[case_index].joint_count != object_handle->joint_table->joint_count) {
            return HALA_ERR_SHAPE;
        }
        if ((object_handle->workflow_mask & cases[case_index].workflow_mask) != cases[case_index].workflow_mask) {
            out_summary->diagnostic_mask |= HALA_ROBOTICS_KINEMATICS_DIAG_WORKFLOW_MISSING;
        }
        if ((object_handle->integration_mask & cases[case_index].integration_mask) != cases[case_index].integration_mask) {
            out_summary->diagnostic_mask |= HALA_ROBOTICS_KINEMATICS_DIAG_INTEGRATION_MISSING;
        }
        if ((object_handle->asset_mask & cases[case_index].asset_mask) != cases[case_index].asset_mask) {
            out_summary->diagnostic_mask |= HALA_ROBOTICS_KINEMATICS_DIAG_ASSET_MISSING;
        }

        hala_robotics_kinematics_pose_record_reset(&record);
        t0 = hala_time_monotonic_us();
        status = hala_robotics_kinematics_capture_pose(object_handle, cases[case_index].joint_values, &record);
        t1 = hala_time_monotonic_us();
        if (status != HALA_OK) {
            hala_robotics_kinematics_pose_record_release(&record);
            return status;
        }

        position_delta[0] = record.position[0] - cases[case_index].expected_position[0];
        position_delta[1] = record.position[1] - cases[case_index].expected_position[1];
        position_delta[2] = record.position[2] - cases[case_index].expected_position[2];
        position_error = hala_robotics_kinematics_vec3_norm(position_delta);
        orientation_error = hala_robotics_kinematics_quaternion_error(record.quaternion, cases[case_index].expected_quaternion);
        runtime_us = (double)(t1 - t0);

        if (position_error > out_summary->max_position_error) {
            out_summary->max_position_error = position_error;
        }
        if (orientation_error > out_summary->max_orientation_error) {
            out_summary->max_orientation_error = orientation_error;
        }
        if (runtime_us > out_summary->max_runtime_us) {
            out_summary->max_runtime_us = runtime_us;
        }
        if (record.min_limit_margin < out_summary->min_limit_margin) {
            out_summary->min_limit_margin = record.min_limit_margin;
        }
        if (record.condition_estimate < out_summary->min_condition_estimate) {
            out_summary->min_condition_estimate = record.condition_estimate;
        }
        out_summary->diagnostic_mask |= record.diagnostic_mask;

        functionality_pass = position_error <= cases[case_index].position_tolerance &&
                             orientation_error <= cases[case_index].orientation_tolerance;
        if (functionality_pass) {
            out_summary->passed_case_count += 1;
        } else {
            out_summary->diagnostic_mask |= HALA_ROBOTICS_KINEMATICS_DIAG_FUNCTIONALITY_REGRESSION;
        }
        if (runtime_us > cases[case_index].runtime_budget_us) {
            out_summary->diagnostic_mask |= HALA_ROBOTICS_KINEMATICS_DIAG_RUNTIME_BUDGET_EXCEEDED;
        }
        if (record.condition_estimate < cases[case_index].min_condition_estimate) {
            out_summary->diagnostic_mask |= HALA_ROBOTICS_KINEMATICS_DIAG_CONDITION_LOW;
        }

        hala_robotics_kinematics_pose_record_release(&record);
    }

    out_summary->passes_functionality =
        ((double)out_summary->passed_case_count / (double)out_summary->case_count) >= gate->min_functionality_ratio;
    out_summary->passes_numerical_stability =
        out_summary->max_position_error <= gate->max_position_error &&
        out_summary->max_orientation_error <= gate->max_orientation_error &&
        out_summary->min_limit_margin >= gate->min_limit_margin &&
        out_summary->min_condition_estimate >= gate->min_condition_estimate;
    out_summary->passes_performance = out_summary->max_runtime_us <= gate->max_runtime_us;

    if (out_summary->passes_functionality) {
        out_summary->diagnostic_mask |= HALA_ROBOTICS_KINEMATICS_DIAG_FUNCTIONALITY_PASS;
    }
    if (out_summary->passes_numerical_stability) {
        out_summary->diagnostic_mask |= HALA_ROBOTICS_KINEMATICS_DIAG_STABILITY_PASS;
    }
    if (out_summary->passes_performance) {
        out_summary->diagnostic_mask |= HALA_ROBOTICS_KINEMATICS_DIAG_PERFORMANCE_PASS;
    }

    if ((object_handle->workflow_mask & (HALA_ROBOTICS_KINEMATICS_FLOW_MODELING |
                                         HALA_ROBOTICS_KINEMATICS_FLOW_SENSOR_LOADING |
                                         HALA_ROBOTICS_KINEMATICS_FLOW_PLANNING_CONTROL)) !=
        (HALA_ROBOTICS_KINEMATICS_FLOW_MODELING |
         HALA_ROBOTICS_KINEMATICS_FLOW_SENSOR_LOADING |
         HALA_ROBOTICS_KINEMATICS_FLOW_PLANNING_CONTROL)) {
        out_summary->diagnostic_mask |= HALA_ROBOTICS_KINEMATICS_DIAG_WORKFLOW_MISSING;
    }
    if ((object_handle->integration_mask & (HALA_ROBOTICS_KINEMATICS_INTEGRATION_DESKTOP |
                                            HALA_ROBOTICS_KINEMATICS_INTEGRATION_SCHEDULER |
                                            HALA_ROBOTICS_KINEMATICS_INTEGRATION_WORKSPACE)) !=
        (HALA_ROBOTICS_KINEMATICS_INTEGRATION_DESKTOP |
         HALA_ROBOTICS_KINEMATICS_INTEGRATION_SCHEDULER |
         HALA_ROBOTICS_KINEMATICS_INTEGRATION_WORKSPACE)) {
        out_summary->diagnostic_mask |= HALA_ROBOTICS_KINEMATICS_DIAG_INTEGRATION_MISSING;
    }
    if ((object_handle->asset_mask & (HALA_ROBOTICS_KINEMATICS_ASSET_RESULT_OBJECT_PACKAGE |
                                      HALA_ROBOTICS_KINEMATICS_ASSET_CACHE_PACKAGE |
                                      HALA_ROBOTICS_KINEMATICS_ASSET_SCENARIO_PACKAGE)) !=
        (HALA_ROBOTICS_KINEMATICS_ASSET_RESULT_OBJECT_PACKAGE |
         HALA_ROBOTICS_KINEMATICS_ASSET_CACHE_PACKAGE |
         HALA_ROBOTICS_KINEMATICS_ASSET_SCENARIO_PACKAGE)) {
        out_summary->diagnostic_mask |= HALA_ROBOTICS_KINEMATICS_DIAG_ASSET_MISSING;
    }

    return HALA_OK;
}

hala_status_t hala_robotics_kinematics_report_build(
    const hala_robotics_kinematics_object_t* object_handle,
    const hala_robotics_kinematics_acceptance_gate_t* gate,
    const hala_robotics_kinematics_acceptance_summary_t* summary,
    hala_robotics_kinematics_explain_report_t* out_report)
{
    double position_score;
    double orientation_score;
    double margin_score;
    double condition_score;

    if (object_handle == NULL || gate == NULL || summary == NULL || out_report == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    memset(out_report, 0, sizeof(*out_report));
    out_report->abi_version = HALA_ROBOTICS_KINEMATICS_ABI_VERSION;
    out_report->semantic_version = HALA_ROBOTICS_VERSION_PACK(1, 0, 0);
    out_report->stage = HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE;
    out_report->diagnostic_mask = summary->diagnostic_mask;
    out_report->workflow_mask = object_handle->workflow_mask;
    out_report->integration_mask = object_handle->integration_mask;
    out_report->asset_mask = object_handle->asset_mask;
    out_report->functionality_score = summary->case_count > 0 ? ((double)summary->passed_case_count / (double)summary->case_count) : 0.0;
    out_report->functionality_threshold = gate->min_functionality_ratio;

    position_score = summary->max_position_error <= gate->max_position_error ? 1.0 :
        (gate->max_position_error / HALA_MAX(summary->max_position_error, 1.0e-12));
    orientation_score = summary->max_orientation_error <= gate->max_orientation_error ? 1.0 :
        (gate->max_orientation_error / HALA_MAX(summary->max_orientation_error, 1.0e-12));
    margin_score = summary->min_limit_margin >= gate->min_limit_margin ? 1.0 :
        (summary->min_limit_margin / HALA_MAX(gate->min_limit_margin, 1.0e-12));
    condition_score = summary->min_condition_estimate >= gate->min_condition_estimate ? 1.0 :
        (summary->min_condition_estimate / HALA_MAX(gate->min_condition_estimate, 1.0e-12));
    position_score = hala_robotics_kinematics_clamp(position_score, 0.0, 1.0);
    orientation_score = hala_robotics_kinematics_clamp(orientation_score, 0.0, 1.0);
    margin_score = hala_robotics_kinematics_clamp(margin_score, 0.0, 1.0);
    condition_score = hala_robotics_kinematics_clamp(condition_score, 0.0, 1.0);
    out_report->numerical_stability_score = (position_score + orientation_score + margin_score + condition_score) / 4.0;
    out_report->numerical_stability_threshold = 1.0;
    out_report->condition_score = condition_score;
    out_report->condition_threshold = gate->min_condition_estimate;
    out_report->performance_score = summary->max_runtime_us <= gate->max_runtime_us ? 1.0 :
        (gate->max_runtime_us / HALA_MAX(summary->max_runtime_us, 1.0));
    out_report->performance_score = hala_robotics_kinematics_clamp(out_report->performance_score, 0.0, 1.0);
    out_report->performance_threshold = 1.0;
    out_report->passes_functionality = summary->passes_functionality;
    out_report->passes_numerical_stability = summary->passes_numerical_stability;
    out_report->passes_performance = summary->passes_performance;
    out_report->ready_for_freeze =
        hala_robotics_kinematics_object_validate(object_handle) == HALA_OK &&
        out_report->passes_functionality &&
        out_report->passes_numerical_stability &&
        out_report->passes_performance;
    out_report->public_contract_level = out_report->ready_for_freeze ?
        HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC : HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION;
    hala_robotics_kinematics_string_copy(
        out_report->bridge_scope,
        sizeof(out_report->bridge_scope),
        HALA_ROBOTICS_KINEMATICS_REFERENCE_SCOPE);
    hala_robotics_kinematics_string_copy(
        out_report->replacement_plan,
        sizeof(out_report->replacement_plan),
        HALA_ROBOTICS_KINEMATICS_REFERENCE_REPLACEMENT);
    hala_robotics_kinematics_string_copy(
        out_report->exit_condition,
        sizeof(out_report->exit_condition),
        HALA_ROBOTICS_KINEMATICS_REFERENCE_EXIT);
    hala_robotics_kinematics_fill_diagnostic_tags(
        out_report->diagnostic_mask,
        out_report->diagnostic_tags,
        &out_report->diagnostic_tag_count,
        HALA_ROBOTICS_KINEMATICS_DIAGNOSTIC_TAG_MAX);
    hala_robotics_kinematics_string_copy(
        out_report->public_template_name,
        sizeof(out_report->public_template_name),
        hala_robotics_kinematics_public_template_name_for_object(object_handle->object_id));

    snprintf(out_report->summary,
             sizeof(out_report->summary),
             "stage=%s cases=%d pass=%d pos=%.3e ori=%.3e cond=%.3f runtime=%.2fus freeze=%s",
             hala_robotics_kinematics_stage_name(out_report->stage),
             summary->case_count,
             summary->passed_case_count,
             summary->max_position_error,
             summary->max_orientation_error,
             summary->min_condition_estimate,
             summary->max_runtime_us,
             out_report->ready_for_freeze ? "yes" : "no");
    return HALA_OK;
}

int hala_robotics_kinematics_report_format(
    const hala_robotics_kinematics_explain_report_t* report,
    char* buffer,
    size_t buffer_size)
{
    int written;
    int32_t tag_index;
    size_t used = 0u;

    if (report == NULL || buffer == NULL || buffer_size == 0u) {
        return -1;
    }

    buffer[0] = '\0';
    written = snprintf(buffer + used,
                       buffer_size - used,
                       "hala.robotics.kinematics.report\n"
                       "stage=%s\n"
                       "functionality=%.6f/%.6f\n"
                       "stability=%.6f/%.6f\n"
                       "condition=%.6f/%.6f\n"
                       "performance=%.6f/%.6f\n"
                       "ready_for_freeze=%s\n"
                       "public_contract=%d\n"
                       "summary=%s\n"
                       "template=%s\n"
                       "bridge_scope=%s\n"
                       "replacement_plan=%s\n"
                       "exit_condition=%s\n",
                       hala_robotics_kinematics_stage_name(report->stage),
                       report->functionality_score,
                       report->functionality_threshold,
                       report->numerical_stability_score,
                       report->numerical_stability_threshold,
                       report->condition_score,
                       report->condition_threshold,
                       report->performance_score,
                       report->performance_threshold,
                       report->ready_for_freeze ? "true" : "false",
                       (int)report->public_contract_level,
                       report->summary,
                       report->public_template_name,
                       report->bridge_scope,
                       report->replacement_plan,
                       report->exit_condition);
    if (written < 0 || (size_t)written >= (buffer_size - used)) {
        return -1;
    }
    used += (size_t)written;

    for (tag_index = 0; tag_index < report->diagnostic_tag_count; ++tag_index) {
        written = snprintf(buffer + used,
                           buffer_size - used,
                           "diagnostic[%d]=%s\n",
                           (int)tag_index,
                           report->diagnostic_tags[tag_index]);
        if (written < 0 || (size_t)written >= (buffer_size - used)) {
            break;
        }
        used += (size_t)written;
    }

    return (int)used;
}

static hala_status_t hala_robotics_kinematics_build_sample_object(
    const hala_robotics_kinematics_workspace_t* workspace,
    const hala_robotics_kinematics_sample_spec_t* sample_spec,
    hala_robotics_kinematics_object_t** out_object)
{
    hala_status_t status;
    hala_robotics_kinematics_joint_table_t* table = NULL;
    int32_t joint_index;

    if (sample_spec == NULL || out_object == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_robotics_kinematics_joint_table_create(
        workspace,
        sample_spec->joint_count,
        sample_spec->convention,
        &table);
    if (status != HALA_OK) {
        return status;
    }

    for (joint_index = 0; joint_index < sample_spec->joint_count; ++joint_index) {
        const double* row = sample_spec->rows + ((size_t)joint_index * HALA_ROBOTICS_KINEMATICS_JOINT_NUMERIC_COLS);
        status = hala_robotics_kinematics_joint_table_set_row(
            table,
            joint_index,
            sample_spec->joint_types[joint_index],
            row[HALA_ROBOTICS_KINEMATICS_JOINT_COL_A],
            row[HALA_ROBOTICS_KINEMATICS_JOINT_COL_ALPHA],
            row[HALA_ROBOTICS_KINEMATICS_JOINT_COL_D],
            row[HALA_ROBOTICS_KINEMATICS_JOINT_COL_THETA_OFFSET],
            row[HALA_ROBOTICS_KINEMATICS_JOINT_COL_LOWER_LIMIT],
            row[HALA_ROBOTICS_KINEMATICS_JOINT_COL_UPPER_LIMIT],
            row[HALA_ROBOTICS_KINEMATICS_JOINT_COL_NOMINAL_VELOCITY],
            row[HALA_ROBOTICS_KINEMATICS_JOINT_COL_NOMINAL_ACCELERATION],
            sample_spec->joint_names[joint_index],
            sample_spec->link_names[joint_index]);
        if (status != HALA_OK) {
            hala_robotics_kinematics_joint_table_destroy(table);
            return status;
        }
    }

    status = hala_robotics_kinematics_object_create(
        workspace,
        sample_spec->object_id,
        sample_spec->robot_name,
        sample_spec->base_frame,
        sample_spec->tool_frame,
        table,
        sample_spec->home_values,
        out_object);
    if (status != HALA_OK) {
        hala_robotics_kinematics_joint_table_destroy(table);
        return status;
    }
    return HALA_OK;
}

static hala_status_t hala_robotics_kinematics_package_init_common(
    hala_robotics_kinematics_package_t* out_package,
    hala_robotics_kinematics_package_kind_t package_kind,
    const char* package_name,
    const char* package_path,
    const hala_robotics_kinematics_object_t* object_handle,
    const hala_robotics_kinematics_acceptance_case_t* acceptance_case,
    const hala_robotics_kinematics_explain_report_t* report,
    const hala_robotics_kinematics_acceptance_gate_t* gate)
{
    if (out_package == NULL || object_handle == NULL || acceptance_case == NULL || report == NULL || gate == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (hala_robotics_kinematics_object_validate(object_handle) != HALA_OK) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_STATE);
    }

    hala_robotics_kinematics_package_reset(out_package);
    hala_robotics_kinematics_string_copy(out_package->package_name, sizeof(out_package->package_name), package_name);
    hala_robotics_kinematics_string_copy(out_package->package_path, sizeof(out_package->package_path), package_path);
    out_package->package_kind = package_kind;
    out_package->workflow_mask = object_handle->workflow_mask;
    out_package->integration_mask = object_handle->integration_mask;
    out_package->asset_mask = object_handle->asset_mask;
    out_package->object_handle = object_handle;
    out_package->acceptance_case = acceptance_case;
    out_package->report = report;
    out_package->acceptance_gate = *gate;

    hala_robotics_kinematics_tag_push(out_package->entry_targets, &out_package->entry_target_count,
                                      HALA_ROBOTICS_KINEMATICS_PACKAGE_ENTRY_MAX, "desktop_workspace");
    hala_robotics_kinematics_tag_push(out_package->entry_targets, &out_package->entry_target_count,
                                      HALA_ROBOTICS_KINEMATICS_PACKAGE_ENTRY_MAX, "task_scheduler");
    hala_robotics_kinematics_tag_push(out_package->entry_targets, &out_package->entry_target_count,
                                      HALA_ROBOTICS_KINEMATICS_PACKAGE_ENTRY_MAX, "project_engineering_space");

    hala_robotics_kinematics_tag_push(out_package->reference_alignment, &out_package->reference_alignment_count,
                                      HALA_ROBOTICS_KINEMATICS_REFERENCE_MAX, "ROS 2 workflow");
    hala_robotics_kinematics_tag_push(out_package->reference_alignment, &out_package->reference_alignment_count,
                                      HALA_ROBOTICS_KINEMATICS_REFERENCE_MAX, "MATLAB Robotics System Toolbox");
    hala_robotics_kinematics_tag_push(out_package->reference_alignment, &out_package->reference_alignment_count,
                                      HALA_ROBOTICS_KINEMATICS_REFERENCE_MAX, "Isaac Sim");

    hala_robotics_kinematics_tag_push(out_package->diagnostic_tags, &out_package->diagnostic_tag_count,
                                      HALA_ROBOTICS_KINEMATICS_DIAGNOSTIC_TAG_MAX, "runtime.error_model");
    hala_robotics_kinematics_tag_push(out_package->diagnostic_tags, &out_package->diagnostic_tag_count,
                                      HALA_ROBOTICS_KINEMATICS_DIAGNOSTIC_TAG_MAX, "runtime.diagnostic_tags");
    hala_robotics_kinematics_tag_push(out_package->diagnostic_tags, &out_package->diagnostic_tag_count,
                                      HALA_ROBOTICS_KINEMATICS_DIAGNOSTIC_TAG_MAX, "memory.object_pool");
    hala_robotics_kinematics_tag_push(out_package->diagnostic_tags, &out_package->diagnostic_tag_count,
                                      HALA_ROBOTICS_KINEMATICS_DIAGNOSTIC_TAG_MAX, "array.tensor_sparse_container");
    hala_robotics_kinematics_tag_push(out_package->diagnostic_tags, &out_package->diagnostic_tag_count,
                                      HALA_ROBOTICS_KINEMATICS_DIAGNOSTIC_TAG_MAX, "numeric.special_function_core");
    hala_robotics_kinematics_tag_push(out_package->diagnostic_tags, &out_package->diagnostic_tag_count,
                                      HALA_ROBOTICS_KINEMATICS_DIAGNOSTIC_TAG_MAX, "dual_role_ready");
    {
        int32_t tag_index;
        for (tag_index = 0; tag_index < report->diagnostic_tag_count; ++tag_index) {
            hala_robotics_kinematics_tag_push(out_package->diagnostic_tags, &out_package->diagnostic_tag_count,
                                              HALA_ROBOTICS_KINEMATICS_DIAGNOSTIC_TAG_MAX,
                                              report->diagnostic_tags[tag_index]);
        }
    }

    hala_robotics_kinematics_string_copy(out_package->bridge_scope, sizeof(out_package->bridge_scope), report->bridge_scope);
    hala_robotics_kinematics_string_copy(out_package->replacement_plan, sizeof(out_package->replacement_plan), report->replacement_plan);
    hala_robotics_kinematics_string_copy(out_package->exit_condition, sizeof(out_package->exit_condition), report->exit_condition);
    return HALA_OK;
}

hala_status_t hala_robotics_kinematics_sample_by_index(
    const hala_robotics_kinematics_workspace_t* workspace,
    size_t index,
    hala_robotics_kinematics_object_t** out_object,
    hala_robotics_kinematics_acceptance_case_t* out_case)
{
    if (out_object == NULL || out_case == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    *out_object = NULL;
    memset(out_case, 0, sizeof(*out_case));
    if (index >= hala_robotics_kinematics_acceptance_case_count()) {
        return HALA_ERR_INDEX;
    }

    *out_case = HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CASES[index];
    return hala_robotics_kinematics_build_sample_object(
        workspace,
        &HALA_ROBOTICS_KINEMATICS_SAMPLE_SPECS[index],
        out_object);
}

hala_status_t hala_robotics_kinematics_sample_teaching(
    const hala_robotics_kinematics_workspace_t* workspace,
    hala_robotics_kinematics_object_t** out_object,
    hala_robotics_kinematics_acceptance_case_t* out_case)
{
    return hala_robotics_kinematics_sample_by_index(workspace, 0u, out_object, out_case);
}

hala_status_t hala_robotics_kinematics_sample_planning_control(
    const hala_robotics_kinematics_workspace_t* workspace,
    hala_robotics_kinematics_object_t** out_object,
    hala_robotics_kinematics_acceptance_case_t* out_case)
{
    return hala_robotics_kinematics_sample_dynamics(workspace, out_object, out_case);
}

hala_status_t hala_robotics_kinematics_sample_dynamics(
    const hala_robotics_kinematics_workspace_t* workspace,
    hala_robotics_kinematics_object_t** out_object,
    hala_robotics_kinematics_acceptance_case_t* out_case)
{
    return hala_robotics_kinematics_sample_by_index(workspace, 1u, out_object, out_case);
}

hala_status_t hala_robotics_kinematics_sample_sensor_loading(
    const hala_robotics_kinematics_workspace_t* workspace,
    hala_robotics_kinematics_object_t** out_object,
    hala_robotics_kinematics_acceptance_case_t* out_case)
{
    return hala_robotics_kinematics_sample_by_index(workspace, 2u, out_object, out_case);
}

hala_status_t hala_robotics_kinematics_run_acceptance_case_by_index(
    const hala_robotics_kinematics_workspace_t* workspace,
    size_t index,
    const hala_robotics_kinematics_acceptance_gate_t* gate,
    hala_robotics_kinematics_acceptance_summary_t* out_summary,
    hala_robotics_kinematics_explain_report_t* out_report)
{
    hala_status_t status;
    hala_robotics_kinematics_acceptance_gate_t local_gate;
    hala_robotics_kinematics_object_t* object_handle = NULL;
    hala_robotics_kinematics_acceptance_case_t acceptance_case;

    if (out_summary == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    memset(out_summary, 0, sizeof(*out_summary));
    if (out_report != NULL) {
        memset(out_report, 0, sizeof(*out_report));
    }

    status = hala_robotics_kinematics_sample_by_index(workspace, index, &object_handle, &acceptance_case);
    if (status != HALA_OK) {
        return status;
    }

    if (gate != NULL) {
        local_gate = *gate;
    } else {
        hala_robotics_kinematics_acceptance_gate_default(&local_gate);
    }

    status = hala_robotics_kinematics_acceptance_run(object_handle, &acceptance_case, 1, &local_gate, out_summary);
    if (status == HALA_OK && out_report != NULL) {
        status = hala_robotics_kinematics_report_build(object_handle, &local_gate, out_summary, out_report);
    }

    hala_robotics_kinematics_object_destroy(object_handle);
    return status;
}

void hala_robotics_kinematics_package_reset(hala_robotics_kinematics_package_t* package_info) {
    if (package_info == NULL) {
        return;
    }
    memset(package_info, 0, sizeof(*package_info));
}

void hala_robotics_kinematics_public_sample_package_reset(
    hala_robotics_kinematics_public_sample_package_t* package_info)
{
    if (package_info == NULL) {
        return;
    }
    memset(package_info, 0, sizeof(*package_info));
}

void hala_robotics_kinematics_public_sample_package_release(
    hala_robotics_kinematics_public_sample_package_t* package_info)
{
    if (package_info == NULL) {
        return;
    }

    if (package_info->pose_record.abi_version == HALA_ROBOTICS_KINEMATICS_ABI_VERSION) {
        hala_robotics_kinematics_pose_record_release(&package_info->pose_record);
    }
    hala_robotics_kinematics_package_reset(&package_info->result_package);
    hala_robotics_kinematics_package_reset(&package_info->cache_package);
    hala_robotics_kinematics_package_reset(&package_info->scenario_package);
    memset(package_info, 0, sizeof(*package_info));
}

hala_status_t hala_robotics_kinematics_public_sample_package_build(
    const hala_robotics_kinematics_workspace_t* workspace,
    size_t index,
    hala_robotics_kinematics_public_sample_package_t* out_package)
{
    hala_robotics_kinematics_workspace_t local_workspace;
    hala_robotics_kinematics_object_t* object_handle = NULL;
    hala_robotics_kinematics_acceptance_case_t acceptance_case;
    hala_robotics_kinematics_acceptance_gate_t gate;
    const hala_robotics_kinematics_acceptance_case_t* acceptance_case_ref;
    const hala_robotics_kinematics_public_sample_contract_t* contract;
    char result_package_name[HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    char cache_package_name[HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    char scenario_package_name[HALA_ROBOTICS_KINEMATICS_LABEL_CAP];
    hala_status_t status;

    if (out_package == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (index >= hala_robotics_kinematics_public_sample_contract_count() ||
        index >= hala_robotics_kinematics_acceptance_case_count()) {
        return HALA_ERR_INDEX;
    }

    contract = hala_robotics_kinematics_public_sample_contract_at(index);
    acceptance_case_ref = hala_robotics_kinematics_acceptance_case_at(index);
    if (contract == NULL || acceptance_case_ref == NULL) {
        return HALA_ROBOTICS_KINEMATICS_STATUS(HALA_ERR_STATE);
    }

    if (out_package->abi_version == HALA_ROBOTICS_KINEMATICS_ABI_VERSION) {
        hala_robotics_kinematics_public_sample_package_release(out_package);
    } else {
        hala_robotics_kinematics_public_sample_package_reset(out_package);
    }
    out_package->abi_version = HALA_ROBOTICS_KINEMATICS_ABI_VERSION;
    out_package->contract = contract;
    out_package->acceptance_case = acceptance_case_ref;
    hala_robotics_kinematics_pose_record_reset(&out_package->pose_record);

    if (workspace != NULL) {
        local_workspace = *workspace;
    } else {
        hala_robotics_kinematics_workspace_default(&local_workspace);
    }
    hala_robotics_kinematics_acceptance_gate_default(&gate);

    status = hala_robotics_kinematics_sample_by_index(
        &local_workspace,
        index,
        &object_handle,
        &acceptance_case);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_robotics_kinematics_capture_pose(
        object_handle,
        acceptance_case.joint_values,
        &out_package->pose_record);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_robotics_kinematics_acceptance_run(
        object_handle,
        &acceptance_case,
        1,
        &gate,
        &out_package->acceptance_summary);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_robotics_kinematics_report_build(
        object_handle,
        &gate,
        &out_package->acceptance_summary,
        &out_package->explain_report);
    if (status != HALA_OK) {
        goto cleanup;
    }

    snprintf(result_package_name, sizeof(result_package_name), "%s_result_package", contract->sample_name);
    snprintf(cache_package_name, sizeof(cache_package_name), "%s_cache_package", contract->sample_name);
    snprintf(scenario_package_name, sizeof(scenario_package_name), "%s_scenario_package", contract->sample_name);

    status = hala_robotics_kinematics_result_package_init(
        &out_package->result_package,
        result_package_name,
        object_handle,
        acceptance_case_ref,
        &out_package->explain_report,
        &gate);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_robotics_kinematics_cache_package_init(
        &out_package->cache_package,
        cache_package_name,
        object_handle,
        acceptance_case_ref,
        &out_package->explain_report,
        &gate);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_robotics_kinematics_scenario_package_init(
        &out_package->scenario_package,
        scenario_package_name,
        object_handle,
        acceptance_case_ref,
        &out_package->explain_report,
        &gate);
    if (status != HALA_OK) {
        goto cleanup;
    }

    out_package->result_package.object_handle = NULL;
    out_package->cache_package.object_handle = NULL;
    out_package->scenario_package.object_handle = NULL;
    out_package->ready_for_freeze = out_package->explain_report.ready_for_freeze;

cleanup:
    if (object_handle != NULL) {
        hala_robotics_kinematics_object_destroy(object_handle);
    }
    if (status != HALA_OK) {
        hala_robotics_kinematics_public_sample_package_release(out_package);
    }
    return status;
}

hala_status_t hala_robotics_kinematics_result_package_init(
    hala_robotics_kinematics_package_t* out_package,
    const char* package_name,
    const hala_robotics_kinematics_object_t* object_handle,
    const hala_robotics_kinematics_acceptance_case_t* acceptance_case,
    const hala_robotics_kinematics_explain_report_t* report,
    const hala_robotics_kinematics_acceptance_gate_t* gate)
{
    return hala_robotics_kinematics_package_init_common(
        out_package,
        HALA_ROBOTICS_KINEMATICS_PACKAGE_RESULT_OBJECT,
        package_name,
        acceptance_case != NULL ? acceptance_case->package_path : "robotics/task-results",
        object_handle,
        acceptance_case,
        report,
        gate);
}

hala_status_t hala_robotics_kinematics_cache_package_init(
    hala_robotics_kinematics_package_t* out_package,
    const char* package_name,
    const hala_robotics_kinematics_object_t* object_handle,
    const hala_robotics_kinematics_acceptance_case_t* acceptance_case,
    const hala_robotics_kinematics_explain_report_t* report,
    const hala_robotics_kinematics_acceptance_gate_t* gate)
{
    char package_path[96];
    if (acceptance_case == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    snprintf(package_path, sizeof(package_path), "robotics/planning-cache/%s", acceptance_case->case_name);
    return hala_robotics_kinematics_package_init_common(
        out_package,
        HALA_ROBOTICS_KINEMATICS_PACKAGE_CACHE,
        package_name,
        package_path,
        object_handle,
        acceptance_case,
        report,
        gate);
}

hala_status_t hala_robotics_kinematics_scenario_package_init(
    hala_robotics_kinematics_package_t* out_package,
    const char* package_name,
    const hala_robotics_kinematics_object_t* object_handle,
    const hala_robotics_kinematics_acceptance_case_t* acceptance_case,
    const hala_robotics_kinematics_explain_report_t* report,
    const hala_robotics_kinematics_acceptance_gate_t* gate)
{
    char package_path[96];
    if (acceptance_case == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    snprintf(package_path, sizeof(package_path), "robotics/regression-samples/%s", acceptance_case->case_name);
    return hala_robotics_kinematics_package_init_common(
        out_package,
        HALA_ROBOTICS_KINEMATICS_PACKAGE_SCENARIO,
        package_name,
        package_path,
        object_handle,
        acceptance_case,
        report,
        gate);
}
