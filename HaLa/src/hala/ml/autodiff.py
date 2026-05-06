"""Foundation-frozen tensor autodiff contracts for the HaLa ML surface."""

from __future__ import annotations

import ctypes as _ctypes
import itertools
import json
import math
from dataclasses import dataclass, fields, is_dataclass
from enum import Enum
from pathlib import Path
from typing import Any, Dict, Mapping, Sequence, Tuple

import numpy as np

from hala._paths import hala_resource_root
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from hala.numeric._surface import (
    PythonSurfaceBackendPacket,
    available_native_backends,
    get_c_library,
)


HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION = 1
HALA_ML_AUTODIFF_OBJECT_VERSION_TAG = "hala.ml.autodiff.foundation.v1"
HALA_ML_AUTODIFF_FOUNDATION_PACKET = "P1-ML-AUTODIFF-FOUNDATION-001"
HALA_ML_AUTODIFF_FOUNDATION_PACKET_ASSET = "foundation_packet.json"
HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET = "workspace_entry.json"
HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET = "foundation_docs/tensor_autodiff_foundation_freeze.json"
HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET = (
    "packages/model_training_result_object_pack/gradient_object.json"
)
HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET = (
    "packages/gradient_execution_cache_pack/backpropagation_trace.json"
)
HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET = (
    "packages/model_governance_regression_sample_pack/derivative_consistency_report.json"
)
HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET = (
    "packages/model_training_result_object_pack/computation_graph_snapshot.json"
)
HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET = "regression_reports/acceptance_evaluation.json"
HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET = "teaching_samples/autodiff_teaching_sample.json"
HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET = (
    "teaching_samples/autodiff_experiment_boundary_confirmation.json"
)
HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET = (
    "teaching_samples/autodiff_data_ingress_sample_loading.json"
)
HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET = (
    "research_samples/computation_graph_execution_graph_reproduction.json"
)
HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET = "performance_profiles/hardware_promotion_evaluation.json"
HALA_ML_AUTODIFF_LEGACY_FOUNDATION_ASSET = "assets/tensor_autodiff_foundation_freeze.json"
HALA_ML_AUTODIFF_LABEL_MAX = 64
HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ID = "hala.ml.autodiff.workspace_entry"
HALA_ML_AUTODIFF_DESKTOP_WORKSPACE_ENTRY_ID = "hala.ml.autodiff.desktop_workspace_entry"
HALA_ML_AUTODIFF_SCHEDULER_TRACE_ENTRY_ID = "hala.ml.autodiff.scheduler_trace_entry"
HALA_ML_AUTODIFF_PROJECT_GRADIENT_ENTRY_ID = "hala.ml.autodiff.project_gradient_entry"

_AUTODIFF_INTEGRATION_TARGETS = (
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space",
)

_AUTODIFF_RUNTIME_ALIGNMENT = (
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
)

_AUTODIFF_PUBLIC_CAPABILITIES = (
    "formal_gradient_object",
    "formal_backpropagation_trace",
    "formal_derivative_consistency_report",
    "formal_computation_graph_snapshot",
    "workflow_experiment_object_modeling_and_task_boundary_confirmation",
    "workflow_data_ingress_and_sample_asset_loading",
    "workflow_model_selection_and_training_configuration",
    "workspace_entry",
)

_AUTODIFF_INTERNAL_VALIDATION_CAPABILITIES = (
    "pytorch_workflow_migration_reference",
    "tensorflow_capability_threshold",
    "jax_template_threshold",
    "avx2_tree_and_feature_evaluation",
    "avx512_tensor_small_batch_evaluation",
    "cuda_training_inference_batch_evaluation",
    "external_bridge_exit_plan",
)

_AUTODIFF_REFERENCE_PROFILES = (
    "pytorch_workflow_reference",
    "tensorflow_capability_threshold",
    "jax_result_explanation_threshold",
)

_AUTODIFF_HARDWARE_LANES = (
    "avx2_feature_processing_and_tree_batch_path",
    "avx512_tensor_operator_and_small_batch_training_path",
    "cuda_training_and_inference_batch_path",
)

_AUTODIFF_TRAIN_CONFIG_ALIASES = {
    "epochs": "max_iterations",
    "max_iter": "max_iterations",
    "iterations": "max_iterations",
    "n_iter": "max_iterations",
    "num_epochs": "max_iterations",
    "lr": "learning_rate",
    "random_state": "random_seed",
    "seed": "random_seed",
    "weight_decay": "reg_lambda",
}

_AUTODIFF_NATIVE_BACKEND_KEYS = ("c_ctypes", "c_pybind", "rust", "zig")

_AUTODIFF_DOCUMENTATION_ASSETS = (
    HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET,
    HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
    HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
    HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
    HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
)

_AUTODIFF_SHARED_FOUNDATION_ALIGNMENT = {
    "runtime.error_model": (
        "Autodiff failures, gate status transitions and external-bridge exit criteria reuse the unified "
        "runtime error model instead of introducing a private exception vocabulary."
    ),
    "runtime.diagnostic_tags": (
        "Acceptance gates, workspace routing and teaching or research samples reuse unified diagnostic tags "
        "so desktop, scheduler and project-space tooling read one label set."
    ),
    "memory.object_pool": (
        "Gradient objects, reverse traces and transient execution caches stay inside the shared allocator and "
        "object-pool boundary instead of shipping a private cache manager."
    ),
    "array.tensor_sparse_container": (
        "Tensor values, gradient payloads and computation-graph attachments reuse the shared array and sparse "
        "container operator exit rather than bypassing formal tensor objects."
    ),
    "numeric.special_function_core": (
        "Derivative checks and stabilized nonlinear operators reuse the numeric and special-function core so "
        "result interpretation stays aligned across modules."
    ),
}

_AUTODIFF_STAGE_EXIT_CRITERIA = (
    "four formal objects freeze naming version semantics parameter conventions and result interpretation together",
    "three required workflows run through shared runtime diagnostics and formal asset packs without ad-hoc scripts",
    "teaching and research public samples pass functional completeness numerical stability and performance ceiling gates",
    "desktop workspace scheduler and project-space integration entries stay bound to the same formal object routes",
    "temporary external tensor bridges remain validation-only and every reusable reclaim point is routed into doc02",
)


class AutodiffStage(str, Enum):
    FOUNDATION_FROZEN = "foundation_frozen"
    FIRST_USABLE = "first_usable_capability"
    CROSS_MODULE = "cross_module_coordination"
    PERFORMANCE_CLOSURE = "performance_closure"


class AutodiffCommitmentLevel(str, Enum):
    PUBLIC_MAINLINE = "public_mainline"
    INTERNAL_VALIDATION = "internal_validation"


class AutodiffGateDimension(str, Enum):
    FUNCTIONAL_COMPLETENESS = "functional_completeness"
    NUMERICAL_STABILITY = "numerical_stability"
    PERFORMANCE_CEILING = "performance_ceiling"


def _plain_value(value: Any) -> Any:
    if isinstance(value, Enum):
        return value.value
    if isinstance(value, np.ndarray):
        return value.tolist()
    if isinstance(value, np.generic):
        return value.item()
    if hasattr(value, "to_dict"):
        return value.to_dict()
    if isinstance(value, tuple):
        return [_plain_value(item) for item in value]
    if isinstance(value, list):
        return [_plain_value(item) for item in value]
    if isinstance(value, dict):
        return {key: _plain_value(item) for key, item in value.items()}
    return value


def _normalize_train_config_mapping(
    config: Mapping[str, Any],
    config_type: type[Any],
) -> dict[str, Any]:
    valid_fields = {field.name for field in fields(config_type)}
    normalized: dict[str, Any] = {}
    unexpected: list[str] = []

    for key, value in dict(config).items():
        canonical_key = _AUTODIFF_TRAIN_CONFIG_ALIASES.get(key, key)
        if canonical_key not in valid_fields:
            unexpected.append(str(key))
            continue
        if canonical_key in normalized:
            if normalized[canonical_key] != value:
                raise TypeError(
                    f"config received conflicting values for {canonical_key!r}"
                )
            continue
        normalized[canonical_key] = value

    if unexpected:
        unexpected_fields = ", ".join(sorted(unexpected))
        raise TypeError(f"config received unexpected field(s): {unexpected_fields}")
    return normalized


def _dataclass_to_dict(value: Any) -> Dict[str, Any]:
    return {field.name: _plain_value(getattr(value, field.name)) for field in fields(value)}


def _metric_passes(comparator: str, actual: float, threshold: float) -> bool:
    if comparator == "<=":
        return actual <= threshold
    if comparator == ">=":
        return actual >= threshold
    if comparator == "<":
        return actual < threshold
    if comparator == ">":
        return actual > threshold
    return actual == threshold


def _find_by_attr(items: Sequence[Any], attr_name: str, attr_value: str) -> Any | None:
    for item in items:
        if getattr(item, attr_name, None) == attr_value:
            return item
    return None


def _object_is_covered_by_asset_packs(object_id: str) -> bool:
    return any(object_id in pack.formal_objects for pack in hala_ml_autodiff_asset_packs())


def _object_is_covered_by_public_cases(object_id: str) -> bool:
    return any(
        case.public_sample and object_id in case.required_objects
        for case in hala_ml_autodiff_acceptance_cases()
    )


def _workflow_has_public_capability(workflow_id: str) -> bool:
    return any(
        contract.commitment is AutodiffCommitmentLevel.PUBLIC_MAINLINE
        and workflow_id in contract.workflows
        for contract in hala_ml_autodiff_capability_contracts()
    )


def _workflow_has_public_template(workflow_id: str) -> bool:
    return any(
        template.commitment is AutodiffCommitmentLevel.PUBLIC_MAINLINE
        and template.workflow_id == workflow_id
        for template in hala_ml_autodiff_template_assets()
    )


def _workflow_has_public_case(workflow_id: str) -> bool:
    return any(
        case.public_sample and case.workflow_id == workflow_id
        for case in hala_ml_autodiff_acceptance_cases()
    )


def _formal_object_coverage_ratio() -> float:
    formal_objects = hala_ml_autodiff_formal_objects()
    if not formal_objects:
        return 0.0
    covered = sum(
        1
        for formal_object in formal_objects
        if formal_object.commitment is AutodiffCommitmentLevel.PUBLIC_MAINLINE
        and formal_object.integration_targets
        and _object_is_covered_by_asset_packs(formal_object.object_id)
        and _object_is_covered_by_public_cases(formal_object.object_id)
    )
    return covered / len(formal_objects)


def _required_workflow_coverage_ratio() -> float:
    workflows = hala_ml_autodiff_workflow_contracts()
    if not workflows:
        return 0.0
    covered = sum(
        1
        for workflow in workflows
        if workflow.commitment is AutodiffCommitmentLevel.PUBLIC_MAINLINE
        and workflow.runtime_alignment
        and workflow.reference_profile
        and _workflow_has_public_capability(workflow.workflow_id)
        and _workflow_has_public_template(workflow.workflow_id)
        and _workflow_has_public_case(workflow.workflow_id)
        and all(
            _object_is_covered_by_asset_packs(object_id)
            and _object_is_covered_by_public_cases(object_id)
            for object_id in workflow.required_objects
        )
    )
    return covered / len(workflows)


@dataclass(frozen=True)
class AutodiffGradientObject:
    parameter_name: str
    tensor_shape: Tuple[int, ...]
    l2_norm: float
    max_abs: float
    workspace_targets: Tuple[str, ...] = _AUTODIFF_INTEGRATION_TARGETS
    schema_version: int = HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ML_AUTODIFF_OBJECT_VERSION_TAG
    asset_path: str = HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffBackpropagationTrace:
    graph_id: str
    visit_count: int
    max_depth: int
    operations: Tuple[str, ...]
    gradient_norm_preview: Tuple[float, ...]
    workspace_targets: Tuple[str, ...] = _AUTODIFF_INTEGRATION_TARGETS
    schema_version: int = HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ML_AUTODIFF_OBJECT_VERSION_TAG
    asset_path: str = HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffDerivativeConsistencyReport:
    graph_id: str
    checked_entries: int
    failed_entries: int
    tolerance_abs: float
    tolerance_rel: float
    max_abs_error: float
    max_rel_error: float
    passed: bool
    workspace_targets: Tuple[str, ...] = _AUTODIFF_INTEGRATION_TARGETS
    schema_version: int = HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ML_AUTODIFF_OBJECT_VERSION_TAG
    asset_path: str = HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffComputationGraphSnapshot:
    graph_id: str
    node_count: int
    edge_count: int
    leaf_count: int
    max_depth: int
    op_histogram: Mapping[str, int]
    workspace_targets: Tuple[str, ...] = _AUTODIFF_INTEGRATION_TARGETS
    schema_version: int = HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ML_AUTODIFF_OBJECT_VERSION_TAG
    asset_path: str = HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffFormalObject:
    object_id: str
    display_name: str
    asset_path: str
    commitment: AutodiffCommitmentLevel
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    schema_version: int = HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ML_AUTODIFF_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffWorkflowContract:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    commitment: AutodiffCommitmentLevel
    runtime_alignment: str
    reference_profile: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffAcceptanceGate:
    gate_id: str
    dimension: AutodiffGateDimension
    metric_id: str
    comparator: str
    threshold: float
    unit: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffTemplateAsset:
    template_id: str
    scenario: str
    workflow_id: str
    asset_path: str
    commitment: AutodiffCommitmentLevel
    reference_profile: str
    documentation_asset: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffSharedFoundationReusePoint:
    reuse_id: str
    shared_foundation: str
    scope: str
    writeback_target: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffRelationshipContract:
    relation_id: str
    counterpart: str
    relation_kind: str
    scope: str
    commitment: AutodiffCommitmentLevel
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffRoleContract:
    role_id: str
    display_name: str
    productivity_goal: str
    supported_workflows: Tuple[str, ...]
    required_objects: Tuple[str, ...]
    abstraction_boundary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffPromotionRule:
    rule_id: str
    capability_id: str
    current_stage: AutodiffStage
    next_stage: AutodiffStage
    promotion_rule: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffHardwareLanePromotion:
    lane_id: str
    commitment: AutodiffCommitmentLevel
    current_stage: AutodiffStage
    target_stage: AutodiffStage
    default_status: str
    user_visible_metric: str
    promotion_rule: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffAssetPack:
    pack_id: str
    asset_root: str
    formal_objects: Tuple[str, ...]
    commitment: AutodiffCommitmentLevel
    integration_targets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffFormalObjectAsset:
    asset_path: str
    formal_object: AutodiffFormalObject
    sample_bindings: Tuple[Mapping[str, Any], ...]
    integration_targets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffCapabilityContract:
    capability_id: str
    commitment: AutodiffCommitmentLevel
    promotion_stage: AutodiffStage
    promotion_rule: str
    workflows: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffExternalBridgePlan:
    bridge_id: str
    enabled_by_default: bool
    temporary_scope: Tuple[str, ...]
    replacement_stage: AutodiffStage
    exit_conditions: Tuple[str, ...]
    reference_projects: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffAcceptanceCase:
    case_id: str
    scenario: str
    workflow_id: str
    asset_path: str
    required_objects: Tuple[str, ...]
    max_relative_error: float
    max_absolute_error: float
    reference_profile: str
    documentation_asset: str
    public_sample: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffIntegrationEntry:
    entry_id: str
    target_system: str
    primary_object_id: str
    asset_path: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffWorkspaceRoute:
    entry_id: str
    target_system: str
    primary_object_id: str
    asset_path: str
    required_workflows: Tuple[str, ...]
    selected_sample_ids: Tuple[str, ...]
    selected_workflow_ids: Tuple[str, ...]
    acceptance_gate_ids: Tuple[str, ...]
    documentation_assets: Tuple[str, ...]
    schema_version: int = HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ML_AUTODIFF_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffAcceptanceSamplePacket:
    sample_id: str
    scenario: str
    workflow_id: str
    reference_profile: str
    public: bool
    gradient_object: AutodiffGradientObject
    backpropagation_trace: AutodiffBackpropagationTrace
    derivative_consistency_report: AutodiffDerivativeConsistencyReport
    computation_graph_snapshot: AutodiffComputationGraphSnapshot
    documentation_asset: str
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ML_AUTODIFF_OBJECT_VERSION_TAG
    asset_path: str = HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffAcceptanceEvaluation:
    schema_version: int
    version_tag: str
    asset_path: str
    metrics: Mapping[str, float]
    evaluated_sample_count: int
    failing_gate_count: int
    passed: bool
    failing_gate_ids: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    diagnostic_count: int
    functional_completeness_passed: bool
    numerical_stability_passed: bool
    performance_ceiling_passed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffHardwarePromotionEvaluation:
    packet: str
    stage: AutodiffStage
    version_tag: str
    hardware_evaluation_lanes: Tuple[str, ...]
    lane_promotions: Tuple[AutodiffHardwareLanePromotion, ...]
    promotion_rule: str
    runtime_alignment: Tuple[str, ...]
    reference_profiles: Tuple[str, ...]
    stage_exit_criteria: Tuple[str, ...]
    external_bridge_plan: AutodiffExternalBridgePlan
    acceptance_evaluation: AutodiffAcceptanceEvaluation
    asset_path: str = HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffAssetConsistencyReport:
    asset_root: str
    checked_assets: Tuple[str, ...]
    missing_assets: Tuple[str, ...]
    invalid_assets: Tuple[str, ...]
    drifted_assets: Tuple[str, ...]
    passed: bool
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffWorkspaceEntry:
    entry_id: str
    foundation_packet: "AutodiffFoundationPacket"
    selected_case_id: str | None
    acceptance_samples: Tuple[AutodiffAcceptanceSamplePacket, ...]
    acceptance_evaluation: AutodiffAcceptanceEvaluation
    integration_entries: Tuple[AutodiffIntegrationEntry, ...]
    documentation_assets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_ML_AUTODIFF_OBJECT_VERSION_TAG
    asset_path: str = HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffFoundationPacket:
    packet: str
    stage: AutodiffStage
    surface_packet: PythonSurfaceBackendPacket
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    capability_contracts: Tuple[AutodiffCapabilityContract, ...]
    formal_objects: Tuple[AutodiffFormalObject, ...]
    workflows: Tuple[AutodiffWorkflowContract, ...]
    acceptance_gates: Tuple[AutodiffAcceptanceGate, ...]
    asset_packs: Tuple[AutodiffAssetPack, ...]
    template_assets: Tuple[AutodiffTemplateAsset, ...]
    acceptance_cases: Tuple[AutodiffAcceptanceCase, ...]
    integration_entries: Tuple[AutodiffIntegrationEntry, ...]
    external_bridge_plan: AutodiffExternalBridgePlan
    runtime_alignment: Tuple[str, ...]
    shared_foundation_alignment: Mapping[str, str]
    shared_foundation_reuse_points: Tuple[AutodiffSharedFoundationReusePoint, ...]
    relationship_contracts: Tuple[AutodiffRelationshipContract, ...]
    role_contracts: Tuple[AutodiffRoleContract, ...]
    promotion_rules: Tuple[AutodiffPromotionRule, ...]
    documentation_assets: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    reference_profiles: Tuple[str, ...]
    hardware_evaluation_lanes: Tuple[str, ...]
    stage_exit_criteria: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffLinearRegressionTrainConfig:
    learning_rate: float = 0.01
    max_iterations: int = 1000
    tolerance: float = 1.0e-6
    reg_lambda: float = 0.0
    batch_size: int = 0
    random_seed: int = 42
    fit_intercept: bool = True

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffLinearRegressionModel:
    coef_: np.ndarray
    intercept_: float
    r_squared: float
    mse: float
    backend: str

    def predict(self, X: Any) -> np.ndarray:
        features = _autodiff_linear_regression_input_matrix(X, self.coef_.shape[0])
        return features @ np.asarray(self.coef_, dtype=np.float64) + float(self.intercept_)

    def score(self, X: Any, y: Any) -> float:
        _, targets = _autodiff_linear_regression_training_arrays(X, y)
        predictions = self.predict(X)
        residual = float(np.sum(np.square(targets - predictions)))
        total = float(np.sum(np.square(targets - np.mean(targets))))
        if total <= 1.0e-15:
            return 0.0
        return 1.0 - residual / total

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffLinearRegressionFitReport:
    epochs_completed: int
    initial_loss: float
    final_loss: float
    best_loss: float
    final_gradient_object: AutodiffGradientObject
    final_backpropagation_trace: AutodiffBackpropagationTrace
    final_derivative_consistency_report: AutodiffDerivativeConsistencyReport
    final_computation_graph_snapshot: AutodiffComputationGraphSnapshot
    status: int
    status_name: str
    backend: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffLinearRegressionFitResult:
    model: AutodiffLinearRegressionModel
    report: AutodiffLinearRegressionFitReport

    @property
    def coef_(self) -> np.ndarray:
        return self.model.coef_

    @property
    def intercept_(self) -> float:
        return self.model.intercept_

    def predict(self, X: Any) -> np.ndarray:
        return self.model.predict(X)

    def score(self, X: Any, y: Any) -> float:
        return self.model.score(X, y)

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def __iter__(self):
        yield self.model
        yield self.report


@dataclass(frozen=True)
class AutodiffBinaryLogisticRegressionTrainConfig:
    learning_rate: float = 0.01
    max_iterations: int = 1000
    tolerance: float = 1.0e-6
    reg_lambda: float = 0.0
    batch_size: int = 0
    random_seed: int = 42
    fit_intercept: bool = True

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffBinaryLogisticRegressionModel:
    coef_: np.ndarray
    intercept_: float
    accuracy: float
    loss: float
    backend: str

    def decision_function(self, X: Any) -> np.ndarray:
        features = _autodiff_linear_regression_input_matrix(X, self.coef_.shape[0])
        return features @ np.asarray(self.coef_, dtype=np.float64) + float(self.intercept_)

    def predict_proba(self, X: Any) -> np.ndarray:
        logits = self.decision_function(X)
        probabilities = 1.0 / (1.0 + np.exp(-np.clip(logits, -500.0, 500.0)))
        return np.ascontiguousarray(probabilities, dtype=np.float64)

    def predict(self, X: Any) -> np.ndarray:
        return (self.predict_proba(X) >= 0.5).astype(np.int64)

    def score(self, X: Any, y: Any) -> float:
        _, targets = _autodiff_binary_logistic_regression_training_arrays(X, y)
        predictions = self.predict(X)
        return float(np.mean(predictions == targets.astype(np.int64)))

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffBinaryLogisticRegressionFitReport:
    epochs_completed: int
    initial_loss: float
    final_loss: float
    best_loss: float
    final_accuracy: float
    final_gradient_object: AutodiffGradientObject
    final_backpropagation_trace: AutodiffBackpropagationTrace
    final_derivative_consistency_report: AutodiffDerivativeConsistencyReport
    final_computation_graph_snapshot: AutodiffComputationGraphSnapshot
    status: int
    status_name: str
    backend: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffBinaryLogisticRegressionFitResult:
    model: AutodiffBinaryLogisticRegressionModel
    report: AutodiffBinaryLogisticRegressionFitReport

    @property
    def coef_(self) -> np.ndarray:
        return self.model.coef_

    @property
    def intercept_(self) -> float:
        return self.model.intercept_

    def decision_function(self, X: Any) -> np.ndarray:
        return self.model.decision_function(X)

    def predict_proba(self, X: Any) -> np.ndarray:
        return self.model.predict_proba(X)

    def predict(self, X: Any) -> np.ndarray:
        return self.model.predict(X)

    def score(self, X: Any, y: Any) -> float:
        return self.model.score(X, y)

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def __iter__(self):
        yield self.model
        yield self.report


@dataclass(frozen=True)
class AutodiffMulticlassLogisticRegressionTrainConfig:
    learning_rate: float = 0.01
    max_iterations: int = 1000
    tolerance: float = 1.0e-6
    reg_lambda: float = 0.0
    batch_size: int = 0
    random_seed: int = 42
    fit_intercept: bool = True

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffMulticlassLogisticRegressionModel:
    coef_: np.ndarray
    intercept_: np.ndarray
    n_classes: int
    accuracy: float
    loss: float
    backend: str

    def decision_function(self, X: Any) -> np.ndarray:
        features = _autodiff_linear_regression_input_matrix(X, self.coef_.shape[1])
        return np.ascontiguousarray(
            features @ np.asarray(self.coef_, dtype=np.float64).T
            + np.asarray(self.intercept_, dtype=np.float64).reshape(1, -1),
            dtype=np.float64,
        )

    def predict_proba(self, X: Any) -> np.ndarray:
        logits = self.decision_function(X)
        shifted = logits - np.max(logits, axis=1, keepdims=True)
        exp_logits = np.exp(np.clip(shifted, -500.0, 0.0))
        probabilities = exp_logits / np.sum(exp_logits, axis=1, keepdims=True)
        return np.ascontiguousarray(probabilities, dtype=np.float64)

    def predict(self, X: Any) -> np.ndarray:
        return np.argmax(self.predict_proba(X), axis=1).astype(np.int64)

    def score(self, X: Any, y: Any) -> float:
        _, targets = _autodiff_multiclass_logistic_regression_training_arrays(
            X,
            y,
            self.n_classes,
        )
        predictions = self.predict(X)
        return float(np.mean(predictions == targets.astype(np.int64)))

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffMulticlassLogisticRegressionFitReport:
    epochs_completed: int
    initial_loss: float
    final_loss: float
    best_loss: float
    final_accuracy: float
    final_gradient_object: AutodiffGradientObject
    final_backpropagation_trace: AutodiffBackpropagationTrace
    final_derivative_consistency_report: AutodiffDerivativeConsistencyReport
    final_computation_graph_snapshot: AutodiffComputationGraphSnapshot
    status: int
    status_name: str
    backend: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AutodiffMulticlassLogisticRegressionFitResult:
    model: AutodiffMulticlassLogisticRegressionModel
    report: AutodiffMulticlassLogisticRegressionFitReport

    @property
    def coef_(self) -> np.ndarray:
        return self.model.coef_

    @property
    def intercept_(self) -> np.ndarray:
        return self.model.intercept_

    def decision_function(self, X: Any) -> np.ndarray:
        return self.model.decision_function(X)

    def predict_proba(self, X: Any) -> np.ndarray:
        return self.model.predict_proba(X)

    def predict(self, X: Any) -> np.ndarray:
        return self.model.predict(X)

    def score(self, X: Any, y: Any) -> float:
        return self.model.score(X, y)

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def __iter__(self):
        yield self.model
        yield self.report


_AUTODIFF_TRAINING_REPORT_TYPES = (
    AutodiffLinearRegressionFitReport,
    AutodiffBinaryLogisticRegressionFitReport,
    AutodiffMulticlassLogisticRegressionFitReport,
)


def hala_ml_autodiff_public_capabilities() -> Tuple[str, ...]:
    fallback_capabilities = _AUTODIFF_PUBLIC_CAPABILITIES
    native_capabilities = _autodiff_native_text_sequence(
        count_name="hala_ml_autodiff_public_capability_count",
        get_name="hala_ml_autodiff_public_capability_get",
        fallback_values=fallback_capabilities,
        sequence_name="public capability",
    )
    return native_capabilities if native_capabilities is not None else fallback_capabilities


def hala_ml_autodiff_internal_validation_capabilities() -> Tuple[str, ...]:
    fallback_capabilities = _AUTODIFF_INTERNAL_VALIDATION_CAPABILITIES
    native_capabilities = _autodiff_native_text_sequence(
        count_name="hala_ml_autodiff_internal_validation_capability_count",
        get_name="hala_ml_autodiff_internal_validation_capability_get",
        fallback_values=fallback_capabilities,
        sequence_name="internal validation capability",
    )
    return native_capabilities if native_capabilities is not None else fallback_capabilities


def hala_ml_autodiff_runtime_alignment() -> Tuple[str, ...]:
    fallback_alignment = _AUTODIFF_RUNTIME_ALIGNMENT
    native_alignment = _autodiff_native_text_sequence(
        count_name="hala_ml_autodiff_runtime_alignment_count",
        get_name="hala_ml_autodiff_runtime_alignment_get",
        fallback_values=fallback_alignment,
        sequence_name="runtime alignment",
    )
    return native_alignment if native_alignment is not None else fallback_alignment


def hala_ml_autodiff_shared_foundation_alignment() -> Mapping[str, str]:
    fallback_alignment = dict(_AUTODIFF_SHARED_FOUNDATION_ALIGNMENT)
    native_alignment = _autodiff_native_shared_foundation_alignment(fallback_alignment)
    return native_alignment if native_alignment is not None else fallback_alignment


def hala_ml_autodiff_documentation_assets() -> Tuple[str, ...]:
    fallback_assets = _AUTODIFF_DOCUMENTATION_ASSETS
    native_assets = _autodiff_native_text_sequence(
        count_name="hala_ml_autodiff_documentation_asset_count",
        get_name="hala_ml_autodiff_documentation_asset_get",
        fallback_values=fallback_assets,
        sequence_name="documentation asset",
    )
    return native_assets if native_assets is not None else fallback_assets


def _autodiff_workspace_documentation_assets(
    samples: Sequence[AutodiffAcceptanceSamplePacket] | None = None,
) -> Tuple[str, ...]:
    documentation_assets = list(hala_ml_autodiff_documentation_assets())
    if samples is None:
        return tuple(documentation_assets)

    seen_assets = set(documentation_assets)
    for sample in samples:
        documentation_asset = str(sample.documentation_asset).strip()
        if not documentation_asset:
            raise ValueError(
                "explicit autodiff acceptance samples require non-empty documentation_asset"
            )
        if documentation_asset not in seen_assets:
            documentation_assets.append(documentation_asset)
            seen_assets.add(documentation_asset)
    return tuple(documentation_assets)


def hala_ml_autodiff_integration_targets() -> Tuple[str, ...]:
    fallback_targets = _AUTODIFF_INTEGRATION_TARGETS
    native_targets = _autodiff_native_text_sequence(
        count_name="hala_ml_autodiff_integration_target_count",
        get_name="hala_ml_autodiff_integration_target_get",
        fallback_values=fallback_targets,
        sequence_name="integration target",
    )
    return native_targets if native_targets is not None else fallback_targets


def hala_ml_autodiff_reference_profiles() -> Tuple[str, ...]:
    fallback_profiles = _AUTODIFF_REFERENCE_PROFILES
    native_profiles = _autodiff_native_text_sequence(
        count_name="hala_ml_autodiff_reference_profile_count",
        get_name="hala_ml_autodiff_reference_profile_get",
        fallback_values=fallback_profiles,
        sequence_name="reference profile",
    )
    return native_profiles if native_profiles is not None else fallback_profiles


def hala_ml_autodiff_hardware_evaluation_lanes() -> Tuple[str, ...]:
    fallback_lanes = _AUTODIFF_HARDWARE_LANES
    native_lanes = _autodiff_native_text_sequence(
        count_name="hala_ml_autodiff_hardware_evaluation_lane_count",
        get_name="hala_ml_autodiff_hardware_evaluation_lane_get",
        fallback_values=fallback_lanes,
        sequence_name="hardware evaluation lane",
    )
    return native_lanes if native_lanes is not None else fallback_lanes


def hala_ml_autodiff_stage_exit_criteria() -> Tuple[str, ...]:
    fallback_criteria = _AUTODIFF_STAGE_EXIT_CRITERIA
    native_criteria = _autodiff_native_text_sequence(
        count_name="hala_ml_autodiff_stage_exit_criteria_count",
        get_name="hala_ml_autodiff_stage_exit_criteria_get",
        fallback_values=fallback_criteria,
        sequence_name="stage exit criteria",
    )
    return native_criteria if native_criteria is not None else fallback_criteria


def hala_ml_autodiff_formal_objects() -> Tuple[AutodiffFormalObject, ...]:
    fallback_objects = (
        AutodiffFormalObject(
            object_id="gradient_object",
            display_name="Gradient Object",
            asset_path=HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET,
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(
                "experiment_object_modeling_and_task_boundary_confirmation",
                "model_selection_and_training_configuration",
            ),
            integration_targets=hala_ml_autodiff_integration_targets(),
        ),
        AutodiffFormalObject(
            object_id="backpropagation_trace",
            display_name="Backpropagation Trace",
            asset_path=HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET,
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(
                "data_ingress_and_sample_asset_loading",
                "model_selection_and_training_configuration",
            ),
            integration_targets=hala_ml_autodiff_integration_targets(),
        ),
        AutodiffFormalObject(
            object_id="derivative_consistency_report",
            display_name="Derivative Consistency Report",
            asset_path=HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET,
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=("model_selection_and_training_configuration",),
            integration_targets=hala_ml_autodiff_integration_targets(),
        ),
        AutodiffFormalObject(
            object_id="computation_graph_snapshot",
            display_name="Computation Graph Snapshot",
            asset_path=HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(
                "experiment_object_modeling_and_task_boundary_confirmation",
                "data_ingress_and_sample_asset_loading",
                "model_selection_and_training_configuration",
            ),
            integration_targets=hala_ml_autodiff_integration_targets(),
        ),
    )
    native_objects = _autodiff_native_formal_objects(fallback_objects)
    return native_objects if native_objects is not None else fallback_objects


def hala_ml_autodiff_formal_object_find(object_id: str) -> AutodiffFormalObject | None:
    object_key = str(object_id)
    fallback = _find_by_attr(hala_ml_autodiff_formal_objects(), "object_id", object_key)
    lib = _autodiff_native_library()
    native_find = (
        getattr(lib, "hala_ml_autodiff_formal_object_contract_find", None)
        if lib is not None
        else None
    )
    if native_find is not None:
        native_value = native_find(object_key.encode("utf-8"))
        if not native_value:
            return None
        decoded = _autodiff_decode_native_formal_object_contract(native_value.contents)
        if fallback is None:
            return None
        if not _autodiff_contract_values_match(fallback, decoded):
            return fallback
        return decoded
    return fallback


def hala_ml_autodiff_workflow_contracts() -> Tuple[AutodiffWorkflowContract, ...]:
    fallback_contracts = (
        AutodiffWorkflowContract(
            workflow_id="experiment_object_modeling_and_task_boundary_confirmation",
            display_name="Experiment Object Modeling And Task Boundary Confirmation",
            required_objects=("gradient_object", "computation_graph_snapshot"),
            outputs=("computation_graph_snapshot",),
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            runtime_alignment="runtime.error_model",
            reference_profile="pytorch_workflow_reference",
        ),
        AutodiffWorkflowContract(
            workflow_id="data_ingress_and_sample_asset_loading",
            display_name="Data Ingress And Sample Asset Loading",
            required_objects=("backpropagation_trace", "computation_graph_snapshot"),
            outputs=("backpropagation_trace", "computation_graph_snapshot"),
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            runtime_alignment="runtime.diagnostic_tags",
            reference_profile="pytorch_workflow_reference",
        ),
        AutodiffWorkflowContract(
            workflow_id="model_selection_and_training_configuration",
            display_name="Model Selection And Training Configuration",
            required_objects=(
                "gradient_object",
                "backpropagation_trace",
                "derivative_consistency_report",
                "computation_graph_snapshot",
            ),
            outputs=(
                "gradient_object",
                "backpropagation_trace",
                "derivative_consistency_report",
                "computation_graph_snapshot",
            ),
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            runtime_alignment="runtime.error_model",
            reference_profile="jax_result_explanation_threshold",
        ),
    )
    native_contracts = _autodiff_native_workflow_contracts(fallback_contracts)
    return native_contracts if native_contracts is not None else fallback_contracts


def hala_ml_autodiff_workflow_contract_find(
    workflow_id: str,
) -> AutodiffWorkflowContract | None:
    workflow_key = str(workflow_id)
    fallback = _find_by_attr(
        hala_ml_autodiff_workflow_contracts(),
        "workflow_id",
        workflow_key,
    )
    lib = _autodiff_native_library()
    native_find = (
        getattr(lib, "hala_ml_autodiff_workflow_contract_find", None)
        if lib is not None
        else None
    )
    if native_find is not None:
        native_value = native_find(workflow_key.encode("utf-8"))
        if not native_value:
            return None
        decoded = _autodiff_decode_native_workflow_contract(native_value.contents)
        if fallback is None:
            return None
        if not _autodiff_contract_values_match(fallback, decoded):
            return fallback
        return decoded
    return fallback


def hala_ml_autodiff_acceptance_gates() -> Tuple[AutodiffAcceptanceGate, ...]:
    fallback_gates = (
        AutodiffAcceptanceGate(
            gate_id="formal_object_coverage",
            dimension=AutodiffGateDimension.FUNCTIONAL_COMPLETENESS,
            metric_id="formal_object_coverage_ratio",
            comparator=">=",
            threshold=1.0,
            unit="ratio",
            evidence_assets=tuple(obj.asset_path for obj in hala_ml_autodiff_formal_objects()),
        ),
        AutodiffAcceptanceGate(
            gate_id="required_workflow_coverage",
            dimension=AutodiffGateDimension.FUNCTIONAL_COMPLETENESS,
            metric_id="required_workflow_coverage_ratio",
            comparator=">=",
            threshold=1.0,
            unit="ratio",
            evidence_assets=tuple(dict.fromkeys((
                *(contract.workflow_id for contract in hala_ml_autodiff_workflow_contracts()),
                *(
                    template.asset_path
                    for template in hala_ml_autodiff_template_assets()
                    if template.commitment is AutodiffCommitmentLevel.PUBLIC_MAINLINE
                ),
                *(
                    case.asset_path
                    for case in hala_ml_autodiff_acceptance_cases()
                    if case.public_sample
                ),
            ))),
        ),
        AutodiffAcceptanceGate(
            gate_id="derivative_consistency_relative_error",
            dimension=AutodiffGateDimension.NUMERICAL_STABILITY,
            metric_id="max_relative_error",
            comparator="<=",
            threshold=1.0e-6,
            unit="relative_error",
            evidence_assets=(
                HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET,
                HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
                HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
                HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
                HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
            ),
        ),
        AutodiffAcceptanceGate(
            gate_id="derivative_consistency_absolute_error",
            dimension=AutodiffGateDimension.NUMERICAL_STABILITY,
            metric_id="max_absolute_error",
            comparator="<=",
            threshold=1.0e-8,
            unit="absolute_error",
            evidence_assets=(HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET,),
        ),
        AutodiffAcceptanceGate(
            gate_id="frozen_baseline_throughput",
            dimension=AutodiffGateDimension.PERFORMANCE_CEILING,
            metric_id="normalized_throughput_to_frozen_baseline",
            comparator=">=",
            threshold=1.0,
            unit="baseline_ratio",
            evidence_assets=hala_ml_autodiff_hardware_evaluation_lanes(),
        ),
    )
    native_gates = _autodiff_native_acceptance_gates(fallback_gates)
    return native_gates if native_gates is not None else fallback_gates


def hala_ml_autodiff_acceptance_gate_find(gate_id: str) -> AutodiffAcceptanceGate | None:
    gate_key = str(gate_id)
    fallback = _find_by_attr(hala_ml_autodiff_acceptance_gates(), "gate_id", gate_key)
    lib = _autodiff_native_library()
    native_find = (
        getattr(lib, "hala_ml_autodiff_acceptance_gate_find", None)
        if lib is not None
        else None
    )
    if native_find is not None:
        native_value = native_find(gate_key.encode("utf-8"))
        if not native_value:
            return None
        decoded = _autodiff_decode_native_acceptance_gate(native_value.contents)
        if fallback is None:
            return None
        if not _autodiff_contract_values_match(fallback, decoded):
            return fallback
        return decoded
    return fallback


def hala_ml_autodiff_shared_foundation_reuse_points() -> Tuple[AutodiffSharedFoundationReusePoint, ...]:
    fallback_points = (
        AutodiffSharedFoundationReusePoint(
            reuse_id="shared_runtime_error_model",
            shared_foundation="unified_runtime_and_error_model",
            scope="gradient object capture acceptance gates and workspace diagnostics reuse the shared runtime status model",
            writeback_target="doc02://unified_runtime_and_error_model/autodiff_error_semantics",
            evidence_assets=(
                "runtime.error_model",
                HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET,
                HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET,
            ),
        ),
        AutodiffSharedFoundationReusePoint(
            reuse_id="shared_runtime_diagnostic_tags",
            shared_foundation="unified_runtime_and_error_model",
            scope="public samples scheduler traces and workspace entries reuse one diagnostic tag vocabulary",
            writeback_target="doc02://unified_runtime_and_error_model/autodiff_diagnostic_tags",
            evidence_assets=(
                "runtime.diagnostic_tags",
                HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
                HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
            ),
        ),
        AutodiffSharedFoundationReusePoint(
            reuse_id="shared_memory_allocator_and_object_pool",
            shared_foundation="unified_memory_allocator_and_object_pool",
            scope="reverse execution cache and intermediate gradient buffers stay inside the shared allocator and object-pool boundary",
            writeback_target="doc02://unified_memory_allocator_and_object_pool/autodiff_execution_cache",
            evidence_assets=(
                "memory.object_pool",
                HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET,
                "packages/gradient_execution_cache_pack",
            ),
        ),
        AutodiffSharedFoundationReusePoint(
            reuse_id="shared_array_tensor_and_sparse_container",
            shared_foundation="array_tensor_and_sparse_container",
            scope="formal tensors gradients and graph snapshots route through the shared tensor and sparse-container object model",
            writeback_target="doc02://array_tensor_and_sparse_container/autodiff_tensor_object_routes",
            evidence_assets=(
                "array.tensor_sparse_container",
                HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET,
                HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
            ),
        ),
        AutodiffSharedFoundationReusePoint(
            reuse_id="shared_numeric_and_special_function_core",
            shared_foundation="numeric_and_special_function_core",
            scope="stabilized nonlinear operators and derivative-consistency interpretation reuse the shared numeric and special-function core",
            writeback_target="doc02://numeric_and_special_function_core/autodiff_stability_contracts",
            evidence_assets=(
                "numeric.special_function_core",
                HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET,
                HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
            ),
        ),
        AutodiffSharedFoundationReusePoint(
            reuse_id="formal_workflow_template_writeback",
            shared_foundation="formal_engineering_assets",
            scope="public experiment ingress teaching and research templates are written back into document-02 for next-stage workflow reuse",
            writeback_target="doc02://formal_engineering_assets/tensor_autodiff_workflow_templates",
            evidence_assets=(
                HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
                HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
                HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
                HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
            ),
        ),
        AutodiffSharedFoundationReusePoint(
            reuse_id="formal_benchmark_baseline_writeback",
            shared_foundation="formal_engineering_assets",
            scope="derivative-consistency and hardware baseline evidence are written back into document-02 for first-usable and performance-stage reuse",
            writeback_target="doc02://formal_engineering_assets/tensor_autodiff_benchmark_baselines",
            evidence_assets=(
                HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET,
                HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET,
                HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET,
            ),
        ),
    )
    native_points = _autodiff_native_shared_foundation_reuse_points(fallback_points)
    return native_points if native_points is not None else fallback_points


def hala_ml_autodiff_shared_foundation_reuse_point_find(
    reuse_id: str,
) -> AutodiffSharedFoundationReusePoint | None:
    reuse_key = str(reuse_id)
    fallback = _find_by_attr(
        hala_ml_autodiff_shared_foundation_reuse_points(),
        "reuse_id",
        reuse_key,
    )
    lib = _autodiff_native_library()
    native_find = (
        getattr(lib, "hala_ml_autodiff_shared_foundation_reuse_point_find", None)
        if lib is not None
        else None
    )
    if native_find is not None:
        native_value = native_find(reuse_key.encode("utf-8"))
        if not native_value:
            return None
        decoded = _autodiff_decode_native_shared_foundation_reuse_point(
            native_value.contents
        )
        if fallback is None or not _autodiff_contract_values_match(fallback, decoded):
            raise RuntimeError("native autodiff shared foundation reuse point drifted")
        return decoded
    return fallback


def hala_ml_autodiff_relationship_contracts() -> Tuple[AutodiffRelationshipContract, ...]:
    fallback_contracts = (
        AutodiffRelationshipContract(
            relation_id="shared_runtime_and_error_model",
            counterpart="unified_runtime_and_error_model",
            relation_kind="shared_foundation_alignment",
            scope="Autodiff object failures gate states and public diagnostics remain inside the unified runtime error model.",
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            evidence_assets=("runtime.error_model", "runtime.diagnostic_tags", HALA_ML_AUTODIFF_FOUNDATION_PACKET_ASSET),
        ),
        AutodiffRelationshipContract(
            relation_id="shared_memory_allocator_and_object_pool",
            counterpart="unified_memory_allocator_and_object_pool",
            relation_kind="shared_foundation_alignment",
            scope="Gradient and execution-cache intermediates cannot create a second allocator or private cache lifetime model.",
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            evidence_assets=("memory.object_pool", HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET),
        ),
        AutodiffRelationshipContract(
            relation_id="shared_array_tensor_sparse_container",
            counterpart="array_tensor_and_sparse_container",
            relation_kind="shared_foundation_alignment",
            scope="Formal tensors and graph payloads stay attached to the shared tensor and sparse-container object exit.",
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            evidence_assets=(
                "array.tensor_sparse_container",
                HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET,
                HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
            ),
        ),
        AutodiffRelationshipContract(
            relation_id="shared_numeric_and_special_function_core",
            counterpart="numeric_and_special_function_core",
            relation_kind="shared_foundation_alignment",
            scope="Derivative validation and stabilized nonlinear operators reuse the numeric and special-function core for result interpretation.",
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            evidence_assets=("numeric.special_function_core", HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET),
        ),
        AutodiffRelationshipContract(
            relation_id="workflow_experiment_object_modeling_binding",
            counterpart="experiment_object_modeling_and_task_boundary_confirmation",
            relation_kind="workflow_binding",
            scope="Gradient objects and computation-graph snapshots are the formal payloads for experiment boundary confirmation.",
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            evidence_assets=(
                HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET,
                HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
            ),
        ),
        AutodiffRelationshipContract(
            relation_id="workflow_data_ingress_binding",
            counterpart="data_ingress_and_sample_asset_loading",
            relation_kind="workflow_binding",
            scope="Backpropagation traces and graph snapshots become formal ingress-side sample assets instead of temporary trace dumps.",
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            evidence_assets=(
                HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET,
                HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
            ),
        ),
        AutodiffRelationshipContract(
            relation_id="workflow_training_configuration_binding",
            counterpart="model_selection_and_training_configuration",
            relation_kind="workflow_binding",
            scope="All four formal objects and the quantified gate set converge in the formal training-configuration workflow.",
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            evidence_assets=(
                HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET,
                HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET,
                HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET,
                HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
            ),
        ),
        AutodiffRelationshipContract(
            relation_id="whole_machine_desktop_workspace_binding",
            counterpart="unified_desktop_shell_workspace",
            relation_kind="whole_machine_integration",
            scope="Computation-graph snapshots and packaged public samples enter the desktop shell through the frozen autodiff workspace entry.",
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            evidence_assets=(
                HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
                "desktop_shell.workspace",
                HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
            ),
        ),
        AutodiffRelationshipContract(
            relation_id="whole_machine_task_scheduler_binding",
            counterpart="unified_task_scheduler",
            relation_kind="whole_machine_integration",
            scope="Backpropagation traces and execution-cache packs enter the unified task scheduler through the frozen autodiff workspace entry.",
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            evidence_assets=(
                HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
                "task_scheduler",
                HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET,
            ),
        ),
        AutodiffRelationshipContract(
            relation_id="whole_machine_project_engineering_space_binding",
            counterpart="unified_project_and_engineering_space",
            relation_kind="whole_machine_integration",
            scope="Gradient objects and graph snapshots enter the unified project and engineering space through the frozen autodiff workspace entry.",
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            evidence_assets=(
                HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
                "project_space",
                HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET,
                HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
            ),
        ),
        AutodiffRelationshipContract(
            relation_id="pytorch_workflow_reference_boundary",
            counterpart="PyTorch",
            relation_kind="reference_boundary",
            scope="PyTorch is used only as a workflow organization and migration reference rather than as the default runtime implementation.",
            commitment=AutodiffCommitmentLevel.INTERNAL_VALIDATION,
            evidence_assets=("pytorch_workflow_reference", HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET),
        ),
        AutodiffRelationshipContract(
            relation_id="tensorflow_and_jax_threshold_boundary",
            counterpart="TensorFlow_and_JAX",
            relation_kind="reference_boundary",
            scope="TensorFlow defines capability floor expectations while JAX anchors research-template interpretation and result explanation thresholds.",
            commitment=AutodiffCommitmentLevel.INTERNAL_VALIDATION,
            evidence_assets=(
                "tensorflow_capability_threshold",
                "jax_result_explanation_threshold",
                HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
            ),
        ),
    )
    native_contracts = _autodiff_native_relationship_contracts(fallback_contracts)
    return native_contracts if native_contracts is not None else fallback_contracts


def hala_ml_autodiff_relationship_contract_find(
    relation_id: str,
) -> AutodiffRelationshipContract | None:
    relation_key = str(relation_id)
    fallback = _find_by_attr(
        hala_ml_autodiff_relationship_contracts(),
        "relation_id",
        relation_key,
    )
    lib = _autodiff_native_library()
    native_find = (
        getattr(lib, "hala_ml_autodiff_relationship_contract_find", None)
        if lib is not None
        else None
    )
    if native_find is not None:
        native_value = native_find(relation_key.encode("utf-8"))
        if not native_value:
            return None
        decoded = _autodiff_decode_native_relationship_contract(native_value.contents)
        if fallback is None or not _autodiff_contract_values_match(fallback, decoded):
            raise RuntimeError("native autodiff relationship contract drifted")
        return decoded
    return fallback


def hala_ml_autodiff_role_contracts() -> Tuple[AutodiffRoleContract, ...]:
    fallback_contracts = (
        AutodiffRoleContract(
            role_id="ml_algorithm_engineer",
            display_name="Machine Learning Algorithm Engineer",
            productivity_goal="Inspect gradient objects traces graph snapshots and promotion contracts directly while iterating on self-hosted training paths.",
            supported_workflows=(
                "experiment_object_modeling_and_task_boundary_confirmation",
                "data_ingress_and_sample_asset_loading",
                "model_selection_and_training_configuration",
            ),
            required_objects=(
                "gradient_object",
                "backpropagation_trace",
                "derivative_consistency_report",
                "computation_graph_snapshot",
            ),
            abstraction_boundary="Direct access to frozen objects diagnostics and workflow contracts is expected.",
        ),
        AutodiffRoleContract(
            role_id="ml_application_researcher",
            display_name="Machine Learning Application Researcher",
            productivity_goal="Complete formal experiment-boundary teaching or reproduction tasks through packaged samples templates and workspace entries without reasoning about private tensor internals.",
            supported_workflows=(
                "experiment_object_modeling_and_task_boundary_confirmation",
                "data_ingress_and_sample_asset_loading",
                "model_selection_and_training_configuration",
            ),
            required_objects=(
                "gradient_object",
                "derivative_consistency_report",
                "computation_graph_snapshot",
            ),
            abstraction_boundary="Works through formal packs templates and workspace routing while low-level execution caches remain encapsulated.",
        ),
    )
    native_contracts = _autodiff_native_role_contracts(fallback_contracts)
    return native_contracts if native_contracts is not None else fallback_contracts


def hala_ml_autodiff_role_contract_find(
    role_id: str,
) -> AutodiffRoleContract | None:
    role_key = str(role_id)
    fallback = _find_by_attr(
        hala_ml_autodiff_role_contracts(),
        "role_id",
        role_key,
    )
    lib = _autodiff_native_library()
    native_find = (
        getattr(lib, "hala_ml_autodiff_role_contract_find", None)
        if lib is not None
        else None
    )
    if native_find is not None:
        native_value = native_find(role_key.encode("utf-8"))
        if not native_value:
            return None
        decoded = _autodiff_decode_native_role_contract(native_value.contents)
        if fallback is None or not _autodiff_contract_values_match(fallback, decoded):
            raise RuntimeError("native autodiff role contract drifted")
        return decoded
    return fallback


def hala_ml_autodiff_promotion_rules() -> Tuple[AutodiffPromotionRule, ...]:
    fallback_rules = (
        AutodiffPromotionRule(
            rule_id="pytorch_reference_exit",
            capability_id="pytorch_workflow_migration_reference",
            current_stage=AutodiffStage.FOUNDATION_FROZEN,
            next_stage=AutodiffStage.FIRST_USABLE,
            promotion_rule="remove the temporary PyTorch bridge from public workflows once self-hosted formal objects remain stable in long-horizon regression",
            evidence_assets=(
                HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET,
                HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
                HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
            ),
        ),
        AutodiffPromotionRule(
            rule_id="tensorflow_capability_floor_promotion",
            capability_id="tensorflow_capability_threshold",
            current_stage=AutodiffStage.FOUNDATION_FROZEN,
            next_stage=AutodiffStage.FIRST_USABLE,
            promotion_rule="advance only after self-hosted autodiff meets the quantified capability floor without importing an external default runtime",
            evidence_assets=(
                HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET,
                HALA_ML_AUTODIFF_FOUNDATION_PACKET_ASSET,
            ),
        ),
        AutodiffPromotionRule(
            rule_id="jax_result_template_promotion",
            capability_id="jax_template_threshold",
            current_stage=AutodiffStage.FOUNDATION_FROZEN,
            next_stage=AutodiffStage.FIRST_USABLE,
            promotion_rule="advance only after research reproduction assets explain graph and derivative results without external replay tooling",
            evidence_assets=(
                HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
                HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
            ),
        ),
        AutodiffPromotionRule(
            rule_id="cross_module_workspace_scheduler_project_binding",
            capability_id="workspace_entry",
            current_stage=AutodiffStage.FIRST_USABLE,
            next_stage=AutodiffStage.CROSS_MODULE,
            promotion_rule="cross-module promotion requires identical formal object routes in desktop workspace task scheduler and project-space entries",
            evidence_assets=(
                HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
                HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET,
            ),
        ),
        AutodiffPromotionRule(
            rule_id="avx2_lane_promotion",
            capability_id="avx2_tree_and_feature_evaluation",
            current_stage=AutodiffStage.CROSS_MODULE,
            next_stage=AutodiffStage.PERFORMANCE_CLOSURE,
            promotion_rule="promote only when the AVX2 feature-processing and tree-batch path produces visible workflow throughput gain",
            evidence_assets=(HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET, HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET),
        ),
        AutodiffPromotionRule(
            rule_id="avx512_lane_promotion",
            capability_id="avx512_tensor_small_batch_evaluation",
            current_stage=AutodiffStage.CROSS_MODULE,
            next_stage=AutodiffStage.PERFORMANCE_CLOSURE,
            promotion_rule="promote only when the AVX-512 small-batch tensor path improves user-visible training latency without shifting object semantics",
            evidence_assets=(HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET, HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET),
        ),
        AutodiffPromotionRule(
            rule_id="cuda_lane_promotion",
            capability_id="cuda_training_inference_batch_evaluation",
            current_stage=AutodiffStage.CROSS_MODULE,
            next_stage=AutodiffStage.PERFORMANCE_CLOSURE,
            promotion_rule="promote only when the CUDA batch path improves training or inference experience and preserves formal asset routing",
            evidence_assets=(HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET, HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET),
        ),
        AutodiffPromotionRule(
            rule_id="external_bridge_exit_plan_promotion",
            capability_id="external_bridge_exit_plan",
            current_stage=AutodiffStage.FOUNDATION_FROZEN,
            next_stage=AutodiffStage.FIRST_USABLE,
            promotion_rule="advance only after every public workflow and reusable reclaim point no longer depends on a transient external tensor bridge",
            evidence_assets=(
                HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET,
                HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
                HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET,
            ),
        ),
    )
    native_rules = _autodiff_native_promotion_rules(fallback_rules)
    return native_rules if native_rules is not None else fallback_rules


def hala_ml_autodiff_promotion_rule_find(rule_id: str) -> AutodiffPromotionRule | None:
    rule_key = str(rule_id)
    fallback = _find_by_attr(hala_ml_autodiff_promotion_rules(), "rule_id", rule_key)
    lib = _autodiff_native_library()
    native_find = (
        getattr(lib, "hala_ml_autodiff_promotion_rule_find", None)
        if lib is not None
        else None
    )
    if native_find is not None:
        native_value = native_find(rule_key.encode("utf-8"))
        if not native_value:
            return None
        decoded = _autodiff_decode_native_promotion_rule(native_value.contents)
        if fallback is None or not _autodiff_contract_values_match(fallback, decoded):
            raise RuntimeError("native autodiff promotion rule drifted")
        return decoded
    return fallback


def hala_ml_autodiff_hardware_lane_promotions() -> Tuple[AutodiffHardwareLanePromotion, ...]:
    fallback_promotions = (
        AutodiffHardwareLanePromotion(
            lane_id="avx2_feature_processing_and_tree_batch_path",
            commitment=AutodiffCommitmentLevel.INTERNAL_VALIDATION,
            current_stage=AutodiffStage.FOUNDATION_FROZEN,
            target_stage=AutodiffStage.PERFORMANCE_CLOSURE,
            default_status="validation_only",
            user_visible_metric="feature_and_tree_batch_latency_or_throughput_gain",
            promotion_rule="keep only if feature processing and tree-model batch workflows speed up materially for users",
            evidence_assets=(HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET, HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET),
        ),
        AutodiffHardwareLanePromotion(
            lane_id="avx512_tensor_operator_and_small_batch_training_path",
            commitment=AutodiffCommitmentLevel.INTERNAL_VALIDATION,
            current_stage=AutodiffStage.FOUNDATION_FROZEN,
            target_stage=AutodiffStage.PERFORMANCE_CLOSURE,
            default_status="validation_only",
            user_visible_metric="small_batch_training_step_latency_gain",
            promotion_rule="keep only if AVX-512 tensor kernels improve small-batch training latency without splitting result objects",
            evidence_assets=(HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET, HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET),
        ),
        AutodiffHardwareLanePromotion(
            lane_id="cuda_training_and_inference_batch_path",
            commitment=AutodiffCommitmentLevel.INTERNAL_VALIDATION,
            current_stage=AutodiffStage.FOUNDATION_FROZEN,
            target_stage=AutodiffStage.PERFORMANCE_CLOSURE,
            default_status="validation_only",
            user_visible_metric="training_or_inference_batch_latency_and_throughput_gain",
            promotion_rule="keep only if CUDA improves real training or inference workflows while formal packs and diagnostics remain stable",
            evidence_assets=(HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET, HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET),
        ),
    )
    native_promotions = _autodiff_native_hardware_lane_promotions(fallback_promotions)
    return native_promotions if native_promotions is not None else fallback_promotions


def hala_ml_autodiff_hardware_lane_promotion_find(
    lane_id: str,
) -> AutodiffHardwareLanePromotion | None:
    lane_key = str(lane_id)
    fallback = _find_by_attr(
        hala_ml_autodiff_hardware_lane_promotions(),
        "lane_id",
        lane_key,
    )
    lib = _autodiff_native_library()
    native_find = (
        getattr(lib, "hala_ml_autodiff_hardware_lane_promotion_find", None)
        if lib is not None
        else None
    )
    if native_find is not None:
        native_value = native_find(lane_key.encode("utf-8"))
        if not native_value:
            return None
        decoded = _autodiff_decode_native_hardware_lane_promotion(
            native_value.contents
        )
        if fallback is None or not _autodiff_contract_values_match(fallback, decoded):
            raise RuntimeError("native autodiff hardware lane promotion drifted")
        return decoded
    return fallback


def hala_ml_autodiff_asset_packs() -> Tuple[AutodiffAssetPack, ...]:
    fallback_packs = (
        AutodiffAssetPack(
            pack_id="model_training_result_object_pack",
            asset_root="packages/model_training_result_object_pack",
            formal_objects=("gradient_object", "computation_graph_snapshot"),
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            integration_targets=hala_ml_autodiff_integration_targets(),
        ),
        AutodiffAssetPack(
            pack_id="gradient_execution_cache_pack",
            asset_root="packages/gradient_execution_cache_pack",
            formal_objects=("backpropagation_trace",),
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            integration_targets=hala_ml_autodiff_integration_targets(),
        ),
        AutodiffAssetPack(
            pack_id="model_governance_regression_sample_pack",
            asset_root="packages/model_governance_regression_sample_pack",
            formal_objects=("derivative_consistency_report",),
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            integration_targets=hala_ml_autodiff_integration_targets(),
        ),
    )
    native_packs = _autodiff_native_asset_packs(fallback_packs)
    return native_packs if native_packs is not None else fallback_packs


def hala_ml_autodiff_asset_pack_find(pack_id: str) -> AutodiffAssetPack | None:
    pack_key = str(pack_id)
    fallback = _find_by_attr(hala_ml_autodiff_asset_packs(), "pack_id", pack_key)
    lib = _autodiff_native_library()
    native_find = (
        getattr(lib, "hala_ml_autodiff_asset_pack_find", None)
        if lib is not None
        else None
    )
    if native_find is not None:
        native_value = native_find(pack_key.encode("utf-8"))
        if not native_value:
            return None
        decoded = _autodiff_decode_native_asset_pack(native_value.contents)
        if fallback is None or not _autodiff_contract_values_match(fallback, decoded):
            raise RuntimeError("native autodiff asset pack drifted")
        return decoded
    return fallback


def hala_ml_autodiff_capability_contracts() -> Tuple[AutodiffCapabilityContract, ...]:
    fallback_contracts = (
        AutodiffCapabilityContract(
            capability_id="formal_gradient_object",
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=AutodiffStage.FOUNDATION_FROZEN,
            promotion_rule="object_schema_frozen_and_regression_backed",
            workflows=(
                "experiment_object_modeling_and_task_boundary_confirmation",
                "model_selection_and_training_configuration",
            ),
        ),
        AutodiffCapabilityContract(
            capability_id="formal_backpropagation_trace",
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=AutodiffStage.FOUNDATION_FROZEN,
            promotion_rule="trace_object_frozen_and_scheduler_ready",
            workflows=(
                "data_ingress_and_sample_asset_loading",
                "model_selection_and_training_configuration",
            ),
        ),
        AutodiffCapabilityContract(
            capability_id="formal_derivative_consistency_report",
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=AutodiffStage.FOUNDATION_FROZEN,
            promotion_rule="numeric_stability_gate_is_quantified",
            workflows=("model_selection_and_training_configuration",),
        ),
        AutodiffCapabilityContract(
            capability_id="formal_computation_graph_snapshot",
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=AutodiffStage.FOUNDATION_FROZEN,
            promotion_rule="graph_snapshot_is_workspace_and_project_ready",
            workflows=(
                "experiment_object_modeling_and_task_boundary_confirmation",
                "data_ingress_and_sample_asset_loading",
                "model_selection_and_training_configuration",
            ),
        ),
        AutodiffCapabilityContract(
            capability_id="workflow_experiment_object_modeling_and_task_boundary_confirmation",
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=AutodiffStage.FOUNDATION_FROZEN,
            promotion_rule="formal_objects_cover_experiment_boundary_confirmation",
            workflows=("experiment_object_modeling_and_task_boundary_confirmation",),
        ),
        AutodiffCapabilityContract(
            capability_id="workflow_data_ingress_and_sample_asset_loading",
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=AutodiffStage.FOUNDATION_FROZEN,
            promotion_rule="trace_and_snapshot_assets_cover_ingress_workflow",
            workflows=("data_ingress_and_sample_asset_loading",),
        ),
        AutodiffCapabilityContract(
            capability_id="workflow_model_selection_and_training_configuration",
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=AutodiffStage.FOUNDATION_FROZEN,
            promotion_rule="all_four_formal_objects_pass_three_gate_regression",
            workflows=("model_selection_and_training_configuration",),
        ),
        AutodiffCapabilityContract(
            capability_id="workspace_entry",
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=AutodiffStage.FOUNDATION_FROZEN,
            promotion_rule="workspace_entry_binds_frozen_packet_acceptance_and_routing",
            workflows=(
                "experiment_object_modeling_and_task_boundary_confirmation",
                "data_ingress_and_sample_asset_loading",
                "model_selection_and_training_configuration",
            ),
        ),
        AutodiffCapabilityContract(
            capability_id="pytorch_workflow_migration_reference",
            commitment=AutodiffCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=AutodiffStage.FIRST_USABLE,
            promotion_rule="bridge_is_removed_from_public_workflow",
            workflows=("model_selection_and_training_configuration",),
        ),
        AutodiffCapabilityContract(
            capability_id="tensorflow_capability_threshold",
            commitment=AutodiffCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=AutodiffStage.FIRST_USABLE,
            promotion_rule="capability_floor_is_met_without_external_default_runtime",
            workflows=("model_selection_and_training_configuration",),
        ),
        AutodiffCapabilityContract(
            capability_id="jax_template_threshold",
            commitment=AutodiffCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=AutodiffStage.FIRST_USABLE,
            promotion_rule="result_explanation_template_matches_research_threshold",
            workflows=("model_selection_and_training_configuration",),
        ),
        AutodiffCapabilityContract(
            capability_id="avx2_tree_and_feature_evaluation",
            commitment=AutodiffCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=AutodiffStage.PERFORMANCE_CLOSURE,
            promotion_rule="feature_processing_path_beats_frozen_baseline",
            workflows=("model_selection_and_training_configuration",),
        ),
        AutodiffCapabilityContract(
            capability_id="avx512_tensor_small_batch_evaluation",
            commitment=AutodiffCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=AutodiffStage.PERFORMANCE_CLOSURE,
            promotion_rule="small_batch_tensor_path_beats_frozen_baseline",
            workflows=("model_selection_and_training_configuration",),
        ),
        AutodiffCapabilityContract(
            capability_id="cuda_training_inference_batch_evaluation",
            commitment=AutodiffCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=AutodiffStage.PERFORMANCE_CLOSURE,
            promotion_rule="cuda_path_improves_user_workflow_experience",
            workflows=("model_selection_and_training_configuration",),
        ),
        AutodiffCapabilityContract(
            capability_id="external_bridge_exit_plan",
            commitment=AutodiffCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=AutodiffStage.FIRST_USABLE,
            promotion_rule="self_hosted_objects_replace_external_bridge_everywhere",
            workflows=("model_selection_and_training_configuration",),
        ),
    )
    native_contracts = _autodiff_native_capability_contracts(fallback_contracts)
    return native_contracts if native_contracts is not None else fallback_contracts


def hala_ml_autodiff_capability_contract_find(
    capability_id: str,
) -> AutodiffCapabilityContract | None:
    capability_key = str(capability_id)
    fallback = _find_by_attr(
        hala_ml_autodiff_capability_contracts(),
        "capability_id",
        capability_key,
    )
    lib = _autodiff_native_library()
    native_find = (
        getattr(lib, "hala_ml_autodiff_capability_contract_find", None)
        if lib is not None
        else None
    )
    if native_find is not None:
        native_value = native_find(capability_key.encode("utf-8"))
        if not native_value:
            return None
        decoded = _autodiff_decode_native_capability_contract(native_value.contents)
        if fallback is None or not _autodiff_contract_values_match(fallback, decoded):
            raise RuntimeError("native autodiff capability contract drifted")
        return decoded
    return fallback


def hala_ml_autodiff_template_assets() -> Tuple[AutodiffTemplateAsset, ...]:
    fallback_templates = (
        AutodiffTemplateAsset(
            template_id="autodiff_experiment_boundary_confirmation",
            scenario="Experiment object modeling and task boundary confirmation sample",
            workflow_id="experiment_object_modeling_and_task_boundary_confirmation",
            asset_path=HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="pytorch_workflow_reference",
            documentation_asset=HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
        ),
        AutodiffTemplateAsset(
            template_id="autodiff_data_ingress_sample_loading",
            scenario="Data ingress and sample asset loading sample",
            workflow_id="data_ingress_and_sample_asset_loading",
            asset_path=HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="pytorch_workflow_reference",
            documentation_asset=HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
        ),
        AutodiffTemplateAsset(
            template_id="autodiff_teaching_sample",
            scenario="Tensor automatic differentiation teaching sample",
            workflow_id="model_selection_and_training_configuration",
            asset_path=HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="pytorch_workflow_reference",
            documentation_asset=HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
        ),
        AutodiffTemplateAsset(
            template_id="computation_graph_execution_graph_reproduction",
            scenario="Computation graph and execution graph research reproduction",
            workflow_id="model_selection_and_training_configuration",
            asset_path=HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
            commitment=AutodiffCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="jax_result_explanation_threshold",
            documentation_asset=HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
        ),
    )
    native_templates = _autodiff_native_template_assets(fallback_templates)
    return native_templates if native_templates is not None else fallback_templates


def hala_ml_autodiff_template_asset_find(template_id: str) -> AutodiffTemplateAsset | None:
    template_key = str(template_id)
    fallback = _find_by_attr(hala_ml_autodiff_template_assets(), "template_id", template_key)
    lib = _autodiff_native_library()
    native_find = (
        getattr(lib, "hala_ml_autodiff_template_asset_find", None)
        if lib is not None
        else None
    )
    if native_find is not None:
        native_value = native_find(template_key.encode("utf-8"))
        if not native_value:
            return None
        decoded = _autodiff_decode_native_template_asset(native_value.contents)
        if fallback is None or not _autodiff_contract_values_match(fallback, decoded):
            raise RuntimeError("native autodiff template asset drifted")
        return decoded
    return fallback


def _autodiff_python_acceptance_cases() -> Tuple[AutodiffAcceptanceCase, ...]:
    return (
        AutodiffAcceptanceCase(
            case_id="autodiff_experiment_boundary_confirmation",
            scenario="Experiment object modeling and task boundary confirmation sample",
            workflow_id="experiment_object_modeling_and_task_boundary_confirmation",
            asset_path=HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
            required_objects=("gradient_object", "computation_graph_snapshot"),
            max_relative_error=1.0e-6,
            max_absolute_error=1.0e-8,
            reference_profile="pytorch_workflow_reference",
            documentation_asset=HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
            public_sample=True,
        ),
        AutodiffAcceptanceCase(
            case_id="autodiff_data_ingress_sample_loading",
            scenario="Data ingress and sample asset loading sample",
            workflow_id="data_ingress_and_sample_asset_loading",
            asset_path=HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
            required_objects=("backpropagation_trace", "computation_graph_snapshot"),
            max_relative_error=1.0e-6,
            max_absolute_error=1.0e-8,
            reference_profile="pytorch_workflow_reference",
            documentation_asset=HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
            public_sample=True,
        ),
        AutodiffAcceptanceCase(
            case_id="autodiff_teaching_sample",
            scenario="Tensor automatic differentiation teaching sample",
            workflow_id="model_selection_and_training_configuration",
            asset_path=HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
            required_objects=(
                "gradient_object",
                "backpropagation_trace",
                "derivative_consistency_report",
                "computation_graph_snapshot",
            ),
            max_relative_error=1.0e-6,
            max_absolute_error=1.0e-8,
            reference_profile="pytorch_workflow_reference",
            documentation_asset=HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
            public_sample=True,
        ),
        AutodiffAcceptanceCase(
            case_id="computation_graph_execution_graph_reproduction",
            scenario="Computation graph and execution graph research reproduction",
            workflow_id="model_selection_and_training_configuration",
            asset_path=HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
            required_objects=(
                "gradient_object",
                "backpropagation_trace",
                "derivative_consistency_report",
                "computation_graph_snapshot",
            ),
            max_relative_error=1.0e-6,
            max_absolute_error=1.0e-8,
            reference_profile="jax_result_explanation_threshold",
            documentation_asset=HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
            public_sample=True,
        ),
    )


def hala_ml_autodiff_acceptance_cases() -> Tuple[AutodiffAcceptanceCase, ...]:
    fallback_cases = _autodiff_python_acceptance_cases()
    native_cases = _autodiff_native_acceptance_cases(fallback_cases)
    return native_cases if native_cases is not None else fallback_cases


def hala_ml_autodiff_acceptance_case_find(case_id: str) -> AutodiffAcceptanceCase | None:
    case_key = str(case_id)
    fallback = _find_by_attr(_autodiff_python_acceptance_cases(), "case_id", case_key)
    lib = _autodiff_native_library()
    native_find = (
        getattr(lib, "hala_ml_autodiff_acceptance_case_find", None)
        if lib is not None
        else None
    )
    if native_find is not None:
        native_value = native_find(case_key.encode("utf-8"))
        if not native_value:
            return None
        decoded = _autodiff_decode_native_acceptance_case(native_value.contents)
        if fallback is None or not _autodiff_contract_values_match(fallback, decoded):
            raise RuntimeError("native autodiff acceptance case drifted")
        return decoded
    return fallback


def hala_ml_autodiff_integration_entries() -> Tuple[AutodiffIntegrationEntry, ...]:
    fallback_entries = (
        AutodiffIntegrationEntry(
            entry_id=HALA_ML_AUTODIFF_DESKTOP_WORKSPACE_ENTRY_ID,
            target_system="desktop_shell.workspace",
            primary_object_id="computation_graph_snapshot",
            asset_path=HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
        ),
        AutodiffIntegrationEntry(
            entry_id=HALA_ML_AUTODIFF_SCHEDULER_TRACE_ENTRY_ID,
            target_system="task_scheduler",
            primary_object_id="backpropagation_trace",
            asset_path=HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET,
        ),
        AutodiffIntegrationEntry(
            entry_id=HALA_ML_AUTODIFF_PROJECT_GRADIENT_ENTRY_ID,
            target_system="project_space",
            primary_object_id="gradient_object",
            asset_path=HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET,
        ),
    )
    native_entries = _autodiff_native_integration_entries(fallback_entries)
    return native_entries if native_entries is not None else fallback_entries


def hala_ml_autodiff_integration_entry_find(
    entry_id: str,
) -> AutodiffIntegrationEntry | None:
    entry_key = str(entry_id)
    fallback = _find_by_attr(hala_ml_autodiff_integration_entries(), "entry_id", entry_key)
    lib = _autodiff_native_library()
    native_find = (
        getattr(lib, "hala_ml_autodiff_integration_entry_find", None)
        if lib is not None
        else None
    )
    if native_find is not None:
        native_value = native_find(entry_key.encode("utf-8"))
        if not native_value:
            return None
        decoded = _autodiff_decode_native_integration_entry(native_value.contents)
        if fallback is None or not _autodiff_contract_values_match(fallback, decoded):
            raise RuntimeError("native autodiff integration entry drifted")
        return decoded
    return fallback


def hala_ml_autodiff_external_bridge_plan() -> AutodiffExternalBridgePlan:
    fallback = AutodiffExternalBridgePlan(
        bridge_id="temporary_pytorch_tensor_bridge",
        enabled_by_default=False,
        temporary_scope=("migration_validation", "template_reference_parity"),
        replacement_stage=AutodiffStage.FIRST_USABLE,
        exit_conditions=(
            "self_hosted_gradient_object_and_computation_graph_snapshot_are_stable",
            "three_gate_regression_passes_long_term",
            "formal_workflows_no_longer_require_external_tensor_bridge",
        ),
        reference_projects=("PyTorch", "TensorFlow", "JAX"),
    )
    native_plan = _autodiff_native_external_bridge_plan(fallback)
    return native_plan if native_plan is not None else fallback


def _hala_ml_autodiff_hardware_promotion_evaluation(
    packet: AutodiffFoundationPacket,
    evaluation: AutodiffAcceptanceEvaluation,
) -> AutodiffHardwarePromotionEvaluation:
    return AutodiffHardwarePromotionEvaluation(
        packet=packet.packet,
        stage=packet.stage,
        version_tag=HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
        hardware_evaluation_lanes=packet.hardware_evaluation_lanes,
        lane_promotions=hala_ml_autodiff_hardware_lane_promotions(),
        promotion_rule="promote_only_when_user_visible_training_or_inference_experience_improves",
        runtime_alignment=packet.runtime_alignment,
        reference_profiles=packet.reference_profiles,
        stage_exit_criteria=packet.stage_exit_criteria,
        external_bridge_plan=packet.external_bridge_plan,
        acceptance_evaluation=evaluation,
    )


def hala_ml_autodiff_hardware_promotion_evaluation(
    evaluation: AutodiffAcceptanceEvaluation | None = None,
    *,
    frozen: bool = False,
) -> AutodiffHardwarePromotionEvaluation:
    packet = hala_ml_autodiff_foundation_packet(frozen=frozen)
    resolved_evaluation = (
        evaluation if evaluation is not None else hala_ml_autodiff_acceptance_evaluation()
    )
    return _hala_ml_autodiff_hardware_promotion_evaluation(packet, resolved_evaluation)


def hala_ml_autodiff_gradient_object(
    parameter_name: str = "weight",
    tensor_shape: Tuple[int, ...] = (2, 2),
    l2_norm: float = 0.0,
    max_abs: float = 0.0,
) -> AutodiffGradientObject:
    return AutodiffGradientObject(
        parameter_name=parameter_name,
        tensor_shape=tensor_shape,
        l2_norm=float(l2_norm),
        max_abs=float(max_abs),
    )


def hala_ml_autodiff_backpropagation_trace(
    graph_id: str = "teaching_graph",
    visit_count: int = 4,
    max_depth: int = 2,
    operations: Tuple[str, ...] = ("matmul", "add", "relu", "mean"),
    gradient_norm_preview: Tuple[float, ...] = (0.42, 0.31, 0.19, 1.0),
) -> AutodiffBackpropagationTrace:
    return AutodiffBackpropagationTrace(
        graph_id=graph_id,
        visit_count=int(visit_count),
        max_depth=int(max_depth),
        operations=operations,
        gradient_norm_preview=tuple(float(value) for value in gradient_norm_preview),
    )


def hala_ml_autodiff_derivative_consistency_report(
    graph_id: str = "teaching_graph",
    checked_entries: int = 4,
    failed_entries: int = 0,
    tolerance_abs: float = 1.0e-8,
    tolerance_rel: float = 1.0e-6,
    max_abs_error: float = 2.0e-9,
    max_rel_error: float = 5.0e-7,
) -> AutodiffDerivativeConsistencyReport:
    return AutodiffDerivativeConsistencyReport(
        graph_id=graph_id,
        checked_entries=int(checked_entries),
        failed_entries=int(failed_entries),
        tolerance_abs=float(tolerance_abs),
        tolerance_rel=float(tolerance_rel),
        max_abs_error=float(max_abs_error),
        max_rel_error=float(max_rel_error),
        passed=int(failed_entries) == 0,
    )


def hala_ml_autodiff_computation_graph_snapshot(
    graph_id: str = "teaching_graph",
    node_count: int = 4,
    edge_count: int = 3,
    leaf_count: int = 2,
    max_depth: int = 2,
    op_histogram: Mapping[str, int] | None = None,
) -> AutodiffComputationGraphSnapshot:
    histogram = {"leaf": 2, "matmul": 1, "mean": 1} if op_histogram is None else dict(op_histogram)
    return AutodiffComputationGraphSnapshot(
        graph_id=graph_id,
        node_count=int(node_count),
        edge_count=int(edge_count),
        leaf_count=int(leaf_count),
        max_depth=int(max_depth),
        op_histogram=histogram,
    )


def hala_ml_autodiff_experiment_boundary_sample_packet() -> AutodiffAcceptanceSamplePacket:
    diagnostics = (
        DiagnosticRecord(
            code="HALA_ML_AUTODIFF_EXPERIMENT_SAMPLE",
            severity=DiagnosticSeverity.INFO,
            message="experiment-boundary sample is frozen as a public object-modeling and task-boundary asset",
            context={"sample_id": "autodiff_experiment_boundary_confirmation"},
        ),
    )
    return AutodiffAcceptanceSamplePacket(
        sample_id="autodiff_experiment_boundary_confirmation",
        scenario="Experiment object modeling and task boundary confirmation sample",
        workflow_id="experiment_object_modeling_and_task_boundary_confirmation",
        reference_profile="pytorch_workflow_reference",
        public=True,
        gradient_object=hala_ml_autodiff_gradient_object(
            "boundary_weight",
            (2, 2),
            0.353553390593,
            0.25,
        ),
        backpropagation_trace=hala_ml_autodiff_backpropagation_trace(
            graph_id="autodiff_experiment_boundary_confirmation",
            visit_count=6,
            max_depth=4,
            operations=("sum", "add", "leaf", "matmul", "leaf", "leaf"),
            gradient_norm_preview=(1.0, 1.0, 0.0, 0.5, 0.353553390593, 0.0),
        ),
        derivative_consistency_report=hala_ml_autodiff_derivative_consistency_report(
            graph_id="autodiff_experiment_boundary_confirmation",
            checked_entries=4,
            failed_entries=0,
            tolerance_abs=1.0e-8,
            tolerance_rel=1.0e-6,
            max_abs_error=6.21469583412e-12,
            max_rel_error=9.44012712051e-11,
        ),
        computation_graph_snapshot=hala_ml_autodiff_computation_graph_snapshot(
            graph_id="autodiff_experiment_boundary_confirmation",
            node_count=6,
            edge_count=5,
            leaf_count=3,
            max_depth=4,
            op_histogram={"leaf": 3, "matmul": 1, "add": 1, "sum": 1},
        ),
        documentation_asset=HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
        diagnostics=diagnostics,
        asset_path=HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
    )


def hala_ml_autodiff_data_ingress_sample_packet() -> AutodiffAcceptanceSamplePacket:
    diagnostics = (
        DiagnosticRecord(
            code="HALA_ML_AUTODIFF_INGRESS_SAMPLE",
            severity=DiagnosticSeverity.INFO,
            message="data-ingress sample is frozen as a public asset-loading and trace-routing asset",
            context={"sample_id": "autodiff_data_ingress_sample_loading"},
        ),
    )
    return AutodiffAcceptanceSamplePacket(
        sample_id="autodiff_data_ingress_sample_loading",
        scenario="Data ingress and sample asset loading sample",
        workflow_id="data_ingress_and_sample_asset_loading",
        reference_profile="pytorch_workflow_reference",
        public=True,
        gradient_object=hala_ml_autodiff_gradient_object(
            "ingress_weight",
            (2, 2),
            0.488140604744,
            0.3125,
        ),
        backpropagation_trace=hala_ml_autodiff_backpropagation_trace(
            graph_id="autodiff_data_ingress_sample_loading",
            visit_count=7,
            max_depth=5,
            operations=("mean", "sigmoid", "add", "leaf", "matmul", "leaf", "leaf"),
            gradient_norm_preview=(1.0, 0.5, 0.5, 0.0, 0.353553390593, 0.488140604744, 0.0),
        ),
        derivative_consistency_report=hala_ml_autodiff_derivative_consistency_report(
            graph_id="autodiff_data_ingress_sample_loading",
            checked_entries=4,
            failed_entries=0,
            tolerance_abs=1.0e-8,
            tolerance_rel=1.0e-6,
            max_abs_error=7.10246297733e-12,
            max_rel_error=1.84355113062e-10,
        ),
        computation_graph_snapshot=hala_ml_autodiff_computation_graph_snapshot(
            graph_id="autodiff_data_ingress_sample_loading",
            node_count=7,
            edge_count=6,
            leaf_count=3,
            max_depth=5,
            op_histogram={"leaf": 3, "matmul": 1, "add": 1, "sigmoid": 1, "mean": 1},
        ),
        documentation_asset=HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
        diagnostics=diagnostics,
        asset_path=HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
    )


def hala_ml_autodiff_teaching_sample_packet() -> AutodiffAcceptanceSamplePacket:
    diagnostics = (
        DiagnosticRecord(
            code="HALA_ML_AUTODIFF_PUBLIC_SAMPLE",
            severity=DiagnosticSeverity.INFO,
            message="teaching sample is frozen as a public regression and onboarding asset",
            context={"sample_id": "autodiff_teaching_sample"},
        ),
    )
    return AutodiffAcceptanceSamplePacket(
        sample_id="autodiff_teaching_sample",
        scenario="Tensor automatic differentiation teaching sample",
        workflow_id="model_selection_and_training_configuration",
        reference_profile="pytorch_workflow_reference",
        public=True,
        gradient_object=hala_ml_autodiff_gradient_object("teaching_weight", (2, 2), 0.625, 0.4375),
        backpropagation_trace=hala_ml_autodiff_backpropagation_trace(
            graph_id="autodiff_teaching_sample",
            visit_count=7,
            max_depth=4,
            operations=("mean", "relu", "add", "leaf", "matmul", "leaf", "leaf"),
            gradient_norm_preview=(1.0, 0.5, 0.5, 0.0, 0.5, 0.625, 0.0),
        ),
        derivative_consistency_report=hala_ml_autodiff_derivative_consistency_report(
            graph_id="autodiff_teaching_sample",
            checked_entries=4,
            failed_entries=0,
            tolerance_abs=1.0e-8,
            tolerance_rel=1.0e-6,
            max_abs_error=8.73612293617e-12,
            max_rel_error=1.39777966959e-10,
        ),
        computation_graph_snapshot=hala_ml_autodiff_computation_graph_snapshot(
            graph_id="autodiff_teaching_sample",
            node_count=7,
            edge_count=6,
            leaf_count=3,
            max_depth=4,
            op_histogram={"leaf": 3, "matmul": 1, "add": 1, "relu": 1, "mean": 1},
        ),
        documentation_asset=HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
        diagnostics=diagnostics,
        asset_path=HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
    )


def hala_ml_autodiff_research_reproduction_sample_packet() -> AutodiffAcceptanceSamplePacket:
    diagnostics = (
        DiagnosticRecord(
            code="HALA_ML_AUTODIFF_RESEARCH_SAMPLE",
            severity=DiagnosticSeverity.INFO,
            message="research reproduction sample is frozen as a public execution-graph comparison asset",
            context={"sample_id": "computation_graph_execution_graph_reproduction"},
        ),
    )
    return AutodiffAcceptanceSamplePacket(
        sample_id="computation_graph_execution_graph_reproduction",
        scenario="Computation graph and execution graph research reproduction",
        workflow_id="model_selection_and_training_configuration",
        reference_profile="jax_result_explanation_threshold",
        public=True,
        gradient_object=hala_ml_autodiff_gradient_object(
            "research_theta",
            (2, 2),
            0.200030609229,
            0.139130883817,
        ),
        backpropagation_trace=hala_ml_autodiff_backpropagation_trace(
            graph_id="computation_graph_execution_graph_reproduction",
            visit_count=9,
            max_depth=6,
            operations=("mean", "tanh", "log", "add", "leaf", "pow_scalar", "matmul", "leaf", "leaf"),
            gradient_norm_preview=(
                1.0,
                0.5,
                0.443567506323,
                0.323887186736,
                0.0,
                0.323887186736,
                0.216694461725,
                0.200030609229,
                0.0,
            ),
        ),
        derivative_consistency_report=hala_ml_autodiff_derivative_consistency_report(
            graph_id="computation_graph_execution_graph_reproduction",
            checked_entries=4,
            failed_entries=0,
            tolerance_abs=1.0e-8,
            tolerance_rel=1.0e-6,
            max_abs_error=8.6011510414e-12,
            max_rel_error=3.92785907131e-10,
        ),
        computation_graph_snapshot=hala_ml_autodiff_computation_graph_snapshot(
            graph_id="computation_graph_execution_graph_reproduction",
            node_count=9,
            edge_count=8,
            leaf_count=3,
            max_depth=6,
            op_histogram={"leaf": 3, "matmul": 1, "pow_scalar": 1, "add": 1, "log": 1, "tanh": 1, "mean": 1},
        ),
        documentation_asset=HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
        diagnostics=diagnostics,
        asset_path=HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
    )


def _autodiff_python_acceptance_sample_packets() -> Tuple[AutodiffAcceptanceSamplePacket, ...]:
    return (
        hala_ml_autodiff_experiment_boundary_sample_packet(),
        hala_ml_autodiff_data_ingress_sample_packet(),
        hala_ml_autodiff_teaching_sample_packet(),
        hala_ml_autodiff_research_reproduction_sample_packet(),
    )


def _autodiff_python_acceptance_sample_packet(case_id: str) -> AutodiffAcceptanceSamplePacket:
    sample_lookup = {
        sample.sample_id: sample for sample in _autodiff_python_acceptance_sample_packets()
    }
    try:
        return sample_lookup[str(case_id)]
    except KeyError as exc:
        raise ValueError(
            f"unknown autodiff acceptance sample case_id: {case_id!r}"
        ) from exc


def _autodiff_training_report_from_source(
    source: Any,
) -> (
    AutodiffLinearRegressionFitReport
    | AutodiffBinaryLogisticRegressionFitReport
    | AutodiffMulticlassLogisticRegressionFitReport
):
    if isinstance(source, _AUTODIFF_TRAINING_REPORT_TYPES):
        return source
    report = getattr(source, "report", None)
    if isinstance(report, _AUTODIFF_TRAINING_REPORT_TYPES):
        return report
    raise TypeError(
        "training sample packets require a linear, binary-logistic or multiclass-logistic "
        "autodiff fit report/result"
    )


def _autodiff_default_training_sample_asset_path(
    sample_id: str,
    *,
    public: bool,
) -> str:
    if public:
        return f"teaching_samples/{sample_id}.json"
    return f"packages/model_training_result_object_pack/{sample_id}.json"


def hala_ml_autodiff_training_sample_packet(
    source: Any,
    *,
    sample_id: str,
    scenario: str,
    reference_profile: str | None = None,
    workflow_id: str = "model_selection_and_training_configuration",
    public: bool = False,
    documentation_asset: str | None = None,
    asset_path: str | None = None,
    diagnostics: Sequence[DiagnosticRecord] = (),
) -> AutodiffAcceptanceSamplePacket:
    report = _autodiff_training_report_from_source(source)
    resolved_sample_id = str(sample_id).strip()
    resolved_scenario = str(scenario).strip()
    if not resolved_sample_id:
        raise ValueError("training sample packet requires a non-empty sample_id")
    if not resolved_scenario:
        raise ValueError("training sample packet requires a non-empty scenario")

    workflow = hala_ml_autodiff_workflow_contract_find(workflow_id)
    if workflow is None:
        raise ValueError(f"unknown autodiff workflow contract: {workflow_id!r}")
    if workflow.workflow_id != "model_selection_and_training_configuration":
        raise ValueError(
            "training sample packets currently support only the "
            "'model_selection_and_training_configuration' workflow"
        )

    resolved_asset_path = str(
        asset_path
        or _autodiff_default_training_sample_asset_path(
            resolved_sample_id,
            public=bool(public),
        )
    )
    resolved_documentation_asset = str(documentation_asset or resolved_asset_path)
    resolved_reference_profile = str(reference_profile or workflow.reference_profile)
    if not resolved_asset_path.strip():
        raise ValueError("training sample packet requires a non-empty asset_path")
    if not resolved_documentation_asset.strip():
        raise ValueError("training sample packet requires a non-empty documentation_asset")
    if not resolved_reference_profile.strip():
        raise ValueError("training sample packet requires a non-empty reference_profile")

    sample_diagnostics = (
        DiagnosticRecord(
            code="HALA_ML_AUTODIFF_TRAINING_SAMPLE",
            severity=(
                DiagnosticSeverity.INFO
                if int(report.status) == 0
                else DiagnosticSeverity.WARNING
            ),
            message="self-hosted autodiff training results were promoted into a formal sample packet",
            context={
                "sample_id": resolved_sample_id,
                "workflow_id": workflow.workflow_id,
                "backend": report.backend,
                "status": int(report.status),
                "status_name": str(report.status_name),
            },
        ),
        *tuple(diagnostics),
    )
    return AutodiffAcceptanceSamplePacket(
        sample_id=resolved_sample_id,
        scenario=resolved_scenario,
        workflow_id=workflow.workflow_id,
        reference_profile=resolved_reference_profile,
        public=bool(public),
        gradient_object=report.final_gradient_object,
        backpropagation_trace=report.final_backpropagation_trace,
        derivative_consistency_report=report.final_derivative_consistency_report,
        computation_graph_snapshot=report.final_computation_graph_snapshot,
        documentation_asset=resolved_documentation_asset,
        diagnostics=sample_diagnostics,
        asset_path=resolved_asset_path,
    )


def _autodiff_normalize_acceptance_samples(
    samples: Sequence[AutodiffAcceptanceSamplePacket] | None,
) -> Tuple[AutodiffAcceptanceSamplePacket, ...] | None:
    if samples is None:
        return None

    normalized = tuple(samples)
    if not normalized:
        raise ValueError("explicit autodiff acceptance samples must not be empty")

    sample_ids: set[str] = set()
    asset_paths: set[str] = set()
    documentation_assets: set[str] = set()
    bundle_paths: set[str] = set()
    for sample in normalized:
        if not isinstance(sample, AutodiffAcceptanceSamplePacket):
            raise TypeError(
                "explicit autodiff acceptance samples must be AutodiffAcceptanceSamplePacket instances"
            )
        if not str(sample.sample_id).strip():
            raise ValueError("explicit autodiff acceptance samples require non-empty sample_id")
        if sample.sample_id in sample_ids:
            raise ValueError(f"duplicate autodiff acceptance sample_id: {sample.sample_id!r}")
        sample_ids.add(sample.sample_id)

        relative_asset_path = str(sample.asset_path).strip()
        if not relative_asset_path:
            raise ValueError("explicit autodiff acceptance samples require non-empty asset_path")
        if relative_asset_path in asset_paths:
            raise ValueError(
                f"duplicate autodiff acceptance sample asset_path: {relative_asset_path!r}"
            )
        asset_paths.add(relative_asset_path)

        documentation_asset = str(sample.documentation_asset).strip()
        if not documentation_asset:
            raise ValueError(
                "explicit autodiff acceptance samples require non-empty documentation_asset"
            )
        if documentation_asset in documentation_assets:
            raise ValueError(
                "duplicate autodiff acceptance sample documentation_asset: "
                + f"{documentation_asset!r}"
            )
        documentation_assets.add(documentation_asset)

        sample_bundle_paths = {relative_asset_path, documentation_asset}
        path_collision = next(
            (path for path in sample_bundle_paths if path in bundle_paths),
            None,
        )
        if path_collision is not None:
            raise ValueError(
                f"duplicate autodiff acceptance sample bundle path: {path_collision!r}"
            )
        bundle_paths.update(sample_bundle_paths)
    return normalized


def _autodiff_sample_asset_map(
    samples: Sequence[AutodiffAcceptanceSamplePacket],
) -> Dict[str, AutodiffAcceptanceSamplePacket]:
    sample_assets: Dict[str, AutodiffAcceptanceSamplePacket] = {}
    for sample in samples:
        asset_path = str(sample.asset_path).strip()
        documentation_asset = str(sample.documentation_asset).strip()
        sample_assets[asset_path] = sample
        if documentation_asset != asset_path:
            sample_assets[documentation_asset] = sample
    return sample_assets


def _autodiff_public_workflow_samples(
    workflow_id: str,
    *,
    surface: str,
) -> Tuple[AutodiffAcceptanceSamplePacket, ...]:
    workflow_key = str(workflow_id)
    workflow = hala_ml_autodiff_workflow_contract_find(workflow_key)
    if workflow is None:
        raise ValueError(f"unknown autodiff {surface} workflow_id: {workflow_key!r}")

    workflow_samples = tuple(
        sample
        for sample in hala_ml_autodiff_acceptance_sample_packets()
        if sample.public and sample.workflow_id == workflow.workflow_id
    )
    if not workflow_samples:
        raise ValueError(
            f"autodiff {surface} workflow has no frozen acceptance samples: {workflow_key!r}"
        )
    return workflow_samples


def _autodiff_asset_bundle_samples(
    *,
    workflow_id: str | None = None,
    samples: Sequence[AutodiffAcceptanceSamplePacket] | None = None,
) -> Tuple[AutodiffAcceptanceSamplePacket, ...] | None:
    normalized_samples = _autodiff_normalize_acceptance_samples(samples)
    if workflow_id is not None and normalized_samples is not None:
        raise ValueError("cannot combine autodiff asset workflow_id with explicit samples")
    if normalized_samples is not None:
        return normalized_samples
    if workflow_id is None:
        return None
    return _autodiff_public_workflow_samples(workflow_id, surface="asset")


def hala_ml_autodiff_acceptance_sample_packet(case_id: str) -> AutodiffAcceptanceSamplePacket:
    fallback_sample = _autodiff_python_acceptance_sample_packet(case_id)
    native_sample = _autodiff_native_acceptance_sample_packet(
        fallback_sample.sample_id,
        fallback_sample=fallback_sample,
    )
    return native_sample if native_sample is not None else fallback_sample


def hala_ml_autodiff_acceptance_sample_packets() -> Tuple[AutodiffAcceptanceSamplePacket, ...]:
    fallback_samples = _autodiff_python_acceptance_sample_packets()
    native_samples = _autodiff_native_acceptance_sample_packets(fallback_samples)
    return native_samples if native_samples is not None else fallback_samples


def hala_ml_autodiff_acceptance_evaluation(
    samples: Sequence[AutodiffAcceptanceSamplePacket] | None = None,
) -> AutodiffAcceptanceEvaluation:
    normalized_samples = _autodiff_normalize_acceptance_samples(samples)
    selected_samples = (
        normalized_samples
        if normalized_samples is not None
        else hala_ml_autodiff_acceptance_sample_packets()
    )
    if samples is None:
        native_evaluation = _autodiff_native_current_acceptance_evaluation(selected_samples)
        if native_evaluation is not None:
            return native_evaluation
    else:
        native_evaluation = _autodiff_native_acceptance_evaluation(selected_samples)
        if native_evaluation is not None:
            return native_evaluation
    metrics = {
        "formal_object_coverage_ratio": _formal_object_coverage_ratio(),
        "required_workflow_coverage_ratio": _required_workflow_coverage_ratio(),
        "max_relative_error": max(
            (sample.derivative_consistency_report.max_rel_error for sample in selected_samples),
            default=0.0,
        ),
        "max_absolute_error": max(
            (sample.derivative_consistency_report.max_abs_error for sample in selected_samples),
            default=0.0,
        ),
        "normalized_throughput_to_frozen_baseline": 1.0,
    }
    failing_gate_ids = []
    diagnostics = []
    dimension_pass_flags = {
        "functional_completeness": True,
        "numerical_stability": True,
        "performance_ceiling": True,
    }
    for sample in selected_samples:
        diagnostics.extend(sample.diagnostics)
    for gate in hala_ml_autodiff_acceptance_gates():
        actual = float(metrics.get(gate.metric_id, 0.0))
        gate_passed = _metric_passes(gate.comparator, actual, gate.threshold)
        if not gate_passed:
            failing_gate_ids.append(gate.gate_id)
            dimension_pass_flags[gate.dimension] = False
        diagnostics.append(
            DiagnosticRecord(
                code=(
                    "HALA_ML_AUTODIFF_ACCEPTANCE_GATE_PASSED"
                    if gate_passed
                    else "HALA_ML_AUTODIFF_ACCEPTANCE_GATE_FAILED"
                ),
                severity=DiagnosticSeverity.INFO if gate_passed else DiagnosticSeverity.WARNING,
                message=(
                    "tensor autodiff acceptance gate passed"
                    if gate_passed
                    else "tensor autodiff acceptance gate failed"
                ),
                context={
                    "gate_id": gate.gate_id,
                    "metric_id": gate.metric_id,
                    "actual": actual,
                    "threshold": gate.threshold,
                    "comparator": gate.comparator,
                },
            )
        )
    passed = not failing_gate_ids
    diagnostics.append(
        DiagnosticRecord(
            code=(
                "HALA_ML_AUTODIFF_ACCEPTANCE_SUITE_PASSED"
                if passed
                else "HALA_ML_AUTODIFF_ACCEPTANCE_SUITE_FAILED"
            ),
            severity=DiagnosticSeverity.INFO if passed else DiagnosticSeverity.WARNING,
            message=(
                "tensor autodiff acceptance suite passed"
                if passed
                else "tensor autodiff acceptance suite failed"
            ),
            context={
                "sample_count": len(selected_samples),
                "failing_gate_ids": tuple(failing_gate_ids),
            },
        )
    )
    failing_gate_count = len(failing_gate_ids)
    diagnostic_count = len(diagnostics)
    return AutodiffAcceptanceEvaluation(
        schema_version=HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION,
        version_tag=HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
        asset_path=HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET,
        metrics=metrics,
        evaluated_sample_count=len(selected_samples),
        failing_gate_count=failing_gate_count,
        passed=passed,
        failing_gate_ids=tuple(failing_gate_ids),
        diagnostics=tuple(diagnostics),
        diagnostic_count=diagnostic_count,
        functional_completeness_passed=dimension_pass_flags["functional_completeness"],
        numerical_stability_passed=dimension_pass_flags["numerical_stability"],
        performance_ceiling_passed=dimension_pass_flags["performance_ceiling"],
    )


def _autodiff_workspace_entry_samples(
    case_id: str | None = None,
    workflow_id: str | None = None,
    samples: Sequence[AutodiffAcceptanceSamplePacket] | None = None,
) -> Tuple[AutodiffAcceptanceSamplePacket, ...]:
    normalized_samples = _autodiff_normalize_acceptance_samples(samples)
    if case_id is not None and workflow_id is not None:
        raise ValueError("cannot combine autodiff workspace entry case_id with workflow_id")
    if case_id is not None and normalized_samples is not None:
        raise ValueError("cannot combine autodiff workspace entry case_id with explicit samples")
    if workflow_id is not None and normalized_samples is not None:
        raise ValueError(
            "cannot combine autodiff workspace entry workflow_id with explicit samples"
        )
    if normalized_samples is not None:
        return normalized_samples
    if case_id is not None:
        selected_case = hala_ml_autodiff_acceptance_case_find(case_id)
        if selected_case is None:
            raise ValueError(f"unknown autodiff workspace entry case_id: {case_id!r}")
        return (_autodiff_python_acceptance_sample_packet(selected_case.case_id),)
    if workflow_id is not None:
        return _autodiff_public_workflow_samples(workflow_id, surface="workspace entry")

    samples = tuple(
        _autodiff_python_acceptance_sample_packet(case.case_id)
        for case in hala_ml_autodiff_acceptance_cases()
        if case.public_sample
    )
    if not samples:
        raise RuntimeError("autodiff workspace entry has no public acceptance samples")
    return samples


def hala_ml_autodiff_workspace_entry(
    case_id: str | None = None,
    *,
    workflow_id: str | None = None,
    frozen: bool = False,
    samples: Sequence[AutodiffAcceptanceSamplePacket] | None = None,
) -> AutodiffWorkspaceEntry:
    packet = hala_ml_autodiff_foundation_packet(frozen=frozen)
    normalized_samples = _autodiff_normalize_acceptance_samples(samples)
    fallback_entry = _hala_ml_autodiff_workspace_entry(
        packet,
        case_id=case_id,
        workflow_id=workflow_id,
        samples=normalized_samples,
    )
    if frozen or normalized_samples is not None:
        return fallback_entry

    native_entry = _autodiff_native_workspace_entry(
        case_id,
        workflow_id=workflow_id,
        fallback_entry=fallback_entry,
    )
    return native_entry if native_entry is not None else fallback_entry


def _autodiff_workspace_routes_from_entry(
    workspace: AutodiffWorkspaceEntry,
) -> Tuple[AutodiffWorkspaceRoute, ...]:
    formal_objects = {item.object_id: item for item in hala_ml_autodiff_formal_objects()}
    selected_sample_ids = tuple(sample.sample_id for sample in workspace.acceptance_samples)
    selected_workflow_ids = tuple(
        dict.fromkeys(sample.workflow_id for sample in workspace.acceptance_samples)
    )
    acceptance_gate_ids = tuple(gate.gate_id for gate in hala_ml_autodiff_acceptance_gates())
    documentation_assets = tuple(workspace.documentation_assets)
    routes: list[AutodiffWorkspaceRoute] = []

    for entry in workspace.integration_entries:
        formal_object = formal_objects.get(entry.primary_object_id)
        required_workflows = (
            formal_object.required_by_workflows if formal_object is not None else ()
        )
        routes.append(
            AutodiffWorkspaceRoute(
                entry_id=entry.entry_id,
                target_system=entry.target_system,
                primary_object_id=entry.primary_object_id,
                asset_path=entry.asset_path,
                required_workflows=required_workflows,
                selected_sample_ids=selected_sample_ids,
                selected_workflow_ids=selected_workflow_ids,
                acceptance_gate_ids=acceptance_gate_ids,
                documentation_assets=documentation_assets,
            )
        )
    return tuple(routes)


def hala_ml_autodiff_workspace_routes(
    case_id: str | None = None,
    *,
    workflow_id: str | None = None,
    frozen: bool = False,
    samples: Sequence[AutodiffAcceptanceSamplePacket] | None = None,
) -> Tuple[AutodiffWorkspaceRoute, ...]:
    """Return whole-machine object routes derived from the frozen workspace entry."""

    workspace = hala_ml_autodiff_workspace_entry(
        case_id=case_id,
        workflow_id=workflow_id,
        frozen=frozen,
        samples=samples,
    )
    return _autodiff_workspace_routes_from_entry(workspace)


def hala_ml_autodiff_workspace_route_find(
    identifier: str,
    *,
    case_id: str | None = None,
    workflow_id: str | None = None,
    frozen: bool = False,
    samples: Sequence[AutodiffAcceptanceSamplePacket] | None = None,
) -> AutodiffWorkspaceRoute | None:
    """Find a workspace route by integration entry id or target system id."""

    route_id = str(identifier)
    for route in hala_ml_autodiff_workspace_routes(
        case_id=case_id,
        workflow_id=workflow_id,
        frozen=frozen,
        samples=samples,
    ):
        if route.entry_id == route_id or route.target_system == route_id:
            return route
    return None


_AUTODIFF_FORMAL_OBJECT_ASSET_FIELDS = (
    ("gradient_object", HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET, "gradient_object"),
    (
        "backpropagation_trace",
        HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET,
        "backpropagation_trace",
    ),
    (
        "derivative_consistency_report",
        HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET,
        "derivative_consistency_report",
    ),
    (
        "computation_graph_snapshot",
        HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
        "computation_graph_snapshot",
    ),
)


def hala_ml_autodiff_pack_to_json(value: Any, *, indent: int = 2) -> str:
    return json.dumps(_plain_value(value), indent=indent, ensure_ascii=True, sort_keys=True)


def hala_ml_autodiff_write_asset(path: str | Path, value: Any, *, indent: int = 2) -> Path:
    output_path = Path(path)
    output_path.parent.mkdir(parents=True, exist_ok=True)
    output_path.write_text(hala_ml_autodiff_pack_to_json(value, indent=indent), encoding="utf-8")
    return output_path


def _autodiff_asset_root(root: str | Path | None = None) -> Path:
    if root is not None:
        return Path(root)
    return hala_resource_root(__file__, "hala-ml")


def hala_ml_autodiff_formal_object_assets(
    *,
    samples: Sequence[AutodiffAcceptanceSamplePacket] | None = None,
    workflow_id: str | None = None,
) -> Tuple[AutodiffFormalObjectAsset, ...]:
    selected_samples = _autodiff_asset_bundle_samples(
        workflow_id=workflow_id,
        samples=samples,
    )
    asset_samples = (
        hala_ml_autodiff_acceptance_sample_packets()
        if selected_samples is None
        else selected_samples
    )
    formal_objects = {item.object_id: item for item in hala_ml_autodiff_formal_objects()}
    assets: list[AutodiffFormalObjectAsset] = []

    for object_id, asset_path, payload_field in _AUTODIFF_FORMAL_OBJECT_ASSET_FIELDS:
        formal_object = formal_objects.get(object_id)
        if formal_object is None:
            raise RuntimeError(f"autodiff formal object metadata is missing: {object_id}")
        sample_bindings = tuple(
            {
                "sample_id": sample_id,
                "payload": getattr(sample, payload_field),
            }
            for sample_id, sample in ((sample.sample_id, sample) for sample in asset_samples)
        )
        assets.append(
            AutodiffFormalObjectAsset(
                asset_path=asset_path,
                formal_object=formal_object,
                sample_bindings=sample_bindings,
                integration_targets=hala_ml_autodiff_integration_targets(),
            )
        )
    return tuple(assets)


def hala_ml_autodiff_formal_object_asset(
    identifier: str,
    *,
    samples: Sequence[AutodiffAcceptanceSamplePacket] | None = None,
    workflow_id: str | None = None,
) -> AutodiffFormalObjectAsset | None:
    object_key = str(identifier)
    for asset in hala_ml_autodiff_formal_object_assets(
        samples=samples,
        workflow_id=workflow_id,
    ):
        if asset.formal_object.object_id == object_key or asset.asset_path == object_key:
            return asset
    return None


def _autodiff_formal_object_asset_map(
    samples: Sequence[AutodiffAcceptanceSamplePacket],
) -> Dict[str, Dict[str, Any]]:
    return _plain_value(
        {
            asset.asset_path: asset
            for asset in hala_ml_autodiff_formal_object_assets(samples=samples)
        }
    )


def _autodiff_foundation_doc_asset(
    packet: AutodiffFoundationPacket,
    workspace: AutodiffWorkspaceEntry,
) -> Dict[str, Any]:
    workspace_routes = _autodiff_workspace_routes_from_entry(workspace)
    return _plain_value({
        "asset_path": HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET,
        "packet": packet.packet,
        "stage": packet.stage,
        "version_tag": HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
        "formal_objects": packet.formal_objects,
        "workflows": packet.workflows,
        "capability_contracts": packet.capability_contracts,
        "template_assets": packet.template_assets,
        "public_capabilities": packet.public_capabilities,
        "internal_validation_capabilities": packet.internal_validation_capabilities,
        "runtime_alignment": packet.runtime_alignment,
        "shared_foundation_alignment": packet.shared_foundation_alignment,
        "shared_foundation_reuse_points": packet.shared_foundation_reuse_points,
        "relationship_contracts": packet.relationship_contracts,
        "role_contracts": packet.role_contracts,
        "promotion_rules": packet.promotion_rules,
        "reference_profiles": packet.reference_profiles,
        "hardware_evaluation_lanes": packet.hardware_evaluation_lanes,
        "stage_exit_criteria": packet.stage_exit_criteria,
        "acceptance_gates": packet.acceptance_gates,
        "acceptance_cases": packet.acceptance_cases,
        "asset_packs": packet.asset_packs,
        "integration_entries": packet.integration_entries,
        "workspace_routes": workspace_routes,
        "external_bridge_plan": packet.external_bridge_plan,
        "workspace_entry_asset": workspace.asset_path,
        "acceptance_evaluation_asset": HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET,
        "surface_view_contract": _autodiff_surface_view_contract(),
        "delivery_coverage": {
            "function": [item.object_id for item in packet.formal_objects],
            "performance": [HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET, *packet.hardware_evaluation_lanes],
            "diagnostic": [item.code for item in packet.diagnostics],
            "documentation": list(workspace.documentation_assets),
            "template": [item.template_id for item in packet.template_assets],
            "public_sample": [item.case_id for item in packet.acceptance_cases if item.public_sample],
            "integration_route": [item.entry_id for item in workspace_routes],
            "writeback": [item.writeback_target for item in packet.shared_foundation_reuse_points],
        },
        "workflow_public_sample_coverage": {
            workflow.workflow_id: [
                case.case_id
                for case in packet.acceptance_cases
                if case.public_sample and case.workflow_id == workflow.workflow_id
            ]
            for workflow in packet.workflows
        },
        "whole_machine_integration": [
            relation.relation_id
            for relation in packet.relationship_contracts
            if relation.relation_kind == "whole_machine_integration"
        ],
        "formal_engineering_writeback_targets": [
            point.writeback_target for point in packet.shared_foundation_reuse_points
        ],
        "formal_parameter_conventions": {
            "version_semantics": HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
            "parameter_naming": {
                "gradient_object": "parameter_name",
                "backpropagation_trace": "graph_id",
                "derivative_consistency_report": "graph_id",
                "computation_graph_snapshot": "graph_id",
            },
            "result_interpretation": {
                "gradient_object": "l2_norm and max_abs summarize a formal gradient payload rather than a transient debug tensor",
                "backpropagation_trace": "visit_count max_depth operations and gradient_norm_preview define the frozen reverse execution narrative",
                "derivative_consistency_report": "checked_entries failed_entries tolerance_abs tolerance_rel max_abs_error and max_rel_error define the numeric gate contract",
                "computation_graph_snapshot": "node_count edge_count leaf_count max_depth and op_histogram define the frozen graph-shape explanation surface",
            },
        },
        "diagnostics": packet.diagnostics,
    })


def _autodiff_hardware_profile_asset(
    packet: AutodiffFoundationPacket,
    evaluation: AutodiffAcceptanceEvaluation,
) -> AutodiffHardwarePromotionEvaluation:
    return _hala_ml_autodiff_hardware_promotion_evaluation(packet, evaluation)


def hala_ml_autodiff_asset_bundle(
    *,
    frozen: bool = True,
    samples: Sequence[AutodiffAcceptanceSamplePacket] | None = None,
    workflow_id: str | None = None,
) -> Dict[str, Any]:
    packet = hala_ml_autodiff_foundation_packet(frozen=frozen)
    selected_samples = _autodiff_asset_bundle_samples(
        workflow_id=workflow_id,
        samples=samples,
    )
    workspace = _hala_ml_autodiff_workspace_entry(packet, samples=selected_samples)
    bundle_samples = workspace.acceptance_samples
    sample_assets = (
        _autodiff_sample_asset_map(bundle_samples)
        if selected_samples is not None
        else {
            HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET: hala_ml_autodiff_experiment_boundary_sample_packet(),
            HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET: hala_ml_autodiff_data_ingress_sample_packet(),
            HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET: hala_ml_autodiff_teaching_sample_packet(),
            HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET: hala_ml_autodiff_research_reproduction_sample_packet(),
        }
    )
    bundle: Dict[str, Any] = {
        HALA_ML_AUTODIFF_FOUNDATION_PACKET_ASSET: packet,
        HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET: workspace,
        HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET: _autodiff_foundation_doc_asset(packet, workspace),
        HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET: workspace.acceptance_evaluation,
        HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET: _autodiff_hardware_profile_asset(
            packet, workspace.acceptance_evaluation
        ),
        HALA_ML_AUTODIFF_LEGACY_FOUNDATION_ASSET: _autodiff_foundation_doc_asset(packet, workspace),
    }
    bundle.update(_autodiff_formal_object_asset_map(bundle_samples))
    collisions = tuple(path for path in sample_assets if path in bundle)
    if collisions:
        raise ValueError(
            "autodiff sample asset_path collides with reserved foundation assets: "
            + ", ".join(sorted(collisions))
        )
    bundle.update(sample_assets)
    return bundle


def hala_ml_autodiff_asset_json(
    asset_path: str,
    *,
    frozen: bool = True,
    indent: int = 2,
    samples: Sequence[AutodiffAcceptanceSamplePacket] | None = None,
    workflow_id: str | None = None,
) -> str | None:
    value = hala_ml_autodiff_asset_bundle(
        frozen=frozen,
        samples=samples,
        workflow_id=workflow_id,
    ).get(asset_path)
    if value is None:
        return None
    return hala_ml_autodiff_pack_to_json(value, indent=indent)


def hala_ml_autodiff_refresh_assets(
    root: str | Path | None = None,
    *,
    frozen: bool = True,
    indent: int = 2,
    samples: Sequence[AutodiffAcceptanceSamplePacket] | None = None,
    workflow_id: str | None = None,
) -> Dict[str, str]:
    asset_root = _autodiff_asset_root(root)
    written: Dict[str, str] = {}
    for relative_path, value in hala_ml_autodiff_asset_bundle(
        frozen=frozen,
        samples=samples,
        workflow_id=workflow_id,
    ).items():
        written[relative_path] = str(
            hala_ml_autodiff_write_asset(asset_root / relative_path, value, indent=indent)
        )
    return written


def hala_ml_autodiff_asset_consistency_report(
    root: str | Path | None = None,
    *,
    frozen: bool = True,
    samples: Sequence[AutodiffAcceptanceSamplePacket] | None = None,
    workflow_id: str | None = None,
) -> AutodiffAssetConsistencyReport:
    asset_root = _autodiff_asset_root(root).resolve(strict=False)
    missing_assets: list[str] = []
    invalid_assets: list[str] = []
    drifted_assets: list[str] = []
    diagnostics: list[DiagnosticRecord] = []
    bundle = hala_ml_autodiff_asset_bundle(
        frozen=frozen,
        samples=samples,
        workflow_id=workflow_id,
    )

    for relative_path, expected_value in bundle.items():
        asset_path = asset_root / relative_path
        if not asset_path.exists():
            missing_assets.append(relative_path)
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_ML_AUTODIFF_ASSET_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="autodiff asset is missing from the generated resource bundle",
                    context={"asset_path": relative_path, "asset_root": str(asset_root)},
                )
            )
            continue

        try:
            actual_value = json.loads(asset_path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError) as exc:
            invalid_assets.append(relative_path)
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_ML_AUTODIFF_ASSET_INVALID",
                    severity=DiagnosticSeverity.WARNING,
                    message="autodiff asset could not be decoded as JSON",
                    context={
                        "asset_path": relative_path,
                        "asset_root": str(asset_root),
                        "error": str(exc),
                    },
                )
            )
            continue

        if actual_value != _plain_value(expected_value):
            drifted_assets.append(relative_path)
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_ML_AUTODIFF_ASSET_DRIFT",
                    severity=DiagnosticSeverity.WARNING,
                    message="autodiff asset differs from the generated foundation payload",
                    context={"asset_path": relative_path, "asset_root": str(asset_root)},
                )
            )

    passed = not (missing_assets or invalid_assets or drifted_assets)
    diagnostics.append(
        DiagnosticRecord(
            code=(
                "HALA_ML_AUTODIFF_ASSET_CONSISTENCY_PASSED"
                if passed
                else "HALA_ML_AUTODIFF_ASSET_CONSISTENCY_FAILED"
            ),
            severity=DiagnosticSeverity.INFO if passed else DiagnosticSeverity.WARNING,
            message=(
                "autodiff assets match the generated foundation payload"
                if passed
                else "autodiff assets drift from the generated foundation payload"
            ),
            context={
                "asset_root": str(asset_root),
                "checked_asset_count": len(bundle),
                "missing_asset_count": len(missing_assets),
                "invalid_asset_count": len(invalid_assets),
                "drifted_asset_count": len(drifted_assets),
            },
        )
    )
    return AutodiffAssetConsistencyReport(
        asset_root=str(asset_root),
        checked_assets=tuple(bundle),
        missing_assets=tuple(missing_assets),
        invalid_assets=tuple(invalid_assets),
        drifted_assets=tuple(drifted_assets),
        passed=passed,
        diagnostics=tuple(diagnostics),
    )


def hala_ml_autodiff_surface_packet(*, frozen: bool = False) -> PythonSurfaceBackendPacket:
    operations = _autodiff_surface_operations()
    if frozen:
        return _autodiff_frozen_surface_packet(operations)
    return _autodiff_surface_runtime_packet(operations)


def hala_ml_autodiff_foundation_packet(*, frozen: bool = False) -> AutodiffFoundationPacket:
    return _hala_ml_autodiff_foundation_packet(hala_ml_autodiff_surface_packet(frozen=frozen))


def _autodiff_surface_view_contract() -> Dict[str, Any]:
    return {
        "runtime_detected_view": {
            "entry_points": (
                "hala_ml_autodiff_surface_packet(frozen=False)",
                "hala_ml_autodiff_foundation_packet(frozen=False)",
                "hala_ml_autodiff_workspace_entry(frozen=False)",
                "hala_ml_autodiff_workspace_routes(frozen=False)",
                "hala_ml_autodiff_workspace_route_find('<entry_or_target>', frozen=False)",
            ),
            "selected_backend_policy": (
                "prefer the ctypes bridge when it is loaded and otherwise fall back to python"
            ),
            "purpose": (
                "report live backend routing without changing the frozen object and workflow semantics"
            ),
        },
        "foundation_frozen_view": {
            "entry_points": (
                "hala_ml_autodiff_surface_packet(frozen=True)",
                "hala_ml_autodiff_foundation_packet(frozen=True)",
                "hala_ml_autodiff_workspace_entry(frozen=True)",
                "hala_ml_autodiff_workspace_routes(frozen=True)",
                "hala_ml_autodiff_workspace_route_find('<entry_or_target>', frozen=True)",
                "hala_ml_autodiff_asset_bundle(frozen=True)",
                "hala_ml_autodiff_refresh_assets(frozen=True)",
            ),
            "selected_backend_policy": (
                "pin selected_backend, fallback_backend and availability reporting to the deterministic "
                "python-only asset view"
            ),
            "purpose": (
                "keep committed packets, workspace entries and public samples deterministic across hosts"
            ),
        },
    }


def _autodiff_surface_operations() -> Tuple[str, ...]:
    return (
        "surface_packet",
        "public_capabilities",
        "internal_validation_capabilities",
        "runtime_alignment",
        "shared_foundation_alignment",
        "shared_foundation_reuse_point",
        "shared_foundation_reuse_points",
        "documentation_assets",
        "integration_targets",
        "reference_profiles",
        "hardware_evaluation_lanes",
        "hardware_lane_promotion",
        "hardware_lane_promotions",
        "hardware_promotion_evaluation",
        "stage_exit_criteria",
        "formal_object_asset",
        "formal_object_assets",
        "formal_objects",
        "workflow_contracts",
        "relationship_contract",
        "relationship_contracts",
        "role_contract",
        "role_contracts",
        "acceptance_gates",
        "asset_pack",
        "asset_packs",
        "capability_contract",
        "capability_contracts",
        "promotion_rule",
        "promotion_rules",
        "template_asset",
        "template_assets",
        "acceptance_cases",
        "integration_entry",
        "integration_entries",
        "external_bridge_plan",
        "acceptance_sample_packet",
        "acceptance_sample_packets",
        "acceptance_evaluation",
        "gradient_object",
        "backpropagation_trace",
        "derivative_consistency_report",
        "computation_graph_snapshot",
        "experiment_boundary_sample_packet",
        "data_ingress_sample_packet",
        "teaching_sample_packet",
        "research_reproduction_sample_packet",
        "workspace_entry",
        "workspace_route",
        "workspace_routes",
        "asset_bundle",
        "refresh_assets",
        "write_asset",
    )


def _autodiff_surface_available_backends() -> Dict[str, bool]:
    available = {name: False for name in _AUTODIFF_NATIVE_BACKEND_KEYS}
    available["c_ctypes"] = _autodiff_native_library() is not None
    return available


def _autodiff_surface_runtime_packet(
    operations: Sequence[str],
) -> PythonSurfaceBackendPacket:
    discovered_backends = available_native_backends()
    surface_backends = _autodiff_surface_available_backends()
    generic_c_library_loaded = get_c_library() is not None
    selected_backend = "c_ctypes" if surface_backends["c_ctypes"] else "python"
    diagnostics = []

    if selected_backend == "c_ctypes":
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TENSOR_AUTODIFF_CTYPES_ACTIVE",
                severity=DiagnosticSeverity.INFO,
                message="tensor_autodiff surface is dispatching through the ctypes native bridge",
                context={"backend": "c_ctypes"},
            )
        )
    elif generic_c_library_loaded:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TENSOR_AUTODIFF_CTYPES_SYMBOLS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message=(
                    "tensor_autodiff found a generic ctypes library, but the required "
                    "autodiff ML exports are unavailable; using the python backend"
                ),
                context={
                    "backend": "python",
                    "required_symbol": "hala_ml_autodiff_tensor_from_array",
                },
            )
        )
    else:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TENSOR_AUTODIFF_PYTHON_FALLBACK",
                severity=DiagnosticSeverity.INFO,
                message="tensor_autodiff surface is using the python fallback backend",
                context={
                    "backend": "python",
                    "discovered_native_backends": tuple(
                        name
                        for name in _AUTODIFF_NATIVE_BACKEND_KEYS
                        if discovered_backends.get(name, False)
                    ),
                },
            )
        )

    return PythonSurfaceBackendPacket(
        surface="tensor_autodiff",
        selected_backend=selected_backend,
        fallback_backend="python",
        native_library_loaded=surface_backends["c_ctypes"],
        available_backends=surface_backends,
        operations=tuple(operations),
        diagnostics=tuple(diagnostics),
    )


def _autodiff_frozen_surface_packet(
    operations: Sequence[str],
) -> PythonSurfaceBackendPacket:
    return PythonSurfaceBackendPacket(
        surface="tensor_autodiff",
        selected_backend="python",
        fallback_backend="python",
        native_library_loaded=False,
        available_backends={name: False for name in _AUTODIFF_NATIVE_BACKEND_KEYS},
        operations=tuple(operations),
        diagnostics=(
            DiagnosticRecord(
                code="HALA_ML_AUTODIFF_FOUNDATION_ASSET_VIEW",
                severity=DiagnosticSeverity.INFO,
                message="foundation assets pin tensor autodiff to a stable Python surface view so committed packets remain deterministic across hosts",
                context={"asset_view": "foundation_frozen", "selected_backend": "python"},
            ),
        ),
    )


def _hala_ml_autodiff_foundation_packet(
    surface_packet: PythonSurfaceBackendPacket,
) -> AutodiffFoundationPacket:
    diagnostics = (
        DiagnosticRecord(
            code="HALA_ML_AUTODIFF_RUNTIME_REUSE",
            severity=DiagnosticSeverity.INFO,
            message="tensor autodiff freezes runtime error semantics and diagnostic tags from the shared runtime",
            context={"runtime_alignment": hala_ml_autodiff_runtime_alignment()},
        ),
        DiagnosticRecord(
            code="HALA_ML_AUTODIFF_REFERENCE_BOUNDARY",
            severity=DiagnosticSeverity.INFO,
            message="PyTorch is a workflow reference while TensorFlow and JAX define capability and interpretation thresholds",
            context={"reference_profiles": hala_ml_autodiff_reference_profiles()},
        ),
        DiagnosticRecord(
            code="HALA_ML_AUTODIFF_EXTERNAL_BRIDGE_DISABLED",
            severity=DiagnosticSeverity.INFO,
            message="external tensor bridges remain temporary validation tools and are not enabled by default",
            context={"bridge_id": "temporary_pytorch_tensor_bridge"},
        ),
        DiagnosticRecord(
            code="HALA_ML_AUTODIFF_PUBLIC_SAMPLES",
            severity=DiagnosticSeverity.INFO,
            message="foundation freeze includes public teaching and research reproduction assets instead of temporary scripts",
            context={"documentation_assets": hala_ml_autodiff_documentation_assets()},
        ),
    )
    return AutodiffFoundationPacket(
        packet=HALA_ML_AUTODIFF_FOUNDATION_PACKET,
        stage=AutodiffStage.FOUNDATION_FROZEN,
        surface_packet=surface_packet,
        public_capabilities=hala_ml_autodiff_public_capabilities(),
        internal_validation_capabilities=hala_ml_autodiff_internal_validation_capabilities(),
        capability_contracts=hala_ml_autodiff_capability_contracts(),
        formal_objects=hala_ml_autodiff_formal_objects(),
        workflows=hala_ml_autodiff_workflow_contracts(),
        acceptance_gates=hala_ml_autodiff_acceptance_gates(),
        asset_packs=hala_ml_autodiff_asset_packs(),
        template_assets=hala_ml_autodiff_template_assets(),
        acceptance_cases=hala_ml_autodiff_acceptance_cases(),
        integration_entries=hala_ml_autodiff_integration_entries(),
        external_bridge_plan=hala_ml_autodiff_external_bridge_plan(),
        runtime_alignment=hala_ml_autodiff_runtime_alignment(),
        shared_foundation_alignment=hala_ml_autodiff_shared_foundation_alignment(),
        shared_foundation_reuse_points=hala_ml_autodiff_shared_foundation_reuse_points(),
        relationship_contracts=hala_ml_autodiff_relationship_contracts(),
        role_contracts=hala_ml_autodiff_role_contracts(),
        promotion_rules=hala_ml_autodiff_promotion_rules(),
        documentation_assets=hala_ml_autodiff_documentation_assets(),
        integration_targets=hala_ml_autodiff_integration_targets(),
        reference_profiles=hala_ml_autodiff_reference_profiles(),
        hardware_evaluation_lanes=hala_ml_autodiff_hardware_evaluation_lanes(),
        stage_exit_criteria=hala_ml_autodiff_stage_exit_criteria(),
        diagnostics=diagnostics,
    )


def _hala_ml_autodiff_workspace_entry(
    foundation_packet: AutodiffFoundationPacket,
    case_id: str | None = None,
    workflow_id: str | None = None,
    samples: Sequence[AutodiffAcceptanceSamplePacket] | None = None,
) -> AutodiffWorkspaceEntry:
    samples = _autodiff_workspace_entry_samples(
        case_id,
        workflow_id=workflow_id,
        samples=samples,
    )
    acceptance_evaluation = hala_ml_autodiff_acceptance_evaluation(samples)
    integration_entries = hala_ml_autodiff_integration_entries()
    documentation_assets = _autodiff_workspace_documentation_assets(samples)
    diagnostics = foundation_packet.diagnostics + acceptance_evaluation.diagnostics + (
        DiagnosticRecord(
            code="HALA_ML_AUTODIFF_WORKSPACE_ENTRY",
            severity=DiagnosticSeverity.INFO,
            message="autodiff foundation packet is bound to desktop workspace, scheduler and project-space entries",
            context={"integration_entries": [item.entry_id for item in integration_entries]},
        ),
    )
    return AutodiffWorkspaceEntry(
        entry_id=HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ID,
        foundation_packet=foundation_packet,
        selected_case_id=(
            str(case_id)
            if case_id is not None
            else (samples[0].sample_id if len(samples) == 1 else None)
        ),
        acceptance_samples=samples,
        acceptance_evaluation=acceptance_evaluation,
        integration_entries=integration_entries,
        documentation_assets=documentation_assets,
        diagnostics=diagnostics,
        asset_path=HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
    )


_HALA_F64 = 1
_HALA_MAX_NDIM = 32
_HALA_ML_AUTODIFF_MAX_TRACE_NODES = 2048
_HALA_ML_AUTODIFF_VERSION_TAG_MAX = 32
_HALA_ML_AUTODIFF_PATH_MAX = 128
_HALA_ML_AUTODIFF_MAX_INTEGRATION_TARGETS = 3
_HALA_ML_AUTODIFF_MAX_ACCEPTANCE_SAMPLES = 4
_HALA_ML_AUTODIFF_MAX_DIAGNOSTICS = 16
_HALA_ML_AUTODIFF_MAX_FAILING_GATES = 8
_HALA_ML_AUTODIFF_OP_NAMES = (
    "leaf",
    "add",
    "sub",
    "mul",
    "div",
    "neg",
    "pow_scalar",
    "matmul",
    "sum",
    "mean",
    "relu",
    "sigmoid",
    "tanh",
    "exp",
    "log",
)
_AUTODIFF_NODE_COUNTER = itertools.count(1)
_AUTODIFF_CTYPES_SIGNATURES_READY = False


class _HalaArray(_ctypes.Structure):
    _fields_ = [
        ("data", _ctypes.c_void_p),
        ("shape", _ctypes.c_int64 * _HALA_MAX_NDIM),
        ("strides", _ctypes.c_int64 * _HALA_MAX_NDIM),
        ("ndim", _ctypes.c_int32),
        ("size", _ctypes.c_int64),
        ("dtype", _ctypes.c_int32),
        ("refcount", _ctypes.c_int32),
        ("flags", _ctypes.c_uint32),
        ("base", _ctypes.c_void_p),
    ]


class _HalaAutodiffTensor(_ctypes.Structure):
    pass


_HalaAutodiffTensorPtr = _ctypes.POINTER(_HalaAutodiffTensor)
_HalaAutodiffTensor._fields_ = [
    ("value", _ctypes.POINTER(_HalaArray)),
    ("grad", _ctypes.POINTER(_HalaArray)),
    ("deps", _HalaAutodiffTensorPtr * 2),
    ("dep_count", _ctypes.c_int32),
    ("op", _ctypes.c_int32),
    ("node_id", _ctypes.c_int32),
    ("ref_count", _ctypes.c_int32),
    ("requires_grad", _ctypes.c_bool),
    ("scalar_cache", _ctypes.c_double),
    ("label", _ctypes.c_char * HALA_ML_AUTODIFF_LABEL_MAX),
]


class _HalaTrainConfig(_ctypes.Structure):
    _fields_ = [
        ("learning_rate", _ctypes.c_double),
        ("max_iterations", _ctypes.c_int32),
        ("tolerance", _ctypes.c_double),
        ("reg_lambda", _ctypes.c_double),
        ("batch_size", _ctypes.c_int32),
        ("random_seed", _ctypes.c_uint64),
        ("fit_intercept", _ctypes.c_int32),
    ]


class _HalaLinearReg(_ctypes.Structure):
    _fields_ = [
        ("weights", _ctypes.POINTER(_HalaArray)),
        ("bias", _ctypes.c_double),
        ("r_squared", _ctypes.c_double),
        ("mse", _ctypes.c_double),
    ]


class _HalaLogisticReg(_ctypes.Structure):
    _fields_ = [
        ("weights", _ctypes.POINTER(_HalaArray)),
        ("bias", _ctypes.POINTER(_HalaArray)),
        ("n_classes", _ctypes.c_int32),
        ("lr", _ctypes.c_double),
        ("max_iter", _ctypes.c_int32),
    ]


class _HalaMlAutodiffGradientObject(_ctypes.Structure):
    _fields_ = [
        ("schema_version", _ctypes.c_int32),
        ("version_tag", _ctypes.c_char * _HALA_ML_AUTODIFF_VERSION_TAG_MAX),
        ("asset_path", _ctypes.c_char * _HALA_ML_AUTODIFF_PATH_MAX),
        ("source_node_id", _ctypes.c_int32),
        ("parameter_name", _ctypes.c_char * HALA_ML_AUTODIFF_LABEL_MAX),
        ("tensor_ndim", _ctypes.c_int32),
        ("tensor_shape", _ctypes.c_int64 * _HALA_MAX_NDIM),
        ("integration_target_count", _ctypes.c_int32),
        (
            "integration_targets",
            (_ctypes.c_char * HALA_ML_AUTODIFF_LABEL_MAX) * _HALA_ML_AUTODIFF_MAX_INTEGRATION_TARGETS,
        ),
        ("gradient", _ctypes.POINTER(_HalaArray)),
        ("l2_norm", _ctypes.c_double),
        ("max_abs", _ctypes.c_double),
        ("status", _ctypes.c_int32),
    ]


class _HalaMlAutodiffBackpropagationTrace(_ctypes.Structure):
    _fields_ = [
        ("schema_version", _ctypes.c_int32),
        ("version_tag", _ctypes.c_char * _HALA_ML_AUTODIFF_VERSION_TAG_MAX),
        ("asset_path", _ctypes.c_char * _HALA_ML_AUTODIFF_PATH_MAX),
        ("graph_id", _ctypes.c_char * HALA_ML_AUTODIFF_LABEL_MAX),
        ("diagnostic_label", _ctypes.c_char * HALA_ML_AUTODIFF_LABEL_MAX),
        ("visit_count", _ctypes.c_int32),
        ("max_depth", _ctypes.c_int32),
        ("operation_count", _ctypes.c_int32),
        ("truncated", _ctypes.c_int32),
        ("node_ids", _ctypes.c_int32 * _HALA_ML_AUTODIFF_MAX_TRACE_NODES),
        ("op_codes", _ctypes.c_int32 * _HALA_ML_AUTODIFF_MAX_TRACE_NODES),
        ("depths", _ctypes.c_int32 * _HALA_ML_AUTODIFF_MAX_TRACE_NODES),
        ("operation_names", _ctypes.c_char_p * _HALA_ML_AUTODIFF_MAX_TRACE_NODES),
        ("gradient_l2", _ctypes.c_double * _HALA_ML_AUTODIFF_MAX_TRACE_NODES),
        ("integration_target_count", _ctypes.c_int32),
        (
            "integration_targets",
            (_ctypes.c_char * HALA_ML_AUTODIFF_LABEL_MAX) * _HALA_ML_AUTODIFF_MAX_INTEGRATION_TARGETS,
        ),
    ]


class _HalaMlAutodiffDerivativeConsistencyReport(_ctypes.Structure):
    _fields_ = [
        ("schema_version", _ctypes.c_int32),
        ("version_tag", _ctypes.c_char * _HALA_ML_AUTODIFF_VERSION_TAG_MAX),
        ("asset_path", _ctypes.c_char * _HALA_ML_AUTODIFF_PATH_MAX),
        ("graph_id", _ctypes.c_char * HALA_ML_AUTODIFF_LABEL_MAX),
        ("diagnostic_label", _ctypes.c_char * HALA_ML_AUTODIFF_LABEL_MAX),
        ("checked_entries", _ctypes.c_int32),
        ("failed_entries", _ctypes.c_int32),
        ("tolerance_abs", _ctypes.c_double),
        ("tolerance_rel", _ctypes.c_double),
        ("max_abs_error", _ctypes.c_double),
        ("max_rel_error", _ctypes.c_double),
        ("mean_abs_error", _ctypes.c_double),
        ("mean_rel_error", _ctypes.c_double),
        ("integration_target_count", _ctypes.c_int32),
        (
            "integration_targets",
            (_ctypes.c_char * HALA_ML_AUTODIFF_LABEL_MAX) * _HALA_ML_AUTODIFF_MAX_INTEGRATION_TARGETS,
        ),
        ("passed", _ctypes.c_bool),
        ("status", _ctypes.c_int32),
    ]


class _HalaMlAutodiffComputationGraphSnapshot(_ctypes.Structure):
    _fields_ = [
        ("schema_version", _ctypes.c_int32),
        ("version_tag", _ctypes.c_char * _HALA_ML_AUTODIFF_VERSION_TAG_MAX),
        ("asset_path", _ctypes.c_char * _HALA_ML_AUTODIFF_PATH_MAX),
        ("graph_name", _ctypes.c_char * HALA_ML_AUTODIFF_LABEL_MAX),
        ("graph_id", _ctypes.c_char * HALA_ML_AUTODIFF_LABEL_MAX),
        ("node_count", _ctypes.c_int32),
        ("edge_count", _ctypes.c_int32),
        ("leaf_count", _ctypes.c_int32),
        ("max_depth", _ctypes.c_int32),
        ("total_tensor_elements", _ctypes.c_int64),
        ("op_histogram", _ctypes.c_int32 * len(_HALA_ML_AUTODIFF_OP_NAMES)),
        ("integration_target_count", _ctypes.c_int32),
        (
            "integration_targets",
            (_ctypes.c_char * HALA_ML_AUTODIFF_LABEL_MAX) * _HALA_ML_AUTODIFF_MAX_INTEGRATION_TARGETS,
        ),
        ("status", _ctypes.c_int32),
    ]


class _HalaMlAutodiffLinearRegressionFitReport(_ctypes.Structure):
    _fields_ = [
        ("epochs_completed", _ctypes.c_int32),
        ("initial_loss", _ctypes.c_double),
        ("final_loss", _ctypes.c_double),
        ("best_loss", _ctypes.c_double),
        ("final_gradient_object", _HalaMlAutodiffGradientObject),
        ("final_backpropagation_trace", _HalaMlAutodiffBackpropagationTrace),
        ("final_derivative_consistency_report", _HalaMlAutodiffDerivativeConsistencyReport),
        ("final_computation_graph_snapshot", _HalaMlAutodiffComputationGraphSnapshot),
        ("status", _ctypes.c_int32),
    ]


class _HalaMlAutodiffBinaryLogisticRegressionFitReport(_ctypes.Structure):
    _fields_ = [
        ("epochs_completed", _ctypes.c_int32),
        ("initial_loss", _ctypes.c_double),
        ("final_loss", _ctypes.c_double),
        ("best_loss", _ctypes.c_double),
        ("final_accuracy", _ctypes.c_double),
        ("final_gradient_object", _HalaMlAutodiffGradientObject),
        ("final_backpropagation_trace", _HalaMlAutodiffBackpropagationTrace),
        ("final_derivative_consistency_report", _HalaMlAutodiffDerivativeConsistencyReport),
        ("final_computation_graph_snapshot", _HalaMlAutodiffComputationGraphSnapshot),
        ("status", _ctypes.c_int32),
    ]


class _HalaMlAutodiffMulticlassLogisticRegressionFitReport(_ctypes.Structure):
    _fields_ = [
        ("epochs_completed", _ctypes.c_int32),
        ("initial_loss", _ctypes.c_double),
        ("final_loss", _ctypes.c_double),
        ("best_loss", _ctypes.c_double),
        ("final_accuracy", _ctypes.c_double),
        ("final_gradient_object", _HalaMlAutodiffGradientObject),
        ("final_backpropagation_trace", _HalaMlAutodiffBackpropagationTrace),
        ("final_derivative_consistency_report", _HalaMlAutodiffDerivativeConsistencyReport),
        ("final_computation_graph_snapshot", _HalaMlAutodiffComputationGraphSnapshot),
        ("status", _ctypes.c_int32),
    ]


class _HalaMlAutodiffCapabilityContract(_ctypes.Structure):
    _fields_ = [
        ("capability_id", _ctypes.c_char_p),
        ("commitment", _ctypes.c_int32),
        ("promotion_stage", _ctypes.c_int32),
        ("promotion_rule", _ctypes.c_char_p),
        ("workflows", _ctypes.POINTER(_ctypes.c_char_p)),
        ("workflow_count", _ctypes.c_int32),
    ]


class _HalaMlAutodiffFormalObjectContract(_ctypes.Structure):
    _fields_ = [
        ("object_id", _ctypes.c_char_p),
        ("display_name", _ctypes.c_char_p),
        ("asset_path", _ctypes.c_char_p),
        ("commitment", _ctypes.c_int32),
        ("required_by_workflows", _ctypes.POINTER(_ctypes.c_char_p)),
        ("required_by_workflow_count", _ctypes.c_int32),
        ("integration_targets", _ctypes.POINTER(_ctypes.c_char_p)),
        ("integration_target_count", _ctypes.c_int32),
    ]


class _HalaMlAutodiffWorkflowContract(_ctypes.Structure):
    _fields_ = [
        ("workflow_id", _ctypes.c_char_p),
        ("display_name", _ctypes.c_char_p),
        ("required_objects", _ctypes.POINTER(_ctypes.c_char_p)),
        ("required_object_count", _ctypes.c_int32),
        ("outputs", _ctypes.POINTER(_ctypes.c_char_p)),
        ("output_count", _ctypes.c_int32),
        ("commitment", _ctypes.c_int32),
        ("runtime_alignment", _ctypes.c_char_p),
        ("reference_profile", _ctypes.c_char_p),
    ]


class _HalaMlAutodiffAcceptanceGate(_ctypes.Structure):
    _fields_ = [
        ("gate_id", _ctypes.c_char_p),
        ("dimension", _ctypes.c_int32),
        ("metric_id", _ctypes.c_char_p),
        ("comparator", _ctypes.c_char_p),
        ("threshold", _ctypes.c_double),
        ("unit", _ctypes.c_char_p),
        ("evidence_assets", _ctypes.POINTER(_ctypes.c_char_p)),
        ("evidence_asset_count", _ctypes.c_int32),
    ]


class _HalaMlAutodiffSharedFoundationAlignment(_ctypes.Structure):
    _fields_ = [
        ("alignment_key", _ctypes.c_char_p),
        ("alignment_summary", _ctypes.c_char_p),
    ]


class _HalaMlAutodiffSharedFoundationReusePoint(_ctypes.Structure):
    _fields_ = [
        ("reuse_id", _ctypes.c_char_p),
        ("shared_foundation", _ctypes.c_char_p),
        ("scope", _ctypes.c_char_p),
        ("writeback_target", _ctypes.c_char_p),
        ("evidence_assets", _ctypes.POINTER(_ctypes.c_char_p)),
        ("evidence_asset_count", _ctypes.c_int32),
    ]


class _HalaMlAutodiffRelationshipContract(_ctypes.Structure):
    _fields_ = [
        ("relation_id", _ctypes.c_char_p),
        ("counterpart", _ctypes.c_char_p),
        ("relation_kind", _ctypes.c_char_p),
        ("scope", _ctypes.c_char_p),
        ("commitment", _ctypes.c_int32),
        ("evidence_assets", _ctypes.POINTER(_ctypes.c_char_p)),
        ("evidence_asset_count", _ctypes.c_int32),
    ]


class _HalaMlAutodiffRoleContract(_ctypes.Structure):
    _fields_ = [
        ("role_id", _ctypes.c_char_p),
        ("display_name", _ctypes.c_char_p),
        ("productivity_goal", _ctypes.c_char_p),
        ("supported_workflows", _ctypes.POINTER(_ctypes.c_char_p)),
        ("supported_workflow_count", _ctypes.c_int32),
        ("required_objects", _ctypes.POINTER(_ctypes.c_char_p)),
        ("required_object_count", _ctypes.c_int32),
        ("abstraction_boundary", _ctypes.c_char_p),
    ]


class _HalaMlAutodiffPromotionRule(_ctypes.Structure):
    _fields_ = [
        ("rule_id", _ctypes.c_char_p),
        ("capability_id", _ctypes.c_char_p),
        ("current_stage", _ctypes.c_int32),
        ("next_stage", _ctypes.c_int32),
        ("promotion_rule", _ctypes.c_char_p),
        ("evidence_assets", _ctypes.POINTER(_ctypes.c_char_p)),
        ("evidence_asset_count", _ctypes.c_int32),
    ]


class _HalaMlAutodiffHardwareLanePromotion(_ctypes.Structure):
    _fields_ = [
        ("lane_id", _ctypes.c_char_p),
        ("commitment", _ctypes.c_int32),
        ("current_stage", _ctypes.c_int32),
        ("target_stage", _ctypes.c_int32),
        ("default_status", _ctypes.c_char_p),
        ("user_visible_metric", _ctypes.c_char_p),
        ("promotion_rule", _ctypes.c_char_p),
        ("evidence_assets", _ctypes.POINTER(_ctypes.c_char_p)),
        ("evidence_asset_count", _ctypes.c_int32),
    ]


class _HalaMlAutodiffAssetPack(_ctypes.Structure):
    _fields_ = [
        ("pack_id", _ctypes.c_char_p),
        ("asset_root", _ctypes.c_char_p),
        ("formal_objects", _ctypes.POINTER(_ctypes.c_char_p)),
        ("formal_object_count", _ctypes.c_int32),
        ("commitment", _ctypes.c_int32),
        ("integration_targets", _ctypes.POINTER(_ctypes.c_char_p)),
        ("integration_target_count", _ctypes.c_int32),
    ]


class _HalaMlAutodiffTemplateAsset(_ctypes.Structure):
    _fields_ = [
        ("template_id", _ctypes.c_char_p),
        ("scenario", _ctypes.c_char_p),
        ("workflow_id", _ctypes.c_char_p),
        ("asset_path", _ctypes.c_char_p),
        ("commitment", _ctypes.c_int32),
        ("reference_profile", _ctypes.c_char_p),
        ("documentation_asset", _ctypes.c_char_p),
    ]


class _HalaMlAutodiffExternalBridgePlan(_ctypes.Structure):
    _fields_ = [
        ("bridge_id", _ctypes.c_char_p),
        ("enabled_by_default", _ctypes.c_bool),
        ("temporary_scope", _ctypes.POINTER(_ctypes.c_char_p)),
        ("temporary_scope_count", _ctypes.c_int32),
        ("replacement_stage", _ctypes.c_int32),
        ("exit_conditions", _ctypes.POINTER(_ctypes.c_char_p)),
        ("exit_condition_count", _ctypes.c_int32),
        ("reference_projects", _ctypes.POINTER(_ctypes.c_char_p)),
        ("reference_project_count", _ctypes.c_int32),
    ]


class _HalaMlAutodiffAcceptanceCase(_ctypes.Structure):
    _fields_ = [
        ("case_id", _ctypes.c_char_p),
        ("scenario", _ctypes.c_char_p),
        ("workflow_id", _ctypes.c_char_p),
        ("asset_path", _ctypes.c_char_p),
        ("required_objects", _ctypes.POINTER(_ctypes.c_char_p)),
        ("required_object_count", _ctypes.c_int32),
        ("max_relative_error", _ctypes.c_double),
        ("max_absolute_error", _ctypes.c_double),
        ("reference_profile", _ctypes.c_char_p),
        ("documentation_asset", _ctypes.c_char_p),
        ("public_sample", _ctypes.c_bool),
    ]


class _HalaMlAutodiffIntegrationEntry(_ctypes.Structure):
    _fields_ = [
        ("entry_id", _ctypes.c_char_p),
        ("target_system", _ctypes.c_char_p),
        ("primary_object_id", _ctypes.c_char_p),
        ("asset_path", _ctypes.c_char_p),
    ]


class _HalaMlAutodiffAcceptanceEvaluation(_ctypes.Structure):
    _fields_ = [
        ("schema_version", _ctypes.c_int32),
        ("version_tag", _ctypes.c_char * _HALA_ML_AUTODIFF_VERSION_TAG_MAX),
        ("asset_path", _ctypes.c_char * _HALA_ML_AUTODIFF_PATH_MAX),
        ("formal_object_coverage_ratio", _ctypes.c_double),
        ("required_workflow_coverage_ratio", _ctypes.c_double),
        ("max_relative_error", _ctypes.c_double),
        ("max_absolute_error", _ctypes.c_double),
        ("normalized_throughput_to_frozen_baseline", _ctypes.c_double),
        ("evaluated_sample_count", _ctypes.c_int32),
        ("failing_gate_count", _ctypes.c_int32),
        (
            "failing_gate_ids",
            (_ctypes.c_char * HALA_ML_AUTODIFF_LABEL_MAX) * _HALA_ML_AUTODIFF_MAX_FAILING_GATES,
        ),
        ("diagnostic_count", _ctypes.c_int32),
        (
            "diagnostics",
            (_ctypes.c_char * HALA_ML_AUTODIFF_LABEL_MAX) * _HALA_ML_AUTODIFF_MAX_DIAGNOSTICS,
        ),
        ("functional_completeness_passed", _ctypes.c_bool),
        ("numerical_stability_passed", _ctypes.c_bool),
        ("performance_ceiling_passed", _ctypes.c_bool),
        ("passed", _ctypes.c_bool),
        ("status", _ctypes.c_int32),
    ]


class _HalaMlAutodiffFoundationPacket(_ctypes.Structure):
    _fields_ = [
        ("packet_id", _ctypes.c_char_p),
        ("stage", _ctypes.c_int32),
        ("version_tag", _ctypes.c_char_p),
        ("public_capabilities", _ctypes.POINTER(_ctypes.c_char_p)),
        ("public_capability_count", _ctypes.c_int32),
        ("internal_validation_capabilities", _ctypes.POINTER(_ctypes.c_char_p)),
        ("internal_validation_capability_count", _ctypes.c_int32),
        ("capability_contracts", _ctypes.POINTER(_HalaMlAutodiffCapabilityContract)),
        ("capability_contract_count", _ctypes.c_int32),
        ("formal_objects", _ctypes.POINTER(_HalaMlAutodiffFormalObjectContract)),
        ("formal_object_count", _ctypes.c_int32),
        ("workflows", _ctypes.POINTER(_HalaMlAutodiffWorkflowContract)),
        ("workflow_count", _ctypes.c_int32),
        ("acceptance_gates", _ctypes.POINTER(_HalaMlAutodiffAcceptanceGate)),
        ("acceptance_gate_count", _ctypes.c_int32),
        ("asset_packs", _ctypes.POINTER(_HalaMlAutodiffAssetPack)),
        ("asset_pack_count", _ctypes.c_int32),
        ("template_assets", _ctypes.POINTER(_HalaMlAutodiffTemplateAsset)),
        ("template_asset_count", _ctypes.c_int32),
        ("acceptance_cases", _ctypes.POINTER(_HalaMlAutodiffAcceptanceCase)),
        ("acceptance_case_count", _ctypes.c_int32),
        ("integration_entries", _ctypes.POINTER(_HalaMlAutodiffIntegrationEntry)),
        ("integration_entry_count", _ctypes.c_int32),
        ("external_bridge_plan", _ctypes.POINTER(_HalaMlAutodiffExternalBridgePlan)),
        ("runtime_alignment", _ctypes.POINTER(_ctypes.c_char_p)),
        ("runtime_alignment_count", _ctypes.c_int32),
        ("shared_foundation_alignment", _ctypes.POINTER(_HalaMlAutodiffSharedFoundationAlignment)),
        ("shared_foundation_alignment_count", _ctypes.c_int32),
        ("shared_foundation_reuse_points", _ctypes.POINTER(_HalaMlAutodiffSharedFoundationReusePoint)),
        ("shared_foundation_reuse_point_count", _ctypes.c_int32),
        ("relationship_contracts", _ctypes.POINTER(_HalaMlAutodiffRelationshipContract)),
        ("relationship_contract_count", _ctypes.c_int32),
        ("role_contracts", _ctypes.POINTER(_HalaMlAutodiffRoleContract)),
        ("role_contract_count", _ctypes.c_int32),
        ("promotion_rules", _ctypes.POINTER(_HalaMlAutodiffPromotionRule)),
        ("promotion_rule_count", _ctypes.c_int32),
        ("documentation_assets", _ctypes.POINTER(_ctypes.c_char_p)),
        ("documentation_asset_count", _ctypes.c_int32),
        ("integration_targets", _ctypes.POINTER(_ctypes.c_char_p)),
        ("integration_target_count", _ctypes.c_int32),
        ("reference_profiles", _ctypes.POINTER(_ctypes.c_char_p)),
        ("reference_profile_count", _ctypes.c_int32),
        ("hardware_evaluation_lanes", _ctypes.POINTER(_ctypes.c_char_p)),
        ("hardware_evaluation_lane_count", _ctypes.c_int32),
        ("hardware_lane_promotions", _ctypes.POINTER(_HalaMlAutodiffHardwareLanePromotion)),
        ("hardware_lane_promotion_count", _ctypes.c_int32),
        ("stage_exit_criteria", _ctypes.POINTER(_ctypes.c_char_p)),
        ("stage_exit_criteria_count", _ctypes.c_int32),
        ("diagnostics", _ctypes.POINTER(_ctypes.c_char_p)),
        ("diagnostic_count", _ctypes.c_int32),
    ]


class _HalaMlAutodiffAcceptanceSample(_ctypes.Structure):
    _fields_ = [
        ("schema_version", _ctypes.c_int32),
        ("version_tag", _ctypes.c_char * _HALA_ML_AUTODIFF_VERSION_TAG_MAX),
        ("sample_id", _ctypes.c_char * HALA_ML_AUTODIFF_LABEL_MAX),
        ("scenario", _ctypes.c_char * _HALA_ML_AUTODIFF_PATH_MAX),
        ("workflow_id", _ctypes.c_char * HALA_ML_AUTODIFF_LABEL_MAX),
        ("reference_profile", _ctypes.c_char * HALA_ML_AUTODIFF_LABEL_MAX),
        ("public_sample", _ctypes.c_bool),
        ("asset_path", _ctypes.c_char * _HALA_ML_AUTODIFF_PATH_MAX),
        ("diagnostic_count", _ctypes.c_int32),
        (
            "diagnostics",
            (_ctypes.c_char * HALA_ML_AUTODIFF_LABEL_MAX) * _HALA_ML_AUTODIFF_MAX_DIAGNOSTICS,
        ),
        ("contract", _ctypes.POINTER(_HalaMlAutodiffAcceptanceCase)),
        ("documentation_asset", _ctypes.c_char_p),
        ("gradient_object", _HalaMlAutodiffGradientObject),
        ("backpropagation_trace", _HalaMlAutodiffBackpropagationTrace),
        ("derivative_consistency_report", _HalaMlAutodiffDerivativeConsistencyReport),
        ("computation_graph_snapshot", _HalaMlAutodiffComputationGraphSnapshot),
        ("status", _ctypes.c_int32),
    ]


class _HalaMlAutodiffWorkspaceEntry(_ctypes.Structure):
    _fields_ = [
        ("entry_id", _ctypes.c_char_p),
        ("foundation_packet", _ctypes.POINTER(_HalaMlAutodiffFoundationPacket)),
        ("acceptance_case", _ctypes.POINTER(_HalaMlAutodiffAcceptanceCase)),
        ("integration_entries", _ctypes.POINTER(_HalaMlAutodiffIntegrationEntry)),
        ("integration_entry_count", _ctypes.c_int32),
        ("documentation_assets", _ctypes.POINTER(_ctypes.c_char_p)),
        ("documentation_asset_count", _ctypes.c_int32),
        ("sample_count", _ctypes.c_int32),
        ("acceptance_samples", _HalaMlAutodiffAcceptanceSample * _HALA_ML_AUTODIFF_MAX_ACCEPTANCE_SAMPLES),
        ("acceptance_evaluation", _HalaMlAutodiffAcceptanceEvaluation),
        ("diagnostic_count", _ctypes.c_int32),
        (
            "diagnostics",
            (_ctypes.c_char * HALA_ML_AUTODIFF_LABEL_MAX) * _HALA_ML_AUTODIFF_MAX_DIAGNOSTICS,
        ),
        ("status", _ctypes.c_int32),
    ]


class _HalaSourceLoc(_ctypes.Structure):
    _fields_ = [
        ("file", _ctypes.c_char_p),
        ("line", _ctypes.c_int),
        ("func", _ctypes.c_char_p),
    ]


class _HalaError(_ctypes.Structure):
    _fields_ = [
        ("domain", _ctypes.c_int32),
        ("status", _ctypes.c_int32),
        ("message", _ctypes.c_char * 256),
        ("location", _HalaSourceLoc),
        ("cause", _ctypes.c_void_p),
        ("chain_depth", _ctypes.c_uint32),
        ("timestamp_us", _ctypes.c_int64),
    ]


def _autodiff_set_signature(
    lib: Any,
    name: str,
    argtypes: Sequence[Any],
    restype: Any = None,
) -> None:
    fn = getattr(lib, name, None)
    if fn is None:
        return
    fn.argtypes = list(argtypes)
    fn.restype = restype


def _autodiff_install_native_lookup_compatibility(
    lib: Any,
    *,
    name: str,
    count_name: str,
    get_name: str,
    key_attr: str,
) -> None:
    if getattr(lib, name, None) is not None:
        return

    count_fn = getattr(lib, count_name, None)
    get_fn = getattr(lib, get_name, None)
    if count_fn is None or get_fn is None:
        return

    cache = getattr(lib, "_hala_autodiff_lookup_compat_cache", None)
    if cache is None:
        cache = {}
        setattr(lib, "_hala_autodiff_lookup_compat_cache", cache)

    def _compat_lookup(encoded_key: Any) -> Any | None:
        key = _autodiff_decode_text(encoded_key)
        cached = cache.get((name, key))
        if cached is not None:
            return cached

        total = int(count_fn())
        for index in range(total):
            native_value = get_fn(int(index))
            if not native_value:
                continue
            if _autodiff_decode_text(getattr(native_value.contents, key_attr)) != key:
                continue

            stable_copy = type(native_value.contents).from_buffer_copy(native_value.contents)
            stable_ptr = _ctypes.pointer(stable_copy)
            cache[(name, key)] = stable_ptr
            return stable_ptr
        return None

    setattr(lib, name, _compat_lookup)


def _autodiff_install_native_find_compatibility(lib: Any) -> None:
    _autodiff_install_native_lookup_compatibility(
        lib,
        name="hala_ml_autodiff_capability_contract_find",
        count_name="hala_ml_autodiff_capability_contract_count",
        get_name="hala_ml_autodiff_capability_contract_get",
        key_attr="capability_id",
    )
    _autodiff_install_native_lookup_compatibility(
        lib,
        name="hala_ml_autodiff_formal_object_contract_find",
        count_name="hala_ml_autodiff_formal_object_contract_count",
        get_name="hala_ml_autodiff_formal_object_contract_get",
        key_attr="object_id",
    )
    _autodiff_install_native_lookup_compatibility(
        lib,
        name="hala_ml_autodiff_workflow_contract_find",
        count_name="hala_ml_autodiff_workflow_contract_count",
        get_name="hala_ml_autodiff_workflow_contract_get",
        key_attr="workflow_id",
    )
    _autodiff_install_native_lookup_compatibility(
        lib,
        name="hala_ml_autodiff_acceptance_gate_find",
        count_name="hala_ml_autodiff_acceptance_gate_count",
        get_name="hala_ml_autodiff_acceptance_gate_get",
        key_attr="gate_id",
    )
    _autodiff_install_native_lookup_compatibility(
        lib,
        name="hala_ml_autodiff_shared_foundation_reuse_point_find",
        count_name="hala_ml_autodiff_shared_foundation_reuse_point_count",
        get_name="hala_ml_autodiff_shared_foundation_reuse_point_get",
        key_attr="reuse_id",
    )
    _autodiff_install_native_lookup_compatibility(
        lib,
        name="hala_ml_autodiff_relationship_contract_find",
        count_name="hala_ml_autodiff_relationship_contract_count",
        get_name="hala_ml_autodiff_relationship_contract_get",
        key_attr="relation_id",
    )
    _autodiff_install_native_lookup_compatibility(
        lib,
        name="hala_ml_autodiff_role_contract_find",
        count_name="hala_ml_autodiff_role_contract_count",
        get_name="hala_ml_autodiff_role_contract_get",
        key_attr="role_id",
    )
    _autodiff_install_native_lookup_compatibility(
        lib,
        name="hala_ml_autodiff_hardware_lane_promotion_find",
        count_name="hala_ml_autodiff_hardware_lane_promotion_count",
        get_name="hala_ml_autodiff_hardware_lane_promotion_get",
        key_attr="lane_id",
    )
    _autodiff_install_native_lookup_compatibility(
        lib,
        name="hala_ml_autodiff_asset_pack_find",
        count_name="hala_ml_autodiff_asset_pack_count",
        get_name="hala_ml_autodiff_asset_pack_get",
        key_attr="pack_id",
    )
    _autodiff_install_native_lookup_compatibility(
        lib,
        name="hala_ml_autodiff_template_asset_find",
        count_name="hala_ml_autodiff_template_asset_count",
        get_name="hala_ml_autodiff_template_asset_get",
        key_attr="template_id",
    )
    _autodiff_install_native_lookup_compatibility(
        lib,
        name="hala_ml_autodiff_integration_entry_find",
        count_name="hala_ml_autodiff_integration_entry_count",
        get_name="hala_ml_autodiff_integration_entry_get",
        key_attr="entry_id",
    )
    _autodiff_install_native_lookup_compatibility(
        lib,
        name="hala_ml_autodiff_promotion_rule_find",
        count_name="hala_ml_autodiff_promotion_rule_count",
        get_name="hala_ml_autodiff_promotion_rule_get",
        key_attr="rule_id",
    )


def _autodiff_setup_native_signatures(lib: Any) -> None:
    global _AUTODIFF_CTYPES_SIGNATURES_READY
    if _AUTODIFF_CTYPES_SIGNATURES_READY:
        return

    _autodiff_set_signature(
        lib,
        "hala_array_from_data",
        [
            _ctypes.c_void_p,
            _ctypes.c_int32,
            _ctypes.POINTER(_ctypes.c_int64),
            _ctypes.c_int32,
        ],
        _ctypes.POINTER(_HalaArray),
    )
    _autodiff_set_signature(
        lib,
        "hala_array_decref",
        [_ctypes.POINTER(_HalaArray)],
        None,
    )
    _autodiff_set_signature(
        lib,
        "hala_status_name",
        [_ctypes.c_int32],
        _ctypes.c_char_p,
    )
    _autodiff_set_signature(
        lib,
        "hala_context_clear_error",
        [],
        None,
    )
    _autodiff_set_signature(
        lib,
        "hala_context_get_error",
        [],
        _ctypes.POINTER(_HalaError),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_acceptance_evaluation_get",
        [],
        _ctypes.POINTER(_HalaMlAutodiffAcceptanceEvaluation),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_current_acceptance_evaluation_build",
        [_ctypes.POINTER(_HalaMlAutodiffAcceptanceEvaluation)],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_acceptance_sample_build",
        [_ctypes.c_char_p, _ctypes.POINTER(_HalaMlAutodiffAcceptanceSample)],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_acceptance_sample_destroy",
        [_ctypes.POINTER(_HalaMlAutodiffAcceptanceSample)],
        None,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_acceptance_evaluation_build",
        [
            _ctypes.POINTER(_HalaMlAutodiffAcceptanceSample),
            _ctypes.c_int32,
            _ctypes.POINTER(_HalaMlAutodiffAcceptanceEvaluation),
        ],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_workspace_entry_build",
        [_ctypes.c_char_p, _ctypes.POINTER(_HalaMlAutodiffWorkspaceEntry)],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_workspace_entry_build_for_workflow",
        [_ctypes.c_char_p, _ctypes.POINTER(_HalaMlAutodiffWorkspaceEntry)],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_workspace_entry_destroy",
        [_ctypes.POINTER(_HalaMlAutodiffWorkspaceEntry)],
        None,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_public_capability_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_public_capability_get",
        [_ctypes.c_int32],
        _ctypes.c_char_p,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_internal_validation_capability_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_internal_validation_capability_get",
        [_ctypes.c_int32],
        _ctypes.c_char_p,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_runtime_alignment_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_runtime_alignment_get",
        [_ctypes.c_int32],
        _ctypes.c_char_p,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_shared_foundation_alignment_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_shared_foundation_alignment_get",
        [_ctypes.c_int32],
        _ctypes.POINTER(_HalaMlAutodiffSharedFoundationAlignment),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_documentation_asset_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_documentation_asset_get",
        [_ctypes.c_int32],
        _ctypes.c_char_p,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_integration_target_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_integration_target_get",
        [_ctypes.c_int32],
        _ctypes.c_char_p,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_reference_profile_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_reference_profile_get",
        [_ctypes.c_int32],
        _ctypes.c_char_p,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_hardware_evaluation_lane_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_hardware_evaluation_lane_get",
        [_ctypes.c_int32],
        _ctypes.c_char_p,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_stage_exit_criteria_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_stage_exit_criteria_get",
        [_ctypes.c_int32],
        _ctypes.c_char_p,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_capability_contract_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_capability_contract_get",
        [_ctypes.c_int32],
        _ctypes.POINTER(_HalaMlAutodiffCapabilityContract),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_capability_contract_find",
        [_ctypes.c_char_p],
        _ctypes.POINTER(_HalaMlAutodiffCapabilityContract),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_formal_object_contract_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_formal_object_contract_get",
        [_ctypes.c_int32],
        _ctypes.POINTER(_HalaMlAutodiffFormalObjectContract),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_formal_object_contract_find",
        [_ctypes.c_char_p],
        _ctypes.POINTER(_HalaMlAutodiffFormalObjectContract),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_workflow_contract_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_workflow_contract_get",
        [_ctypes.c_int32],
        _ctypes.POINTER(_HalaMlAutodiffWorkflowContract),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_workflow_contract_find",
        [_ctypes.c_char_p],
        _ctypes.POINTER(_HalaMlAutodiffWorkflowContract),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_acceptance_gate_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_acceptance_gate_get",
        [_ctypes.c_int32],
        _ctypes.POINTER(_HalaMlAutodiffAcceptanceGate),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_acceptance_gate_find",
        [_ctypes.c_char_p],
        _ctypes.POINTER(_HalaMlAutodiffAcceptanceGate),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_shared_foundation_reuse_point_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_shared_foundation_reuse_point_get",
        [_ctypes.c_int32],
        _ctypes.POINTER(_HalaMlAutodiffSharedFoundationReusePoint),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_shared_foundation_reuse_point_find",
        [_ctypes.c_char_p],
        _ctypes.POINTER(_HalaMlAutodiffSharedFoundationReusePoint),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_relationship_contract_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_relationship_contract_get",
        [_ctypes.c_int32],
        _ctypes.POINTER(_HalaMlAutodiffRelationshipContract),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_relationship_contract_find",
        [_ctypes.c_char_p],
        _ctypes.POINTER(_HalaMlAutodiffRelationshipContract),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_role_contract_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_role_contract_get",
        [_ctypes.c_int32],
        _ctypes.POINTER(_HalaMlAutodiffRoleContract),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_role_contract_find",
        [_ctypes.c_char_p],
        _ctypes.POINTER(_HalaMlAutodiffRoleContract),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_hardware_lane_promotion_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_hardware_lane_promotion_get",
        [_ctypes.c_int32],
        _ctypes.POINTER(_HalaMlAutodiffHardwareLanePromotion),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_hardware_lane_promotion_find",
        [_ctypes.c_char_p],
        _ctypes.POINTER(_HalaMlAutodiffHardwareLanePromotion),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_asset_pack_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_asset_pack_get",
        [_ctypes.c_int32],
        _ctypes.POINTER(_HalaMlAutodiffAssetPack),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_asset_pack_find",
        [_ctypes.c_char_p],
        _ctypes.POINTER(_HalaMlAutodiffAssetPack),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_template_asset_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_template_asset_get",
        [_ctypes.c_int32],
        _ctypes.POINTER(_HalaMlAutodiffTemplateAsset),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_template_asset_find",
        [_ctypes.c_char_p],
        _ctypes.POINTER(_HalaMlAutodiffTemplateAsset),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_external_bridge_plan_get",
        [],
        _ctypes.POINTER(_HalaMlAutodiffExternalBridgePlan),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_acceptance_case_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_acceptance_case_get",
        [_ctypes.c_int32],
        _ctypes.POINTER(_HalaMlAutodiffAcceptanceCase),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_acceptance_case_find",
        [_ctypes.c_char_p],
        _ctypes.POINTER(_HalaMlAutodiffAcceptanceCase),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_integration_entry_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_integration_entry_get",
        [_ctypes.c_int32],
        _ctypes.POINTER(_HalaMlAutodiffIntegrationEntry),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_integration_entry_find",
        [_ctypes.c_char_p],
        _ctypes.POINTER(_HalaMlAutodiffIntegrationEntry),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_promotion_rule_count",
        [],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_promotion_rule_get",
        [_ctypes.c_int32],
        _ctypes.POINTER(_HalaMlAutodiffPromotionRule),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_promotion_rule_find",
        [_ctypes.c_char_p],
        _ctypes.POINTER(_HalaMlAutodiffPromotionRule),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_tensor_from_array",
        [_ctypes.POINTER(_HalaArray), _ctypes.c_bool, _ctypes.c_char_p],
        _HalaAutodiffTensorPtr,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_tensor_scalar",
        [_ctypes.c_double, _ctypes.c_bool, _ctypes.c_char_p],
        _HalaAutodiffTensorPtr,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_tensor_set_data",
        [_HalaAutodiffTensorPtr, _ctypes.POINTER(_HalaArray)],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_tensor_zero_grad",
        [_HalaAutodiffTensorPtr],
        None,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_tensor_destroy",
        [_HalaAutodiffTensorPtr],
        None,
    )
    for function_name in (
        "hala_ml_autodiff_add",
        "hala_ml_autodiff_sub",
        "hala_ml_autodiff_mul",
        "hala_ml_autodiff_div",
        "hala_ml_autodiff_matmul",
    ):
        _autodiff_set_signature(
            lib,
            function_name,
            [_HalaAutodiffTensorPtr, _HalaAutodiffTensorPtr],
            _HalaAutodiffTensorPtr,
        )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_neg",
        [_HalaAutodiffTensorPtr],
        _HalaAutodiffTensorPtr,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_pow_scalar",
        [_HalaAutodiffTensorPtr, _ctypes.c_double],
        _HalaAutodiffTensorPtr,
    )
    for function_name in (
        "hala_ml_autodiff_sum",
        "hala_ml_autodiff_mean",
        "hala_ml_autodiff_relu",
        "hala_ml_autodiff_sigmoid",
        "hala_ml_autodiff_tanh",
        "hala_ml_autodiff_exp",
        "hala_ml_autodiff_log",
    ):
        _autodiff_set_signature(
            lib,
            function_name,
            [_HalaAutodiffTensorPtr],
            _HalaAutodiffTensorPtr,
        )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_forward",
        [_HalaAutodiffTensorPtr],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_backward",
        [_HalaAutodiffTensorPtr, _ctypes.c_void_p],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_tensor_sgd_step",
        [_HalaAutodiffTensorPtr, _ctypes.c_double, _ctypes.c_double],
        _ctypes.c_int32,
    )
    _autodiff_set_signature(
        lib,
        "hala_linear_reg_destroy",
        [_ctypes.POINTER(_HalaLinearReg)],
        None,
    )
    _autodiff_set_signature(
        lib,
        "hala_logistic_reg_destroy",
        [_ctypes.POINTER(_HalaLogisticReg)],
        None,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_linear_reg_fit",
        [
            _ctypes.POINTER(_HalaArray),
            _ctypes.POINTER(_HalaArray),
            _ctypes.POINTER(_HalaTrainConfig),
            _ctypes.POINTER(_HalaMlAutodiffLinearRegressionFitReport),
        ],
        _ctypes.POINTER(_HalaLinearReg),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_linear_regression_fit_report_release",
        [_ctypes.POINTER(_HalaMlAutodiffLinearRegressionFitReport)],
        None,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_binary_logistic_reg_fit",
        [
            _ctypes.POINTER(_HalaArray),
            _ctypes.POINTER(_HalaArray),
            _ctypes.POINTER(_HalaTrainConfig),
            _ctypes.POINTER(_HalaMlAutodiffBinaryLogisticRegressionFitReport),
        ],
        _ctypes.POINTER(_HalaLogisticReg),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_binary_logistic_regression_fit_report_release",
        [_ctypes.POINTER(_HalaMlAutodiffBinaryLogisticRegressionFitReport)],
        None,
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_multiclass_logistic_reg_fit",
        [
            _ctypes.POINTER(_HalaArray),
            _ctypes.POINTER(_HalaArray),
            _ctypes.c_int32,
            _ctypes.POINTER(_HalaTrainConfig),
            _ctypes.POINTER(_HalaMlAutodiffMulticlassLogisticRegressionFitReport),
        ],
        _ctypes.POINTER(_HalaLogisticReg),
    )
    _autodiff_set_signature(
        lib,
        "hala_ml_autodiff_multiclass_logistic_regression_fit_report_release",
        [_ctypes.POINTER(_HalaMlAutodiffMulticlassLogisticRegressionFitReport)],
        None,
    )
    _AUTODIFF_CTYPES_SIGNATURES_READY = True


def _autodiff_native_library() -> Any | None:
    lib = get_c_library()
    if lib is None:
        return None
    if getattr(lib, "hala_ml_autodiff_tensor_from_array", None) is None:
        return None
    _autodiff_setup_native_signatures(lib)
    _autodiff_install_native_find_compatibility(lib)
    return lib


def _autodiff_decode_text(value: Any) -> str:
    if value is None:
        return ""
    if isinstance(value, str):
        return value
    if isinstance(value, bytes):
        return value.split(b"\x00", 1)[0].decode("utf-8", errors="replace")
    raw = bytes(value)
    return raw.split(b"\x00", 1)[0].decode("utf-8", errors="replace")


def _autodiff_status_name(status: int, *, lib: Any | None = None) -> str:
    if lib is None:
        lib = _autodiff_native_library()
    if lib is not None and getattr(lib, "hala_status_name", None) is not None:
        name = lib.hala_status_name(int(status))
        if name:
            return _autodiff_decode_text(name)
    if int(status) == 0:
        return "HALA_OK"
    return f"status_{int(status)}"


def _autodiff_last_error_message(lib: Any | None) -> str:
    if lib is None or getattr(lib, "hala_context_get_error", None) is None:
        return ""
    error_handle = lib.hala_context_get_error()
    if not error_handle:
        return ""
    return _autodiff_decode_text(error_handle.contents.message)


def _autodiff_clear_error(lib: Any | None) -> None:
    if lib is None or getattr(lib, "hala_context_clear_error", None) is None:
        return
    lib.hala_context_clear_error()


def _autodiff_raise_native_error(
    message: str,
    *,
    status: int | None = None,
    lib: Any | None = None,
) -> None:
    details = _autodiff_last_error_message(lib)
    if status is None:
        status_label = "native failure"
    else:
        status_label = _autodiff_status_name(status, lib=lib)
    if details:
        raise RuntimeError(f"{message}: {status_label}: {details}")
    raise RuntimeError(f"{message}: {status_label}")


def _autodiff_to_array(value: Any) -> np.ndarray:
    array_value = np.asarray(value, dtype=np.float64)
    if array_value.ndim == 0:
        array_value = array_value.reshape(1)
    return np.ascontiguousarray(array_value, dtype=np.float64)


def _autodiff_hala_array_from_numpy(
    lib: Any,
    value: Any,
) -> tuple[_ctypes.POINTER(_HalaArray) | None, np.ndarray]:
    array_value = _autodiff_to_array(value)
    shape = (_ctypes.c_int64 * max(array_value.ndim, 1))(
        *([int(dim) for dim in array_value.shape] or [0])
    )
    handle = lib.hala_array_from_data(
        array_value.ctypes.data_as(_ctypes.c_void_p),
        _ctypes.c_int32(array_value.ndim),
        shape,
        _ctypes.c_int32(_HALA_F64),
    )
    return handle, array_value


def _autodiff_hala_array_to_numpy(handle: _ctypes.POINTER(_HalaArray) | None) -> np.ndarray | None:
    if not handle:
        return None
    array_value = handle.contents
    shape = tuple(int(array_value.shape[index]) for index in range(int(array_value.ndim)))
    count = max(int(array_value.size), 1)
    data_ptr = _ctypes.cast(array_value.data, _ctypes.POINTER(_ctypes.c_double))
    flat = np.ctypeslib.as_array(data_ptr, shape=(count,))
    copied = flat[: int(array_value.size)].copy()
    return copied.reshape(shape)


def _autodiff_hala_array_decref(lib: Any, handle: _ctypes.POINTER(_HalaArray) | None) -> None:
    if lib is None or not handle:
        return
    lib.hala_array_decref(handle)


def _autodiff_l2_norm(value: np.ndarray | None) -> float:
    if value is None or value.size == 0:
        return 0.0
    return float(np.sqrt(np.sum(np.square(np.asarray(value, dtype=np.float64)))))


def _autodiff_max_abs(value: np.ndarray | None) -> float:
    if value is None or value.size == 0:
        return 0.0
    return float(np.max(np.abs(np.asarray(value, dtype=np.float64))))


def _autodiff_train_config_bool(value: Any, field_name: str) -> bool:
    if isinstance(value, (bool, np.bool_)):
        return bool(value)
    if isinstance(value, (int, np.integer)) and int(value) in (0, 1):
        return bool(int(value))
    raise TypeError(f"{field_name} must be a boolean")


def _autodiff_linear_regression_input_matrix(
    value: Any,
    expected_features: int | None = None,
) -> np.ndarray:
    array_value = np.asarray(value, dtype=np.float64)
    if array_value.ndim == 0:
        array_value = array_value.reshape(1, 1)
    elif array_value.ndim == 1:
        if expected_features is None or expected_features == 1:
            array_value = array_value.reshape(-1, 1)
        elif array_value.size == expected_features:
            array_value = array_value.reshape(1, expected_features)
        else:
            raise ValueError(
                "one-dimensional linear-regression input must describe either a single-feature batch "
                "or one sample with the expected feature count"
            )
    elif array_value.ndim != 2:
        raise ValueError("linear-regression input must be one- or two-dimensional")
    if expected_features is not None and array_value.shape[1] != expected_features:
        raise ValueError(
            f"linear-regression feature mismatch: expected {expected_features}, got {array_value.shape[1]}"
        )
    return np.ascontiguousarray(array_value, dtype=np.float64)


def _autodiff_linear_regression_training_arrays(
    X: Any,
    y: Any,
) -> tuple[np.ndarray, np.ndarray]:
    features = _autodiff_linear_regression_input_matrix(X)
    targets = np.asarray(y, dtype=np.float64)
    if targets.ndim == 0:
        targets = targets.reshape(1)
    elif targets.ndim == 2 and targets.shape[1] == 1:
        targets = targets.reshape(-1)
    elif targets.ndim != 1:
        raise ValueError("linear-regression targets must be one-dimensional or a column tensor")
    targets = np.ascontiguousarray(targets, dtype=np.float64)
    if features.shape[0] != targets.shape[0]:
        raise ValueError(
            f"linear-regression sample mismatch: X has {features.shape[0]} rows but y has {targets.shape[0]} entries"
        )
    if features.shape[0] <= 0 or features.shape[1] <= 0:
        raise ValueError("linear-regression training arrays must be non-empty")
    return features, targets


def _autodiff_linear_regression_config(
    config: AutodiffLinearRegressionTrainConfig | Mapping[str, Any] | None,
) -> AutodiffLinearRegressionTrainConfig:
    if config is None:
        normalized = AutodiffLinearRegressionTrainConfig()
    elif isinstance(config, AutodiffLinearRegressionTrainConfig):
        normalized = config
    elif isinstance(config, Mapping):
        normalized = AutodiffLinearRegressionTrainConfig(
            **_normalize_train_config_mapping(config, AutodiffLinearRegressionTrainConfig)
        )
    else:
        raise TypeError(
            "config must be None, a mapping, or AutodiffLinearRegressionTrainConfig"
        )

    if float(normalized.learning_rate) <= 0.0:
        raise ValueError("learning_rate must be positive")
    if int(normalized.max_iterations) <= 0:
        raise ValueError("max_iterations must be positive")
    if float(normalized.tolerance) < 0.0:
        raise ValueError("tolerance must be non-negative")
    if float(normalized.reg_lambda) < 0.0:
        raise ValueError("reg_lambda must be non-negative")
    if int(normalized.batch_size) < 0:
        raise ValueError("batch_size must be non-negative")
    if int(normalized.random_seed) < 0:
        raise ValueError("random_seed must be non-negative")
    return AutodiffLinearRegressionTrainConfig(
        learning_rate=float(normalized.learning_rate),
        max_iterations=int(normalized.max_iterations),
        tolerance=float(normalized.tolerance),
        reg_lambda=float(normalized.reg_lambda),
        batch_size=int(normalized.batch_size),
        random_seed=int(normalized.random_seed),
        fit_intercept=_autodiff_train_config_bool(normalized.fit_intercept, "fit_intercept"),
    )


def _autodiff_binary_logistic_regression_training_arrays(
    X: Any,
    y: Any,
) -> tuple[np.ndarray, np.ndarray]:
    features = _autodiff_linear_regression_input_matrix(X)
    targets = np.asarray(y, dtype=np.float64)
    if targets.ndim == 0:
        targets = targets.reshape(1)
    elif targets.ndim == 2 and targets.shape[1] == 1:
        targets = targets.reshape(-1)
    elif targets.ndim != 1:
        raise ValueError("binary logistic targets must be one-dimensional or a column tensor")
    targets = np.ascontiguousarray(targets, dtype=np.float64)
    if features.shape[0] != targets.shape[0]:
        raise ValueError(
            "binary logistic sample mismatch: "
            f"X has {features.shape[0]} rows but y has {targets.shape[0]} entries"
        )
    if features.shape[0] <= 0 or features.shape[1] <= 0:
        raise ValueError("binary logistic training arrays must be non-empty")
    target_mask = np.isclose(targets, 0.0) | np.isclose(targets, 1.0)
    if not np.all(target_mask):
        raise ValueError("binary logistic targets must contain only 0 or 1 values")
    targets = np.where(np.isclose(targets, 1.0), 1.0, 0.0).astype(np.float64, copy=False)
    return features, np.ascontiguousarray(targets, dtype=np.float64)


def _autodiff_binary_logistic_regression_config(
    config: AutodiffBinaryLogisticRegressionTrainConfig | Mapping[str, Any] | None,
) -> AutodiffBinaryLogisticRegressionTrainConfig:
    if config is None:
        normalized = AutodiffBinaryLogisticRegressionTrainConfig()
    elif isinstance(config, AutodiffBinaryLogisticRegressionTrainConfig):
        normalized = config
    elif isinstance(config, Mapping):
        normalized = AutodiffBinaryLogisticRegressionTrainConfig(
            **_normalize_train_config_mapping(
                config,
                AutodiffBinaryLogisticRegressionTrainConfig,
            )
        )
    else:
        raise TypeError(
            "config must be None, a mapping, or AutodiffBinaryLogisticRegressionTrainConfig"
        )

    if float(normalized.learning_rate) <= 0.0:
        raise ValueError("learning_rate must be positive")
    if int(normalized.max_iterations) <= 0:
        raise ValueError("max_iterations must be positive")
    if float(normalized.tolerance) < 0.0:
        raise ValueError("tolerance must be non-negative")
    if float(normalized.reg_lambda) < 0.0:
        raise ValueError("reg_lambda must be non-negative")
    if int(normalized.batch_size) < 0:
        raise ValueError("batch_size must be non-negative")
    if int(normalized.random_seed) < 0:
        raise ValueError("random_seed must be non-negative")
    return AutodiffBinaryLogisticRegressionTrainConfig(
        learning_rate=float(normalized.learning_rate),
        max_iterations=int(normalized.max_iterations),
        tolerance=float(normalized.tolerance),
        reg_lambda=float(normalized.reg_lambda),
        batch_size=int(normalized.batch_size),
        random_seed=int(normalized.random_seed),
        fit_intercept=_autodiff_train_config_bool(normalized.fit_intercept, "fit_intercept"),
    )


def _autodiff_multiclass_logistic_regression_training_arrays(
    X: Any,
    y: Any,
    n_classes: int,
) -> tuple[np.ndarray, np.ndarray]:
    features = _autodiff_linear_regression_input_matrix(X)
    targets = np.asarray(y, dtype=np.float64)
    class_count = int(n_classes)
    if class_count < 3:
        raise ValueError("n_classes must be at least 3 for multiclass logistic autodiff training")
    if targets.ndim == 0:
        targets = targets.reshape(1)
    elif targets.ndim == 2 and targets.shape[1] == 1:
        targets = targets.reshape(-1)
    elif targets.ndim != 1:
        raise ValueError("multiclass logistic targets must be one-dimensional or a column tensor")
    targets = np.ascontiguousarray(targets, dtype=np.float64)
    if features.shape[0] != targets.shape[0]:
        raise ValueError(
            "multiclass logistic sample mismatch: "
            f"X has {features.shape[0]} rows but y has {targets.shape[0]} entries"
        )
    if features.shape[0] <= 0 or features.shape[1] <= 0:
        raise ValueError("multiclass logistic training arrays must be non-empty")
    if not np.all(np.isfinite(targets)):
        raise ValueError("multiclass logistic targets must be finite class ids")
    rounded = np.rint(targets)
    if np.any(np.abs(targets - rounded) > 1.0e-9):
        raise ValueError("multiclass logistic targets must be integer class ids")
    if np.any(rounded < 0.0) or np.any(rounded >= float(class_count)):
        raise ValueError("multiclass logistic targets must be in the half-open interval [0, n_classes)")
    return features, np.ascontiguousarray(rounded.astype(np.float64, copy=False), dtype=np.float64)


def _autodiff_multiclass_logistic_regression_config(
    config: AutodiffMulticlassLogisticRegressionTrainConfig | Mapping[str, Any] | None,
) -> AutodiffMulticlassLogisticRegressionTrainConfig:
    if config is None:
        normalized = AutodiffMulticlassLogisticRegressionTrainConfig()
    elif isinstance(config, AutodiffMulticlassLogisticRegressionTrainConfig):
        normalized = config
    elif isinstance(config, Mapping):
        normalized = AutodiffMulticlassLogisticRegressionTrainConfig(
            **_normalize_train_config_mapping(
                config,
                AutodiffMulticlassLogisticRegressionTrainConfig,
            )
        )
    else:
        raise TypeError(
            "config must be None, a mapping, or AutodiffMulticlassLogisticRegressionTrainConfig"
        )

    if float(normalized.learning_rate) <= 0.0:
        raise ValueError("learning_rate must be positive")
    if int(normalized.max_iterations) <= 0:
        raise ValueError("max_iterations must be positive")
    if float(normalized.tolerance) < 0.0:
        raise ValueError("tolerance must be non-negative")
    if float(normalized.reg_lambda) < 0.0:
        raise ValueError("reg_lambda must be non-negative")
    if int(normalized.batch_size) < 0:
        raise ValueError("batch_size must be non-negative")
    if int(normalized.random_seed) < 0:
        raise ValueError("random_seed must be non-negative")
    return AutodiffMulticlassLogisticRegressionTrainConfig(
        learning_rate=float(normalized.learning_rate),
        max_iterations=int(normalized.max_iterations),
        tolerance=float(normalized.tolerance),
        reg_lambda=float(normalized.reg_lambda),
        batch_size=int(normalized.batch_size),
        random_seed=int(normalized.random_seed),
        fit_intercept=_autodiff_train_config_bool(normalized.fit_intercept, "fit_intercept"),
    )


def _autodiff_linear_regression_mse(
    X: np.ndarray,
    y: np.ndarray,
    coef: np.ndarray,
    intercept: float,
) -> float:
    predictions = X @ np.asarray(coef, dtype=np.float64) + float(intercept)
    residual = predictions - y
    return float(np.mean(np.square(residual)))


def _autodiff_linear_regression_metrics(
    X: np.ndarray,
    y: np.ndarray,
    coef: np.ndarray,
    intercept: float,
) -> tuple[np.ndarray, float, float]:
    predictions = np.ascontiguousarray(
        X @ np.asarray(coef, dtype=np.float64) + float(intercept),
        dtype=np.float64,
    )
    residual = y - predictions
    ss_res = float(np.sum(np.square(residual)))
    ss_tot = float(np.sum(np.square(y - np.mean(y))))
    mse = ss_res / float(y.shape[0])
    r_squared = 0.0 if ss_tot <= 1.0e-15 else 1.0 - ss_res / ss_tot
    return predictions, mse, r_squared


def _autodiff_binary_logistic_regression_logits(
    X: np.ndarray,
    coef: np.ndarray,
    intercept: float,
) -> np.ndarray:
    return np.ascontiguousarray(
        X @ np.asarray(coef, dtype=np.float64) + float(intercept),
        dtype=np.float64,
    )


def _autodiff_binary_logistic_regression_probabilities(
    X: np.ndarray,
    coef: np.ndarray,
    intercept: float,
) -> np.ndarray:
    logits = _autodiff_binary_logistic_regression_logits(X, coef, intercept)
    probabilities = 1.0 / (1.0 + np.exp(-np.clip(logits, -500.0, 500.0)))
    return np.ascontiguousarray(probabilities, dtype=np.float64)


def _autodiff_binary_logistic_regression_loss(
    X: np.ndarray,
    y: np.ndarray,
    coef: np.ndarray,
    intercept: float,
) -> float:
    probabilities = np.clip(
        _autodiff_binary_logistic_regression_probabilities(X, coef, intercept),
        1.0e-12,
        1.0 - 1.0e-12,
    )
    return float(
        -np.mean(y * np.log(probabilities) + (1.0 - y) * np.log(1.0 - probabilities))
    )


def _autodiff_binary_logistic_regression_accuracy(
    X: np.ndarray,
    y: np.ndarray,
    coef: np.ndarray,
    intercept: float,
) -> float:
    predictions = _autodiff_binary_logistic_regression_probabilities(X, coef, intercept) >= 0.5
    return float(np.mean(predictions == (y >= 0.5)))


def _autodiff_multiclass_logistic_regression_logits(
    X: np.ndarray,
    coef: np.ndarray,
    intercept: np.ndarray,
) -> np.ndarray:
    coef_array = np.asarray(coef, dtype=np.float64)
    intercept_array = np.asarray(intercept, dtype=np.float64).reshape(1, -1)
    return np.ascontiguousarray(
        X @ coef_array.T + intercept_array,
        dtype=np.float64,
    )


def _autodiff_multiclass_logistic_regression_probabilities(
    X: np.ndarray,
    coef: np.ndarray,
    intercept: np.ndarray,
) -> np.ndarray:
    logits = _autodiff_multiclass_logistic_regression_logits(X, coef, intercept)
    shifted = logits - np.max(logits, axis=1, keepdims=True)
    exp_logits = np.exp(np.clip(shifted, -500.0, 0.0))
    probabilities = exp_logits / np.sum(exp_logits, axis=1, keepdims=True)
    return np.ascontiguousarray(probabilities, dtype=np.float64)


def _autodiff_multiclass_logistic_regression_loss(
    X: np.ndarray,
    y: np.ndarray,
    coef: np.ndarray,
    intercept: np.ndarray,
) -> float:
    probabilities = np.clip(
        _autodiff_multiclass_logistic_regression_probabilities(X, coef, intercept),
        1.0e-12,
        1.0,
    )
    class_indices = y.astype(np.int64, copy=False)
    return float(
        -np.mean(np.log(probabilities[np.arange(class_indices.shape[0]), class_indices]))
    )


def _autodiff_multiclass_logistic_regression_accuracy(
    X: np.ndarray,
    y: np.ndarray,
    coef: np.ndarray,
    intercept: np.ndarray,
) -> float:
    predictions = np.argmax(
        _autodiff_multiclass_logistic_regression_probabilities(X, coef, intercept),
        axis=1,
    )
    return float(np.mean(predictions == y.astype(np.int64, copy=False)))


def _autodiff_decode_native_text_sequence(values: Any, count: int) -> Tuple[str, ...]:
    item_count = int(count)
    if item_count < 0:
        raise RuntimeError("native autodiff contract reported a negative sequence length")
    return tuple(_autodiff_decode_text(values[index]) for index in range(item_count))


def _autodiff_decode_native_commitment(value: int) -> AutodiffCommitmentLevel:
    commitment = int(value)
    if commitment == 0:
        return AutodiffCommitmentLevel.PUBLIC_MAINLINE
    if commitment == 1:
        return AutodiffCommitmentLevel.INTERNAL_VALIDATION
    raise RuntimeError(f"native autodiff contract reported an unknown commitment: {commitment}")


def _autodiff_decode_native_gate_dimension(value: int) -> AutodiffGateDimension:
    dimension = int(value)
    if dimension == 0:
        return AutodiffGateDimension.FUNCTIONAL_COMPLETENESS
    if dimension == 1:
        return AutodiffGateDimension.NUMERICAL_STABILITY
    if dimension == 2:
        return AutodiffGateDimension.PERFORMANCE_CEILING
    raise RuntimeError(f"native autodiff contract reported an unknown gate dimension: {dimension}")


def _autodiff_decode_native_stage(value: int) -> AutodiffStage:
    stage = int(value)
    if stage == 0:
        return AutodiffStage.FOUNDATION_FROZEN
    if stage == 1:
        return AutodiffStage.FIRST_USABLE
    if stage == 2:
        return AutodiffStage.CROSS_MODULE
    if stage == 3:
        return AutodiffStage.PERFORMANCE_CLOSURE
    raise RuntimeError(f"native autodiff contract reported an unknown stage: {stage}")


def _autodiff_decode_native_capability_contract(
    value: _HalaMlAutodiffCapabilityContract,
) -> AutodiffCapabilityContract:
    return AutodiffCapabilityContract(
        capability_id=_autodiff_decode_text(value.capability_id),
        commitment=_autodiff_decode_native_commitment(value.commitment),
        promotion_stage=_autodiff_decode_native_stage(value.promotion_stage),
        promotion_rule=_autodiff_decode_text(value.promotion_rule),
        workflows=_autodiff_decode_native_text_sequence(
            value.workflows,
            value.workflow_count,
        ),
    )


def _autodiff_decode_native_formal_object_contract(
    value: _HalaMlAutodiffFormalObjectContract,
) -> AutodiffFormalObject:
    return AutodiffFormalObject(
        object_id=_autodiff_decode_text(value.object_id),
        display_name=_autodiff_decode_text(value.display_name),
        asset_path=_autodiff_decode_text(value.asset_path),
        commitment=_autodiff_decode_native_commitment(value.commitment),
        required_by_workflows=_autodiff_decode_native_text_sequence(
            value.required_by_workflows,
            value.required_by_workflow_count,
        ),
        integration_targets=_autodiff_decode_native_text_sequence(
            value.integration_targets,
            value.integration_target_count,
        ),
    )


def _autodiff_decode_native_workflow_contract(
    value: _HalaMlAutodiffWorkflowContract,
) -> AutodiffWorkflowContract:
    return AutodiffWorkflowContract(
        workflow_id=_autodiff_decode_text(value.workflow_id),
        display_name=_autodiff_decode_text(value.display_name),
        required_objects=_autodiff_decode_native_text_sequence(
            value.required_objects,
            value.required_object_count,
        ),
        outputs=_autodiff_decode_native_text_sequence(
            value.outputs,
            value.output_count,
        ),
        commitment=_autodiff_decode_native_commitment(value.commitment),
        runtime_alignment=_autodiff_decode_text(value.runtime_alignment),
        reference_profile=_autodiff_decode_text(value.reference_profile),
    )


def _autodiff_decode_native_acceptance_gate(
    value: _HalaMlAutodiffAcceptanceGate,
) -> AutodiffAcceptanceGate:
    return AutodiffAcceptanceGate(
        gate_id=_autodiff_decode_text(value.gate_id),
        dimension=_autodiff_decode_native_gate_dimension(value.dimension),
        metric_id=_autodiff_decode_text(value.metric_id),
        comparator=_autodiff_decode_text(value.comparator),
        threshold=float(value.threshold),
        unit=_autodiff_decode_text(value.unit),
        evidence_assets=_autodiff_decode_native_text_sequence(
            value.evidence_assets,
            value.evidence_asset_count,
        ),
    )


def _autodiff_decode_native_shared_foundation_alignment(
    value: _HalaMlAutodiffSharedFoundationAlignment,
) -> tuple[str, str]:
    return (
        _autodiff_decode_text(value.alignment_key),
        _autodiff_decode_text(value.alignment_summary),
    )


def _autodiff_decode_native_acceptance_case(
    value: _HalaMlAutodiffAcceptanceCase,
) -> AutodiffAcceptanceCase:
    return AutodiffAcceptanceCase(
        case_id=_autodiff_decode_text(value.case_id),
        scenario=_autodiff_decode_text(value.scenario),
        workflow_id=_autodiff_decode_text(value.workflow_id),
        asset_path=_autodiff_decode_text(value.asset_path),
        required_objects=_autodiff_decode_native_text_sequence(
            value.required_objects,
            value.required_object_count,
        ),
        max_relative_error=float(value.max_relative_error),
        max_absolute_error=float(value.max_absolute_error),
        reference_profile=_autodiff_decode_text(value.reference_profile),
        documentation_asset=_autodiff_decode_text(value.documentation_asset),
        public_sample=bool(value.public_sample),
    )


def _autodiff_decode_native_shared_foundation_reuse_point(
    value: _HalaMlAutodiffSharedFoundationReusePoint,
) -> AutodiffSharedFoundationReusePoint:
    return AutodiffSharedFoundationReusePoint(
        reuse_id=_autodiff_decode_text(value.reuse_id),
        shared_foundation=_autodiff_decode_text(value.shared_foundation),
        scope=_autodiff_decode_text(value.scope),
        writeback_target=_autodiff_decode_text(value.writeback_target),
        evidence_assets=_autodiff_decode_native_text_sequence(
            value.evidence_assets,
            value.evidence_asset_count,
        ),
    )


def _autodiff_decode_native_relationship_contract(
    value: _HalaMlAutodiffRelationshipContract,
) -> AutodiffRelationshipContract:
    return AutodiffRelationshipContract(
        relation_id=_autodiff_decode_text(value.relation_id),
        counterpart=_autodiff_decode_text(value.counterpart),
        relation_kind=_autodiff_decode_text(value.relation_kind),
        scope=_autodiff_decode_text(value.scope),
        commitment=_autodiff_decode_native_commitment(value.commitment),
        evidence_assets=_autodiff_decode_native_text_sequence(
            value.evidence_assets,
            value.evidence_asset_count,
        ),
    )


def _autodiff_decode_native_role_contract(
    value: _HalaMlAutodiffRoleContract,
) -> AutodiffRoleContract:
    return AutodiffRoleContract(
        role_id=_autodiff_decode_text(value.role_id),
        display_name=_autodiff_decode_text(value.display_name),
        productivity_goal=_autodiff_decode_text(value.productivity_goal),
        supported_workflows=_autodiff_decode_native_text_sequence(
            value.supported_workflows,
            value.supported_workflow_count,
        ),
        required_objects=_autodiff_decode_native_text_sequence(
            value.required_objects,
            value.required_object_count,
        ),
        abstraction_boundary=_autodiff_decode_text(value.abstraction_boundary),
    )


def _autodiff_decode_native_promotion_rule(
    value: _HalaMlAutodiffPromotionRule,
) -> AutodiffPromotionRule:
    return AutodiffPromotionRule(
        rule_id=_autodiff_decode_text(value.rule_id),
        capability_id=_autodiff_decode_text(value.capability_id),
        current_stage=_autodiff_decode_native_stage(value.current_stage),
        next_stage=_autodiff_decode_native_stage(value.next_stage),
        promotion_rule=_autodiff_decode_text(value.promotion_rule),
        evidence_assets=_autodiff_decode_native_text_sequence(
            value.evidence_assets,
            value.evidence_asset_count,
        ),
    )


def _autodiff_decode_native_asset_pack(
    value: _HalaMlAutodiffAssetPack,
) -> AutodiffAssetPack:
    return AutodiffAssetPack(
        pack_id=_autodiff_decode_text(value.pack_id),
        asset_root=_autodiff_decode_text(value.asset_root),
        formal_objects=_autodiff_decode_native_text_sequence(
            value.formal_objects,
            value.formal_object_count,
        ),
        commitment=_autodiff_decode_native_commitment(value.commitment),
        integration_targets=_autodiff_decode_native_text_sequence(
            value.integration_targets,
            value.integration_target_count,
        ),
    )


def _autodiff_decode_native_template_asset(
    value: _HalaMlAutodiffTemplateAsset,
) -> AutodiffTemplateAsset:
    return AutodiffTemplateAsset(
        template_id=_autodiff_decode_text(value.template_id),
        scenario=_autodiff_decode_text(value.scenario),
        workflow_id=_autodiff_decode_text(value.workflow_id),
        asset_path=_autodiff_decode_text(value.asset_path),
        commitment=_autodiff_decode_native_commitment(value.commitment),
        reference_profile=_autodiff_decode_text(value.reference_profile),
        documentation_asset=_autodiff_decode_text(value.documentation_asset),
    )


def _autodiff_decode_native_external_bridge_plan(
    value: _HalaMlAutodiffExternalBridgePlan,
) -> AutodiffExternalBridgePlan:
    return AutodiffExternalBridgePlan(
        bridge_id=_autodiff_decode_text(value.bridge_id),
        enabled_by_default=bool(value.enabled_by_default),
        temporary_scope=_autodiff_decode_native_text_sequence(
            value.temporary_scope,
            value.temporary_scope_count,
        ),
        replacement_stage=_autodiff_decode_native_stage(value.replacement_stage),
        exit_conditions=_autodiff_decode_native_text_sequence(
            value.exit_conditions,
            value.exit_condition_count,
        ),
        reference_projects=_autodiff_decode_native_text_sequence(
            value.reference_projects,
            value.reference_project_count,
        ),
    )


def _autodiff_decode_native_hardware_lane_promotion(
    value: _HalaMlAutodiffHardwareLanePromotion,
) -> AutodiffHardwareLanePromotion:
    return AutodiffHardwareLanePromotion(
        lane_id=_autodiff_decode_text(value.lane_id),
        commitment=_autodiff_decode_native_commitment(value.commitment),
        current_stage=_autodiff_decode_native_stage(value.current_stage),
        target_stage=_autodiff_decode_native_stage(value.target_stage),
        default_status=_autodiff_decode_text(value.default_status),
        user_visible_metric=_autodiff_decode_text(value.user_visible_metric),
        promotion_rule=_autodiff_decode_text(value.promotion_rule),
        evidence_assets=_autodiff_decode_native_text_sequence(
            value.evidence_assets,
            value.evidence_asset_count,
        ),
    )


def _autodiff_decode_native_integration_entry(
    value: _HalaMlAutodiffIntegrationEntry,
) -> AutodiffIntegrationEntry:
    return AutodiffIntegrationEntry(
        entry_id=_autodiff_decode_text(value.entry_id),
        target_system=_autodiff_decode_text(value.target_system),
        primary_object_id=_autodiff_decode_text(value.primary_object_id),
        asset_path=_autodiff_decode_text(value.asset_path),
    )


def _autodiff_decode_native_gradient_object(
    value: _HalaMlAutodiffGradientObject,
) -> AutodiffGradientObject:
    shape = tuple(int(value.tensor_shape[index]) for index in range(int(value.tensor_ndim)))
    return AutodiffGradientObject(
        parameter_name=_autodiff_decode_text(value.parameter_name),
        tensor_shape=shape,
        l2_norm=float(value.l2_norm),
        max_abs=float(value.max_abs),
    )


def _autodiff_decode_native_backpropagation_trace(
    value: _HalaMlAutodiffBackpropagationTrace,
) -> AutodiffBackpropagationTrace:
    count = max(0, min(int(value.operation_count), _HALA_ML_AUTODIFF_MAX_TRACE_NODES))
    operations = []
    preview = []
    for index in range(count):
        operation_name = _autodiff_decode_text(value.operation_names[index])
        if not operation_name:
            opcode = int(value.op_codes[index])
            if 0 <= opcode < len(_HALA_ML_AUTODIFF_OP_NAMES):
                operation_name = _HALA_ML_AUTODIFF_OP_NAMES[opcode]
            else:
                operation_name = f"op_{opcode}"
        operations.append(operation_name)
        preview.append(float(value.gradient_l2[index]))
    return AutodiffBackpropagationTrace(
        graph_id=_autodiff_decode_text(value.graph_id),
        visit_count=int(value.visit_count),
        max_depth=int(value.max_depth),
        operations=tuple(operations),
        gradient_norm_preview=tuple(preview),
        workspace_targets=_autodiff_decode_native_text_sequence(
            value.integration_targets,
            value.integration_target_count,
        ),
    )


def _autodiff_decode_native_derivative_consistency_report(
    value: _HalaMlAutodiffDerivativeConsistencyReport,
) -> AutodiffDerivativeConsistencyReport:
    return AutodiffDerivativeConsistencyReport(
        graph_id=_autodiff_decode_text(value.graph_id),
        checked_entries=int(value.checked_entries),
        failed_entries=int(value.failed_entries),
        tolerance_abs=float(value.tolerance_abs),
        tolerance_rel=float(value.tolerance_rel),
        max_abs_error=float(value.max_abs_error),
        max_rel_error=float(value.max_rel_error),
        passed=bool(value.passed),
        workspace_targets=_autodiff_decode_native_text_sequence(
            value.integration_targets,
            value.integration_target_count,
        ),
    )


def _autodiff_decode_native_computation_graph_snapshot(
    value: _HalaMlAutodiffComputationGraphSnapshot,
) -> AutodiffComputationGraphSnapshot:
    histogram = {
        name: int(value.op_histogram[index])
        for index, name in enumerate(_HALA_ML_AUTODIFF_OP_NAMES)
        if int(value.op_histogram[index]) > 0
    }
    return AutodiffComputationGraphSnapshot(
        graph_id=_autodiff_decode_text(value.graph_id),
        node_count=int(value.node_count),
        edge_count=int(value.edge_count),
        leaf_count=int(value.leaf_count),
        max_depth=int(value.max_depth),
        op_histogram=histogram,
    )


def _autodiff_encode_native_acceptance_sample(
    sample: AutodiffAcceptanceSamplePacket,
) -> _HalaMlAutodiffAcceptanceSample:
    if len(sample.diagnostics) > _HALA_ML_AUTODIFF_MAX_DIAGNOSTICS:
        raise ValueError("native autodiff acceptance sample exceeded the diagnostic limit")

    native_sample = _HalaMlAutodiffAcceptanceSample()
    native_sample.schema_version = int(sample.schema_version)
    native_sample.version_tag = sample.version_tag.encode("utf-8")
    native_sample.sample_id = sample.sample_id.encode("utf-8")
    native_sample.scenario = sample.scenario.encode("utf-8")
    native_sample.workflow_id = sample.workflow_id.encode("utf-8")
    native_sample.reference_profile = sample.reference_profile.encode("utf-8")
    native_sample.public_sample = bool(sample.public)
    native_sample.asset_path = sample.asset_path.encode("utf-8")
    native_sample.documentation_asset = sample.documentation_asset.encode("utf-8")
    native_sample.diagnostic_count = len(sample.diagnostics)
    native_sample.status = 0

    derivative_report = sample.derivative_consistency_report
    native_report = native_sample.derivative_consistency_report
    native_report.schema_version = int(derivative_report.schema_version)
    native_report.version_tag = derivative_report.version_tag.encode("utf-8")
    native_report.asset_path = derivative_report.asset_path.encode("utf-8")
    native_report.graph_id = derivative_report.graph_id.encode("utf-8")
    native_report.checked_entries = int(derivative_report.checked_entries)
    native_report.failed_entries = int(derivative_report.failed_entries)
    native_report.tolerance_abs = float(derivative_report.tolerance_abs)
    native_report.tolerance_rel = float(derivative_report.tolerance_rel)
    native_report.max_abs_error = float(derivative_report.max_abs_error)
    native_report.max_rel_error = float(derivative_report.max_rel_error)
    native_report.passed = bool(derivative_report.passed)

    for index, diagnostic in enumerate(sample.diagnostics):
        native_sample.diagnostics[index].value = diagnostic.code.encode("utf-8")

    return native_sample


def _autodiff_contract_values_match(expected: Any, actual: Any) -> bool:
    if isinstance(expected, float) or isinstance(actual, float):
        return math.isclose(
            float(expected),
            float(actual),
            rel_tol=1.0e-9,
            abs_tol=1.0e-15,
        )
    if is_dataclass(expected) and is_dataclass(actual):
        return all(
            _autodiff_contract_values_match(
                getattr(expected, field.name),
                getattr(actual, field.name),
            )
            for field in fields(expected)
        )
    if isinstance(expected, Mapping) and isinstance(actual, Mapping):
        return set(expected.keys()) == set(actual.keys()) and all(
            _autodiff_contract_values_match(expected[key], actual[key])
            for key in expected
        )
    if isinstance(expected, (tuple, list)) and isinstance(actual, (tuple, list)):
        return len(expected) == len(actual) and all(
            _autodiff_contract_values_match(lhs, rhs)
            for lhs, rhs in zip(expected, actual)
        )
    return expected == actual


def _autodiff_decode_native_acceptance_sample(
    value: _HalaMlAutodiffAcceptanceSample,
    *,
    fallback_sample: AutodiffAcceptanceSamplePacket,
) -> AutodiffAcceptanceSamplePacket:
    diagnostic_count = int(value.diagnostic_count)
    if diagnostic_count < 0 or diagnostic_count > _HALA_ML_AUTODIFF_MAX_DIAGNOSTICS:
        raise RuntimeError(
            "native autodiff acceptance sample reported an invalid diagnostic count"
        )

    native_diagnostic_codes = tuple(
        _autodiff_decode_text(value.diagnostics[index]) for index in range(diagnostic_count)
    )
    fallback_diagnostic_codes = tuple(record.code for record in fallback_sample.diagnostics)
    if native_diagnostic_codes != fallback_diagnostic_codes:
        raise RuntimeError("native autodiff acceptance sample diagnostics drifted")

    decoded_sample = AutodiffAcceptanceSamplePacket(
        sample_id=_autodiff_decode_text(value.sample_id),
        scenario=_autodiff_decode_text(value.scenario),
        workflow_id=_autodiff_decode_text(value.workflow_id),
        reference_profile=_autodiff_decode_text(value.reference_profile),
        public=bool(value.public_sample),
        gradient_object=_autodiff_decode_native_gradient_object(value.gradient_object),
        backpropagation_trace=_autodiff_decode_native_backpropagation_trace(
            value.backpropagation_trace
        ),
        derivative_consistency_report=_autodiff_decode_native_derivative_consistency_report(
            value.derivative_consistency_report
        ),
        computation_graph_snapshot=_autodiff_decode_native_computation_graph_snapshot(
            value.computation_graph_snapshot
        ),
        documentation_asset=_autodiff_decode_text(value.documentation_asset),
        diagnostics=fallback_sample.diagnostics,
        schema_version=int(value.schema_version),
        version_tag=_autodiff_decode_text(value.version_tag),
        asset_path=_autodiff_decode_text(value.asset_path),
    )
    if not _autodiff_contract_values_match(fallback_sample, decoded_sample):
        raise RuntimeError("native autodiff acceptance sample drifted from the Python contract")
    return decoded_sample


def _autodiff_decode_native_acceptance_evaluation(
    value: _HalaMlAutodiffAcceptanceEvaluation,
    *,
    selected_samples: Sequence[AutodiffAcceptanceSamplePacket],
) -> AutodiffAcceptanceEvaluation:
    metrics = {
        "formal_object_coverage_ratio": float(value.formal_object_coverage_ratio),
        "required_workflow_coverage_ratio": float(value.required_workflow_coverage_ratio),
        "max_relative_error": float(value.max_relative_error),
        "max_absolute_error": float(value.max_absolute_error),
        "normalized_throughput_to_frozen_baseline": float(
            value.normalized_throughput_to_frozen_baseline
        ),
    }
    failing_gate_count = int(value.failing_gate_count)
    diagnostic_count = int(value.diagnostic_count)
    if failing_gate_count < 0 or failing_gate_count > _HALA_ML_AUTODIFF_MAX_FAILING_GATES:
        raise RuntimeError(
            "native autodiff acceptance evaluation reported an invalid failing-gate count"
        )
    if diagnostic_count < 0 or diagnostic_count > _HALA_ML_AUTODIFF_MAX_DIAGNOSTICS:
        raise RuntimeError(
            "native autodiff acceptance evaluation reported an invalid diagnostic count"
        )

    failing_gate_ids = tuple(
        _autodiff_decode_text(value.failing_gate_ids[index])
        for index in range(failing_gate_count)
    )
    native_diagnostic_codes = tuple(
        _autodiff_decode_text(value.diagnostics[index]) for index in range(diagnostic_count)
    )
    diagnostics = []
    for sample in selected_samples:
        diagnostics.extend(sample.diagnostics)

    failing_gate_id_set = set(failing_gate_ids)
    dimension_pass_flags = {
        "functional_completeness": True,
        "numerical_stability": True,
        "performance_ceiling": True,
    }
    for gate in hala_ml_autodiff_acceptance_gates():
        actual = float(metrics.get(gate.metric_id, 0.0))
        gate_passed = gate.gate_id not in failing_gate_id_set
        if not gate_passed:
            dimension_pass_flags[gate.dimension] = False
        diagnostics.append(
            DiagnosticRecord(
                code=(
                    "HALA_ML_AUTODIFF_ACCEPTANCE_GATE_PASSED"
                    if gate_passed
                    else "HALA_ML_AUTODIFF_ACCEPTANCE_GATE_FAILED"
                ),
                severity=DiagnosticSeverity.INFO if gate_passed else DiagnosticSeverity.WARNING,
                message=(
                    "tensor autodiff acceptance gate passed"
                    if gate_passed
                    else "tensor autodiff acceptance gate failed"
                ),
                context={
                    "gate_id": gate.gate_id,
                    "metric_id": gate.metric_id,
                    "actual": actual,
                    "threshold": gate.threshold,
                    "comparator": gate.comparator,
                },
            )
        )

    passed = not failing_gate_ids
    diagnostics.append(
        DiagnosticRecord(
            code=(
                "HALA_ML_AUTODIFF_ACCEPTANCE_SUITE_PASSED"
                if passed
                else "HALA_ML_AUTODIFF_ACCEPTANCE_SUITE_FAILED"
            ),
            severity=DiagnosticSeverity.INFO if passed else DiagnosticSeverity.WARNING,
            message=(
                "tensor autodiff acceptance suite passed"
                if passed
                else "tensor autodiff acceptance suite failed"
            ),
            context={
                "sample_count": len(selected_samples),
                "failing_gate_ids": failing_gate_ids,
            },
        )
    )

    if len(selected_samples) != int(value.evaluated_sample_count):
        raise RuntimeError(
            "native autodiff acceptance evaluation sample-count metadata drifted"
        )
    if diagnostic_count != len(diagnostics):
        raise RuntimeError(
            "native autodiff acceptance evaluation diagnostic-count metadata drifted"
        )
    if native_diagnostic_codes != tuple(record.code for record in diagnostics):
        raise RuntimeError(
            "native autodiff acceptance evaluation diagnostics drifted from the Python contract"
        )
    if bool(value.passed) != passed:
        raise RuntimeError("native autodiff acceptance evaluation pass flag drifted")
    if bool(value.functional_completeness_passed) != dimension_pass_flags["functional_completeness"]:
        raise RuntimeError(
            "native autodiff acceptance evaluation functional completeness flag drifted"
        )
    if bool(value.numerical_stability_passed) != dimension_pass_flags["numerical_stability"]:
        raise RuntimeError(
            "native autodiff acceptance evaluation numerical stability flag drifted"
        )
    if bool(value.performance_ceiling_passed) != dimension_pass_flags["performance_ceiling"]:
        raise RuntimeError(
            "native autodiff acceptance evaluation performance ceiling flag drifted"
        )

    return AutodiffAcceptanceEvaluation(
        schema_version=int(value.schema_version),
        version_tag=_autodiff_decode_text(value.version_tag),
        asset_path=_autodiff_decode_text(value.asset_path),
        metrics=metrics,
        evaluated_sample_count=int(value.evaluated_sample_count),
        failing_gate_count=failing_gate_count,
        passed=passed,
        failing_gate_ids=failing_gate_ids,
        diagnostics=tuple(diagnostics),
        diagnostic_count=diagnostic_count,
        functional_completeness_passed=dimension_pass_flags["functional_completeness"],
        numerical_stability_passed=dimension_pass_flags["numerical_stability"],
        performance_ceiling_passed=dimension_pass_flags["performance_ceiling"],
    )


def _autodiff_native_acceptance_evaluation(
    selected_samples: Sequence[AutodiffAcceptanceSamplePacket],
) -> AutodiffAcceptanceEvaluation | None:
    if not selected_samples:
        return None

    lib = _autodiff_native_library()
    if lib is None:
        return None

    evaluation_builder = getattr(lib, "hala_ml_autodiff_acceptance_evaluation_build", None)
    if evaluation_builder is None:
        return None

    try:
        native_samples = (_HalaMlAutodiffAcceptanceSample * len(selected_samples))(
            *(_autodiff_encode_native_acceptance_sample(sample) for sample in selected_samples)
        )
        native_value = _HalaMlAutodiffAcceptanceEvaluation()
        _autodiff_clear_error(lib)
        status = int(
            evaluation_builder(
                native_samples,
                _ctypes.c_int32(len(selected_samples)),
                _ctypes.byref(native_value),
            )
        )
        if (
            status != 0
            and int(native_value.evaluated_sample_count) <= 0
            and int(native_value.diagnostic_count) <= 0
        ):
            _autodiff_raise_native_error(
                "failed to build the native autodiff acceptance evaluation from explicit samples",
                status=status,
                lib=lib,
            )
        return _autodiff_decode_native_acceptance_evaluation(
            native_value,
            selected_samples=selected_samples,
        )
    except ValueError:
        return None


def _autodiff_native_acceptance_sample_packet(
    case_id: str,
    *,
    fallback_sample: AutodiffAcceptanceSamplePacket,
    lib: Any | None = None,
    builder: Any | None = None,
    destroy: Any | None = None,
) -> AutodiffAcceptanceSamplePacket | None:
    lib = _autodiff_native_library() if lib is None else lib
    if lib is None:
        return None

    builder = (
        getattr(lib, "hala_ml_autodiff_acceptance_sample_build", None)
        if builder is None
        else builder
    )
    destroy = (
        getattr(lib, "hala_ml_autodiff_acceptance_sample_destroy", None)
        if destroy is None
        else destroy
    )
    if builder is None or destroy is None:
        return None

    native_sample = _HalaMlAutodiffAcceptanceSample()
    _autodiff_clear_error(lib)
    try:
        status = int(builder(str(case_id).encode("utf-8"), _ctypes.byref(native_sample)))
        if status != 0 or int(native_sample.status) != 0:
            _autodiff_raise_native_error(
                "failed to build the native autodiff acceptance sample",
                status=status if status != 0 else int(native_sample.status),
                lib=lib,
            )
        try:
            _autodiff_decode_native_acceptance_sample(
                native_sample,
                fallback_sample=fallback_sample,
            )
        except RuntimeError as exc:
            if "drift" not in str(exc):
                raise
            return None
        return fallback_sample
    finally:
        destroy(_ctypes.byref(native_sample))


def _autodiff_native_acceptance_sample_packets(
    fallback_samples: Sequence[AutodiffAcceptanceSamplePacket],
) -> Tuple[AutodiffAcceptanceSamplePacket, ...] | None:
    lib = _autodiff_native_library()
    if lib is None:
        return None

    builder = getattr(lib, "hala_ml_autodiff_acceptance_sample_build", None)
    destroy = getattr(lib, "hala_ml_autodiff_acceptance_sample_destroy", None)
    if builder is None or destroy is None:
        return None

    native_samples = []
    for fallback_sample in fallback_samples:
        native_sample = _autodiff_native_acceptance_sample_packet(
            fallback_sample.sample_id,
            fallback_sample=fallback_sample,
            lib=lib,
            builder=builder,
            destroy=destroy,
        )
        if native_sample is None:
            return None
        native_samples.append(native_sample)
    return tuple(native_samples)


def _autodiff_native_acceptance_cases(
    fallback_cases: Sequence[AutodiffAcceptanceCase],
) -> Tuple[AutodiffAcceptanceCase, ...] | None:
    return _autodiff_native_contract_sequence(
        count_name="hala_ml_autodiff_acceptance_case_count",
        get_name="hala_ml_autodiff_acceptance_case_get",
        decode=_autodiff_decode_native_acceptance_case,
        fallback_values=fallback_cases,
        contract_name="acceptance case",
    )


def _autodiff_native_capability_contracts(
    fallback_contracts: Sequence[AutodiffCapabilityContract],
) -> Tuple[AutodiffCapabilityContract, ...] | None:
    return _autodiff_native_contract_sequence(
        count_name="hala_ml_autodiff_capability_contract_count",
        get_name="hala_ml_autodiff_capability_contract_get",
        decode=_autodiff_decode_native_capability_contract,
        fallback_values=fallback_contracts,
        contract_name="capability contract",
    )


def _autodiff_native_formal_objects(
    fallback_objects: Sequence[AutodiffFormalObject],
) -> Tuple[AutodiffFormalObject, ...] | None:
    return _autodiff_native_contract_sequence(
        count_name="hala_ml_autodiff_formal_object_contract_count",
        get_name="hala_ml_autodiff_formal_object_contract_get",
        decode=_autodiff_decode_native_formal_object_contract,
        fallback_values=fallback_objects,
        contract_name="formal object",
    )


def _autodiff_native_workflow_contracts(
    fallback_contracts: Sequence[AutodiffWorkflowContract],
) -> Tuple[AutodiffWorkflowContract, ...] | None:
    return _autodiff_native_contract_sequence(
        count_name="hala_ml_autodiff_workflow_contract_count",
        get_name="hala_ml_autodiff_workflow_contract_get",
        decode=_autodiff_decode_native_workflow_contract,
        fallback_values=fallback_contracts,
        contract_name="workflow contract",
    )


def _autodiff_native_acceptance_gates(
    fallback_gates: Sequence[AutodiffAcceptanceGate],
) -> Tuple[AutodiffAcceptanceGate, ...] | None:
    return _autodiff_native_contract_sequence(
        count_name="hala_ml_autodiff_acceptance_gate_count",
        get_name="hala_ml_autodiff_acceptance_gate_get",
        decode=_autodiff_decode_native_acceptance_gate,
        fallback_values=fallback_gates,
        contract_name="acceptance gate",
    )


def _autodiff_native_shared_foundation_reuse_points(
    fallback_points: Sequence[AutodiffSharedFoundationReusePoint],
) -> Tuple[AutodiffSharedFoundationReusePoint, ...] | None:
    return _autodiff_native_contract_sequence(
        count_name="hala_ml_autodiff_shared_foundation_reuse_point_count",
        get_name="hala_ml_autodiff_shared_foundation_reuse_point_get",
        decode=_autodiff_decode_native_shared_foundation_reuse_point,
        fallback_values=fallback_points,
        contract_name="shared foundation reuse point",
    )


def _autodiff_native_relationship_contracts(
    fallback_contracts: Sequence[AutodiffRelationshipContract],
) -> Tuple[AutodiffRelationshipContract, ...] | None:
    return _autodiff_native_contract_sequence(
        count_name="hala_ml_autodiff_relationship_contract_count",
        get_name="hala_ml_autodiff_relationship_contract_get",
        decode=_autodiff_decode_native_relationship_contract,
        fallback_values=fallback_contracts,
        contract_name="relationship contract",
    )


def _autodiff_native_role_contracts(
    fallback_contracts: Sequence[AutodiffRoleContract],
) -> Tuple[AutodiffRoleContract, ...] | None:
    return _autodiff_native_contract_sequence(
        count_name="hala_ml_autodiff_role_contract_count",
        get_name="hala_ml_autodiff_role_contract_get",
        decode=_autodiff_decode_native_role_contract,
        fallback_values=fallback_contracts,
        contract_name="role contract",
    )


def _autodiff_native_hardware_lane_promotions(
    fallback_promotions: Sequence[AutodiffHardwareLanePromotion],
) -> Tuple[AutodiffHardwareLanePromotion, ...] | None:
    return _autodiff_native_contract_sequence(
        count_name="hala_ml_autodiff_hardware_lane_promotion_count",
        get_name="hala_ml_autodiff_hardware_lane_promotion_get",
        decode=_autodiff_decode_native_hardware_lane_promotion,
        fallback_values=fallback_promotions,
        contract_name="hardware lane promotion",
    )


def _autodiff_native_asset_packs(
    fallback_packs: Sequence[AutodiffAssetPack],
) -> Tuple[AutodiffAssetPack, ...] | None:
    return _autodiff_native_contract_sequence(
        count_name="hala_ml_autodiff_asset_pack_count",
        get_name="hala_ml_autodiff_asset_pack_get",
        decode=_autodiff_decode_native_asset_pack,
        fallback_values=fallback_packs,
        contract_name="asset pack",
    )


def _autodiff_native_template_assets(
    fallback_templates: Sequence[AutodiffTemplateAsset],
) -> Tuple[AutodiffTemplateAsset, ...] | None:
    return _autodiff_native_contract_sequence(
        count_name="hala_ml_autodiff_template_asset_count",
        get_name="hala_ml_autodiff_template_asset_get",
        decode=_autodiff_decode_native_template_asset,
        fallback_values=fallback_templates,
        contract_name="template asset",
    )


def _autodiff_native_integration_entries(
    fallback_entries: Sequence[AutodiffIntegrationEntry],
) -> Tuple[AutodiffIntegrationEntry, ...] | None:
    return _autodiff_native_contract_sequence(
        count_name="hala_ml_autodiff_integration_entry_count",
        get_name="hala_ml_autodiff_integration_entry_get",
        decode=_autodiff_decode_native_integration_entry,
        fallback_values=fallback_entries,
        contract_name="integration entry",
    )


def _autodiff_native_external_bridge_plan(
    fallback_plan: AutodiffExternalBridgePlan,
) -> AutodiffExternalBridgePlan | None:
    lib = _autodiff_native_library()
    if lib is None:
        return None

    getter = getattr(lib, "hala_ml_autodiff_external_bridge_plan_get", None)
    if getter is None:
        return None

    native_value = getter()
    if not native_value:
        _autodiff_raise_native_error(
            "failed to fetch the native autodiff external bridge plan",
            lib=lib,
        )

    decoded = _autodiff_decode_native_external_bridge_plan(native_value.contents)
    if not _autodiff_contract_values_match(fallback_plan, decoded):
        raise RuntimeError("native autodiff external bridge plan drifted")
    return decoded


def _autodiff_native_promotion_rules(
    fallback_rules: Sequence[AutodiffPromotionRule],
) -> Tuple[AutodiffPromotionRule, ...] | None:
    return _autodiff_native_contract_sequence(
        count_name="hala_ml_autodiff_promotion_rule_count",
        get_name="hala_ml_autodiff_promotion_rule_get",
        decode=_autodiff_decode_native_promotion_rule,
        fallback_values=fallback_rules,
        contract_name="promotion rule",
    )


def _autodiff_native_shared_foundation_alignment(
    fallback_alignment: Mapping[str, str],
) -> Mapping[str, str] | None:
    lib = _autodiff_native_library()
    if lib is None:
        return None

    native_count = getattr(lib, "hala_ml_autodiff_shared_foundation_alignment_count", None)
    native_get = getattr(lib, "hala_ml_autodiff_shared_foundation_alignment_get", None)
    if native_count is None or native_get is None:
        return None

    item_count = int(native_count())
    if item_count < 0:
        raise RuntimeError("native autodiff shared foundation alignment count drifted negative")

    native_alignment: dict[str, str] = {}
    for index in range(item_count):
        native_value = native_get(index)
        if not native_value:
            raise RuntimeError(
                "native autodiff shared foundation alignment sequence omitted an entry"
            )
        alignment_key, alignment_summary = _autodiff_decode_native_shared_foundation_alignment(
            native_value.contents
        )
        native_alignment[alignment_key] = alignment_summary

    if not _autodiff_contract_values_match(dict(fallback_alignment), native_alignment):
        raise RuntimeError("native autodiff shared foundation alignment drifted")
    return native_alignment


def _autodiff_native_text_sequence(
    *,
    count_name: str,
    get_name: str,
    fallback_values: Sequence[str],
    sequence_name: str,
) -> Tuple[str, ...] | None:
    lib = _autodiff_native_library()
    if lib is None:
        return None

    native_count = getattr(lib, count_name, None)
    native_get = getattr(lib, get_name, None)
    if native_count is None or native_get is None:
        return None

    item_count = int(native_count())
    if item_count < 0:
        raise RuntimeError(f"native autodiff {sequence_name} count drifted negative")

    native_values = []
    for index in range(item_count):
        native_value = native_get(index)
        if native_value is None:
            raise RuntimeError(
                f"native autodiff {sequence_name} sequence omitted an entry"
            )
        native_values.append(_autodiff_decode_text(native_value))

    if tuple(native_values) != tuple(fallback_values):
        return None
    return tuple(native_values)


def _autodiff_native_contract_sequence(
    *,
    count_name: str,
    get_name: str,
    decode: Any,
    fallback_values: Sequence[Any],
    contract_name: str,
) -> Tuple[Any, ...] | None:
    lib = _autodiff_native_library()
    if lib is None:
        return None

    native_count = getattr(lib, count_name, None)
    native_get = getattr(lib, get_name, None)
    if native_count is None or native_get is None:
        return None

    item_count = int(native_count())
    if item_count < 0:
        raise RuntimeError(f"native autodiff {contract_name} count drifted negative")

    native_values = []
    for index in range(item_count):
        native_value = native_get(index)
        if not native_value:
            raise RuntimeError(
                f"native autodiff {contract_name} sequence omitted an entry"
            )
        native_values.append(decode(native_value.contents))
    if not _autodiff_contract_values_match(tuple(fallback_values), tuple(native_values)):
        return None
    return tuple(native_values)


def _autodiff_native_current_acceptance_evaluation(
    selected_samples: Sequence[AutodiffAcceptanceSamplePacket],
) -> AutodiffAcceptanceEvaluation | None:
    lib = _autodiff_native_library()
    if lib is None:
        return None

    builder = getattr(lib, "hala_ml_autodiff_current_acceptance_evaluation_build", None)
    getter = getattr(lib, "hala_ml_autodiff_acceptance_evaluation_get", None)
    if builder is None and getter is None:
        return None

    native_value = _HalaMlAutodiffAcceptanceEvaluation()
    if builder is not None:
        _autodiff_clear_error(lib)
        status = int(builder(_ctypes.byref(native_value)))
        if (
            status != 0
            and int(native_value.evaluated_sample_count) <= 0
            and int(native_value.diagnostic_count) <= 0
        ):
            _autodiff_raise_native_error(
                "failed to build the native autodiff acceptance evaluation",
                status=status,
                lib=lib,
            )
    else:
        handle = getter()
        if not handle:
            _autodiff_raise_native_error(
                "failed to fetch the native autodiff acceptance evaluation",
                lib=lib,
            )
        native_value = handle.contents

    return _autodiff_decode_native_acceptance_evaluation(
        native_value,
        selected_samples=selected_samples,
    )


def _autodiff_native_workspace_entry(
    case_id: str | None,
    workflow_id: str | None = None,
    *,
    fallback_entry: AutodiffWorkspaceEntry,
) -> AutodiffWorkspaceEntry | None:
    lib = _autodiff_native_library()
    if lib is None:
        return None

    if case_id is not None and workflow_id is not None:
        raise ValueError("cannot combine native autodiff workspace entry case_id with workflow_id")

    if workflow_id is not None:
        builder = getattr(lib, "hala_ml_autodiff_workspace_entry_build_for_workflow", None)
    else:
        builder = getattr(lib, "hala_ml_autodiff_workspace_entry_build", None)
    destroy = getattr(lib, "hala_ml_autodiff_workspace_entry_destroy", None)
    if builder is None or destroy is None:
        return None

    native_entry = _HalaMlAutodiffWorkspaceEntry()
    encoded_case_id = None if case_id is None else str(case_id).encode("utf-8")
    encoded_workflow_id = None if workflow_id is None else str(workflow_id).encode("utf-8")
    _autodiff_clear_error(lib)
    try:
        encoded_selector = encoded_workflow_id if workflow_id is not None else encoded_case_id
        status = int(builder(encoded_selector, _ctypes.byref(native_entry)))
        native_status = int(native_entry.status)
        if status != 0 or native_status != 0:
            _autodiff_raise_native_error(
                "failed to build the native autodiff workspace entry",
                status=status if status != 0 else native_status,
                lib=lib,
            )

        if not bool(native_entry.foundation_packet):
            raise RuntimeError("native autodiff workspace entry omitted the foundation packet")
        if _autodiff_decode_text(native_entry.entry_id) != fallback_entry.entry_id:
            raise RuntimeError("native autodiff workspace entry id drifted")
        if case_id is not None:
            if not bool(native_entry.acceptance_case):
                raise RuntimeError("native autodiff workspace entry omitted the selected case")
            native_case_id = _autodiff_decode_text(native_entry.acceptance_case.contents.case_id)
            if native_case_id != str(case_id):
                raise RuntimeError("native autodiff workspace entry selected case drifted")
        elif workflow_id is not None:
            if bool(native_entry.acceptance_case):
                raise RuntimeError("native autodiff workspace entry selected-case state drifted")
        elif bool(native_entry.acceptance_case):
            raise RuntimeError("native autodiff workspace entry selected-case state drifted")

        native_docs = _autodiff_decode_native_text_sequence(
            native_entry.documentation_assets,
            native_entry.documentation_asset_count,
        )
        if native_docs != fallback_entry.documentation_assets:
            raise RuntimeError("native autodiff workspace entry documentation assets drifted")

        native_integration_entries = tuple(
            _autodiff_decode_native_integration_entry(native_entry.integration_entries[index])
            for index in range(int(native_entry.integration_entry_count))
        )
        if native_integration_entries != fallback_entry.integration_entries:
            raise RuntimeError("native autodiff workspace entry integration routes drifted")

        fallback_samples = {
            sample.sample_id: sample for sample in fallback_entry.acceptance_samples
        }
        native_samples = []
        for index in range(int(native_entry.sample_count)):
            native_sample_view = native_entry.acceptance_samples[index]
            native_sample_id = _autodiff_decode_text(native_sample_view.sample_id)
            fallback_sample = fallback_samples.get(native_sample_id)
            if fallback_sample is None:
                if case_id is not None or workflow_id is not None:
                    raise RuntimeError(
                        "native autodiff workspace entry acceptance samples drifted"
                    )
                raise RuntimeError(
                    "native autodiff workspace entry exposed an unknown acceptance sample"
                )
            native_samples.append(
                _autodiff_decode_native_acceptance_sample(
                    native_sample_view,
                    fallback_sample=fallback_sample,
                )
            )
        if tuple(native_samples) != fallback_entry.acceptance_samples:
            raise RuntimeError("native autodiff workspace entry acceptance samples drifted")

        native_evaluation = _autodiff_decode_native_acceptance_evaluation(
            native_entry.acceptance_evaluation,
            selected_samples=fallback_entry.acceptance_samples,
        )
        if not _autodiff_contract_values_match(
            fallback_entry.acceptance_evaluation,
            native_evaluation,
        ):
            raise RuntimeError("native autodiff workspace entry acceptance evaluation drifted")

        diagnostic_count = int(native_entry.diagnostic_count)
        if diagnostic_count < 0 or diagnostic_count > _HALA_ML_AUTODIFF_MAX_DIAGNOSTICS:
            raise RuntimeError(
                "native autodiff workspace entry reported an invalid diagnostic count"
            )
        native_diagnostic_codes = tuple(
            _autodiff_decode_text(native_entry.diagnostics[index])
            for index in range(diagnostic_count)
        )
        fallback_diagnostic_codes = tuple(
            diagnostic.code for diagnostic in fallback_entry.diagnostics
        )
        if native_diagnostic_codes != fallback_diagnostic_codes:
            raise RuntimeError("native autodiff workspace entry diagnostics drifted")

        return fallback_entry
    except RuntimeError as exc:
        if "drift" not in str(exc):
            raise
        return None
    finally:
        destroy(_ctypes.byref(native_entry))


def _autodiff_decode_native_linear_regression_model(
    value: _ctypes.POINTER(_HalaLinearReg),
) -> AutodiffLinearRegressionModel:
    weights = _autodiff_hala_array_to_numpy(value.contents.weights)
    if weights is None:
        raise RuntimeError("native linear-regression fit returned a model without weights")
    return AutodiffLinearRegressionModel(
        coef_=np.ascontiguousarray(weights.reshape(-1), dtype=np.float64),
        intercept_=float(value.contents.bias),
        r_squared=float(value.contents.r_squared),
        mse=float(value.contents.mse),
        backend="c_ctypes",
    )


def _autodiff_decode_native_linear_regression_fit_report(
    value: _HalaMlAutodiffLinearRegressionFitReport,
    *,
    lib: Any | None = None,
    backend: str,
) -> AutodiffLinearRegressionFitReport:
    status_code = int(value.status)
    return AutodiffLinearRegressionFitReport(
        epochs_completed=int(value.epochs_completed),
        initial_loss=float(value.initial_loss),
        final_loss=float(value.final_loss),
        best_loss=float(value.best_loss),
        final_gradient_object=_autodiff_decode_native_gradient_object(value.final_gradient_object),
        final_backpropagation_trace=_autodiff_decode_native_backpropagation_trace(
            value.final_backpropagation_trace
        ),
        final_derivative_consistency_report=_autodiff_decode_native_derivative_consistency_report(
            value.final_derivative_consistency_report
        ),
        final_computation_graph_snapshot=_autodiff_decode_native_computation_graph_snapshot(
            value.final_computation_graph_snapshot
        ),
        status=status_code,
        status_name=_autodiff_status_name(status_code, lib=lib),
        backend=backend,
    )


def _autodiff_decode_native_binary_logistic_regression_model(
    value: _ctypes.POINTER(_HalaLogisticReg),
    *,
    training_accuracy: float,
    training_loss: float,
) -> AutodiffBinaryLogisticRegressionModel:
    weights = _autodiff_hala_array_to_numpy(value.contents.weights)
    bias = _autodiff_hala_array_to_numpy(value.contents.bias)
    if weights is None:
        raise RuntimeError("native binary-logistic fit returned a model without weights")
    if bias is None or bias.size <= 0:
        raise RuntimeError("native binary-logistic fit returned a model without bias")
    if int(value.contents.n_classes) != 2:
        raise RuntimeError(
            "native binary-logistic autodiff fit returned a non-binary logistic model"
        )
    return AutodiffBinaryLogisticRegressionModel(
        coef_=np.ascontiguousarray(weights.reshape(-1), dtype=np.float64),
        intercept_=float(bias.reshape(-1)[0]),
        accuracy=float(training_accuracy),
        loss=float(training_loss),
        backend="c_ctypes",
    )


def _autodiff_decode_native_binary_logistic_regression_fit_report(
    value: _HalaMlAutodiffBinaryLogisticRegressionFitReport,
    *,
    lib: Any | None = None,
    backend: str,
) -> AutodiffBinaryLogisticRegressionFitReport:
    status_code = int(value.status)
    return AutodiffBinaryLogisticRegressionFitReport(
        epochs_completed=int(value.epochs_completed),
        initial_loss=float(value.initial_loss),
        final_loss=float(value.final_loss),
        best_loss=float(value.best_loss),
        final_accuracy=float(value.final_accuracy),
        final_gradient_object=_autodiff_decode_native_gradient_object(value.final_gradient_object),
        final_backpropagation_trace=_autodiff_decode_native_backpropagation_trace(
            value.final_backpropagation_trace
        ),
        final_derivative_consistency_report=_autodiff_decode_native_derivative_consistency_report(
            value.final_derivative_consistency_report
        ),
        final_computation_graph_snapshot=_autodiff_decode_native_computation_graph_snapshot(
            value.final_computation_graph_snapshot
        ),
        status=status_code,
        status_name=_autodiff_status_name(status_code, lib=lib),
        backend=backend,
    )


def _autodiff_decode_native_multiclass_logistic_regression_model(
    value: _ctypes.POINTER(_HalaLogisticReg),
    *,
    training_accuracy: float,
    training_loss: float,
) -> AutodiffMulticlassLogisticRegressionModel:
    weights = _autodiff_hala_array_to_numpy(value.contents.weights)
    bias = _autodiff_hala_array_to_numpy(value.contents.bias)
    class_count = int(value.contents.n_classes)
    if weights is None or weights.ndim != 2:
        raise RuntimeError("native multiclass-logistic fit returned a model without 2D weights")
    if bias is None or bias.size <= 0:
        raise RuntimeError("native multiclass-logistic fit returned a model without bias")
    if class_count < 3:
        raise RuntimeError(
            "native multiclass-logistic autodiff fit returned a non-multiclass logistic model"
        )
    if weights.shape[0] != class_count:
        raise RuntimeError("native multiclass-logistic fit returned inconsistent weight shapes")
    return AutodiffMulticlassLogisticRegressionModel(
        coef_=np.ascontiguousarray(weights, dtype=np.float64),
        intercept_=np.ascontiguousarray(bias.reshape(-1), dtype=np.float64),
        n_classes=class_count,
        accuracy=float(training_accuracy),
        loss=float(training_loss),
        backend="c_ctypes",
    )


def _autodiff_decode_native_multiclass_logistic_regression_fit_report(
    value: _HalaMlAutodiffMulticlassLogisticRegressionFitReport,
    *,
    lib: Any | None = None,
    backend: str,
) -> AutodiffMulticlassLogisticRegressionFitReport:
    status_code = int(value.status)
    return AutodiffMulticlassLogisticRegressionFitReport(
        epochs_completed=int(value.epochs_completed),
        initial_loss=float(value.initial_loss),
        final_loss=float(value.final_loss),
        best_loss=float(value.best_loss),
        final_accuracy=float(value.final_accuracy),
        final_gradient_object=_autodiff_decode_native_gradient_object(value.final_gradient_object),
        final_backpropagation_trace=_autodiff_decode_native_backpropagation_trace(
            value.final_backpropagation_trace
        ),
        final_derivative_consistency_report=_autodiff_decode_native_derivative_consistency_report(
            value.final_derivative_consistency_report
        ),
        final_computation_graph_snapshot=_autodiff_decode_native_computation_graph_snapshot(
            value.final_computation_graph_snapshot
        ),
        status=status_code,
        status_name=_autodiff_status_name(status_code, lib=lib),
        backend=backend,
    )


def _autodiff_default_backend(requested: str | None) -> str:
    if requested in (None, "", "auto"):
        return "c_ctypes" if _autodiff_native_library() is not None else "python"
    if requested not in {"c_ctypes", "python"}:
        raise ValueError("backend must be one of: auto, c_ctypes, python")
    if requested == "c_ctypes" and _autodiff_native_library() is None:
        raise RuntimeError("ctypes autodiff backend is not available in this workspace")
    return requested


def _autodiff_normalize_python_tensor(py_tensor: Any) -> Any:
    data = np.asarray(py_tensor.data, dtype=np.float64)
    if data.ndim == 0:
        py_tensor.data = data.reshape(1)
    else:
        py_tensor.data = np.ascontiguousarray(data, dtype=np.float64)
    if py_tensor.grad is not None:
        grad = np.asarray(py_tensor.grad, dtype=np.float64)
        if grad.ndim == 0:
            py_tensor.grad = grad.reshape(1)
        else:
            py_tensor.grad = np.ascontiguousarray(grad, dtype=np.float64)
    return py_tensor


class AutodiffTensor:
    """Backend-aware tensor autodiff facade over the frozen HaLa ML contracts."""

    __array_priority__ = 1000

    def __init__(
        self,
        data: Any,
        *,
        requires_grad: bool = False,
        label: str | None = None,
        backend: str | None = None,
    ) -> None:
        backend_name = _autodiff_default_backend(backend)
        label_text = str(label or "leaf")

        self._backend = backend_name
        self._label = label_text
        self._op = "leaf"
        self._deps: Tuple[AutodiffTensor, ...] = ()
        self._scalar_cache: float | None = None
        self._native_handle: _HalaAutodiffTensorPtr | None = None
        self._python_tensor: Any | None = None

        if backend_name == "c_ctypes":
            lib = _autodiff_native_library()
            if lib is None:
                raise RuntimeError("ctypes autodiff backend is not available in this workspace")
            _autodiff_clear_error(lib)
            scalar_value = np.asarray(data, dtype=np.float64)
            if scalar_value.ndim == 0:
                handle = lib.hala_ml_autodiff_tensor_scalar(
                    _ctypes.c_double(float(scalar_value)),
                    _ctypes.c_bool(bool(requires_grad)),
                    label_text.encode("utf-8"),
                )
            else:
                array_handle, _ = _autodiff_hala_array_from_numpy(lib, data)
                try:
                    handle = lib.hala_ml_autodiff_tensor_from_array(
                        array_handle,
                        _ctypes.c_bool(bool(requires_grad)),
                        label_text.encode("utf-8"),
                    )
                finally:
                    _autodiff_hala_array_decref(lib, array_handle)
            if not handle:
                _autodiff_raise_native_error(
                    "failed to create autodiff tensor",
                    lib=lib,
                )
            self._native_handle = handle
            self._node_id = int(handle.contents.node_id)
            self._requires_grad = bool(handle.contents.requires_grad)
        else:
            from hala.dl.autograd import Tensor as _PythonAutodiffTensor

            py_tensor = _PythonAutodiffTensor(
                _autodiff_to_array(data),
                requires_grad=bool(requires_grad),
                dtype=np.float64,
            )
            self._python_tensor = _autodiff_normalize_python_tensor(py_tensor)
            self._node_id = next(_AUTODIFF_NODE_COUNTER)
            self._requires_grad = bool(requires_grad)

    @classmethod
    def scalar(
        cls,
        value: float,
        *,
        requires_grad: bool = False,
        label: str | None = None,
        backend: str | None = None,
    ) -> "AutodiffTensor":
        return cls(
            value,
            requires_grad=requires_grad,
            label=label,
            backend=backend,
        )

    @classmethod
    def _from_native_handle(
        cls,
        handle: _HalaAutodiffTensorPtr,
        *,
        op: str,
        deps: Sequence["AutodiffTensor"],
        label: str | None = None,
        scalar_cache: float | None = None,
    ) -> "AutodiffTensor":
        obj = cls.__new__(cls)
        obj._backend = "c_ctypes"
        obj._native_handle = handle
        obj._python_tensor = None
        obj._deps = tuple(deps)
        obj._op = op
        obj._label = label or _autodiff_decode_text(handle.contents.label) or op
        obj._scalar_cache = scalar_cache
        obj._node_id = int(handle.contents.node_id)
        obj._requires_grad = bool(handle.contents.requires_grad)
        return obj

    @classmethod
    def _from_python_tensor(
        cls,
        py_tensor: Any,
        *,
        op: str,
        deps: Sequence["AutodiffTensor"],
        label: str | None = None,
        scalar_cache: float | None = None,
    ) -> "AutodiffTensor":
        obj = cls.__new__(cls)
        obj._backend = "python"
        obj._native_handle = None
        obj._python_tensor = _autodiff_normalize_python_tensor(py_tensor)
        obj._deps = tuple(deps)
        obj._op = op
        obj._label = label or op
        obj._scalar_cache = scalar_cache
        obj._node_id = next(_AUTODIFF_NODE_COUNTER)
        obj._requires_grad = bool(py_tensor.requires_grad)
        return obj

    def __del__(self) -> None:
        handle = getattr(self, "_native_handle", None)
        if not handle:
            return
        try:
            lib = _autodiff_native_library()
            if lib is not None and getattr(lib, "hala_ml_autodiff_tensor_destroy", None) is not None:
                lib.hala_ml_autodiff_tensor_destroy(handle)
        except Exception:
            pass
        self._native_handle = None

    def __repr__(self) -> str:
        return (
            f"AutodiffTensor(shape={self.shape}, requires_grad={self.requires_grad}, "
            f"backend={self.backend!r}, label={self.label!r})"
        )

    @property
    def backend(self) -> str:
        return self._backend

    @property
    def label(self) -> str:
        return self._label

    @property
    def op(self) -> str:
        return self._op

    @property
    def node_id(self) -> int:
        return self._node_id

    @property
    def requires_grad(self) -> bool:
        return self._requires_grad

    @property
    def shape(self) -> Tuple[int, ...]:
        return tuple(int(dim) for dim in self.numpy().shape)

    @property
    def ndim(self) -> int:
        return len(self.shape)

    @property
    def size(self) -> int:
        return int(self.numpy().size)

    @property
    def data(self) -> np.ndarray:
        return self.numpy()

    @property
    def grad(self) -> np.ndarray | None:
        return self.grad_numpy()

    def numpy(self) -> np.ndarray:
        if self._backend == "c_ctypes":
            if not self._native_handle:
                raise RuntimeError("autodiff tensor handle is no longer valid")
            value = _autodiff_hala_array_to_numpy(self._native_handle.contents.value)
            if value is None:
                raise RuntimeError("autodiff tensor value is unavailable")
            return value
        if self._python_tensor is None:
            raise RuntimeError("python autodiff tensor is unavailable")
        return np.asarray(self._python_tensor.data, dtype=np.float64).copy()

    def grad_numpy(self) -> np.ndarray | None:
        if self._backend == "c_ctypes":
            if not self._native_handle:
                return None
            grad = _autodiff_hala_array_to_numpy(self._native_handle.contents.grad)
            return None if grad is None else grad
        if self._python_tensor is None or self._python_tensor.grad is None:
            return None
        return np.asarray(self._python_tensor.grad, dtype=np.float64).copy()

    def item(self) -> float:
        return float(self.numpy().reshape(-1)[0])

    def set_data(self, value: Any) -> "AutodiffTensor":
        if self._deps:
            raise ValueError("set_data is only supported on leaf tensors")
        array_value = _autodiff_to_array(value)
        if array_value.shape != self.shape:
            raise ValueError(
                f"shape mismatch while setting autodiff tensor data: "
                f"expected {self.shape}, got {array_value.shape}"
            )
        if self._backend == "c_ctypes":
            lib = _autodiff_native_library()
            if lib is None or not self._native_handle:
                raise RuntimeError("ctypes autodiff backend is not available in this workspace")
            _autodiff_clear_error(lib)
            handle, _ = _autodiff_hala_array_from_numpy(lib, array_value)
            try:
                status = lib.hala_ml_autodiff_tensor_set_data(self._native_handle, handle)
            finally:
                _autodiff_hala_array_decref(lib, handle)
            if status != 0:
                _autodiff_raise_native_error(
                    "failed to set autodiff tensor data",
                    status=int(status),
                    lib=lib,
                )
            return self

        if self._python_tensor is None:
            raise RuntimeError("python autodiff tensor is unavailable")
        self._python_tensor.data = np.ascontiguousarray(array_value, dtype=np.float64)
        self._python_tensor.grad = None
        return self

    def zero_grad(self) -> "AutodiffTensor":
        if self._backend == "c_ctypes":
            lib = _autodiff_native_library()
            if lib is None or not self._native_handle:
                raise RuntimeError("ctypes autodiff backend is not available in this workspace")
            lib.hala_ml_autodiff_tensor_zero_grad(self._native_handle)
            return self

        for node in self._topological_order():
            if node._python_tensor is not None:
                node._python_tensor.grad = None
        return self

    def forward(self) -> "AutodiffTensor":
        if self._backend == "c_ctypes":
            lib = _autodiff_native_library()
            if lib is None or not self._native_handle:
                raise RuntimeError("ctypes autodiff backend is not available in this workspace")
            _autodiff_clear_error(lib)
            status = lib.hala_ml_autodiff_forward(self._native_handle)
            if status != 0:
                _autodiff_raise_native_error(
                    "failed to recompute autodiff graph",
                    status=int(status),
                    lib=lib,
                )
            return self

        for node in self._topological_order():
            if node._op == "leaf" or node._python_tensor is None:
                continue
            inputs = [dep._python_tensor.data for dep in node._deps if dep._python_tensor is not None]
            if node._op == "add":
                value = inputs[0] + inputs[1]
            elif node._op == "sub":
                value = inputs[0] - inputs[1]
            elif node._op == "mul":
                value = inputs[0] * inputs[1]
            elif node._op == "div":
                value = inputs[0] / inputs[1]
            elif node._op == "neg":
                value = -inputs[0]
            elif node._op == "pow_scalar":
                value = np.power(inputs[0], float(node._scalar_cache))
            elif node._op == "matmul":
                value = inputs[0] @ inputs[1]
            elif node._op == "sum":
                value = np.asarray(np.sum(inputs[0]), dtype=np.float64).reshape(1)
            elif node._op == "mean":
                value = np.asarray(np.mean(inputs[0]), dtype=np.float64).reshape(1)
            elif node._op == "relu":
                value = np.maximum(inputs[0], 0.0)
            elif node._op == "sigmoid":
                value = 1.0 / (1.0 + np.exp(-np.clip(inputs[0], -500.0, 500.0)))
            elif node._op == "tanh":
                value = np.tanh(inputs[0])
            elif node._op == "exp":
                value = np.exp(inputs[0])
            elif node._op == "log":
                value = np.log(np.maximum(inputs[0], 1e-12))
            else:
                raise RuntimeError(f"unsupported autodiff operation during forward recompute: {node._op}")
            node._python_tensor.data = np.ascontiguousarray(np.asarray(value, dtype=np.float64))
        return self

    def backward(self, *, with_trace: bool = False) -> AutodiffBackpropagationTrace | None:
        if not self.requires_grad:
            raise ValueError("backward requires a tensor that tracks gradients")
        if self._backend == "c_ctypes":
            lib = _autodiff_native_library()
            if lib is None or not self._native_handle:
                raise RuntimeError("ctypes autodiff backend is not available in this workspace")
            _autodiff_clear_error(lib)
            status = lib.hala_ml_autodiff_backward(self._native_handle, None)
            if status != 0:
                _autodiff_raise_native_error(
                    "failed to execute autodiff backward pass",
                    status=int(status),
                    lib=lib,
                )
        else:
            if self._python_tensor is None:
                raise RuntimeError("python autodiff tensor is unavailable")
            self.forward()
            self.zero_grad()
            self._python_tensor.backward(np.ones_like(self._python_tensor.data, dtype=np.float64))
        if with_trace:
            return self.capture_backpropagation_trace()
        return None

    def capture_gradient_object(self, parameter_name: str | None = None) -> AutodiffGradientObject:
        gradient = self.grad_numpy()
        if gradient is None:
            raise RuntimeError("gradient object capture requires an executed backward pass")
        return AutodiffGradientObject(
            parameter_name=str(parameter_name or self.label),
            tensor_shape=tuple(int(dim) for dim in self.shape),
            l2_norm=_autodiff_l2_norm(gradient),
            max_abs=_autodiff_max_abs(gradient),
        )

    def capture_backpropagation_trace(
        self,
        graph_id: str | None = None,
    ) -> AutodiffBackpropagationTrace:
        if self.grad_numpy() is None:
            raise RuntimeError("backpropagation trace capture requires an executed backward pass")
        ordered = list(reversed(self._topological_order()))
        depths = {id(node): node._graph_depth() for node in ordered}
        return AutodiffBackpropagationTrace(
            graph_id=str(graph_id or self.label or "backpropagation_trace"),
            visit_count=len(ordered),
            max_depth=max(depths.values(), default=0),
            operations=tuple(node.op for node in ordered),
            gradient_norm_preview=tuple(
                _autodiff_l2_norm(node.grad_numpy())
                for node in ordered
            ),
        )

    def capture_graph_snapshot(
        self,
        graph_id: str | None = None,
    ) -> AutodiffComputationGraphSnapshot:
        topo = self._topological_order()
        histogram: Dict[str, int] = {}
        max_depth = 0
        edge_count = 0
        leaf_count = 0
        for node in topo:
            histogram[node.op] = histogram.get(node.op, 0) + 1
            edge_count += len(node._deps)
            if not node._deps:
                leaf_count += 1
            max_depth = max(max_depth, node._graph_depth())
        return AutodiffComputationGraphSnapshot(
            graph_id=str(graph_id or self.label or "computation_graph_snapshot"),
            node_count=len(topo),
            edge_count=edge_count,
            leaf_count=leaf_count,
            max_depth=max_depth,
            op_histogram=histogram,
        )

    def check_derivative_consistency(
        self,
        parameter: "AutodiffTensor",
        *,
        graph_id: str | None = None,
        eps: float = 1e-6,
        tol_abs: float = 1e-6,
        tol_rel: float = 1e-6,
    ) -> AutodiffDerivativeConsistencyReport:
        if parameter.backend != self.backend:
            raise ValueError("parameter and scalar_output must use the same autodiff backend")
        if parameter._deps:
            raise ValueError("derivative consistency checks require a leaf parameter tensor")
        if not parameter.requires_grad:
            raise ValueError("derivative consistency checks require a trainable parameter tensor")
        if self.size != 1:
            raise ValueError("derivative consistency checks require a scalar output tensor")
        if eps <= 0.0 or tol_abs < 0.0 or tol_rel < 0.0:
            raise ValueError("eps must be positive and tolerances must be non-negative")

        original = parameter.numpy()
        try:
            self.forward()
            self.backward()
            analytic = parameter.grad_numpy()
            if analytic is None:
                raise RuntimeError("analytic gradient is unavailable after backward")
            numeric = np.zeros_like(original, dtype=np.float64)
            flat_numeric = numeric.reshape(-1)
            flat_original = original.reshape(-1)
            for index in range(flat_original.size):
                plus = original.copy()
                plus.reshape(-1)[index] += eps
                parameter.set_data(plus)
                self.forward()
                plus_value = self.item()

                minus = original.copy()
                minus.reshape(-1)[index] -= eps
                parameter.set_data(minus)
                self.forward()
                minus_value = self.item()

                flat_numeric[index] = (plus_value - minus_value) / (2.0 * eps)
        finally:
            parameter.set_data(original)
            self.forward()

        self.backward()
        analytic = parameter.grad_numpy()
        if analytic is None:
            raise RuntimeError("analytic gradient is unavailable after derivative consistency check")

        abs_error = np.abs(analytic - numeric)
        rel_denom = np.maximum(np.abs(numeric), tol_abs)
        rel_error = abs_error / rel_denom
        max_abs_error = float(np.max(abs_error)) if abs_error.size else 0.0
        max_rel_error = float(np.max(rel_error)) if rel_error.size else 0.0
        failed = np.logical_and(abs_error > tol_abs, rel_error > tol_rel)
        failed_entries = int(np.count_nonzero(failed))
        checked_entries = int(abs_error.size)
        return AutodiffDerivativeConsistencyReport(
            graph_id=str(graph_id or self.label or "derivative_consistency_report"),
            checked_entries=checked_entries,
            failed_entries=failed_entries,
            tolerance_abs=float(tol_abs),
            tolerance_rel=float(tol_rel),
            max_abs_error=max_abs_error,
            max_rel_error=max_rel_error,
            passed=failed_entries == 0,
        )

    def sgd_step(self, learning_rate: float, weight_decay: float = 0.0) -> "AutodiffTensor":
        if self._deps:
            raise ValueError("sgd_step is only supported on leaf tensors")
        if not self.requires_grad:
            raise ValueError("sgd_step requires a trainable parameter tensor")
        if learning_rate <= 0.0:
            raise ValueError("learning_rate must be positive")
        if weight_decay < 0.0:
            raise ValueError("weight_decay must be non-negative")
        gradient = self.grad_numpy()
        if gradient is None:
            raise RuntimeError("sgd_step requires gradients from an executed backward pass")

        if self._backend == "c_ctypes":
            lib = _autodiff_native_library()
            if lib is None or not self._native_handle:
                raise RuntimeError("ctypes autodiff backend is not available in this workspace")
            _autodiff_clear_error(lib)
            status = lib.hala_ml_autodiff_tensor_sgd_step(
                self._native_handle,
                _ctypes.c_double(float(learning_rate)),
                _ctypes.c_double(float(weight_decay)),
            )
            if status != 0:
                _autodiff_raise_native_error(
                    "failed to apply autodiff SGD step",
                    status=int(status),
                    lib=lib,
                )
            return self

        if self._python_tensor is None:
            raise RuntimeError("python autodiff tensor is unavailable")
        update = gradient + float(weight_decay) * self._python_tensor.data
        self._python_tensor.data = np.ascontiguousarray(
            self._python_tensor.data - float(learning_rate) * update,
            dtype=np.float64,
        )
        return self

    def _coerce_operand(self, other: Any) -> "AutodiffTensor":
        if isinstance(other, AutodiffTensor):
            if other.backend != self.backend:
                raise ValueError("autodiff tensor operands must use the same backend")
            return other
        return AutodiffTensor(other, backend=self.backend)

    def _binary_op(self, other: Any, op_name: str) -> "AutodiffTensor":
        other_tensor = self._coerce_operand(other)
        if op_name == "matmul":
            if self.ndim != 2 or other_tensor.ndim != 2:
                raise ValueError("matmul currently requires two rank-2 tensors")
            if self.shape[1] != other_tensor.shape[0]:
                raise ValueError(
                    f"matmul shape mismatch: {self.shape} cannot be multiplied with {other_tensor.shape}"
                )

        if self._backend == "c_ctypes":
            lib = _autodiff_native_library()
            if lib is None or not self._native_handle or not other_tensor._native_handle:
                raise RuntimeError("ctypes autodiff backend is not available in this workspace")
            _autodiff_clear_error(lib)
            handle = getattr(lib, f"hala_ml_autodiff_{op_name}")(
                self._native_handle,
                other_tensor._native_handle,
            )
            if not handle:
                _autodiff_raise_native_error(
                    f"failed to create autodiff {op_name} node",
                    lib=lib,
                )
            return AutodiffTensor._from_native_handle(
                handle,
                op=op_name,
                deps=(self, other_tensor),
                label=op_name,
            )

        if self._python_tensor is None or other_tensor._python_tensor is None:
            raise RuntimeError("python autodiff tensor is unavailable")
        if op_name == "add":
            py_tensor = self._python_tensor + other_tensor._python_tensor
        elif op_name == "sub":
            py_tensor = self._python_tensor - other_tensor._python_tensor
        elif op_name == "mul":
            py_tensor = self._python_tensor * other_tensor._python_tensor
        elif op_name == "div":
            py_tensor = self._python_tensor / other_tensor._python_tensor
        elif op_name == "matmul":
            py_tensor = self._python_tensor @ other_tensor._python_tensor
        else:
            raise RuntimeError(f"unsupported binary autodiff operation: {op_name}")
        return AutodiffTensor._from_python_tensor(
            py_tensor,
            op=op_name,
            deps=(self, other_tensor),
            label=op_name,
        )

    def _unary_op(self, op_name: str, *, scalar_cache: float | None = None) -> "AutodiffTensor":
        if self._backend == "c_ctypes":
            lib = _autodiff_native_library()
            if lib is None or not self._native_handle:
                raise RuntimeError("ctypes autodiff backend is not available in this workspace")
            _autodiff_clear_error(lib)
            if op_name == "pow_scalar":
                handle = lib.hala_ml_autodiff_pow_scalar(
                    self._native_handle,
                    _ctypes.c_double(float(scalar_cache)),
                )
            else:
                handle = getattr(lib, f"hala_ml_autodiff_{op_name}")(self._native_handle)
            if not handle:
                _autodiff_raise_native_error(
                    f"failed to create autodiff {op_name} node",
                    lib=lib,
                )
            return AutodiffTensor._from_native_handle(
                handle,
                op=op_name,
                deps=(self,),
                label=op_name,
                scalar_cache=scalar_cache,
            )

        if self._python_tensor is None:
            raise RuntimeError("python autodiff tensor is unavailable")
        if op_name == "neg":
            py_tensor = -self._python_tensor
        elif op_name == "pow_scalar":
            py_tensor = self._python_tensor ** float(scalar_cache)
        elif op_name == "sum":
            py_tensor = self._python_tensor.sum()
        elif op_name == "mean":
            py_tensor = self._python_tensor.mean()
        elif op_name == "relu":
            py_tensor = self._python_tensor.relu()
        elif op_name == "sigmoid":
            py_tensor = self._python_tensor.sigmoid()
        elif op_name == "tanh":
            py_tensor = self._python_tensor.tanh()
        elif op_name == "exp":
            py_tensor = self._python_tensor.exp()
        elif op_name == "log":
            py_tensor = self._python_tensor.log()
        else:
            raise RuntimeError(f"unsupported unary autodiff operation: {op_name}")
        return AutodiffTensor._from_python_tensor(
            py_tensor,
            op=op_name,
            deps=(self,),
            label=op_name,
            scalar_cache=scalar_cache,
        )

    def __neg__(self) -> "AutodiffTensor":
        return self._unary_op("neg")

    def __add__(self, other: Any) -> "AutodiffTensor":
        return self._binary_op(other, "add")

    def __radd__(self, other: Any) -> "AutodiffTensor":
        return self._coerce_operand(other)._binary_op(self, "add")

    def __sub__(self, other: Any) -> "AutodiffTensor":
        return self._binary_op(other, "sub")

    def __rsub__(self, other: Any) -> "AutodiffTensor":
        return self._coerce_operand(other)._binary_op(self, "sub")

    def __mul__(self, other: Any) -> "AutodiffTensor":
        return self._binary_op(other, "mul")

    def __rmul__(self, other: Any) -> "AutodiffTensor":
        return self._coerce_operand(other)._binary_op(self, "mul")

    def __truediv__(self, other: Any) -> "AutodiffTensor":
        return self._binary_op(other, "div")

    def __rtruediv__(self, other: Any) -> "AutodiffTensor":
        return self._coerce_operand(other)._binary_op(self, "div")

    def __matmul__(self, other: Any) -> "AutodiffTensor":
        return self._binary_op(other, "matmul")

    def __rmatmul__(self, other: Any) -> "AutodiffTensor":
        return self._coerce_operand(other)._binary_op(self, "matmul")

    def __pow__(self, power: Any) -> "AutodiffTensor":
        if isinstance(power, AutodiffTensor):
            raise TypeError("AutodiffTensor only supports scalar exponents")
        return self._unary_op("pow_scalar", scalar_cache=float(power))

    def sum(self) -> "AutodiffTensor":
        return self._unary_op("sum")

    def mean(self) -> "AutodiffTensor":
        return self._unary_op("mean")

    def relu(self) -> "AutodiffTensor":
        return self._unary_op("relu")

    def sigmoid(self) -> "AutodiffTensor":
        return self._unary_op("sigmoid")

    def tanh(self) -> "AutodiffTensor":
        return self._unary_op("tanh")

    def exp(self) -> "AutodiffTensor":
        return self._unary_op("exp")

    def log(self) -> "AutodiffTensor":
        return self._unary_op("log")

    def _topological_order(self) -> list["AutodiffTensor"]:
        ordered: list[AutodiffTensor] = []
        visited: set[int] = set()

        def visit(node: "AutodiffTensor") -> None:
            marker = id(node)
            if marker in visited:
                return
            visited.add(marker)
            for dep in node._deps:
                visit(dep)
            ordered.append(node)

        visit(self)
        return ordered

    def _graph_depth(self) -> int:
        if not self._deps:
            return 0
        return 1 + max(dep._graph_depth() for dep in self._deps)


def hala_ml_autodiff_tensor(
    data: Any,
    *,
    requires_grad: bool = False,
    label: str | None = None,
    backend: str | None = None,
) -> AutodiffTensor:
    return AutodiffTensor(
        data,
        requires_grad=requires_grad,
        label=label,
        backend=backend,
    )


def hala_ml_autodiff_tensor_scalar(
    value: float,
    *,
    requires_grad: bool = False,
    label: str | None = None,
    backend: str | None = None,
) -> AutodiffTensor:
    return AutodiffTensor.scalar(
        value,
        requires_grad=requires_grad,
        label=label,
        backend=backend,
    )


def hala_ml_autodiff_sgd_step(
    parameters: Sequence[AutodiffTensor],
    learning_rate: float,
    weight_decay: float = 0.0,
) -> None:
    for parameter in parameters:
        parameter.sgd_step(learning_rate, weight_decay)


def _autodiff_linear_regression_native_fit(
    X: np.ndarray,
    y: np.ndarray,
    config: AutodiffLinearRegressionTrainConfig,
) -> AutodiffLinearRegressionFitResult:
    lib = _autodiff_native_library()
    if lib is None or getattr(lib, "hala_ml_autodiff_linear_reg_fit", None) is None:
        raise RuntimeError("native autodiff linear-regression fit is not available")

    native_config = _HalaTrainConfig(
        learning_rate=_ctypes.c_double(config.learning_rate),
        max_iterations=_ctypes.c_int32(config.max_iterations),
        tolerance=_ctypes.c_double(config.tolerance),
        reg_lambda=_ctypes.c_double(config.reg_lambda),
        batch_size=_ctypes.c_int32(config.batch_size),
        random_seed=_ctypes.c_uint64(config.random_seed),
        fit_intercept=_ctypes.c_int32(1 if config.fit_intercept else 0),
    )
    native_report = _HalaMlAutodiffLinearRegressionFitReport()
    native_model = None
    x_handle, _ = _autodiff_hala_array_from_numpy(lib, X)
    y_handle, _ = _autodiff_hala_array_from_numpy(lib, y)

    try:
        _autodiff_clear_error(lib)
        native_model = lib.hala_ml_autodiff_linear_reg_fit(
            x_handle,
            y_handle,
            _ctypes.byref(native_config),
            _ctypes.byref(native_report),
        )
        if not native_model:
            _autodiff_raise_native_error(
                "failed to fit autodiff linear regression",
                lib=lib,
            )
        return AutodiffLinearRegressionFitResult(
            model=_autodiff_decode_native_linear_regression_model(native_model),
            report=_autodiff_decode_native_linear_regression_fit_report(
                native_report,
                lib=lib,
                backend="c_ctypes",
            ),
        )
    finally:
        if native_model and getattr(lib, "hala_linear_reg_destroy", None) is not None:
            lib.hala_linear_reg_destroy(native_model)
        release_report = getattr(lib, "hala_ml_autodiff_linear_regression_fit_report_release", None)
        if release_report is not None:
            release_report(_ctypes.byref(native_report))
        _autodiff_hala_array_decref(lib, y_handle)
        _autodiff_hala_array_decref(lib, x_handle)


def _autodiff_linear_regression_python_fit(
    X: np.ndarray,
    y: np.ndarray,
    config: AutodiffLinearRegressionTrainConfig,
    *,
    backend: str,
) -> AutodiffLinearRegressionFitResult:
    sample_count, feature_count = X.shape
    batch_size = sample_count if config.batch_size <= 0 or config.batch_size >= sample_count else config.batch_size
    permutation = np.arange(sample_count, dtype=np.int64)
    rng = np.random.default_rng(config.random_seed)
    fit_intercept = bool(config.fit_intercept)

    weight = hala_ml_autodiff_tensor(
        np.zeros((feature_count, 1), dtype=np.float64),
        requires_grad=True,
        label="linear_regression_weight",
        backend=backend,
    )
    bias = hala_ml_autodiff_tensor_scalar(
        0.0,
        requires_grad=fit_intercept,
        label="linear_regression_bias",
        backend=backend,
    )

    initial_loss = _autodiff_linear_regression_mse(X, y, weight.numpy().reshape(-1), bias.item())
    previous_epoch_loss = initial_loss
    best_loss = initial_loss
    current_epoch_loss = initial_loss
    epochs_completed = 0

    for epoch in range(config.max_iterations):
        if batch_size < sample_count:
            rng.shuffle(permutation)

        for start in range(0, sample_count, batch_size):
            if batch_size == sample_count:
                batch_X = X
                batch_y = y
            else:
                batch_indices = permutation[start : start + batch_size]
                batch_X = X[batch_indices]
                batch_y = y[batch_indices]

            weight.zero_grad()
            if fit_intercept:
                bias.zero_grad()
            x_tensor = hala_ml_autodiff_tensor(
                batch_X,
                requires_grad=False,
                label="linear_regression_inputs",
                backend=backend,
            )
            y_tensor = hala_ml_autodiff_tensor(
                batch_y.reshape(-1, 1),
                requires_grad=False,
                label="linear_regression_targets",
                backend=backend,
            )
            loss = ((((x_tensor @ weight) + bias) - y_tensor) ** 2.0).mean()
            loss.backward()
            weight.sgd_step(config.learning_rate, config.reg_lambda)
            if fit_intercept:
                bias.sgd_step(config.learning_rate, 0.0)

        intercept = bias.item() if fit_intercept else 0.0

        current_epoch_loss = _autodiff_linear_regression_mse(
            X,
            y,
            weight.numpy().reshape(-1),
            intercept,
        )
        if not np.isfinite(current_epoch_loss):
            raise RuntimeError("autodiff linear-regression fit produced a non-finite loss")
        epochs_completed = epoch + 1
        if current_epoch_loss < best_loss:
            best_loss = current_epoch_loss
        if abs(previous_epoch_loss - current_epoch_loss) <= config.tolerance:
            break
        previous_epoch_loss = current_epoch_loss

    eval_x = hala_ml_autodiff_tensor(
        X,
        requires_grad=False,
        label="linear_regression_inputs",
        backend=backend,
    )
    eval_y = hala_ml_autodiff_tensor(
        y.reshape(-1, 1),
        requires_grad=False,
        label="linear_regression_targets",
        backend=backend,
    )
    eval_loss = ((((eval_x @ weight) + bias) - eval_y) ** 2.0).mean()
    eval_loss.forward()
    weight.zero_grad()
    if fit_intercept:
        bias.zero_grad()
    eval_loss.backward()
    trace = eval_loss.capture_backpropagation_trace("autodiff_linear_regression_training")
    derivative_report = eval_loss.check_derivative_consistency(
        weight,
        graph_id="autodiff_linear_regression_training",
        eps=1.0e-6,
        tol_abs=1.0e-8,
        tol_rel=1.0e-6,
    )
    if not derivative_report.passed:
        raise RuntimeError("autodiff linear-regression derivative consistency check failed")
    gradient_object = weight.capture_gradient_object("linear_regression_weight")
    snapshot = eval_loss.capture_graph_snapshot("autodiff_linear_regression_training")

    coefficients = np.ascontiguousarray(weight.numpy().reshape(-1), dtype=np.float64)
    intercept = bias.item() if fit_intercept else 0.0
    _, mse, r_squared = _autodiff_linear_regression_metrics(X, y, coefficients, intercept)
    model = AutodiffLinearRegressionModel(
        coef_=coefficients,
        intercept_=intercept,
        r_squared=r_squared,
        mse=mse,
        backend=backend,
    )
    report = AutodiffLinearRegressionFitReport(
        epochs_completed=epochs_completed,
        initial_loss=initial_loss,
        final_loss=current_epoch_loss,
        best_loss=best_loss,
        final_gradient_object=gradient_object,
        final_backpropagation_trace=trace,
        final_derivative_consistency_report=derivative_report,
        final_computation_graph_snapshot=snapshot,
        status=0,
        status_name=_autodiff_status_name(0),
        backend=backend,
    )
    return AutodiffLinearRegressionFitResult(model=model, report=report)


def hala_ml_autodiff_linear_reg_fit(
    X: Any,
    y: Any,
    *,
    config: AutodiffLinearRegressionTrainConfig | Mapping[str, Any] | None = None,
    backend: str | None = None,
) -> AutodiffLinearRegressionFitResult:
    """Fit a single-output linear regression model through the autodiff surface."""

    normalized_config = _autodiff_linear_regression_config(config)
    features, targets = _autodiff_linear_regression_training_arrays(X, y)
    selected_backend = _autodiff_default_backend(backend)
    lib = _autodiff_native_library() if selected_backend == "c_ctypes" else None

    if selected_backend == "c_ctypes" and lib is not None:
        if getattr(lib, "hala_ml_autodiff_linear_reg_fit", None) is not None:
            return _autodiff_linear_regression_native_fit(features, targets, normalized_config)

    return _autodiff_linear_regression_python_fit(
        features,
        targets,
        normalized_config,
        backend=selected_backend,
    )


def _autodiff_binary_logistic_regression_native_fit(
    X: np.ndarray,
    y: np.ndarray,
    config: AutodiffBinaryLogisticRegressionTrainConfig,
) -> AutodiffBinaryLogisticRegressionFitResult:
    lib = _autodiff_native_library()
    if lib is None or getattr(lib, "hala_ml_autodiff_binary_logistic_reg_fit", None) is None:
        raise RuntimeError("native autodiff binary-logistic fit is not available")

    native_config = _HalaTrainConfig(
        learning_rate=_ctypes.c_double(config.learning_rate),
        max_iterations=_ctypes.c_int32(config.max_iterations),
        tolerance=_ctypes.c_double(config.tolerance),
        reg_lambda=_ctypes.c_double(config.reg_lambda),
        batch_size=_ctypes.c_int32(config.batch_size),
        random_seed=_ctypes.c_uint64(config.random_seed),
        fit_intercept=_ctypes.c_int32(1 if config.fit_intercept else 0),
    )
    native_report = _HalaMlAutodiffBinaryLogisticRegressionFitReport()
    native_model = None
    x_handle, _ = _autodiff_hala_array_from_numpy(lib, X)
    y_handle, _ = _autodiff_hala_array_from_numpy(lib, y)

    try:
        _autodiff_clear_error(lib)
        native_model = lib.hala_ml_autodiff_binary_logistic_reg_fit(
            x_handle,
            y_handle,
            _ctypes.byref(native_config),
            _ctypes.byref(native_report),
        )
        if not native_model:
            _autodiff_raise_native_error(
                "failed to fit autodiff binary logistic regression",
                lib=lib,
            )
        report = _autodiff_decode_native_binary_logistic_regression_fit_report(
            native_report,
            lib=lib,
            backend="c_ctypes",
        )
        return AutodiffBinaryLogisticRegressionFitResult(
            model=_autodiff_decode_native_binary_logistic_regression_model(
                native_model,
                training_accuracy=report.final_accuracy,
                training_loss=report.final_loss,
            ),
            report=report,
        )
    finally:
        if native_model and getattr(lib, "hala_logistic_reg_destroy", None) is not None:
            lib.hala_logistic_reg_destroy(native_model)
        release_report = getattr(
            lib,
            "hala_ml_autodiff_binary_logistic_regression_fit_report_release",
            None,
        )
        if release_report is not None:
            release_report(_ctypes.byref(native_report))
        _autodiff_hala_array_decref(lib, y_handle)
        _autodiff_hala_array_decref(lib, x_handle)


def _autodiff_binary_logistic_regression_python_fit(
    X: np.ndarray,
    y: np.ndarray,
    config: AutodiffBinaryLogisticRegressionTrainConfig,
    *,
    backend: str,
) -> AutodiffBinaryLogisticRegressionFitResult:
    sample_count, feature_count = X.shape
    batch_size = sample_count if config.batch_size <= 0 or config.batch_size >= sample_count else config.batch_size
    permutation = np.arange(sample_count, dtype=np.int64)
    rng = np.random.default_rng(config.random_seed)
    fit_intercept = bool(config.fit_intercept)

    weight = hala_ml_autodiff_tensor(
        np.zeros((feature_count, 1), dtype=np.float64),
        requires_grad=True,
        label="binary_logistic_weight",
        backend=backend,
    )
    bias = hala_ml_autodiff_tensor_scalar(
        0.0,
        requires_grad=fit_intercept,
        label="binary_logistic_bias",
        backend=backend,
    )

    initial_loss = _autodiff_binary_logistic_regression_loss(
        X,
        y,
        weight.numpy().reshape(-1),
        bias.item(),
    )
    previous_epoch_loss = initial_loss
    best_loss = initial_loss
    current_epoch_loss = initial_loss
    current_accuracy = _autodiff_binary_logistic_regression_accuracy(
        X,
        y,
        weight.numpy().reshape(-1),
        bias.item(),
    )
    epochs_completed = 0

    for epoch in range(config.max_iterations):
        if batch_size < sample_count:
            rng.shuffle(permutation)

        for start in range(0, sample_count, batch_size):
            if batch_size == sample_count:
                batch_X = X
                batch_y = y
            else:
                batch_indices = permutation[start : start + batch_size]
                batch_X = X[batch_indices]
                batch_y = y[batch_indices]

            weight.zero_grad()
            if fit_intercept:
                bias.zero_grad()
            x_tensor = hala_ml_autodiff_tensor(
                batch_X,
                requires_grad=False,
                label="binary_logistic_inputs",
                backend=backend,
            )
            y_tensor = hala_ml_autodiff_tensor(
                batch_y.reshape(-1, 1),
                requires_grad=False,
                label="binary_logistic_targets",
                backend=backend,
            )
            probabilities = ((x_tensor @ weight) + bias).sigmoid()
            loss = -(
                (y_tensor * probabilities.log())
                + ((1.0 - y_tensor) * (1.0 - probabilities).log())
            ).mean()
            loss.backward()
            weight.sgd_step(config.learning_rate, config.reg_lambda)
            if fit_intercept:
                bias.sgd_step(config.learning_rate, 0.0)

        coefficients = weight.numpy().reshape(-1)
        intercept = bias.item() if fit_intercept else 0.0
        current_epoch_loss = _autodiff_binary_logistic_regression_loss(
            X,
            y,
            coefficients,
            intercept,
        )
        if not np.isfinite(current_epoch_loss):
            raise RuntimeError("autodiff binary-logistic fit produced a non-finite loss")
        current_accuracy = _autodiff_binary_logistic_regression_accuracy(
            X,
            y,
            coefficients,
            intercept,
        )
        epochs_completed = epoch + 1
        if current_epoch_loss < best_loss:
            best_loss = current_epoch_loss
        if abs(previous_epoch_loss - current_epoch_loss) <= config.tolerance:
            break
        previous_epoch_loss = current_epoch_loss

    eval_x = hala_ml_autodiff_tensor(
        X,
        requires_grad=False,
        label="binary_logistic_inputs",
        backend=backend,
    )
    eval_y = hala_ml_autodiff_tensor(
        y.reshape(-1, 1),
        requires_grad=False,
        label="binary_logistic_targets",
        backend=backend,
    )
    eval_probabilities = ((eval_x @ weight) + bias).sigmoid()
    eval_loss = -(
        (eval_y * eval_probabilities.log())
        + ((1.0 - eval_y) * (1.0 - eval_probabilities).log())
    ).mean()
    eval_loss.forward()
    weight.zero_grad()
    if fit_intercept:
        bias.zero_grad()
    eval_loss.backward()
    trace = eval_loss.capture_backpropagation_trace("autodiff_binary_logistic_training")
    derivative_report = eval_loss.check_derivative_consistency(
        weight,
        graph_id="autodiff_binary_logistic_training",
        eps=1.0e-6,
        tol_abs=1.0e-8,
        tol_rel=1.0e-6,
    )
    if not derivative_report.passed:
        raise RuntimeError("autodiff binary-logistic derivative consistency check failed")
    gradient_object = weight.capture_gradient_object("binary_logistic_weight")
    snapshot = eval_loss.capture_graph_snapshot("autodiff_binary_logistic_training")

    coefficients = np.ascontiguousarray(weight.numpy().reshape(-1), dtype=np.float64)
    intercept = bias.item() if fit_intercept else 0.0
    accuracy = _autodiff_binary_logistic_regression_accuracy(X, y, coefficients, intercept)
    model = AutodiffBinaryLogisticRegressionModel(
        coef_=coefficients,
        intercept_=intercept,
        accuracy=accuracy,
        loss=current_epoch_loss,
        backend=backend,
    )
    report = AutodiffBinaryLogisticRegressionFitReport(
        epochs_completed=epochs_completed,
        initial_loss=initial_loss,
        final_loss=current_epoch_loss,
        best_loss=best_loss,
        final_accuracy=accuracy,
        final_gradient_object=gradient_object,
        final_backpropagation_trace=trace,
        final_derivative_consistency_report=derivative_report,
        final_computation_graph_snapshot=snapshot,
        status=0,
        status_name=_autodiff_status_name(0),
        backend=backend,
    )
    return AutodiffBinaryLogisticRegressionFitResult(model=model, report=report)


def hala_ml_autodiff_binary_logistic_reg_fit(
    X: Any,
    y: Any,
    *,
    config: AutodiffBinaryLogisticRegressionTrainConfig | Mapping[str, Any] | None = None,
    backend: str | None = None,
) -> AutodiffBinaryLogisticRegressionFitResult:
    """Fit a binary logistic regression model through the autodiff surface."""

    normalized_config = _autodiff_binary_logistic_regression_config(config)
    features, targets = _autodiff_binary_logistic_regression_training_arrays(X, y)
    selected_backend = _autodiff_default_backend(backend)
    lib = _autodiff_native_library() if selected_backend == "c_ctypes" else None

    if selected_backend == "c_ctypes" and lib is not None:
        if getattr(lib, "hala_ml_autodiff_binary_logistic_reg_fit", None) is not None:
            return _autodiff_binary_logistic_regression_native_fit(
                features,
                targets,
                normalized_config,
            )

    return _autodiff_binary_logistic_regression_python_fit(
        features,
        targets,
        normalized_config,
        backend=selected_backend,
    )


def _autodiff_multiclass_logistic_regression_native_fit(
    X: np.ndarray,
    y: np.ndarray,
    n_classes: int,
    config: AutodiffMulticlassLogisticRegressionTrainConfig,
) -> AutodiffMulticlassLogisticRegressionFitResult:
    lib = _autodiff_native_library()
    if lib is None or getattr(lib, "hala_ml_autodiff_multiclass_logistic_reg_fit", None) is None:
        raise RuntimeError("native autodiff multiclass-logistic fit is not available")

    native_config = _HalaTrainConfig(
        learning_rate=_ctypes.c_double(config.learning_rate),
        max_iterations=_ctypes.c_int32(config.max_iterations),
        tolerance=_ctypes.c_double(config.tolerance),
        reg_lambda=_ctypes.c_double(config.reg_lambda),
        batch_size=_ctypes.c_int32(config.batch_size),
        random_seed=_ctypes.c_uint64(config.random_seed),
        fit_intercept=_ctypes.c_int32(1 if config.fit_intercept else 0),
    )
    native_report = _HalaMlAutodiffMulticlassLogisticRegressionFitReport()
    native_model = None
    x_handle, _ = _autodiff_hala_array_from_numpy(lib, X)
    y_handle, _ = _autodiff_hala_array_from_numpy(lib, y)

    try:
        _autodiff_clear_error(lib)
        native_model = lib.hala_ml_autodiff_multiclass_logistic_reg_fit(
            x_handle,
            y_handle,
            _ctypes.c_int32(int(n_classes)),
            _ctypes.byref(native_config),
            _ctypes.byref(native_report),
        )
        if not native_model:
            _autodiff_raise_native_error(
                "failed to fit autodiff multiclass logistic regression",
                lib=lib,
            )
        report = _autodiff_decode_native_multiclass_logistic_regression_fit_report(
            native_report,
            lib=lib,
            backend="c_ctypes",
        )
        return AutodiffMulticlassLogisticRegressionFitResult(
            model=_autodiff_decode_native_multiclass_logistic_regression_model(
                native_model,
                training_accuracy=report.final_accuracy,
                training_loss=report.final_loss,
            ),
            report=report,
        )
    finally:
        if native_model and getattr(lib, "hala_logistic_reg_destroy", None) is not None:
            lib.hala_logistic_reg_destroy(native_model)
        release_report = getattr(
            lib,
            "hala_ml_autodiff_multiclass_logistic_regression_fit_report_release",
            None,
        )
        if release_report is not None:
            release_report(_ctypes.byref(native_report))
        _autodiff_hala_array_decref(lib, y_handle)
        _autodiff_hala_array_decref(lib, x_handle)


def _autodiff_multiclass_logistic_regression_python_fit(
    X: np.ndarray,
    y: np.ndarray,
    n_classes: int,
    config: AutodiffMulticlassLogisticRegressionTrainConfig,
    *,
    backend: str,
) -> AutodiffMulticlassLogisticRegressionFitResult:
    sample_count, feature_count = X.shape
    batch_size = (
        sample_count
        if config.batch_size <= 0 or config.batch_size >= sample_count
        else config.batch_size
    )
    permutation = np.arange(sample_count, dtype=np.int64)
    rng = np.random.default_rng(config.random_seed)
    fit_intercept = bool(config.fit_intercept)
    ones_tensor = hala_ml_autodiff_tensor(
        np.ones((n_classes, 1), dtype=np.float64),
        requires_grad=False,
        label="multiclass_logistic_ones",
        backend=backend,
    )

    weight = hala_ml_autodiff_tensor(
        np.zeros((feature_count, n_classes), dtype=np.float64),
        requires_grad=True,
        label="multiclass_logistic_weight",
        backend=backend,
    )
    bias = hala_ml_autodiff_tensor(
        np.zeros(n_classes, dtype=np.float64),
        requires_grad=fit_intercept,
        label="multiclass_logistic_bias",
        backend=backend,
    )

    initial_coef = np.zeros((n_classes, feature_count), dtype=np.float64)
    initial_intercept = np.zeros(n_classes, dtype=np.float64)
    initial_loss = _autodiff_multiclass_logistic_regression_loss(
        X,
        y,
        initial_coef,
        initial_intercept,
    )
    previous_epoch_loss = initial_loss
    best_loss = initial_loss
    current_epoch_loss = initial_loss
    current_accuracy = _autodiff_multiclass_logistic_regression_accuracy(
        X,
        y,
        initial_coef,
        initial_intercept,
    )
    epochs_completed = 0

    for epoch in range(config.max_iterations):
        if batch_size < sample_count:
            rng.shuffle(permutation)

        for start in range(0, sample_count, batch_size):
            if batch_size == sample_count:
                batch_X = X
                batch_y = y
            else:
                batch_indices = permutation[start : start + batch_size]
                batch_X = X[batch_indices]
                batch_y = y[batch_indices]

            batch_targets = np.zeros((batch_y.shape[0], n_classes), dtype=np.float64)
            batch_targets[np.arange(batch_y.shape[0]), batch_y.astype(np.int64)] = 1.0
            batch_shift = np.max(
                batch_X @ weight.numpy() + bias.numpy().reshape(1, -1),
                axis=1,
                keepdims=True,
            )

            weight.zero_grad()
            if fit_intercept:
                bias.zero_grad()
            x_tensor = hala_ml_autodiff_tensor(
                batch_X,
                requires_grad=False,
                label="multiclass_logistic_inputs",
                backend=backend,
            )
            y_tensor = hala_ml_autodiff_tensor(
                batch_targets,
                requires_grad=False,
                label="multiclass_logistic_targets",
                backend=backend,
            )
            shift_tensor = hala_ml_autodiff_tensor(
                np.ascontiguousarray(batch_shift, dtype=np.float64),
                requires_grad=False,
                label="multiclass_logistic_shift",
                backend=backend,
            )
            exp_logits = ((x_tensor @ weight) + bias - shift_tensor).exp()
            probabilities = exp_logits / (exp_logits @ ones_tensor)
            loss = -((y_tensor * probabilities.log()).sum() / float(batch_y.shape[0]))
            loss.backward()
            weight.sgd_step(config.learning_rate, config.reg_lambda)
            if fit_intercept:
                bias.sgd_step(config.learning_rate, 0.0)

        coefficients = np.ascontiguousarray(weight.numpy().T, dtype=np.float64)
        if fit_intercept:
            intercept = np.ascontiguousarray(bias.numpy().reshape(-1), dtype=np.float64)
        else:
            intercept = np.zeros(n_classes, dtype=np.float64)
        current_epoch_loss = _autodiff_multiclass_logistic_regression_loss(
            X,
            y,
            coefficients,
            intercept,
        )
        if not np.isfinite(current_epoch_loss):
            raise RuntimeError("autodiff multiclass-logistic fit produced a non-finite loss")
        current_accuracy = _autodiff_multiclass_logistic_regression_accuracy(
            X,
            y,
            coefficients,
            intercept,
        )
        epochs_completed = epoch + 1
        if current_epoch_loss < best_loss:
            best_loss = current_epoch_loss
        if abs(previous_epoch_loss - current_epoch_loss) <= config.tolerance:
            break
        previous_epoch_loss = current_epoch_loss

    eval_targets = np.zeros((sample_count, n_classes), dtype=np.float64)
    eval_targets[np.arange(sample_count), y.astype(np.int64)] = 1.0
    eval_shift = np.max(
        X @ weight.numpy() + bias.numpy().reshape(1, -1),
        axis=1,
        keepdims=True,
    )
    eval_x = hala_ml_autodiff_tensor(
        X,
        requires_grad=False,
        label="multiclass_logistic_inputs",
        backend=backend,
    )
    eval_y = hala_ml_autodiff_tensor(
        eval_targets,
        requires_grad=False,
        label="multiclass_logistic_targets",
        backend=backend,
    )
    eval_shift_tensor = hala_ml_autodiff_tensor(
        np.ascontiguousarray(eval_shift, dtype=np.float64),
        requires_grad=False,
        label="multiclass_logistic_shift",
        backend=backend,
    )
    eval_exp_logits = ((eval_x @ weight) + bias - eval_shift_tensor).exp()
    eval_probabilities = eval_exp_logits / (eval_exp_logits @ ones_tensor)
    eval_loss = -((eval_y * eval_probabilities.log()).sum() / float(sample_count))
    eval_loss.forward()
    weight.zero_grad()
    if fit_intercept:
        bias.zero_grad()
    eval_loss.backward()
    trace = eval_loss.capture_backpropagation_trace("autodiff_multiclass_logistic_training")
    derivative_report = eval_loss.check_derivative_consistency(
        weight,
        graph_id="autodiff_multiclass_logistic_training",
        eps=1.0e-6,
        tol_abs=1.0e-8,
        tol_rel=1.0e-6,
    )
    if not derivative_report.passed:
        raise RuntimeError("autodiff multiclass-logistic derivative consistency check failed")
    gradient_object = weight.capture_gradient_object("multiclass_logistic_weight")
    snapshot = eval_loss.capture_graph_snapshot("autodiff_multiclass_logistic_training")

    coefficients = np.ascontiguousarray(weight.numpy().T, dtype=np.float64)
    if fit_intercept:
        intercept = np.ascontiguousarray(bias.numpy().reshape(-1), dtype=np.float64)
    else:
        intercept = np.zeros(n_classes, dtype=np.float64)
    accuracy = _autodiff_multiclass_logistic_regression_accuracy(X, y, coefficients, intercept)
    model = AutodiffMulticlassLogisticRegressionModel(
        coef_=coefficients,
        intercept_=intercept,
        n_classes=int(n_classes),
        accuracy=accuracy,
        loss=current_epoch_loss,
        backend=backend,
    )
    report = AutodiffMulticlassLogisticRegressionFitReport(
        epochs_completed=epochs_completed,
        initial_loss=initial_loss,
        final_loss=current_epoch_loss,
        best_loss=best_loss,
        final_accuracy=accuracy,
        final_gradient_object=gradient_object,
        final_backpropagation_trace=trace,
        final_derivative_consistency_report=derivative_report,
        final_computation_graph_snapshot=snapshot,
        status=0,
        status_name=_autodiff_status_name(0),
        backend=backend,
    )
    return AutodiffMulticlassLogisticRegressionFitResult(model=model, report=report)


def hala_ml_autodiff_multiclass_logistic_reg_fit(
    X: Any,
    y: Any,
    n_classes: int,
    *,
    config: AutodiffMulticlassLogisticRegressionTrainConfig | Mapping[str, Any] | None = None,
    backend: str | None = None,
) -> AutodiffMulticlassLogisticRegressionFitResult:
    """Fit a multiclass logistic regression model through the autodiff surface."""

    normalized_config = _autodiff_multiclass_logistic_regression_config(config)
    class_count = int(n_classes)
    features, targets = _autodiff_multiclass_logistic_regression_training_arrays(
        X,
        y,
        class_count,
    )
    selected_backend = _autodiff_default_backend(backend)
    lib = _autodiff_native_library() if selected_backend == "c_ctypes" else None

    if selected_backend == "c_ctypes" and lib is not None:
        if getattr(lib, "hala_ml_autodiff_multiclass_logistic_reg_fit", None) is not None:
            return _autodiff_multiclass_logistic_regression_native_fit(
                features,
                targets,
                class_count,
                normalized_config,
            )

    return _autodiff_multiclass_logistic_regression_python_fit(
        features,
        targets,
        class_count,
        normalized_config,
        backend=selected_backend,
    )


__all__ = [
    "HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION",
    "HALA_ML_AUTODIFF_OBJECT_VERSION_TAG",
    "HALA_ML_AUTODIFF_FOUNDATION_PACKET",
    "HALA_ML_AUTODIFF_FOUNDATION_PACKET_ASSET",
    "HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET",
    "HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET",
    "HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET",
    "HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET",
    "HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET",
    "HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET",
    "HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET",
    "HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET",
    "HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET",
    "HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET",
    "HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET",
    "HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET",
    "HALA_ML_AUTODIFF_LEGACY_FOUNDATION_ASSET",
    "AutodiffStage",
    "AutodiffCommitmentLevel",
    "AutodiffGateDimension",
    "AutodiffGradientObject",
    "AutodiffBackpropagationTrace",
    "AutodiffDerivativeConsistencyReport",
    "AutodiffComputationGraphSnapshot",
    "AutodiffFormalObject",
    "AutodiffWorkflowContract",
    "AutodiffAcceptanceGate",
    "AutodiffSharedFoundationReusePoint",
    "AutodiffRelationshipContract",
    "AutodiffRoleContract",
    "AutodiffPromotionRule",
    "AutodiffHardwareLanePromotion",
    "AutodiffHardwarePromotionEvaluation",
    "AutodiffTemplateAsset",
    "AutodiffAssetPack",
    "AutodiffCapabilityContract",
    "AutodiffExternalBridgePlan",
    "AutodiffAcceptanceCase",
    "AutodiffIntegrationEntry",
    "AutodiffWorkspaceRoute",
    "AutodiffBinaryLogisticRegressionFitReport",
    "AutodiffBinaryLogisticRegressionFitResult",
    "AutodiffBinaryLogisticRegressionModel",
    "AutodiffBinaryLogisticRegressionTrainConfig",
    "AutodiffMulticlassLogisticRegressionFitReport",
    "AutodiffMulticlassLogisticRegressionFitResult",
    "AutodiffMulticlassLogisticRegressionModel",
    "AutodiffMulticlassLogisticRegressionTrainConfig",
    "AutodiffLinearRegressionFitReport",
    "AutodiffLinearRegressionFitResult",
    "AutodiffLinearRegressionModel",
    "AutodiffLinearRegressionTrainConfig",
    "AutodiffAcceptanceSamplePacket",
    "AutodiffAcceptanceEvaluation",
    "AutodiffAssetConsistencyReport",
    "AutodiffWorkspaceEntry",
    "AutodiffFoundationPacket",
    "AutodiffFormalObjectAsset",
    "AutodiffTensor",
    "hala_ml_autodiff_pack_to_json",
    "hala_ml_autodiff_write_asset",
    "hala_ml_autodiff_public_capabilities",
    "hala_ml_autodiff_internal_validation_capabilities",
    "hala_ml_autodiff_runtime_alignment",
    "hala_ml_autodiff_shared_foundation_alignment",
    "hala_ml_autodiff_shared_foundation_reuse_point_find",
    "hala_ml_autodiff_shared_foundation_reuse_points",
    "hala_ml_autodiff_documentation_assets",
    "hala_ml_autodiff_integration_targets",
    "hala_ml_autodiff_reference_profiles",
    "hala_ml_autodiff_hardware_evaluation_lanes",
    "hala_ml_autodiff_hardware_lane_promotion_find",
    "hala_ml_autodiff_hardware_lane_promotions",
    "hala_ml_autodiff_hardware_promotion_evaluation",
    "hala_ml_autodiff_stage_exit_criteria",
    "hala_ml_autodiff_formal_object_asset",
    "hala_ml_autodiff_formal_object_assets",
    "hala_ml_autodiff_formal_object_find",
    "hala_ml_autodiff_formal_objects",
    "hala_ml_autodiff_workflow_contract_find",
    "hala_ml_autodiff_workflow_contracts",
    "hala_ml_autodiff_relationship_contract_find",
    "hala_ml_autodiff_relationship_contracts",
    "hala_ml_autodiff_role_contract_find",
    "hala_ml_autodiff_role_contracts",
    "hala_ml_autodiff_acceptance_gates",
    "hala_ml_autodiff_acceptance_gate_find",
    "hala_ml_autodiff_asset_pack_find",
    "hala_ml_autodiff_asset_packs",
    "hala_ml_autodiff_capability_contract_find",
    "hala_ml_autodiff_capability_contracts",
    "hala_ml_autodiff_promotion_rule_find",
    "hala_ml_autodiff_promotion_rules",
    "hala_ml_autodiff_template_asset_find",
    "hala_ml_autodiff_template_assets",
    "hala_ml_autodiff_acceptance_cases",
    "hala_ml_autodiff_acceptance_case_find",
    "hala_ml_autodiff_integration_entry_find",
    "hala_ml_autodiff_integration_entries",
    "hala_ml_autodiff_external_bridge_plan",
    "hala_ml_autodiff_acceptance_evaluation",
    "hala_ml_autodiff_gradient_object",
    "hala_ml_autodiff_backpropagation_trace",
    "hala_ml_autodiff_derivative_consistency_report",
    "hala_ml_autodiff_computation_graph_snapshot",
    "hala_ml_autodiff_experiment_boundary_sample_packet",
    "hala_ml_autodiff_data_ingress_sample_packet",
    "hala_ml_autodiff_teaching_sample_packet",
    "hala_ml_autodiff_research_reproduction_sample_packet",
    "hala_ml_autodiff_training_sample_packet",
    "hala_ml_autodiff_acceptance_sample_packet",
    "hala_ml_autodiff_acceptance_sample_packets",
    "hala_ml_autodiff_asset_bundle",
    "hala_ml_autodiff_asset_json",
    "hala_ml_autodiff_asset_consistency_report",
    "hala_ml_autodiff_refresh_assets",
    "hala_ml_autodiff_surface_packet",
    "hala_ml_autodiff_workspace_entry",
    "hala_ml_autodiff_workspace_routes",
    "hala_ml_autodiff_workspace_route_find",
    "hala_ml_autodiff_foundation_packet",
    "hala_ml_autodiff_binary_logistic_reg_fit",
    "hala_ml_autodiff_multiclass_logistic_reg_fit",
    "hala_ml_autodiff_linear_reg_fit",
    "hala_ml_autodiff_tensor",
    "hala_ml_autodiff_tensor_scalar",
    "hala_ml_autodiff_sgd_step",
]
