"""Foundation-frozen contracts for HaLa robotics kinematics."""

from __future__ import annotations

from collections.abc import Iterator, Mapping as MappingABC
from dataclasses import dataclass, fields
from enum import Enum
from functools import lru_cache
import itertools
import json
import math
from pathlib import Path
import time
from types import MappingProxyType
from typing import Any, Dict, Mapping, Sequence, Tuple

import numpy as np

from hala._paths import hala_project_root, hala_resource_root
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from hala.robotics.kinematics import DHParameter, ModifiedDHParameter


HALA_ROBOTICS_KINEMATICS_SCHEMA_VERSION = 1
HALA_ROBOTICS_KINEMATICS_OBJECT_SCHEMA_VERSION = HALA_ROBOTICS_KINEMATICS_SCHEMA_VERSION
HALA_ROBOTICS_KINEMATICS_VERSION_TAG = "hala.robotics.kinematics.foundation.v1"
HALA_ROBOTICS_KINEMATICS_OBJECT_VERSION_TAG = HALA_ROBOTICS_KINEMATICS_VERSION_TAG
HALA_ROBOTICS_KINEMATICS_FOUNDATION_PACKET = "P1-ROBOTICS-KINEMATICS-020"
HALA_ROBOTICS_KINEMATICS_FOUNDATION_PACKET_ID = HALA_ROBOTICS_KINEMATICS_FOUNDATION_PACKET
HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID = "reciprocal_nonzero_jacobian_condition"
HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CONDITION_METRIC_ID = "min_reciprocal_nonzero_jacobian_condition"
HALA_ROBOTICS_KINEMATICS_CONDITION_WARNING_THRESHOLD = 0.12

WORKFLOW_MODELING = "robot_modeling_and_task_boundary_confirmation"
WORKFLOW_SENSOR_LOADING = "scene_asset_and_sensor_loading"
WORKFLOW_PLANNING = "planning_strategy_and_control_configuration"

WORKFLOW_SERVICE_IDS = (
    WORKFLOW_MODELING,
    WORKFLOW_SENSOR_LOADING,
    WORKFLOW_PLANNING,
)

PACKAGE_ENTRY_TARGETS = (
    "desktop_workspace",
    "task_scheduler",
    "project_engineering_space",
)

FOUNDATION_INTEGRATION_TARGETS = (
    "robot_and_task_result_object_package",
    "planning_and_perception_cache_package",
    "industry_scene_and_regression_package",
    "unified_desktop_shell_workspace",
    "unified_task_scheduler",
    "unified_project_engineering_space",
)

FOUNDATION_ASSET_PACKS = (
    "robot_and_task_result_object_package",
    "planning_and_perception_cache_package",
    "industry_scene_and_regression_package",
)

REFERENCE_ALIGNMENT = (
    "ROS 2 workflow",
    "MATLAB Robotics System Toolbox",
    "Isaac Sim",
)

SHARED_FOUNDATION_ALIGNMENT_DEFAULT = {
    "error_model": "runtime.error_model",
    "diagnostic_tags": "runtime.diagnostic_tags",
    "memory_pool": "memory.object_pool",
    "tensor_sparse_container": "array.tensor_sparse_container",
    "numeric_core": "numeric.special_function_core",
}

REFERENCE_ALIGNMENT_DEFAULT = {
    "workflow_reference": "ROS 2 workflow",
    "capability_threshold": "MATLAB Robotics System Toolbox",
    "result_interpretation": "Isaac Sim",
}

EXTERNAL_BRIDGE_POLICY_DEFAULT = {
    "ros2_scope": "workflow_reference_only",
    "matlab_scope": "capability_threshold_only",
    "isaac_sim_scope": "result_interpretation_only",
    "replacement_plan": "keep all public workflows, object packages, cache packages, and workspace routes on self-owned implementations",
    "exit_condition": "desktop workspace, task scheduler, and project engineering space all ingest hala-owned packages without external bridge metadata",
}
EXTERNAL_BRIDGE_POLICY_KEYS = (
    "ros2_scope",
    "matlab_scope",
    "isaac_sim_scope",
    "replacement_plan",
    "exit_condition",
)

RESULT_INTERPRETATION_DEFAULT = {
    "condition_metric_id": HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID,
    "condition_estimate_formula": "smallest_nonzero_singular_value_over_largest_singular_value_of_geometric_jacobian",
    "condition_estimate_range": (0.0, 1.0),
    "condition_low_warning_threshold": HALA_ROBOTICS_KINEMATICS_CONDITION_WARNING_THRESHOLD,
    "condition_estimate_note": (
        "joint-limit margin remains a separate frozen metric and is not folded into "
        "condition_estimate"
    ),
}

REFERENCE_PROFILES = (
    "ros2_workflow_reference",
    "matlab_robotics_system_toolbox_capability_threshold",
    "isaac_sim_result_interpretation_threshold",
)

REFERENCE_WORKFLOW_ID = "ros2_workflow_reference"
REFERENCE_SCOPE = "workflow_references_and_thresholds_only"
REFERENCE_REPLACEMENT = "self_hosted_formal_objects_and_samples"
REFERENCE_EXIT_CONDITION = "no_external_runtime_or_format_dependency"
WORKSPACE_ENTRY_ID = "workspace_entry.robotics_kinematics_foundation"

RUNTIME_ALIGNMENT = (
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
)

PUBLIC_CAPABILITIES = (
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
)

INTERNAL_VALIDATION_CAPABILITIES = (
    "ros2_workflow_reference",
    "matlab_robotics_system_toolbox_capability_threshold",
    "isaac_sim_result_interpretation_threshold",
    "avx2_batch_forward_kinematics_evaluation",
    "avx512_collision_batch_evaluation",
    "cuda_perception_trajectory_batch_evaluation",
    "external_bridge_exit_plan",
)

ASSET_TARGETS = (
    "result_object_package",
    "cache_package",
    "scenario_package",
)

DIAGNOSTIC_TAGS = {
    "functionality_pass": "robotics.kinematics.functionality_pass",
    "stability_pass": "robotics.kinematics.stability_pass",
    "performance_pass": "robotics.kinematics.performance_pass",
    "limit_margin_low": "robotics.kinematics.limit_margin_low",
    "rotation_drift": "robotics.kinematics.rotation_drift",
    "workflow_missing": "robotics.kinematics.workflow_missing",
    "integration_missing": "robotics.kinematics.integration_missing",
    "asset_missing": "robotics.kinematics.asset_missing",
    "condition_low": "robotics.kinematics.condition_low",
    "runtime_budget_exceeded": "robotics.kinematics.runtime_budget_exceeded",
    "functionality_regression": "robotics.kinematics.functionality_regression",
}

_DIAGNOSTIC_TAGS_BY_BIT = {
    1 << 0: DIAGNOSTIC_TAGS["functionality_pass"],
    1 << 1: DIAGNOSTIC_TAGS["stability_pass"],
    1 << 2: DIAGNOSTIC_TAGS["performance_pass"],
    1 << 3: DIAGNOSTIC_TAGS["limit_margin_low"],
    1 << 4: DIAGNOSTIC_TAGS["rotation_drift"],
    1 << 5: DIAGNOSTIC_TAGS["workflow_missing"],
    1 << 6: DIAGNOSTIC_TAGS["integration_missing"],
    1 << 7: DIAGNOSTIC_TAGS["asset_missing"],
    1 << 8: DIAGNOSTIC_TAGS["condition_low"],
    1 << 9: DIAGNOSTIC_TAGS["runtime_budget_exceeded"],
    1 << 10: DIAGNOSTIC_TAGS["functionality_regression"],
}

_ASSET_DOCUMENT_ID_ALIASES = MappingProxyType(
    {
        "sample_dynamics": "sample_planning_control",
    }
)
_WORKFLOW_DEFAULT_PUBLIC_SAMPLE_IDS = MappingProxyType(
    {
        WORKFLOW_MODELING: "robotics_kinematics_teaching_case_v1",
        WORKFLOW_SENSOR_LOADING: "robotics_kinematics_sensor_case_v1",
        WORKFLOW_PLANNING: "robotics_kinematics_dynamics_case_v1",
    }
)

_POSE_RECORD_SERIAL = itertools.count(1)


class RoboticsKinematicsStage(str, Enum):
    FOUNDATION_FREEZE = "foundation_freeze"
    FIRST_BATCH = "first_batch_usable_capability"
    CROSS_MODULE = "cross_module_coordination"
    PERFORMANCE_CLOSURE = "performance_closure"


class RoboticsKinematicsCommitmentLevel(str, Enum):
    INTERNAL = "internal_only"
    VALIDATION = "internal_validation"
    PUBLIC = "public_mainline"


class RoboticsKinematicsGateDimension(str, Enum):
    FUNCTIONALITY = "functional_completeness"
    NUMERICAL_STABILITY = "numerical_stability"
    PERFORMANCE = "performance_ceiling"


class RoboticsDhConvention(str, Enum):
    STANDARD = "standard"
    MODIFIED = "modified"


class RoboticsJointType(str, Enum):
    REVOLUTE = "revolute"
    PRISMATIC = "prismatic"


class RoboticsKinematicsSampleKind(str, Enum):
    TEACHING = "teaching"
    DYNAMICS_REPLAY = "dynamics_replay"
    SENSOR_LOADING = "sensor_loading"


class RoboticsKinematicsPackageKind(str, Enum):
    RESULT = "result_object_package"
    CACHE = "cache_package"
    SCENARIO = "scenario_package"


class _Serializable:
    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class RoboticsKinematicsJointSpec(_Serializable):
    a: float
    alpha: float
    d: float
    theta_offset: float
    lower_limit: float
    upper_limit: float
    nominal_velocity: float
    nominal_acceleration: float
    joint_name: str
    link_name: str
    joint_type: RoboticsJointType


@dataclass(frozen=True)
class RoboticsKinematicsSampleSpec(_Serializable):
    object_id: str
    robot_name: str
    base_frame: str
    tool_frame: str
    convention: RoboticsDhConvention
    joints: Tuple[RoboticsKinematicsJointSpec, ...]
    home_values: Tuple[float, ...]
    workflow_ids: Tuple[str, ...] = WORKFLOW_SERVICE_IDS
    integration_targets: Tuple[str, ...] = PACKAGE_ENTRY_TARGETS
    asset_targets: Tuple[str, ...] = ASSET_TARGETS
    sample_kind: RoboticsKinematicsSampleKind = RoboticsKinematicsSampleKind.TEACHING
    template_id: str = ""
    asset_path: str = ""


@dataclass(frozen=True)
class RoboticsKinematicsFormalObject(_Serializable):
    object_id: str
    display_name: str
    asset_path: str
    commitment_level: RoboticsKinematicsCommitmentLevel
    required_by_workflows: Tuple[str, ...]


@dataclass(frozen=True)
class RoboticsKinematicsWorkflowContract(_Serializable):
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    commitment_level: RoboticsKinematicsCommitmentLevel


@dataclass(frozen=True)
class RoboticsKinematicsAcceptanceGateDefinition(_Serializable):
    gate_id: str
    dimension: RoboticsKinematicsGateDimension
    metric_id: str
    comparator: str
    threshold: float
    unit: str
    evidence_assets: Tuple[str, ...]


@dataclass(frozen=True)
class RoboticsKinematicsTemplateAsset(_Serializable):
    template_id: str
    scenario: str
    workflow_id: str
    asset_path: str
    commitment_level: RoboticsKinematicsCommitmentLevel
    reference_profile: str


@dataclass(frozen=True)
class RoboticsKinematicsFormalAssetPack(_Serializable):
    pack_id: str
    asset_path: str
    contained_assets: Tuple[str, ...]
    reuse_workflows: Tuple[str, ...]
    commitment_level: RoboticsKinematicsCommitmentLevel


@dataclass(frozen=True)
class RoboticsKinematicsStageDeliverable(_Serializable):
    deliverable_id: str
    category: str
    asset_path: str
    stage: RoboticsKinematicsStage
    commitment_level: RoboticsKinematicsCommitmentLevel
    audience: Tuple[str, ...]


@dataclass(frozen=True)
class RoboticsKinematicsExternalBridge(_Serializable):
    bridge_id: str
    upstream: str
    scope: str
    commitment_level: RoboticsKinematicsCommitmentLevel
    replacement_plan: str
    exit_condition: str


@dataclass(frozen=True)
class RoboticsKinematicsPromotionRule(_Serializable):
    capability_id: str
    current_commitment: RoboticsKinematicsCommitmentLevel
    target_commitment: RoboticsKinematicsCommitmentLevel
    target_stage: RoboticsKinematicsStage
    condition: str


@dataclass(frozen=True)
class RoboticsKinematicsCapabilityContract(_Serializable):
    capability_id: str
    commitment_level: RoboticsKinematicsCommitmentLevel
    public_contract: bool
    internal_only: bool
    validation_only: bool
    current_stage: RoboticsKinematicsStage
    promotion_target_stage: RoboticsKinematicsStage | None
    promotion_target_commitment: RoboticsKinematicsCommitmentLevel | None
    promotion_condition: str


@dataclass(frozen=True)
class RoboticsKinematicsSharedFoundationReusePoint(_Serializable):
    reuse_id: str
    foundation_owner: str
    foundation_asset: str
    reuse_kind: str
    purpose: str
    required_objects: Tuple[str, ...]
    workflow_lanes: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    writeback_target: str
    commitment_level: RoboticsKinematicsCommitmentLevel


@dataclass(frozen=True)
class RoboticsKinematicsWorkspaceEntryRoute(_Serializable):
    route_id: str
    display_name: str
    target: str
    package_kinds: Tuple[str, ...]
    required_objects: Tuple[str, ...]
    commitment_level: RoboticsKinematicsCommitmentLevel
    project_space_family: str
    scheduler_lane: str
    public: bool


@dataclass(frozen=True)
class RoboticsKinematicsWorkspaceHandoff(_Serializable):
    handoff_id: str
    entry_id: str
    route_id: str
    target: str
    project_space_family: str
    scheduler_lane: str
    stage: RoboticsKinematicsStage
    commitment_level: RoboticsKinematicsCommitmentLevel
    package_kinds: Tuple[str, ...]
    required_objects: Tuple[str, ...]
    public_sample_ids: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    ready_for_freeze: bool


@dataclass(frozen=True)
class RoboticsKinematicsAcceptanceGate(_Serializable):
    min_functionality_ratio: float = 1.0
    max_position_error: float = 1.0e-9
    max_orientation_error: float = 1.0e-9
    min_limit_margin: float = 1.0e-3
    min_condition_estimate: float = 0.10
    max_runtime_us: float = 5000.0


@dataclass(frozen=True)
class RoboticsKinematicsAcceptanceCase(_Serializable):
    case_id: str
    stage: RoboticsKinematicsStage
    scenario: str
    title: str
    description: str
    workflow_role: str
    template_id: str
    builder: str
    sample_name: str
    asset_path: str
    workflow_lanes: Tuple[str, ...]
    gate_ids: Tuple[str, ...]
    public: bool


@dataclass(frozen=True)
class RoboticsKinematicsJointParameterTable(_Serializable):
    table_id: str
    convention: RoboticsDhConvention
    joints: Tuple[RoboticsKinematicsJointSpec, ...]
    workflow_ids: Tuple[str, ...]
    asset_path: str
    schema_version: int = HALA_ROBOTICS_KINEMATICS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ROBOTICS_KINEMATICS_OBJECT_VERSION_TAG

    @property
    def joint_count(self) -> int:
        return len(self.joints)


@dataclass(frozen=True)
class RoboticsKinematicsObject(_Serializable):
    object_id: str
    robot_name: str
    base_frame: str
    tool_frame: str
    joint_parameter_table: RoboticsKinematicsJointParameterTable
    home_values: Tuple[float, ...]
    workflow_ids: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    asset_targets: Tuple[str, ...]
    asset_path: str
    schema_version: int = HALA_ROBOTICS_KINEMATICS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ROBOTICS_KINEMATICS_OBJECT_VERSION_TAG


@dataclass(frozen=True)
class RoboticsKinematicsPoseRecord(_Serializable):
    record_id: str
    robot_name: str
    frame_from: str
    frame_to: str
    joint_values: Tuple[float, ...]
    transform_matrix: Tuple[Tuple[float, ...], ...]
    position: Tuple[float, float, float]
    quaternion: Tuple[float, float, float, float]
    position_norm: float
    orientation_angle: float
    min_limit_margin: float
    condition_estimate: float
    capture_time_us: int
    diagnostic_tags: Tuple[str, ...]
    asset_path: str
    schema_version: int = HALA_ROBOTICS_KINEMATICS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ROBOTICS_KINEMATICS_OBJECT_VERSION_TAG


@dataclass(frozen=True)
class RoboticsKinematicsAcceptanceSummary(_Serializable):
    case_count: int
    passed_case_count: int
    max_position_error: float
    max_orientation_error: float
    min_limit_margin: float
    min_condition_estimate: float
    max_runtime_us: float
    diagnostic_tags: Tuple[str, ...]
    passes_functionality: bool
    passes_numerical_stability: bool
    passes_performance: bool


@dataclass(frozen=True)
class RoboticsKinematicsInverseOptions(_Serializable):
    max_iterations: int = 96
    position_tolerance: float = 1.0e-6
    orientation_tolerance: float = 1.0e-6
    damping: float = 1.0e-3
    max_step_norm: float = 0.35
    clamp_to_limits: bool = True


@dataclass(frozen=True)
class RoboticsKinematicsInverseSummary(_Serializable):
    converged: bool
    iteration_count: int
    residual_norm: float
    position_error: float
    orientation_error: float
    condition_estimate: float
    min_limit_margin: float


@dataclass(frozen=True)
class RoboticsKinematicsExplainReport(_Serializable):
    report_id: str
    object_id: str
    template_id: str
    stage: RoboticsKinematicsStage
    functionality_score: float
    functionality_threshold: float
    numerical_stability_score: float
    numerical_stability_threshold: float
    condition_score: float
    condition_threshold: float
    performance_score: float
    performance_threshold: float
    ready_for_freeze: bool
    public_contract_level: RoboticsKinematicsCommitmentLevel
    summary: str
    bridge_scope: str
    replacement_plan: str
    exit_condition: str
    diagnostic_tags: Tuple[str, ...]
    asset_path: str
    schema_version: int = HALA_ROBOTICS_KINEMATICS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ROBOTICS_KINEMATICS_OBJECT_VERSION_TAG


@dataclass(frozen=True)
class RoboticsKinematicsAssetPackage(_Serializable):
    package_id: str
    package_kind: RoboticsKinematicsPackageKind
    package_path: str
    payload_assets: Tuple[str, ...]
    object_id: str
    acceptance_case_id: str
    report_id: str
    acceptance_gate: RoboticsKinematicsAcceptanceGate
    entry_targets: Tuple[str, ...]
    reference_alignment: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    bridge_scope: str
    replacement_plan: str
    exit_condition: str


@dataclass(frozen=True)
class RoboticsKinematicsAlignmentEntry(_Serializable):
    key: str
    value: str


@dataclass(frozen=True)
class RoboticsKinematicsRuntimeAlignmentEntry(_Serializable):
    value: str


@dataclass(frozen=True)
class RoboticsKinematicsBackflowTargetEntry(_Serializable):
    value: str


@dataclass(frozen=True)
class RoboticsKinematicsAssetPathEntry(_Serializable):
    value: str


@dataclass(frozen=True)
class RoboticsKinematicsFrozenObjectIdEntry(_Serializable):
    value: str


@dataclass(frozen=True)
class RoboticsKinematicsPublicCapabilityIdEntry(_Serializable):
    value: str


@dataclass(frozen=True)
class RoboticsKinematicsInternalValidationCapabilityIdEntry(_Serializable):
    value: str


@dataclass(frozen=True)
class RoboticsKinematicsIntegrationTargetEntry(_Serializable):
    value: str


@dataclass(frozen=True)
class RoboticsKinematicsReferenceProfileEntry(_Serializable):
    value: str


@dataclass(frozen=True)
class RoboticsKinematicsHardwareEvaluationLaneEntry(_Serializable):
    value: str


@dataclass(frozen=True)
class RoboticsKinematicsExternalBridgePolicy(_Serializable, MappingABC[str, str]):
    ros2_scope: str
    matlab_scope: str
    isaac_sim_scope: str
    replacement_plan: str
    exit_condition: str

    @property
    def entries(self) -> Mapping[str, str]:
        return MappingProxyType(self.to_dict())

    def __getitem__(self, key: str) -> str:
        if key not in EXTERNAL_BRIDGE_POLICY_KEYS:
            raise KeyError(key)
        return getattr(self, key)

    def __iter__(self) -> Iterator[str]:
        return iter(EXTERNAL_BRIDGE_POLICY_KEYS)

    def __len__(self) -> int:
        return len(EXTERNAL_BRIDGE_POLICY_KEYS)

    def to_dict(self) -> Dict[str, str]:
        return {key: getattr(self, key) for key in EXTERNAL_BRIDGE_POLICY_KEYS}


@dataclass(frozen=True)
class RoboticsKinematicsSampleBundle(_Serializable):
    sample_name: str
    title: str
    description: str
    sample_kind: RoboticsKinematicsSampleKind
    workflow_role: str
    reference_profile: str
    template_id: str
    sample_spec: RoboticsKinematicsSampleSpec
    joint_values: Tuple[float, ...]
    expected_position: Tuple[float, float, float]
    expected_quaternion: Tuple[float, float, float, float]
    position_tolerance: float
    orientation_tolerance: float
    min_condition_estimate: float
    runtime_budget_us: float
    result_package_path: str
    cache_package_path: str
    scenario_package_path: str


@dataclass(frozen=True)
class RoboticsKinematicsPublicSamplePackage(_Serializable):
    sample_id: str
    title: str
    workflow_role: str
    description: str
    asset_path: str
    template_id: str
    scenario: str
    kinematics_object: RoboticsKinematicsObject
    pose_record: RoboticsKinematicsPoseRecord
    explain_report: RoboticsKinematicsExplainReport
    result_package: RoboticsKinematicsAssetPackage
    cache_package: RoboticsKinematicsAssetPackage
    scenario_package: RoboticsKinematicsAssetPackage
    diagnostics: Tuple[DiagnosticRecord, ...]


@dataclass(frozen=True)
class RoboticsKinematicsPublicSampleManifest(_Serializable):
    manifest_id: str
    stage: RoboticsKinematicsStage
    sample_id: str
    sample_name: str
    title: str
    description: str
    workflow_role: str
    scenario: str
    sample_kind: RoboticsKinematicsSampleKind
    template_id: str
    reference_profile: str
    asset_path: str
    ready_for_freeze: bool
    bridge_scope: str
    integration_targets: Tuple[str, ...]
    workspace_entry_id: str
    required_objects: Tuple[str, ...]
    kinematics_object: RoboticsKinematicsObject
    joint_parameter_table: RoboticsKinematicsJointParameterTable
    pose_record: RoboticsKinematicsPoseRecord
    explain_report: RoboticsKinematicsExplainReport
    result_package: RoboticsKinematicsAssetPackage
    cache_package: RoboticsKinematicsAssetPackage
    scenario_package: RoboticsKinematicsAssetPackage
    result_cache_scenario_package: "RoboticsKinematicsResultCacheScenarioPackage"
    diagnostics: Tuple[DiagnosticRecord, ...]
    object_type: str = "hala.robotics_kinematics_public_sample_manifest"
    schema_version: int = HALA_ROBOTICS_KINEMATICS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ROBOTICS_KINEMATICS_OBJECT_VERSION_TAG


@dataclass(frozen=True)
class RoboticsKinematicsFrozenPackageInventory(_Serializable):
    package_kind: RoboticsKinematicsPackageKind
    package_path: str
    payload_assets: Tuple[str, ...]


@dataclass(frozen=True)
class RoboticsKinematicsResultCacheScenarioPackage(_Serializable):
    sample_id: str
    sample_name: str
    template_id: str
    asset_path: str
    ready_for_freeze: bool
    bridge_scope: str
    entry_targets: Tuple[str, ...]
    result_package: RoboticsKinematicsFrozenPackageInventory
    cache_package: RoboticsKinematicsFrozenPackageInventory
    scenario_package: RoboticsKinematicsFrozenPackageInventory


@dataclass(frozen=True)
class RoboticsKinematicsWorkspaceHandoffBundle(_Serializable):
    bundle_id: str
    entry_id: str
    target: str
    route: RoboticsKinematicsWorkspaceEntryRoute
    handoff: RoboticsKinematicsWorkspaceHandoff
    manifest: RoboticsKinematicsPublicSampleManifest
    result_cache_scenario_package: RoboticsKinematicsResultCacheScenarioPackage
    diagnostics: Tuple[DiagnosticRecord, ...]
    ready_for_dispatch: bool
    object_type: str = "hala.robotics_kinematics_workspace_handoff_bundle"
    schema_version: int = HALA_ROBOTICS_KINEMATICS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ROBOTICS_KINEMATICS_OBJECT_VERSION_TAG


@dataclass(frozen=True)
class RoboticsKinematicsWorkflowEntryRequest(_Serializable):
    request_id: str
    workflow_id: str
    target: str
    sample_id: str
    sample_name: str
    entry_id: str
    route_id: str
    handoff_id: str
    required_objects: Tuple[str, ...]
    result_package_path: str
    cache_package_path: str
    scenario_package_path: str
    bridge_scope: str
    diagnostics: Tuple[DiagnosticRecord, ...]
    ready_for_dispatch: bool
    object_type: str = "hala.robotics_kinematics_workflow_entry_request"
    schema_version: int = HALA_ROBOTICS_KINEMATICS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ROBOTICS_KINEMATICS_OBJECT_VERSION_TAG


@dataclass(frozen=True)
class RoboticsKinematicsPublicSampleInventory(_Serializable):
    sample_id: str
    sample_name: str
    template_id: str
    asset_path: str
    ready_for_freeze: bool
    bridge_scope: str
    entry_targets: Tuple[str, ...]
    result_package_path: str
    result_payload_assets: Tuple[str, ...]
    cache_package_path: str
    cache_payload_assets: Tuple[str, ...]
    scenario_package_path: str
    scenario_payload_assets: Tuple[str, ...]


@dataclass(frozen=True)
class RoboticsKinematicsPublicSampleContract(_Serializable):
    sample_id: str
    sample_name: str
    title: str
    sample_kind: RoboticsKinematicsSampleKind
    workflow_role: str
    template_id: str
    reference_profile: str
    asset_path: str
    result_package_path: str
    cache_package_path: str
    scenario_package_path: str
    integration_targets: Tuple[str, ...]
    required_objects: Tuple[str, ...]
    commitment_level: RoboticsKinematicsCommitmentLevel


@dataclass(frozen=True)
class RoboticsKinematicsAssetDocument(_Serializable):
    asset_id: str
    asset_path: str


@dataclass(frozen=True)
class RoboticsKinematicsPerformanceBaseline(_Serializable):
    profile_id: str
    stage: RoboticsKinematicsStage
    hardware_lane: str
    per_case_runtime_us_budget: float
    single_pose_capture_target_us: float
    batch_forward_reference_size: int
    condition_metric_id: str
    rotation_drift_budget: float
    coverage: Tuple[str, ...]


@dataclass(frozen=True)
class RoboticsKinematicsHardwarePromotionLane(_Serializable):
    lane_id: str
    commitment_level: RoboticsKinematicsCommitmentLevel
    promotion_condition: str


@dataclass(frozen=True)
class RoboticsKinematicsHardwarePromotionProfile(_Serializable):
    profile_id: str
    stage: RoboticsKinematicsStage
    reference_lane: str
    lanes: Tuple[RoboticsKinematicsHardwarePromotionLane, ...]


@dataclass(frozen=True)
class RoboticsKinematicsBridgeExitPlan(_Serializable):
    plan_id: str
    scope: str
    references: Tuple[str, ...]
    replacement_plan: str
    exit_condition: str


@dataclass(frozen=True)
class RoboticsKinematicsResultInterpretation(_Serializable):
    condition_metric_id: str
    condition_estimate_formula: str
    condition_estimate_range: Tuple[float, float]
    condition_low_warning_threshold: float
    condition_estimate_note: str


@dataclass(frozen=True)
class RoboticsKinematicsFoundationWorkspaceEntry(_Serializable):
    entry_id: str
    foundation_packet: "RoboticsKinematicsFoundationPacket"
    route_contracts: Tuple[RoboticsKinematicsWorkspaceEntryRoute, ...]
    workspace_handoffs: Tuple[RoboticsKinematicsWorkspaceHandoff, ...]
    public_sample_contracts: Tuple[RoboticsKinematicsPublicSampleContract, ...]
    public_sample_inventory: Tuple[RoboticsKinematicsPublicSampleInventory, ...]
    public_sample_packages: Tuple[RoboticsKinematicsPublicSamplePackage, ...]
    public_sample_manifests: Tuple[RoboticsKinematicsPublicSampleManifest, ...]
    result_cache_scenario_packages: Tuple[RoboticsKinematicsResultCacheScenarioPackage, ...]
    template_assets: Tuple[RoboticsKinematicsTemplateAsset, ...]
    public_sample_assets: Tuple[str, ...]
    stage_manifest: "RoboticsKinematicsStageManifest"
    result_interpretation: RoboticsKinematicsResultInterpretation
    runtime_alignment: Tuple[str, ...]
    asset_inventory: Dict[str, Any]
    integration_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]


@dataclass(frozen=True)
class RoboticsKinematicsFoundationReadiness(_Serializable):
    current_stage: RoboticsKinematicsStage
    promotion_target: RoboticsKinematicsStage
    frozen_object_coverage_ratio: float
    workflow_coverage_ratio: float
    public_sample_contract_coverage_ratio: float
    public_sample_acceptance_pass_ratio: float
    workspace_route_coverage_ratio: float
    shared_reuse_coverage_ratio: float
    bridge_exit_coverage_ratio: float
    hardware_lane_coverage_ratio: float
    promotion_rule_coverage_ratio: float
    min_condition_estimate: float
    min_performance_score: float
    gate_statuses: Dict[str, bool]
    blocking_items: Tuple[str, ...]
    promotion_ready: bool
    diagnostics: Tuple[DiagnosticRecord, ...]


@dataclass(frozen=True)
class RoboticsKinematicsStageManifest(_Serializable):
    stage: RoboticsKinematicsStage
    direct_service_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    asset_packs: Tuple[str, ...]
    object_level: RoboticsKinematicsCommitmentLevel
    joint_parameter_table_level: RoboticsKinematicsCommitmentLevel
    pose_record_level: RoboticsKinematicsCommitmentLevel
    explain_report_level: RoboticsKinematicsCommitmentLevel
    acceptance_level: RoboticsKinematicsCommitmentLevel
    inverse_kinematics_level: RoboticsKinematicsCommitmentLevel
    avx2_batch_level: RoboticsKinematicsCommitmentLevel
    avx512_collision_level: RoboticsKinematicsCommitmentLevel
    cuda_batch_level: RoboticsKinematicsCommitmentLevel
    external_bridge_required: bool
    reference_workflow: str
    bridge_scope: str
    replacement_plan: str
    exit_condition: str


@dataclass(frozen=True)
class RoboticsKinematicsFoundationPacket(_Serializable):
    packet: str
    stage: RoboticsKinematicsStage
    version_semantics: str
    stage_manifest: RoboticsKinematicsStageManifest
    frozen_objects: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    formal_objects: Tuple[RoboticsKinematicsFormalObject, ...]
    formal_asset_packs: Tuple[RoboticsKinematicsFormalAssetPack, ...]
    workflows: Tuple[RoboticsKinematicsWorkflowContract, ...]
    acceptance_gates: Tuple[RoboticsKinematicsAcceptanceGateDefinition, ...]
    acceptance_cases: Tuple[RoboticsKinematicsAcceptanceCase, ...]
    template_assets: Tuple[RoboticsKinematicsTemplateAsset, ...]
    stage_deliverables: Tuple[RoboticsKinematicsStageDeliverable, ...]
    external_bridges: Tuple[RoboticsKinematicsExternalBridge, ...]
    promotion_rules: Tuple[RoboticsKinematicsPromotionRule, ...]
    shared_foundation_reuse_points: Tuple[RoboticsKinematicsSharedFoundationReusePoint, ...]
    public_sample_contracts: Tuple[RoboticsKinematicsPublicSampleContract, ...]
    public_sample_inventory: Tuple[RoboticsKinematicsPublicSampleInventory, ...]
    public_sample_packages: Tuple[RoboticsKinematicsPublicSamplePackage, ...]
    result_cache_scenario_packages: Tuple[RoboticsKinematicsResultCacheScenarioPackage, ...]
    workspace_entry_id: str
    route_contracts: Tuple[RoboticsKinematicsWorkspaceEntryRoute, ...]
    asset_paths: Tuple[str, ...]
    runtime_alignment: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    reference_profiles: Tuple[str, ...]
    foundation_backflow_targets: Tuple[str, ...]
    shared_foundation_alignment: Dict[str, str]
    reference_alignment: Dict[str, Any]
    external_bridge_policy: RoboticsKinematicsExternalBridgePolicy
    hardware_evaluation_lanes: Tuple[str, ...]
    result_interpretation: RoboticsKinematicsResultInterpretation
    readiness: RoboticsKinematicsFoundationReadiness
    diagnostics: Tuple[DiagnosticRecord, ...]


def _plain_value(value: Any) -> Any:
    if isinstance(value, Enum):
        return value.value
    if isinstance(value, np.ndarray):
        return value.tolist()
    if isinstance(value, np.generic):
        return value.item()
    if isinstance(value, Path):
        return str(value)
    if hasattr(value, "to_dict"):
        return value.to_dict()
    if isinstance(value, tuple):
        return [_plain_value(item) for item in value]
    if isinstance(value, list):
        return [_plain_value(item) for item in value]
    if isinstance(value, dict):
        return {key: _plain_value(item) for key, item in value.items()}
    return value


def _dataclass_to_dict(value: Any) -> Dict[str, Any]:
    return {field.name: _plain_value(getattr(value, field.name)) for field in fields(value)}


def _project_root() -> Path:
    return hala_project_root(__file__)


def _asset_root() -> Path:
    return hala_resource_root(__file__, "hala-robotics")


def _foundation_asset_path() -> Path:
    return _asset_root() / "assets" / "robotics_kinematics_foundation_freeze.json"


def _workspace_entry_asset_path() -> Path:
    return _asset_root() / "assets" / "robotics_kinematics_workspace_entry.json"


def _performance_baseline_path() -> Path:
    return _asset_root() / "performance-profiles" / "foundation_frozen_cpu_baseline.json"


@lru_cache(maxsize=1)
def _foundation_asset() -> Dict[str, Any]:
    with _foundation_asset_path().open("r", encoding="utf-8") as handle:
        return json.load(handle)


@lru_cache(maxsize=1)
def _workspace_entry_asset() -> Dict[str, Any]:
    with _workspace_entry_asset_path().open("r", encoding="utf-8") as handle:
        return json.load(handle)


@lru_cache(maxsize=1)
def _performance_baseline_asset() -> Dict[str, Any]:
    with _performance_baseline_path().open("r", encoding="utf-8") as handle:
        return json.load(handle)


def _hardware_promotion_profile_path() -> Path:
    return _asset_root() / "performance-profiles" / "hardware_promotion_evaluation.json"


@lru_cache(maxsize=1)
def _hardware_promotion_profile() -> Dict[str, Any]:
    with _hardware_promotion_profile_path().open("r", encoding="utf-8") as handle:
        return json.load(handle)


def _bridge_exit_plan_path() -> Path:
    return _asset_root() / "bridge-plans" / "external_reference_exit.json"


@lru_cache(maxsize=1)
def _bridge_exit_plan_asset() -> Dict[str, Any]:
    with _bridge_exit_plan_path().open("r", encoding="utf-8") as handle:
        return json.load(handle)


@lru_cache(maxsize=None)
def _sample_bundle_payload(sample_name: str) -> Dict[str, Any]:
    path = _asset_root() / "freeze-stage" / f"{sample_name}.json"
    with path.open("r", encoding="utf-8") as handle:
        return json.load(handle)


def _coerce_commitment(value: str | RoboticsKinematicsCommitmentLevel) -> RoboticsKinematicsCommitmentLevel:
    if isinstance(value, RoboticsKinematicsCommitmentLevel):
        return value
    return RoboticsKinematicsCommitmentLevel(str(value))


def _coerce_stage(value: str | RoboticsKinematicsStage) -> RoboticsKinematicsStage:
    if isinstance(value, RoboticsKinematicsStage):
        return value
    return RoboticsKinematicsStage(str(value))


def _coerce_dimension(value: str | RoboticsKinematicsGateDimension) -> RoboticsKinematicsGateDimension:
    if isinstance(value, RoboticsKinematicsGateDimension):
        return value
    return RoboticsKinematicsGateDimension(str(value))


def _coerce_convention(value: str | RoboticsDhConvention) -> RoboticsDhConvention:
    if isinstance(value, RoboticsDhConvention):
        return value
    return RoboticsDhConvention(str(value))


def _coerce_joint_type(value: str | RoboticsJointType) -> RoboticsJointType:
    if isinstance(value, RoboticsJointType):
        return value
    return RoboticsJointType(str(value))


def _coerce_sample_kind(value: str | RoboticsKinematicsSampleKind) -> RoboticsKinematicsSampleKind:
    if isinstance(value, RoboticsKinematicsSampleKind):
        return value
    return RoboticsKinematicsSampleKind(str(value))


def _diagnostic_info(code: str, message: str, **context: Any) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=DiagnosticSeverity.INFO, message=message, context=context)


def _diagnostic_warning(code: str, message: str, **context: Any) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=DiagnosticSeverity.WARNING, message=message, context=context)


def _dedupe_preserve(items: Sequence[str]) -> Tuple[str, ...]:
    seen = set()
    ordered = []
    for item in items:
        if item and item not in seen:
            seen.add(item)
            ordered.append(item)
    return tuple(ordered)


def _find_by_attr(items: Sequence[Any], attr: str, value: Any) -> Any | None:
    for item in items:
        if getattr(item, attr, None) == value:
            return item
    return None


def _safe_ratio(covered: int, expected: int) -> float:
    if expected <= 0:
        return 1.0
    return float(covered) / float(expected)


def _workflow_default_public_sample_id(workflow_id: str) -> str | None:
    normalized = str(workflow_id)
    if normalized not in WORKFLOW_SERVICE_IDS:
        return None
    return _WORKFLOW_DEFAULT_PUBLIC_SAMPLE_IDS.get(normalized)


def _bridge_policy_ready(policy: Mapping[str, str]) -> bool:
    return all(
        bool(str(policy.get(key, "")).strip())
        for key in (
            "ros2_scope",
            "matlab_scope",
            "isaac_sim_scope",
            "replacement_plan",
            "exit_condition",
        )
    )


def _external_bridge_ready(bridge: RoboticsKinematicsExternalBridge) -> bool:
    return bool(bridge.replacement_plan.strip()) and bool(bridge.exit_condition.strip())


def _workspace_route_ready(
    route: RoboticsKinematicsWorkspaceEntryRoute,
    integration_targets: Sequence[str],
    frozen_objects: set[str],
) -> bool:
    return (
        route.target in integration_targets
        and set(route.required_objects).issubset(frozen_objects)
        and bool(route.package_kinds)
        and bool(route.project_space_family)
        and bool(route.scheduler_lane)
    )


def _workspace_handoff_expected_diagnostic_tags() -> Tuple[str, ...]:
    return (*hala_robotics_kinematics_runtime_alignment(), "robotics.kinematics.workspace_entry_ready")


def _shared_reuse_point_ready(
    point: RoboticsKinematicsSharedFoundationReusePoint,
    workflow_ids: set[str],
    frozen_objects: set[str],
    backflow_targets: set[str],
) -> bool:
    return (
        set(point.workflow_lanes).issubset(workflow_ids)
        and set(point.required_objects).issubset(frozen_objects)
        and bool(point.writeback_target)
        and point.writeback_target in backflow_targets
    )


def _public_sample_contract_ready(
    contract: RoboticsKinematicsPublicSampleContract,
    sample_package_map: Mapping[str, RoboticsKinematicsPublicSamplePackage],
    integration_targets: set[str],
    frozen_objects: set[str],
) -> bool:
    package = sample_package_map.get(contract.sample_id)
    return (
        package is not None
        and set(contract.integration_targets).issubset(integration_targets)
        and set(contract.required_objects).issubset(frozen_objects)
        and package.result_package.package_path == contract.result_package_path
        and package.cache_package.package_path == contract.cache_package_path
        and package.scenario_package.package_path == contract.scenario_package_path
    )


def _stage_manifest_alignment(
    manifest: RoboticsKinematicsStageManifest,
    *,
    workflow_ids: set[str],
    integration_targets: set[str],
    asset_pack_ids: set[str],
    reference_profiles: Sequence[str],
    promotion_rules: Sequence[RoboticsKinematicsPromotionRule],
) -> Tuple[bool, Dict[str, Any]]:
    promotion_rule_map = {rule.capability_id: rule.current_commitment for rule in promotion_rules}
    checks = {
        "stage_matches_foundation_freeze": manifest.stage == RoboticsKinematicsStage.FOUNDATION_FREEZE,
        "direct_service_workflows_frozen": (
            set(manifest.direct_service_workflows) == set(WORKFLOW_SERVICE_IDS)
            and set(manifest.direct_service_workflows).issubset(workflow_ids)
        ),
        "integration_targets_frozen": (
            set(manifest.integration_targets) == set(PACKAGE_ENTRY_TARGETS)
            and set(manifest.integration_targets).issubset(integration_targets)
        ),
        "asset_packs_frozen": (
            set(manifest.asset_packs) == set(FOUNDATION_ASSET_PACKS)
            and set(manifest.asset_packs).issubset(asset_pack_ids)
        ),
        "formal_object_levels_public": (
            manifest.object_level == RoboticsKinematicsCommitmentLevel.PUBLIC
            and manifest.joint_parameter_table_level == RoboticsKinematicsCommitmentLevel.PUBLIC
            and manifest.pose_record_level == RoboticsKinematicsCommitmentLevel.PUBLIC
            and manifest.explain_report_level == RoboticsKinematicsCommitmentLevel.PUBLIC
            and manifest.acceptance_level == RoboticsKinematicsCommitmentLevel.PUBLIC
        ),
        "inverse_kinematics_internal": (
            manifest.inverse_kinematics_level == RoboticsKinematicsCommitmentLevel.INTERNAL
        ),
        "hardware_lanes_validation_only": (
            manifest.avx2_batch_level == RoboticsKinematicsCommitmentLevel.VALIDATION
            and manifest.avx512_collision_level == RoboticsKinematicsCommitmentLevel.VALIDATION
            and manifest.cuda_batch_level == RoboticsKinematicsCommitmentLevel.VALIDATION
        ),
        "promotion_rule_alignment": (
            promotion_rule_map.get("inverse_kinematics") == manifest.inverse_kinematics_level
            and promotion_rule_map.get("avx2_batch_forward_kinematics") == manifest.avx2_batch_level
            and promotion_rule_map.get("avx512_collision_batch") == manifest.avx512_collision_level
            and promotion_rule_map.get("cuda_perception_trajectory_batch") == manifest.cuda_batch_level
        ),
        "external_bridge_not_required": not manifest.external_bridge_required,
        "reference_workflow_known": manifest.reference_workflow in set(reference_profiles),
        "bridge_contract_complete": all(
            bool(value.strip())
            for value in (
                manifest.reference_workflow,
                manifest.bridge_scope,
                manifest.replacement_plan,
                manifest.exit_condition,
            )
        ),
    }
    return (
        all(checks.values()),
        {
            "checks": checks,
            "stage": manifest.stage.value,
            "direct_service_workflows": manifest.direct_service_workflows,
            "integration_targets": manifest.integration_targets,
            "asset_packs": manifest.asset_packs,
            "reference_workflow": manifest.reference_workflow,
        },
    )


def _rotation_to_quaternion(rotation: np.ndarray) -> Tuple[float, float, float, float]:
    matrix = np.asarray(rotation, dtype=float)
    trace = float(np.trace(matrix))
    if trace > 0.0:
        scale = math.sqrt(trace + 1.0) * 2.0
        w = 0.25 * scale
        x = (matrix[2, 1] - matrix[1, 2]) / scale
        y = (matrix[0, 2] - matrix[2, 0]) / scale
        z = (matrix[1, 0] - matrix[0, 1]) / scale
    elif matrix[0, 0] > matrix[1, 1] and matrix[0, 0] > matrix[2, 2]:
        scale = math.sqrt(1.0 + matrix[0, 0] - matrix[1, 1] - matrix[2, 2]) * 2.0
        w = (matrix[2, 1] - matrix[1, 2]) / scale
        x = 0.25 * scale
        y = (matrix[0, 1] + matrix[1, 0]) / scale
        z = (matrix[0, 2] + matrix[2, 0]) / scale
    elif matrix[1, 1] > matrix[2, 2]:
        scale = math.sqrt(1.0 + matrix[1, 1] - matrix[0, 0] - matrix[2, 2]) * 2.0
        w = (matrix[0, 2] - matrix[2, 0]) / scale
        x = (matrix[0, 1] + matrix[1, 0]) / scale
        y = 0.25 * scale
        z = (matrix[1, 2] + matrix[2, 1]) / scale
    else:
        scale = math.sqrt(1.0 + matrix[2, 2] - matrix[0, 0] - matrix[1, 1]) * 2.0
        w = (matrix[1, 0] - matrix[0, 1]) / scale
        x = (matrix[0, 2] + matrix[2, 0]) / scale
        y = (matrix[1, 2] + matrix[2, 1]) / scale
        z = 0.25 * scale
    quaternion = np.asarray((w, x, y, z), dtype=float)
    quaternion /= np.linalg.norm(quaternion)
    return tuple(float(value) for value in quaternion)


def _quaternion_error(quaternion: Sequence[float], expected: Sequence[float]) -> float:
    q0 = np.asarray(quaternion, dtype=float)
    q1 = np.asarray(expected, dtype=float)
    q0 /= np.linalg.norm(q0)
    q1 /= np.linalg.norm(q1)
    dot = float(np.clip(abs(np.dot(q0, q1)), -1.0, 1.0))
    return float(2.0 * math.acos(dot))


def _rotation_drift(rotation: np.ndarray) -> float:
    matrix = np.asarray(rotation, dtype=float)
    delta = matrix.T @ matrix - np.eye(3)
    return float(np.linalg.norm(delta, ord="fro"))


def _orientation_error_vector(target_rotation: np.ndarray, current_rotation: np.ndarray) -> np.ndarray:
    target = np.asarray(target_rotation, dtype=float)
    current = np.asarray(current_rotation, dtype=float)
    relative = target @ current.T
    trace_value = float(np.trace(relative))
    angle = float(np.arccos(np.clip((trace_value - 1.0) / 2.0, -1.0, 1.0)))
    if angle < 1.0e-8:
        return np.zeros(3, dtype=float)
    if abs(angle - math.pi) < 1.0e-6:
        basis = relative + np.eye(3, dtype=float)
        column_norms = np.linalg.norm(basis, axis=0)
        axis = basis[:, int(np.argmax(column_norms))]
        axis_norm = float(np.linalg.norm(axis))
        if axis_norm < 1.0e-12:
            return np.zeros(3, dtype=float)
        return (angle / axis_norm) * axis
    scale = angle / (2.0 * math.sin(angle))
    return scale * np.array(
        (
            relative[2, 1] - relative[1, 2],
            relative[0, 2] - relative[2, 0],
            relative[1, 0] - relative[0, 1],
        ),
        dtype=float,
    )


def _transform_is_valid(transform: np.ndarray) -> bool:
    matrix = np.asarray(transform, dtype=float)
    if matrix.shape != (4, 4) or not np.all(np.isfinite(matrix)):
        return False
    if not np.allclose(matrix[3, :], np.array((0.0, 0.0, 0.0, 1.0), dtype=float), atol=1.0e-9):
        return False
    rotation = matrix[:3, :3]
    return _rotation_drift(rotation) <= 1.0e-6 and abs(float(np.linalg.det(rotation)) - 1.0) <= 1.0e-6


def _joint_limit_margin(table: RoboticsKinematicsJointParameterTable, joint_values: Sequence[float]) -> float:
    values = tuple(float(value) for value in joint_values)
    if len(values) != table.joint_count:
        raise ValueError("joint_values size must match the joint table")
    margin = math.inf
    for value, joint in zip(values, table.joints):
        lower_margin = value - joint.lower_limit
        upper_margin = joint.upper_limit - value
        margin = min(margin, lower_margin, upper_margin)
    return float(margin)


def _validate_object_headers(schema_version: int, version_tag: str) -> None:
    if int(schema_version) != HALA_ROBOTICS_KINEMATICS_OBJECT_SCHEMA_VERSION:
        raise ValueError("schema_version does not match the frozen robotics kinematics object contract")
    if str(version_tag) != HALA_ROBOTICS_KINEMATICS_OBJECT_VERSION_TAG:
        raise ValueError("version_tag does not match the frozen robotics kinematics object contract")


def _validate_joint_table(table: RoboticsKinematicsJointParameterTable) -> None:
    _validate_object_headers(table.schema_version, table.version_tag)
    if not table.table_id:
        raise ValueError("table_id must be non-empty")
    if table.joint_count <= 0:
        raise ValueError("joint table must contain at least one joint")
    _validate_frozen_contract_members(
        "workflow_ids",
        table.workflow_ids,
        WORKFLOW_SERVICE_IDS,
    )
    if not table.asset_path or not table.asset_path.endswith("joint_parameter_table"):
        raise ValueError("joint parameter table asset_path must target the formal joint_parameter_table object")
    for joint in table.joints:
        if not joint.joint_name or not joint.link_name:
            raise ValueError("joint names and link names must be non-empty")
        if joint.upper_limit < joint.lower_limit:
            raise ValueError("upper_limit must be greater than or equal to lower_limit")
        finite_values = np.asarray(
            (
                joint.a,
                joint.alpha,
                joint.d,
                joint.theta_offset,
                joint.lower_limit,
                joint.upper_limit,
                joint.nominal_velocity,
                joint.nominal_acceleration,
            ),
            dtype=float,
        )
        if not np.all(np.isfinite(finite_values)):
            raise ValueError("joint parameter values must be finite")
        if joint.nominal_velocity <= 0.0 or joint.nominal_acceleration <= 0.0:
            raise ValueError("nominal_velocity and nominal_acceleration must be positive")


def _validate_frozen_contract_members(
    field_name: str,
    actual_values: Sequence[str],
    required_values: Sequence[str],
) -> None:
    actual = {str(value) for value in actual_values}
    missing = tuple(value for value in required_values if value not in actual)
    if missing:
        raise ValueError(
            f"{field_name} must include the foundation-freeze contract values: {', '.join(missing)}"
        )


def _validate_object(object_handle: RoboticsKinematicsObject) -> None:
    _validate_object_headers(object_handle.schema_version, object_handle.version_tag)
    if not object_handle.object_id or not object_handle.robot_name:
        raise ValueError("object_id and robot_name must be non-empty")
    if not object_handle.base_frame or not object_handle.tool_frame:
        raise ValueError("base_frame and tool_frame must be non-empty")
    if (
        not object_handle.asset_path
        or not object_handle.asset_path.endswith("kinematics_object")
    ):
        raise ValueError(
            "kinematics object asset_path must target the formal kinematics_object object"
        )
    if len(object_handle.home_values) != object_handle.joint_parameter_table.joint_count:
        raise ValueError("home_values size must match the joint table")
    _validate_joint_table(object_handle.joint_parameter_table)
    for home_value, joint in zip(object_handle.home_values, object_handle.joint_parameter_table.joints):
        if home_value < joint.lower_limit or home_value > joint.upper_limit:
            raise ValueError("home_values must stay inside the joint limits")
    _validate_frozen_contract_members(
        "workflow_ids",
        object_handle.workflow_ids,
        WORKFLOW_SERVICE_IDS,
    )
    _validate_frozen_contract_members(
        "integration_targets",
        object_handle.integration_targets,
        PACKAGE_ENTRY_TARGETS,
    )
    _validate_frozen_contract_members(
        "asset_targets",
        object_handle.asset_targets,
        ASSET_TARGETS,
    )


def _validate_pose_record(record: RoboticsKinematicsPoseRecord) -> None:
    _validate_object_headers(record.schema_version, record.version_tag)
    if not record.record_id or not record.robot_name:
        raise ValueError("record_id and robot_name must be non-empty")
    if not record.frame_from or not record.frame_to:
        raise ValueError("frame_from and frame_to must be non-empty")
    if not record.asset_path or not record.asset_path.endswith("pose_record"):
        raise ValueError("pose record asset_path must target the formal pose_record object")
    if record.capture_time_us <= 0:
        raise ValueError("capture_time_us must be positive")
    if not record.joint_values:
        raise ValueError("joint_values must be non-empty")
    if not np.all(np.isfinite(np.asarray(record.joint_values, dtype=float))):
        raise ValueError("joint_values must be finite")
    if not _transform_is_valid(record.transform_matrix):
        raise ValueError("transform_matrix must be a valid homogeneous transform")

    position = np.asarray(record.position, dtype=float)
    if position.shape != (3,) or not np.all(np.isfinite(position)):
        raise ValueError("position must contain three finite values")
    transform_position = np.asarray(record.transform_matrix, dtype=float)[:3, 3]
    if not np.allclose(position, transform_position, atol=1.0e-9):
        raise ValueError("position must match the translation encoded in transform_matrix")

    quaternion = np.asarray(record.quaternion, dtype=float)
    if quaternion.shape != (4,) or not np.all(np.isfinite(quaternion)):
        raise ValueError("quaternion must contain four finite values")
    quaternion_norm = float(np.linalg.norm(quaternion))
    if not math.isclose(quaternion_norm, 1.0, rel_tol=0.0, abs_tol=1.0e-6):
        raise ValueError("quaternion must be normalized")

    expected_position_norm = float(np.linalg.norm(position))
    if not math.isclose(record.position_norm, expected_position_norm, rel_tol=0.0, abs_tol=1.0e-9):
        raise ValueError("position_norm must match the pose translation norm")
    expected_orientation_angle = float(2.0 * math.acos(max(-1.0, min(1.0, quaternion[0]))))
    if not math.isclose(record.orientation_angle, expected_orientation_angle, rel_tol=0.0, abs_tol=1.0e-9):
        raise ValueError("orientation_angle must match the encoded quaternion")

    scalar_metrics = np.asarray(
        (record.min_limit_margin, record.condition_estimate, float(record.capture_time_us)),
        dtype=float,
    )
    if not np.all(np.isfinite(scalar_metrics)):
        raise ValueError("pose record scalar metrics must be finite")
    if record.min_limit_margin < 0.0:
        raise ValueError("min_limit_margin must be non-negative")
    if record.condition_estimate < 0.0:
        raise ValueError("condition_estimate must be non-negative")
    if any(not isinstance(tag, str) or not tag for tag in record.diagnostic_tags):
        raise ValueError("diagnostic_tags must contain non-empty strings")


def _validate_explain_report(report: RoboticsKinematicsExplainReport) -> None:
    _validate_object_headers(report.schema_version, report.version_tag)
    if not report.report_id or not report.object_id or not report.template_id:
        raise ValueError("report_id, object_id, and template_id must be non-empty")
    if report.stage != RoboticsKinematicsStage.FOUNDATION_FREEZE:
        raise ValueError("explain report stage must match the foundation-freeze contract")
    if not report.asset_path or not report.asset_path.endswith("explain_report"):
        raise ValueError("explain report asset_path must target the formal explain_report object")
    if not report.summary or not report.bridge_scope or not report.replacement_plan or not report.exit_condition:
        raise ValueError("report summary and bridge policy fields must be non-empty")

    score_values = np.asarray(
        (
            report.functionality_score,
            report.functionality_threshold,
            report.numerical_stability_score,
            report.numerical_stability_threshold,
            report.condition_score,
            report.condition_threshold,
            report.performance_score,
            report.performance_threshold,
        ),
        dtype=float,
    )
    if not np.all(np.isfinite(score_values)):
        raise ValueError("report scores and thresholds must be finite")
    bounded_scores = (
        report.functionality_score,
        report.functionality_threshold,
        report.numerical_stability_score,
        report.numerical_stability_threshold,
        report.condition_score,
        report.performance_score,
        report.performance_threshold,
    )
    if any(score < 0.0 or score > 1.0 for score in bounded_scores):
        raise ValueError("report bounded scores must stay inside [0, 1]")
    if report.condition_threshold < 0.0:
        raise ValueError("condition_threshold must be non-negative")
    expected_level = (
        RoboticsKinematicsCommitmentLevel.PUBLIC
        if report.ready_for_freeze
        else RoboticsKinematicsCommitmentLevel.VALIDATION
    )
    if report.public_contract_level != expected_level:
        raise ValueError("public_contract_level must match ready_for_freeze")
    if any(not isinstance(tag, str) or not tag for tag in report.diagnostic_tags):
        raise ValueError("diagnostic_tags must contain non-empty strings")
    if hala_robotics_kinematics_template_asset_find(report.template_id) is None:
        raise ValueError("template_id must resolve to a frozen template asset")


def _parameter_from_joint(
    joint: RoboticsKinematicsJointSpec,
    convention: RoboticsDhConvention,
) -> DHParameter | ModifiedDHParameter:
    parameter_cls = DHParameter if convention == RoboticsDhConvention.STANDARD else ModifiedDHParameter
    return parameter_cls(
        a=joint.a,
        alpha=joint.alpha,
        d=joint.d,
        theta_offset=joint.theta_offset,
        joint_type=joint.joint_type.value,
    )


def _forward_kinematic_state(
    object_handle: RoboticsKinematicsObject,
    joint_values: Sequence[float],
) -> tuple[np.ndarray, tuple[np.ndarray, ...], tuple[np.ndarray, ...]]:
    _validate_object(object_handle)
    values = tuple(float(value) for value in joint_values)
    if len(values) != object_handle.joint_parameter_table.joint_count:
        raise ValueError("joint_values size must match the joint table")
    if not np.all(np.isfinite(np.asarray(values, dtype=float))):
        raise ValueError("joint_values must be finite")
    transform = np.eye(4, dtype=float)
    origins = []
    z_axes = []
    for joint, value in zip(object_handle.joint_parameter_table.joints, values):
        if joint.joint_type == RoboticsJointType.REVOLUTE:
            theta = value + joint.theta_offset
            d_value = joint.d
        else:
            theta = joint.theta_offset
            d_value = joint.d + value

        if object_handle.joint_parameter_table.convention == RoboticsDhConvention.STANDARD:
            axis_frame = transform
            joint_transform = _parameter_from_joint(joint, RoboticsDhConvention.STANDARD).transform(value)
        else:
            cos_alpha = math.cos(joint.alpha)
            sin_alpha = math.sin(joint.alpha)
            cos_theta = math.cos(theta)
            sin_theta = math.sin(theta)
            pre_transform = np.array(
                (
                    (1.0, 0.0, 0.0, joint.a),
                    (0.0, cos_alpha, -sin_alpha, 0.0),
                    (0.0, sin_alpha, cos_alpha, 0.0),
                    (0.0, 0.0, 0.0, 1.0),
                ),
                dtype=float,
            )
            variable_transform = np.array(
                (
                    (cos_theta, -sin_theta, 0.0, 0.0),
                    (sin_theta, cos_theta, 0.0, 0.0),
                    (0.0, 0.0, 1.0, d_value),
                    (0.0, 0.0, 0.0, 1.0),
                ),
                dtype=float,
            )
            axis_frame = transform @ pre_transform
            joint_transform = pre_transform @ variable_transform

        origins.append(np.array(axis_frame[:3, 3], dtype=float, copy=True))
        z_axes.append(np.array(axis_frame[:3, 2], dtype=float, copy=True))
        transform = transform @ joint_transform
    return transform, tuple(origins), tuple(z_axes)


def _geometric_jacobian_from_state(
    table: RoboticsKinematicsJointParameterTable,
    end_position: np.ndarray,
    origins: Sequence[np.ndarray],
    z_axes: Sequence[np.ndarray],
) -> np.ndarray:
    columns = []
    for joint, origin, z_axis in zip(table.joints, origins, z_axes):
        axis = np.asarray(z_axis, dtype=float)
        if joint.joint_type == RoboticsJointType.REVOLUTE:
            linear = np.cross(axis, np.asarray(end_position, dtype=float) - np.asarray(origin, dtype=float))
            angular = axis
        else:
            linear = axis
            angular = np.zeros(3, dtype=float)
        columns.append(np.concatenate((linear, angular)))
    if not columns:
        return np.zeros((6, 0), dtype=float)
    return np.column_stack(columns)


def _condition_estimate_from_state(
    table: RoboticsKinematicsJointParameterTable,
    end_position: np.ndarray,
    origins: Sequence[np.ndarray],
    z_axes: Sequence[np.ndarray],
) -> float:
    jacobian = _geometric_jacobian_from_state(table, end_position, origins, z_axes)
    if jacobian.size == 0:
        return 0.0
    singular_values = np.linalg.svd(jacobian, compute_uv=False)
    if singular_values.size == 0:
        return 0.0
    tolerance = max(float(singular_values[0]) * 1.0e-12, 1.0e-12)
    nonzero = singular_values[singular_values > tolerance]
    if nonzero.size == 0:
        return 0.0
    return float(np.clip(nonzero[-1] / nonzero[0], 0.0, 1.0))


def _sample_bundle_from_payload(payload: Mapping[str, Any]) -> RoboticsKinematicsSampleBundle:
    joints = tuple(
        RoboticsKinematicsJointSpec(
            a=float(item["a"]),
            alpha=float(item["alpha"]),
            d=float(item["d"]),
            theta_offset=float(item.get("theta_offset", 0.0)),
            lower_limit=float(item["lower_limit"]),
            upper_limit=float(item["upper_limit"]),
            nominal_velocity=float(item["nominal_velocity"]),
            nominal_acceleration=float(item["nominal_acceleration"]),
            joint_name=str(item["joint_name"]),
            link_name=str(item["link_name"]),
            joint_type=_coerce_joint_type(item["joint_type"]),
        )
        for item in payload.get("joints", ())
    )
    sample_spec = RoboticsKinematicsSampleSpec(
        object_id=str(payload["object_id"]),
        robot_name=str(payload["robot_name"]),
        base_frame=str(payload["base_frame"]),
        tool_frame=str(payload["tool_frame"]),
        convention=_coerce_convention(payload["convention"]),
        joints=joints,
        home_values=tuple(float(value) for value in payload.get("home_values", ())),
        workflow_ids=tuple(str(item) for item in payload.get("workflow_ids", WORKFLOW_SERVICE_IDS)),
        integration_targets=tuple(str(item) for item in payload.get("integration_targets", PACKAGE_ENTRY_TARGETS)),
        asset_targets=tuple(str(item) for item in payload.get("asset_targets", ASSET_TARGETS)),
        sample_kind=_coerce_sample_kind(payload["sample_kind"]),
        template_id=str(payload["template_id"]),
        asset_path=str(payload["asset_path"]),
    )
    package_paths = dict(payload.get("package_paths", {}))
    return RoboticsKinematicsSampleBundle(
        sample_name=str(payload["sample_name"]),
        title=str(payload["title"]),
        description=str(payload["description"]),
        sample_kind=_coerce_sample_kind(payload["sample_kind"]),
        workflow_role=str(payload["workflow_role"]),
        reference_profile=str(payload["reference_profile"]),
        template_id=str(payload["template_id"]),
        sample_spec=sample_spec,
        joint_values=tuple(float(value) for value in payload.get("joint_values", ())),
        expected_position=tuple(float(value) for value in payload.get("expected_position", (0.0, 0.0, 0.0))),
        expected_quaternion=tuple(float(value) for value in payload.get("expected_quaternion", (1.0, 0.0, 0.0, 0.0))),
        position_tolerance=float(payload["position_tolerance"]),
        orientation_tolerance=float(payload["orientation_tolerance"]),
        min_condition_estimate=float(payload["min_condition_estimate"]),
        runtime_budget_us=float(payload["runtime_budget_us"]),
        result_package_path=str(package_paths.get("result", "")),
        cache_package_path=str(package_paths.get("cache", "")),
        scenario_package_path=str(package_paths.get("scenario", "")),
    )


def hala_robotics_kinematics_joint_parameter_table_create(
    table_id: str,
    joints: Sequence[RoboticsKinematicsJointSpec],
    convention: RoboticsDhConvention | str = RoboticsDhConvention.STANDARD,
    *,
    workflow_ids: Sequence[str] = WORKFLOW_SERVICE_IDS,
    asset_path: str = "planning_and_perception_cache_package/joint_parameter_table",
) -> RoboticsKinematicsJointParameterTable:
    table = RoboticsKinematicsJointParameterTable(
        table_id=str(table_id),
        convention=_coerce_convention(convention),
        joints=tuple(joints),
        workflow_ids=tuple(str(item) for item in workflow_ids),
        asset_path=str(asset_path),
    )
    _validate_joint_table(table)
    return table


def hala_robotics_kinematics_object_create(
    object_id: str,
    robot_name: str,
    base_frame: str,
    tool_frame: str,
    joint_parameter_table: RoboticsKinematicsJointParameterTable,
    home_values: Sequence[float],
    *,
    workflow_ids: Sequence[str] = WORKFLOW_SERVICE_IDS,
    integration_targets: Sequence[str] = PACKAGE_ENTRY_TARGETS,
    asset_targets: Sequence[str] = ASSET_TARGETS,
    asset_path: str | None = None,
) -> RoboticsKinematicsObject:
    object_handle = RoboticsKinematicsObject(
        object_id=str(object_id),
        robot_name=str(robot_name),
        base_frame=str(base_frame),
        tool_frame=str(tool_frame),
        joint_parameter_table=joint_parameter_table,
        home_values=tuple(float(value) for value in home_values),
        workflow_ids=tuple(str(item) for item in workflow_ids),
        integration_targets=tuple(str(item) for item in integration_targets),
        asset_targets=tuple(str(item) for item in asset_targets),
        asset_path=(
            str(asset_path)
            if asset_path is not None
            else f"robot_and_task_result_object_package/{object_id}/kinematics_object"
        ),
    )
    _validate_object(object_handle)
    return object_handle


def _object_from_sample_bundle(bundle: RoboticsKinematicsSampleBundle) -> RoboticsKinematicsObject:
    table = hala_robotics_kinematics_joint_parameter_table_create(
        bundle.sample_name,
        bundle.sample_spec.joints,
        bundle.sample_spec.convention,
        workflow_ids=bundle.sample_spec.workflow_ids,
        asset_path=f"planning_and_perception_cache_package/{bundle.sample_name}/joint_parameter_table",
    )
    return hala_robotics_kinematics_object_create(
        bundle.sample_spec.object_id,
        bundle.sample_spec.robot_name,
        bundle.sample_spec.base_frame,
        bundle.sample_spec.tool_frame,
        table,
        bundle.sample_spec.home_values,
        workflow_ids=bundle.sample_spec.workflow_ids,
        integration_targets=bundle.sample_spec.integration_targets,
        asset_targets=bundle.sample_spec.asset_targets,
    )


def hala_robotics_kinematics_object_validate(object_handle: RoboticsKinematicsObject) -> bool:
    try:
        _validate_object(object_handle)
    except (TypeError, ValueError):
        return False
    return True


def hala_robotics_kinematics_joint_parameter_table_validate(
    table: RoboticsKinematicsJointParameterTable,
) -> bool:
    try:
        _validate_joint_table(table)
    except (TypeError, ValueError):
        return False
    return True


def hala_robotics_kinematics_pose_record_validate(
    record: RoboticsKinematicsPoseRecord,
) -> bool:
    try:
        _validate_pose_record(record)
    except (TypeError, ValueError):
        return False
    return True


def hala_robotics_kinematics_explain_report_validate(
    report: RoboticsKinematicsExplainReport,
) -> bool:
    try:
        _validate_explain_report(report)
    except (TypeError, ValueError):
        return False
    return True


def hala_robotics_kinematics_acceptance_gate_default() -> RoboticsKinematicsAcceptanceGate:
    return RoboticsKinematicsAcceptanceGate()


@lru_cache(maxsize=1)
def hala_robotics_kinematics_stage_manifest() -> RoboticsKinematicsStageManifest:
    asset = _foundation_asset()
    configured = asset.get("stage_manifest", {})
    return RoboticsKinematicsStageManifest(
        stage=_coerce_stage(
            configured.get(
                "stage",
                asset.get("stage", RoboticsKinematicsStage.FOUNDATION_FREEZE.value),
            )
        ),
        direct_service_workflows=tuple(
            str(item) for item in configured.get("direct_service_workflows", WORKFLOW_SERVICE_IDS)
        ),
        integration_targets=tuple(
            str(item) for item in configured.get("integration_targets", PACKAGE_ENTRY_TARGETS)
        ),
        asset_packs=tuple(
            str(item) for item in configured.get("asset_packs", FOUNDATION_ASSET_PACKS)
        ),
        object_level=_coerce_commitment(
            configured.get("object_level", RoboticsKinematicsCommitmentLevel.PUBLIC.value)
        ),
        joint_parameter_table_level=_coerce_commitment(
            configured.get(
                "joint_parameter_table_level",
                RoboticsKinematicsCommitmentLevel.PUBLIC.value,
            )
        ),
        pose_record_level=_coerce_commitment(
            configured.get("pose_record_level", RoboticsKinematicsCommitmentLevel.PUBLIC.value)
        ),
        explain_report_level=_coerce_commitment(
            configured.get(
                "explain_report_level",
                RoboticsKinematicsCommitmentLevel.PUBLIC.value,
            )
        ),
        acceptance_level=_coerce_commitment(
            configured.get("acceptance_level", RoboticsKinematicsCommitmentLevel.PUBLIC.value)
        ),
        inverse_kinematics_level=_coerce_commitment(
            configured.get(
                "inverse_kinematics_level",
                RoboticsKinematicsCommitmentLevel.INTERNAL.value,
            )
        ),
        avx2_batch_level=_coerce_commitment(
            configured.get("avx2_batch_level", RoboticsKinematicsCommitmentLevel.VALIDATION.value)
        ),
        avx512_collision_level=_coerce_commitment(
            configured.get(
                "avx512_collision_level",
                RoboticsKinematicsCommitmentLevel.VALIDATION.value,
            )
        ),
        cuda_batch_level=_coerce_commitment(
            configured.get("cuda_batch_level", RoboticsKinematicsCommitmentLevel.VALIDATION.value)
        ),
        external_bridge_required=bool(configured.get("external_bridge_required", False)),
        reference_workflow=str(configured.get("reference_workflow", REFERENCE_WORKFLOW_ID)),
        bridge_scope=str(configured.get("bridge_scope", REFERENCE_SCOPE)),
        replacement_plan=str(configured.get("replacement_plan", REFERENCE_REPLACEMENT)),
        exit_condition=str(configured.get("exit_condition", REFERENCE_EXIT_CONDITION)),
    )


@lru_cache(maxsize=1)
def hala_robotics_kinematics_frozen_object_ids() -> Tuple[str, ...]:
    asset = _foundation_asset()
    configured = tuple(str(item) for item in asset.get("frozen_objects", ()))
    if configured:
        return configured
    return tuple(item.object_id for item in hala_robotics_kinematics_formal_objects())


@lru_cache(maxsize=1)
def hala_robotics_kinematics_public_capability_ids() -> Tuple[str, ...]:
    asset = _foundation_asset()
    configured = tuple(str(item) for item in asset.get("public_capabilities", ()))
    if configured:
        return configured
    return tuple(PUBLIC_CAPABILITIES)


@lru_cache(maxsize=1)
def hala_robotics_kinematics_internal_validation_capability_ids() -> Tuple[str, ...]:
    asset = _foundation_asset()
    configured = tuple(
        str(item) for item in asset.get("internal_validation_only_capabilities", ())
    )
    if configured:
        return configured
    return tuple(INTERNAL_VALIDATION_CAPABILITIES)


@lru_cache(maxsize=1)
def hala_robotics_kinematics_frozen_object_id_entries(
) -> Tuple[RoboticsKinematicsFrozenObjectIdEntry, ...]:
    return tuple(
        RoboticsKinematicsFrozenObjectIdEntry(value=object_id)
        for object_id in hala_robotics_kinematics_frozen_object_ids()
    )


@lru_cache(maxsize=1)
def hala_robotics_kinematics_public_capability_id_entries(
) -> Tuple[RoboticsKinematicsPublicCapabilityIdEntry, ...]:
    return tuple(
        RoboticsKinematicsPublicCapabilityIdEntry(value=capability_id)
        for capability_id in hala_robotics_kinematics_public_capability_ids()
    )


@lru_cache(maxsize=1)
def hala_robotics_kinematics_internal_validation_capability_id_entries(
) -> Tuple[RoboticsKinematicsInternalValidationCapabilityIdEntry, ...]:
    return tuple(
        RoboticsKinematicsInternalValidationCapabilityIdEntry(value=capability_id)
        for capability_id in hala_robotics_kinematics_internal_validation_capability_ids()
    )


@lru_cache(maxsize=1)
def hala_robotics_kinematics_capability_contracts(
) -> Tuple[RoboticsKinematicsCapabilityContract, ...]:
    public_capabilities = hala_robotics_kinematics_public_capability_ids()
    validation_capabilities = hala_robotics_kinematics_internal_validation_capability_ids()
    promotion_rule_map = {
        rule.capability_id: rule for rule in hala_robotics_kinematics_promotion_rules()
    }
    ordered_capabilities = _dedupe_preserve(
        (
            *public_capabilities,
            *validation_capabilities,
            *(rule.capability_id for rule in promotion_rule_map.values()),
        )
    )
    current_stage = hala_robotics_kinematics_stage_manifest().stage
    public_capability_set = set(public_capabilities)
    validation_capability_set = set(validation_capabilities)
    contracts = []
    for capability_id in ordered_capabilities:
        promotion_rule = promotion_rule_map.get(capability_id)
        if capability_id in public_capability_set:
            commitment_level = RoboticsKinematicsCommitmentLevel.PUBLIC
        elif capability_id in validation_capability_set:
            commitment_level = RoboticsKinematicsCommitmentLevel.VALIDATION
        elif promotion_rule is not None:
            commitment_level = promotion_rule.current_commitment
        else:
            commitment_level = RoboticsKinematicsCommitmentLevel.INTERNAL
        contracts.append(
            RoboticsKinematicsCapabilityContract(
                capability_id=capability_id,
                commitment_level=commitment_level,
                public_contract=commitment_level == RoboticsKinematicsCommitmentLevel.PUBLIC,
                internal_only=commitment_level == RoboticsKinematicsCommitmentLevel.INTERNAL,
                validation_only=commitment_level == RoboticsKinematicsCommitmentLevel.VALIDATION,
                current_stage=current_stage,
                promotion_target_stage=(
                    promotion_rule.target_stage if promotion_rule is not None else None
                ),
                promotion_target_commitment=(
                    promotion_rule.target_commitment if promotion_rule is not None else None
                ),
                promotion_condition=promotion_rule.condition if promotion_rule is not None else "",
            )
        )
    return tuple(contracts)


def hala_robotics_kinematics_capability_contract_count() -> int:
    return len(hala_robotics_kinematics_capability_contracts())


def hala_robotics_kinematics_capability_contract_at(
    index: int,
) -> RoboticsKinematicsCapabilityContract | None:
    normalized_index = int(index)
    contracts = hala_robotics_kinematics_capability_contracts()
    if normalized_index < 0 or normalized_index >= len(contracts):
        return None
    return contracts[normalized_index]


def hala_robotics_kinematics_capability_contract_find(
    capability_id: str,
) -> RoboticsKinematicsCapabilityContract | None:
    return _find_by_attr(
        hala_robotics_kinematics_capability_contracts(),
        "capability_id",
        capability_id,
    )


def hala_robotics_kinematics_capability_contract(
    capability_id: str,
) -> RoboticsKinematicsCapabilityContract | None:
    return hala_robotics_kinematics_capability_contract_find(capability_id)


@lru_cache(maxsize=1)
def hala_robotics_kinematics_runtime_alignment() -> Tuple[str, ...]:
    asset = _foundation_asset()
    configured = tuple(str(item) for item in asset.get("runtime_alignment", ()))
    if configured:
        return configured
    return tuple(RUNTIME_ALIGNMENT)


def hala_robotics_kinematics_runtime_alignment_count() -> int:
    return len(hala_robotics_kinematics_runtime_alignment())


def hala_robotics_kinematics_runtime_alignment_at(index: int) -> str | None:
    alignment = hala_robotics_kinematics_runtime_alignment()
    if index < 0 or index >= len(alignment):
        return None
    return alignment[index]


def hala_robotics_kinematics_runtime_alignment_find(value: str) -> str | None:
    normalized_value = str(value)
    for alignment_value in hala_robotics_kinematics_runtime_alignment():
        if alignment_value == normalized_value:
            return alignment_value
    return None


@lru_cache(maxsize=1)
def hala_robotics_kinematics_runtime_alignment_entries(
) -> Tuple[RoboticsKinematicsRuntimeAlignmentEntry, ...]:
    return tuple(
        RoboticsKinematicsRuntimeAlignmentEntry(value=value)
        for value in hala_robotics_kinematics_runtime_alignment()
    )


@lru_cache(maxsize=1)
def hala_robotics_kinematics_integration_targets() -> Tuple[str, ...]:
    asset = _foundation_asset()
    configured = tuple(str(item) for item in asset.get("integration_targets", ()))
    if configured:
        return configured
    return hala_robotics_kinematics_stage_manifest().integration_targets


def hala_robotics_kinematics_integration_target_count() -> int:
    return len(hala_robotics_kinematics_integration_targets())


def hala_robotics_kinematics_integration_target_at(index: int) -> str | None:
    integration_targets = hala_robotics_kinematics_integration_targets()
    normalized_index = int(index)
    if normalized_index < 0 or normalized_index >= len(integration_targets):
        return None
    return integration_targets[normalized_index]


def hala_robotics_kinematics_integration_target_find(target: str) -> str | None:
    normalized_target = str(target)
    for integration_target in hala_robotics_kinematics_integration_targets():
        if integration_target == normalized_target:
            return integration_target
    return None


def hala_robotics_kinematics_integration_target(target: str) -> str | None:
    return hala_robotics_kinematics_integration_target_find(target)


@lru_cache(maxsize=1)
def hala_robotics_kinematics_integration_target_entries(
) -> Tuple[RoboticsKinematicsIntegrationTargetEntry, ...]:
    return tuple(
        RoboticsKinematicsIntegrationTargetEntry(value=integration_target)
        for integration_target in hala_robotics_kinematics_integration_targets()
    )


@lru_cache(maxsize=1)
def hala_robotics_kinematics_reference_profiles() -> Tuple[str, ...]:
    asset = _foundation_asset()
    configured = tuple(str(item) for item in asset.get("reference_profiles", ()))
    if configured:
        return configured
    return tuple(REFERENCE_PROFILES)


def hala_robotics_kinematics_reference_profile_count() -> int:
    return len(hala_robotics_kinematics_reference_profiles())


def hala_robotics_kinematics_reference_profile_at(index: int) -> str | None:
    reference_profiles = hala_robotics_kinematics_reference_profiles()
    normalized_index = int(index)
    if normalized_index < 0 or normalized_index >= len(reference_profiles):
        return None
    return reference_profiles[normalized_index]


def hala_robotics_kinematics_reference_profile_find(reference_profile: str) -> str | None:
    normalized_profile = str(reference_profile)
    for profile in hala_robotics_kinematics_reference_profiles():
        if profile == normalized_profile:
            return profile
    return None


def hala_robotics_kinematics_reference_profile(reference_profile: str) -> str | None:
    return hala_robotics_kinematics_reference_profile_find(reference_profile)


@lru_cache(maxsize=1)
def hala_robotics_kinematics_reference_profile_entries(
) -> Tuple[RoboticsKinematicsReferenceProfileEntry, ...]:
    return tuple(
        RoboticsKinematicsReferenceProfileEntry(value=profile)
        for profile in hala_robotics_kinematics_reference_profiles()
    )


@lru_cache(maxsize=1)
def hala_robotics_kinematics_asset_paths() -> Tuple[str, ...]:
    asset = _foundation_asset()
    configured = tuple(str(item) for item in asset.get("asset_paths", ()))
    if configured:
        return configured
    return _dedupe_preserve(
        (
            "rsrc/hala-robotics/assets/robotics_kinematics_foundation_freeze.json",
            "rsrc/hala-robotics/assets/robotics_kinematics_workspace_entry.json",
            *(case.asset_path for case in hala_robotics_kinematics_acceptance_cases()),
            *(asset_path.asset_path for asset_path in hala_robotics_kinematics_template_assets()),
        )
    )


def hala_robotics_kinematics_asset_path_count() -> int:
    return len(hala_robotics_kinematics_asset_paths())


def hala_robotics_kinematics_asset_path_at(index: int) -> str | None:
    asset_paths = hala_robotics_kinematics_asset_paths()
    normalized_index = int(index)
    if normalized_index < 0 or normalized_index >= len(asset_paths):
        return None
    return asset_paths[normalized_index]


def hala_robotics_kinematics_asset_path_find(asset_path: str) -> str | None:
    normalized_asset_path = str(asset_path)
    for path in hala_robotics_kinematics_asset_paths():
        if path == normalized_asset_path:
            return path
    return None


def hala_robotics_kinematics_asset_path(asset_path: str) -> str | None:
    return hala_robotics_kinematics_asset_path_find(asset_path)


@lru_cache(maxsize=1)
def hala_robotics_kinematics_asset_path_entries(
) -> Tuple[RoboticsKinematicsAssetPathEntry, ...]:
    return tuple(
        RoboticsKinematicsAssetPathEntry(value=asset_path)
        for asset_path in hala_robotics_kinematics_asset_paths()
    )


@lru_cache(maxsize=1)
def hala_robotics_kinematics_workspace_entry_id() -> str:
    asset = _foundation_asset()
    return str(asset.get("workspace_entry_id", WORKSPACE_ENTRY_ID))


@lru_cache(maxsize=1)
def hala_robotics_kinematics_asset_documents() -> Tuple[RoboticsKinematicsAssetDocument, ...]:
    return (
        RoboticsKinematicsAssetDocument(
            asset_id="foundation_packet",
            asset_path="rsrc/hala-robotics/assets/robotics_kinematics_foundation_freeze.json",
        ),
        RoboticsKinematicsAssetDocument(
            asset_id="workspace_entry",
            asset_path="rsrc/hala-robotics/assets/robotics_kinematics_workspace_entry.json",
        ),
        RoboticsKinematicsAssetDocument(
            asset_id="sample_teaching",
            asset_path="rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json",
        ),
        RoboticsKinematicsAssetDocument(
            asset_id="sample_planning_control",
            asset_path="rsrc/hala-robotics/freeze-stage/dynamics_replay_3r.json",
        ),
        RoboticsKinematicsAssetDocument(
            asset_id="sample_sensor_loading",
            asset_path="rsrc/hala-robotics/freeze-stage/sensor_mount_rp.json",
        ),
        RoboticsKinematicsAssetDocument(
            asset_id="template_teaching",
            asset_path="rsrc/hala-robotics/templates/robotics_kinematics_teaching_template.json",
        ),
        RoboticsKinematicsAssetDocument(
            asset_id="template_sensor_loading",
            asset_path="rsrc/hala-robotics/templates/robotics_kinematics_sensor_loading_template.json",
        ),
        RoboticsKinematicsAssetDocument(
            asset_id="template_planning_control",
            asset_path="rsrc/hala-robotics/templates/robotics_kinematics_dynamics_replay_template.json",
        ),
        RoboticsKinematicsAssetDocument(
            asset_id="performance_baseline",
            asset_path="rsrc/hala-robotics/performance-profiles/foundation_frozen_cpu_baseline.json",
        ),
        RoboticsKinematicsAssetDocument(
            asset_id="hardware_promotion",
            asset_path="rsrc/hala-robotics/performance-profiles/hardware_promotion_evaluation.json",
        ),
        RoboticsKinematicsAssetDocument(
            asset_id="external_bridge_exit",
            asset_path="rsrc/hala-robotics/bridge-plans/external_reference_exit.json",
        ),
    )


def hala_robotics_kinematics_asset_document_count() -> int:
    return len(hala_robotics_kinematics_asset_documents())


def hala_robotics_kinematics_asset_document_at(
    index: int,
) -> RoboticsKinematicsAssetDocument | None:
    asset_documents = hala_robotics_kinematics_asset_documents()
    normalized_index = int(index)
    if normalized_index < 0 or normalized_index >= len(asset_documents):
        return None
    return asset_documents[normalized_index]


def hala_robotics_kinematics_asset_document_find(
    asset_id: str,
) -> RoboticsKinematicsAssetDocument | None:
    normalized_asset_id = _ASSET_DOCUMENT_ID_ALIASES.get(str(asset_id), str(asset_id))
    return _find_by_attr(hala_robotics_kinematics_asset_documents(), "asset_id", normalized_asset_id)


def hala_robotics_kinematics_asset_document(
    asset_id: str,
) -> RoboticsKinematicsAssetDocument | None:
    return hala_robotics_kinematics_asset_document_find(asset_id)


def hala_robotics_kinematics_asset_document_read(asset_id: str) -> str:
    asset_document = hala_robotics_kinematics_asset_document_find(asset_id)
    if asset_document is None:
        raise KeyError(f"unknown robotics kinematics asset document: {asset_id}")
    return (_project_root() / asset_document.asset_path).read_text(encoding="utf-8")


def hala_robotics_kinematics_diagnostic_tag(diagnostic_bit: int) -> str | None:
    return _DIAGNOSTIC_TAGS_BY_BIT.get(int(diagnostic_bit))


@lru_cache(maxsize=1)
def hala_robotics_kinematics_foundation_json() -> str:
    return hala_robotics_kinematics_asset_document_read("foundation_packet")


@lru_cache(maxsize=1)
def hala_robotics_kinematics_workspace_entry_json() -> str:
    return hala_robotics_kinematics_asset_document_read("workspace_entry")


@lru_cache(maxsize=1)
def hala_robotics_kinematics_foundation_manifest_json() -> str:
    return json.dumps(hala_robotics_kinematics_foundation_manifest(), indent=2, sort_keys=True)


def hala_robotics_kinematics_formal_objects() -> Tuple[RoboticsKinematicsFormalObject, ...]:
    asset = _foundation_asset()
    return tuple(
        RoboticsKinematicsFormalObject(
            object_id=str(item["object_id"]),
            display_name=str(item["display_name"]),
            asset_path=str(item["asset_path"]),
            commitment_level=_coerce_commitment(item["commitment"]),
            required_by_workflows=tuple(str(name) for name in item.get("required_by_workflows", ())),
        )
        for item in asset.get("formal_objects", ())
    )


def hala_robotics_kinematics_formal_object_count() -> int:
    return len(hala_robotics_kinematics_formal_objects())


def hala_robotics_kinematics_formal_object_at(
    index: int,
) -> RoboticsKinematicsFormalObject | None:
    normalized_index = int(index)
    formal_objects = hala_robotics_kinematics_formal_objects()
    if normalized_index < 0 or normalized_index >= len(formal_objects):
        return None
    return formal_objects[normalized_index]


def hala_robotics_kinematics_formal_object_find(
    object_id: str,
) -> RoboticsKinematicsFormalObject | None:
    return _find_by_attr(hala_robotics_kinematics_formal_objects(), "object_id", object_id)


def hala_robotics_kinematics_formal_object(
    object_id: str,
) -> RoboticsKinematicsFormalObject | None:
    return hala_robotics_kinematics_formal_object_find(object_id)


def hala_robotics_kinematics_formal_asset_packs() -> Tuple[RoboticsKinematicsFormalAssetPack, ...]:
    asset = _foundation_asset()
    return tuple(
        RoboticsKinematicsFormalAssetPack(
            pack_id=str(item["pack_id"]),
            asset_path=str(item["asset_path"]),
            contained_assets=tuple(str(name) for name in item.get("contained_assets", ())),
            reuse_workflows=tuple(str(name) for name in item.get("reuse_workflows", ())),
            commitment_level=_coerce_commitment(item["commitment"]),
        )
        for item in asset.get("formal_asset_packs", ())
    )


def hala_robotics_kinematics_formal_asset_pack_count() -> int:
    return len(hala_robotics_kinematics_formal_asset_packs())


def hala_robotics_kinematics_formal_asset_pack_at(
    index: int,
) -> RoboticsKinematicsFormalAssetPack | None:
    normalized_index = int(index)
    formal_asset_packs = hala_robotics_kinematics_formal_asset_packs()
    if normalized_index < 0 or normalized_index >= len(formal_asset_packs):
        return None
    return formal_asset_packs[normalized_index]


def hala_robotics_kinematics_formal_asset_pack_find(
    pack_id: str,
) -> RoboticsKinematicsFormalAssetPack | None:
    return _find_by_attr(hala_robotics_kinematics_formal_asset_packs(), "pack_id", pack_id)


def hala_robotics_kinematics_formal_asset_pack(
    pack_id: str,
) -> RoboticsKinematicsFormalAssetPack | None:
    return hala_robotics_kinematics_formal_asset_pack_find(pack_id)


def hala_robotics_kinematics_workflow_contracts() -> Tuple[RoboticsKinematicsWorkflowContract, ...]:
    asset = _foundation_asset()
    return tuple(
        RoboticsKinematicsWorkflowContract(
            workflow_id=str(item["workflow_id"]),
            display_name=str(item["display_name"]),
            required_objects=tuple(str(name) for name in item.get("required_objects", ())),
            outputs=tuple(str(name) for name in item.get("outputs", ())),
            commitment_level=_coerce_commitment(item["commitment"]),
        )
        for item in asset.get("workflows_served", ())
    )


def hala_robotics_kinematics_workflow_contract_count() -> int:
    return len(hala_robotics_kinematics_workflow_contracts())


def hala_robotics_kinematics_workflow_contract_at(
    index: int,
) -> RoboticsKinematicsWorkflowContract | None:
    normalized_index = int(index)
    workflow_contracts = hala_robotics_kinematics_workflow_contracts()
    if normalized_index < 0 or normalized_index >= len(workflow_contracts):
        return None
    return workflow_contracts[normalized_index]


def hala_robotics_kinematics_workflow_contract_find(
    workflow_id: str,
) -> RoboticsKinematicsWorkflowContract | None:
    return _find_by_attr(
        hala_robotics_kinematics_workflow_contracts(), "workflow_id", workflow_id
    )


def hala_robotics_kinematics_workflow_contract(
    workflow_id: str,
) -> RoboticsKinematicsWorkflowContract | None:
    return hala_robotics_kinematics_workflow_contract_find(workflow_id)


def hala_robotics_kinematics_acceptance_gates() -> Tuple[RoboticsKinematicsAcceptanceGateDefinition, ...]:
    asset = _foundation_asset()
    return tuple(
        RoboticsKinematicsAcceptanceGateDefinition(
            gate_id=str(item["gate_id"]),
            dimension=_coerce_dimension(item["dimension"]),
            metric_id=str(item["metric_id"]),
            comparator=str(item["comparator"]),
            threshold=float(item["threshold"]),
            unit=str(item["unit"]),
            evidence_assets=tuple(str(name) for name in item.get("evidence_assets", ())),
        )
        for item in asset.get("acceptance_gates", ())
    )


def hala_robotics_kinematics_acceptance_gate_count() -> int:
    return len(hala_robotics_kinematics_acceptance_gates())


def hala_robotics_kinematics_acceptance_gate_at(
    index: int,
) -> RoboticsKinematicsAcceptanceGateDefinition | None:
    normalized_index = int(index)
    acceptance_gates = hala_robotics_kinematics_acceptance_gates()
    if normalized_index < 0 or normalized_index >= len(acceptance_gates):
        return None
    return acceptance_gates[normalized_index]


def hala_robotics_kinematics_acceptance_gate_find(
    gate_id: str,
) -> RoboticsKinematicsAcceptanceGateDefinition | None:
    return _find_by_attr(hala_robotics_kinematics_acceptance_gates(), "gate_id", gate_id)


def hala_robotics_kinematics_acceptance_gate(
    gate_id: str,
) -> RoboticsKinematicsAcceptanceGateDefinition | None:
    return hala_robotics_kinematics_acceptance_gate_find(gate_id)


def hala_robotics_kinematics_acceptance_cases(*, public_only: bool = False) -> Tuple[RoboticsKinematicsAcceptanceCase, ...]:
    cases = []
    asset = _foundation_asset()
    for item in asset.get("acceptance_cases", ()):
        case = RoboticsKinematicsAcceptanceCase(
            case_id=str(item["case_id"]),
            stage=_coerce_stage(item.get("stage", RoboticsKinematicsStage.FOUNDATION_FREEZE.value)),
            scenario=str(item["scenario"]),
            title=str(item["title"]),
            description=str(item["description"]),
            workflow_role=str(item["workflow_role"]),
            template_id=str(item["template_id"]),
            builder=str(item["builder"]),
            sample_name=str(item["sample_name"]),
            asset_path=str(item["asset_path"]),
            workflow_lanes=tuple(str(name) for name in item.get("workflow_lanes", ())),
            gate_ids=tuple(str(name) for name in item.get("gate_ids", ())),
            public=bool(item.get("public", True)),
        )
        if not public_only or case.public:
            cases.append(case)
    return tuple(cases)


def hala_robotics_kinematics_acceptance_case_count() -> int:
    return len(hala_robotics_kinematics_acceptance_cases())


def hala_robotics_kinematics_acceptance_case_at(index: int) -> RoboticsKinematicsAcceptanceCase:
    return hala_robotics_kinematics_acceptance_cases()[int(index)]


def hala_robotics_kinematics_acceptance_case_find(
    case_id: str,
) -> RoboticsKinematicsAcceptanceCase | None:
    return _find_by_attr(hala_robotics_kinematics_acceptance_cases(), "case_id", case_id)


def _public_sample_contract_from_case(case: RoboticsKinematicsAcceptanceCase) -> RoboticsKinematicsPublicSampleContract:
    bundle = _acceptance_case_reference(case)
    return RoboticsKinematicsPublicSampleContract(
        sample_id=case.case_id,
        sample_name=bundle.sample_name,
        title=bundle.title,
        sample_kind=bundle.sample_kind,
        workflow_role=case.workflow_role,
        template_id=case.template_id,
        reference_profile=bundle.reference_profile,
        asset_path=case.asset_path,
        result_package_path=bundle.result_package_path,
        cache_package_path=bundle.cache_package_path,
        scenario_package_path=bundle.scenario_package_path,
        integration_targets=bundle.sample_spec.integration_targets,
        required_objects=tuple(item.object_id for item in hala_robotics_kinematics_formal_objects()),
        commitment_level=RoboticsKinematicsCommitmentLevel.PUBLIC,
    )


def hala_robotics_kinematics_public_sample_contracts() -> Tuple[RoboticsKinematicsPublicSampleContract, ...]:
    asset = _foundation_asset()
    configured = asset.get("public_sample_contracts", ())
    if configured:
        return tuple(
            RoboticsKinematicsPublicSampleContract(
                sample_id=str(item["sample_id"]),
                sample_name=str(item["sample_name"]),
                title=str(item["title"]),
                sample_kind=_coerce_sample_kind(item["sample_kind"]),
                workflow_role=str(item["workflow_role"]),
                template_id=str(item["template_id"]),
                reference_profile=str(item["reference_profile"]),
                asset_path=str(item["asset_path"]),
                result_package_path=str(item["result_package_path"]),
                cache_package_path=str(item["cache_package_path"]),
                scenario_package_path=str(item["scenario_package_path"]),
                integration_targets=tuple(str(name) for name in item.get("integration_targets", PACKAGE_ENTRY_TARGETS)),
                required_objects=tuple(str(name) for name in item.get("required_objects", ())),
                commitment_level=_coerce_commitment(item["commitment"]),
            )
            for item in configured
        )
    return tuple(
        _public_sample_contract_from_case(case)
        for case in hala_robotics_kinematics_acceptance_cases(public_only=True)
    )


def hala_robotics_kinematics_public_sample_contract_find(
    sample_id: str,
) -> RoboticsKinematicsPublicSampleContract | None:
    return _find_by_attr(hala_robotics_kinematics_public_sample_contracts(), "sample_id", sample_id)


def hala_robotics_kinematics_public_sample_contract_count() -> int:
    return len(hala_robotics_kinematics_public_sample_contracts())


def hala_robotics_kinematics_public_sample_contract_at(
    index: int,
) -> RoboticsKinematicsPublicSampleContract | None:
    normalized_index = int(index)
    contracts = hala_robotics_kinematics_public_sample_contracts()
    if normalized_index < 0 or normalized_index >= len(contracts):
        return None
    return contracts[normalized_index]


def hala_robotics_kinematics_template_assets() -> Tuple[RoboticsKinematicsTemplateAsset, ...]:
    asset = _foundation_asset()
    return tuple(
        RoboticsKinematicsTemplateAsset(
            template_id=str(item["template_id"]),
            scenario=str(item["scenario"]),
            workflow_id=str(item["workflow_id"]),
            asset_path=str(item["asset_path"]),
            commitment_level=_coerce_commitment(item["commitment"]),
            reference_profile=str(item["reference_profile"]),
        )
        for item in asset.get("template_assets", ())
    )


def hala_robotics_kinematics_template_asset_count() -> int:
    return len(hala_robotics_kinematics_template_assets())


def hala_robotics_kinematics_template_asset_at(
    index: int,
) -> RoboticsKinematicsTemplateAsset | None:
    normalized_index = int(index)
    template_assets = hala_robotics_kinematics_template_assets()
    if normalized_index < 0 or normalized_index >= len(template_assets):
        return None
    return template_assets[normalized_index]


def hala_robotics_kinematics_template_asset_find(
    template_id: str,
) -> RoboticsKinematicsTemplateAsset | None:
    return _find_by_attr(hala_robotics_kinematics_template_assets(), "template_id", template_id)


def hala_robotics_kinematics_stage_deliverables() -> Tuple[RoboticsKinematicsStageDeliverable, ...]:
    asset = _foundation_asset()
    return tuple(
        RoboticsKinematicsStageDeliverable(
            deliverable_id=str(item["deliverable_id"]),
            category=str(item["category"]),
            asset_path=str(item["asset_path"]),
            stage=_coerce_stage(item["stage"]),
            commitment_level=_coerce_commitment(item["commitment"]),
            audience=tuple(str(name) for name in item.get("audience", ())),
        )
        for item in asset.get("stage_deliverables", ())
    )


def hala_robotics_kinematics_stage_deliverable_count() -> int:
    return len(hala_robotics_kinematics_stage_deliverables())


def hala_robotics_kinematics_stage_deliverable_at(
    index: int,
) -> RoboticsKinematicsStageDeliverable | None:
    normalized_index = int(index)
    stage_deliverables = hala_robotics_kinematics_stage_deliverables()
    if normalized_index < 0 or normalized_index >= len(stage_deliverables):
        return None
    return stage_deliverables[normalized_index]


def hala_robotics_kinematics_stage_deliverable_find(
    deliverable_id: str,
) -> RoboticsKinematicsStageDeliverable | None:
    return _find_by_attr(
        hala_robotics_kinematics_stage_deliverables(), "deliverable_id", deliverable_id
    )


def hala_robotics_kinematics_external_bridges() -> Tuple[RoboticsKinematicsExternalBridge, ...]:
    asset = _foundation_asset()
    return tuple(
        RoboticsKinematicsExternalBridge(
            bridge_id=str(item["bridge_id"]),
            upstream=str(item["upstream"]),
            scope=str(item["scope"]),
            commitment_level=_coerce_commitment(item["commitment"]),
            replacement_plan=str(item["replacement_plan"]),
            exit_condition=str(item["exit_condition"]),
        )
        for item in asset.get("external_bridges", ())
    )


def hala_robotics_kinematics_external_bridge_count() -> int:
    return len(hala_robotics_kinematics_external_bridges())


def hala_robotics_kinematics_external_bridge_at(
    index: int,
) -> RoboticsKinematicsExternalBridge | None:
    normalized_index = int(index)
    external_bridges = hala_robotics_kinematics_external_bridges()
    if normalized_index < 0 or normalized_index >= len(external_bridges):
        return None
    return external_bridges[normalized_index]


def hala_robotics_kinematics_external_bridge_find(
    bridge_id: str,
) -> RoboticsKinematicsExternalBridge | None:
    return _find_by_attr(hala_robotics_kinematics_external_bridges(), "bridge_id", bridge_id)


def hala_robotics_kinematics_promotion_rules() -> Tuple[RoboticsKinematicsPromotionRule, ...]:
    asset = _foundation_asset()
    return tuple(
        RoboticsKinematicsPromotionRule(
            capability_id=str(item["capability_id"]),
            current_commitment=_coerce_commitment(item["current_commitment"]),
            target_commitment=_coerce_commitment(item["target_commitment"]),
            target_stage=_coerce_stage(item["target_stage"]),
            condition=str(item["condition"]),
        )
        for item in asset.get("promotion_rules", ())
    )


def hala_robotics_kinematics_promotion_rule_count() -> int:
    return len(hala_robotics_kinematics_promotion_rules())


def hala_robotics_kinematics_promotion_rule_at(
    index: int,
) -> RoboticsKinematicsPromotionRule | None:
    normalized_index = int(index)
    promotion_rules = hala_robotics_kinematics_promotion_rules()
    if normalized_index < 0 or normalized_index >= len(promotion_rules):
        return None
    return promotion_rules[normalized_index]


def hala_robotics_kinematics_promotion_rule_find(
    capability_id: str,
) -> RoboticsKinematicsPromotionRule | None:
    return _find_by_attr(
        hala_robotics_kinematics_promotion_rules(), "capability_id", capability_id
    )


@lru_cache(maxsize=1)
def hala_robotics_kinematics_shared_foundation_reuse_points() -> Tuple[RoboticsKinematicsSharedFoundationReusePoint, ...]:
    asset = _foundation_asset()
    return tuple(
        RoboticsKinematicsSharedFoundationReusePoint(
            reuse_id=str(item["reuse_id"]),
            foundation_owner=str(item["foundation_owner"]),
            foundation_asset=str(item["foundation_asset"]),
            reuse_kind=str(item["reuse_kind"]),
            purpose=str(item["purpose"]),
            required_objects=tuple(str(name) for name in item.get("required_objects", ())),
            workflow_lanes=tuple(str(name) for name in item.get("workflow_lanes", ())),
            diagnostic_tags=tuple(str(name) for name in item.get("diagnostic_tags", ())),
            writeback_target=str(item.get("writeback_target", "")),
            commitment_level=_coerce_commitment(item["commitment"]),
        )
        for item in asset.get("shared_foundation_reuse_points", ())
    )


def hala_robotics_kinematics_shared_foundation_reuse_point_count() -> int:
    return len(hala_robotics_kinematics_shared_foundation_reuse_points())


def hala_robotics_kinematics_shared_foundation_reuse_point_at(
    index: int,
) -> RoboticsKinematicsSharedFoundationReusePoint | None:
    normalized_index = int(index)
    reuse_points = hala_robotics_kinematics_shared_foundation_reuse_points()
    if normalized_index < 0 or normalized_index >= len(reuse_points):
        return None
    return reuse_points[normalized_index]


def hala_robotics_kinematics_shared_foundation_reuse_point_find(
    reuse_id: str,
) -> RoboticsKinematicsSharedFoundationReusePoint | None:
    return _find_by_attr(
        hala_robotics_kinematics_shared_foundation_reuse_points(),
        "reuse_id",
        reuse_id,
    )


@lru_cache(maxsize=1)
def hala_robotics_kinematics_foundation_backflow_targets() -> Tuple[str, ...]:
    asset = _foundation_asset()
    configured = tuple(str(name) for name in asset.get("foundation_backflow_targets", ()))
    if configured:
        return configured
    return _dedupe_preserve(
        tuple(point.writeback_target for point in hala_robotics_kinematics_shared_foundation_reuse_points())
    )


def hala_robotics_kinematics_foundation_backflow_target_count() -> int:
    return len(hala_robotics_kinematics_foundation_backflow_targets())


def hala_robotics_kinematics_foundation_backflow_target_at(index: int) -> str | None:
    backflow_targets = hala_robotics_kinematics_foundation_backflow_targets()
    normalized_index = int(index)
    if normalized_index < 0 or normalized_index >= len(backflow_targets):
        return None
    return backflow_targets[normalized_index]


def hala_robotics_kinematics_foundation_backflow_target_find(target: str) -> str | None:
    normalized_target = str(target)
    for backflow_target in hala_robotics_kinematics_foundation_backflow_targets():
        if backflow_target == normalized_target:
            return backflow_target
    return None


@lru_cache(maxsize=1)
def hala_robotics_kinematics_foundation_backflow_target_entries(
) -> Tuple[RoboticsKinematicsBackflowTargetEntry, ...]:
    return tuple(
        RoboticsKinematicsBackflowTargetEntry(value=value)
        for value in hala_robotics_kinematics_foundation_backflow_targets()
    )


@lru_cache(maxsize=1)
def hala_robotics_kinematics_shared_foundation_alignment() -> Dict[str, str]:
    asset = _foundation_asset()
    configured = asset.get("shared_foundation_alignment", {})
    if configured:
        return {str(key): str(value) for key, value in configured.items()}
    return dict(SHARED_FOUNDATION_ALIGNMENT_DEFAULT)


@lru_cache(maxsize=1)
def hala_robotics_kinematics_shared_foundation_alignment_entries(
) -> Tuple[RoboticsKinematicsAlignmentEntry, ...]:
    return tuple(
        RoboticsKinematicsAlignmentEntry(key=str(key), value=str(value))
        for key, value in hala_robotics_kinematics_shared_foundation_alignment().items()
    )


def hala_robotics_kinematics_shared_foundation_alignment_count() -> int:
    return len(hala_robotics_kinematics_shared_foundation_alignment_entries())


def hala_robotics_kinematics_shared_foundation_alignment_at(
    index: int,
) -> RoboticsKinematicsAlignmentEntry | None:
    normalized_index = int(index)
    alignments = hala_robotics_kinematics_shared_foundation_alignment_entries()
    if normalized_index < 0 or normalized_index >= len(alignments):
        return None
    return alignments[normalized_index]


@lru_cache(maxsize=1)
def hala_robotics_kinematics_reference_alignment() -> Dict[str, str]:
    asset = _foundation_asset()
    configured = asset.get("reference_alignment", {})
    if configured:
        return {str(key): str(value) for key, value in configured.items()}
    return dict(REFERENCE_ALIGNMENT_DEFAULT)


@lru_cache(maxsize=1)
def hala_robotics_kinematics_reference_alignment_entries(
) -> Tuple[RoboticsKinematicsAlignmentEntry, ...]:
    return tuple(
        RoboticsKinematicsAlignmentEntry(key=str(key), value=str(value))
        for key, value in hala_robotics_kinematics_reference_alignment().items()
    )


def hala_robotics_kinematics_reference_alignment_count() -> int:
    return len(hala_robotics_kinematics_reference_alignment_entries())


def hala_robotics_kinematics_reference_alignment_at(
    index: int,
) -> RoboticsKinematicsAlignmentEntry | None:
    normalized_index = int(index)
    alignments = hala_robotics_kinematics_reference_alignment_entries()
    if normalized_index < 0 or normalized_index >= len(alignments):
        return None
    return alignments[normalized_index]


@lru_cache(maxsize=1)
def hala_robotics_kinematics_external_bridge_policy() -> RoboticsKinematicsExternalBridgePolicy:
    asset = _foundation_asset()
    configured = asset.get("external_bridge_policy", {})
    policy = dict(EXTERNAL_BRIDGE_POLICY_DEFAULT)
    policy.update({str(key): str(value) for key, value in configured.items()})
    return RoboticsKinematicsExternalBridgePolicy(
        ros2_scope=str(policy["ros2_scope"]),
        matlab_scope=str(policy["matlab_scope"]),
        isaac_sim_scope=str(policy["isaac_sim_scope"]),
        replacement_plan=str(policy["replacement_plan"]),
        exit_condition=str(policy["exit_condition"]),
    )


@lru_cache(maxsize=1)
def hala_robotics_kinematics_result_interpretation() -> RoboticsKinematicsResultInterpretation:
    asset = _foundation_asset()
    configured = asset.get("result_interpretation", {})
    payload = dict(RESULT_INTERPRETATION_DEFAULT)
    payload.update({str(key): value for key, value in configured.items()})
    try:
        range_values = tuple(float(item) for item in payload["condition_estimate_range"])
    except (TypeError, ValueError):
        range_values = tuple(RESULT_INTERPRETATION_DEFAULT["condition_estimate_range"])
    if len(range_values) != 2:
        range_values = tuple(RESULT_INTERPRETATION_DEFAULT["condition_estimate_range"])
    return RoboticsKinematicsResultInterpretation(
        condition_metric_id=str(payload["condition_metric_id"]),
        condition_estimate_formula=str(payload["condition_estimate_formula"]),
        condition_estimate_range=(float(range_values[0]), float(range_values[1])),
        condition_low_warning_threshold=float(payload["condition_low_warning_threshold"]),
        condition_estimate_note=str(payload["condition_estimate_note"]),
    )


@lru_cache(maxsize=1)
def hala_robotics_kinematics_performance_baseline() -> RoboticsKinematicsPerformanceBaseline:
    asset = _performance_baseline_asset()
    metrics = asset.get("metrics", {})
    return RoboticsKinematicsPerformanceBaseline(
        profile_id=str(asset["profile_id"]),
        stage=_coerce_stage(asset["stage"]),
        hardware_lane=str(asset["hardware_lane"]),
        per_case_runtime_us_budget=float(metrics["per_case_runtime_us_budget"]),
        single_pose_capture_target_us=float(metrics["single_pose_capture_target_us"]),
        batch_forward_reference_size=int(metrics["batch_forward_reference_size"]),
        condition_metric_id=str(metrics["condition_metric_id"]),
        rotation_drift_budget=float(metrics["rotation_drift_budget"]),
        coverage=tuple(str(item) for item in asset.get("coverage", ())),
    )


@lru_cache(maxsize=1)
def hala_robotics_kinematics_hardware_promotion_profile() -> RoboticsKinematicsHardwarePromotionProfile:
    asset = _hardware_promotion_profile()
    return RoboticsKinematicsHardwarePromotionProfile(
        profile_id=str(asset["profile_id"]),
        stage=_coerce_stage(asset["stage"]),
        reference_lane=str(asset.get("reference_lane", "")),
        lanes=tuple(
            RoboticsKinematicsHardwarePromotionLane(
                lane_id=str(item["lane_id"]),
                commitment_level=_coerce_commitment(item["status"]),
                promotion_condition=str(item["promotion_condition"]),
            )
            for item in asset.get("lanes", ())
        ),
    )


@lru_cache(maxsize=1)
def hala_robotics_kinematics_hardware_promotion_lanes(
) -> Tuple[RoboticsKinematicsHardwarePromotionLane, ...]:
    return hala_robotics_kinematics_hardware_promotion_profile().lanes


def hala_robotics_kinematics_hardware_promotion_lane_find(
    lane_id: str,
) -> RoboticsKinematicsHardwarePromotionLane | None:
    return _find_by_attr(hala_robotics_kinematics_hardware_promotion_lanes(), "lane_id", lane_id)


@lru_cache(maxsize=1)
def hala_robotics_kinematics_bridge_exit_plan() -> RoboticsKinematicsBridgeExitPlan:
    asset = _bridge_exit_plan_asset()
    return RoboticsKinematicsBridgeExitPlan(
        plan_id=str(asset["plan_id"]),
        scope=str(asset["scope"]),
        references=tuple(str(item) for item in asset.get("references", ())),
        replacement_plan=str(asset["replacement_plan"]),
        exit_condition=str(asset["exit_condition"]),
    )


@lru_cache(maxsize=1)
def hala_robotics_kinematics_hardware_evaluation_lanes() -> Tuple[str, ...]:
    asset = _foundation_asset()
    configured = tuple(str(item) for item in asset.get("hardware_evaluation_lanes", ()))
    if configured:
        return configured
    profile = _hardware_promotion_profile()
    lanes = []
    reference_lane = str(profile.get("reference_lane", "")).strip()
    if reference_lane:
        lanes.append(reference_lane)
    for item in profile.get("lanes", ()):
        lane_id = str(item.get("lane_id", "")).strip()
        if lane_id:
            lanes.append(lane_id)
    return _dedupe_preserve(tuple(lanes))


def hala_robotics_kinematics_hardware_evaluation_lane_count() -> int:
    return len(hala_robotics_kinematics_hardware_evaluation_lanes())


def hala_robotics_kinematics_hardware_evaluation_lane_at(index: int) -> str | None:
    hardware_evaluation_lanes = hala_robotics_kinematics_hardware_evaluation_lanes()
    normalized_index = int(index)
    if normalized_index < 0 or normalized_index >= len(hardware_evaluation_lanes):
        return None
    return hardware_evaluation_lanes[normalized_index]


def hala_robotics_kinematics_hardware_evaluation_lane_find(lane_id: str) -> str | None:
    normalized_lane_id = str(lane_id)
    for hardware_evaluation_lane in hala_robotics_kinematics_hardware_evaluation_lanes():
        if hardware_evaluation_lane == normalized_lane_id:
            return hardware_evaluation_lane
    return None


@lru_cache(maxsize=1)
def hala_robotics_kinematics_hardware_evaluation_lane_entries(
) -> Tuple[RoboticsKinematicsHardwareEvaluationLaneEntry, ...]:
    return tuple(
        RoboticsKinematicsHardwareEvaluationLaneEntry(value=lane_id)
        for lane_id in hala_robotics_kinematics_hardware_evaluation_lanes()
    )


def hala_robotics_kinematics_workspace_entry_routes() -> Tuple[RoboticsKinematicsWorkspaceEntryRoute, ...]:
    asset = _foundation_asset()
    return tuple(
        RoboticsKinematicsWorkspaceEntryRoute(
            route_id=str(item["route_id"]),
            display_name=str(item["display_name"]),
            target=str(item["target"]),
            package_kinds=tuple(str(name) for name in item.get("package_kinds", ())),
            required_objects=tuple(str(name) for name in item.get("required_objects", ())),
            commitment_level=_coerce_commitment(item["commitment"]),
            project_space_family=str(item["project_space_family"]),
            scheduler_lane=str(item["scheduler_lane"]),
            public=bool(item.get("public", False)),
        )
        for item in asset.get("workspace_entry_routes", ())
    )


def hala_robotics_kinematics_workspace_entry_route_count() -> int:
    return len(hala_robotics_kinematics_workspace_entry_routes())


def hala_robotics_kinematics_workspace_entry_route_at(
    index: int,
) -> RoboticsKinematicsWorkspaceEntryRoute | None:
    normalized_index = int(index)
    workspace_entry_routes = hala_robotics_kinematics_workspace_entry_routes()
    if normalized_index < 0 or normalized_index >= len(workspace_entry_routes):
        return None
    return workspace_entry_routes[normalized_index]


def hala_robotics_kinematics_workspace_entry_route_find(
    route_id: str,
) -> RoboticsKinematicsWorkspaceEntryRoute | None:
    return _find_by_attr(
        hala_robotics_kinematics_workspace_entry_routes(), "route_id", route_id
    )


def hala_robotics_kinematics_workspace_entry_route(
    route_id: str,
) -> RoboticsKinematicsWorkspaceEntryRoute | None:
    return hala_robotics_kinematics_workspace_entry_route_find(route_id)


def hala_robotics_kinematics_workspace_handoffs() -> Tuple[RoboticsKinematicsWorkspaceHandoff, ...]:
    asset = _workspace_entry_asset()
    return tuple(
        RoboticsKinematicsWorkspaceHandoff(
            handoff_id=str(item["handoff_id"]),
            entry_id=str(item["entry_id"]),
            route_id=str(item["route_id"]),
            target=str(item["target"]),
            project_space_family=str(item["project_space_family"]),
            scheduler_lane=str(item["scheduler_lane"]),
            stage=_coerce_stage(item["stage"]),
            commitment_level=_coerce_commitment(item["commitment"]),
            package_kinds=tuple(str(name) for name in item.get("package_kinds", ())),
            required_objects=tuple(str(name) for name in item.get("required_objects", ())),
            public_sample_ids=tuple(str(name) for name in item.get("public_sample_ids", ())),
            diagnostic_tags=tuple(str(name) for name in item.get("diagnostic_tags", ())),
            ready_for_freeze=bool(item.get("ready_for_freeze", False)),
        )
        for item in asset.get("workspace_handoffs", ())
    )


def hala_robotics_kinematics_workspace_handoff_count() -> int:
    return len(hala_robotics_kinematics_workspace_handoffs())


def hala_robotics_kinematics_workspace_handoff_at(
    index: int,
) -> RoboticsKinematicsWorkspaceHandoff | None:
    normalized_index = int(index)
    workspace_handoffs = hala_robotics_kinematics_workspace_handoffs()
    if normalized_index < 0 or normalized_index >= len(workspace_handoffs):
        return None
    return workspace_handoffs[normalized_index]


def hala_robotics_kinematics_workspace_handoff_find(
    handoff_id: str,
) -> RoboticsKinematicsWorkspaceHandoff | None:
    return _find_by_attr(
        hala_robotics_kinematics_workspace_handoffs(), "handoff_id", handoff_id
    )


def hala_robotics_kinematics_workspace_handoff_for_target(
    target: str,
) -> RoboticsKinematicsWorkspaceHandoff | None:
    return _find_by_attr(
        hala_robotics_kinematics_workspace_handoffs(), "target", target
    )


def hala_robotics_kinematics_workspace_handoff_ready(
    handoff: RoboticsKinematicsWorkspaceHandoff,
) -> bool:
    expected_sample_ids = tuple(
        contract.sample_id for contract in hala_robotics_kinematics_public_sample_contracts()
    )
    route = hala_robotics_kinematics_workspace_entry_route_find(handoff.route_id)
    if (
        not handoff.handoff_id
        or handoff.entry_id != hala_robotics_kinematics_workspace_entry_id()
        or not handoff.target
        or not handoff.project_space_family
        or not handoff.scheduler_lane
        or not handoff.ready_for_freeze
        or handoff.stage != RoboticsKinematicsStage.FOUNDATION_FREEZE
        or handoff.commitment_level != RoboticsKinematicsCommitmentLevel.PUBLIC
        or route is None
        or route.target != handoff.target
        or route.project_space_family != handoff.project_space_family
        or route.scheduler_lane != handoff.scheduler_lane
        or route.commitment_level != handoff.commitment_level
        or not route.public
        or handoff.package_kinds != route.package_kinds
        or handoff.required_objects != route.required_objects
        or handoff.public_sample_ids != expected_sample_ids
        or handoff.diagnostic_tags != _workspace_handoff_expected_diagnostic_tags()
    ):
        return False
    return all(
        (contract := hala_robotics_kinematics_public_sample_contract_find(sample_id)) is not None
        and handoff.target in contract.integration_targets
        for sample_id in handoff.public_sample_ids
    )


def hala_robotics_kinematics_sample_bundle(case_id: str) -> RoboticsKinematicsSampleBundle:
    case = hala_robotics_kinematics_acceptance_case_find(case_id)
    if case is not None:
        return _sample_bundle_from_payload(_sample_bundle_payload(case.sample_name))
    raise KeyError(f"unknown robotics kinematics acceptance case: {case_id}")


def _sample_bundle_by_name(sample_name: str) -> RoboticsKinematicsSampleBundle:
    return _sample_bundle_from_payload(_sample_bundle_payload(sample_name))


def hala_robotics_kinematics_sample_by_index(
    index: int,
) -> Tuple[RoboticsKinematicsObject, RoboticsKinematicsAcceptanceCase]:
    normalized_index = int(index)
    case = hala_robotics_kinematics_acceptance_case_at(normalized_index)
    if case is None:
        raise IndexError("robotics kinematics acceptance case index out of range")
    bundle = _sample_bundle_by_name(case.sample_name)
    return _object_from_sample_bundle(bundle), case


def _default_public_sample_for_workflow(
    workflow_id: str,
) -> Tuple[RoboticsKinematicsObject, RoboticsKinematicsAcceptanceCase]:
    sample_id = _workflow_default_public_sample_id(workflow_id)
    if sample_id is None:
        raise KeyError(f"unknown robotics kinematics workflow entry: {workflow_id}")
    case = hala_robotics_kinematics_acceptance_case_find(sample_id)
    if case is None:
        raise KeyError(
            f"workflow default public sample is missing a frozen acceptance case: {sample_id}"
        )
    bundle = _sample_bundle_by_name(case.sample_name)
    return _object_from_sample_bundle(bundle), case


def hala_robotics_kinematics_sample_teaching() -> Tuple[RoboticsKinematicsObject, RoboticsKinematicsAcceptanceCase]:
    return _default_public_sample_for_workflow(WORKFLOW_MODELING)


def hala_robotics_kinematics_sample_planning_control() -> Tuple[RoboticsKinematicsObject, RoboticsKinematicsAcceptanceCase]:
    return _default_public_sample_for_workflow(WORKFLOW_PLANNING)


def hala_robotics_kinematics_sample_dynamics() -> Tuple[RoboticsKinematicsObject, RoboticsKinematicsAcceptanceCase]:
    return hala_robotics_kinematics_sample_by_index(1)


def hala_robotics_kinematics_sample_sensor_loading() -> Tuple[RoboticsKinematicsObject, RoboticsKinematicsAcceptanceCase]:
    return _default_public_sample_for_workflow(WORKFLOW_SENSOR_LOADING)


def hala_robotics_kinematics_forward(
    object_handle: RoboticsKinematicsObject,
    joint_values: Sequence[float],
) -> np.ndarray:
    transform, _, _ = _forward_kinematic_state(object_handle, joint_values)
    return transform


def hala_robotics_kinematics_forward_batch(
    object_handle: RoboticsKinematicsObject,
    joint_value_batches: Sequence[Sequence[float]] | np.ndarray,
) -> np.ndarray:
    _validate_object(object_handle)
    joint_count = object_handle.joint_parameter_table.joint_count
    batches = np.asarray(joint_value_batches, dtype=float)
    if batches.size == 0:
        return np.zeros((0, 4, 4), dtype=float)
    if batches.ndim == 1:
        if batches.shape != (joint_count,):
            raise ValueError("joint_value_batches must be a 2D array with one row per sample")
        batches = batches.reshape(1, joint_count)
    elif batches.ndim != 2:
        raise ValueError("joint_value_batches must be a 2D array with one row per sample")
    if batches.shape[1] != joint_count:
        raise ValueError("joint_value_batches column count must match the joint table")
    if not np.all(np.isfinite(batches)):
        raise ValueError("joint_value_batches must be finite")
    return np.stack(
        [hala_robotics_kinematics_forward(object_handle, row) for row in batches],
        axis=0,
    )


def hala_robotics_kinematics_jacobian(
    object_handle: RoboticsKinematicsObject,
    joint_values: Sequence[float],
) -> tuple[np.ndarray, np.ndarray]:
    transform, origins, z_axes = _forward_kinematic_state(object_handle, joint_values)
    jacobian = _geometric_jacobian_from_state(
        object_handle.joint_parameter_table,
        np.asarray(transform[:3, 3], dtype=float),
        origins,
        z_axes,
    )
    return jacobian, transform


def _joint_velocity_vector(
    object_handle: RoboticsKinematicsObject,
    joint_velocities: Sequence[float],
) -> np.ndarray:
    joint_count = object_handle.joint_parameter_table.joint_count
    values = np.asarray(tuple(float(value) for value in joint_velocities), dtype=float)
    if values.shape != (joint_count,):
        raise ValueError("joint_velocities size must match the joint table")
    if not np.all(np.isfinite(values)):
        raise ValueError("joint_velocities must be finite")
    return values


def _twist_vector(twist: Sequence[float]) -> np.ndarray:
    values = np.asarray(tuple(float(value) for value in twist), dtype=float)
    if values.shape != (6,):
        raise ValueError("twist must contain exactly 6 components")
    if not np.all(np.isfinite(values)):
        raise ValueError("twist must be finite")
    return values


def hala_robotics_kinematics_end_effector_velocity(
    object_handle: RoboticsKinematicsObject,
    joint_values: Sequence[float],
    joint_velocities: Sequence[float],
) -> np.ndarray:
    joint_velocity_array = _joint_velocity_vector(object_handle, joint_velocities)
    jacobian, _ = hala_robotics_kinematics_jacobian(object_handle, joint_values)
    return jacobian @ joint_velocity_array


def hala_robotics_kinematics_joint_velocities_from_twist(
    object_handle: RoboticsKinematicsObject,
    joint_values: Sequence[float],
    twist: Sequence[float],
    damping: float = 1.0e-3,
) -> np.ndarray:
    if not math.isfinite(damping) or damping < 0.0:
        raise ValueError("damping must be a finite non-negative value")
    twist_array = _twist_vector(twist)
    jacobian, _ = hala_robotics_kinematics_jacobian(object_handle, joint_values)
    normal_matrix = jacobian @ jacobian.T
    if damping > 0.0:
        normal_matrix = normal_matrix + ((damping ** 2) * np.eye(6, dtype=float))
    try:
        right_hand_side = np.linalg.solve(normal_matrix, twist_array)
    except np.linalg.LinAlgError:
        right_hand_side = np.linalg.lstsq(normal_matrix, twist_array, rcond=None)[0]
    return jacobian.T @ right_hand_side


def hala_robotics_kinematics_inverse_options_default() -> RoboticsKinematicsInverseOptions:
    return RoboticsKinematicsInverseOptions()


def _inverse_options_validate(
    options: RoboticsKinematicsInverseOptions | None,
) -> RoboticsKinematicsInverseOptions:
    if options is None:
        effective = hala_robotics_kinematics_inverse_options_default()
    elif isinstance(options, RoboticsKinematicsInverseOptions):
        effective = options
    else:
        raise TypeError("options must be a RoboticsKinematicsInverseOptions instance or None")
    if effective.max_iterations <= 0:
        raise ValueError("max_iterations must be positive")
    if not math.isfinite(effective.position_tolerance) or effective.position_tolerance < 0.0:
        raise ValueError("position_tolerance must be a finite non-negative value")
    if not math.isfinite(effective.orientation_tolerance) or effective.orientation_tolerance < 0.0:
        raise ValueError("orientation_tolerance must be a finite non-negative value")
    if not math.isfinite(effective.damping) or effective.damping < 0.0:
        raise ValueError("damping must be a finite non-negative value")
    if not math.isfinite(effective.max_step_norm) or effective.max_step_norm < 0.0:
        raise ValueError("max_step_norm must be a finite non-negative value")
    return effective


def _project_joint_values_to_limits(
    table: RoboticsKinematicsJointParameterTable,
    joint_values: np.ndarray,
) -> np.ndarray:
    projected = np.asarray(joint_values, dtype=float).copy()
    for index, joint in enumerate(table.joints):
        projected[index] = float(np.clip(projected[index], joint.lower_limit, joint.upper_limit))
    return projected


def _inverse_residual_eval(
    object_handle: RoboticsKinematicsObject,
    target_position: np.ndarray,
    target_rotation: np.ndarray,
    joint_values: Sequence[float],
) -> tuple[np.ndarray, float, float, float, float, np.ndarray, tuple[np.ndarray, ...], tuple[np.ndarray, ...]]:
    transform, origins, z_axes = _forward_kinematic_state(object_handle, joint_values)
    end_position = np.asarray(transform[:3, 3], dtype=float)
    position_delta = np.asarray(target_position, dtype=float) - end_position
    orientation_delta = _orientation_error_vector(target_rotation, transform[:3, :3])
    position_error = float(np.linalg.norm(position_delta))
    orientation_error = float(np.linalg.norm(orientation_delta))
    error_vector = np.concatenate((position_delta, orientation_delta))
    condition_estimate = _condition_estimate_from_state(
        object_handle.joint_parameter_table,
        end_position,
        origins,
        z_axes,
    )
    min_limit_margin = _joint_limit_margin(object_handle.joint_parameter_table, joint_values)
    return (
        error_vector,
        position_error,
        orientation_error,
        condition_estimate,
        min_limit_margin,
        end_position,
        origins,
        z_axes,
    )


def hala_robotics_kinematics_inverse_solve(
    object_handle: RoboticsKinematicsObject,
    target_transform: np.ndarray,
    seed_joint_values: Sequence[float] | None = None,
    options: RoboticsKinematicsInverseOptions | None = None,
) -> tuple[np.ndarray, RoboticsKinematicsInverseSummary]:
    _validate_object(object_handle)
    target = np.asarray(target_transform, dtype=float)
    if not _transform_is_valid(target):
        raise ValueError("target_transform must be a finite 4x4 homogeneous transform")

    effective_options = _inverse_options_validate(options)
    table = object_handle.joint_parameter_table
    joint_count = table.joint_count

    if seed_joint_values is None:
        q = np.asarray(object_handle.home_values, dtype=float)
    else:
        q = np.asarray(tuple(float(value) for value in seed_joint_values), dtype=float)
        if q.shape != (joint_count,):
            raise ValueError("seed_joint_values size must match the joint table")
        if not np.all(np.isfinite(q)):
            raise ValueError("seed_joint_values must be finite")

    if effective_options.clamp_to_limits:
        q = _project_joint_values_to_limits(table, q)

    target_position = np.asarray(target[:3, 3], dtype=float)
    target_rotation = np.asarray(target[:3, :3], dtype=float)
    best_q = q.copy()
    best_position_error = math.inf
    best_orientation_error = math.inf
    best_condition_estimate = 0.0
    best_min_limit_margin = 0.0
    best_residual = math.inf
    iteration_count = 0

    for iteration in range(effective_options.max_iterations):
        (
            error_vector,
            position_error,
            orientation_error,
            condition_estimate,
            min_limit_margin,
            end_position,
            origins,
            z_axes,
        ) = _inverse_residual_eval(object_handle, target_position, target_rotation, q)
        residual_norm = float(np.linalg.norm(error_vector))
        iteration_count = iteration + 1

        if residual_norm < best_residual:
            best_q = q.copy()
            best_position_error = position_error
            best_orientation_error = orientation_error
            best_condition_estimate = condition_estimate
            best_min_limit_margin = min_limit_margin
            best_residual = residual_norm

        if (
            position_error <= effective_options.position_tolerance
            and orientation_error <= effective_options.orientation_tolerance
        ):
            return q.copy(), RoboticsKinematicsInverseSummary(
                converged=True,
                iteration_count=iteration_count,
                residual_norm=residual_norm,
                position_error=position_error,
                orientation_error=orientation_error,
                condition_estimate=condition_estimate,
                min_limit_margin=min_limit_margin,
            )

        jacobian = _geometric_jacobian_from_state(table, end_position, origins, z_axes)
        normal_matrix = jacobian @ jacobian.T
        if effective_options.damping > 0.0:
            normal_matrix = normal_matrix + ((effective_options.damping ** 2) * np.eye(6, dtype=float))
        try:
            right_hand_side = np.linalg.solve(normal_matrix, error_vector)
        except np.linalg.LinAlgError:
            right_hand_side = np.linalg.lstsq(normal_matrix, error_vector, rcond=None)[0]
        step = jacobian.T @ right_hand_side

        step_norm = float(np.linalg.norm(step))
        if effective_options.max_step_norm > 0.0 and step_norm > effective_options.max_step_norm:
            step *= effective_options.max_step_norm / step_norm
            step_norm = float(np.linalg.norm(step))
        if step_norm < 1.0e-12:
            break

        accepted_step = False
        for shift in range(6):
            alpha = 1.0 / float(1 << shift)
            q_trial = q + (alpha * step)
            if effective_options.clamp_to_limits:
                q_trial = _project_joint_values_to_limits(table, q_trial)

            _, trial_position_error, trial_orientation_error, _, _, _, _, _ = _inverse_residual_eval(
                object_handle,
                target_position,
                target_rotation,
                q_trial,
            )
            trial_residual = math.sqrt(
                (trial_position_error * trial_position_error)
                + (trial_orientation_error * trial_orientation_error)
            )
            if trial_residual + 1.0e-12 < residual_norm or shift == 5:
                q = q_trial
                accepted_step = True
                break

        if not accepted_step:
            break

    return best_q, RoboticsKinematicsInverseSummary(
        converged=False,
        iteration_count=iteration_count,
        residual_norm=best_residual,
        position_error=best_position_error,
        orientation_error=best_orientation_error,
        condition_estimate=best_condition_estimate,
        min_limit_margin=best_min_limit_margin,
    )


def hala_robotics_kinematics_condition_metric_id() -> str:
    return HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID


def hala_robotics_kinematics_condition_estimate(
    object_handle: RoboticsKinematicsObject,
    joint_values: Sequence[float],
) -> float:
    transform, origins, z_axes = _forward_kinematic_state(object_handle, joint_values)
    return _condition_estimate_from_state(
        object_handle.joint_parameter_table,
        np.asarray(transform[:3, 3], dtype=float),
        origins,
        z_axes,
    )


def hala_robotics_kinematics_capture_pose(
    object_handle: RoboticsKinematicsObject,
    joint_values: Sequence[float],
) -> RoboticsKinematicsPoseRecord:
    transform, origins, z_axes = _forward_kinematic_state(object_handle, joint_values)
    position = tuple(float(value) for value in transform[:3, 3])
    quaternion = _rotation_to_quaternion(transform[:3, :3])
    position_norm = float(np.linalg.norm(np.asarray(position, dtype=float)))
    orientation_angle = float(2.0 * math.acos(max(-1.0, min(1.0, quaternion[0]))))
    min_limit_margin = _joint_limit_margin(object_handle.joint_parameter_table, joint_values)
    drift = _rotation_drift(transform[:3, :3])
    condition_estimate = _condition_estimate_from_state(
        object_handle.joint_parameter_table,
        np.asarray(position, dtype=float),
        origins,
        z_axes,
    )
    diagnostic_tags = []
    if min_limit_margin < 1.0e-3:
        diagnostic_tags.append(DIAGNOSTIC_TAGS["limit_margin_low"])
    if drift > 1.0e-9:
        diagnostic_tags.append(DIAGNOSTIC_TAGS["rotation_drift"])
    if condition_estimate < HALA_ROBOTICS_KINEMATICS_CONDITION_WARNING_THRESHOLD:
        diagnostic_tags.append(DIAGNOSTIC_TAGS["condition_low"])
    record_id = f"robotics_pose_record_{next(_POSE_RECORD_SERIAL):08d}"
    record = RoboticsKinematicsPoseRecord(
        record_id=record_id,
        robot_name=object_handle.robot_name,
        frame_from=object_handle.base_frame,
        frame_to=object_handle.tool_frame,
        joint_values=tuple(float(value) for value in joint_values),
        transform_matrix=tuple(tuple(float(value) for value in row) for row in transform.tolist()),
        position=position,
        quaternion=quaternion,
        position_norm=position_norm,
        orientation_angle=orientation_angle,
        min_limit_margin=min_limit_margin,
        condition_estimate=condition_estimate,
        capture_time_us=int(time.time() * 1_000_000),
        diagnostic_tags=tuple(diagnostic_tags),
        asset_path=f"planning_and_perception_cache_package/{object_handle.object_id}/pose_record",
    )
    _validate_pose_record(record)
    return record


def _warm_pose_capture_path(
    object_handle: RoboticsKinematicsObject,
    joint_values: Sequence[float],
) -> None:
    transform, origins, z_axes = _forward_kinematic_state(object_handle, joint_values)
    _rotation_to_quaternion(transform[:3, :3])
    _joint_limit_margin(object_handle.joint_parameter_table, joint_values)
    _rotation_drift(transform[:3, :3])
    _condition_estimate_from_state(
        object_handle.joint_parameter_table,
        np.asarray(transform[:3, 3], dtype=float),
        origins,
        z_axes,
    )


def _acceptance_case_reference(case: RoboticsKinematicsAcceptanceCase) -> RoboticsKinematicsSampleBundle:
    return _sample_bundle_by_name(case.sample_name)


def hala_robotics_kinematics_acceptance_run(
    object_handle: RoboticsKinematicsObject,
    cases: Sequence[RoboticsKinematicsAcceptanceCase],
    gate: RoboticsKinematicsAcceptanceGate | None = None,
) -> RoboticsKinematicsAcceptanceSummary:
    _validate_object(object_handle)
    if not cases:
        raise ValueError("at least one acceptance case is required")
    effective_gate = gate or hala_robotics_kinematics_acceptance_gate_default()
    passed_case_count = 0
    max_position_error = 0.0
    max_orientation_error = 0.0
    min_limit_margin = math.inf
    min_condition_estimate = math.inf
    max_runtime_us = 0.0
    diagnostic_tags = []

    for case in cases:
        bundle = _acceptance_case_reference(case)
        if set(case.workflow_lanes) - set(object_handle.workflow_ids):
            diagnostic_tags.append(DIAGNOSTIC_TAGS["workflow_missing"])
        if set(PACKAGE_ENTRY_TARGETS) - set(object_handle.integration_targets):
            diagnostic_tags.append(DIAGNOSTIC_TAGS["integration_missing"])
        if set(ASSET_TARGETS) - set(object_handle.asset_targets):
            diagnostic_tags.append(DIAGNOSTIC_TAGS["asset_missing"])

        _warm_pose_capture_path(object_handle, bundle.joint_values)
        start_ns = time.perf_counter_ns()
        record = hala_robotics_kinematics_capture_pose(object_handle, bundle.joint_values)
        runtime_us = (time.perf_counter_ns() - start_ns) / 1000.0

        position_error = float(
            np.linalg.norm(np.asarray(record.position, dtype=float) - np.asarray(bundle.expected_position, dtype=float))
        )
        orientation_error = _quaternion_error(record.quaternion, bundle.expected_quaternion)

        max_position_error = max(max_position_error, position_error)
        max_orientation_error = max(max_orientation_error, orientation_error)
        min_limit_margin = min(min_limit_margin, record.min_limit_margin)
        min_condition_estimate = min(min_condition_estimate, record.condition_estimate)
        max_runtime_us = max(max_runtime_us, runtime_us)
        diagnostic_tags.extend(record.diagnostic_tags)

        if position_error <= bundle.position_tolerance and orientation_error <= bundle.orientation_tolerance:
            passed_case_count += 1
        else:
            diagnostic_tags.append(DIAGNOSTIC_TAGS["functionality_regression"])
        if runtime_us > bundle.runtime_budget_us:
            diagnostic_tags.append(DIAGNOSTIC_TAGS["runtime_budget_exceeded"])
        if record.condition_estimate < bundle.min_condition_estimate:
            diagnostic_tags.append(DIAGNOSTIC_TAGS["condition_low"])

    passes_functionality = (passed_case_count / len(cases)) >= effective_gate.min_functionality_ratio
    passes_numerical_stability = (
        max_position_error <= effective_gate.max_position_error
        and max_orientation_error <= effective_gate.max_orientation_error
        and min_limit_margin >= effective_gate.min_limit_margin
        and min_condition_estimate >= effective_gate.min_condition_estimate
    )
    passes_performance = max_runtime_us <= effective_gate.max_runtime_us

    if passes_functionality:
        diagnostic_tags.append(DIAGNOSTIC_TAGS["functionality_pass"])
    if passes_numerical_stability:
        diagnostic_tags.append(DIAGNOSTIC_TAGS["stability_pass"])
    if passes_performance:
        diagnostic_tags.append(DIAGNOSTIC_TAGS["performance_pass"])

    return RoboticsKinematicsAcceptanceSummary(
        case_count=len(cases),
        passed_case_count=passed_case_count,
        max_position_error=max_position_error,
        max_orientation_error=max_orientation_error,
        min_limit_margin=min_limit_margin,
        min_condition_estimate=min_condition_estimate,
        max_runtime_us=max_runtime_us,
        diagnostic_tags=_dedupe_preserve(diagnostic_tags),
        passes_functionality=passes_functionality,
        passes_numerical_stability=passes_numerical_stability,
        passes_performance=passes_performance,
    )


def hala_robotics_kinematics_run_acceptance_case_by_index(
    index: int,
    gate: RoboticsKinematicsAcceptanceGate | None = None,
    *,
    include_report: bool = False,
) -> RoboticsKinematicsAcceptanceSummary | Tuple[
    RoboticsKinematicsAcceptanceSummary,
    RoboticsKinematicsExplainReport,
]:
    object_handle, acceptance_case = hala_robotics_kinematics_sample_by_index(index)
    effective_gate = gate or hala_robotics_kinematics_acceptance_gate_default()
    summary = hala_robotics_kinematics_acceptance_run(
        object_handle,
        (acceptance_case,),
        effective_gate,
    )
    if not include_report:
        return summary
    report = hala_robotics_kinematics_report_build(
        object_handle,
        effective_gate,
        summary,
        template_id=acceptance_case.template_id,
    )
    return summary, report


def hala_robotics_kinematics_report_build(
    object_handle: RoboticsKinematicsObject,
    gate: RoboticsKinematicsAcceptanceGate,
    summary: RoboticsKinematicsAcceptanceSummary,
    *,
    template_id: str | None = None,
) -> RoboticsKinematicsExplainReport:
    _validate_object(object_handle)
    position_score = 1.0 if summary.max_position_error <= gate.max_position_error else gate.max_position_error / max(summary.max_position_error, 1.0e-12)
    orientation_score = (
        1.0
        if summary.max_orientation_error <= gate.max_orientation_error
        else gate.max_orientation_error / max(summary.max_orientation_error, 1.0e-12)
    )
    margin_score = 1.0 if summary.min_limit_margin >= gate.min_limit_margin else summary.min_limit_margin / max(gate.min_limit_margin, 1.0e-12)
    condition_score = (
        1.0
        if summary.min_condition_estimate >= gate.min_condition_estimate
        else summary.min_condition_estimate / max(gate.min_condition_estimate, 1.0e-12)
    )
    position_score = float(np.clip(position_score, 0.0, 1.0))
    orientation_score = float(np.clip(orientation_score, 0.0, 1.0))
    margin_score = float(np.clip(margin_score, 0.0, 1.0))
    condition_score = float(np.clip(condition_score, 0.0, 1.0))
    numerical_stability_score = (position_score + orientation_score + margin_score + condition_score) / 4.0
    performance_score = (
        1.0
        if summary.max_runtime_us <= gate.max_runtime_us
        else gate.max_runtime_us / max(summary.max_runtime_us, 1.0)
    )
    performance_score = float(np.clip(performance_score, 0.0, 1.0))
    ready_for_freeze = (
        hala_robotics_kinematics_object_validate(object_handle)
        and summary.passes_functionality
        and summary.passes_numerical_stability
        and summary.passes_performance
    )
    public_contract_level = RoboticsKinematicsCommitmentLevel.PUBLIC if ready_for_freeze else RoboticsKinematicsCommitmentLevel.VALIDATION
    resolved_template_id = template_id or (
        "robotics_kinematics_sensor_mount"
        if "sensor" in object_handle.object_id
        else "robotics_kinematics_dynamics_replay"
        if "dynamics" in object_handle.object_id
        else "robotics_kinematics_teaching"
    )
    summary_text = (
        f"stage={RoboticsKinematicsStage.FOUNDATION_FREEZE.value} "
        f"cases={summary.case_count} pass={summary.passed_case_count} "
        f"pos={summary.max_position_error:.3e} ori={summary.max_orientation_error:.3e} "
        f"cond={summary.min_condition_estimate:.3f} runtime={summary.max_runtime_us:.2f}us "
        f"freeze={'yes' if ready_for_freeze else 'no'}"
    )
    report = RoboticsKinematicsExplainReport(
        report_id=f"{object_handle.object_id}_explain_report",
        object_id=object_handle.object_id,
        template_id=resolved_template_id,
        stage=RoboticsKinematicsStage.FOUNDATION_FREEZE,
        functionality_score=summary.passed_case_count / summary.case_count,
        functionality_threshold=gate.min_functionality_ratio,
        numerical_stability_score=numerical_stability_score,
        numerical_stability_threshold=1.0,
        condition_score=condition_score,
        condition_threshold=gate.min_condition_estimate,
        performance_score=performance_score,
        performance_threshold=1.0,
        ready_for_freeze=ready_for_freeze,
        public_contract_level=public_contract_level,
        summary=summary_text,
        bridge_scope=REFERENCE_SCOPE,
        replacement_plan=REFERENCE_REPLACEMENT,
        exit_condition=REFERENCE_EXIT_CONDITION,
        diagnostic_tags=summary.diagnostic_tags,
        asset_path=f"robot_and_task_result_object_package/{object_handle.object_id}/explain_report",
    )
    _validate_explain_report(report)
    return report


def _package_common(
    package_id: str,
    package_kind: RoboticsKinematicsPackageKind,
    package_path: str,
    payload_assets: Sequence[str],
    object_handle: RoboticsKinematicsObject,
    acceptance_case: RoboticsKinematicsAcceptanceCase,
    report: RoboticsKinematicsExplainReport,
    gate: RoboticsKinematicsAcceptanceGate,
) -> RoboticsKinematicsAssetPackage:
    diagnostic_tags = _dedupe_preserve(tuple(RUNTIME_ALIGNMENT) + ("dual_role_ready",) + tuple(report.diagnostic_tags))
    return RoboticsKinematicsAssetPackage(
        package_id=str(package_id),
        package_kind=package_kind,
        package_path=str(package_path),
        payload_assets=tuple(str(item) for item in payload_assets),
        object_id=object_handle.object_id,
        acceptance_case_id=acceptance_case.case_id,
        report_id=report.report_id,
        acceptance_gate=gate,
        entry_targets=PACKAGE_ENTRY_TARGETS,
        reference_alignment=REFERENCE_ALIGNMENT,
        diagnostic_tags=diagnostic_tags,
        bridge_scope=report.bridge_scope,
        replacement_plan=report.replacement_plan,
        exit_condition=report.exit_condition,
    )


def hala_robotics_kinematics_result_package_init(
    package_id: str,
    object_handle: RoboticsKinematicsObject,
    acceptance_case: RoboticsKinematicsAcceptanceCase,
    report: RoboticsKinematicsExplainReport,
    gate: RoboticsKinematicsAcceptanceGate,
) -> RoboticsKinematicsAssetPackage:
    bundle = _acceptance_case_reference(acceptance_case)
    return _package_common(
        package_id,
        RoboticsKinematicsPackageKind.RESULT,
        bundle.result_package_path,
        (object_handle.asset_path, report.asset_path),
        object_handle,
        acceptance_case,
        report,
        gate,
    )


def hala_robotics_kinematics_cache_package_init(
    package_id: str,
    object_handle: RoboticsKinematicsObject,
    acceptance_case: RoboticsKinematicsAcceptanceCase,
    pose_record: RoboticsKinematicsPoseRecord,
    report: RoboticsKinematicsExplainReport,
    gate: RoboticsKinematicsAcceptanceGate,
) -> RoboticsKinematicsAssetPackage:
    bundle = _acceptance_case_reference(acceptance_case)
    return _package_common(
        package_id,
        RoboticsKinematicsPackageKind.CACHE,
        bundle.cache_package_path,
        (object_handle.joint_parameter_table.asset_path, pose_record.asset_path),
        object_handle,
        acceptance_case,
        report,
        gate,
    )


def hala_robotics_kinematics_scenario_package_init(
    package_id: str,
    object_handle: RoboticsKinematicsObject,
    acceptance_case: RoboticsKinematicsAcceptanceCase,
    report: RoboticsKinematicsExplainReport,
    gate: RoboticsKinematicsAcceptanceGate,
) -> RoboticsKinematicsAssetPackage:
    bundle = _acceptance_case_reference(acceptance_case)
    return _package_common(
        package_id,
        RoboticsKinematicsPackageKind.SCENARIO,
        bundle.scenario_package_path,
        (acceptance_case.asset_path,),
        object_handle,
        acceptance_case,
        report,
        gate,
    )


def _sample_package_diagnostics(sample: RoboticsKinematicsPublicSamplePackage) -> Tuple[DiagnosticRecord, ...]:
    if sample.explain_report.ready_for_freeze:
        return (
            _diagnostic_info(
                "HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_ACCEPTED",
                "robotics kinematics public sample passed the frozen acceptance gates",
                sample_id=sample.sample_id,
                package_path=sample.result_package.package_path,
            ),
        )
    return (
        _diagnostic_warning(
            "HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_PENDING",
            "robotics kinematics public sample did not pass the frozen acceptance gates",
            sample_id=sample.sample_id,
            package_path=sample.result_package.package_path,
        ),
    )


def _public_sample_package_from_case(
    case: RoboticsKinematicsAcceptanceCase,
) -> RoboticsKinematicsPublicSamplePackage:
    bundle = _acceptance_case_reference(case)
    object_handle = _object_from_sample_bundle(bundle)
    gate = hala_robotics_kinematics_acceptance_gate_default()
    pose_record = hala_robotics_kinematics_capture_pose(object_handle, bundle.joint_values)
    summary = hala_robotics_kinematics_acceptance_run(object_handle, (case,), gate)
    report = hala_robotics_kinematics_report_build(
        object_handle,
        gate,
        summary,
        template_id=case.template_id,
    )
    sample = RoboticsKinematicsPublicSamplePackage(
        sample_id=case.case_id,
        title=case.title,
        workflow_role=case.workflow_role,
        description=case.description,
        asset_path=case.asset_path,
        template_id=case.template_id,
        scenario=case.scenario,
        kinematics_object=object_handle,
        pose_record=pose_record,
        explain_report=report,
        result_package=hala_robotics_kinematics_result_package_init(
            f"{case.sample_name}_result_package",
            object_handle,
            case,
            report,
            gate,
        ),
        cache_package=hala_robotics_kinematics_cache_package_init(
            f"{case.sample_name}_cache_package",
            object_handle,
            case,
            pose_record,
            report,
            gate,
        ),
        scenario_package=hala_robotics_kinematics_scenario_package_init(
            f"{case.sample_name}_scenario_package",
            object_handle,
            case,
            report,
            gate,
        ),
        diagnostics=(),
    )
    return RoboticsKinematicsPublicSamplePackage(
        sample_id=sample.sample_id,
        title=sample.title,
        workflow_role=sample.workflow_role,
        description=sample.description,
        asset_path=sample.asset_path,
        template_id=sample.template_id,
        scenario=sample.scenario,
        kinematics_object=sample.kinematics_object,
        pose_record=sample.pose_record,
        explain_report=sample.explain_report,
        result_package=sample.result_package,
        cache_package=sample.cache_package,
        scenario_package=sample.scenario_package,
        diagnostics=_sample_package_diagnostics(sample),
    )


def _public_sample_package_build_uncached(
    index: int,
) -> RoboticsKinematicsPublicSamplePackage:
    contracts = hala_robotics_kinematics_public_sample_contracts()
    normalized_index = int(index)
    if normalized_index < 0 or normalized_index >= len(contracts):
        raise IndexError("public sample package index out of range")

    contract = contracts[normalized_index]
    case = hala_robotics_kinematics_acceptance_case_find(contract.sample_id)
    if case is None:
        raise KeyError(f"missing acceptance case for public sample contract: {contract.sample_id}")
    return _public_sample_package_from_case(case)


def hala_robotics_kinematics_public_sample_package_build(
    index: int,
) -> RoboticsKinematicsPublicSamplePackage:
    packages = hala_robotics_kinematics_public_sample_packages()
    normalized_index = int(index)
    if normalized_index < 0 or normalized_index >= len(packages):
        raise IndexError("public sample package index out of range")
    return packages[normalized_index]


@lru_cache(maxsize=2)
def hala_robotics_kinematics_public_sample_packages(
    *,
    public_only: bool = True,
) -> Tuple[RoboticsKinematicsPublicSamplePackage, ...]:
    if public_only:
        return tuple(
            _public_sample_package_build_uncached(index)
            for index in range(len(hala_robotics_kinematics_public_sample_contracts()))
        )

    return tuple(
        _public_sample_package_from_case(case)
        for case in hala_robotics_kinematics_acceptance_cases(public_only=False)
    )


def hala_robotics_kinematics_public_sample_package_count(*, public_only: bool = True) -> int:
    if public_only:
        return len(hala_robotics_kinematics_public_sample_packages())
    return len(hala_robotics_kinematics_public_sample_packages(public_only=False))


def hala_robotics_kinematics_public_sample_package_at(
    index: int,
    *,
    public_only: bool = True,
) -> RoboticsKinematicsPublicSamplePackage | None:
    if public_only:
        packages = hala_robotics_kinematics_public_sample_packages()
    else:
        packages = hala_robotics_kinematics_public_sample_packages(public_only=False)
    normalized_index = int(index)
    if normalized_index < 0 or normalized_index >= len(packages):
        return None
    return packages[normalized_index]


def hala_robotics_kinematics_public_sample_package_find(
    sample_id: str,
    *,
    public_only: bool = True,
) -> RoboticsKinematicsPublicSamplePackage | None:
    if public_only:
        packages = hala_robotics_kinematics_public_sample_packages()
    else:
        packages = hala_robotics_kinematics_public_sample_packages(public_only=False)
    return _find_by_attr(
        packages,
        "sample_id",
        sample_id,
    )


def hala_robotics_kinematics_default_public_sample_id_for_workflow(workflow_id: str) -> str | None:
    return _workflow_default_public_sample_id(workflow_id)


def hala_robotics_kinematics_default_public_sample_contract_for_workflow(
    workflow_id: str,
) -> RoboticsKinematicsPublicSampleContract | None:
    sample_id = _workflow_default_public_sample_id(workflow_id)
    if sample_id is None:
        return None
    return hala_robotics_kinematics_public_sample_contract_find(sample_id)


def hala_robotics_kinematics_default_public_sample_package_for_workflow(
    workflow_id: str,
    *,
    public_only: bool = True,
) -> RoboticsKinematicsPublicSamplePackage | None:
    sample_id = _workflow_default_public_sample_id(workflow_id)
    if sample_id is None:
        return None
    return hala_robotics_kinematics_public_sample_package_find(
        sample_id,
        public_only=public_only,
    )


def _public_sample_manifest_from_package(
    package: RoboticsKinematicsPublicSamplePackage,
) -> RoboticsKinematicsPublicSampleManifest:
    case = hala_robotics_kinematics_acceptance_case_find(package.sample_id)
    if case is None:
        raise KeyError(f"missing acceptance case for public sample package: {package.sample_id}")

    bundle = _acceptance_case_reference(case)
    contract = hala_robotics_kinematics_public_sample_contract_find(package.sample_id)
    result_cache_scenario_package = _result_cache_scenario_package_from_public_sample_package(package)
    required_objects = (
        contract.required_objects
        if contract is not None
        else tuple(object_id for object_id in hala_robotics_kinematics_frozen_object_ids())
    )
    integration_targets = (
        contract.integration_targets if contract is not None else package.result_package.entry_targets
    )
    reference_profile = (
        contract.reference_profile if contract is not None else bundle.reference_profile
    )
    sample_name = contract.sample_name if contract is not None else bundle.sample_name
    return RoboticsKinematicsPublicSampleManifest(
        manifest_id=f"{package.sample_id}.manifest",
        stage=case.stage,
        sample_id=package.sample_id,
        sample_name=sample_name,
        title=package.title,
        description=package.description,
        workflow_role=package.workflow_role,
        scenario=package.scenario,
        sample_kind=bundle.sample_kind,
        template_id=package.template_id,
        reference_profile=reference_profile,
        asset_path=package.asset_path,
        ready_for_freeze=package.explain_report.ready_for_freeze,
        bridge_scope=package.result_package.bridge_scope,
        integration_targets=tuple(integration_targets),
        workspace_entry_id=hala_robotics_kinematics_workspace_entry_id(),
        required_objects=tuple(required_objects),
        kinematics_object=package.kinematics_object,
        joint_parameter_table=package.kinematics_object.joint_parameter_table,
        pose_record=package.pose_record,
        explain_report=package.explain_report,
        result_package=package.result_package,
        cache_package=package.cache_package,
        scenario_package=package.scenario_package,
        result_cache_scenario_package=result_cache_scenario_package,
        diagnostics=package.diagnostics,
    )


@lru_cache(maxsize=2)
def hala_robotics_kinematics_public_sample_manifests(
    *,
    public_only: bool = True,
) -> Tuple[RoboticsKinematicsPublicSampleManifest, ...]:
    return tuple(
        _public_sample_manifest_from_package(package)
        for package in hala_robotics_kinematics_public_sample_packages(public_only=public_only)
    )


def hala_robotics_kinematics_public_sample_manifest_count(*, public_only: bool = True) -> int:
    if public_only:
        return len(hala_robotics_kinematics_public_sample_manifests())
    return len(hala_robotics_kinematics_public_sample_manifests(public_only=False))


def hala_robotics_kinematics_public_sample_manifest_at(
    index: int,
    *,
    public_only: bool = True,
) -> RoboticsKinematicsPublicSampleManifest | None:
    if public_only:
        manifests = hala_robotics_kinematics_public_sample_manifests()
    else:
        manifests = hala_robotics_kinematics_public_sample_manifests(public_only=False)
    normalized_index = int(index)
    if normalized_index < 0 or normalized_index >= len(manifests):
        return None
    return manifests[normalized_index]


def hala_robotics_kinematics_public_sample_manifest_find(
    sample_id: str,
    *,
    public_only: bool = True,
) -> RoboticsKinematicsPublicSampleManifest | None:
    if public_only:
        manifests = hala_robotics_kinematics_public_sample_manifests()
    else:
        manifests = hala_robotics_kinematics_public_sample_manifests(public_only=False)
    return _find_by_attr(
        manifests,
        "sample_id",
        sample_id,
    )


def hala_robotics_kinematics_public_sample_manifest(
    sample_id: str,
    *,
    public_only: bool = True,
) -> RoboticsKinematicsPublicSampleManifest | None:
    return hala_robotics_kinematics_public_sample_manifest_find(
        sample_id,
        public_only=public_only,
    )


def hala_robotics_kinematics_default_public_sample_manifest_for_workflow(
    workflow_id: str,
    *,
    public_only: bool = True,
) -> RoboticsKinematicsPublicSampleManifest | None:
    sample_id = _workflow_default_public_sample_id(workflow_id)
    if sample_id is None:
        return None
    return hala_robotics_kinematics_public_sample_manifest_find(
        sample_id,
        public_only=public_only,
    )


def hala_robotics_kinematics_public_sample_manifest_json(
    sample_id: str,
    *,
    public_only: bool = True,
) -> str:
    manifest = hala_robotics_kinematics_public_sample_manifest_find(
        sample_id,
        public_only=public_only,
    )
    if manifest is None:
        raise KeyError(f"unknown public sample manifest: {sample_id}")
    return json.dumps(_plain_value(manifest), indent=2, sort_keys=True)


def _public_sample_manifest_from_json_payload(
    payload: Mapping[str, Any],
) -> RoboticsKinematicsPublicSampleManifest:
    sample_id = str(payload.get("sample_id", ""))
    if not sample_id:
        raise ValueError("public sample manifest payload must include sample_id")
    manifest = hala_robotics_kinematics_public_sample_manifest_find(
        sample_id,
        public_only=False,
    )
    if manifest is None:
        raise KeyError(f"unknown public sample manifest: {sample_id}")
    if dict(payload) != _plain_value(manifest):
        raise ValueError(
            "public sample manifest payload drifts from the frozen workspace-entry contract"
        )
    return manifest


def _frozen_package_inventory_from_asset_package(
    package: RoboticsKinematicsAssetPackage,
) -> RoboticsKinematicsFrozenPackageInventory:
    return RoboticsKinematicsFrozenPackageInventory(
        package_kind=package.package_kind,
        package_path=package.package_path,
        payload_assets=package.payload_assets,
    )


def _frozen_package_inventory_from_payload(
    payload: Mapping[str, Any],
) -> RoboticsKinematicsFrozenPackageInventory:
    return RoboticsKinematicsFrozenPackageInventory(
        package_kind=RoboticsKinematicsPackageKind(str(payload["package_kind"])),
        package_path=str(payload["package_path"]),
        payload_assets=tuple(str(item) for item in payload.get("payload_assets", ())),
    )


def _result_cache_scenario_package_from_public_sample_package(
    package: RoboticsKinematicsPublicSamplePackage,
) -> RoboticsKinematicsResultCacheScenarioPackage:
    contract = hala_robotics_kinematics_public_sample_contract_find(package.sample_id)
    sample_name = contract.sample_name if contract is not None else package.sample_id
    return RoboticsKinematicsResultCacheScenarioPackage(
        sample_id=package.sample_id,
        sample_name=sample_name,
        template_id=package.template_id,
        asset_path=package.asset_path,
        ready_for_freeze=package.explain_report.ready_for_freeze,
        bridge_scope=package.result_package.bridge_scope,
        entry_targets=package.result_package.entry_targets,
        result_package=_frozen_package_inventory_from_asset_package(package.result_package),
        cache_package=_frozen_package_inventory_from_asset_package(package.cache_package),
        scenario_package=_frozen_package_inventory_from_asset_package(package.scenario_package),
    )


def _result_cache_scenario_package_from_payload(
    payload: Mapping[str, Any],
) -> RoboticsKinematicsResultCacheScenarioPackage:
    return RoboticsKinematicsResultCacheScenarioPackage(
        sample_id=str(payload["sample_id"]),
        sample_name=str(payload["sample_name"]),
        template_id=str(payload["template_id"]),
        asset_path=str(payload["asset_path"]),
        ready_for_freeze=bool(payload.get("ready_for_freeze", False)),
        bridge_scope=str(payload.get("bridge_scope", "")),
        entry_targets=tuple(str(item) for item in payload.get("entry_targets", ())),
        result_package=_frozen_package_inventory_from_payload(payload.get("result_package", {})),
        cache_package=_frozen_package_inventory_from_payload(payload.get("cache_package", {})),
        scenario_package=_frozen_package_inventory_from_payload(payload.get("scenario_package", {})),
    )


@lru_cache(maxsize=2)
def hala_robotics_kinematics_result_cache_scenario_packages(
    *,
    public_only: bool = True,
) -> Tuple[RoboticsKinematicsResultCacheScenarioPackage, ...]:
    if public_only:
        configured = _workspace_entry_asset().get("result_cache_scenario_packages", ())
        if configured:
            return tuple(
                _result_cache_scenario_package_from_payload(item) for item in configured
            )
    return tuple(
        _result_cache_scenario_package_from_public_sample_package(sample)
        for sample in hala_robotics_kinematics_public_sample_packages(public_only=public_only)
    )


def hala_robotics_kinematics_result_cache_scenario_package_count(
    *,
    public_only: bool = True,
) -> int:
    if public_only:
        return len(hala_robotics_kinematics_result_cache_scenario_packages())
    return len(hala_robotics_kinematics_result_cache_scenario_packages(public_only=False))


def hala_robotics_kinematics_result_cache_scenario_package_at(
    index: int,
    *,
    public_only: bool = True,
) -> RoboticsKinematicsResultCacheScenarioPackage | None:
    if public_only:
        packages = hala_robotics_kinematics_result_cache_scenario_packages()
    else:
        packages = hala_robotics_kinematics_result_cache_scenario_packages(public_only=False)
    normalized_index = int(index)
    if normalized_index < 0 or normalized_index >= len(packages):
        return None
    return packages[normalized_index]


def hala_robotics_kinematics_result_cache_scenario_package_find(
    sample_id: str,
    *,
    public_only: bool = True,
) -> RoboticsKinematicsResultCacheScenarioPackage | None:
    if public_only:
        packages = hala_robotics_kinematics_result_cache_scenario_packages()
    else:
        packages = hala_robotics_kinematics_result_cache_scenario_packages(public_only=False)
    return _find_by_attr(
        packages,
        "sample_id",
        sample_id,
    )


def hala_robotics_kinematics_result_cache_scenario_package_ready(
    package: RoboticsKinematicsResultCacheScenarioPackage,
) -> bool:
    contract = hala_robotics_kinematics_public_sample_contract_find(package.sample_id)
    return (
        contract is not None
        and package.ready_for_freeze
        and package.sample_name == contract.sample_name
        and package.template_id == contract.template_id
        and package.asset_path == contract.asset_path
        and bool(package.bridge_scope)
        and package.entry_targets == contract.integration_targets
        and package.result_package.package_kind == RoboticsKinematicsPackageKind.RESULT
        and package.result_package.package_path == contract.result_package_path
        and bool(package.result_package.payload_assets)
        and package.cache_package.package_kind == RoboticsKinematicsPackageKind.CACHE
        and package.cache_package.package_path == contract.cache_package_path
        and bool(package.cache_package.payload_assets)
        and package.scenario_package.package_kind == RoboticsKinematicsPackageKind.SCENARIO
        and package.scenario_package.package_path == contract.scenario_package_path
        and package.scenario_package.payload_assets == (contract.asset_path,)
    )


def hala_robotics_kinematics_workspace_handoff_bundle_ready(
    bundle: RoboticsKinematicsWorkspaceHandoffBundle,
) -> bool:
    manifest = bundle.manifest
    handoff = bundle.handoff
    route = bundle.route
    package = bundle.result_cache_scenario_package
    return (
        bool(bundle.bundle_id)
        and bundle.entry_id == hala_robotics_kinematics_workspace_entry_id()
        and bundle.target == handoff.target == route.target
        and bundle.ready_for_dispatch
        and manifest.ready_for_freeze
        and hala_robotics_kinematics_workspace_handoff_ready(handoff)
        and route.route_id == handoff.route_id
        and route.required_objects == manifest.required_objects
        and route.package_kinds == handoff.package_kinds
        and manifest.workspace_entry_id == bundle.entry_id
        and manifest.sample_id in handoff.public_sample_ids
        and bundle.target in manifest.integration_targets
        and package.entry_targets == manifest.integration_targets
        and bundle.target in package.entry_targets
        and hala_robotics_kinematics_result_cache_scenario_package_ready(package)
    )


def hala_robotics_kinematics_workspace_handoff_bundle_from_manifest(
    manifest: RoboticsKinematicsPublicSampleManifest,
    target: str,
) -> RoboticsKinematicsWorkspaceHandoffBundle:
    handoff = hala_robotics_kinematics_workspace_handoff_for_target(target)
    if handoff is None:
        raise KeyError(f"unknown robotics kinematics workspace handoff target: {target}")
    route = hala_robotics_kinematics_workspace_entry_route_find(handoff.route_id)
    if route is None:
        raise ValueError(f"workspace handoff route is missing for target: {target}")
    if target not in manifest.integration_targets:
        raise ValueError(
            f"public sample manifest {manifest.sample_id} does not target workspace handoff {target}"
        )
    if manifest.workspace_entry_id != handoff.entry_id:
        raise ValueError(
            "public sample manifest workspace entry does not match the frozen handoff entry"
        )
    if manifest.required_objects != route.required_objects:
        raise ValueError(
            "public sample manifest required objects drift from the frozen workspace route"
        )
    if manifest.sample_id not in handoff.public_sample_ids:
        raise ValueError(
            "public sample manifest is not declared in the frozen workspace handoff sample set"
        )
    result_cache_scenario_package = manifest.result_cache_scenario_package
    if not hala_robotics_kinematics_result_cache_scenario_package_ready(
        result_cache_scenario_package
    ):
        raise ValueError(
            "public sample manifest result/cache/scenario package inventory is not ready for handoff"
        )
    diagnostics = (
        _diagnostic_info(
            "robotics_kinematics_workspace_handoff_bundle_ready",
            "robotics kinematics public sample manifest is ready for whole-machine handoff",
            sample_id=manifest.sample_id,
            target=target,
            route_id=route.route_id,
        ),
    )
    bundle = RoboticsKinematicsWorkspaceHandoffBundle(
        bundle_id=f"{manifest.sample_id}@{target}",
        entry_id=manifest.workspace_entry_id,
        target=str(target),
        route=route,
        handoff=handoff,
        manifest=manifest,
        result_cache_scenario_package=result_cache_scenario_package,
        diagnostics=diagnostics,
        ready_for_dispatch=True,
    )
    if not hala_robotics_kinematics_workspace_handoff_bundle_ready(bundle):
        raise ValueError(
            "robotics kinematics workspace handoff bundle failed frozen dispatch validation"
        )
    return bundle


def hala_robotics_kinematics_workspace_handoff_bundle_build(
    sample_id: str,
    target: str,
    *,
    public_only: bool = True,
) -> RoboticsKinematicsWorkspaceHandoffBundle:
    manifest = hala_robotics_kinematics_public_sample_manifest_find(
        sample_id,
        public_only=public_only,
    )
    if manifest is None:
        raise KeyError(f"unknown robotics kinematics public sample manifest: {sample_id}")
    return hala_robotics_kinematics_workspace_handoff_bundle_from_manifest(manifest, target)


def hala_robotics_kinematics_default_public_sample_workspace_handoff_bundle_for_workflow(
    workflow_id: str,
    target: str,
    *,
    public_only: bool = True,
) -> RoboticsKinematicsWorkspaceHandoffBundle:
    manifest = hala_robotics_kinematics_default_public_sample_manifest_for_workflow(
        workflow_id,
        public_only=public_only,
    )
    if manifest is None:
        raise KeyError(f"unknown robotics kinematics workflow entry: {workflow_id}")
    return hala_robotics_kinematics_workspace_handoff_bundle_from_manifest(manifest, target)


def hala_robotics_kinematics_workflow_entry_request_build(
    workflow_id: str,
    target: str,
    *,
    public_only: bool = True,
) -> RoboticsKinematicsWorkflowEntryRequest:
    bundle = hala_robotics_kinematics_default_public_sample_workspace_handoff_bundle_for_workflow(
        workflow_id,
        target,
        public_only=public_only,
    )
    manifest = bundle.manifest
    package = bundle.result_cache_scenario_package
    diagnostics = bundle.diagnostics + (
        _diagnostic_info(
            "robotics_kinematics_workflow_entry_request_ready",
            "robotics kinematics workflow entry request is bound to the frozen public sample and workspace handoff",
            workflow_id=workflow_id,
            sample_id=manifest.sample_id,
            target=target,
        ),
    )
    request = RoboticsKinematicsWorkflowEntryRequest(
        request_id=f"{workflow_id}@{target}",
        workflow_id=str(workflow_id),
        target=str(target),
        sample_id=manifest.sample_id,
        sample_name=manifest.sample_name,
        entry_id=bundle.entry_id,
        route_id=bundle.route.route_id,
        handoff_id=bundle.handoff.handoff_id,
        required_objects=manifest.required_objects,
        result_package_path=package.result_package.package_path,
        cache_package_path=package.cache_package.package_path,
        scenario_package_path=package.scenario_package.package_path,
        bridge_scope=package.bridge_scope,
        diagnostics=diagnostics,
        ready_for_dispatch=bundle.ready_for_dispatch
        and hala_robotics_kinematics_workspace_handoff_bundle_ready(bundle),
    )
    if not request.ready_for_dispatch:
        raise ValueError(
            "robotics kinematics workflow entry request failed frozen dispatch validation"
        )
    return request


def hala_robotics_kinematics_workflow_entry_request_json(
    workflow_id: str,
    target: str,
    *,
    public_only: bool = True,
) -> str:
    request = hala_robotics_kinematics_workflow_entry_request_build(
        workflow_id,
        target,
        public_only=public_only,
    )
    return json.dumps(_plain_value(request), indent=2, sort_keys=True)


def hala_robotics_kinematics_workspace_handoff_bundle_from_manifest_json(
    manifest_json: str,
    target: str,
) -> RoboticsKinematicsWorkspaceHandoffBundle:
    return hala_robotics_kinematics_workspace_handoff_bundle_from_manifest(
        _public_sample_manifest_from_json_payload(json.loads(manifest_json)),
        target,
    )


def _result_cache_scenario_package_inventory_entry(
    package: RoboticsKinematicsResultCacheScenarioPackage,
) -> Dict[str, Any]:
    return {
        "sample_name": package.sample_name,
        "template_id": package.template_id,
        "asset_path": package.asset_path,
        "ready_for_freeze": package.ready_for_freeze,
        "bridge_scope": package.bridge_scope,
        "entry_targets": package.entry_targets,
        "result_package": {
            "package_kind": package.result_package.package_kind.value,
            "package_path": package.result_package.package_path,
            "payload_assets": package.result_package.payload_assets,
        },
        "cache_package": {
            "package_kind": package.cache_package.package_kind.value,
            "package_path": package.cache_package.package_path,
            "payload_assets": package.cache_package.payload_assets,
        },
        "scenario_package": {
            "package_kind": package.scenario_package.package_kind.value,
            "package_path": package.scenario_package.package_path,
            "payload_assets": package.scenario_package.payload_assets,
        },
    }


@lru_cache(maxsize=2)
def hala_robotics_kinematics_public_sample_inventory(
    *,
    public_only: bool = True,
) -> Tuple[RoboticsKinematicsPublicSampleInventory, ...]:
    configured = _workspace_entry_asset().get("public_sample_packages", ())
    if configured:
        return tuple(
            RoboticsKinematicsPublicSampleInventory(
                sample_id=str(item["sample_id"]),
                sample_name=str(item["sample_name"]),
                template_id=str(item["template_id"]),
                asset_path=str(item["asset_path"]),
                ready_for_freeze=bool(item.get("ready_for_freeze", False)),
                bridge_scope=str(item.get("bridge_scope", "")),
                entry_targets=tuple(str(name) for name in item.get("entry_targets", ())),
                result_package_path=str(item.get("package_inventory", {}).get("result", {}).get("package_path", "")),
                result_payload_assets=tuple(
                    str(name)
                    for name in item.get("package_inventory", {}).get("result", {}).get("payload_assets", ())
                ),
                cache_package_path=str(item.get("package_inventory", {}).get("cache", {}).get("package_path", "")),
                cache_payload_assets=tuple(
                    str(name)
                    for name in item.get("package_inventory", {}).get("cache", {}).get("payload_assets", ())
                ),
                scenario_package_path=str(item.get("package_inventory", {}).get("scenario", {}).get("package_path", "")),
                scenario_payload_assets=tuple(
                    str(name)
                    for name in item.get("package_inventory", {}).get("scenario", {}).get("payload_assets", ())
                ),
            )
            for item in configured
        )

    contracts = {
        contract.sample_id: contract
        for contract in hala_robotics_kinematics_public_sample_contracts()
    }
    return tuple(
        RoboticsKinematicsPublicSampleInventory(
            sample_id=sample.sample_id,
            sample_name=contracts[sample.sample_id].sample_name,
            template_id=sample.template_id,
            asset_path=sample.asset_path,
            ready_for_freeze=sample.explain_report.ready_for_freeze,
            bridge_scope=sample.result_package.bridge_scope,
            entry_targets=sample.result_package.entry_targets,
            result_package_path=sample.result_package.package_path,
            result_payload_assets=sample.result_package.payload_assets,
            cache_package_path=sample.cache_package.package_path,
            cache_payload_assets=sample.cache_package.payload_assets,
            scenario_package_path=sample.scenario_package.package_path,
            scenario_payload_assets=sample.scenario_package.payload_assets,
        )
        for sample in hala_robotics_kinematics_public_sample_packages(public_only=public_only)
        if sample.sample_id in contracts
    )


def hala_robotics_kinematics_public_sample_inventory_count(*, public_only: bool = True) -> int:
    if public_only:
        return len(hala_robotics_kinematics_public_sample_inventory())
    return len(hala_robotics_kinematics_public_sample_inventory(public_only=False))


def hala_robotics_kinematics_public_sample_inventory_at(
    index: int,
    *,
    public_only: bool = True,
) -> RoboticsKinematicsPublicSampleInventory | None:
    if public_only:
        inventory = hala_robotics_kinematics_public_sample_inventory()
    else:
        inventory = hala_robotics_kinematics_public_sample_inventory(public_only=False)
    normalized_index = int(index)
    if normalized_index < 0 or normalized_index >= len(inventory):
        return None
    return inventory[normalized_index]


def hala_robotics_kinematics_public_sample_inventory_find(
    sample_id: str,
) -> RoboticsKinematicsPublicSampleInventory | None:
    return _find_by_attr(hala_robotics_kinematics_public_sample_inventory(), "sample_id", sample_id)


def hala_robotics_kinematics_public_sample_inventory_entry(
    sample_id: str,
) -> RoboticsKinematicsPublicSampleInventory | None:
    return hala_robotics_kinematics_public_sample_inventory_find(sample_id)


def _build_foundation_readiness(
    *,
    asset: Mapping[str, Any],
    stage_manifest: RoboticsKinematicsStageManifest,
    workflows: Sequence[RoboticsKinematicsWorkflowContract],
    route_contracts: Sequence[RoboticsKinematicsWorkspaceEntryRoute],
    public_sample_contracts: Sequence[RoboticsKinematicsPublicSampleContract],
    public_sample_packages: Sequence[RoboticsKinematicsPublicSamplePackage],
    shared_reuse_points: Sequence[RoboticsKinematicsSharedFoundationReusePoint],
    external_bridges: Sequence[RoboticsKinematicsExternalBridge],
    bridge_policy: Mapping[str, str],
    hardware_evaluation_lanes: Sequence[str],
    promotion_rules: Sequence[RoboticsKinematicsPromotionRule],
) -> RoboticsKinematicsFoundationReadiness:
    frozen_objects = {str(item) for item in asset.get("frozen_objects", ())}
    workflow_ids = {item.workflow_id for item in workflows}
    integration_targets = set(str(item) for item in asset.get("integration_targets", PACKAGE_ENTRY_TARGETS))
    backflow_targets = set(str(item) for item in asset.get("foundation_backflow_targets", ()))
    sample_package_map = {sample.sample_id: sample for sample in public_sample_packages}
    promotion_rule_map = {rule.capability_id: rule for rule in promotion_rules}
    hardware_profile = _hardware_promotion_profile()

    expected_workflows = set(str(item["workflow_id"]) for item in asset.get("workflows_served", ()))
    expected_hardware_lanes = _dedupe_preserve(
        tuple(
            item
            for item in (
                str(hardware_profile.get("reference_lane", "")).strip(),
                *(
                    str(entry.get("lane_id", "")).strip()
                    for entry in hardware_profile.get("lanes", ())
                ),
            )
            if item
        )
    )
    expected_promotion_rules = {
        "inverse_kinematics",
        *(
            str(entry.get("lane_id", "")).strip()
            for entry in hardware_profile.get("lanes", ())
            if str(entry.get("lane_id", "")).strip()
        ),
    }

    ready_shared_reuse_count = sum(
        1
        for point in shared_reuse_points
        if _shared_reuse_point_ready(point, workflow_ids, frozen_objects, backflow_targets)
    )
    ready_route_count = sum(
        1
        for route in route_contracts
        if _workspace_route_ready(route, tuple(integration_targets), frozen_objects)
    )
    ready_sample_contract_count = sum(
        1
        for contract in public_sample_contracts
        if _public_sample_contract_ready(contract, sample_package_map, integration_targets, frozen_objects)
    )
    ready_bridge_count = sum(1 for bridge in external_bridges if _external_bridge_ready(bridge))
    accepted_public_sample_count = sum(
        1 for sample in public_sample_packages if sample.explain_report.ready_for_freeze
    )
    stage_manifest_ready, stage_manifest_context = _stage_manifest_alignment(
        stage_manifest,
        workflow_ids=workflow_ids,
        integration_targets=integration_targets,
        asset_pack_ids={pack.pack_id for pack in hala_robotics_kinematics_formal_asset_packs()},
        reference_profiles=REFERENCE_PROFILES,
        promotion_rules=promotion_rules,
    )

    frozen_object_coverage_ratio = _safe_ratio(
        len({item.object_id for item in hala_robotics_kinematics_formal_objects()} & frozen_objects),
        len(frozen_objects),
    )
    workflow_coverage_ratio = _safe_ratio(
        len(workflow_ids & expected_workflows),
        len(expected_workflows),
    )
    public_sample_contract_coverage_ratio = _safe_ratio(
        ready_sample_contract_count,
        len(public_sample_contracts),
    )
    public_sample_acceptance_pass_ratio = _safe_ratio(
        accepted_public_sample_count,
        len(public_sample_packages),
    )
    workspace_route_coverage_ratio = _safe_ratio(ready_route_count, len(route_contracts))
    shared_reuse_coverage_ratio = _safe_ratio(
        ready_shared_reuse_count,
        len(shared_reuse_points),
    )
    bridge_exit_coverage_ratio = _safe_ratio(ready_bridge_count, len(external_bridges))
    hardware_lane_coverage_ratio = _safe_ratio(
        len(set(hardware_evaluation_lanes) & set(expected_hardware_lanes)),
        len(expected_hardware_lanes),
    )
    promotion_rule_coverage_ratio = _safe_ratio(
        len(set(promotion_rule_map) & expected_promotion_rules),
        len(expected_promotion_rules),
    )

    min_condition_estimate = min(
        (sample.pose_record.condition_estimate for sample in public_sample_packages),
        default=0.0,
    )
    min_performance_score = min(
        (sample.explain_report.performance_score for sample in public_sample_packages),
        default=0.0,
    )

    inverse_rule = promotion_rule_map.get("inverse_kinematics")
    promotion_target = (
        inverse_rule.target_stage
        if inverse_rule is not None
        else RoboticsKinematicsStage.FIRST_BATCH
    )
    gate_statuses = {
        "formal_object_coverage": frozen_object_coverage_ratio >= 1.0,
        "workflow_coverage": workflow_coverage_ratio >= 1.0,
        "public_sample_contracts_frozen": public_sample_contract_coverage_ratio >= 1.0,
        "public_samples_accepted": public_sample_acceptance_pass_ratio >= 1.0,
        "workspace_route_coverage": workspace_route_coverage_ratio >= 1.0,
        "shared_foundation_reuse": shared_reuse_coverage_ratio >= 1.0,
        "bridge_exit_ready": (
            bridge_exit_coverage_ratio >= 1.0 and _bridge_policy_ready(bridge_policy)
        ),
        "hardware_lane_inventory": hardware_lane_coverage_ratio >= 1.0,
        "promotion_rule_inventory": promotion_rule_coverage_ratio >= 1.0,
        "stage_manifest_alignment": stage_manifest_ready,
    }
    blocking_items = tuple(key for key, value in gate_statuses.items() if not value)
    promotion_ready = not blocking_items

    diagnostics = [
        _diagnostic_info(
            "HALA_ROBOTICS_KINEMATICS_FOUNDATION_READINESS_METRICS",
            "robotics kinematics readiness ratios summarize the frozen workspace, samples, bridges, and promotion lanes",
            frozen_object_coverage_ratio=frozen_object_coverage_ratio,
            workflow_coverage_ratio=workflow_coverage_ratio,
            public_sample_contract_coverage_ratio=public_sample_contract_coverage_ratio,
            public_sample_acceptance_pass_ratio=public_sample_acceptance_pass_ratio,
            workspace_route_coverage_ratio=workspace_route_coverage_ratio,
            shared_reuse_coverage_ratio=shared_reuse_coverage_ratio,
            bridge_exit_coverage_ratio=bridge_exit_coverage_ratio,
            hardware_lane_coverage_ratio=hardware_lane_coverage_ratio,
            promotion_rule_coverage_ratio=promotion_rule_coverage_ratio,
            min_condition_estimate=min_condition_estimate,
            min_performance_score=min_performance_score,
            stage_manifest_alignment=stage_manifest_ready,
        ),
    ]
    diagnostics.append(
        _diagnostic_info(
            "HALA_ROBOTICS_KINEMATICS_STAGE_MANIFEST_READY",
            "robotics kinematics stage manifest matches the frozen workflow, asset-pack, and promotion-lane commitments",
            **stage_manifest_context,
        )
        if stage_manifest_ready
        else _diagnostic_warning(
            "HALA_ROBOTICS_KINEMATICS_STAGE_MANIFEST_MISMATCH",
            "robotics kinematics stage manifest drifts from the frozen workflow, asset-pack, or promotion-lane commitments",
            **stage_manifest_context,
        )
    )
    diagnostics.append(
        _diagnostic_info(
            "HALA_ROBOTICS_KINEMATICS_PROMOTION_READY",
            "robotics kinematics foundation freeze is ready for first-batch usable capability promotion",
            promotion_target=promotion_target.value,
            capability_id="inverse_kinematics",
            min_condition_estimate=min_condition_estimate,
            min_performance_score=min_performance_score,
        )
        if promotion_ready
        else _diagnostic_warning(
            "HALA_ROBOTICS_KINEMATICS_PROMOTION_BLOCKED",
            "robotics kinematics foundation freeze still has unresolved blockers before first-batch usable capability promotion",
            promotion_target=promotion_target.value,
            blocking_items=blocking_items,
        )
    )
    return RoboticsKinematicsFoundationReadiness(
        current_stage=_coerce_stage(asset["stage"]),
        promotion_target=promotion_target,
        frozen_object_coverage_ratio=frozen_object_coverage_ratio,
        workflow_coverage_ratio=workflow_coverage_ratio,
        public_sample_contract_coverage_ratio=public_sample_contract_coverage_ratio,
        public_sample_acceptance_pass_ratio=public_sample_acceptance_pass_ratio,
        workspace_route_coverage_ratio=workspace_route_coverage_ratio,
        shared_reuse_coverage_ratio=shared_reuse_coverage_ratio,
        bridge_exit_coverage_ratio=bridge_exit_coverage_ratio,
        hardware_lane_coverage_ratio=hardware_lane_coverage_ratio,
        promotion_rule_coverage_ratio=promotion_rule_coverage_ratio,
        min_condition_estimate=min_condition_estimate,
        min_performance_score=min_performance_score,
        gate_statuses=gate_statuses,
        blocking_items=blocking_items,
        promotion_ready=promotion_ready,
        diagnostics=tuple(diagnostics),
    )


def hala_robotics_kinematics_foundation_packet() -> RoboticsKinematicsFoundationPacket:
    asset = _foundation_asset()
    stage_manifest = hala_robotics_kinematics_stage_manifest()
    public_sample_contracts = hala_robotics_kinematics_public_sample_contracts()
    public_sample_inventory = hala_robotics_kinematics_public_sample_inventory(public_only=True)
    public_sample_packages = hala_robotics_kinematics_public_sample_packages(public_only=True)
    result_cache_scenario_packages = (
        hala_robotics_kinematics_result_cache_scenario_packages(public_only=True)
    )
    route_contracts = hala_robotics_kinematics_workspace_entry_routes()
    workflows = hala_robotics_kinematics_workflow_contracts()
    stage_deliverables = hala_robotics_kinematics_stage_deliverables()
    external_bridges = hala_robotics_kinematics_external_bridges()
    promotion_rules = hala_robotics_kinematics_promotion_rules()
    shared_reuse_points = hala_robotics_kinematics_shared_foundation_reuse_points()
    backflow_targets = hala_robotics_kinematics_foundation_backflow_targets()
    shared_alignment = hala_robotics_kinematics_shared_foundation_alignment()
    reference_alignment = hala_robotics_kinematics_reference_alignment()
    bridge_policy = hala_robotics_kinematics_external_bridge_policy()
    hardware_evaluation_lanes = hala_robotics_kinematics_hardware_evaluation_lanes()
    result_interpretation = hala_robotics_kinematics_result_interpretation()
    runtime_alignment = hala_robotics_kinematics_runtime_alignment()
    integration_targets = hala_robotics_kinematics_integration_targets()
    reference_profiles = hala_robotics_kinematics_reference_profiles()
    asset_paths = hala_robotics_kinematics_asset_paths()
    workflow_ids = {item.workflow_id for item in workflows}
    frozen_objects = {str(item) for item in asset.get("frozen_objects", ())}
    stage_manifest_ready, stage_manifest_context = _stage_manifest_alignment(
        stage_manifest,
        workflow_ids=workflow_ids,
        integration_targets=set(integration_targets),
        asset_pack_ids={pack.pack_id for pack in hala_robotics_kinematics_formal_asset_packs()},
        reference_profiles=reference_profiles,
        promotion_rules=promotion_rules,
    )
    diagnostics = [
        _diagnostic_info(
            "HALA_ROBOTICS_KINEMATICS_FOUNDATION_FROZEN",
            "robotics kinematics freezes formal objects, workflow contracts, acceptance samples, and machine entry routes",
            formal_objects=len(hala_robotics_kinematics_formal_objects()),
            acceptance_cases=len(hala_robotics_kinematics_acceptance_cases()),
            route_contracts=len(route_contracts),
            condition_metric_id=HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID,
        ),
        _diagnostic_warning(
            "HALA_ROBOTICS_KINEMATICS_INTERNAL_LANES_NOT_PUBLIC",
            "inverse kinematics, AVX2, AVX512, CUDA, and external-reference lanes remain outside the public mainline during the foundation-freeze stage",
            internal_validation_capabilities=len(INTERNAL_VALIDATION_CAPABILITIES),
        ),
        (
            _diagnostic_info(
                "HALA_ROBOTICS_KINEMATICS_STAGE_MANIFEST_FROZEN",
                "robotics kinematics stage manifest freezes the public objects, validation-only lanes, and bridge exit semantics for the foundation-freeze stage",
                **stage_manifest_context,
            )
            if stage_manifest_ready
            else _diagnostic_warning(
                "HALA_ROBOTICS_KINEMATICS_STAGE_MANIFEST_PENDING",
                "robotics kinematics stage manifest is missing a frozen workflow, asset-pack, or promotion-lane commitment",
                **stage_manifest_context,
            )
        ),
    ]
    missing_assets = [
        path
        for path in asset_paths
        if not (_project_root() / str(path)).exists()
    ]
    if missing_assets:
        diagnostics.append(
            _diagnostic_warning(
                "HALA_ROBOTICS_KINEMATICS_ASSET_MISSING",
                "one or more robotics-kinematics foundation assets are missing",
                missing_assets=tuple(str(path) for path in missing_assets),
            )
        )
    if not route_contracts:
        diagnostics.append(
            _diagnostic_warning(
                "HALA_ROBOTICS_KINEMATICS_ROUTE_CONTRACTS_MISSING",
                "robotics kinematics foundation is missing whole-machine route contracts",
                integration_targets=integration_targets,
            )
        )
    if not public_sample_contracts:
        diagnostics.append(
            _diagnostic_warning(
                "HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACTS_MISSING",
                "robotics kinematics foundation is missing explicit public sample contracts",
                acceptance_cases=len(hala_robotics_kinematics_acceptance_cases(public_only=True)),
            )
        )
    if not backflow_targets:
        diagnostics.append(
            _diagnostic_warning(
                "HALA_ROBOTICS_KINEMATICS_BACKFLOW_TARGETS_MISSING",
                "robotics kinematics foundation does not declare document-02 backflow targets for reusable contracts",
                packet=str(asset.get("packet", HALA_ROBOTICS_KINEMATICS_FOUNDATION_PACKET)),
            )
        )
    backflow_target_set = set(backflow_targets)
    integration_target_set = set(integration_targets)
    for point in shared_reuse_points:
        point_passed = _shared_reuse_point_ready(
            point,
            workflow_ids,
            frozen_objects,
            backflow_target_set,
        )
        diagnostics.append(
            _diagnostic_info(
                "HALA_ROBOTICS_KINEMATICS_SHARED_REUSE_POINT_READY",
                "robotics kinematics shared-foundation reuse point is frozen and ready for document-02 writeback",
                reuse_id=point.reuse_id,
                foundation_owner=point.foundation_owner,
                writeback_target=point.writeback_target,
                passed=point_passed,
            )
            if point_passed
            else _diagnostic_warning(
                "HALA_ROBOTICS_KINEMATICS_SHARED_REUSE_POINT_MISMATCH",
                "robotics kinematics shared-foundation reuse point is inconsistent with workflows, objects, or backflow targets",
                reuse_id=point.reuse_id,
                foundation_owner=point.foundation_owner,
                writeback_target=point.writeback_target,
                passed=point_passed,
            )
        )
    sample_package_map = {sample.sample_id: sample for sample in public_sample_packages}
    for contract in public_sample_contracts:
        contract_passed = _public_sample_contract_ready(
            contract,
            sample_package_map,
            integration_target_set,
            frozen_objects,
        )
        diagnostics.append(
            _diagnostic_info(
                "HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACT_READY",
                "robotics kinematics public sample contract matches frozen packages and machine entry targets",
                sample_id=contract.sample_id,
                template_id=contract.template_id,
                reference_profile=contract.reference_profile,
                passed=contract_passed,
            )
            if contract_passed
            else _diagnostic_warning(
                "HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_CONTRACT_MISMATCH",
                "robotics kinematics public sample contract is inconsistent with packages, targets, or frozen objects",
                sample_id=contract.sample_id,
                template_id=contract.template_id,
                reference_profile=contract.reference_profile,
                passed=contract_passed,
            )
        )
    for sample in public_sample_packages:
        diagnostics.extend(sample.diagnostics)
    readiness = _build_foundation_readiness(
        asset=asset,
        stage_manifest=stage_manifest,
        workflows=workflows,
        route_contracts=route_contracts,
        public_sample_contracts=public_sample_contracts,
        public_sample_packages=public_sample_packages,
        shared_reuse_points=shared_reuse_points,
        external_bridges=external_bridges,
        bridge_policy=bridge_policy,
        hardware_evaluation_lanes=hardware_evaluation_lanes,
        promotion_rules=promotion_rules,
    )
    diagnostics.extend(readiness.diagnostics)
    return RoboticsKinematicsFoundationPacket(
        packet=str(asset["packet"]),
        stage=_coerce_stage(asset["stage"]),
        version_semantics=str(asset["version_semantics"]),
        stage_manifest=stage_manifest,
        frozen_objects=tuple(str(item) for item in asset.get("frozen_objects", ())),
        public_capabilities=tuple(str(item) for item in asset.get("public_capabilities", ())),
        internal_validation_capabilities=tuple(str(item) for item in asset.get("internal_validation_only_capabilities", ())),
        formal_objects=hala_robotics_kinematics_formal_objects(),
        formal_asset_packs=hala_robotics_kinematics_formal_asset_packs(),
        workflows=workflows,
        acceptance_gates=hala_robotics_kinematics_acceptance_gates(),
        acceptance_cases=hala_robotics_kinematics_acceptance_cases(),
        template_assets=hala_robotics_kinematics_template_assets(),
        stage_deliverables=stage_deliverables,
        external_bridges=external_bridges,
        promotion_rules=promotion_rules,
        shared_foundation_reuse_points=shared_reuse_points,
        public_sample_contracts=public_sample_contracts,
        public_sample_inventory=public_sample_inventory,
        public_sample_packages=public_sample_packages,
        result_cache_scenario_packages=result_cache_scenario_packages,
        workspace_entry_id=str(asset.get("workspace_entry_id", WORKSPACE_ENTRY_ID)),
        route_contracts=route_contracts,
        asset_paths=asset_paths,
        runtime_alignment=runtime_alignment,
        integration_targets=integration_targets,
        reference_profiles=reference_profiles,
        foundation_backflow_targets=backflow_targets,
        shared_foundation_alignment=shared_alignment,
        reference_alignment=reference_alignment,
        external_bridge_policy=bridge_policy,
        hardware_evaluation_lanes=hardware_evaluation_lanes,
        result_interpretation=result_interpretation,
        readiness=readiness,
        diagnostics=tuple(diagnostics),
    )


def hala_robotics_kinematics_foundation_freeze_ready() -> bool:
    return hala_robotics_kinematics_foundation_packet().readiness.promotion_ready


def hala_robotics_kinematics_foundation_readiness() -> RoboticsKinematicsFoundationReadiness:
    return hala_robotics_kinematics_foundation_packet().readiness


def hala_robotics_kinematics_foundation_workspace_entry() -> RoboticsKinematicsFoundationWorkspaceEntry:
    foundation_packet = hala_robotics_kinematics_foundation_packet()
    route_contracts = foundation_packet.route_contracts
    workspace_handoffs = hala_robotics_kinematics_workspace_handoffs()
    public_sample_contracts = foundation_packet.public_sample_contracts
    public_sample_inventory = foundation_packet.public_sample_inventory
    public_sample_manifests = hala_robotics_kinematics_public_sample_manifests()
    result_cache_scenario_packages = foundation_packet.result_cache_scenario_packages
    result_interpretation = foundation_packet.result_interpretation
    public_sample_assets = tuple(sample.asset_path for sample in foundation_packet.public_sample_packages)
    public_template_assets = tuple(
        asset
        for asset in foundation_packet.template_assets
        if asset.commitment_level == RoboticsKinematicsCommitmentLevel.PUBLIC
    )
    diagnostics = list(foundation_packet.diagnostics)
    frozen_objects = set(foundation_packet.frozen_objects)
    for route in route_contracts:
        route_passed = _workspace_route_ready(
            route,
            foundation_packet.integration_targets,
            frozen_objects,
        )
        if route.target not in foundation_packet.integration_targets:
            route_passed = False
            diagnostics.append(
                _diagnostic_warning(
                    "HALA_ROBOTICS_KINEMATICS_WORKSPACE_ROUTE_TARGET_MISMATCH",
                    "robotics kinematics workspace route target is outside the frozen integration targets",
                    route_id=route.route_id,
                    target=route.target,
                )
            )
        if not set(route.required_objects).issubset(frozen_objects):
            route_passed = False
            diagnostics.append(
                _diagnostic_warning(
                    "HALA_ROBOTICS_KINEMATICS_WORKSPACE_ROUTE_OBJECT_MISMATCH",
                    "robotics kinematics workspace route requires objects outside the frozen object set",
                    route_id=route.route_id,
                    required_objects=route.required_objects,
                )
            )
        if not route.package_kinds:
            route_passed = False
            diagnostics.append(
                _diagnostic_warning(
                    "HALA_ROBOTICS_KINEMATICS_WORKSPACE_ROUTE_PACKAGE_MISSING",
                    "robotics kinematics workspace route does not declare supported package kinds",
                    route_id=route.route_id,
                )
            )
        if not route.project_space_family or not route.scheduler_lane:
            route_passed = False
            diagnostics.append(
                _diagnostic_warning(
                    "HALA_ROBOTICS_KINEMATICS_WORKSPACE_ROUTE_BINDING_INCOMPLETE",
                    "robotics kinematics workspace route is missing project-space or scheduler binding",
                    route_id=route.route_id,
                )
            )
        for sample in foundation_packet.public_sample_packages:
            if route.target not in sample.result_package.entry_targets:
                route_passed = False
                diagnostics.append(
                    _diagnostic_warning(
                        "HALA_ROBOTICS_KINEMATICS_WORKSPACE_ROUTE_SAMPLE_TARGET_MISSING",
                        "robotics kinematics public sample does not expose the frozen route target",
                        route_id=route.route_id,
                        sample_id=sample.sample_id,
                        target=route.target,
                    )
                )
        diagnostics.append(
            _diagnostic_info(
                "HALA_ROBOTICS_KINEMATICS_WORKSPACE_ROUTE_READY",
                "robotics kinematics workspace route contract is ready for whole-machine integration",
                route_id=route.route_id,
                target=route.target,
                passed=route_passed,
            )
            if route_passed
            else _diagnostic_warning(
                "HALA_ROBOTICS_KINEMATICS_WORKSPACE_ROUTE_PENDING",
                "robotics kinematics workspace route contract requires correction before whole-machine integration",
                route_id=route.route_id,
                target=route.target,
                passed=route_passed,
            )
            )
    for handoff in workspace_handoffs:
        handoff_passed = hala_robotics_kinematics_workspace_handoff_ready(handoff)
        diagnostics.append(
            _diagnostic_info(
                "HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFF_READY",
                "robotics kinematics workspace handoff is frozen for whole-machine entry promotion",
                handoff_id=handoff.handoff_id,
                route_id=handoff.route_id,
                target=handoff.target,
                passed=handoff_passed,
            )
            if handoff_passed
            else _diagnostic_warning(
                "HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFF_PENDING",
                "robotics kinematics workspace handoff is inconsistent with route contracts, public samples, or diagnostic tags",
                handoff_id=handoff.handoff_id,
                route_id=handoff.route_id,
                target=handoff.target,
                passed=handoff_passed,
            )
        )
    for package in result_cache_scenario_packages:
        package_passed = hala_robotics_kinematics_result_cache_scenario_package_ready(
            package
        )
        diagnostics.append(
            _diagnostic_info(
                "HALA_ROBOTICS_KINEMATICS_RESULT_CACHE_SCENARIO_PACKAGE_READY",
                "robotics kinematics result/cache/scenario package contract is frozen for public sample delivery",
                sample_id=package.sample_id,
                template_id=package.template_id,
                passed=package_passed,
            )
            if package_passed
            else _diagnostic_warning(
                "HALA_ROBOTICS_KINEMATICS_RESULT_CACHE_SCENARIO_PACKAGE_PENDING",
                "robotics kinematics result/cache/scenario package contract is inconsistent with the frozen public sample contract",
                sample_id=package.sample_id,
                template_id=package.template_id,
                passed=package_passed,
            )
        )
    if route_contracts:
        diagnostics.append(
            _diagnostic_info(
                "HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_READY",
                "robotics kinematics workspace entry routes are frozen for desktop workspace, task scheduler, and project engineering space",
                route_count=len(route_contracts),
                integration_targets=foundation_packet.integration_targets,
                foundation_ready=hala_robotics_kinematics_foundation_freeze_ready(),
            )
        )
    else:
        diagnostics.append(
            _diagnostic_warning(
                "HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_PENDING",
                "robotics kinematics workspace entry routes are not yet frozen",
                integration_targets=foundation_packet.integration_targets,
                foundation_ready=hala_robotics_kinematics_foundation_freeze_ready(),
            )
        )
    if not public_sample_contracts:
        diagnostics.append(
            _diagnostic_warning(
                "HALA_ROBOTICS_KINEMATICS_WORKSPACE_SAMPLE_CONTRACTS_PENDING",
                "robotics kinematics workspace entry is missing explicit public sample contracts",
                foundation_ready=hala_robotics_kinematics_foundation_freeze_ready(),
            )
        )
    if public_sample_contracts and len(result_cache_scenario_packages) != len(
        public_sample_contracts
    ):
        diagnostics.append(
            _diagnostic_warning(
                "HALA_ROBOTICS_KINEMATICS_RESULT_CACHE_SCENARIO_PACKAGE_COUNT_MISMATCH",
                "robotics kinematics result/cache/scenario package contract count must match the public sample contract count",
                package_count=len(result_cache_scenario_packages),
                contract_count=len(public_sample_contracts),
            )
        )
    elif result_cache_scenario_packages:
        diagnostics.append(
            _diagnostic_info(
                "HALA_ROBOTICS_KINEMATICS_RESULT_CACHE_SCENARIO_PACKAGES_FROZEN",
                "robotics kinematics result/cache/scenario package contracts are frozen for every public sample",
                package_count=len(result_cache_scenario_packages),
                sample_ids=tuple(
                    package.sample_id for package in result_cache_scenario_packages
                ),
            )
        )
    else:
        diagnostics.append(
            _diagnostic_warning(
                "HALA_ROBOTICS_KINEMATICS_RESULT_CACHE_SCENARIO_PACKAGES_MISSING",
                "robotics kinematics workspace entry is missing explicit result/cache/scenario package contracts",
                contract_count=len(public_sample_contracts),
            )
        )
    if route_contracts and len(workspace_handoffs) != len(route_contracts):
        diagnostics.append(
            _diagnostic_warning(
                "HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFF_COUNT_MISMATCH",
                "robotics kinematics workspace handoff count must match the frozen route-contract count",
                handoff_count=len(workspace_handoffs),
                route_count=len(route_contracts),
            )
        )
    elif workspace_handoffs:
        diagnostics.append(
            _diagnostic_info(
                "HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFFS_FROZEN",
                "robotics kinematics whole-machine handoffs are frozen for desktop workspace, task scheduler, and project engineering space",
                handoff_count=len(workspace_handoffs),
                targets=tuple(handoff.target for handoff in workspace_handoffs),
            )
        )
    else:
        diagnostics.append(
            _diagnostic_warning(
                "HALA_ROBOTICS_KINEMATICS_WORKSPACE_HANDOFFS_MISSING",
                "robotics kinematics workspace entry is missing explicit whole-machine handoff contracts",
                route_count=len(route_contracts),
            )
        )
    diagnostics.append(
        _diagnostic_info(
            "HALA_ROBOTICS_KINEMATICS_WORKSPACE_PROMOTION_READY",
            "robotics kinematics workspace entry inherits a promotion-ready foundation packet for the first-batch usable capability stage",
            promotion_target=foundation_packet.readiness.promotion_target.value,
            blocking_items=foundation_packet.readiness.blocking_items,
        )
        if foundation_packet.readiness.promotion_ready
        else _diagnostic_warning(
            "HALA_ROBOTICS_KINEMATICS_WORKSPACE_PROMOTION_BLOCKED",
            "robotics kinematics workspace entry is present but the foundation packet still has first-batch promotion blockers",
            promotion_target=foundation_packet.readiness.promotion_target.value,
            blocking_items=foundation_packet.readiness.blocking_items,
        )
    )
    asset_inventory = {
        "route_contracts": {
            route.route_id: {
                "target": route.target,
                "package_kinds": route.package_kinds,
                "required_objects": route.required_objects,
            }
            for route in route_contracts
        },
        "workspace_handoffs": {
            handoff.handoff_id: {
                "target": handoff.target,
                "route_id": handoff.route_id,
                "package_kinds": handoff.package_kinds,
                "required_objects": handoff.required_objects,
                "public_sample_ids": handoff.public_sample_ids,
                "diagnostic_tags": handoff.diagnostic_tags,
                "ready_for_freeze": handoff.ready_for_freeze,
            }
            for handoff in workspace_handoffs
        },
        "public_sample_contracts": {
            contract.sample_id: {
                "sample_name": contract.sample_name,
                "template_id": contract.template_id,
                "reference_profile": contract.reference_profile,
                "result_package_path": contract.result_package_path,
                "cache_package_path": contract.cache_package_path,
                "scenario_package_path": contract.scenario_package_path,
                "integration_targets": contract.integration_targets,
            }
            for contract in public_sample_contracts
        },
        "public_sample_inventory": {
            item.sample_id: {
                "sample_name": item.sample_name,
                "template_id": item.template_id,
                "asset_path": item.asset_path,
                "ready_for_freeze": item.ready_for_freeze,
                "bridge_scope": item.bridge_scope,
                "entry_targets": item.entry_targets,
                "result_package_path": item.result_package_path,
                "result_payload_assets": item.result_payload_assets,
                "cache_package_path": item.cache_package_path,
                "cache_payload_assets": item.cache_payload_assets,
                "scenario_package_path": item.scenario_package_path,
                "scenario_payload_assets": item.scenario_payload_assets,
            }
            for item in public_sample_inventory
        },
        "public_sample_manifests": {
            manifest.sample_id: {
                "sample_name": manifest.sample_name,
                "template_id": manifest.template_id,
                "reference_profile": manifest.reference_profile,
                "ready_for_freeze": manifest.ready_for_freeze,
                "workspace_entry_id": manifest.workspace_entry_id,
                "required_objects": manifest.required_objects,
                "bridge_scope": manifest.bridge_scope,
                "integration_targets": manifest.integration_targets,
                "result_package_path": manifest.result_package.package_path,
                "cache_package_path": manifest.cache_package.package_path,
                "scenario_package_path": manifest.scenario_package.package_path,
            }
            for manifest in public_sample_manifests
        },
        "result_cache_scenario_packages": {
            package.sample_id: _result_cache_scenario_package_inventory_entry(package)
            for package in result_cache_scenario_packages
        },
        "workflow_default_public_samples": {
            workflow_id: {
                "sample_id": manifest.sample_id,
                "sample_name": manifest.sample_name,
                "workflow_role": manifest.workflow_role,
                "template_id": manifest.template_id,
                "integration_targets": manifest.integration_targets,
                "result_package_path": manifest.result_package.package_path,
                "cache_package_path": manifest.cache_package.package_path,
                "scenario_package_path": manifest.scenario_package.package_path,
            }
            for workflow_id in WORKFLOW_SERVICE_IDS
            for manifest in (
                hala_robotics_kinematics_default_public_sample_manifest_for_workflow(workflow_id),
            )
            if manifest is not None
        },
        "public_sample_assets": public_sample_assets,
        "template_assets": tuple(asset.asset_path for asset in public_template_assets),
        "stage_manifest": _plain_value(foundation_packet.stage_manifest),
        "runtime_alignment": foundation_packet.runtime_alignment,
        "shared_foundation_alignment": dict(foundation_packet.shared_foundation_alignment),
        "shared_foundation_reuse_points": {
            point.reuse_id: {
                "foundation_asset": point.foundation_asset,
                "writeback_target": point.writeback_target,
                "workflow_lanes": point.workflow_lanes,
                "required_objects": point.required_objects,
            }
            for point in foundation_packet.shared_foundation_reuse_points
        },
        "foundation_backflow_targets": foundation_packet.foundation_backflow_targets,
        "result_interpretation": _plain_value(result_interpretation),
        "foundation_readiness": _plain_value(foundation_packet.readiness),
        "reference_alignment": dict(foundation_packet.reference_alignment),
        "external_bridge_policy": dict(foundation_packet.external_bridge_policy),
        "hardware_evaluation_lanes": foundation_packet.hardware_evaluation_lanes,
    }
    return RoboticsKinematicsFoundationWorkspaceEntry(
        entry_id=foundation_packet.workspace_entry_id,
        foundation_packet=foundation_packet,
        route_contracts=route_contracts,
        workspace_handoffs=workspace_handoffs,
        public_sample_contracts=public_sample_contracts,
        public_sample_inventory=public_sample_inventory,
        public_sample_packages=foundation_packet.public_sample_packages,
        public_sample_manifests=public_sample_manifests,
        result_cache_scenario_packages=result_cache_scenario_packages,
        template_assets=public_template_assets,
        public_sample_assets=public_sample_assets,
        stage_manifest=foundation_packet.stage_manifest,
        result_interpretation=result_interpretation,
        runtime_alignment=foundation_packet.runtime_alignment,
        asset_inventory=asset_inventory,
        integration_targets=foundation_packet.integration_targets,
        diagnostics=tuple(diagnostics),
    )


def hala_robotics_kinematics_foundation_manifest() -> Mapping[str, Any]:
    foundation_packet = hala_robotics_kinematics_foundation_packet()
    workspace_entry = hala_robotics_kinematics_foundation_workspace_entry()
    manifest = dict(_foundation_asset())
    manifest.update(
        {
            "foundation_ready": hala_robotics_kinematics_foundation_freeze_ready(),
            "foundation_readiness": _plain_value(foundation_packet.readiness),
            "foundation_packet": _plain_value(foundation_packet),
            "stage_manifest": _plain_value(foundation_packet.stage_manifest),
            "workspace_entry": _plain_value(workspace_entry),
            "public_sample_contracts": _plain_value(foundation_packet.public_sample_contracts),
            "public_sample_inventory": _plain_value(workspace_entry.public_sample_inventory),
            "public_sample_packages": _plain_value(workspace_entry.public_sample_packages),
            "public_sample_manifests": _plain_value(workspace_entry.public_sample_manifests),
            "result_cache_scenario_packages": _plain_value(
                workspace_entry.result_cache_scenario_packages
            ),
            "route_contracts": _plain_value(foundation_packet.route_contracts),
            "workspace_handoffs": _plain_value(workspace_entry.workspace_handoffs),
            "shared_foundation_reuse_points": _plain_value(foundation_packet.shared_foundation_reuse_points),
            "foundation_backflow_targets": list(foundation_packet.foundation_backflow_targets),
            "shared_foundation_alignment": dict(foundation_packet.shared_foundation_alignment),
            "reference_alignment": dict(foundation_packet.reference_alignment),
            "external_bridge_policy": dict(foundation_packet.external_bridge_policy),
            "hardware_evaluation_lanes": list(foundation_packet.hardware_evaluation_lanes),
            "result_interpretation": _plain_value(foundation_packet.result_interpretation),
        }
    )
    return manifest


__all__ = [
    "ASSET_TARGETS",
    "DIAGNOSTIC_TAGS",
    "FOUNDATION_ASSET_PACKS",
    "FOUNDATION_INTEGRATION_TARGETS",
    "HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CONDITION_METRIC_ID",
    "HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID",
    "HALA_ROBOTICS_KINEMATICS_FOUNDATION_PACKET",
    "HALA_ROBOTICS_KINEMATICS_FOUNDATION_PACKET_ID",
    "HALA_ROBOTICS_KINEMATICS_OBJECT_SCHEMA_VERSION",
    "HALA_ROBOTICS_KINEMATICS_OBJECT_VERSION_TAG",
    "HALA_ROBOTICS_KINEMATICS_SCHEMA_VERSION",
    "HALA_ROBOTICS_KINEMATICS_VERSION_TAG",
    "INTERNAL_VALIDATION_CAPABILITIES",
    "PACKAGE_ENTRY_TARGETS",
    "PUBLIC_CAPABILITIES",
    "REFERENCE_ALIGNMENT",
    "REFERENCE_PROFILES",
    "RUNTIME_ALIGNMENT",
    "RoboticsDhConvention",
    "RoboticsJointType",
    "RoboticsKinematicsAcceptanceCase",
    "RoboticsKinematicsAcceptanceGate",
    "RoboticsKinematicsAcceptanceGateDefinition",
    "RoboticsKinematicsAcceptanceSummary",
    "RoboticsKinematicsAlignmentEntry",
    "RoboticsKinematicsAssetPathEntry",
    "RoboticsKinematicsBackflowTargetEntry",
    "RoboticsKinematicsFrozenObjectIdEntry",
    "RoboticsKinematicsHardwareEvaluationLaneEntry",
    "RoboticsKinematicsIntegrationTargetEntry",
    "RoboticsKinematicsInternalValidationCapabilityIdEntry",
    "RoboticsKinematicsPublicCapabilityIdEntry",
    "RoboticsKinematicsReferenceProfileEntry",
    "RoboticsKinematicsRuntimeAlignmentEntry",
    "RoboticsKinematicsAssetPackage",
    "RoboticsKinematicsAssetDocument",
    "RoboticsKinematicsBridgeExitPlan",
    "RoboticsKinematicsCapabilityContract",
    "RoboticsKinematicsCommitmentLevel",
    "RoboticsKinematicsExplainReport",
    "RoboticsKinematicsExternalBridge",
    "RoboticsKinematicsExternalBridgePolicy",
    "RoboticsKinematicsFormalAssetPack",
    "RoboticsKinematicsFormalObject",
    "RoboticsKinematicsFoundationPacket",
    "RoboticsKinematicsFoundationReadiness",
    "RoboticsKinematicsHardwarePromotionLane",
    "RoboticsKinematicsHardwarePromotionProfile",
    "RoboticsKinematicsInverseOptions",
    "RoboticsKinematicsInverseSummary",
    "RoboticsKinematicsPerformanceBaseline",
    "RoboticsKinematicsStageManifest",
    "RoboticsKinematicsFoundationWorkspaceEntry",
    "RoboticsKinematicsGateDimension",
    "RoboticsKinematicsJointParameterTable",
    "RoboticsKinematicsJointSpec",
    "RoboticsKinematicsObject",
    "RoboticsKinematicsPackageKind",
    "RoboticsKinematicsPoseRecord",
    "RoboticsKinematicsPromotionRule",
    "RoboticsKinematicsPublicSampleContract",
    "RoboticsKinematicsPublicSampleInventory",
    "RoboticsKinematicsPublicSamplePackage",
    "RoboticsKinematicsPublicSampleManifest",
    "RoboticsKinematicsFrozenPackageInventory",
    "RoboticsKinematicsResultInterpretation",
    "RoboticsKinematicsResultCacheScenarioPackage",
    "RoboticsKinematicsWorkspaceHandoffBundle",
    "RoboticsKinematicsWorkflowEntryRequest",
    "RoboticsKinematicsSharedFoundationReusePoint",
    "RoboticsKinematicsSampleBundle",
    "RoboticsKinematicsSampleKind",
    "RoboticsKinematicsSampleSpec",
    "RoboticsKinematicsStage",
    "RoboticsKinematicsStageDeliverable",
    "RoboticsKinematicsTemplateAsset",
    "RoboticsKinematicsWorkflowContract",
    "RoboticsKinematicsWorkspaceHandoff",
    "RoboticsKinematicsWorkspaceEntryRoute",
    "WORKFLOW_MODELING",
    "WORKFLOW_PLANNING",
    "WORKFLOW_SENSOR_LOADING",
    "WORKFLOW_SERVICE_IDS",
    "hala_robotics_kinematics_acceptance_gate",
    "hala_robotics_kinematics_acceptance_case_at",
    "hala_robotics_kinematics_acceptance_case_count",
    "hala_robotics_kinematics_acceptance_cases",
    "hala_robotics_kinematics_acceptance_case_find",
    "hala_robotics_kinematics_acceptance_gate_at",
    "hala_robotics_kinematics_acceptance_gate_count",
    "hala_robotics_kinematics_acceptance_gate_default",
    "hala_robotics_kinematics_acceptance_gates",
    "hala_robotics_kinematics_acceptance_gate_find",
    "hala_robotics_kinematics_acceptance_run",
    "hala_robotics_kinematics_asset_document",
    "hala_robotics_kinematics_asset_document_at",
    "hala_robotics_kinematics_asset_document_count",
    "hala_robotics_kinematics_asset_document_find",
    "hala_robotics_kinematics_asset_document_read",
    "hala_robotics_kinematics_asset_documents",
    "hala_robotics_kinematics_asset_path",
    "hala_robotics_kinematics_asset_path_at",
    "hala_robotics_kinematics_asset_path_count",
    "hala_robotics_kinematics_asset_path_entries",
    "hala_robotics_kinematics_asset_path_find",
    "hala_robotics_kinematics_asset_paths",
    "hala_robotics_kinematics_diagnostic_tag",
    "hala_robotics_kinematics_bridge_exit_plan",
    "hala_robotics_kinematics_capability_contract",
    "hala_robotics_kinematics_capability_contract_at",
    "hala_robotics_kinematics_capability_contract_count",
    "hala_robotics_kinematics_capability_contract_find",
    "hala_robotics_kinematics_capability_contracts",
    "hala_robotics_kinematics_cache_package_init",
    "hala_robotics_kinematics_capture_pose",
    "hala_robotics_kinematics_condition_estimate",
    "hala_robotics_kinematics_condition_metric_id",
    "hala_robotics_kinematics_default_public_sample_contract_for_workflow",
    "hala_robotics_kinematics_default_public_sample_id_for_workflow",
    "hala_robotics_kinematics_default_public_sample_manifest_for_workflow",
    "hala_robotics_kinematics_default_public_sample_package_for_workflow",
    "hala_robotics_kinematics_default_public_sample_workspace_handoff_bundle_for_workflow",
    "hala_robotics_kinematics_external_bridge_at",
    "hala_robotics_kinematics_external_bridge_count",
    "hala_robotics_kinematics_external_bridge_policy",
    "hala_robotics_kinematics_external_bridges",
    "hala_robotics_kinematics_external_bridge_find",
    "hala_robotics_kinematics_frozen_object_id_entries",
    "hala_robotics_kinematics_foundation_backflow_target_at",
    "hala_robotics_kinematics_foundation_backflow_target_count",
    "hala_robotics_kinematics_foundation_backflow_target_entries",
    "hala_robotics_kinematics_foundation_backflow_target_find",
    "hala_robotics_kinematics_foundation_backflow_targets",
    "hala_robotics_kinematics_foundation_freeze_ready",
    "hala_robotics_kinematics_foundation_json",
    "hala_robotics_kinematics_foundation_manifest_json",
    "hala_robotics_kinematics_formal_asset_pack",
    "hala_robotics_kinematics_formal_asset_pack_at",
    "hala_robotics_kinematics_formal_asset_pack_count",
    "hala_robotics_kinematics_formal_asset_packs",
    "hala_robotics_kinematics_formal_asset_pack_find",
    "hala_robotics_kinematics_formal_object",
    "hala_robotics_kinematics_formal_object_at",
    "hala_robotics_kinematics_formal_object_count",
    "hala_robotics_kinematics_formal_objects",
    "hala_robotics_kinematics_formal_object_find",
    "hala_robotics_kinematics_foundation_manifest",
    "hala_robotics_kinematics_foundation_packet",
    "hala_robotics_kinematics_foundation_readiness",
    "hala_robotics_kinematics_foundation_workspace_entry",
    "hala_robotics_kinematics_forward",
    "hala_robotics_kinematics_frozen_object_ids",
    "hala_robotics_kinematics_hardware_evaluation_lane",
    "hala_robotics_kinematics_hardware_evaluation_lane_at",
    "hala_robotics_kinematics_hardware_evaluation_lane_count",
    "hala_robotics_kinematics_hardware_evaluation_lanes",
    "hala_robotics_kinematics_hardware_evaluation_lane_entries",
    "hala_robotics_kinematics_hardware_evaluation_lane_find",
    "hala_robotics_kinematics_hardware_promotion_lane_find",
    "hala_robotics_kinematics_hardware_promotion_lanes",
    "hala_robotics_kinematics_hardware_promotion_profile",
    "hala_robotics_kinematics_internal_validation_capability_id_entries",
    "hala_robotics_kinematics_integration_target",
    "hala_robotics_kinematics_integration_target_at",
    "hala_robotics_kinematics_integration_target_count",
    "hala_robotics_kinematics_integration_target_entries",
    "hala_robotics_kinematics_integration_target_find",
    "hala_robotics_kinematics_integration_targets",
    "hala_robotics_kinematics_internal_validation_capability_ids",
    "hala_robotics_kinematics_inverse_options_default",
    "hala_robotics_kinematics_inverse_solve",
    "hala_robotics_kinematics_joint_parameter_table_create",
    "hala_robotics_kinematics_joint_parameter_table_validate",
    "hala_robotics_kinematics_explain_report_validate",
    "hala_robotics_kinematics_object_create",
    "hala_robotics_kinematics_object_validate",
    "hala_robotics_kinematics_pose_record_validate",
    "hala_robotics_kinematics_promotion_rules",
    "hala_robotics_kinematics_promotion_rule_at",
    "hala_robotics_kinematics_promotion_rule_count",
    "hala_robotics_kinematics_promotion_rule_find",
    "hala_robotics_kinematics_public_capability_id_entries",
    "hala_robotics_kinematics_public_capability_ids",
    "hala_robotics_kinematics_public_sample_contract_at",
    "hala_robotics_kinematics_public_sample_contract_count",
    "hala_robotics_kinematics_public_sample_contract_find",
    "hala_robotics_kinematics_public_sample_contracts",
    "hala_robotics_kinematics_public_sample_inventory",
    "hala_robotics_kinematics_public_sample_inventory_at",
    "hala_robotics_kinematics_public_sample_inventory_count",
    "hala_robotics_kinematics_public_sample_inventory_entry",
    "hala_robotics_kinematics_public_sample_inventory_find",
    "hala_robotics_kinematics_public_sample_manifest",
    "hala_robotics_kinematics_public_sample_manifest_at",
    "hala_robotics_kinematics_public_sample_manifest_count",
    "hala_robotics_kinematics_public_sample_manifest_find",
    "hala_robotics_kinematics_public_sample_manifest_json",
    "hala_robotics_kinematics_public_sample_manifests",
    "hala_robotics_kinematics_public_sample_package_build",
    "hala_robotics_kinematics_public_sample_package_at",
    "hala_robotics_kinematics_public_sample_package_count",
    "hala_robotics_kinematics_public_sample_package_find",
    "hala_robotics_kinematics_public_sample_packages",
    "hala_robotics_kinematics_result_cache_scenario_package_at",
    "hala_robotics_kinematics_result_cache_scenario_package_count",
    "hala_robotics_kinematics_result_cache_scenario_package_find",
    "hala_robotics_kinematics_result_cache_scenario_package_ready",
    "hala_robotics_kinematics_result_cache_scenario_packages",
    "hala_robotics_kinematics_performance_baseline",
    "hala_robotics_kinematics_reference_alignment",
    "hala_robotics_kinematics_reference_alignment_at",
    "hala_robotics_kinematics_reference_alignment_count",
    "hala_robotics_kinematics_reference_alignment_entries",
    "hala_robotics_kinematics_result_interpretation",
    "hala_robotics_kinematics_reference_profile",
    "hala_robotics_kinematics_reference_profile_at",
    "hala_robotics_kinematics_reference_profile_count",
    "hala_robotics_kinematics_reference_profile_entries",
    "hala_robotics_kinematics_reference_profile_find",
    "hala_robotics_kinematics_reference_profiles",
    "hala_robotics_kinematics_report_build",
    "hala_robotics_kinematics_result_package_init",
    "hala_robotics_kinematics_runtime_alignment_at",
    "hala_robotics_kinematics_runtime_alignment_count",
    "hala_robotics_kinematics_runtime_alignment_entries",
    "hala_robotics_kinematics_runtime_alignment_find",
    "hala_robotics_kinematics_runtime_alignment",
    "hala_robotics_kinematics_run_acceptance_case_by_index",
    "hala_robotics_kinematics_sample_bundle",
    "hala_robotics_kinematics_sample_by_index",
    "hala_robotics_kinematics_sample_planning_control",
    "hala_robotics_kinematics_sample_dynamics",
    "hala_robotics_kinematics_sample_sensor_loading",
    "hala_robotics_kinematics_sample_teaching",
    "hala_robotics_kinematics_scenario_package_init",
    "hala_robotics_kinematics_shared_foundation_alignment",
    "hala_robotics_kinematics_shared_foundation_alignment_at",
    "hala_robotics_kinematics_shared_foundation_alignment_count",
    "hala_robotics_kinematics_shared_foundation_alignment_entries",
    "hala_robotics_kinematics_shared_foundation_reuse_point_at",
    "hala_robotics_kinematics_shared_foundation_reuse_point_count",
    "hala_robotics_kinematics_shared_foundation_reuse_point_find",
    "hala_robotics_kinematics_shared_foundation_reuse_points",
    "hala_robotics_kinematics_stage_manifest",
    "hala_robotics_kinematics_stage_deliverable_at",
    "hala_robotics_kinematics_stage_deliverable_count",
    "hala_robotics_kinematics_stage_deliverables",
    "hala_robotics_kinematics_stage_deliverable_find",
    "hala_robotics_kinematics_template_asset_at",
    "hala_robotics_kinematics_template_asset_count",
    "hala_robotics_kinematics_template_assets",
    "hala_robotics_kinematics_template_asset_find",
    "hala_robotics_kinematics_workflow_contract",
    "hala_robotics_kinematics_workflow_contract_at",
    "hala_robotics_kinematics_workflow_contract_count",
    "hala_robotics_kinematics_workflow_contracts",
    "hala_robotics_kinematics_workflow_contract_find",
    "hala_robotics_kinematics_workspace_entry_json",
    "hala_robotics_kinematics_workspace_handoff_at",
    "hala_robotics_kinematics_workspace_handoff_bundle_build",
    "hala_robotics_kinematics_workspace_handoff_bundle_from_manifest",
    "hala_robotics_kinematics_workspace_handoff_bundle_from_manifest_json",
    "hala_robotics_kinematics_workspace_handoff_bundle_ready",
    "hala_robotics_kinematics_workflow_entry_request_build",
    "hala_robotics_kinematics_workflow_entry_request_json",
    "hala_robotics_kinematics_workspace_handoff_count",
    "hala_robotics_kinematics_workspace_handoff_find",
    "hala_robotics_kinematics_workspace_handoff_for_target",
    "hala_robotics_kinematics_workspace_handoff_ready",
    "hala_robotics_kinematics_workspace_handoffs",
    "hala_robotics_kinematics_workspace_entry_id",
    "hala_robotics_kinematics_workspace_entry_route",
    "hala_robotics_kinematics_workspace_entry_route_count",
    "hala_robotics_kinematics_workspace_entry_route_at",
    "hala_robotics_kinematics_workspace_entry_routes",
    "hala_robotics_kinematics_workspace_entry_route_find",
]
