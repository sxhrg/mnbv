"""Foundation-frozen weak-form and variational contracts for the HaLa FEM surface."""

from __future__ import annotations

import collections.abc as cabc
import json
import math
import types
from dataclasses import dataclass, fields, is_dataclass
from enum import Enum
from functools import lru_cache
from pathlib import Path
from typing import Any, Dict, Mapping, Optional, Sequence, Tuple, Union, get_args, get_origin, get_type_hints

import numpy as np

from hala._paths import hala_resource_root
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from hala.fem.assembly import (
    FEMesh,
    DirichletBC as AssemblyDirichletBC,
    apply_dirichlet_elimination,
    assemble_load_vector,
    assemble_stiffness,
    solve_static,
)
from hala.fem.elements import d_matrix_plane_stress, get_element
from hala.numeric._surface import PythonSurfaceBackendPacket, python_surface_backend_packet


HALA_FEM_VARIATIONAL_SCHEMA_VERSION = 1
HALA_FEM_VARIATIONAL_VERSION_TAG = "hala.fem.variational.v1"
HALA_FEM_FOUNDATION_PACKET = "P1-FEM-VARIATIONAL-001"
HALA_FEM_FOUNDATION_VERSION_SEMANTICS = "hala.fem.variational.foundation.v1"
HALA_FEM_FOUNDATION_MANIFEST_ASSET = "variational_foundation_freeze.json"
HALA_FEM_TASK_SHEET_ASSET = "variational_task_sheet.jsonl"
HALA_FEM_WORKSPACE_ENTRY_ASSET = "variational_workspace_entry.json"
HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET = "desktop_shell.workspace/variational_workspace_entry"
HALA_FEM_DIAGNOSTIC_CONTRACT_ASSET = "variational_diagnostic_contract.json"
HALA_FEM_PERFORMANCE_BASELINE_ASSET = "variational_performance_baseline.json"
HALA_FEM_PUBLIC_WORKFLOW_GUIDE_ASSET = "variational_public_workflow_guide.json"
HALA_FEM_REFERENCE_WORKFLOW_GUIDE_ASSET = "variational_reference_workflow_guide.json"
HALA_FEM_HARDWARE_PROMOTION_PLAN_ASSET = "variational_hardware_promotion_plan.json"
HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_ASSET = "variational_external_bridge_exit_plan.json"
HALA_FEM_FIRST_USABLE_READINESS_ASSET = "variational_first_usable_readiness.json"

HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET = f"rsrc/hala-fem/assets/{HALA_FEM_FOUNDATION_MANIFEST_ASSET}"
HALA_FEM_TASK_SHEET_FILE_ASSET = f"rsrc/hala-fem/assets/{HALA_FEM_TASK_SHEET_ASSET}"
HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET = f"rsrc/hala-fem/workspace_entry/{HALA_FEM_WORKSPACE_ENTRY_ASSET}"
HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET = (
    f"rsrc/hala-fem/assets/{HALA_FEM_DIAGNOSTIC_CONTRACT_ASSET}"
)
HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET = (
    f"rsrc/hala-fem/assets/{HALA_FEM_PERFORMANCE_BASELINE_ASSET}"
)
HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET = (
    f"rsrc/hala-fem/assets/{HALA_FEM_PUBLIC_WORKFLOW_GUIDE_ASSET}"
)
HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET = (
    f"rsrc/hala-fem/assets/{HALA_FEM_REFERENCE_WORKFLOW_GUIDE_ASSET}"
)
HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET = (
    f"rsrc/hala-fem/assets/{HALA_FEM_HARDWARE_PROMOTION_PLAN_ASSET}"
)
HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET = (
    f"rsrc/hala-fem/assets/{HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_ASSET}"
)
HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET = (
    f"rsrc/hala-fem/assets/{HALA_FEM_FIRST_USABLE_READINESS_ASSET}"
)

_FEM_RESULT_OBJECT_PACK_ROOT = "pde_fem_result_object_pack/result_object_pack"
_FEM_ASSEMBLY_SOLVE_CACHE_PACK_ROOT = "assembly_and_solver_cache_pack/assembly_solve_cache_pack"
_FEM_REGRESSION_SAMPLE_PACK_ROOT = "multiphysics_regression_sample_pack/variational_sample_pack"
_FEM_FORMAL_FILE_ASSETS = {
    "foundation_manifest": Path("assets") / HALA_FEM_FOUNDATION_MANIFEST_ASSET,
    "task_sheet": Path("assets") / HALA_FEM_TASK_SHEET_ASSET,
    "workspace_entry": Path("workspace_entry") / HALA_FEM_WORKSPACE_ENTRY_ASSET,
    "diagnostic_contract": Path("assets") / HALA_FEM_DIAGNOSTIC_CONTRACT_ASSET,
    "performance_baseline": Path("assets") / HALA_FEM_PERFORMANCE_BASELINE_ASSET,
    "public_workflow_guide": Path("assets") / HALA_FEM_PUBLIC_WORKFLOW_GUIDE_ASSET,
    "reference_workflow_guide": Path("assets") / HALA_FEM_REFERENCE_WORKFLOW_GUIDE_ASSET,
    "hardware_promotion_plan": Path("assets") / HALA_FEM_HARDWARE_PROMOTION_PLAN_ASSET,
    "external_bridge_exit_plan": Path("assets") / HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_ASSET,
    "first_usable_readiness_report": Path("assets") / HALA_FEM_FIRST_USABLE_READINESS_ASSET,
}

_FEM_PUBLIC_OPERATIONS = (
    "capability_contract",
    "weak_form_object",
    "variational_formulation_archive",
    "constraint_record",
    "interpretation_report",
    "task_sheet",
    "result_object_pack",
    "assembly_solve_cache_pack",
    "regression_sample_pack",
    "acceptance_report",
    "workspace_entry",
)

_FEM_PUBLIC_CAPABILITIES = (
    "formal_weak_form_object",
    "formal_variational_formulation_archive",
    "formal_constraint_record",
    "formal_interpretation_report",
    "formal_variational_task_sheet",
    "formal_asset_pack_contracts",
    "foundation_acceptance_report",
    "foundation_stage_deliverables",
    "formal_variational_workspace_entry",
    "workflow_pde_modeling_and_weak_boundary_confirmation",
    "workflow_geometry_mesh_and_material_asset_loading",
    "workflow_discretization_strategy_and_solver_configuration",
    "public_teaching_example_template",
    "public_research_reproduction_template",
    "stable_json_asset_import_export",
)

_FEM_INTERNAL_VALIDATION_CAPABILITIES = (
    "comsol_workflow_migration_reference",
    "ansys_mechanical_capability_threshold",
    "fenicsx_result_interpretation_threshold",
    "avx2_element_integration_batch_evaluation",
    "avx512_assembly_and_sparse_solver_evaluation",
    "cuda_element_integration_and_postprocess_evaluation",
    "external_bridge_exit_plan",
)

_FEM_RUNTIME_ALIGNMENT = (
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
)

_FEM_INTEGRATION_TARGETS = (
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space",
)

_FEM_REFERENCE_PROFILES = (
    "comsol_multiphysics_workflow_reference",
    "ansys_mechanical_capability_threshold",
    "fenicsx_result_interpretation_threshold",
)

_FEM_HARDWARE_EVALUATION_LANES = (
    "python_dense_reference",
    "avx2_element_integration_batch",
    "avx512_assembly_sparse_batch",
    "cuda_element_integration_postprocess",
)

_FEM_REQUIRED_PUBLIC_WORKFLOW_IDS = (
    "pde_modeling_and_weak_boundary_confirmation",
    "geometry_mesh_and_material_asset_loading",
    "discretization_strategy_and_solver_configuration",
)

_FEM_ALLOWED_BOUNDARY_CHANNELS = (
    "dirichlet",
    "neumann",
    "robin",
    "default_natural",
)

_FEM_REQUIRED_INTERPRETATION_METRIC_IDS = (
    "formal_object_coverage_ratio",
    "workflow_coverage_ratio",
    "solver_residual_ratio",
    "reference_error_ratio",
    "condition_estimate",
    "peak_storage_bytes_per_dof",
)

_FEM_EXTERNAL_BRIDGE_POLICY = {
    "fenics_bridge_scope": "internal_validation_only",
    "fenics_bridge_replacement_plan": "replace_with_self_developed_weak_form_entry_before_first_usable_stage",
    "fenics_bridge_exit_condition": "all_public_workflows_run_through_hala_fem_foundation_objects_and_native_or_python_reference_paths",
    "comsol_bridge_scope": "acceptance_and_migration_reference_only",
    "ansys_mechanical_scope": "capability_threshold_only",
    "fenicsx_scope": "template_and_result_interpretation_reference_only",
}

_FEM_METRIC_RULES = {
    "formal_object_coverage_ratio": (">=", 1.0),
    "workflow_coverage_ratio": (">=", 1.0),
    "public_task_sheet_ratio": (">=", 1.0),
    "public_acceptance_case_pass_ratio": (">=", 1.0),
    "solver_residual_ratio": ("<=", 1.0e-9),
    "reference_error_ratio": ("<=", 1.0e-10),
    "condition_estimate": ("<=", 1.0e10),
    "peak_storage_bytes_per_dof": ("<=", 32768.0),
}


class FemStage(str, Enum):
    FOUNDATION_FREEZE = "foundation_freeze"
    FIRST_USABLE = "first_usable_capability"
    CROSS_MODULE = "cross_module_coordination"
    PERFORMANCE_CLOSURE = "performance_closure"


class FemCommitmentLevel(str, Enum):
    PUBLIC_MAINLINE = "public_mainline"
    INTERNAL_VALIDATION = "internal_validation"


class FemPromotionOutcome(str, Enum):
    PROMOTE_PUBLIC_MAINLINE = "promote_public_mainline"
    KEEP_INTERNAL_VALIDATION = "keep_internal_validation"
    RETIRE_AND_REPLACE = "retire_and_replace"


class FemGateDimension(str, Enum):
    FUNCTIONAL_COMPLETENESS = "functional_completeness"
    NUMERICAL_STABILITY = "numerical_stability"
    PERFORMANCE_CEILING = "performance_ceiling"


class FemConstraintKind(str, Enum):
    DIRICHLET = "dirichlet"
    NEUMANN = "neumann"
    ROBIN = "robin"
    DEFAULT_NATURAL = "default_natural"


class FemWeakSide(str, Enum):
    LHS = "lhs"
    RHS = "rhs"


class FemWeakLinearity(str, Enum):
    LINEAR = "linear"
    AFFINE = "affine"
    NONLINEAR = "nonlinear"


_FEM_RUNTIME_DIAGNOSTIC_TAG = "shared_runtime_error_model"
_FEM_WEAK_BOUNDARY_DIAGNOSTIC_TAG = "weak_boundary_confirmation"
_FEM_CONSTRAINT_KIND_BOUNDARY_CHANNEL = {
    FemConstraintKind.DIRICHLET: "dirichlet",
    FemConstraintKind.NEUMANN: "neumann",
    FemConstraintKind.ROBIN: "robin",
    FemConstraintKind.DEFAULT_NATURAL: "default_natural",
}


def _plain_value(value: Any) -> Any:
    if isinstance(value, Enum):
        return value.value
    if isinstance(value, np.ndarray):
        return value.tolist()
    if isinstance(value, (np.floating, np.integer)):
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


def _dataclass_to_dict(value: Any) -> Dict[str, Any]:
    return {field.name: _plain_value(getattr(value, field.name)) for field in fields(value)}


def _diagnostic_key(record: DiagnosticRecord) -> Tuple[Any, ...]:
    return (
        record.code,
        record.severity.value,
        record.message,
        json.dumps(_plain_value(record.context), sort_keys=True, ensure_ascii=False),
    )


def _relative_error(observed: np.ndarray, reference: np.ndarray) -> float:
    delta = np.asarray(observed, dtype=np.float64) - np.asarray(reference, dtype=np.float64)
    delta_norm = float(np.linalg.norm(delta.ravel()))
    reference_norm = float(np.linalg.norm(np.asarray(reference, dtype=np.float64).ravel()))
    if reference_norm == 0.0:
        return delta_norm
    return delta_norm / reference_norm


def _matrix_condition_estimate(matrix: np.ndarray) -> float:
    if matrix.size == 0:
        return 1.0
    try:
        return float(np.linalg.cond(matrix))
    except np.linalg.LinAlgError:
        return float("inf")


def _dense_peak_storage_bytes(*arrays: np.ndarray) -> int:
    total = 0
    for array in arrays:
        if isinstance(array, np.ndarray):
            total += int(array.nbytes)
    return total


def _nnz_estimate(matrix: np.ndarray, tol: float = 0.0) -> int:
    array = np.asarray(matrix, dtype=np.float64)
    return int(np.count_nonzero(np.abs(array) > tol))


def _preview_rows(values: np.ndarray, *, max_rows: int = 4) -> Tuple[Tuple[float, ...], ...]:
    array = np.asarray(values, dtype=np.float64)
    if array.ndim == 1:
        array = array.reshape((-1, 1))
    rows = min(int(array.shape[0]), max_rows)
    return tuple(tuple(float(item) for item in array[row].tolist()) for row in range(rows))


def _metric_score(metric_id: str, value: float) -> float:
    comparator, threshold = _FEM_METRIC_RULES[metric_id]
    if comparator == ">=":
        if threshold <= 0.0:
            return 1.0
        return max(0.0, min(1.0, value / threshold))
    if value <= threshold:
        return 1.0
    if value <= 0.0:
        return 1.0
    return max(0.0, min(1.0, threshold / value))


def _metric_passes(metric_id: str, value: float) -> bool:
    comparator, threshold = _FEM_METRIC_RULES[metric_id]
    if comparator == ">=":
        return bool(value >= threshold)
    return bool(value <= threshold)


def _diagnostic_for_metric(metric_id: str, value: float) -> Optional[DiagnosticRecord]:
    if _metric_passes(metric_id, value):
        return None
    comparator, threshold = _FEM_METRIC_RULES[metric_id]
    return DiagnosticRecord(
        code=f"HALA_FEM_{metric_id.upper()}_GATE_MISS",
        severity=DiagnosticSeverity.WARNING,
        message=f"{metric_id} failed the foundation-freeze gate",
        context={
            "metric_id": metric_id,
            "value": float(value),
            "comparator": comparator,
            "threshold": float(threshold),
        },
    )


def _find_by_attr(values: Sequence[Any], attribute: str, target: str) -> Optional[Any]:
    for value in values:
        if getattr(value, attribute) == target:
            return value
    return None


def _merge_diagnostics(*groups: Sequence[DiagnosticRecord]) -> Tuple[DiagnosticRecord, ...]:
    merged = []
    seen = set()
    for group in groups:
        for record in group:
            key = _diagnostic_key(record)
            if key in seen:
                continue
            merged.append(record)
            seen.add(key)
    return tuple(merged)


def _ordered_unique_strings(values: Sequence[str]) -> Tuple[str, ...]:
    ordered: list[str] = []
    seen: set[str] = set()
    for value in values:
        text = str(value).strip()
        if not text or text in seen:
            continue
        seen.add(text)
        ordered.append(text)
    return tuple(ordered)


def _normalize_string_collection(
    values: Sequence[str],
    *,
    field_name: str,
    allow_empty: bool = False,
) -> Tuple[str, ...]:
    normalized = _ordered_unique_strings(tuple(str(item) for item in values))
    if not allow_empty and not normalized:
        raise ValueError(f"{field_name} must contain at least one non-empty value")
    return normalized


def _validate_identifier(value: str, *, field_name: str, prefix: str) -> str:
    text = str(value).strip()
    if not text:
        raise ValueError(f"{field_name} must be non-empty")
    if not text.startswith(prefix):
        raise ValueError(f"{field_name} must start with {prefix!r}")
    return text


def _validate_public_workflow_ids(
    workflow_ids: Sequence[str],
    *,
    require_full_coverage: bool,
) -> Tuple[str, ...]:
    normalized = _normalize_string_collection(workflow_ids, field_name="workflow_ids")
    unknown = tuple(item for item in normalized if item not in _FEM_REQUIRED_PUBLIC_WORKFLOW_IDS)
    if unknown:
        raise ValueError(
            "workflow_ids contains unknown foundation-freeze lanes: "
            + ", ".join(unknown)
        )
    if require_full_coverage:
        missing = tuple(
            workflow_id
            for workflow_id in _FEM_REQUIRED_PUBLIC_WORKFLOW_IDS
            if workflow_id not in normalized
        )
        if missing:
            raise ValueError(
                "public weak-form foundation objects must cover all mainline workflow lanes: "
                + ", ".join(missing)
            )
    return normalized


def _validate_boundary_channels(boundary_channels: Sequence[str]) -> Tuple[str, ...]:
    normalized = _normalize_string_collection(
        boundary_channels,
        field_name="boundary_channels",
    )
    unknown = tuple(item for item in normalized if item not in _FEM_ALLOWED_BOUNDARY_CHANNELS)
    if unknown:
        raise ValueError(
            "boundary_channels contains unknown weak-form boundary kinds: "
            + ", ".join(unknown)
        )
    return normalized


def _validate_diagnostic_tags(
    diagnostic_tags: Sequence[str],
    *,
    field_name: str,
    require_runtime_alignment: bool,
) -> Tuple[str, ...]:
    normalized = _normalize_string_collection(
        diagnostic_tags,
        field_name=field_name,
        allow_empty=not require_runtime_alignment,
    )
    if require_runtime_alignment and "shared_runtime_error_model" not in normalized:
        raise ValueError(
            f"{field_name} must include 'shared_runtime_error_model' during foundation freeze"
        )
    return normalized


def _validate_term_sequence(
    term_sequence: Sequence[FemWeakFormTerm],
    *,
    unknown_fields: Sequence[str],
    test_fields: Sequence[str],
    coefficient_fields: Sequence[str],
    require_runtime_alignment: bool,
) -> Tuple[FemWeakFormTerm, ...]:
    normalized_terms = tuple(term_sequence)
    if not normalized_terms:
        raise ValueError("term_sequence must contain at least one weak-form term")

    allowed_fields = set(_ordered_unique_strings(tuple(unknown_fields) + tuple(test_fields)))
    allowed_coefficients = set(_ordered_unique_strings(tuple(coefficient_fields)))
    seen_term_ids: set[str] = set()

    for index, term in enumerate(normalized_terms):
        if not isinstance(term, FemWeakFormTerm):
            raise TypeError(
                f"term_sequence[{index}] must be a FemWeakFormTerm instance, got {type(term)!r}"
            )
        term_id = _validate_identifier(
            term.term_id,
            field_name=f"term_sequence[{index}].term_id",
            prefix="",
        )
        if term_id in seen_term_ids:
            raise ValueError(f"term_sequence contains duplicate term_id {term_id!r}")
        seen_term_ids.add(term_id)
        if not str(term.operator).strip():
            raise ValueError(f"term_sequence[{index}].operator must be non-empty")
        field_refs = _normalize_string_collection(
            term.field_refs,
            field_name=f"term_sequence[{index}].field_refs",
        )
        unknown_field_refs = tuple(item for item in field_refs if item not in allowed_fields)
        if unknown_field_refs:
            raise ValueError(
                f"term_sequence[{index}].field_refs references unknown fields: "
                + ", ".join(unknown_field_refs)
            )
        coefficient_refs = _normalize_string_collection(
            term.coefficient_refs,
            field_name=f"term_sequence[{index}].coefficient_refs",
            allow_empty=True,
        )
        unknown_coefficients = tuple(
            item for item in coefficient_refs if item not in allowed_coefficients
        )
        if unknown_coefficients:
            raise ValueError(
                f"term_sequence[{index}].coefficient_refs references unknown coefficients: "
                + ", ".join(unknown_coefficients)
            )
        if not str(term.region_tag).strip():
            raise ValueError(f"term_sequence[{index}].region_tag must be non-empty")
        _validate_diagnostic_tags(
            term.diagnostic_tags,
            field_name=f"term_sequence[{index}].diagnostic_tags",
            require_runtime_alignment=require_runtime_alignment,
        )

    return normalized_terms


def _validate_non_negative_metric(metric_id: str, value: float) -> float:
    numeric = float(value)
    if not math.isfinite(numeric):
        raise ValueError(f"metrics[{metric_id!r}] must be finite")
    if numeric < 0.0:
        raise ValueError(f"metrics[{metric_id!r}] must be non-negative")
    if metric_id in ("formal_object_coverage_ratio", "workflow_coverage_ratio") and numeric > 1.0:
        raise ValueError(f"metrics[{metric_id!r}] must not exceed 1.0")
    return numeric


@dataclass(frozen=True)
class FemWeakFormTerm:
    term_id: str
    operator: str
    side: FemWeakSide
    coefficient_refs: Tuple[str, ...]
    field_refs: Tuple[str, ...]
    region_tag: str
    linearity: FemWeakLinearity
    diagnostic_tags: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemWeakFormObject:
    object_id: str
    display_name: str
    pde_family: str
    domain_dim: int
    unknown_fields: Tuple[str, ...]
    test_fields: Tuple[str, ...]
    coefficient_fields: Tuple[str, ...]
    term_sequence: Tuple[FemWeakFormTerm, ...]
    boundary_channels: Tuple[str, ...]
    workflow_ids: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    commitment: FemCommitmentLevel
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FEM_VARIATIONAL_SCHEMA_VERSION
    version_tag: str = HALA_FEM_VARIATIONAL_VERSION_TAG
    asset_path: str = "pde_fem_result_object_pack/weak_form_object"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemVariationalFormulationArchive:
    archive_id: str
    weak_form_id: str
    formulation_kind: str
    pde_model_ref: str
    mesh_asset_ref: str
    material_asset_ref: str
    discretization_ref: str
    solver_config_ref: str
    assembly_route: str
    hardware_evaluation_lanes: Tuple[str, ...]
    reference_profiles: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FEM_VARIATIONAL_SCHEMA_VERSION
    version_tag: str = HALA_FEM_VARIATIONAL_VERSION_TAG
    asset_path: str = "assembly_and_solver_cache_pack/variational_formulation_archive"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemConstraintRecord:
    record_id: str
    weak_form_id: str
    constraint_kind: FemConstraintKind
    boundary_scope: str
    target_field: str
    component: int
    enforcement: str
    value_expression: str
    reference_values: Tuple[float, ...]
    workflow_id: str
    diagnostic_tags: Tuple[str, ...]
    commitment: FemCommitmentLevel
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FEM_VARIATIONAL_SCHEMA_VERSION
    version_tag: str = HALA_FEM_VARIATIONAL_VERSION_TAG
    asset_path: str = "pde_fem_result_object_pack/constraint_record"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemInterpretationReport:
    report_id: str
    weak_form_id: str
    archive_id: str
    sample_id: str
    summary_tags: Tuple[str, ...]
    metrics: Mapping[str, float]
    thresholds: Mapping[str, float]
    functional_completeness_score: float
    numerical_stability_score: float
    performance_headroom_score: float
    accepted: bool
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FEM_VARIATIONAL_SCHEMA_VERSION
    version_tag: str = HALA_FEM_VARIATIONAL_VERSION_TAG
    asset_path: str = "pde_fem_result_object_pack/interpretation_report"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemFormalObject:
    object_id: str
    display_name: str
    asset_path: str
    commitment: FemCommitmentLevel
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    schema_version: int = HALA_FEM_VARIATIONAL_SCHEMA_VERSION
    version_tag: str = HALA_FEM_VARIATIONAL_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemWorkflowContract:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    commitment: FemCommitmentLevel

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemAcceptanceGate:
    gate_id: str
    dimension: FemGateDimension
    metric_id: str
    comparator: str
    threshold: float
    unit: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemTemplateAsset:
    template_id: str
    scenario: str
    workflow_id: str
    asset_path: str
    commitment: FemCommitmentLevel
    reference_profile: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemFormalAssetPack:
    pack_id: str
    asset_root: str
    contained_assets: Tuple[str, ...]
    reuse_workflows: Tuple[str, ...]
    commitment: FemCommitmentLevel

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemSharedFoundationReusePoint:
    reuse_id: str
    foundation_owner: str
    foundation_asset: str
    reuse_kind: str
    purpose: str
    required_objects: Tuple[str, ...]
    workflow_lanes: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    commitment: FemCommitmentLevel
    schema_version: int = HALA_FEM_VARIATIONAL_SCHEMA_VERSION
    version_tag: str = HALA_FEM_VARIATIONAL_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemStageDeliverable:
    deliverable_id: str
    category: str
    asset_path: str
    stage: FemStage
    commitment: FemCommitmentLevel
    audience: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemExternalBridge:
    bridge_id: str
    upstream: str
    scope: str
    commitment: FemCommitmentLevel
    replacement_plan: str
    exit_condition: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemCapabilityPromotionRule:
    capability_id: str
    current_commitment: FemCommitmentLevel
    target_stage: FemStage
    target_outcome: FemPromotionOutcome
    condition: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemCapabilityContract:
    capability_id: str
    display_name: str
    commitment: FemCommitmentLevel
    stage: FemStage
    public_entry: bool
    workflow_lanes: Tuple[str, ...]
    required_objects: Tuple[str, ...]
    evidence_assets: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    promotion_rule_ref: str
    scope_summary: str
    schema_version: int = HALA_FEM_VARIATIONAL_SCHEMA_VERSION
    version_tag: str = HALA_FEM_VARIATIONAL_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemTaskSheetEntry:
    task_id: str
    title: str
    scenario: str
    primary_role: str
    workflow_lanes: Tuple[str, ...]
    required_outputs: Tuple[str, ...]
    asset_paths: Tuple[str, ...]
    acceptance_case_ids: Tuple[str, ...]
    commitment: FemCommitmentLevel
    reference_profile: str
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FEM_VARIATIONAL_SCHEMA_VERSION
    version_tag: str = HALA_FEM_VARIATIONAL_VERSION_TAG
    asset_path: str = HALA_FEM_TASK_SHEET_FILE_ASSET

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemAcceptanceCase:
    case_id: str
    stage: FemStage
    scenario: str
    workflow_lanes: Tuple[str, ...]
    sample_id: str
    required_objects: Tuple[str, ...]
    thresholds: Mapping[str, float]
    public: bool
    reference_profile: str
    result_asset_path: str
    cache_asset_path: str
    schema_version: int = HALA_FEM_VARIATIONAL_SCHEMA_VERSION
    version_tag: str = HALA_FEM_VARIATIONAL_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemGateEvaluation:
    gate_id: str
    dimension: FemGateDimension
    metric_id: str
    comparator: str
    threshold: float
    observed: float
    passed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemAcceptanceEvaluation:
    case: FemAcceptanceCase
    sample_pack: "FemRegressionSamplePack"
    missing_objects: Tuple[str, ...]
    metrics: Mapping[str, float]
    passed: bool
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemAcceptanceReport:
    report_id: str
    evaluations: Tuple[FemAcceptanceEvaluation, ...]
    gate_evaluations: Tuple[FemGateEvaluation, ...]
    metrics: Mapping[str, float]
    diagnostics: Tuple[DiagnosticRecord, ...]
    passed: bool
    schema_version: int = HALA_FEM_VARIATIONAL_SCHEMA_VERSION
    version_tag: str = HALA_FEM_VARIATIONAL_VERSION_TAG
    asset_path: str = "multiphysics_regression_sample_pack/acceptance_report"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemResultObjectPack:
    pack_id: str
    sample_id: str
    primary_result_name: str
    result_shape: Tuple[int, ...]
    result_preview: Tuple[Tuple[float, ...], ...]
    weak_form_object: FemWeakFormObject
    formulation_archive: FemVariationalFormulationArchive
    constraint_records: Tuple[FemConstraintRecord, ...]
    interpretation_report: FemInterpretationReport
    workspace_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FEM_VARIATIONAL_SCHEMA_VERSION
    version_tag: str = HALA_FEM_VARIATIONAL_VERSION_TAG
    asset_path: str = "pde_fem_result_object_pack/result_object_pack"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemWeakBoundaryConfirmation:
    result_object_pack: FemResultObjectPack
    weak_form_object: FemWeakFormObject
    constraint_records: Tuple[FemConstraintRecord, ...]
    constraint_channels_declared: bool
    constraint_fields_resolve: bool
    constraint_workflows_resolve: bool
    constraint_weak_form_ids_match: bool
    runtime_diagnostic_reuse: bool
    weak_boundary_diagnostic_reuse: bool
    passed: bool
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemResultObjectPackSemantics:
    result_object_pack: FemResultObjectPack
    formal_object_count: int
    expected_formal_object_count: int
    formal_object_coverage_ratio: float
    version_semantics_frozen: bool
    asset_paths_frozen: bool
    weak_form_archive_linked: bool
    constraints_linked: bool
    interpretation_report_linked: bool
    workspace_targets_declared: bool
    runtime_diagnostic_reuse: bool
    weak_boundary_diagnostic_reuse: bool
    interpretation_metrics_frozen: bool
    interpretation_thresholds_pass: bool
    public_commitment_frozen: bool
    passed: bool
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemAssemblySolveCachePack:
    pack_id: str
    sample_id: str
    assembly_route: str
    hardware_lane: str
    solver_name: str
    matrix_shape: Tuple[int, int]
    rhs_shape: Tuple[int, ...]
    total_dof: int
    free_dof: int
    nnz_estimate: int
    estimated_peak_storage_bytes: int
    solver_residual_ratio: float
    reference_error_ratio: float
    condition_estimate: float
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FEM_VARIATIONAL_SCHEMA_VERSION
    version_tag: str = HALA_FEM_VARIATIONAL_VERSION_TAG
    asset_path: str = "assembly_and_solver_cache_pack/assembly_solve_cache_pack"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemVariationalExecutionSnapshot:
    weak_form_object: FemWeakFormObject
    formulation_archive: FemVariationalFormulationArchive
    constraint_records: Tuple[FemConstraintRecord, ...]
    mesh: FEMesh
    primary_result_name: str
    result_values: np.ndarray
    reference_values: np.ndarray
    stiffness: np.ndarray
    load: np.ndarray
    free_dofs: Tuple[int, ...]
    assembly_route: str
    hardware_lane: str
    solver_name: str
    residual_ratio: float
    reference_error_ratio: float
    condition_estimate: float
    estimated_peak_storage_bytes: int
    nnz_estimate: int
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemRegressionSamplePack:
    pack_id: str
    sample_id: str
    scenario: str
    workflow_id: str
    reference_profile: str
    public: bool
    result_object_pack: FemResultObjectPack
    cache_pack: FemAssemblySolveCachePack
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FEM_VARIATIONAL_SCHEMA_VERSION
    version_tag: str = HALA_FEM_VARIATIONAL_VERSION_TAG
    asset_path: str = "multiphysics_regression_sample_pack/variational_sample_pack"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemFoundationPacket:
    packet: str
    stage: FemStage
    surface_packet: PythonSurfaceBackendPacket
    version_semantics: str
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    capability_contracts: Tuple[FemCapabilityContract, ...]
    formal_objects: Tuple[FemFormalObject, ...]
    formal_asset_packs: Tuple[FemFormalAssetPack, ...]
    workflows: Tuple[FemWorkflowContract, ...]
    acceptance_gates: Tuple[FemAcceptanceGate, ...]
    task_sheet: Tuple[FemTaskSheetEntry, ...]
    acceptance_cases: Tuple[FemAcceptanceCase, ...]
    template_assets: Tuple[FemTemplateAsset, ...]
    stage_deliverables: Tuple[FemStageDeliverable, ...]
    external_bridges: Tuple[FemExternalBridge, ...]
    capability_promotion_rules: Tuple[FemCapabilityPromotionRule, ...]
    shared_foundation_reuse_points: Tuple[FemSharedFoundationReusePoint, ...]
    runtime_alignment: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    reference_profiles: Tuple[str, ...]
    hardware_evaluation_lanes: Tuple[str, ...]
    external_bridge_policy: Mapping[str, str]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemWorkspaceEntry:
    entry_id: str
    foundation_packet: FemFoundationPacket
    regression_samples: Tuple[FemRegressionSamplePack, ...]
    acceptance_report: FemAcceptanceReport
    integration_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FEM_VARIATIONAL_SCHEMA_VERSION
    version_tag: str = HALA_FEM_VARIATIONAL_VERSION_TAG
    asset_path: str = HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemFoundationStageBundle:
    bundle_id: str
    stage: FemStage
    foundation_packet: FemFoundationPacket
    stage_deliverables: Tuple[FemStageDeliverable, ...]
    foundation_documents: Tuple[FemFoundationDocument, ...]
    task_sheet: Tuple[FemTaskSheetEntry, ...]
    regression_samples: Tuple[FemRegressionSamplePack, ...]
    result_object_packs: Tuple[FemResultObjectPack, ...]
    assembly_solve_cache_packs: Tuple[FemAssemblySolveCachePack, ...]
    acceptance_report: FemAcceptanceReport
    workspace_entry: FemWorkspaceEntry
    first_usable_readiness_report: FemFirstUsableReadinessReport
    formal_file_assets: Tuple[FemFormalAssetDescriptor, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemPublicWorkflowEntry:
    entry_id: str
    task: FemTaskSheetEntry
    acceptance_case: FemAcceptanceCase
    acceptance_evaluation: FemAcceptanceEvaluation
    regression_sample: FemRegressionSamplePack
    result_object_pack: FemResultObjectPack
    cache_pack: FemAssemblySolveCachePack
    workspace_entry: FemWorkspaceEntry
    execution_route: str
    bridge_free: bool
    ready_for_first_usable: bool
    diagnostics: Tuple[DiagnosticRecord, ...]
    target_stage: FemStage = FemStage.FIRST_USABLE

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemPublicWorkflowRun:
    request_id: str
    workflow_entry: FemPublicWorkflowEntry
    regression_sample: FemRegressionSamplePack
    result_object_pack: FemResultObjectPack
    cache_pack: FemAssemblySolveCachePack
    acceptance_evaluation: FemAcceptanceEvaluation
    workspace_entry: FemWorkspaceEntry
    written_assets: Tuple[str, ...]
    materialized_root: Optional[str]
    foundation_asset_statuses: Tuple["FemFoundationAssetStatus", ...]
    foundation_assets_in_sync: bool
    bridge_free: bool
    ready_for_first_usable: bool
    diagnostic_tags: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemVariationalFoundationPublicationGate:
    gate_id: str
    workflow_entry: FemPublicWorkflowEntry
    result_object_semantics: FemResultObjectPackSemantics
    weak_boundary_confirmation: FemWeakBoundaryConfirmation
    acceptance_evaluation: FemAcceptanceEvaluation
    acceptance_report: FemAcceptanceReport
    workspace_entry: FemWorkspaceEntry
    formal_object_pack_ready: bool
    weak_boundaries_confirmed: bool
    acceptance_ready: bool
    workspace_entry_ready: bool
    public_workflow_ready: bool
    passed: bool
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FEM_VARIATIONAL_SCHEMA_VERSION
    version_tag: str = HALA_FEM_VARIATIONAL_VERSION_TAG
    asset_path: str = "desktop_shell.workspace/variational_foundation_publication_gate"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemFoundationAssetStatus:
    asset_path: str
    resolved_path: str
    exists: bool
    in_sync: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemFirstUsableReadinessReport:
    report_id: str
    current_stage: FemStage
    target_stage: FemStage
    target_stage_focus: str
    status: str
    foundation_ready: bool
    acceptance_all_passed: bool
    formal_object_coverage_ratio: float
    workflow_coverage_ratio: float
    public_acceptance_case_pass_ratio: float
    public_workflow_count: int
    ready_public_workflow_count: int
    bridge_free_public_workflow_count: int
    public_capability_count: int
    internal_validation_capability_count: int
    deliverable_count: int
    integration_target_count: int
    reference_profile_count: int
    hardware_evaluation_lane_count: int
    pending_promotion_capability_count: int = 0
    pending_promotion_capability_ids: Tuple[str, ...] = ()
    blocking_bridge_count: int = 0
    blocking_bridge_ids: Tuple[str, ...] = ()
    blocking_reason_count: int = 0
    blocking_reasons: Tuple[str, ...] = ()
    diagnostics: Tuple[DiagnosticRecord, ...] = ()
    version_tag: str = HALA_FEM_VARIATIONAL_VERSION_TAG

    @property
    def hardware_lane_count(self) -> int:
        return self.hardware_evaluation_lane_count

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemCapabilityPromotionStatus:
    capability_contract: Optional[FemCapabilityContract]
    promotion_rule: FemCapabilityPromotionRule
    status: str
    ready_for_promotion: bool
    evidence_asset_count: int
    missing_evidence_asset_count: int
    missing_evidence_assets: Tuple[str, ...] = ()
    blocking_bridge_count: int = 0
    blocking_bridge_ids: Tuple[str, ...] = ()
    blocking_reason_count: int = 0
    blocking_reasons: Tuple[str, ...] = ()

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemFormalAssetDescriptor:
    asset_id: str
    kind: str
    storage: str
    file_asset: str
    commitment: FemCommitmentLevel
    logical_asset: Optional[str] = None
    members: Tuple[str, ...] = ()
    sample_id: Optional[str] = None
    report_id: Optional[str] = None
    entry_id: Optional[str] = None
    public: Optional[bool] = None

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FemFoundationDocument:
    document_id: str
    display_name: str
    category: str
    stage: FemStage
    commitment: FemCommitmentLevel
    summary: str
    workflow_lanes: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    related_capabilities: Tuple[str, ...]
    reference_profiles: Tuple[str, ...]
    required_assets: Tuple[str, ...]
    sections: Mapping[str, Any]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FEM_VARIATIONAL_SCHEMA_VERSION
    version_tag: str = HALA_FEM_VARIATIONAL_VERSION_TAG
    asset_path: str = ""

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@lru_cache(maxsize=1)
def hala_fem_public_capabilities() -> Tuple[str, ...]:
    return tuple(_FEM_PUBLIC_CAPABILITIES)


@lru_cache(maxsize=1)
def hala_fem_internal_validation_capabilities() -> Tuple[str, ...]:
    return tuple(_FEM_INTERNAL_VALIDATION_CAPABILITIES)


@lru_cache(maxsize=1)
def hala_fem_runtime_alignment() -> Tuple[str, ...]:
    return tuple(_FEM_RUNTIME_ALIGNMENT)


@lru_cache(maxsize=1)
def hala_fem_integration_targets() -> Tuple[str, ...]:
    return tuple(_FEM_INTEGRATION_TARGETS)


@lru_cache(maxsize=1)
def hala_fem_reference_profiles() -> Tuple[str, ...]:
    return tuple(_FEM_REFERENCE_PROFILES)


@lru_cache(maxsize=1)
def hala_fem_hardware_evaluation_lanes() -> Tuple[str, ...]:
    return tuple(_FEM_HARDWARE_EVALUATION_LANES)


@lru_cache(maxsize=1)
def hala_fem_shared_foundation_reuse_points() -> Tuple[FemSharedFoundationReusePoint, ...]:
    workflow_lanes = (
        "pde_modeling_and_weak_boundary_confirmation",
        "geometry_mesh_and_material_asset_loading",
        "discretization_strategy_and_solver_configuration",
    )
    return (
        FemSharedFoundationReusePoint(
            reuse_id="shared_runtime_error_model",
            foundation_owner="unified_runtime_and_error_model",
            foundation_asset="runtime.error_model",
            reuse_kind="error_model",
            purpose="reuse the shared runtime error envelope for weak-form parsing, assembly validation, and result-package publication",
            required_objects=(
                "weak_form_object",
                "variational_formulation_archive",
                "constraint_record",
                "interpretation_report",
            ),
            workflow_lanes=workflow_lanes,
            diagnostic_tags=("shared_runtime_error_model", "formal_object_contract"),
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
        ),
        FemSharedFoundationReusePoint(
            reuse_id="shared_runtime_diagnostic_tags",
            foundation_owner="unified_runtime_and_error_model",
            foundation_asset="runtime.diagnostic_tags",
            reuse_kind="diagnostic_tags",
            purpose="reuse the shared diagnostic taxonomy for weak boundary confirmation, solver stability, and interpretation report wording",
            required_objects=(
                "weak_form_object",
                "constraint_record",
                "interpretation_report",
            ),
            workflow_lanes=workflow_lanes,
            diagnostic_tags=("shared_runtime_error_model", "shared_diagnostic_tags"),
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
        ),
        FemSharedFoundationReusePoint(
            reuse_id="shared_memory_object_pool",
            foundation_owner="unified_memory_allocator_and_object_pool",
            foundation_asset="memory.object_pool",
            reuse_kind="allocation",
            purpose="reuse the shared object-pool policy for transient assembly buffers and solver-cache lifetimes instead of a private FEM cache model",
            required_objects=(
                "variational_formulation_archive",
                "constraint_record",
                "interpretation_report",
            ),
            workflow_lanes=workflow_lanes,
            diagnostic_tags=("shared_object_pool", "assembly_cache_reuse"),
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
        ),
        FemSharedFoundationReusePoint(
            reuse_id="shared_tensor_sparse_container",
            foundation_owner="array_tensor_and_sparse_container",
            foundation_asset="array.tensor_sparse_container",
            reuse_kind="tensor_sparse_container",
            purpose="reuse the shared tensor and sparse-container contract for coefficient fields, local matrices, and result/cache payload transport",
            required_objects=(
                "weak_form_object",
                "variational_formulation_archive",
                "interpretation_report",
            ),
            workflow_lanes=workflow_lanes,
            diagnostic_tags=("tensor_sparse_container", "formal_asset_pack"),
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
        ),
        FemSharedFoundationReusePoint(
            reuse_id="shared_numeric_special_function_core",
            foundation_owner="numeric_and_special_function_core",
            foundation_asset="numeric.special_function_core",
            reuse_kind="numeric_kernel",
            purpose="reuse the shared numeric kernel path for quadrature evaluation, basis-related coefficients, and postprocess reference checks",
            required_objects=(
                "weak_form_object",
                "variational_formulation_archive",
                "interpretation_report",
            ),
            workflow_lanes=workflow_lanes,
            diagnostic_tags=("numeric_special_function_core", "reference_check"),
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
        ),
    )


def hala_fem_shared_foundation_reuse_point_find(
    reuse_id: str,
) -> Optional[FemSharedFoundationReusePoint]:
    return _find_by_attr(hala_fem_shared_foundation_reuse_points(), "reuse_id", reuse_id)


@lru_cache(maxsize=1)
def hala_fem_formal_objects() -> Tuple[FemFormalObject, ...]:
    return (
        FemFormalObject(
            object_id="weak_form_object",
            display_name="Weak Form Object",
            asset_path="pde_fem_result_object_pack/weak_form_object",
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(
                "pde_modeling_and_weak_boundary_confirmation",
                "geometry_mesh_and_material_asset_loading",
                "discretization_strategy_and_solver_configuration",
            ),
            integration_targets=_FEM_INTEGRATION_TARGETS,
        ),
        FemFormalObject(
            object_id="variational_formulation_archive",
            display_name="Variational Formulation Archive",
            asset_path="assembly_and_solver_cache_pack/variational_formulation_archive",
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(
                "pde_modeling_and_weak_boundary_confirmation",
                "geometry_mesh_and_material_asset_loading",
                "discretization_strategy_and_solver_configuration",
            ),
            integration_targets=_FEM_INTEGRATION_TARGETS,
        ),
        FemFormalObject(
            object_id="constraint_record",
            display_name="Constraint Record",
            asset_path="pde_fem_result_object_pack/constraint_record",
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(
                "pde_modeling_and_weak_boundary_confirmation",
                "discretization_strategy_and_solver_configuration",
            ),
            integration_targets=_FEM_INTEGRATION_TARGETS,
        ),
        FemFormalObject(
            object_id="interpretation_report",
            display_name="Interpretation Report",
            asset_path="pde_fem_result_object_pack/interpretation_report",
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(
                "discretization_strategy_and_solver_configuration",
                "teaching_example_delivery",
                "mesh_and_element_management_research_reproduction",
            ),
            integration_targets=_FEM_INTEGRATION_TARGETS,
        ),
    )


def hala_fem_formal_object_find(object_id: str) -> Optional[FemFormalObject]:
    return _find_by_attr(hala_fem_formal_objects(), "object_id", object_id)


@lru_cache(maxsize=1)
def hala_fem_workflow_contracts() -> Tuple[FemWorkflowContract, ...]:
    return (
        FemWorkflowContract(
            workflow_id="pde_modeling_and_weak_boundary_confirmation",
            display_name="PDE Modeling And Weak Boundary Confirmation",
            required_objects=(
                "weak_form_object",
                "constraint_record",
                "variational_formulation_archive",
            ),
            outputs=(
                "weak_form_object",
                "constraint_record",
                "variational_formulation_archive",
            ),
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
        ),
        FemWorkflowContract(
            workflow_id="geometry_mesh_and_material_asset_loading",
            display_name="Geometry Mesh And Material Asset Loading",
            required_objects=(
                "weak_form_object",
                "variational_formulation_archive",
            ),
            outputs=("variational_formulation_archive",),
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
        ),
        FemWorkflowContract(
            workflow_id="discretization_strategy_and_solver_configuration",
            display_name="Discretization Strategy And Solver Configuration",
            required_objects=(
                "weak_form_object",
                "variational_formulation_archive",
                "constraint_record",
                "interpretation_report",
            ),
            outputs=(
                "interpretation_report",
                "result_object_pack",
                "assembly_solve_cache_pack",
                "workspace_entry",
            ),
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
        ),
    )


def hala_fem_workflow_contract_find(workflow_id: str) -> Optional[FemWorkflowContract]:
    return _find_by_attr(hala_fem_workflow_contracts(), "workflow_id", workflow_id)


@lru_cache(maxsize=1)
def hala_fem_formal_asset_packs() -> Tuple[FemFormalAssetPack, ...]:
    return (
        FemFormalAssetPack(
            pack_id="pde_fem_result_object_pack",
            asset_root="pde_fem_result_object_pack",
            contained_assets=(
                "weak_form_object",
                "constraint_record",
                "interpretation_report",
                "result_object_pack",
            ),
            reuse_workflows=(
                "pde_modeling_and_weak_boundary_confirmation",
                "discretization_strategy_and_solver_configuration",
            ),
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
        ),
        FemFormalAssetPack(
            pack_id="assembly_and_solver_cache_pack",
            asset_root="assembly_and_solver_cache_pack",
            contained_assets=(
                "variational_formulation_archive",
                "assembly_solve_cache_pack",
            ),
            reuse_workflows=(
                "geometry_mesh_and_material_asset_loading",
                "discretization_strategy_and_solver_configuration",
            ),
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
        ),
        FemFormalAssetPack(
            pack_id="multiphysics_regression_sample_pack",
            asset_root="multiphysics_regression_sample_pack",
            contained_assets=(
                "variational_sample_pack/teaching_example",
                "variational_sample_pack/research_reproduction",
                "acceptance_report",
            ),
            reuse_workflows=(
                "pde_modeling_and_weak_boundary_confirmation",
                "geometry_mesh_and_material_asset_loading",
                "discretization_strategy_and_solver_configuration",
            ),
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
        ),
    )


def hala_fem_formal_asset_pack_find(pack_id: str) -> Optional[FemFormalAssetPack]:
    return _find_by_attr(hala_fem_formal_asset_packs(), "pack_id", pack_id)


@lru_cache(maxsize=1)
def hala_fem_acceptance_gates() -> Tuple[FemAcceptanceGate, ...]:
    return (
        FemAcceptanceGate(
            gate_id="formal_object_coverage",
            dimension=FemGateDimension.FUNCTIONAL_COMPLETENESS,
            metric_id="formal_object_coverage_ratio",
            comparator=">=",
            threshold=1.0,
            unit="ratio",
            evidence_assets=(
                "pde_fem_result_object_pack/weak_form_object",
                "assembly_and_solver_cache_pack/variational_formulation_archive",
                "pde_fem_result_object_pack/constraint_record",
                "pde_fem_result_object_pack/interpretation_report",
            ),
        ),
        FemAcceptanceGate(
            gate_id="workflow_coverage",
            dimension=FemGateDimension.FUNCTIONAL_COMPLETENESS,
            metric_id="workflow_coverage_ratio",
            comparator=">=",
            threshold=1.0,
            unit="ratio",
            evidence_assets=(
                "pde_modeling_and_weak_boundary_confirmation",
                "geometry_mesh_and_material_asset_loading",
                "discretization_strategy_and_solver_configuration",
            ),
        ),
        FemAcceptanceGate(
            gate_id="public_task_sheet_coverage",
            dimension=FemGateDimension.FUNCTIONAL_COMPLETENESS,
            metric_id="public_task_sheet_ratio",
            comparator=">=",
            threshold=_FEM_METRIC_RULES["public_task_sheet_ratio"][1],
            unit="ratio",
            evidence_assets=(HALA_FEM_TASK_SHEET_FILE_ASSET,),
        ),
        FemAcceptanceGate(
            gate_id="public_acceptance_case_pass",
            dimension=FemGateDimension.FUNCTIONAL_COMPLETENESS,
            metric_id="public_acceptance_case_pass_ratio",
            comparator=">=",
            threshold=_FEM_METRIC_RULES["public_acceptance_case_pass_ratio"][1],
            unit="ratio",
            evidence_assets=("multiphysics_regression_sample_pack/acceptance_report",),
        ),
        FemAcceptanceGate(
            gate_id="solver_residual",
            dimension=FemGateDimension.NUMERICAL_STABILITY,
            metric_id="solver_residual_ratio",
            comparator="<=",
            threshold=_FEM_METRIC_RULES["solver_residual_ratio"][1],
            unit="ratio",
            evidence_assets=("assembly_and_solver_cache_pack/assembly_solve_cache_pack",),
        ),
        FemAcceptanceGate(
            gate_id="reference_error",
            dimension=FemGateDimension.NUMERICAL_STABILITY,
            metric_id="reference_error_ratio",
            comparator="<=",
            threshold=_FEM_METRIC_RULES["reference_error_ratio"][1],
            unit="ratio",
            evidence_assets=("pde_fem_result_object_pack/interpretation_report",),
        ),
        FemAcceptanceGate(
            gate_id="condition_estimate",
            dimension=FemGateDimension.NUMERICAL_STABILITY,
            metric_id="condition_estimate",
            comparator="<=",
            threshold=_FEM_METRIC_RULES["condition_estimate"][1],
            unit="condition_number",
            evidence_assets=("pde_fem_result_object_pack/interpretation_report",),
        ),
        FemAcceptanceGate(
            gate_id="peak_storage_bytes_per_dof",
            dimension=FemGateDimension.PERFORMANCE_CEILING,
            metric_id="peak_storage_bytes_per_dof",
            comparator="<=",
            threshold=_FEM_METRIC_RULES["peak_storage_bytes_per_dof"][1],
            unit="bytes_per_dof",
            evidence_assets=("assembly_and_solver_cache_pack/assembly_solve_cache_pack",),
        ),
    )


def hala_fem_acceptance_gate_find(gate_id: str) -> Optional[FemAcceptanceGate]:
    return _find_by_attr(hala_fem_acceptance_gates(), "gate_id", gate_id)


@lru_cache(maxsize=1)
def hala_fem_template_assets() -> Tuple[FemTemplateAsset, ...]:
    return (
        FemTemplateAsset(
            template_id="variational_teaching_example",
            scenario="weak_form_and_variational_framework_teaching_example",
            workflow_id="pde_modeling_and_weak_boundary_confirmation",
            asset_path="multiphysics_regression_sample_pack/variational_sample_pack/teaching_example",
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="comsol_multiphysics_workflow_reference",
        ),
        FemTemplateAsset(
            template_id="mesh_element_research_reproduction",
            scenario="mesh_and_element_management_research_reproduction",
            workflow_id="discretization_strategy_and_solver_configuration",
            asset_path="multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction",
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="fenicsx_result_interpretation_threshold",
        ),
        FemTemplateAsset(
            template_id="hardware_promotion_evaluation",
            scenario="avx2_avx512_cuda_hardware_promotion_evaluation",
            workflow_id="discretization_strategy_and_solver_configuration",
            asset_path=HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
            commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
            reference_profile="ansys_mechanical_capability_threshold",
        ),
        FemTemplateAsset(
            template_id="external_bridge_exit_plan",
            scenario="temporary_bridge_replacement_and_exit_checklist",
            workflow_id="geometry_mesh_and_material_asset_loading",
            asset_path=HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
            commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
            reference_profile="comsol_multiphysics_workflow_reference",
        ),
    )


def hala_fem_template_asset_find(template_id: str) -> Optional[FemTemplateAsset]:
    return _find_by_attr(hala_fem_template_assets(), "template_id", template_id)


@lru_cache(maxsize=1)
def hala_fem_stage_deliverables() -> Tuple[FemStageDeliverable, ...]:
    return (
        FemStageDeliverable(
            deliverable_id="foundation_function_contracts",
            category="function",
            asset_path="pde_fem_result_object_pack",
            stage=FemStage.FOUNDATION_FREEZE,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            audience=("finite_element_algorithm_engineer", "finite_element_application_researcher"),
        ),
        FemStageDeliverable(
            deliverable_id="foundation_performance_baseline",
            category="performance",
            asset_path=HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET,
            stage=FemStage.FOUNDATION_FREEZE,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            audience=("finite_element_algorithm_engineer",),
        ),
        FemStageDeliverable(
            deliverable_id="foundation_diagnostic_contracts",
            category="diagnostics",
            asset_path=HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET,
            stage=FemStage.FOUNDATION_FREEZE,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            audience=("finite_element_algorithm_engineer", "finite_element_application_researcher"),
        ),
        FemStageDeliverable(
            deliverable_id="foundation_reference_documentation",
            category="documentation",
            asset_path=HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET,
            stage=FemStage.FOUNDATION_FREEZE,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            audience=("finite_element_algorithm_engineer", "finite_element_application_researcher"),
        ),
        FemStageDeliverable(
            deliverable_id="foundation_task_sheet_bundle",
            category="workflow_tasks",
            asset_path=HALA_FEM_TASK_SHEET_FILE_ASSET,
            stage=FemStage.FOUNDATION_FREEZE,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            audience=("finite_element_algorithm_engineer", "finite_element_application_researcher"),
        ),
        FemStageDeliverable(
            deliverable_id="foundation_template_assets",
            category="templates",
            asset_path="multiphysics_regression_sample_pack/variational_sample_pack/teaching_example",
            stage=FemStage.FOUNDATION_FREEZE,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            audience=("finite_element_algorithm_engineer", "finite_element_application_researcher"),
        ),
        FemStageDeliverable(
            deliverable_id="foundation_public_samples",
            category="public_samples",
            asset_path="multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction",
            stage=FemStage.FOUNDATION_FREEZE,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            audience=("finite_element_algorithm_engineer", "finite_element_application_researcher"),
        ),
        FemStageDeliverable(
            deliverable_id="foundation_acceptance_bundle",
            category="acceptance",
            asset_path="multiphysics_regression_sample_pack/acceptance_report",
            stage=FemStage.FOUNDATION_FREEZE,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            audience=("finite_element_algorithm_engineer", "finite_element_application_researcher"),
        ),
        FemStageDeliverable(
            deliverable_id="foundation_bridge_exit_checklist",
            category="bridge_exit",
            asset_path=HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
            stage=FemStage.FOUNDATION_FREEZE,
            commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
            audience=("finite_element_algorithm_engineer",),
        ),
        FemStageDeliverable(
            deliverable_id="foundation_workspace_entry",
            category="workspace_entry",
            asset_path=HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET,
            stage=FemStage.FOUNDATION_FREEZE,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            audience=("finite_element_algorithm_engineer", "finite_element_application_researcher"),
        ),
    )


def hala_fem_stage_deliverable_find(deliverable_id: str) -> Optional[FemStageDeliverable]:
    return _find_by_attr(hala_fem_stage_deliverables(), "deliverable_id", deliverable_id)


def hala_fem_stage_deliverable_asset_descriptor_find(
    deliverable_id: str,
) -> Optional[FemFormalAssetDescriptor]:
    deliverable = hala_fem_stage_deliverable_find(deliverable_id)
    if deliverable is None:
        return None

    asset_path = str(deliverable.asset_path).replace("\\", "/").strip()
    if not asset_path:
        return None

    descriptor = hala_fem_formal_file_asset_find(asset_path)
    if descriptor is not None:
        return descriptor

    for descriptor in hala_fem_formal_asset_descriptors():
        if descriptor.asset_id == asset_path:
            return descriptor
    return hala_fem_formal_asset_descriptor_find(asset_path)


def hala_fem_load_formal_asset_for_deliverable(
    deliverable_id: str,
    *,
    root: str | Path | None = None,
) -> Any:
    descriptor = hala_fem_stage_deliverable_asset_descriptor_find(deliverable_id)
    if descriptor is None:
        raise KeyError(f"unknown FEM stage deliverable {deliverable_id!r}")
    return hala_fem_load_formal_asset(descriptor.asset_id, root=root)


def hala_fem_load_stage_deliverable_asset(
    deliverable_id: str,
    *,
    root: str | Path | None = None,
) -> Any:
    return hala_fem_load_formal_asset_for_deliverable(deliverable_id, root=root)


@lru_cache(maxsize=1)
def hala_fem_external_bridges() -> Tuple[FemExternalBridge, ...]:
    return (
        FemExternalBridge(
            bridge_id="comsol_workflow_reference_bridge",
            upstream="COMSOL Multiphysics",
            scope="workflow organization, migration wording, and teaching sample acceptance reference only",
            commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
            replacement_plan=(
                "preserve only the workflow thresholds while moving formal object packaging, "
                "constraint records, and workspace entry assets to self-developed HaLa FEM paths "
                "before first_usable_capability"
            ),
            exit_condition=(
                "weak_form_object, variational_formulation_archive, constraint_record, and "
                "interpretation_report fully cover the public workflows without COMSOL-side assets"
            ),
        ),
        FemExternalBridge(
            bridge_id="ansys_mechanical_capability_threshold_bridge",
            upstream="Ansys Mechanical",
            scope="capability thresholds, result explanation wording, and hardware-promotion comparison only",
            commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
            replacement_plan=(
                "retain threshold values but promote HaLa-owned regression packs and solver cache packs "
                "as the only accepted evidence during cross_module_coordination"
            ),
            exit_condition=(
                "numerical stability and performance gates are evaluated exclusively from "
                "assembly_and_solver_cache_pack and multiphysics_regression_sample_pack"
            ),
        ),
        FemExternalBridge(
            bridge_id="fenicsx_result_interpretation_bridge",
            upstream="FEniCSx",
            scope="template assets and result interpretation standards only",
            commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
            replacement_plan=(
                "replace FEniCSx-oriented template wording with self-hosted weak-form teaching and "
                "research reproduction packs before performance_closure"
            ),
            exit_condition=(
                "public templates and interpretation reports explain teaching and research workflows "
                "without external FEniCSx references"
            ),
        ),
        FemExternalBridge(
            bridge_id="fenics_runtime_validation_bridge",
            upstream="FEniCS_dolfin",
            scope="internal validation of weak form assembly and baseline solution checks only",
            commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
            replacement_plan=(
                "retire the runtime bridge once the self-developed weak-form entry, assembly route, "
                "and workspace-ready regression packs are used in all public workflows"
            ),
            exit_condition=(
                "all public workflows run through hala_fem foundation objects and native or Python "
                "reference paths without FEniCS runtime dispatch"
            ),
        ),
    )


def hala_fem_external_bridge_find(bridge_id: str) -> Optional[FemExternalBridge]:
    return _find_by_attr(hala_fem_external_bridges(), "bridge_id", bridge_id)


@lru_cache(maxsize=1)
def hala_fem_capability_promotion_rules() -> Tuple[FemCapabilityPromotionRule, ...]:
    return (
        FemCapabilityPromotionRule(
            capability_id="comsol_workflow_migration_reference",
            current_commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
            target_stage=FemStage.FIRST_USABLE,
            target_outcome=FemPromotionOutcome.RETIRE_AND_REPLACE,
            condition=(
                "public task sheets, teaching templates, and regression samples are loaded and executed "
                "from HaLa-owned weak_form_object, variational_formulation_archive, constraint_record, "
                "and interpretation_report assets without COMSOL-side project artifacts"
            ),
            evidence_assets=(
                HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET,
                HALA_FEM_TASK_SHEET_FILE_ASSET,
                "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example",
                "desktop_shell.workspace/variational_workspace_entry",
            ),
        ),
        FemCapabilityPromotionRule(
            capability_id="ansys_mechanical_capability_threshold",
            current_commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
            target_stage=FemStage.CROSS_MODULE,
            target_outcome=FemPromotionOutcome.KEEP_INTERNAL_VALIDATION,
            condition=(
                "comparison thresholds remain reference-only while functional, numerical, and "
                "performance acceptance decisions are derived exclusively from HaLa-owned cache packs "
                "and regression sample packs"
            ),
            evidence_assets=(
                "assembly_and_solver_cache_pack/assembly_solve_cache_pack",
                "multiphysics_regression_sample_pack/acceptance_report",
            ),
        ),
        FemCapabilityPromotionRule(
            capability_id="fenicsx_result_interpretation_threshold",
            current_commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
            target_stage=FemStage.CROSS_MODULE,
            target_outcome=FemPromotionOutcome.RETIRE_AND_REPLACE,
            condition=(
                "teaching and research interpretation_report assets explain result correctness, "
                "stability, and workflow reuse without FEniCSx-side wording or runtime lookups"
            ),
            evidence_assets=(
                "pde_fem_result_object_pack/interpretation_report",
                "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction",
            ),
        ),
        FemCapabilityPromotionRule(
            capability_id="avx2_element_integration_batch_evaluation",
            current_commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
            target_stage=FemStage.PERFORMANCE_CLOSURE,
            target_outcome=FemPromotionOutcome.PROMOTE_PUBLIC_MAINLINE,
            condition=(
                "the AVX2 lane demonstrates a user-visible throughput improvement on public regression "
                "samples without regressing solver_residual_ratio, reference_error_ratio, or diagnostic reuse"
            ),
            evidence_assets=(
                HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
                "assembly_and_solver_cache_pack/assembly_solve_cache_pack",
                "multiphysics_regression_sample_pack/acceptance_report",
            ),
        ),
        FemCapabilityPromotionRule(
            capability_id="avx512_assembly_and_sparse_solver_evaluation",
            current_commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
            target_stage=FemStage.PERFORMANCE_CLOSURE,
            target_outcome=FemPromotionOutcome.PROMOTE_PUBLIC_MAINLINE,
            condition=(
                "the AVX-512 lane improves end-to-end assembly and sparse solve latency on public "
                "workflows while preserving shared runtime diagnostics and peak_storage_bytes_per_dof gates"
            ),
            evidence_assets=(
                HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
                "assembly_and_solver_cache_pack/assembly_solve_cache_pack",
                "multiphysics_regression_sample_pack/acceptance_report",
            ),
        ),
        FemCapabilityPromotionRule(
            capability_id="cuda_element_integration_and_postprocess_evaluation",
            current_commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
            target_stage=FemStage.PERFORMANCE_CLOSURE,
            target_outcome=FemPromotionOutcome.PROMOTE_PUBLIC_MAINLINE,
            condition=(
                "the CUDA lane improves public element-integration or postprocess workloads enough to "
                "change user-facing turnaround time and its outputs remain numerically aligned with the "
                "Python reference lane"
            ),
            evidence_assets=(
                HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
                "pde_fem_result_object_pack/result_object_pack",
                "multiphysics_regression_sample_pack/acceptance_report",
            ),
        ),
        FemCapabilityPromotionRule(
            capability_id="external_bridge_exit_plan",
            current_commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
            target_stage=FemStage.FIRST_USABLE,
            target_outcome=FemPromotionOutcome.RETIRE_AND_REPLACE,
            condition=(
                "every public workflow enters through HaLa-owned result packs, cache packs, task sheets, "
                "and workspace entry assets without ad hoc bridge scripts or external runtime dispatch"
            ),
            evidence_assets=(
                HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
                HALA_FEM_TASK_SHEET_FILE_ASSET,
                "desktop_shell.workspace/variational_workspace_entry",
            ),
        ),
    )


def hala_fem_capability_promotion_rule_find(
    capability_id: str,
) -> Optional[FemCapabilityPromotionRule]:
    return _find_by_attr(hala_fem_capability_promotion_rules(), "capability_id", capability_id)


@lru_cache(maxsize=1)
def hala_fem_capability_contracts() -> Tuple[FemCapabilityContract, ...]:
    common_workflows = (
        "pde_modeling_and_weak_boundary_confirmation",
        "geometry_mesh_and_material_asset_loading",
        "discretization_strategy_and_solver_configuration",
    )
    core_required_objects = (
        "weak_form_object",
        "variational_formulation_archive",
        "constraint_record",
        "interpretation_report",
    )
    return (
        FemCapabilityContract(
            capability_id="formal_weak_form_object",
            display_name="Formal Weak Form Object",
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=True,
            workflow_lanes=common_workflows,
            required_objects=("weak_form_object",),
            evidence_assets=("pde_fem_result_object_pack/weak_form_object",),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="",
            scope_summary="public mainline contract freezing weak-form objects as the formal PDE and weak-boundary entry surface",
        ),
        FemCapabilityContract(
            capability_id="formal_variational_formulation_archive",
            display_name="Formal Variational Formulation Archive",
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=True,
            workflow_lanes=common_workflows,
            required_objects=("variational_formulation_archive",),
            evidence_assets=("assembly_and_solver_cache_pack/variational_formulation_archive",),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="",
            scope_summary="public mainline contract freezing the archive handoff between PDE modeling, mesh and material loading, and solver configuration",
        ),
        FemCapabilityContract(
            capability_id="formal_constraint_record",
            display_name="Formal Constraint Record",
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=True,
            workflow_lanes=common_workflows,
            required_objects=("constraint_record",),
            evidence_assets=("pde_fem_result_object_pack/constraint_record",),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="",
            scope_summary="public mainline contract freezing weak and strong boundary records with shared runtime diagnostics",
        ),
        FemCapabilityContract(
            capability_id="formal_interpretation_report",
            display_name="Formal Interpretation Report",
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=True,
            workflow_lanes=("discretization_strategy_and_solver_configuration",),
            required_objects=("interpretation_report",),
            evidence_assets=("pde_fem_result_object_pack/interpretation_report",),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="",
            scope_summary="public mainline contract freezing result explanation, gate metrics, and researcher-facing interpretation wording",
        ),
        FemCapabilityContract(
            capability_id="formal_variational_task_sheet",
            display_name="Formal Variational Task Sheet",
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=True,
            workflow_lanes=common_workflows,
            required_objects=core_required_objects,
            evidence_assets=(HALA_FEM_TASK_SHEET_FILE_ASSET,),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="",
            scope_summary="public mainline task-sheet entry points freeze the formal teaching and research workflows for algorithm engineers and application researchers",
        ),
        FemCapabilityContract(
            capability_id="formal_asset_pack_contracts",
            display_name="Formal Asset Pack Contracts",
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=True,
            workflow_lanes=common_workflows,
            required_objects=core_required_objects,
            evidence_assets=(
                "pde_fem_result_object_pack",
                "assembly_and_solver_cache_pack",
                "multiphysics_regression_sample_pack",
            ),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="",
            scope_summary="public mainline asset-pack contracts freeze result, cache, and regression sample bundle boundaries for reuse across the FEM workflow",
        ),
        FemCapabilityContract(
            capability_id="foundation_acceptance_report",
            display_name="Foundation Acceptance Report",
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=True,
            workflow_lanes=common_workflows,
            required_objects=core_required_objects,
            evidence_assets=("multiphysics_regression_sample_pack/acceptance_report",),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="",
            scope_summary="public mainline acceptance reporting freezes quantified functional, numerical, and performance gates for long-term regression",
        ),
        FemCapabilityContract(
            capability_id="foundation_stage_deliverables",
            display_name="Foundation Stage Deliverables",
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=True,
            workflow_lanes=common_workflows,
            required_objects=core_required_objects,
            evidence_assets=(
                HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET,
                HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET,
                HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET,
                HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET,
                HALA_FEM_TASK_SHEET_FILE_ASSET,
                "multiphysics_regression_sample_pack/acceptance_report",
                HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
                "desktop_shell.workspace/variational_workspace_entry",
            ),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="",
            scope_summary="public mainline stage deliverables freeze the functional, diagnostic, documentation, bridge-exit, template, sample, and workspace outputs required in the foundation phase",
        ),
        FemCapabilityContract(
            capability_id="formal_variational_workspace_entry",
            display_name="Formal Variational Workspace Entry",
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=True,
            workflow_lanes=common_workflows,
            required_objects=core_required_objects,
            evidence_assets=("desktop_shell.workspace/variational_workspace_entry",),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="",
            scope_summary="public mainline workspace entry freezes the desktop shell, task scheduler, and project-space handoff for FEM foundation assets",
        ),
        FemCapabilityContract(
            capability_id="workflow_pde_modeling_and_weak_boundary_confirmation",
            display_name="Workflow: PDE Modeling And Weak Boundary Confirmation",
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=True,
            workflow_lanes=("pde_modeling_and_weak_boundary_confirmation",),
            required_objects=("weak_form_object", "constraint_record", "variational_formulation_archive"),
            evidence_assets=(
                "pde_fem_result_object_pack/weak_form_object",
                "pde_fem_result_object_pack/constraint_record",
                "assembly_and_solver_cache_pack/variational_formulation_archive",
            ),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="",
            scope_summary="public mainline PDE modeling freezes the weak-form object, boundary confirmation record, and archive outputs as a formal workflow lane",
        ),
        FemCapabilityContract(
            capability_id="workflow_geometry_mesh_and_material_asset_loading",
            display_name="Workflow: Geometry Mesh And Material Asset Loading",
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=True,
            workflow_lanes=("geometry_mesh_and_material_asset_loading",),
            required_objects=("weak_form_object", "variational_formulation_archive"),
            evidence_assets=(
                "assembly_and_solver_cache_pack/variational_formulation_archive",
                "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example",
            ),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="",
            scope_summary="public mainline geometry, mesh, and material loading freezes the archive path that bridges asset loading into assembly and solve preparation",
        ),
        FemCapabilityContract(
            capability_id="workflow_discretization_strategy_and_solver_configuration",
            display_name="Workflow: Discretization Strategy And Solver Configuration",
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=True,
            workflow_lanes=("discretization_strategy_and_solver_configuration",),
            required_objects=core_required_objects,
            evidence_assets=(
                "pde_fem_result_object_pack/interpretation_report",
                "pde_fem_result_object_pack/result_object_pack",
                "assembly_and_solver_cache_pack/assembly_solve_cache_pack",
                "desktop_shell.workspace/variational_workspace_entry",
            ),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="",
            scope_summary="public mainline discretization and solver configuration freezes result, cache, interpretation, and workspace outputs as a formal workflow lane",
        ),
        FemCapabilityContract(
            capability_id="public_teaching_example_template",
            display_name="Public Teaching Example Template",
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=True,
            workflow_lanes=common_workflows,
            required_objects=core_required_objects,
            evidence_assets=("multiphysics_regression_sample_pack/variational_sample_pack/teaching_example",),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="",
            scope_summary="public mainline teaching examples freeze a user-facing weak-form workflow template that application researchers can run without low-level implementation knowledge",
        ),
        FemCapabilityContract(
            capability_id="public_research_reproduction_template",
            display_name="Public Research Reproduction Template",
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=True,
            workflow_lanes=common_workflows,
            required_objects=core_required_objects,
            evidence_assets=("multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction",),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="",
            scope_summary="public mainline research reproduction freezes a patch-test workflow template for algorithm engineers validating mesh and element behavior",
        ),
        FemCapabilityContract(
            capability_id="stable_json_asset_import_export",
            display_name="Stable JSON Asset Import Export",
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=True,
            workflow_lanes=common_workflows,
            required_objects=core_required_objects,
            evidence_assets=(
                HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
                HALA_FEM_TASK_SHEET_FILE_ASSET,
                HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
                HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET,
                HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET,
                HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET,
            ),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="",
            scope_summary="public mainline JSON contracts freeze manifest, task-sheet, and workspace serialization as the official import-export path instead of temporary scripts",
        ),
        FemCapabilityContract(
            capability_id="comsol_workflow_migration_reference",
            display_name="COMSOL Workflow Migration Reference",
            commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=False,
            workflow_lanes=common_workflows,
            required_objects=core_required_objects,
            evidence_assets=(
                HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET,
                HALA_FEM_TASK_SHEET_FILE_ASSET,
                "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example",
                "desktop_shell.workspace/variational_workspace_entry",
            ),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="comsol_workflow_migration_reference",
            scope_summary="internal validation-only workflow reference used to compare organization and migration wording until HaLa-owned assets fully replace external guidance",
        ),
        FemCapabilityContract(
            capability_id="ansys_mechanical_capability_threshold",
            display_name="Ansys Mechanical Capability Threshold",
            commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=False,
            workflow_lanes=("discretization_strategy_and_solver_configuration",),
            required_objects=("interpretation_report",),
            evidence_assets=(
                "assembly_and_solver_cache_pack/assembly_solve_cache_pack",
                "multiphysics_regression_sample_pack/acceptance_report",
            ),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="ansys_mechanical_capability_threshold",
            scope_summary="internal validation-only threshold used to benchmark capability expectations without becoming the default implementation or acceptance authority",
        ),
        FemCapabilityContract(
            capability_id="fenicsx_result_interpretation_threshold",
            display_name="FEniCSx Result Interpretation Threshold",
            commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=False,
            workflow_lanes=("discretization_strategy_and_solver_configuration",),
            required_objects=("interpretation_report",),
            evidence_assets=(
                "pde_fem_result_object_pack/interpretation_report",
                "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction",
            ),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="fenicsx_result_interpretation_threshold",
            scope_summary="internal validation-only reference used to calibrate interpretation wording and template expectations until HaLa-owned explanations stand on their own",
        ),
        FemCapabilityContract(
            capability_id="avx2_element_integration_batch_evaluation",
            display_name="AVX2 Element Integration Batch Evaluation",
            commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=False,
            workflow_lanes=("discretization_strategy_and_solver_configuration",),
            required_objects=("variational_formulation_archive", "interpretation_report"),
            evidence_assets=(
                HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
                "assembly_and_solver_cache_pack/assembly_solve_cache_pack",
                "multiphysics_regression_sample_pack/acceptance_report",
            ),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="avx2_element_integration_batch_evaluation",
            scope_summary="internal validation-only hardware lane used to decide whether AVX2 batching delivers enough user-visible value to become a mainline promise",
        ),
        FemCapabilityContract(
            capability_id="avx512_assembly_and_sparse_solver_evaluation",
            display_name="AVX-512 Assembly And Sparse Solver Evaluation",
            commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=False,
            workflow_lanes=("discretization_strategy_and_solver_configuration",),
            required_objects=("variational_formulation_archive", "interpretation_report"),
            evidence_assets=(
                HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
                "assembly_and_solver_cache_pack/assembly_solve_cache_pack",
                "multiphysics_regression_sample_pack/acceptance_report",
            ),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="avx512_assembly_and_sparse_solver_evaluation",
            scope_summary="internal validation-only hardware lane used to decide whether AVX-512 assembly and sparse solve paths justify a mainline commitment",
        ),
        FemCapabilityContract(
            capability_id="cuda_element_integration_and_postprocess_evaluation",
            display_name="CUDA Element Integration And Postprocess Evaluation",
            commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=False,
            workflow_lanes=("discretization_strategy_and_solver_configuration",),
            required_objects=("variational_formulation_archive", "interpretation_report"),
            evidence_assets=(
                HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
                "pde_fem_result_object_pack/result_object_pack",
                "multiphysics_regression_sample_pack/acceptance_report",
            ),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="cuda_element_integration_and_postprocess_evaluation",
            scope_summary="internal validation-only GPU lane used to decide whether CUDA integration and postprocess acceleration materially changes turnaround time for public workflows",
        ),
        FemCapabilityContract(
            capability_id="external_bridge_exit_plan",
            display_name="External Bridge Exit Plan",
            commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
            stage=FemStage.FOUNDATION_FREEZE,
            public_entry=False,
            workflow_lanes=common_workflows,
            required_objects=core_required_objects,
            evidence_assets=(
                HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
                HALA_FEM_TASK_SHEET_FILE_ASSET,
                "desktop_shell.workspace/variational_workspace_entry",
            ),
            integration_targets=_FEM_INTEGRATION_TARGETS,
            promotion_rule_ref="external_bridge_exit_plan",
            scope_summary="internal validation-only bridge checklist used to retire temporary external runtime or format bridges before first usable promotion",
        ),
    )


def hala_fem_capability_contract_find(
    capability_id: str,
) -> Optional[FemCapabilityContract]:
    return _find_by_attr(hala_fem_capability_contracts(), "capability_id", capability_id)


def _hala_fem_foundation_document_diagnostics(
    document_id: str,
    *,
    category: str,
    asset_path: str,
) -> Tuple[DiagnosticRecord, ...]:
    return (
        DiagnosticRecord(
            code="HALA_FEM_FOUNDATION_DOCUMENT_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="foundation-freeze document asset has been formalized for stable reuse",
            context={
                "document_id": document_id,
                "category": category,
                "asset_path": asset_path,
            },
        ),
    )


@lru_cache(maxsize=1)
def hala_fem_diagnostic_contract() -> FemFoundationDocument:
    weak_form_tags = sorted(
        {
            tag
            for item in hala_fem_weak_form_objects()
            for tag in item.diagnostic_tags
        }
    )
    constraint_tags = sorted(
        {
            tag
            for item in hala_fem_constraint_records()
            for tag in item.diagnostic_tags
        }
    )
    sections = {
        "runtime_alignment": list(_FEM_RUNTIME_ALIGNMENT),
        "shared_reuse_points": _plain_value(hala_fem_shared_foundation_reuse_points()),
        "diagnostic_tag_groups": {
            "weak_form_object": weak_form_tags,
            "constraint_record": constraint_tags,
            "interpretation_report": [
                "shared_runtime_error_model",
                "diagnostic_tag_reuse",
                "reference_check",
            ],
        },
        "forbidden_private_forks": [
            "private FEM exception envelopes are not allowed on the public workflow",
            "private FEM cache-only diagnostics are not allowed when shared runtime tags already exist",
            "private sparse/tensor operator exit points are not allowed for formal object publication",
        ],
        "workflow_requirements": [
            {
                "workflow_id": workflow.workflow_id,
                "required_objects": list(workflow.required_objects),
                "outputs": list(workflow.outputs),
                "integration_targets": list(_FEM_INTEGRATION_TARGETS),
            }
            for workflow in hala_fem_workflow_contracts()
        ],
    }
    return FemFoundationDocument(
        document_id="diagnostic_contract.weak_form_variational_framework",
        display_name="Weak Form Diagnostic Contract",
        category="diagnostic_contract",
        stage=FemStage.FOUNDATION_FREEZE,
        commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
        summary=(
            "Freezes the shared runtime error model, diagnostic tags, and reuse-point rules that the "
            "weak-form surface must follow during modeling, assembly, solve, and result interpretation."
        ),
        workflow_lanes=tuple(item.workflow_id for item in hala_fem_workflow_contracts()),
        integration_targets=_FEM_INTEGRATION_TARGETS,
        related_capabilities=(
            "formal_weak_form_object",
            "formal_constraint_record",
            "formal_interpretation_report",
        ),
        reference_profiles=(),
        required_assets=(
            HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
            HALA_FEM_TASK_SHEET_FILE_ASSET,
            HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
        ),
        sections=sections,
        diagnostics=_hala_fem_foundation_document_diagnostics(
            "diagnostic_contract.weak_form_variational_framework",
            category="diagnostic_contract",
            asset_path=HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET,
        ),
        asset_path=HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET,
    )


@lru_cache(maxsize=1)
def hala_fem_performance_baseline() -> FemFoundationDocument:
    report = hala_fem_acceptance_report()
    sample_baselines = []
    for sample in hala_fem_regression_sample_packs():
        cache_pack = sample.cache_pack
        total_dof = max(int(cache_pack.total_dof), 1)
        sample_baselines.append(
            {
                "sample_id": sample.sample_id,
                "scenario": sample.scenario,
                "assembly_route": cache_pack.assembly_route,
                "hardware_lane": cache_pack.hardware_lane,
                "solver_name": cache_pack.solver_name,
                "total_dof": int(cache_pack.total_dof),
                "nnz_estimate": int(cache_pack.nnz_estimate),
                "solver_residual_ratio": float(cache_pack.solver_residual_ratio),
                "reference_error_ratio": float(cache_pack.reference_error_ratio),
                "condition_estimate": float(cache_pack.condition_estimate),
                "peak_storage_bytes_per_dof": float(
                    cache_pack.estimated_peak_storage_bytes / total_dof
                ),
            }
        )
    sections = {
        "public_reference_lane": "python_dense_reference",
        "hardware_candidate_lanes": list(_FEM_HARDWARE_EVALUATION_LANES[1:]),
        "acceptance_snapshot": {
            "report_id": report.report_id,
            "passed": bool(report.passed),
            "metrics": dict(report.metrics),
        },
        "acceptance_gates": _plain_value(hala_fem_acceptance_gates()),
        "sample_baselines": sample_baselines,
        "promotion_rules": _plain_value(
            tuple(
                item
                for item in hala_fem_capability_promotion_rules()
                if item.capability_id.endswith("_evaluation")
            )
        ),
    }
    return FemFoundationDocument(
        document_id="performance_baseline.weak_form_variational_framework",
        display_name="Weak Form Performance Baseline",
        category="performance_baseline",
        stage=FemStage.FOUNDATION_FREEZE,
        commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
        summary=(
            "Freezes the Python reference-lane performance baseline, current public sample metrics, and "
            "the no-regression gates that future hardware promotion work must satisfy."
        ),
        workflow_lanes=("discretization_strategy_and_solver_configuration",),
        integration_targets=_FEM_INTEGRATION_TARGETS,
        related_capabilities=(
            "foundation_acceptance_report",
            "avx2_element_integration_batch_evaluation",
            "avx512_assembly_and_sparse_solver_evaluation",
            "cuda_element_integration_and_postprocess_evaluation",
        ),
        reference_profiles=("ansys_mechanical_capability_threshold",),
        required_assets=(
            "assembly_and_solver_cache_pack/assembly_solve_cache_pack",
            "multiphysics_regression_sample_pack/acceptance_report",
            HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
        ),
        sections=sections,
        diagnostics=_hala_fem_foundation_document_diagnostics(
            "performance_baseline.weak_form_variational_framework",
            category="performance_baseline",
            asset_path=HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET,
        ),
        asset_path=HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET,
    )


@lru_cache(maxsize=1)
def hala_fem_public_workflow_guide() -> FemFoundationDocument:
    public_capabilities = tuple(
        item
        for item in hala_fem_capability_contracts()
        if item.commitment is FemCommitmentLevel.PUBLIC_MAINLINE
    )
    internal_validation_capabilities = []
    for item in hala_fem_capability_contracts():
        if item.commitment is not FemCommitmentLevel.INTERNAL_VALIDATION:
            continue
        rule = hala_fem_capability_promotion_rule_find(item.capability_id)
        internal_validation_capabilities.append(
            {
                "capability_id": item.capability_id,
                "display_name": item.display_name,
                "scope_summary": item.scope_summary,
                "evidence_assets": list(item.evidence_assets),
                "promotion_target_stage": (
                    rule.target_stage.value if rule is not None else item.stage.value
                ),
                "promotion_outcome": (
                    rule.target_outcome.value
                    if rule is not None
                    else FemPromotionOutcome.KEEP_INTERNAL_VALIDATION.value
                ),
            }
        )
    sections = {
        "public_entry_assets": [
            HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
            HALA_FEM_TASK_SHEET_FILE_ASSET,
            HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
            "pde_fem_result_object_pack",
            "assembly_and_solver_cache_pack",
            "multiphysics_regression_sample_pack",
        ],
        "role_entry_points": [
            {
                "role": item.primary_role,
                "task_id": item.task_id,
                "scenario": item.scenario,
                "workflow_lanes": list(item.workflow_lanes),
                "required_outputs": list(item.required_outputs),
                "asset_paths": list(item.asset_paths),
                "acceptance_case_ids": list(item.acceptance_case_ids),
            }
            for item in hala_fem_task_sheet()
        ],
        "public_commitments": _plain_value(public_capabilities),
        "internal_validation_only": internal_validation_capabilities,
        "workflow_sequence": [
            {
                "workflow_id": workflow.workflow_id,
                "display_name": workflow.display_name,
                "required_objects": list(workflow.required_objects),
                "outputs": list(workflow.outputs),
                "integration_targets": list(_FEM_INTEGRATION_TARGETS),
            }
            for workflow in hala_fem_workflow_contracts()
        ],
        "formal_objects": _plain_value(hala_fem_formal_objects()),
        "formal_asset_packs": _plain_value(hala_fem_formal_asset_packs()),
        "shared_foundation_requirements": {
            "runtime_alignment": list(_FEM_RUNTIME_ALIGNMENT),
            "shared_reuse_points": _plain_value(hala_fem_shared_foundation_reuse_points()),
        },
        "stage_boundaries": [
            {
                "stage": FemStage.FOUNDATION_FREEZE.value,
                "public_scope": (
                    "freeze object semantics, public workflow entry assets, acceptance samples, and "
                    "workspace integration without expanding hardware commitments"
                ),
                "internal_validation_scope": (
                    "retain external references, bridge-exit checklists, and hardware-evaluation "
                    "plans as validation-only assets"
                ),
            },
            {
                "stage": FemStage.FIRST_USABLE.value,
                "public_scope": (
                    "promote self-developed weak-form entry and public workflows once bridge-exit "
                    "conditions are satisfied"
                ),
                "internal_validation_scope": "keep comparison-only references out of the default runtime",
            },
            {
                "stage": FemStage.CROSS_MODULE.value,
                "public_scope": "stabilize cross-module handoff with PDE, mesh/material, and solve configuration flows",
                "internal_validation_scope": "evaluate external thresholds only as interpretation and migration references",
            },
            {
                "stage": FemStage.PERFORMANCE_CLOSURE.value,
                "public_scope": "promote hardware lanes only when user-facing turnaround improves under existing gates",
                "internal_validation_scope": "retire unproven hardware paths instead of carrying them as permanent obligations",
            },
        ],
        "reference_boundary_assets": [
            HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET,
            HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
            HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
        ],
    }
    return FemFoundationDocument(
        document_id="public_workflow_guide.weak_form_variational_framework",
        display_name="Weak Form Public Workflow Guide",
        category="public_workflow_guide",
        stage=FemStage.FOUNDATION_FREEZE,
        commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
        summary=(
            "Freezes the official public workflow entry, role-oriented tasks, external promise "
            "boundary, and asset handoff path that the weak-form surface exposes during the "
            "foundation-freeze phase."
        ),
        workflow_lanes=tuple(item.workflow_id for item in hala_fem_workflow_contracts()),
        integration_targets=_FEM_INTEGRATION_TARGETS,
        related_capabilities=(
            "foundation_stage_deliverables",
            "formal_variational_task_sheet",
            "formal_variational_workspace_entry",
            "workflow_pde_modeling_and_weak_boundary_confirmation",
            "workflow_geometry_mesh_and_material_asset_loading",
            "workflow_discretization_strategy_and_solver_configuration",
        ),
        reference_profiles=(),
        required_assets=(
            HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
            HALA_FEM_TASK_SHEET_FILE_ASSET,
            HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
            HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET,
            HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET,
        ),
        sections=sections,
        diagnostics=_hala_fem_foundation_document_diagnostics(
            "public_workflow_guide.weak_form_variational_framework",
            category="public_workflow_guide",
            asset_path=HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET,
        ),
        asset_path=HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET,
    )


@lru_cache(maxsize=1)
def hala_fem_reference_workflow_guide() -> FemFoundationDocument:
    workflow_mapping = []
    for workflow in hala_fem_workflow_contracts():
        workflow_mapping.append(
            {
                "workflow_id": workflow.workflow_id,
                "display_name": workflow.display_name,
                "required_objects": list(workflow.required_objects),
                "outputs": list(workflow.outputs),
                "reference_usage": {
                    "comsol_multiphysics_workflow_reference": (
                        "workflow organization and migration wording only"
                    ),
                    "ansys_mechanical_capability_threshold": (
                        "capability thresholds and comparison language only"
                    ),
                    "fenicsx_result_interpretation_threshold": (
                        "template and result-interpretation calibration only"
                    ),
                },
            }
        )
    sections = {
        "workflow_mapping": workflow_mapping,
        "public_entry_assets": [
            HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET,
            HALA_FEM_TASK_SHEET_FILE_ASSET,
            HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
            "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example",
            "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction",
        ],
        "reference_boundaries": _plain_value(hala_fem_external_bridges()),
        "role_targets": [
            {
                "role": "finite_element_application_researcher",
                "primary_assets": [
                    "task.fem.weak_form.teaching.001",
                    "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example",
                ],
            },
            {
                "role": "finite_element_algorithm_engineer",
                "primary_assets": [
                    "task.fem.mesh_research.001",
                    "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction",
                ],
            },
        ],
    }
    return FemFoundationDocument(
        document_id="reference_workflow_guide.weak_form_variational_framework",
        display_name="Weak Form Reference Workflow Guide",
        category="reference_workflow_guide",
        stage=FemStage.FOUNDATION_FREEZE,
        commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
        summary=(
            "Documents how HaLa's self-developed FEM workflow maps to COMSOL, Ansys Mechanical, and "
            "FEniCSx reference boundaries without turning those projects into the default runtime."
        ),
        workflow_lanes=tuple(item.workflow_id for item in hala_fem_workflow_contracts()),
        integration_targets=_FEM_INTEGRATION_TARGETS,
        related_capabilities=(
            "comsol_workflow_migration_reference",
            "ansys_mechanical_capability_threshold",
            "fenicsx_result_interpretation_threshold",
        ),
        reference_profiles=_FEM_REFERENCE_PROFILES,
        required_assets=(
            HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET,
            HALA_FEM_TASK_SHEET_FILE_ASSET,
            HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
            HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
        ),
        sections=sections,
        diagnostics=_hala_fem_foundation_document_diagnostics(
            "reference_workflow_guide.weak_form_variational_framework",
            category="reference_workflow_guide",
            asset_path=HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET,
        ),
        asset_path=HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET,
    )


@lru_cache(maxsize=1)
def hala_fem_hardware_promotion_plan() -> FemFoundationDocument:
    promotion_rules = tuple(
        item
        for item in hala_fem_capability_promotion_rules()
        if item.capability_id.endswith("_evaluation")
    )
    sections = {
        "baseline_lane": "python_dense_reference",
        "evaluation_samples": [item.sample_id for item in hala_fem_regression_sample_packs()],
        "candidate_lanes": [
            {
                "hardware_lane": "avx2_element_integration_batch",
                "capability_id": "avx2_element_integration_batch_evaluation",
                "target_stage": FemStage.PERFORMANCE_CLOSURE.value,
                "must_preserve_metrics": [
                    "solver_residual_ratio",
                    "reference_error_ratio",
                    "peak_storage_bytes_per_dof",
                ],
            },
            {
                "hardware_lane": "avx512_assembly_sparse_batch",
                "capability_id": "avx512_assembly_and_sparse_solver_evaluation",
                "target_stage": FemStage.PERFORMANCE_CLOSURE.value,
                "must_preserve_metrics": [
                    "solver_residual_ratio",
                    "reference_error_ratio",
                    "peak_storage_bytes_per_dof",
                ],
            },
            {
                "hardware_lane": "cuda_element_integration_postprocess",
                "capability_id": "cuda_element_integration_and_postprocess_evaluation",
                "target_stage": FemStage.PERFORMANCE_CLOSURE.value,
                "must_preserve_metrics": [
                    "solver_residual_ratio",
                    "reference_error_ratio",
                ],
            },
        ],
        "promotion_rules": _plain_value(promotion_rules),
        "promotion_policy": {
            "user_experience_gate": (
                "promote a hardware lane only when the observed gain changes user-facing turnaround time"
            ),
            "shared_runtime_gate": (
                "hardware work may not introduce a private error model, private cache policy, or private "
                "tensor/sparse operator outlet"
            ),
        },
    }
    return FemFoundationDocument(
        document_id="hardware_promotion_plan.weak_form_variational_framework",
        display_name="Weak Form Hardware Promotion Plan",
        category="hardware_promotion_plan",
        stage=FemStage.FOUNDATION_FREEZE,
        commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
        summary=(
            "Freezes the evidence path, no-regression metrics, and stage gate that AVX2, AVX-512, and "
            "CUDA acceleration work must pass before becoming a public commitment."
        ),
        workflow_lanes=("discretization_strategy_and_solver_configuration",),
        integration_targets=_FEM_INTEGRATION_TARGETS,
        related_capabilities=tuple(item.capability_id for item in promotion_rules),
        reference_profiles=("ansys_mechanical_capability_threshold",),
        required_assets=(
            HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET,
            "assembly_and_solver_cache_pack/assembly_solve_cache_pack",
            "multiphysics_regression_sample_pack/acceptance_report",
        ),
        sections=sections,
        diagnostics=_hala_fem_foundation_document_diagnostics(
            "hardware_promotion_plan.weak_form_variational_framework",
            category="hardware_promotion_plan",
            asset_path=HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
        ),
        asset_path=HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
    )


@lru_cache(maxsize=1)
def hala_fem_external_bridge_exit_plan() -> FemFoundationDocument:
    bridge_rules = tuple(
        item
        for item in hala_fem_capability_promotion_rules()
        if item.capability_id in {"comsol_workflow_migration_reference", "external_bridge_exit_plan"}
    )
    sections = {
        "bridge_policy": dict(_FEM_EXTERNAL_BRIDGE_POLICY),
        "bridge_inventory": _plain_value(hala_fem_external_bridges()),
        "retirement_rules": _plain_value(bridge_rules),
        "public_workflow_entry_assets": [
            HALA_FEM_TASK_SHEET_FILE_ASSET,
            HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
            "pde_fem_result_object_pack",
            "assembly_and_solver_cache_pack",
            "multiphysics_regression_sample_pack",
        ],
        "exit_checklist": [
            "every public workflow must load HaLa-owned weak_form_object, variational_formulation_archive, constraint_record, and interpretation_report assets",
            "no public workflow may dispatch through COMSOL or FEniCS runtime assets",
            "comparison references from Ansys Mechanical and FEniCSx remain threshold-only and interpretation-only inputs",
        ],
    }
    return FemFoundationDocument(
        document_id="external_bridge_exit_plan.weak_form_variational_framework",
        display_name="Weak Form External Bridge Exit Plan",
        category="external_bridge_exit_plan",
        stage=FemStage.FOUNDATION_FREEZE,
        commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
        summary=(
            "Freezes the allowed scope, replacement route, and exit checklist for temporary external "
            "runtime or format bridges before first usable promotion."
        ),
        workflow_lanes=tuple(item.workflow_id for item in hala_fem_workflow_contracts()),
        integration_targets=_FEM_INTEGRATION_TARGETS,
        related_capabilities=(
            "comsol_workflow_migration_reference",
            "external_bridge_exit_plan",
        ),
        reference_profiles=("comsol_multiphysics_workflow_reference",),
        required_assets=(
            HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET,
            HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET,
            HALA_FEM_TASK_SHEET_FILE_ASSET,
            HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
        ),
        sections=sections,
        diagnostics=_hala_fem_foundation_document_diagnostics(
            "external_bridge_exit_plan.weak_form_variational_framework",
            category="external_bridge_exit_plan",
            asset_path=HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
        ),
        asset_path=HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
    )


@lru_cache(maxsize=1)
def hala_fem_foundation_documents() -> Tuple[FemFoundationDocument, ...]:
    return (
        hala_fem_diagnostic_contract(),
        hala_fem_performance_baseline(),
        hala_fem_public_workflow_guide(),
        hala_fem_reference_workflow_guide(),
        hala_fem_hardware_promotion_plan(),
        hala_fem_external_bridge_exit_plan(),
    )


def hala_fem_foundation_document_find(
    identifier: str | Path,
) -> Optional[FemFoundationDocument]:
    key = str(identifier).strip().replace("\\", "/")
    if not key:
        return None

    for document in hala_fem_foundation_documents():
        if key in (
            document.document_id,
            document.category,
            document.asset_path,
            Path(document.asset_path).name,
        ):
            return document
    return None


def hala_fem_load_foundation_document(
    identifier: str | Path,
    *,
    root: str | Path | None = None,
) -> FemFoundationDocument:
    document = hala_fem_foundation_document_find(identifier)
    if document is None:
        raise KeyError(f"unknown FEM foundation document {identifier!r}")
    return hala_fem_load_formal_asset(document.asset_path, root=root)


@lru_cache(maxsize=1)
def hala_fem_task_sheet() -> Tuple[FemTaskSheetEntry, ...]:
    return (
        FemTaskSheetEntry(
            task_id="task.fem.weak_form.teaching.001",
            title="Weak Form Teaching Example",
            scenario="weak_form_and_variational_framework_teaching_example",
            primary_role="finite_element_application_researcher",
            workflow_lanes=(
                "pde_modeling_and_weak_boundary_confirmation",
                "geometry_mesh_and_material_asset_loading",
                "discretization_strategy_and_solver_configuration",
            ),
            required_outputs=(
                "weak_form_object",
                "variational_formulation_archive",
                "constraint_record",
                "interpretation_report",
                "result_object_pack",
                "assembly_solve_cache_pack",
                "workspace_entry",
            ),
            asset_paths=(
                "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example",
                "pde_fem_result_object_pack/result_object_pack/teaching_example",
                "assembly_and_solver_cache_pack/assembly_solve_cache_pack/teaching_example",
                "desktop_shell.workspace/variational_workspace_entry",
            ),
            acceptance_case_ids=("acceptance_case.fem_variational_teaching_example",),
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="comsol_multiphysics_workflow_reference",
            diagnostics=(
                DiagnosticRecord(
                    code="HALA_FEM_TASK_TEACHING_PUBLIC",
                    severity=DiagnosticSeverity.INFO,
                    message="teaching task is frozen as a public workflow entry for the application researcher role",
                    context={"task_id": "task.fem.weak_form.teaching.001"},
                ),
            ),
        ),
        FemTaskSheetEntry(
            task_id="task.fem.mesh_research.001",
            title="Mesh And Element Research Reproduction",
            scenario="mesh_and_element_management_research_reproduction",
            primary_role="finite_element_algorithm_engineer",
            workflow_lanes=(
                "pde_modeling_and_weak_boundary_confirmation",
                "geometry_mesh_and_material_asset_loading",
                "discretization_strategy_and_solver_configuration",
            ),
            required_outputs=(
                "weak_form_object",
                "variational_formulation_archive",
                "constraint_record",
                "interpretation_report",
                "result_object_pack",
                "assembly_solve_cache_pack",
                "workspace_entry",
            ),
            asset_paths=(
                "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction",
                "pde_fem_result_object_pack/result_object_pack/research_reproduction",
                "assembly_and_solver_cache_pack/assembly_solve_cache_pack/research_reproduction",
                "desktop_shell.workspace/variational_workspace_entry",
            ),
            acceptance_case_ids=("acceptance_case.fem_variational_research_patch_test",),
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="fenicsx_result_interpretation_threshold",
            diagnostics=(
                DiagnosticRecord(
                    code="HALA_FEM_TASK_RESEARCH_PUBLIC",
                    severity=DiagnosticSeverity.INFO,
                    message="research reproduction task is frozen as a public workflow entry for the algorithm engineer role",
                    context={"task_id": "task.fem.mesh_research.001"},
                ),
            ),
        ),
    )


def hala_fem_task_sheet_find(task_id: str) -> Optional[FemTaskSheetEntry]:
    return _find_by_attr(hala_fem_task_sheet(), "task_id", task_id)


@lru_cache(maxsize=1)
def hala_fem_acceptance_cases() -> Tuple[FemAcceptanceCase, ...]:
    thresholds = {
        "formal_object_coverage_ratio": 1.0,
        "workflow_coverage_ratio": 1.0,
        "solver_residual_ratio": 1.0e-9,
        "reference_error_ratio": 1.0e-10,
        "condition_estimate": 1.0e10,
        "peak_storage_bytes_per_dof": 32768.0,
    }
    return (
        FemAcceptanceCase(
            case_id="acceptance_case.fem_variational_teaching_example",
            stage=FemStage.FOUNDATION_FREEZE,
            scenario="scalar diffusion teaching example",
            workflow_lanes=(
                "pde_modeling_and_weak_boundary_confirmation",
                "geometry_mesh_and_material_asset_loading",
                "discretization_strategy_and_solver_configuration",
            ),
            sample_id="fem_variational_teaching_example",
            required_objects=(
                "weak_form_object",
                "variational_formulation_archive",
                "constraint_record",
                "interpretation_report",
            ),
            thresholds=thresholds,
            public=True,
            reference_profile="comsol_multiphysics_workflow_reference",
            result_asset_path="pde_fem_result_object_pack/result_object_pack/teaching_example",
            cache_asset_path="assembly_and_solver_cache_pack/assembly_solve_cache_pack/teaching_example",
        ),
        FemAcceptanceCase(
            case_id="acceptance_case.fem_variational_research_patch_test",
            stage=FemStage.FOUNDATION_FREEZE,
            scenario="linear elasticity patch-test research reproduction",
            workflow_lanes=(
                "pde_modeling_and_weak_boundary_confirmation",
                "geometry_mesh_and_material_asset_loading",
                "discretization_strategy_and_solver_configuration",
            ),
            sample_id="fem_variational_research_patch_test",
            required_objects=(
                "weak_form_object",
                "variational_formulation_archive",
                "constraint_record",
                "interpretation_report",
            ),
            thresholds=thresholds,
            public=True,
            reference_profile="fenicsx_result_interpretation_threshold",
            result_asset_path="pde_fem_result_object_pack/result_object_pack/research_reproduction",
            cache_asset_path="assembly_and_solver_cache_pack/assembly_solve_cache_pack/research_reproduction",
        ),
    )


def hala_fem_acceptance_case_find(case_id: str) -> Optional[FemAcceptanceCase]:
    return _find_by_attr(hala_fem_acceptance_cases(), "case_id", case_id)


@lru_cache(maxsize=1)
def hala_fem_foundation_packet() -> FemFoundationPacket:
    surface_packet = python_surface_backend_packet("fem", _FEM_PUBLIC_OPERATIONS)
    shared_reuse_points = hala_fem_shared_foundation_reuse_points()
    diagnostics = list(surface_packet.diagnostics)
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_FEM_SHARED_DIAGNOSTIC_TAGS",
            severity=DiagnosticSeverity.INFO,
            message="fem variational foundation reuses the shared runtime diagnostic model",
            context={"runtime_alignment": list(_FEM_RUNTIME_ALIGNMENT)},
        )
    )
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_FEM_EXTERNAL_BRIDGE_VALIDATION_ONLY",
            severity=DiagnosticSeverity.INFO,
            message="external FEM bridges remain validation-only until the self-developed foundation objects own the public workflow",
            context=dict(_FEM_EXTERNAL_BRIDGE_POLICY),
        )
    )
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_FEM_SHARED_REUSE_POINTS_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="foundation freeze formalizes shared runtime, memory, container, and numeric reuse points for the FEM variational surface",
            context={
                "reuse_ids": [item.reuse_id for item in shared_reuse_points],
                "foundation_assets": [item.foundation_asset for item in shared_reuse_points],
            },
        )
    )
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_FEM_FOUNDATION_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="weak-form and variational foundation packet freezes formal objects, asset packs, task sheets, acceptance cases, deliverables, and public samples",
            context={
                "capability_contracts": [item.capability_id for item in hala_fem_capability_contracts()],
                "formal_objects": [item.object_id for item in hala_fem_formal_objects()],
                "formal_asset_packs": [item.pack_id for item in hala_fem_formal_asset_packs()],
                "shared_foundation_reuse_points": [item.reuse_id for item in shared_reuse_points],
                "foundation_documents": [item.document_id for item in hala_fem_foundation_documents()],
                "task_sheet": [item.task_id for item in hala_fem_task_sheet()],
                "acceptance_cases": [item.case_id for item in hala_fem_acceptance_cases()],
                "stage_deliverables": [item.deliverable_id for item in hala_fem_stage_deliverables()],
            },
        )
    )
    return FemFoundationPacket(
        packet=HALA_FEM_FOUNDATION_PACKET,
        stage=FemStage.FOUNDATION_FREEZE,
        surface_packet=surface_packet,
        version_semantics=HALA_FEM_FOUNDATION_VERSION_SEMANTICS,
        public_capabilities=_FEM_PUBLIC_CAPABILITIES,
        internal_validation_capabilities=_FEM_INTERNAL_VALIDATION_CAPABILITIES,
        capability_contracts=hala_fem_capability_contracts(),
        formal_objects=hala_fem_formal_objects(),
        formal_asset_packs=hala_fem_formal_asset_packs(),
        workflows=hala_fem_workflow_contracts(),
        acceptance_gates=hala_fem_acceptance_gates(),
        task_sheet=hala_fem_task_sheet(),
        acceptance_cases=hala_fem_acceptance_cases(),
        template_assets=hala_fem_template_assets(),
        stage_deliverables=hala_fem_stage_deliverables(),
        external_bridges=hala_fem_external_bridges(),
        capability_promotion_rules=hala_fem_capability_promotion_rules(),
        shared_foundation_reuse_points=shared_reuse_points,
        runtime_alignment=_FEM_RUNTIME_ALIGNMENT,
        integration_targets=_FEM_INTEGRATION_TARGETS,
        reference_profiles=_FEM_REFERENCE_PROFILES,
        hardware_evaluation_lanes=_FEM_HARDWARE_EVALUATION_LANES,
        external_bridge_policy=_FEM_EXTERNAL_BRIDGE_POLICY,
        diagnostics=tuple(diagnostics),
    )


def hala_fem_make_rectangular_tri_mesh(nx: int, ny: int, lx: float = 1.0, ly: float = 1.0) -> FEMesh:
    if nx < 1 or ny < 1:
        raise ValueError("nx and ny must be positive")

    nodes = np.zeros(((nx + 1) * (ny + 1), 2), dtype=np.float64)
    elements = np.zeros((2 * nx * ny, 3), dtype=np.int64)

    for j in range(ny + 1):
        for i in range(nx + 1):
            idx = j * (nx + 1) + i
            nodes[idx, 0] = lx * float(i) / float(nx)
            nodes[idx, 1] = ly * float(j) / float(ny)

    for j in range(ny):
        for i in range(nx):
            n0 = j * (nx + 1) + i
            n1 = n0 + 1
            n2 = n0 + (nx + 1)
            n3 = n2 + 1
            e = 2 * (j * nx + i)
            elements[e, :] = (n0, n1, n3)
            elements[e + 1, :] = (n0, n3, n2)

    return FEMesh(nodes=nodes, elements=elements, element_type="tri3")


def hala_fem_make_weak_form_object(
    *,
    object_id: str,
    display_name: str,
    pde_family: str,
    domain_dim: int,
    unknown_fields: Sequence[str],
    test_fields: Sequence[str],
    coefficient_fields: Sequence[str],
    term_sequence: Sequence[FemWeakFormTerm],
    boundary_channels: Sequence[str],
    workflow_ids: Sequence[str],
    commitment: FemCommitmentLevel = FemCommitmentLevel.PUBLIC_MAINLINE,
    diagnostic_tags: Sequence[str] = (),
    diagnostics: Sequence[DiagnosticRecord] = (),
) -> FemWeakFormObject:
    commitment = FemCommitmentLevel(commitment)
    object_id = _validate_identifier(
        object_id,
        field_name="object_id",
        prefix="weak_form_object.",
    )
    display_name = str(display_name).strip()
    if not display_name:
        raise ValueError("display_name must be non-empty")
    pde_family = str(pde_family).strip()
    if not pde_family:
        raise ValueError("pde_family must be non-empty")
    if int(domain_dim) < 1:
        raise ValueError("domain_dim must be a positive integer")
    unknown_fields = _normalize_string_collection(unknown_fields, field_name="unknown_fields")
    test_fields = _normalize_string_collection(test_fields, field_name="test_fields")
    coefficient_fields = _normalize_string_collection(
        coefficient_fields,
        field_name="coefficient_fields",
        allow_empty=True,
    )
    workflow_ids = _validate_public_workflow_ids(
        workflow_ids,
        require_full_coverage=commitment == FemCommitmentLevel.PUBLIC_MAINLINE,
    )
    boundary_channels = _validate_boundary_channels(boundary_channels)
    diagnostic_tags = _validate_diagnostic_tags(
        diagnostic_tags,
        field_name="diagnostic_tags",
        require_runtime_alignment=commitment == FemCommitmentLevel.PUBLIC_MAINLINE,
    )
    term_sequence = _validate_term_sequence(
        term_sequence,
        unknown_fields=unknown_fields,
        test_fields=test_fields,
        coefficient_fields=coefficient_fields,
        require_runtime_alignment=commitment == FemCommitmentLevel.PUBLIC_MAINLINE,
    )
    return FemWeakFormObject(
        object_id=object_id,
        display_name=display_name,
        pde_family=pde_family,
        domain_dim=int(domain_dim),
        unknown_fields=unknown_fields,
        test_fields=test_fields,
        coefficient_fields=coefficient_fields,
        term_sequence=term_sequence,
        boundary_channels=boundary_channels,
        workflow_ids=workflow_ids,
        diagnostic_tags=diagnostic_tags,
        commitment=commitment,
        diagnostics=tuple(diagnostics),
    )


def hala_fem_make_variational_archive(
    *,
    archive_id: str,
    weak_form_id: str,
    formulation_kind: str,
    pde_model_ref: str,
    mesh_asset_ref: str,
    material_asset_ref: str,
    discretization_ref: str,
    solver_config_ref: str,
    assembly_route: str,
    diagnostics: Sequence[DiagnosticRecord] = (),
) -> FemVariationalFormulationArchive:
    archive_id = _validate_identifier(
        archive_id,
        field_name="archive_id",
        prefix="variational_formulation_archive.",
    )
    weak_form_id = _validate_identifier(
        weak_form_id,
        field_name="weak_form_id",
        prefix="weak_form_object.",
    )
    formulation_kind = str(formulation_kind).strip()
    if not formulation_kind:
        raise ValueError("formulation_kind must be non-empty")
    pde_model_ref = str(pde_model_ref).strip()
    if not pde_model_ref:
        raise ValueError("pde_model_ref must be non-empty")
    mesh_asset_ref = str(mesh_asset_ref).strip()
    if not mesh_asset_ref:
        raise ValueError("mesh_asset_ref must be non-empty")
    material_asset_ref = str(material_asset_ref).strip()
    if not material_asset_ref:
        raise ValueError("material_asset_ref must be non-empty")
    discretization_ref = str(discretization_ref).strip()
    if not discretization_ref:
        raise ValueError("discretization_ref must be non-empty")
    solver_config_ref = str(solver_config_ref).strip()
    if not solver_config_ref:
        raise ValueError("solver_config_ref must be non-empty")
    assembly_route = str(assembly_route).strip()
    if assembly_route not in _FEM_HARDWARE_EVALUATION_LANES:
        raise ValueError(
            "assembly_route must use a registered self-hosted FEM route during foundation freeze"
        )
    return FemVariationalFormulationArchive(
        archive_id=archive_id,
        weak_form_id=weak_form_id,
        formulation_kind=formulation_kind,
        pde_model_ref=pde_model_ref,
        mesh_asset_ref=mesh_asset_ref,
        material_asset_ref=material_asset_ref,
        discretization_ref=discretization_ref,
        solver_config_ref=solver_config_ref,
        assembly_route=assembly_route,
        hardware_evaluation_lanes=_FEM_HARDWARE_EVALUATION_LANES,
        reference_profiles=_FEM_REFERENCE_PROFILES,
        integration_targets=_FEM_INTEGRATION_TARGETS,
        diagnostics=tuple(diagnostics),
    )


def hala_fem_make_constraint_record(
    *,
    record_id: str,
    weak_form_id: str,
    constraint_kind: FemConstraintKind,
    boundary_scope: str,
    target_field: str,
    component: int,
    enforcement: str,
    value_expression: str,
    reference_values: Sequence[float],
    workflow_id: str,
    commitment: FemCommitmentLevel = FemCommitmentLevel.PUBLIC_MAINLINE,
    diagnostic_tags: Sequence[str] = (),
    diagnostics: Sequence[DiagnosticRecord] = (),
) -> FemConstraintRecord:
    commitment = FemCommitmentLevel(commitment)
    record_id = _validate_identifier(
        record_id,
        field_name="record_id",
        prefix="constraint_record.",
    )
    weak_form_id = _validate_identifier(
        weak_form_id,
        field_name="weak_form_id",
        prefix="weak_form_object.",
    )
    boundary_scope = str(boundary_scope).strip()
    if not boundary_scope:
        raise ValueError("boundary_scope must be non-empty")
    target_field = str(target_field).strip()
    if not target_field:
        raise ValueError("target_field must be non-empty")
    if int(component) < 0:
        raise ValueError("component must be a non-negative integer")
    enforcement = str(enforcement).strip()
    if not enforcement:
        raise ValueError("enforcement must be non-empty")
    value_expression = str(value_expression).strip()
    if not value_expression:
        raise ValueError("value_expression must be non-empty")
    reference_values = tuple(float(item) for item in reference_values)
    if not reference_values:
        raise ValueError("reference_values must contain at least one value")
    workflow_id = _validate_public_workflow_ids((workflow_id,), require_full_coverage=False)[0]
    diagnostic_tags = _validate_diagnostic_tags(
        diagnostic_tags,
        field_name="diagnostic_tags",
        require_runtime_alignment=commitment == FemCommitmentLevel.PUBLIC_MAINLINE,
    )
    return FemConstraintRecord(
        record_id=record_id,
        weak_form_id=weak_form_id,
        constraint_kind=constraint_kind,
        boundary_scope=boundary_scope,
        target_field=target_field,
        component=int(component),
        enforcement=enforcement,
        value_expression=value_expression,
        reference_values=reference_values,
        workflow_id=workflow_id,
        diagnostic_tags=diagnostic_tags,
        commitment=commitment,
        diagnostics=tuple(diagnostics),
    )


def hala_fem_make_interpretation_report(
    *,
    report_id: str,
    weak_form_id: str,
    archive_id: str,
    sample_id: str,
    summary_tags: Sequence[str],
    metrics: Mapping[str, float],
    diagnostics: Sequence[DiagnosticRecord] = (),
) -> FemInterpretationReport:
    report_id = _validate_identifier(
        report_id,
        field_name="report_id",
        prefix="interpretation_report.",
    )
    weak_form_id = _validate_identifier(
        weak_form_id,
        field_name="weak_form_id",
        prefix="weak_form_object.",
    )
    archive_id = _validate_identifier(
        archive_id,
        field_name="archive_id",
        prefix="variational_formulation_archive.",
    )
    sample_id = str(sample_id).strip()
    if not sample_id:
        raise ValueError("sample_id must be non-empty")
    summary_tags = _normalize_string_collection(summary_tags, field_name="summary_tags")
    metric_keys = _ordered_unique_strings(tuple(str(key) for key in metrics))
    missing_metric_ids = tuple(
        metric_id for metric_id in _FEM_REQUIRED_INTERPRETATION_METRIC_IDS if metric_id not in metric_keys
    )
    extra_metric_ids = tuple(
        metric_id for metric_id in metric_keys if metric_id not in _FEM_REQUIRED_INTERPRETATION_METRIC_IDS
    )
    if missing_metric_ids or extra_metric_ids:
        details = []
        if missing_metric_ids:
            details.append("missing=" + ",".join(missing_metric_ids))
        if extra_metric_ids:
            details.append("extra=" + ",".join(extra_metric_ids))
        raise ValueError(
            "metrics must match the frozen interpretation metric set ("
            + "; ".join(details)
            + ")"
        )
    normalized_metrics = {
        metric_id: _validate_non_negative_metric(metric_id, metrics[metric_id])
        for metric_id in _FEM_REQUIRED_INTERPRETATION_METRIC_IDS
    }
    thresholds = {key: float(rule[1]) for key, rule in _FEM_METRIC_RULES.items()}
    report_diagnostics = list(diagnostics)
    for metric_id, value in normalized_metrics.items():
        diagnostic = _diagnostic_for_metric(metric_id, value)
        if diagnostic is not None:
            report_diagnostics.append(diagnostic)

    functional_score = min(
        _metric_score("formal_object_coverage_ratio", normalized_metrics["formal_object_coverage_ratio"]),
        _metric_score("workflow_coverage_ratio", normalized_metrics["workflow_coverage_ratio"]),
    )
    numerical_score = min(
        _metric_score("solver_residual_ratio", normalized_metrics["solver_residual_ratio"]),
        _metric_score("reference_error_ratio", normalized_metrics["reference_error_ratio"]),
        _metric_score("condition_estimate", normalized_metrics["condition_estimate"]),
    )
    performance_score = _metric_score(
        "peak_storage_bytes_per_dof",
        normalized_metrics["peak_storage_bytes_per_dof"],
    )
    accepted = all(_metric_passes(metric_id, value) for metric_id, value in normalized_metrics.items())

    return FemInterpretationReport(
        report_id=report_id,
        weak_form_id=weak_form_id,
        archive_id=archive_id,
        sample_id=sample_id,
        summary_tags=summary_tags,
        metrics=normalized_metrics,
        thresholds=thresholds,
        functional_completeness_score=float(functional_score),
        numerical_stability_score=float(numerical_score),
        performance_headroom_score=float(performance_score),
        accepted=bool(accepted),
        diagnostics=tuple(report_diagnostics),
    )


def _assemble_scalar_diffusion(
    mesh: FEMesh,
    conductivity: float | np.ndarray,
    source_value: float,
    neumann_edges: Sequence[Tuple[int, int, float]] = (),
    robin_edges: Sequence[Tuple[int, int, float, float]] = (),
) -> Tuple[np.ndarray, np.ndarray]:
    element = get_element(mesh.element_type)
    n_nodes = int(mesh.n_nodes)
    stiffness = np.zeros((n_nodes, n_nodes), dtype=np.float64)
    load = np.zeros(n_nodes, dtype=np.float64)

    conductivity_matrix = np.asarray(conductivity, dtype=np.float64)
    if conductivity_matrix.ndim == 0:
        conductivity_matrix = np.eye(mesh.n_dim, dtype=np.float64) * float(conductivity_matrix)

    quadrature_points, quadrature_weights = element.default_quadrature()
    for conn in np.asarray(mesh.elements, dtype=np.int64):
        coords = np.asarray(mesh.nodes[conn], dtype=np.float64)
        ke = np.zeros((element.n_nodes, element.n_nodes), dtype=np.float64)
        fe = np.zeros(element.n_nodes, dtype=np.float64)
        for point, weight in zip(quadrature_points, quadrature_weights):
            shape = element.shape_functions(point)
            dshape = element.shape_derivatives(point)
            jacobian = dshape @ coords
            det_j = float(abs(np.linalg.det(jacobian)))
            grad = np.linalg.solve(jacobian, dshape)
            ke += float(weight) * det_j * (grad.T @ conductivity_matrix @ grad)
            fe += float(weight) * det_j * float(source_value) * shape
        for local_i, global_i in enumerate(conn):
            load[int(global_i)] += fe[local_i]
            for local_j, global_j in enumerate(conn):
                stiffness[int(global_i), int(global_j)] += ke[local_i, local_j]

    for n0, n1, value in neumann_edges:
        p0 = np.asarray(mesh.nodes[int(n0)], dtype=np.float64)
        p1 = np.asarray(mesh.nodes[int(n1)], dtype=np.float64)
        length = float(np.linalg.norm(p1 - p0))
        edge_load = 0.5 * length * float(value) * np.array([1.0, 1.0], dtype=np.float64)
        load[int(n0)] += edge_load[0]
        load[int(n1)] += edge_load[1]

    for n0, n1, reaction, boundary_value in robin_edges:
        p0 = np.asarray(mesh.nodes[int(n0)], dtype=np.float64)
        p1 = np.asarray(mesh.nodes[int(n1)], dtype=np.float64)
        length = float(np.linalg.norm(p1 - p0))
        edge_stiffness = (
            (length * float(reaction) / 6.0)
            * np.array([[2.0, 1.0], [1.0, 2.0]], dtype=np.float64)
        )
        edge_load = 0.5 * length * float(boundary_value) * np.array([1.0, 1.0], dtype=np.float64)
        edge_nodes = (int(n0), int(n1))
        for local_i, global_i in enumerate(edge_nodes):
            load[global_i] += edge_load[local_i]
            for local_j, global_j in enumerate(edge_nodes):
                stiffness[global_i, global_j] += edge_stiffness[local_i, local_j]

    return stiffness, load


def _solve_scalar_diffusion_case(
    mesh: FEMesh,
    dirichlet_bcs: Sequence[AssemblyDirichletBC],
    *,
    conductivity: float = 1.0,
    source_value: float = 0.0,
    neumann_edges: Sequence[Tuple[int, int, float]] = (),
    robin_edges: Sequence[Tuple[int, int, float, float]] = (),
) -> Dict[str, Any]:
    stiffness, load = _assemble_scalar_diffusion(
        mesh,
        conductivity=conductivity,
        source_value=source_value,
        neumann_edges=neumann_edges,
        robin_edges=robin_edges,
    )
    reduced_stiffness, reduced_load, free_dofs = apply_dirichlet_elimination(
        stiffness,
        load,
        list(dirichlet_bcs),
        1,
    )
    solution = np.zeros(int(mesh.n_nodes), dtype=np.float64)
    for bc in dirichlet_bcs:
        solution[int(bc.node)] = float(bc.value)
    if reduced_stiffness.size > 0:
        solution[free_dofs] = np.linalg.solve(reduced_stiffness, reduced_load)

    if len(free_dofs) > 0:
        solution_free = solution[free_dofs]
        reduced_residual = reduced_stiffness @ solution_free - reduced_load
        reduced_scale = max(
            np.linalg.norm(reduced_load),
            np.linalg.norm(reduced_stiffness @ solution_free),
            1.0,
        )
        residual_ratio = float(np.linalg.norm(reduced_residual) / reduced_scale)
    else:
        residual_ratio = 0.0
    peak_storage = _dense_peak_storage_bytes(stiffness, load, solution, reduced_stiffness, reduced_load)

    return {
        "stiffness": stiffness,
        "load": load,
        "solution": solution,
        "free_dofs": np.asarray(free_dofs, dtype=np.int64),
        "residual_ratio": residual_ratio,
        "condition_estimate": _matrix_condition_estimate(reduced_stiffness),
        "estimated_peak_storage_bytes": peak_storage,
        "nnz_estimate": _nnz_estimate(stiffness),
    }


def _solve_linear_elasticity_case(
    mesh: FEMesh,
    dirichlet_bcs: Sequence[AssemblyDirichletBC],
    *,
    constitutive: np.ndarray,
    body_force: Sequence[float] | np.ndarray = (0.0, 0.0),
    thickness: float = 1.0,
) -> Dict[str, Any]:
    body_force_vector = np.asarray(body_force, dtype=np.float64)
    stiffness = assemble_stiffness(mesh, constitutive, thickness=thickness)
    load = assemble_load_vector(mesh, body_force=body_force_vector)
    reduced_stiffness, reduced_load, free_dofs = apply_dirichlet_elimination(
        stiffness,
        load,
        list(dirichlet_bcs),
        mesh.n_dim,
    )
    result = solve_static(
        mesh,
        constitutive,
        list(dirichlet_bcs),
        neumann_bcs=None,
        body_force=body_force_vector,
        thickness=thickness,
    )
    solution = np.asarray(result["displacements"], dtype=np.float64)
    flat_solution = solution.reshape(-1)

    if len(free_dofs) > 0:
        solution_free = flat_solution[free_dofs]
        reduced_residual = reduced_stiffness @ solution_free - reduced_load
        reduced_scale = max(
            np.linalg.norm(reduced_load),
            np.linalg.norm(reduced_stiffness @ solution_free),
            1.0,
        )
        residual_ratio = float(np.linalg.norm(reduced_residual) / reduced_scale)
    else:
        residual_ratio = 0.0
    peak_storage = _dense_peak_storage_bytes(
        stiffness,
        load,
        solution,
        reduced_stiffness,
        reduced_load,
    )

    return {
        "stiffness": stiffness,
        "load": load,
        "solution": solution,
        "free_dofs": np.asarray(free_dofs, dtype=np.int64),
        "residual_ratio": residual_ratio,
        "condition_estimate": _matrix_condition_estimate(reduced_stiffness),
        "estimated_peak_storage_bytes": peak_storage,
        "nnz_estimate": _nnz_estimate(stiffness),
    }


def _boundary_nodes_for_coordinate(mesh: FEMesh, axis: int, value: float) -> Tuple[int, ...]:
    tol = 1.0e-12
    nodes = []
    for index, coordinate in enumerate(np.asarray(mesh.nodes, dtype=np.float64)):
        if abs(float(coordinate[axis]) - float(value)) <= tol:
            nodes.append(int(index))
    return tuple(nodes)


def _hala_fem_boundary_scope_axis_value(
    mesh: FEMesh,
    boundary_scope: str,
) -> Tuple[int, float]:
    scope = str(boundary_scope).strip()
    if not scope:
        raise ValueError("boundary_scope must be non-empty")

    coordinates = np.asarray(mesh.nodes, dtype=np.float64)
    scope_lower = scope.lower()
    if scope_lower.startswith("x="):
        return 0, float(scope[2:])
    if scope_lower.startswith("y="):
        if coordinates.shape[1] < 2:
            raise NotImplementedError(
                "weak-form reference execution requires a 2D mesh for y-axis boundary scopes"
            )
        return 1, float(scope[2:])

    mins = np.min(coordinates, axis=0)
    maxs = np.max(coordinates, axis=0)
    if scope_lower == "left":
        return 0, float(mins[0])
    if scope_lower == "right":
        return 0, float(maxs[0])
    if scope_lower == "bottom":
        if coordinates.shape[1] < 2:
            raise NotImplementedError(
                "weak-form reference execution requires a 2D mesh for bottom boundary aliases"
            )
        return 1, float(mins[1])
    if scope_lower == "top":
        if coordinates.shape[1] < 2:
            raise NotImplementedError(
                "weak-form reference execution requires a 2D mesh for top boundary aliases"
            )
        return 1, float(maxs[1])

    raise NotImplementedError(
        f"unsupported frozen boundary scope {boundary_scope!r} for weak-form reference execution"
    )


def _hala_fem_boundary_edges(mesh: FEMesh) -> Tuple[Tuple[int, int], ...]:
    if str(mesh.element_type).strip().lower() != "tri3":
        raise NotImplementedError(
            "weak-form reference execution currently resolves Neumann boundary edges for tri3 meshes only"
        )

    edge_counts: dict[Tuple[int, int], int] = {}
    for conn in np.asarray(mesh.elements, dtype=np.int64):
        if len(conn) != 3:
            raise NotImplementedError(
                "weak-form reference execution currently resolves Neumann boundary edges for tri3 meshes only"
            )
        local_edges = (
            (int(conn[0]), int(conn[1])),
            (int(conn[1]), int(conn[2])),
            (int(conn[2]), int(conn[0])),
        )
        for n0, n1 in local_edges:
            edge = tuple(sorted((n0, n1)))
            edge_counts[edge] = edge_counts.get(edge, 0) + 1

    return tuple(edge for edge, count in sorted(edge_counts.items()) if count == 1)


def _hala_fem_boundary_edges_for_scope(
    mesh: FEMesh,
    boundary_scope: str,
) -> Tuple[Tuple[int, int], ...]:
    scope = str(boundary_scope).strip()
    if not scope:
        raise ValueError("boundary_scope must be non-empty")
    if "_and_" in scope:
        merged: set[Tuple[int, int]] = set()
        for token in scope.split("_and_"):
            merged.update(_hala_fem_boundary_edges_for_scope(mesh, token))
        return tuple(sorted(merged))

    boundary_edges = _hala_fem_boundary_edges(mesh)
    if scope == "all_boundary_nodes":
        return boundary_edges

    coordinates = np.asarray(mesh.nodes, dtype=np.float64)
    tol = 1.0e-12
    axis, value = _hala_fem_boundary_scope_axis_value(mesh, boundary_scope)

    return tuple(
        edge
        for edge in boundary_edges
        if all(abs(float(coordinates[node, axis]) - value) <= tol for node in edge)
    )


def _hala_fem_boundary_nodes_for_scope(
    mesh: FEMesh,
    boundary_scope: str,
) -> Tuple[int, ...]:
    scope = str(boundary_scope).strip()
    if not scope:
        raise ValueError("boundary_scope must be non-empty")
    if scope == "all_boundary_nodes":
        coordinates = np.asarray(mesh.nodes, dtype=np.float64)
        mins = np.min(coordinates, axis=0)
        maxs = np.max(coordinates, axis=0)
        tol = 1.0e-12
        return tuple(
            int(index)
            for index, point in enumerate(coordinates)
            if any(
                abs(float(point[axis]) - float(mins[axis])) <= tol
                or abs(float(point[axis]) - float(maxs[axis])) <= tol
                for axis in range(coordinates.shape[1])
            )
        )
    if "_and_" in scope:
        merged: set[int] = set()
        for token in scope.split("_and_"):
            merged.update(_hala_fem_boundary_nodes_for_scope(mesh, token))
        return tuple(sorted(merged))
    axis, value = _hala_fem_boundary_scope_axis_value(mesh, boundary_scope)
    return _boundary_nodes_for_coordinate(mesh, axis, value)


def _hala_fem_reference_mesh_for_archive(
    formulation_archive: FemVariationalFormulationArchive,
) -> FEMesh:
    mesh_asset_ref = formulation_archive.mesh_asset_ref
    if mesh_asset_ref == "mesh.unit_square.tri3.4x4":
        return hala_fem_make_rectangular_tri_mesh(4, 4, 1.0, 1.0)
    if mesh_asset_ref == "mesh.rectangle.2x1.tri3.4x2":
        return hala_fem_make_rectangular_tri_mesh(4, 2, 2.0, 1.0)
    raise NotImplementedError(
        f"unsupported frozen reference mesh asset {mesh_asset_ref!r} for weak-form execution"
    )


def _hala_fem_validate_reference_execution_contract(
    weak_form_object: FemWeakFormObject,
    formulation_archive: FemVariationalFormulationArchive,
    constraint_records: Sequence[FemConstraintRecord],
) -> Tuple[FemConstraintRecord, ...]:
    normalized_records = tuple(constraint_records)
    if not normalized_records:
        raise ValueError("constraint_records must contain at least one frozen boundary record")
    if formulation_archive.weak_form_id != weak_form_object.object_id:
        raise ValueError(
            "formulation_archive.weak_form_id must match weak_form_object.object_id"
        )
    if formulation_archive.assembly_route != "python_dense_reference":
        raise NotImplementedError(
            "only the python_dense_reference lane is executable during foundation freeze"
        )
    if not _hala_fem_constraint_record_channels_declared(weak_form_object, normalized_records):
        raise ValueError("constraint_records reference undeclared weak-boundary channels")
    if not _hala_fem_constraint_record_fields_resolve(weak_form_object, normalized_records):
        raise ValueError("constraint_records target unknown weak-form fields")
    if not _hala_fem_constraint_record_workflows_resolve(weak_form_object, normalized_records):
        raise ValueError(
            "constraint_records reference workflows outside the frozen weak-form lanes"
        )
    if not _hala_fem_constraint_record_weak_form_ids_match(weak_form_object, normalized_records):
        raise ValueError("constraint_records must reference the same weak_form_object")
    runtime_diagnostic_reuse = (
        _FEM_RUNTIME_DIAGNOSTIC_TAG in weak_form_object.diagnostic_tags
        and all(
            _FEM_RUNTIME_DIAGNOSTIC_TAG in term.diagnostic_tags
            for term in weak_form_object.term_sequence
        )
        and _hala_fem_constraint_records_share_diagnostic_tag(
            normalized_records,
            _FEM_RUNTIME_DIAGNOSTIC_TAG,
        )
    )
    if not runtime_diagnostic_reuse:
        raise ValueError(
            "weak-form reference execution must retain shared_runtime_error_model diagnostic reuse"
        )
    weak_boundary_diagnostic_reuse = any(
        _FEM_WEAK_BOUNDARY_DIAGNOSTIC_TAG in term.diagnostic_tags
        for term in weak_form_object.term_sequence
    ) or any(
        _FEM_WEAK_BOUNDARY_DIAGNOSTIC_TAG in record.diagnostic_tags
        for record in normalized_records
    )
    if not weak_boundary_diagnostic_reuse:
        raise ValueError(
            "weak-form reference execution must expose the weak_boundary_confirmation diagnostic tag"
        )
    return normalized_records


def _hala_fem_scalar_diffusion_dirichlet_bcs(
    mesh: FEMesh,
    constraint_records: Sequence[FemConstraintRecord],
) -> Tuple[AssemblyDirichletBC, ...]:
    dirichlet_bcs: list[AssemblyDirichletBC] = []
    for record in constraint_records:
        if record.constraint_kind in (
            FemConstraintKind.DEFAULT_NATURAL,
            FemConstraintKind.NEUMANN,
            FemConstraintKind.ROBIN,
        ):
            continue
        if record.constraint_kind != FemConstraintKind.DIRICHLET:
            raise NotImplementedError(
                "scalar diffusion reference execution only supports Dirichlet, Neumann, Robin, and default-natural constraints"
            )
        if record.component != 0:
            raise ValueError("scalar diffusion Dirichlet constraints must target component 0")
        if not record.reference_values:
            raise ValueError("scalar diffusion Dirichlet constraints must provide a reference value")
        for node in _hala_fem_boundary_nodes_for_scope(mesh, record.boundary_scope):
            dirichlet_bcs.append(
                AssemblyDirichletBC(
                    node=node,
                    dof=0,
                    value=float(record.reference_values[0]),
                )
            )
    return tuple(dirichlet_bcs)


def _hala_fem_scalar_diffusion_neumann_edges(
    mesh: FEMesh,
    constraint_records: Sequence[FemConstraintRecord],
) -> Tuple[Tuple[int, int, float], ...]:
    edge_fluxes: dict[Tuple[int, int], float] = {}
    for record in constraint_records:
        if record.constraint_kind in (
            FemConstraintKind.DEFAULT_NATURAL,
            FemConstraintKind.DIRICHLET,
            FemConstraintKind.ROBIN,
        ):
            continue
        if record.constraint_kind != FemConstraintKind.NEUMANN:
            raise NotImplementedError(
                "scalar diffusion reference execution only supports Dirichlet, Neumann, Robin, and default-natural constraints"
            )
        if record.component != 0:
            raise ValueError("scalar diffusion Neumann constraints must target component 0")
        if not record.reference_values:
            raise ValueError("scalar diffusion Neumann constraints must provide a reference value")
        flux = float(record.reference_values[0])
        for edge in _hala_fem_boundary_edges_for_scope(mesh, record.boundary_scope):
            edge_fluxes[edge] = edge_fluxes.get(edge, 0.0) + flux

    return tuple((n0, n1, value) for (n0, n1), value in sorted(edge_fluxes.items()))


def _hala_fem_scalar_diffusion_robin_edges(
    mesh: FEMesh,
    constraint_records: Sequence[FemConstraintRecord],
) -> Tuple[Tuple[int, int, float, float], ...]:
    edge_terms: dict[Tuple[int, int], Tuple[float, float]] = {}
    for record in constraint_records:
        if record.constraint_kind in (
            FemConstraintKind.DEFAULT_NATURAL,
            FemConstraintKind.DIRICHLET,
            FemConstraintKind.NEUMANN,
        ):
            continue
        if record.constraint_kind != FemConstraintKind.ROBIN:
            raise NotImplementedError(
                "scalar diffusion reference execution only supports Dirichlet, Neumann, Robin, and default-natural constraints"
            )
        if record.component != 0:
            raise ValueError("scalar diffusion Robin constraints must target component 0")
        if len(record.reference_values) < 2:
            raise ValueError(
                "scalar diffusion Robin constraints must provide reaction and boundary values"
            )
        reaction = float(record.reference_values[0])
        boundary_value = float(record.reference_values[1])
        for edge in _hala_fem_boundary_edges_for_scope(mesh, record.boundary_scope):
            current_reaction, current_value = edge_terms.get(edge, (0.0, 0.0))
            edge_terms[edge] = (
                current_reaction + reaction,
                current_value + boundary_value,
            )

    return tuple(
        (n0, n1, reaction, boundary_value)
        for (n0, n1), (reaction, boundary_value) in sorted(edge_terms.items())
    )


def _hala_fem_scalar_diffusion_material_conductivity(material_asset_ref: str) -> float:
    material_ref = str(material_asset_ref).strip()
    if material_ref == "material.isotropic.conductivity.unit":
        return 1.0
    raise NotImplementedError(
        "scalar diffusion reference execution only supports the frozen unit conductivity material"
    )


def _hala_fem_scalar_diffusion_source_value(
    weak_form_object: FemWeakFormObject,
    formulation_archive: FemVariationalFormulationArchive,
) -> float:
    uses_source_term = any(
        term.operator == "field_load" and "source" in term.coefficient_refs
        for term in weak_form_object.term_sequence
    )
    if not uses_source_term:
        return 0.0

    model_ref = str(formulation_archive.pde_model_ref).strip()
    if model_ref == "pde.scalar_diffusion.unit_square_linear_profile":
        return 0.0
    if model_ref == "pde.scalar_diffusion.unit_square_quadratic_profile":
        return 2.0
    raise NotImplementedError(
        "scalar diffusion reference execution only supports the frozen linear-profile and "
        "constant-source quadratic-profile PDE models"
    )


def _hala_fem_boundary_axis_side(
    mesh: FEMesh,
    boundary_nodes: Sequence[int],
) -> Tuple[int, str]:
    if not boundary_nodes:
        raise ValueError("reference boundary detection requires at least one boundary node")

    coordinates = np.asarray(mesh.nodes, dtype=np.float64)
    mins = np.min(coordinates, axis=0)
    maxs = np.max(coordinates, axis=0)
    tol = 1.0e-12
    node_coordinates = coordinates[list(boundary_nodes)]
    matches: list[Tuple[int, str]] = []

    for axis in range(coordinates.shape[1]):
        axis_coordinates = node_coordinates[:, axis]
        if np.all(np.abs(axis_coordinates - mins[axis]) <= tol):
            matches.append((axis, "min"))
        if np.all(np.abs(axis_coordinates - maxs[axis]) <= tol):
            matches.append((axis, "max"))

    if len(matches) != 1:
        raise ValueError(
            "scalar diffusion reference execution requires constraints that resolve to one "
            "frozen boundary side on a single principal axis"
        )
    return matches[0]


def _hala_fem_scalar_diffusion_reference_values(
    mesh: FEMesh,
    constraint_records: Sequence[FemConstraintRecord],
    *,
    conductivity: float = 1.0,
    source_value: float = 0.0,
) -> np.ndarray:
    conductivity_value = float(conductivity)
    if math.isclose(conductivity_value, 0.0):
        raise ValueError("scalar diffusion reference execution requires non-zero conductivity")

    coordinates = np.asarray(mesh.nodes, dtype=np.float64)
    quadratic_scale = float(source_value) / (2.0 * conductivity_value)
    boundary_equations: dict[str, Tuple[float, float, float]] = {}
    active_axis: Optional[int] = None

    for record in constraint_records:
        if record.constraint_kind not in (
            FemConstraintKind.DIRICHLET,
            FemConstraintKind.NEUMANN,
            FemConstraintKind.ROBIN,
        ) or not record.reference_values:
            continue
        boundary_nodes = _hala_fem_boundary_nodes_for_scope(mesh, record.boundary_scope)
        if not boundary_nodes:
            continue
        axis, side = _hala_fem_boundary_axis_side(mesh, boundary_nodes)
        if active_axis is None:
            active_axis = axis
        elif active_axis != axis:
            raise ValueError(
                "scalar diffusion reference execution requires resolved constraints on both "
                "sides of a single principal axis"
            )

        axis_coordinates = coordinates[:, axis]
        axis_min = float(np.min(axis_coordinates))
        axis_max = float(np.max(axis_coordinates))
        span = axis_max - axis_min
        if side == "min":
            if record.constraint_kind == FemConstraintKind.DIRICHLET:
                candidate = (0.0, 1.0, float(record.reference_values[0]))
            elif record.constraint_kind == FemConstraintKind.NEUMANN:
                candidate = (-conductivity_value, 0.0, float(record.reference_values[0]))
            else:
                if len(record.reference_values) < 2:
                    raise ValueError(
                        "scalar diffusion Robin constraints must provide reaction and boundary values"
                    )
                candidate = (
                    -conductivity_value,
                    float(record.reference_values[0]),
                    float(record.reference_values[1]),
                )
        else:
            if record.constraint_kind == FemConstraintKind.DIRICHLET:
                candidate = (span, 1.0, float(record.reference_values[0]) + quadratic_scale * span * span)
            elif record.constraint_kind == FemConstraintKind.NEUMANN:
                candidate = (conductivity_value, 0.0, float(record.reference_values[0]) + float(source_value) * span)
            else:
                if len(record.reference_values) < 2:
                    raise ValueError(
                        "scalar diffusion Robin constraints must provide reaction and boundary values"
                    )
                reaction = float(record.reference_values[0])
                candidate = (
                    conductivity_value + reaction * span,
                    reaction,
                    float(record.reference_values[1])
                    + float(source_value) * span
                    + reaction * quadratic_scale * span * span,
                )

        existing = boundary_equations.get(side)
        if existing is None:
            boundary_equations[side] = candidate
        elif not np.allclose(existing, candidate, rtol=1.0e-12, atol=1.0e-12):
            raise ValueError(
                "scalar diffusion reference execution received conflicting boundary constraints "
                f"on the {side} side of the active axis"
            )

    if active_axis is None or "min" not in boundary_equations or "max" not in boundary_equations:
        raise ValueError(
            "scalar diffusion reference execution requires resolved constraints on both sides "
            "of a single principal axis to define the frozen reference profile"
        )

    axis_coordinates = coordinates[:, active_axis]
    axis_min = float(np.min(axis_coordinates))
    offset = axis_coordinates - axis_min
    system = np.asarray(
        [
            [boundary_equations["min"][0], boundary_equations["min"][1]],
            [boundary_equations["max"][0], boundary_equations["max"][1]],
        ],
        dtype=np.float64,
    )
    rhs = np.asarray(
        [boundary_equations["min"][2], boundary_equations["max"][2]],
        dtype=np.float64,
    )
    try:
        slope, intercept = np.linalg.solve(system, rhs)
    except np.linalg.LinAlgError as exc:
        raise ValueError(
            "scalar diffusion reference execution could not resolve a unique principal-axis "
            "reference profile"
        ) from exc

    return (-quadratic_scale * np.square(offset)) + (float(slope) * offset) + float(intercept)


def _hala_fem_linear_elasticity_dirichlet_bcs(
    mesh: FEMesh,
    constraint_records: Sequence[FemConstraintRecord],
) -> Tuple[AssemblyDirichletBC, ...]:
    coordinates = np.asarray(mesh.nodes, dtype=np.float64)
    dirichlet_bcs: list[AssemblyDirichletBC] = []

    for record in constraint_records:
        if record.constraint_kind != FemConstraintKind.DIRICHLET:
            raise NotImplementedError(
                "linear elasticity reference execution currently supports Dirichlet constraints only"
            )
        if record.component not in (0, 1):
            raise ValueError("linear elasticity constraints must target displacement components 0 or 1")
        if not record.reference_values:
            raise ValueError("linear elasticity constraints must provide an affine reference coefficient")
        scale = float(record.reference_values[0])
        for node in _hala_fem_boundary_nodes_for_scope(mesh, record.boundary_scope):
            dirichlet_bcs.append(
                AssemblyDirichletBC(
                    node=node,
                    dof=int(record.component),
                    value=float(scale * coordinates[int(node), int(record.component)]),
                )
            )
    return tuple(dirichlet_bcs)


def _hala_fem_linear_elasticity_reference_values(
    mesh: FEMesh,
    constraint_records: Sequence[FemConstraintRecord],
) -> np.ndarray:
    coordinates = np.asarray(mesh.nodes, dtype=np.float64)
    alpha: Optional[float] = None
    beta: Optional[float] = None

    for record in constraint_records:
        if record.constraint_kind != FemConstraintKind.DIRICHLET or not record.reference_values:
            continue
        if record.component == 0:
            alpha = float(record.reference_values[0])
        elif record.component == 1:
            beta = float(record.reference_values[0])

    if alpha is None or beta is None:
        raise ValueError(
            "linear elasticity reference execution requires affine Dirichlet coefficients for both displacement components"
        )

    reference_values = np.zeros((int(mesh.n_nodes), int(mesh.n_dim)), dtype=np.float64)
    reference_values[:, 0] = alpha * coordinates[:, 0]
    reference_values[:, 1] = beta * coordinates[:, 1]
    return reference_values


def hala_fem_execute_variational_reference_case(
    weak_form_object: FemWeakFormObject,
    formulation_archive: FemVariationalFormulationArchive,
    constraint_records: Sequence[FemConstraintRecord],
) -> FemVariationalExecutionSnapshot:
    normalized_records = _hala_fem_validate_reference_execution_contract(
        weak_form_object,
        formulation_archive,
        constraint_records,
    )
    mesh = _hala_fem_reference_mesh_for_archive(formulation_archive)

    if formulation_archive.formulation_kind == "continuous_galerkin_scalar_diffusion":
        if formulation_archive.discretization_ref != "discretization.tri3.galerkin.scalar":
            raise NotImplementedError(
                "scalar diffusion reference execution currently supports the tri3 scalar Galerkin discretization only"
            )
        conductivity = _hala_fem_scalar_diffusion_material_conductivity(
            formulation_archive.material_asset_ref
        )
        source_value = _hala_fem_scalar_diffusion_source_value(
            weak_form_object,
            formulation_archive,
        )
        solution_state = _solve_scalar_diffusion_case(
            mesh,
            _hala_fem_scalar_diffusion_dirichlet_bcs(mesh, normalized_records),
            conductivity=conductivity,
            source_value=source_value,
            neumann_edges=_hala_fem_scalar_diffusion_neumann_edges(mesh, normalized_records),
            robin_edges=_hala_fem_scalar_diffusion_robin_edges(mesh, normalized_records),
        )
        primary_result_name = "temperature"
        result_values = np.asarray(solution_state["solution"], dtype=np.float64)
        reference_values = _hala_fem_scalar_diffusion_reference_values(
            mesh,
            normalized_records,
            conductivity=conductivity,
            source_value=source_value,
        )
    elif formulation_archive.formulation_kind == "continuous_galerkin_linear_elasticity":
        if formulation_archive.discretization_ref != "discretization.tri3.galerkin.vector":
            raise NotImplementedError(
                "linear elasticity reference execution currently supports the tri3 vector Galerkin discretization only"
            )
        if formulation_archive.material_asset_ref != "material.isotropic.plane_stress.steel_like":
            raise NotImplementedError(
                "linear elasticity reference execution only supports the frozen plane-stress steel-like material"
            )
        solution_state = _solve_linear_elasticity_case(
            mesh,
            _hala_fem_linear_elasticity_dirichlet_bcs(mesh, normalized_records),
            constitutive=d_matrix_plane_stress(210.0e9, 0.30),
            body_force=np.array([0.0, 0.0], dtype=np.float64),
            thickness=1.0,
        )
        primary_result_name = "displacement"
        result_values = np.asarray(solution_state["solution"], dtype=np.float64)
        reference_values = _hala_fem_linear_elasticity_reference_values(mesh, normalized_records)
    else:
        raise NotImplementedError(
            f"unsupported frozen formulation_kind {formulation_archive.formulation_kind!r} for weak-form reference execution"
        )

    free_dofs = tuple(int(item) for item in np.asarray(solution_state["free_dofs"]).tolist())
    return FemVariationalExecutionSnapshot(
        weak_form_object=weak_form_object,
        formulation_archive=formulation_archive,
        constraint_records=normalized_records,
        mesh=mesh,
        primary_result_name=primary_result_name,
        result_values=result_values,
        reference_values=reference_values,
        stiffness=np.asarray(solution_state["stiffness"], dtype=np.float64),
        load=np.asarray(solution_state["load"], dtype=np.float64),
        free_dofs=free_dofs,
        assembly_route=formulation_archive.assembly_route,
        hardware_lane=formulation_archive.assembly_route,
        solver_name="numpy.linalg.solve",
        residual_ratio=float(solution_state["residual_ratio"]),
        reference_error_ratio=float(_relative_error(result_values, reference_values)),
        condition_estimate=float(solution_state["condition_estimate"]),
        estimated_peak_storage_bytes=int(solution_state["estimated_peak_storage_bytes"]),
        nnz_estimate=int(solution_state["nnz_estimate"]),
        diagnostics=_merge_diagnostics(
            weak_form_object.diagnostics,
            formulation_archive.diagnostics,
            *(record.diagnostics for record in normalized_records),
        ),
    )


@lru_cache(maxsize=1)
def hala_fem_build_teaching_example_sample() -> FemRegressionSamplePack:
    sample_id = "fem_variational_teaching_example"
    weak_form = hala_fem_make_weak_form_object(
        object_id="weak_form_object.scalar_diffusion_teaching",
        display_name="Scalar Diffusion Teaching Weak Form",
        pde_family="scalar_diffusion",
        domain_dim=2,
        unknown_fields=("u",),
        test_fields=("v",),
        coefficient_fields=("conductivity", "source"),
        term_sequence=(
            FemWeakFormTerm(
                term_id="diffusion_bilinear",
                operator="grad_dot_grad",
                side=FemWeakSide.LHS,
                coefficient_refs=("conductivity",),
                field_refs=("u", "v"),
                region_tag="domain",
                linearity=FemWeakLinearity.LINEAR,
                diagnostic_tags=("shared_runtime_error_model", "weak_boundary_confirmation"),
            ),
            FemWeakFormTerm(
                term_id="source_linear",
                operator="field_load",
                side=FemWeakSide.RHS,
                coefficient_refs=("source",),
                field_refs=("v",),
                region_tag="domain",
                linearity=FemWeakLinearity.LINEAR,
                diagnostic_tags=("shared_runtime_error_model",),
            ),
        ),
        boundary_channels=("dirichlet", "default_natural"),
        workflow_ids=(
            "pde_modeling_and_weak_boundary_confirmation",
            "geometry_mesh_and_material_asset_loading",
            "discretization_strategy_and_solver_configuration",
        ),
        diagnostic_tags=(
            "shared_runtime_error_model",
            "diagnostic_tag_reuse",
            "tensor_sparse_container_reuse",
        ),
    )
    archive = hala_fem_make_variational_archive(
        archive_id="variational_formulation_archive.scalar_diffusion_teaching",
        weak_form_id=weak_form.object_id,
        formulation_kind="continuous_galerkin_scalar_diffusion",
        pde_model_ref="pde.scalar_diffusion.unit_square_linear_profile",
        mesh_asset_ref="mesh.unit_square.tri3.4x4",
        material_asset_ref="material.isotropic.conductivity.unit",
        discretization_ref="discretization.tri3.galerkin.scalar",
        solver_config_ref="solver.numpy.direct_dense",
        assembly_route="python_dense_reference",
    )
    constraints = (
        hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.left_dirichlet",
            weak_form_id=weak_form.object_id,
            constraint_kind=FemConstraintKind.DIRICHLET,
            boundary_scope="x=0",
            target_field="u",
            component=0,
            enforcement="strong_elimination",
            value_expression="u=0",
            reference_values=(0.0,),
            workflow_id="pde_modeling_and_weak_boundary_confirmation",
            diagnostic_tags=("shared_runtime_error_model", "boundary_confirmation"),
        ),
        hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.right_dirichlet",
            weak_form_id=weak_form.object_id,
            constraint_kind=FemConstraintKind.DIRICHLET,
            boundary_scope="x=1",
            target_field="u",
            component=0,
            enforcement="strong_elimination",
            value_expression="u=1",
            reference_values=(1.0,),
            workflow_id="pde_modeling_and_weak_boundary_confirmation",
            diagnostic_tags=("shared_runtime_error_model", "boundary_confirmation"),
        ),
        hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.default_natural",
            weak_form_id=weak_form.object_id,
            constraint_kind=FemConstraintKind.DEFAULT_NATURAL,
            boundary_scope="y=0_and_y=1",
            target_field="u",
            component=0,
            enforcement="weak_flux_default",
            value_expression="q_n=0",
            reference_values=(0.0,),
            workflow_id="pde_modeling_and_weak_boundary_confirmation",
            diagnostic_tags=("shared_runtime_error_model", "weak_boundary_confirmation"),
        ),
    )
    execution = hala_fem_execute_variational_reference_case(
        weak_form,
        archive,
        constraints,
    )
    report = hala_fem_make_interpretation_report(
        report_id="interpretation_report.scalar_diffusion_teaching",
        weak_form_id=weak_form.object_id,
        archive_id=archive.archive_id,
        sample_id=sample_id,
        summary_tags=(
            "teaching_example",
            "scalar_diffusion",
            "weak_form_frozen_object",
        ),
        metrics={
            "formal_object_coverage_ratio": 1.0,
            "workflow_coverage_ratio": 1.0,
            "solver_residual_ratio": execution.residual_ratio,
            "reference_error_ratio": execution.reference_error_ratio,
            "condition_estimate": execution.condition_estimate,
            "peak_storage_bytes_per_dof": (
                execution.estimated_peak_storage_bytes / max(int(execution.result_values.size), 1)
            ),
        },
    )
    result_pack = FemResultObjectPack(
        pack_id="result_object_pack.scalar_diffusion_teaching",
        sample_id=sample_id,
        primary_result_name=execution.primary_result_name,
        result_shape=tuple(int(item) for item in execution.result_values.shape),
        result_preview=_preview_rows(execution.result_values),
        weak_form_object=weak_form,
        formulation_archive=archive,
        constraint_records=constraints,
        interpretation_report=report,
        workspace_targets=_FEM_INTEGRATION_TARGETS,
        diagnostics=_merge_diagnostics(report.diagnostics, execution.diagnostics),
        asset_path="pde_fem_result_object_pack/result_object_pack/teaching_example",
    )
    cache_pack = FemAssemblySolveCachePack(
        pack_id="assembly_solve_cache_pack.scalar_diffusion_teaching",
        sample_id=sample_id,
        assembly_route=execution.assembly_route,
        hardware_lane=execution.hardware_lane,
        solver_name=execution.solver_name,
        matrix_shape=tuple(int(item) for item in execution.stiffness.shape),
        rhs_shape=tuple(int(item) for item in execution.load.shape),
        total_dof=int(execution.result_values.size),
        free_dof=int(len(execution.free_dofs)),
        nnz_estimate=execution.nnz_estimate,
        estimated_peak_storage_bytes=execution.estimated_peak_storage_bytes,
        solver_residual_ratio=execution.residual_ratio,
        reference_error_ratio=execution.reference_error_ratio,
        condition_estimate=execution.condition_estimate,
        diagnostics=_merge_diagnostics(report.diagnostics, execution.diagnostics),
        asset_path="assembly_and_solver_cache_pack/assembly_solve_cache_pack/teaching_example",
    )
    return FemRegressionSamplePack(
        pack_id="variational_sample_pack.teaching_example",
        sample_id=sample_id,
        scenario="weak_form_and_variational_framework_teaching_example",
        workflow_id="pde_modeling_and_weak_boundary_confirmation",
        reference_profile="comsol_multiphysics_workflow_reference",
        public=True,
        result_object_pack=result_pack,
        cache_pack=cache_pack,
        diagnostics=_merge_diagnostics(report.diagnostics, execution.diagnostics),
        asset_path="multiphysics_regression_sample_pack/variational_sample_pack/teaching_example",
    )


@lru_cache(maxsize=1)
def hala_fem_build_research_reproduction_sample() -> FemRegressionSamplePack:
    sample_id = "fem_variational_research_patch_test"
    alpha = 1.0e-4
    beta = -2.0e-5

    weak_form = hala_fem_make_weak_form_object(
        object_id="weak_form_object.linear_elasticity_patch_test",
        display_name="Linear Elasticity Patch Test Weak Form",
        pde_family="linear_elasticity_plane_stress",
        domain_dim=2,
        unknown_fields=("u",),
        test_fields=("v",),
        coefficient_fields=("D", "body_force"),
        term_sequence=(
            FemWeakFormTerm(
                term_id="elasticity_bilinear",
                operator="strain_stress_inner",
                side=FemWeakSide.LHS,
                coefficient_refs=("D",),
                field_refs=("u", "v"),
                region_tag="domain",
                linearity=FemWeakLinearity.LINEAR,
                diagnostic_tags=("shared_runtime_error_model", "weak_boundary_confirmation"),
            ),
            FemWeakFormTerm(
                term_id="body_force_linear",
                operator="vector_load",
                side=FemWeakSide.RHS,
                coefficient_refs=("body_force",),
                field_refs=("v",),
                region_tag="domain",
                linearity=FemWeakLinearity.LINEAR,
                diagnostic_tags=("shared_runtime_error_model",),
            ),
        ),
        boundary_channels=("dirichlet", "neumann", "default_natural"),
        workflow_ids=(
            "pde_modeling_and_weak_boundary_confirmation",
            "geometry_mesh_and_material_asset_loading",
            "discretization_strategy_and_solver_configuration",
        ),
        diagnostic_tags=(
            "shared_runtime_error_model",
            "diagnostic_tag_reuse",
            "tensor_sparse_container_reuse",
        ),
    )
    archive = hala_fem_make_variational_archive(
        archive_id="variational_formulation_archive.linear_elasticity_patch_test",
        weak_form_id=weak_form.object_id,
        formulation_kind="continuous_galerkin_linear_elasticity",
        pde_model_ref="pde.linear_elasticity.affine_patch_test",
        mesh_asset_ref="mesh.rectangle.2x1.tri3.4x2",
        material_asset_ref="material.isotropic.plane_stress.steel_like",
        discretization_ref="discretization.tri3.galerkin.vector",
        solver_config_ref="solver.numpy.direct_dense",
        assembly_route="python_dense_reference",
    )
    constraints = (
        hala_fem_make_constraint_record(
            record_id="constraint_record.linear_elasticity.boundary_u",
            weak_form_id=weak_form.object_id,
            constraint_kind=FemConstraintKind.DIRICHLET,
            boundary_scope="all_boundary_nodes",
            target_field="u",
            component=0,
            enforcement="strong_elimination",
            value_expression=f"u_x={alpha}*x",
            reference_values=(alpha,),
            workflow_id="discretization_strategy_and_solver_configuration",
            diagnostic_tags=("shared_runtime_error_model", "boundary_confirmation"),
        ),
        hala_fem_make_constraint_record(
            record_id="constraint_record.linear_elasticity.boundary_v",
            weak_form_id=weak_form.object_id,
            constraint_kind=FemConstraintKind.DIRICHLET,
            boundary_scope="all_boundary_nodes",
            target_field="u",
            component=1,
            enforcement="strong_elimination",
            value_expression=f"u_y={beta}*y",
            reference_values=(beta,),
            workflow_id="discretization_strategy_and_solver_configuration",
            diagnostic_tags=("shared_runtime_error_model", "boundary_confirmation"),
        ),
    )
    execution = hala_fem_execute_variational_reference_case(
        weak_form,
        archive,
        constraints,
    )
    report = hala_fem_make_interpretation_report(
        report_id="interpretation_report.linear_elasticity_patch_test",
        weak_form_id=weak_form.object_id,
        archive_id=archive.archive_id,
        sample_id=sample_id,
        summary_tags=(
            "research_reproduction",
            "mesh_and_element_management",
            "linear_elasticity_patch_test",
        ),
        metrics={
            "formal_object_coverage_ratio": 1.0,
            "workflow_coverage_ratio": 1.0,
            "solver_residual_ratio": execution.residual_ratio,
            "reference_error_ratio": execution.reference_error_ratio,
            "condition_estimate": execution.condition_estimate,
            "peak_storage_bytes_per_dof": (
                execution.estimated_peak_storage_bytes / max(int(execution.result_values.size), 1)
            ),
        },
    )
    result_pack = FemResultObjectPack(
        pack_id="result_object_pack.linear_elasticity_patch_test",
        sample_id=sample_id,
        primary_result_name=execution.primary_result_name,
        result_shape=tuple(int(item) for item in execution.result_values.shape),
        result_preview=_preview_rows(execution.result_values),
        weak_form_object=weak_form,
        formulation_archive=archive,
        constraint_records=constraints,
        interpretation_report=report,
        workspace_targets=_FEM_INTEGRATION_TARGETS,
        diagnostics=_merge_diagnostics(report.diagnostics, execution.diagnostics),
        asset_path="pde_fem_result_object_pack/result_object_pack/research_reproduction",
    )
    cache_pack = FemAssemblySolveCachePack(
        pack_id="assembly_solve_cache_pack.linear_elasticity_patch_test",
        sample_id=sample_id,
        assembly_route=execution.assembly_route,
        hardware_lane=execution.hardware_lane,
        solver_name=execution.solver_name,
        matrix_shape=tuple(int(item) for item in execution.stiffness.shape),
        rhs_shape=tuple(int(item) for item in execution.load.shape),
        total_dof=int(execution.result_values.size),
        free_dof=int(len(execution.free_dofs)),
        nnz_estimate=execution.nnz_estimate,
        estimated_peak_storage_bytes=execution.estimated_peak_storage_bytes,
        solver_residual_ratio=execution.residual_ratio,
        reference_error_ratio=execution.reference_error_ratio,
        condition_estimate=execution.condition_estimate,
        diagnostics=_merge_diagnostics(report.diagnostics, execution.diagnostics),
        asset_path="assembly_and_solver_cache_pack/assembly_solve_cache_pack/research_reproduction",
    )
    return FemRegressionSamplePack(
        pack_id="variational_sample_pack.research_reproduction",
        sample_id=sample_id,
        scenario="mesh_and_element_management_research_reproduction",
        workflow_id="discretization_strategy_and_solver_configuration",
        reference_profile="fenicsx_result_interpretation_threshold",
        public=True,
        result_object_pack=result_pack,
        cache_pack=cache_pack,
        diagnostics=_merge_diagnostics(report.diagnostics, execution.diagnostics),
        asset_path="multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction",
    )


@lru_cache(maxsize=1)
def hala_fem_regression_sample_packs() -> Tuple[FemRegressionSamplePack, ...]:
    return (
        hala_fem_build_teaching_example_sample(),
        hala_fem_build_research_reproduction_sample(),
    )


def hala_fem_regression_sample_pack_find(
    sample_or_pack_id: str | Path,
) -> Optional[FemRegressionSamplePack]:
    key = str(sample_or_pack_id).strip().replace("\\", "/")
    if not key:
        return None
    for sample in hala_fem_regression_sample_packs():
        if key in {sample.sample_id, sample.pack_id, sample.asset_path}:
            return sample
    return None


@lru_cache(maxsize=1)
def hala_fem_result_object_packs() -> Tuple[FemResultObjectPack, ...]:
    return tuple(sample.result_object_pack for sample in hala_fem_regression_sample_packs())


def hala_fem_result_object_pack_find(
    sample_or_pack_id: str | Path,
) -> Optional[FemResultObjectPack]:
    key = str(sample_or_pack_id).strip().replace("\\", "/")
    if not key:
        return None
    for pack in hala_fem_result_object_packs():
        if key in {pack.sample_id, pack.pack_id, pack.asset_path}:
            return pack
    return None


def _hala_fem_resolve_result_object_pack(
    identifier: str | Path,
) -> Optional[FemResultObjectPack]:
    key = str(identifier).strip().replace("\\", "/")
    if not key:
        return None

    pack = hala_fem_result_object_pack_find(key)
    if pack is not None:
        return pack

    sample_pack = hala_fem_regression_sample_pack_find(key)
    if sample_pack is not None:
        return sample_pack.result_object_pack

    workflow_entry = hala_fem_public_workflow_entry_find(key)
    if workflow_entry is not None:
        return workflow_entry.result_object_pack

    return None


def _hala_fem_result_object_semantics_diagnostic(
    *,
    code: str,
    message: str,
    result_object_pack: FemResultObjectPack,
) -> DiagnosticRecord:
    return DiagnosticRecord(
        code=code,
        severity=DiagnosticSeverity.WARNING,
        message=message,
        context={
            "result_object_pack": result_object_pack.pack_id,
            "sample_id": result_object_pack.sample_id,
        },
    )


def _hala_fem_constraint_records_share_diagnostic_tag(
    records: Sequence[FemConstraintRecord],
    tag: str,
) -> bool:
    return bool(records) and all(tag in record.diagnostic_tags for record in records)


def _hala_fem_constraint_record_channels_declared(
    weak_form: FemWeakFormObject,
    records: Sequence[FemConstraintRecord],
) -> bool:
    return bool(records) and all(
        _FEM_CONSTRAINT_KIND_BOUNDARY_CHANNEL[record.constraint_kind] in weak_form.boundary_channels
        for record in records
    )


def _hala_fem_constraint_record_fields_resolve(
    weak_form: FemWeakFormObject,
    records: Sequence[FemConstraintRecord],
) -> bool:
    return bool(records) and all(record.target_field in weak_form.unknown_fields for record in records)


def _hala_fem_constraint_record_workflows_resolve(
    weak_form: FemWeakFormObject,
    records: Sequence[FemConstraintRecord],
) -> bool:
    return bool(records) and all(record.workflow_id in weak_form.workflow_ids for record in records)


def _hala_fem_constraint_record_weak_form_ids_match(
    weak_form: FemWeakFormObject,
    records: Sequence[FemConstraintRecord],
) -> bool:
    return bool(records) and all(record.weak_form_id == weak_form.object_id for record in records)


def hala_fem_validate_result_object_pack_semantics(
    identifier: str | Path | FemResultObjectPack,
) -> FemResultObjectPackSemantics:
    if isinstance(identifier, FemResultObjectPack):
        result_object_pack = identifier
    else:
        result_object_pack = _hala_fem_resolve_result_object_pack(identifier)
    if result_object_pack is None:
        raise KeyError(f"unknown FEM result-object semantic target {identifier!r}")

    weak_form = result_object_pack.weak_form_object
    archive = result_object_pack.formulation_archive
    constraint_records = tuple(result_object_pack.constraint_records)
    report = result_object_pack.interpretation_report
    expected_formal_object_count = 4
    formal_object_count = (
        int(isinstance(weak_form, FemWeakFormObject))
        + int(isinstance(archive, FemVariationalFormulationArchive))
        + int(bool(constraint_records))
        + int(isinstance(report, FemInterpretationReport))
    )
    formal_object_coverage_ratio = float(formal_object_count) / float(expected_formal_object_count)

    versioned_objects = (result_object_pack, weak_form, archive, report, *constraint_records)
    version_semantics_frozen = all(
        getattr(item, "schema_version", None) == HALA_FEM_VARIATIONAL_SCHEMA_VERSION
        and getattr(item, "version_tag", None) == HALA_FEM_VARIATIONAL_VERSION_TAG
        for item in versioned_objects
    )
    asset_paths_frozen = (
        str(result_object_pack.asset_path).replace("\\", "/").startswith(_FEM_RESULT_OBJECT_PACK_ROOT)
        and weak_form.asset_path == "pde_fem_result_object_pack/weak_form_object"
        and archive.asset_path == "assembly_and_solver_cache_pack/variational_formulation_archive"
        and all(
            record.asset_path == "pde_fem_result_object_pack/constraint_record"
            for record in constraint_records
        )
        and report.asset_path == "pde_fem_result_object_pack/interpretation_report"
    )
    weak_form_archive_linked = archive.weak_form_id == weak_form.object_id
    constraints_linked = _hala_fem_constraint_record_weak_form_ids_match(
        weak_form,
        constraint_records,
    )
    interpretation_report_linked = (
        report.weak_form_id == weak_form.object_id
        and report.archive_id == archive.archive_id
        and report.sample_id == result_object_pack.sample_id
    )
    workspace_targets_declared = all(
        target in result_object_pack.workspace_targets for target in _FEM_INTEGRATION_TARGETS
    )
    runtime_diagnostic_reuse = (
        _FEM_RUNTIME_DIAGNOSTIC_TAG in weak_form.diagnostic_tags
        and all(_FEM_RUNTIME_DIAGNOSTIC_TAG in term.diagnostic_tags for term in weak_form.term_sequence)
        and _hala_fem_constraint_records_share_diagnostic_tag(
            constraint_records,
            _FEM_RUNTIME_DIAGNOSTIC_TAG,
        )
    )
    weak_boundary_diagnostic_reuse = any(
        _FEM_WEAK_BOUNDARY_DIAGNOSTIC_TAG in term.diagnostic_tags
        for term in weak_form.term_sequence
    ) or any(
        _FEM_WEAK_BOUNDARY_DIAGNOSTIC_TAG in record.diagnostic_tags
        for record in constraint_records
    )
    metric_ids = set(str(metric_id) for metric_id in report.metrics)
    threshold_ids = set(str(metric_id) for metric_id in report.thresholds)
    required_metric_ids = set(_FEM_REQUIRED_INTERPRETATION_METRIC_IDS)
    interpretation_metrics_frozen = (
        metric_ids == required_metric_ids
        and required_metric_ids.issubset(threshold_ids)
    )
    interpretation_thresholds_pass = bool(report.accepted) and all(
        _metric_passes(metric_id, float(report.metrics[metric_id]))
        for metric_id in _FEM_REQUIRED_INTERPRETATION_METRIC_IDS
        if metric_id in report.metrics
    )
    public_commitment_frozen = (
        weak_form.commitment == FemCommitmentLevel.PUBLIC_MAINLINE
        and all(
            record.commitment == FemCommitmentLevel.PUBLIC_MAINLINE
            for record in constraint_records
        )
    )

    diagnostics: list[DiagnosticRecord] = []
    if formal_object_count != expected_formal_object_count:
        diagnostics.append(
            _hala_fem_result_object_semantics_diagnostic(
                code="HALA_FEM_RESULT_OBJECT_FORMAL_OBJECT_DRIFT",
                message="result object pack no longer carries all four frozen formal objects",
                result_object_pack=result_object_pack,
            )
        )
    if not version_semantics_frozen:
        diagnostics.append(
            _hala_fem_result_object_semantics_diagnostic(
                code="HALA_FEM_RESULT_OBJECT_VERSION_DRIFT",
                message="result object pack version semantics drifted from the foundation tag",
                result_object_pack=result_object_pack,
            )
        )
    if not asset_paths_frozen:
        diagnostics.append(
            _hala_fem_result_object_semantics_diagnostic(
                code="HALA_FEM_RESULT_OBJECT_ASSET_PATH_DRIFT",
                message="result object pack asset paths drifted from the frozen asset layout",
                result_object_pack=result_object_pack,
            )
        )
    if not weak_form_archive_linked:
        diagnostics.append(
            _hala_fem_result_object_semantics_diagnostic(
                code="HALA_FEM_RESULT_OBJECT_ARCHIVE_LINK_DRIFT",
                message="variational formulation archive no longer references the weak-form object",
                result_object_pack=result_object_pack,
            )
        )
    if not constraints_linked:
        diagnostics.append(
            _hala_fem_result_object_semantics_diagnostic(
                code="HALA_FEM_RESULT_OBJECT_CONSTRAINT_LINK_DRIFT",
                message="constraint records no longer reference the result pack weak-form object",
                result_object_pack=result_object_pack,
            )
        )
    if not interpretation_report_linked:
        diagnostics.append(
            _hala_fem_result_object_semantics_diagnostic(
                code="HALA_FEM_RESULT_OBJECT_REPORT_LINK_DRIFT",
                message="interpretation report no longer references the result pack weak-form, archive, and sample",
                result_object_pack=result_object_pack,
            )
        )
    if not workspace_targets_declared:
        diagnostics.append(
            _hala_fem_result_object_semantics_diagnostic(
                code="HALA_FEM_RESULT_OBJECT_WORKSPACE_TARGET_DRIFT",
                message="result object pack no longer declares all frozen workspace integration targets",
                result_object_pack=result_object_pack,
            )
        )
    if not runtime_diagnostic_reuse:
        diagnostics.append(
            _hala_fem_result_object_semantics_diagnostic(
                code="HALA_FEM_RESULT_OBJECT_RUNTIME_DIAGNOSTIC_DRIFT",
                message="result object pack no longer reuses the shared runtime diagnostic tag",
                result_object_pack=result_object_pack,
            )
        )
    if not weak_boundary_diagnostic_reuse:
        diagnostics.append(
            _hala_fem_result_object_semantics_diagnostic(
                code="HALA_FEM_RESULT_OBJECT_WEAK_BOUNDARY_DIAGNOSTIC_DRIFT",
                message="result object pack no longer carries the weak-boundary confirmation diagnostic tag",
                result_object_pack=result_object_pack,
            )
        )
    if not interpretation_metrics_frozen:
        diagnostics.append(
            _hala_fem_result_object_semantics_diagnostic(
                code="HALA_FEM_RESULT_OBJECT_METRIC_SET_DRIFT",
                message="interpretation report metrics drifted from the frozen result interpretation set",
                result_object_pack=result_object_pack,
            )
        )
    if not interpretation_thresholds_pass:
        diagnostics.append(
            _hala_fem_result_object_semantics_diagnostic(
                code="HALA_FEM_RESULT_OBJECT_INTERPRETATION_GATE_MISS",
                message="interpretation report no longer passes the frozen functional, numerical, and performance gates",
                result_object_pack=result_object_pack,
            )
        )
    if not public_commitment_frozen:
        diagnostics.append(
            _hala_fem_result_object_semantics_diagnostic(
                code="HALA_FEM_RESULT_OBJECT_COMMITMENT_DRIFT",
                message="result object pack formal objects drifted from the public-mainline commitment",
                result_object_pack=result_object_pack,
            )
        )

    passed = (
        formal_object_count == expected_formal_object_count
        and version_semantics_frozen
        and asset_paths_frozen
        and weak_form_archive_linked
        and constraints_linked
        and interpretation_report_linked
        and workspace_targets_declared
        and runtime_diagnostic_reuse
        and weak_boundary_diagnostic_reuse
        and interpretation_metrics_frozen
        and interpretation_thresholds_pass
        and public_commitment_frozen
    )
    return FemResultObjectPackSemantics(
        result_object_pack=result_object_pack,
        formal_object_count=formal_object_count,
        expected_formal_object_count=expected_formal_object_count,
        formal_object_coverage_ratio=formal_object_coverage_ratio,
        version_semantics_frozen=version_semantics_frozen,
        asset_paths_frozen=asset_paths_frozen,
        weak_form_archive_linked=weak_form_archive_linked,
        constraints_linked=constraints_linked,
        interpretation_report_linked=interpretation_report_linked,
        workspace_targets_declared=workspace_targets_declared,
        runtime_diagnostic_reuse=runtime_diagnostic_reuse,
        weak_boundary_diagnostic_reuse=weak_boundary_diagnostic_reuse,
        interpretation_metrics_frozen=interpretation_metrics_frozen,
        interpretation_thresholds_pass=interpretation_thresholds_pass,
        public_commitment_frozen=public_commitment_frozen,
        passed=passed,
        diagnostics=tuple(diagnostics),
    )


def hala_fem_result_object_pack_semantic_evaluations() -> Tuple[FemResultObjectPackSemantics, ...]:
    return tuple(
        hala_fem_validate_result_object_pack_semantics(pack)
        for pack in hala_fem_result_object_packs()
    )


def hala_fem_result_object_pack_semantics_find(
    identifier: str | Path,
) -> Optional[FemResultObjectPackSemantics]:
    try:
        return hala_fem_validate_result_object_pack_semantics(identifier)
    except KeyError:
        return None


def _hala_fem_confirm_weak_boundaries_for_pack(
    result_object_pack: FemResultObjectPack,
) -> FemWeakBoundaryConfirmation:
    weak_form = result_object_pack.weak_form_object
    constraint_records = tuple(result_object_pack.constraint_records)
    constraint_channels_declared = _hala_fem_constraint_record_channels_declared(
        weak_form,
        constraint_records,
    )
    constraint_fields_resolve = _hala_fem_constraint_record_fields_resolve(
        weak_form,
        constraint_records,
    )
    constraint_workflows_resolve = _hala_fem_constraint_record_workflows_resolve(
        weak_form,
        constraint_records,
    )
    constraint_weak_form_ids_match = _hala_fem_constraint_record_weak_form_ids_match(
        weak_form,
        constraint_records,
    )
    runtime_diagnostic_reuse = (
        _FEM_RUNTIME_DIAGNOSTIC_TAG in weak_form.diagnostic_tags
        and all(
            _FEM_RUNTIME_DIAGNOSTIC_TAG in term.diagnostic_tags for term in weak_form.term_sequence
        )
        and _hala_fem_constraint_records_share_diagnostic_tag(
            constraint_records,
            _FEM_RUNTIME_DIAGNOSTIC_TAG,
        )
    )
    weak_boundary_diagnostic_reuse = any(
        _FEM_WEAK_BOUNDARY_DIAGNOSTIC_TAG in term.diagnostic_tags
        for term in weak_form.term_sequence
    ) or any(
        _FEM_WEAK_BOUNDARY_DIAGNOSTIC_TAG in record.diagnostic_tags
        for record in constraint_records
    )

    diagnostics: list[DiagnosticRecord] = []
    if not constraint_channels_declared:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_FEM_WEAK_BOUNDARY_CHANNEL_DRIFT",
                severity=DiagnosticSeverity.WARNING,
                message="constraint records reference undeclared weak-boundary channels",
                context={"result_object_pack": result_object_pack.pack_id},
            )
        )
    if not constraint_fields_resolve:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_FEM_WEAK_BOUNDARY_FIELD_DRIFT",
                severity=DiagnosticSeverity.WARNING,
                message="constraint records target unknown weak-form fields",
                context={"result_object_pack": result_object_pack.pack_id},
            )
        )
    if not constraint_workflows_resolve:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_FEM_WEAK_BOUNDARY_WORKFLOW_DRIFT",
                severity=DiagnosticSeverity.WARNING,
                message="constraint records reference workflows outside the frozen weak-form lanes",
                context={"result_object_pack": result_object_pack.pack_id},
            )
        )
    if not constraint_weak_form_ids_match:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_FEM_WEAK_BOUNDARY_WEAK_FORM_DRIFT",
                severity=DiagnosticSeverity.WARNING,
                message="constraint records point at a different weak-form object",
                context={"result_object_pack": result_object_pack.pack_id},
            )
        )
    if not runtime_diagnostic_reuse:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_FEM_SHARED_RUNTIME_DIAGNOSTIC_DRIFT",
                severity=DiagnosticSeverity.WARNING,
                message="weak-form boundary confirmation drifted away from the shared runtime diagnostic tag",
                context={"result_object_pack": result_object_pack.pack_id},
            )
        )
    if not weak_boundary_diagnostic_reuse:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_FEM_WEAK_BOUNDARY_DIAGNOSTIC_DRIFT",
                severity=DiagnosticSeverity.WARNING,
                message="weak-form boundary confirmation did not emit the frozen weak-boundary diagnostic tag",
                context={"result_object_pack": result_object_pack.pack_id},
            )
        )

    passed = (
        constraint_channels_declared
        and constraint_fields_resolve
        and constraint_workflows_resolve
        and constraint_weak_form_ids_match
        and runtime_diagnostic_reuse
        and weak_boundary_diagnostic_reuse
    )
    return FemWeakBoundaryConfirmation(
        result_object_pack=result_object_pack,
        weak_form_object=weak_form,
        constraint_records=constraint_records,
        constraint_channels_declared=constraint_channels_declared,
        constraint_fields_resolve=constraint_fields_resolve,
        constraint_workflows_resolve=constraint_workflows_resolve,
        constraint_weak_form_ids_match=constraint_weak_form_ids_match,
        runtime_diagnostic_reuse=runtime_diagnostic_reuse,
        weak_boundary_diagnostic_reuse=weak_boundary_diagnostic_reuse,
        passed=passed,
        diagnostics=tuple(diagnostics),
    )


def hala_fem_confirm_weak_boundaries(identifier: str | Path) -> FemWeakBoundaryConfirmation:
    result_object_pack = _hala_fem_resolve_result_object_pack(identifier)
    if result_object_pack is None or not result_object_pack.constraint_records:
        raise KeyError(f"unknown FEM weak-boundary confirmation target {identifier!r}")
    return _hala_fem_confirm_weak_boundaries_for_pack(result_object_pack)


def hala_fem_weak_boundaries_confirmed(identifier: str | Path) -> bool:
    try:
        return hala_fem_confirm_weak_boundaries(identifier).passed
    except KeyError:
        return False


@lru_cache(maxsize=1)
def hala_fem_assembly_solve_cache_packs() -> Tuple[FemAssemblySolveCachePack, ...]:
    return tuple(sample.cache_pack for sample in hala_fem_regression_sample_packs())


def hala_fem_assembly_solve_cache_pack_find(
    sample_or_pack_id: str | Path,
) -> Optional[FemAssemblySolveCachePack]:
    key = str(sample_or_pack_id).strip().replace("\\", "/")
    if not key:
        return None
    for pack in hala_fem_assembly_solve_cache_packs():
        if key in {pack.sample_id, pack.pack_id, pack.asset_path}:
            return pack
    return None


def _hala_fem_load_typed_formal_asset(
    identifier: str | Path,
    *,
    root: str | Path | None,
    kind: str,
    find: cabc.Callable[[str | Path], Optional[Any]],
    expected_type: type[Any],
) -> Any:
    pack = find(identifier)
    asset_reference: str | Path = pack.asset_path if pack is not None else identifier
    try:
        loaded = hala_fem_load_formal_asset(asset_reference, root=root)
    except KeyError as exc:
        raise KeyError(f"unknown FEM {kind} {identifier!r}") from exc
    if not isinstance(loaded, expected_type):
        raise TypeError(f"{asset_reference!r} did not deserialize to {expected_type.__name__}")
    return loaded


def _hala_fem_load_typed_collection_member(
    identifier: str,
    *,
    root: str | Path | None,
    kind: str,
    member_attribute: str,
    expected_type: type[Any],
    find: cabc.Callable[[str], Optional[Any]],
) -> Any:
    member = find(identifier)
    if member is None:
        raise KeyError(f"unknown FEM {kind} {identifier!r}")

    collection_asset = getattr(member, "asset_path", None)
    if not isinstance(collection_asset, str) or not collection_asset:
        raise TypeError(f"FEM {kind} {identifier!r} is missing a collection asset path")

    collection = hala_fem_load_formal_asset(collection_asset, root=root)
    if not isinstance(collection, tuple):
        raise TypeError(
            f"{collection_asset!r} did not deserialize to a tuple of {expected_type.__name__}"
        )
    if not all(isinstance(item, expected_type) for item in collection):
        raise TypeError(f"{collection_asset!r} did not deserialize to {expected_type.__name__}")

    resolved = _find_by_attr(collection, member_attribute, getattr(member, member_attribute))
    if resolved is None:
        raise KeyError(f"{collection_asset!r} did not contain FEM {kind} {identifier!r}")
    return resolved


def hala_fem_load_regression_sample_pack(
    identifier: str | Path,
    *,
    root: str | Path | None = None,
) -> FemRegressionSamplePack:
    return _hala_fem_load_typed_formal_asset(
        identifier,
        root=root,
        kind="regression sample pack",
        find=hala_fem_regression_sample_pack_find,
        expected_type=FemRegressionSamplePack,
    )


def hala_fem_load_result_object_pack(
    identifier: str | Path,
    *,
    root: str | Path | None = None,
) -> FemResultObjectPack:
    return _hala_fem_load_typed_formal_asset(
        identifier,
        root=root,
        kind="result object pack",
        find=hala_fem_result_object_pack_find,
        expected_type=FemResultObjectPack,
    )


def hala_fem_load_assembly_solve_cache_pack(
    identifier: str | Path,
    *,
    root: str | Path | None = None,
) -> FemAssemblySolveCachePack:
    return _hala_fem_load_typed_formal_asset(
        identifier,
        root=root,
        kind="assembly solve cache pack",
        find=hala_fem_assembly_solve_cache_pack_find,
        expected_type=FemAssemblySolveCachePack,
    )


@lru_cache(maxsize=1)
def hala_fem_weak_form_objects() -> Tuple[FemWeakFormObject, ...]:
    return tuple(pack.weak_form_object for pack in hala_fem_result_object_packs())


def hala_fem_weak_form_object_find(object_id: str) -> Optional[FemWeakFormObject]:
    key = str(object_id).strip().replace("\\", "/")
    if not key:
        return None

    weak_form_object = _find_by_attr(hala_fem_weak_form_objects(), "object_id", key)
    if weak_form_object is not None:
        return weak_form_object

    pack = _hala_fem_resolve_result_object_pack(key)
    if pack is None:
        return None
    return pack.weak_form_object


def hala_fem_load_weak_form_object(
    object_id: str,
    *,
    root: str | Path | None = None,
) -> FemWeakFormObject:
    return _hala_fem_load_typed_collection_member(
        object_id,
        root=root,
        kind="weak form object",
        member_attribute="object_id",
        expected_type=FemWeakFormObject,
        find=hala_fem_weak_form_object_find,
    )


@lru_cache(maxsize=1)
def hala_fem_variational_formulation_archives() -> Tuple[FemVariationalFormulationArchive, ...]:
    return tuple(pack.formulation_archive for pack in hala_fem_result_object_packs())


def hala_fem_variational_formulation_archive_find(
    archive_id: str,
) -> Optional[FemVariationalFormulationArchive]:
    key = str(archive_id).strip().replace("\\", "/")
    if not key:
        return None

    archive = _find_by_attr(hala_fem_variational_formulation_archives(), "archive_id", key)
    if archive is not None:
        return archive

    pack = _hala_fem_resolve_result_object_pack(key)
    if pack is None:
        return None
    return pack.formulation_archive


def hala_fem_load_variational_formulation_archive(
    archive_id: str,
    *,
    root: str | Path | None = None,
) -> FemVariationalFormulationArchive:
    return _hala_fem_load_typed_collection_member(
        archive_id,
        root=root,
        kind="variational formulation archive",
        member_attribute="archive_id",
        expected_type=FemVariationalFormulationArchive,
        find=hala_fem_variational_formulation_archive_find,
    )


@lru_cache(maxsize=1)
def hala_fem_constraint_records() -> Tuple[FemConstraintRecord, ...]:
    records = []
    for pack in hala_fem_result_object_packs():
        records.extend(pack.constraint_records)
    return tuple(records)


def hala_fem_constraint_records_for_sample(sample_id: str) -> Tuple[FemConstraintRecord, ...]:
    pack = _hala_fem_resolve_result_object_pack(sample_id)
    if pack is None:
        raise KeyError(sample_id)
    return tuple(pack.constraint_records)


def hala_fem_constraint_record_find(record_id: str) -> Optional[FemConstraintRecord]:
    return _find_by_attr(hala_fem_constraint_records(), "record_id", record_id)


def hala_fem_load_constraint_record(
    record_id: str,
    *,
    root: str | Path | None = None,
) -> FemConstraintRecord:
    return _hala_fem_load_typed_collection_member(
        record_id,
        root=root,
        kind="constraint record",
        member_attribute="record_id",
        expected_type=FemConstraintRecord,
        find=hala_fem_constraint_record_find,
    )


@lru_cache(maxsize=1)
def hala_fem_interpretation_reports() -> Tuple[FemInterpretationReport, ...]:
    return tuple(pack.interpretation_report for pack in hala_fem_result_object_packs())


def hala_fem_interpretation_report_find(report_id: str) -> Optional[FemInterpretationReport]:
    key = str(report_id).strip().replace("\\", "/")
    if not key:
        return None

    report = _find_by_attr(hala_fem_interpretation_reports(), "report_id", key)
    if report is not None:
        return report

    pack = _hala_fem_resolve_result_object_pack(key)
    if pack is None:
        return None
    return pack.interpretation_report


def hala_fem_load_interpretation_report(
    report_id: str,
    *,
    root: str | Path | None = None,
) -> FemInterpretationReport:
    return _hala_fem_load_typed_collection_member(
        report_id,
        root=root,
        kind="interpretation report",
        member_attribute="report_id",
        expected_type=FemInterpretationReport,
        find=hala_fem_interpretation_report_find,
    )


def _fem_regression_sample_pack_by_id(sample_id: str) -> FemRegressionSamplePack:
    sample = hala_fem_regression_sample_pack_find(sample_id)
    if sample is not None:
        return sample
    raise KeyError(sample_id)


def _hala_fem_public_sample_builder(sample_id: str) -> FemRegressionSamplePack:
    if sample_id == "fem_variational_teaching_example":
        return hala_fem_build_teaching_example_sample()
    if sample_id == "fem_variational_research_patch_test":
        return hala_fem_build_research_reproduction_sample()
    return _fem_regression_sample_pack_by_id(sample_id)


def _hala_fem_task_acceptance_case(task: FemTaskSheetEntry) -> FemAcceptanceCase:
    for case_id in task.acceptance_case_ids:
        acceptance_case = hala_fem_acceptance_case_find(case_id)
        if acceptance_case is not None:
            return acceptance_case
    raise KeyError(f"no acceptance case is registered for task {task.task_id!r}")


def _hala_fem_is_bridge_free_route(execution_route: str, solver_name: str) -> bool:
    route = execution_route.strip().lower()
    solver = solver_name.strip().lower()
    if any(token in route for token in ("fenics", "dolfin", "comsol", "ansys")):
        return False
    if any(token in solver for token in ("fenics", "dolfin", "comsol", "ansys")):
        return False
    return route in {item.lower() for item in hala_fem_hardware_evaluation_lanes()}


def _hala_fem_asset_reference_resolves(asset_reference: str | Path) -> bool:
    key = str(asset_reference).replace("\\", "/").strip()
    if not key:
        return False

    for descriptor in hala_fem_formal_asset_descriptors():
        file_asset = descriptor.file_asset.replace("\\", "/")
        if key == descriptor.asset_id:
            return True
        if key == file_asset:
            return True
        if file_asset.startswith("rsrc/hala-fem/") and key == file_asset[len("rsrc/hala-fem/") :]:
            return True
        if key == Path(file_asset).name:
            return True
        if descriptor.logical_asset is not None and key == descriptor.logical_asset:
            return True

    for asset_key in hala_fem_list_formal_assets():
        normalized = asset_key.replace("\\", "/")
        if key == normalized or key == Path(normalized).name:
            return True
    return False


def _hala_fem_summarize_evidence_assets(
    evidence_assets: Sequence[str],
) -> Tuple[int, Tuple[str, ...]]:
    tokens = _ordered_unique_strings(evidence_assets)
    missing = tuple(
        asset_reference
        for asset_reference in tokens
        if not _hala_fem_asset_reference_resolves(asset_reference)
    )
    return len(tokens), missing


def _hala_fem_all_acceptance_evaluations_passed() -> bool:
    return all(item.passed for item in hala_fem_acceptance_evaluations())


def _hala_fem_public_workflow_is_self_hosted(entry: FemPublicWorkflowEntry) -> bool:
    sample = entry.regression_sample
    weak_form = sample.result_object_pack.weak_form_object
    archive = sample.result_object_pack.formulation_archive
    report = sample.result_object_pack.interpretation_report
    required_assets = (
        entry.task.asset_path,
        entry.result_object_pack.asset_path,
        entry.cache_pack.asset_path,
        entry.workspace_entry.asset_path,
        sample.asset_path,
        sample.result_object_pack.asset_path,
        sample.cache_pack.asset_path,
        weak_form.asset_path,
        archive.asset_path,
        report.asset_path,
    )
    if not all(_hala_fem_asset_reference_resolves(asset_reference) for asset_reference in required_assets):
        return False
    return all(
        _hala_fem_asset_reference_resolves(record.asset_path)
        for record in sample.result_object_pack.constraint_records
    )


def _hala_fem_all_public_workflows_ready_for_first_usable() -> bool:
    return all(entry.ready_for_first_usable for entry in hala_fem_public_workflow_entries())


def _hala_fem_all_public_workflows_bridge_free() -> bool:
    return all(entry.bridge_free for entry in hala_fem_public_workflow_entries())


def _hala_fem_all_public_workflows_self_hosted() -> bool:
    return all(
        _hala_fem_public_workflow_is_self_hosted(entry)
        for entry in hala_fem_public_workflow_entries()
    )


def _hala_fem_all_public_interpretation_reports_ready() -> bool:
    return all(
        sample.result_object_pack.interpretation_report.accepted
        and _hala_fem_asset_reference_resolves(sample.result_object_pack.interpretation_report.asset_path)
        for sample in hala_fem_regression_sample_packs()
    )


def _hala_fem_public_execution_route_adopted(route: str) -> bool:
    promoted_route = str(route).strip()
    if not promoted_route:
        return False
    for entry in hala_fem_public_workflow_entries():
        archive = entry.regression_sample.result_object_pack.formulation_archive
        if entry.execution_route == promoted_route:
            return True
        if entry.cache_pack.hardware_lane == promoted_route:
            return True
        if archive.assembly_route == promoted_route:
            return True
    return False


def _hala_fem_promotion_route_for_capability(capability_id: str) -> Optional[str]:
    return {
        "avx2_element_integration_batch_evaluation": "avx2_element_integration_batch",
        "avx512_assembly_and_sparse_solver_evaluation": "avx512_assembly_sparse_batch",
        "cuda_element_integration_and_postprocess_evaluation": "cuda_element_integration_postprocess",
    }.get(capability_id)


def _hala_fem_public_workflow_entry_matches(
    entry: FemPublicWorkflowEntry,
    identifier: str,
) -> bool:
    return identifier in {
        entry.entry_id,
        entry.task.task_id,
        entry.acceptance_case.case_id,
        entry.regression_sample.pack_id,
        entry.regression_sample.sample_id,
        entry.regression_sample.asset_path,
        entry.result_object_pack.pack_id,
        entry.result_object_pack.sample_id,
        entry.result_object_pack.asset_path,
        entry.cache_pack.pack_id,
        entry.cache_pack.sample_id,
        entry.cache_pack.asset_path,
    }


def _fem_present_object_ids(sample_pack: FemRegressionSamplePack) -> Tuple[str, ...]:
    return (
        "weak_form_object",
        "variational_formulation_archive",
        "constraint_record",
        "interpretation_report",
    )


def _fem_aggregate_metric(metric_id: str, values: Sequence[float]) -> float:
    comparator, _threshold = _FEM_METRIC_RULES[metric_id]
    if comparator == ">=":
        return float(min(values))
    return float(max(values))


@lru_cache(maxsize=1)
def hala_fem_acceptance_gate_evaluations() -> Tuple[FemGateEvaluation, ...]:
    return tuple(hala_fem_acceptance_report().gate_evaluations)


def hala_fem_acceptance_gate_evaluation_find(gate_id: str) -> Optional[FemGateEvaluation]:
    return _find_by_attr(hala_fem_acceptance_gate_evaluations(), "gate_id", gate_id)


@lru_cache(maxsize=1)
def hala_fem_acceptance_evaluations() -> Tuple[FemAcceptanceEvaluation, ...]:
    return tuple(hala_fem_acceptance_report().evaluations)


def hala_fem_acceptance_evaluation_find(case_id: str) -> Optional[FemAcceptanceEvaluation]:
    for evaluation in hala_fem_acceptance_evaluations():
        if evaluation.case.case_id == case_id:
            return evaluation
    return None


@lru_cache(maxsize=1)
def hala_fem_acceptance_report() -> FemAcceptanceReport:
    evaluations = []
    report_diagnostics = []
    for case in hala_fem_acceptance_cases():
        sample_pack = _fem_regression_sample_pack_by_id(case.sample_id)
        present_objects = _fem_present_object_ids(sample_pack)
        missing_objects = tuple(
            object_id for object_id in case.required_objects if object_id not in present_objects
        )
        metrics = {
            metric_id: float(sample_pack.result_object_pack.interpretation_report.metrics[metric_id])
            for metric_id in case.thresholds
        }
        case_diagnostics = list(sample_pack.diagnostics)
        if missing_objects:
            case_diagnostics.append(
                DiagnosticRecord(
                    code="HALA_FEM_ACCEPTANCE_CASE_MISSING_OBJECT",
                    severity=DiagnosticSeverity.WARNING,
                    message="acceptance case is missing one or more frozen formal objects",
                    context={"case_id": case.case_id, "missing_objects": list(missing_objects)},
                )
            )
        case_passed = (not missing_objects) and all(
            _metric_passes(metric_id, value) for metric_id, value in metrics.items()
        )
        if not case_passed:
            case_diagnostics.append(
                DiagnosticRecord(
                    code="HALA_FEM_ACCEPTANCE_CASE_FAILED",
                    severity=DiagnosticSeverity.WARNING,
                    message="acceptance case failed one or more foundation-freeze thresholds",
                    context={"case_id": case.case_id, "sample_id": case.sample_id},
                )
            )
        evaluation = FemAcceptanceEvaluation(
            case=case,
            sample_pack=sample_pack,
            missing_objects=missing_objects,
            metrics=metrics,
            passed=case_passed,
            diagnostics=tuple(case_diagnostics),
        )
        evaluations.append(evaluation)
        for record in evaluation.diagnostics:
            report_diagnostics.append(record)

    public_tasks = tuple(
        item for item in hala_fem_task_sheet() if item.commitment == FemCommitmentLevel.PUBLIC_MAINLINE
    )
    public_evaluations = tuple(item for item in evaluations if item.case.public)
    metrics = {
        "formal_object_coverage_ratio": _fem_aggregate_metric(
            "formal_object_coverage_ratio",
            [item.metrics["formal_object_coverage_ratio"] for item in evaluations],
        ),
        "workflow_coverage_ratio": _fem_aggregate_metric(
            "workflow_coverage_ratio",
            [item.metrics["workflow_coverage_ratio"] for item in evaluations],
        ),
        "public_task_sheet_ratio": (
            float(len(public_tasks)) / float(max(len(hala_fem_task_sheet()), 1))
        ),
        "public_acceptance_case_pass_ratio": (
            float(sum(1 for item in public_evaluations if item.passed))
            / float(max(len(public_evaluations), 1))
        ),
        "solver_residual_ratio": _fem_aggregate_metric(
            "solver_residual_ratio",
            [item.metrics["solver_residual_ratio"] for item in evaluations],
        ),
        "reference_error_ratio": _fem_aggregate_metric(
            "reference_error_ratio",
            [item.metrics["reference_error_ratio"] for item in evaluations],
        ),
        "condition_estimate": _fem_aggregate_metric(
            "condition_estimate",
            [item.metrics["condition_estimate"] for item in evaluations],
        ),
        "peak_storage_bytes_per_dof": _fem_aggregate_metric(
            "peak_storage_bytes_per_dof",
            [item.metrics["peak_storage_bytes_per_dof"] for item in evaluations],
        ),
    }
    gate_evaluations = tuple(
        FemGateEvaluation(
            gate_id=gate.gate_id,
            dimension=gate.dimension,
            metric_id=gate.metric_id,
            comparator=gate.comparator,
            threshold=float(gate.threshold),
            observed=float(metrics[gate.metric_id]),
            passed=_metric_passes(gate.metric_id, float(metrics[gate.metric_id])),
        )
        for gate in hala_fem_acceptance_gates()
    )

    seen = set()
    deduped_diagnostics = []
    report_diagnostics.append(
        DiagnosticRecord(
            code="HALA_FEM_ACCEPTANCE_REPORT_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="foundation-freeze acceptance report aggregates public teaching and research FEM cases",
            context={
                "case_ids": [item.case.case_id for item in evaluations],
                "task_ids": [item.task_id for item in hala_fem_task_sheet()],
            },
        )
    )
    for gate in gate_evaluations:
        if gate.passed:
            continue
        report_diagnostics.append(
            DiagnosticRecord(
                code="HALA_FEM_ACCEPTANCE_GATE_FAILED",
                severity=DiagnosticSeverity.WARNING,
                message="foundation-freeze acceptance gate failed",
                context={"gate_id": gate.gate_id, "metric_id": gate.metric_id},
            )
        )
    for record in report_diagnostics:
        key = _diagnostic_key(record)
        if key in seen:
            continue
        deduped_diagnostics.append(record)
        seen.add(key)

    return FemAcceptanceReport(
        report_id="acceptance_report.weak_form_variational_framework",
        evaluations=tuple(evaluations),
        gate_evaluations=gate_evaluations,
        metrics=metrics,
        diagnostics=tuple(deduped_diagnostics),
        passed=all(item.passed for item in evaluations) and all(item.passed for item in gate_evaluations),
    )


def _hala_fem_acceptance_report_matches(
    report: FemAcceptanceReport,
    identifier: str | Path | FemStage,
) -> bool:
    key = identifier.value if isinstance(identifier, FemStage) else str(identifier).strip()
    key = key.replace("\\", "/")
    if not key:
        return False
    return key in {
        "acceptance_report",
        report.report_id,
        report.asset_path,
        Path(report.asset_path).name,
        FemStage.FOUNDATION_FREEZE.value,
    }


def hala_fem_acceptance_report_find(
    identifier: str | Path | FemStage,
) -> Optional[FemAcceptanceReport]:
    report = hala_fem_acceptance_report()
    if _hala_fem_acceptance_report_matches(report, identifier):
        return report
    return None


def hala_fem_load_acceptance_report(
    identifier: str | Path | FemStage = "acceptance_report",
    *,
    root: str | Path | None = None,
) -> FemAcceptanceReport:
    report = hala_fem_acceptance_report_find(identifier)
    if report is None:
        raise KeyError(f"unknown FEM acceptance report {identifier!r}")

    workspace_entry = hala_fem_load_workspace_entry(root=root)
    loaded_report = workspace_entry.acceptance_report
    if not _hala_fem_acceptance_report_matches(loaded_report, report.report_id):
        raise KeyError(f"workspace entry did not contain FEM acceptance report {identifier!r}")
    return loaded_report


def _hala_fem_public_workflow_task_id(identifier: str | Path) -> Optional[str]:
    key = str(identifier).strip().replace("\\", "/")
    if not key:
        return None

    task = hala_fem_task_sheet_find(key)
    if task is not None:
        return task.task_id

    entry = hala_fem_public_workflow_entry_find(key)
    if entry is not None:
        return entry.task.task_id
    return None


def _hala_fem_public_workflow_case_id(identifier: str | Path) -> Optional[str]:
    key = str(identifier).strip().replace("\\", "/")
    if not key:
        return None

    evaluation = hala_fem_acceptance_evaluation_find(key)
    if evaluation is not None:
        return evaluation.case.case_id

    task_id = _hala_fem_public_workflow_task_id(key)
    if task_id is not None:
        task = hala_fem_task_sheet_find(task_id)
        if task is None:
            return None
        return _hala_fem_task_acceptance_case(task).case_id
    return None


def hala_fem_load_acceptance_evaluation(
    identifier: str | Path,
    *,
    root: str | Path | None = None,
) -> FemAcceptanceEvaluation:
    case_id = _hala_fem_public_workflow_case_id(identifier)
    if case_id is None:
        raise KeyError(f"unknown FEM acceptance evaluation {identifier!r}")

    report = hala_fem_load_acceptance_report(root=root)
    for evaluation in report.evaluations:
        if evaluation.case.case_id == case_id:
            return evaluation
    raise KeyError(f"acceptance report did not contain FEM acceptance evaluation {identifier!r}")


def hala_fem_foundation_freeze_ready() -> bool:
    return bool(hala_fem_acceptance_report().passed)


def hala_fem_foundation_freeze_snapshot() -> Mapping[str, Any]:
    acceptance_report = hala_fem_acceptance_report()
    result_object_semantic_evaluations = hala_fem_result_object_pack_semantic_evaluations()
    publication_gates = hala_fem_variational_foundation_publication_gates()
    return {
        "packet": HALA_FEM_FOUNDATION_PACKET,
        "stage": FemStage.FOUNDATION_FREEZE.value,
        "schema_version": HALA_FEM_VARIATIONAL_SCHEMA_VERSION,
        "version_tag": HALA_FEM_VARIATIONAL_VERSION_TAG,
        "version_semantics": HALA_FEM_FOUNDATION_VERSION_SEMANTICS,
        "foundation_ready": hala_fem_foundation_freeze_ready(),
        "public_capabilities": list(hala_fem_public_capabilities()),
        "internal_validation_capabilities": list(hala_fem_internal_validation_capabilities()),
        "capability_contract_ids": [item.capability_id for item in hala_fem_capability_contracts()],
        "runtime_alignment": list(hala_fem_runtime_alignment()),
        "integration_targets": list(hala_fem_integration_targets()),
        "reference_profiles": list(hala_fem_reference_profiles()),
        "hardware_evaluation_lanes": list(hala_fem_hardware_evaluation_lanes()),
        "shared_foundation_reuse_ids": [
            item.reuse_id for item in hala_fem_shared_foundation_reuse_points()
        ],
        "formal_object_ids": [item.object_id for item in hala_fem_formal_objects()],
        "workflow_ids": [item.workflow_id for item in hala_fem_workflow_contracts()],
        "task_ids": [item.task_id for item in hala_fem_task_sheet()],
        "acceptance_case_ids": [item.case_id for item in hala_fem_acceptance_cases()],
        "regression_sample_ids": [item.sample_id for item in hala_fem_regression_sample_packs()],
        "result_object_semantics_all_passed": all(
            item.passed for item in result_object_semantic_evaluations
        ),
        "result_object_semantic_evaluations": _plain_value(
            result_object_semantic_evaluations
        ),
        "variational_publication_gates_all_passed": all(item.passed for item in publication_gates),
        "variational_publication_gates": _plain_value(publication_gates),
        "acceptance_gate_evaluations": _plain_value(acceptance_report.gate_evaluations),
        "asset_paths": list(hala_fem_asset_paths()),
    }


@lru_cache(maxsize=1)
def hala_fem_capability_promotion_statuses() -> Tuple[FemCapabilityPromotionStatus, ...]:
    acceptance_report = hala_fem_acceptance_report()
    acceptance_ready = acceptance_report.passed and _hala_fem_all_acceptance_evaluations_passed()
    public_workflows_ready = _hala_fem_all_public_workflows_ready_for_first_usable()
    public_workflows_bridge_free = _hala_fem_all_public_workflows_bridge_free()
    public_workflows_self_hosted = _hala_fem_all_public_workflows_self_hosted()
    interpretation_reports_ready = _hala_fem_all_public_interpretation_reports_ready()
    statuses = []

    for rule in hala_fem_capability_promotion_rules():
        contract = hala_fem_capability_contract_find(rule.capability_id)
        evidence_asset_count, missing_evidence_assets = _hala_fem_summarize_evidence_assets(
            rule.evidence_assets
        )
        blocking_reasons: list[str] = []
        blocking_bridge_ids: list[str] = []

        if missing_evidence_assets:
            blocking_reasons.append("evidence_assets")

        if rule.capability_id == "comsol_workflow_migration_reference":
            if not acceptance_report.passed:
                blocking_reasons.extend(("foundation_freeze", "acceptance_gates"))
            if not public_workflows_self_hosted:
                blocking_reasons.append("self_hosted_assets")
            if not public_workflows_ready:
                blocking_reasons.append("public_workflows")
            if not public_workflows_bridge_free:
                blocking_reasons.append("external_bridges")
        elif rule.capability_id == "external_bridge_exit_plan":
            if not public_workflows_self_hosted:
                blocking_reasons.append("self_hosted_assets")
            if not public_workflows_ready:
                blocking_reasons.append("public_workflows")
            if not public_workflows_bridge_free:
                blocking_reasons.append("external_bridges")
                blocking_bridge_ids.append("fenics_runtime_validation_bridge")
        elif rule.capability_id == "ansys_mechanical_capability_threshold":
            if not acceptance_ready:
                blocking_reasons.append("acceptance_gates")
        elif rule.capability_id == "fenicsx_result_interpretation_threshold":
            if not interpretation_reports_ready or not public_workflows_self_hosted:
                blocking_reasons.append("interpretation_reports")
            if not acceptance_ready:
                blocking_reasons.append("acceptance_gates")
        else:
            promoted_route = _hala_fem_promotion_route_for_capability(rule.capability_id)
            if promoted_route is not None:
                if not acceptance_ready:
                    blocking_reasons.append("acceptance_gates")
                if not _hala_fem_public_execution_route_adopted(promoted_route):
                    blocking_reasons.append("hardware_lane_adoption")

        blocking_bridge_ids_tuple = _ordered_unique_strings(blocking_bridge_ids)
        blocking_reasons_tuple = _ordered_unique_strings(blocking_reasons)
        ready_for_promotion = not missing_evidence_assets and not blocking_reasons_tuple
        statuses.append(
            FemCapabilityPromotionStatus(
                capability_contract=contract,
                promotion_rule=rule,
                status="ready" if ready_for_promotion else "blocked",
                ready_for_promotion=ready_for_promotion,
                evidence_asset_count=evidence_asset_count,
                missing_evidence_asset_count=len(missing_evidence_assets),
                missing_evidence_assets=missing_evidence_assets,
                blocking_bridge_count=len(blocking_bridge_ids_tuple),
                blocking_bridge_ids=blocking_bridge_ids_tuple,
                blocking_reason_count=len(blocking_reasons_tuple),
                blocking_reasons=blocking_reasons_tuple,
            )
        )

    return tuple(statuses)


def hala_fem_capability_promotion_status_find(
    capability_id: str,
) -> Optional[FemCapabilityPromotionStatus]:
    key = str(capability_id).strip()
    if not key:
        return None
    for status in hala_fem_capability_promotion_statuses():
        contract_id = (
            status.capability_contract.capability_id
            if status.capability_contract is not None
            else None
        )
        if contract_id == key or status.promotion_rule.capability_id == key:
            return status
    return None


@lru_cache(maxsize=1)
def hala_fem_first_usable_readiness_report() -> FemFirstUsableReadinessReport:
    packet = hala_fem_foundation_packet()
    acceptance_report = hala_fem_acceptance_report()
    workflow_entries = hala_fem_public_workflow_entries()
    promotion_statuses = hala_fem_capability_promotion_statuses()
    public_workflow_count = len(workflow_entries)
    ready_public_workflow_count = sum(
        1 for entry in workflow_entries if entry.ready_for_first_usable
    )
    bridge_free_public_workflow_count = sum(1 for entry in workflow_entries if entry.bridge_free)
    foundation_ready = hala_fem_foundation_freeze_ready()
    acceptance_all_passed = _hala_fem_all_acceptance_evaluations_passed()
    pending_promotion_capability_ids = _ordered_unique_strings(
        (
            status.capability_contract.capability_id
            if status.capability_contract is not None
            else status.promotion_rule.capability_id
        )
        for status in promotion_statuses
        if status.promotion_rule.target_stage == FemStage.FIRST_USABLE
        and not status.ready_for_promotion
    )
    blocking_bridge_ids = _ordered_unique_strings(
        bridge_id
        for status in promotion_statuses
        if status.promotion_rule.target_stage == FemStage.FIRST_USABLE
        and not status.ready_for_promotion
        for bridge_id in status.blocking_bridge_ids
    )
    blocking_reasons: list[str] = []
    for status in promotion_statuses:
        if status.promotion_rule.target_stage != FemStage.FIRST_USABLE:
            continue
        if status.ready_for_promotion:
            continue
        blocking_reasons.extend(status.blocking_reasons)
    if not foundation_ready:
        blocking_reasons.append("foundation_freeze")
    if not acceptance_all_passed:
        blocking_reasons.append("acceptance_gates")
    if ready_public_workflow_count != public_workflow_count:
        blocking_reasons.append("public_workflows")
    if blocking_bridge_ids:
        blocking_reasons.append("external_bridges")
    if pending_promotion_capability_ids:
        blocking_reasons.append("pending_promotions")

    diagnostics = list(
        _merge_diagnostics(
            packet.diagnostics,
            acceptance_report.diagnostics,
            *(entry.diagnostics for entry in workflow_entries),
        )
    )
    if blocking_reasons:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_FEM_FIRST_USABLE_BLOCKED",
                severity=DiagnosticSeverity.WARNING,
                message="FEM first-usable capability promotion remains blocked",
                context={
                    "blocking_reasons": tuple(_ordered_unique_strings(blocking_reasons)),
                    "pending_promotion_capability_ids": pending_promotion_capability_ids,
                    "blocking_bridge_ids": blocking_bridge_ids,
                    "ready_public_workflow_count": ready_public_workflow_count,
                    "public_workflow_count": public_workflow_count,
                },
            )
        )
    else:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_FEM_FIRST_USABLE_READY",
                severity=DiagnosticSeverity.INFO,
                message="FEM first-usable capability promotion is ready to exit the frozen stage",
                context={
                    "ready_public_workflow_count": ready_public_workflow_count,
                    "public_workflow_count": public_workflow_count,
                },
            )
        )

    blocking_reasons_tuple = _ordered_unique_strings(blocking_reasons)
    return FemFirstUsableReadinessReport(
        report_id="fem_first_usable_readiness_report",
        current_stage=FemStage.FOUNDATION_FREEZE,
        target_stage=FemStage.FIRST_USABLE,
        target_stage_focus=_FEM_EXTERNAL_BRIDGE_POLICY["fenics_bridge_replacement_plan"],
        status="ready" if not blocking_reasons_tuple else "blocked",
        foundation_ready=foundation_ready,
        acceptance_all_passed=acceptance_all_passed,
        formal_object_coverage_ratio=float(
            acceptance_report.metrics.get("formal_object_coverage_ratio", 0.0)
        ),
        workflow_coverage_ratio=float(
            acceptance_report.metrics.get("workflow_coverage_ratio", 0.0)
        ),
        public_acceptance_case_pass_ratio=float(
            acceptance_report.metrics.get("public_acceptance_case_pass_ratio", 0.0)
        ),
        public_workflow_count=public_workflow_count,
        ready_public_workflow_count=ready_public_workflow_count,
        bridge_free_public_workflow_count=bridge_free_public_workflow_count,
        public_capability_count=len(packet.public_capabilities),
        internal_validation_capability_count=len(packet.internal_validation_capabilities),
        deliverable_count=len(packet.stage_deliverables),
        integration_target_count=len(packet.integration_targets),
        reference_profile_count=len(packet.reference_profiles),
        hardware_evaluation_lane_count=len(packet.hardware_evaluation_lanes),
        pending_promotion_capability_count=len(pending_promotion_capability_ids),
        pending_promotion_capability_ids=pending_promotion_capability_ids,
        blocking_bridge_count=len(blocking_bridge_ids),
        blocking_bridge_ids=blocking_bridge_ids,
        blocking_reason_count=len(blocking_reasons_tuple),
        blocking_reasons=blocking_reasons_tuple,
        diagnostics=tuple(diagnostics),
    )


@lru_cache(maxsize=1)
def hala_fem_first_usable_readiness_reports() -> Tuple[FemFirstUsableReadinessReport, ...]:
    return (hala_fem_first_usable_readiness_report(),)


def hala_fem_first_usable_readiness_report_find(
    identifier: str | Path | FemStage,
) -> Optional[FemFirstUsableReadinessReport]:
    key = identifier.value if isinstance(identifier, FemStage) else str(identifier).strip()
    key = key.replace("\\", "/")
    if not key:
        return None

    for report in hala_fem_first_usable_readiness_reports():
        if key in {
            report.report_id,
            report.target_stage.value,
            "first_usable_readiness_report",
            HALA_FEM_FIRST_USABLE_READINESS_ASSET,
            HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET,
            Path(HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET).name,
        }:
            return report
    return None


def hala_fem_load_first_usable_readiness_report(
    identifier: str | Path | FemStage,
    *,
    root: str | Path | None = None,
) -> FemFirstUsableReadinessReport:
    report = hala_fem_first_usable_readiness_report_find(identifier)
    if report is None:
        raise KeyError(f"unknown FEM first-usable readiness report {identifier!r}")
    if root is None:
        return report

    parsed = hala_fem_load_formal_asset("first_usable_readiness_report", root=root)
    if not isinstance(parsed, FemFirstUsableReadinessReport):
        raise TypeError("first_usable_readiness_report did not deserialize to FemFirstUsableReadinessReport")
    return parsed


def hala_fem_pack_to_json(value: Any, *, indent: int = 2) -> str:
    return json.dumps(_plain_value(value), indent=indent, ensure_ascii=False, sort_keys=True)


def hala_fem_pack_to_jsonl(values: Sequence[Any]) -> str:
    return "\n".join(
        json.dumps(_plain_value(value), ensure_ascii=False, sort_keys=True) for value in values
    )


def hala_fem_asset_paths() -> Tuple[str, ...]:
    return (
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        HALA_FEM_TASK_SHEET_FILE_ASSET,
        HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
        HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET,
        HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET,
        HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET,
        HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET,
        HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
        HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
        HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET,
    )


@lru_cache(maxsize=1)
def hala_fem_formal_asset_descriptors() -> Tuple[FemFormalAssetDescriptor, ...]:
    manifest_asset = HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET
    task_sheet_asset = HALA_FEM_TASK_SHEET_FILE_ASSET
    workspace_asset = HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET
    descriptors = [
        FemFormalAssetDescriptor(
            asset_id="foundation_manifest",
            kind="foundation_manifest",
            storage="json",
            file_asset=manifest_asset,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
        ),
        FemFormalAssetDescriptor(
            asset_id="task_sheet",
            kind="task_sheet",
            storage="jsonl",
            file_asset=task_sheet_asset,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
        ),
        FemFormalAssetDescriptor(
            asset_id="workspace_entry",
            kind="workspace_entry",
            storage="json",
            file_asset=workspace_asset,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            logical_asset=HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET,
            entry_id=hala_fem_workspace_entry().entry_id,
        ),
        FemFormalAssetDescriptor(
            asset_id="diagnostic_contract",
            kind="diagnostic_contract",
            storage="json",
            file_asset=HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
        ),
        FemFormalAssetDescriptor(
            asset_id="performance_baseline",
            kind="performance_baseline",
            storage="json",
            file_asset=HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
        ),
        FemFormalAssetDescriptor(
            asset_id="public_workflow_guide",
            kind="public_workflow_guide",
            storage="json",
            file_asset=HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
        ),
        FemFormalAssetDescriptor(
            asset_id="reference_workflow_guide",
            kind="reference_workflow_guide",
            storage="json",
            file_asset=HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET,
            commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
        ),
        FemFormalAssetDescriptor(
            asset_id="hardware_promotion_plan",
            kind="hardware_promotion_plan",
            storage="json",
            file_asset=HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
            commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
        ),
        FemFormalAssetDescriptor(
            asset_id="external_bridge_exit_plan",
            kind="external_bridge_exit_plan",
            storage="json",
            file_asset=HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
            commitment=FemCommitmentLevel.INTERNAL_VALIDATION,
        ),
        FemFormalAssetDescriptor(
            asset_id="first_usable_readiness_report",
            kind="first_usable_readiness_report",
            storage="json",
            file_asset=HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            report_id="fem_first_usable_readiness_report",
        ),
        FemFormalAssetDescriptor(
            asset_id="foundation_packet",
            kind="foundation_packet",
            storage="manifest_subobject",
            file_asset=manifest_asset,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
        ),
        FemFormalAssetDescriptor(
            asset_id="capability_contracts",
            kind="capability_contract_collection",
            storage="manifest_section",
            file_asset=manifest_asset,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            members=tuple(item.capability_id for item in hala_fem_capability_contracts()),
        ),
        FemFormalAssetDescriptor(
            asset_id="pde_fem_result_object_pack",
            kind="formal_asset_pack_bundle",
            storage="manifest_bundle",
            file_asset=manifest_asset,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            members=(
                "pde_fem_result_object_pack/weak_form_object",
                "pde_fem_result_object_pack/constraint_record",
                "pde_fem_result_object_pack/interpretation_report",
                _FEM_RESULT_OBJECT_PACK_ROOT,
            ),
        ),
        FemFormalAssetDescriptor(
            asset_id="assembly_and_solver_cache_pack",
            kind="formal_asset_pack_bundle",
            storage="manifest_bundle",
            file_asset=manifest_asset,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            members=(
                "assembly_and_solver_cache_pack/variational_formulation_archive",
                _FEM_ASSEMBLY_SOLVE_CACHE_PACK_ROOT,
            ),
        ),
        FemFormalAssetDescriptor(
            asset_id="multiphysics_regression_sample_pack",
            kind="formal_asset_pack_bundle",
            storage="manifest_bundle",
            file_asset=manifest_asset,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            members=(
                _FEM_REGRESSION_SAMPLE_PACK_ROOT,
                "multiphysics_regression_sample_pack/acceptance_report",
            ),
        ),
        FemFormalAssetDescriptor(
            asset_id="pde_fem_result_object_pack/weak_form_object",
            kind="weak_form_object_collection",
            storage="manifest_section",
            file_asset=manifest_asset,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            members=tuple(item.object_id for item in hala_fem_weak_form_objects()),
        ),
        FemFormalAssetDescriptor(
            asset_id="assembly_and_solver_cache_pack/variational_formulation_archive",
            kind="variational_formulation_archive_collection",
            storage="manifest_section",
            file_asset=manifest_asset,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            members=tuple(item.archive_id for item in hala_fem_variational_formulation_archives()),
        ),
        FemFormalAssetDescriptor(
            asset_id="pde_fem_result_object_pack/constraint_record",
            kind="constraint_record_collection",
            storage="manifest_section",
            file_asset=manifest_asset,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            members=tuple(item.record_id for item in hala_fem_constraint_records()),
        ),
        FemFormalAssetDescriptor(
            asset_id="pde_fem_result_object_pack/interpretation_report",
            kind="interpretation_report_collection",
            storage="manifest_section",
            file_asset=manifest_asset,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            members=tuple(item.report_id for item in hala_fem_interpretation_reports()),
        ),
        FemFormalAssetDescriptor(
            asset_id=_FEM_RESULT_OBJECT_PACK_ROOT,
            kind="result_object_pack_collection",
            storage="manifest_section",
            file_asset=manifest_asset,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            members=tuple(item.sample_id for item in hala_fem_result_object_packs()),
        ),
        FemFormalAssetDescriptor(
            asset_id=_FEM_ASSEMBLY_SOLVE_CACHE_PACK_ROOT,
            kind="assembly_solve_cache_pack_collection",
            storage="manifest_section",
            file_asset=manifest_asset,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            members=tuple(item.sample_id for item in hala_fem_assembly_solve_cache_packs()),
        ),
        FemFormalAssetDescriptor(
            asset_id=_FEM_REGRESSION_SAMPLE_PACK_ROOT,
            kind="regression_sample_pack_collection",
            storage="manifest_section",
            file_asset=manifest_asset,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            members=tuple(item.sample_id for item in hala_fem_regression_sample_packs()),
        ),
        FemFormalAssetDescriptor(
            asset_id="multiphysics_regression_sample_pack/acceptance_report",
            kind="acceptance_report",
            storage="manifest_subobject",
            file_asset=manifest_asset,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            report_id=hala_fem_acceptance_report().report_id,
        ),
        FemFormalAssetDescriptor(
            asset_id=HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET,
            kind="workspace_entry",
            storage="json",
            file_asset=workspace_asset,
            commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
            entry_id=hala_fem_workspace_entry().entry_id,
        ),
    ]

    for sample in hala_fem_regression_sample_packs():
        descriptors.append(
            FemFormalAssetDescriptor(
                asset_id=sample.asset_path,
                kind="regression_sample_pack",
                storage="manifest_section",
                file_asset=manifest_asset,
                commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
                sample_id=sample.sample_id,
                public=bool(sample.public),
            )
        )
        descriptors.append(
            FemFormalAssetDescriptor(
                asset_id=sample.result_object_pack.asset_path,
                kind="result_object_pack",
                storage="manifest_section",
                file_asset=manifest_asset,
                commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
                sample_id=sample.sample_id,
                public=bool(sample.public),
            )
        )
        descriptors.append(
            FemFormalAssetDescriptor(
                asset_id=sample.cache_pack.asset_path,
                kind="assembly_solve_cache_pack",
                storage="manifest_section",
                file_asset=manifest_asset,
                commitment=FemCommitmentLevel.PUBLIC_MAINLINE,
                sample_id=sample.sample_id,
                public=bool(sample.public),
            )
        )

    return tuple(sorted(descriptors, key=lambda item: item.asset_id))


def hala_fem_formal_asset_descriptor_find(
    asset_id_or_path: str | Path,
) -> Optional[FemFormalAssetDescriptor]:
    requested_key = str(asset_id_or_path).strip().replace("\\", "/")
    if not requested_key:
        return None

    descriptors = hala_fem_formal_asset_descriptors()
    for descriptor in descriptors:
        if requested_key == descriptor.asset_id or requested_key == descriptor.file_asset:
            return descriptor
        if descriptor.logical_asset is not None and requested_key == descriptor.logical_asset:
            return descriptor

    for descriptor in hala_fem_formal_file_assets():
        if _hala_fem_formal_file_asset_matches(descriptor, requested_key):
            return descriptor

    for descriptor in descriptors:
        if _hala_fem_formal_file_asset_matches(descriptor, requested_key):
            return descriptor
    return None


def hala_fem_resource_root(root: str | Path | None = None) -> Path:
    if root is None:
        return hala_resource_root(__file__, "hala-fem")

    candidate = Path(root)
    if (candidate / "assets").exists() and (candidate / "workspace_entry").exists():
        return candidate
    return candidate / "rsrc" / "hala-fem"


@lru_cache(maxsize=None)
def _hala_fem_type_hints(cls: type[Any]) -> Mapping[str, Any]:
    return get_type_hints(cls, globalns=globals(), localns=globals())


def _hala_fem_validate_version_fields(value: Any, *, context: str) -> None:
    schema_version = getattr(value, "schema_version", None)
    if schema_version is not None and int(schema_version) != HALA_FEM_VARIATIONAL_SCHEMA_VERSION:
        raise ValueError(
            f"{context} schema_version {schema_version!r} does not match "
            f"{HALA_FEM_VARIATIONAL_SCHEMA_VERSION!r}"
        )

    version_tag = getattr(value, "version_tag", None)
    if version_tag is not None and str(version_tag) != HALA_FEM_VARIATIONAL_VERSION_TAG:
        raise ValueError(
            f"{context} version_tag {version_tag!r} does not match "
            f"{HALA_FEM_VARIATIONAL_VERSION_TAG!r}"
        )


def _hala_fem_validate_foundation_packet(packet: FemFoundationPacket, *, context: str) -> None:
    if packet.packet != HALA_FEM_FOUNDATION_PACKET:
        raise ValueError(
            f"{context} packet {packet.packet!r} does not match {HALA_FEM_FOUNDATION_PACKET!r}"
        )
    if packet.version_semantics != HALA_FEM_FOUNDATION_VERSION_SEMANTICS:
        raise ValueError(
            f"{context} version_semantics {packet.version_semantics!r} does not match "
            f"{HALA_FEM_FOUNDATION_VERSION_SEMANTICS!r}"
        )
    if packet.stage != FemStage.FOUNDATION_FREEZE:
        raise ValueError(
            f"{context} stage {packet.stage.value!r} is not {FemStage.FOUNDATION_FREEZE.value!r}"
        )


def _hala_fem_validate_foundation_manifest_payload(
    payload: Mapping[str, Any],
    *,
    context: str,
) -> None:
    packet = str(payload.get("packet", ""))
    if packet != HALA_FEM_FOUNDATION_PACKET:
        raise ValueError(
            f"{context} packet {packet!r} does not match {HALA_FEM_FOUNDATION_PACKET!r}"
        )

    version_semantics = str(payload.get("version_semantics", ""))
    if version_semantics != HALA_FEM_FOUNDATION_VERSION_SEMANTICS:
        raise ValueError(
            f"{context} version_semantics {version_semantics!r} does not match "
            f"{HALA_FEM_FOUNDATION_VERSION_SEMANTICS!r}"
        )

    foundation_packet = payload.get("foundation_packet")
    if isinstance(foundation_packet, Mapping):
        _hala_fem_validate_foundation_packet(
            _hala_fem_dataclass_from_mapping(
                FemFoundationPacket,
                foundation_packet,
                context=f"{context}.foundation_packet",
            ),
            context=f"{context}.foundation_packet",
        )


def _hala_fem_coerce_value(expected_type: Any, value: Any) -> Any:
    if expected_type in (Any, object):
        return value

    origin = get_origin(expected_type)
    if origin in (Union, types.UnionType):
        if value is None:
            return None
        for candidate in get_args(expected_type):
            if candidate is type(None):
                continue
            try:
                return _hala_fem_coerce_value(candidate, value)
            except (TypeError, ValueError):
                continue
        raise TypeError(f"unable to coerce {value!r} into {expected_type!r}")

    if origin is tuple:
        args = get_args(expected_type)
        if len(args) == 2 and args[1] is Ellipsis:
            return tuple(_hala_fem_coerce_value(args[0], item) for item in value)
        return tuple(_hala_fem_coerce_value(arg, item) for arg, item in zip(args, value))

    if origin in (dict, Dict, cabc.Mapping, Mapping):
        key_type, value_type = get_args(expected_type) or (Any, Any)
        return {
            _hala_fem_coerce_value(key_type, key): _hala_fem_coerce_value(value_type, item)
            for key, item in dict(value).items()
        }

    if origin in (list, Sequence, cabc.Sequence):
        element_type = (get_args(expected_type) or (Any,))[0]
        return tuple(_hala_fem_coerce_value(element_type, item) for item in value)

    if isinstance(expected_type, type):
        if issubclass(expected_type, Enum):
            return expected_type(value)
        if is_dataclass(expected_type):
            return _hala_fem_dataclass_from_mapping(expected_type, value, context=expected_type.__name__)
        if expected_type in (str, int, float, bool):
            return expected_type(value)

    return value


def _hala_fem_dataclass_from_mapping(
    cls: type[Any],
    payload: Mapping[str, Any],
    *,
    context: str,
) -> Any:
    if not isinstance(payload, Mapping):
        raise TypeError(f"{context} must be a mapping")

    values: Dict[str, Any] = {}
    hints = _hala_fem_type_hints(cls)
    for field in fields(cls):
        if field.name not in payload:
            continue
        expected_type = hints.get(field.name, Any)
        values[field.name] = _hala_fem_coerce_value(expected_type, payload[field.name])

    result = cls(**values)
    _hala_fem_validate_version_fields(result, context=context)
    if isinstance(result, FemFoundationPacket):
        _hala_fem_validate_foundation_packet(result, context=context)
    return result


def _hala_fem_load_json(path: Path) -> Dict[str, Any]:
    payload = json.loads(_hala_fem_read_text(path))
    if not isinstance(payload, dict):
        raise TypeError(f"{path} must contain a JSON object")
    return payload


def _hala_fem_load_jsonl(path: Path) -> Tuple[Dict[str, Any], ...]:
    records = []
    for raw_line in _hala_fem_read_text(path).splitlines():
        line = raw_line.strip()
        if not line:
            continue
        payload = json.loads(line)
        if not isinstance(payload, dict):
            raise TypeError(f"{path} must contain JSON objects on each line")
        records.append(payload)
    return tuple(records)


def _hala_fem_read_text(path: Path) -> str:
    # Windows-authored formal assets may include a UTF-8 BOM.
    return path.read_text(encoding="utf-8-sig")


def _hala_fem_infer_mapping_type(payload: Mapping[str, Any]) -> Optional[type[Any]]:
    keys = set(payload)

    if {
        "foundation_packet",
        "workspace_entry",
        "regression_sample_packs",
        "acceptance_report",
    }.issubset(keys):
        return None
    if {
        "packet",
        "stage",
        "surface_packet",
        "version_semantics",
        "public_capabilities",
        "formal_objects",
    }.issubset(keys):
        return FemFoundationPacket
    if {
        "entry_id",
        "foundation_packet",
        "regression_samples",
        "acceptance_report",
    }.issubset(keys):
        return FemWorkspaceEntry
    if {
        "pack_id",
        "sample_id",
        "scenario",
        "workflow_id",
        "reference_profile",
        "result_object_pack",
        "cache_pack",
    }.issubset(keys):
        return FemRegressionSamplePack
    if {
        "pack_id",
        "sample_id",
        "primary_result_name",
        "result_shape",
        "weak_form_object",
        "formulation_archive",
    }.issubset(keys):
        return FemResultObjectPack
    if {
        "pack_id",
        "sample_id",
        "assembly_route",
        "hardware_lane",
        "solver_name",
        "matrix_shape",
    }.issubset(keys):
        return FemAssemblySolveCachePack
    if {
        "report_id",
        "evaluations",
        "gate_evaluations",
        "metrics",
        "diagnostics",
        "passed",
    }.issubset(keys):
        return FemAcceptanceReport
    if {
        "report_id",
        "current_stage",
        "target_stage",
        "target_stage_focus",
        "status",
        "foundation_ready",
        "acceptance_all_passed",
    }.issubset(keys):
        return FemFirstUsableReadinessReport
    if {
        "report_id",
        "weak_form_id",
        "archive_id",
        "sample_id",
        "summary_tags",
        "metrics",
        "thresholds",
    }.issubset(keys):
        return FemInterpretationReport
    if {
        "record_id",
        "weak_form_id",
        "constraint_kind",
        "boundary_scope",
        "target_field",
    }.issubset(keys):
        return FemConstraintRecord
    if {
        "archive_id",
        "weak_form_id",
        "formulation_kind",
        "pde_model_ref",
        "mesh_asset_ref",
    }.issubset(keys):
        return FemVariationalFormulationArchive
    if {
        "object_id",
        "display_name",
        "pde_family",
        "domain_dim",
        "term_sequence",
    }.issubset(keys):
        return FemWeakFormObject
    if {
        "term_id",
        "operator",
        "side",
        "coefficient_refs",
        "field_refs",
    }.issubset(keys):
        return FemWeakFormTerm
    if {
        "task_id",
        "title",
        "scenario",
        "primary_role",
        "workflow_lanes",
    }.issubset(keys):
        return FemTaskSheetEntry
    if {
        "case_id",
        "stage",
        "scenario",
        "workflow_lanes",
        "sample_id",
        "thresholds",
    }.issubset(keys):
        return FemAcceptanceCase
    if {
        "gate_id",
        "dimension",
        "metric_id",
        "comparator",
        "observed",
        "passed",
    }.issubset(keys):
        return FemGateEvaluation
    if {
        "case",
        "sample_pack",
        "missing_objects",
        "metrics",
        "passed",
    }.issubset(keys):
        return FemAcceptanceEvaluation
    if {
        "template_id",
        "scenario",
        "workflow_id",
        "asset_path",
        "commitment",
        "reference_profile",
    }.issubset(keys):
        return FemTemplateAsset
    if {
        "deliverable_id",
        "category",
        "asset_path",
        "stage",
        "commitment",
        "audience",
    }.issubset(keys):
        return FemStageDeliverable
    if {
        "bridge_id",
        "upstream",
        "scope",
        "commitment",
        "replacement_plan",
        "exit_condition",
    }.issubset(keys):
        return FemExternalBridge
    if {
        "capability_id",
        "display_name",
        "stage",
        "public_entry",
        "workflow_lanes",
        "promotion_rule_ref",
        "scope_summary",
    }.issubset(keys):
        return FemCapabilityContract
    if {
        "capability_id",
        "current_commitment",
        "target_stage",
        "target_outcome",
        "condition",
        "evidence_assets",
    }.issubset(keys):
        return FemCapabilityPromotionRule
    if {
        "reuse_id",
        "foundation_owner",
        "foundation_asset",
        "reuse_kind",
        "purpose",
    }.issubset(keys):
        return FemSharedFoundationReusePoint
    if {
        "object_id",
        "display_name",
        "asset_path",
        "commitment",
        "required_by_workflows",
    }.issubset(keys):
        return FemFormalObject
    if {
        "document_id",
        "display_name",
        "category",
        "stage",
        "summary",
        "sections",
    }.issubset(keys):
        return FemFoundationDocument
    if {
        "pack_id",
        "asset_root",
        "contained_assets",
        "reuse_workflows",
        "commitment",
    }.issubset(keys):
        return FemFormalAssetPack
    if {
        "workflow_id",
        "display_name",
        "required_objects",
        "outputs",
        "commitment",
    }.issubset(keys):
        return FemWorkflowContract
    if {
        "gate_id",
        "dimension",
        "metric_id",
        "comparator",
        "threshold",
        "unit",
    }.issubset(keys):
        return FemAcceptanceGate
    if {
        "surface",
        "selected_backend",
        "fallback_backend",
        "native_library_loaded",
        "available_backends",
        "operations",
    }.issubset(keys):
        return PythonSurfaceBackendPacket
    if {"code", "severity", "message", "context"}.issubset(keys):
        return DiagnosticRecord
    return None


def _hala_fem_parse_payload(payload: Any, *, context: str) -> Any:
    if isinstance(payload, Mapping):
        inferred = _hala_fem_infer_mapping_type(payload)
        if inferred is None:
            if {
                "foundation_packet",
                "workspace_entry",
                "regression_sample_packs",
                "acceptance_report",
            }.issubset(set(payload)):
                _hala_fem_validate_foundation_manifest_payload(payload, context=context)
            return dict(payload)
        return _hala_fem_dataclass_from_mapping(inferred, payload, context=context)

    if isinstance(payload, Sequence) and not isinstance(payload, (str, bytes, bytearray)):
        items = tuple(payload)
        if not items:
            return tuple()
        first = items[0]
        if isinstance(first, Mapping):
            inferred = _hala_fem_infer_mapping_type(first)
            if inferred is not None:
                return tuple(
                    _hala_fem_dataclass_from_mapping(
                        inferred,
                        item,
                        context=f"{context}[{index}]",
                    )
                    for index, item in enumerate(items)
                )
        return items

    return payload


def _hala_fem_manifest_section_specs() -> Tuple[Tuple[str, type[Any]], ...]:
    return (
        ("capability_contracts", FemCapabilityContract),
        ("weak_form_objects", FemWeakFormObject),
        ("variational_formulation_archives", FemVariationalFormulationArchive),
        ("constraint_records", FemConstraintRecord),
        ("interpretation_reports", FemInterpretationReport),
        ("result_object_packs", FemResultObjectPack),
        ("assembly_solve_cache_packs", FemAssemblySolveCachePack),
        ("regression_sample_packs", FemRegressionSamplePack),
    )


def _hala_fem_parse_manifest_section(
    manifest: Mapping[str, Any],
    section: str,
    cls: type[Any],
    *,
    context: str,
) -> Tuple[Any, ...]:
    payloads = manifest.get(section, ())
    if not isinstance(payloads, Sequence):
        raise TypeError(f"{context} section {section!r} must be a sequence")
    return tuple(
        _hala_fem_dataclass_from_mapping(cls, payload, context=f"{context}.{section}[{index}]")
        for index, payload in enumerate(payloads)
    )


def _hala_fem_parse_named_manifest_payload(
    manifest: Mapping[str, Any],
    key: str,
    *,
    context: str,
) -> Any:
    if key == "foundation_packet":
        return _hala_fem_dataclass_from_mapping(
            FemFoundationPacket,
            manifest["foundation_packet"],
            context=f"{context}.foundation_packet",
        )
    if key == "multiphysics_regression_sample_pack/acceptance_report":
        return _hala_fem_dataclass_from_mapping(
            FemAcceptanceReport,
            manifest["acceptance_report"],
            context=f"{context}.acceptance_report",
        )

    section_lookup = {
        "capability_contracts": ("capability_contracts", FemCapabilityContract),
        "pde_fem_result_object_pack/weak_form_object": ("weak_form_objects", FemWeakFormObject),
        "assembly_and_solver_cache_pack/variational_formulation_archive": (
            "variational_formulation_archives",
            FemVariationalFormulationArchive,
        ),
        "pde_fem_result_object_pack/constraint_record": ("constraint_records", FemConstraintRecord),
        "pde_fem_result_object_pack/interpretation_report": (
            "interpretation_reports",
            FemInterpretationReport,
        ),
        _FEM_RESULT_OBJECT_PACK_ROOT: ("result_object_packs", FemResultObjectPack),
        _FEM_ASSEMBLY_SOLVE_CACHE_PACK_ROOT: (
            "assembly_solve_cache_packs",
            FemAssemblySolveCachePack,
        ),
        _FEM_REGRESSION_SAMPLE_PACK_ROOT: ("regression_sample_packs", FemRegressionSamplePack),
    }
    if key in section_lookup:
        section, cls = section_lookup[key]
        return _hala_fem_parse_manifest_section(manifest, section, cls, context=context)

    for section, cls in _hala_fem_manifest_section_specs():
        matches = []
        for index, payload in enumerate(manifest.get(section, ())):
            if isinstance(payload, Mapping) and str(payload.get("asset_path", "")) == key:
                matches.append(
                    _hala_fem_dataclass_from_mapping(
                        cls,
                        payload,
                        context=f"{context}.{section}[{index}]",
                    )
                )
        if matches:
            return matches[0] if len(matches) == 1 else tuple(matches)

    raise KeyError(key)


def hala_fem_formal_asset_catalog() -> Mapping[str, Mapping[str, Any]]:
    catalog: Dict[str, Dict[str, Any]] = {}
    for descriptor in hala_fem_formal_asset_descriptors():
        payload = descriptor.to_dict()
        asset_id = payload.pop("asset_id")
        if payload.get("logical_asset") in (None, asset_id):
            payload.pop("logical_asset")
        if not payload.get("members"):
            payload.pop("members")
        if payload.get("sample_id") is None:
            payload.pop("sample_id")
        if payload.get("report_id") is None:
            payload.pop("report_id")
        if payload.get("entry_id") is None:
            payload.pop("entry_id")
        if payload.get("public") is None:
            payload.pop("public")
        catalog[asset_id] = payload

    for alias, relative_path in _FEM_FORMAL_FILE_ASSETS.items():
        alias_payload = dict(catalog[alias])
        catalog[f"rsrc/hala-fem/{relative_path.as_posix()}"] = dict(alias_payload)
        catalog[relative_path.as_posix()] = dict(alias_payload)
        catalog[relative_path.name] = dict(alias_payload)
    for descriptor in hala_fem_formal_asset_descriptors():
        if descriptor.logical_asset:
            alias_payload = dict(catalog[descriptor.asset_id])
            alias_payload.pop("logical_asset", None)
            catalog[descriptor.logical_asset] = alias_payload

    return {key: dict(value) for key, value in sorted(catalog.items(), key=lambda item: item[0])}


def hala_fem_list_formal_assets() -> Tuple[str, ...]:
    return tuple(sorted(hala_fem_formal_asset_catalog()))


@lru_cache(maxsize=1)
def hala_fem_formal_file_assets() -> Tuple[FemFormalAssetDescriptor, ...]:
    descriptors = []
    for asset_id in _FEM_FORMAL_FILE_ASSETS:
        descriptor = hala_fem_formal_asset_descriptor_find(asset_id)
        if descriptor is None:
            raise LookupError(f"missing canonical FEM formal file asset descriptor {asset_id!r}")
        descriptors.append(descriptor)
    return tuple(descriptors)


def _hala_fem_relative_file_asset_path(file_asset: str) -> str:
    normalized = file_asset.replace("\\", "/")
    prefix = "rsrc/hala-fem/"
    if normalized.startswith(prefix):
        return normalized[len(prefix) :]
    return normalized


def _hala_fem_formal_file_asset_matches(
    descriptor: FemFormalAssetDescriptor,
    key: str,
) -> bool:
    normalized = key.strip().replace("\\", "/")
    if not normalized:
        return False
    if normalized == descriptor.asset_id or normalized == descriptor.file_asset:
        return True
    if descriptor.logical_asset is not None and normalized == descriptor.logical_asset:
        return True
    if normalized == _hala_fem_relative_file_asset_path(descriptor.file_asset):
        return True
    return Path(descriptor.file_asset).name == Path(normalized).name


def hala_fem_formal_file_asset_find(
    asset_id_or_path: str | Path,
) -> Optional[FemFormalAssetDescriptor]:
    requested_key = str(asset_id_or_path)
    for descriptor in hala_fem_formal_file_assets():
        if _hala_fem_formal_file_asset_matches(descriptor, requested_key):
            return descriptor
    return None


def hala_fem_formal_file_asset(asset_id_or_path: str | Path) -> str:
    descriptor = hala_fem_formal_file_asset_find(asset_id_or_path)
    requested_key = str(asset_id_or_path).replace("\\", "/")
    if descriptor is None:
        raise KeyError(f"unknown HaLa FEM formal file asset {requested_key!r}")

    payload = _hala_fem_authoritative_formal_asset_value(descriptor)
    if descriptor.storage == "jsonl":
        return hala_fem_pack_to_jsonl(payload)
    return hala_fem_pack_to_json(payload)


def _hala_fem_resolve_file_asset_path(
    asset_id_or_path: str | Path,
    *,
    root: str | Path | None = None,
) -> Path:
    requested_key = str(asset_id_or_path).replace("\\", "/")
    requested_path = Path(asset_id_or_path)
    if requested_path.is_absolute():
        return requested_path

    resource_root = hala_fem_resource_root(root)
    if requested_key in _FEM_FORMAL_FILE_ASSETS:
        return resource_root / _FEM_FORMAL_FILE_ASSETS[requested_key]
    if requested_key.startswith("rsrc/hala-fem/"):
        return resource_root.parent.parent / requested_path
    if requested_path.suffix:
        project_root = resource_root.parent.parent
        project_candidate = project_root / requested_path
        if project_candidate.exists():
            return project_candidate
        return resource_root / requested_path
    return resource_root / requested_path


def _hala_fem_load_disk_backed_formal_asset(
    descriptor: FemFormalAssetDescriptor,
    *,
    root: str | Path | None = None,
) -> Any:
    target = _hala_fem_resolve_file_asset_path(descriptor.file_asset, root=root)
    if not target.exists():
        raise FileNotFoundError(f"missing HaLa FEM formal asset file: {target}")

    if descriptor.asset_id == "foundation_manifest":
        return hala_fem_load_foundation_manifest(root=root)
    if descriptor.asset_id == "task_sheet":
        return hala_fem_load_task_sheet(root=root)
    if descriptor.kind == "workspace_entry":
        return hala_fem_load_workspace_entry(root=root)
    if descriptor.storage == "jsonl":
        return _hala_fem_parse_payload(_hala_fem_load_jsonl(target), context=str(target))
    return _hala_fem_parse_payload(_hala_fem_load_json(target), context=str(target))


def hala_fem_formal_file_asset_read(
    asset_id_or_path: str | Path,
    *,
    root: str | Path | None = None,
) -> str:
    descriptor = hala_fem_formal_file_asset_find(asset_id_or_path)
    requested_key = str(asset_id_or_path).replace("\\", "/")
    if descriptor is None:
        raise KeyError(f"unknown HaLa FEM formal file asset {requested_key!r}")

    target = _hala_fem_resolve_file_asset_path(descriptor.file_asset, root=root)
    if not target.exists():
        raise FileNotFoundError(f"missing HaLa FEM formal file asset file: {target}")
    return _hala_fem_read_text(target)


def _hala_fem_authoritative_formal_asset_value(
    descriptor: FemFormalAssetDescriptor,
) -> Any:
    if descriptor.asset_id == "foundation_manifest":
        return hala_fem_foundation_manifest()
    if descriptor.asset_id == "task_sheet":
        return hala_fem_task_sheet()
    if descriptor.kind == "workspace_entry":
        return hala_fem_workspace_entry()
    if descriptor.asset_id == "diagnostic_contract":
        return hala_fem_diagnostic_contract()
    if descriptor.asset_id == "performance_baseline":
        return hala_fem_performance_baseline()
    if descriptor.asset_id == "public_workflow_guide":
        return hala_fem_public_workflow_guide()
    if descriptor.asset_id == "reference_workflow_guide":
        return hala_fem_reference_workflow_guide()
    if descriptor.asset_id == "hardware_promotion_plan":
        return hala_fem_hardware_promotion_plan()
    if descriptor.asset_id == "external_bridge_exit_plan":
        return hala_fem_external_bridge_exit_plan()
    if descriptor.asset_id == "first_usable_readiness_report":
        return hala_fem_first_usable_readiness_report()
    if descriptor.kind == "formal_asset_pack_bundle":
        return _hala_fem_load_formal_pack_bundle(
            hala_fem_foundation_manifest(),
            descriptor.asset_id,
            context=descriptor.asset_id,
        )
    return _hala_fem_parse_named_manifest_payload(
        hala_fem_foundation_manifest(),
        descriptor.asset_id,
        context=descriptor.asset_id,
    )


def _hala_fem_normalize_payload(value: Any) -> Any:
    plain = _plain_value(value)
    if isinstance(plain, Mapping):
        return {
            str(key): _hala_fem_normalize_payload(item)
            for key, item in sorted(plain.items(), key=lambda pair: str(pair[0]))
        }
    if isinstance(plain, (list, tuple)):
        return tuple(_hala_fem_normalize_payload(item) for item in plain)
    return plain


def hala_fem_load_foundation_manifest(
    root: str | Path | None = None,
) -> Mapping[str, Any]:
    target = _hala_fem_resolve_file_asset_path("foundation_manifest", root=root)
    payload = _hala_fem_load_json(target)
    _hala_fem_validate_foundation_manifest_payload(payload, context=str(target))
    return payload


def hala_fem_load_task_sheet(
    root: str | Path | None = None,
) -> Tuple[FemTaskSheetEntry, ...]:
    target = _hala_fem_resolve_file_asset_path("task_sheet", root=root)
    parsed = _hala_fem_parse_payload(_hala_fem_load_jsonl(target), context=str(target))
    if not isinstance(parsed, tuple):
        raise TypeError(f"{target} did not deserialize to a task-sheet tuple")
    return parsed


def hala_fem_load_task_sheet_entry(
    identifier: str | Path,
    *,
    root: str | Path | None = None,
) -> FemTaskSheetEntry:
    task_id = _hala_fem_public_workflow_task_id(identifier)
    if task_id is None:
        raise KeyError(f"unknown FEM task sheet entry {identifier!r}")

    task = _find_by_attr(hala_fem_load_task_sheet(root=root), "task_id", task_id)
    if task is None:
        raise KeyError(f"task sheet did not contain FEM task entry {identifier!r}")
    return task


def _hala_fem_workspace_entry_matches(
    entry: FemWorkspaceEntry,
    identifier: str | Path,
) -> bool:
    key = str(identifier).strip().replace("\\", "/")
    if not key:
        return False
    return key in {
        "workspace_entry",
        entry.entry_id,
        entry.asset_path,
        HALA_FEM_WORKSPACE_ENTRY_ASSET,
        HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET,
        HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
        Path(entry.asset_path).name,
        Path(HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET).name,
    }


def hala_fem_load_workspace_entry(
    identifier: str | Path = "workspace_entry",
    *,
    root: str | Path | None = None,
) -> FemWorkspaceEntry:
    seed = hala_fem_workspace_entry_find(identifier)
    if seed is None:
        raise KeyError(f"unknown FEM workspace entry {identifier!r}")
    target = _hala_fem_resolve_file_asset_path("workspace_entry", root=root)
    parsed = _hala_fem_parse_payload(_hala_fem_load_json(target), context=str(target))
    if not isinstance(parsed, FemWorkspaceEntry):
        raise TypeError(f"{target} did not deserialize to FemWorkspaceEntry")
    if not (
        _hala_fem_workspace_entry_matches(parsed, identifier)
        or _hala_fem_workspace_entry_matches(parsed, seed.entry_id)
    ):
        raise KeyError(f"{target} did not contain FEM workspace entry {identifier!r}")
    return parsed


def _hala_fem_load_formal_pack_bundle(
    manifest: Mapping[str, Any],
    bundle_id: str,
    *,
    context: str,
) -> Mapping[str, Any]:
    pack_payload = next(
        (
            payload
            for payload in manifest.get("formal_asset_packs", ())
            if isinstance(payload, Mapping)
            and (
                str(payload.get("pack_id", "")) == bundle_id
                or str(payload.get("asset_root", "")) == bundle_id
            )
        ),
        None,
    )
    if pack_payload is None:
        raise KeyError(bundle_id)

    asset_pack = _hala_fem_dataclass_from_mapping(
        FemFormalAssetPack,
        pack_payload,
        context=f"{context}.formal_asset_pack",
    )
    if bundle_id == "pde_fem_result_object_pack":
        return {
            "asset_pack": asset_pack,
            "weak_form_objects": _hala_fem_parse_named_manifest_payload(
                manifest,
                "pde_fem_result_object_pack/weak_form_object",
                context=context,
            ),
            "constraint_records": _hala_fem_parse_named_manifest_payload(
                manifest,
                "pde_fem_result_object_pack/constraint_record",
                context=context,
            ),
            "interpretation_reports": _hala_fem_parse_named_manifest_payload(
                manifest,
                "pde_fem_result_object_pack/interpretation_report",
                context=context,
            ),
            "result_object_packs": _hala_fem_parse_named_manifest_payload(
                manifest,
                _FEM_RESULT_OBJECT_PACK_ROOT,
                context=context,
            ),
        }
    if bundle_id == "assembly_and_solver_cache_pack":
        return {
            "asset_pack": asset_pack,
            "variational_formulation_archives": _hala_fem_parse_named_manifest_payload(
                manifest,
                "assembly_and_solver_cache_pack/variational_formulation_archive",
                context=context,
            ),
            "assembly_solve_cache_packs": _hala_fem_parse_named_manifest_payload(
                manifest,
                _FEM_ASSEMBLY_SOLVE_CACHE_PACK_ROOT,
                context=context,
            ),
        }
    if bundle_id == "multiphysics_regression_sample_pack":
        return {
            "asset_pack": asset_pack,
            "regression_sample_packs": _hala_fem_parse_named_manifest_payload(
                manifest,
                _FEM_REGRESSION_SAMPLE_PACK_ROOT,
                context=context,
            ),
            "acceptance_report": _hala_fem_parse_named_manifest_payload(
                manifest,
                "multiphysics_regression_sample_pack/acceptance_report",
                context=context,
            ),
        }
    raise KeyError(bundle_id)


def hala_fem_load_formal_asset(
    asset_id_or_path: str | Path,
    *,
    root: str | Path | None = None,
) -> Any:
    requested_key = str(asset_id_or_path).replace("\\", "/")
    candidate = _hala_fem_resolve_file_asset_path(asset_id_or_path, root=root)
    if candidate.exists() and candidate.suffix.lower() in {".json", ".jsonl"}:
        if candidate.suffix.lower() == ".jsonl":
            return _hala_fem_parse_payload(_hala_fem_load_jsonl(candidate), context=str(candidate))
        return _hala_fem_parse_payload(_hala_fem_load_json(candidate), context=str(candidate))

    descriptor = hala_fem_formal_asset_descriptor_find(requested_key)
    if descriptor is not None:
        if descriptor.storage in {"json", "jsonl"}:
            return _hala_fem_load_disk_backed_formal_asset(descriptor, root=root)

        manifest = hala_fem_load_foundation_manifest(root=root)
        if descriptor.storage == "manifest_bundle":
            return _hala_fem_load_formal_pack_bundle(
                manifest,
                descriptor.asset_id,
                context=descriptor.asset_id,
            )
        return _hala_fem_parse_named_manifest_payload(
            manifest,
            descriptor.asset_id,
            context=descriptor.asset_id,
        )

    raise KeyError(
        f"unknown HaLa FEM formal asset {requested_key!r}; "
        f"available assets: {', '.join(hala_fem_list_formal_assets())}"
    )


def hala_fem_validate_formal_asset(
    asset_id_or_path: str | Path,
    *,
    root: str | Path | None = None,
) -> bool:
    descriptor = hala_fem_formal_asset_descriptor_find(asset_id_or_path)
    requested_key = str(asset_id_or_path).replace("\\", "/")
    if descriptor is None:
        raise KeyError(
            f"unknown HaLa FEM formal asset {requested_key!r}; "
            f"available assets: {', '.join(hala_fem_list_formal_assets())}"
        )

    if descriptor.storage in {"json", "jsonl"}:
        observed = _hala_fem_load_disk_backed_formal_asset(descriptor, root=root)
    else:
        observed = hala_fem_load_formal_asset(descriptor.asset_id, root=root)
    expected = _hala_fem_authoritative_formal_asset_value(descriptor)

    if _hala_fem_normalize_payload(observed) != _hala_fem_normalize_payload(expected):
        raise ValueError(
            f"formal asset {descriptor.asset_id!r} does not match the "
            f"{HALA_FEM_FOUNDATION_VERSION_SEMANTICS!r} frozen payload"
        )
    return True


def hala_fem_formal_file_asset_write(
    asset_id_or_path: str | Path,
    *,
    root: str | Path | None = None,
) -> Path:
    descriptor = hala_fem_formal_file_asset_find(asset_id_or_path)
    requested_key = str(asset_id_or_path).replace("\\", "/")
    if descriptor is None:
        raise KeyError(f"unknown HaLa FEM formal file asset {requested_key!r}")

    output_path = _hala_fem_resolve_file_asset_path(descriptor.file_asset, root=root)
    output_path.parent.mkdir(parents=True, exist_ok=True)
    output_path.write_text(hala_fem_formal_file_asset(descriptor.asset_id), encoding="utf-8")
    return output_path


def hala_fem_formal_file_asset_validate(
    asset_id_or_path: str | Path,
    *,
    root: str | Path | None = None,
) -> bool:
    descriptor = hala_fem_formal_file_asset_find(asset_id_or_path)
    requested_key = str(asset_id_or_path).replace("\\", "/")
    if descriptor is None:
        raise KeyError(f"unknown HaLa FEM formal file asset {requested_key!r}")
    return hala_fem_validate_formal_asset(descriptor.asset_id, root=root)


@lru_cache(maxsize=1)
def hala_fem_foundation_asset_documents() -> Dict[str, Any]:
    documents: Dict[str, Any] = {}
    for descriptor in hala_fem_formal_file_assets():
        documents[descriptor.file_asset] = _plain_value(
            _hala_fem_authoritative_formal_asset_value(descriptor)
        )
    return documents


def hala_fem_foundation_asset_document(
    asset_id_or_path: str | Path,
) -> Any | None:
    descriptor = hala_fem_formal_file_asset_find(asset_id_or_path)
    if descriptor is None:
        return None
    document = hala_fem_foundation_asset_documents().get(descriptor.file_asset)
    return None if document is None else _plain_value(document)


def hala_fem_foundation_asset_document_read(
    asset_id_or_path: str | Path,
    *,
    root: str | Path | None = None,
) -> str:
    descriptor = hala_fem_formal_file_asset_find(asset_id_or_path)
    requested_key = str(asset_id_or_path).replace("\\", "/")
    if descriptor is None:
        raise KeyError(f"unknown FEM foundation asset document {requested_key!r}")
    return hala_fem_formal_file_asset_read(descriptor.asset_id, root=root)


def hala_fem_foundation_asset_status(
    asset_id_or_path: str | Path,
    *,
    root: str | Path | None = None,
) -> Optional[FemFoundationAssetStatus]:
    descriptor = hala_fem_formal_file_asset_find(asset_id_or_path)
    if descriptor is None:
        return None

    return _hala_fem_foundation_asset_status_from_descriptor(descriptor, root=root)


def _hala_fem_foundation_asset_status_from_descriptor(
    descriptor: FemFormalAssetDescriptor,
    *,
    root: str | Path | None = None,
) -> FemFoundationAssetStatus:
    resolved_path = _hala_fem_resolve_file_asset_path(descriptor.file_asset, root=root)
    exists = resolved_path.exists()
    in_sync = False
    if exists:
        try:
            hala_fem_formal_file_asset_validate(descriptor.asset_id, root=root)
            in_sync = True
        except (TypeError, ValueError):
            in_sync = False

    return FemFoundationAssetStatus(
        asset_path=descriptor.file_asset,
        resolved_path=str(resolved_path),
        exists=exists,
        in_sync=in_sync,
    )


def hala_fem_foundation_asset_statuses(
    *,
    root: str | Path | None = None,
) -> Tuple[FemFoundationAssetStatus, ...]:
    return tuple(
        _hala_fem_foundation_asset_status_from_descriptor(descriptor, root=root)
        for descriptor in hala_fem_formal_file_assets()
    )


def _hala_fem_foundation_asset_statuses_in_sync(
    statuses: Sequence[FemFoundationAssetStatus],
) -> bool:
    return bool(statuses) and all(status.exists and status.in_sync for status in statuses)


def hala_fem_foundation_assets_in_sync(
    *,
    root: str | Path | None = None,
) -> bool:
    statuses = hala_fem_foundation_asset_statuses(root=root)
    return _hala_fem_foundation_asset_statuses_in_sync(statuses)


def hala_fem_foundation_manifest() -> Mapping[str, Any]:
    foundation_packet = hala_fem_foundation_packet()
    acceptance_report = hala_fem_acceptance_report()
    regression_samples = hala_fem_regression_sample_packs()
    workspace_entry = hala_fem_workspace_entry()
    document_assets = hala_fem_foundation_documents()
    manifest = dict(_plain_value(foundation_packet))
    manifest["foundation_packet"] = _plain_value(foundation_packet)
    manifest["surface_packet"] = _plain_value(foundation_packet.surface_packet)
    manifest["workflows_served"] = _plain_value(foundation_packet.workflows)
    manifest["acceptance_report"] = _plain_value(acceptance_report)
    manifest["public_capabilities"] = list(hala_fem_public_capabilities())
    manifest["internal_validation_capabilities"] = list(hala_fem_internal_validation_capabilities())
    manifest["capability_contracts"] = _plain_value(hala_fem_capability_contracts())
    manifest["runtime_alignment"] = list(hala_fem_runtime_alignment())
    manifest["shared_foundation_reuse_points"] = _plain_value(
        hala_fem_shared_foundation_reuse_points()
    )
    manifest["integration_targets"] = list(hala_fem_integration_targets())
    manifest["reference_profiles"] = list(hala_fem_reference_profiles())
    manifest["hardware_evaluation_lanes"] = list(hala_fem_hardware_evaluation_lanes())
    manifest["regression_samples"] = [sample.sample_id for sample in regression_samples]
    manifest["regression_sample_packs"] = _plain_value(regression_samples)
    manifest["weak_form_objects"] = _plain_value(hala_fem_weak_form_objects())
    manifest["variational_formulation_archives"] = _plain_value(
        hala_fem_variational_formulation_archives()
    )
    manifest["constraint_records"] = _plain_value(hala_fem_constraint_records())
    manifest["interpretation_reports"] = _plain_value(hala_fem_interpretation_reports())
    manifest["result_object_packs"] = _plain_value(hala_fem_result_object_packs())
    manifest["assembly_solve_cache_packs"] = _plain_value(hala_fem_assembly_solve_cache_packs())
    manifest["acceptance_gate_evaluations"] = _plain_value(
        hala_fem_acceptance_gate_evaluations()
    )
    manifest["foundation_documents"] = _plain_value(document_assets)
    manifest["diagnostic_contract"] = _plain_value(hala_fem_diagnostic_contract())
    manifest["performance_baseline"] = _plain_value(hala_fem_performance_baseline())
    manifest["public_workflow_guide"] = _plain_value(hala_fem_public_workflow_guide())
    manifest["reference_workflow_guide"] = _plain_value(hala_fem_reference_workflow_guide())
    manifest["hardware_promotion_plan"] = _plain_value(hala_fem_hardware_promotion_plan())
    manifest["external_bridge_exit_plan"] = _plain_value(hala_fem_external_bridge_exit_plan())
    manifest["first_usable_readiness_report"] = _plain_value(
        hala_fem_first_usable_readiness_report()
    )
    manifest["foundation_freeze_snapshot"] = _plain_value(hala_fem_foundation_freeze_snapshot())
    manifest["formal_asset_catalog"] = _plain_value(hala_fem_formal_asset_catalog())
    manifest["workspace_entry"] = {
        "entry_id": workspace_entry.entry_id,
        "asset_path": workspace_entry.asset_path,
        "acceptance_report_id": acceptance_report.report_id,
        "regression_samples": [sample.sample_id for sample in regression_samples],
        "integration_targets": list(workspace_entry.integration_targets),
        "schema_version": workspace_entry.schema_version,
        "version_tag": workspace_entry.version_tag,
        "diagnostics": _plain_value(workspace_entry.diagnostics),
    }
    manifest["task_sheet_asset"] = HALA_FEM_TASK_SHEET_FILE_ASSET
    manifest["workspace_entry_asset"] = HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET
    manifest["asset_paths"] = list(hala_fem_asset_paths())
    return manifest


def hala_fem_write_asset(path: str | Path, value: Any, *, indent: int = 2) -> Path:
    output_path = Path(path)
    output_path.parent.mkdir(parents=True, exist_ok=True)
    payload: str
    if output_path.suffix.lower() == ".jsonl":
        if isinstance(value, Sequence) and not isinstance(value, (str, bytes, bytearray)):
            payload = hala_fem_pack_to_jsonl(value)
        else:
            payload = hala_fem_pack_to_jsonl((value,))
    else:
        payload = hala_fem_pack_to_json(value, indent=indent)
    output_path.write_text(payload, encoding="utf-8")
    return output_path


@lru_cache(maxsize=1)
def hala_fem_workspace_entry() -> FemWorkspaceEntry:
    foundation_packet = hala_fem_foundation_packet()
    regression_samples = hala_fem_regression_sample_packs()
    acceptance_report = hala_fem_acceptance_report()
    diagnostics = list(foundation_packet.diagnostics)
    seen = {_diagnostic_key(record) for record in diagnostics}
    for sample in regression_samples:
        for record in sample.diagnostics:
            key = _diagnostic_key(record)
            if key in seen:
                continue
            diagnostics.append(record)
            seen.add(key)
    for record in acceptance_report.diagnostics:
        key = _diagnostic_key(record)
        if key in seen:
            continue
        diagnostics.append(record)
        seen.add(key)
    return FemWorkspaceEntry(
        entry_id="workspace_entry.weak_form_variational_framework",
        foundation_packet=foundation_packet,
        regression_samples=regression_samples,
        acceptance_report=acceptance_report,
        integration_targets=_FEM_INTEGRATION_TARGETS,
        diagnostics=tuple(diagnostics),
    )


@lru_cache(maxsize=1)
def hala_fem_workspace_entries() -> Tuple[FemWorkspaceEntry, ...]:
    return (hala_fem_workspace_entry(),)


def hala_fem_workspace_entry_find(identifier: str | Path) -> Optional[FemWorkspaceEntry]:
    key = str(identifier).strip().replace("\\", "/")
    if not key:
        return None

    for entry in hala_fem_workspace_entries():
        if _hala_fem_workspace_entry_matches(entry, key):
            return entry
    return None


def _hala_fem_build_foundation_stage_bundle(
    *,
    workspace_entry: FemWorkspaceEntry,
    foundation_documents: Tuple[FemFoundationDocument, ...],
    first_usable_readiness_report: FemFirstUsableReadinessReport,
) -> FemFoundationStageBundle:
    foundation_packet = workspace_entry.foundation_packet
    regression_samples = workspace_entry.regression_samples
    acceptance_report = workspace_entry.acceptance_report
    stage_deliverables = tuple(
        item
        for item in foundation_packet.stage_deliverables
        if item.stage == FemStage.FOUNDATION_FREEZE
    )
    diagnostics = _merge_diagnostics(
        foundation_packet.diagnostics,
        acceptance_report.diagnostics,
        workspace_entry.diagnostics,
        first_usable_readiness_report.diagnostics,
        *(document.diagnostics for document in foundation_documents),
        *(sample.diagnostics for sample in regression_samples),
    )
    return FemFoundationStageBundle(
        bundle_id="foundation_stage_bundle.weak_form_variational_framework",
        stage=FemStage.FOUNDATION_FREEZE,
        foundation_packet=foundation_packet,
        stage_deliverables=stage_deliverables,
        foundation_documents=foundation_documents,
        task_sheet=foundation_packet.task_sheet,
        regression_samples=regression_samples,
        result_object_packs=tuple(sample.result_object_pack for sample in regression_samples),
        assembly_solve_cache_packs=tuple(sample.cache_pack for sample in regression_samples),
        acceptance_report=acceptance_report,
        workspace_entry=workspace_entry,
        first_usable_readiness_report=first_usable_readiness_report,
        formal_file_assets=hala_fem_formal_file_assets(),
        diagnostics=diagnostics,
    )


@lru_cache(maxsize=1)
def hala_fem_foundation_stage_bundle() -> FemFoundationStageBundle:
    workspace_entry = hala_fem_workspace_entry()
    return _hala_fem_build_foundation_stage_bundle(
        workspace_entry=workspace_entry,
        foundation_documents=hala_fem_foundation_documents(),
        first_usable_readiness_report=hala_fem_first_usable_readiness_report(),
    )


@lru_cache(maxsize=1)
def hala_fem_foundation_stage_bundles() -> Tuple[FemFoundationStageBundle, ...]:
    return (hala_fem_foundation_stage_bundle(),)


def hala_fem_foundation_stage_bundle_find(
    identifier: str | Path | FemStage,
) -> Optional[FemFoundationStageBundle]:
    key = identifier.value if isinstance(identifier, FemStage) else str(identifier).strip()
    key = key.replace("\\", "/")
    if not key:
        return None

    for bundle in hala_fem_foundation_stage_bundles():
        if key in (
            bundle.bundle_id,
            bundle.stage.value,
            bundle.foundation_packet.packet,
            bundle.acceptance_report.report_id,
            bundle.acceptance_report.asset_path,
            "workspace_entry",
            bundle.workspace_entry.entry_id,
            bundle.workspace_entry.asset_path,
            HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
            "first_usable_readiness_report",
            bundle.first_usable_readiness_report.report_id,
            HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET,
            HALA_FEM_WORKSPACE_ENTRY_ASSET,
            Path(bundle.workspace_entry.asset_path).name,
            Path(HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET).name,
            Path(HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET).name,
        ):
            return bundle
    return None


def hala_fem_load_foundation_stage_bundle(
    identifier: str | Path | FemStage,
    *,
    root: str | Path | None = None,
) -> FemFoundationStageBundle:
    bundle = hala_fem_foundation_stage_bundle_find(identifier)
    if bundle is None:
        raise KeyError(f"unknown FEM foundation stage bundle {identifier!r}")
    if root is None:
        return bundle

    first_usable_readiness_report = hala_fem_load_first_usable_readiness_report(
        bundle.first_usable_readiness_report.report_id,
        root=root,
    )

    return _hala_fem_build_foundation_stage_bundle(
        workspace_entry=hala_fem_load_workspace_entry(root=root),
        foundation_documents=tuple(
            hala_fem_load_foundation_document(document.document_id, root=root)
            for document in bundle.foundation_documents
        ),
        first_usable_readiness_report=first_usable_readiness_report,
    )


def _hala_fem_build_public_workflow_entry(
    *,
    task: FemTaskSheetEntry,
    acceptance_evaluation: FemAcceptanceEvaluation,
    regression_sample: FemRegressionSamplePack,
    workspace_entry: FemWorkspaceEntry,
    foundation_ready: bool,
) -> FemPublicWorkflowEntry:
    execution_route = regression_sample.cache_pack.assembly_route
    bridge_free = _hala_fem_is_bridge_free_route(
        execution_route,
        regression_sample.cache_pack.solver_name,
    )
    ready_for_first_usable = bool(
        foundation_ready
        and acceptance_evaluation.case.public
        and acceptance_evaluation.passed
        and regression_sample.public
        and bridge_free
    )
    return FemPublicWorkflowEntry(
        entry_id=f"public_workflow_entry.{task.task_id}",
        task=task,
        acceptance_case=acceptance_evaluation.case,
        acceptance_evaluation=acceptance_evaluation,
        regression_sample=regression_sample,
        result_object_pack=regression_sample.result_object_pack,
        cache_pack=regression_sample.cache_pack,
        workspace_entry=workspace_entry,
        execution_route=execution_route,
        bridge_free=bridge_free,
        ready_for_first_usable=ready_for_first_usable,
        diagnostics=_merge_diagnostics(
            task.diagnostics,
            acceptance_evaluation.diagnostics,
            regression_sample.diagnostics,
            workspace_entry.diagnostics,
        ),
    )


@lru_cache(maxsize=1)
def hala_fem_public_workflow_entries() -> Tuple[FemPublicWorkflowEntry, ...]:
    workspace = hala_fem_workspace_entry()
    evaluations = {item.case.case_id: item for item in hala_fem_acceptance_evaluations()}
    entries = []
    for task in hala_fem_task_sheet():
        acceptance_case = _hala_fem_task_acceptance_case(task)
        acceptance_evaluation = evaluations.get(acceptance_case.case_id)
        if acceptance_evaluation is None:
            raise KeyError(
                f"no acceptance evaluation is registered for case {acceptance_case.case_id!r}"
            )
        sample_pack = _hala_fem_public_sample_builder(acceptance_case.sample_id)
        entries.append(
            _hala_fem_build_public_workflow_entry(
                task=task,
                acceptance_evaluation=acceptance_evaluation,
                regression_sample=sample_pack,
                workspace_entry=workspace,
                foundation_ready=hala_fem_foundation_freeze_ready(),
            )
        )
    return tuple(entries)


def hala_fem_public_workflow_entry_find(identifier: str | Path) -> Optional[FemPublicWorkflowEntry]:
    key = str(identifier).strip().replace("\\", "/")
    if not key:
        return None
    for entry in hala_fem_public_workflow_entries():
        if _hala_fem_public_workflow_entry_matches(entry, key):
            return entry
    return None


def hala_fem_load_public_workflow_entry(
    identifier: str | Path,
    *,
    root: str | Path | None = None,
) -> FemPublicWorkflowEntry:
    seed = hala_fem_public_workflow_entry_find(identifier)
    if seed is None:
        raise KeyError(
            f"unknown FEM public workflow {identifier!r}; "
            f"available entries: {', '.join(item.entry_id for item in hala_fem_public_workflow_entries())}"
        )

    task = hala_fem_load_task_sheet_entry(seed.task.task_id, root=root)
    acceptance_evaluation = hala_fem_load_acceptance_evaluation(
        seed.acceptance_case.case_id,
        root=root,
    )
    regression_sample = hala_fem_load_regression_sample_pack(seed.regression_sample.pack_id, root=root)
    workspace_entry = hala_fem_load_workspace_entry(seed.workspace_entry.entry_id, root=root)
    return _hala_fem_build_public_workflow_entry(
        task=task,
        acceptance_evaluation=acceptance_evaluation,
        regression_sample=regression_sample,
        workspace_entry=workspace_entry,
        foundation_ready=workspace_entry.acceptance_report.passed,
    )


def _hala_fem_publication_gate_diagnostic(
    *,
    code: str,
    message: str,
    workflow_entry: FemPublicWorkflowEntry,
) -> DiagnosticRecord:
    return DiagnosticRecord(
        code=code,
        severity=DiagnosticSeverity.WARNING,
        message=message,
        context={
            "task_id": workflow_entry.task.task_id,
            "sample_id": workflow_entry.regression_sample.sample_id,
            "result_object_pack": workflow_entry.result_object_pack.pack_id,
        },
    )


def _hala_fem_build_variational_foundation_publication_gate(
    workflow_entry: FemPublicWorkflowEntry,
) -> FemVariationalFoundationPublicationGate:
    result_object_semantics = hala_fem_validate_result_object_pack_semantics(
        workflow_entry.result_object_pack
    )
    weak_boundary_confirmation = _hala_fem_confirm_weak_boundaries_for_pack(
        workflow_entry.result_object_pack
    )
    acceptance_evaluation = workflow_entry.acceptance_evaluation
    acceptance_report = workflow_entry.workspace_entry.acceptance_report
    workspace_entry = workflow_entry.workspace_entry

    formal_object_pack_ready = result_object_semantics.passed
    weak_boundaries_confirmed = weak_boundary_confirmation.passed
    acceptance_ready = bool(acceptance_evaluation.passed and acceptance_report.passed)
    workspace_entry_ready = all(
        target in workspace_entry.integration_targets for target in _FEM_INTEGRATION_TARGETS
    )
    public_workflow_ready = bool(
        workflow_entry.bridge_free
        and workflow_entry.ready_for_first_usable
        and workflow_entry.regression_sample.public
    )

    diagnostics: list[DiagnosticRecord] = []
    diagnostics.extend(result_object_semantics.diagnostics)
    diagnostics.extend(weak_boundary_confirmation.diagnostics)
    diagnostics.extend(acceptance_evaluation.diagnostics)
    if not formal_object_pack_ready:
        diagnostics.append(
            _hala_fem_publication_gate_diagnostic(
                code="HALA_FEM_PUBLICATION_GATE_RESULT_OBJECT_DRIFT",
                message="foundation publication gate rejected result-object pack semantics",
                workflow_entry=workflow_entry,
            )
        )
    if not weak_boundaries_confirmed:
        diagnostics.append(
            _hala_fem_publication_gate_diagnostic(
                code="HALA_FEM_PUBLICATION_GATE_WEAK_BOUNDARY_DRIFT",
                message="foundation publication gate rejected weak-boundary confirmation",
                workflow_entry=workflow_entry,
            )
        )
    if not acceptance_ready:
        diagnostics.append(
            _hala_fem_publication_gate_diagnostic(
                code="HALA_FEM_PUBLICATION_GATE_ACCEPTANCE_DRIFT",
                message="foundation publication gate rejected acceptance report state",
                workflow_entry=workflow_entry,
            )
        )
    if not workspace_entry_ready:
        diagnostics.append(
            _hala_fem_publication_gate_diagnostic(
                code="HALA_FEM_PUBLICATION_GATE_WORKSPACE_DRIFT",
                message="foundation publication gate rejected workspace integration targets",
                workflow_entry=workflow_entry,
            )
        )
    if not public_workflow_ready:
        diagnostics.append(
            _hala_fem_publication_gate_diagnostic(
                code="HALA_FEM_PUBLICATION_GATE_WORKFLOW_DRIFT",
                message="foundation publication gate rejected the public workflow entry",
                workflow_entry=workflow_entry,
            )
        )

    passed = (
        formal_object_pack_ready
        and weak_boundaries_confirmed
        and acceptance_ready
        and workspace_entry_ready
        and public_workflow_ready
    )
    return FemVariationalFoundationPublicationGate(
        gate_id=f"variational_foundation_publication_gate.{workflow_entry.task.task_id}",
        workflow_entry=workflow_entry,
        result_object_semantics=result_object_semantics,
        weak_boundary_confirmation=weak_boundary_confirmation,
        acceptance_evaluation=acceptance_evaluation,
        acceptance_report=acceptance_report,
        workspace_entry=workspace_entry,
        formal_object_pack_ready=formal_object_pack_ready,
        weak_boundaries_confirmed=weak_boundaries_confirmed,
        acceptance_ready=acceptance_ready,
        workspace_entry_ready=workspace_entry_ready,
        public_workflow_ready=public_workflow_ready,
        passed=passed,
        diagnostics=_merge_diagnostics(diagnostics),
    )


def hala_fem_validate_variational_foundation_publication_gate(
    identifier: str | Path | FemPublicWorkflowEntry,
) -> FemVariationalFoundationPublicationGate:
    if isinstance(identifier, FemPublicWorkflowEntry):
        workflow_entry = identifier
    else:
        workflow_entry = hala_fem_public_workflow_entry_find(identifier)
    if workflow_entry is None:
        raise KeyError(f"unknown FEM variational foundation publication gate target {identifier!r}")
    return _hala_fem_build_variational_foundation_publication_gate(workflow_entry)


@lru_cache(maxsize=1)
def hala_fem_variational_foundation_publication_gates() -> Tuple[
    FemVariationalFoundationPublicationGate, ...
]:
    return tuple(
        _hala_fem_build_variational_foundation_publication_gate(entry)
        for entry in hala_fem_public_workflow_entries()
    )


def hala_fem_variational_foundation_publication_gate_find(
    identifier: str | Path,
) -> Optional[FemVariationalFoundationPublicationGate]:
    key = str(identifier).strip().replace("\\", "/")
    if not key:
        return None
    for gate in hala_fem_variational_foundation_publication_gates():
        if key in {
            gate.gate_id,
            gate.workflow_entry.entry_id,
            gate.workflow_entry.task.task_id,
            gate.workflow_entry.acceptance_case.case_id,
            gate.workflow_entry.regression_sample.pack_id,
            gate.workflow_entry.regression_sample.sample_id,
            gate.workflow_entry.result_object_pack.pack_id,
            gate.workflow_entry.result_object_pack.asset_path,
            gate.asset_path,
        }:
            return gate
    return None


def hala_fem_public_workflow_ready_for_first_usable(identifier: str | Path) -> bool:
    entry = hala_fem_public_workflow_entry_find(identifier)
    if entry is None:
        raise KeyError(
            f"unknown FEM public workflow {identifier!r}; "
            f"available entries: {', '.join(item.entry_id for item in hala_fem_public_workflow_entries())}"
        )
    return entry.ready_for_first_usable


def _hala_fem_public_workflow_run_diagnostic_tags(
    regression_sample: FemRegressionSamplePack,
    acceptance_evaluation: FemAcceptanceEvaluation,
    *,
    foundation_asset_statuses: Tuple[FemFoundationAssetStatus, ...],
    foundation_assets_in_sync: bool,
    bridge_free: bool,
    ready_for_first_usable: bool,
    write_foundation_assets: bool,
) -> Tuple[str, ...]:
    tag_candidates: list[str] = []
    weak_form_object = regression_sample.result_object_pack.weak_form_object
    interpretation_report = regression_sample.result_object_pack.interpretation_report

    tag_candidates.extend(weak_form_object.diagnostic_tags)
    for term in weak_form_object.term_sequence:
        tag_candidates.extend(term.diagnostic_tags)
    for constraint_record in regression_sample.result_object_pack.constraint_records:
        tag_candidates.extend(constraint_record.diagnostic_tags)
    tag_candidates.extend(interpretation_report.summary_tags)

    if regression_sample.public:
        tag_candidates.append("public_sample")
    if acceptance_evaluation.passed:
        tag_candidates.append("acceptance_passed")
    if bridge_free:
        tag_candidates.append("bridge_free_route")
    if ready_for_first_usable:
        tag_candidates.append("first_usable_ready")
    if foundation_assets_in_sync:
        tag_candidates.append("foundation_assets_in_sync")
    else:
        if any(not status.exists for status in foundation_asset_statuses):
            tag_candidates.append("foundation_assets_missing")
        if any(status.exists and not status.in_sync for status in foundation_asset_statuses):
            tag_candidates.append("foundation_assets_drifted")
    if write_foundation_assets:
        tag_candidates.append("foundation_assets_materialized")

    return _ordered_unique_strings(tag_candidates)


def hala_fem_execute_public_workflow(
    identifier: str,
    *,
    root: str | Path | None = None,
    write_foundation_assets: bool = False,
) -> FemPublicWorkflowRun:
    written_paths: Tuple[Path, ...] = ()
    materialized_root: Optional[str] = None
    if write_foundation_assets:
        written_paths = hala_fem_write_foundation_assets(root=root)
        materialized_root = str(
            (Path(root) if root is not None else Path(__file__).resolve().parents[3]).resolve()
        )

    workflow_entry = hala_fem_load_public_workflow_entry(identifier, root=root)
    regression_sample = workflow_entry.regression_sample
    acceptance_evaluation = workflow_entry.acceptance_evaluation
    workspace = workflow_entry.workspace_entry

    bridge_free = workflow_entry.bridge_free
    ready_for_first_usable = workflow_entry.ready_for_first_usable
    foundation_asset_statuses = hala_fem_foundation_asset_statuses(root=root)
    foundation_assets_in_sync = _hala_fem_foundation_asset_statuses_in_sync(
        foundation_asset_statuses
    )
    diagnostic_tags = _hala_fem_public_workflow_run_diagnostic_tags(
        regression_sample,
        acceptance_evaluation,
        foundation_asset_statuses=foundation_asset_statuses,
        foundation_assets_in_sync=foundation_assets_in_sync,
        bridge_free=bridge_free,
        ready_for_first_usable=ready_for_first_usable,
        write_foundation_assets=write_foundation_assets,
    )
    return FemPublicWorkflowRun(
        request_id=f"public_workflow_run.{workflow_entry.task.task_id}",
        workflow_entry=workflow_entry,
        regression_sample=regression_sample,
        result_object_pack=regression_sample.result_object_pack,
        cache_pack=regression_sample.cache_pack,
        acceptance_evaluation=acceptance_evaluation,
        workspace_entry=workspace,
        written_assets=tuple(str(path) for path in written_paths),
        materialized_root=materialized_root,
        foundation_asset_statuses=foundation_asset_statuses,
        foundation_assets_in_sync=foundation_assets_in_sync,
        bridge_free=bridge_free,
        ready_for_first_usable=ready_for_first_usable,
        diagnostic_tags=diagnostic_tags,
        diagnostics=_merge_diagnostics(
            workflow_entry.diagnostics,
            acceptance_evaluation.diagnostics,
            regression_sample.diagnostics,
            workspace.diagnostics,
        ),
    )


def hala_fem_write_foundation_assets(root: str | Path | None = None) -> Tuple[Path, ...]:
    asset_root = hala_fem_resource_root(root)
    manifest_path = asset_root / "assets" / HALA_FEM_FOUNDATION_MANIFEST_ASSET
    task_sheet_path = asset_root / "assets" / HALA_FEM_TASK_SHEET_ASSET
    workspace_entry_path = asset_root / "workspace_entry" / HALA_FEM_WORKSPACE_ENTRY_ASSET
    diagnostic_contract_path = asset_root / "assets" / HALA_FEM_DIAGNOSTIC_CONTRACT_ASSET
    performance_baseline_path = asset_root / "assets" / HALA_FEM_PERFORMANCE_BASELINE_ASSET
    public_workflow_guide_path = asset_root / "assets" / HALA_FEM_PUBLIC_WORKFLOW_GUIDE_ASSET
    reference_guide_path = asset_root / "assets" / HALA_FEM_REFERENCE_WORKFLOW_GUIDE_ASSET
    hardware_plan_path = asset_root / "assets" / HALA_FEM_HARDWARE_PROMOTION_PLAN_ASSET
    bridge_exit_plan_path = asset_root / "assets" / HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_ASSET
    first_usable_readiness_path = asset_root / "assets" / HALA_FEM_FIRST_USABLE_READINESS_ASSET
    hala_fem_write_asset(manifest_path, hala_fem_foundation_manifest())
    hala_fem_write_asset(task_sheet_path, hala_fem_task_sheet())
    hala_fem_write_asset(workspace_entry_path, hala_fem_workspace_entry())
    hala_fem_write_asset(diagnostic_contract_path, hala_fem_diagnostic_contract())
    hala_fem_write_asset(performance_baseline_path, hala_fem_performance_baseline())
    hala_fem_write_asset(public_workflow_guide_path, hala_fem_public_workflow_guide())
    hala_fem_write_asset(reference_guide_path, hala_fem_reference_workflow_guide())
    hala_fem_write_asset(hardware_plan_path, hala_fem_hardware_promotion_plan())
    hala_fem_write_asset(bridge_exit_plan_path, hala_fem_external_bridge_exit_plan())
    hala_fem_write_asset(first_usable_readiness_path, hala_fem_first_usable_readiness_report())
    return (
        manifest_path,
        task_sheet_path,
        workspace_entry_path,
        diagnostic_contract_path,
        performance_baseline_path,
        public_workflow_guide_path,
        reference_guide_path,
        hardware_plan_path,
        bridge_exit_plan_path,
        first_usable_readiness_path,
    )


__all__ = [
    "FemAcceptanceCase",
    "FemAcceptanceEvaluation",
    "FemAcceptanceGate",
    "FemAcceptanceReport",
    "FemAssemblySolveCachePack",
    "FemVariationalExecutionSnapshot",
    "FemCapabilityContract",
    "FemCapabilityPromotionStatus",
    "FemCapabilityPromotionRule",
    "FemCommitmentLevel",
    "FemConstraintKind",
    "FemConstraintRecord",
    "FemExternalBridge",
    "FemFormalAssetDescriptor",
    "FemFormalAssetPack",
    "FemFoundationAssetStatus",
    "FemFoundationDocument",
    "FemFormalObject",
    "FemFoundationPacket",
    "FemFoundationStageBundle",
    "FemFirstUsableReadinessReport",
    "FemGateDimension",
    "FemGateEvaluation",
    "FemInterpretationReport",
    "FemPublicWorkflowEntry",
    "FemPublicWorkflowRun",
    "FemRegressionSamplePack",
    "FemResultObjectPack",
    "FemResultObjectPackSemantics",
    "FemSharedFoundationReusePoint",
    "FemStage",
    "FemStageDeliverable",
    "FemTaskSheetEntry",
    "FemTemplateAsset",
    "FemPromotionOutcome",
    "FemVariationalFoundationPublicationGate",
    "FemWeakBoundaryConfirmation",
    "FemVariationalFormulationArchive",
    "FemWeakFormObject",
    "FemWeakFormTerm",
    "FemWeakLinearity",
    "FemWeakSide",
    "FemWorkflowContract",
    "FemWorkspaceEntry",
    "HALA_FEM_FOUNDATION_PACKET",
    "HALA_FEM_FOUNDATION_MANIFEST_ASSET",
    "HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET",
    "HALA_FEM_FOUNDATION_VERSION_SEMANTICS",
    "HALA_FEM_DIAGNOSTIC_CONTRACT_ASSET",
    "HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET",
    "HALA_FEM_PERFORMANCE_BASELINE_ASSET",
    "HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET",
    "HALA_FEM_PUBLIC_WORKFLOW_GUIDE_ASSET",
    "HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET",
    "HALA_FEM_REFERENCE_WORKFLOW_GUIDE_ASSET",
    "HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET",
    "HALA_FEM_HARDWARE_PROMOTION_PLAN_ASSET",
    "HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET",
    "HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_ASSET",
    "HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET",
    "HALA_FEM_FIRST_USABLE_READINESS_ASSET",
    "HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET",
    "HALA_FEM_VARIATIONAL_SCHEMA_VERSION",
    "HALA_FEM_VARIATIONAL_VERSION_TAG",
    "HALA_FEM_TASK_SHEET_ASSET",
    "HALA_FEM_TASK_SHEET_FILE_ASSET",
    "HALA_FEM_WORKSPACE_ENTRY_ASSET",
    "HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET",
    "HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET",
    "hala_fem_acceptance_case_find",
    "hala_fem_acceptance_evaluation_find",
    "hala_fem_acceptance_evaluations",
    "hala_fem_acceptance_cases",
    "hala_fem_acceptance_gate_evaluation_find",
    "hala_fem_acceptance_gate_evaluations",
    "hala_fem_acceptance_gate_find",
    "hala_fem_acceptance_gates",
    "hala_fem_acceptance_report",
    "hala_fem_assembly_solve_cache_pack_find",
    "hala_fem_load_assembly_solve_cache_pack",
    "hala_fem_assembly_solve_cache_packs",
    "hala_fem_asset_paths",
    "hala_fem_build_research_reproduction_sample",
    "hala_fem_build_teaching_example_sample",
    "hala_fem_capability_contract_find",
    "hala_fem_capability_contracts",
    "hala_fem_capability_promotion_status_find",
    "hala_fem_capability_promotion_statuses",
    "hala_fem_capability_promotion_rule_find",
    "hala_fem_capability_promotion_rules",
    "hala_fem_constraint_record_find",
    "hala_fem_load_constraint_record",
    "hala_fem_constraint_records",
    "hala_fem_constraint_records_for_sample",
    "hala_fem_diagnostic_contract",
    "hala_fem_external_bridges",
    "hala_fem_external_bridge_exit_plan",
    "hala_fem_external_bridge_find",
    "hala_fem_formal_file_asset",
    "hala_fem_formal_file_asset_find",
    "hala_fem_formal_file_asset_read",
    "hala_fem_formal_file_asset_validate",
    "hala_fem_formal_file_asset_write",
    "hala_fem_formal_file_assets",
    "hala_fem_foundation_asset_document",
    "hala_fem_foundation_asset_document_read",
    "hala_fem_foundation_asset_documents",
    "hala_fem_foundation_asset_status",
    "hala_fem_foundation_asset_statuses",
    "hala_fem_foundation_assets_in_sync",
    "hala_fem_formal_asset_descriptor_find",
    "hala_fem_formal_asset_descriptors",
    "hala_fem_formal_asset_catalog",
    "hala_fem_formal_asset_pack_find",
    "hala_fem_formal_asset_packs",
    "hala_fem_formal_object_find",
    "hala_fem_formal_objects",
    "hala_fem_foundation_document_find",
    "hala_fem_foundation_documents",
    "hala_fem_foundation_freeze_ready",
    "hala_fem_foundation_freeze_snapshot",
    "hala_fem_load_foundation_document",
    "hala_fem_foundation_stage_bundle",
    "hala_fem_foundation_stage_bundle_find",
    "hala_fem_foundation_stage_bundles",
    "hala_fem_load_foundation_stage_bundle",
    "hala_fem_first_usable_readiness_report",
    "hala_fem_first_usable_readiness_report_find",
    "hala_fem_first_usable_readiness_reports",
    "hala_fem_load_first_usable_readiness_report",
    "hala_fem_load_formal_asset",
    "hala_fem_load_formal_asset_for_deliverable",
    "hala_fem_load_stage_deliverable_asset",
    "hala_fem_load_foundation_manifest",
    "hala_fem_load_task_sheet",
    "hala_fem_load_workspace_entry",
    "hala_fem_validate_formal_asset",
    "hala_fem_foundation_manifest",
    "hala_fem_foundation_packet",
    "hala_fem_hardware_evaluation_lanes",
    "hala_fem_hardware_promotion_plan",
    "hala_fem_integration_targets",
    "hala_fem_internal_validation_capabilities",
    "hala_fem_interpretation_report_find",
    "hala_fem_load_interpretation_report",
    "hala_fem_interpretation_reports",
    "hala_fem_make_constraint_record",
    "hala_fem_make_interpretation_report",
    "hala_fem_make_rectangular_tri_mesh",
    "hala_fem_make_variational_archive",
    "hala_fem_make_weak_form_object",
    "hala_fem_execute_variational_reference_case",
    "hala_fem_confirm_weak_boundaries",
    "hala_fem_pack_to_json",
    "hala_fem_pack_to_jsonl",
    "hala_fem_performance_baseline",
    "hala_fem_public_workflow_entries",
    "hala_fem_public_workflow_entry_find",
    "hala_fem_public_workflow_ready_for_first_usable",
    "hala_fem_execute_public_workflow",
    "hala_fem_public_workflow_guide",
    "hala_fem_public_capabilities",
    "hala_fem_reference_profiles",
    "hala_fem_reference_workflow_guide",
    "hala_fem_resource_root",
    "hala_fem_regression_sample_pack_find",
    "hala_fem_load_regression_sample_pack",
    "hala_fem_regression_sample_packs",
    "hala_fem_result_object_pack_find",
    "hala_fem_load_result_object_pack",
    "hala_fem_result_object_pack_semantic_evaluations",
    "hala_fem_result_object_pack_semantics_find",
    "hala_fem_result_object_packs",
    "hala_fem_validate_result_object_pack_semantics",
    "hala_fem_runtime_alignment",
    "hala_fem_shared_foundation_reuse_point_find",
    "hala_fem_shared_foundation_reuse_points",
    "hala_fem_list_formal_assets",
    "hala_fem_stage_deliverable_asset_descriptor_find",
    "hala_fem_stage_deliverable_find",
    "hala_fem_stage_deliverables",
    "hala_fem_task_sheet_find",
    "hala_fem_task_sheet",
    "hala_fem_template_asset_find",
    "hala_fem_template_assets",
    "hala_fem_load_variational_formulation_archive",
    "hala_fem_validate_variational_foundation_publication_gate",
    "hala_fem_variational_foundation_publication_gate_find",
    "hala_fem_variational_foundation_publication_gates",
    "hala_fem_variational_formulation_archive_find",
    "hala_fem_variational_formulation_archives",
    "hala_fem_load_weak_form_object",
    "hala_fem_weak_form_object_find",
    "hala_fem_weak_form_objects",
    "hala_fem_weak_boundaries_confirmed",
    "hala_fem_workflow_contract_find",
    "hala_fem_workflow_contracts",
    "hala_fem_write_asset",
    "hala_fem_write_foundation_assets",
    "hala_fem_workspace_entry",
    "hala_fem_workspace_entries",
    "hala_fem_workspace_entry_find",
]
