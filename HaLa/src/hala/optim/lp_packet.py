"""Foundation-frozen LP objects, workflows, acceptance gates, and asset packs."""

from __future__ import annotations

import ctypes
import json
import math
import time
from dataclasses import dataclass, fields, replace
from enum import Enum
from functools import lru_cache
from pathlib import Path, PurePosixPath
from typing import Any, Dict, Optional, Sequence, Tuple

import numpy as np

from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from hala.numeric._surface import get_c_library as _get_c_lib

from .constrained import simplex_method


HALA_LP_FOUNDATION_PACKET = "P1-LP-001"
HALA_LP_MODEL_PACKET = "P1-LP-MODEL-001"
HALA_LP_RESULT_PACKET = "P1-LP-RESULT-001"
HALA_LP_LOG_PACKET = "P1-LP-LOG-001"
HALA_LP_SAMPLE_PACKET = "P1-LP-SAMPLE-001"
HALA_LP_ACCEPTANCE_REPORT_ID = "acceptance_report.lp.foundation"
HALA_LP_SCHEMA_VERSION = "lp.freeze.v1"
HALA_LP_VERSION_TAG = "hala.optim.lp.freeze.v1"
HALA_LP_STAGE = "foundation_frozen"
HALA_LP_NATIVE_BRIDGE_SIGNATURE = (
    "hala.optim.lp.freeze.v1/native-bridge-selftest-20260414-strict-csr-text-io"
)
_HALA_LP_FROZEN_NATIVE_BRIDGE_REASON = (
    "native bridge observation is intentionally disabled during foundation-frozen asset assembly"
)
_HALA_LP_TEXT_MAGIC = "HALA-LP/1"
_HALA_MPS_TEXT_MAGIC = "HALA-MPS/1"
_HALA_LP_BOUND_INF_TOKEN = "inf"
_HALA_LP_NAME_FALLBACK = "HALA_LP_MODEL"

HALA_LP_FOUNDATION_ASSET_PATH = "foundation_bundle/foundation_packet"
HALA_LP_FOUNDATION_BUNDLE_ASSET_PATH = "foundation_bundle"
HALA_LP_FORMAL_OBJECTS_ASSET_PATH = "foundation_bundle/formal_objects"
HALA_LP_OBJECT_SEMANTICS_ASSET_PATH = "foundation_bundle/object_semantics"
HALA_LP_WORKFLOWS_ASSET_PATH = "foundation_bundle/workflow_contracts"
HALA_LP_ACCEPTANCE_GATES_ASSET_PATH = "foundation_bundle/acceptance_gates"
HALA_LP_ACCEPTANCE_REPORT_ASSET_PATH = "foundation_bundle/acceptance_report"
HALA_LP_TEMPLATE_ASSET_PATH = "foundation_bundle/template_assets"
HALA_LP_TEMPLATE_BUNDLES_ASSET_PATH = "foundation_bundle/template_bundles"
HALA_LP_STAGE_DELIVERABLES_ASSET_PATH = "foundation_bundle/stage_deliverables"
HALA_LP_PROMOTION_RULES_ASSET_PATH = "foundation_bundle/promotion_rules"
HALA_LP_CAPABILITY_CONTRACTS_ASSET_PATH = "foundation_bundle/capability_contracts"
HALA_LP_EXTERNAL_BRIDGE_PLAN_ASSET_PATH = "foundation_bundle/external_bridge_plan"
HALA_LP_FIRST_USABLE_READINESS_REPORT_ASSET_PATH = (
    "foundation_bundle/first_usable_readiness_report"
)
HALA_LP_WORKSPACE_ROUTES_ASSET_PATH = "foundation_bundle/workspace_routes"
HALA_LP_ASSET_CATALOG_PATH = "foundation_bundle/asset_catalog"
HALA_LP_WORKSPACE_ENTRY_ASSET_PATH = "desktop_shell.workspace/lp_foundation_workspace_entry"
HALA_LP_MODEL_ASSET_PATH = "optimization_result_object_pack/lp_model_object"
HALA_LP_ARCHIVE_ASSET_PATH = "model_and_solve_log_cache_bundle/constraint_matrix_archive"
HALA_LP_BASIS_ASSET_PATH = "optimization_result_object_pack/basis_record"
HALA_LP_OPTIMALITY_ASSET_PATH = "optimization_result_object_pack/optimality_report"
HALA_LP_RESULT_ASSET_PATH = "optimization_result_object_pack/result_object_bundle"
HALA_LP_LOG_ASSET_PATH = "model_and_solve_log_cache_bundle/solve_log_cache_bundle"
HALA_LP_SAMPLE_ASSET_ROOT = "industrial_case_and_regression_sample_bundle"
HALA_LP_ACCEPTANCE_CASE_ASSET_ROOT = "industrial_case_and_regression_sample_bundle/acceptance_cases"
HALA_LP_WORKSPACE_ENTRY_ID = "workspace_entry.lp.foundation"
HALA_LP_DENSE_STORAGE_KIND = "dense_row_major"
HALA_LP_SPARSE_CSR_STORAGE_KIND = "sparse_csr"

_HALA_LP_CHECKED_IN_ALIAS_PATHS = {
    "foundation_packet.json": f"{HALA_LP_FOUNDATION_ASSET_PATH}/packet.json",
    "formal_objects.json": f"{HALA_LP_FORMAL_OBJECTS_ASSET_PATH}/catalog.json",
    "object_semantics.json": f"{HALA_LP_OBJECT_SEMANTICS_ASSET_PATH}/catalog.json",
    "workflow_contracts.json": f"{HALA_LP_WORKFLOWS_ASSET_PATH}/catalog.json",
    "acceptance_gates.json": f"{HALA_LP_ACCEPTANCE_GATES_ASSET_PATH}/catalog.json",
    "acceptance_report.json": f"{HALA_LP_ACCEPTANCE_REPORT_ASSET_PATH}/report.json",
    "template_assets.json": f"{HALA_LP_TEMPLATE_ASSET_PATH}/catalog.json",
    "template_bundles.json": f"{HALA_LP_TEMPLATE_BUNDLES_ASSET_PATH}/catalog.json",
    "stage_deliverables.json": f"{HALA_LP_STAGE_DELIVERABLES_ASSET_PATH}/catalog.json",
    "promotion_rules.json": f"{HALA_LP_PROMOTION_RULES_ASSET_PATH}/catalog.json",
    "capability_contracts.json": f"{HALA_LP_CAPABILITY_CONTRACTS_ASSET_PATH}/catalog.json",
    "external_bridge_plan.json": f"{HALA_LP_EXTERNAL_BRIDGE_PLAN_ASSET_PATH}/plan.json",
    "first_usable_readiness_report.json": (
        f"{HALA_LP_FIRST_USABLE_READINESS_REPORT_ASSET_PATH}/report.json"
    ),
    "workspace_routes.json": f"{HALA_LP_WORKSPACE_ROUTES_ASSET_PATH}/catalog.json",
    "workspace_entry.json": f"{HALA_LP_WORKSPACE_ENTRY_ASSET_PATH}/entry.json",
    "asset_catalog.json": f"{HALA_LP_ASSET_CATALOG_PATH}/catalog.json",
    "foundation_bundle.json": f"{HALA_LP_FOUNDATION_BUNDLE_ASSET_PATH}/bundle.json",
}

_HALA_LP_ASSET_KIND_FILE_NAMES = {
    "foundation_packet": ("packet.json",),
    "formal_object_catalog": ("catalog.json",),
    "object_semantic_contract_catalog": ("catalog.json",),
    "lp_model_object": ("object.json",),
    "constraint_matrix_archive": ("archive.json",),
    "basis_record": ("record.json",),
    "optimality_report": ("report.json",),
    "result_object_bundle": ("bundle.json",),
    "solve_log_cache_bundle": ("bundle.json",),
    "workflow_contract_catalog": ("catalog.json",),
    "acceptance_gate_catalog": ("catalog.json",),
    "acceptance_report": ("report.json",),
    "template_asset_catalog": ("catalog.json",),
    "template_bundle_catalog": ("catalog.json",),
    "stage_deliverable_catalog": ("catalog.json",),
    "capability_promotion_catalog": ("catalog.json",),
    "capability_contract_catalog": ("catalog.json",),
    "external_bridge_plan": ("plan.json",),
    "stage_readiness_report": ("report.json",),
    "workspace_route_catalog": ("catalog.json",),
    "workspace_entry": ("entry.json",),
    "asset_catalog": ("catalog.json",),
    "foundation_bundle": ("bundle.json",),
    "template_bundle": ("template_bundle.json",),
    "regression_sample_bundle": (
        "sample.json",
        "model.json",
        "result.json",
        "solve_log.json",
        "acceptance.json",
    ),
    "acceptance_case_bundle": ("case_bundle.json",),
}

_HALA_LP_TOP_LEVEL_MIRRORED_ASSET_KINDS = {
    "regression_sample_bundle",
}

_LP_CAPABILITY_REVISED_SIMPLEX = "revised_simplex_profile"
_LP_CAPABILITY_INTERIOR_POINT = "interior_point_profile"
_LP_CAPABILITY_QP_RESEARCH_TEMPLATE = "qp_research_reproduction_template"
_LP_CAPABILITY_AVX2_BATCH = "avx2_small_lp_qp_batch_candidate"
_LP_CAPABILITY_AVX512_BATCH = "avx512_dense_constraint_gradient_candidate"
_LP_CAPABILITY_CUDA_SUBPROBLEM = "cuda_subproblem_parallel_candidate"
_LP_CAPABILITY_EXTERNAL_BRIDGE = "external_bridge_exit_plan"

_LP_PUBLIC_OPERATIONS = (
    "lp_model_object",
    "constraint_matrix_archive",
    "basis_record",
    "optimality_report",
    "result_object_bundle",
    "solve_log_cache_bundle",
    "regression_sample_bundle",
    "acceptance_report",
    "workspace_entry",
)

_LP_PUBLIC_CAPABILITIES = (
    "formal_lp_model_object",
    "formal_constraint_matrix_archive",
    "formal_basis_record",
    "formal_optimality_report",
    "workflow_optimization_object_modeling_and_constraint_boundary_confirmation",
    "workflow_problem_data_preparation_and_model_loading",
    "workflow_solver_selection_and_stopping_criteria_configuration",
    "foundation_object_semantics_contracts",
    "public_linear_programming_teaching_template",
    "public_lp_regression_sample_bundle",
    "lp_acceptance_report",
    "lp_workspace_entry",
    "foundation_stage_deliverables",
    "lp_workspace_entry_routes",
)

_LP_INTERNAL_VALIDATION_CAPABILITIES = (
    _LP_CAPABILITY_REVISED_SIMPLEX,
    _LP_CAPABILITY_INTERIOR_POINT,
    _LP_CAPABILITY_QP_RESEARCH_TEMPLATE,
    "matlab_optimization_toolbox_workflow_reference",
    "gurobi_capability_threshold",
    "cplex_result_interpretation_threshold",
    _LP_CAPABILITY_AVX2_BATCH,
    _LP_CAPABILITY_AVX512_BATCH,
    _LP_CAPABILITY_CUDA_SUBPROBLEM,
    _LP_CAPABILITY_EXTERNAL_BRIDGE,
)

_LP_RUNTIME_ALIGNMENT = (
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
)

_LP_INTEGRATION_TARGETS = (
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space",
)

_LP_REFERENCE_PROFILES = (
    "matlab_optimization_toolbox_workflow_reference",
    "gurobi_capability_threshold",
    "cplex_result_interpretation_threshold",
)

_LP_HARDWARE_EVALUATION_LANES = (
    "scalar_frozen_path",
    _LP_CAPABILITY_AVX2_BATCH,
    _LP_CAPABILITY_AVX512_BATCH,
    _LP_CAPABILITY_CUDA_SUBPROBLEM,
)

_LP_EXTERNAL_BRIDGE_POLICY = {
    "external_bridge_scope": "internal_validation_only",
    "replacement_plan": "replace_external_bridge_with_self_developed_lp_qp_assets_before_first_usable_capability",
    "exit_condition": "all_public_workflows_run_through_hala_lp_frozen_objects_and_self_developed_solver_paths",
}

_LP_AUDIENCE = (
    "optimization_solver_algorithm_engineer",
    "optimization_solver_application_researcher",
)

_LP_WORKSPACE_PACKAGE_KINDS = (
    "optimization_result_object_pack",
    "model_and_solve_log_cache_bundle",
    "industrial_case_and_regression_sample_bundle",
)

_LP_WORKSPACE_REQUIRED_OBJECTS = (
    "lp_model_object",
    "constraint_matrix_archive",
    "basis_record",
    "optimality_report",
    "result_object_bundle",
    "solve_log_cache_bundle",
    "regression_sample_bundle",
)

_LP_SHARED_FOUNDATION_ALIGNMENT = {
    "runtime_error_model": "LP keeps the unified runtime error model and diagnostic tags as the only public failure semantics",
    "allocator_and_object_pool": "LP model objects, basis records, and solve-log caches stay on the shared allocator and object pool path",
    "array_tensor_sparse_container": "constraint archives and solver staging buffers must reuse shared array, tensor, and sparse containers",
    "numeric_special_core": "reduced-cost, feasibility, and report calculations must continue through the shared numeric and special-function core",
    "task_scheduler_and_workspace": "result objects, log bundles, acceptance reports, and sample packs must enter desktop shell, task scheduler, and project space through one formal workspace entry and route set",
}

_LP_REFERENCE_ALIGNMENT = {
    "workflow_reference": "MATLAB Optimization Toolbox",
    "capability_thresholds": ["Gurobi", "CPLEX"],
    "implementation_policy": "self_developed_primary",
}

_LP_STAGE_EXIT_CRITERIA = (
    "lp_model_object, constraint_matrix_archive, basis_record, and optimality_report remain schema-stable across long-horizon regression",
    "all three public workflows execute through shared runtime diagnostics and self-developed LP solver paths",
    "result_object_bundle, solve_log_cache_bundle, regression_sample_bundle, acceptance_report, and workspace_entry enter desktop shell workspace, task scheduler, and project space through formal routes",
    "internal-validation profiles and bridge policies remain scoped until their promotion rules are satisfied",
)


class HalaLpStage(str, Enum):
    FOUNDATION_FROZEN = HALA_LP_STAGE
    FIRST_USABLE = "first_usable_capability"
    CROSS_MODULE = "cross_module_coordination"
    PERFORMANCE_CLOSURE = "performance_closure"


class HalaLpCommitment(str, Enum):
    PUBLIC_MAINLINE = "public_mainline"
    INTERNAL_VALIDATION = "internal_validation"


class HalaLpGateDimension(str, Enum):
    FUNCTIONAL_COMPLETENESS = "functional_completeness"
    NUMERICAL_STABILITY = "numerical_stability"
    PERFORMANCE_CEILING = "performance_ceiling"


@dataclass(frozen=True)
class HalaLpFormalObject:
    object_id: str
    display_name: str
    asset_path: str
    commitment: HalaLpCommitment
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    schema_version: str = HALA_LP_SCHEMA_VERSION
    version_tag: str = HALA_LP_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpObjectSemanticContract:
    object_id: str
    display_name: str
    asset_path: str
    packet: str
    schema_version: str
    version_tag: str
    field_names: Tuple[str, ...]
    required_fields: Tuple[str, ...]
    version_semantics: Tuple[str, ...]
    parameter_semantics: Tuple[str, ...]
    result_semantics: Tuple[str, ...]
    shared_foundation_alignment: Tuple[str, ...]
    interpretation_notes: Tuple[str, ...]
    public: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpWorkflowContract:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    entrypoint: str
    output_bindings: Dict[str, str]
    commitment: HalaLpCommitment

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpAcceptanceGate:
    gate_id: str
    dimension: HalaLpGateDimension
    metric_id: str
    comparator: str
    threshold: float
    unit: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpTemplateAsset:
    template_id: str
    scenario: str
    workflow_id: str
    asset_path: str
    commitment: HalaLpCommitment
    reference_profile: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpAssetRecord:
    asset_id: str
    asset_kind: str
    packet: str
    asset_path: str
    workspace_targets: Tuple[str, ...]
    commitment: HalaLpCommitment

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpStageDeliverable:
    deliverable_id: str
    category: str
    asset_path: str
    stage: str
    commitment: HalaLpCommitment
    audience: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpPromotionRule:
    capability_id: str
    current_commitment: str
    target_commitment: str
    target_stage: str
    condition: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpCapabilityContract:
    capability_id: str
    governance_asset_path: str
    current_stage: HalaLpStage
    current_commitment: HalaLpCommitment
    public: bool
    target_commitment: Optional[str]
    target_stage: Optional[str]
    promotion_condition: Optional[str]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpWorkspaceRoute:
    route_id: str
    display_name: str
    target: str
    package_kinds: Tuple[str, ...]
    required_objects: Tuple[str, ...]
    commitment: HalaLpCommitment
    project_space_family: str
    scheduler_lane: str
    public: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpConstraintMatrixArchive:
    packet: str
    schema_version: str
    version_tag: str
    asset_path: str
    storage_kind: str
    n_rows: int
    n_cols: int
    nnz: int
    density: float
    row_names: Tuple[str, ...]
    column_names: Tuple[str, ...]
    values: Tuple[Tuple[float, ...], ...]
    row_ptr: Tuple[int, ...] = ()
    col_idx: Tuple[int, ...] = ()
    nonzero_values: Tuple[float, ...] = ()

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpModelObject:
    packet: str
    schema_version: str
    version_tag: str
    stage: str
    asset_path: str
    model_name: str
    objective_sense: str
    objective_offset: float
    objective: Tuple[float, ...]
    variable_names: Tuple[str, ...]
    lower_bounds: Tuple[float, ...]
    upper_bounds: Tuple[float, ...]
    constraint_types: Tuple[str, ...]
    constraint_lower: Tuple[float, ...]
    constraint_upper: Tuple[float, ...]
    constraint_archive: HalaLpConstraintMatrixArchive
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpStopCriteria:
    max_iter: int
    primal_tol: float
    dual_tol: float
    objective_tol: float
    time_limit_sec: float

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpSolverProfile:
    requested: str
    resolved: str
    commitment: HalaLpCommitment
    stopping_profile: str
    hardware_track: Tuple[str, ...]
    reference_profile: str
    reason: str
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpBasisRecord:
    asset_path: str
    basic_columns: Tuple[int, ...]
    raw_basic_columns: Tuple[int, ...]
    variable_status: Tuple[str, ...]
    constraint_status: Tuple[str, ...]
    valid: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpOptimalityReport:
    asset_path: str
    primal_objective: float
    dual_objective: float
    duality_gap: float
    relative_gap: float
    max_primal_violation: float
    sum_primal_violations: float
    n_primal_violations: int
    max_dual_violation: float
    basis_condition: float
    iterations: int
    solve_time_sec: float

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpSolveLogEntry:
    stage: str
    iteration: int
    objective: float
    max_primal_violation: float
    duality_gap: float
    elapsed_sec: float
    status: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpSolveLogCacheBundle:
    packet: str
    schema_version: str
    version_tag: str
    stage: str
    asset_path: str
    model_name: str
    workspace_targets: Tuple[str, ...]
    solver_profile: HalaLpSolverProfile
    entries: Tuple[HalaLpSolveLogEntry, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpResultObjectBundle:
    packet: str
    schema_version: str
    version_tag: str
    stage: str
    asset_path: str
    model: HalaLpModelObject
    solver_profile: HalaLpSolverProfile
    stop_criteria: HalaLpStopCriteria
    status: str
    message: str
    solution: Tuple[float, ...]
    objective_value: float
    row_activity: Tuple[float, ...]
    workspace_targets: Tuple[str, ...]
    acceptance_dimensions: Tuple[str, ...]
    basis_record: HalaLpBasisRecord
    optimality_report: HalaLpOptimalityReport
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpAcceptanceThresholds:
    require_success: bool
    max_primal_violation: float
    max_objective_error: float
    max_solution_error: float
    max_runtime_sec: float
    max_iterations: int

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpRegressionSample:
    packet: str
    schema_version: str
    version_tag: str
    stage: str
    asset_path: str
    name: str
    scenario: str
    reference_profile: str
    model: HalaLpModelObject
    expected_solution: Tuple[float, ...]
    expected_objective: float
    thresholds: HalaLpAcceptanceThresholds
    tags: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpAcceptanceResult:
    passed: bool
    objective_error: float
    solution_error: float
    runtime_sec: float
    iterations: int
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpAcceptanceGateResult:
    gate_id: str
    dimension: HalaLpGateDimension
    metric_id: str
    comparator: str
    threshold: float
    observed_value: float
    unit: str
    passed: bool
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpAcceptanceReport:
    packet: str
    schema_version: str
    version_tag: str
    stage: str
    report_id: str
    asset_path: str
    case_ids: Tuple[str, ...]
    passed_case_ids: Tuple[str, ...]
    failed_case_ids: Tuple[str, ...]
    passed: bool
    formal_object_coverage_ratio: float
    workflow_coverage_ratio: float
    workflow_output_coverage_ratio: float
    workspace_route_coverage_ratio: float
    max_primal_violation: float
    max_objective_error: float
    max_solution_error: float
    max_runtime_sec: float
    max_iterations: int
    gate_results: Tuple[HalaLpAcceptanceGateResult, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpWorkspaceEntry:
    packet: str
    schema_version: str
    version_tag: str
    stage: str
    entry_id: str
    asset_path: str
    display_name: str
    route_ids: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    package_kinds: Tuple[str, ...]
    required_objects: Tuple[str, ...]
    workflow_ids: Tuple[str, ...]
    public_sample_names: Tuple[str, ...]
    acceptance_report_id: str
    public: bool
    entry_tags: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpAcceptanceCaseBundle:
    case_id: str
    asset_path: str
    sample: HalaLpRegressionSample
    result: HalaLpResultObjectBundle
    log_bundle: HalaLpSolveLogCacheBundle
    acceptance: HalaLpAcceptanceResult

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpTemplateBundle:
    packet: str
    schema_version: str
    version_tag: str
    stage: str
    template_id: str
    asset_path: str
    scenario: str
    workflow_id: str
    commitment: HalaLpCommitment
    reference_profile: str
    audience: Tuple[str, ...]
    frozen_object_bindings: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    default_solver_profile: HalaLpSolverProfile
    default_stop_criteria: HalaLpStopCriteria
    model_blueprint: Dict[str, Any]
    acceptance_dimensions: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpFoundationPacket:
    packet: str
    schema_version: str
    version_tag: str
    stage: str
    asset_path: str
    public_operations: Tuple[str, ...]
    public_commitments: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_only: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    workflow_bindings: Tuple[str, ...]
    frozen_objects: Tuple[str, ...]
    asset_packets: Tuple[str, ...]
    sample_names: Tuple[str, ...]
    runtime_alignment: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    reference_profiles: Tuple[str, ...]
    hardware_evaluation_lanes: Tuple[str, ...]
    acceptance_gates: Tuple[HalaLpAcceptanceGate, ...]
    template_assets: Tuple[HalaLpTemplateAsset, ...]
    stage_deliverables: Tuple[HalaLpStageDeliverable, ...]
    promotion_rules: Tuple[HalaLpPromotionRule, ...]
    capability_contracts: Tuple[HalaLpCapabilityContract, ...]
    acceptance_report_id: str
    acceptance_report_asset_path: str
    workspace_entry_id: str
    workspace_entry_asset_path: str
    workspace_routes: Tuple[HalaLpWorkspaceRoute, ...]
    shared_foundation_alignment: Dict[str, str]
    reference_alignment: Dict[str, Any]
    stage_exit_criteria: Tuple[str, ...]
    asset_records: Tuple[HalaLpAssetRecord, ...]
    external_bridge_policy: Dict[str, str]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpFoundationBundle:
    foundation_packet: HalaLpFoundationPacket
    formal_objects: Tuple[HalaLpFormalObject, ...]
    object_semantics: Tuple[HalaLpObjectSemanticContract, ...]
    workflow_contracts: Tuple[HalaLpWorkflowContract, ...]
    regression_samples: Tuple[HalaLpRegressionSample, ...]
    template_assets: Tuple[HalaLpTemplateAsset, ...]
    template_bundles: Tuple[HalaLpTemplateBundle, ...]
    stage_deliverables: Tuple[HalaLpStageDeliverable, ...]
    promotion_rules: Tuple[HalaLpPromotionRule, ...]
    capability_contracts: Tuple[HalaLpCapabilityContract, ...]
    workspace_routes: Tuple[HalaLpWorkspaceRoute, ...]
    asset_records: Tuple[HalaLpAssetRecord, ...]
    acceptance_cases: Tuple[HalaLpAcceptanceCaseBundle, ...]
    acceptance_report: HalaLpAcceptanceReport
    workspace_entry: HalaLpWorkspaceEntry
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpExternalBridgePlan:
    bridge_id: str
    active_bridge: str
    scope: Tuple[str, ...]
    replacement_stage: HalaLpStage
    replacement_plan: str
    exit_conditions: Tuple[str, ...]
    commitment: HalaLpCommitment
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = HALA_LP_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpFirstUsableReadinessReport:
    report_id: str
    current_stage: HalaLpStage
    target_stage: HalaLpStage
    target_stage_focus: str
    status: str
    acceptance_all_passed: bool
    formal_object_coverage_ratio: float
    workflow_coverage_ratio: float
    workflow_output_coverage_ratio: float
    workspace_route_coverage_ratio: float
    public_capability_count: int
    internal_validation_capability_count: int
    deliverable_count: int
    integration_target_count: int
    reference_profile_count: int
    hardware_evaluation_lane_count: int
    native_shadow_case_count: int
    native_shadow_match_case_count: int
    native_shadow_match_ratio: float
    pending_promotion_capability_ids: Tuple[str, ...]
    blocking_bridge_ids: Tuple[str, ...]
    blocking_reasons: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = HALA_LP_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaLpFrozenAssetFile:
    asset_name: str
    relative_path: str
    logical_asset_id: str
    asset_kind: str
    packet: str
    commitment: HalaLpCommitment
    stage: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


class _C_HalaSolveLogEntry(ctypes.Structure):
    _fields_ = [
        ("iteration", ctypes.c_int32),
        ("primal_obj", ctypes.c_double),
        ("dual_obj", ctypes.c_double),
        ("primal_infeas", ctypes.c_double),
        ("dual_infeas", ctypes.c_double),
        ("gap", ctypes.c_double),
        ("elapsed_sec", ctypes.c_double),
        ("n_feval", ctypes.c_int32),
    ]


class _C_HalaSolveLog(ctypes.Structure):
    _fields_ = [
        ("entries", ctypes.POINTER(_C_HalaSolveLogEntry)),
        ("count", ctypes.c_int64),
        ("capacity", ctypes.c_int64),
    ]


class _C_HalaSolveOptions(ctypes.Structure):
    _fields_ = [
        ("solver", ctypes.c_int32),
        ("max_iter", ctypes.c_int32),
        ("max_feval", ctypes.c_int32),
        ("tol_primal", ctypes.c_double),
        ("tol_dual", ctypes.c_double),
        ("tol_gap", ctypes.c_double),
        ("tol_obj", ctypes.c_double),
        ("time_limit", ctypes.c_double),
        ("verbose", ctypes.c_int32),
        ("threads", ctypes.c_int32),
        ("presolve", ctypes.c_int32),
        ("scaling", ctypes.c_int32),
        ("warm_start", ctypes.c_void_p),
        ("user_data", ctypes.c_void_p),
    ]


class _C_HalaSparseCsr(ctypes.Structure):
    _fields_ = [
        ("nrows", ctypes.c_int64),
        ("ncols", ctypes.c_int64),
        ("nnz", ctypes.c_int64),
        ("row_ptr", ctypes.POINTER(ctypes.c_int64)),
        ("col_idx", ctypes.POINTER(ctypes.c_int64)),
        ("values", ctypes.POINTER(ctypes.c_double)),
    ]


class _C_HalaLpModel(ctypes.Structure):
    _fields_ = [
        ("n", ctypes.c_int64),
        ("m", ctypes.c_int64),
        ("c", ctypes.POINTER(ctypes.c_double)),
        ("obj_offset", ctypes.c_double),
        ("sense", ctypes.c_int32),
        ("A", ctypes.POINTER(ctypes.c_double)),
        ("A_sparse", ctypes.POINTER(_C_HalaSparseCsr)),
        ("b_lower", ctypes.POINTER(ctypes.c_double)),
        ("b_upper", ctypes.POINTER(ctypes.c_double)),
        ("con_types", ctypes.POINTER(ctypes.c_int32)),
        ("lb", ctypes.POINTER(ctypes.c_double)),
        ("ub", ctypes.POINTER(ctypes.c_double)),
        ("var_names", ctypes.POINTER(ctypes.c_char_p)),
        ("con_names", ctypes.POINTER(ctypes.c_char_p)),
        ("model_name", ctypes.c_char_p),
        ("_pool", ctypes.c_void_p),
    ]


class _C_HalaLpOptimalityReport(ctypes.Structure):
    _fields_ = [
        ("max_primal_violation", ctypes.c_double),
        ("primal_violation_idx", ctypes.c_int64),
        ("sum_primal_violations", ctypes.c_double),
        ("n_primal_violations", ctypes.c_int32),
        ("max_dual_violation", ctypes.c_double),
        ("dual_violation_idx", ctypes.c_int64),
        ("sum_dual_violations", ctypes.c_double),
        ("n_dual_violations", ctypes.c_int32),
        ("max_comp_slack", ctypes.c_double),
        ("sum_comp_slack", ctypes.c_double),
        ("primal_obj", ctypes.c_double),
        ("dual_obj", ctypes.c_double),
        ("duality_gap", ctypes.c_double),
        ("relative_gap", ctypes.c_double),
        ("basis_condition", ctypes.c_double),
        ("n_degenerate_pivots", ctypes.c_int32),
        ("n_total_pivots", ctypes.c_int32),
        ("presolve_sec", ctypes.c_double),
        ("solve_sec", ctypes.c_double),
        ("postsolve_sec", ctypes.c_double),
    ]


class _C_HalaLpBasis(ctypes.Structure):
    _fields_ = [
        ("n", ctypes.c_int64),
        ("m", ctypes.c_int64),
        ("var_status", ctypes.POINTER(ctypes.c_int32)),
        ("con_status", ctypes.POINTER(ctypes.c_int32)),
        ("basic_vars", ctypes.POINTER(ctypes.c_int64)),
        ("valid", ctypes.c_int32),
    ]


class _C_HalaSolveResult(ctypes.Structure):
    _fields_ = [
        ("status", ctypes.c_int32),
        ("message", ctypes.c_char_p),
        ("x", ctypes.POINTER(ctypes.c_double)),
        ("n", ctypes.c_int64),
        ("obj_value", ctypes.c_double),
        ("dual_vars", ctypes.POINTER(ctypes.c_double)),
        ("reduced_costs", ctypes.POINTER(ctypes.c_double)),
        ("slack", ctypes.POINTER(ctypes.c_double)),
        ("m", ctypes.c_int64),
        ("n_iter", ctypes.c_int32),
        ("n_feval", ctypes.c_int32),
        ("solve_time_sec", ctypes.c_double),
        ("primal_infeas", ctypes.c_double),
        ("dual_infeas", ctypes.c_double),
        ("gap", ctypes.c_double),
        ("basis_status", ctypes.POINTER(ctypes.c_int32)),
        ("log", _C_HalaSolveLog),
        ("_pool", ctypes.c_void_p),
    ]


class _C_HalaLpResult(ctypes.Structure):
    _fields_ = [
        ("base", _C_HalaSolveResult),
        ("basis", _C_HalaLpBasis),
        ("report", _C_HalaLpOptimalityReport),
        ("row_activity", ctypes.POINTER(ctypes.c_double)),
        ("ranges_obj", ctypes.POINTER(ctypes.c_double)),
        ("ranges_rhs", ctypes.POINTER(ctypes.c_double)),
    ]


_C_HALA_STATUS_NAMES = {
    -8: "HALA_OPTIM_ILL_CONDITIONED",
    -7: "HALA_OPTIM_DUAL_INFEASIBLE",
    -6: "HALA_OPTIM_USER_ABORT",
    -5: "HALA_OPTIM_STALL",
    -4: "HALA_OPTIM_INVALID_MODEL",
    -3: "HALA_OPTIM_NUMERICAL_ERROR",
    -2: "HALA_OPTIM_UNBOUNDED",
    -1: "HALA_OPTIM_INFEASIBLE",
    0: "HALA_OPTIM_OK",
    1: "HALA_OPTIM_CONVERGED",
    2: "HALA_OPTIM_MAX_ITER",
    3: "HALA_OPTIM_MAX_FEVAL",
}
_C_HALA_SOLVER_BY_PROFILE = {
    "auto": 0,
    "simplex": 2,
    "dual-simplex": 2,
    "revised-simplex": 3,
    "interior-point": 4,
}
_C_HALA_CONSTRAINT_TYPES = {
    "eq": 0,
    "le": 1,
    "ge": 2,
    "range": 3,
}
_C_HALA_CONSTRAINT_TYPE_NAMES = {value: key for key, value in _C_HALA_CONSTRAINT_TYPES.items()}
_C_HALA_BASIS_STATUS = {
    0: "basic",
    1: "at_lower",
    2: "at_upper",
    3: "free",
    4: "fixed",
    5: "superbasic",
}
_LP_NATIVE_EXPORTS_CONFIGURED = False
_LP_NATIVE_BRIDGE_FAILURE_REASON: Optional[str] = None
_LP_NATIVE_MODEL_NAME_ALLOCATIONS: Dict[int, Tuple[int, ...]] = {}


def _plain_value(value: Any) -> Any:
    if isinstance(value, Enum):
        return value.value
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


def _canonical_elapsed_sec(value: float) -> float:
    del value
    return 0.0


def _ordered_unique_strings(values: Sequence[str]) -> Tuple[str, ...]:
    ordered: list[str] = []
    for raw_value in values:
        value = str(raw_value).strip()
        if not value or value in ordered:
            continue
        ordered.append(value)
    return tuple(ordered)


def _dataclass_field_names(cls: type[Any]) -> Tuple[str, ...]:
    return tuple(field.name for field in fields(cls))


def _diagnostic(code: str,
                severity: DiagnosticSeverity,
                message: str,
                **context: Any) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=severity, message=message, context=context)


def _names_or_default(names: Optional[Sequence[str]], count: int, prefix: str) -> Tuple[str, ...]:
    if names is None:
        return tuple(f"{prefix}{idx}" for idx in range(count))
    if len(names) != count:
        raise ValueError(f"name count mismatch: expected {count}, got {len(names)}")
    return tuple(str(name) for name in names)


def _as_tuple_vector(values: Sequence[float]) -> Tuple[float, ...]:
    array = np.asarray(values, dtype=np.float64)
    if array.ndim != 1:
        raise ValueError("expected a 1D vector")
    return tuple(float(item) for item in array)


def _as_tuple_matrix(values: Sequence[Sequence[float]]) -> Tuple[Tuple[float, ...], ...]:
    array = np.asarray(values, dtype=np.float64)
    if array.ndim != 2:
        raise ValueError("expected a 2D matrix")
    return tuple(tuple(float(item) for item in row) for row in array)


def _require_finite_array(values: np.ndarray, field_name: str) -> None:
    if not np.all(np.isfinite(values)):
        raise ValueError(f"{field_name} must contain only finite values")


def _require_finite_vector(values: Sequence[float], field_name: str) -> None:
    if any(not math.isfinite(float(value)) for value in values):
        raise ValueError(f"{field_name} must contain only finite values")


def _require_no_nan_vector(values: Sequence[float], field_name: str) -> None:
    if any(math.isnan(float(value)) for value in values):
        raise ValueError(f"{field_name} must not contain NaN")


def _canonical_constraint_type(raw_type: str) -> str:
    value = raw_type.strip().lower().replace("_", "-")
    aliases = {
        "eq": "eq",
        "equal": "eq",
        "le": "le",
        "<=": "le",
        "ge": "ge",
        ">=": "ge",
        "range": "range",
    }
    if value not in aliases:
        raise ValueError(f"unsupported constraint type: {raw_type}")
    return aliases[value]


def _coerce_constraint_types(lower: Tuple[float, ...],
                             upper: Tuple[float, ...],
                             constraint_types: Optional[Sequence[str]]) -> Tuple[str, ...]:
    if constraint_types is not None:
        if len(constraint_types) != len(lower):
            raise ValueError("constraint type count mismatch")
        return tuple(_canonical_constraint_type(item) for item in constraint_types)

    inferred = []
    for lo, hi in zip(lower, upper):
        if math.isfinite(lo) and math.isfinite(hi):
            if abs(lo - hi) <= 1e-12:
                inferred.append("eq")
            else:
                inferred.append("range")
        elif math.isfinite(lo):
            inferred.append("ge")
        else:
            inferred.append("le")
    return tuple(inferred)


def _validate_constraint_bound_contract(
    lower: Tuple[float, ...],
    upper: Tuple[float, ...],
    constraint_types: Tuple[str, ...],
) -> None:
    for idx, (lo, hi, ctype) in enumerate(zip(lower, upper, constraint_types)):
        if math.isnan(lo) or math.isnan(hi):
            raise ValueError("constraint bounds must not contain NaN")

        if ctype == "eq":
            if not (math.isfinite(lo) or math.isfinite(hi)):
                raise ValueError(f"eq constraint at row {idx} requires a finite target bound")
            if math.isfinite(lo) and math.isfinite(hi) and abs(lo - hi) > 1e-12:
                raise ValueError(f"eq constraint at row {idx} has mismatched bounds")
        elif ctype == "le":
            if not math.isfinite(hi):
                raise ValueError(f"le constraint at row {idx} requires a finite upper bound")
        elif ctype == "ge":
            if not math.isfinite(lo):
                raise ValueError(f"ge constraint at row {idx} requires a finite lower bound")
        elif ctype == "range":
            if not (math.isfinite(lo) and math.isfinite(hi)):
                raise ValueError(f"range constraint at row {idx} requires finite lower and upper bounds")


def _constraint_archive_dense_matrix(archive: HalaLpConstraintMatrixArchive) -> np.ndarray:
    if archive.storage_kind == HALA_LP_DENSE_STORAGE_KIND:
        if archive.n_rows == 0:
            return np.zeros((0, archive.n_cols), dtype=np.float64)
        return np.asarray(archive.values, dtype=np.float64)

    if archive.storage_kind != HALA_LP_SPARSE_CSR_STORAGE_KIND:
        raise ValueError(f"unsupported constraint archive storage: {archive.storage_kind}")

    matrix = np.zeros((archive.n_rows, archive.n_cols), dtype=np.float64)
    row_ptr = np.asarray(archive.row_ptr, dtype=np.int64)
    col_idx = np.asarray(archive.col_idx, dtype=np.int64)
    values = np.asarray(archive.nonzero_values, dtype=np.float64)

    _validate_sparse_csr_archive_payload(
        archive.n_rows,
        archive.n_cols,
        row_ptr,
        col_idx,
        values,
    )

    for row_index in range(archive.n_rows):
        start = int(row_ptr[row_index])
        stop = int(row_ptr[row_index + 1])
        matrix[row_index, col_idx[start:stop]] = values[start:stop]
    return matrix


def _validate_sparse_text_matrix_matches_archive(
    matrix: np.ndarray,
    archive: HalaLpConstraintMatrixArchive,
) -> None:
    archive_matrix = _constraint_archive_dense_matrix(archive)
    if matrix.shape != archive_matrix.shape or not np.allclose(matrix, archive_matrix, rtol=0.0, atol=1e-12):
        raise ValueError("sparse LP text asset ROW coefficients disagree with CSR payload")


def _constraint_archive_diagnostics(archive: HalaLpConstraintMatrixArchive) -> Tuple[DiagnosticRecord, ...]:
    if archive.storage_kind == HALA_LP_DENSE_STORAGE_KIND:
        return (
            _diagnostic(
                "HALA_LP_ARCHIVE_DENSE",
                DiagnosticSeverity.INFO,
                "constraint matrix archive is frozen in dense row-major form",
                storage_kind=archive.storage_kind,
                nnz=archive.nnz,
            ),
        )

    return (
        _diagnostic(
            "HALA_LP_ARCHIVE_SPARSE",
            DiagnosticSeverity.INFO,
            "constraint matrix archive is frozen on the sparse-container path and can be routed through the native LP core or densified fallback",
            storage_kind=archive.storage_kind,
            nnz=archive.nnz,
        ),
    )


def _validate_sparse_csr_archive_payload(
    n_rows: int,
    n_cols: int,
    row_ptr: np.ndarray,
    col_idx: np.ndarray,
    values: np.ndarray,
) -> None:
    if row_ptr.shape != (n_rows + 1,):
        raise ValueError("invalid sparse row_ptr shape")
    if col_idx.shape != (int(row_ptr[-1]),) or values.shape != (int(row_ptr[-1]),):
        raise ValueError("invalid sparse archive payload")
    if row_ptr[0] != 0:
        raise ValueError("row_ptr must start at 0")
    if np.any(row_ptr[1:] < row_ptr[:-1]):
        raise ValueError("row_ptr must be non-decreasing")
    if np.any(col_idx < 0) or np.any(col_idx >= n_cols):
        raise ValueError("col_idx contains an out-of-range column index")

    for row_index in range(n_rows):
        start = int(row_ptr[row_index])
        stop = int(row_ptr[row_index + 1])
        row_cols = col_idx[start:stop]
        if row_cols.size > 1 and np.any(row_cols[1:] <= row_cols[:-1]):
            raise ValueError("sparse archive row columns must be strictly increasing")


def hala_lp_constraint_matrix_archive_create_sparse(
    shape: Tuple[int, int],
    row_ptr: Sequence[int],
    col_idx: Sequence[int],
    nonzero_values: Sequence[float],
    row_names: Optional[Sequence[str]] = None,
    column_names: Optional[Sequence[str]] = None,
) -> HalaLpConstraintMatrixArchive:
    n_rows, n_cols = (int(shape[0]), int(shape[1]))
    if n_rows < 0 or n_cols < 0:
        raise ValueError("constraint matrix shape must be non-negative")

    row_ptr_array = np.asarray(row_ptr, dtype=np.int64)
    col_idx_array = np.asarray(col_idx, dtype=np.int64)
    value_array = np.asarray(nonzero_values, dtype=np.float64)
    if row_ptr_array.ndim != 1 or col_idx_array.ndim != 1 or value_array.ndim != 1:
        raise ValueError("sparse archive inputs must be 1D")
    _require_finite_array(value_array, "sparse archive nonzero values")
    if row_ptr_array.shape[0] != n_rows + 1:
        raise ValueError("row_ptr must contain n_rows + 1 entries")
    if row_ptr_array[-1] != col_idx_array.shape[0] or row_ptr_array[-1] != value_array.shape[0]:
        raise ValueError("row_ptr terminal value must match nnz")
    _validate_sparse_csr_archive_payload(
        n_rows,
        n_cols,
        row_ptr_array,
        col_idx_array,
        value_array,
    )

    nnz = int(value_array.shape[0])
    density = 0.0 if n_rows == 0 or n_cols == 0 else float(nnz / (n_rows * n_cols))
    return HalaLpConstraintMatrixArchive(
        packet=HALA_LP_MODEL_PACKET,
        schema_version=HALA_LP_SCHEMA_VERSION,
        version_tag=HALA_LP_VERSION_TAG,
        asset_path=HALA_LP_ARCHIVE_ASSET_PATH,
        storage_kind=HALA_LP_SPARSE_CSR_STORAGE_KIND,
        n_rows=n_rows,
        n_cols=n_cols,
        nnz=nnz,
        density=density,
        row_names=_names_or_default(row_names, n_rows, "c"),
        column_names=_names_or_default(column_names, n_cols, "x"),
        values=(),
        row_ptr=tuple(int(item) for item in row_ptr_array),
        col_idx=tuple(int(item) for item in col_idx_array),
        nonzero_values=tuple(float(item) for item in value_array),
    )


def hala_lp_constraint_matrix_archive_create(
    values: Sequence[Sequence[float]],
    row_names: Optional[Sequence[str]] = None,
    column_names: Optional[Sequence[str]] = None,
) -> HalaLpConstraintMatrixArchive:
    matrix = np.asarray(values, dtype=np.float64)
    if matrix.ndim != 2:
        raise ValueError("constraint matrix must be 2D")
    _require_finite_array(matrix, "constraint matrix")

    n_rows, n_cols = matrix.shape
    nnz = int(np.count_nonzero(matrix))
    density = 0.0 if matrix.size == 0 else float(nnz / matrix.size)

    return HalaLpConstraintMatrixArchive(
        packet=HALA_LP_MODEL_PACKET,
        schema_version=HALA_LP_SCHEMA_VERSION,
        version_tag=HALA_LP_VERSION_TAG,
        asset_path=HALA_LP_ARCHIVE_ASSET_PATH,
        storage_kind=HALA_LP_DENSE_STORAGE_KIND,
        n_rows=n_rows,
        n_cols=n_cols,
        nnz=nnz,
        density=density,
        row_names=_names_or_default(row_names, n_rows, "c"),
        column_names=_names_or_default(column_names, n_cols, "x"),
        values=_as_tuple_matrix(matrix),
    )


def hala_lp_model_object_create(
    objective: Sequence[float],
    constraint_matrix: Optional[Sequence[Sequence[float]]] = None,
    constraint_archive: Optional[HalaLpConstraintMatrixArchive] = None,
    constraint_lower: Optional[Sequence[float]] = None,
    constraint_upper: Optional[Sequence[float]] = None,
    constraint_types: Optional[Sequence[str]] = None,
    bounds: Optional[Sequence[Tuple[Optional[float], Optional[float]]]] = None,
    objective_sense: str = "min",
    objective_offset: float = 0.0,
    model_name: str = "hala_lp_model",
    variable_names: Optional[Sequence[str]] = None,
    constraint_names: Optional[Sequence[str]] = None,
) -> HalaLpModelObject:
    objective_tuple = _as_tuple_vector(objective)
    _require_finite_vector(objective_tuple, "objective")
    n_vars = len(objective_tuple)

    if n_vars == 0:
        raise ValueError("LP model must contain at least one variable")
    if not math.isfinite(float(objective_offset)):
        raise ValueError("objective_offset must be finite")

    if constraint_archive is not None and constraint_matrix is not None:
        raise ValueError("constraint_matrix and constraint_archive are mutually exclusive")

    if constraint_archive is not None:
        archive = constraint_archive
        if archive.n_cols != n_vars:
            raise ValueError("constraint archive column count must match the objective size")
        if variable_names is not None and tuple(str(name) for name in variable_names) != archive.column_names:
            raise ValueError("variable names must match the provided constraint archive")
        if constraint_names is not None and tuple(str(name) for name in constraint_names) != archive.row_names:
            raise ValueError("constraint names must match the provided constraint archive")
        matrix = _constraint_archive_dense_matrix(archive)
        _require_finite_array(matrix, "constraint archive")
    else:
        if constraint_matrix is None:
            matrix = np.zeros((0, n_vars), dtype=np.float64)
        else:
            matrix = np.asarray(constraint_matrix, dtype=np.float64)
            if matrix.ndim != 2:
                raise ValueError("constraint matrix must be 2D")
            if matrix.shape[1] != n_vars:
                raise ValueError("constraint matrix column count must match the objective size")
            _require_finite_array(matrix, "constraint matrix")
        archive = hala_lp_constraint_matrix_archive_create(
            matrix,
            row_names=constraint_names,
            column_names=variable_names,
        )

    n_rows = int(matrix.shape[0])
    lower = _as_tuple_vector(
        constraint_lower if constraint_lower is not None else (-math.inf,) * n_rows
    )
    upper = _as_tuple_vector(
        constraint_upper if constraint_upper is not None else (math.inf,) * n_rows
    )
    if len(lower) != n_rows or len(upper) != n_rows:
        raise ValueError("constraint bound count mismatch")
    types = _coerce_constraint_types(lower, upper, constraint_types)
    _validate_constraint_bound_contract(lower, upper, types)

    if bounds is None:
        lower_bounds = tuple(0.0 for _ in range(n_vars))
        upper_bounds = tuple(math.inf for _ in range(n_vars))
    else:
        if len(bounds) != n_vars:
            raise ValueError("bound count mismatch")
        lower_bounds = tuple(float(-math.inf if item[0] is None else item[0]) for item in bounds)
        upper_bounds = tuple(float(math.inf if item[1] is None else item[1]) for item in bounds)
    _require_no_nan_vector(lower_bounds, "lower_bounds")
    _require_no_nan_vector(upper_bounds, "upper_bounds")

    diagnostics = list(_constraint_archive_diagnostics(archive))
    for idx, (lo, hi) in enumerate(zip(lower_bounds, upper_bounds)):
        if lo > hi:
            diagnostics.append(
                _diagnostic(
                    "HALA_LP_BOUND_INVERTED",
                    DiagnosticSeverity.WARNING,
                    "variable lower bound exceeds upper bound",
                    index=idx,
                    lower=lo,
                    upper=hi,
                )
            )

    for idx, ctype in enumerate(types):
        lo = lower[idx]
        hi = upper[idx]
        if math.isfinite(lo) and math.isfinite(hi) and lo > hi:
            diagnostics.append(
                _diagnostic(
                    "HALA_LP_ROW_BOUND_INVERTED",
                    DiagnosticSeverity.WARNING,
                    "constraint lower bound exceeds upper bound",
                    index=idx,
                    lower=lo,
                    upper=hi,
                )
            )

    objective_sense = objective_sense.strip().lower()
    if objective_sense not in {"min", "max"}:
        raise ValueError(f"unsupported objective sense: {objective_sense}")

    return HalaLpModelObject(
        packet=HALA_LP_MODEL_PACKET,
        schema_version=HALA_LP_SCHEMA_VERSION,
        version_tag=HALA_LP_VERSION_TAG,
        stage=HALA_LP_STAGE,
        asset_path=HALA_LP_MODEL_ASSET_PATH,
        model_name=str(model_name),
        objective_sense=objective_sense,
        objective_offset=float(objective_offset),
        objective=objective_tuple,
        variable_names=archive.column_names,
        lower_bounds=lower_bounds,
        upper_bounds=upper_bounds,
        constraint_types=types,
        constraint_lower=lower,
        constraint_upper=upper,
        constraint_archive=archive,
        diagnostics=tuple(diagnostics),
    )


def hala_lp_stop_criteria_default(
    max_iter: int = 2000,
    primal_tol: float = 1e-8,
    dual_tol: float = 1e-8,
    objective_tol: float = 1e-10,
    time_limit_sec: float = 0.0,
) -> HalaLpStopCriteria:
    max_iter_value = int(max_iter)
    primal_tol_value = float(primal_tol)
    dual_tol_value = float(dual_tol)
    objective_tol_value = float(objective_tol)
    time_limit_value = float(time_limit_sec)

    if max_iter_value <= 0:
        raise ValueError("max_iter must be positive")
    for field_name, value in (
        ("primal_tol", primal_tol_value),
        ("dual_tol", dual_tol_value),
        ("objective_tol", objective_tol_value),
    ):
        if not math.isfinite(value) or value < 0.0:
            raise ValueError(f"{field_name} must be finite and non-negative")
    if not math.isfinite(time_limit_value) or time_limit_value < 0.0:
        raise ValueError("time_limit_sec must be finite and non-negative")

    return HalaLpStopCriteria(
        max_iter=max_iter_value,
        primal_tol=primal_tol_value,
        dual_tol=dual_tol_value,
        objective_tol=objective_tol_value,
        time_limit_sec=time_limit_value,
    )


def hala_lp_solver_profile_select(
    model: HalaLpModelObject,
    requested: str = "auto",
    runtime_observed: bool = True,
) -> HalaLpSolverProfile:
    request = requested.strip().lower()
    diagnostics = []
    sparse_archive = model.constraint_archive.storage_kind == HALA_LP_SPARSE_CSR_STORAGE_KIND
    native_bridge_ready, native_bridge_reason = _lp_native_bridge_state(runtime_observed)

    if request == "auto":
        if sparse_archive and native_bridge_ready:
            resolved = "revised-simplex"
            commitment = HalaLpCommitment.PUBLIC_MAINLINE
            reference_profile = "gurobi_capability_threshold"
            diagnostics.append(
                _diagnostic(
                    "HALA_LP_PROFILE_AUTO_REVISED",
                    DiagnosticSeverity.INFO,
                    "sparse LP auto-routing uses the self-developed native revised-simplex public path",
                    requested=requested,
                    storage_kind=model.constraint_archive.storage_kind,
                )
            )
            reason = "sparse public LP path is promoted to the native revised-simplex mainline"
        else:
            resolved = "dual-simplex"
            commitment = HalaLpCommitment.PUBLIC_MAINLINE
            reference_profile = "matlab_optimization_toolbox_workflow_reference"
            reason = "foundation-frozen public path uses a self-developed simplex core"
            if sparse_archive:
                if runtime_observed:
                    message = (
                        "sparse LP auto-routing falls back to the frozen public simplex path "
                        "because the native revised-simplex bridge is unavailable"
                    )
                else:
                    message = (
                        "sparse LP auto-routing stays on the frozen public simplex path "
                        "during foundation-frozen asset assembly"
                    )
                diagnostics.append(
                    _diagnostic(
                        "HALA_LP_PROFILE_AUTO_FALLBACK",
                        DiagnosticSeverity.INFO,
                        message,
                        requested=requested,
                        storage_kind=model.constraint_archive.storage_kind,
                        native_bridge_reason=native_bridge_reason,
                    )
                )
    elif request in {"dual-simplex", "simplex"}:
        resolved = "dual-simplex"
        commitment = HalaLpCommitment.PUBLIC_MAINLINE
        reference_profile = "matlab_optimization_toolbox_workflow_reference"
        reason = "foundation-frozen public path uses a self-developed simplex core"
    elif request == "revised-simplex":
        resolved = request
        reference_profile = "gurobi_capability_threshold"
        if sparse_archive and native_bridge_ready:
            commitment = HalaLpCommitment.PUBLIC_MAINLINE
            diagnostics.append(
                _diagnostic(
                    "HALA_LP_PROFILE_PUBLIC_REVISED",
                    DiagnosticSeverity.INFO,
                    "requested revised-simplex profile is promoted to the native sparse public path",
                    requested=requested,
                    storage_kind=model.constraint_archive.storage_kind,
                )
            )
            reason = "requested revised-simplex profile is served by the self-developed native sparse LP core"
        else:
            commitment = HalaLpCommitment.INTERNAL_VALIDATION
            if runtime_observed:
                message = (
                    "requested revised-simplex profile remains internal validation until "
                    "the native sparse public path is available"
                )
            else:
                message = (
                    "requested revised-simplex profile remains internal validation during "
                    "foundation-frozen asset assembly"
                )
            diagnostics.append(
                _diagnostic(
                    "HALA_LP_PROFILE_INTERNAL_ONLY",
                    DiagnosticSeverity.INFO,
                    message,
                    requested=request,
                    storage_kind=model.constraint_archive.storage_kind,
                    native_bridge_reason=native_bridge_reason,
                )
            )
            reason = "requested revised-simplex profile remains internal-validation only during the foundation-frozen stage"
    elif request == "interior-point":
        resolved = request
        commitment = HalaLpCommitment.INTERNAL_VALIDATION
        reference_profile = "gurobi_capability_threshold"
        diagnostics.append(
            _diagnostic(
                "HALA_LP_PROFILE_INTERNAL_ONLY",
                DiagnosticSeverity.INFO,
                "requested LP profile is retained for internal validation and is routed to the frozen simplex core",
                requested=request,
            )
        )
        reason = "requested profile remains internal-validation only during the foundation-frozen stage"
    else:
        raise ValueError(f"unsupported LP solver profile: {requested}")

    if model.constraint_archive.storage_kind == HALA_LP_SPARSE_CSR_STORAGE_KIND:
        diagnostics.append(
            _diagnostic(
                "HALA_LP_STORAGE_SPARSE_ARCHIVE",
                DiagnosticSeverity.INFO,
                "LP constraint archive is carried through the frozen sparse-container path",
                storage_kind=model.constraint_archive.storage_kind,
            )
        )

    if model.constraint_archive.n_rows == 0:
        diagnostics.append(
            _diagnostic(
                "HALA_LP_BOUNDS_ONLY_PATH",
                DiagnosticSeverity.INFO,
                "model is routed through the bounds-only frozen LP path",
                model_name=model.model_name,
            )
        )

    return HalaLpSolverProfile(
        requested=request,
        resolved=resolved,
        commitment=commitment,
        stopping_profile="simplex_tolerances",
        hardware_track=_LP_HARDWARE_EVALUATION_LANES,
        reference_profile=reference_profile,
        reason=reason,
        diagnostics=tuple(diagnostics),
    )


def _configure_lp_native_exports() -> Any:
    global _LP_NATIVE_EXPORTS_CONFIGURED, _LP_NATIVE_BRIDGE_FAILURE_REASON

    lib = _get_c_lib()
    if lib is None:
        _LP_NATIVE_BRIDGE_FAILURE_REASON = "the ctypes bridge was unavailable"
        return None
    if _LP_NATIVE_EXPORTS_CONFIGURED:
        return lib

    required_exports = (
        "hala_lp_model_create",
        "hala_lp_model_create_sparse",
        "hala_lp_model_free",
        "hala_lp_solve",
        "hala_lp_result_free",
        "hala_solve_options_default",
        "hala_lp_frozen_bridge_signature",
        "hala_lp_frozen_self_test",
    )
    missing_exports = tuple(name for name in required_exports if not hasattr(lib, name))
    if missing_exports:
        _LP_NATIVE_BRIDGE_FAILURE_REASON = (
            "the loaded native LP binary is stale or incomplete; missing exports: "
            + ", ".join(missing_exports)
        )
        return None

    lib.hala_lp_model_create.argtypes = [ctypes.c_int64, ctypes.c_int64]
    lib.hala_lp_model_create.restype = ctypes.POINTER(_C_HalaLpModel)
    lib.hala_lp_model_create_sparse.argtypes = [ctypes.c_int64, ctypes.c_int64, ctypes.c_int64]
    lib.hala_lp_model_create_sparse.restype = ctypes.POINTER(_C_HalaLpModel)
    lib.hala_lp_model_free.argtypes = [ctypes.POINTER(_C_HalaLpModel)]
    lib.hala_lp_model_free.restype = None
    lib.hala_solve_options_default.argtypes = []
    lib.hala_solve_options_default.restype = _C_HalaSolveOptions
    lib.hala_lp_solve.argtypes = [ctypes.POINTER(_C_HalaLpModel), ctypes.POINTER(_C_HalaSolveOptions)]
    lib.hala_lp_solve.restype = _C_HalaLpResult
    lib.hala_lp_result_free.argtypes = [ctypes.POINTER(_C_HalaLpResult)]
    lib.hala_lp_result_free.restype = None
    lib.hala_lp_frozen_bridge_signature.argtypes = []
    lib.hala_lp_frozen_bridge_signature.restype = ctypes.c_char_p
    lib.hala_lp_frozen_self_test.argtypes = []
    lib.hala_lp_frozen_self_test.restype = ctypes.c_int32

    bridge_signature = _native_message(lib.hala_lp_frozen_bridge_signature(), "")
    if bridge_signature != HALA_LP_NATIVE_BRIDGE_SIGNATURE:
        observed = bridge_signature or "<missing>"
        _LP_NATIVE_BRIDGE_FAILURE_REASON = (
            "the loaded native LP binary did not match the frozen bridge signature "
            f"(expected {HALA_LP_NATIVE_BRIDGE_SIGNATURE}, observed {observed})"
        )
        return None

    if int(lib.hala_lp_frozen_self_test()) != 1:
        _LP_NATIVE_BRIDGE_FAILURE_REASON = (
            "the loaded native LP binary failed the frozen regression self-test"
        )
        return None

    _LP_NATIVE_BRIDGE_FAILURE_REASON = None
    _LP_NATIVE_EXPORTS_CONFIGURED = True
    return lib


def _lp_native_bridge_ready() -> bool:
    return _configure_lp_native_exports() is not None


def _lp_native_bridge_state(runtime_observed: bool) -> Tuple[bool, str]:
    if runtime_observed:
        ready = _lp_native_bridge_ready()
        if ready:
            return True, ""
        return False, _LP_NATIVE_BRIDGE_FAILURE_REASON or "unknown native bridge failure"
    return False, _HALA_LP_FROZEN_NATIVE_BRIDGE_REASON


def _native_status_name(status_code: int) -> str:
    return _C_HALA_STATUS_NAMES.get(int(status_code), "HALA_OPTIM_INVALID_MODEL")


def _native_message(message_ptr: Any, fallback: str) -> str:
    if isinstance(message_ptr, (bytes, bytearray)):
        return bytes(message_ptr).decode("utf-8", errors="replace")
    if message_ptr:
        return ctypes.string_at(message_ptr).decode("utf-8", errors="replace")
    return fallback


def _copy_native_vector(pointer: Any, length: int) -> np.ndarray:
    if not pointer or length <= 0:
        return np.zeros((max(length, 0),), dtype=np.float64)
    return np.ctypeslib.as_array(pointer, shape=(length,)).astype(np.float64, copy=True)


def _native_name_vector(pointer: Any, length: int, prefix: str) -> Tuple[str, ...]:
    if length <= 0:
        return ()
    names = []
    for index in range(length):
        raw = pointer[index] if pointer else None
        decoded = _native_message(raw, "")
        names.append(decoded if decoded else f"{prefix}{index}")
    return tuple(names)


def _native_status_ok(status_code: int) -> bool:
    return int(status_code) >= 0


def _parse_lp_scalar(value: str) -> float:
    token = value.strip().lower()
    if token in {_HALA_LP_BOUND_INF_TOKEN, f"+{_HALA_LP_BOUND_INF_TOKEN}"}:
        return math.inf
    if token == f"-{_HALA_LP_BOUND_INF_TOKEN}":
        return -math.inf
    return float(value)


def _format_lp_scalar(value: float) -> str:
    if math.isinf(value):
        return f"-{_HALA_LP_BOUND_INF_TOKEN}" if value < 0.0 else _HALA_LP_BOUND_INF_TOKEN
    return format(float(value), ".17g")


def _native_optional_export(lib: Any, name: str) -> Any:
    return getattr(lib, name, None)


def _native_model_handle_key(handle: ctypes.POINTER(_C_HalaLpModel)) -> int:
    if not handle:
        return 0
    return int(ctypes.cast(handle, ctypes.c_void_p).value or 0)


def _native_allocator_exports(lib: Any) -> Tuple[Any, Any]:
    alloc = getattr(lib, "hala_alloc", None)
    free = getattr(lib, "hala_free", None)
    if alloc is None or free is None:
        return None, None
    alloc.argtypes = [ctypes.c_size_t]
    alloc.restype = ctypes.c_void_p
    free.argtypes = [ctypes.c_void_p]
    free.restype = None
    return alloc, free


def _native_alloc_utf8(alloc: Any, value: str) -> Optional[int]:
    payload = str(value).encode("utf-8") + b"\x00"
    pointer = alloc(len(payload))
    if not pointer:
        return None
    ctypes.memmove(pointer, payload, len(payload))
    return int(ctypes.cast(pointer, ctypes.c_void_p).value or 0)


def _native_load_name_vector(
    alloc: Any,
    handle: ctypes.POINTER(_C_HalaLpModel),
    field_name: str,
    names: Sequence[str],
    allocations: list[int],
) -> bool:
    if not names:
        setattr(handle.contents, field_name, ctypes.cast(ctypes.c_void_p(), ctypes.POINTER(ctypes.c_char_p)))
        return True

    array_nbytes = len(names) * ctypes.sizeof(ctypes.c_void_p)
    array_pointer = alloc(array_nbytes)
    if not array_pointer:
        return False

    array_address = int(ctypes.cast(array_pointer, ctypes.c_void_p).value or 0)
    ctypes.memset(array_pointer, 0, array_nbytes)
    allocations.append(array_address)
    setattr(handle.contents, field_name, ctypes.cast(array_pointer, ctypes.POINTER(ctypes.c_char_p)))

    raw_vector = ctypes.cast(array_pointer, ctypes.POINTER(ctypes.c_void_p))
    for index, name in enumerate(names):
        string_pointer = _native_alloc_utf8(alloc, str(name))
        if not string_pointer:
            return False
        allocations.append(string_pointer)
        raw_vector[index] = ctypes.c_void_p(string_pointer)
    return True


def _load_native_name_metadata(
    lib: Any,
    handle: ctypes.POINTER(_C_HalaLpModel),
    model: HalaLpModelObject,
) -> bool:
    alloc, free = _native_allocator_exports(lib)
    if alloc is None or free is None:
        return False

    handle_key = _native_model_handle_key(handle)
    allocations = list(_LP_NATIVE_MODEL_NAME_ALLOCATIONS.pop(handle_key, ()))
    handle.contents.model_name = None
    handle.contents.var_names = ctypes.cast(ctypes.c_void_p(), ctypes.POINTER(ctypes.c_char_p))
    handle.contents.con_names = ctypes.cast(ctypes.c_void_p(), ctypes.POINTER(ctypes.c_char_p))

    model_name_pointer = _native_alloc_utf8(alloc, str(model.model_name or _HALA_LP_NAME_FALLBACK))
    if model_name_pointer:
        allocations.append(model_name_pointer)
        handle.contents.model_name = ctypes.cast(ctypes.c_void_p(model_name_pointer), ctypes.c_char_p)

    loaded = bool(model_name_pointer) and _native_load_name_vector(
        alloc,
        handle,
        "var_names",
        model.variable_names,
        allocations,
    ) and _native_load_name_vector(
        alloc,
        handle,
        "con_names",
        model.constraint_archive.row_names,
        allocations,
    )

    if allocations and handle_key:
        _LP_NATIVE_MODEL_NAME_ALLOCATIONS[handle_key] = tuple(allocations)
    return loaded


def _free_native_model(lib: Any, handle: ctypes.POINTER(_C_HalaLpModel)) -> None:
    if not handle:
        return

    handle_key = _native_model_handle_key(handle)
    allocations = _LP_NATIVE_MODEL_NAME_ALLOCATIONS.pop(handle_key, ())
    if allocations:
        _, free = _native_allocator_exports(lib)
        handle.contents.model_name = None
        handle.contents.var_names = ctypes.cast(ctypes.c_void_p(), ctypes.POINTER(ctypes.c_char_p))
        handle.contents.con_names = ctypes.cast(ctypes.c_void_p(), ctypes.POINTER(ctypes.c_char_p))
        if free is not None:
            for pointer in reversed(allocations):
                if pointer:
                    free(ctypes.c_void_p(pointer))

    lib.hala_lp_model_free(handle)


def _native_text_export_preserves_metadata(bridge_ready: bool, name_metadata_loaded: bool) -> bool:
    """Only use the native text writer when the bridge and native name metadata are both ready."""
    return bool(bridge_ready and name_metadata_loaded)


def _native_text_io_path_bytes(path: Path) -> Optional[bytes]:
    try:
        return str(path).encode("utf-8")
    except UnicodeEncodeError:
        return None


def _native_constraint_archive(handle: ctypes.POINTER(_C_HalaLpModel)) -> HalaLpConstraintMatrixArchive:
    model = handle.contents
    n_rows = int(model.m)
    n_cols = int(model.n)
    row_names = _native_name_vector(model.con_names, n_rows, "c")
    column_names = _native_name_vector(model.var_names, n_cols, "x")

    if n_rows <= 0:
        return hala_lp_constraint_matrix_archive_create(
            np.zeros((0, n_cols), dtype=np.float64),
            row_names=row_names,
            column_names=column_names,
        )

    if model.A_sparse:
        csr = model.A_sparse.contents
        nnz = int(csr.nnz)
        return hala_lp_constraint_matrix_archive_create_sparse(
            shape=(n_rows, n_cols),
            row_ptr=np.ctypeslib.as_array(csr.row_ptr, shape=(n_rows + 1,)).astype(np.int64, copy=True),
            col_idx=(
                np.ctypeslib.as_array(csr.col_idx, shape=(nnz,)).astype(np.int64, copy=True)
                if nnz > 0
                else np.zeros((0,), dtype=np.int64)
            ),
            nonzero_values=(
                np.ctypeslib.as_array(csr.values, shape=(nnz,)).astype(np.float64, copy=True)
                if nnz > 0
                else np.zeros((0,), dtype=np.float64)
            ),
            row_names=row_names,
            column_names=column_names,
        )

    if not model.A:
        raise RuntimeError("native LP text import produced a model without constraint storage")

    dense = np.ctypeslib.as_array(model.A, shape=(n_rows * n_cols,)).astype(np.float64, copy=True)
    return hala_lp_constraint_matrix_archive_create(
        dense.reshape((n_rows, n_cols)),
        row_names=row_names,
        column_names=column_names,
    )


def _native_model_to_python(handle: ctypes.POINTER(_C_HalaLpModel)) -> HalaLpModelObject:
    model = handle.contents
    n_vars = int(model.n)
    n_rows = int(model.m)
    variable_names = _native_name_vector(model.var_names, n_vars, "x")
    constraint_names = _native_name_vector(model.con_names, n_rows, "c")
    archive = _native_constraint_archive(handle)

    objective = tuple(float(item) for item in _copy_native_vector(model.c, n_vars))
    lower_bounds = tuple(
        float(item)
        for item in (
            _copy_native_vector(model.lb, n_vars)
            if model.lb
            else np.zeros((n_vars,), dtype=np.float64)
        )
    )
    upper_bounds = tuple(
        float(item)
        for item in (
            _copy_native_vector(model.ub, n_vars)
            if model.ub
            else np.full((n_vars,), math.inf, dtype=np.float64)
        )
    )
    constraint_lower = tuple(
        float(item)
        for item in (
            _copy_native_vector(model.b_lower, n_rows)
            if model.b_lower
            else np.full((n_rows,), -math.inf, dtype=np.float64)
        )
    )
    constraint_upper = tuple(
        float(item)
        for item in (
            _copy_native_vector(model.b_upper, n_rows)
            if model.b_upper
            else np.full((n_rows,), math.inf, dtype=np.float64)
        )
    )
    inferred_types = _coerce_constraint_types(constraint_lower, constraint_upper, None)
    constraint_types = tuple(
        _C_HALA_CONSTRAINT_TYPE_NAMES.get(int(model.con_types[index]), inferred_types[index])
        for index in range(n_rows)
    ) if model.con_types else inferred_types

    return hala_lp_model_object_create(
        objective=objective,
        constraint_archive=archive,
        constraint_lower=constraint_lower,
        constraint_upper=constraint_upper,
        constraint_types=constraint_types,
        bounds=tuple(zip(lower_bounds, upper_bounds)),
        objective_sense="max" if int(model.sense) == -1 else "min",
        objective_offset=float(model.obj_offset),
        model_name=_native_message(model.model_name, _HALA_LP_NAME_FALLBACK) or _HALA_LP_NAME_FALLBACK,
        variable_names=variable_names,
        constraint_names=constraint_names,
    )


def _fill_native_model(
    lib: Any,
    handle: ctypes.POINTER(_C_HalaLpModel),
    model: HalaLpModelObject,
) -> bool:
    archive = model.constraint_archive
    n_vars = len(model.objective)
    n_rows = archive.n_rows

    np.ctypeslib.as_array(handle.contents.c, shape=(n_vars,))[:] = np.asarray(model.objective, dtype=np.float64)
    np.ctypeslib.as_array(handle.contents.lb, shape=(n_vars,))[:] = np.asarray(model.lower_bounds, dtype=np.float64)
    np.ctypeslib.as_array(handle.contents.ub, shape=(n_vars,))[:] = np.asarray(model.upper_bounds, dtype=np.float64)
    handle.contents.obj_offset = float(model.objective_offset)
    handle.contents.sense = -1 if model.objective_sense == "max" else 1
    name_metadata_loaded = _load_native_name_metadata(lib, handle, model)

    if n_rows <= 0:
        return name_metadata_loaded

    np.ctypeslib.as_array(handle.contents.b_lower, shape=(n_rows,))[:] = np.asarray(model.constraint_lower, dtype=np.float64)
    np.ctypeslib.as_array(handle.contents.b_upper, shape=(n_rows,))[:] = np.asarray(model.constraint_upper, dtype=np.float64)
    np.ctypeslib.as_array(handle.contents.con_types, shape=(n_rows,))[:] = np.asarray(
        [_C_HALA_CONSTRAINT_TYPES[item] for item in model.constraint_types],
        dtype=np.int32,
    )

    if archive.storage_kind == HALA_LP_DENSE_STORAGE_KIND:
        matrix = _constraint_archive_dense_matrix(archive)
        np.ctypeslib.as_array(handle.contents.A, shape=(n_rows * n_vars,))[:] = matrix.reshape(-1)
        return name_metadata_loaded

    csr = handle.contents.A_sparse.contents
    np.ctypeslib.as_array(csr.row_ptr, shape=(n_rows + 1,))[:] = np.asarray(archive.row_ptr, dtype=np.int64)
    if archive.nnz > 0:
        np.ctypeslib.as_array(csr.col_idx, shape=(archive.nnz,))[:] = np.asarray(
            archive.col_idx,
            dtype=np.int64,
        )
        np.ctypeslib.as_array(csr.values, shape=(archive.nnz,))[:] = np.asarray(
            archive.nonzero_values,
            dtype=np.float64,
        )
    return name_metadata_loaded


def _build_native_model(model: HalaLpModelObject) -> tuple[Any, Any, bool]:
    lib = _configure_lp_native_exports()
    if lib is None:
        return None, None, False

    archive = model.constraint_archive
    n_vars = len(model.objective)
    n_rows = archive.n_rows
    if archive.storage_kind == HALA_LP_SPARSE_CSR_STORAGE_KIND:
        handle = lib.hala_lp_model_create_sparse(n_vars, n_rows, archive.nnz)
    else:
        handle = lib.hala_lp_model_create(n_vars, n_rows)
    if not handle:
        return lib, None, False

    name_metadata_loaded = _fill_native_model(lib, handle, model)
    return lib, handle, name_metadata_loaded


def _native_write_lp_text_format(
    path: str | Path,
    model: HalaLpModelObject,
    export_name: str,
) -> Optional[Path]:
    lib, handle, name_metadata_loaded = _build_native_model(model)
    if lib is None or handle is None:
        return None
    if not _native_text_export_preserves_metadata(True, name_metadata_loaded):
        _free_native_model(lib, handle)
        return None

    export = _native_optional_export(lib, export_name)
    if export is None:
        _free_native_model(lib, handle)
        return None

    target = Path(path)
    path_bytes = _native_text_io_path_bytes(target)
    if path_bytes is None:
        _free_native_model(lib, handle)
        return None

    export.argtypes = [ctypes.c_char_p, ctypes.POINTER(_C_HalaLpModel)]
    export.restype = ctypes.c_int32

    try:
        target.parent.mkdir(parents=True, exist_ok=True)
        status_code = int(export(path_bytes, handle))
        if not _native_status_ok(status_code):
            return None
        return target
    finally:
        _free_native_model(lib, handle)


def _native_read_lp_text_format(
    path: str | Path,
    export_name: str,
) -> Optional[HalaLpModelObject]:
    lib = _configure_lp_native_exports()
    if lib is None:
        return None

    export = _native_optional_export(lib, export_name)
    if export is None:
        return None

    source = Path(path)
    path_bytes = _native_text_io_path_bytes(source)
    if path_bytes is None:
        return None

    export.argtypes = [ctypes.c_char_p, ctypes.POINTER(ctypes.POINTER(_C_HalaLpModel))]
    export.restype = ctypes.c_int32

    handle = ctypes.POINTER(_C_HalaLpModel)()
    status_code = int(export(path_bytes, ctypes.byref(handle)))
    if not _native_status_ok(status_code) or not handle:
        return None

    try:
        return _native_model_to_python(handle)
    finally:
        _free_native_model(lib, handle)


def _native_read_lp_frozen_asset_text(
    relative_path: str | Path,
    asset_root: str | Path | None = None,
) -> Optional[str]:
    lib = _configure_lp_native_exports()
    if lib is None:
        return None

    export = _native_optional_export(
        lib,
        "hala_lp_load_checked_in_asset_text_by_relative_path",
    )
    if export is None:
        return None

    _, free = _native_allocator_exports(lib)
    if free is None:
        return None

    root = Path(asset_root) if asset_root is not None else hala_lp_checked_in_asset_root()
    root_bytes = _native_text_io_path_bytes(root)
    if root_bytes is None:
        return None

    relative_bytes = _hala_lp_asset_relative_path_key(relative_path).encode("utf-8")
    if not relative_bytes:
        return None

    export.argtypes = [
        ctypes.c_char_p,
        ctypes.c_char_p,
        ctypes.POINTER(ctypes.c_void_p),
        ctypes.POINTER(ctypes.c_size_t),
    ]
    export.restype = ctypes.c_int32

    raw_buffer = ctypes.c_void_p()
    raw_length = ctypes.c_size_t()
    status_code = int(
        export(
            root_bytes,
            relative_bytes,
            ctypes.byref(raw_buffer),
            ctypes.byref(raw_length),
        )
    )
    if not _native_status_ok(status_code) or not raw_buffer.value:
        return None

    try:
        return ctypes.string_at(raw_buffer, raw_length.value).decode(
            "utf-8",
            errors="strict",
        )
    finally:
        free(raw_buffer)


def _ensure_sensitivity_ready(result: HalaLpResultObjectBundle) -> None:
    if result.status not in {"HALA_OPTIM_CONVERGED", "HALA_OPTIM_MAX_ITER"}:
        raise RuntimeError(
            "LP sensitivity analysis requires a converged or iteration-limited frozen LP result bundle"
        )


def _python_lp_reduced_costs(
    model: HalaLpModelObject,
    stop: HalaLpStopCriteria,
) -> np.ndarray:
    objective, a_ub, b_ub, a_eq, b_eq, bounds = _model_to_solver_matrices(model)
    solver_objective = objective if model.objective_sense == "min" else -objective

    if model.constraint_archive.n_rows == 0:
        return np.asarray(solver_objective, dtype=np.float64)

    _, _, info = simplex_method(
        solver_objective,
        A_ub=a_ub,
        b_ub=b_ub,
        A_eq=a_eq,
        b_eq=b_eq,
        bounds=bounds,
        max_iter=stop.max_iter,
    )
    reduced_costs = np.asarray(info.get("reduced_costs", ()), dtype=np.float64)
    if reduced_costs.size < len(model.objective):
        raise RuntimeError("LP sensitivity analysis could not recover reduced costs from the frozen simplex path")
    return reduced_costs[: len(model.objective)]


def _native_lp_sensitivity_ranges(
    model: HalaLpModelObject,
    stop: HalaLpStopCriteria,
    export_name: str,
    range_count: int,
) -> Optional[np.ndarray]:
    lib, handle, _ = _build_native_model(model)
    if lib is None or handle is None:
        return None

    export = _native_optional_export(lib, export_name)
    if export is None:
        _free_native_model(lib, handle)
        return None

    export.argtypes = [
        ctypes.POINTER(_C_HalaLpModel),
        ctypes.POINTER(_C_HalaLpResult),
        ctypes.POINTER(ctypes.c_double),
    ]
    export.restype = ctypes.c_int32

    result = None
    try:
        options = lib.hala_solve_options_default()
        options.max_iter = int(stop.max_iter)
        options.tol_primal = float(stop.primal_tol)
        options.tol_dual = float(stop.dual_tol)
        options.tol_gap = float(stop.objective_tol)
        options.tol_obj = float(stop.objective_tol)
        options.time_limit = float(stop.time_limit_sec)
        options.verbose = 0

        result = lib.hala_lp_solve(handle, ctypes.byref(options))
        if int(result.base.status) not in {1, 2}:
            return None

        ranges = np.zeros((max(range_count, 0) * 2,), dtype=np.float64)
        status_code = int(
            export(
                handle,
                ctypes.byref(result),
                ranges.ctypes.data_as(ctypes.POINTER(ctypes.c_double)),
            )
        )
        if not _native_status_ok(status_code):
            return None
        return ranges.reshape((range_count, 2))
    finally:
        if result is not None:
            lib.hala_lp_result_free(ctypes.byref(result))
        _free_native_model(lib, handle)


def _native_log_entries(
    model: HalaLpModelObject,
    profile: HalaLpSolverProfile,
    status: str,
    result: _C_HalaLpResult,
    objective_value: float,
    max_primal_violation: float,
    duality_gap: float,
    elapsed: float,
) -> Tuple[HalaLpSolveLogEntry, ...]:
    head = list(
        _solve_log_entries(
            model,
            profile,
            status,
            objective_value,
            max_primal_violation,
            duality_gap,
            elapsed,
            int(result.base.n_iter),
        )[:2]
    )
    if result.base.log.count <= 0 or not result.base.log.entries:
        head.append(
            HalaLpSolveLogEntry(
                stage="solve",
                iteration=int(result.base.n_iter),
                objective=float(objective_value),
                max_primal_violation=float(max_primal_violation),
                duality_gap=float(duality_gap),
                elapsed_sec=float(elapsed),
                status=status,
            )
        )
        return tuple(head)

    for index in range(int(result.base.log.count)):
        entry = result.base.log.entries[index]
        head.append(
            HalaLpSolveLogEntry(
                stage="solve",
                iteration=int(entry.iteration),
                objective=float(entry.primal_obj),
                max_primal_violation=float(entry.primal_infeas),
                duality_gap=float(entry.gap),
                elapsed_sec=float(entry.elapsed_sec),
                status=status if index + 1 == int(result.base.log.count) else "HALA_LP_NATIVE_ITERATION",
            )
        )
    return tuple(head)


def _run_native_lp_workflow(
    model: HalaLpModelObject,
    stop: HalaLpStopCriteria,
    profile: HalaLpSolverProfile,
) -> Optional[Dict[str, Any]]:
    lib, handle, _ = _build_native_model(model)
    if lib is None or handle is None:
        return None

    result = None
    try:
        options = lib.hala_solve_options_default()
        options.solver = _C_HALA_SOLVER_BY_PROFILE.get(profile.resolved, 0)
        options.max_iter = int(stop.max_iter)
        options.tol_primal = float(stop.primal_tol)
        options.tol_dual = float(stop.dual_tol)
        options.tol_gap = float(stop.objective_tol)
        options.tol_obj = float(stop.objective_tol)
        options.time_limit = float(stop.time_limit_sec)
        options.verbose = 0

        result = lib.hala_lp_solve(handle, ctypes.byref(options))
        status = _native_status_name(int(result.base.status))
        message = _native_message(result.base.message, status)
        n_vars = len(model.objective)
        n_rows = model.constraint_archive.n_rows
        solution = _copy_native_vector(result.base.x, n_vars)

        if status == "HALA_OPTIM_UNBOUNDED":
            objective_value = -math.inf if model.objective_sense == "min" else math.inf
        elif status == "HALA_OPTIM_INFEASIBLE":
            objective_value = math.nan
        else:
            objective_value = float(result.base.obj_value)

        row_activity = _copy_native_vector(result.row_activity, n_rows)
        if n_rows > 0 and not np.any(row_activity):
            row_activity = _row_activity(model, solution)

        report = result.report
        basis_raw = tuple(
            int(result.basis.basic_vars[index])
            for index in range(n_rows)
        ) if result.basis.basic_vars else ()
        native_variable_status = None
        if result.basis.var_status:
            native_variable_status = tuple(
                _C_HALA_BASIS_STATUS.get(int(result.basis.var_status[index]), "free")
                for index in range(n_vars)
            )

        native_constraint_status = None
        if result.basis.con_status:
            native_constraint_status = tuple(
                _C_HALA_BASIS_STATUS.get(int(result.basis.con_status[index]), "free")
                for index in range(n_rows)
            )
        native_valid = (
            bool(result.basis.valid)
            if (
                result.basis.valid
                or result.basis.basic_vars
                or result.basis.var_status
                or result.basis.con_status
            )
            else None
        )
        basis_record = _basis_record(
            model,
            solution,
            row_activity,
            basis_raw,
            stop.primal_tol,
            variable_status=native_variable_status,
            constraint_status=native_constraint_status,
            valid=native_valid,
        )
        optimality_report = HalaLpOptimalityReport(
            asset_path=HALA_LP_OPTIMALITY_ASSET_PATH,
            primal_objective=float(report.primal_obj if math.isfinite(report.primal_obj) else objective_value),
            dual_objective=float(report.dual_obj if math.isfinite(report.dual_obj) else objective_value),
            duality_gap=float(report.duality_gap),
            relative_gap=float(report.relative_gap),
            max_primal_violation=float(report.max_primal_violation),
            sum_primal_violations=float(report.sum_primal_violations),
            n_primal_violations=int(report.n_primal_violations),
            max_dual_violation=float(report.max_dual_violation),
            basis_condition=float(report.basis_condition),
            iterations=int(result.base.n_iter),
            solve_time_sec=float(result.base.solve_time_sec),
        )
        elapsed = float(result.base.solve_time_sec)
        return {
            "backend": "native_c",
            "status": status,
            "message": message,
            "solution": solution,
            "objective_value": objective_value,
            "row_activity": row_activity,
            "basis_record": basis_record,
            "optimality_report": optimality_report,
            "log_entries": _native_log_entries(
                model,
                profile,
                status,
                result,
                objective_value,
                float(optimality_report.max_primal_violation),
                float(optimality_report.duality_gap),
                elapsed,
            ),
            "elapsed": elapsed,
        }
    finally:
        if result is not None:
            lib.hala_lp_result_free(ctypes.byref(result))
        _free_native_model(lib, handle)


def _model_to_solver_matrices(
    model: HalaLpModelObject,
) -> Tuple[np.ndarray, Optional[np.ndarray], Optional[np.ndarray], Optional[np.ndarray], Optional[np.ndarray], list[Tuple[float, float]]]:
    archive = _constraint_archive_dense_matrix(model.constraint_archive)
    a_ub: list[np.ndarray] = []
    b_ub: list[float] = []
    a_eq: list[np.ndarray] = []
    b_eq: list[float] = []

    for idx, row in enumerate(archive):
        ctype = model.constraint_types[idx]
        lo = model.constraint_lower[idx]
        hi = model.constraint_upper[idx]

        if ctype == "eq":
            a_eq.append(row.copy())
            b_eq.append(lo if math.isfinite(lo) else hi)
        elif ctype == "le":
            a_ub.append(row.copy())
            b_ub.append(hi)
        elif ctype == "ge":
            a_ub.append(-row.copy())
            b_ub.append(-lo)
        else:
            if math.isfinite(hi):
                a_ub.append(row.copy())
                b_ub.append(hi)
            if math.isfinite(lo):
                a_ub.append(-row.copy())
                b_ub.append(-lo)

    bounds = list(zip(model.lower_bounds, model.upper_bounds))
    return (
        np.asarray(model.objective, dtype=np.float64),
        np.asarray(a_ub, dtype=np.float64) if a_ub else None,
        np.asarray(b_ub, dtype=np.float64) if b_ub else None,
        np.asarray(a_eq, dtype=np.float64) if a_eq else None,
        np.asarray(b_eq, dtype=np.float64) if b_eq else None,
        bounds,
    )


def _basis_record(model: HalaLpModelObject,
                  solution: np.ndarray,
                  row_activity: np.ndarray,
                  raw_basic: Sequence[int],
                  tol: float,
                  variable_status: Optional[Sequence[str]] = None,
                  constraint_status: Optional[Sequence[str]] = None,
                  valid: Optional[bool] = None) -> HalaLpBasisRecord:
    n_vars = len(model.objective)
    raw_basic_columns = tuple(int(idx) for idx in raw_basic)
    basic_columns = tuple(idx for idx in raw_basic_columns if 0 <= idx < n_vars)
    basic_set = set(basic_columns)
    if variable_status is None:
        statuses = []

        for idx in range(n_vars):
            lo = model.lower_bounds[idx]
            hi = model.upper_bounds[idx]
            if idx in basic_set:
                statuses.append("basic")
            elif abs(lo - hi) <= tol:
                statuses.append("fixed")
            elif math.isfinite(hi) and abs(solution[idx] - hi) <= tol:
                statuses.append("at_upper")
            elif math.isfinite(lo) and abs(solution[idx] - lo) <= tol:
                statuses.append("at_lower")
            else:
                statuses.append("free")
        variable_status_value = tuple(statuses)
    else:
        variable_status_value = tuple(str(status) for status in variable_status)

    if constraint_status is None:
        constraint_status_value = _constraint_basis_statuses(model, row_activity, tol)
    else:
        constraint_status_value = tuple(str(status) for status in constraint_status)

    if valid is None:
        valid_value = bool(raw_basic_columns) or model.constraint_archive.n_rows == 0
    else:
        valid_value = bool(valid)

    return HalaLpBasisRecord(
        asset_path=HALA_LP_BASIS_ASSET_PATH,
        basic_columns=basic_columns,
        raw_basic_columns=raw_basic_columns,
        variable_status=variable_status_value,
        constraint_status=constraint_status_value,
        valid=valid_value,
    )


def _row_activity(model: HalaLpModelObject, solution: np.ndarray) -> np.ndarray:
    matrix = _constraint_archive_dense_matrix(model.constraint_archive)
    if matrix.size == 0:
        return np.zeros((0,), dtype=np.float64)
    return matrix @ solution


def _constraint_basis_statuses(
    model: HalaLpModelObject,
    activity: np.ndarray,
    tol: float,
) -> Tuple[str, ...]:
    statuses = []

    for idx, value in enumerate(np.asarray(activity, dtype=np.float64)):
        ctype = model.constraint_types[idx]
        lo = model.constraint_lower[idx]
        hi = model.constraint_upper[idx]
        lower_active = math.isfinite(lo) and abs(value - lo) <= tol
        upper_active = math.isfinite(hi) and abs(value - hi) <= tol

        if ctype == "eq":
            statuses.append("fixed")
        elif ctype == "le":
            statuses.append("at_upper" if upper_active else "free")
        elif ctype == "ge":
            statuses.append("at_lower" if lower_active else "free")
        else:
            if lower_active and upper_active:
                statuses.append("fixed")
            elif lower_active:
                statuses.append("at_lower")
            elif upper_active:
                statuses.append("at_upper")
            else:
                statuses.append("free")

    return tuple(statuses)


def _max_constraint_violation(model: HalaLpModelObject, activity: np.ndarray) -> Tuple[float, float, int]:
    max_violation = 0.0
    sum_violation = 0.0
    count = 0

    for idx, value in enumerate(activity):
        ctype = model.constraint_types[idx]
        lo = model.constraint_lower[idx]
        hi = model.constraint_upper[idx]
        violation = 0.0

        if ctype == "eq":
            target = lo if math.isfinite(lo) else hi
            violation = abs(value - target)
        elif ctype == "le":
            violation = max(0.0, value - hi)
        elif ctype == "ge":
            violation = max(0.0, lo - value)
        else:
            if math.isfinite(lo):
                violation = max(violation, lo - value)
            if math.isfinite(hi):
                violation = max(violation, value - hi)

        if violation > 0.0:
            count += 1
            sum_violation += violation
            max_violation = max(max_violation, violation)

    return max_violation, sum_violation, count


def _status_payload(status: str) -> Tuple[str, str]:
    mapping = {
        "optimal": ("HALA_OPTIM_CONVERGED", "optimization terminated successfully"),
        "unbounded": ("HALA_OPTIM_UNBOUNDED", "problem is unbounded"),
        "infeasible": ("HALA_OPTIM_INFEASIBLE", "problem is infeasible"),
        "max_iter": ("HALA_OPTIM_MAX_ITER", "iteration limit reached"),
        "singular": ("HALA_OPTIM_NUMERICAL_ERROR", "basis matrix became singular"),
    }
    return mapping.get(status, ("HALA_OPTIM_INVALID_MODEL", status))


def _solve_bounds_only(model: HalaLpModelObject, objective: np.ndarray) -> Tuple[np.ndarray, Dict[str, Any]]:
    solution = np.zeros_like(objective, dtype=np.float64)

    for idx, cost in enumerate(objective):
        lo = model.lower_bounds[idx]
        hi = model.upper_bounds[idx]
        if lo > hi:
            return solution, {"status": "infeasible", "iterations": 0, "basic": ()}

        if abs(cost) <= 1e-15:
            if math.isfinite(lo):
                solution[idx] = lo
            elif math.isfinite(hi) and hi < 0.0:
                solution[idx] = hi
            else:
                solution[idx] = 0.0
        elif cost > 0.0:
            if not math.isfinite(lo):
                return solution, {"status": "unbounded", "iterations": 0, "basic": ()}
            solution[idx] = lo
        else:
            if not math.isfinite(hi):
                return solution, {"status": "unbounded", "iterations": 0, "basic": ()}
            solution[idx] = hi

    return solution, {"status": "optimal", "iterations": 0, "basic": ()}


def _solve_log_entries(model: HalaLpModelObject,
                       profile: HalaLpSolverProfile,
                       result_status: str,
                       objective_value: float,
                       max_primal_violation: float,
                       duality_gap: float,
                       elapsed: float,
                       iterations: int) -> Tuple[HalaLpSolveLogEntry, ...]:
    return (
        HalaLpSolveLogEntry(
            stage="model_freeze",
            iteration=0,
            objective=float(model.objective_offset),
            max_primal_violation=0.0,
            duality_gap=math.inf,
            elapsed_sec=0.0,
            status="HALA_LP_MODEL_OBJECT_READY",
        ),
        HalaLpSolveLogEntry(
            stage="solver_profile",
            iteration=0,
            objective=float(model.objective_offset),
            max_primal_violation=0.0,
            duality_gap=math.inf,
            elapsed_sec=0.0,
            status=f"HALA_LP_PROFILE_{profile.resolved.upper().replace('-', '_')}",
        ),
        HalaLpSolveLogEntry(
            stage="solve",
            iteration=int(iterations),
            objective=float(objective_value),
            max_primal_violation=float(max_primal_violation),
            duality_gap=float(duality_gap),
            elapsed_sec=float(elapsed),
            status=result_status,
        ),
    )


def _run_python_lp_workflow(
    model: HalaLpModelObject,
    stop: HalaLpStopCriteria,
    profile: HalaLpSolverProfile,
) -> Dict[str, Any]:
    objective, a_ub, b_ub, a_eq, b_eq, bounds = _model_to_solver_matrices(model)
    solver_objective = objective if model.objective_sense == "min" else -objective

    start = time.perf_counter()
    if model.constraint_archive.n_rows == 0:
        solution, info = _solve_bounds_only(model, solver_objective)
    else:
        solution, _, info = simplex_method(
            solver_objective,
            A_ub=a_ub,
            b_ub=b_ub,
            A_eq=a_eq,
            b_eq=b_eq,
            bounds=bounds,
            max_iter=stop.max_iter,
        )
    elapsed = time.perf_counter() - start

    status, message = _status_payload(str(info.get("status", "invalid")))
    solution = np.asarray(solution, dtype=np.float64)
    if status == "HALA_OPTIM_UNBOUNDED":
        objective_value = -math.inf if model.objective_sense == "min" else math.inf
    elif status == "HALA_OPTIM_INFEASIBLE":
        objective_value = math.nan
    else:
        objective_value = float(
            np.dot(np.asarray(model.objective, dtype=np.float64), solution) + model.objective_offset
        )

    activity = _row_activity(model, solution)
    max_primal_violation, sum_primal_violations, n_primal_violations = _max_constraint_violation(
        model,
        activity,
    )
    basis = _basis_record(model, solution, activity, info.get("basic", ()), stop.primal_tol)
    report = HalaLpOptimalityReport(
        asset_path=HALA_LP_OPTIMALITY_ASSET_PATH,
        primal_objective=objective_value,
        dual_objective=objective_value if math.isfinite(objective_value) else math.nan,
        duality_gap=0.0 if status == "HALA_OPTIM_CONVERGED" else math.inf,
        relative_gap=0.0 if math.isfinite(objective_value) else math.inf,
        max_primal_violation=max_primal_violation,
        sum_primal_violations=sum_primal_violations,
        n_primal_violations=n_primal_violations,
        max_dual_violation=0.0,
        basis_condition=0.0,
        iterations=int(info.get("iterations", 0)),
        solve_time_sec=elapsed,
    )

    return {
        "backend": "python_simplex",
        "status": status,
        "message": message,
        "solution": solution,
        "objective_value": objective_value,
        "row_activity": activity,
        "basis_record": basis,
        "optimality_report": report,
        "log_entries": _solve_log_entries(
            model,
            profile,
            status,
            objective_value,
            max_primal_violation,
            report.duality_gap,
            elapsed,
            report.iterations,
        ),
        "elapsed": elapsed,
    }


def _lp_profile_uses_native_public_mainline(
    model: HalaLpModelObject,
    profile: HalaLpSolverProfile,
) -> bool:
    return (
        profile.commitment == HalaLpCommitment.PUBLIC_MAINLINE
        and profile.resolved == "revised-simplex"
        and model.constraint_archive.storage_kind == HALA_LP_SPARSE_CSR_STORAGE_KIND
    )


def _append_native_shadow_diagnostics(
    diagnostics: list[DiagnosticRecord],
    public_payload: Dict[str, Any],
    native_payload: Dict[str, Any],
    stop: HalaLpStopCriteria,
) -> None:
    public_solution = tuple(float(item) for item in public_payload["solution"])
    native_solution = tuple(float(item) for item in native_payload["solution"])
    solution_error = max(
        (abs(lhs - rhs) for lhs, rhs in zip(public_solution, native_solution)),
        default=0.0,
    )
    public_objective = float(public_payload["objective_value"])
    native_objective = float(native_payload["objective_value"])
    if math.isfinite(public_objective) and math.isfinite(native_objective):
        objective_error = abs(public_objective - native_objective)
    else:
        objective_error = 0.0 if public_objective == native_objective else math.inf

    status_match = str(native_payload["status"]) == str(public_payload["status"])
    objective_match = objective_error <= max(stop.objective_tol, 1.0e-8)
    solution_match = solution_error <= max(stop.primal_tol, 1.0e-7)
    if status_match and objective_match and solution_match:
        diagnostics.append(
            _diagnostic(
                "HALA_LP_NATIVE_SHADOW_MATCH",
                DiagnosticSeverity.INFO,
                "native LP shadow validation matched the public frozen workflow",
                public_backend=public_payload["backend"],
                native_status=native_payload["status"],
                objective_error=objective_error,
                solution_error=solution_error,
            )
        )
        return

    diagnostics.append(
        _diagnostic(
            "HALA_LP_NATIVE_SHADOW_MISMATCH",
            DiagnosticSeverity.WARNING,
            "native LP shadow validation diverged from the public frozen workflow and remains internal-validation only",
            public_backend=public_payload["backend"],
            public_status=public_payload["status"],
            native_status=native_payload["status"],
            objective_error=objective_error,
            solution_error=solution_error,
        )
    )


def _assemble_lp_workflow_bundles(
    model: HalaLpModelObject,
    stop: HalaLpStopCriteria,
    profile: HalaLpSolverProfile,
    diagnostics: Sequence[DiagnosticRecord],
    payload: Dict[str, Any],
) -> Tuple[HalaLpResultObjectBundle, HalaLpSolveLogCacheBundle]:
    status = str(payload["status"])
    message = str(payload["message"])
    objective_value = float(payload["objective_value"])
    solution = np.asarray(payload["solution"], dtype=np.float64)
    activity = np.asarray(payload["row_activity"], dtype=np.float64)
    basis = payload["basis_record"]
    report = payload["optimality_report"]
    log_entries = tuple(payload["log_entries"])

    log_bundle = HalaLpSolveLogCacheBundle(
        packet=HALA_LP_LOG_PACKET,
        schema_version=HALA_LP_SCHEMA_VERSION,
        version_tag=HALA_LP_VERSION_TAG,
        stage=HALA_LP_STAGE,
        asset_path=HALA_LP_LOG_ASSET_PATH,
        model_name=model.model_name,
        workspace_targets=_LP_INTEGRATION_TARGETS,
        solver_profile=profile,
        entries=log_entries,
    )

    result_bundle = HalaLpResultObjectBundle(
        packet=HALA_LP_RESULT_PACKET,
        schema_version=HALA_LP_SCHEMA_VERSION,
        version_tag=HALA_LP_VERSION_TAG,
        stage=HALA_LP_STAGE,
        asset_path=HALA_LP_RESULT_ASSET_PATH,
        model=model,
        solver_profile=profile,
        stop_criteria=stop,
        status=status,
        message=message,
        solution=tuple(float(item) for item in solution),
        objective_value=objective_value,
        row_activity=tuple(float(item) for item in activity),
        workspace_targets=_LP_INTEGRATION_TARGETS,
        acceptance_dimensions=tuple(item.value for item in HalaLpGateDimension),
        basis_record=basis,
        optimality_report=report,
        diagnostics=tuple(diagnostics),
    )
    return result_bundle, log_bundle


def hala_lp_run_workflow(
    model: HalaLpModelObject,
    stop_criteria: Optional[HalaLpStopCriteria] = None,
    solver_profile: Optional[HalaLpSolverProfile] = None,
    runtime_observed: bool = True,
) -> Tuple[HalaLpResultObjectBundle, HalaLpSolveLogCacheBundle]:
    stop = stop_criteria or hala_lp_stop_criteria_default()
    profile = solver_profile or hala_lp_solver_profile_select(
        model,
        runtime_observed=runtime_observed,
    )
    diagnostics = list(model.diagnostics)
    diagnostics.extend(profile.diagnostics)
    _, native_bridge_reason = _lp_native_bridge_state(runtime_observed)
    public_payload = None
    if runtime_observed and _lp_profile_uses_native_public_mainline(model, profile):
        public_payload = _run_native_lp_workflow(model, stop, profile)
        if public_payload is None:
            diagnostics.append(
                _diagnostic(
                    "HALA_LP_NATIVE_PUBLIC_FALLBACK",
                    DiagnosticSeverity.WARNING,
                    "native revised-simplex public routing was unavailable and the workflow fell back to the frozen Python simplex implementation",
                    backend="native_c",
                    reason=native_bridge_reason,
                )
            )
        else:
            diagnostics.append(
                _diagnostic(
                    "HALA_LP_NATIVE_PUBLIC_MAINLINE",
                    DiagnosticSeverity.INFO,
                    "sparse LP public workflow is executing through the self-developed native revised-simplex path",
                    backend="native_c",
                    storage_kind=model.constraint_archive.storage_kind,
                    requested=profile.requested,
                    resolved=profile.resolved,
                )
            )

    if public_payload is None:
        public_payload = _run_python_lp_workflow(model, stop, profile)
        diagnostics.append(
            _diagnostic(
                "HALA_LP_PYTHON_MAINLINE",
                DiagnosticSeverity.INFO,
                "LP foundation-frozen public workflow is executing through the self-developed Python simplex implementation while the native core stays in shadow-validation mode",
                backend="python_simplex",
                storage_kind=model.constraint_archive.storage_kind,
            )
        )

        native_payload = _run_native_lp_workflow(model, stop, profile) if runtime_observed else None
        if native_payload is None:
            if runtime_observed:
                message = (
                    "native LP shadow validation was skipped because the loaded bridge "
                    "was unavailable or failed the frozen native-gate checks"
                )
            else:
                message = (
                    "native LP shadow validation is intentionally disabled during "
                    "foundation-frozen asset assembly"
                )
            diagnostics.append(
                _diagnostic(
                    "HALA_LP_NATIVE_SHADOW_UNAVAILABLE",
                    DiagnosticSeverity.INFO,
                    message,
                    backend="native_c",
                    reason=native_bridge_reason,
                )
            )
        else:
            _append_native_shadow_diagnostics(diagnostics, public_payload, native_payload, stop)

    if profile.commitment == HalaLpCommitment.INTERNAL_VALIDATION:
        diagnostics.append(
            _diagnostic(
                "HALA_LP_PROFILE_ROUTED",
                DiagnosticSeverity.INFO,
                "the requested internal-validation profile was executed by the frozen simplex implementation",
                requested=profile.requested,
                resolved=profile.resolved,
            )
        )

    elapsed = float(public_payload["elapsed"])
    report = public_payload["optimality_report"]
    status = str(public_payload["status"])
    if elapsed > 0.0 and stop.time_limit_sec > 0.0 and elapsed > stop.time_limit_sec:
        diagnostics.append(
            _diagnostic(
                "HALA_LP_TIME_LIMIT_EXCEEDED",
                DiagnosticSeverity.WARNING,
                "LP solve exceeded the configured time limit",
                elapsed_sec=elapsed,
                time_limit_sec=stop.time_limit_sec,
            )
        )

    if stop.max_iter > 0 and int(report.iterations) >= stop.max_iter and status == "HALA_OPTIM_MAX_ITER":
        diagnostics.append(
            _diagnostic(
                "HALA_LP_STOP_ITERATION_LIMIT",
                DiagnosticSeverity.INFO,
                "LP solve stopped at the configured iteration limit",
                max_iter=stop.max_iter,
            )
        )

    return _assemble_lp_workflow_bundles(model, stop, profile, diagnostics, public_payload)


def hala_lp_sensitivity_obj(
    result: HalaLpResultObjectBundle,
    stop_criteria: Optional[HalaLpStopCriteria] = None,
) -> Tuple[Tuple[float, float], ...]:
    _ensure_sensitivity_ready(result)
    stop = stop_criteria or result.stop_criteria
    native_ranges = _native_lp_sensitivity_ranges(
        result.model,
        stop,
        "hala_lp_sensitivity_obj",
        len(result.model.objective),
    )
    if native_ranges is not None:
        return tuple((float(row[0]), float(row[1])) for row in native_ranges)

    reduced_costs = _python_lp_reduced_costs(result.model, stop)
    ranges = np.empty((len(result.model.objective), 2), dtype=np.float64)
    ranges[:, 0] = -math.inf
    ranges[:, 1] = math.inf

    for idx, status in enumerate(result.basis_record.variable_status):
        rc = float(reduced_costs[idx])
        if status == "at_lower":
            ranges[idx, 0] = -rc
        elif status == "at_upper":
            ranges[idx, 1] = -rc
        elif status == "fixed":
            ranges[idx, :] = 0.0

    return tuple((float(row[0]), float(row[1])) for row in ranges)


def hala_lp_sensitivity_rhs(
    result: HalaLpResultObjectBundle,
    stop_criteria: Optional[HalaLpStopCriteria] = None,
) -> Tuple[Tuple[float, float], ...]:
    _ensure_sensitivity_ready(result)
    stop = stop_criteria or result.stop_criteria
    native_ranges = _native_lp_sensitivity_ranges(
        result.model,
        stop,
        "hala_lp_sensitivity_rhs",
        result.model.constraint_archive.n_rows,
    )
    if native_ranges is not None:
        return tuple((float(row[0]), float(row[1])) for row in native_ranges)

    ranges = np.empty((result.model.constraint_archive.n_rows, 2), dtype=np.float64)
    ranges[:, 0] = -math.inf
    ranges[:, 1] = math.inf
    activity = np.asarray(result.row_activity, dtype=np.float64)

    for idx, ctype in enumerate(result.model.constraint_types):
        value = float(activity[idx]) if idx < activity.size else 0.0
        lo = float(result.model.constraint_lower[idx])
        hi = float(result.model.constraint_upper[idx])

        if ctype == "eq":
            ranges[idx, 0] = -(value - lo)
            ranges[idx, 1] = 0.0
        elif ctype == "le":
            ranges[idx, 0] = -math.inf
            ranges[idx, 1] = hi - value
        elif ctype == "ge":
            ranges[idx, 0] = value - lo
            ranges[idx, 1] = math.inf
        else:
            ranges[idx, 0] = value - lo
            ranges[idx, 1] = hi - value

    return tuple((float(row[0]), float(row[1])) for row in ranges)


def hala_lp_acceptance_thresholds_default() -> HalaLpAcceptanceThresholds:
    return HalaLpAcceptanceThresholds(
        require_success=True,
        max_primal_violation=1e-7,
        max_objective_error=1e-8,
        max_solution_error=1e-7,
        max_runtime_sec=5.0,
        max_iterations=2000,
    )


def hala_lp_acceptance_evaluate(
    result: HalaLpResultObjectBundle,
    sample: HalaLpRegressionSample,
) -> HalaLpAcceptanceResult:
    objective_error = abs(result.objective_value - sample.expected_objective)
    solution_error = 0.0
    if sample.expected_solution:
        solution_error = max(
            abs(lhs - rhs) for lhs, rhs in zip(result.solution, sample.expected_solution)
        )

    diagnostics = []
    thresholds = sample.thresholds

    if thresholds.require_success and result.status != "HALA_OPTIM_CONVERGED":
        diagnostics.append(
            _diagnostic(
                "HALA_LP_ACCEPTANCE_STATUS",
                DiagnosticSeverity.WARNING,
                "LP regression sample did not converge",
                status=result.status,
            )
        )
    if result.optimality_report.max_primal_violation > thresholds.max_primal_violation:
        diagnostics.append(
            _diagnostic(
                "HALA_LP_ACCEPTANCE_PRIMAL",
                DiagnosticSeverity.WARNING,
                "LP regression sample exceeded the primal-feasibility threshold",
                value=result.optimality_report.max_primal_violation,
                threshold=thresholds.max_primal_violation,
            )
        )
    if objective_error > thresholds.max_objective_error:
        diagnostics.append(
            _diagnostic(
                "HALA_LP_ACCEPTANCE_OBJECTIVE",
                DiagnosticSeverity.WARNING,
                "LP regression sample exceeded the objective threshold",
                value=objective_error,
                threshold=thresholds.max_objective_error,
            )
        )
    if solution_error > thresholds.max_solution_error:
        diagnostics.append(
            _diagnostic(
                "HALA_LP_ACCEPTANCE_SOLUTION",
                DiagnosticSeverity.WARNING,
                "LP regression sample exceeded the solution threshold",
                value=solution_error,
                threshold=thresholds.max_solution_error,
            )
        )
    if result.optimality_report.solve_time_sec > thresholds.max_runtime_sec:
        diagnostics.append(
            _diagnostic(
                "HALA_LP_ACCEPTANCE_TIME",
                DiagnosticSeverity.WARNING,
                "LP regression sample exceeded the runtime threshold",
                value=result.optimality_report.solve_time_sec,
                threshold=thresholds.max_runtime_sec,
            )
        )
    if result.optimality_report.iterations > thresholds.max_iterations:
        diagnostics.append(
            _diagnostic(
                "HALA_LP_ACCEPTANCE_ITERATIONS",
                DiagnosticSeverity.WARNING,
                "LP regression sample exceeded the iteration threshold",
                value=result.optimality_report.iterations,
                threshold=thresholds.max_iterations,
            )
        )

    return HalaLpAcceptanceResult(
        passed=not diagnostics,
        objective_error=objective_error,
        solution_error=solution_error,
        runtime_sec=result.optimality_report.solve_time_sec,
        iterations=result.optimality_report.iterations,
        diagnostics=tuple(diagnostics),
    )


def _hala_lp_all_regression_samples() -> Tuple[HalaLpRegressionSample, ...]:
    thresholds = hala_lp_acceptance_thresholds_default()

    teaching_model = hala_lp_model_object_create(
        objective=(-3.0, -2.0),
        constraint_matrix=((1.0, 1.0), (1.0, 0.0), (0.0, 1.0)),
        constraint_upper=(4.0, 2.0, 3.0),
        bounds=((0.0, None), (0.0, None)),
        model_name="lp_teaching_sample",
        variable_names=("x", "y"),
        constraint_names=("sum_cap", "x_cap", "y_cap"),
    )

    dense_regression_model = hala_lp_model_object_create(
        objective=(2.0, 1.0, 3.0),
        constraint_matrix=((1.0, 1.0, 1.0), (1.0, 2.0, 0.0)),
        constraint_lower=(4.0, 2.0),
        constraint_upper=(4.0, math.inf),
        constraint_types=("eq", "ge"),
        bounds=((0.0, None), (0.0, None), (0.0, None)),
        model_name="lp_dense_regression_sample",
        variable_names=("x0", "x1", "x2"),
        constraint_names=("mass_balance", "coverage"),
    )

    sparse_load_archive = hala_lp_constraint_matrix_archive_create_sparse(
        shape=(2, 3),
        row_ptr=(0, 3, 5),
        col_idx=(0, 1, 2, 0, 1),
        nonzero_values=(1.0, 1.0, 1.0, 1.0, 2.0),
        row_names=("mass_balance", "coverage"),
        column_names=("x0", "x1", "x2"),
    )
    sparse_load_model = hala_lp_model_object_create(
        objective=(2.0, 1.0, 3.0),
        constraint_archive=sparse_load_archive,
        constraint_lower=(4.0, 2.0),
        constraint_upper=(4.0, math.inf),
        constraint_types=("eq", "ge"),
        bounds=((0.0, None), (0.0, None), (0.0, None)),
        model_name="lp_sparse_load_regression_sample",
    )

    industrial_model = hala_lp_model_object_create(
        objective=(-7.0, -5.0),
        constraint_matrix=((1.0, 1.0), (2.0, 1.0), (1.0, 0.0)),
        constraint_upper=(6.0, 8.0, 4.0),
        constraint_types=("le", "le", "le"),
        bounds=((0.0, None), (0.0, None)),
        model_name="lp_factory_mix_regression_sample",
        variable_names=("plant_a", "plant_b"),
        constraint_names=("combined_capacity", "material_capacity", "plant_a_cap"),
    )

    return (
        HalaLpRegressionSample(
            packet=HALA_LP_SAMPLE_PACKET,
            schema_version=HALA_LP_SCHEMA_VERSION,
            version_tag=HALA_LP_VERSION_TAG,
            stage=HALA_LP_STAGE,
            asset_path=f"{HALA_LP_SAMPLE_ASSET_ROOT}/lp_teaching_sample",
            name="lp_teaching_sample",
            scenario="linear programming teaching sample",
            reference_profile="matlab_optimization_toolbox_workflow_reference",
            model=teaching_model,
            expected_solution=(2.0, 2.0),
            expected_objective=-10.0,
            thresholds=thresholds,
            tags=("teaching", "public", "lp"),
        ),
        HalaLpRegressionSample(
            packet=HALA_LP_SAMPLE_PACKET,
            schema_version=HALA_LP_SCHEMA_VERSION,
            version_tag=HALA_LP_VERSION_TAG,
            stage=HALA_LP_STAGE,
            asset_path=f"{HALA_LP_SAMPLE_ASSET_ROOT}/lp_dense_regression_sample",
            name="lp_dense_regression_sample",
            scenario="dense regression sample for long-horizon LP smoke checks",
            reference_profile="gurobi_capability_threshold",
            model=dense_regression_model,
            expected_solution=(0.0, 4.0, 0.0),
            expected_objective=4.0,
            thresholds=thresholds,
            tags=("regression", "public", "lp"),
        ),
        HalaLpRegressionSample(
            packet=HALA_LP_SAMPLE_PACKET,
            schema_version=HALA_LP_SCHEMA_VERSION,
            version_tag=HALA_LP_VERSION_TAG,
            stage=HALA_LP_STAGE,
            asset_path=f"{HALA_LP_SAMPLE_ASSET_ROOT}/lp_sparse_load_regression_sample",
            name="lp_sparse_load_regression_sample",
            scenario="sparse archive regression sample for model-loading and formal object reuse",
            reference_profile="matlab_optimization_toolbox_workflow_reference",
            model=sparse_load_model,
            expected_solution=(0.0, 4.0, 0.0),
            expected_objective=4.0,
            thresholds=thresholds,
            tags=("sparse", "regression", "public", "lp"),
        ),
        HalaLpRegressionSample(
            packet=HALA_LP_SAMPLE_PACKET,
            schema_version=HALA_LP_SCHEMA_VERSION,
            version_tag=HALA_LP_VERSION_TAG,
            stage=HALA_LP_STAGE,
            asset_path=f"{HALA_LP_SAMPLE_ASSET_ROOT}/lp_factory_mix_regression_sample",
            name="lp_factory_mix_regression_sample",
            scenario="industrial LP factory mix regression sample",
            reference_profile="cplex_result_interpretation_threshold",
            model=industrial_model,
            expected_solution=(2.0, 4.0),
            expected_objective=-34.0,
            thresholds=thresholds,
            tags=("industrial", "regression", "public", "lp"),
        ),
    )


def hala_lp_regression_samples() -> Tuple[HalaLpRegressionSample, ...]:
    return tuple(sample for sample in _hala_lp_all_regression_samples() if "public" in sample.tags)


def _hala_lp_sample_commitment(sample: HalaLpRegressionSample) -> HalaLpCommitment:
    if "public" in sample.tags:
        return HalaLpCommitment.PUBLIC_MAINLINE
    return HalaLpCommitment.INTERNAL_VALIDATION


def hala_lp_formal_objects() -> Tuple[HalaLpFormalObject, ...]:
    workflow_contracts = hala_lp_workflow_contracts()

    def required_by(object_id: str) -> Tuple[str, ...]:
        return tuple(
            contract.workflow_id
            for contract in workflow_contracts
            if object_id in contract.required_objects
        )

    return (
        HalaLpFormalObject(
            object_id="lp_model_object",
            display_name="LP Model Object",
            asset_path=HALA_LP_MODEL_ASSET_PATH,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            required_by_workflows=required_by("lp_model_object"),
            integration_targets=_LP_INTEGRATION_TARGETS,
        ),
        HalaLpFormalObject(
            object_id="constraint_matrix_archive",
            display_name="Constraint Matrix Archive",
            asset_path=HALA_LP_ARCHIVE_ASSET_PATH,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            required_by_workflows=required_by("constraint_matrix_archive"),
            integration_targets=_LP_INTEGRATION_TARGETS,
        ),
        HalaLpFormalObject(
            object_id="basis_record",
            display_name="Basis Record",
            asset_path=HALA_LP_BASIS_ASSET_PATH,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            required_by_workflows=required_by("basis_record"),
            integration_targets=_LP_INTEGRATION_TARGETS,
        ),
        HalaLpFormalObject(
            object_id="optimality_report",
            display_name="Optimality Report",
            asset_path=HALA_LP_OPTIMALITY_ASSET_PATH,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            required_by_workflows=required_by("optimality_report"),
            integration_targets=_LP_INTEGRATION_TARGETS,
        ),
        HalaLpFormalObject(
            object_id="result_object_bundle",
            display_name="Result Object Bundle",
            asset_path=HALA_LP_RESULT_ASSET_PATH,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            required_by_workflows=required_by("result_object_bundle"),
            integration_targets=_LP_INTEGRATION_TARGETS,
        ),
        HalaLpFormalObject(
            object_id="solve_log_cache_bundle",
            display_name="Solve Log Cache Bundle",
            asset_path=HALA_LP_LOG_ASSET_PATH,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            required_by_workflows=required_by("solve_log_cache_bundle"),
            integration_targets=_LP_INTEGRATION_TARGETS,
        ),
        HalaLpFormalObject(
            object_id="regression_sample_bundle",
            display_name="Regression Sample Bundle",
            asset_path=HALA_LP_SAMPLE_ASSET_ROOT,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            required_by_workflows=required_by("regression_sample_bundle"),
            integration_targets=_LP_INTEGRATION_TARGETS,
        ),
    )


def hala_lp_object_semantic_contracts() -> Tuple[HalaLpObjectSemanticContract, ...]:
    shared_alignment = (
        "runtime.error_model",
        "runtime.diagnostic_tags",
        "memory.object_pool",
        "array.tensor_sparse_container",
        "numeric.special_function_core",
    )
    return (
        HalaLpObjectSemanticContract(
            object_id="lp_model_object",
            display_name="LP Model Object",
            asset_path=HALA_LP_MODEL_ASSET_PATH,
            packet=HALA_LP_MODEL_PACKET,
            schema_version=HALA_LP_SCHEMA_VERSION,
            version_tag=HALA_LP_VERSION_TAG,
            field_names=_dataclass_field_names(HalaLpModelObject),
            required_fields=(
                "packet",
                "schema_version",
                "version_tag",
                "stage",
                "asset_path",
                "model_name",
                "objective_sense",
                "objective",
                "constraint_archive",
                "lower_bounds",
                "upper_bounds",
                "constraint_lower",
                "constraint_upper",
            ),
            version_semantics=(
                "schema_version identifies the frozen LP object schema and must remain lp.freeze.v1 during the foundation stage",
                "version_tag identifies the HaLa LP contract family and must remain hala.optim.lp.freeze.v1 for checked-in assets",
                "stage remains foundation_frozen until the first-usable promotion rules pass",
            ),
            parameter_semantics=(
                "objective_sense is min or max and the internal solver may normalize max problems without changing the frozen object",
                "objective_offset is finite and participates in result objective interpretation",
                "constraint bounds use -inf and inf for open sides and never use NaN",
                "variable and constraint names must match the constraint archive column and row names",
            ),
            result_semantics=(
                "the model object is the canonical source for result model replay",
                "constraint_archive is the only public carrier for matrix storage details",
            ),
            shared_foundation_alignment=shared_alignment,
            interpretation_notes=(
                "model validation reports diagnostics through the unified runtime diagnostic record shape",
                "dense and sparse archives are interchangeable only through the formal constraint_matrix_archive contract",
            ),
            public=True,
        ),
        HalaLpObjectSemanticContract(
            object_id="constraint_matrix_archive",
            display_name="Constraint Matrix Archive",
            asset_path=HALA_LP_ARCHIVE_ASSET_PATH,
            packet=HALA_LP_MODEL_PACKET,
            schema_version=HALA_LP_SCHEMA_VERSION,
            version_tag=HALA_LP_VERSION_TAG,
            field_names=_dataclass_field_names(HalaLpConstraintMatrixArchive),
            required_fields=(
                "packet",
                "schema_version",
                "version_tag",
                "asset_path",
                "storage_kind",
                "n_rows",
                "n_cols",
                "nnz",
                "density",
                "row_names",
                "column_names",
            ),
            version_semantics=(
                "storage_kind is frozen to dense_row_major or sparse_csr in lp.freeze.v1",
                "sparse_csr payloads require row_ptr, col_idx and nonzero_values to be canonical",
                "dense payloads use values as the row-major source of truth",
            ),
            parameter_semantics=(
                "n_rows and n_cols must match all row, column, bound and matrix payload lengths",
                "density is metadata derived from nnz and shape and is checked on load",
                "sparse rows must have strictly increasing column indexes",
            ),
            result_semantics=(
                "archive metadata is reused by solve-log and result packs without private matrix-cache semantics",
                "row and column names are the public bridge between modeling, loading and result interpretation",
            ),
            shared_foundation_alignment=shared_alignment,
            interpretation_notes=(
                "sparse_csr is the public sparse-container path for LP foundation assets",
                "format readers reject dense rows that disagree with sparse CSR payloads",
            ),
            public=True,
        ),
        HalaLpObjectSemanticContract(
            object_id="basis_record",
            display_name="Basis Record",
            asset_path=HALA_LP_BASIS_ASSET_PATH,
            packet=HALA_LP_RESULT_PACKET,
            schema_version=HALA_LP_SCHEMA_VERSION,
            version_tag=HALA_LP_VERSION_TAG,
            field_names=_dataclass_field_names(HalaLpBasisRecord),
            required_fields=(
                "asset_path",
                "basic_columns",
                "raw_basic_columns",
                "variable_status",
                "constraint_status",
                "valid",
            ),
            version_semantics=(
                "basis statuses are interpreted using the frozen LP basis status vocabulary",
                "raw_basic_columns preserves native solver indexes while basic_columns exposes public column indexes",
            ),
            parameter_semantics=(
                "variable_status length follows the model variable count",
                "constraint_status length follows the model constraint count",
                "valid marks whether basis interpretation is safe for downstream workflows",
            ),
            result_semantics=(
                "basis_record explains active bounds and basic variables for result-object consumers",
                "constraint_status is required for solver-selection and stopping-criteria workflow outputs",
            ),
            shared_foundation_alignment=shared_alignment,
            interpretation_notes=(
                "basis status values remain basic, at_lower, at_upper, free, fixed or superbasic",
                "public result bundles must not infer basis semantics from private solver caches",
            ),
            public=True,
        ),
        HalaLpObjectSemanticContract(
            object_id="optimality_report",
            display_name="Optimality Report",
            asset_path=HALA_LP_OPTIMALITY_ASSET_PATH,
            packet=HALA_LP_RESULT_PACKET,
            schema_version=HALA_LP_SCHEMA_VERSION,
            version_tag=HALA_LP_VERSION_TAG,
            field_names=_dataclass_field_names(HalaLpOptimalityReport),
            required_fields=(
                "asset_path",
                "primal_objective",
                "dual_objective",
                "duality_gap",
                "relative_gap",
                "max_primal_violation",
                "max_dual_violation",
                "basis_condition",
                "iterations",
                "solve_time_sec",
            ),
            version_semantics=(
                "report fields retain the lp.freeze.v1 interpretation for acceptance gates and workspace entry display",
                "solve_time_sec is canonicalized to zero in frozen checked-in assets",
            ),
            parameter_semantics=(
                "primal and dual feasibility tolerances come from the formal stop criteria",
                "basis_condition is an interpretation field and may be infinity when unavailable",
            ),
            result_semantics=(
                "duality_gap and relative_gap are the public optimality explanation fields",
                "max_primal_violation and max_dual_violation feed numerical-stability gates",
                "iterations and solve_time_sec feed performance-ceiling gates",
            ),
            shared_foundation_alignment=shared_alignment,
            interpretation_notes=(
                "optimality report is the only public result explanation surface for acceptance gates",
                "solver-specific residual details stay in diagnostics or solve-log entries",
            ),
            public=True,
        ),
    )


def hala_lp_workflow_contracts() -> Tuple[HalaLpWorkflowContract, ...]:
    return (
        HalaLpWorkflowContract(
            workflow_id="optimization_object_modeling_and_constraint_boundary_confirmation",
            display_name="Optimization Object Modeling and Constraint Boundary Confirmation",
            required_objects=("lp_model_object", "constraint_matrix_archive"),
            outputs=("lp_model_object", "constraint_matrix_archive"),
            entrypoint="hala_lp_model_object_create",
            output_bindings={
                "lp_model_object": "model",
                "constraint_matrix_archive": "model.constraint_archive",
            },
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        HalaLpWorkflowContract(
            workflow_id="problem_data_preparation_and_model_loading",
            display_name="Problem Data Preparation and Model Loading",
            required_objects=("lp_model_object", "constraint_matrix_archive", "solve_log_cache_bundle"),
            outputs=("lp_model_object", "constraint_matrix_archive", "solve_log_cache_bundle"),
            entrypoint="hala_lp_run_workflow",
            output_bindings={
                "lp_model_object": "result_bundle.model",
                "constraint_matrix_archive": "result_bundle.model.constraint_archive",
                "solve_log_cache_bundle": "log_bundle",
            },
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        HalaLpWorkflowContract(
            workflow_id="solver_selection_and_stopping_criteria_configuration",
            display_name="Solver Selection and Stopping Criteria Configuration",
            required_objects=(
                "lp_model_object",
                "constraint_matrix_archive",
                "solve_log_cache_bundle",
                "basis_record",
                "optimality_report",
                "result_object_bundle",
            ),
            outputs=("basis_record", "optimality_report", "result_object_bundle", "solve_log_cache_bundle"),
            entrypoint="hala_lp_run_workflow",
            output_bindings={
                "basis_record": "result_bundle.basis_record",
                "optimality_report": "result_bundle.optimality_report",
                "result_object_bundle": "result_bundle",
                "solve_log_cache_bundle": "log_bundle",
            },
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
    )


def _workflow_runtime_context(
    model: HalaLpModelObject,
    result_bundle: HalaLpResultObjectBundle,
    log_bundle: HalaLpSolveLogCacheBundle,
) -> Dict[str, Any]:
    return {
        "model": model,
        "result_bundle": result_bundle,
        "log_bundle": log_bundle,
    }


def _resolve_workflow_binding(context: Dict[str, Any], binding: str) -> Any:
    current: Any = context
    if not binding:
        return None

    for segment in binding.split("."):
        if isinstance(current, dict):
            if segment not in current:
                return None
            current = current[segment]
        else:
            if not hasattr(current, segment):
                return None
            current = getattr(current, segment)

        if current is None:
            return None

    return current


def _workflow_contract_output_failures(
    contract: HalaLpWorkflowContract,
    case: HalaLpAcceptanceCaseBundle,
    formal_objects_by_id: Dict[str, HalaLpFormalObject],
) -> Tuple[str, ...]:
    failures = []
    entrypoint = globals().get(contract.entrypoint)
    if not callable(entrypoint):
        failures.append("missing_entrypoint")

    if set(contract.outputs) != set(contract.output_bindings):
        failures.append("output_binding_mismatch")

    context = _workflow_runtime_context(case.result.model, case.result, case.log_bundle)
    for output_id in contract.outputs:
        binding = contract.output_bindings.get(output_id, "")
        resolved = _resolve_workflow_binding(context, binding)
        if resolved is None:
            failures.append(f"missing_output:{output_id}")
            continue

        formal_object = formal_objects_by_id.get(output_id)
        if formal_object is None:
            failures.append(f"missing_formal_object:{output_id}")
            continue

        resolved_asset_path = getattr(resolved, "asset_path", None)
        if resolved_asset_path != formal_object.asset_path:
            failures.append(f"asset_path_mismatch:{output_id}")

    return tuple(failures)


def hala_lp_acceptance_gates() -> Tuple[HalaLpAcceptanceGate, ...]:
    thresholds = hala_lp_acceptance_thresholds_default()
    return (
        HalaLpAcceptanceGate(
            gate_id="lp_functional_completeness_gate",
            dimension=HalaLpGateDimension.FUNCTIONAL_COMPLETENESS,
            metric_id="formal_object_coverage_ratio",
            comparator=">=",
            threshold=1.0,
            unit="ratio",
            evidence_assets=(HALA_LP_FOUNDATION_ASSET_PATH, HALA_LP_ASSET_CATALOG_PATH),
        ),
        HalaLpAcceptanceGate(
            gate_id="lp_workflow_contract_gate",
            dimension=HalaLpGateDimension.FUNCTIONAL_COMPLETENESS,
            metric_id="workflow_coverage_ratio",
            comparator=">=",
            threshold=1.0,
            unit="ratio",
            evidence_assets=(HALA_LP_FORMAL_OBJECTS_ASSET_PATH, HALA_LP_WORKFLOWS_ASSET_PATH),
        ),
        HalaLpAcceptanceGate(
            gate_id="lp_workflow_output_gate",
            dimension=HalaLpGateDimension.FUNCTIONAL_COMPLETENESS,
            metric_id="workflow_output_coverage_ratio",
            comparator=">=",
            threshold=1.0,
            unit="ratio",
            evidence_assets=(
                HALA_LP_WORKFLOWS_ASSET_PATH,
                HALA_LP_RESULT_ASSET_PATH,
                HALA_LP_LOG_ASSET_PATH,
            ),
        ),
        HalaLpAcceptanceGate(
            gate_id="lp_workspace_route_gate",
            dimension=HalaLpGateDimension.FUNCTIONAL_COMPLETENESS,
            metric_id="workspace_route_coverage_ratio",
            comparator=">=",
            threshold=1.0,
            unit="ratio",
            evidence_assets=(HALA_LP_WORKSPACE_ROUTES_ASSET_PATH, HALA_LP_WORKSPACE_ENTRY_ASSET_PATH),
        ),
        HalaLpAcceptanceGate(
            gate_id="lp_numerical_stability_gate",
            dimension=HalaLpGateDimension.NUMERICAL_STABILITY,
            metric_id="max_primal_violation",
            comparator="<=",
            threshold=thresholds.max_primal_violation,
            unit="residual",
            evidence_assets=(HALA_LP_OPTIMALITY_ASSET_PATH, HALA_LP_SAMPLE_ASSET_ROOT),
        ),
        HalaLpAcceptanceGate(
            gate_id="lp_performance_ceiling_gate",
            dimension=HalaLpGateDimension.PERFORMANCE_CEILING,
            metric_id="max_iterations",
            comparator="<=",
            threshold=float(thresholds.max_iterations),
            unit="iterations",
            evidence_assets=(HALA_LP_LOG_ASSET_PATH, HALA_LP_SAMPLE_ASSET_ROOT),
        ),
    )


def hala_lp_template_assets() -> Tuple[HalaLpTemplateAsset, ...]:
    return (
        HalaLpTemplateAsset(
            template_id="lp_teaching_template",
            scenario="linear programming teaching sample",
            workflow_id="optimization_object_modeling_and_constraint_boundary_confirmation",
            asset_path=f"{HALA_LP_SAMPLE_ASSET_ROOT}/templates/lp_teaching_template",
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            reference_profile="matlab_optimization_toolbox_workflow_reference",
        ),
        HalaLpTemplateAsset(
            template_id="qp_research_reproduction_template",
            scenario="quadratic programming research reproduction experiment",
            workflow_id="solver_selection_and_stopping_criteria_configuration",
            asset_path=f"{HALA_LP_SAMPLE_ASSET_ROOT}/templates/qp_research_reproduction_template",
            commitment=HalaLpCommitment.INTERNAL_VALIDATION,
            reference_profile="gurobi_capability_threshold",
        ),
    )


def hala_lp_template_bundles() -> Tuple[HalaLpTemplateBundle, ...]:
    samples = {sample.name: sample.model for sample in hala_lp_regression_samples()}
    teaching_model = samples["lp_teaching_sample"]
    qp_seed_model = samples["lp_dense_regression_sample"]
    teaching_stop = hala_lp_stop_criteria_default()
    qp_stop = replace(
        teaching_stop,
        max_iter=4000,
        objective_tol=1.0e-9,
        time_limit_sec=120.0,
    )

    return (
        HalaLpTemplateBundle(
            packet=HALA_LP_SAMPLE_PACKET,
            schema_version=HALA_LP_SCHEMA_VERSION,
            version_tag=HALA_LP_VERSION_TAG,
            stage=HALA_LP_STAGE,
            template_id="lp_teaching_template",
            asset_path=f"{HALA_LP_SAMPLE_ASSET_ROOT}/templates/lp_teaching_template",
            scenario="linear programming teaching sample",
            workflow_id="optimization_object_modeling_and_constraint_boundary_confirmation",
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            reference_profile="matlab_optimization_toolbox_workflow_reference",
            audience=(
                "optimization_solver_algorithm_engineer",
                "optimization_solver_application_researcher",
            ),
            frozen_object_bindings=(
                "lp_model_object",
                "constraint_matrix_archive",
                "basis_record",
                "optimality_report",
            ),
            integration_targets=_LP_INTEGRATION_TARGETS,
            default_solver_profile=hala_lp_solver_profile_select(
                teaching_model,
                requested="dual-simplex",
            ),
            default_stop_criteria=teaching_stop,
            model_blueprint={
                "problem_class": "linear_programming",
                "seed_sample": "lp_teaching_sample",
                "editable_sections": (
                    "objective",
                    "constraint_matrix_archive",
                    "constraint_bounds",
                    "variable_bounds",
                ),
                "deliverables": (
                    "lp_model_object",
                    "constraint_matrix_archive",
                    "result_object_bundle",
                    "solve_log_cache_bundle",
                ),
            },
            acceptance_dimensions=tuple(item.value for item in HalaLpGateDimension),
            diagnostics=(
                _diagnostic(
                    "HALA_LP_TEMPLATE_PUBLIC",
                    DiagnosticSeverity.INFO,
                    "LP teaching template is a public mainline asset for object modeling and boundary confirmation",
                    template_id="lp_teaching_template",
                ),
            ),
        ),
        HalaLpTemplateBundle(
            packet=HALA_LP_SAMPLE_PACKET,
            schema_version=HALA_LP_SCHEMA_VERSION,
            version_tag=HALA_LP_VERSION_TAG,
            stage=HALA_LP_STAGE,
            template_id="qp_research_reproduction_template",
            asset_path=f"{HALA_LP_SAMPLE_ASSET_ROOT}/templates/qp_research_reproduction_template",
            scenario="quadratic programming research reproduction experiment",
            workflow_id="solver_selection_and_stopping_criteria_configuration",
            commitment=HalaLpCommitment.INTERNAL_VALIDATION,
            reference_profile="gurobi_capability_threshold",
            audience=(
                "optimization_solver_algorithm_engineer",
                "optimization_solver_application_researcher",
            ),
            frozen_object_bindings=(
                "lp_model_object",
                "constraint_matrix_archive",
                "basis_record",
                "optimality_report",
            ),
            integration_targets=_LP_INTEGRATION_TARGETS,
            default_solver_profile=hala_lp_solver_profile_select(
                qp_seed_model,
                requested="interior-point",
            ),
            default_stop_criteria=qp_stop,
            model_blueprint={
                "problem_class": "quadratic_programming",
                "linear_object_dependencies": (
                    "lp_model_object",
                    "constraint_matrix_archive",
                ),
                "research_payload": (
                    "quadratic_hessian",
                    "linear_constraints",
                    "stopping_criteria",
                    "result_interpretation",
                ),
                "external_bridge_policy": dict(_LP_EXTERNAL_BRIDGE_POLICY),
            },
            acceptance_dimensions=tuple(item.value for item in HalaLpGateDimension),
            diagnostics=(
                _diagnostic(
                    "HALA_LP_TEMPLATE_INTERNAL",
                    DiagnosticSeverity.INFO,
                    "QP research reproduction template remains in internal-validation mode until the first usable capability stage",
                    template_id="qp_research_reproduction_template",
                ),
            ),
        ),
    )


def hala_lp_workspace_routes() -> Tuple[HalaLpWorkspaceRoute, ...]:
    return (
        HalaLpWorkspaceRoute(
            route_id="hala.optim.lp.desktop_workspace_entry",
            display_name="LP Desktop Workspace Entry",
            target="desktop_shell.workspace",
            package_kinds=_LP_WORKSPACE_PACKAGE_KINDS,
            required_objects=_LP_WORKSPACE_REQUIRED_OBJECTS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            project_space_family="hala_optim",
            scheduler_lane="hala.optim.lp.foundation",
            public=True,
        ),
        HalaLpWorkspaceRoute(
            route_id="hala.optim.lp.task_scheduler_entry",
            display_name="LP Task Scheduler Entry",
            target="task_scheduler",
            package_kinds=_LP_WORKSPACE_PACKAGE_KINDS,
            required_objects=_LP_WORKSPACE_REQUIRED_OBJECTS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            project_space_family="hala_optim",
            scheduler_lane="hala.optim.lp.foundation",
            public=True,
        ),
        HalaLpWorkspaceRoute(
            route_id="hala.optim.lp.project_space_entry",
            display_name="LP Project Space Entry",
            target="project_space",
            package_kinds=_LP_WORKSPACE_PACKAGE_KINDS,
            required_objects=_LP_WORKSPACE_REQUIRED_OBJECTS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            project_space_family="hala_optim",
            scheduler_lane="hala.optim.lp.foundation",
            public=True,
        ),
    )


def hala_lp_stage_deliverables() -> Tuple[HalaLpStageDeliverable, ...]:
    return (
        HalaLpStageDeliverable(
            deliverable_id="foundation_formal_lp_objects",
            category="function",
            asset_path=HALA_LP_RESULT_ASSET_PATH,
            stage=HalaLpStage.FOUNDATION_FROZEN.value,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            audience=_LP_AUDIENCE,
        ),
        HalaLpStageDeliverable(
            deliverable_id="foundation_lp_acceptance_report",
            category="acceptance",
            asset_path=HALA_LP_ACCEPTANCE_REPORT_ASSET_PATH,
            stage=HalaLpStage.FOUNDATION_FROZEN.value,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            audience=_LP_AUDIENCE,
        ),
        HalaLpStageDeliverable(
            deliverable_id="foundation_lp_diagnostic_contract",
            category="diagnostics",
            asset_path=HALA_LP_LOG_ASSET_PATH,
            stage=HalaLpStage.FOUNDATION_FROZEN.value,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            audience=_LP_AUDIENCE,
        ),
        HalaLpStageDeliverable(
            deliverable_id="foundation_lp_workflow_contracts",
            category="workflow_contracts",
            asset_path=HALA_LP_WORKFLOWS_ASSET_PATH,
            stage=HalaLpStage.FOUNDATION_FROZEN.value,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            audience=_LP_AUDIENCE,
        ),
        HalaLpStageDeliverable(
            deliverable_id="foundation_lp_reference_documentation",
            category="documentation",
            asset_path=HALA_LP_FOUNDATION_ASSET_PATH,
            stage=HalaLpStage.FOUNDATION_FROZEN.value,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            audience=_LP_AUDIENCE,
        ),
        HalaLpStageDeliverable(
            deliverable_id="foundation_lp_object_semantics_contract",
            category="object_semantics",
            asset_path=HALA_LP_OBJECT_SEMANTICS_ASSET_PATH,
            stage=HalaLpStage.FOUNDATION_FROZEN.value,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            audience=_LP_AUDIENCE,
        ),
        HalaLpStageDeliverable(
            deliverable_id="foundation_lp_template_assets",
            category="templates",
            asset_path=HALA_LP_TEMPLATE_BUNDLES_ASSET_PATH,
            stage=HalaLpStage.FOUNDATION_FROZEN.value,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            audience=_LP_AUDIENCE,
        ),
        HalaLpStageDeliverable(
            deliverable_id="foundation_lp_public_samples",
            category="public_samples",
            asset_path=HALA_LP_SAMPLE_ASSET_ROOT,
            stage=HalaLpStage.FOUNDATION_FROZEN.value,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            audience=_LP_AUDIENCE,
        ),
        HalaLpStageDeliverable(
            deliverable_id="foundation_lp_workspace_routes",
            category="integration",
            asset_path=HALA_LP_WORKSPACE_ROUTES_ASSET_PATH,
            stage=HalaLpStage.FOUNDATION_FROZEN.value,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            audience=_LP_AUDIENCE,
        ),
        HalaLpStageDeliverable(
            deliverable_id="foundation_lp_workspace_entry",
            category="workspace_entry",
            asset_path=HALA_LP_WORKSPACE_ENTRY_ASSET_PATH,
            stage=HalaLpStage.FOUNDATION_FROZEN.value,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
            audience=_LP_AUDIENCE,
        ),
    )


def hala_lp_promotion_rules() -> Tuple[HalaLpPromotionRule, ...]:
    return (
        HalaLpPromotionRule(
            capability_id="lp_frozen_objects",
            current_commitment=HalaLpCommitment.PUBLIC_MAINLINE.value,
            target_commitment="first_usable_mainline",
            target_stage=HalaLpStage.FIRST_USABLE.value,
            condition="lp_model_object, constraint_matrix_archive, basis_record, and optimality_report stay schema-stable and pass all three acceptance dimensions inside desktop shell workspace, task scheduler, and project space",
        ),
        HalaLpPromotionRule(
            capability_id="result_and_log_asset_packs",
            current_commitment=HalaLpCommitment.PUBLIC_MAINLINE.value,
            target_commitment="first_usable_mainline",
            target_stage=HalaLpStage.FIRST_USABLE.value,
            condition="optimization_result_object_pack, model_and_solve_log_cache_bundle, and industrial_case_and_regression_sample_bundle are reused directly by public workflows without temporary scripts or private cache semantics",
        ),
        HalaLpPromotionRule(
            capability_id=_LP_CAPABILITY_REVISED_SIMPLEX,
            current_commitment=HalaLpCommitment.INTERNAL_VALIDATION.value,
            target_commitment="public_mainline",
            target_stage=HalaLpStage.FIRST_USABLE.value,
            condition="the revised-simplex path uses the frozen LP objects, shared runtime diagnostics, and self-developed solver code while matching public acceptance samples and stopping-criteria contracts",
        ),
        HalaLpPromotionRule(
            capability_id=_LP_CAPABILITY_INTERIOR_POINT,
            current_commitment=HalaLpCommitment.INTERNAL_VALIDATION.value,
            target_commitment="public_mainline",
            target_stage=HalaLpStage.CROSS_MODULE.value,
            condition="the interior-point path completes LP and QP workflow handoff through frozen result objects, shared diagnostics, and self-developed solver assets without external bridge dependency",
        ),
        HalaLpPromotionRule(
            capability_id=_LP_CAPABILITY_QP_RESEARCH_TEMPLATE,
            current_commitment=HalaLpCommitment.INTERNAL_VALIDATION.value,
            target_commitment="public_mainline",
            target_stage=HalaLpStage.CROSS_MODULE.value,
            condition="the QP research reproduction template runs through frozen LP object carriers, formal stop-criteria configuration, and self-developed QP or LP result interpretation before public promotion",
        ),
        HalaLpPromotionRule(
            capability_id=_LP_CAPABILITY_AVX2_BATCH,
            current_commitment=HalaLpCommitment.INTERNAL_VALIDATION.value,
            target_commitment="performance_promoted",
            target_stage=HalaLpStage.PERFORMANCE_CLOSURE.value,
            condition="avx2 small LP and QP batch routing shows user-visible end-to-end latency reduction while preserving frozen object semantics and shared error-model behavior",
        ),
        HalaLpPromotionRule(
            capability_id=_LP_CAPABILITY_AVX512_BATCH,
            current_commitment=HalaLpCommitment.INTERNAL_VALIDATION.value,
            target_commitment="performance_promoted",
            target_stage=HalaLpStage.PERFORMANCE_CLOSURE.value,
            condition="avx512 dense-constraint and gradient batches improve supported-hardware throughput without splitting diagnostics, result interpretation, or regression evidence assets",
        ),
        HalaLpPromotionRule(
            capability_id=_LP_CAPABILITY_CUDA_SUBPROBLEM,
            current_commitment=HalaLpCommitment.INTERNAL_VALIDATION.value,
            target_commitment="performance_promoted",
            target_stage=HalaLpStage.PERFORMANCE_CLOSURE.value,
            condition="cuda subproblem parallelism and large-scale heuristics reduce user wait time while the public workflow continues to round-trip through frozen LP result and log bundles",
        ),
    )


def _lp_capability_governance_asset_path(capability_id: str) -> str:
    governance_paths = {
        "formal_lp_model_object": HALA_LP_MODEL_ASSET_PATH,
        "formal_constraint_matrix_archive": HALA_LP_ARCHIVE_ASSET_PATH,
        "formal_basis_record": HALA_LP_BASIS_ASSET_PATH,
        "formal_optimality_report": HALA_LP_OPTIMALITY_ASSET_PATH,
        "workflow_optimization_object_modeling_and_constraint_boundary_confirmation": HALA_LP_WORKFLOWS_ASSET_PATH,
        "workflow_problem_data_preparation_and_model_loading": HALA_LP_WORKFLOWS_ASSET_PATH,
        "workflow_solver_selection_and_stopping_criteria_configuration": HALA_LP_WORKFLOWS_ASSET_PATH,
        "foundation_object_semantics_contracts": HALA_LP_OBJECT_SEMANTICS_ASSET_PATH,
        "public_linear_programming_teaching_template": HALA_LP_TEMPLATE_BUNDLES_ASSET_PATH,
        "public_lp_regression_sample_bundle": HALA_LP_SAMPLE_ASSET_ROOT,
        "lp_acceptance_report": HALA_LP_ACCEPTANCE_REPORT_ASSET_PATH,
        "lp_workspace_entry": HALA_LP_WORKSPACE_ENTRY_ASSET_PATH,
        "foundation_stage_deliverables": HALA_LP_STAGE_DELIVERABLES_ASSET_PATH,
        "lp_workspace_entry_routes": HALA_LP_WORKSPACE_ROUTES_ASSET_PATH,
        _LP_CAPABILITY_EXTERNAL_BRIDGE: HALA_LP_EXTERNAL_BRIDGE_PLAN_ASSET_PATH,
        "lp_frozen_objects": HALA_LP_PROMOTION_RULES_ASSET_PATH,
        "result_and_log_asset_packs": HALA_LP_PROMOTION_RULES_ASSET_PATH,
        "matlab_optimization_toolbox_workflow_reference": HALA_LP_FOUNDATION_ASSET_PATH,
        "gurobi_capability_threshold": HALA_LP_FOUNDATION_ASSET_PATH,
        "cplex_result_interpretation_threshold": HALA_LP_FOUNDATION_ASSET_PATH,
    }
    return governance_paths.get(capability_id, HALA_LP_PROMOTION_RULES_ASSET_PATH)


def _lp_capability_current_commitment(
    capability_id: str,
    promotion_rule: Optional[HalaLpPromotionRule],
) -> HalaLpCommitment:
    if capability_id in _LP_PUBLIC_CAPABILITIES:
        return HalaLpCommitment.PUBLIC_MAINLINE
    if capability_id in _LP_INTERNAL_VALIDATION_CAPABILITIES:
        return HalaLpCommitment.INTERNAL_VALIDATION
    if promotion_rule and promotion_rule.current_commitment == HalaLpCommitment.INTERNAL_VALIDATION.value:
        return HalaLpCommitment.INTERNAL_VALIDATION
    return HalaLpCommitment.PUBLIC_MAINLINE


@lru_cache(maxsize=1)
def hala_lp_capability_contracts() -> Tuple[HalaLpCapabilityContract, ...]:
    promotion_rules = {rule.capability_id: rule for rule in hala_lp_promotion_rules()}
    bridge_plan = hala_lp_external_bridge_plan()
    capability_ids = _ordered_unique_strings(
        _LP_PUBLIC_CAPABILITIES
        + _LP_INTERNAL_VALIDATION_CAPABILITIES
        + tuple(promotion_rules.keys())
    )
    contracts = []

    for capability_id in capability_ids:
        promotion_rule = promotion_rules.get(capability_id)
        current_commitment = _lp_capability_current_commitment(capability_id, promotion_rule)
        target_commitment = promotion_rule.target_commitment if promotion_rule else None
        target_stage = promotion_rule.target_stage if promotion_rule else None
        promotion_condition = promotion_rule.condition if promotion_rule else None

        if capability_id == _LP_CAPABILITY_EXTERNAL_BRIDGE:
            target_commitment = HalaLpCommitment.PUBLIC_MAINLINE.value
            target_stage = bridge_plan.replacement_stage.value
            promotion_condition = "; ".join(bridge_plan.exit_conditions) or bridge_plan.replacement_plan

        contracts.append(
            HalaLpCapabilityContract(
                capability_id=capability_id,
                governance_asset_path=_lp_capability_governance_asset_path(capability_id),
                current_stage=HalaLpStage.FOUNDATION_FROZEN,
                current_commitment=current_commitment,
                public=current_commitment == HalaLpCommitment.PUBLIC_MAINLINE,
                target_commitment=target_commitment,
                target_stage=target_stage,
                promotion_condition=promotion_condition,
            )
        )

    return tuple(contracts)


def hala_lp_asset_records() -> Tuple[HalaLpAssetRecord, ...]:
    samples = _hala_lp_all_regression_samples()
    formal_object_assets = (
        HalaLpAssetRecord(
            asset_id="lp_model_object",
            asset_kind="lp_model_object",
            packet=HALA_LP_MODEL_PACKET,
            asset_path=HALA_LP_MODEL_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        HalaLpAssetRecord(
            asset_id="constraint_matrix_archive",
            asset_kind="constraint_matrix_archive",
            packet=HALA_LP_MODEL_PACKET,
            asset_path=HALA_LP_ARCHIVE_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        HalaLpAssetRecord(
            asset_id="basis_record",
            asset_kind="basis_record",
            packet=HALA_LP_RESULT_PACKET,
            asset_path=HALA_LP_BASIS_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        HalaLpAssetRecord(
            asset_id="optimality_report",
            asset_kind="optimality_report",
            packet=HALA_LP_RESULT_PACKET,
            asset_path=HALA_LP_OPTIMALITY_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        HalaLpAssetRecord(
            asset_id="result_object_bundle",
            asset_kind="result_object_bundle",
            packet=HALA_LP_RESULT_PACKET,
            asset_path=HALA_LP_RESULT_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        HalaLpAssetRecord(
            asset_id="solve_log_cache_bundle",
            asset_kind="solve_log_cache_bundle",
            packet=HALA_LP_LOG_PACKET,
            asset_path=HALA_LP_LOG_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        HalaLpAssetRecord(
            asset_id="regression_sample_bundle",
            asset_kind="regression_sample_bundle_root",
            packet=HALA_LP_SAMPLE_PACKET,
            asset_path=HALA_LP_SAMPLE_ASSET_ROOT,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
    )
    template_bundle_assets = tuple(
        HalaLpAssetRecord(
            asset_id=template_bundle.template_id,
            asset_kind="template_bundle",
            packet=HALA_LP_SAMPLE_PACKET,
            asset_path=template_bundle.asset_path,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=template_bundle.commitment,
        )
        for template_bundle in hala_lp_template_bundles()
    )
    sample_assets = tuple(
        HalaLpAssetRecord(
            asset_id=sample.name,
            asset_kind="regression_sample_bundle",
            packet=sample.packet,
            asset_path=sample.asset_path,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=_hala_lp_sample_commitment(sample),
        )
        for sample in samples
    )
    acceptance_case_assets = tuple(
        HalaLpAssetRecord(
            asset_id=f"{sample.name}_acceptance_case_bundle",
            asset_kind="acceptance_case_bundle",
            packet=HALA_LP_SAMPLE_PACKET,
            asset_path=f"{HALA_LP_ACCEPTANCE_CASE_ASSET_ROOT}/{sample.name}",
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=_hala_lp_sample_commitment(sample),
        )
        for sample in samples
    )
    return (
        HalaLpAssetRecord(
            asset_id="foundation_packet",
            asset_kind="foundation_packet",
            packet=HALA_LP_FOUNDATION_PACKET,
            asset_path=HALA_LP_FOUNDATION_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        HalaLpAssetRecord(
            asset_id="formal_objects",
            asset_kind="formal_object_catalog",
            packet=HALA_LP_FOUNDATION_PACKET,
            asset_path=HALA_LP_FORMAL_OBJECTS_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        HalaLpAssetRecord(
            asset_id="object_semantics",
            asset_kind="object_semantic_contract_catalog",
            packet=HALA_LP_FOUNDATION_PACKET,
            asset_path=HALA_LP_OBJECT_SEMANTICS_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        *formal_object_assets,
        HalaLpAssetRecord(
            asset_id="workflow_contracts",
            asset_kind="workflow_contract_catalog",
            packet=HALA_LP_FOUNDATION_PACKET,
            asset_path=HALA_LP_WORKFLOWS_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        HalaLpAssetRecord(
            asset_id="acceptance_gates",
            asset_kind="acceptance_gate_catalog",
            packet=HALA_LP_FOUNDATION_PACKET,
            asset_path=HALA_LP_ACCEPTANCE_GATES_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        HalaLpAssetRecord(
            asset_id="acceptance_report",
            asset_kind="acceptance_report",
            packet=HALA_LP_FOUNDATION_PACKET,
            asset_path=HALA_LP_ACCEPTANCE_REPORT_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        HalaLpAssetRecord(
            asset_id="template_assets",
            asset_kind="template_asset_catalog",
            packet=HALA_LP_FOUNDATION_PACKET,
            asset_path=HALA_LP_TEMPLATE_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        HalaLpAssetRecord(
            asset_id="template_bundles",
            asset_kind="template_bundle_catalog",
            packet=HALA_LP_FOUNDATION_PACKET,
            asset_path=HALA_LP_TEMPLATE_BUNDLES_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        HalaLpAssetRecord(
            asset_id="stage_deliverables",
            asset_kind="stage_deliverable_catalog",
            packet=HALA_LP_FOUNDATION_PACKET,
            asset_path=HALA_LP_STAGE_DELIVERABLES_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        HalaLpAssetRecord(
            asset_id="promotion_rules",
            asset_kind="capability_promotion_catalog",
            packet=HALA_LP_FOUNDATION_PACKET,
            asset_path=HALA_LP_PROMOTION_RULES_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        HalaLpAssetRecord(
            asset_id="capability_contracts",
            asset_kind="capability_contract_catalog",
            packet=HALA_LP_FOUNDATION_PACKET,
            asset_path=HALA_LP_CAPABILITY_CONTRACTS_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        HalaLpAssetRecord(
            asset_id="external_bridge_plan",
            asset_kind="external_bridge_plan",
            packet=HALA_LP_FOUNDATION_PACKET,
            asset_path=HALA_LP_EXTERNAL_BRIDGE_PLAN_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.INTERNAL_VALIDATION,
        ),
        HalaLpAssetRecord(
            asset_id="first_usable_readiness_report",
            asset_kind="stage_readiness_report",
            packet=HALA_LP_FOUNDATION_PACKET,
            asset_path=HALA_LP_FIRST_USABLE_READINESS_REPORT_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.INTERNAL_VALIDATION,
        ),
        HalaLpAssetRecord(
            asset_id="workspace_routes",
            asset_kind="workspace_route_catalog",
            packet=HALA_LP_FOUNDATION_PACKET,
            asset_path=HALA_LP_WORKSPACE_ROUTES_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        HalaLpAssetRecord(
            asset_id="workspace_entry",
            asset_kind="workspace_entry",
            packet=HALA_LP_FOUNDATION_PACKET,
            asset_path=HALA_LP_WORKSPACE_ENTRY_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        HalaLpAssetRecord(
            asset_id="asset_catalog",
            asset_kind="asset_catalog",
            packet=HALA_LP_FOUNDATION_PACKET,
            asset_path=HALA_LP_ASSET_CATALOG_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        HalaLpAssetRecord(
            asset_id="foundation_bundle",
            asset_kind="foundation_bundle",
            packet=HALA_LP_FOUNDATION_PACKET,
            asset_path=HALA_LP_FOUNDATION_BUNDLE_ASSET_PATH,
            workspace_targets=_LP_INTEGRATION_TARGETS,
            commitment=HalaLpCommitment.PUBLIC_MAINLINE,
        ),
        *template_bundle_assets,
        *sample_assets,
        *acceptance_case_assets,
    )


def _hala_lp_acceptance_case_bundles_for(
    samples: Sequence[HalaLpRegressionSample],
    runtime_observed: bool = False,
) -> Tuple[HalaLpAcceptanceCaseBundle, ...]:
    bundles = []
    for sample in samples:
        result, log_bundle = hala_lp_run_workflow(
            sample.model,
            runtime_observed=runtime_observed,
        )
        acceptance = hala_lp_acceptance_evaluate(result, sample)
        bundles.append(
            _canonical_acceptance_case_bundle(
                HalaLpAcceptanceCaseBundle(
                case_id=sample.name,
                asset_path=f"{HALA_LP_ACCEPTANCE_CASE_ASSET_ROOT}/{sample.name}",
                sample=sample,
                result=result,
                log_bundle=log_bundle,
                acceptance=acceptance,
            )
            )
        )
    return tuple(bundles)

def _hala_lp_all_acceptance_case_bundles(
    runtime_observed: bool = False,
) -> Tuple[HalaLpAcceptanceCaseBundle, ...]:
    return _hala_lp_acceptance_case_bundles_for(
        _hala_lp_all_regression_samples(),
        runtime_observed=runtime_observed,
    )


def hala_lp_acceptance_case_bundles(
    runtime_observed: bool = False,
) -> Tuple[HalaLpAcceptanceCaseBundle, ...]:
    return _hala_lp_acceptance_case_bundles_for(
        hala_lp_regression_samples(),
        runtime_observed=runtime_observed,
    )


def _asset_path_matches_root(asset_path: str, root: str) -> bool:
    asset = PurePosixPath(str(asset_path).replace("\\", "/"))
    root_path = PurePosixPath(str(root).replace("\\", "/"))
    return asset == root_path or root_path in asset.parents


def _formal_object_materialized_by_case(
    formal_object: HalaLpFormalObject,
    case: HalaLpAcceptanceCaseBundle,
) -> bool:
    object_asset_paths = {
        "lp_model_object": (
            case.sample.model.asset_path,
            case.result.model.asset_path,
        ),
        "constraint_matrix_archive": (
            case.sample.model.constraint_archive.asset_path,
            case.result.model.constraint_archive.asset_path,
        ),
        "basis_record": (case.result.basis_record.asset_path,),
        "optimality_report": (case.result.optimality_report.asset_path,),
        "result_object_bundle": (case.result.asset_path,),
        "solve_log_cache_bundle": (case.log_bundle.asset_path,),
        "regression_sample_bundle": (case.sample.asset_path,),
    }
    return any(
        _asset_path_matches_root(asset_path, formal_object.asset_path)
        for asset_path in object_asset_paths.get(formal_object.object_id, ())
    )


def _acceptance_gate_passed(comparator: str, observed: float, threshold: float) -> bool:
    if comparator == ">=":
        return observed + 1.0e-12 >= threshold
    if comparator == "<=":
        return observed <= threshold + 1.0e-12
    if comparator == "==":
        return abs(observed - threshold) <= 1.0e-12
    raise ValueError(f"unsupported acceptance comparator: {comparator}")


def hala_lp_acceptance_report(
    runtime_observed: bool = False,
) -> HalaLpAcceptanceReport:
    cases = hala_lp_acceptance_case_bundles(runtime_observed=runtime_observed)
    formal_objects = hala_lp_formal_objects()
    workflow_contracts = hala_lp_workflow_contracts()
    workspace_routes = hala_lp_workspace_routes()
    gates = hala_lp_acceptance_gates()

    formal_object_ids = {item.object_id for item in formal_objects}
    formal_objects_by_id = {item.object_id: item for item in formal_objects}
    public_formal_objects = tuple(
        item for item in formal_objects if item.commitment == HalaLpCommitment.PUBLIC_MAINLINE
    )
    public_formal_object_ids = {item.object_id for item in public_formal_objects}
    observed_public_formal_object_ids = {
        item.object_id
        for item in public_formal_objects
        if any(_formal_object_materialized_by_case(item, case) for case in cases)
    }
    missing_public_formal_object_ids = tuple(
        sorted(public_formal_object_ids - observed_public_formal_object_ids)
    )
    formal_object_coverage_ratio = float(
        len(observed_public_formal_object_ids) / max(1, len(public_formal_object_ids))
    )
    workflow_coverage_ratio = float(
        sum(
            1
            for workflow in workflow_contracts
            if set(workflow.required_objects).issubset(formal_object_ids)
        ) / max(1, len(workflow_contracts))
    )
    workflow_output_failures: Dict[str, Tuple[Tuple[str, Tuple[str, ...]], ...]] = {}
    for workflow in workflow_contracts:
        case_failures = []
        for case in cases:
            failures = _workflow_contract_output_failures(workflow, case, formal_objects_by_id)
            if failures:
                case_failures.append((case.case_id, failures))
        if case_failures:
            workflow_output_failures[workflow.workflow_id] = tuple(case_failures)
    workflow_output_coverage_ratio = float(
        sum(1 for workflow in workflow_contracts if workflow.workflow_id not in workflow_output_failures)
        / max(1, len(workflow_contracts))
    )
    public_routes = tuple(route for route in workspace_routes if route.public)
    public_route_targets = {route.target for route in public_routes}
    workspace_required_object_ids = set(_LP_WORKSPACE_REQUIRED_OBJECTS)
    route_contract_failures = tuple(
        route.route_id
        for route in public_routes
        if set(route.package_kinds) != set(_LP_WORKSPACE_PACKAGE_KINDS)
        or set(route.required_objects) != workspace_required_object_ids
    )
    case_sample_names = {case.sample.name for case in cases}
    public_sample_names = {sample.name for sample in hala_lp_regression_samples()}
    route_target_coverage_ratio = min(
        1.0,
        float(len(public_route_targets) / max(1, len(_LP_INTEGRATION_TARGETS))),
    )
    route_contract_coverage_ratio = min(
        1.0,
        float(
            sum(1 for route in public_routes if route.route_id not in route_contract_failures)
            / max(1, len(_LP_INTEGRATION_TARGETS))
        ),
    )
    sample_bundle_coverage_ratio = 1.0 if public_sample_names == case_sample_names else 0.0
    workspace_contract_alignment_ratio = (
        1.0 if workspace_required_object_ids == public_formal_object_ids else 0.0
    )
    workspace_route_coverage_ratio = min(
        route_target_coverage_ratio,
        route_contract_coverage_ratio,
        sample_bundle_coverage_ratio,
        workspace_contract_alignment_ratio,
    )

    case_ids = tuple(case.case_id for case in cases)
    passed_case_ids = tuple(case.case_id for case in cases if case.acceptance.passed)
    failed_case_ids = tuple(case.case_id for case in cases if not case.acceptance.passed)
    max_primal_violation = max(
        (case.result.optimality_report.max_primal_violation for case in cases),
        default=0.0,
    )
    max_objective_error = max((case.acceptance.objective_error for case in cases), default=0.0)
    max_solution_error = max((case.acceptance.solution_error for case in cases), default=0.0)
    max_runtime_sec = max((case.acceptance.runtime_sec for case in cases), default=0.0)
    max_iterations = max((case.acceptance.iterations for case in cases), default=0)

    metric_values = {
        "formal_object_coverage_ratio": formal_object_coverage_ratio,
        "workflow_coverage_ratio": workflow_coverage_ratio,
        "workflow_output_coverage_ratio": workflow_output_coverage_ratio,
        "workspace_route_coverage_ratio": workspace_route_coverage_ratio,
        "max_primal_violation": max_primal_violation,
        "max_objective_error": max_objective_error,
        "max_solution_error": max_solution_error,
        "solve_time_sec": max_runtime_sec,
        "max_iterations": float(max_iterations),
    }
    gate_results = tuple(
        HalaLpAcceptanceGateResult(
            gate_id=gate.gate_id,
            dimension=gate.dimension,
            metric_id=gate.metric_id,
            comparator=gate.comparator,
            threshold=gate.threshold,
            observed_value=float(metric_values[gate.metric_id]),
            unit=gate.unit,
            passed=_acceptance_gate_passed(
                gate.comparator,
                float(metric_values[gate.metric_id]),
                gate.threshold,
            ),
            evidence_assets=gate.evidence_assets,
        )
        for gate in gates
    )
    passed = not failed_case_ids and all(item.passed for item in gate_results)

    diagnostics = []
    if formal_object_coverage_ratio < 1.0:
        diagnostics.append(
            _diagnostic(
                "HALA_LP_FORMAL_OBJECT_COVERAGE",
                DiagnosticSeverity.WARNING,
                "LP acceptance evidence does not yet cover every public frozen formal object",
                observed_ratio=formal_object_coverage_ratio,
                observed_formal_object_ids=tuple(sorted(observed_public_formal_object_ids)),
                missing_formal_object_ids=missing_public_formal_object_ids,
            )
        )
    if workflow_coverage_ratio < 1.0:
        diagnostics.append(
            _diagnostic(
                "HALA_LP_WORKFLOW_COVERAGE",
                DiagnosticSeverity.WARNING,
                "LP formal object catalog does not cover every required public workflow contract",
                observed_ratio=workflow_coverage_ratio,
                workflow_ids=tuple(workflow.workflow_id for workflow in workflow_contracts),
            )
        )
    if workflow_output_coverage_ratio < 1.0:
        diagnostics.append(
            _diagnostic(
                "HALA_LP_WORKFLOW_OUTPUT_COVERAGE",
                DiagnosticSeverity.WARNING,
                "LP public workflow contracts do not fully resolve their declared outputs through the frozen executable entrypoints",
                observed_ratio=workflow_output_coverage_ratio,
                workflow_output_failures={
                    workflow_id: tuple(
                        {
                            "case_id": case_id,
                            "reasons": tuple(reasons),
                        }
                        for case_id, reasons in case_failures
                    )
                    for workflow_id, case_failures in workflow_output_failures.items()
                },
            )
        )
    if workspace_route_coverage_ratio < 1.0:
        diagnostics.append(
            _diagnostic(
                "HALA_LP_WORKSPACE_ROUTE_COVERAGE",
                DiagnosticSeverity.WARNING,
                "LP whole-machine workspace routes do not yet close the formal object, public sample, and route-contract chain",
                observed_ratio=workspace_route_coverage_ratio,
                required_targets=_LP_INTEGRATION_TARGETS,
                missing_targets=tuple(sorted(set(_LP_INTEGRATION_TARGETS) - public_route_targets)),
                route_contract_failures=route_contract_failures,
                workspace_required_object_ids=tuple(sorted(workspace_required_object_ids)),
                public_formal_object_ids=tuple(sorted(public_formal_object_ids)),
                sample_name_mismatches=tuple(
                    sorted(public_sample_names.symmetric_difference(case_sample_names))
                ),
            )
        )
    for gate_result in gate_results:
        if not gate_result.passed:
            diagnostics.append(
                _diagnostic(
                    "HALA_LP_ACCEPTANCE_GATE_FAILED",
                    DiagnosticSeverity.WARNING,
                    "LP foundation acceptance gate failed",
                    gate_id=gate_result.gate_id,
                    metric_id=gate_result.metric_id,
                    observed_value=gate_result.observed_value,
                    threshold=gate_result.threshold,
                )
            )
    for case in cases:
        diagnostics.extend(case.acceptance.diagnostics)

    return _canonical_acceptance_report(HalaLpAcceptanceReport(
        packet=HALA_LP_FOUNDATION_PACKET,
        schema_version=HALA_LP_SCHEMA_VERSION,
        version_tag=HALA_LP_VERSION_TAG,
        stage=HALA_LP_STAGE,
        report_id=HALA_LP_ACCEPTANCE_REPORT_ID,
        asset_path=HALA_LP_ACCEPTANCE_REPORT_ASSET_PATH,
        case_ids=case_ids,
        passed_case_ids=passed_case_ids,
        failed_case_ids=failed_case_ids,
        passed=passed,
        formal_object_coverage_ratio=formal_object_coverage_ratio,
        workflow_coverage_ratio=workflow_coverage_ratio,
        workflow_output_coverage_ratio=workflow_output_coverage_ratio,
        workspace_route_coverage_ratio=workspace_route_coverage_ratio,
        max_primal_violation=max_primal_violation,
        max_objective_error=max_objective_error,
        max_solution_error=max_solution_error,
        max_runtime_sec=max_runtime_sec,
        max_iterations=max_iterations,
        gate_results=gate_results,
        diagnostics=tuple(diagnostics),
    ))


def hala_lp_workspace_entry(
    runtime_observed: bool = False,
) -> HalaLpWorkspaceEntry:
    routes = hala_lp_workspace_routes()
    workflows = hala_lp_workflow_contracts()
    samples = hala_lp_regression_samples()
    acceptance_report = hala_lp_acceptance_report(runtime_observed=runtime_observed)
    diagnostics = [
        _diagnostic(
            "HALA_LP_WORKSPACE_ENTRY_READY",
            DiagnosticSeverity.INFO,
            "LP workspace entry is ready for desktop shell, task scheduler, and project-space integration",
            entry_id=HALA_LP_WORKSPACE_ENTRY_ID,
            route_ids=tuple(route.route_id for route in routes),
        )
    ]
    diagnostics.append(
        _diagnostic(
            "HALA_LP_WORKSPACE_ENTRY_WORKFLOWS",
            DiagnosticSeverity.INFO,
            "LP workspace entry is bound to executable public workflow contracts and their frozen output projections",
            workflow_ids=tuple(workflow.workflow_id for workflow in workflows),
            entrypoints=tuple(workflow.entrypoint for workflow in workflows),
        )
    )
    if acceptance_report.failed_case_ids:
        diagnostics.append(
            _diagnostic(
                "HALA_LP_WORKSPACE_ENTRY_BLOCKED",
                DiagnosticSeverity.WARNING,
                "LP workspace entry carries failing acceptance cases",
                failed_case_ids=acceptance_report.failed_case_ids,
            )
        )
    if acceptance_report.workflow_output_coverage_ratio < 1.0:
        diagnostics.append(
            _diagnostic(
                "HALA_LP_WORKSPACE_ENTRY_CONTRACT_DRIFT",
                DiagnosticSeverity.WARNING,
                "LP workspace entry is carrying public workflow contracts whose declared outputs are not fully materialized by the frozen execution path",
                workflow_output_coverage_ratio=acceptance_report.workflow_output_coverage_ratio,
            )
        )

    return HalaLpWorkspaceEntry(
        packet=HALA_LP_FOUNDATION_PACKET,
        schema_version=HALA_LP_SCHEMA_VERSION,
        version_tag=HALA_LP_VERSION_TAG,
        stage=HALA_LP_STAGE,
        entry_id=HALA_LP_WORKSPACE_ENTRY_ID,
        asset_path=HALA_LP_WORKSPACE_ENTRY_ASSET_PATH,
        display_name="LP Foundation Workspace Entry",
        route_ids=tuple(route.route_id for route in routes),
        integration_targets=_LP_INTEGRATION_TARGETS,
        package_kinds=_LP_WORKSPACE_PACKAGE_KINDS,
        required_objects=_LP_WORKSPACE_REQUIRED_OBJECTS,
        workflow_ids=tuple(workflow.workflow_id for workflow in workflows),
        public_sample_names=tuple(sample.name for sample in samples),
        acceptance_report_id=HALA_LP_ACCEPTANCE_REPORT_ID,
        public=True,
        entry_tags=(
            "workspace_entry_ready",
            "foundation_frozen",
            "lp",
        ),
        diagnostics=tuple(diagnostics),
    )


def hala_lp_foundation_packet(
    runtime_observed: bool = False,
) -> HalaLpFoundationPacket:
    samples = hala_lp_regression_samples()
    formal_objects = hala_lp_formal_objects()
    workflow_contracts = hala_lp_workflow_contracts()
    acceptance_gates = hala_lp_acceptance_gates()
    acceptance_report = hala_lp_acceptance_report(runtime_observed=runtime_observed)
    template_assets = hala_lp_template_assets()
    stage_deliverables = hala_lp_stage_deliverables()
    promotion_rules = hala_lp_promotion_rules()
    capability_contracts = hala_lp_capability_contracts()
    workspace_routes = hala_lp_workspace_routes()
    workspace_entry = hala_lp_workspace_entry(runtime_observed=runtime_observed)
    asset_records = hala_lp_asset_records()
    diagnostics = (
        _diagnostic(
            "HALA_LP_INTERNAL_PATHS",
            DiagnosticSeverity.INFO,
            "revised-simplex, interior-point, qp research template and hardware acceleration tracks stay in internal-validation mode during the foundation-frozen stage",
            internal_only=_LP_INTERNAL_VALIDATION_CAPABILITIES,
        ),
        _diagnostic(
            "HALA_LP_RUNTIME_ALIGNMENT",
            DiagnosticSeverity.INFO,
            "LP frozen objects align with the shared runtime error model, diagnostic tags, object pool, tensor-sparse containers and numeric core",
            alignment=_LP_RUNTIME_ALIGNMENT,
        ),
        _diagnostic(
            "HALA_LP_STAGE_DELIVERABLES",
            DiagnosticSeverity.INFO,
            "LP foundation delivery covers function, performance, diagnostics, documentation, templates, public samples, and integration routes",
            deliverable_count=len(stage_deliverables),
            workspace_entry_id=HALA_LP_WORKSPACE_ENTRY_ID,
        ),
        _diagnostic(
            "HALA_LP_ACCEPTANCE_REPORT_READY",
            DiagnosticSeverity.INFO,
            "LP foundation acceptance report is frozen as a formal asset",
            report_id=acceptance_report.report_id,
            failed_case_count=len(acceptance_report.failed_case_ids),
        ),
    )

    return HalaLpFoundationPacket(
        packet=HALA_LP_FOUNDATION_PACKET,
        schema_version=HALA_LP_SCHEMA_VERSION,
        version_tag=HALA_LP_VERSION_TAG,
        stage=HALA_LP_STAGE,
        asset_path=HALA_LP_FOUNDATION_ASSET_PATH,
        public_operations=_LP_PUBLIC_OPERATIONS,
        public_commitments=tuple(item.object_id for item in formal_objects),
        public_capabilities=_LP_PUBLIC_CAPABILITIES,
        internal_validation_only=(
            _LP_CAPABILITY_REVISED_SIMPLEX,
            _LP_CAPABILITY_INTERIOR_POINT,
            _LP_CAPABILITY_QP_RESEARCH_TEMPLATE,
            _LP_CAPABILITY_AVX2_BATCH,
            _LP_CAPABILITY_AVX512_BATCH,
            _LP_CAPABILITY_CUDA_SUBPROBLEM,
            _LP_CAPABILITY_EXTERNAL_BRIDGE,
        ),
        internal_validation_capabilities=_LP_INTERNAL_VALIDATION_CAPABILITIES,
        workflow_bindings=tuple(contract.workflow_id for contract in workflow_contracts),
        frozen_objects=("lp_model_object", "constraint_matrix_archive", "basis_record", "optimality_report"),
        asset_packets=(
            HALA_LP_MODEL_PACKET,
            HALA_LP_RESULT_PACKET,
            HALA_LP_LOG_PACKET,
            HALA_LP_SAMPLE_PACKET,
        ),
        sample_names=tuple(sample.name for sample in samples),
        runtime_alignment=_LP_RUNTIME_ALIGNMENT,
        integration_targets=_LP_INTEGRATION_TARGETS,
        reference_profiles=_LP_REFERENCE_PROFILES,
        hardware_evaluation_lanes=_LP_HARDWARE_EVALUATION_LANES,
        acceptance_gates=acceptance_gates,
        template_assets=template_assets,
        stage_deliverables=stage_deliverables,
        promotion_rules=promotion_rules,
        capability_contracts=capability_contracts,
        acceptance_report_id=acceptance_report.report_id,
        acceptance_report_asset_path=acceptance_report.asset_path,
        workspace_entry_id=HALA_LP_WORKSPACE_ENTRY_ID,
        workspace_entry_asset_path=workspace_entry.asset_path,
        workspace_routes=workspace_routes,
        shared_foundation_alignment=dict(_LP_SHARED_FOUNDATION_ALIGNMENT),
        reference_alignment=dict(_LP_REFERENCE_ALIGNMENT),
        stage_exit_criteria=_LP_STAGE_EXIT_CRITERIA,
        asset_records=asset_records,
        external_bridge_policy=dict(_LP_EXTERNAL_BRIDGE_POLICY),
        diagnostics=diagnostics,
    )


def hala_lp_foundation_bundle(
    runtime_observed: bool = False,
) -> HalaLpFoundationBundle:
    foundation_packet = hala_lp_foundation_packet(runtime_observed=runtime_observed)
    formal_objects = hala_lp_formal_objects()
    workflow_contracts = hala_lp_workflow_contracts()
    regression_samples = hala_lp_regression_samples()
    template_assets = hala_lp_template_assets()
    template_bundles = hala_lp_template_bundles()
    stage_deliverables = hala_lp_stage_deliverables()
    promotion_rules = hala_lp_promotion_rules()
    capability_contracts = hala_lp_capability_contracts()
    workspace_routes = hala_lp_workspace_routes()
    asset_records = hala_lp_asset_records()
    acceptance_cases = hala_lp_acceptance_case_bundles(runtime_observed=runtime_observed)
    acceptance_report = hala_lp_acceptance_report(runtime_observed=runtime_observed)
    workspace_entry = hala_lp_workspace_entry(runtime_observed=runtime_observed)

    diagnostics = list(foundation_packet.diagnostics)
    for case in acceptance_cases:
        if not case.acceptance.passed:
            diagnostics.append(
                _diagnostic(
                    "HALA_LP_ACCEPTANCE_CASE_FAILED",
                    DiagnosticSeverity.WARNING,
                    "an LP acceptance case failed during foundation bundle assembly",
                    case_id=case.case_id,
                )
            )
    diagnostics.extend(acceptance_report.diagnostics)
    diagnostics.extend(workspace_entry.diagnostics)

    return _canonical_foundation_bundle(HalaLpFoundationBundle(
        foundation_packet=foundation_packet,
        formal_objects=formal_objects,
        object_semantics=hala_lp_object_semantic_contracts(),
        workflow_contracts=workflow_contracts,
        regression_samples=regression_samples,
        template_assets=template_assets,
        template_bundles=template_bundles,
        stage_deliverables=stage_deliverables,
        promotion_rules=promotion_rules,
        capability_contracts=capability_contracts,
        workspace_routes=workspace_routes,
        asset_records=asset_records,
        acceptance_cases=acceptance_cases,
        acceptance_report=acceptance_report,
        workspace_entry=workspace_entry,
        diagnostics=tuple(diagnostics),
    ))


def hala_lp_external_bridge_plan(
    runtime_observed: bool = False,
) -> HalaLpExternalBridgePlan:
    policy = dict(_LP_EXTERNAL_BRIDGE_POLICY)
    active_bridge = str(policy.get("external_bridge_scope", "")).strip()
    native_bridge_ready, _ = _lp_native_bridge_state(runtime_observed)
    if native_bridge_ready:
        active_bridge = ""
    scope = _ordered_unique_strings(
        (
            active_bridge,
            *_LP_REFERENCE_PROFILES,
            "native_shadow_validation",
        )
        if active_bridge
        else ()
    )
    if scope:
        diagnostics = (
            _diagnostic(
                "HALA_LP_EXTERNAL_BRIDGE_SCOPE",
                DiagnosticSeverity.WARNING,
                "LP first-usable promotion still carries internal-validation bridge scope for reference-profile alignment and native shadow validation",
                active_bridge=active_bridge,
                scope=scope,
            ),
            _diagnostic(
                "HALA_LP_EXTERNAL_BRIDGE_REPLACEMENT",
                DiagnosticSeverity.INFO,
                "LP first-usable promotion requires replacing the remaining bridge scope with self-developed public solver assets",
                replacement_plan=policy.get("replacement_plan", ""),
            ),
            _diagnostic(
                "HALA_LP_EXTERNAL_BRIDGE_EXIT",
                DiagnosticSeverity.INFO,
                "LP external bridge scope must exit before first usable capability promotion completes",
                exit_condition=policy.get("exit_condition", ""),
            ),
        )
    else:
        diagnostics = (
            _diagnostic(
                "HALA_LP_EXTERNAL_BRIDGE_SCOPE",
                DiagnosticSeverity.INFO,
                "LP first-usable promotion no longer carries active external bridge scope",
                active_bridge=active_bridge,
                scope=scope,
            ),
            _diagnostic(
                "HALA_LP_EXTERNAL_BRIDGE_REPLACEMENT",
                DiagnosticSeverity.INFO,
                "LP revised-simplex public path is served by self-developed native solver assets",
                replacement_plan=policy.get("replacement_plan", ""),
            ),
            _diagnostic(
                "HALA_LP_EXTERNAL_BRIDGE_EXIT",
                DiagnosticSeverity.INFO,
                "LP external bridge exit conditions are satisfied for the promoted revised-simplex public path",
                exit_condition=policy.get("exit_condition", ""),
            ),
        )
    return HalaLpExternalBridgePlan(
        bridge_id=_LP_CAPABILITY_EXTERNAL_BRIDGE,
        active_bridge=active_bridge,
        scope=scope,
        replacement_stage=HalaLpStage.FIRST_USABLE,
        replacement_plan=str(policy.get("replacement_plan", "")),
        exit_conditions=_ordered_unique_strings(
            (
                str(policy.get("exit_condition", "")),
                "revised_simplex_profile_promoted_to_public_mainline",
                "public_lp_workflows_no_longer_depend_on_shadow_validation_only_paths",
            )
        ),
        commitment=HalaLpCommitment.INTERNAL_VALIDATION if scope else HalaLpCommitment.PUBLIC_MAINLINE,
        diagnostics=diagnostics,
    )


def _lp_native_shadow_validation_summary(
    cases: Sequence[HalaLpAcceptanceCaseBundle],
) -> Tuple[int, int]:
    native_case_count = 0
    native_match_count = 0
    for case in cases:
        diagnostic_codes = {record.code for record in case.result.diagnostics}
        if "HALA_LP_NATIVE_PUBLIC_MAINLINE" in diagnostic_codes:
            native_case_count += 1
            native_match_count += 1
        elif "HALA_LP_NATIVE_SHADOW_MATCH" in diagnostic_codes:
            native_case_count += 1
            native_match_count += 1
        elif "HALA_LP_NATIVE_SHADOW_MISMATCH" in diagnostic_codes:
            native_case_count += 1
    return native_case_count, native_match_count


def hala_lp_first_usable_readiness_report(
    runtime_observed: bool = False,
) -> HalaLpFirstUsableReadinessReport:
    bundle = hala_lp_foundation_bundle(runtime_observed=runtime_observed)
    packet = bundle.foundation_packet
    acceptance_report = bundle.acceptance_report
    workspace_entry = bundle.workspace_entry
    bridge_plan = hala_lp_external_bridge_plan(runtime_observed=runtime_observed)
    _, native_bridge_reason = _lp_native_bridge_state(runtime_observed)
    native_shadow_case_count, native_shadow_match_case_count = _lp_native_shadow_validation_summary(
        bundle.acceptance_cases
    )
    native_shadow_match_ratio = float(
        native_shadow_match_case_count / native_shadow_case_count
    ) if native_shadow_case_count > 0 else 0.0

    frozen_object_ready = (
        acceptance_report.formal_object_coverage_ratio >= 1.0
        and acceptance_report.workflow_coverage_ratio >= 1.0
        and acceptance_report.workflow_output_coverage_ratio >= 1.0
        and acceptance_report.workspace_route_coverage_ratio >= 1.0
    )
    result_pack_ready = (
        acceptance_report.passed
        and set(workspace_entry.required_objects) == set(_LP_WORKSPACE_REQUIRED_OBJECTS)
        and set(workspace_entry.package_kinds) == set(_LP_WORKSPACE_PACKAGE_KINDS)
        and len(bundle.acceptance_cases) == len(bundle.regression_samples)
        and all(
            case.result.packet == HALA_LP_RESULT_PACKET
            and case.log_bundle.packet == HALA_LP_LOG_PACKET
            for case in bundle.acceptance_cases
        )
    )
    revised_simplex_ready = (
        native_shadow_case_count == len(bundle.acceptance_cases)
        and native_shadow_match_case_count == len(bundle.acceptance_cases)
        and len(bundle.acceptance_cases) > 0
    )

    pending_promotion_capability_ids = _ordered_unique_strings(
        (
            ()
            if frozen_object_ready
            else ("lp_frozen_objects",)
        )
        + (
            ()
            if result_pack_ready
            else ("result_and_log_asset_packs",)
        )
        + (
            ()
            if revised_simplex_ready
            else (_LP_CAPABILITY_REVISED_SIMPLEX,)
        )
    )
    blocking_bridge_ids = (bridge_plan.bridge_id,) if bridge_plan.scope else ()

    blocking_reasons = []
    if not acceptance_report.passed:
        blocking_reasons.append("acceptance_gates")
    if not frozen_object_ready:
        blocking_reasons.append("foundation_coverage")
    if not result_pack_ready:
        blocking_reasons.append("result_object_transport")
    if not revised_simplex_ready:
        blocking_reasons.append("native_shadow_validation")
    if pending_promotion_capability_ids:
        blocking_reasons.append("pending_promotions")
    if blocking_bridge_ids:
        blocking_reasons.append("external_bridges")

    diagnostics = list(bridge_plan.diagnostics)
    if revised_simplex_ready:
        diagnostics.append(
            _diagnostic(
                "HALA_LP_FIRST_USABLE_NATIVE_READY",
                DiagnosticSeverity.INFO,
                "native LP coverage matches all public acceptance cases required for revised-simplex promotion",
                native_shadow_case_count=native_shadow_case_count,
                native_shadow_match_ratio=native_shadow_match_ratio,
            )
        )
    else:
        diagnostics.append(
            _diagnostic(
                "HALA_LP_FIRST_USABLE_NATIVE_BLOCKED",
                DiagnosticSeverity.WARNING,
                "native LP coverage has not yet demonstrated full first-usable readiness across the public acceptance set",
                native_shadow_case_count=native_shadow_case_count,
                native_shadow_match_case_count=native_shadow_match_case_count,
                native_shadow_match_ratio=native_shadow_match_ratio,
                native_bridge_reason=native_bridge_reason,
            )
        )
    if blocking_reasons:
        diagnostics.append(
            _diagnostic(
                "HALA_LP_FIRST_USABLE_BLOCKED",
                DiagnosticSeverity.WARNING,
                "LP first-usable capability promotion remains blocked",
                blocking_reasons=tuple(blocking_reasons),
                pending_promotion_capability_ids=pending_promotion_capability_ids,
                blocking_bridge_ids=blocking_bridge_ids,
            )
        )
    else:
        diagnostics.append(
            _diagnostic(
                "HALA_LP_FIRST_USABLE_READY",
                DiagnosticSeverity.INFO,
                "LP first-usable capability promotion is ready to exit the frozen stage",
                pending_promotion_capability_ids=(),
            )
        )

    return HalaLpFirstUsableReadinessReport(
        report_id="lp_first_usable_readiness_report",
        current_stage=HalaLpStage(packet.stage),
        target_stage=HalaLpStage.FIRST_USABLE,
        target_stage_focus=bridge_plan.replacement_plan,
        status="ready" if not blocking_reasons else "blocked",
        acceptance_all_passed=acceptance_report.passed,
        formal_object_coverage_ratio=acceptance_report.formal_object_coverage_ratio,
        workflow_coverage_ratio=acceptance_report.workflow_coverage_ratio,
        workflow_output_coverage_ratio=acceptance_report.workflow_output_coverage_ratio,
        workspace_route_coverage_ratio=acceptance_report.workspace_route_coverage_ratio,
        public_capability_count=len(packet.public_capabilities),
        internal_validation_capability_count=len(packet.internal_validation_capabilities),
        deliverable_count=len(packet.stage_deliverables),
        integration_target_count=len(packet.integration_targets),
        reference_profile_count=len(packet.reference_profiles),
        hardware_evaluation_lane_count=len(packet.hardware_evaluation_lanes),
        native_shadow_case_count=native_shadow_case_count,
        native_shadow_match_case_count=native_shadow_match_case_count,
        native_shadow_match_ratio=native_shadow_match_ratio,
        pending_promotion_capability_ids=pending_promotion_capability_ids,
        blocking_bridge_ids=blocking_bridge_ids,
        blocking_reasons=tuple(blocking_reasons),
        diagnostics=tuple(diagnostics),
    )


def _canonical_log_entry(entry: HalaLpSolveLogEntry) -> HalaLpSolveLogEntry:
    return replace(entry, elapsed_sec=_canonical_elapsed_sec(entry.elapsed_sec))


def _canonical_log_bundle(bundle: HalaLpSolveLogCacheBundle) -> HalaLpSolveLogCacheBundle:
    return replace(
        bundle,
        entries=tuple(_canonical_log_entry(entry) for entry in bundle.entries),
    )


def _canonical_optimality_report(report: HalaLpOptimalityReport) -> HalaLpOptimalityReport:
    return replace(report, solve_time_sec=_canonical_elapsed_sec(report.solve_time_sec))


def _canonical_result_bundle(bundle: HalaLpResultObjectBundle) -> HalaLpResultObjectBundle:
    return replace(
        bundle,
        optimality_report=_canonical_optimality_report(bundle.optimality_report),
    )


def _canonical_acceptance_result(result: HalaLpAcceptanceResult) -> HalaLpAcceptanceResult:
    return replace(result, runtime_sec=_canonical_elapsed_sec(result.runtime_sec))


def _canonical_gate_result(result: HalaLpAcceptanceGateResult) -> HalaLpAcceptanceGateResult:
    if result.metric_id == "solve_time_sec":
        return replace(result, observed_value=_canonical_elapsed_sec(result.observed_value))
    return result


def _canonical_acceptance_report(report: HalaLpAcceptanceReport) -> HalaLpAcceptanceReport:
    return replace(
        report,
        max_runtime_sec=_canonical_elapsed_sec(report.max_runtime_sec),
        gate_results=tuple(_canonical_gate_result(item) for item in report.gate_results),
    )


def _canonical_acceptance_case_bundle(
    bundle: HalaLpAcceptanceCaseBundle,
) -> HalaLpAcceptanceCaseBundle:
    return replace(
        bundle,
        result=_canonical_result_bundle(bundle.result),
        log_bundle=_canonical_log_bundle(bundle.log_bundle),
        acceptance=_canonical_acceptance_result(bundle.acceptance),
    )


def _canonical_foundation_bundle(bundle: HalaLpFoundationBundle) -> HalaLpFoundationBundle:
    return replace(
        bundle,
        acceptance_cases=tuple(
            _canonical_acceptance_case_bundle(case)
            for case in bundle.acceptance_cases
        ),
        acceptance_report=_canonical_acceptance_report(bundle.acceptance_report),
    )


def hala_lp_write_json_asset(path: str | Path, asset: Any) -> Path:
    target = Path(path)
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(
        json.dumps(_plain_value(asset), ensure_ascii=False, indent=2, sort_keys=True),
        encoding="utf-8",
    )
    return target


def hala_lp_read_json_asset(path: str | Path) -> Dict[str, Any]:
    return json.loads(Path(path).read_text(encoding="utf-8"))


@lru_cache(maxsize=1)
def hala_lp_checked_in_asset_root() -> Path:
    return Path(__file__).resolve().parents[3] / "rsrc" / "hala-optim" / "assets" / HALA_LP_SCHEMA_VERSION


def _hala_lp_asset_relative_path_key(relative_path: str | Path) -> str:
    return PurePosixPath(str(relative_path).replace("\\", "/")).as_posix()


@lru_cache(maxsize=16)
def _hala_lp_checked_in_asset_catalog_records_for_root(
    root_key: str,
) -> Tuple[HalaLpAssetRecord, ...]:
    root = Path(root_key)
    catalog_paths = (
        root / Path(_HALA_LP_CHECKED_IN_ALIAS_PATHS["asset_catalog.json"]),
        root / "asset_catalog.json",
    )
    for catalog_path in catalog_paths:
        if catalog_path.exists():
            return tuple(
                _asset_record_from_json(item)
                for item in hala_lp_read_json_asset(catalog_path)
            )
    return hala_lp_asset_records()


def _hala_lp_checked_in_asset_catalog_records(
    asset_root: str | Path | None = None,
) -> Tuple[HalaLpAssetRecord, ...]:
    root = Path(asset_root) if asset_root is not None else hala_lp_checked_in_asset_root()
    return _hala_lp_checked_in_asset_catalog_records_for_root(str(root.resolve()))


def _hala_lp_checked_in_asset_catalog_by_id(
    asset_root: str | Path | None = None,
) -> Dict[str, HalaLpAssetRecord]:
    return {
        record.asset_id: record
        for record in _hala_lp_checked_in_asset_catalog_records(asset_root)
    }


@lru_cache(maxsize=1)
def _hala_lp_default_asset_records_by_id() -> Dict[str, HalaLpAssetRecord]:
    return {record.asset_id: record for record in hala_lp_asset_records()}


@lru_cache(maxsize=1)
def _hala_lp_default_asset_file_path_index() -> Dict[str, Tuple[str, str]]:
    index: Dict[str, Tuple[str, str]] = {}
    for record in hala_lp_asset_records():
        file_names = _HALA_LP_ASSET_KIND_FILE_NAMES.get(record.asset_kind, ())
        for file_name in file_names:
            index[
                _hala_lp_asset_relative_path_key(
                    PurePosixPath(record.asset_path) / file_name
                )
            ] = (record.asset_id, file_name)
            if record.asset_kind in _HALA_LP_TOP_LEVEL_MIRRORED_ASSET_KINDS:
                index[
                    _hala_lp_asset_relative_path_key(
                        PurePosixPath(record.asset_id) / file_name
                    )
                ] = (record.asset_id, file_name)
    return index


def _hala_lp_record_file_relative_path(
    record: HalaLpAssetRecord,
    file_name: str,
) -> str:
    return (PurePosixPath(record.asset_path) / file_name).as_posix()


def _hala_lp_canonical_frozen_asset_relative_path(relative_path: str | Path) -> str:
    key = _hala_lp_asset_relative_path_key(relative_path)
    default_key = _HALA_LP_CHECKED_IN_ALIAS_PATHS.get(key, key)
    target = _hala_lp_default_asset_file_path_index().get(default_key)
    if target is None:
        return default_key

    asset_id, file_name = target
    record = _hala_lp_default_asset_records_by_id().get(asset_id)
    if record is None:
        return default_key
    return _hala_lp_record_file_relative_path(record, file_name)


def _hala_lp_checked_in_asset_relative_path(
    relative_path: str | Path,
    asset_root: str | Path | None = None,
) -> str:
    default_path = _hala_lp_canonical_frozen_asset_relative_path(relative_path)
    target = _hala_lp_default_asset_file_path_index().get(default_path)
    if target is None:
        return default_path

    asset_id, file_name = target
    record = _hala_lp_checked_in_asset_catalog_by_id(asset_root).get(asset_id)
    if record is None:
        return default_path
    return _hala_lp_record_file_relative_path(record, file_name)


def _hala_lp_checked_in_asset_path(
    relative_path: str | Path,
    asset_root: str | Path | None = None,
) -> Path:
    root = Path(asset_root) if asset_root is not None else hala_lp_checked_in_asset_root()
    return root / Path(
        _hala_lp_checked_in_asset_relative_path(relative_path, asset_root=asset_root)
    )


def _tuple_str(values: Sequence[Any]) -> Tuple[str, ...]:
    return tuple(str(item) for item in values)


def _tuple_int(values: Sequence[Any]) -> Tuple[int, ...]:
    return tuple(int(item) for item in values)


def _tuple_float(values: Sequence[Any]) -> Tuple[float, ...]:
    return tuple(float(item) for item in values)


def _tuple_float_rows(values: Sequence[Sequence[Any]]) -> Tuple[Tuple[float, ...], ...]:
    return tuple(tuple(float(item) for item in row) for row in values)


def _diagnostic_record_from_json(payload: Dict[str, Any]) -> DiagnosticRecord:
    return DiagnosticRecord(
        code=str(payload["code"]),
        severity=DiagnosticSeverity(str(payload["severity"])),
        message=str(payload["message"]),
        context=dict(payload.get("context", {})),
    )


def _constraint_matrix_archive_from_json(payload: Dict[str, Any]) -> HalaLpConstraintMatrixArchive:
    storage_kind = str(payload["storage_kind"])
    row_names = _tuple_str(payload.get("row_names", ()))
    column_names = _tuple_str(payload.get("column_names", ()))

    if storage_kind == HALA_LP_DENSE_STORAGE_KIND:
        archive = hala_lp_constraint_matrix_archive_create(
            payload.get("values", ()),
            row_names=row_names,
            column_names=column_names,
        )
    elif storage_kind == HALA_LP_SPARSE_CSR_STORAGE_KIND:
        archive = hala_lp_constraint_matrix_archive_create_sparse(
            shape=(int(payload["n_rows"]), int(payload["n_cols"])),
            row_ptr=_tuple_int(payload.get("row_ptr", ())),
            col_idx=_tuple_int(payload.get("col_idx", ())),
            nonzero_values=_tuple_float(payload.get("nonzero_values", ())),
            row_names=row_names,
            column_names=column_names,
        )
    else:
        raise ValueError(f"unsupported constraint archive storage: {storage_kind}")

    if int(payload["nnz"]) != archive.nnz:
        raise ValueError("constraint archive nnz metadata mismatch")
    if not math.isclose(float(payload["density"]), archive.density, rel_tol=0.0, abs_tol=1e-12):
        raise ValueError("constraint archive density metadata mismatch")

    return archive


def _model_object_from_json(payload: Dict[str, Any]) -> HalaLpModelObject:
    return HalaLpModelObject(
        packet=str(payload["packet"]),
        schema_version=str(payload["schema_version"]),
        version_tag=str(payload["version_tag"]),
        stage=str(payload["stage"]),
        asset_path=str(payload["asset_path"]),
        model_name=str(payload["model_name"]),
        objective_sense=str(payload["objective_sense"]),
        objective_offset=float(payload["objective_offset"]),
        objective=_tuple_float(payload.get("objective", ())),
        variable_names=_tuple_str(payload.get("variable_names", ())),
        lower_bounds=_tuple_float(payload.get("lower_bounds", ())),
        upper_bounds=_tuple_float(payload.get("upper_bounds", ())),
        constraint_types=_tuple_str(payload.get("constraint_types", ())),
        constraint_lower=_tuple_float(payload.get("constraint_lower", ())),
        constraint_upper=_tuple_float(payload.get("constraint_upper", ())),
        constraint_archive=_constraint_matrix_archive_from_json(payload["constraint_archive"]),
        diagnostics=tuple(
            _diagnostic_record_from_json(item)
            for item in payload.get("diagnostics", ())
        ),
    )


def _acceptance_thresholds_from_json(payload: Dict[str, Any]) -> HalaLpAcceptanceThresholds:
    return HalaLpAcceptanceThresholds(
        require_success=bool(payload["require_success"]),
        max_primal_violation=float(payload["max_primal_violation"]),
        max_objective_error=float(payload["max_objective_error"]),
        max_solution_error=float(payload["max_solution_error"]),
        max_runtime_sec=float(payload["max_runtime_sec"]),
        max_iterations=int(payload["max_iterations"]),
    )


def _regression_sample_from_json(payload: Dict[str, Any]) -> HalaLpRegressionSample:
    return HalaLpRegressionSample(
        packet=str(payload["packet"]),
        schema_version=str(payload["schema_version"]),
        version_tag=str(payload["version_tag"]),
        stage=str(payload["stage"]),
        asset_path=str(payload["asset_path"]),
        name=str(payload["name"]),
        scenario=str(payload["scenario"]),
        reference_profile=str(payload["reference_profile"]),
        model=_model_object_from_json(payload["model"]),
        expected_solution=_tuple_float(payload.get("expected_solution", ())),
        expected_objective=float(payload["expected_objective"]),
        thresholds=_acceptance_thresholds_from_json(payload["thresholds"]),
        tags=_tuple_str(payload.get("tags", ())),
    )


def _stop_criteria_from_json(payload: Dict[str, Any]) -> HalaLpStopCriteria:
    return HalaLpStopCriteria(
        max_iter=int(payload["max_iter"]),
        primal_tol=float(payload["primal_tol"]),
        dual_tol=float(payload["dual_tol"]),
        objective_tol=float(payload["objective_tol"]),
        time_limit_sec=float(payload["time_limit_sec"]),
    )


def _solver_profile_from_json(payload: Dict[str, Any]) -> HalaLpSolverProfile:
    return HalaLpSolverProfile(
        requested=str(payload["requested"]),
        resolved=str(payload["resolved"]),
        commitment=HalaLpCommitment(str(payload["commitment"])),
        stopping_profile=str(payload["stopping_profile"]),
        hardware_track=_tuple_str(payload.get("hardware_track", ())),
        reference_profile=str(payload["reference_profile"]),
        reason=str(payload["reason"]),
        diagnostics=tuple(
            _diagnostic_record_from_json(item)
            for item in payload.get("diagnostics", ())
        ),
    )


def _basis_record_from_json(payload: Dict[str, Any]) -> HalaLpBasisRecord:
    return HalaLpBasisRecord(
        asset_path=str(payload["asset_path"]),
        basic_columns=_tuple_int(payload.get("basic_columns", ())),
        raw_basic_columns=_tuple_int(payload.get("raw_basic_columns", ())),
        variable_status=_tuple_str(payload.get("variable_status", ())),
        constraint_status=_tuple_str(payload.get("constraint_status", ())),
        valid=bool(payload["valid"]),
    )


def _optimality_report_from_json(payload: Dict[str, Any]) -> HalaLpOptimalityReport:
    return HalaLpOptimalityReport(
        asset_path=str(payload["asset_path"]),
        primal_objective=float(payload["primal_objective"]),
        dual_objective=float(payload["dual_objective"]),
        duality_gap=float(payload["duality_gap"]),
        relative_gap=float(payload["relative_gap"]),
        max_primal_violation=float(payload["max_primal_violation"]),
        sum_primal_violations=float(payload["sum_primal_violations"]),
        n_primal_violations=int(payload["n_primal_violations"]),
        max_dual_violation=float(payload["max_dual_violation"]),
        basis_condition=float(payload["basis_condition"]),
        iterations=int(payload["iterations"]),
        solve_time_sec=float(payload["solve_time_sec"]),
    )


def _solve_log_entry_from_json(payload: Dict[str, Any]) -> HalaLpSolveLogEntry:
    return HalaLpSolveLogEntry(
        stage=str(payload["stage"]),
        iteration=int(payload["iteration"]),
        objective=float(payload["objective"]),
        max_primal_violation=float(payload["max_primal_violation"]),
        duality_gap=float(payload["duality_gap"]),
        elapsed_sec=float(payload["elapsed_sec"]),
        status=str(payload["status"]),
    )


def _solve_log_bundle_from_json(payload: Dict[str, Any]) -> HalaLpSolveLogCacheBundle:
    return HalaLpSolveLogCacheBundle(
        packet=str(payload["packet"]),
        schema_version=str(payload["schema_version"]),
        version_tag=str(payload["version_tag"]),
        stage=str(payload["stage"]),
        asset_path=str(payload["asset_path"]),
        model_name=str(payload["model_name"]),
        workspace_targets=_tuple_str(payload.get("workspace_targets", ())),
        solver_profile=_solver_profile_from_json(payload["solver_profile"]),
        entries=tuple(
            _solve_log_entry_from_json(item)
            for item in payload.get("entries", ())
        ),
    )


def _result_object_bundle_from_json(payload: Dict[str, Any]) -> HalaLpResultObjectBundle:
    return HalaLpResultObjectBundle(
        packet=str(payload["packet"]),
        schema_version=str(payload["schema_version"]),
        version_tag=str(payload["version_tag"]),
        stage=str(payload["stage"]),
        asset_path=str(payload["asset_path"]),
        model=_model_object_from_json(payload["model"]),
        solver_profile=_solver_profile_from_json(payload["solver_profile"]),
        stop_criteria=_stop_criteria_from_json(payload["stop_criteria"]),
        status=str(payload["status"]),
        message=str(payload["message"]),
        solution=_tuple_float(payload.get("solution", ())),
        objective_value=float(payload["objective_value"]),
        row_activity=_tuple_float(payload.get("row_activity", ())),
        workspace_targets=_tuple_str(payload.get("workspace_targets", ())),
        acceptance_dimensions=_tuple_str(payload.get("acceptance_dimensions", ())),
        basis_record=_basis_record_from_json(payload["basis_record"]),
        optimality_report=_optimality_report_from_json(payload["optimality_report"]),
        diagnostics=tuple(
            _diagnostic_record_from_json(item)
            for item in payload.get("diagnostics", ())
        ),
    )


def _acceptance_result_from_json(payload: Dict[str, Any]) -> HalaLpAcceptanceResult:
    return HalaLpAcceptanceResult(
        passed=bool(payload["passed"]),
        objective_error=float(payload["objective_error"]),
        solution_error=float(payload["solution_error"]),
        runtime_sec=float(payload["runtime_sec"]),
        iterations=int(payload["iterations"]),
        diagnostics=tuple(
            _diagnostic_record_from_json(item)
            for item in payload.get("diagnostics", ())
        ),
    )


def _formal_object_from_json(payload: Dict[str, Any]) -> HalaLpFormalObject:
    return HalaLpFormalObject(
        object_id=str(payload["object_id"]),
        display_name=str(payload["display_name"]),
        asset_path=str(payload["asset_path"]),
        commitment=HalaLpCommitment(str(payload["commitment"])),
        required_by_workflows=_tuple_str(payload.get("required_by_workflows", ())),
        integration_targets=_tuple_str(payload.get("integration_targets", ())),
        schema_version=str(payload["schema_version"]),
        version_tag=str(payload["version_tag"]),
    )


def _object_semantic_contract_from_json(
    payload: Dict[str, Any],
) -> HalaLpObjectSemanticContract:
    return HalaLpObjectSemanticContract(
        object_id=str(payload["object_id"]),
        display_name=str(payload["display_name"]),
        asset_path=str(payload["asset_path"]),
        packet=str(payload["packet"]),
        schema_version=str(payload["schema_version"]),
        version_tag=str(payload["version_tag"]),
        field_names=_tuple_str(payload.get("field_names", ())),
        required_fields=_tuple_str(payload.get("required_fields", ())),
        version_semantics=_tuple_str(payload.get("version_semantics", ())),
        parameter_semantics=_tuple_str(payload.get("parameter_semantics", ())),
        result_semantics=_tuple_str(payload.get("result_semantics", ())),
        shared_foundation_alignment=_tuple_str(
            payload.get("shared_foundation_alignment", ())
        ),
        interpretation_notes=_tuple_str(payload.get("interpretation_notes", ())),
        public=bool(payload["public"]),
    )


def _workflow_contract_from_json(payload: Dict[str, Any]) -> HalaLpWorkflowContract:
    return HalaLpWorkflowContract(
        workflow_id=str(payload["workflow_id"]),
        display_name=str(payload["display_name"]),
        required_objects=_tuple_str(payload.get("required_objects", ())),
        outputs=_tuple_str(payload.get("outputs", ())),
        entrypoint=str(payload["entrypoint"]),
        output_bindings={
            str(key): str(value)
            for key, value in dict(payload.get("output_bindings", {})).items()
        },
        commitment=HalaLpCommitment(str(payload["commitment"])),
    )


def _acceptance_gate_from_json(payload: Dict[str, Any]) -> HalaLpAcceptanceGate:
    return HalaLpAcceptanceGate(
        gate_id=str(payload["gate_id"]),
        dimension=HalaLpGateDimension(str(payload["dimension"])),
        metric_id=str(payload["metric_id"]),
        comparator=str(payload["comparator"]),
        threshold=float(payload["threshold"]),
        unit=str(payload["unit"]),
        evidence_assets=_tuple_str(payload.get("evidence_assets", ())),
    )


def _template_asset_from_json(payload: Dict[str, Any]) -> HalaLpTemplateAsset:
    return HalaLpTemplateAsset(
        template_id=str(payload["template_id"]),
        scenario=str(payload["scenario"]),
        workflow_id=str(payload["workflow_id"]),
        asset_path=str(payload["asset_path"]),
        commitment=HalaLpCommitment(str(payload["commitment"])),
        reference_profile=str(payload["reference_profile"]),
    )


def _asset_record_from_json(payload: Dict[str, Any]) -> HalaLpAssetRecord:
    return HalaLpAssetRecord(
        asset_id=str(payload["asset_id"]),
        asset_kind=str(payload["asset_kind"]),
        packet=str(payload["packet"]),
        asset_path=str(payload["asset_path"]),
        workspace_targets=_tuple_str(payload.get("workspace_targets", ())),
        commitment=HalaLpCommitment(str(payload["commitment"])),
    )


def _stage_deliverable_from_json(payload: Dict[str, Any]) -> HalaLpStageDeliverable:
    return HalaLpStageDeliverable(
        deliverable_id=str(payload["deliverable_id"]),
        category=str(payload["category"]),
        asset_path=str(payload["asset_path"]),
        stage=str(payload["stage"]),
        commitment=HalaLpCommitment(str(payload["commitment"])),
        audience=_tuple_str(payload.get("audience", ())),
    )


def _promotion_rule_from_json(payload: Dict[str, Any]) -> HalaLpPromotionRule:
    return HalaLpPromotionRule(
        capability_id=str(payload["capability_id"]),
        current_commitment=str(payload["current_commitment"]),
        target_commitment=str(payload["target_commitment"]),
        target_stage=str(payload["target_stage"]),
        condition=str(payload["condition"]),
    )


def _capability_contract_from_json(payload: Dict[str, Any]) -> HalaLpCapabilityContract:
    return HalaLpCapabilityContract(
        capability_id=str(payload["capability_id"]),
        governance_asset_path=str(payload["governance_asset_path"]),
        current_stage=HalaLpStage(str(payload["current_stage"])),
        current_commitment=HalaLpCommitment(str(payload["current_commitment"])),
        public=bool(payload["public"]),
        target_commitment=(
            None
            if payload.get("target_commitment") is None
            else str(payload["target_commitment"])
        ),
        target_stage=(
            None if payload.get("target_stage") is None else str(payload["target_stage"])
        ),
        promotion_condition=(
            None
            if payload.get("promotion_condition") is None
            else str(payload["promotion_condition"])
        ),
    )


def _workspace_route_from_json(payload: Dict[str, Any]) -> HalaLpWorkspaceRoute:
    return HalaLpWorkspaceRoute(
        route_id=str(payload["route_id"]),
        display_name=str(payload["display_name"]),
        target=str(payload["target"]),
        package_kinds=_tuple_str(payload.get("package_kinds", ())),
        required_objects=_tuple_str(payload.get("required_objects", ())),
        commitment=HalaLpCommitment(str(payload["commitment"])),
        project_space_family=str(payload["project_space_family"]),
        scheduler_lane=str(payload["scheduler_lane"]),
        public=bool(payload["public"]),
    )


def _acceptance_gate_result_from_json(payload: Dict[str, Any]) -> HalaLpAcceptanceGateResult:
    return HalaLpAcceptanceGateResult(
        gate_id=str(payload["gate_id"]),
        dimension=HalaLpGateDimension(str(payload["dimension"])),
        metric_id=str(payload["metric_id"]),
        comparator=str(payload["comparator"]),
        threshold=float(payload["threshold"]),
        observed_value=float(payload["observed_value"]),
        unit=str(payload["unit"]),
        passed=bool(payload["passed"]),
        evidence_assets=_tuple_str(payload.get("evidence_assets", ())),
    )


def _acceptance_report_from_json(payload: Dict[str, Any]) -> HalaLpAcceptanceReport:
    return HalaLpAcceptanceReport(
        packet=str(payload["packet"]),
        schema_version=str(payload["schema_version"]),
        version_tag=str(payload["version_tag"]),
        stage=str(payload["stage"]),
        report_id=str(payload["report_id"]),
        asset_path=str(payload["asset_path"]),
        case_ids=_tuple_str(payload.get("case_ids", ())),
        passed_case_ids=_tuple_str(payload.get("passed_case_ids", ())),
        failed_case_ids=_tuple_str(payload.get("failed_case_ids", ())),
        passed=bool(payload["passed"]),
        formal_object_coverage_ratio=float(payload["formal_object_coverage_ratio"]),
        workflow_coverage_ratio=float(payload["workflow_coverage_ratio"]),
        workflow_output_coverage_ratio=float(payload["workflow_output_coverage_ratio"]),
        workspace_route_coverage_ratio=float(payload["workspace_route_coverage_ratio"]),
        max_primal_violation=float(payload["max_primal_violation"]),
        max_objective_error=float(payload["max_objective_error"]),
        max_solution_error=float(payload["max_solution_error"]),
        max_runtime_sec=float(payload["max_runtime_sec"]),
        max_iterations=int(payload["max_iterations"]),
        gate_results=tuple(
            _acceptance_gate_result_from_json(item)
            for item in payload.get("gate_results", ())
        ),
        diagnostics=tuple(
            _diagnostic_record_from_json(item)
            for item in payload.get("diagnostics", ())
        ),
    )


def _workspace_entry_from_json(payload: Dict[str, Any]) -> HalaLpWorkspaceEntry:
    return HalaLpWorkspaceEntry(
        packet=str(payload["packet"]),
        schema_version=str(payload["schema_version"]),
        version_tag=str(payload["version_tag"]),
        stage=str(payload["stage"]),
        entry_id=str(payload["entry_id"]),
        asset_path=str(payload["asset_path"]),
        display_name=str(payload["display_name"]),
        route_ids=_tuple_str(payload.get("route_ids", ())),
        integration_targets=_tuple_str(payload.get("integration_targets", ())),
        package_kinds=_tuple_str(payload.get("package_kinds", ())),
        required_objects=_tuple_str(payload.get("required_objects", ())),
        workflow_ids=_tuple_str(payload.get("workflow_ids", ())),
        public_sample_names=_tuple_str(payload.get("public_sample_names", ())),
        acceptance_report_id=str(payload["acceptance_report_id"]),
        public=bool(payload["public"]),
        entry_tags=_tuple_str(payload.get("entry_tags", ())),
        diagnostics=tuple(
            _diagnostic_record_from_json(item)
            for item in payload.get("diagnostics", ())
        ),
    )


def _acceptance_case_bundle_from_json(payload: Dict[str, Any]) -> HalaLpAcceptanceCaseBundle:
    return HalaLpAcceptanceCaseBundle(
        case_id=str(payload["case_id"]),
        asset_path=str(payload["asset_path"]),
        sample=_regression_sample_from_json(payload["sample"]),
        result=_result_object_bundle_from_json(payload["result"]),
        log_bundle=_solve_log_bundle_from_json(payload["log_bundle"]),
        acceptance=_acceptance_result_from_json(payload["acceptance"]),
    )


def _template_bundle_from_json(payload: Dict[str, Any]) -> HalaLpTemplateBundle:
    return HalaLpTemplateBundle(
        packet=str(payload["packet"]),
        schema_version=str(payload["schema_version"]),
        version_tag=str(payload["version_tag"]),
        stage=str(payload["stage"]),
        template_id=str(payload["template_id"]),
        asset_path=str(payload["asset_path"]),
        scenario=str(payload["scenario"]),
        workflow_id=str(payload["workflow_id"]),
        commitment=HalaLpCommitment(str(payload["commitment"])),
        reference_profile=str(payload["reference_profile"]),
        audience=_tuple_str(payload.get("audience", ())),
        frozen_object_bindings=_tuple_str(payload.get("frozen_object_bindings", ())),
        integration_targets=_tuple_str(payload.get("integration_targets", ())),
        default_solver_profile=_solver_profile_from_json(payload["default_solver_profile"]),
        default_stop_criteria=_stop_criteria_from_json(payload["default_stop_criteria"]),
        model_blueprint=dict(payload.get("model_blueprint", {})),
        acceptance_dimensions=_tuple_str(payload.get("acceptance_dimensions", ())),
        diagnostics=tuple(
            _diagnostic_record_from_json(item)
            for item in payload.get("diagnostics", ())
        ),
    )


def _foundation_packet_from_json(payload: Dict[str, Any]) -> HalaLpFoundationPacket:
    return HalaLpFoundationPacket(
        packet=str(payload["packet"]),
        schema_version=str(payload["schema_version"]),
        version_tag=str(payload["version_tag"]),
        stage=str(payload["stage"]),
        asset_path=str(payload["asset_path"]),
        public_operations=_tuple_str(payload.get("public_operations", ())),
        public_commitments=_tuple_str(payload.get("public_commitments", ())),
        public_capabilities=_tuple_str(payload.get("public_capabilities", ())),
        internal_validation_only=_tuple_str(payload.get("internal_validation_only", ())),
        internal_validation_capabilities=_tuple_str(
            payload.get("internal_validation_capabilities", ())
        ),
        workflow_bindings=_tuple_str(payload.get("workflow_bindings", ())),
        frozen_objects=_tuple_str(payload.get("frozen_objects", ())),
        asset_packets=_tuple_str(payload.get("asset_packets", ())),
        sample_names=_tuple_str(payload.get("sample_names", ())),
        runtime_alignment=_tuple_str(payload.get("runtime_alignment", ())),
        integration_targets=_tuple_str(payload.get("integration_targets", ())),
        reference_profiles=_tuple_str(payload.get("reference_profiles", ())),
        hardware_evaluation_lanes=_tuple_str(payload.get("hardware_evaluation_lanes", ())),
        acceptance_gates=tuple(
            _acceptance_gate_from_json(item)
            for item in payload.get("acceptance_gates", ())
        ),
        template_assets=tuple(
            _template_asset_from_json(item)
            for item in payload.get("template_assets", ())
        ),
        stage_deliverables=tuple(
            _stage_deliverable_from_json(item)
            for item in payload.get("stage_deliverables", ())
        ),
        promotion_rules=tuple(
            _promotion_rule_from_json(item)
            for item in payload.get("promotion_rules", ())
        ),
        capability_contracts=tuple(
            _capability_contract_from_json(item)
            for item in payload.get("capability_contracts", ())
        ),
        acceptance_report_id=str(payload["acceptance_report_id"]),
        acceptance_report_asset_path=str(payload["acceptance_report_asset_path"]),
        workspace_entry_id=str(payload["workspace_entry_id"]),
        workspace_entry_asset_path=str(payload["workspace_entry_asset_path"]),
        workspace_routes=tuple(
            _workspace_route_from_json(item)
            for item in payload.get("workspace_routes", ())
        ),
        shared_foundation_alignment={
            str(key): str(value)
            for key, value in dict(payload.get("shared_foundation_alignment", {})).items()
        },
        reference_alignment=dict(payload.get("reference_alignment", {})),
        stage_exit_criteria=_tuple_str(payload.get("stage_exit_criteria", ())),
        asset_records=tuple(
            _asset_record_from_json(item)
            for item in payload.get("asset_records", ())
        ),
        external_bridge_policy={
            str(key): str(value)
            for key, value in dict(payload.get("external_bridge_policy", {})).items()
        },
        diagnostics=tuple(
            _diagnostic_record_from_json(item)
            for item in payload.get("diagnostics", ())
        ),
    )


def _foundation_bundle_from_json(payload: Dict[str, Any]) -> HalaLpFoundationBundle:
    return HalaLpFoundationBundle(
        foundation_packet=_foundation_packet_from_json(payload["foundation_packet"]),
        formal_objects=tuple(
            _formal_object_from_json(item)
            for item in payload.get("formal_objects", ())
        ),
        object_semantics=tuple(
            _object_semantic_contract_from_json(item)
            for item in payload.get("object_semantics", ())
        ),
        workflow_contracts=tuple(
            _workflow_contract_from_json(item)
            for item in payload.get("workflow_contracts", ())
        ),
        regression_samples=tuple(
            _regression_sample_from_json(item)
            for item in payload.get("regression_samples", ())
        ),
        template_assets=tuple(
            _template_asset_from_json(item)
            for item in payload.get("template_assets", ())
        ),
        template_bundles=tuple(
            _template_bundle_from_json(item)
            for item in payload.get("template_bundles", ())
        ),
        stage_deliverables=tuple(
            _stage_deliverable_from_json(item)
            for item in payload.get("stage_deliverables", ())
        ),
        promotion_rules=tuple(
            _promotion_rule_from_json(item)
            for item in payload.get("promotion_rules", ())
        ),
        capability_contracts=tuple(
            _capability_contract_from_json(item)
            for item in payload.get("capability_contracts", ())
        ),
        workspace_routes=tuple(
            _workspace_route_from_json(item)
            for item in payload.get("workspace_routes", ())
        ),
        asset_records=tuple(
            _asset_record_from_json(item)
            for item in payload.get("asset_records", ())
        ),
        acceptance_cases=tuple(
            _acceptance_case_bundle_from_json(item)
            for item in payload.get("acceptance_cases", ())
        ),
        acceptance_report=_acceptance_report_from_json(payload["acceptance_report"]),
        workspace_entry=_workspace_entry_from_json(payload["workspace_entry"]),
        diagnostics=tuple(
            _diagnostic_record_from_json(item)
            for item in payload.get("diagnostics", ())
        ),
    )


def _external_bridge_plan_from_json(payload: Dict[str, Any]) -> HalaLpExternalBridgePlan:
    return HalaLpExternalBridgePlan(
        bridge_id=str(payload["bridge_id"]),
        active_bridge=str(payload["active_bridge"]),
        scope=_tuple_str(payload.get("scope", ())),
        replacement_stage=HalaLpStage(str(payload["replacement_stage"])),
        replacement_plan=str(payload["replacement_plan"]),
        exit_conditions=_tuple_str(payload.get("exit_conditions", ())),
        commitment=HalaLpCommitment(str(payload["commitment"])),
        diagnostics=tuple(
            _diagnostic_record_from_json(item)
            for item in payload.get("diagnostics", ())
        ),
        version_tag=str(payload.get("version_tag", HALA_LP_VERSION_TAG)),
    )


def _first_usable_readiness_report_from_json(
    payload: Dict[str, Any],
) -> HalaLpFirstUsableReadinessReport:
    return HalaLpFirstUsableReadinessReport(
        report_id=str(payload["report_id"]),
        current_stage=HalaLpStage(str(payload["current_stage"])),
        target_stage=HalaLpStage(str(payload["target_stage"])),
        target_stage_focus=str(payload["target_stage_focus"]),
        status=str(payload["status"]),
        acceptance_all_passed=bool(payload["acceptance_all_passed"]),
        formal_object_coverage_ratio=float(payload["formal_object_coverage_ratio"]),
        workflow_coverage_ratio=float(payload["workflow_coverage_ratio"]),
        workflow_output_coverage_ratio=float(payload["workflow_output_coverage_ratio"]),
        workspace_route_coverage_ratio=float(payload["workspace_route_coverage_ratio"]),
        public_capability_count=int(payload["public_capability_count"]),
        internal_validation_capability_count=int(
            payload["internal_validation_capability_count"]
        ),
        deliverable_count=int(payload["deliverable_count"]),
        integration_target_count=int(payload["integration_target_count"]),
        reference_profile_count=int(payload["reference_profile_count"]),
        hardware_evaluation_lane_count=int(payload["hardware_evaluation_lane_count"]),
        native_shadow_case_count=int(payload["native_shadow_case_count"]),
        native_shadow_match_case_count=int(payload["native_shadow_match_case_count"]),
        native_shadow_match_ratio=float(payload["native_shadow_match_ratio"]),
        pending_promotion_capability_ids=_tuple_str(
            payload.get("pending_promotion_capability_ids", ())
        ),
        blocking_bridge_ids=_tuple_str(payload.get("blocking_bridge_ids", ())),
        blocking_reasons=_tuple_str(payload.get("blocking_reasons", ())),
        diagnostics=tuple(
            _diagnostic_record_from_json(item)
            for item in payload.get("diagnostics", ())
        ),
        version_tag=str(payload.get("version_tag", HALA_LP_VERSION_TAG)),
    )


def hala_lp_load_regression_sample(
    name: str,
    asset_root: str | Path | None = None,
) -> HalaLpRegressionSample:
    return _regression_sample_from_json(
        hala_lp_read_json_asset(
            _hala_lp_checked_in_asset_path(
                Path(HALA_LP_SAMPLE_ASSET_ROOT) / name / "sample.json",
                asset_root=asset_root,
            )
        )
    )


def hala_lp_load_acceptance_case_bundle(
    case_id: str,
    asset_root: str | Path | None = None,
) -> HalaLpAcceptanceCaseBundle:
    return _acceptance_case_bundle_from_json(
        hala_lp_read_json_asset(
            _hala_lp_checked_in_asset_path(
                Path(HALA_LP_ACCEPTANCE_CASE_ASSET_ROOT) / case_id / "case_bundle.json",
                asset_root=asset_root,
            )
        )
    )


def hala_lp_load_template_bundle(
    template_id: str,
    asset_root: str | Path | None = None,
) -> HalaLpTemplateBundle:
    return _template_bundle_from_json(
        hala_lp_read_json_asset(
            _hala_lp_checked_in_asset_path(
                Path(HALA_LP_SAMPLE_ASSET_ROOT) / "templates" / template_id / "template_bundle.json",
                asset_root=asset_root,
            )
        )
    )


def hala_lp_load_foundation_packet(
    asset_root: str | Path | None = None,
) -> HalaLpFoundationPacket:
    return _foundation_packet_from_json(
        hala_lp_read_json_asset(
            _hala_lp_checked_in_asset_path("foundation_packet.json", asset_root=asset_root)
        )
    )


def hala_lp_load_foundation_bundle(
    asset_root: str | Path | None = None,
) -> HalaLpFoundationBundle:
    return _foundation_bundle_from_json(
        hala_lp_read_json_asset(
            _hala_lp_checked_in_asset_path("foundation_bundle.json", asset_root=asset_root)
        )
    )


def hala_lp_load_external_bridge_plan(
    asset_root: str | Path | None = None,
) -> HalaLpExternalBridgePlan:
    return _external_bridge_plan_from_json(
        hala_lp_read_json_asset(
            _hala_lp_checked_in_asset_path(
                "external_bridge_plan.json",
                asset_root=asset_root,
            )
        )
    )


def hala_lp_load_first_usable_readiness_report(
    asset_root: str | Path | None = None,
) -> HalaLpFirstUsableReadinessReport:
    return _first_usable_readiness_report_from_json(
        hala_lp_read_json_asset(
            _hala_lp_checked_in_asset_path(
                "first_usable_readiness_report.json",
                asset_root=asset_root,
            )
        )
    )


def hala_lp_replay_acceptance_case(
    case: str | HalaLpAcceptanceCaseBundle,
    asset_root: str | Path | None = None,
    stop_criteria: Optional[HalaLpStopCriteria] = None,
    solver_profile: Optional[HalaLpSolverProfile] = None,
    runtime_observed: bool = False,
) -> HalaLpAcceptanceCaseBundle:
    case_bundle = (
        hala_lp_load_acceptance_case_bundle(case, asset_root=asset_root)
        if isinstance(case, str)
        else case
    )
    result, log_bundle = hala_lp_run_workflow(
        case_bundle.sample.model,
        stop_criteria=stop_criteria,
        solver_profile=solver_profile,
        runtime_observed=runtime_observed,
    )
    return HalaLpAcceptanceCaseBundle(
        case_id=case_bundle.case_id,
        asset_path=case_bundle.asset_path,
        sample=case_bundle.sample,
        result=result,
        log_bundle=log_bundle,
        acceptance=hala_lp_acceptance_evaluate(result, case_bundle.sample),
    )


def _write_lp_text_format(path: str | Path, model: HalaLpModelObject, magic: str) -> Path:
    target = Path(path)
    constraint_archive = model.constraint_archive
    archive = _constraint_archive_dense_matrix(constraint_archive)

    lines = [
        magic,
        f"NVARS {len(model.objective)}",
        f"NCONS {archive.shape[0]}",
        f"NAME {model.model_name or _HALA_LP_NAME_FALLBACK}",
        f"SENSE {model.objective_sense.upper()}",
        f"OBJ_OFFSET {_format_lp_scalar(model.objective_offset)}",
        "VAR_NAMES " + " ".join(model.variable_names),
        "CON_NAMES " + " ".join(model.constraint_archive.row_names),
        "COST " + " ".join(_format_lp_scalar(value) for value in model.objective),
        "LOWER_BOUNDS " + " ".join(_format_lp_scalar(value) for value in model.lower_bounds),
        "UPPER_BOUNDS " + " ".join(_format_lp_scalar(value) for value in model.upper_bounds),
    ]

    if constraint_archive.storage_kind == HALA_LP_SPARSE_CSR_STORAGE_KIND:
        lines.extend(
            (
                f"STORAGE_KIND {constraint_archive.storage_kind}",
                "CSR_ROW_PTR " + " ".join(str(int(value)) for value in constraint_archive.row_ptr),
                "CSR_COL_IDX " + " ".join(str(int(value)) for value in constraint_archive.col_idx),
                "CSR_VALUES "
                + " ".join(_format_lp_scalar(value) for value in constraint_archive.nonzero_values),
            )
        )

    for row_idx, row in enumerate(archive):
        row_type = model.constraint_types[row_idx].upper()
        coeffs = " ".join(_format_lp_scalar(value) for value in row)
        lines.append(
            "ROW "
            f"{row_idx} {row_type} "
            f"{_format_lp_scalar(model.constraint_lower[row_idx])} "
            f"{_format_lp_scalar(model.constraint_upper[row_idx])} "
            f"{coeffs}"
        )

    lines.append("END")
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return target


def _read_lp_text_format(path: str | Path, expected_magic: str) -> HalaLpModelObject:
    source = Path(path)
    lines = source.read_text(encoding="utf-8").splitlines()
    if not lines:
        raise ValueError("LP text asset is empty")
    if lines[0].strip().lower() != expected_magic.lower():
        raise ValueError(f"unexpected LP text magic in {source}")

    n_vars: Optional[int] = None
    n_cons: Optional[int] = None
    model_name = _HALA_LP_NAME_FALLBACK
    objective_sense = "min"
    objective_offset = 0.0
    variable_names: Optional[list[str]] = None
    constraint_names: Optional[list[str]] = None
    objective: Optional[list[float]] = None
    lower_bounds: Optional[list[float]] = None
    upper_bounds: Optional[list[float]] = None
    storage_kind: Optional[str] = None
    sparse_row_ptr: Optional[list[int]] = None
    sparse_col_idx: Optional[list[int]] = None
    sparse_values: Optional[list[float]] = None
    row_records: Dict[int, tuple[str, float, float, list[float]]] = {}

    for raw_line in lines[1:]:
        line = raw_line.strip()
        if not line:
            continue
        if line == "END":
            break

        parts = line.split()
        token = parts[0]

        if token == "NVARS":
            if len(parts) != 2:
                raise ValueError("invalid NVARS record")
            n_vars = int(parts[1])
        elif token == "NCONS":
            if len(parts) != 2:
                raise ValueError("invalid NCONS record")
            n_cons = int(parts[1])
        elif token == "NAME":
            model_name = line[len("NAME"):].strip() or _HALA_LP_NAME_FALLBACK
        elif token == "SENSE":
            if len(parts) != 2:
                raise ValueError("invalid SENSE record")
            objective_sense = parts[1].strip().lower()
        elif token == "OBJ_OFFSET":
            if len(parts) != 2:
                raise ValueError("invalid OBJ_OFFSET record")
            objective_offset = _parse_lp_scalar(parts[1])
        elif token == "VAR_NAMES":
            variable_names = parts[1:]
        elif token == "CON_NAMES":
            constraint_names = parts[1:]
        elif token == "COST":
            objective = [_parse_lp_scalar(value) for value in parts[1:]]
        elif token == "LOWER_BOUNDS":
            lower_bounds = [_parse_lp_scalar(value) for value in parts[1:]]
        elif token == "UPPER_BOUNDS":
            upper_bounds = [_parse_lp_scalar(value) for value in parts[1:]]
        elif token == "STORAGE_KIND":
            if len(parts) != 2:
                raise ValueError("invalid STORAGE_KIND record")
            storage_kind = parts[1].strip().lower()
        elif token == "CSR_ROW_PTR":
            sparse_row_ptr = [int(value) for value in parts[1:]]
        elif token == "CSR_COL_IDX":
            sparse_col_idx = [int(value) for value in parts[1:]]
        elif token == "CSR_VALUES":
            sparse_values = [_parse_lp_scalar(value) for value in parts[1:]]
        elif token == "ROW":
            if len(parts) < 5:
                raise ValueError("invalid ROW record")
            row_index = int(parts[1])
            if row_index in row_records:
                raise ValueError(f"LP text asset has duplicate ROW {row_index}")
            row_type = parts[2].lower()
            row_lower = _parse_lp_scalar(parts[3])
            row_upper = _parse_lp_scalar(parts[4])
            coeffs = [_parse_lp_scalar(value) for value in parts[5:]]
            row_records[row_index] = (row_type, row_lower, row_upper, coeffs)
        else:
            raise ValueError(f"unsupported LP text token: {token}")

    if n_vars is None or n_cons is None:
        raise ValueError("LP text asset is missing NVARS or NCONS")
    if objective is None or len(objective) != n_vars:
        raise ValueError("LP text asset has an invalid COST row")
    if lower_bounds is None or len(lower_bounds) != n_vars:
        raise ValueError("LP text asset has an invalid LOWER_BOUNDS row")
    if upper_bounds is None or len(upper_bounds) != n_vars:
        raise ValueError("LP text asset has an invalid UPPER_BOUNDS row")

    if variable_names is None:
        variable_names = [f"x{idx}" for idx in range(n_vars)]
    if constraint_names is None:
        constraint_names = [f"c{idx}" for idx in range(n_cons)]
    if len(variable_names) != n_vars:
        raise ValueError("LP text asset variable name count mismatch")
    if len(constraint_names) != n_cons:
        raise ValueError("LP text asset constraint name count mismatch")

    matrix = np.zeros((n_cons, n_vars), dtype=np.float64)
    constraint_types: list[str] = []
    constraint_lower: list[float] = []
    constraint_upper: list[float] = []

    for row_idx in range(n_cons):
        if row_idx not in row_records:
            raise ValueError(f"LP text asset is missing ROW {row_idx}")
        row_type, row_lower, row_upper, coeffs = row_records[row_idx]
        if len(coeffs) != n_vars:
            raise ValueError(f"LP text asset ROW {row_idx} coefficient count mismatch")
        matrix[row_idx, :] = np.asarray(coeffs, dtype=np.float64)
        constraint_types.append(_canonical_constraint_type(row_type))
        constraint_lower.append(float(row_lower))
        constraint_upper.append(float(row_upper))

    if storage_kind is None:
        storage_kind = HALA_LP_DENSE_STORAGE_KIND

    if storage_kind == HALA_LP_SPARSE_CSR_STORAGE_KIND:
        if sparse_row_ptr is None or sparse_col_idx is None or sparse_values is None:
            raise ValueError("sparse LP text asset is missing CSR payload")
        archive = hala_lp_constraint_matrix_archive_create_sparse(
            shape=(n_cons, n_vars),
            row_ptr=sparse_row_ptr,
            col_idx=sparse_col_idx,
            nonzero_values=sparse_values,
            row_names=constraint_names,
            column_names=variable_names,
        )
        _validate_sparse_text_matrix_matches_archive(matrix, archive)
        return hala_lp_model_object_create(
            objective=objective,
            constraint_archive=archive,
            constraint_lower=constraint_lower,
            constraint_upper=constraint_upper,
            constraint_types=constraint_types,
            bounds=tuple(zip(lower_bounds, upper_bounds)),
            objective_sense=objective_sense,
            objective_offset=objective_offset,
            model_name=model_name,
            variable_names=variable_names,
            constraint_names=constraint_names,
        )

    if storage_kind != HALA_LP_DENSE_STORAGE_KIND:
        raise ValueError(f"unsupported LP text storage kind: {storage_kind}")

    return hala_lp_model_object_create(
        objective=objective,
        constraint_matrix=matrix,
        constraint_lower=constraint_lower,
        constraint_upper=constraint_upper,
        constraint_types=constraint_types,
        bounds=tuple(zip(lower_bounds, upper_bounds)),
        objective_sense=objective_sense,
        objective_offset=objective_offset,
        model_name=model_name,
        variable_names=variable_names,
        constraint_names=constraint_names,
    )


def hala_lp_write_mps(path: str | Path, model: HalaLpModelObject) -> Path:
    native_path = _native_write_lp_text_format(path, model, "hala_lp_write_mps")
    if native_path is not None:
        return native_path
    return _write_lp_text_format(path, model, _HALA_MPS_TEXT_MAGIC)


def hala_lp_read_mps(path: str | Path) -> HalaLpModelObject:
    # Public frozen-text imports stay on the strict Python parser so dense and
    # sparse assets share one validation contract regardless of bridge state.
    return _read_lp_text_format(path, _HALA_MPS_TEXT_MAGIC)


def hala_lp_write_lp_format(path: str | Path, model: HalaLpModelObject) -> Path:
    native_path = _native_write_lp_text_format(path, model, "hala_lp_write_lp_format")
    if native_path is not None:
        return native_path
    return _write_lp_text_format(path, model, _HALA_LP_TEXT_MAGIC)


def hala_lp_read_lp_format(path: str | Path) -> HalaLpModelObject:
    # Public frozen-text imports stay on the strict Python parser so dense and
    # sparse assets share one validation contract regardless of bridge state.
    return _read_lp_text_format(path, _HALA_LP_TEXT_MAGIC)


@lru_cache(maxsize=1)
def _hala_lp_frozen_asset_entries() -> Tuple[Tuple[HalaLpFrozenAssetFile, Any], ...]:
    bundle = _canonical_foundation_bundle(hala_lp_foundation_bundle())
    all_cases = tuple(
        _canonical_acceptance_case_bundle(case)
        for case in _hala_lp_all_acceptance_case_bundles()
    )
    reference_case = bundle.acceptance_cases[0] if bundle.acceptance_cases else None
    entries: list[Tuple[HalaLpFrozenAssetFile, Any]] = []

    def register(
        asset_name: str,
        relative_path: str | Path,
        logical_asset_id: str,
        asset_kind: str,
        packet: str,
        commitment: HalaLpCommitment,
        asset: Any,
    ) -> None:
        entries.append(
            (
                HalaLpFrozenAssetFile(
                    asset_name=asset_name,
                    relative_path=Path(relative_path).as_posix(),
                    logical_asset_id=logical_asset_id,
                    asset_kind=asset_kind,
                    packet=packet,
                    commitment=commitment,
                    stage=HALA_LP_STAGE,
                ),
                asset,
            )
        )

    register(
        "foundation_packet_packet",
        Path(HALA_LP_FOUNDATION_ASSET_PATH) / "packet.json",
        "foundation_packet",
        "foundation_packet_file",
        HALA_LP_FOUNDATION_PACKET,
        HalaLpCommitment.PUBLIC_MAINLINE,
        bundle.foundation_packet,
    )
    register(
        "formal_objects_catalog",
        Path(HALA_LP_FORMAL_OBJECTS_ASSET_PATH) / "catalog.json",
        "formal_objects",
        "formal_object_catalog_file",
        HALA_LP_FOUNDATION_PACKET,
        HalaLpCommitment.PUBLIC_MAINLINE,
        bundle.formal_objects,
    )
    register(
        "object_semantics_catalog",
        Path(HALA_LP_OBJECT_SEMANTICS_ASSET_PATH) / "catalog.json",
        "object_semantics",
        "object_semantic_contract_catalog_file",
        HALA_LP_FOUNDATION_PACKET,
        HalaLpCommitment.PUBLIC_MAINLINE,
        bundle.object_semantics,
    )
    register(
        "workflow_contracts_catalog",
        Path(HALA_LP_WORKFLOWS_ASSET_PATH) / "catalog.json",
        "workflow_contracts",
        "workflow_contract_catalog_file",
        HALA_LP_FOUNDATION_PACKET,
        HalaLpCommitment.PUBLIC_MAINLINE,
        bundle.workflow_contracts,
    )
    register(
        "acceptance_gates_catalog",
        Path(HALA_LP_ACCEPTANCE_GATES_ASSET_PATH) / "catalog.json",
        "acceptance_gates",
        "acceptance_gate_catalog_file",
        HALA_LP_FOUNDATION_PACKET,
        HalaLpCommitment.PUBLIC_MAINLINE,
        bundle.foundation_packet.acceptance_gates,
    )
    register(
        "acceptance_report_report",
        Path(HALA_LP_ACCEPTANCE_REPORT_ASSET_PATH) / "report.json",
        "acceptance_report",
        "acceptance_report_file",
        HALA_LP_FOUNDATION_PACKET,
        HalaLpCommitment.PUBLIC_MAINLINE,
        bundle.acceptance_report,
    )
    register(
        "template_assets_catalog",
        Path(HALA_LP_TEMPLATE_ASSET_PATH) / "catalog.json",
        "template_assets",
        "template_asset_catalog_file",
        HALA_LP_FOUNDATION_PACKET,
        HalaLpCommitment.PUBLIC_MAINLINE,
        bundle.template_assets,
    )
    register(
        "template_bundles_catalog",
        Path(HALA_LP_TEMPLATE_BUNDLES_ASSET_PATH) / "catalog.json",
        "template_bundles",
        "template_bundle_catalog_file",
        HALA_LP_FOUNDATION_PACKET,
        HalaLpCommitment.PUBLIC_MAINLINE,
        bundle.template_bundles,
    )
    register(
        "stage_deliverables_catalog",
        Path(HALA_LP_STAGE_DELIVERABLES_ASSET_PATH) / "catalog.json",
        "stage_deliverables",
        "stage_deliverable_catalog_file",
        HALA_LP_FOUNDATION_PACKET,
        HalaLpCommitment.PUBLIC_MAINLINE,
        bundle.stage_deliverables,
    )
    register(
        "promotion_rules_catalog",
        Path(HALA_LP_PROMOTION_RULES_ASSET_PATH) / "catalog.json",
        "promotion_rules",
        "capability_promotion_catalog_file",
        HALA_LP_FOUNDATION_PACKET,
        HalaLpCommitment.PUBLIC_MAINLINE,
        bundle.promotion_rules,
    )
    register(
        "capability_contracts_catalog",
        Path(HALA_LP_CAPABILITY_CONTRACTS_ASSET_PATH) / "catalog.json",
        "capability_contracts",
        "capability_contract_catalog_file",
        HALA_LP_FOUNDATION_PACKET,
        HalaLpCommitment.PUBLIC_MAINLINE,
        bundle.capability_contracts,
    )
    register(
        "external_bridge_plan_plan",
        Path(HALA_LP_EXTERNAL_BRIDGE_PLAN_ASSET_PATH) / "plan.json",
        "external_bridge_plan",
        "external_bridge_plan_file",
        HALA_LP_FOUNDATION_PACKET,
        HalaLpCommitment.INTERNAL_VALIDATION,
        hala_lp_external_bridge_plan(),
    )
    register(
        "first_usable_readiness_report_report",
        Path(HALA_LP_FIRST_USABLE_READINESS_REPORT_ASSET_PATH) / "report.json",
        "first_usable_readiness_report",
        "stage_readiness_report_file",
        HALA_LP_FOUNDATION_PACKET,
        HalaLpCommitment.INTERNAL_VALIDATION,
        hala_lp_first_usable_readiness_report(),
    )
    register(
        "workspace_routes_catalog",
        Path(HALA_LP_WORKSPACE_ROUTES_ASSET_PATH) / "catalog.json",
        "workspace_routes",
        "workspace_route_catalog_file",
        HALA_LP_FOUNDATION_PACKET,
        HalaLpCommitment.PUBLIC_MAINLINE,
        bundle.workspace_routes,
    )
    register(
        "asset_catalog_catalog",
        Path(HALA_LP_ASSET_CATALOG_PATH) / "catalog.json",
        "asset_catalog",
        "asset_catalog_file",
        HALA_LP_FOUNDATION_PACKET,
        HalaLpCommitment.PUBLIC_MAINLINE,
        bundle.asset_records,
    )
    register(
        "foundation_bundle_bundle",
        Path("foundation_bundle") / "bundle.json",
        "foundation_bundle",
        "foundation_bundle_file",
        HALA_LP_FOUNDATION_PACKET,
        HalaLpCommitment.PUBLIC_MAINLINE,
        bundle,
    )
    register(
        "workspace_entry_entry",
        Path(HALA_LP_WORKSPACE_ENTRY_ASSET_PATH) / "entry.json",
        "workspace_entry",
        "workspace_entry_file",
        HALA_LP_FOUNDATION_PACKET,
        HalaLpCommitment.PUBLIC_MAINLINE,
        bundle.workspace_entry,
    )
    if reference_case is not None:
        register(
            "formal_lp_model_object",
            Path(HALA_LP_MODEL_ASSET_PATH) / "object.json",
            "lp_model_object",
            "lp_model_object_file",
            reference_case.sample.model.packet,
            HalaLpCommitment.PUBLIC_MAINLINE,
            reference_case.sample.model,
        )
        register(
            "formal_constraint_matrix_archive",
            Path(HALA_LP_ARCHIVE_ASSET_PATH) / "archive.json",
            "constraint_matrix_archive",
            "constraint_matrix_archive_file",
            reference_case.sample.model.constraint_archive.packet,
            HalaLpCommitment.PUBLIC_MAINLINE,
            reference_case.sample.model.constraint_archive,
        )
        register(
            "formal_basis_record",
            Path(HALA_LP_BASIS_ASSET_PATH) / "record.json",
            "basis_record",
            "basis_record_file",
            reference_case.result.packet,
            HalaLpCommitment.PUBLIC_MAINLINE,
            reference_case.result.basis_record,
        )
        register(
            "formal_optimality_report",
            Path(HALA_LP_OPTIMALITY_ASSET_PATH) / "report.json",
            "optimality_report",
            "optimality_report_file",
            reference_case.result.packet,
            HalaLpCommitment.PUBLIC_MAINLINE,
            reference_case.result.optimality_report,
        )
        register(
            "formal_result_object_bundle",
            Path(HALA_LP_RESULT_ASSET_PATH) / "bundle.json",
            "result_object_bundle",
            "result_object_bundle_file",
            reference_case.result.packet,
            HalaLpCommitment.PUBLIC_MAINLINE,
            reference_case.result,
        )
        register(
            "formal_solve_log_cache_bundle",
            Path(HALA_LP_LOG_ASSET_PATH) / "bundle.json",
            "solve_log_cache_bundle",
            "solve_log_cache_bundle_file",
            reference_case.log_bundle.packet,
            HalaLpCommitment.PUBLIC_MAINLINE,
            reference_case.log_bundle,
        )

    for template_bundle in bundle.template_bundles:
        register(
            f"{template_bundle.template_id}_bundle",
            Path(template_bundle.asset_path) / "template_bundle.json",
            template_bundle.template_id,
            "template_bundle_file",
            template_bundle.packet,
            template_bundle.commitment,
            template_bundle,
        )

    for case in all_cases:
        sample = case.sample
        commitment = _hala_lp_sample_commitment(sample)
        register(
            f"{sample.name}_sample",
            Path(sample.asset_path) / "sample.json",
            sample.name,
            "regression_sample_file",
            sample.packet,
            commitment,
            sample,
        )
        register(
            f"{sample.name}_model",
            Path(sample.asset_path) / "model.json",
            "lp_model_object",
            "lp_model_object_file",
            sample.model.packet,
            commitment,
            sample.model,
        )
        register(
            f"{sample.name}_result",
            Path(sample.asset_path) / "result.json",
            "result_object_bundle",
            "result_object_bundle_file",
            case.result.packet,
            commitment,
            case.result,
        )
        register(
            f"{sample.name}_solve_log",
            Path(sample.asset_path) / "solve_log.json",
            "solve_log_cache_bundle",
            "solve_log_cache_bundle_file",
            case.log_bundle.packet,
            commitment,
            case.log_bundle,
        )
        register(
            f"{sample.name}_acceptance",
            Path(sample.asset_path) / "acceptance.json",
            "acceptance_result",
            "acceptance_result_file",
            sample.packet,
            commitment,
            case.acceptance,
        )
        register(
            f"{sample.name}_case_bundle",
            Path(case.asset_path) / "case_bundle.json",
            f"{sample.name}_acceptance_case_bundle",
            "acceptance_case_bundle_file",
            sample.packet,
            commitment,
            case,
        )

    return tuple(entries)


@lru_cache(maxsize=1)
def _hala_lp_frozen_asset_index() -> Dict[str, Tuple[HalaLpFrozenAssetFile, Any]]:
    return {entry.asset_name: (entry, asset) for entry, asset in _hala_lp_frozen_asset_entries()}


def _hala_lp_frozen_asset_relative_path_key(relative_path: str | Path) -> str:
    return _hala_lp_asset_relative_path_key(relative_path)


@lru_cache(maxsize=1)
def _hala_lp_frozen_asset_path_index() -> Dict[str, Tuple[HalaLpFrozenAssetFile, Any]]:
    return {
        _hala_lp_frozen_asset_relative_path_key(entry.relative_path): (entry, asset)
        for entry, asset in _hala_lp_frozen_asset_entries()
    }


@lru_cache(maxsize=1)
def _hala_lp_frozen_asset_logical_index() -> Dict[str, Tuple[Tuple[HalaLpFrozenAssetFile, Any], ...]]:
    index: Dict[str, list[Tuple[HalaLpFrozenAssetFile, Any]]] = {}
    for entry, asset in _hala_lp_frozen_asset_entries():
        index.setdefault(entry.logical_asset_id, []).append((entry, asset))
    return {logical_asset_id: tuple(records) for logical_asset_id, records in index.items()}


def _hala_lp_decode_frozen_asset_payload(entry: HalaLpFrozenAssetFile, payload: Any) -> Any:
    asset_kind = entry.asset_kind
    if asset_kind == "foundation_packet_file":
        return _foundation_packet_from_json(payload)
    if asset_kind == "formal_object_catalog_file":
        return tuple(_formal_object_from_json(item) for item in payload)
    if asset_kind == "object_semantic_contract_catalog_file":
        return tuple(_object_semantic_contract_from_json(item) for item in payload)
    if asset_kind == "workflow_contract_catalog_file":
        return tuple(_workflow_contract_from_json(item) for item in payload)
    if asset_kind == "acceptance_gate_catalog_file":
        return tuple(_acceptance_gate_from_json(item) for item in payload)
    if asset_kind == "acceptance_report_file":
        return _acceptance_report_from_json(payload)
    if asset_kind == "template_asset_catalog_file":
        return tuple(_template_asset_from_json(item) for item in payload)
    if asset_kind == "template_bundle_catalog_file":
        return tuple(_template_bundle_from_json(item) for item in payload)
    if asset_kind == "stage_deliverable_catalog_file":
        return tuple(_stage_deliverable_from_json(item) for item in payload)
    if asset_kind == "capability_promotion_catalog_file":
        return tuple(_promotion_rule_from_json(item) for item in payload)
    if asset_kind == "capability_contract_catalog_file":
        return tuple(_capability_contract_from_json(item) for item in payload)
    if asset_kind == "external_bridge_plan_file":
        return _external_bridge_plan_from_json(payload)
    if asset_kind == "stage_readiness_report_file":
        return _first_usable_readiness_report_from_json(payload)
    if asset_kind == "workspace_route_catalog_file":
        return tuple(_workspace_route_from_json(item) for item in payload)
    if asset_kind == "asset_catalog_file":
        return tuple(_asset_record_from_json(item) for item in payload)
    if asset_kind == "foundation_bundle_file":
        return _foundation_bundle_from_json(payload)
    if asset_kind == "workspace_entry_file":
        return _workspace_entry_from_json(payload)
    if asset_kind == "lp_model_object_file":
        return _model_object_from_json(payload)
    if asset_kind == "constraint_matrix_archive_file":
        return _constraint_matrix_archive_from_json(payload)
    if asset_kind == "basis_record_file":
        return _basis_record_from_json(payload)
    if asset_kind == "optimality_report_file":
        return _optimality_report_from_json(payload)
    if asset_kind == "result_object_bundle_file":
        return _result_object_bundle_from_json(payload)
    if asset_kind == "solve_log_cache_bundle_file":
        return _solve_log_bundle_from_json(payload)
    if asset_kind == "regression_sample_file":
        return _regression_sample_from_json(payload)
    if asset_kind == "acceptance_result_file":
        return _acceptance_result_from_json(payload)
    if asset_kind == "acceptance_case_bundle_file":
        return _acceptance_case_bundle_from_json(payload)
    if asset_kind == "template_bundle_file":
        return _template_bundle_from_json(payload)
    raise ValueError(f"unsupported LP frozen asset kind: {asset_kind}")


def _hala_lp_load_frozen_asset_entry(
    entry: HalaLpFrozenAssetFile,
    asset_root: str | Path | None = None,
) -> Any:
    raw_payload = _native_read_lp_frozen_asset_text(
        entry.relative_path,
        asset_root=asset_root,
    )
    if raw_payload is None:
        payload = hala_lp_read_json_asset(
            _hala_lp_checked_in_asset_path(entry.relative_path, asset_root=asset_root)
        )
    else:
        payload = json.loads(raw_payload)
    return _hala_lp_decode_frozen_asset_payload(entry, payload)


def _hala_lp_frozen_asset_record_for_relative_path(
    relative_path: str | Path,
) -> Optional[Tuple[HalaLpFrozenAssetFile, Any]]:
    resolved_key = _hala_lp_canonical_frozen_asset_relative_path(relative_path)
    return _hala_lp_frozen_asset_path_index().get(resolved_key)


def _hala_lp_frozen_asset_entry_for_relative_path(
    relative_path: str | Path,
) -> Optional[HalaLpFrozenAssetFile]:
    record = _hala_lp_frozen_asset_record_for_relative_path(relative_path)
    if record is None:
        return None
    return record[0]


def _hala_lp_frozen_asset_records_for_logical_id(
    logical_asset_id: str,
) -> Tuple[Tuple[HalaLpFrozenAssetFile, Any], ...]:
    return _hala_lp_frozen_asset_logical_index().get(logical_asset_id, ())


def hala_lp_load_formal_frozen_asset(
    name: str,
    asset_root: str | Path | None = None,
) -> Optional[Any]:
    entry = _hala_lp_frozen_asset_index().get(name)
    if entry is None:
        return None
    return _hala_lp_load_frozen_asset_entry(entry[0], asset_root=asset_root)


def hala_lp_load_formal_frozen_asset_by_relative_path(
    relative_path: str | Path,
    asset_root: str | Path | None = None,
) -> Optional[Any]:
    entry = _hala_lp_frozen_asset_entry_for_relative_path(relative_path)
    if entry is None:
        return None
    return _hala_lp_load_frozen_asset_entry(entry, asset_root=asset_root)


def hala_lp_load_formal_frozen_assets_by_logical_id(
    logical_asset_id: str,
    asset_root: str | Path | None = None,
) -> Tuple[Any, ...]:
    entries = _hala_lp_frozen_asset_records_for_logical_id(logical_asset_id)
    return tuple(
        _hala_lp_load_frozen_asset_entry(entry, asset_root=asset_root)
        for entry, _asset in entries
    )


def hala_lp_formal_frozen_assets() -> Tuple[HalaLpFrozenAssetFile, ...]:
    return tuple(entry for entry, _ in _hala_lp_frozen_asset_entries())


def hala_lp_formal_frozen_asset(name: str) -> Optional[HalaLpFrozenAssetFile]:
    entry = _hala_lp_frozen_asset_index().get(name)
    if entry is None:
        return None
    return entry[0]


def hala_lp_formal_frozen_asset_json(name: str) -> Optional[str]:
    entry = _hala_lp_frozen_asset_index().get(name)
    if entry is None:
        return None
    _, asset = entry
    return json.dumps(_plain_value(asset), ensure_ascii=False, indent=2, sort_keys=True)


def hala_lp_formal_frozen_asset_by_relative_path(
    relative_path: str | Path,
) -> Optional[HalaLpFrozenAssetFile]:
    record = _hala_lp_frozen_asset_record_for_relative_path(relative_path)
    if record is None:
        return None
    return record[0]


def hala_lp_formal_frozen_asset_json_by_relative_path(relative_path: str | Path) -> Optional[str]:
    record = _hala_lp_frozen_asset_record_for_relative_path(relative_path)
    if record is None:
        return None
    _, asset = record
    return json.dumps(_plain_value(asset), ensure_ascii=False, indent=2, sort_keys=True)


def hala_lp_formal_frozen_asset_jsons_by_logical_id(
    logical_asset_id: str,
) -> Tuple[str, ...]:
    entries = _hala_lp_frozen_asset_records_for_logical_id(logical_asset_id)
    return tuple(
        json.dumps(_plain_value(asset), ensure_ascii=False, indent=2, sort_keys=True)
        for _entry, asset in entries
    )


def hala_lp_formal_frozen_assets_by_logical_id(
    logical_asset_id: str,
) -> Tuple[HalaLpFrozenAssetFile, ...]:
    entries = _hala_lp_frozen_asset_records_for_logical_id(logical_asset_id)
    return tuple(entry for entry, _ in entries)


def hala_lp_frozen_asset_files() -> Tuple[HalaLpFrozenAssetFile, ...]:
    return hala_lp_formal_frozen_assets()


def hala_lp_frozen_asset_file(name: str) -> Optional[HalaLpFrozenAssetFile]:
    return hala_lp_formal_frozen_asset(name)


def hala_lp_load_frozen_asset(
    name: str,
    asset_root: str | Path | None = None,
) -> Optional[Any]:
    return hala_lp_load_formal_frozen_asset(name, asset_root=asset_root)


def hala_lp_frozen_asset_json(name: str) -> Optional[str]:
    return hala_lp_formal_frozen_asset_json(name)


def hala_lp_frozen_asset_by_relative_path(relative_path: str | Path) -> Optional[HalaLpFrozenAssetFile]:
    return hala_lp_formal_frozen_asset_by_relative_path(relative_path)


def hala_lp_load_frozen_asset_by_relative_path(
    relative_path: str | Path,
    asset_root: str | Path | None = None,
) -> Optional[Any]:
    return hala_lp_load_formal_frozen_asset_by_relative_path(relative_path, asset_root=asset_root)


def hala_lp_frozen_asset_json_by_relative_path(relative_path: str | Path) -> Optional[str]:
    return hala_lp_formal_frozen_asset_json_by_relative_path(relative_path)


def hala_lp_frozen_asset_jsons_by_logical_id(logical_asset_id: str) -> Tuple[str, ...]:
    return hala_lp_formal_frozen_asset_jsons_by_logical_id(logical_asset_id)


def hala_lp_frozen_assets_by_logical_id(logical_asset_id: str) -> Tuple[HalaLpFrozenAssetFile, ...]:
    return hala_lp_formal_frozen_assets_by_logical_id(logical_asset_id)


def hala_lp_load_frozen_assets_by_logical_id(
    logical_asset_id: str,
    asset_root: str | Path | None = None,
) -> Tuple[Any, ...]:
    return hala_lp_load_formal_frozen_assets_by_logical_id(
        logical_asset_id,
        asset_root=asset_root,
    )


def hala_lp_export_foundation_assets(path: str | Path) -> Tuple[Path, ...]:
    root = Path(path)
    bundle = _canonical_foundation_bundle(hala_lp_foundation_bundle())
    written: list[Path] = []
    seen: set[Path] = set()

    def write_asset(relative_path: str | Path, asset: Any) -> None:
        written_path = hala_lp_write_json_asset(root / relative_path, asset)
        if written_path not in seen:
            seen.add(written_path)
            written.append(written_path)

    write_asset("foundation_packet.json", bundle.foundation_packet)
    write_asset("formal_objects.json", bundle.formal_objects)
    write_asset("object_semantics.json", bundle.object_semantics)
    write_asset("workflow_contracts.json", bundle.workflow_contracts)
    write_asset("acceptance_gates.json", bundle.foundation_packet.acceptance_gates)
    write_asset("acceptance_report.json", bundle.acceptance_report)
    write_asset("template_assets.json", bundle.template_assets)
    write_asset("template_bundles.json", bundle.template_bundles)
    write_asset("stage_deliverables.json", bundle.stage_deliverables)
    write_asset("promotion_rules.json", bundle.promotion_rules)
    write_asset("capability_contracts.json", bundle.capability_contracts)
    write_asset("external_bridge_plan.json", hala_lp_external_bridge_plan())
    write_asset("first_usable_readiness_report.json", hala_lp_first_usable_readiness_report())
    write_asset("workspace_routes.json", bundle.workspace_routes)
    write_asset("workspace_entry.json", bundle.workspace_entry)
    write_asset("asset_catalog.json", bundle.asset_records)
    write_asset("foundation_bundle.json", bundle)

    write_asset(Path(HALA_LP_FOUNDATION_ASSET_PATH) / "packet.json", bundle.foundation_packet)
    write_asset(Path(HALA_LP_FORMAL_OBJECTS_ASSET_PATH) / "catalog.json", bundle.formal_objects)
    write_asset(
        Path(HALA_LP_OBJECT_SEMANTICS_ASSET_PATH) / "catalog.json",
        bundle.object_semantics,
    )
    write_asset(Path(HALA_LP_WORKFLOWS_ASSET_PATH) / "catalog.json", bundle.workflow_contracts)
    write_asset(
        Path(HALA_LP_ACCEPTANCE_GATES_ASSET_PATH) / "catalog.json",
        bundle.foundation_packet.acceptance_gates,
    )
    write_asset(
        Path(HALA_LP_ACCEPTANCE_REPORT_ASSET_PATH) / "report.json",
        bundle.acceptance_report,
    )
    write_asset(Path(HALA_LP_TEMPLATE_ASSET_PATH) / "catalog.json", bundle.template_assets)
    write_asset(Path(HALA_LP_TEMPLATE_BUNDLES_ASSET_PATH) / "catalog.json", bundle.template_bundles)
    write_asset(Path(HALA_LP_STAGE_DELIVERABLES_ASSET_PATH) / "catalog.json", bundle.stage_deliverables)
    write_asset(Path(HALA_LP_PROMOTION_RULES_ASSET_PATH) / "catalog.json", bundle.promotion_rules)
    write_asset(
        Path(HALA_LP_CAPABILITY_CONTRACTS_ASSET_PATH) / "catalog.json",
        bundle.capability_contracts,
    )
    write_asset(
        Path(HALA_LP_EXTERNAL_BRIDGE_PLAN_ASSET_PATH) / "plan.json",
        hala_lp_external_bridge_plan(),
    )
    write_asset(
        Path(HALA_LP_FIRST_USABLE_READINESS_REPORT_ASSET_PATH) / "report.json",
        hala_lp_first_usable_readiness_report(),
    )
    write_asset(Path(HALA_LP_WORKSPACE_ROUTES_ASSET_PATH) / "catalog.json", bundle.workspace_routes)
    write_asset(
        Path(HALA_LP_WORKSPACE_ENTRY_ASSET_PATH) / "entry.json",
        bundle.workspace_entry,
    )
    write_asset(Path(HALA_LP_ASSET_CATALOG_PATH) / "catalog.json", bundle.asset_records)
    write_asset(Path("foundation_bundle") / "bundle.json", bundle)

    for template_bundle in bundle.template_bundles:
        write_asset(Path(template_bundle.asset_path) / "template_bundle.json", template_bundle)

    for case in bundle.acceptance_cases:
        sample_roots = (
            Path(case.sample.name),
            Path(case.sample.asset_path),
        )
        acceptance_root = Path(case.asset_path)

        for sample_root in sample_roots:
            write_asset(sample_root / "sample.json", case.sample)
            write_asset(sample_root / "model.json", case.sample.model)
            write_asset(sample_root / "result.json", case.result)
            write_asset(sample_root / "solve_log.json", case.log_bundle)
            write_asset(sample_root / "acceptance.json", case.acceptance)

        write_asset(acceptance_root / "case_bundle.json", case)

    for entry, asset in _hala_lp_frozen_asset_entries():
        write_asset(entry.relative_path, asset)

    return tuple(written)


__all__ = [
    "HALA_LP_ACCEPTANCE_CASE_ASSET_ROOT",
    "HALA_LP_ACCEPTANCE_GATES_ASSET_PATH",
    "HALA_LP_ACCEPTANCE_REPORT_ASSET_PATH",
    "HALA_LP_ACCEPTANCE_REPORT_ID",
    "HALA_LP_ARCHIVE_ASSET_PATH",
    "HALA_LP_ASSET_CATALOG_PATH",
    "HALA_LP_BASIS_ASSET_PATH",
    "HALA_LP_CAPABILITY_CONTRACTS_ASSET_PATH",
    "HALA_LP_EXTERNAL_BRIDGE_PLAN_ASSET_PATH",
    "HALA_LP_FOUNDATION_ASSET_PATH",
    "HALA_LP_FOUNDATION_BUNDLE_ASSET_PATH",
    "HALA_LP_FOUNDATION_PACKET",
    "HALA_LP_FIRST_USABLE_READINESS_REPORT_ASSET_PATH",
    "HALA_LP_FORMAL_OBJECTS_ASSET_PATH",
    "HALA_LP_LOG_ASSET_PATH",
    "HALA_LP_LOG_PACKET",
    "HALA_LP_MODEL_ASSET_PATH",
    "HALA_LP_MODEL_PACKET",
    "HALA_LP_OBJECT_SEMANTICS_ASSET_PATH",
    "HALA_LP_OPTIMALITY_ASSET_PATH",
    "HALA_LP_PROMOTION_RULES_ASSET_PATH",
    "HALA_LP_RESULT_ASSET_PATH",
    "HALA_LP_RESULT_PACKET",
    "HALA_LP_SAMPLE_ASSET_ROOT",
    "HALA_LP_SAMPLE_PACKET",
    "HALA_LP_SCHEMA_VERSION",
    "HALA_LP_STAGE",
    "HALA_LP_STAGE_DELIVERABLES_ASSET_PATH",
    "HALA_LP_TEMPLATE_ASSET_PATH",
    "HALA_LP_TEMPLATE_BUNDLES_ASSET_PATH",
    "HALA_LP_VERSION_TAG",
    "HALA_LP_WORKFLOWS_ASSET_PATH",
    "HALA_LP_WORKSPACE_ENTRY_ID",
    "HALA_LP_WORKSPACE_ENTRY_ASSET_PATH",
    "HALA_LP_WORKSPACE_ROUTES_ASSET_PATH",
    "HalaLpAcceptanceCaseBundle",
    "HalaLpAcceptanceGate",
    "HalaLpAcceptanceGateResult",
    "HalaLpAcceptanceReport",
    "HalaLpAcceptanceResult",
    "HalaLpAcceptanceThresholds",
    "HalaLpAssetRecord",
    "HalaLpBasisRecord",
    "HalaLpCapabilityContract",
    "HalaLpCommitment",
    "HalaLpConstraintMatrixArchive",
    "HalaLpExternalBridgePlan",
    "HalaLpFormalObject",
    "HalaLpFirstUsableReadinessReport",
    "HalaLpFrozenAssetFile",
    "HalaLpFoundationBundle",
    "HalaLpFoundationPacket",
    "HalaLpGateDimension",
    "HalaLpModelObject",
    "HalaLpObjectSemanticContract",
    "HalaLpOptimalityReport",
    "HalaLpPromotionRule",
    "HalaLpRegressionSample",
    "HalaLpResultObjectBundle",
    "HalaLpSolveLogCacheBundle",
    "HalaLpSolveLogEntry",
    "HalaLpSolverProfile",
    "HalaLpStage",
    "HalaLpStageDeliverable",
    "HalaLpStopCriteria",
    "HalaLpTemplateAsset",
    "HalaLpTemplateBundle",
    "HalaLpWorkflowContract",
    "HalaLpWorkspaceEntry",
    "HalaLpWorkspaceRoute",
    "hala_lp_acceptance_case_bundles",
    "hala_lp_acceptance_evaluate",
    "hala_lp_acceptance_gates",
    "hala_lp_acceptance_report",
    "hala_lp_acceptance_thresholds_default",
    "hala_lp_asset_records",
    "hala_lp_capability_contracts",
    "hala_lp_constraint_matrix_archive_create",
    "hala_lp_constraint_matrix_archive_create_sparse",
    "hala_lp_export_foundation_assets",
    "hala_lp_external_bridge_plan",
    "hala_lp_formal_frozen_asset",
    "hala_lp_formal_frozen_asset_by_relative_path",
    "hala_lp_formal_frozen_asset_json",
    "hala_lp_formal_frozen_asset_json_by_relative_path",
    "hala_lp_formal_frozen_asset_jsons_by_logical_id",
    "hala_lp_formal_frozen_assets",
    "hala_lp_formal_frozen_assets_by_logical_id",
    "hala_lp_load_formal_frozen_asset",
    "hala_lp_load_formal_frozen_asset_by_relative_path",
    "hala_lp_load_formal_frozen_assets_by_logical_id",
    "hala_lp_frozen_asset_by_relative_path",
    "hala_lp_frozen_asset_file",
    "hala_lp_frozen_asset_files",
    "hala_lp_frozen_asset_json",
    "hala_lp_frozen_asset_json_by_relative_path",
    "hala_lp_frozen_asset_jsons_by_logical_id",
    "hala_lp_frozen_assets_by_logical_id",
    "hala_lp_load_frozen_asset",
    "hala_lp_load_frozen_asset_by_relative_path",
    "hala_lp_load_frozen_assets_by_logical_id",
    "hala_lp_first_usable_readiness_report",
    "hala_lp_formal_objects",
    "hala_lp_foundation_bundle",
    "hala_lp_foundation_packet",
    "hala_lp_model_object_create",
    "hala_lp_object_semantic_contracts",
    "hala_lp_checked_in_asset_root",
    "hala_lp_load_acceptance_case_bundle",
    "hala_lp_load_external_bridge_plan",
    "hala_lp_load_first_usable_readiness_report",
    "hala_lp_load_foundation_bundle",
    "hala_lp_load_foundation_packet",
    "hala_lp_load_regression_sample",
    "hala_lp_load_template_bundle",
    "hala_lp_read_lp_format",
    "hala_lp_read_mps",
    "hala_lp_read_json_asset",
    "hala_lp_replay_acceptance_case",
    "hala_lp_regression_samples",
    "hala_lp_promotion_rules",
    "hala_lp_run_workflow",
    "hala_lp_solver_profile_select",
    "hala_lp_sensitivity_obj",
    "hala_lp_sensitivity_rhs",
    "hala_lp_stage_deliverables",
    "hala_lp_stop_criteria_default",
    "hala_lp_template_assets",
    "hala_lp_template_bundles",
    "hala_lp_workflow_contracts",
    "hala_lp_workspace_entry",
    "hala_lp_workspace_routes",
    "hala_lp_write_lp_format",
    "hala_lp_write_mps",
    "hala_lp_write_json_asset",
]
