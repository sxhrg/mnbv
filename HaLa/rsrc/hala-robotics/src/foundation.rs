use std::collections::BTreeMap;

pub const HALA_ROBOTICS_KINEMATICS_FOUNDATION_PACKET: &str = "P1-ROBOTICS-KINEMATICS-020";
pub const HALA_ROBOTICS_KINEMATICS_VERSION_TAG: &str = "hala.robotics.kinematics.foundation.v1";
pub const HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ID: &str =
    "workspace_entry.robotics_kinematics_foundation";
pub const HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID: &str =
    "reciprocal_nonzero_jacobian_condition";
pub const HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CONDITION_METRIC_ID: &str =
    "min_reciprocal_nonzero_jacobian_condition";
pub const HALA_ROBOTICS_KINEMATICS_REFERENCE_WORKFLOW_ID: &str = "ros2_workflow_reference";
pub const HALA_ROBOTICS_KINEMATICS_REFERENCE_SCOPE: &str =
    "workflow_references_and_thresholds_only";
pub const HALA_ROBOTICS_KINEMATICS_REFERENCE_REPLACEMENT: &str =
    "self_hosted_formal_objects_and_samples";
pub const HALA_ROBOTICS_KINEMATICS_REFERENCE_EXIT_CONDITION: &str =
    "no_external_runtime_or_format_dependency";

pub const HALA_ROBOTICS_KINEMATICS_FOUNDATION_JSON: &str =
    include_str!("../assets/robotics_kinematics_foundation_freeze.json");
pub const HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_JSON: &str =
    include_str!("../assets/robotics_kinematics_workspace_entry.json");
pub const HALA_ROBOTICS_KINEMATICS_BRIDGE_EXIT_JSON: &str =
    include_str!("../bridge-plans/external_reference_exit.json");
pub const HALA_ROBOTICS_KINEMATICS_SAMPLE_TEACHING_JSON: &str =
    include_str!("../freeze-stage/teaching_planar_2r.json");
pub const HALA_ROBOTICS_KINEMATICS_SAMPLE_DYNAMICS_JSON: &str =
    include_str!("../freeze-stage/dynamics_replay_3r.json");
pub const HALA_ROBOTICS_KINEMATICS_SAMPLE_SENSOR_JSON: &str =
    include_str!("../freeze-stage/sensor_mount_rp.json");
pub const HALA_ROBOTICS_KINEMATICS_BASELINE_PROFILE_JSON: &str =
    include_str!("../performance-profiles/foundation_frozen_cpu_baseline.json");
pub const HALA_ROBOTICS_KINEMATICS_HARDWARE_PROMOTION_JSON: &str =
    include_str!("../performance-profiles/hardware_promotion_evaluation.json");
pub const HALA_ROBOTICS_KINEMATICS_TEMPLATE_TEACHING_JSON: &str =
    include_str!("../templates/robotics_kinematics_teaching_template.json");
pub const HALA_ROBOTICS_KINEMATICS_TEMPLATE_SENSOR_JSON: &str =
    include_str!("../templates/robotics_kinematics_sensor_loading_template.json");
pub const HALA_ROBOTICS_KINEMATICS_TEMPLATE_DYNAMICS_REPLAY_JSON: &str =
    include_str!("../templates/robotics_kinematics_dynamics_replay_template.json");
// Compatibility alias: preserve the legacy planning-control symbol name, but route it to
// the canonical public dynamics-replay template asset.
pub const HALA_ROBOTICS_KINEMATICS_TEMPLATE_PLANNING_JSON: &str =
    HALA_ROBOTICS_KINEMATICS_TEMPLATE_DYNAMICS_REPLAY_JSON;

pub const HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS: [&str; 4] = [
    "kinematics_object",
    "joint_parameter_table",
    "pose_record",
    "explain_report",
];

pub const HALA_ROBOTICS_KINEMATICS_PUBLIC_CAPABILITIES: [&str; 14] = [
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
    "kinematics_result_cache_scenario_packages",
];

pub const HALA_ROBOTICS_KINEMATICS_INTERNAL_VALIDATION_CAPABILITIES: [&str; 7] = [
    "ros2_workflow_reference",
    "matlab_robotics_system_toolbox_capability_threshold",
    "isaac_sim_result_interpretation_threshold",
    "avx2_batch_forward_kinematics_evaluation",
    "avx512_collision_batch_evaluation",
    "cuda_perception_trajectory_batch_evaluation",
    "external_bridge_exit_plan",
];

pub const HALA_ROBOTICS_KINEMATICS_RUNTIME_ALIGNMENT: [&str; 5] = [
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
];

pub const HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS: [&str; 3] = [
    "desktop_workspace",
    "task_scheduler",
    "project_engineering_space",
];

pub const HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILES: [&str; 3] = [
    "ros2_workflow_reference",
    "matlab_robotics_system_toolbox_capability_threshold",
    "isaac_sim_result_interpretation_threshold",
];

pub const HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGETS: [&str; 4] = [
    "doc02.runtime.error_model",
    "doc02.memory.object_pool",
    "doc02.array.tensor_sparse_container",
    "doc02.numeric.special_function_core",
];

pub const HALA_ROBOTICS_KINEMATICS_ASSET_PATHS: [&str; 11] = [
    "rsrc/hala-robotics/assets/robotics_kinematics_foundation_freeze.json",
    "rsrc/hala-robotics/assets/robotics_kinematics_workspace_entry.json",
    "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json",
    "rsrc/hala-robotics/freeze-stage/dynamics_replay_3r.json",
    "rsrc/hala-robotics/freeze-stage/sensor_mount_rp.json",
    "rsrc/hala-robotics/templates/robotics_kinematics_teaching_template.json",
    "rsrc/hala-robotics/templates/robotics_kinematics_sensor_loading_template.json",
    "rsrc/hala-robotics/templates/robotics_kinematics_dynamics_replay_template.json",
    "rsrc/hala-robotics/performance-profiles/foundation_frozen_cpu_baseline.json",
    "rsrc/hala-robotics/performance-profiles/hardware_promotion_evaluation.json",
    "rsrc/hala-robotics/bridge-plans/external_reference_exit.json",
];

pub const HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANES: [&str; 4] = [
    "self_hosted_c11_reference",
    "avx2_batch_forward_kinematics",
    "avx512_collision_batch",
    "cuda_perception_trajectory_batch",
];

const HALA_ROBOTICS_KINEMATICS_PACKAGE_KINDS: [&str; 3] = [
    "robot_and_task_result_object_package",
    "planning_and_perception_cache_package",
    "industry_scene_and_regression_package",
];
const HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL: [&str; 3] = [
    "robot_modeling_and_task_boundary_confirmation",
    "scene_asset_and_sensor_loading",
    "planning_strategy_and_control_configuration",
];
const HALA_ROBOTICS_KINEMATICS_WORKFLOW_MODELING: [&str; 2] = [
    "robot_modeling_and_task_boundary_confirmation",
    "planning_strategy_and_control_configuration",
];
const HALA_ROBOTICS_KINEMATICS_WORKFLOW_SENSOR: [&str; 2] = [
    "scene_asset_and_sensor_loading",
    "planning_strategy_and_control_configuration",
];
const HALA_ROBOTICS_KINEMATICS_OBJECTS_MODELING: [&str; 4] = [
    "kinematics_object",
    "joint_parameter_table",
    "pose_record",
    "explain_report",
];
const HALA_ROBOTICS_KINEMATICS_OBJECTS_SENSOR: [&str; 3] =
    ["kinematics_object", "joint_parameter_table", "pose_record"];
const HALA_ROBOTICS_KINEMATICS_OBJECTS_PLANNING: [&str; 4] = [
    "kinematics_object",
    "joint_parameter_table",
    "pose_record",
    "explain_report",
];
const HALA_ROBOTICS_KINEMATICS_OUTPUTS_MODELING: [&str; 2] = [
    "robot_and_task_result_object_package",
    "planning_and_perception_cache_package",
];
const HALA_ROBOTICS_KINEMATICS_OUTPUTS_SENSOR: [&str; 2] = [
    "planning_and_perception_cache_package",
    "industry_scene_and_regression_package",
];
const HALA_ROBOTICS_KINEMATICS_OUTPUTS_PLANNING: [&str; 3] = [
    "robot_and_task_result_object_package",
    "planning_and_perception_cache_package",
    "industry_scene_and_regression_package",
];
const HALA_ROBOTICS_KINEMATICS_GATE_IDS: [&str; 5] = [
    "formal_object_coverage",
    "workflow_coverage",
    "pose_accuracy",
    "condition_margin",
    "runtime_budget",
];
const HALA_ROBOTICS_KINEMATICS_RESULT_PACK_ASSETS: [&str; 3] = [
    "robot_and_task_result_object_package/kinematics_object",
    "robot_and_task_result_object_package/explain_report",
    "robotics/task-results",
];
const HALA_ROBOTICS_KINEMATICS_RESULT_PACK_REUSE: [&str; 2] = [
    "robot_modeling_and_task_boundary_confirmation",
    "planning_strategy_and_control_configuration",
];
const HALA_ROBOTICS_KINEMATICS_CACHE_PACK_ASSETS: [&str; 3] = [
    "planning_and_perception_cache_package/joint_parameter_table",
    "planning_and_perception_cache_package/pose_record",
    "robotics/planning-cache",
];
const HALA_ROBOTICS_KINEMATICS_CACHE_PACK_REUSE: [&str; 2] = [
    "scene_asset_and_sensor_loading",
    "planning_strategy_and_control_configuration",
];
const HALA_ROBOTICS_KINEMATICS_SCENARIO_PACK_ASSETS: [&str; 3] = [
    "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json",
    "rsrc/hala-robotics/freeze-stage/dynamics_replay_3r.json",
    "rsrc/hala-robotics/freeze-stage/sensor_mount_rp.json",
];
const HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALL: [&str; 2] = [
    "robotics_algorithm_engineer",
    "robotics_application_researcher",
];
const HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALGORITHM_ONLY: [&str; 1] = ["robotics_algorithm_engineer"];
const HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_ASSETS: [&str; 3] = [
    "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json",
    "rsrc/hala-robotics/freeze-stage/dynamics_replay_3r.json",
    "rsrc/hala-robotics/freeze-stage/sensor_mount_rp.json",
];
const HALA_ROBOTICS_KINEMATICS_PUBLIC_TEMPLATE_ASSETS: [&str; 3] = [
    "rsrc/hala-robotics/templates/robotics_kinematics_teaching_template.json",
    "rsrc/hala-robotics/templates/robotics_kinematics_sensor_loading_template.json",
    "rsrc/hala-robotics/templates/robotics_kinematics_dynamics_replay_template.json",
];

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaRoboticsKinematicsStage {
    FoundationFreeze,
    FirstBatchUsableCapability,
    CrossModuleCoordination,
    PerformanceClosure,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaRoboticsKinematicsCommitmentLevel {
    InternalOnly,
    InternalValidation,
    PublicMainline,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaRoboticsKinematicsGateDimension {
    FunctionalCompleteness,
    NumericalStability,
    PerformanceCeiling,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaRoboticsKinematicsSampleKind {
    Teaching,
    DynamicsReplay,
    SensorLoading,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsFormalObject {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaRoboticsKinematicsCommitmentLevel,
    pub required_by_workflows: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsFormalAssetPack {
    pub pack_id: &'static str,
    pub asset_path: &'static str,
    pub contained_assets: &'static [&'static str],
    pub reuse_workflows: &'static [&'static str],
    pub commitment: HalaRoboticsKinematicsCommitmentLevel,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsWorkflowContract {
    pub workflow_id: &'static str,
    pub display_name: &'static str,
    pub required_objects: &'static [&'static str],
    pub outputs: &'static [&'static str],
    pub commitment: HalaRoboticsKinematicsCommitmentLevel,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaRoboticsKinematicsAcceptanceGate {
    pub gate_id: &'static str,
    pub dimension: HalaRoboticsKinematicsGateDimension,
    pub metric_id: &'static str,
    pub comparator: &'static str,
    pub threshold: f64,
    pub unit: &'static str,
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaRoboticsKinematicsAcceptanceCase {
    pub case_id: &'static str,
    pub stage: HalaRoboticsKinematicsStage,
    pub sample_kind: HalaRoboticsKinematicsSampleKind,
    pub scenario: &'static str,
    pub title: &'static str,
    pub workflow_role: &'static str,
    pub template_id: &'static str,
    pub builder: &'static str,
    pub sample_name: &'static str,
    pub asset_path: &'static str,
    pub workflow_lanes: &'static [&'static str],
    pub gate_ids: &'static [&'static str],
    pub result_package_path: &'static str,
    pub cache_package_path: &'static str,
    pub scenario_package_path: &'static str,
    pub runtime_budget_us: f64,
    pub public_case: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsTemplateAsset {
    pub template_id: &'static str,
    pub scenario: &'static str,
    pub workflow_id: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaRoboticsKinematicsCommitmentLevel,
    pub reference_profile: &'static str,
    pub public_example: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsStageDeliverable {
    pub deliverable_id: &'static str,
    pub category: &'static str,
    pub asset_path: &'static str,
    pub stage: HalaRoboticsKinematicsStage,
    pub commitment: HalaRoboticsKinematicsCommitmentLevel,
    pub audience: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsExternalBridge {
    pub bridge_id: &'static str,
    pub upstream: &'static str,
    pub scope: &'static str,
    pub commitment: HalaRoboticsKinematicsCommitmentLevel,
    pub replacement_plan: &'static str,
    pub exit_condition: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsPromotionRule {
    pub capability_id: &'static str,
    pub current_commitment: HalaRoboticsKinematicsCommitmentLevel,
    pub target_commitment: HalaRoboticsKinematicsCommitmentLevel,
    pub target_stage: HalaRoboticsKinematicsStage,
    pub condition: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsCapabilityContract {
    pub capability_id: &'static str,
    pub commitment_level: HalaRoboticsKinematicsCommitmentLevel,
    pub public_contract: bool,
    pub internal_only: bool,
    pub validation_only: bool,
    pub current_stage: HalaRoboticsKinematicsStage,
    pub promotion_target_stage: Option<HalaRoboticsKinematicsStage>,
    pub promotion_target_commitment: Option<HalaRoboticsKinematicsCommitmentLevel>,
    pub promotion_condition: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsSharedFoundationReusePoint {
    pub reuse_id: &'static str,
    pub foundation_owner: &'static str,
    pub foundation_asset: &'static str,
    pub reuse_kind: &'static str,
    pub purpose: &'static str,
    pub required_objects: &'static [&'static str],
    pub workflow_lanes: &'static [&'static str],
    pub diagnostic_tags: &'static [&'static str],
    pub writeback_target: &'static str,
    pub commitment: HalaRoboticsKinematicsCommitmentLevel,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsWorkspaceEntryRoute {
    pub route_id: &'static str,
    pub display_name: &'static str,
    pub target: &'static str,
    pub package_kinds: &'static [&'static str],
    pub required_objects: &'static [&'static str],
    pub commitment: HalaRoboticsKinematicsCommitmentLevel,
    pub project_space_family: &'static str,
    pub scheduler_lane: &'static str,
    pub public_route: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsWorkspaceHandoff {
    pub handoff_id: &'static str,
    pub entry_id: &'static str,
    pub route_id: &'static str,
    pub target: &'static str,
    pub project_space_family: &'static str,
    pub scheduler_lane: &'static str,
    pub stage: HalaRoboticsKinematicsStage,
    pub commitment: HalaRoboticsKinematicsCommitmentLevel,
    pub package_kinds: &'static [&'static str],
    pub required_objects: &'static [&'static str],
    pub public_sample_ids: &'static [&'static str],
    pub diagnostic_tags: &'static [&'static str],
    pub ready_for_freeze: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsPublicSampleContract {
    pub sample_id: &'static str,
    pub sample_name: &'static str,
    pub title: &'static str,
    pub sample_kind: HalaRoboticsKinematicsSampleKind,
    pub workflow_role: &'static str,
    pub template_id: &'static str,
    pub reference_profile: &'static str,
    pub asset_path: &'static str,
    pub result_package_path: &'static str,
    pub cache_package_path: &'static str,
    pub scenario_package_path: &'static str,
    pub integration_targets: &'static [&'static str],
    pub required_objects: &'static [&'static str],
    pub commitment: HalaRoboticsKinematicsCommitmentLevel,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsPublicSamplePackage {
    pub sample_id: &'static str,
    pub sample_name: &'static str,
    pub template_id: &'static str,
    pub asset_path: &'static str,
    pub ready_for_freeze: bool,
    pub bridge_scope: &'static str,
    pub entry_targets: &'static [&'static str],
    pub result_package_path: &'static str,
    pub cache_package_path: &'static str,
    pub scenario_package_path: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsPublicSampleInventory {
    pub sample_id: &'static str,
    pub sample_name: &'static str,
    pub template_id: &'static str,
    pub asset_path: &'static str,
    pub ready_for_freeze: bool,
    pub bridge_scope: &'static str,
    pub entry_targets: &'static [&'static str],
    pub result_package_path: &'static str,
    pub cache_package_path: &'static str,
    pub scenario_package_path: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaRoboticsKinematicsSampleBundle {
    pub sample_id: &'static str,
    pub sample_name: &'static str,
    pub title: &'static str,
    pub workflow_role: &'static str,
    pub sample_kind: HalaRoboticsKinematicsSampleKind,
    pub reference_profile: &'static str,
    pub template_id: &'static str,
    pub asset_path: &'static str,
    pub object_id: &'static str,
    pub robot_name: &'static str,
    pub base_frame: &'static str,
    pub tool_frame: &'static str,
    pub workflow_ids: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub joint_values: &'static [f64],
    pub expected_position: [f64; 3],
    pub expected_quaternion: [f64; 4],
    pub position_tolerance: f64,
    pub orientation_tolerance: f64,
    pub condition_metric_id: &'static str,
    pub min_condition_estimate: f64,
    pub runtime_budget_us: f64,
    pub result_package_path: &'static str,
    pub cache_package_path: &'static str,
    pub scenario_package_path: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsAlignmentEntry {
    pub key: &'static str,
    pub value: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsRuntimeAlignmentEntry {
    pub value: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsBackflowTargetEntry {
    pub value: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsIntegrationTargetEntry {
    pub value: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsReferenceProfileEntry {
    pub value: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsHardwareEvaluationLaneEntry {
    pub value: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsExternalBridgePolicy {
    pub ros2_scope: &'static str,
    pub matlab_scope: &'static str,
    pub isaac_sim_scope: &'static str,
    pub replacement_plan: &'static str,
    pub exit_condition: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsAssetDocument {
    pub asset_id: &'static str,
    pub asset_path: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaRoboticsKinematicsPerformanceBaseline {
    pub profile_id: &'static str,
    pub stage: HalaRoboticsKinematicsStage,
    pub hardware_lane: &'static str,
    pub per_case_runtime_us_budget: f64,
    pub single_pose_capture_target_us: f64,
    pub batch_forward_reference_size: usize,
    pub condition_metric_id: &'static str,
    pub rotation_drift_budget: f64,
    pub coverage: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsHardwarePromotionLane {
    pub lane_id: &'static str,
    pub commitment_level: HalaRoboticsKinematicsCommitmentLevel,
    pub promotion_condition: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsHardwarePromotionProfile {
    pub profile_id: &'static str,
    pub stage: HalaRoboticsKinematicsStage,
    pub reference_lane: &'static str,
    pub lanes: &'static [HalaRoboticsKinematicsHardwarePromotionLane],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsBridgeExitPlan {
    pub plan_id: &'static str,
    pub scope: &'static str,
    pub references: &'static [&'static str],
    pub replacement_plan: &'static str,
    pub exit_condition: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaRoboticsKinematicsResultInterpretation {
    pub condition_metric_id: &'static str,
    pub condition_estimate_formula: &'static str,
    pub condition_estimate_range: (f64, f64),
    pub condition_low_warning_threshold: f64,
    pub condition_estimate_note: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaRoboticsKinematicsStageManifest {
    pub stage: HalaRoboticsKinematicsStage,
    pub direct_service_workflows: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub asset_packs: &'static [&'static str],
    pub object_level: HalaRoboticsKinematicsCommitmentLevel,
    pub joint_parameter_table_level: HalaRoboticsKinematicsCommitmentLevel,
    pub pose_record_level: HalaRoboticsKinematicsCommitmentLevel,
    pub explain_report_level: HalaRoboticsKinematicsCommitmentLevel,
    pub acceptance_level: HalaRoboticsKinematicsCommitmentLevel,
    pub inverse_kinematics_level: HalaRoboticsKinematicsCommitmentLevel,
    pub avx2_batch_level: HalaRoboticsKinematicsCommitmentLevel,
    pub avx512_collision_level: HalaRoboticsKinematicsCommitmentLevel,
    pub cuda_batch_level: HalaRoboticsKinematicsCommitmentLevel,
    pub external_bridge_required: bool,
    pub reference_workflow: &'static str,
    pub bridge_scope: &'static str,
    pub replacement_plan: &'static str,
    pub exit_condition: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaRoboticsKinematicsFoundationReadiness {
    pub current_stage: HalaRoboticsKinematicsStage,
    pub promotion_target: HalaRoboticsKinematicsStage,
    pub frozen_object_coverage_ratio: f64,
    pub workflow_coverage_ratio: f64,
    pub public_sample_contract_coverage_ratio: f64,
    pub public_sample_acceptance_pass_ratio: f64,
    pub workspace_route_coverage_ratio: f64,
    pub shared_reuse_coverage_ratio: f64,
    pub bridge_exit_coverage_ratio: f64,
    pub hardware_lane_coverage_ratio: f64,
    pub promotion_rule_coverage_ratio: f64,
    pub min_condition_estimate: f64,
    pub min_performance_score: f64,
    pub gate_ids: &'static [&'static str],
    pub gate_statuses: &'static [bool],
    pub blocking_items: &'static [&'static str],
    pub promotion_ready: bool,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaRoboticsKinematicsFoundationContracts {
    pub packet: &'static str,
    pub stage: HalaRoboticsKinematicsStage,
    pub version_semantics: &'static str,
    pub stage_manifest: HalaRoboticsKinematicsStageManifest,
    pub frozen_objects: &'static [&'static str],
    pub public_capabilities: &'static [&'static str],
    pub internal_validation_capabilities: &'static [&'static str],
    pub capability_contracts: &'static [HalaRoboticsKinematicsCapabilityContract],
    pub formal_objects: &'static [HalaRoboticsKinematicsFormalObject],
    pub formal_asset_packs: &'static [HalaRoboticsKinematicsFormalAssetPack],
    pub workflows: &'static [HalaRoboticsKinematicsWorkflowContract],
    pub acceptance_gates: &'static [HalaRoboticsKinematicsAcceptanceGate],
    pub acceptance_cases: &'static [HalaRoboticsKinematicsAcceptanceCase],
    pub template_assets: &'static [HalaRoboticsKinematicsTemplateAsset],
    pub stage_deliverables: &'static [HalaRoboticsKinematicsStageDeliverable],
    pub external_bridges: &'static [HalaRoboticsKinematicsExternalBridge],
    pub promotion_rules: &'static [HalaRoboticsKinematicsPromotionRule],
    pub shared_foundation_reuse_points:
        &'static [HalaRoboticsKinematicsSharedFoundationReusePoint],
    pub public_sample_contracts: &'static [HalaRoboticsKinematicsPublicSampleContract],
    pub public_sample_inventory: &'static [HalaRoboticsKinematicsPublicSampleInventory],
    pub workspace_entry_id: &'static str,
    pub workspace_entry_routes: &'static [HalaRoboticsKinematicsWorkspaceEntryRoute],
    pub runtime_alignment: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub reference_profiles: &'static [&'static str],
    pub foundation_backflow_targets: &'static [&'static str],
    pub shared_foundation_alignment: &'static [HalaRoboticsKinematicsAlignmentEntry],
    pub reference_alignment: &'static [HalaRoboticsKinematicsAlignmentEntry],
    pub external_bridge_policy: HalaRoboticsKinematicsExternalBridgePolicy,
    pub result_interpretation: HalaRoboticsKinematicsResultInterpretation,
    pub asset_paths: &'static [&'static str],
    pub hardware_evaluation_lanes: &'static [&'static str],
}

// Canonical freeze-stage object name: keep the legacy "contracts" spelling as a
// compatibility alias, but freeze the public Rust surface on "foundation packet"
// to match the C/Python layers and the resource asset ids.
pub type HalaRoboticsKinematicsFoundationPacket = HalaRoboticsKinematicsFoundationContracts;

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaRoboticsKinematicsFoundationWorkspaceEntry {
    pub entry_id: &'static str,
    pub foundation_packet: &'static HalaRoboticsKinematicsFoundationPacket,
    pub stage_manifest: HalaRoboticsKinematicsStageManifest,
    pub route_contracts: &'static [HalaRoboticsKinematicsWorkspaceEntryRoute],
    pub workspace_handoffs: &'static [HalaRoboticsKinematicsWorkspaceHandoff],
    pub public_sample_contracts: &'static [HalaRoboticsKinematicsPublicSampleContract],
    pub public_sample_inventory: &'static [HalaRoboticsKinematicsPublicSampleInventory],
    pub public_sample_packages: &'static [HalaRoboticsKinematicsPublicSamplePackage],
    pub public_sample_assets: &'static [&'static str],
    pub template_assets: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub asset_path: &'static str,
    pub readiness: HalaRoboticsKinematicsFoundationReadiness,
    pub result_interpretation: HalaRoboticsKinematicsResultInterpretation,
}

pub const HALA_ROBOTICS_KINEMATICS_FORMAL_OBJECTS: [HalaRoboticsKinematicsFormalObject; 4] = [
    HalaRoboticsKinematicsFormalObject {
        object_id: "kinematics_object",
        display_name: "Kinematics Object",
        asset_path: "robot_and_task_result_object_package/kinematics_object",
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        required_by_workflows: &HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
    },
    HalaRoboticsKinematicsFormalObject {
        object_id: "joint_parameter_table",
        display_name: "Joint Parameter Table",
        asset_path: "planning_and_perception_cache_package/joint_parameter_table",
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        required_by_workflows: &HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
    },
    HalaRoboticsKinematicsFormalObject {
        object_id: "pose_record",
        display_name: "Pose Record",
        asset_path: "planning_and_perception_cache_package/pose_record",
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        required_by_workflows: &HALA_ROBOTICS_KINEMATICS_WORKFLOW_SENSOR,
    },
    HalaRoboticsKinematicsFormalObject {
        object_id: "explain_report",
        display_name: "Explain Report",
        asset_path: "robot_and_task_result_object_package/explain_report",
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        required_by_workflows: &HALA_ROBOTICS_KINEMATICS_WORKFLOW_MODELING,
    },
];

pub const HALA_ROBOTICS_KINEMATICS_FORMAL_ASSET_PACKS: [HalaRoboticsKinematicsFormalAssetPack; 3] = [
    HalaRoboticsKinematicsFormalAssetPack {
        pack_id: "robot_and_task_result_object_package",
        asset_path: "robot_and_task_result_object_package",
        contained_assets: &HALA_ROBOTICS_KINEMATICS_RESULT_PACK_ASSETS,
        reuse_workflows: &HALA_ROBOTICS_KINEMATICS_RESULT_PACK_REUSE,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
    },
    HalaRoboticsKinematicsFormalAssetPack {
        pack_id: "planning_and_perception_cache_package",
        asset_path: "planning_and_perception_cache_package",
        contained_assets: &HALA_ROBOTICS_KINEMATICS_CACHE_PACK_ASSETS,
        reuse_workflows: &HALA_ROBOTICS_KINEMATICS_CACHE_PACK_REUSE,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
    },
    HalaRoboticsKinematicsFormalAssetPack {
        pack_id: "industry_scene_and_regression_package",
        asset_path: "industry_scene_and_regression_package",
        contained_assets: &HALA_ROBOTICS_KINEMATICS_SCENARIO_PACK_ASSETS,
        reuse_workflows: &HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
    },
];

pub const HALA_ROBOTICS_KINEMATICS_WORKFLOW_CONTRACTS: [HalaRoboticsKinematicsWorkflowContract; 3] = [
    HalaRoboticsKinematicsWorkflowContract {
        workflow_id: "robot_modeling_and_task_boundary_confirmation",
        display_name: "Robot Modeling And Task Boundary Confirmation",
        required_objects: &HALA_ROBOTICS_KINEMATICS_OBJECTS_MODELING,
        outputs: &HALA_ROBOTICS_KINEMATICS_OUTPUTS_MODELING,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
    },
    HalaRoboticsKinematicsWorkflowContract {
        workflow_id: "scene_asset_and_sensor_loading",
        display_name: "Scene Asset And Sensor Loading",
        required_objects: &HALA_ROBOTICS_KINEMATICS_OBJECTS_SENSOR,
        outputs: &HALA_ROBOTICS_KINEMATICS_OUTPUTS_SENSOR,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
    },
    HalaRoboticsKinematicsWorkflowContract {
        workflow_id: "planning_strategy_and_control_configuration",
        display_name: "Planning Strategy And Control Configuration",
        required_objects: &HALA_ROBOTICS_KINEMATICS_OBJECTS_PLANNING,
        outputs: &HALA_ROBOTICS_KINEMATICS_OUTPUTS_PLANNING,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
    },
];

pub const HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_GATES: [HalaRoboticsKinematicsAcceptanceGate; 5] = [
    HalaRoboticsKinematicsAcceptanceGate {
        gate_id: "formal_object_coverage",
        dimension: HalaRoboticsKinematicsGateDimension::FunctionalCompleteness,
        metric_id: "formal_object_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &[
            "robot_and_task_result_object_package/kinematics_object",
            "planning_and_perception_cache_package/joint_parameter_table",
            "planning_and_perception_cache_package/pose_record",
            "robot_and_task_result_object_package/explain_report",
        ],
    },
    HalaRoboticsKinematicsAcceptanceGate {
        gate_id: "workflow_coverage",
        dimension: HalaRoboticsKinematicsGateDimension::FunctionalCompleteness,
        metric_id: "required_workflow_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &[
            "robot_modeling_and_task_boundary_confirmation",
            "scene_asset_and_sensor_loading",
            "planning_strategy_and_control_configuration",
        ],
    },
    HalaRoboticsKinematicsAcceptanceGate {
        gate_id: "pose_accuracy",
        dimension: HalaRoboticsKinematicsGateDimension::NumericalStability,
        metric_id: "position_and_orientation_error",
        comparator: "<=",
        threshold: 1.0e-9,
        unit: "si",
        evidence_assets: &[
            "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json",
            "rsrc/hala-robotics/freeze-stage/dynamics_replay_3r.json",
            "rsrc/hala-robotics/freeze-stage/sensor_mount_rp.json",
        ],
    },
    HalaRoboticsKinematicsAcceptanceGate {
        gate_id: "condition_margin",
        dimension: HalaRoboticsKinematicsGateDimension::NumericalStability,
        metric_id: HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CONDITION_METRIC_ID,
        comparator: ">=",
        threshold: 0.10,
        unit: "ratio",
        evidence_assets: &["planning_and_perception_cache_package/pose_record"],
    },
    HalaRoboticsKinematicsAcceptanceGate {
        gate_id: "runtime_budget",
        dimension: HalaRoboticsKinematicsGateDimension::PerformanceCeiling,
        metric_id: "per_case_runtime_us",
        comparator: "<=",
        threshold: 5000.0,
        unit: "us",
        evidence_assets: &[
            "rsrc/hala-robotics/performance-profiles/foundation_frozen_cpu_baseline.json",
            "rsrc/hala-robotics/performance-profiles/hardware_promotion_evaluation.json",
        ],
    },
];

pub const HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CASES: [HalaRoboticsKinematicsAcceptanceCase; 3] = [
    HalaRoboticsKinematicsAcceptanceCase {
        case_id: "robotics_kinematics_teaching_case_v1",
        stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        sample_kind: HalaRoboticsKinematicsSampleKind::Teaching,
        scenario: "robotics_kinematics_teaching_sample",
        title: "Robot Kinematics Teaching Example",
        workflow_role: "teaching",
        template_id: "robotics_kinematics_teaching",
        builder: "hala_robotics_kinematics_sample_teaching",
        sample_name: "teaching_planar_2r",
        asset_path: "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json",
        workflow_lanes: &HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
        gate_ids: &HALA_ROBOTICS_KINEMATICS_GATE_IDS,
        result_package_path: "robotics/task-results/teaching_planar_2r",
        cache_package_path: "robotics/planning-cache/teaching_planar_2r",
        scenario_package_path: "robotics/regression-samples/teaching_planar_2r",
        runtime_budget_us: 2000.0,
        public_case: true,
    },
    HalaRoboticsKinematicsAcceptanceCase {
        case_id: "robotics_kinematics_dynamics_case_v1",
        stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        sample_kind: HalaRoboticsKinematicsSampleKind::DynamicsReplay,
        scenario: "dynamics_modeling_research_reproduction",
        title: "Dynamics Modeling Research Reproduction",
        workflow_role: "research_reproduction",
        template_id: "robotics_kinematics_dynamics_replay",
        builder: "hala_robotics_kinematics_sample_dynamics",
        sample_name: "dynamics_replay_3r",
        asset_path: "rsrc/hala-robotics/freeze-stage/dynamics_replay_3r.json",
        workflow_lanes: &HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
        gate_ids: &HALA_ROBOTICS_KINEMATICS_GATE_IDS,
        result_package_path: "robotics/task-results/dynamics_replay_3r",
        cache_package_path: "robotics/planning-cache/dynamics_replay_3r",
        scenario_package_path: "robotics/regression-samples/dynamics_replay_3r",
        runtime_budget_us: 2500.0,
        public_case: true,
    },
    HalaRoboticsKinematicsAcceptanceCase {
        case_id: "robotics_kinematics_sensor_case_v1",
        stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        sample_kind: HalaRoboticsKinematicsSampleKind::SensorLoading,
        scenario: "scene_sensor_loading_pose_capture",
        title: "Scene Sensor Loading Pose Capture",
        workflow_role: "public_sample",
        template_id: "robotics_kinematics_sensor_mount",
        builder: "hala_robotics_kinematics_sample_sensor_loading",
        sample_name: "sensor_mount_rp",
        asset_path: "rsrc/hala-robotics/freeze-stage/sensor_mount_rp.json",
        workflow_lanes: &HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
        gate_ids: &HALA_ROBOTICS_KINEMATICS_GATE_IDS,
        result_package_path: "robotics/task-results/sensor_mount_rp",
        cache_package_path: "robotics/planning-cache/sensor_mount_rp",
        scenario_package_path: "robotics/regression-samples/sensor_mount_rp",
        runtime_budget_us: 2000.0,
        public_case: true,
    },
];

pub const HALA_ROBOTICS_KINEMATICS_TEMPLATE_ASSETS: [HalaRoboticsKinematicsTemplateAsset; 5] = [
    HalaRoboticsKinematicsTemplateAsset {
        template_id: "robotics_kinematics_teaching",
        scenario: "robotics_kinematics_teaching_sample",
        workflow_id: "robot_modeling_and_task_boundary_confirmation",
        asset_path: "rsrc/hala-robotics/templates/robotics_kinematics_teaching_template.json",
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        reference_profile: "ros2_workflow_reference",
        public_example: true,
    },
    HalaRoboticsKinematicsTemplateAsset {
        template_id: "robotics_kinematics_sensor_mount",
        scenario: "scene_sensor_loading_pose_capture",
        workflow_id: "scene_asset_and_sensor_loading",
        asset_path: "rsrc/hala-robotics/templates/robotics_kinematics_sensor_loading_template.json",
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        reference_profile: "isaac_sim_result_interpretation_threshold",
        public_example: true,
    },
    HalaRoboticsKinematicsTemplateAsset {
        template_id: "robotics_kinematics_dynamics_replay",
        scenario: "dynamics_modeling_research_reproduction",
        workflow_id: "planning_strategy_and_control_configuration",
        asset_path:
            "rsrc/hala-robotics/templates/robotics_kinematics_dynamics_replay_template.json",
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        reference_profile: "matlab_robotics_system_toolbox_capability_threshold",
        public_example: true,
    },
    HalaRoboticsKinematicsTemplateAsset {
        template_id: "robotics_kinematics_hardware_promotion",
        scenario: "avx2_avx512_cuda_hardware_promotion_evaluation",
        workflow_id: "planning_strategy_and_control_configuration",
        asset_path: "rsrc/hala-robotics/performance-profiles/hardware_promotion_evaluation.json",
        commitment: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
        reference_profile: "matlab_robotics_system_toolbox_capability_threshold",
        public_example: false,
    },
    HalaRoboticsKinematicsTemplateAsset {
        template_id: "robotics_kinematics_external_reference_exit",
        scenario: "external_reference_exit_plan",
        workflow_id: "scene_asset_and_sensor_loading",
        asset_path: "rsrc/hala-robotics/bridge-plans/external_reference_exit.json",
        commitment: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
        reference_profile: "ros2_workflow_reference",
        public_example: false,
    },
];

pub const HALA_ROBOTICS_KINEMATICS_STAGE_DELIVERABLES: [HalaRoboticsKinematicsStageDeliverable; 7] = [
    HalaRoboticsKinematicsStageDeliverable {
        deliverable_id: "foundation_function_contracts",
        category: "function",
        asset_path: "robot_and_task_result_object_package",
        stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        audience: &HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALL,
    },
    HalaRoboticsKinematicsStageDeliverable {
        deliverable_id: "foundation_performance_baseline",
        category: "performance",
        asset_path: "rsrc/hala-robotics/performance-profiles/foundation_frozen_cpu_baseline.json",
        stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        audience: &HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALGORITHM_ONLY,
    },
    HalaRoboticsKinematicsStageDeliverable {
        deliverable_id: "foundation_diagnostic_contracts",
        category: "diagnostics",
        asset_path: "runtime.error_model",
        stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        audience: &HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALL,
    },
    HalaRoboticsKinematicsStageDeliverable {
        deliverable_id: "foundation_reference_documentation",
        category: "documentation",
        asset_path: "rsrc/hala-robotics/assets/robotics_kinematics_foundation_freeze.json",
        stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        audience: &HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALL,
    },
    HalaRoboticsKinematicsStageDeliverable {
        deliverable_id: "foundation_template_assets",
        category: "templates",
        asset_path: "rsrc/hala-robotics/templates",
        stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        audience: &HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALL,
    },
    HalaRoboticsKinematicsStageDeliverable {
        deliverable_id: "foundation_public_samples",
        category: "public_samples",
        asset_path: "rsrc/hala-robotics/freeze-stage",
        stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        audience: &HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALL,
    },
    HalaRoboticsKinematicsStageDeliverable {
        deliverable_id: "foundation_workspace_entry",
        category: "integration",
        asset_path: "rsrc/hala-robotics/assets/robotics_kinematics_workspace_entry.json",
        stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        audience: &HALA_ROBOTICS_KINEMATICS_AUDIENCE_ALL,
    },
];

pub const HALA_ROBOTICS_KINEMATICS_EXTERNAL_BRIDGES: [HalaRoboticsKinematicsExternalBridge; 3] = [
    HalaRoboticsKinematicsExternalBridge {
        bridge_id: "ros2_workflow_reference_bridge",
        upstream: "ROS 2",
        scope: "workflow organization, migration wording, and teaching-sample layout only",
        commitment: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
        replacement_plan:
            "keep self-owned formal objects and preserve ROS 2 references in templates only",
        exit_condition:
            "public workflows and teaching assets run end-to-end without ROS 2-specific assumptions",
    },
    HalaRoboticsKinematicsExternalBridge {
        bridge_id: "matlab_capability_threshold_bridge",
        upstream: "MATLAB Robotics System Toolbox",
        scope: "capability thresholds, template wording, and result-interpretation thresholds only",
        commitment: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
        replacement_plan:
            "retain self-owned acceptance gates and keep MATLAB numbers only as benchmark evidence",
        exit_condition:
            "frozen acceptance cases and reports remain stable on self-developed implementations",
    },
    HalaRoboticsKinematicsExternalBridge {
        bridge_id: "isaac_sim_result_interpretation_bridge",
        upstream: "Isaac Sim",
        scope: "sensor-loading interpretation standards and scenario-template wording only",
        commitment: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
        replacement_plan:
            "move public pose-capture explanations and templates to self-owned interpretation rules",
        exit_condition:
            "public sensor-loading workflows explain results without Isaac Sim bridge text",
    },
];

pub const HALA_ROBOTICS_KINEMATICS_PROMOTION_RULES: [HalaRoboticsKinematicsPromotionRule; 4] = [
    HalaRoboticsKinematicsPromotionRule { capability_id: "inverse_kinematics", current_commitment: HalaRoboticsKinematicsCommitmentLevel::InternalOnly, target_commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline, target_stage: HalaRoboticsKinematicsStage::FirstBatchUsableCapability, condition: "promote only after frozen objects, public samples, and report interpretation stay stable across long-term regression" },
    HalaRoboticsKinematicsPromotionRule { capability_id: "avx2_batch_forward_kinematics", current_commitment: HalaRoboticsKinematicsCommitmentLevel::InternalValidation, target_commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline, target_stage: HalaRoboticsKinematicsStage::PerformanceClosure, condition: "promote only when AVX2 materially improves user-visible batch-forward or local-planning latency" },
    HalaRoboticsKinematicsPromotionRule { capability_id: "avx512_collision_batch", current_commitment: HalaRoboticsKinematicsCommitmentLevel::InternalValidation, target_commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline, target_stage: HalaRoboticsKinematicsStage::PerformanceClosure, condition: "promote only when AVX-512 materially improves multi-sensor fusion and collision-batch throughput" },
    HalaRoboticsKinematicsPromotionRule { capability_id: "cuda_perception_trajectory_batch", current_commitment: HalaRoboticsKinematicsCommitmentLevel::InternalValidation, target_commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline, target_stage: HalaRoboticsKinematicsStage::PerformanceClosure, condition: "promote only when CUDA materially improves perception and trajectory batch workloads in formal user flows" },
];

pub const HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACTS:
    [HalaRoboticsKinematicsCapabilityContract; 25] = [
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "formal_kinematics_object",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        public_contract: true,
        internal_only: false,
        validation_only: false,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: None,
        promotion_target_commitment: None,
        promotion_condition: "",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "formal_joint_parameter_table",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        public_contract: true,
        internal_only: false,
        validation_only: false,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: None,
        promotion_target_commitment: None,
        promotion_condition: "",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "formal_pose_record",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        public_contract: true,
        internal_only: false,
        validation_only: false,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: None,
        promotion_target_commitment: None,
        promotion_condition: "",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "formal_explain_report",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        public_contract: true,
        internal_only: false,
        validation_only: false,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: None,
        promotion_target_commitment: None,
        promotion_condition: "",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "formal_asset_pack_contracts",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        public_contract: true,
        internal_only: false,
        validation_only: false,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: None,
        promotion_target_commitment: None,
        promotion_condition: "",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "foundation_stage_deliverables",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        public_contract: true,
        internal_only: false,
        validation_only: false,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: None,
        promotion_target_commitment: None,
        promotion_condition: "",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "workflow_robot_modeling_and_task_boundary_confirmation",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        public_contract: true,
        internal_only: false,
        validation_only: false,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: None,
        promotion_target_commitment: None,
        promotion_condition: "",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "workflow_scene_asset_and_sensor_loading",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        public_contract: true,
        internal_only: false,
        validation_only: false,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: None,
        promotion_target_commitment: None,
        promotion_condition: "",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "workflow_planning_strategy_and_control_configuration",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        public_contract: true,
        internal_only: false,
        validation_only: false,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: None,
        promotion_target_commitment: None,
        promotion_condition: "",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "kinematics_foundation_packet",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        public_contract: true,
        internal_only: false,
        validation_only: false,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: None,
        promotion_target_commitment: None,
        promotion_condition: "",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "kinematics_acceptance_suite",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        public_contract: true,
        internal_only: false,
        validation_only: false,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: None,
        promotion_target_commitment: None,
        promotion_condition: "",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "kinematics_workspace_entry_routes",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        public_contract: true,
        internal_only: false,
        validation_only: false,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: None,
        promotion_target_commitment: None,
        promotion_condition: "",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "kinematics_workspace_handoffs",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        public_contract: true,
        internal_only: false,
        validation_only: false,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: None,
        promotion_target_commitment: None,
        promotion_condition: "",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "kinematics_result_cache_scenario_packages",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        public_contract: true,
        internal_only: false,
        validation_only: false,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: None,
        promotion_target_commitment: None,
        promotion_condition: "",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "ros2_workflow_reference",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
        public_contract: false,
        internal_only: false,
        validation_only: true,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: None,
        promotion_target_commitment: None,
        promotion_condition: "",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "matlab_robotics_system_toolbox_capability_threshold",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
        public_contract: false,
        internal_only: false,
        validation_only: true,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: None,
        promotion_target_commitment: None,
        promotion_condition: "",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "isaac_sim_result_interpretation_threshold",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
        public_contract: false,
        internal_only: false,
        validation_only: true,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: None,
        promotion_target_commitment: None,
        promotion_condition: "",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "avx2_batch_forward_kinematics_evaluation",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
        public_contract: false,
        internal_only: false,
        validation_only: true,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: None,
        promotion_target_commitment: None,
        promotion_condition: "",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "avx512_collision_batch_evaluation",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
        public_contract: false,
        internal_only: false,
        validation_only: true,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: None,
        promotion_target_commitment: None,
        promotion_condition: "",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "cuda_perception_trajectory_batch_evaluation",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
        public_contract: false,
        internal_only: false,
        validation_only: true,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: None,
        promotion_target_commitment: None,
        promotion_condition: "",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "external_bridge_exit_plan",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
        public_contract: false,
        internal_only: false,
        validation_only: true,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: None,
        promotion_target_commitment: None,
        promotion_condition: "",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "inverse_kinematics",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::InternalOnly,
        public_contract: false,
        internal_only: true,
        validation_only: false,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: Some(HalaRoboticsKinematicsStage::FirstBatchUsableCapability),
        promotion_target_commitment: Some(HalaRoboticsKinematicsCommitmentLevel::PublicMainline),
        promotion_condition:
            "promote only after frozen objects, public samples, and report interpretation stay stable across long-term regression",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "avx2_batch_forward_kinematics",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
        public_contract: false,
        internal_only: false,
        validation_only: true,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: Some(HalaRoboticsKinematicsStage::PerformanceClosure),
        promotion_target_commitment: Some(HalaRoboticsKinematicsCommitmentLevel::PublicMainline),
        promotion_condition:
            "promote only when AVX2 materially improves user-visible batch-forward or local-planning latency",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "avx512_collision_batch",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
        public_contract: false,
        internal_only: false,
        validation_only: true,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: Some(HalaRoboticsKinematicsStage::PerformanceClosure),
        promotion_target_commitment: Some(HalaRoboticsKinematicsCommitmentLevel::PublicMainline),
        promotion_condition:
            "promote only when AVX-512 materially improves multi-sensor fusion and collision-batch throughput",
    },
    HalaRoboticsKinematicsCapabilityContract {
        capability_id: "cuda_perception_trajectory_batch",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
        public_contract: false,
        internal_only: false,
        validation_only: true,
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target_stage: Some(HalaRoboticsKinematicsStage::PerformanceClosure),
        promotion_target_commitment: Some(HalaRoboticsKinematicsCommitmentLevel::PublicMainline),
        promotion_condition:
            "promote only when CUDA materially improves perception and trajectory batch workloads in formal user flows",
    },
];

pub const HALA_ROBOTICS_KINEMATICS_SHARED_FOUNDATION_REUSE_POINTS: [HalaRoboticsKinematicsSharedFoundationReusePoint; 4] = [
    HalaRoboticsKinematicsSharedFoundationReusePoint {
        reuse_id: "kinematics_runtime_diagnostic_reuse",
        foundation_owner: "02_unified_runtime_and_error_model",
        foundation_asset: "runtime.error_model",
        reuse_kind: "diagnostic_contract",
        purpose: "Reuse the shared runtime error semantics and diagnostic tags for pose capture, acceptance execution, explanation reports, and package publication.",
        required_objects: &["pose_record", "explain_report"],
        workflow_lanes: &HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
        diagnostic_tags: &["runtime.error_model", "runtime.diagnostic_tags", "robotics.kinematics.condition_low", "robotics.kinematics.runtime_budget_exceeded"],
        writeback_target: "doc02.runtime.error_model",
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
    },
    HalaRoboticsKinematicsSharedFoundationReusePoint {
        reuse_id: "kinematics_object_pool_reuse",
        foundation_owner: "02_unified_memory_allocation_and_object_pool",
        foundation_asset: "memory.object_pool",
        reuse_kind: "allocation_contract",
        purpose: "Reuse the shared object pool and page pool contract for kinematics objects, joint parameter tables, and transform cache pages.",
        required_objects: &["kinematics_object", "joint_parameter_table", "pose_record"],
        workflow_lanes: &HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
        diagnostic_tags: &["memory.object_pool", "runtime.diagnostic_tags"],
        writeback_target: "doc02.memory.object_pool",
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
    },
    HalaRoboticsKinematicsSharedFoundationReusePoint {
        reuse_id: "kinematics_tensor_container_reuse",
        foundation_owner: "02_array_tensor_and_sparse_container",
        foundation_asset: "array.tensor_sparse_container",
        reuse_kind: "tensor_contract",
        purpose: "Reuse shared dense tensor descriptors for joint numeric tables, pose transforms, position vectors, and quaternion payloads.",
        required_objects: &["joint_parameter_table", "pose_record"],
        workflow_lanes: &HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
        diagnostic_tags: &["array.tensor_sparse_container", "runtime.diagnostic_tags"],
        writeback_target: "doc02.array.tensor_sparse_container",
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
    },
    HalaRoboticsKinematicsSharedFoundationReusePoint {
        reuse_id: "kinematics_numeric_condition_reuse",
        foundation_owner: "02_numeric_and_special_function_core",
        foundation_asset: "numeric.special_function_core",
        reuse_kind: "numeric_metric_contract",
        purpose: "Reuse shared numeric helpers for condition-estimate normalization, quaternion stabilization, and report-threshold interpretation.",
        required_objects: &["pose_record", "explain_report"],
        workflow_lanes: &HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
        diagnostic_tags: &["numeric.special_function_core", "robotics.kinematics.rotation_drift", "robotics.kinematics.condition_low"],
        writeback_target: "doc02.numeric.special_function_core",
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
    },
];

pub const HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES:
    [HalaRoboticsKinematicsWorkspaceEntryRoute; 3] = [
    HalaRoboticsKinematicsWorkspaceEntryRoute {
        route_id: "robotics.kinematics.desktop_workspace_entry",
        display_name: "Desktop Workspace Entry",
        target: "desktop_workspace",
        package_kinds: &HALA_ROBOTICS_KINEMATICS_PACKAGE_KINDS,
        required_objects: &HALA_ROBOTICS_KINEMATICS_OBJECTS_MODELING,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        project_space_family: "hala_robotics",
        scheduler_lane: "hala.robotics.kinematics.foundation",
        public_route: true,
    },
    HalaRoboticsKinematicsWorkspaceEntryRoute {
        route_id: "robotics.kinematics.task_scheduler_entry",
        display_name: "Task Scheduler Entry",
        target: "task_scheduler",
        package_kinds: &HALA_ROBOTICS_KINEMATICS_PACKAGE_KINDS,
        required_objects: &HALA_ROBOTICS_KINEMATICS_OBJECTS_MODELING,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        project_space_family: "hala_robotics",
        scheduler_lane: "hala.robotics.kinematics.foundation",
        public_route: true,
    },
    HalaRoboticsKinematicsWorkspaceEntryRoute {
        route_id: "robotics.kinematics.project_engineering_space_entry",
        display_name: "Project Engineering Space Entry",
        target: "project_engineering_space",
        package_kinds: &HALA_ROBOTICS_KINEMATICS_PACKAGE_KINDS,
        required_objects: &HALA_ROBOTICS_KINEMATICS_OBJECTS_MODELING,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        project_space_family: "hala_robotics",
        scheduler_lane: "hala.robotics.kinematics.foundation",
        public_route: true,
    },
];

const HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFF_DIAGNOSTIC_TAGS: [&str; 6] = [
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
    "robotics.kinematics.workspace_entry_ready",
];

const HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_IDS: [&str; 3] = [
    "robotics_kinematics_teaching_case_v1",
    "robotics_kinematics_dynamics_case_v1",
    "robotics_kinematics_sensor_case_v1",
];

pub const HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFFS: [HalaRoboticsKinematicsWorkspaceHandoff; 3] = [
    HalaRoboticsKinematicsWorkspaceHandoff {
        handoff_id: "robotics.kinematics.desktop_workspace_handoff",
        entry_id: HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ID,
        route_id: HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES[0].route_id,
        target: HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES[0].target,
        project_space_family: HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES[0]
            .project_space_family,
        scheduler_lane: HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES[0].scheduler_lane,
        stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        package_kinds: &HALA_ROBOTICS_KINEMATICS_PACKAGE_KINDS,
        required_objects: &HALA_ROBOTICS_KINEMATICS_OBJECTS_MODELING,
        public_sample_ids: &HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_IDS,
        diagnostic_tags: &HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFF_DIAGNOSTIC_TAGS,
        ready_for_freeze: true,
    },
    HalaRoboticsKinematicsWorkspaceHandoff {
        handoff_id: "robotics.kinematics.task_scheduler_handoff",
        entry_id: HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ID,
        route_id: HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES[1].route_id,
        target: HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES[1].target,
        project_space_family: HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES[1]
            .project_space_family,
        scheduler_lane: HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES[1].scheduler_lane,
        stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        package_kinds: &HALA_ROBOTICS_KINEMATICS_PACKAGE_KINDS,
        required_objects: &HALA_ROBOTICS_KINEMATICS_OBJECTS_MODELING,
        public_sample_ids: &HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_IDS,
        diagnostic_tags: &HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFF_DIAGNOSTIC_TAGS,
        ready_for_freeze: true,
    },
    HalaRoboticsKinematicsWorkspaceHandoff {
        handoff_id: "robotics.kinematics.project_engineering_space_handoff",
        entry_id: HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ID,
        route_id: HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES[2].route_id,
        target: HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES[2].target,
        project_space_family: HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES[2]
            .project_space_family,
        scheduler_lane: HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES[2].scheduler_lane,
        stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        package_kinds: &HALA_ROBOTICS_KINEMATICS_PACKAGE_KINDS,
        required_objects: &HALA_ROBOTICS_KINEMATICS_OBJECTS_MODELING,
        public_sample_ids: &HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_IDS,
        diagnostic_tags: &HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFF_DIAGNOSTIC_TAGS,
        ready_for_freeze: true,
    },
];

pub const HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS:
    [HalaRoboticsKinematicsPublicSampleContract; 3] = [
    HalaRoboticsKinematicsPublicSampleContract {
        sample_id: "robotics_kinematics_teaching_case_v1",
        sample_name: "teaching_planar_2r",
        title: "Robot Kinematics Teaching Example",
        sample_kind: HalaRoboticsKinematicsSampleKind::Teaching,
        workflow_role: "teaching",
        template_id: "robotics_kinematics_teaching",
        reference_profile: "ros2_workflow_reference",
        asset_path: "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json",
        result_package_path: "robotics/task-results/teaching_planar_2r",
        cache_package_path: "robotics/planning-cache/teaching_planar_2r",
        scenario_package_path: "robotics/regression-samples/teaching_planar_2r",
        integration_targets: &HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        required_objects: &HALA_ROBOTICS_KINEMATICS_OBJECTS_MODELING,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
    },
    HalaRoboticsKinematicsPublicSampleContract {
        sample_id: "robotics_kinematics_dynamics_case_v1",
        sample_name: "dynamics_replay_3r",
        title: "Dynamics Modeling Research Reproduction",
        sample_kind: HalaRoboticsKinematicsSampleKind::DynamicsReplay,
        workflow_role: "research_reproduction",
        template_id: "robotics_kinematics_dynamics_replay",
        reference_profile: "matlab_robotics_system_toolbox_capability_threshold",
        asset_path: "rsrc/hala-robotics/freeze-stage/dynamics_replay_3r.json",
        result_package_path: "robotics/task-results/dynamics_replay_3r",
        cache_package_path: "robotics/planning-cache/dynamics_replay_3r",
        scenario_package_path: "robotics/regression-samples/dynamics_replay_3r",
        integration_targets: &HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        required_objects: &HALA_ROBOTICS_KINEMATICS_OBJECTS_MODELING,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
    },
    HalaRoboticsKinematicsPublicSampleContract {
        sample_id: "robotics_kinematics_sensor_case_v1",
        sample_name: "sensor_mount_rp",
        title: "Scene Sensor Loading Pose Capture",
        sample_kind: HalaRoboticsKinematicsSampleKind::SensorLoading,
        workflow_role: "public_sample",
        template_id: "robotics_kinematics_sensor_mount",
        reference_profile: "isaac_sim_result_interpretation_threshold",
        asset_path: "rsrc/hala-robotics/freeze-stage/sensor_mount_rp.json",
        result_package_path: "robotics/task-results/sensor_mount_rp",
        cache_package_path: "robotics/planning-cache/sensor_mount_rp",
        scenario_package_path: "robotics/regression-samples/sensor_mount_rp",
        integration_targets: &HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        required_objects: &HALA_ROBOTICS_KINEMATICS_OBJECTS_MODELING,
        commitment: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
    },
];

pub const HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_PACKAGES:
    [HalaRoboticsKinematicsPublicSamplePackage; 3] = [
    HalaRoboticsKinematicsPublicSamplePackage {
        sample_id: "robotics_kinematics_teaching_case_v1",
        sample_name: "teaching_planar_2r",
        template_id: "robotics_kinematics_teaching",
        asset_path: "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json",
        ready_for_freeze: true,
        bridge_scope: HALA_ROBOTICS_KINEMATICS_REFERENCE_SCOPE,
        entry_targets: &HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        result_package_path: "robotics/task-results/teaching_planar_2r",
        cache_package_path: "robotics/planning-cache/teaching_planar_2r",
        scenario_package_path: "robotics/regression-samples/teaching_planar_2r",
    },
    HalaRoboticsKinematicsPublicSamplePackage {
        sample_id: "robotics_kinematics_dynamics_case_v1",
        sample_name: "dynamics_replay_3r",
        template_id: "robotics_kinematics_dynamics_replay",
        asset_path: "rsrc/hala-robotics/freeze-stage/dynamics_replay_3r.json",
        ready_for_freeze: true,
        bridge_scope: HALA_ROBOTICS_KINEMATICS_REFERENCE_SCOPE,
        entry_targets: &HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        result_package_path: "robotics/task-results/dynamics_replay_3r",
        cache_package_path: "robotics/planning-cache/dynamics_replay_3r",
        scenario_package_path: "robotics/regression-samples/dynamics_replay_3r",
    },
    HalaRoboticsKinematicsPublicSamplePackage {
        sample_id: "robotics_kinematics_sensor_case_v1",
        sample_name: "sensor_mount_rp",
        template_id: "robotics_kinematics_sensor_mount",
        asset_path: "rsrc/hala-robotics/freeze-stage/sensor_mount_rp.json",
        ready_for_freeze: true,
        bridge_scope: HALA_ROBOTICS_KINEMATICS_REFERENCE_SCOPE,
        entry_targets: &HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        result_package_path: "robotics/task-results/sensor_mount_rp",
        cache_package_path: "robotics/planning-cache/sensor_mount_rp",
        scenario_package_path: "robotics/regression-samples/sensor_mount_rp",
    },
];

pub const HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_INVENTORY:
    [HalaRoboticsKinematicsPublicSampleInventory; 3] = [
    HalaRoboticsKinematicsPublicSampleInventory {
        sample_id: "robotics_kinematics_teaching_case_v1",
        sample_name: "teaching_planar_2r",
        template_id: "robotics_kinematics_teaching",
        asset_path: "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json",
        ready_for_freeze: true,
        bridge_scope: HALA_ROBOTICS_KINEMATICS_REFERENCE_SCOPE,
        entry_targets: &HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        result_package_path: "robotics/task-results/teaching_planar_2r",
        cache_package_path: "robotics/planning-cache/teaching_planar_2r",
        scenario_package_path: "robotics/regression-samples/teaching_planar_2r",
    },
    HalaRoboticsKinematicsPublicSampleInventory {
        sample_id: "robotics_kinematics_dynamics_case_v1",
        sample_name: "dynamics_replay_3r",
        template_id: "robotics_kinematics_dynamics_replay",
        asset_path: "rsrc/hala-robotics/freeze-stage/dynamics_replay_3r.json",
        ready_for_freeze: true,
        bridge_scope: HALA_ROBOTICS_KINEMATICS_REFERENCE_SCOPE,
        entry_targets: &HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        result_package_path: "robotics/task-results/dynamics_replay_3r",
        cache_package_path: "robotics/planning-cache/dynamics_replay_3r",
        scenario_package_path: "robotics/regression-samples/dynamics_replay_3r",
    },
    HalaRoboticsKinematicsPublicSampleInventory {
        sample_id: "robotics_kinematics_sensor_case_v1",
        sample_name: "sensor_mount_rp",
        template_id: "robotics_kinematics_sensor_mount",
        asset_path: "rsrc/hala-robotics/freeze-stage/sensor_mount_rp.json",
        ready_for_freeze: true,
        bridge_scope: HALA_ROBOTICS_KINEMATICS_REFERENCE_SCOPE,
        entry_targets: &HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        result_package_path: "robotics/task-results/sensor_mount_rp",
        cache_package_path: "robotics/planning-cache/sensor_mount_rp",
        scenario_package_path: "robotics/regression-samples/sensor_mount_rp",
    },
];

const HALA_ROBOTICS_KINEMATICS_SAMPLE_TEACHING_JOINT_VALUES: [f64; 2] =
    [std::f64::consts::FRAC_PI_4, -std::f64::consts::FRAC_PI_4];
const HALA_ROBOTICS_KINEMATICS_SAMPLE_DYNAMICS_JOINT_VALUES: [f64; 3] = [
    0.0,
    std::f64::consts::FRAC_PI_2,
    -std::f64::consts::FRAC_PI_2,
];
const HALA_ROBOTICS_KINEMATICS_SAMPLE_SENSOR_JOINT_VALUES: [f64; 2] =
    [std::f64::consts::FRAC_PI_2, 0.15];

pub const HALA_ROBOTICS_KINEMATICS_SAMPLE_BUNDLES: [HalaRoboticsKinematicsSampleBundle; 3] = [
    HalaRoboticsKinematicsSampleBundle {
        sample_id: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[0].sample_id,
        sample_name: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[0].sample_name,
        title: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[0].title,
        workflow_role: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[0].workflow_role,
        sample_kind: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[0].sample_kind,
        reference_profile: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[0].reference_profile,
        template_id: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[0].template_id,
        asset_path: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[0].asset_path,
        object_id: "teaching_planar_2r",
        robot_name: "TeachingPlanar2R",
        base_frame: "world",
        tool_frame: "tool0",
        workflow_ids: &HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
        integration_targets: &HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        joint_values: &HALA_ROBOTICS_KINEMATICS_SAMPLE_TEACHING_JOINT_VALUES,
        expected_position: [1.7071067811865475, 0.7071067811865476, 0.0],
        expected_quaternion: [1.0, 0.0, 0.0, 0.0],
        position_tolerance: 1.0e-9,
        orientation_tolerance: 1.0e-9,
        condition_metric_id: HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID,
        min_condition_estimate: 0.19,
        runtime_budget_us: HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CASES[0].runtime_budget_us,
        result_package_path: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[0]
            .result_package_path,
        cache_package_path: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[0].cache_package_path,
        scenario_package_path: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[0]
            .scenario_package_path,
    },
    HalaRoboticsKinematicsSampleBundle {
        sample_id: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[1].sample_id,
        sample_name: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[1].sample_name,
        title: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[1].title,
        workflow_role: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[1].workflow_role,
        sample_kind: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[1].sample_kind,
        reference_profile: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[1].reference_profile,
        template_id: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[1].template_id,
        asset_path: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[1].asset_path,
        object_id: "dynamics_replay_3r",
        robot_name: "DynamicsReplay3R",
        base_frame: "world",
        tool_frame: "tool0",
        workflow_ids: &HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
        integration_targets: &HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        joint_values: &HALA_ROBOTICS_KINEMATICS_SAMPLE_DYNAMICS_JOINT_VALUES,
        expected_position: [0.6, 0.3, 0.2],
        expected_quaternion: [1.0, 0.0, 0.0, 0.0],
        position_tolerance: 1.0e-9,
        orientation_tolerance: 1.0e-9,
        condition_metric_id: HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID,
        min_condition_estimate: 0.1,
        runtime_budget_us: HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CASES[1].runtime_budget_us,
        result_package_path: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[1]
            .result_package_path,
        cache_package_path: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[1].cache_package_path,
        scenario_package_path: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[1]
            .scenario_package_path,
    },
    HalaRoboticsKinematicsSampleBundle {
        sample_id: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[2].sample_id,
        sample_name: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[2].sample_name,
        title: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[2].title,
        workflow_role: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[2].workflow_role,
        sample_kind: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[2].sample_kind,
        reference_profile: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[2].reference_profile,
        template_id: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[2].template_id,
        asset_path: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[2].asset_path,
        object_id: "sensor_mount_rp",
        robot_name: "SensorMountRP",
        base_frame: "world",
        tool_frame: "camera_optical",
        workflow_ids: &HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
        integration_targets: &HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        joint_values: &HALA_ROBOTICS_KINEMATICS_SAMPLE_SENSOR_JOINT_VALUES,
        expected_position: [0.0, 0.7, 0.45],
        expected_quaternion: [0.7071067811865476, 0.0, 0.0, 0.7071067811865476],
        position_tolerance: 1.0e-9,
        orientation_tolerance: 1.0e-9,
        condition_metric_id: HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID,
        min_condition_estimate: 0.8,
        runtime_budget_us: HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CASES[2].runtime_budget_us,
        result_package_path: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[2]
            .result_package_path,
        cache_package_path: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[2].cache_package_path,
        scenario_package_path: HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS[2]
            .scenario_package_path,
    },
];

pub const HALA_ROBOTICS_KINEMATICS_SHARED_FOUNDATION_ALIGNMENT:
    [HalaRoboticsKinematicsAlignmentEntry; 5] = [
    HalaRoboticsKinematicsAlignmentEntry {
        key: "error_model",
        value: "runtime.error_model",
    },
    HalaRoboticsKinematicsAlignmentEntry {
        key: "diagnostic_tags",
        value: "runtime.diagnostic_tags",
    },
    HalaRoboticsKinematicsAlignmentEntry {
        key: "memory_pool",
        value: "memory.object_pool",
    },
    HalaRoboticsKinematicsAlignmentEntry {
        key: "tensor_sparse_container",
        value: "array.tensor_sparse_container",
    },
    HalaRoboticsKinematicsAlignmentEntry {
        key: "numeric_core",
        value: "numeric.special_function_core",
    },
];

pub const HALA_ROBOTICS_KINEMATICS_RUNTIME_ALIGNMENT_ENTRIES:
    [HalaRoboticsKinematicsRuntimeAlignmentEntry; 5] = [
    HalaRoboticsKinematicsRuntimeAlignmentEntry {
        value: HALA_ROBOTICS_KINEMATICS_RUNTIME_ALIGNMENT[0],
    },
    HalaRoboticsKinematicsRuntimeAlignmentEntry {
        value: HALA_ROBOTICS_KINEMATICS_RUNTIME_ALIGNMENT[1],
    },
    HalaRoboticsKinematicsRuntimeAlignmentEntry {
        value: HALA_ROBOTICS_KINEMATICS_RUNTIME_ALIGNMENT[2],
    },
    HalaRoboticsKinematicsRuntimeAlignmentEntry {
        value: HALA_ROBOTICS_KINEMATICS_RUNTIME_ALIGNMENT[3],
    },
    HalaRoboticsKinematicsRuntimeAlignmentEntry {
        value: HALA_ROBOTICS_KINEMATICS_RUNTIME_ALIGNMENT[4],
    },
];

pub const HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGET_ENTRIES:
    [HalaRoboticsKinematicsBackflowTargetEntry; 4] = [
    HalaRoboticsKinematicsBackflowTargetEntry {
        value: HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGETS[0],
    },
    HalaRoboticsKinematicsBackflowTargetEntry {
        value: HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGETS[1],
    },
    HalaRoboticsKinematicsBackflowTargetEntry {
        value: HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGETS[2],
    },
    HalaRoboticsKinematicsBackflowTargetEntry {
        value: HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGETS[3],
    },
];

pub const HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGET_ENTRIES:
    [HalaRoboticsKinematicsIntegrationTargetEntry; 3] = [
    HalaRoboticsKinematicsIntegrationTargetEntry {
        value: HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS[0],
    },
    HalaRoboticsKinematicsIntegrationTargetEntry {
        value: HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS[1],
    },
    HalaRoboticsKinematicsIntegrationTargetEntry {
        value: HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS[2],
    },
];

pub const HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILE_ENTRIES:
    [HalaRoboticsKinematicsReferenceProfileEntry; 3] = [
    HalaRoboticsKinematicsReferenceProfileEntry {
        value: HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILES[0],
    },
    HalaRoboticsKinematicsReferenceProfileEntry {
        value: HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILES[1],
    },
    HalaRoboticsKinematicsReferenceProfileEntry {
        value: HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILES[2],
    },
];

pub const HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANE_ENTRIES:
    [HalaRoboticsKinematicsHardwareEvaluationLaneEntry; 4] = [
    HalaRoboticsKinematicsHardwareEvaluationLaneEntry {
        value: HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANES[0],
    },
    HalaRoboticsKinematicsHardwareEvaluationLaneEntry {
        value: HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANES[1],
    },
    HalaRoboticsKinematicsHardwareEvaluationLaneEntry {
        value: HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANES[2],
    },
    HalaRoboticsKinematicsHardwareEvaluationLaneEntry {
        value: HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANES[3],
    },
];

pub const HALA_ROBOTICS_KINEMATICS_REFERENCE_ALIGNMENT_ENTRIES:
    [HalaRoboticsKinematicsAlignmentEntry; 3] = [
    HalaRoboticsKinematicsAlignmentEntry {
        key: "workflow_reference",
        value: "ROS 2 workflow",
    },
    HalaRoboticsKinematicsAlignmentEntry {
        key: "capability_threshold",
        value: "MATLAB Robotics System Toolbox",
    },
    HalaRoboticsKinematicsAlignmentEntry {
        key: "result_interpretation",
        value: "Isaac Sim",
    },
];

pub const HALA_ROBOTICS_KINEMATICS_EXTERNAL_BRIDGE_POLICY: HalaRoboticsKinematicsExternalBridgePolicy =
    HalaRoboticsKinematicsExternalBridgePolicy {
        ros2_scope: "workflow_reference_only",
        matlab_scope: "capability_threshold_only",
        isaac_sim_scope: "result_interpretation_only",
        replacement_plan: "keep all public workflows, object packages, cache packages, and workspace routes on self-owned implementations",
        exit_condition: "desktop workspace, task scheduler, and project engineering space all ingest hala-owned packages without external bridge metadata",
    };

pub const HALA_ROBOTICS_KINEMATICS_PERFORMANCE_BASELINE_COVERAGE: [&str; 3] = [
    "teaching_planar_2r",
    "dynamics_replay_3r",
    "sensor_mount_rp",
];

pub const HALA_ROBOTICS_KINEMATICS_PERFORMANCE_BASELINE: HalaRoboticsKinematicsPerformanceBaseline =
    HalaRoboticsKinematicsPerformanceBaseline {
        profile_id: "foundation_frozen_cpu_baseline",
        stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        hardware_lane: "self_hosted_c11_reference",
        per_case_runtime_us_budget: 5000.0,
        single_pose_capture_target_us: 2000.0,
        batch_forward_reference_size: 256,
        condition_metric_id: HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID,
        rotation_drift_budget: 1.0e-9,
        coverage: &HALA_ROBOTICS_KINEMATICS_PERFORMANCE_BASELINE_COVERAGE,
    };

pub const HALA_ROBOTICS_KINEMATICS_HARDWARE_PROMOTION_LANES:
    [HalaRoboticsKinematicsHardwarePromotionLane; 3] = [
    HalaRoboticsKinematicsHardwarePromotionLane {
        lane_id: "avx2_batch_forward_kinematics",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
        promotion_condition:
            "promote only when AVX2 materially improves batch forward kinematics or local planning latency",
    },
    HalaRoboticsKinematicsHardwarePromotionLane {
        lane_id: "avx512_collision_batch",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
        promotion_condition:
            "promote only when AVX-512 materially improves multi-sensor fusion and collision batch throughput",
    },
    HalaRoboticsKinematicsHardwarePromotionLane {
        lane_id: "cuda_perception_trajectory_batch",
        commitment_level: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
        promotion_condition:
            "promote only when CUDA materially improves perception and trajectory batch workloads in public workflows",
    },
];

pub const HALA_ROBOTICS_KINEMATICS_HARDWARE_PROMOTION_PROFILE:
    HalaRoboticsKinematicsHardwarePromotionProfile =
    HalaRoboticsKinematicsHardwarePromotionProfile {
        profile_id: "hardware_promotion_evaluation",
        stage: HalaRoboticsKinematicsStage::PerformanceClosure,
        reference_lane: "self_hosted_c11_reference",
        lanes: &HALA_ROBOTICS_KINEMATICS_HARDWARE_PROMOTION_LANES,
    };

pub const HALA_ROBOTICS_KINEMATICS_BRIDGE_EXIT_REFERENCES: [&str; 3] = [
    "ROS 2 workflow",
    "MATLAB Robotics System Toolbox",
    "Isaac Sim",
];

pub const HALA_ROBOTICS_KINEMATICS_BRIDGE_EXIT_PLAN: HalaRoboticsKinematicsBridgeExitPlan =
    HalaRoboticsKinematicsBridgeExitPlan {
        plan_id: "robotics_kinematics_external_reference_exit",
        scope: "workflow references and interpretation thresholds only",
        references: &HALA_ROBOTICS_KINEMATICS_BRIDGE_EXIT_REFERENCES,
        replacement_plan:
            "keep public workflows, result packages, cache packages, and regression samples on self-owned implementations",
        exit_condition:
            "formal objects and public samples run end-to-end without external-library or external-format assumptions",
    };

pub const HALA_ROBOTICS_KINEMATICS_RESULT_INTERPRETATION: HalaRoboticsKinematicsResultInterpretation =
    HalaRoboticsKinematicsResultInterpretation {
        condition_metric_id: HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID,
        condition_estimate_formula:
            "smallest_nonzero_singular_value_over_largest_singular_value_of_geometric_jacobian",
        condition_estimate_range: (0.0, 1.0),
        condition_low_warning_threshold: 0.12,
        condition_estimate_note:
            "joint-limit margin remains a separate frozen metric and is not folded into condition_estimate",
    };

pub const HALA_ROBOTICS_KINEMATICS_ASSET_DOCUMENTS: [HalaRoboticsKinematicsAssetDocument; 11] = [
    HalaRoboticsKinematicsAssetDocument {
        asset_id: "foundation_packet",
        asset_path: "rsrc/hala-robotics/assets/robotics_kinematics_foundation_freeze.json",
    },
    HalaRoboticsKinematicsAssetDocument {
        asset_id: "workspace_entry",
        asset_path: "rsrc/hala-robotics/assets/robotics_kinematics_workspace_entry.json",
    },
    HalaRoboticsKinematicsAssetDocument {
        asset_id: "sample_teaching",
        asset_path: "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json",
    },
    HalaRoboticsKinematicsAssetDocument {
        asset_id: "sample_planning_control",
        asset_path: "rsrc/hala-robotics/freeze-stage/dynamics_replay_3r.json",
    },
    HalaRoboticsKinematicsAssetDocument {
        asset_id: "sample_sensor_loading",
        asset_path: "rsrc/hala-robotics/freeze-stage/sensor_mount_rp.json",
    },
    HalaRoboticsKinematicsAssetDocument {
        asset_id: "template_teaching",
        asset_path: "rsrc/hala-robotics/templates/robotics_kinematics_teaching_template.json",
    },
    HalaRoboticsKinematicsAssetDocument {
        asset_id: "template_sensor_loading",
        asset_path: "rsrc/hala-robotics/templates/robotics_kinematics_sensor_loading_template.json",
    },
    HalaRoboticsKinematicsAssetDocument {
        asset_id: "template_planning_control",
        asset_path:
            "rsrc/hala-robotics/templates/robotics_kinematics_dynamics_replay_template.json",
    },
    HalaRoboticsKinematicsAssetDocument {
        asset_id: "performance_baseline",
        asset_path: "rsrc/hala-robotics/performance-profiles/foundation_frozen_cpu_baseline.json",
    },
    HalaRoboticsKinematicsAssetDocument {
        asset_id: "hardware_promotion",
        asset_path: "rsrc/hala-robotics/performance-profiles/hardware_promotion_evaluation.json",
    },
    HalaRoboticsKinematicsAssetDocument {
        asset_id: "external_bridge_exit",
        asset_path: "rsrc/hala-robotics/bridge-plans/external_reference_exit.json",
    },
];

pub const HALA_ROBOTICS_KINEMATICS_STAGE_MANIFEST: HalaRoboticsKinematicsStageManifest =
    HalaRoboticsKinematicsStageManifest {
        stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        direct_service_workflows: &HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
        integration_targets: &HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        asset_packs: &HALA_ROBOTICS_KINEMATICS_PACKAGE_KINDS,
        object_level: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        joint_parameter_table_level: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        pose_record_level: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        explain_report_level: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        acceptance_level: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
        inverse_kinematics_level: HalaRoboticsKinematicsCommitmentLevel::InternalOnly,
        avx2_batch_level: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
        avx512_collision_level: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
        cuda_batch_level: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
        external_bridge_required: false,
        reference_workflow: HALA_ROBOTICS_KINEMATICS_REFERENCE_WORKFLOW_ID,
        bridge_scope: HALA_ROBOTICS_KINEMATICS_REFERENCE_SCOPE,
        replacement_plan: HALA_ROBOTICS_KINEMATICS_REFERENCE_REPLACEMENT,
        exit_condition: HALA_ROBOTICS_KINEMATICS_REFERENCE_EXIT_CONDITION,
    };

const HALA_ROBOTICS_KINEMATICS_FOUNDATION_READINESS_GATE_IDS: [&str; 10] = [
    "formal_object_coverage",
    "workflow_coverage",
    "public_sample_contracts_frozen",
    "public_samples_accepted",
    "workspace_route_coverage",
    "shared_foundation_reuse",
    "bridge_exit_ready",
    "hardware_lane_inventory",
    "promotion_rule_inventory",
    "stage_manifest_alignment",
];

const HALA_ROBOTICS_KINEMATICS_FOUNDATION_READINESS_GATE_STATUSES: [bool; 10] =
    [true, true, true, true, true, true, true, true, true, true];

const HALA_ROBOTICS_KINEMATICS_FOUNDATION_READINESS_BLOCKING_ITEMS: [&str; 0] = [];

pub const HALA_ROBOTICS_KINEMATICS_FOUNDATION_READINESS: HalaRoboticsKinematicsFoundationReadiness =
    HalaRoboticsKinematicsFoundationReadiness {
        current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        promotion_target: HalaRoboticsKinematicsStage::FirstBatchUsableCapability,
        frozen_object_coverage_ratio: 1.0,
        workflow_coverage_ratio: 1.0,
        public_sample_contract_coverage_ratio: 1.0,
        public_sample_acceptance_pass_ratio: 1.0,
        workspace_route_coverage_ratio: 1.0,
        shared_reuse_coverage_ratio: 1.0,
        bridge_exit_coverage_ratio: 1.0,
        hardware_lane_coverage_ratio: 1.0,
        promotion_rule_coverage_ratio: 1.0,
        min_condition_estimate: 0.10327937408227039,
        min_performance_score: 1.0,
        gate_ids: &HALA_ROBOTICS_KINEMATICS_FOUNDATION_READINESS_GATE_IDS,
        gate_statuses: &HALA_ROBOTICS_KINEMATICS_FOUNDATION_READINESS_GATE_STATUSES,
        blocking_items: &HALA_ROBOTICS_KINEMATICS_FOUNDATION_READINESS_BLOCKING_ITEMS,
        promotion_ready: true,
    };

pub const HALA_ROBOTICS_KINEMATICS_FOUNDATION_CONTRACTS: HalaRoboticsKinematicsFoundationContracts =
    HalaRoboticsKinematicsFoundationContracts {
        packet: HALA_ROBOTICS_KINEMATICS_FOUNDATION_PACKET,
        stage: HalaRoboticsKinematicsStage::FoundationFreeze,
        version_semantics: HALA_ROBOTICS_KINEMATICS_VERSION_TAG,
        stage_manifest: HALA_ROBOTICS_KINEMATICS_STAGE_MANIFEST,
        frozen_objects: &HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS,
        public_capabilities: &HALA_ROBOTICS_KINEMATICS_PUBLIC_CAPABILITIES,
        internal_validation_capabilities:
            &HALA_ROBOTICS_KINEMATICS_INTERNAL_VALIDATION_CAPABILITIES,
        capability_contracts: &HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACTS,
        formal_objects: &HALA_ROBOTICS_KINEMATICS_FORMAL_OBJECTS,
        formal_asset_packs: &HALA_ROBOTICS_KINEMATICS_FORMAL_ASSET_PACKS,
        workflows: &HALA_ROBOTICS_KINEMATICS_WORKFLOW_CONTRACTS,
        acceptance_gates: &HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_GATES,
        acceptance_cases: &HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CASES,
        template_assets: &HALA_ROBOTICS_KINEMATICS_TEMPLATE_ASSETS,
        stage_deliverables: &HALA_ROBOTICS_KINEMATICS_STAGE_DELIVERABLES,
        external_bridges: &HALA_ROBOTICS_KINEMATICS_EXTERNAL_BRIDGES,
        promotion_rules: &HALA_ROBOTICS_KINEMATICS_PROMOTION_RULES,
        shared_foundation_reuse_points: &HALA_ROBOTICS_KINEMATICS_SHARED_FOUNDATION_REUSE_POINTS,
        public_sample_contracts: &HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS,
        public_sample_inventory: &HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_INVENTORY,
        workspace_entry_id: HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ID,
        workspace_entry_routes: &HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES,
        runtime_alignment: &HALA_ROBOTICS_KINEMATICS_RUNTIME_ALIGNMENT,
        integration_targets: &HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        reference_profiles: &HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILES,
        foundation_backflow_targets: &HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGETS,
        shared_foundation_alignment: &HALA_ROBOTICS_KINEMATICS_SHARED_FOUNDATION_ALIGNMENT,
        reference_alignment: &HALA_ROBOTICS_KINEMATICS_REFERENCE_ALIGNMENT_ENTRIES,
        external_bridge_policy: HALA_ROBOTICS_KINEMATICS_EXTERNAL_BRIDGE_POLICY,
        result_interpretation: HALA_ROBOTICS_KINEMATICS_RESULT_INTERPRETATION,
        asset_paths: &HALA_ROBOTICS_KINEMATICS_ASSET_PATHS,
        hardware_evaluation_lanes: &HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANES,
    };

pub const HALA_ROBOTICS_KINEMATICS_FOUNDATION_WORKSPACE_ENTRY:
    HalaRoboticsKinematicsFoundationWorkspaceEntry =
    HalaRoboticsKinematicsFoundationWorkspaceEntry {
        entry_id: HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ID,
        foundation_packet: &HALA_ROBOTICS_KINEMATICS_FOUNDATION_CONTRACTS,
        stage_manifest: HALA_ROBOTICS_KINEMATICS_STAGE_MANIFEST,
        route_contracts: &HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES,
        workspace_handoffs: &HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFFS,
        public_sample_contracts: &HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS,
        public_sample_inventory: &HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_INVENTORY,
        public_sample_packages: &HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_PACKAGES,
        public_sample_assets: &HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_ASSETS,
        template_assets: &HALA_ROBOTICS_KINEMATICS_PUBLIC_TEMPLATE_ASSETS,
        integration_targets: &HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        asset_path: "rsrc/hala-robotics/assets/robotics_kinematics_workspace_entry.json",
        readiness: HALA_ROBOTICS_KINEMATICS_FOUNDATION_READINESS,
        result_interpretation: HALA_ROBOTICS_KINEMATICS_RESULT_INTERPRETATION,
    };

pub fn hala_robotics_kinematics_foundation_json() -> &'static str {
    HALA_ROBOTICS_KINEMATICS_FOUNDATION_JSON
}
pub fn hala_robotics_kinematics_workspace_entry_json() -> &'static str {
    HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_JSON
}
pub fn hala_robotics_kinematics_foundation_contracts(
) -> &'static HalaRoboticsKinematicsFoundationContracts {
    &HALA_ROBOTICS_KINEMATICS_FOUNDATION_CONTRACTS
}
pub fn hala_robotics_kinematics_foundation_packet(
) -> &'static HalaRoboticsKinematicsFoundationPacket {
    hala_robotics_kinematics_foundation_contracts()
}
pub fn hala_robotics_kinematics_foundation_readiness() -> HalaRoboticsKinematicsFoundationReadiness
{
    HALA_ROBOTICS_KINEMATICS_FOUNDATION_READINESS
}
pub fn hala_robotics_kinematics_workspace_entry() -> HalaRoboticsKinematicsFoundationWorkspaceEntry
{
    HALA_ROBOTICS_KINEMATICS_FOUNDATION_WORKSPACE_ENTRY
}
pub fn hala_robotics_kinematics_stage_manifest() -> HalaRoboticsKinematicsStageManifest {
    HALA_ROBOTICS_KINEMATICS_STAGE_MANIFEST
}
pub fn hala_robotics_kinematics_frozen_object_ids() -> &'static [&'static str] {
    &HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS
}
pub fn hala_robotics_kinematics_public_capability_ids() -> &'static [&'static str] {
    &HALA_ROBOTICS_KINEMATICS_PUBLIC_CAPABILITIES
}
pub fn hala_robotics_kinematics_internal_validation_capability_ids() -> &'static [&'static str] {
    &HALA_ROBOTICS_KINEMATICS_INTERNAL_VALIDATION_CAPABILITIES
}
pub fn hala_robotics_kinematics_runtime_alignment() -> &'static [&'static str] {
    &HALA_ROBOTICS_KINEMATICS_RUNTIME_ALIGNMENT
}
pub fn hala_robotics_kinematics_runtime_alignment_count() -> usize {
    HALA_ROBOTICS_KINEMATICS_RUNTIME_ALIGNMENT.len()
}
pub fn hala_robotics_kinematics_runtime_alignment_at(index: usize) -> Option<&'static str> {
    HALA_ROBOTICS_KINEMATICS_RUNTIME_ALIGNMENT
        .get(index)
        .copied()
}
pub fn hala_robotics_kinematics_runtime_alignment_find(value: &str) -> Option<&'static str> {
    HALA_ROBOTICS_KINEMATICS_RUNTIME_ALIGNMENT
        .iter()
        .copied()
        .find(|item| *item == value)
}
pub fn hala_robotics_kinematics_runtime_alignment_entries(
) -> &'static [HalaRoboticsKinematicsRuntimeAlignmentEntry] {
    &HALA_ROBOTICS_KINEMATICS_RUNTIME_ALIGNMENT_ENTRIES
}
pub fn hala_robotics_kinematics_integration_targets() -> &'static [&'static str] {
    &HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS
}
pub fn hala_robotics_kinematics_integration_target_count() -> usize {
    HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS.len()
}
pub fn hala_robotics_kinematics_integration_target_at(index: usize) -> Option<&'static str> {
    HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS
        .get(index)
        .copied()
}
pub fn hala_robotics_kinematics_integration_target(target: &str) -> Option<&'static str> {
    HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS
        .iter()
        .copied()
        .find(|item| *item == target)
}
pub fn hala_robotics_kinematics_integration_target_find(target: &str) -> Option<&'static str> {
    hala_robotics_kinematics_integration_target(target)
}
pub fn hala_robotics_kinematics_integration_target_entries(
) -> &'static [HalaRoboticsKinematicsIntegrationTargetEntry] {
    &HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGET_ENTRIES
}
pub fn hala_robotics_kinematics_reference_profiles() -> &'static [&'static str] {
    &HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILES
}
pub fn hala_robotics_kinematics_reference_profile_count() -> usize {
    HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILES.len()
}
pub fn hala_robotics_kinematics_reference_profile_at(index: usize) -> Option<&'static str> {
    HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILES
        .get(index)
        .copied()
}
pub fn hala_robotics_kinematics_reference_profile(reference_profile: &str) -> Option<&'static str> {
    HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILES
        .iter()
        .copied()
        .find(|item| *item == reference_profile)
}
pub fn hala_robotics_kinematics_reference_profile_find(
    reference_profile: &str,
) -> Option<&'static str> {
    hala_robotics_kinematics_reference_profile(reference_profile)
}
pub fn hala_robotics_kinematics_reference_profile_entries(
) -> &'static [HalaRoboticsKinematicsReferenceProfileEntry] {
    &HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILE_ENTRIES
}
pub fn hala_robotics_kinematics_asset_paths() -> &'static [&'static str] {
    &HALA_ROBOTICS_KINEMATICS_ASSET_PATHS
}
pub fn hala_robotics_kinematics_asset_path_count() -> usize {
    HALA_ROBOTICS_KINEMATICS_ASSET_PATHS.len()
}
pub fn hala_robotics_kinematics_asset_path_at(index: usize) -> Option<&'static str> {
    HALA_ROBOTICS_KINEMATICS_ASSET_PATHS.get(index).copied()
}
pub fn hala_robotics_kinematics_asset_path(asset_path: &str) -> Option<&'static str> {
    HALA_ROBOTICS_KINEMATICS_ASSET_PATHS
        .iter()
        .copied()
        .find(|item| *item == asset_path)
}
pub fn hala_robotics_kinematics_asset_path_find(asset_path: &str) -> Option<&'static str> {
    hala_robotics_kinematics_asset_path(asset_path)
}
pub fn hala_robotics_kinematics_hardware_evaluation_lanes() -> &'static [&'static str] {
    &HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANES
}
pub fn hala_robotics_kinematics_hardware_evaluation_lane_count() -> usize {
    HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANES.len()
}
pub fn hala_robotics_kinematics_hardware_evaluation_lane_at(index: usize) -> Option<&'static str> {
    HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANES
        .get(index)
        .copied()
}
pub fn hala_robotics_kinematics_hardware_evaluation_lane(lane_id: &str) -> Option<&'static str> {
    HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANES
        .iter()
        .copied()
        .find(|item| *item == lane_id)
}
pub fn hala_robotics_kinematics_hardware_evaluation_lane_find(
    lane_id: &str,
) -> Option<&'static str> {
    hala_robotics_kinematics_hardware_evaluation_lane(lane_id)
}
pub fn hala_robotics_kinematics_hardware_evaluation_lane_entries(
) -> &'static [HalaRoboticsKinematicsHardwareEvaluationLaneEntry] {
    &HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANE_ENTRIES
}
pub fn hala_robotics_kinematics_formal_objects() -> &'static [HalaRoboticsKinematicsFormalObject] {
    &HALA_ROBOTICS_KINEMATICS_FORMAL_OBJECTS
}
pub fn hala_robotics_kinematics_formal_object_count() -> usize {
    HALA_ROBOTICS_KINEMATICS_FORMAL_OBJECTS.len()
}
pub fn hala_robotics_kinematics_formal_object_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsFormalObject> {
    HALA_ROBOTICS_KINEMATICS_FORMAL_OBJECTS.get(index)
}
pub fn hala_robotics_kinematics_formal_asset_packs(
) -> &'static [HalaRoboticsKinematicsFormalAssetPack] {
    &HALA_ROBOTICS_KINEMATICS_FORMAL_ASSET_PACKS
}
pub fn hala_robotics_kinematics_formal_asset_pack_count() -> usize {
    HALA_ROBOTICS_KINEMATICS_FORMAL_ASSET_PACKS.len()
}
pub fn hala_robotics_kinematics_formal_asset_pack_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsFormalAssetPack> {
    HALA_ROBOTICS_KINEMATICS_FORMAL_ASSET_PACKS.get(index)
}
pub fn hala_robotics_kinematics_workflow_contracts(
) -> &'static [HalaRoboticsKinematicsWorkflowContract] {
    &HALA_ROBOTICS_KINEMATICS_WORKFLOW_CONTRACTS
}
pub fn hala_robotics_kinematics_workflow_contract_count() -> usize {
    HALA_ROBOTICS_KINEMATICS_WORKFLOW_CONTRACTS.len()
}
pub fn hala_robotics_kinematics_workflow_contract_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsWorkflowContract> {
    HALA_ROBOTICS_KINEMATICS_WORKFLOW_CONTRACTS.get(index)
}
pub fn hala_robotics_kinematics_acceptance_gates() -> &'static [HalaRoboticsKinematicsAcceptanceGate]
{
    &HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_GATES
}
pub fn hala_robotics_kinematics_acceptance_gate_count() -> usize {
    HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_GATES.len()
}
pub fn hala_robotics_kinematics_acceptance_gate_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsAcceptanceGate> {
    HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_GATES.get(index)
}
pub fn hala_robotics_kinematics_acceptance_cases() -> &'static [HalaRoboticsKinematicsAcceptanceCase]
{
    &HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CASES
}
pub fn hala_robotics_kinematics_acceptance_case_count() -> usize {
    HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CASES.len()
}
pub fn hala_robotics_kinematics_acceptance_case_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsAcceptanceCase> {
    HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CASES.get(index)
}
pub fn hala_robotics_kinematics_template_assets() -> &'static [HalaRoboticsKinematicsTemplateAsset]
{
    &HALA_ROBOTICS_KINEMATICS_TEMPLATE_ASSETS
}
pub fn hala_robotics_kinematics_template_asset_count() -> usize {
    HALA_ROBOTICS_KINEMATICS_TEMPLATE_ASSETS.len()
}
pub fn hala_robotics_kinematics_template_asset_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsTemplateAsset> {
    HALA_ROBOTICS_KINEMATICS_TEMPLATE_ASSETS.get(index)
}
pub fn hala_robotics_kinematics_stage_deliverables(
) -> &'static [HalaRoboticsKinematicsStageDeliverable] {
    &HALA_ROBOTICS_KINEMATICS_STAGE_DELIVERABLES
}
pub fn hala_robotics_kinematics_stage_deliverable_count() -> usize {
    HALA_ROBOTICS_KINEMATICS_STAGE_DELIVERABLES.len()
}
pub fn hala_robotics_kinematics_stage_deliverable_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsStageDeliverable> {
    HALA_ROBOTICS_KINEMATICS_STAGE_DELIVERABLES.get(index)
}
pub fn hala_robotics_kinematics_external_bridges() -> &'static [HalaRoboticsKinematicsExternalBridge]
{
    &HALA_ROBOTICS_KINEMATICS_EXTERNAL_BRIDGES
}
pub fn hala_robotics_kinematics_promotion_rules() -> &'static [HalaRoboticsKinematicsPromotionRule]
{
    &HALA_ROBOTICS_KINEMATICS_PROMOTION_RULES
}
pub fn hala_robotics_kinematics_capability_contracts(
) -> &'static [HalaRoboticsKinematicsCapabilityContract] {
    &HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACTS
}
pub fn hala_robotics_kinematics_shared_foundation_reuse_points(
) -> &'static [HalaRoboticsKinematicsSharedFoundationReusePoint] {
    &HALA_ROBOTICS_KINEMATICS_SHARED_FOUNDATION_REUSE_POINTS
}
pub fn hala_robotics_kinematics_workspace_entry_routes(
) -> &'static [HalaRoboticsKinematicsWorkspaceEntryRoute] {
    &HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES
}
pub fn hala_robotics_kinematics_workspace_entry_route_count() -> usize {
    HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES.len()
}
pub fn hala_robotics_kinematics_workspace_entry_route_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsWorkspaceEntryRoute> {
    HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES.get(index)
}
pub fn hala_robotics_kinematics_workspace_handoffs(
) -> &'static [HalaRoboticsKinematicsWorkspaceHandoff] {
    &HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFFS
}
pub fn hala_robotics_kinematics_workspace_handoff_count() -> usize {
    HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFFS.len()
}
pub fn hala_robotics_kinematics_workspace_handoff_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsWorkspaceHandoff> {
    HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFFS.get(index)
}
pub fn hala_robotics_kinematics_foundation_backflow_targets() -> &'static [&'static str] {
    &HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGETS
}
pub fn hala_robotics_kinematics_foundation_backflow_target_count() -> usize {
    HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGETS.len()
}
pub fn hala_robotics_kinematics_foundation_backflow_target_at(
    index: usize,
) -> Option<&'static str> {
    HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGETS
        .get(index)
        .copied()
}
pub fn hala_robotics_kinematics_foundation_backflow_target(target: &str) -> Option<&'static str> {
    HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGETS
        .iter()
        .copied()
        .find(|item| *item == target)
}
pub fn hala_robotics_kinematics_foundation_backflow_target_find(
    target: &str,
) -> Option<&'static str> {
    hala_robotics_kinematics_foundation_backflow_target(target)
}
pub fn hala_robotics_kinematics_foundation_backflow_target_entries(
) -> &'static [HalaRoboticsKinematicsBackflowTargetEntry] {
    &HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGET_ENTRIES
}
pub fn hala_robotics_kinematics_public_sample_contracts(
) -> &'static [HalaRoboticsKinematicsPublicSampleContract] {
    &HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS
}
pub fn hala_robotics_kinematics_public_sample_contract_count() -> usize {
    HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS.len()
}
pub fn hala_robotics_kinematics_public_sample_contract_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsPublicSampleContract> {
    HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS.get(index)
}
pub fn hala_robotics_kinematics_public_sample_packages(
) -> &'static [HalaRoboticsKinematicsPublicSamplePackage] {
    &HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_PACKAGES
}
pub fn hala_robotics_kinematics_public_sample_package_count() -> usize {
    HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_PACKAGES.len()
}
pub fn hala_robotics_kinematics_public_sample_package_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsPublicSamplePackage> {
    HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_PACKAGES.get(index)
}
pub fn hala_robotics_kinematics_public_sample_package(
    sample_id: &str,
) -> Option<&'static HalaRoboticsKinematicsPublicSamplePackage> {
    HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_PACKAGES
        .iter()
        .find(|item| item.sample_id == sample_id)
}
pub fn hala_robotics_kinematics_public_sample_package_find(
    sample_id: &str,
) -> Option<&'static HalaRoboticsKinematicsPublicSamplePackage> {
    hala_robotics_kinematics_public_sample_package(sample_id)
}
pub fn hala_robotics_kinematics_public_sample_inventory(
) -> &'static [HalaRoboticsKinematicsPublicSampleInventory] {
    &HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_INVENTORY
}
pub fn hala_robotics_kinematics_public_sample_inventory_count() -> usize {
    HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_INVENTORY.len()
}
pub fn hala_robotics_kinematics_public_sample_inventory_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsPublicSampleInventory> {
    HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_INVENTORY.get(index)
}
pub fn hala_robotics_kinematics_sample_bundles() -> &'static [HalaRoboticsKinematicsSampleBundle] {
    &HALA_ROBOTICS_KINEMATICS_SAMPLE_BUNDLES
}
pub fn hala_robotics_kinematics_shared_foundation_alignment(
) -> &'static [HalaRoboticsKinematicsAlignmentEntry] {
    &HALA_ROBOTICS_KINEMATICS_SHARED_FOUNDATION_ALIGNMENT
}
pub fn hala_robotics_kinematics_reference_alignment_entries(
) -> &'static [HalaRoboticsKinematicsAlignmentEntry] {
    &HALA_ROBOTICS_KINEMATICS_REFERENCE_ALIGNMENT_ENTRIES
}
pub fn hala_robotics_kinematics_external_bridge_policy(
) -> HalaRoboticsKinematicsExternalBridgePolicy {
    HALA_ROBOTICS_KINEMATICS_EXTERNAL_BRIDGE_POLICY
}
pub fn hala_robotics_kinematics_performance_baseline() -> HalaRoboticsKinematicsPerformanceBaseline
{
    HALA_ROBOTICS_KINEMATICS_PERFORMANCE_BASELINE
}
pub fn hala_robotics_kinematics_hardware_promotion_profile(
) -> HalaRoboticsKinematicsHardwarePromotionProfile {
    HALA_ROBOTICS_KINEMATICS_HARDWARE_PROMOTION_PROFILE
}
pub fn hala_robotics_kinematics_hardware_promotion_lanes(
) -> &'static [HalaRoboticsKinematicsHardwarePromotionLane] {
    &HALA_ROBOTICS_KINEMATICS_HARDWARE_PROMOTION_LANES
}
pub fn hala_robotics_kinematics_hardware_promotion_lane(
    lane_id: &str,
) -> Option<&'static HalaRoboticsKinematicsHardwarePromotionLane> {
    HALA_ROBOTICS_KINEMATICS_HARDWARE_PROMOTION_LANES
        .iter()
        .find(|item| item.lane_id == lane_id)
}
pub fn hala_robotics_kinematics_hardware_promotion_lane_find(
    lane_id: &str,
) -> Option<&'static HalaRoboticsKinematicsHardwarePromotionLane> {
    hala_robotics_kinematics_hardware_promotion_lane(lane_id)
}
pub fn hala_robotics_kinematics_bridge_exit_plan() -> HalaRoboticsKinematicsBridgeExitPlan {
    HALA_ROBOTICS_KINEMATICS_BRIDGE_EXIT_PLAN
}

pub fn hala_robotics_kinematics_result_interpretation(
) -> HalaRoboticsKinematicsResultInterpretation {
    HALA_ROBOTICS_KINEMATICS_RESULT_INTERPRETATION
}

pub fn hala_robotics_kinematics_diagnostic_tag(diagnostic_bit: u32) -> Option<&'static str> {
    match diagnostic_bit {
        0x0001 => Some("robotics.kinematics.functionality_pass"),
        0x0002 => Some("robotics.kinematics.stability_pass"),
        0x0004 => Some("robotics.kinematics.performance_pass"),
        0x0008 => Some("robotics.kinematics.limit_margin_low"),
        0x0010 => Some("robotics.kinematics.rotation_drift"),
        0x0020 => Some("robotics.kinematics.workflow_missing"),
        0x0040 => Some("robotics.kinematics.integration_missing"),
        0x0080 => Some("robotics.kinematics.asset_missing"),
        0x0100 => Some("robotics.kinematics.condition_low"),
        0x0200 => Some("robotics.kinematics.runtime_budget_exceeded"),
        0x0400 => Some("robotics.kinematics.functionality_regression"),
        _ => None,
    }
}

pub fn hala_robotics_kinematics_asset_documents() -> &'static [HalaRoboticsKinematicsAssetDocument]
{
    &HALA_ROBOTICS_KINEMATICS_ASSET_DOCUMENTS
}
pub fn hala_robotics_kinematics_asset_document_count() -> usize {
    HALA_ROBOTICS_KINEMATICS_ASSET_DOCUMENTS.len()
}
pub fn hala_robotics_kinematics_asset_document_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsAssetDocument> {
    HALA_ROBOTICS_KINEMATICS_ASSET_DOCUMENTS.get(index)
}

pub fn hala_robotics_kinematics_formal_object(
    object_id: &str,
) -> Option<&'static HalaRoboticsKinematicsFormalObject> {
    HALA_ROBOTICS_KINEMATICS_FORMAL_OBJECTS
        .iter()
        .find(|item| item.object_id == object_id)
}
pub fn hala_robotics_kinematics_formal_object_find(
    object_id: &str,
) -> Option<&'static HalaRoboticsKinematicsFormalObject> {
    hala_robotics_kinematics_formal_object(object_id)
}
pub fn hala_robotics_kinematics_formal_asset_pack(
    pack_id: &str,
) -> Option<&'static HalaRoboticsKinematicsFormalAssetPack> {
    HALA_ROBOTICS_KINEMATICS_FORMAL_ASSET_PACKS
        .iter()
        .find(|item| item.pack_id == pack_id)
}
pub fn hala_robotics_kinematics_formal_asset_pack_find(
    pack_id: &str,
) -> Option<&'static HalaRoboticsKinematicsFormalAssetPack> {
    hala_robotics_kinematics_formal_asset_pack(pack_id)
}
pub fn hala_robotics_kinematics_workflow_contract(
    workflow_id: &str,
) -> Option<&'static HalaRoboticsKinematicsWorkflowContract> {
    HALA_ROBOTICS_KINEMATICS_WORKFLOW_CONTRACTS
        .iter()
        .find(|item| item.workflow_id == workflow_id)
}
pub fn hala_robotics_kinematics_workflow_contract_find(
    workflow_id: &str,
) -> Option<&'static HalaRoboticsKinematicsWorkflowContract> {
    hala_robotics_kinematics_workflow_contract(workflow_id)
}
pub fn hala_robotics_kinematics_acceptance_gate(
    gate_id: &str,
) -> Option<&'static HalaRoboticsKinematicsAcceptanceGate> {
    HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_GATES
        .iter()
        .find(|item| item.gate_id == gate_id)
}
pub fn hala_robotics_kinematics_acceptance_gate_find(
    gate_id: &str,
) -> Option<&'static HalaRoboticsKinematicsAcceptanceGate> {
    hala_robotics_kinematics_acceptance_gate(gate_id)
}
pub fn hala_robotics_kinematics_acceptance_case(
    case_id: &str,
) -> Option<&'static HalaRoboticsKinematicsAcceptanceCase> {
    HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CASES
        .iter()
        .find(|item| item.case_id == case_id)
}
pub fn hala_robotics_kinematics_acceptance_case_find(
    case_id: &str,
) -> Option<&'static HalaRoboticsKinematicsAcceptanceCase> {
    hala_robotics_kinematics_acceptance_case(case_id)
}
pub fn hala_robotics_kinematics_template_asset(
    template_id: &str,
) -> Option<&'static HalaRoboticsKinematicsTemplateAsset> {
    HALA_ROBOTICS_KINEMATICS_TEMPLATE_ASSETS
        .iter()
        .find(|item| item.template_id == template_id)
}
pub fn hala_robotics_kinematics_template_asset_find(
    template_id: &str,
) -> Option<&'static HalaRoboticsKinematicsTemplateAsset> {
    hala_robotics_kinematics_template_asset(template_id)
}
pub fn hala_robotics_kinematics_stage_deliverable(
    deliverable_id: &str,
) -> Option<&'static HalaRoboticsKinematicsStageDeliverable> {
    HALA_ROBOTICS_KINEMATICS_STAGE_DELIVERABLES
        .iter()
        .find(|item| item.deliverable_id == deliverable_id)
}
pub fn hala_robotics_kinematics_stage_deliverable_find(
    deliverable_id: &str,
) -> Option<&'static HalaRoboticsKinematicsStageDeliverable> {
    hala_robotics_kinematics_stage_deliverable(deliverable_id)
}
pub fn hala_robotics_kinematics_external_bridge(
    bridge_id: &str,
) -> Option<&'static HalaRoboticsKinematicsExternalBridge> {
    HALA_ROBOTICS_KINEMATICS_EXTERNAL_BRIDGES
        .iter()
        .find(|item| item.bridge_id == bridge_id)
}
pub fn hala_robotics_kinematics_external_bridge_find(
    bridge_id: &str,
) -> Option<&'static HalaRoboticsKinematicsExternalBridge> {
    hala_robotics_kinematics_external_bridge(bridge_id)
}
pub fn hala_robotics_kinematics_promotion_rule(
    capability_id: &str,
) -> Option<&'static HalaRoboticsKinematicsPromotionRule> {
    HALA_ROBOTICS_KINEMATICS_PROMOTION_RULES
        .iter()
        .find(|item| item.capability_id == capability_id)
}
pub fn hala_robotics_kinematics_promotion_rule_find(
    capability_id: &str,
) -> Option<&'static HalaRoboticsKinematicsPromotionRule> {
    hala_robotics_kinematics_promotion_rule(capability_id)
}
pub fn hala_robotics_kinematics_capability_contract(
    capability_id: &str,
) -> Option<&'static HalaRoboticsKinematicsCapabilityContract> {
    HALA_ROBOTICS_KINEMATICS_CAPABILITY_CONTRACTS
        .iter()
        .find(|item| item.capability_id == capability_id)
}
pub fn hala_robotics_kinematics_capability_contract_find(
    capability_id: &str,
) -> Option<&'static HalaRoboticsKinematicsCapabilityContract> {
    hala_robotics_kinematics_capability_contract(capability_id)
}
pub fn hala_robotics_kinematics_shared_foundation_reuse_point(
    reuse_id: &str,
) -> Option<&'static HalaRoboticsKinematicsSharedFoundationReusePoint> {
    HALA_ROBOTICS_KINEMATICS_SHARED_FOUNDATION_REUSE_POINTS
        .iter()
        .find(|item| item.reuse_id == reuse_id)
}
pub fn hala_robotics_kinematics_shared_foundation_reuse_point_find(
    reuse_id: &str,
) -> Option<&'static HalaRoboticsKinematicsSharedFoundationReusePoint> {
    hala_robotics_kinematics_shared_foundation_reuse_point(reuse_id)
}
pub fn hala_robotics_kinematics_workspace_entry_route(
    route_id: &str,
) -> Option<&'static HalaRoboticsKinematicsWorkspaceEntryRoute> {
    HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES
        .iter()
        .find(|item| item.route_id == route_id)
}
pub fn hala_robotics_kinematics_workspace_entry_route_find(
    route_id: &str,
) -> Option<&'static HalaRoboticsKinematicsWorkspaceEntryRoute> {
    hala_robotics_kinematics_workspace_entry_route(route_id)
}
pub fn hala_robotics_kinematics_workspace_handoff(
    handoff_id: &str,
) -> Option<&'static HalaRoboticsKinematicsWorkspaceHandoff> {
    HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFFS
        .iter()
        .find(|item| item.handoff_id == handoff_id)
}
pub fn hala_robotics_kinematics_workspace_handoff_find(
    handoff_id: &str,
) -> Option<&'static HalaRoboticsKinematicsWorkspaceHandoff> {
    hala_robotics_kinematics_workspace_handoff(handoff_id)
}
pub fn hala_robotics_kinematics_workspace_handoff_for_target(
    target: &str,
) -> Option<&'static HalaRoboticsKinematicsWorkspaceHandoff> {
    HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFFS
        .iter()
        .find(|item| item.target == target)
}
pub fn hala_robotics_kinematics_workspace_handoff_ready(
    handoff: &HalaRoboticsKinematicsWorkspaceHandoff,
) -> bool {
    handoff.ready_for_freeze
        && !handoff.entry_id.is_empty()
        && hala_robotics_kinematics_workspace_entry_route(handoff.route_id)
            .map(|route| route.target == handoff.target)
            .unwrap_or(false)
        && handoff.package_kinds.iter().all(|kind| {
            hala_robotics_kinematics_string_slice_contains(
                &HALA_ROBOTICS_KINEMATICS_PACKAGE_KINDS,
                kind,
            )
        })
        && handoff.required_objects.iter().all(|object_id| {
            hala_robotics_kinematics_string_slice_contains(
                &HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS,
                object_id,
            )
        })
        && handoff
            .public_sample_ids
            .iter()
            .all(|sample_id| hala_robotics_kinematics_public_sample_contract(sample_id).is_some())
        && !handoff.diagnostic_tags.is_empty()
}
pub fn hala_robotics_kinematics_public_sample_contract(
    sample_id: &str,
) -> Option<&'static HalaRoboticsKinematicsPublicSampleContract> {
    HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS
        .iter()
        .find(|item| item.sample_id == sample_id)
}
pub fn hala_robotics_kinematics_public_sample_contract_find(
    sample_id: &str,
) -> Option<&'static HalaRoboticsKinematicsPublicSampleContract> {
    hala_robotics_kinematics_public_sample_contract(sample_id)
}
pub fn hala_robotics_kinematics_public_sample_inventory_entry(
    sample_id: &str,
) -> Option<&'static HalaRoboticsKinematicsPublicSampleInventory> {
    HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_INVENTORY
        .iter()
        .find(|item| item.sample_id == sample_id)
}
pub fn hala_robotics_kinematics_public_sample_inventory_find(
    sample_id: &str,
) -> Option<&'static HalaRoboticsKinematicsPublicSampleInventory> {
    hala_robotics_kinematics_public_sample_inventory_entry(sample_id)
}
pub fn hala_robotics_kinematics_sample_bundle(
    case_id: &str,
) -> Option<&'static HalaRoboticsKinematicsSampleBundle> {
    HALA_ROBOTICS_KINEMATICS_SAMPLE_BUNDLES
        .iter()
        .find(|item| item.sample_id == case_id)
}
pub fn hala_robotics_kinematics_asset_document(
    asset_id: &str,
) -> Option<&'static HalaRoboticsKinematicsAssetDocument> {
    let normalized_asset_id = if asset_id == "sample_dynamics" {
        "sample_planning_control"
    } else {
        asset_id
    };
    HALA_ROBOTICS_KINEMATICS_ASSET_DOCUMENTS
        .iter()
        .find(|item| item.asset_id == normalized_asset_id)
}
pub fn hala_robotics_kinematics_asset_document_find(
    asset_id: &str,
) -> Option<&'static HalaRoboticsKinematicsAssetDocument> {
    hala_robotics_kinematics_asset_document(asset_id)
}

pub fn hala_robotics_kinematics_sample_teaching() -> &'static HalaRoboticsKinematicsSampleBundle {
    &HALA_ROBOTICS_KINEMATICS_SAMPLE_BUNDLES[0]
}

pub fn hala_robotics_kinematics_sample_planning_control(
) -> &'static HalaRoboticsKinematicsSampleBundle {
    hala_robotics_kinematics_sample_dynamics()
}

pub fn hala_robotics_kinematics_sample_dynamics() -> &'static HalaRoboticsKinematicsSampleBundle {
    &HALA_ROBOTICS_KINEMATICS_SAMPLE_BUNDLES[1]
}

pub fn hala_robotics_kinematics_sample_sensor_loading(
) -> &'static HalaRoboticsKinematicsSampleBundle {
    &HALA_ROBOTICS_KINEMATICS_SAMPLE_BUNDLES[2]
}

fn hala_robotics_kinematics_string_slice_contains(values: &[&str], target: &str) -> bool {
    values.iter().any(|value| *value == target)
}

fn hala_robotics_kinematics_string_slice_matches(values: &[&str], expected: &[&str]) -> bool {
    values.len() == expected.len()
        && values
            .iter()
            .all(|value| hala_robotics_kinematics_string_slice_contains(expected, value))
}

fn hala_robotics_kinematics_stage_manifest_ready(
    manifest: &HalaRoboticsKinematicsStageManifest,
) -> bool {
    manifest.stage == HalaRoboticsKinematicsStage::FoundationFreeze
        && hala_robotics_kinematics_string_slice_matches(
            manifest.direct_service_workflows,
            &HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
        )
        && hala_robotics_kinematics_string_slice_matches(
            manifest.integration_targets,
            &HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
        )
        && hala_robotics_kinematics_string_slice_matches(
            manifest.asset_packs,
            &HALA_ROBOTICS_KINEMATICS_PACKAGE_KINDS,
        )
        && manifest.object_level == HalaRoboticsKinematicsCommitmentLevel::PublicMainline
        && manifest.joint_parameter_table_level
            == HalaRoboticsKinematicsCommitmentLevel::PublicMainline
        && manifest.pose_record_level == HalaRoboticsKinematicsCommitmentLevel::PublicMainline
        && manifest.explain_report_level == HalaRoboticsKinematicsCommitmentLevel::PublicMainline
        && manifest.acceptance_level == HalaRoboticsKinematicsCommitmentLevel::PublicMainline
        && manifest.inverse_kinematics_level == HalaRoboticsKinematicsCommitmentLevel::InternalOnly
        && manifest.avx2_batch_level == HalaRoboticsKinematicsCommitmentLevel::InternalValidation
        && manifest.avx512_collision_level
            == HalaRoboticsKinematicsCommitmentLevel::InternalValidation
        && manifest.cuda_batch_level == HalaRoboticsKinematicsCommitmentLevel::InternalValidation
        && !manifest.external_bridge_required
        && hala_robotics_kinematics_string_slice_contains(
            &HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILES,
            manifest.reference_workflow,
        )
        && !manifest.bridge_scope.is_empty()
        && !manifest.replacement_plan.is_empty()
        && !manifest.exit_condition.is_empty()
        && hala_robotics_kinematics_promotion_rule("inverse_kinematics")
            .map(|rule| rule.current_commitment == manifest.inverse_kinematics_level)
            .unwrap_or(false)
        && hala_robotics_kinematics_promotion_rule("avx2_batch_forward_kinematics")
            .map(|rule| rule.current_commitment == manifest.avx2_batch_level)
            .unwrap_or(false)
        && hala_robotics_kinematics_promotion_rule("avx512_collision_batch")
            .map(|rule| rule.current_commitment == manifest.avx512_collision_level)
            .unwrap_or(false)
        && hala_robotics_kinematics_promotion_rule("cuda_perception_trajectory_batch")
            .map(|rule| rule.current_commitment == manifest.cuda_batch_level)
            .unwrap_or(false)
}

pub fn hala_robotics_kinematics_foundation_freeze_ready() -> bool {
    let bridge_policy = HALA_ROBOTICS_KINEMATICS_EXTERNAL_BRIDGE_POLICY;
    let stage_manifest = HALA_ROBOTICS_KINEMATICS_STAGE_MANIFEST;
    let public_samples_ready = !HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS.is_empty()
        && HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS
            .iter()
            .all(|sample| {
                !sample.sample_id.is_empty()
                    && !sample.sample_name.is_empty()
                    && !sample.template_id.is_empty()
                    && !sample.reference_profile.is_empty()
                    && !sample.asset_path.is_empty()
                    && !sample.result_package_path.is_empty()
                    && !sample.cache_package_path.is_empty()
                    && !sample.scenario_package_path.is_empty()
                    && hala_robotics_kinematics_string_slice_contains(
                        &HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILES,
                        sample.reference_profile,
                    )
                    && sample.integration_targets.iter().all(|target| {
                        hala_robotics_kinematics_string_slice_contains(
                            &HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
                            target,
                        )
                    })
                    && sample.required_objects.iter().all(|object_id| {
                        hala_robotics_kinematics_string_slice_contains(
                            &HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS,
                            object_id,
                        )
                    })
            });
    let shared_reuse_ready = !HALA_ROBOTICS_KINEMATICS_SHARED_FOUNDATION_REUSE_POINTS.is_empty()
        && HALA_ROBOTICS_KINEMATICS_SHARED_FOUNDATION_REUSE_POINTS
            .iter()
            .all(|point| {
                !point.writeback_target.is_empty()
                    && hala_robotics_kinematics_string_slice_contains(
                        &HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGETS,
                        point.writeback_target,
                    )
                    && point.workflow_lanes.iter().all(|lane| {
                        hala_robotics_kinematics_string_slice_contains(
                            &HALA_ROBOTICS_KINEMATICS_WORKFLOW_ALL,
                            lane,
                        )
                    })
                    && point.required_objects.iter().all(|object_id| {
                        hala_robotics_kinematics_string_slice_contains(
                            &HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS,
                            object_id,
                        )
                    })
            });
    let route_ready = !HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES.is_empty()
        && HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ROUTES
            .iter()
            .all(|route| {
                !route.project_space_family.is_empty()
                    && !route.scheduler_lane.is_empty()
                    && !route.package_kinds.is_empty()
                    && hala_robotics_kinematics_string_slice_contains(
                        &HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
                        route.target,
                    )
                    && route.required_objects.iter().all(|object_id| {
                        hala_robotics_kinematics_string_slice_contains(
                            &HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS,
                            object_id,
                        )
                    })
            });
    let handoff_ready = !HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFFS.is_empty()
        && HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFFS
            .iter()
            .all(hala_robotics_kinematics_workspace_handoff_ready);
    !HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILES.is_empty()
        && !HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGETS.is_empty()
        && !HALA_ROBOTICS_KINEMATICS_SHARED_FOUNDATION_ALIGNMENT.is_empty()
        && !HALA_ROBOTICS_KINEMATICS_REFERENCE_ALIGNMENT_ENTRIES.is_empty()
        && !bridge_policy.ros2_scope.is_empty()
        && !bridge_policy.matlab_scope.is_empty()
        && !bridge_policy.isaac_sim_scope.is_empty()
        && !bridge_policy.replacement_plan.is_empty()
        && !bridge_policy.exit_condition.is_empty()
        && hala_robotics_kinematics_stage_manifest_ready(&stage_manifest)
        && public_samples_ready
        && shared_reuse_ready
        && route_ready
        && handoff_ready
}

pub fn hala_robotics_kinematics_assets() -> BTreeMap<&'static str, &'static str> {
    let mut assets = BTreeMap::new();
    assets.insert(
        "foundation_packet",
        HALA_ROBOTICS_KINEMATICS_FOUNDATION_JSON,
    );
    assets.insert(
        "workspace_entry",
        HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_JSON,
    );
    assets.insert(
        "sample_teaching",
        HALA_ROBOTICS_KINEMATICS_SAMPLE_TEACHING_JSON,
    );
    assets.insert(
        "sample_planning_control",
        HALA_ROBOTICS_KINEMATICS_SAMPLE_DYNAMICS_JSON,
    );
    assets.insert(
        "sample_sensor_loading",
        HALA_ROBOTICS_KINEMATICS_SAMPLE_SENSOR_JSON,
    );
    assets.insert(
        "template_teaching",
        HALA_ROBOTICS_KINEMATICS_TEMPLATE_TEACHING_JSON,
    );
    assets.insert(
        "template_sensor_loading",
        HALA_ROBOTICS_KINEMATICS_TEMPLATE_SENSOR_JSON,
    );
    assets.insert(
        "template_planning_control",
        HALA_ROBOTICS_KINEMATICS_TEMPLATE_DYNAMICS_REPLAY_JSON,
    );
    assets.insert(
        "performance_baseline",
        HALA_ROBOTICS_KINEMATICS_BASELINE_PROFILE_JSON,
    );
    assets.insert(
        "hardware_promotion",
        HALA_ROBOTICS_KINEMATICS_HARDWARE_PROMOTION_JSON,
    );
    assets.insert(
        "external_bridge_exit",
        HALA_ROBOTICS_KINEMATICS_BRIDGE_EXIT_JSON,
    );
    assets
}
