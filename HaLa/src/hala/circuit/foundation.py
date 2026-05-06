"""Foundation-frozen contracts for HaLa schematic modeling."""

from __future__ import annotations

from dataclasses import dataclass, fields
from enum import Enum
from functools import lru_cache
import json
import hashlib
from pathlib import Path
from typing import Any, Dict, Mapping, Tuple

from hala._paths import hala_project_root, hala_resolve_path
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity

from hala.circuit.assets import (
    hala_circuit_asset,
    hala_circuit_asset_names,
    hala_circuit_asset_path,
)
from hala.circuit.schematic import HalaCircuitFrozenBundle
from hala.circuit.schematic import hala_circuit_load_builtin_bundle
from hala.circuit.schematic import hala_circuit_validate_frozen_bundle


HALA_CIRCUIT_OBJECT_SCHEMA_VERSION = 1
HALA_CIRCUIT_OBJECT_VERSION_TAG = "hala.circuit.foundation.v1"
HALA_CIRCUIT_FOUNDATION_PACKET = "P1-CIRCUIT-SCHEMATIC-001"
HALA_CIRCUIT_WORKSPACE_ENTRY_ID = "workspace_entry.circuit_schematic_modeling_foundation"
HALA_CIRCUIT_FOUNDATION_PACKET_ASSET = (
    "rsrc/hala-circuit/assets/schematic_modeling_foundation_freeze.json"
)
HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET = (
    "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json"
)

_HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS = (
    "schematic_object",
    "connection_topology_table",
    "layout_record",
    "explanation_card",
)
_HALA_CIRCUIT_REQUIRED_CARRIER_PACKS = (
    "circuit_result_object_package",
    "netlist_solver_cache_package",
)
_HALA_CIRCUIT_REQUIRED_FORMAL_ASSET_PACK_IDS = (
    "circuit_result_object_package",
    "netlist_solver_cache_package",
    "industry_case_regression_sample_package",
)
_HALA_CIRCUIT_WORKFLOW_ALL = (
    "circuit_object_modeling_and_system_boundary_confirmation",
    "device_and_netlist_asset_loading",
    "solver_strategy_and_operating_condition_configuration",
)
_HALA_CIRCUIT_INTEGRATION_TARGETS_DEFAULT = (
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space",
)
_HALA_CIRCUIT_ACCEPTANCE_THRESHOLDS = {
    "functional_threshold": 0.9,
    "numerical_threshold": 0.99,
    "performance_threshold": 0.6,
}
_HALA_CIRCUIT_FORMAL_OBJECT_DEFAULTS = (
    {
        "object_id": "schematic_object",
        "display_name": "Schematic Object",
        "asset_path": "circuit_result_object_package/schematic_object",
        "commitment": "public_mainline",
        "required_by_workflows": _HALA_CIRCUIT_WORKFLOW_ALL,
        "integration_targets": _HALA_CIRCUIT_INTEGRATION_TARGETS_DEFAULT,
        "schema_version": HALA_CIRCUIT_OBJECT_SCHEMA_VERSION,
        "version_tag": HALA_CIRCUIT_OBJECT_VERSION_TAG,
    },
    {
        "object_id": "connection_topology_table",
        "display_name": "Connection Topology Table",
        "asset_path": "netlist_solver_cache_package/connection_topology_table",
        "commitment": "public_mainline",
        "required_by_workflows": _HALA_CIRCUIT_WORKFLOW_ALL,
        "integration_targets": _HALA_CIRCUIT_INTEGRATION_TARGETS_DEFAULT,
        "schema_version": HALA_CIRCUIT_OBJECT_SCHEMA_VERSION,
        "version_tag": HALA_CIRCUIT_OBJECT_VERSION_TAG,
    },
    {
        "object_id": "layout_record",
        "display_name": "Layout Record",
        "asset_path": "circuit_result_object_package/layout_record",
        "commitment": "public_mainline",
        "required_by_workflows": _HALA_CIRCUIT_WORKFLOW_ALL,
        "integration_targets": _HALA_CIRCUIT_INTEGRATION_TARGETS_DEFAULT,
        "schema_version": HALA_CIRCUIT_OBJECT_SCHEMA_VERSION,
        "version_tag": HALA_CIRCUIT_OBJECT_VERSION_TAG,
    },
    {
        "object_id": "explanation_card",
        "display_name": "Explanation Card",
        "asset_path": "circuit_result_object_package/explanation_card",
        "commitment": "public_mainline",
        "required_by_workflows": _HALA_CIRCUIT_WORKFLOW_ALL,
        "integration_targets": _HALA_CIRCUIT_INTEGRATION_TARGETS_DEFAULT,
        "schema_version": HALA_CIRCUIT_OBJECT_SCHEMA_VERSION,
        "version_tag": HALA_CIRCUIT_OBJECT_VERSION_TAG,
    },
)
_HALA_CIRCUIT_WORKFLOW_DEFAULTS = (
    {
        "workflow_id": "circuit_object_modeling_and_system_boundary_confirmation",
        "display_name": "Circuit Object Modeling And System Boundary Confirmation",
        "required_objects": _HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS,
        "outputs": _HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS,
        "derived_outputs": (),
        "commitment": "public_mainline",
    },
    {
        "workflow_id": "device_and_netlist_asset_loading",
        "display_name": "Device And Netlist Asset Loading",
        "required_objects": _HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS,
        "outputs": _HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS,
        "derived_outputs": (),
        "commitment": "public_mainline",
    },
    {
        "workflow_id": "solver_strategy_and_operating_condition_configuration",
        "display_name": "Solver Strategy And Operating Condition Configuration",
        "required_objects": _HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS,
        "outputs": _HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS,
        "derived_outputs": (
            "netlist_solver_cache_package/solver_condition_snapshot",
        ),
        "commitment": "public_mainline",
    },
)
_HALA_CIRCUIT_ACCEPTANCE_GATE_DEFAULTS = (
    {
        "gate_id": "formal_object_coverage",
        "dimension": "functional_completeness",
        "metric_id": "formal_object_coverage_ratio",
        "comparator": ">=",
        "threshold": 1.0,
        "unit": "ratio",
        "evidence_assets": (
            "circuit_result_object_package/schematic_object",
            "netlist_solver_cache_package/connection_topology_table",
            "circuit_result_object_package/layout_record",
            "circuit_result_object_package/explanation_card",
        ),
    },
    {
        "gate_id": "workflow_coverage",
        "dimension": "functional_completeness",
        "metric_id": "required_workflow_coverage_ratio",
        "comparator": ">=",
        "threshold": 1.0,
        "unit": "ratio",
        "evidence_assets": _HALA_CIRCUIT_WORKFLOW_ALL,
    },
    {
        "gate_id": "frozen_bundle_numerical_stability",
        "dimension": "numerical_stability",
        "metric_id": "min_builtin_numerical_score",
        "comparator": ">=",
        "threshold": 0.99,
        "unit": "score",
        "evidence_assets": (
            "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
            "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
            "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
        ),
    },
    {
        "gate_id": "hardware_promotion_readiness_baseline",
        "dimension": "performance_ceiling",
        "metric_id": "min_builtin_performance_score",
        "comparator": ">=",
        "threshold": 0.6,
        "unit": "score",
        "evidence_assets": (
            "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
            "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
            "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
            "rsrc/hala-circuit/performance-profiles/hardware_promotion_evaluation.json",
        ),
    },
    {
        "gate_id": "public_workflow_service_coverage",
        "dimension": "functional_completeness",
        "metric_id": "public_workflow_service_coverage_ratio",
        "comparator": ">=",
        "threshold": 1.0,
        "unit": "ratio",
        "evidence_assets": (
            "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
            "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
            "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
            "rsrc/hala-circuit/templates/schematic_boundary_confirmation_contract.json",
            "rsrc/hala-circuit/templates/device_library_loading_contract.json",
            "rsrc/hala-circuit/templates/solver_condition_setup_contract.json",
        ),
    },
    {
        "gate_id": "public_workflow_acceptance_coverage",
        "dimension": "functional_completeness",
        "metric_id": "public_workflow_acceptance_coverage_ratio",
        "comparator": ">=",
        "threshold": 1.0,
        "unit": "ratio",
        "evidence_assets": (
            "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
            "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
            "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
            "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
        ),
    },
    {
        "gate_id": "formal_carrier_coverage",
        "dimension": "functional_completeness",
        "metric_id": "formal_carrier_coverage_ratio",
        "comparator": ">=",
        "threshold": 1.0,
        "unit": "ratio",
        "evidence_assets": (
            "circuit_result_object_package",
            "netlist_solver_cache_package",
            "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
        ),
    },
)
_HALA_CIRCUIT_ACCEPTANCE_CASE_DEFAULTS = (
    {
        "case_id": "teaching_voltage_divider_bundle",
        "scenario": "schematic modeling teaching sample",
        "workflow_id": "circuit_object_modeling_and_system_boundary_confirmation",
        "bundle_name": "teaching_voltage_divider",
        "asset_path": "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
        "required_objects": _HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS,
        "thresholds": _HALA_CIRCUIT_ACCEPTANCE_THRESHOLDS,
    },
    {
        "case_id": "device_library_rc_filter_repro_bundle",
        "scenario": "device library research reproduction sample",
        "workflow_id": "device_and_netlist_asset_loading",
        "bundle_name": "device_library_rc_filter_repro",
        "asset_path": "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
        "required_objects": _HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS,
        "thresholds": _HALA_CIRCUIT_ACCEPTANCE_THRESHOLDS,
    },
    {
        "case_id": "solver_condition_lc_startup_bundle",
        "scenario": "solver strategy and operating condition sample",
        "workflow_id": "solver_strategy_and_operating_condition_configuration",
        "bundle_name": "solver_condition_lc_startup",
        "asset_path": "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
        "required_objects": _HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS,
        "thresholds": _HALA_CIRCUIT_ACCEPTANCE_THRESHOLDS,
    },
)
_HALA_CIRCUIT_TEMPLATE_ASSET_DEFAULTS = (
    {
        "template_id": "schematic_boundary_confirmation_contract",
        "scenario": "formal object and system boundary confirmation contract",
        "workflow_id": "circuit_object_modeling_and_system_boundary_confirmation",
        "asset_path": "rsrc/hala-circuit/templates/schematic_boundary_confirmation_contract.json",
        "commitment": "public_mainline",
        "reference_profile": "ltspice_workflow_reference",
    },
    {
        "template_id": "device_library_loading_contract",
        "scenario": "device model library and netlist asset loading template",
        "workflow_id": "device_and_netlist_asset_loading",
        "asset_path": "rsrc/hala-circuit/templates/device_library_loading_contract.json",
        "commitment": "public_mainline",
        "reference_profile": "pspice_capability_threshold",
    },
    {
        "template_id": "solver_condition_setup_contract",
        "scenario": "solver strategy and operating condition configuration template",
        "workflow_id": "solver_strategy_and_operating_condition_configuration",
        "asset_path": "rsrc/hala-circuit/templates/solver_condition_setup_contract.json",
        "commitment": "public_mainline",
        "reference_profile": "matlab_simscape_electrical_result_interpretation_threshold",
    },
    {
        "template_id": "hardware_promotion_evaluation",
        "scenario": "AVX2 AVX512 CUDA promotion evaluation",
        "workflow_id": "solver_strategy_and_operating_condition_configuration",
        "asset_path": "rsrc/hala-circuit/performance-profiles/hardware_promotion_evaluation.json",
        "commitment": "internal_validation",
        "reference_profile": "pspice_capability_threshold",
    },
    {
        "template_id": "external_reference_exit",
        "scenario": "external bridge replacement and exit plan",
        "workflow_id": "device_and_netlist_asset_loading",
        "asset_path": "rsrc/hala-circuit/bridge-plans/external_reference_exit.json",
        "commitment": "internal_validation",
        "reference_profile": "ltspice_workflow_reference",
    },
)
_HALA_CIRCUIT_ALLOWED_LOGICAL_ASSET_REFS = (
    "circuit_result_object_package/schematic_object",
    "netlist_solver_cache_package/connection_topology_table",
    "circuit_result_object_package/layout_record",
    "circuit_result_object_package/explanation_card",
    "netlist_solver_cache_package/solver_condition_snapshot",
)
_HALA_CIRCUIT_FORMAL_ASSET_PACK_DEFAULTS = (
    {
        "pack_id": "circuit_result_object_package",
        "asset_path": "circuit_result_object_package",
        "contained_assets": (
            "circuit_result_object_package/schematic_object",
            "netlist_solver_cache_package/connection_topology_table",
            "circuit_result_object_package/layout_record",
            "circuit_result_object_package/explanation_card",
        ),
        "carrier_objects": _HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS,
        "reuse_workflows": _HALA_CIRCUIT_WORKFLOW_ALL,
        "commitment": "public_mainline",
    },
    {
        "pack_id": "netlist_solver_cache_package",
        "asset_path": "netlist_solver_cache_package",
        "contained_assets": (
            "circuit_result_object_package/schematic_object",
            "netlist_solver_cache_package/connection_topology_table",
            "circuit_result_object_package/layout_record",
            "circuit_result_object_package/explanation_card",
            "netlist_solver_cache_package/solver_condition_snapshot",
        ),
        "carrier_objects": _HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS,
        "reuse_workflows": _HALA_CIRCUIT_WORKFLOW_ALL,
        "commitment": "public_mainline",
    },
    {
        "pack_id": "industry_case_regression_sample_package",
        "asset_path": "industry_case_regression_sample_package",
        "contained_assets": (
            "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
            "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
            "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
        ),
        "carrier_objects": _HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS,
        "reuse_workflows": _HALA_CIRCUIT_WORKFLOW_ALL,
        "commitment": "public_mainline",
    },
)
_HALA_CIRCUIT_STAGE_DELIVERABLE_AUDIENCE = (
    "circuit_algorithm_engineer",
    "circuit_application_researcher",
)
_HALA_CIRCUIT_REQUIRED_STAGE_DELIVERABLE_CATEGORIES = (
    "functional",
    "performance",
    "diagnostics",
    "documentation",
    "template",
    "public_sample",
)
_HALA_CIRCUIT_STAGE_DELIVERABLE_DEFAULTS = (
    {
        "deliverable_id": "foundation_functional_contract",
        "category": "functional",
        "asset_path": HALA_CIRCUIT_FOUNDATION_PACKET_ASSET,
        "stage": "foundation_frozen",
        "commitment": "public_mainline",
        "audience": _HALA_CIRCUIT_STAGE_DELIVERABLE_AUDIENCE,
    },
    {
        "deliverable_id": "foundation_solver_snapshot_output",
        "category": "functional",
        "asset_path": "netlist_solver_cache_package/solver_condition_snapshot",
        "stage": "foundation_frozen",
        "commitment": "public_mainline",
        "audience": _HALA_CIRCUIT_STAGE_DELIVERABLE_AUDIENCE,
    },
    {
        "deliverable_id": "foundation_performance_profile",
        "category": "performance",
        "asset_path": "rsrc/hala-circuit/performance-profiles/hardware_promotion_evaluation.json",
        "stage": "foundation_frozen",
        "commitment": "internal_validation",
        "audience": ("circuit_algorithm_engineer",),
    },
    {
        "deliverable_id": "foundation_diagnostics_workspace_entry",
        "category": "diagnostics",
        "asset_path": HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET,
        "stage": "foundation_frozen",
        "commitment": "public_mainline",
        "audience": _HALA_CIRCUIT_STAGE_DELIVERABLE_AUDIENCE,
    },
    {
        "deliverable_id": "foundation_reference_documentation",
        "category": "documentation",
        "asset_path": "rsrc/hala-circuit/bridge-plans/external_reference_exit.json",
        "stage": "foundation_frozen",
        "commitment": "internal_validation",
        "audience": _HALA_CIRCUIT_STAGE_DELIVERABLE_AUDIENCE,
    },
    {
        "deliverable_id": "foundation_template_contract",
        "category": "template",
        "asset_path": "rsrc/hala-circuit/templates/schematic_boundary_confirmation_contract.json",
        "stage": "foundation_frozen",
        "commitment": "public_mainline",
        "audience": _HALA_CIRCUIT_STAGE_DELIVERABLE_AUDIENCE,
    },
    {
        "deliverable_id": "foundation_public_sample_bundle",
        "category": "public_sample",
        "asset_path": "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
        "stage": "foundation_frozen",
        "commitment": "public_mainline",
        "audience": _HALA_CIRCUIT_STAGE_DELIVERABLE_AUDIENCE,
    },
)
_HALA_CIRCUIT_DESKTOP_ROUTE_TAGS = (
    "workspace_entry_ready",
    "formal_objects_frozen",
    "public_mainline",
)
_HALA_CIRCUIT_SCHEDULER_ROUTE_TAGS = (
    "scheduler_entry_ready",
    "formal_objects_frozen",
    "public_mainline",
)
_HALA_CIRCUIT_PROJECT_ROUTE_TAGS = (
    "project_entry_ready",
    "public_sample_ready",
    "public_mainline",
)
_HALA_CIRCUIT_SHARED_FOUNDATION_REUSE_POINT_DEFAULTS = (
    {
        "reuse_id": "runtime_error_model_reuse",
        "foundation_owner": "runtime.error_model",
        "alignment_key": "runtime_error_model",
        "summary": "schematic bundle validation and acceptance failures stay on the shared runtime error model instead of private exception lanes",
        "written_back_to": "02.foundation/runtime_error_model",
        "reusable_artifacts": (
            "frozen_bundle_validation_diagnostics",
            "acceptance_gate_failure_reports",
        ),
        "consuming_workflows": _HALA_CIRCUIT_WORKFLOW_ALL,
        "diagnostic_tags": ("runtime.error_model", "formal_objects_frozen"),
    },
    {
        "reuse_id": "runtime_diagnostic_tags_reuse",
        "foundation_owner": "runtime.diagnostic_tags",
        "alignment_key": "runtime_diagnostic_tags",
        "summary": "schematic modeling publishes validation, workspace-route, and acceptance tags through the shared diagnostic vocabulary",
        "written_back_to": "02.foundation/runtime_diagnostic_tags",
        "reusable_artifacts": (
            "schematic_validation_tags",
            "workspace_route_tags",
            "acceptance_gate_tags",
        ),
        "consuming_workflows": _HALA_CIRCUIT_WORKFLOW_ALL,
        "diagnostic_tags": ("runtime.diagnostic_tags", "formal_objects_frozen"),
    },
    {
        "reuse_id": "memory_object_pool_reuse",
        "foundation_owner": "memory.object_pool",
        "alignment_key": "memory_object_pool",
        "summary": "formal schematic objects and intermediate layout caches stay on the shared object-pool contract during freeze",
        "written_back_to": "02.foundation/memory_object_pool",
        "reusable_artifacts": (
            "schematic_object_pool_contract",
            "layout_cache_pool_contract",
        ),
        "consuming_workflows": _HALA_CIRCUIT_WORKFLOW_ALL,
        "diagnostic_tags": ("memory.object_pool", "formal_objects_frozen"),
    },
    {
        "reuse_id": "tensor_sparse_container_reuse",
        "foundation_owner": "array.tensor_sparse_container",
        "alignment_key": "tensor_sparse_container",
        "summary": "connection topology tables and solver condition snapshots reuse the shared tensor and sparse-container lane",
        "written_back_to": "02.foundation/tensor_sparse_container",
        "reusable_artifacts": (
            "topology_sparse_operator_contract",
            "solver_condition_snapshot_asset",
        ),
        "consuming_workflows": _HALA_CIRCUIT_WORKFLOW_ALL,
        "diagnostic_tags": ("runtime.diagnostic_tags", "scheduler_entry_ready"),
    },
    {
        "reuse_id": "numeric_special_function_core_reuse",
        "foundation_owner": "numeric.special_function_core",
        "alignment_key": "numeric_special_function_core",
        "summary": "parameter semantics and compact-model scalar interpretation reuse the shared numeric core instead of private evaluators",
        "written_back_to": "02.foundation/numeric_special_function_core",
        "reusable_artifacts": (
            "parameter_semantic_numeric_policy",
            "model_library_scalar_normalization",
        ),
        "consuming_workflows": (
            "device_and_netlist_asset_loading",
            "solver_strategy_and_operating_condition_configuration",
        ),
        "diagnostic_tags": ("runtime.diagnostic_tags", "public_sample_ready"),
    },
)


class HalaCircuitStage(str, Enum):
    FOUNDATION_FROZEN = "foundation_frozen"
    FIRST_USABLE = "first_usable_capability"
    CROSS_MODULE = "cross_module_coordination"
    PERFORMANCE_CLOSURE = "performance_closure"


class HalaCircuitCommitmentLevel(str, Enum):
    PUBLIC_MAINLINE = "public_mainline"
    INTERNAL_VALIDATION = "internal_validation"


class HalaCircuitGateDimension(str, Enum):
    FUNCTIONAL_COMPLETENESS = "functional_completeness"
    NUMERICAL_STABILITY = "numerical_stability"
    PERFORMANCE_CEILING = "performance_ceiling"


_HALA_CIRCUIT_STAGE_ORDER = {
    HalaCircuitStage.FOUNDATION_FROZEN: 0,
    HalaCircuitStage.FIRST_USABLE: 1,
    HalaCircuitStage.CROSS_MODULE: 2,
    HalaCircuitStage.PERFORMANCE_CLOSURE: 3,
}


def _hala_circuit_project_root() -> Path:
    return hala_project_root(__file__)


def _hala_circuit_plain_value(value: Any) -> Any:
    if isinstance(value, Enum):
        return value.value
    if hasattr(value, "to_dict"):
        return value.to_dict()
    if isinstance(value, tuple):
        return [_hala_circuit_plain_value(item) for item in value]
    if isinstance(value, list):
        return [_hala_circuit_plain_value(item) for item in value]
    if isinstance(value, dict):
        return {key: _hala_circuit_plain_value(item) for key, item in value.items()}
    return value


def _hala_circuit_dataclass_to_dict(value: Any) -> Dict[str, Any]:
    return {
        field.name: _hala_circuit_plain_value(getattr(value, field.name))
        for field in fields(value)
    }


def _hala_circuit_canonical_json(value: Any) -> str:
    return json.dumps(value, indent=2, ensure_ascii=True, sort_keys=True)


def _hala_circuit_serialized_json_bytes(value: Any, *, indent: int = 2) -> bytes:
    return (json.dumps(value, indent=indent, ensure_ascii=True) + "\n").encode("utf-8")


def _hala_circuit_relative_asset_path(path: str | Path) -> str:
    candidate = Path(path)
    if not candidate.is_absolute():
        return str(candidate.as_posix())
    try:
        return str(candidate.relative_to(_hala_circuit_project_root()).as_posix())
    except ValueError:
        return str(candidate.as_posix())


def _hala_circuit_normalize_asset_inventory(
    value: Any,
) -> Dict[str, Dict[str, Any]]:
    inventory: Dict[str, Dict[str, Any]] = {}
    if not isinstance(value, Mapping):
        return inventory
    for asset_path, metadata in value.items():
        if not isinstance(metadata, Mapping):
            continue
        inventory[str(asset_path)] = {str(key): metadata[key] for key in metadata}
    return inventory


def _hala_circuit_commitment_level(value: str) -> HalaCircuitCommitmentLevel:
    try:
        return HalaCircuitCommitmentLevel(str(value))
    except ValueError:
        return HalaCircuitCommitmentLevel.INTERNAL_VALIDATION


def _hala_circuit_stage(value: str) -> HalaCircuitStage:
    try:
        return HalaCircuitStage(str(value))
    except ValueError:
        return HalaCircuitStage.FOUNDATION_FROZEN


def _hala_circuit_gate_dimension(value: str) -> HalaCircuitGateDimension:
    try:
        return HalaCircuitGateDimension(str(value))
    except ValueError:
        return HalaCircuitGateDimension.FUNCTIONAL_COMPLETENESS


def _hala_circuit_stage_rank(stage: HalaCircuitStage) -> int:
    return _HALA_CIRCUIT_STAGE_ORDER.get(stage, -1)


def _hala_circuit_read_diagnostics(items: Any) -> Tuple[DiagnosticRecord, ...]:
    diagnostics = []
    for item in items or ():
        diagnostics.append(
            DiagnosticRecord(
                code=str(item["code"]),
                severity=DiagnosticSeverity(str(item["severity"])),
                message=str(item["message"]),
                context=dict(item.get("context", {})),
            )
        )
    return tuple(diagnostics)


def _hala_circuit_warning(
    code: str,
    message: str,
    **context: Any,
) -> DiagnosticRecord:
    return DiagnosticRecord(
        code=code,
        severity=DiagnosticSeverity.WARNING,
        message=message,
        context=context,
    )


def _hala_circuit_info(
    code: str,
    message: str,
    **context: Any,
) -> DiagnosticRecord:
    return DiagnosticRecord(
        code=code,
        severity=DiagnosticSeverity.INFO,
        message=message,
        context=context,
    )


def _hala_circuit_resolve_asset_path(path: str) -> Path:
    candidate = Path(path)
    if candidate.is_absolute():
        return candidate
    return hala_resolve_path(__file__, candidate)


def _hala_circuit_reference_is_valid(
    reference: str,
    *,
    workflow_ids: Tuple[str, ...] = (),
    package_ids: Tuple[str, ...] = (),
    logical_asset_refs: Tuple[str, ...] = (),
    allow_existing_asset: bool = True,
) -> bool:
    candidate = str(reference).strip()
    if not candidate:
        return False
    if candidate in set(workflow_ids):
        return True
    if candidate in set(package_ids):
        return True
    if candidate in set(logical_asset_refs):
        return True
    if allow_existing_asset and _hala_circuit_resolve_asset_path(candidate).exists():
        return True
    return False


def _hala_circuit_invalid_references(
    references: Tuple[str, ...],
    *,
    workflow_ids: Tuple[str, ...] = (),
    package_ids: Tuple[str, ...] = (),
    logical_asset_refs: Tuple[str, ...] = (),
    allow_existing_asset: bool = True,
) -> Tuple[str, ...]:
    return tuple(
        reference
        for reference in references
        if not _hala_circuit_reference_is_valid(
            reference,
            workflow_ids=workflow_ids,
            package_ids=package_ids,
            logical_asset_refs=logical_asset_refs,
            allow_existing_asset=allow_existing_asset,
        )
    )


def _hala_circuit_metric_passes(
    value: float,
    comparator: str,
    threshold: float,
) -> bool:
    if comparator == ">=":
        return value >= threshold
    if comparator == ">":
        return value > threshold
    if comparator == "<=":
        return value <= threshold
    if comparator == "<":
        return value < threshold
    if comparator == "==":
        return value == threshold
    return False


def _hala_circuit_pack_carrier_objects(
    pack: "HalaCircuitFormalAssetPack",
) -> Tuple[str, ...]:
    contained_objects = []
    for asset in pack.contained_assets:
        name = str(asset).rsplit("/", 1)[-1]
        if name in _HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS and name not in contained_objects:
            contained_objects.append(name)
    if pack.carrier_objects:
        return pack.carrier_objects
    return tuple(contained_objects)


def _hala_circuit_pack_carries_formal_objects(
    pack: "HalaCircuitFormalAssetPack",
) -> bool:
    declared_objects = set(_hala_circuit_pack_carrier_objects(pack))
    contained_objects = {
        str(asset).rsplit("/", 1)[-1]
        for asset in pack.contained_assets
        if str(asset).rsplit("/", 1)[-1] in _HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS
    }
    required_objects = set(_HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS)
    return required_objects.issubset(declared_objects) and required_objects.issubset(contained_objects)


def _hala_circuit_route_carries_formal_objects(
    route: "HalaCircuitWorkspaceRoute",
) -> bool:
    return set(_HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS).issubset(
        set(route.required_objects)
    )


@lru_cache(maxsize=1)
def _hala_circuit_foundation_asset() -> Dict[str, Any]:
    return dict(hala_circuit_asset("foundation_packet"))


@lru_cache(maxsize=1)
def _hala_circuit_workspace_entry_asset() -> Dict[str, Any]:
    return dict(hala_circuit_asset("foundation_workspace_entry"))


def _hala_circuit_recorded_asset_inventory() -> Dict[str, Dict[str, Any]]:
    return _hala_circuit_normalize_asset_inventory(
        _hala_circuit_workspace_entry_asset().get("asset_inventory", {})
    )


def _hala_circuit_inventory_without_self(
    inventory: Mapping[str, Mapping[str, Any]],
) -> Dict[str, Dict[str, Any]]:
    return {
        str(asset_path): dict(metadata)
        for asset_path, metadata in inventory.items()
        if str(asset_path) != HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET
    }


def _hala_circuit_document_asset_inventory(
    documents: Mapping[str, Any],
    *,
    indent: int = 2,
) -> Dict[str, Dict[str, Any]]:
    inventory: Dict[str, Dict[str, Any]] = {}
    recorded_inventory = _hala_circuit_recorded_asset_inventory()
    live_inventory = hala_circuit_asset_inventory()
    for asset_path, document in documents.items():
        if asset_path == HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET:
            if asset_path in recorded_inventory:
                inventory[asset_path] = dict(recorded_inventory[asset_path])
            else:
                inventory[asset_path] = dict(
                    live_inventory.get(
                        asset_path,
                        {"exists": False, "size_bytes": 0, "sha256": ""},
                    )
                )
            continue
        payload = _hala_circuit_serialized_json_bytes(document, indent=indent)
        inventory[asset_path] = {
            "exists": True,
            "size_bytes": len(payload),
            "sha256": hashlib.sha256(payload).hexdigest(),
        }
    return inventory


@dataclass(frozen=True)
class HalaCircuitFormalObject:
    object_id: str
    display_name: str
    asset_path: str
    commitment: HalaCircuitCommitmentLevel
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    schema_version: int = HALA_CIRCUIT_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_CIRCUIT_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitFormalObjectSemantic:
    object_id: str
    schema_version: str
    version_tag: str
    payload_fields: Tuple[str, ...]
    workflow_roles: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    runtime_alignment: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitParameterSemantic:
    family_id: str
    component_kinds: Tuple[str, ...]
    parameter_keys: Tuple[str, ...]
    unit_policy: str
    default_policy: str
    result_interpretation: str
    required_workflows: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitResultInterpretationRule:
    rule_id: str
    object_id: str
    audiences: Tuple[str, ...]
    required_evidence: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitWorkflowContract:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    derived_outputs: Tuple[str, ...]
    commitment: HalaCircuitCommitmentLevel

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitAcceptanceGateDefinition:
    gate_id: str
    dimension: HalaCircuitGateDimension
    metric_id: str
    comparator: str
    threshold: float
    unit: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitAcceptanceCase:
    case_id: str
    scenario: str
    workflow_id: str
    bundle_name: str
    asset_path: str
    required_objects: Tuple[str, ...]
    thresholds: Mapping[str, float]

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitTemplateAsset:
    template_id: str
    scenario: str
    workflow_id: str
    asset_path: str
    commitment: HalaCircuitCommitmentLevel
    reference_profile: str

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitFormalAssetPack:
    pack_id: str
    asset_path: str
    contained_assets: Tuple[str, ...]
    carrier_objects: Tuple[str, ...]
    reuse_workflows: Tuple[str, ...]
    commitment: HalaCircuitCommitmentLevel

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitStageDeliverable:
    deliverable_id: str
    category: str
    asset_path: str
    stage: HalaCircuitStage
    commitment: HalaCircuitCommitmentLevel
    audience: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitCapabilityCommitment:
    capability_id: str
    summary: str
    commitment: HalaCircuitCommitmentLevel
    current_stage: HalaCircuitStage
    promotion_stage: HalaCircuitStage
    related_workflows: Tuple[str, ...]
    acceptance_evidence: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    promotion_condition: str

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitSharedFoundationReusePoint:
    reuse_id: str
    foundation_owner: str
    alignment_key: str
    summary: str
    written_back_to: str
    reusable_artifacts: Tuple[str, ...]
    consuming_workflows: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitExternalBridge:
    bridge_id: str
    upstream: str
    scope: str
    commitment: HalaCircuitCommitmentLevel
    replacement_plan: str
    exit_condition: str

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitExternalReferenceExitPlan:
    plan_id: str
    stage: HalaCircuitStage
    topic: str
    bridges: Tuple[HalaCircuitExternalBridge, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitHardwarePromotionBaseline:
    path: str
    accepted_min_performance_score: float

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitHardwarePromotionLane:
    lane_id: str
    scope: str
    promotion_rule: str

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitHardwarePromotionEvaluation:
    profile_id: str
    stage: HalaCircuitStage
    topic: str
    baseline: HalaCircuitHardwarePromotionBaseline
    promotion_lanes: Tuple[HalaCircuitHardwarePromotionLane, ...]
    evidence_assets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitAcceptanceCaseReport:
    case: HalaCircuitAcceptanceCase
    functional_score: float
    numerical_score: float
    performance_score: float
    failure_count: int
    diagnostics: Tuple[DiagnosticRecord, ...]
    accepted: bool

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitAcceptanceEvaluation:
    metrics: Mapping[str, float]
    case_reports: Tuple[HalaCircuitAcceptanceCaseReport, ...]
    passed: bool
    failing_gate_ids: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitFoundationFreezeGate:
    gate_id: str
    stage: HalaCircuitStage
    passed: bool
    public_capability_count: int
    internal_validation_capability_count: int
    formal_object_count: int
    workflow_count: int
    acceptance_case_count: int
    shared_reuse_point_count: int
    integration_target_count: int
    blocking_diagnostics: Tuple[DiagnosticRecord, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitAssetStatus:
    asset_path: str
    resolved_path: str
    exists: bool
    in_sync: bool
    drift_fields: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitAssetSyncReport:
    root_path: str
    checked_assets: int
    in_sync: bool
    missing_assets: Tuple[str, ...]
    drifted_assets: Tuple[str, ...]
    asset_statuses: Tuple[HalaCircuitAssetStatus, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitPublicSamplePackage:
    sample_id: str
    display_name: str
    asset_path: str
    workflow_id: str
    bundle_name: str
    required_objects: Tuple[str, ...]
    integration_targets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitWorkspaceRoute:
    route_id: str
    target: str
    entry_target: str
    package_id: str
    required_objects: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitFoundationWorkspaceEntry:
    entry_id: str
    foundation_packet_asset: str
    route_contracts: Tuple[HalaCircuitWorkspaceRoute, ...]
    public_sample_packages: Tuple[HalaCircuitPublicSamplePackage, ...]
    template_assets: Tuple[HalaCircuitTemplateAsset, ...]
    acceptance_evaluation: HalaCircuitAcceptanceEvaluation
    workflow_reviews: Tuple[HalaCircuitWorkflowReview, ...]
    asset_inventory: Mapping[str, Mapping[str, Any]]
    integration_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitFoundationPacket:
    packet: str
    stage: HalaCircuitStage
    version_tag: str
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    capability_commitments: Tuple[HalaCircuitCapabilityCommitment, ...]
    formal_objects: Tuple[HalaCircuitFormalObject, ...]
    object_semantics: Tuple[HalaCircuitFormalObjectSemantic, ...]
    parameter_semantics: Tuple[HalaCircuitParameterSemantic, ...]
    formal_asset_packs: Tuple[HalaCircuitFormalAssetPack, ...]
    workflows: Tuple[HalaCircuitWorkflowContract, ...]
    result_interpretation_rules: Tuple[HalaCircuitResultInterpretationRule, ...]
    acceptance_gates: Tuple[HalaCircuitAcceptanceGateDefinition, ...]
    acceptance_cases: Tuple[HalaCircuitAcceptanceCase, ...]
    template_assets: Tuple[HalaCircuitTemplateAsset, ...]
    public_sample_packages: Tuple[HalaCircuitPublicSamplePackage, ...]
    route_contracts: Tuple[HalaCircuitWorkspaceRoute, ...]
    stage_deliverables: Tuple[HalaCircuitStageDeliverable, ...]
    external_bridges: Tuple[HalaCircuitExternalBridge, ...]
    runtime_alignment: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    reference_profiles: Tuple[str, ...]
    shared_foundation_alignment: Mapping[str, str]
    shared_foundation_reuse_points: Tuple[HalaCircuitSharedFoundationReusePoint, ...]
    reference_alignment: Mapping[str, str]
    external_bridge_policy: Mapping[str, str]
    hardware_evaluation_lanes: Tuple[str, ...]
    workspace_entry_id: str
    workspace_entry_asset: str
    asset_paths: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@dataclass(frozen=True)
class HalaCircuitWorkflowReview:
    workflow: HalaCircuitWorkflowContract
    required_objects: Tuple[HalaCircuitFormalObject, ...]
    output_objects: Tuple[HalaCircuitFormalObject, ...]
    derived_output_deliverables: Tuple[HalaCircuitStageDeliverable, ...]
    supporting_capabilities: Tuple[HalaCircuitCapabilityCommitment, ...]
    formal_asset_packs: Tuple[HalaCircuitFormalAssetPack, ...]
    template_assets: Tuple[HalaCircuitTemplateAsset, ...]
    public_sample_packages: Tuple[HalaCircuitPublicSamplePackage, ...]
    acceptance_cases: Tuple[HalaCircuitAcceptanceCase, ...]
    acceptance_reports: Tuple[HalaCircuitAcceptanceCaseReport, ...]
    integration_routes: Tuple[HalaCircuitWorkspaceRoute, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _hala_circuit_dataclass_to_dict(self)


@lru_cache(maxsize=1)
def hala_circuit_formal_objects() -> Tuple[HalaCircuitFormalObject, ...]:
    asset = _hala_circuit_foundation_asset()
    items = asset.get("formal_objects") or _HALA_CIRCUIT_FORMAL_OBJECT_DEFAULTS
    return tuple(
        HalaCircuitFormalObject(
            object_id=str(item["object_id"]),
            display_name=str(item["display_name"]),
            asset_path=str(item["asset_path"]),
            commitment=_hala_circuit_commitment_level(str(item["commitment"])),
            required_by_workflows=tuple(
                str(name) for name in item.get("required_by_workflows", ())
            ),
            integration_targets=tuple(
                str(name) for name in item.get("integration_targets", ())
            ),
            schema_version=int(
                item.get("schema_version", HALA_CIRCUIT_OBJECT_SCHEMA_VERSION)
            ),
            version_tag=str(item.get("version_tag", HALA_CIRCUIT_OBJECT_VERSION_TAG)),
        )
        for item in items
    )


def hala_circuit_formal_object(
    object_id: str,
) -> HalaCircuitFormalObject | None:
    object_id = str(object_id)
    for item in hala_circuit_formal_objects():
        if item.object_id == object_id:
            return item
    return None


@lru_cache(maxsize=1)
def hala_circuit_object_semantics() -> Tuple[HalaCircuitFormalObjectSemantic, ...]:
    asset = _hala_circuit_foundation_asset()
    return tuple(
        HalaCircuitFormalObjectSemantic(
            object_id=str(item["object_id"]),
            schema_version=str(item["schema_version"]),
            version_tag=str(item["version_tag"]),
            payload_fields=tuple(str(name) for name in item.get("payload_fields", ())),
            workflow_roles=tuple(str(name) for name in item.get("workflow_roles", ())),
            integration_targets=tuple(
                str(name) for name in item.get("integration_targets", ())
            ),
            runtime_alignment=tuple(
                str(name) for name in item.get("runtime_alignment", ())
            ),
        )
        for item in asset.get("object_semantics", ())
    )


def hala_circuit_object_semantic(
    object_id: str,
) -> HalaCircuitFormalObjectSemantic | None:
    object_id = str(object_id)
    for item in hala_circuit_object_semantics():
        if item.object_id == object_id:
            return item
    return None


@lru_cache(maxsize=1)
def hala_circuit_parameter_semantics() -> Tuple[HalaCircuitParameterSemantic, ...]:
    asset = _hala_circuit_foundation_asset()
    return tuple(
        HalaCircuitParameterSemantic(
            family_id=str(item["family_id"]),
            component_kinds=tuple(str(name) for name in item.get("component_kinds", ())),
            parameter_keys=tuple(str(name) for name in item.get("parameter_keys", ())),
            unit_policy=str(item["unit_policy"]),
            default_policy=str(item["default_policy"]),
            result_interpretation=str(item["result_interpretation"]),
            required_workflows=tuple(
                str(name) for name in item.get("required_workflows", ())
            ),
        )
        for item in asset.get("parameter_semantics", ())
    )


def hala_circuit_parameter_semantic(
    family_id: str,
) -> HalaCircuitParameterSemantic | None:
    family_id = str(family_id)
    for item in hala_circuit_parameter_semantics():
        if item.family_id == family_id:
            return item
    return None


@lru_cache(maxsize=1)
def hala_circuit_result_interpretation_rules() -> Tuple[HalaCircuitResultInterpretationRule, ...]:
    asset = _hala_circuit_foundation_asset()
    return tuple(
        HalaCircuitResultInterpretationRule(
            rule_id=str(item["rule_id"]),
            object_id=str(item["object_id"]),
            audiences=tuple(str(name) for name in item.get("audiences", ())),
            required_evidence=tuple(
                str(name) for name in item.get("required_evidence", ())
            ),
            diagnostic_tags=tuple(
                str(name) for name in item.get("diagnostic_tags", ())
            ),
            summary=str(item["summary"]),
        )
        for item in asset.get("result_interpretation_rules", ())
    )


def hala_circuit_result_interpretation_rule(
    rule_id: str,
) -> HalaCircuitResultInterpretationRule | None:
    rule_id = str(rule_id)
    for item in hala_circuit_result_interpretation_rules():
        if item.rule_id == rule_id:
            return item
    return None


@lru_cache(maxsize=1)
def hala_circuit_workflow_contracts() -> Tuple[HalaCircuitWorkflowContract, ...]:
    asset = _hala_circuit_foundation_asset()
    items = asset.get("workflows") or _HALA_CIRCUIT_WORKFLOW_DEFAULTS
    return tuple(
        HalaCircuitWorkflowContract(
            workflow_id=str(item["workflow_id"]),
            display_name=str(item["display_name"]),
            required_objects=tuple(str(name) for name in item.get("required_objects", ())),
            outputs=tuple(str(name) for name in item.get("outputs", ())),
            derived_outputs=tuple(str(name) for name in item.get("derived_outputs", ())),
            commitment=_hala_circuit_commitment_level(str(item["commitment"])),
        )
        for item in items
    )


def hala_circuit_workflow_contract(
    workflow_id: str,
) -> HalaCircuitWorkflowContract | None:
    workflow_id = str(workflow_id)
    for workflow in hala_circuit_workflow_contracts():
        if workflow.workflow_id == workflow_id:
            return workflow
    return None


@lru_cache(maxsize=1)
def hala_circuit_acceptance_gates() -> Tuple[HalaCircuitAcceptanceGateDefinition, ...]:
    asset = _hala_circuit_foundation_asset()
    items = asset.get("acceptance_gates") or _HALA_CIRCUIT_ACCEPTANCE_GATE_DEFAULTS
    return tuple(
        HalaCircuitAcceptanceGateDefinition(
            gate_id=str(item["gate_id"]),
            dimension=_hala_circuit_gate_dimension(str(item["dimension"])),
            metric_id=str(item["metric_id"]),
            comparator=str(item["comparator"]),
            threshold=float(item["threshold"]),
            unit=str(item["unit"]),
            evidence_assets=tuple(str(name) for name in item.get("evidence_assets", ())),
        )
        for item in items
    )


def hala_circuit_acceptance_gate(
    gate_id: str,
) -> HalaCircuitAcceptanceGateDefinition | None:
    gate_id = str(gate_id)
    for gate in hala_circuit_acceptance_gates():
        if gate.gate_id == gate_id:
            return gate
    return None


@lru_cache(maxsize=1)
def hala_circuit_acceptance_cases() -> Tuple[HalaCircuitAcceptanceCase, ...]:
    asset = _hala_circuit_foundation_asset()
    items = asset.get("acceptance_cases") or _HALA_CIRCUIT_ACCEPTANCE_CASE_DEFAULTS
    return tuple(
        HalaCircuitAcceptanceCase(
            case_id=str(item["case_id"]),
            scenario=str(item["scenario"]),
            workflow_id=str(item["workflow_id"]),
            bundle_name=str(item["bundle_name"]),
            asset_path=str(item["asset_path"]),
            required_objects=tuple(str(name) for name in item.get("required_objects", ())),
            thresholds={
                str(key): float(value)
                for key, value in item.get("thresholds", {}).items()
            },
        )
        for item in items
    )


def hala_circuit_acceptance_case(
    case_id: str,
) -> HalaCircuitAcceptanceCase | None:
    case_id = str(case_id)
    for case in hala_circuit_acceptance_cases():
        if case.case_id == case_id:
            return case
    return None


@lru_cache(maxsize=1)
def hala_circuit_template_assets() -> Tuple[HalaCircuitTemplateAsset, ...]:
    asset = _hala_circuit_foundation_asset()
    items = asset.get("template_assets") or _HALA_CIRCUIT_TEMPLATE_ASSET_DEFAULTS
    return tuple(
        HalaCircuitTemplateAsset(
            template_id=str(item["template_id"]),
            scenario=str(item["scenario"]),
            workflow_id=str(item["workflow_id"]),
            asset_path=str(item["asset_path"]),
            commitment=_hala_circuit_commitment_level(str(item["commitment"])),
            reference_profile=str(item["reference_profile"]),
        )
        for item in items
    )


def hala_circuit_template_asset(
    template_id: str,
) -> HalaCircuitTemplateAsset | None:
    template_id = str(template_id)
    for template in hala_circuit_template_assets():
        if template.template_id == template_id:
            return template
    return None


@lru_cache(maxsize=1)
def hala_circuit_formal_asset_packs() -> Tuple[HalaCircuitFormalAssetPack, ...]:
    asset = _hala_circuit_foundation_asset()
    items = asset.get("formal_asset_packs") or _HALA_CIRCUIT_FORMAL_ASSET_PACK_DEFAULTS
    return tuple(
        HalaCircuitFormalAssetPack(
            pack_id=str(item["pack_id"]),
            asset_path=str(item["asset_path"]),
            contained_assets=tuple(str(name) for name in item.get("contained_assets", ())),
            carrier_objects=tuple(str(name) for name in item.get("carrier_objects", ())),
            reuse_workflows=tuple(str(name) for name in item.get("reuse_workflows", ())),
            commitment=_hala_circuit_commitment_level(str(item["commitment"])),
        )
        for item in items
    )


def hala_circuit_formal_asset_pack(
    pack_id: str,
) -> HalaCircuitFormalAssetPack | None:
    pack_id = str(pack_id)
    for pack in hala_circuit_formal_asset_packs():
        if pack.pack_id == pack_id:
            return pack
    return None


@lru_cache(maxsize=1)
def hala_circuit_stage_deliverables() -> Tuple[HalaCircuitStageDeliverable, ...]:
    asset = _hala_circuit_foundation_asset()
    items = asset.get("stage_deliverables") or _HALA_CIRCUIT_STAGE_DELIVERABLE_DEFAULTS
    return tuple(
        HalaCircuitStageDeliverable(
            deliverable_id=str(item["deliverable_id"]),
            category=str(item["category"]),
            asset_path=str(item["asset_path"]),
            stage=_hala_circuit_stage(str(item["stage"])),
            commitment=_hala_circuit_commitment_level(str(item["commitment"])),
            audience=tuple(str(name) for name in item.get("audience", ())),
        )
        for item in items
    )


def hala_circuit_stage_deliverable(
    deliverable_id: str,
) -> HalaCircuitStageDeliverable | None:
    deliverable_id = str(deliverable_id)
    for deliverable in hala_circuit_stage_deliverables():
        if deliverable.deliverable_id == deliverable_id:
            return deliverable
    return None


def _hala_circuit_stage_deliverables_by_asset_paths(
    asset_paths: Tuple[str, ...],
) -> Tuple[HalaCircuitStageDeliverable, ...]:
    normalized_paths = {
        str(asset_path).strip()
        for asset_path in asset_paths
        if str(asset_path).strip()
    }
    return tuple(
        deliverable
        for deliverable in hala_circuit_stage_deliverables()
        if deliverable.asset_path in normalized_paths
    )


@lru_cache(maxsize=1)
def hala_circuit_public_capability_ids() -> Tuple[str, ...]:
    asset = _hala_circuit_foundation_asset()
    return tuple(str(item) for item in asset.get("public_capabilities", ()))


@lru_cache(maxsize=1)
def hala_circuit_internal_validation_capability_ids() -> Tuple[str, ...]:
    asset = _hala_circuit_foundation_asset()
    return tuple(
        str(item) for item in asset.get("internal_validation_capabilities", ())
    )


@lru_cache(maxsize=1)
def hala_circuit_capability_commitments() -> Tuple[HalaCircuitCapabilityCommitment, ...]:
    asset = _hala_circuit_foundation_asset()
    return tuple(
        HalaCircuitCapabilityCommitment(
            capability_id=str(item["capability_id"]),
            summary=str(item["summary"]),
            commitment=_hala_circuit_commitment_level(str(item["commitment"])),
            current_stage=_hala_circuit_stage(str(item["current_stage"])),
            promotion_stage=_hala_circuit_stage(str(item["promotion_stage"])),
            related_workflows=tuple(
                str(name) for name in item.get("related_workflows", ())
            ),
            acceptance_evidence=tuple(
                str(name) for name in item.get("acceptance_evidence", ())
            ),
            integration_targets=tuple(
                str(name) for name in item.get("integration_targets", ())
            ),
            promotion_condition=str(item["promotion_condition"]),
        )
        for item in asset.get("capability_commitments", ())
    )


@lru_cache(maxsize=1)
def hala_circuit_public_capability_commitments() -> Tuple[HalaCircuitCapabilityCommitment, ...]:
    public_ids = set(hala_circuit_public_capability_ids())
    return tuple(
        commitment
        for commitment in hala_circuit_capability_commitments()
        if commitment.capability_id in public_ids
    )


@lru_cache(maxsize=1)
def hala_circuit_internal_validation_capability_commitments() -> Tuple[
    HalaCircuitCapabilityCommitment, ...
]:
    internal_ids = set(hala_circuit_internal_validation_capability_ids())
    return tuple(
        commitment
        for commitment in hala_circuit_capability_commitments()
        if commitment.capability_id in internal_ids
    )


def hala_circuit_capability_commitment(
    capability_id: str,
) -> HalaCircuitCapabilityCommitment | None:
    capability_id = str(capability_id)
    for commitment in hala_circuit_capability_commitments():
        if commitment.capability_id == capability_id:
            return commitment
    return None


@lru_cache(maxsize=1)
def hala_circuit_shared_foundation_reuse_points() -> Tuple[HalaCircuitSharedFoundationReusePoint, ...]:
    asset = _hala_circuit_foundation_asset()
    items = (
        asset.get("shared_foundation_reuse_points")
        or _HALA_CIRCUIT_SHARED_FOUNDATION_REUSE_POINT_DEFAULTS
    )
    return tuple(
        HalaCircuitSharedFoundationReusePoint(
            reuse_id=str(item["reuse_id"]),
            foundation_owner=str(item["foundation_owner"]),
            alignment_key=str(item["alignment_key"]),
            summary=str(item["summary"]),
            written_back_to=str(item["written_back_to"]),
            reusable_artifacts=tuple(
                str(name) for name in item.get("reusable_artifacts", ())
            ),
            consuming_workflows=tuple(
                str(name) for name in item.get("consuming_workflows", ())
            ),
            diagnostic_tags=tuple(
                str(name) for name in item.get("diagnostic_tags", ())
            ),
        )
        for item in items
    )


def hala_circuit_shared_foundation_reuse_point(
    reuse_id: str,
) -> HalaCircuitSharedFoundationReusePoint | None:
    reuse_id = str(reuse_id)
    for reuse_point in hala_circuit_shared_foundation_reuse_points():
        if reuse_point.reuse_id == reuse_id:
            return reuse_point
    return None


@lru_cache(maxsize=1)
def hala_circuit_external_bridges() -> Tuple[HalaCircuitExternalBridge, ...]:
    asset = _hala_circuit_foundation_asset()
    return tuple(
        HalaCircuitExternalBridge(
            bridge_id=str(item["bridge_id"]),
            upstream=str(item["upstream"]),
            scope=str(item["scope"]),
            commitment=_hala_circuit_commitment_level(str(item["commitment"])),
            replacement_plan=str(item["replacement_plan"]),
            exit_condition=str(item["exit_condition"]),
        )
        for item in asset.get("external_bridges", ())
    )


def hala_circuit_external_bridge(
    bridge_id: str,
) -> HalaCircuitExternalBridge | None:
    bridge_id = str(bridge_id)
    for bridge in hala_circuit_external_bridges():
        if bridge.bridge_id == bridge_id:
            return bridge
    return None


@lru_cache(maxsize=1)
def hala_circuit_external_reference_exit_plan() -> HalaCircuitExternalReferenceExitPlan:
    asset = hala_circuit_asset("external_reference_exit")
    packet = hala_circuit_foundation_packet()
    diagnostics = []
    bridge_items = tuple(asset.get("bridges", ()))
    bridge_ids = set()
    bridges = []

    if not bridge_items:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_EXTERNAL_REFERENCE_EXIT_EMPTY",
                "external reference exit plan should enumerate every bridge that remains internal during foundation freeze",
            )
        )

    packet_bridge_map = {
        bridge.bridge_id: bridge for bridge in packet.external_bridges
    }
    for item in bridge_items:
        bridge = HalaCircuitExternalBridge(
            bridge_id=str(item["bridge_id"]),
            upstream=str(item["upstream"]),
            scope=str(item["scope"]),
            commitment=HalaCircuitCommitmentLevel.INTERNAL_VALIDATION,
            replacement_plan=str(item["replacement_plan"]),
            exit_condition=str(item["exit_condition"]),
        )
        if bridge.bridge_id in bridge_ids:
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_EXTERNAL_REFERENCE_EXIT_DUPLICATE",
                    "external reference exit plan must not repeat bridge identifiers",
                    bridge_id=bridge.bridge_id,
                )
            )
        bridge_ids.add(bridge.bridge_id)
        packet_bridge = packet_bridge_map.get(bridge.bridge_id)
        if packet_bridge is None:
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_EXTERNAL_REFERENCE_EXIT_UNKNOWN_BRIDGE",
                    "external reference exit plan references a bridge that is not declared by the foundation packet",
                    bridge_id=bridge.bridge_id,
                )
            )
        elif (
            packet_bridge.upstream != bridge.upstream
            or packet_bridge.scope != bridge.scope
            or packet_bridge.replacement_plan != bridge.replacement_plan
            or packet_bridge.exit_condition != bridge.exit_condition
        ):
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_EXTERNAL_REFERENCE_EXIT_DRIFT",
                    "external reference exit plan must stay aligned with the foundation packet bridge contract",
                    bridge_id=bridge.bridge_id,
                    packet_upstream=packet_bridge.upstream,
                    asset_upstream=bridge.upstream,
                )
            )
        bridges.append(bridge)

    missing_bridge_ids = tuple(sorted(set(packet_bridge_map) - bridge_ids))
    if missing_bridge_ids:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_EXTERNAL_REFERENCE_EXIT_MISSING_BRIDGE",
                "external reference exit plan must cover every bridge declared by the frozen foundation packet",
                bridge_ids=missing_bridge_ids,
            )
        )

    stage = _hala_circuit_stage(
        str(asset.get("stage", HalaCircuitStage.FOUNDATION_FROZEN.value))
    )
    if stage is not packet.stage:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_EXTERNAL_REFERENCE_EXIT_STAGE_MISMATCH",
                "external reference exit plan stage must match the foundation packet stage",
                plan_stage=stage.value,
                packet_stage=packet.stage.value,
            )
        )

    topic = str(asset.get("topic", ""))
    if topic != "schematic_modeling":
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_EXTERNAL_REFERENCE_EXIT_TOPIC_MISMATCH",
                "external reference exit plan topic must stay pinned to schematic modeling",
                topic=topic,
            )
        )

    expected_asset = str(packet.external_bridge_policy.get("exit_evidence_asset", ""))
    actual_asset = _hala_circuit_relative_asset_path(
        hala_circuit_asset_path("external_reference_exit")
    )
    if expected_asset and expected_asset != actual_asset:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_EXTERNAL_REFERENCE_EXIT_ASSET_MISMATCH",
                "foundation packet bridge policy must point at the external reference exit plan asset",
                expected_asset=expected_asset,
                actual_asset=actual_asset,
            )
        )

    if not diagnostics:
        diagnostics.append(
            _hala_circuit_info(
                "HALA_CIRCUIT_EXTERNAL_REFERENCE_EXIT_READY",
                "external reference exit plan is aligned with the frozen foundation packet and bridge policy",
                bridge_count=len(bridges),
            )
        )

    return HalaCircuitExternalReferenceExitPlan(
        plan_id=str(asset.get("plan_id", "external_reference_exit")),
        stage=stage,
        topic=topic,
        bridges=tuple(bridges),
        diagnostics=tuple(diagnostics),
    )


def hala_circuit_external_reference_exit_bridges() -> Tuple[HalaCircuitExternalBridge, ...]:
    return hala_circuit_external_reference_exit_plan().bridges


def hala_circuit_external_reference_exit_bridge(
    bridge_id: str,
) -> HalaCircuitExternalBridge | None:
    bridge_id = str(bridge_id)
    for bridge in hala_circuit_external_reference_exit_bridges():
        if bridge.bridge_id == bridge_id:
            return bridge
    return None


def hala_circuit_external_reference_exit_plan_id() -> str:
    return hala_circuit_external_reference_exit_plan().plan_id


def hala_circuit_external_reference_exit_stage() -> HalaCircuitStage:
    return hala_circuit_external_reference_exit_plan().stage


def hala_circuit_external_reference_exit_topic() -> str:
    return hala_circuit_external_reference_exit_plan().topic


def hala_circuit_external_reference_exit_diagnostics() -> Tuple[DiagnosticRecord, ...]:
    return hala_circuit_external_reference_exit_plan().diagnostics


def hala_circuit_external_reference_exit_diagnostic(
    code: str,
) -> DiagnosticRecord | None:
    return _hala_circuit_find_diagnostic(
        hala_circuit_external_reference_exit_diagnostics(),
        code,
    )


@lru_cache(maxsize=1)
def hala_circuit_hardware_promotion_evaluation() -> HalaCircuitHardwarePromotionEvaluation:
    asset = hala_circuit_asset("hardware_promotion_evaluation")
    packet = hala_circuit_foundation_packet()
    diagnostics = []
    baseline_item = asset.get("baseline", {})
    baseline = HalaCircuitHardwarePromotionBaseline(
        path=str(baseline_item.get("path", "")),
        accepted_min_performance_score=float(
            baseline_item.get("accepted_min_performance_score", 0.0)
        ),
    )
    promotion_lanes = tuple(
        HalaCircuitHardwarePromotionLane(
            lane_id=str(item["lane_id"]),
            scope=str(item["scope"]),
            promotion_rule=str(item["promotion_rule"]),
        )
        for item in asset.get("promotion_lanes", ())
    )
    evidence_assets = tuple(
        str(item) for item in asset.get("evidence_assets", ())
    )
    lane_ids = tuple(lane.lane_id for lane in promotion_lanes)

    if not baseline.path.strip():
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_HARDWARE_BASELINE_PATH_MISSING",
                "hardware promotion evaluation must publish the baseline path used as the freeze-stage floor",
            )
        )
    if baseline.accepted_min_performance_score < 0.0 or baseline.accepted_min_performance_score > 1.0:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_HARDWARE_BASELINE_RANGE_INVALID",
                "hardware promotion baseline score must stay within the normalized [0, 1] range",
                accepted_min_performance_score=baseline.accepted_min_performance_score,
            )
        )

    if len(set(lane_ids)) != len(lane_ids):
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_HARDWARE_PROMOTION_LANE_DUPLICATE",
                "hardware promotion evaluation must not repeat lane identifiers",
                lane_ids=lane_ids,
            )
        )
    if set(packet.hardware_evaluation_lanes) != set(lane_ids):
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_HARDWARE_PROMOTION_LANE_DRIFT",
                "hardware promotion evaluation lanes must stay aligned with the foundation packet lane list",
                packet_lane_ids=packet.hardware_evaluation_lanes,
                profile_lane_ids=lane_ids,
            )
        )

    expected_evidence_assets = tuple(
        case.asset_path for case in hala_circuit_acceptance_cases()
    )
    if set(expected_evidence_assets) != set(evidence_assets):
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_HARDWARE_PROMOTION_EVIDENCE_DRIFT",
                "hardware promotion evaluation evidence must match the frozen public acceptance bundles",
                expected_evidence_assets=expected_evidence_assets,
                actual_evidence_assets=evidence_assets,
            )
        )

    hardware_gate = next(
        (
            gate
            for gate in hala_circuit_acceptance_gates()
            if gate.gate_id == "hardware_promotion_readiness_baseline"
        ),
        None,
    )
    if (
        hardware_gate is not None
        and abs(baseline.accepted_min_performance_score - hardware_gate.threshold) > 1.0e-12
    ):
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_HARDWARE_PROMOTION_THRESHOLD_MISMATCH",
                "hardware promotion baseline must match the freeze-stage acceptance gate threshold",
                baseline_threshold=baseline.accepted_min_performance_score,
                gate_threshold=hardware_gate.threshold,
            )
        )

    stage = _hala_circuit_stage(
        str(asset.get("stage", HalaCircuitStage.FOUNDATION_FROZEN.value))
    )
    if stage is not packet.stage:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_HARDWARE_PROMOTION_STAGE_MISMATCH",
                "hardware promotion evaluation stage must match the foundation packet stage",
                profile_stage=stage.value,
                packet_stage=packet.stage.value,
            )
        )

    topic = str(asset.get("topic", ""))
    if topic != "schematic_modeling":
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_HARDWARE_PROMOTION_TOPIC_MISMATCH",
                "hardware promotion evaluation topic must stay pinned to schematic modeling",
                topic=topic,
            )
        )

    if not diagnostics:
        diagnostics.append(
            _hala_circuit_info(
                "HALA_CIRCUIT_HARDWARE_PROMOTION_EVALUATION_READY",
                "hardware promotion evaluation is aligned with the frozen acceptance gate and public evidence bundles",
                candidate_lane_count=len(promotion_lanes),
            )
        )

    return HalaCircuitHardwarePromotionEvaluation(
        profile_id=str(asset.get("profile_id", "hardware_promotion_evaluation")),
        stage=stage,
        topic=topic,
        baseline=baseline,
        promotion_lanes=promotion_lanes,
        evidence_assets=evidence_assets,
        diagnostics=tuple(diagnostics),
    )


def hala_circuit_hardware_promotion_lanes() -> Tuple[HalaCircuitHardwarePromotionLane, ...]:
    return hala_circuit_hardware_promotion_evaluation().promotion_lanes


def hala_circuit_hardware_promotion_lane(
    lane_id: str,
) -> HalaCircuitHardwarePromotionLane | None:
    lane_id = str(lane_id)
    for lane in hala_circuit_hardware_promotion_lanes():
        if lane.lane_id == lane_id:
            return lane
    return None


def hala_circuit_hardware_promotion_baseline() -> HalaCircuitHardwarePromotionBaseline:
    return hala_circuit_hardware_promotion_evaluation().baseline


def hala_circuit_hardware_promotion_profile_id() -> str:
    return hala_circuit_hardware_promotion_evaluation().profile_id


def hala_circuit_hardware_promotion_stage() -> HalaCircuitStage:
    return hala_circuit_hardware_promotion_evaluation().stage


def hala_circuit_hardware_promotion_topic() -> str:
    return hala_circuit_hardware_promotion_evaluation().topic


def hala_circuit_hardware_promotion_evidence_assets() -> Tuple[str, ...]:
    return hala_circuit_hardware_promotion_evaluation().evidence_assets


def hala_circuit_hardware_promotion_diagnostics() -> Tuple[DiagnosticRecord, ...]:
    return hala_circuit_hardware_promotion_evaluation().diagnostics


def hala_circuit_hardware_promotion_diagnostic(code: str) -> DiagnosticRecord | None:
    return _hala_circuit_find_diagnostic(
        hala_circuit_hardware_promotion_diagnostics(),
        code,
    )


def hala_circuit_acceptance_case_bundle(case_id: str) -> HalaCircuitFrozenBundle:
    for case in hala_circuit_acceptance_cases():
        if case.case_id == case_id:
            return hala_circuit_load_builtin_bundle(case.bundle_name)
    raise KeyError(f"unknown circuit acceptance case: {case_id}")


@lru_cache(maxsize=1)
def hala_circuit_public_sample_packages() -> Tuple[HalaCircuitPublicSamplePackage, ...]:
    asset = _hala_circuit_foundation_asset()
    sample_items = tuple(asset.get("public_sample_packages", ()))
    if sample_items:
        return tuple(
            HalaCircuitPublicSamplePackage(
                sample_id=str(item["sample_id"]),
                display_name=str(item["display_name"]),
                asset_path=str(item["asset_path"]),
                workflow_id=str(item["workflow_id"]),
                bundle_name=str(item["bundle_name"]),
                required_objects=tuple(
                    str(name) for name in item.get("required_objects", ())
                ),
                integration_targets=tuple(
                    str(name) for name in item.get("integration_targets", ())
                ),
            )
            for item in sample_items
        )

    integration_targets = tuple(str(item) for item in asset.get("integration_targets", ()))
    return tuple(
        HalaCircuitPublicSamplePackage(
            sample_id=case.case_id,
            display_name=case.scenario,
            asset_path=case.asset_path,
            workflow_id=case.workflow_id,
            bundle_name=case.bundle_name,
            required_objects=case.required_objects,
            integration_targets=integration_targets,
        )
        for case in hala_circuit_acceptance_cases()
    )


def hala_circuit_public_sample_package(
    sample_id: str,
) -> HalaCircuitPublicSamplePackage | None:
    sample_id = str(sample_id)
    for sample in hala_circuit_public_sample_packages():
        if sample.sample_id == sample_id:
            return sample
    return None


@lru_cache(maxsize=1)
def hala_circuit_workspace_routes() -> Tuple[HalaCircuitWorkspaceRoute, ...]:
    asset = _hala_circuit_foundation_asset()
    route_items = tuple(asset.get("route_contracts", ()))
    if not route_items:
        route_items = tuple(asset.get("workspace_entry_routes", ()))
    if not route_items:
        route_items = (
            {
                "route_id": "circuit.schematic.desktop_workspace_entry",
                "target": "desktop_shell.workspace",
                "entry_target": "hala.workspace.schematic",
                "package_id": "circuit_result_object_package",
                "required_objects": _HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS,
                "diagnostic_tags": _HALA_CIRCUIT_DESKTOP_ROUTE_TAGS,
            },
            {
                "route_id": "circuit.schematic.task_scheduler_entry",
                "target": "task_scheduler",
                "entry_target": "hala.scheduler.circuit",
                "package_id": "netlist_solver_cache_package",
                "required_objects": _HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS,
                "diagnostic_tags": _HALA_CIRCUIT_SCHEDULER_ROUTE_TAGS,
            },
            {
                "route_id": "circuit.schematic.project_space_entry",
                "target": "project_space",
                "entry_target": "hala.project.circuit",
                "package_id": "industry_case_regression_sample_package",
                "required_objects": _HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS,
                "diagnostic_tags": _HALA_CIRCUIT_PROJECT_ROUTE_TAGS,
            },
        )
    return tuple(
        HalaCircuitWorkspaceRoute(
            route_id=str(item["route_id"]),
            target=str(item["target"]),
            entry_target=str(item["entry_target"]),
            package_id=str(item["package_id"]),
            required_objects=tuple(str(name) for name in item.get("required_objects", ())),
            diagnostic_tags=tuple(str(name) for name in item.get("diagnostic_tags", ())),
        )
        for item in route_items
    )


def hala_circuit_workspace_route(
    route_id: str,
) -> HalaCircuitWorkspaceRoute | None:
    route_id = str(route_id)
    for route in hala_circuit_workspace_routes():
        if route.route_id == route_id:
            return route
    return None


@lru_cache(maxsize=1)
def hala_circuit_acceptance_evaluation() -> HalaCircuitAcceptanceEvaluation:
    formal_object_ids = {item.object_id for item in hala_circuit_formal_objects()}
    workflows = hala_circuit_workflow_contracts()
    formal_asset_packs = hala_circuit_formal_asset_packs()
    route_contracts = hala_circuit_workspace_routes()
    template_assets = hala_circuit_template_assets()
    public_sample_packages = hala_circuit_public_sample_packages()
    logical_output_refs = set(_HALA_CIRCUIT_ALLOWED_LOGICAL_ASSET_REFS)
    for pack in formal_asset_packs:
        logical_output_refs.add(str(pack.asset_path))
        logical_output_refs.update(str(asset) for asset in pack.contained_assets)
    bridge_policy = {
        str(key): str(value)
        for key, value in _hala_circuit_foundation_asset().get("external_bridge_policy", {}).items()
    }
    expected_bridge_stage = str(bridge_policy.get("replacement_phase", ""))
    case_reports = []
    diagnostics = []

    for case in hala_circuit_acceptance_cases():
        bundle = hala_circuit_load_builtin_bundle(case.bundle_name)
        report_diagnostics = list(hala_circuit_validate_frozen_bundle(bundle))
        thresholds = case.thresholds
        functional_score = float(bundle.acceptance.functional_score)
        numerical_score = float(bundle.acceptance.numerical_score)
        performance_score = float(bundle.acceptance.performance_score)
        accepted = bool(bundle.acceptance.accepted)

        if functional_score < float(thresholds.get("functional_threshold", 0.0)):
            report_diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_FUNCTIONAL_THRESHOLD_NOT_MET",
                    "acceptance case does not meet the frozen functional threshold",
                    case_id=case.case_id,
                    functional_score=functional_score,
                    required_score=float(thresholds.get("functional_threshold", 0.0)),
                )
            )
            accepted = False
        if numerical_score < float(thresholds.get("numerical_threshold", 0.0)):
            report_diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_NUMERICAL_THRESHOLD_NOT_MET",
                    "acceptance case does not meet the frozen numerical threshold",
                    case_id=case.case_id,
                    numerical_score=numerical_score,
                    required_score=float(thresholds.get("numerical_threshold", 0.0)),
                )
            )
            accepted = False
        if performance_score < float(thresholds.get("performance_threshold", 0.0)):
            report_diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_PERFORMANCE_THRESHOLD_NOT_MET",
                    "acceptance case does not meet the frozen performance threshold",
                    case_id=case.case_id,
                    performance_score=performance_score,
                    required_score=float(thresholds.get("performance_threshold", 0.0)),
                )
            )
            accepted = False
        if (
            bundle.explanation.external_bridge_provider
            and expected_bridge_stage
            and bundle.explanation.replacement_phase != expected_bridge_stage
        ):
            report_diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_BRIDGE_REPLACEMENT_STAGE_MISMATCH",
                    "external bridge replacement stage must align with the frozen bridge-exit policy",
                    case_id=case.case_id,
                    provider=bundle.explanation.external_bridge_provider,
                    replacement_phase=bundle.explanation.replacement_phase,
                    expected_replacement_phase=expected_bridge_stage,
                )
            )
            accepted = False
        if report_diagnostics:
            accepted = False

        case_reports.append(
            HalaCircuitAcceptanceCaseReport(
                case=case,
                functional_score=functional_score,
                numerical_score=numerical_score,
                performance_score=performance_score,
                failure_count=len(report_diagnostics),
                diagnostics=tuple(report_diagnostics),
                accepted=accepted,
            )
        )

    formal_object_coverage_ratio = (
        sum(1 for name in _HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS if name in formal_object_ids)
        / float(len(_HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS))
        if _HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS
        else 1.0
    )
    required_workflow_coverage_ratio = (
        sum(
            1
            for workflow in workflows
            if set(workflow.required_objects).issubset(formal_object_ids)
            and set(workflow.outputs).issubset(formal_object_ids)
            and set(workflow.derived_outputs).issubset(logical_output_refs)
        )
        / float(len(workflows))
        if workflows
        else 1.0
    )
    min_builtin_numerical_score = min(
        (report.numerical_score for report in case_reports),
        default=0.0,
    )
    min_builtin_performance_score = min(
        (report.performance_score for report in case_reports),
        default=0.0,
    )
    public_workflows = tuple(
        workflow.workflow_id
        for workflow in workflows
        if workflow.commitment is HalaCircuitCommitmentLevel.PUBLIC_MAINLINE
    )
    acceptance_case_workflow_ids = {
        case.workflow_id for case in hala_circuit_acceptance_cases()
    }
    covered_workflow_ids = {
        sample.workflow_id for sample in public_sample_packages
    }
    covered_workflow_ids.update(
        template.workflow_id
        for template in template_assets
        if template.commitment is HalaCircuitCommitmentLevel.PUBLIC_MAINLINE
    )
    public_workflow_service_coverage_ratio = (
        sum(1 for workflow_id in public_workflows if workflow_id in covered_workflow_ids)
        / float(len(public_workflows))
        if public_workflows
        else 1.0
    )
    public_workflow_acceptance_coverage_ratio = (
        sum(
            1
            for workflow_id in public_workflows
            if workflow_id in acceptance_case_workflow_ids
        )
        / float(len(public_workflows))
        if public_workflows
        else 1.0
    )
    carrier_checks = [
        _hala_circuit_pack_carries_formal_objects(pack)
        for pack in formal_asset_packs
        if pack.commitment is HalaCircuitCommitmentLevel.PUBLIC_MAINLINE
        and pack.pack_id in _HALA_CIRCUIT_REQUIRED_CARRIER_PACKS
    ]
    carrier_checks.extend(
        _hala_circuit_route_carries_formal_objects(route)
        for route in route_contracts
        if route.target in ("desktop_shell.workspace", "task_scheduler", "project_space")
    )
    formal_carrier_coverage_ratio = (
        sum(1 for passed in carrier_checks if passed) / float(len(carrier_checks))
        if carrier_checks
        else 0.0
    )
    metrics = {
        "formal_object_coverage_ratio": formal_object_coverage_ratio,
        "required_workflow_coverage_ratio": required_workflow_coverage_ratio,
        "public_workflow_service_coverage_ratio": public_workflow_service_coverage_ratio,
        "public_workflow_acceptance_coverage_ratio": public_workflow_acceptance_coverage_ratio,
        "formal_carrier_coverage_ratio": formal_carrier_coverage_ratio,
        "min_builtin_numerical_score": min_builtin_numerical_score,
        "min_builtin_performance_score": min_builtin_performance_score,
    }

    failing_gate_ids = tuple(
        gate.gate_id
        for gate in hala_circuit_acceptance_gates()
        if not _hala_circuit_metric_passes(
            float(metrics.get(gate.metric_id, 0.0)),
            gate.comparator,
            gate.threshold,
        )
    )
    diagnostics.append(
        _hala_circuit_info(
            "HALA_CIRCUIT_ACCEPTANCE_EVALUATED",
            "foundation-frozen schematic acceptance evidence has been evaluated",
            case_count=len(case_reports),
            failing_gate_count=len(failing_gate_ids),
        )
    )
    if public_workflow_service_coverage_ratio < 1.0:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_PUBLIC_WORKFLOW_SERVICE_INCOMPLETE",
                "one or more public workflows are not directly covered by a public sample package or public template asset",
                covered_workflow_count=sum(
                    1 for workflow_id in public_workflows if workflow_id in covered_workflow_ids
                ),
                public_workflow_count=len(public_workflows),
            )
        )
    if public_workflow_acceptance_coverage_ratio < 1.0:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_PUBLIC_WORKFLOW_ACCEPTANCE_INCOMPLETE",
                "one or more public workflows do not yet have a frozen acceptance case and public sample bundle",
                acceptance_covered_workflow_count=sum(
                    1
                    for workflow_id in public_workflows
                    if workflow_id in acceptance_case_workflow_ids
                ),
                public_workflow_count=len(public_workflows),
            )
        )
    if formal_carrier_coverage_ratio < 1.0:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_FORMAL_CARRIER_INCOMPLETE",
                "formal asset packs and whole-machine routes must carry all four frozen objects together",
                carrier_check_count=len(carrier_checks),
                passing_carrier_check_count=sum(1 for passed in carrier_checks if passed),
            )
        )
    if failing_gate_ids:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_ACCEPTANCE_GATES_FAILED",
                "one or more foundation-frozen acceptance gates are not satisfied",
                failing_gate_ids=failing_gate_ids,
            )
        )

    passed = not failing_gate_ids and all(report.accepted for report in case_reports)
    return HalaCircuitAcceptanceEvaluation(
        metrics=metrics,
        case_reports=tuple(case_reports),
        passed=passed,
        failing_gate_ids=failing_gate_ids,
        diagnostics=tuple(diagnostics),
    )


def hala_circuit_acceptance_case_reports() -> Tuple[HalaCircuitAcceptanceCaseReport, ...]:
    return hala_circuit_acceptance_evaluation().case_reports


def hala_circuit_acceptance_case_report(
    case_id: str,
) -> HalaCircuitAcceptanceCaseReport | None:
    case_id = str(case_id)
    for report in hala_circuit_acceptance_case_reports():
        if report.case.case_id == case_id:
            return report
    return None


@lru_cache(maxsize=1)
def hala_circuit_workflow_reviews() -> Tuple[HalaCircuitWorkflowReview, ...]:
    object_lookup = {item.object_id: item for item in hala_circuit_formal_objects()}
    report_lookup = {
        report.case.case_id: report for report in hala_circuit_acceptance_case_reports()
    }
    reviews = []

    for workflow in hala_circuit_workflow_contracts():
        diagnostics = []
        missing_required_object_ids = tuple(
            object_id
            for object_id in workflow.required_objects
            if object_id not in object_lookup
        )
        missing_output_object_ids = tuple(
            object_id for object_id in workflow.outputs if object_id not in object_lookup
        )
        invalid_derived_outputs = tuple(
            output_id
            for output_id in workflow.derived_outputs
            if output_id not in _HALA_CIRCUIT_ALLOWED_LOGICAL_ASSET_REFS
        )
        required_objects = tuple(
            object_lookup[object_id]
            for object_id in workflow.required_objects
            if object_id in object_lookup
        )
        output_objects = tuple(
            object_lookup[object_id]
            for object_id in workflow.outputs
            if object_id in object_lookup
        )
        derived_output_deliverables = _hala_circuit_stage_deliverables_by_asset_paths(
            workflow.derived_outputs
        )
        missing_derived_output_deliverables = tuple(
            output_id
            for output_id in workflow.derived_outputs
            if output_id
            not in {
                deliverable.asset_path
                for deliverable in derived_output_deliverables
            }
        )
        supporting_capabilities = tuple(
            commitment
            for commitment in hala_circuit_capability_commitments()
            if workflow.workflow_id in commitment.related_workflows
        )
        formal_asset_packs = tuple(
            pack
            for pack in hala_circuit_formal_asset_packs()
            if workflow.workflow_id in pack.reuse_workflows
        )
        template_assets = tuple(
            template
            for template in hala_circuit_template_assets()
            if template.workflow_id == workflow.workflow_id
        )
        public_sample_packages = tuple(
            sample
            for sample in hala_circuit_public_sample_packages()
            if sample.workflow_id == workflow.workflow_id
        )
        acceptance_cases = tuple(
            case
            for case in hala_circuit_acceptance_cases()
            if case.workflow_id == workflow.workflow_id
        )
        acceptance_reports = tuple(
            report_lookup[case.case_id]
            for case in acceptance_cases
            if case.case_id in report_lookup
        )
        missing_report_case_ids = tuple(
            case.case_id for case in acceptance_cases if case.case_id not in report_lookup
        )
        supported_targets = set(
            target
            for commitment in supporting_capabilities
            for target in commitment.integration_targets
        )
        required_object_ids = set(workflow.required_objects) | set(workflow.outputs)
        integration_routes = tuple(
            route
            for route in hala_circuit_workspace_routes()
            if required_object_ids.issubset(set(route.required_objects))
            and (not supported_targets or route.target in supported_targets)
        )

        for sample in public_sample_packages:
            if sample.required_objects != workflow.required_objects:
                diagnostics.append(
                    _hala_circuit_warning(
                        "HALA_CIRCUIT_WORKFLOW_REVIEW_SAMPLE_OBJECT_DRIFT",
                        "public sample package required objects must stay aligned with the workflow contract",
                        workflow_id=workflow.workflow_id,
                        sample_id=sample.sample_id,
                    )
                )
        for case in acceptance_cases:
            if case.required_objects != workflow.required_objects:
                diagnostics.append(
                    _hala_circuit_warning(
                        "HALA_CIRCUIT_WORKFLOW_REVIEW_ACCEPTANCE_OBJECT_DRIFT",
                        "acceptance case required objects must stay aligned with the workflow contract",
                        workflow_id=workflow.workflow_id,
                        case_id=case.case_id,
                    )
                )
        if missing_required_object_ids or missing_output_object_ids:
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_WORKFLOW_REVIEW_OBJECT_MISSING",
                    "workflow review found formal-object references that are not frozen by the foundation packet",
                    workflow_id=workflow.workflow_id,
                    missing_required_object_ids=missing_required_object_ids,
                    missing_output_object_ids=missing_output_object_ids,
                )
            )
        if invalid_derived_outputs:
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_WORKFLOW_REVIEW_DERIVED_OUTPUT_INVALID",
                    "workflow review found derived-output references that are not declared by the frozen asset contract",
                    workflow_id=workflow.workflow_id,
                    invalid_derived_outputs=invalid_derived_outputs,
                )
            )
        if missing_derived_output_deliverables:
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_WORKFLOW_REVIEW_DERIVED_OUTPUT_DELIVERABLE_MISSING",
                    "workflow derived outputs should resolve to explicit stage deliverables during foundation freeze",
                    workflow_id=workflow.workflow_id,
                    missing_derived_output_deliverables=missing_derived_output_deliverables,
                )
            )
        if workflow.commitment is HalaCircuitCommitmentLevel.PUBLIC_MAINLINE:
            if not supporting_capabilities:
                diagnostics.append(
                    _hala_circuit_warning(
                        "HALA_CIRCUIT_WORKFLOW_REVIEW_CAPABILITY_MISSING",
                        "public workflow should be backed by at least one published capability commitment",
                        workflow_id=workflow.workflow_id,
                    )
                )
            if not template_assets:
                diagnostics.append(
                    _hala_circuit_warning(
                        "HALA_CIRCUIT_WORKFLOW_REVIEW_TEMPLATE_MISSING",
                        "public workflow should expose at least one frozen template asset during foundation freeze",
                        workflow_id=workflow.workflow_id,
                    )
                )
            if not public_sample_packages:
                diagnostics.append(
                    _hala_circuit_warning(
                        "HALA_CIRCUIT_WORKFLOW_REVIEW_SAMPLE_MISSING",
                        "public workflow should expose at least one public sample package during foundation freeze",
                        workflow_id=workflow.workflow_id,
                    )
                )
            if not acceptance_cases:
                diagnostics.append(
                    _hala_circuit_warning(
                        "HALA_CIRCUIT_WORKFLOW_REVIEW_ACCEPTANCE_MISSING",
                        "public workflow should expose at least one frozen acceptance case during foundation freeze",
                        workflow_id=workflow.workflow_id,
                    )
                )
            if missing_report_case_ids:
                diagnostics.append(
                    _hala_circuit_warning(
                        "HALA_CIRCUIT_WORKFLOW_REVIEW_ACCEPTANCE_REPORT_MISSING",
                        "workflow acceptance case should resolve to an evaluated acceptance report",
                        workflow_id=workflow.workflow_id,
                        case_ids=missing_report_case_ids,
                    )
                )
            if not integration_routes:
                diagnostics.append(
                    _hala_circuit_warning(
                        "HALA_CIRCUIT_WORKFLOW_REVIEW_ROUTE_MISSING",
                        "public workflow should project to at least one whole-machine integration route",
                        workflow_id=workflow.workflow_id,
                    )
                )

        diagnostics.append(
            _hala_circuit_info(
                "HALA_CIRCUIT_WORKFLOW_REVIEW_READY",
                "workflow review is ready with frozen objects, evidence, and integration routes",
                workflow_id=workflow.workflow_id,
                template_count=len(template_assets),
                sample_count=len(public_sample_packages),
                acceptance_case_count=len(acceptance_cases),
                route_count=len(integration_routes),
                derived_output_count=len(workflow.derived_outputs),
                derived_output_deliverable_count=len(derived_output_deliverables),
            )
        )
        reviews.append(
            HalaCircuitWorkflowReview(
                workflow=workflow,
                required_objects=required_objects,
                output_objects=output_objects,
                derived_output_deliverables=derived_output_deliverables,
                supporting_capabilities=supporting_capabilities,
                formal_asset_packs=formal_asset_packs,
                template_assets=template_assets,
                public_sample_packages=public_sample_packages,
                acceptance_cases=acceptance_cases,
                acceptance_reports=acceptance_reports,
                integration_routes=integration_routes,
                diagnostics=tuple(diagnostics),
            )
        )

    return tuple(reviews)


def hala_circuit_workflow_review(
    workflow_id: str,
) -> HalaCircuitWorkflowReview | None:
    workflow_id = str(workflow_id)
    for review in hala_circuit_workflow_reviews():
        if review.workflow.workflow_id == workflow_id:
            return review
    return None


def _hala_circuit_workflow_review_derived_output_deliverable_lookup(
    review: HalaCircuitWorkflowReview,
    asset_path: str,
) -> HalaCircuitStageDeliverable | None:
    path = str(asset_path).strip()
    if not path:
        return None
    for deliverable in review.derived_output_deliverables:
        if deliverable.asset_path == path:
            return deliverable
    return None


def hala_circuit_workflow_review_derived_output_deliverables(
    workflow_id: str,
) -> Tuple[HalaCircuitStageDeliverable, ...]:
    review = hala_circuit_workflow_review(workflow_id)
    return () if review is None else review.derived_output_deliverables


def hala_circuit_workflow_review_derived_output_deliverable(
    workflow_id: str,
    asset_path: str,
) -> HalaCircuitStageDeliverable | None:
    review = hala_circuit_workflow_review(workflow_id)
    if review is None:
        return None
    return _hala_circuit_workflow_review_derived_output_deliverable_lookup(
        review,
        asset_path,
    )


def hala_circuit_acceptance_evaluation_diagnostics() -> Tuple[DiagnosticRecord, ...]:
    return hala_circuit_acceptance_evaluation().diagnostics


def hala_circuit_acceptance_evaluation_diagnostic(code: str) -> DiagnosticRecord | None:
    code = str(code)
    for record in hala_circuit_acceptance_evaluation_diagnostics():
        if record.code == code:
            return record
    return None


def hala_circuit_acceptance_metric(metric_id: str) -> float | None:
    metric_key = str(metric_id).strip()
    if not metric_key:
        return None
    value = hala_circuit_acceptance_evaluation().metrics.get(metric_key)
    return None if value is None else float(value)


def _hala_circuit_resolve_acceptance_evaluation(
    evaluation: HalaCircuitAcceptanceEvaluation | None = None,
) -> HalaCircuitAcceptanceEvaluation:
    if evaluation is None:
        return hala_circuit_acceptance_evaluation()
    return evaluation


def hala_circuit_acceptance_evaluation_format(
    evaluation: HalaCircuitAcceptanceEvaluation | None = None,
) -> str:
    evaluation = _hala_circuit_resolve_acceptance_evaluation(evaluation)
    lines = [
        f"Passed: {'yes' if evaluation.passed else 'no'}",
        f"Metrics: {len(evaluation.metrics)}",
        f"FailingGates: {len(evaluation.failing_gate_ids)}",
        f"CaseReports: {len(evaluation.case_reports)}",
        f"Diagnostics: {len(evaluation.diagnostics)}",
    ]
    lines.extend(
        f"Metric[{metric_id}]: {float(evaluation.metrics[metric_id]):.12g}"
        for metric_id in sorted(evaluation.metrics)
    )
    lines.extend(
        "FailingGate[{index}]: {gate_id}".format(index=index, gate_id=gate_id)
        for index, gate_id in enumerate(evaluation.failing_gate_ids)
    )
    lines.extend(
        (
            "CaseReport[{index}]: {case_id} accepted={accepted} "
            "functional={functional:.12g} numerical={numerical:.12g} "
            "performance={performance:.12g} failures={failures}"
        ).format(
            index=index,
            case_id=report.case.case_id,
            accepted="yes" if report.accepted else "no",
            functional=report.functional_score,
            numerical=report.numerical_score,
            performance=report.performance_score,
            failures=report.failure_count,
        )
        for index, report in enumerate(evaluation.case_reports)
    )
    lines.extend(
        "Diagnostic[{index}]: {code} severity={severity}".format(
            index=index,
            code=record.code,
            severity=record.severity.value,
        )
        for index, record in enumerate(evaluation.diagnostics)
    )
    return "\n".join(lines) + "\n"


def hala_circuit_acceptance_evaluation_format_json(
    evaluation: HalaCircuitAcceptanceEvaluation | None = None,
    *,
    indent: int = 2,
) -> str:
    evaluation = _hala_circuit_resolve_acceptance_evaluation(evaluation)
    return json.dumps(evaluation.to_dict(), indent=indent, ensure_ascii=True) + "\n"


def hala_circuit_write_acceptance_evaluation_document(
    output_path: str | Path,
    evaluation: HalaCircuitAcceptanceEvaluation | None = None,
) -> Path:
    rendered = hala_circuit_acceptance_evaluation_format(evaluation)
    path = Path(output_path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(rendered, encoding="utf-8")
    return path


def hala_circuit_write_acceptance_evaluation_json_document(
    output_path: str | Path,
    evaluation: HalaCircuitAcceptanceEvaluation | None = None,
    *,
    indent: int = 2,
) -> Path:
    rendered = hala_circuit_acceptance_evaluation_format_json(
        evaluation,
        indent=indent,
    )
    path = Path(output_path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(rendered, encoding="utf-8")
    return path


@lru_cache(maxsize=1)
def hala_circuit_asset_inventory() -> Mapping[str, Mapping[str, Any]]:
    asset_paths = tuple(
        str(item) for item in _hala_circuit_foundation_asset().get("asset_paths", ())
    )
    inventory: Dict[str, Mapping[str, Any]] = {}
    for asset_path in asset_paths:
        resolved = _hala_circuit_resolve_asset_path(asset_path)
        exists = resolved.exists()
        inventory[asset_path] = {
            "exists": exists,
            "size_bytes": int(resolved.stat().st_size) if exists else 0,
            "sha256": (
                hashlib.sha256(resolved.read_bytes()).hexdigest()
                if exists
                else ""
            ),
        }
    return inventory


def hala_circuit_workspace_asset_inventory_entry(
    asset_path: str,
) -> Mapping[str, Any] | None:
    path = str(asset_path).strip()
    if not path:
        return None
    entry = hala_circuit_workspace_entry().asset_inventory.get(path)
    return None if entry is None else dict(entry)


def hala_circuit_workspace_asset_inventory() -> Mapping[str, Mapping[str, Any]]:
    return {
        path: dict(entry)
        for path, entry in hala_circuit_workspace_entry().asset_inventory.items()
    }


@lru_cache(maxsize=1)
def hala_circuit_workspace_entry() -> HalaCircuitFoundationWorkspaceEntry:
    foundation_packet = hala_circuit_foundation_packet()
    acceptance_evaluation = hala_circuit_acceptance_evaluation()
    workflow_reviews = hala_circuit_workflow_reviews()
    route_contracts = hala_circuit_workspace_routes()
    recorded_inventory = _hala_circuit_recorded_asset_inventory()
    live_inventory = hala_circuit_asset_inventory()
    diagnostics = list(foundation_packet.diagnostics)
    diagnostics.extend(acceptance_evaluation.diagnostics)

    if len(route_contracts) < len(foundation_packet.integration_targets):
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_WORKSPACE_ROUTE_MISSING",
                "workspace entry exposes fewer route contracts than integration targets",
                route_count=len(route_contracts),
                integration_target_count=len(foundation_packet.integration_targets),
            )
        )

    drifted_asset_paths = tuple(
        asset_path
        for asset_path, metadata in _hala_circuit_inventory_without_self(live_inventory).items()
        if recorded_inventory.get(asset_path) != metadata
    )
    missing_recorded_assets = tuple(
        asset_path
        for asset_path in _hala_circuit_inventory_without_self(live_inventory)
        if asset_path not in recorded_inventory
    )
    if drifted_asset_paths:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_ASSET_INVENTORY_DRIFT",
                "workspace-entry asset inventory has drifted away from the live foundation asset snapshot",
                drifted_asset_paths=drifted_asset_paths,
            )
        )
    if recorded_inventory and HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET not in recorded_inventory:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_ASSET_INVENTORY_SELF_SNAPSHOT_MISSING",
                "workspace-entry asset inventory should retain a recorded self snapshot even though live self-hash is not compared",
                asset_path=HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET,
            )
        )
    if missing_recorded_assets:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_ASSET_INVENTORY_ENTRY_MISSING",
                "workspace-entry asset inventory is missing one or more live foundation assets",
                missing_asset_paths=missing_recorded_assets,
            )
        )

    diagnostics.append(
        _hala_circuit_info(
            "HALA_CIRCUIT_WORKSPACE_ENTRY_READY",
            "foundation-frozen schematic workspace entry is ready for frozen bundles and public samples",
            entry_id=foundation_packet.workspace_entry_id,
            route_count=len(route_contracts),
            public_sample_count=len(hala_circuit_public_sample_packages()),
        )
    )

    return HalaCircuitFoundationWorkspaceEntry(
        entry_id=foundation_packet.workspace_entry_id,
        foundation_packet_asset=HALA_CIRCUIT_FOUNDATION_PACKET_ASSET,
        route_contracts=route_contracts,
        public_sample_packages=hala_circuit_public_sample_packages(),
        template_assets=hala_circuit_template_assets(),
        acceptance_evaluation=acceptance_evaluation,
        workflow_reviews=workflow_reviews,
        asset_inventory=recorded_inventory or live_inventory,
        integration_targets=foundation_packet.integration_targets,
        diagnostics=tuple(diagnostics),
    )


def hala_circuit_workspace_entry_id() -> str:
    return hala_circuit_workspace_entry().entry_id


def hala_circuit_workspace_entry_foundation_packet_asset() -> str:
    return hala_circuit_workspace_entry().foundation_packet_asset


def hala_circuit_workspace_entry_integration_targets() -> Tuple[str, ...]:
    return hala_circuit_workspace_entry().integration_targets


def hala_circuit_workspace_entry_integration_target(
    target: str,
) -> str | None:
    target = str(target)
    for integration_target in hala_circuit_workspace_entry_integration_targets():
        if integration_target == target:
            return integration_target
    return None


def hala_circuit_workspace_entry_route_contracts() -> Tuple[HalaCircuitWorkspaceRoute, ...]:
    return hala_circuit_workspace_entry().route_contracts


def hala_circuit_workspace_entry_route_contract(
    route_id: str,
) -> HalaCircuitWorkspaceRoute | None:
    route_id = str(route_id)
    for route_contract in hala_circuit_workspace_entry_route_contracts():
        if route_contract.route_id == route_id:
            return route_contract
    return None


def hala_circuit_workspace_entry_public_sample_packages(
) -> Tuple[HalaCircuitPublicSamplePackage, ...]:
    return hala_circuit_workspace_entry().public_sample_packages


def hala_circuit_workspace_entry_public_sample_package(
    sample_id: str,
) -> HalaCircuitPublicSamplePackage | None:
    sample_id = str(sample_id)
    for sample_package in hala_circuit_workspace_entry_public_sample_packages():
        if sample_package.sample_id == sample_id:
            return sample_package
    return None


def hala_circuit_workspace_entry_template_assets(
) -> Tuple[HalaCircuitTemplateAsset, ...]:
    return hala_circuit_workspace_entry().template_assets


def hala_circuit_workspace_entry_template_asset(
    template_id: str,
) -> HalaCircuitTemplateAsset | None:
    template_id = str(template_id)
    for template_asset in hala_circuit_workspace_entry_template_assets():
        if template_asset.template_id == template_id:
            return template_asset
    return None


def hala_circuit_workspace_entry_acceptance_evaluation(
) -> HalaCircuitAcceptanceEvaluation:
    return hala_circuit_workspace_entry().acceptance_evaluation


def hala_circuit_workspace_entry_workflow_reviews(
) -> Tuple[HalaCircuitWorkflowReview, ...]:
    return hala_circuit_workspace_entry().workflow_reviews


def hala_circuit_workspace_entry_workflow_review(
    workflow_id: str,
) -> HalaCircuitWorkflowReview | None:
    workflow_id = str(workflow_id)
    for workflow_review in hala_circuit_workspace_entry_workflow_reviews():
        if workflow_review.workflow.workflow_id == workflow_id:
            return workflow_review
    return None


def hala_circuit_workspace_entry_workflow_review_derived_output_deliverables(
    workflow_id: str,
) -> Tuple[HalaCircuitStageDeliverable, ...]:
    review = hala_circuit_workspace_entry_workflow_review(workflow_id)
    return () if review is None else review.derived_output_deliverables


def hala_circuit_workspace_entry_workflow_review_derived_output_deliverable(
    workflow_id: str,
    asset_path: str,
) -> HalaCircuitStageDeliverable | None:
    review = hala_circuit_workspace_entry_workflow_review(workflow_id)
    if review is None:
        return None
    return _hala_circuit_workflow_review_derived_output_deliverable_lookup(
        review,
        asset_path,
    )


def hala_circuit_foundation_diagnostics() -> Tuple[DiagnosticRecord, ...]:
    return hala_circuit_foundation_packet().diagnostics


def _hala_circuit_find_diagnostic(
    diagnostics: Tuple[DiagnosticRecord, ...],
    code: str,
) -> DiagnosticRecord | None:
    code = str(code)
    for diagnostic in diagnostics:
        if diagnostic.code == code:
            return diagnostic
    return None


def hala_circuit_foundation_diagnostic(code: str) -> DiagnosticRecord | None:
    return _hala_circuit_find_diagnostic(hala_circuit_foundation_diagnostics(), code)


def hala_circuit_workspace_diagnostics() -> Tuple[DiagnosticRecord, ...]:
    return hala_circuit_workspace_entry().diagnostics


def hala_circuit_workspace_diagnostic(code: str) -> DiagnosticRecord | None:
    return _hala_circuit_find_diagnostic(hala_circuit_workspace_diagnostics(), code)


@lru_cache(maxsize=1)
def hala_circuit_foundation_freeze_gate() -> HalaCircuitFoundationFreezeGate:
    packet = hala_circuit_foundation_packet()
    workspace_entry = hala_circuit_workspace_entry()
    acceptance = hala_circuit_acceptance_evaluation()
    workflow_reviews = hala_circuit_workflow_reviews()
    blocking = []

    formal_object_ids = {item.object_id for item in packet.formal_objects}
    object_semantic_ids = {item.object_id for item in packet.object_semantics}
    public_capability_ids = set(packet.public_capabilities)
    internal_capability_ids = set(packet.internal_validation_capabilities)
    public_commitments = tuple(
        item for item in packet.capability_commitments
        if item.capability_id in public_capability_ids
    )
    internal_commitments = tuple(
        item for item in packet.capability_commitments
        if item.capability_id in internal_capability_ids
    )
    reuse_owners = {item.foundation_owner for item in packet.shared_foundation_reuse_points}
    deliverable_categories = {item.category for item in packet.stage_deliverables}
    workspace_targets = set(workspace_entry.integration_targets)
    required_targets = set(_HALA_CIRCUIT_INTEGRATION_TARGETS_DEFAULT)

    if formal_object_ids != set(_HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS):
        blocking.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_FREEZE_GATE_OBJECTS_INCOMPLETE",
                "foundation freeze gate requires all four formal schematic objects",
                expected_objects=_HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS,
                actual_objects=tuple(sorted(formal_object_ids)),
            )
        )
    if formal_object_ids != object_semantic_ids:
        blocking.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_FREEZE_GATE_SEMANTIC_DRIFT",
                "formal objects and object semantics must stay one-to-one before freezing",
                formal_object_count=len(formal_object_ids),
                object_semantic_count=len(object_semantic_ids),
            )
        )
    public_integration_targets = set()
    for item in public_commitments:
        public_integration_targets.update(item.integration_targets)
    if any(
        item.commitment is not HalaCircuitCommitmentLevel.PUBLIC_MAINLINE
        or item.promotion_stage is not HalaCircuitStage.FOUNDATION_FROZEN
        or not item.integration_targets
        or not set(item.integration_targets).issubset(required_targets)
        for item in public_commitments
    ) or public_integration_targets != required_targets:
        blocking.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_FREEZE_GATE_PUBLIC_COMMITMENT_DRIFT",
                "public capabilities must be frozen-stage commitments and collectively cover all whole-machine targets",
                public_capability_count=len(public_commitments),
            )
        )
    if any(
        item.commitment is not HalaCircuitCommitmentLevel.INTERNAL_VALIDATION
        or item.integration_targets
        for item in internal_commitments
    ):
        blocking.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_FREEZE_GATE_INTERNAL_LANE_DRIFT",
                "internal validation lanes must not publish whole-machine integration targets during foundation freeze",
                internal_validation_capability_count=len(internal_commitments),
            )
        )
    if not acceptance.passed:
        blocking.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_FREEZE_GATE_ACCEPTANCE_FAILED",
                "functional, numerical, and performance gates must pass before freezing",
                failing_gate_ids=acceptance.failing_gate_ids,
            )
        )
    if any(
        _hala_circuit_find_diagnostic(
            review.diagnostics,
            "HALA_CIRCUIT_WORKFLOW_REVIEW_READY",
        )
        is None
        for review in workflow_reviews
    ):
        blocking.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_FREEZE_GATE_WORKFLOW_REVIEW_INCOMPLETE",
                "each public workflow must carry a ready review with objects, evidence, and integration routes",
                workflow_count=len(workflow_reviews),
            )
        )
    if not set(packet.runtime_alignment).issubset(reuse_owners):
        blocking.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_FREEZE_GATE_SHARED_REUSE_INCOMPLETE",
                "runtime, memory, sparse-container, and numeric-core alignments must have explicit reuse points",
                missing_foundation_owners=tuple(sorted(set(packet.runtime_alignment) - reuse_owners)),
            )
        )
    required_deliverable_categories = set(_HALA_CIRCUIT_REQUIRED_STAGE_DELIVERABLE_CATEGORIES)
    if not required_deliverable_categories <= deliverable_categories:
        blocking.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_FREEZE_GATE_DELIVERABLE_COVERAGE_INCOMPLETE",
                "foundation freeze deliverables must cover function, performance, diagnostics, docs, templates, and public samples",
                missing_categories=tuple(
                    sorted(required_deliverable_categories - deliverable_categories)
                ),
            )
        )
    if workspace_targets != required_targets:
        blocking.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_FREEZE_GATE_INTEGRATION_TARGET_DRIFT",
                "workspace entry must expose desktop, scheduler, and project integration targets together",
                actual_targets=tuple(sorted(workspace_targets)),
            )
        )

    passed = not blocking
    diagnostics = tuple(blocking)
    diagnostics += (
        _hala_circuit_info(
            "HALA_CIRCUIT_FOUNDATION_FREEZE_GATE_READY"
            if passed else "HALA_CIRCUIT_FOUNDATION_FREEZE_GATE_BLOCKED",
            "foundation freeze gate evaluated schematic objects, public/internal lanes, shared reuse points, acceptance, and whole-machine entries",
            blocking_diagnostic_count=len(blocking),
            acceptance_case_count=len(acceptance.case_reports),
            workflow_review_count=len(workflow_reviews),
        ),
    )

    return HalaCircuitFoundationFreezeGate(
        gate_id="foundation_freeze_gate",
        stage=packet.stage,
        passed=passed,
        public_capability_count=len(packet.public_capabilities),
        internal_validation_capability_count=len(packet.internal_validation_capabilities),
        formal_object_count=len(packet.formal_objects),
        workflow_count=len(packet.workflows),
        acceptance_case_count=len(packet.acceptance_cases),
        shared_reuse_point_count=len(packet.shared_foundation_reuse_points),
        integration_target_count=len(workspace_entry.integration_targets),
        blocking_diagnostics=tuple(blocking),
        diagnostics=diagnostics,
    )


def hala_circuit_foundation_freeze_gate_diagnostics() -> Tuple[DiagnosticRecord, ...]:
    return hala_circuit_foundation_freeze_gate().diagnostics


def hala_circuit_foundation_freeze_gate_diagnostic(
    code: str,
) -> DiagnosticRecord | None:
    return _hala_circuit_find_diagnostic(
        hala_circuit_foundation_freeze_gate_diagnostics(),
        code,
    )


@lru_cache(maxsize=1)
def hala_circuit_foundation_packet() -> HalaCircuitFoundationPacket:
    asset = _hala_circuit_foundation_asset()
    diagnostics = []
    formal_objects = hala_circuit_formal_objects()
    object_semantics = hala_circuit_object_semantics()
    parameter_semantics = hala_circuit_parameter_semantics()
    formal_asset_packs = hala_circuit_formal_asset_packs()
    workflows = hala_circuit_workflow_contracts()
    result_interpretation_rules = hala_circuit_result_interpretation_rules()
    template_assets = hala_circuit_template_assets()
    public_sample_packages = hala_circuit_public_sample_packages()
    route_contracts = hala_circuit_workspace_routes()
    stage_deliverables = hala_circuit_stage_deliverables()
    capability_commitments = hala_circuit_capability_commitments()
    shared_foundation_reuse_points = hala_circuit_shared_foundation_reuse_points()
    workspace_entry_id = str(
        asset.get("workspace_entry_id", HALA_CIRCUIT_WORKSPACE_ENTRY_ID)
    )
    workspace_entry_asset = str(
        asset.get("workspace_entry_asset", HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET)
    )
    asset_paths = tuple(
        str(item)
        for item in asset.get("asset_paths", (HALA_CIRCUIT_FOUNDATION_PACKET_ASSET,))
    )
    stored_public_samples = tuple(asset.get("public_sample_packages", ()))
    stored_route_contracts = tuple(asset.get("route_contracts", ()))
    legacy_route_contracts = tuple(asset.get("workspace_entry_routes", ()))
    workflow_ids = {workflow.workflow_id for workflow in workflows}
    current_stage = _hala_circuit_stage(
        str(asset.get("stage", HalaCircuitStage.FOUNDATION_FROZEN.value))
    )
    package_ids = tuple(sorted({pack.pack_id for pack in formal_asset_packs}))
    logical_asset_refs = tuple(
        sorted(
            set(_HALA_CIRCUIT_ALLOWED_LOGICAL_ASSET_REFS)
            | {item.asset_path for item in formal_objects}
        )
    )
    diagnostics.append(
        _hala_circuit_info(
            "HALA_CIRCUIT_FOUNDATION_FROZEN",
            "schematic modeling freezes formal objects, workflow contracts, acceptance cases, and integration targets",
            formal_objects=len(formal_objects),
            acceptance_cases=len(hala_circuit_acceptance_cases()),
        )
    )

    for case in hala_circuit_acceptance_cases():
        bundle = hala_circuit_load_builtin_bundle(case.bundle_name)
        case_diagnostics = hala_circuit_validate_frozen_bundle(bundle)
        if case_diagnostics:
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_ACCEPTANCE_CASE_DIAGNOSTICS",
                    "builtin acceptance case carries frozen-bundle diagnostics that must stay under review",
                    case_id=case.case_id,
                    diagnostic_count=len(case_diagnostics),
                )
            )

    if not _hala_circuit_resolve_asset_path(workspace_entry_asset).exists():
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET_MISSING",
                "workspace entry asset is required during the foundation-frozen stage",
                asset_path=workspace_entry_asset,
            )
        )
    if not asset_paths:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_ASSET_PATHS_MISSING",
                "foundation packet should publish the asset paths reused by frozen workflows",
            )
        )
    if legacy_route_contracts and not stored_route_contracts:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_ROUTE_CONTRACT_ALIAS_IN_USE",
                "foundation packet still relies on the legacy workspace_entry_routes field instead of the formal route_contracts field",
                legacy_route_count=len(legacy_route_contracts),
            )
        )
    if stored_public_samples and _hala_circuit_canonical_json(stored_public_samples) != _hala_circuit_canonical_json(
        _hala_circuit_plain_value(public_sample_packages)
    ):
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_PUBLIC_SAMPLE_PACKAGE_DRIFT",
                "stored public-sample package metadata has drifted away from the frozen acceptance-case projection",
                stored_sample_count=len(stored_public_samples),
                generated_sample_count=len(public_sample_packages),
            )
        )
    if stored_route_contracts and _hala_circuit_canonical_json(stored_route_contracts) != _hala_circuit_canonical_json(
        _hala_circuit_plain_value(route_contracts)
    ):
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_ROUTE_CONTRACT_DRIFT",
                "stored route-contract metadata has drifted away from the frozen workspace route projection",
                stored_route_count=len(stored_route_contracts),
                generated_route_count=len(route_contracts),
            )
        )
    formal_object_ids = {item.object_id for item in formal_objects}
    object_semantic_ids = {item.object_id for item in object_semantics}
    if formal_object_ids != object_semantic_ids:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_OBJECT_SEMANTIC_MISMATCH",
                "formal objects and formal object semantics must stay in one-to-one alignment during the foundation-frozen stage",
                formal_object_count=len(formal_object_ids),
                object_semantic_count=len(object_semantic_ids),
            )
        )
    for workflow in workflows:
        invalid_derived_outputs = _hala_circuit_invalid_references(
            workflow.derived_outputs,
            workflow_ids=tuple(sorted(workflow_ids)),
            package_ids=package_ids,
            logical_asset_refs=logical_asset_refs,
        )
        if invalid_derived_outputs:
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_WORKFLOW_DERIVED_OUTPUT_INVALID",
                    "workflow derived outputs must resolve to explicit logical assets or frozen package paths",
                    workflow_id=workflow.workflow_id,
                    derived_outputs=invalid_derived_outputs,
                )
            )
    if not parameter_semantics:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_PARAMETER_SEMANTICS_MISSING",
                "foundation packet should freeze parameter semantics before expanding workflow scope",
            )
        )
    if not result_interpretation_rules:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_RESULT_RULES_MISSING",
                "foundation packet should freeze public result interpretation rules before promotion",
            )
        )
    if not formal_asset_packs:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_FORMAL_ASSET_PACKS_MISSING",
                "foundation packet should freeze formal asset packs before whole-machine routes are treated as stable",
            )
        )
    else:
        missing_pack_ids = tuple(
            sorted(set(_HALA_CIRCUIT_REQUIRED_FORMAL_ASSET_PACK_IDS) - set(package_ids))
        )
        if missing_pack_ids:
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_FORMAL_ASSET_PACK_REQUIRED_MISSING",
                    "foundation packet must freeze the result, cache, and regression sample packs together",
                    pack_ids=missing_pack_ids,
                )
            )
    for pack in formal_asset_packs:
        invalid_pack_asset_path = _hala_circuit_invalid_references(
            (pack.asset_path,),
            workflow_ids=tuple(sorted(workflow_ids)),
            package_ids=package_ids,
            logical_asset_refs=logical_asset_refs,
        )
        if invalid_pack_asset_path:
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_FORMAL_ASSET_PACK_PATH_INVALID",
                    "formal asset pack asset_path must be an existing file asset or a declared package/workflow identifier",
                    pack_id=pack.pack_id,
                    asset_path=pack.asset_path,
                )
            )
        invalid_contained_assets = _hala_circuit_invalid_references(
            pack.contained_assets,
            workflow_ids=tuple(sorted(workflow_ids)),
            package_ids=package_ids,
            logical_asset_refs=logical_asset_refs,
        )
        if invalid_contained_assets:
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_FORMAL_ASSET_PACK_CONTENT_INVALID",
                    "formal asset pack contained_assets must resolve to existing assets or explicit logical identifiers",
                    pack_id=pack.pack_id,
                    invalid_assets=invalid_contained_assets,
                )
            )
        if (
            pack.commitment is HalaCircuitCommitmentLevel.PUBLIC_MAINLINE
            and pack.pack_id in _HALA_CIRCUIT_REQUIRED_CARRIER_PACKS
            and not _hala_circuit_pack_carries_formal_objects(pack)
        ):
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_FORMAL_ASSET_PACK_CARRIER_GAP",
                    "public formal asset packs must carry all four frozen objects together",
                    pack_id=pack.pack_id,
                    carrier_objects=_hala_circuit_pack_carrier_objects(pack),
                )
            )
        if (
            pack.commitment is HalaCircuitCommitmentLevel.PUBLIC_MAINLINE
            and pack.pack_id in _HALA_CIRCUIT_REQUIRED_CARRIER_PACKS
            and pack.carrier_objects
        ):
            contained_object_ids = tuple(
                sorted(
                    {
                        str(asset).rsplit("/", 1)[-1]
                        for asset in pack.contained_assets
                        if str(asset).rsplit("/", 1)[-1] in _HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS
                    }
                )
            )
            declared_object_ids = tuple(sorted(set(pack.carrier_objects)))
            if declared_object_ids != contained_object_ids:
                diagnostics.append(
                    _hala_circuit_warning(
                        "HALA_CIRCUIT_FORMAL_ASSET_PACK_DECLARATION_DRIFT",
                        "public formal asset pack declarations must match the formal objects actually listed in contained assets",
                        pack_id=pack.pack_id,
                        declared_carrier_objects=declared_object_ids,
                        contained_formal_objects=contained_object_ids,
                    )
                )
    if not stage_deliverables:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_STAGE_DELIVERABLES_MISSING",
                "foundation packet should freeze stage deliverables before publication",
            )
        )
    else:
        present_categories = {item.category for item in stage_deliverables}
        missing_categories = tuple(
            sorted(
                set(_HALA_CIRCUIT_REQUIRED_STAGE_DELIVERABLE_CATEGORIES)
                - present_categories
            )
        )
        if missing_categories:
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_STAGE_DELIVERABLE_CATEGORY_MISSING",
                    "foundation packet must expose the minimum frozen deliverable categories",
                    categories=missing_categories,
                )
            )
    for deliverable in stage_deliverables:
        if deliverable.stage is not current_stage:
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_STAGE_DELIVERABLE_STAGE_MISMATCH",
                    "stage deliverables must stay frozen at the current foundation stage",
                    deliverable_id=deliverable.deliverable_id,
                    deliverable_stage=deliverable.stage.value,
                    packet_stage=current_stage.value,
                )
            )
        invalid_deliverable_asset_path = _hala_circuit_invalid_references(
            (deliverable.asset_path,),
            workflow_ids=tuple(sorted(workflow_ids)),
            package_ids=package_ids,
            logical_asset_refs=logical_asset_refs,
        )
        if invalid_deliverable_asset_path:
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_STAGE_DELIVERABLE_PATH_INVALID",
                    "stage deliverable asset_path must resolve to an existing asset or explicit logical identifier",
                    deliverable_id=deliverable.deliverable_id,
                    asset_path=deliverable.asset_path,
                )
            )
    for route in route_contracts:
        if not _hala_circuit_route_carries_formal_objects(route):
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_ROUTE_CARRIER_GAP",
                    "whole-machine routes must require all four frozen objects together",
                    route_id=route.route_id,
                    required_objects=route.required_objects,
                )
            )
    public_workflow_ids = {
        workflow.workflow_id
        for workflow in workflows
        if workflow.commitment is HalaCircuitCommitmentLevel.PUBLIC_MAINLINE
    }
    public_capability_ids = hala_circuit_public_capability_ids()
    internal_capability_ids = hala_circuit_internal_validation_capability_ids()
    if internal_capability_ids:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_INTERNAL_LANES_NOT_PUBLIC",
                "LTspice, PSpice, Simscape, and hardware promotion tracks remain internal-validation lanes during the foundation-frozen stage",
                internal_validation_capabilities=len(internal_capability_ids),
            )
        )
    expected_capability_ids = set(public_capability_ids) | set(internal_capability_ids)
    commitment_ids = {item.capability_id for item in capability_commitments}
    missing_capability_ids = tuple(sorted(expected_capability_ids - commitment_ids))
    extra_capability_ids = tuple(sorted(commitment_ids - expected_capability_ids))
    if missing_capability_ids:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_CAPABILITY_COMMITMENT_MISSING",
                "foundation packet should formalize every public and internal capability as a capability commitment",
                capability_ids=missing_capability_ids,
            )
        )
    if extra_capability_ids:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_CAPABILITY_COMMITMENT_UNKNOWN",
                "capability commitments reference capability identifiers not published by the foundation packet",
                capability_ids=extra_capability_ids,
            )
        )
    for commitment in capability_commitments:
        if commitment.current_stage is not current_stage:
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_CAPABILITY_STAGE_MISMATCH",
                    "capability commitment current stage must match the foundation packet stage during freeze",
                    capability_id=commitment.capability_id,
                    commitment_stage=commitment.current_stage.value,
                    packet_stage=current_stage.value,
                )
            )
        if commitment.capability_id in public_capability_ids:
            if commitment.commitment is not HalaCircuitCommitmentLevel.PUBLIC_MAINLINE:
                diagnostics.append(
                    _hala_circuit_warning(
                        "HALA_CIRCUIT_PUBLIC_CAPABILITY_NOT_PUBLIC",
                        "public capability must carry a public-mainline commitment",
                        capability_id=commitment.capability_id,
                    )
                )
            if commitment.promotion_stage is not current_stage:
                diagnostics.append(
                    _hala_circuit_warning(
                        "HALA_CIRCUIT_PUBLIC_CAPABILITY_PROMOTION_DRIFT",
                        "public capability should already be promoted at the current foundation stage",
                        capability_id=commitment.capability_id,
                        promotion_stage=commitment.promotion_stage.value,
                        packet_stage=current_stage.value,
                    )
                )
        elif commitment.capability_id in internal_capability_ids:
            if commitment.commitment is not HalaCircuitCommitmentLevel.INTERNAL_VALIDATION:
                diagnostics.append(
                    _hala_circuit_warning(
                        "HALA_CIRCUIT_INTERNAL_CAPABILITY_NOT_INTERNAL",
                        "internal-validation capability must remain internal during the foundation-frozen stage",
                        capability_id=commitment.capability_id,
                    )
                )
            if _hala_circuit_stage_rank(commitment.promotion_stage) <= _hala_circuit_stage_rank(current_stage):
                diagnostics.append(
                    _hala_circuit_warning(
                        "HALA_CIRCUIT_INTERNAL_CAPABILITY_PROMOTION_EARLY",
                        "internal-validation capability should not promote at or before the current freeze stage",
                        capability_id=commitment.capability_id,
                        promotion_stage=commitment.promotion_stage.value,
                        packet_stage=current_stage.value,
                    )
                )
        unknown_workflow_ids = tuple(
            workflow_id
            for workflow_id in commitment.related_workflows
            if workflow_id not in workflow_ids
        )
        if unknown_workflow_ids:
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_CAPABILITY_WORKFLOW_UNKNOWN",
                    "capability commitment references an unknown workflow",
                    capability_id=commitment.capability_id,
                    workflow_ids=unknown_workflow_ids,
                )
            )
        if not commitment.acceptance_evidence:
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_CAPABILITY_EVIDENCE_MISSING",
                    "capability commitment must name the evidence assets used during freeze-stage review",
                    capability_id=commitment.capability_id,
                )
            )
        invalid_acceptance_evidence = _hala_circuit_invalid_references(
            commitment.acceptance_evidence,
            workflow_ids=tuple(sorted(workflow_ids)),
            package_ids=package_ids,
            logical_asset_refs=logical_asset_refs,
        )
        if invalid_acceptance_evidence:
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_CAPABILITY_EVIDENCE_INVALID",
                    "capability commitment acceptance_evidence must resolve to existing assets or explicit logical identifiers",
                    capability_id=commitment.capability_id,
                    invalid_acceptance_evidence=invalid_acceptance_evidence,
                )
            )
        if (
            commitment.commitment is HalaCircuitCommitmentLevel.PUBLIC_MAINLINE
            and not commitment.integration_targets
        ):
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_PUBLIC_CAPABILITY_TARGETS_MISSING",
                    "public capability commitment should name whole-machine integration targets",
                    capability_id=commitment.capability_id,
                )
            )
    served_workflow_ids = {
        sample.workflow_id for sample in public_sample_packages
    }
    served_workflow_ids.update(
        template.workflow_id
        for template in template_assets
        if template.commitment is HalaCircuitCommitmentLevel.PUBLIC_MAINLINE
    )
    missing_public_workflow_ids = tuple(
        workflow_id
        for workflow_id in sorted(public_workflow_ids)
        if workflow_id not in served_workflow_ids
    )
    if missing_public_workflow_ids:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_PUBLIC_WORKFLOW_UNSERVED",
                "each public workflow must be served by a public sample package or public template asset during foundation freeze",
                workflow_ids=missing_public_workflow_ids,
            )
        )
    public_acceptance_workflow_ids = {
        case.workflow_id for case in hala_circuit_acceptance_cases()
    }
    missing_public_acceptance_workflow_ids = tuple(
        workflow_id
        for workflow_id in sorted(public_workflow_ids)
        if workflow_id not in public_acceptance_workflow_ids
    )
    if missing_public_acceptance_workflow_ids:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_PUBLIC_WORKFLOW_ACCEPTANCE_UNSERVED",
                "each public workflow must have a frozen acceptance case and public sample bundle during foundation freeze",
                workflow_ids=missing_public_acceptance_workflow_ids,
            )
        )
    shared_foundation_alignment = {
        str(key): str(value)
        for key, value in asset.get("shared_foundation_alignment", {}).items()
    }
    reference_alignment = {
        str(key): str(value)
        for key, value in asset.get("reference_alignment", {}).items()
    }
    external_bridge_policy = {
        str(key): str(value)
        for key, value in asset.get("external_bridge_policy", {}).items()
    }
    hardware_evaluation_lanes = tuple(
        str(item) for item in asset.get("hardware_evaluation_lanes", ())
    )
    if not shared_foundation_alignment:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_SHARED_FOUNDATION_ALIGNMENT_MISSING",
                "foundation packet should publish structured alignment back to shared runtime, memory, and sparse foundations",
            )
        )
    alignment_keys = set(shared_foundation_alignment.keys())
    reuse_alignment_keys = {item.alignment_key for item in shared_foundation_reuse_points}
    missing_reuse_keys = tuple(sorted(alignment_keys - reuse_alignment_keys))
    if missing_reuse_keys:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_REUSE_POINT_MISSING",
                "shared-foundation alignment entries should have formal reuse points during foundation freeze",
                alignment_keys=missing_reuse_keys,
            )
        )
    for reuse_point in shared_foundation_reuse_points:
        if reuse_point.alignment_key not in alignment_keys:
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_REUSE_POINT_ALIGNMENT_UNKNOWN",
                    "shared-foundation reuse point references an unknown alignment key",
                    reuse_id=reuse_point.reuse_id,
                    alignment_key=reuse_point.alignment_key,
                )
            )
        unknown_workflow_ids = tuple(
            workflow_id
            for workflow_id in reuse_point.consuming_workflows
            if workflow_id not in workflow_ids
        )
        if unknown_workflow_ids:
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_REUSE_POINT_WORKFLOW_UNKNOWN",
                    "shared-foundation reuse point references an unknown workflow",
                    reuse_id=reuse_point.reuse_id,
                    workflow_ids=unknown_workflow_ids,
                )
            )
        if not reuse_point.written_back_to.strip():
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_REUSE_POINT_WRITEBACK_MISSING",
                    "shared-foundation reuse point must record where common assets are written back",
                    reuse_id=reuse_point.reuse_id,
                )
            )
        if not reuse_point.reusable_artifacts:
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_REUSE_POINT_ARTIFACTS_MISSING",
                    "shared-foundation reuse point should enumerate reusable artifacts recovered from schematic modeling",
                    reuse_id=reuse_point.reuse_id,
                )
            )
    if not reference_alignment:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_REFERENCE_ALIGNMENT_MISSING",
                "foundation packet should state how LTspice, PSpice, and Simscape are constrained to reference-only roles",
            )
        )
    bridge_exit_stage = str(external_bridge_policy.get("replacement_phase", ""))
    for template in template_assets:
        template_payload = hala_circuit_asset(template.template_id)
        template_stage = str(template_payload.get("stage", ""))
        template_workflow_id = str(template_payload.get("workflow_id", ""))
        template_required_objects = tuple(
            str(name) for name in template_payload.get("required_objects", ())
        )
        if template.commitment is HalaCircuitCommitmentLevel.PUBLIC_MAINLINE:
            if template_stage != current_stage.value:
                diagnostics.append(
                    _hala_circuit_warning(
                        "HALA_CIRCUIT_TEMPLATE_STAGE_MISMATCH",
                        "public template asset must declare the current freeze stage",
                        template_id=template.template_id,
                        template_stage=template_stage,
                        packet_stage=current_stage.value,
                    )
                )
            if template_workflow_id != template.workflow_id:
                diagnostics.append(
                    _hala_circuit_warning(
                        "HALA_CIRCUIT_TEMPLATE_WORKFLOW_MISMATCH",
                        "template metadata and template asset must name the same workflow",
                        template_id=template.template_id,
                        metadata_workflow_id=template.workflow_id,
                        asset_workflow_id=template_workflow_id,
                    )
                )
            if not set(_HALA_CIRCUIT_REQUIRED_FORMAL_OBJECTS).issubset(template_required_objects):
                diagnostics.append(
                    _hala_circuit_warning(
                        "HALA_CIRCUIT_TEMPLATE_OBJECT_GAP",
                        "public template assets must require all four frozen objects together",
                        template_id=template.template_id,
                        required_objects=template_required_objects,
                    )
                )
        bridge_policy = template_payload.get("bridge_policy")
        if (
            isinstance(bridge_policy, dict)
            and bridge_policy.get("external_bridge_allowed")
            and bridge_exit_stage
            and str(bridge_policy.get("default_exit_stage", "")) != bridge_exit_stage
        ):
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_TEMPLATE_BRIDGE_EXIT_STAGE_MISMATCH",
                    "template bridge policy must align with the foundation packet bridge exit stage",
                    template_id=template.template_id,
                    template_exit_stage=str(bridge_policy.get("default_exit_stage", "")),
                    packet_exit_stage=bridge_exit_stage,
                )
            )
    for rule in result_interpretation_rules:
        if rule.object_id not in formal_object_ids:
            diagnostics.append(
                _hala_circuit_warning(
                    "HALA_CIRCUIT_RESULT_RULE_OBJECT_UNKNOWN",
                    "result interpretation rule targets an unknown formal object",
                    rule_id=rule.rule_id,
                    object_id=rule.object_id,
                )
            )

    return HalaCircuitFoundationPacket(
        packet=str(asset.get("packet", HALA_CIRCUIT_FOUNDATION_PACKET)),
        stage=_hala_circuit_stage(
            str(asset.get("stage", HalaCircuitStage.FOUNDATION_FROZEN.value))
        ),
        version_tag=str(asset.get("version_tag", HALA_CIRCUIT_OBJECT_VERSION_TAG)),
        public_capabilities=public_capability_ids,
        internal_validation_capabilities=internal_capability_ids,
        capability_commitments=capability_commitments,
        formal_objects=formal_objects,
        object_semantics=object_semantics,
        parameter_semantics=parameter_semantics,
        formal_asset_packs=formal_asset_packs,
        workflows=workflows,
        result_interpretation_rules=result_interpretation_rules,
        acceptance_gates=hala_circuit_acceptance_gates(),
        acceptance_cases=hala_circuit_acceptance_cases(),
        template_assets=template_assets,
        public_sample_packages=public_sample_packages,
        route_contracts=route_contracts,
        stage_deliverables=stage_deliverables,
        external_bridges=hala_circuit_external_bridges(),
        runtime_alignment=tuple(str(item) for item in asset.get("runtime_alignment", ())),
        integration_targets=tuple(str(item) for item in asset.get("integration_targets", ())),
        reference_profiles=tuple(str(item) for item in asset.get("reference_profiles", ())),
        shared_foundation_alignment=shared_foundation_alignment,
        shared_foundation_reuse_points=shared_foundation_reuse_points,
        reference_alignment=reference_alignment,
        external_bridge_policy=external_bridge_policy,
        hardware_evaluation_lanes=hardware_evaluation_lanes,
        workspace_entry_id=workspace_entry_id,
        workspace_entry_asset=workspace_entry_asset,
        asset_paths=asset_paths,
        diagnostics=tuple(diagnostics),
    )


@lru_cache(maxsize=1)
def hala_circuit_foundation_manifest() -> Mapping[str, Any]:
    foundation_packet = hala_circuit_foundation_packet()
    workspace_entry = hala_circuit_workspace_entry()
    manifest = dict(_hala_circuit_foundation_asset())
    manifest.update(
        {
            "foundation_packet": foundation_packet.to_dict(),
            "workspace_entry": workspace_entry.to_dict(),
            "public_sample_packages": _hala_circuit_plain_value(
                foundation_packet.public_sample_packages
            ),
            "route_contracts": _hala_circuit_plain_value(foundation_packet.route_contracts),
            "workflow_reviews": _hala_circuit_plain_value(
                workspace_entry.workflow_reviews
            ),
        }
    )
    return manifest


def hala_circuit_foundation_asset_documents() -> Mapping[str, Any]:
    foundation_packet = hala_circuit_foundation_packet().to_dict()
    workspace_entry = hala_circuit_workspace_entry().to_dict()

    documents: Dict[str, Any] = {}
    for name in hala_circuit_asset_names():
        asset_path = _hala_circuit_relative_asset_path(hala_circuit_asset_path(name))
        if asset_path == HALA_CIRCUIT_FOUNDATION_PACKET_ASSET:
            documents[asset_path] = foundation_packet
        elif asset_path == HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET:
            documents[asset_path] = workspace_entry
        else:
            documents[asset_path] = hala_circuit_asset(name)
    workspace_entry["asset_inventory"] = _hala_circuit_document_asset_inventory(documents)
    workspace_entry["diagnostics"] = [
        diagnostic
        for diagnostic in workspace_entry.get("diagnostics", ())
        if str(diagnostic.get("code", ""))
        not in {
            "HALA_CIRCUIT_ASSET_INVENTORY_DRIFT",
            "HALA_CIRCUIT_ASSET_INVENTORY_ENTRY_MISSING",
            "HALA_CIRCUIT_ASSET_INVENTORY_SELF_SNAPSHOT_MISSING",
        }
    ]
    return documents


def hala_circuit_foundation_asset_document(asset_path: str) -> Mapping[str, Any] | None:
    path = str(asset_path).strip()
    if not path:
        return None
    document = hala_circuit_foundation_asset_documents().get(path)
    return None if document is None else _hala_circuit_plain_value(document)


def hala_circuit_foundation_asset_document_read(
    asset_path: str,
    root: str | Path | None = None,
) -> str:
    path = str(asset_path).strip()
    if not path or path not in hala_circuit_foundation_asset_documents():
        raise KeyError(f"unknown circuit foundation asset document: {asset_path}")
    root_path = Path(root) if root is not None else _hala_circuit_project_root()
    return (root_path / path).read_text(encoding="utf-8")


def hala_circuit_foundation_asset_status(
    asset_path: str,
    root: str | Path | None = None,
) -> HalaCircuitAssetStatus | None:
    path = str(asset_path).strip()
    if not path:
        return None
    for status in hala_circuit_verify_foundation_assets(root=root).asset_statuses:
        if status.asset_path == path:
            return status
    return None


def hala_circuit_verify_foundation_assets(
    root: str | Path | None = None,
) -> HalaCircuitAssetSyncReport:
    root_path = Path(root) if root is not None else _hala_circuit_project_root()
    expected_documents = hala_circuit_foundation_asset_documents()
    asset_statuses = []
    diagnostics = []
    missing_assets = []
    drifted_assets = []

    for asset_path, expected_document in expected_documents.items():
        resolved_path = root_path / asset_path
        exists = resolved_path.exists()
        drift_fields = []
        in_sync = False

        if not exists:
            missing_assets.append(asset_path)
        else:
            try:
                on_disk_document = json.loads(resolved_path.read_text(encoding="utf-8"))
            except json.JSONDecodeError:
                drift_fields.append("json_invalid")
            else:
                if asset_path == HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET:
                    expected_payload = dict(expected_document)
                    on_disk_payload = dict(on_disk_document)
                    expected_payload["asset_inventory"] = _hala_circuit_inventory_without_self(
                        _hala_circuit_normalize_asset_inventory(
                            expected_payload.get("asset_inventory", {})
                        )
                    )
                    on_disk_payload["asset_inventory"] = _hala_circuit_inventory_without_self(
                        _hala_circuit_normalize_asset_inventory(
                            on_disk_payload.get("asset_inventory", {})
                        )
                    )
                    if _hala_circuit_canonical_json(expected_payload) != _hala_circuit_canonical_json(
                        on_disk_payload
                    ):
                        drift_fields.append("document")
                elif _hala_circuit_canonical_json(expected_document) != _hala_circuit_canonical_json(
                    on_disk_document
                ):
                    drift_fields.append("document")

            if not drift_fields:
                in_sync = True

        if not in_sync:
            drifted_assets.append(asset_path)

        asset_statuses.append(
            HalaCircuitAssetStatus(
                asset_path=asset_path,
                resolved_path=str(resolved_path),
                exists=exists,
                in_sync=in_sync,
                drift_fields=tuple(drift_fields),
            )
        )

    if missing_assets:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_RESOURCE_ASSETS_MISSING",
                "one or more frozen schematic-modeling assets are missing from the foundation asset set",
                missing_asset_paths=tuple(missing_assets),
            )
        )
    if drifted_assets:
        diagnostics.append(
            _hala_circuit_warning(
                "HALA_CIRCUIT_RESOURCE_ASSET_DRIFT",
                "one or more frozen schematic-modeling assets have drifted away from the generated foundation contract",
                drifted_asset_paths=tuple(drifted_assets),
            )
        )
    if not diagnostics:
        diagnostics.append(
            _hala_circuit_info(
                "HALA_CIRCUIT_RESOURCE_ASSETS_IN_SYNC",
                "all frozen schematic-modeling assets match the generated foundation contract",
                checked_assets=len(asset_statuses),
                root_path=str(root_path),
            )
        )

    return HalaCircuitAssetSyncReport(
        root_path=str(root_path),
        checked_assets=len(asset_statuses),
        in_sync=not missing_assets and not drifted_assets,
        missing_assets=tuple(missing_assets),
        drifted_assets=tuple(drifted_assets),
        asset_statuses=tuple(asset_statuses),
        diagnostics=tuple(diagnostics),
    )


def hala_circuit_foundation_asset_sync_report_format(
    report: HalaCircuitAssetSyncReport | None = None,
    *,
    root: str | Path | None = None,
) -> str:
    if report is None:
        report = hala_circuit_verify_foundation_assets(root=root)

    lines = [
        f"RootPath: {report.root_path}",
        f"CheckedAssets: {report.checked_assets}",
        f"InSync: {'yes' if report.in_sync else 'no'}",
        f"MissingAssets: {len(report.missing_assets)}",
        f"DriftedAssets: {len(report.drifted_assets)}",
        f"Diagnostics: {len(report.diagnostics)}",
    ]
    lines.extend(
        f"Missing[{index}]: {asset_path}"
        for index, asset_path in enumerate(report.missing_assets)
    )
    lines.extend(
        f"Drifted[{index}]: {asset_path}"
        for index, asset_path in enumerate(report.drifted_assets)
    )
    lines.extend(
        "AssetStatus[{index}]: {asset_path} exists={exists} in_sync={in_sync} drift={drift}".format(
            index=index,
            asset_path=status.asset_path,
            exists="yes" if status.exists else "no",
            in_sync="yes" if status.in_sync else "no",
            drift=",".join(status.drift_fields) if status.drift_fields else "-",
        )
        for index, status in enumerate(report.asset_statuses)
    )
    return "\n".join(lines) + "\n"


def hala_circuit_foundation_asset_sync_report_format_json(
    report: HalaCircuitAssetSyncReport | None = None,
    *,
    root: str | Path | None = None,
    indent: int = 2,
) -> str:
    if report is None:
        report = hala_circuit_verify_foundation_assets(root=root)
    return json.dumps(report.to_dict(), indent=indent, ensure_ascii=True) + "\n"


def hala_circuit_write_foundation_asset_sync_report_document(
    output_path: str | Path,
    report: HalaCircuitAssetSyncReport | None = None,
    *,
    root: str | Path | None = None,
) -> Path:
    rendered = hala_circuit_foundation_asset_sync_report_format(report, root=root)
    path = Path(output_path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(rendered, encoding="utf-8")
    return path


def hala_circuit_write_foundation_asset_sync_report_json_document(
    output_path: str | Path,
    report: HalaCircuitAssetSyncReport | None = None,
    *,
    root: str | Path | None = None,
    indent: int = 2,
) -> Path:
    rendered = hala_circuit_foundation_asset_sync_report_format_json(
        report,
        root=root,
        indent=indent,
    )
    path = Path(output_path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(rendered, encoding="utf-8")
    return path


def hala_circuit_write_foundation_assets(
    root: str | Path | None = None,
    *,
    indent: int = 2,
) -> Tuple[Path, ...]:
    root_path = Path(root) if root is not None else _hala_circuit_project_root()
    return tuple(
        hala_circuit_write_foundation_asset_document(
            asset_path,
            root=root_path,
            indent=indent,
        )
        for asset_path in hala_circuit_foundation_asset_documents()
    )


def hala_circuit_write_foundation_asset_document(
    asset_path: str,
    root: str | Path | None = None,
    *,
    indent: int = 2,
) -> Path:
    path = str(asset_path).strip()
    document = hala_circuit_foundation_asset_document(path)
    if document is None:
        raise KeyError(f"unknown circuit foundation asset document: {asset_path}")

    root_path = Path(root) if root is not None else _hala_circuit_project_root()
    target = root_path / path
    target.parent.mkdir(parents=True, exist_ok=True)
    with target.open("w", encoding="utf-8", newline="\n") as handle:
        handle.write(json.dumps(document, indent=indent, ensure_ascii=True) + "\n")
    return target


__all__ = [
    "HALA_CIRCUIT_FOUNDATION_PACKET",
    "HALA_CIRCUIT_FOUNDATION_PACKET_ASSET",
    "HALA_CIRCUIT_OBJECT_SCHEMA_VERSION",
    "HALA_CIRCUIT_OBJECT_VERSION_TAG",
    "HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET",
    "HALA_CIRCUIT_WORKSPACE_ENTRY_ID",
    "HalaCircuitAcceptanceCase",
    "HalaCircuitAcceptanceCaseReport",
    "HalaCircuitAcceptanceEvaluation",
    "HalaCircuitAcceptanceGateDefinition",
    "HalaCircuitAssetStatus",
    "HalaCircuitAssetSyncReport",
    "HalaCircuitCapabilityCommitment",
    "HalaCircuitCommitmentLevel",
    "HalaCircuitExternalBridge",
    "HalaCircuitExternalReferenceExitPlan",
    "HalaCircuitFormalAssetPack",
    "HalaCircuitFoundationFreezeGate",
    "HalaCircuitFormalObject",
    "HalaCircuitFormalObjectSemantic",
    "HalaCircuitFoundationPacket",
    "HalaCircuitFoundationWorkspaceEntry",
    "HalaCircuitGateDimension",
    "HalaCircuitHardwarePromotionBaseline",
    "HalaCircuitHardwarePromotionEvaluation",
    "HalaCircuitHardwarePromotionLane",
    "HalaCircuitParameterSemantic",
    "HalaCircuitPublicSamplePackage",
    "HalaCircuitResultInterpretationRule",
    "HalaCircuitSharedFoundationReusePoint",
    "HalaCircuitStage",
    "HalaCircuitStageDeliverable",
    "HalaCircuitTemplateAsset",
    "HalaCircuitWorkflowContract",
    "HalaCircuitWorkflowReview",
    "HalaCircuitWorkspaceRoute",
    "hala_circuit_acceptance_case",
    "hala_circuit_acceptance_case_report",
    "hala_circuit_acceptance_case_reports",
    "hala_circuit_acceptance_case_bundle",
    "hala_circuit_acceptance_cases",
    "hala_circuit_acceptance_evaluation_diagnostic",
    "hala_circuit_acceptance_evaluation_diagnostics",
    "hala_circuit_acceptance_evaluation_format",
    "hala_circuit_acceptance_evaluation_format_json",
    "hala_circuit_acceptance_evaluation",
    "hala_circuit_acceptance_gate",
    "hala_circuit_acceptance_metric",
    "hala_circuit_acceptance_gates",
    "hala_circuit_capability_commitment",
    "hala_circuit_asset_inventory",
    "hala_circuit_foundation_diagnostic",
    "hala_circuit_foundation_diagnostics",
    "hala_circuit_foundation_freeze_gate",
    "hala_circuit_foundation_freeze_gate_diagnostic",
    "hala_circuit_foundation_freeze_gate_diagnostics",
    "hala_circuit_capability_commitments",
    "hala_circuit_external_bridge",
    "hala_circuit_external_bridges",
    "hala_circuit_external_reference_exit_bridge",
    "hala_circuit_external_reference_exit_bridges",
    "hala_circuit_external_reference_exit_diagnostic",
    "hala_circuit_external_reference_exit_diagnostics",
    "hala_circuit_external_reference_exit_plan",
    "hala_circuit_external_reference_exit_plan_id",
    "hala_circuit_external_reference_exit_stage",
    "hala_circuit_external_reference_exit_topic",
    "hala_circuit_foundation_asset_document",
    "hala_circuit_foundation_asset_document_read",
    "hala_circuit_foundation_asset_documents",
    "hala_circuit_foundation_asset_status",
    "hala_circuit_foundation_asset_sync_report_format",
    "hala_circuit_foundation_asset_sync_report_format_json",
    "hala_circuit_formal_asset_pack",
    "hala_circuit_formal_asset_packs",
    "hala_circuit_formal_object",
    "hala_circuit_formal_objects",
    "hala_circuit_foundation_manifest",
    "hala_circuit_hardware_promotion_baseline",
    "hala_circuit_hardware_promotion_diagnostic",
    "hala_circuit_hardware_promotion_diagnostics",
    "hala_circuit_hardware_promotion_evidence_assets",
    "hala_circuit_hardware_promotion_evaluation",
    "hala_circuit_hardware_promotion_lane",
    "hala_circuit_hardware_promotion_lanes",
    "hala_circuit_hardware_promotion_profile_id",
    "hala_circuit_hardware_promotion_stage",
    "hala_circuit_hardware_promotion_topic",
    "hala_circuit_internal_validation_capability_commitments",
    "hala_circuit_internal_validation_capability_ids",
    "hala_circuit_object_semantic",
    "hala_circuit_object_semantics",
    "hala_circuit_foundation_packet",
    "hala_circuit_parameter_semantic",
    "hala_circuit_parameter_semantics",
    "hala_circuit_public_capability_commitments",
    "hala_circuit_public_capability_ids",
    "hala_circuit_public_sample_package",
    "hala_circuit_public_sample_packages",
    "hala_circuit_result_interpretation_rule",
    "hala_circuit_result_interpretation_rules",
    "hala_circuit_shared_foundation_reuse_point",
    "hala_circuit_shared_foundation_reuse_points",
    "hala_circuit_stage_deliverable",
    "hala_circuit_stage_deliverables",
    "hala_circuit_template_asset",
    "hala_circuit_template_assets",
    "hala_circuit_verify_foundation_assets",
    "hala_circuit_workflow_contract",
    "hala_circuit_workflow_contracts",
    "hala_circuit_workflow_review_derived_output_deliverable",
    "hala_circuit_workflow_review_derived_output_deliverables",
    "hala_circuit_workflow_review",
    "hala_circuit_workflow_reviews",
    "hala_circuit_write_foundation_asset_document",
    "hala_circuit_write_foundation_asset_sync_report_document",
    "hala_circuit_write_foundation_asset_sync_report_json_document",
    "hala_circuit_write_acceptance_evaluation_document",
    "hala_circuit_write_acceptance_evaluation_json_document",
    "hala_circuit_write_foundation_assets",
    "hala_circuit_workspace_route",
    "hala_circuit_workspace_asset_inventory",
    "hala_circuit_workspace_asset_inventory_entry",
    "hala_circuit_workspace_diagnostic",
    "hala_circuit_workspace_diagnostics",
    "hala_circuit_workspace_entry",
    "hala_circuit_workspace_entry_acceptance_evaluation",
    "hala_circuit_workspace_entry_foundation_packet_asset",
    "hala_circuit_workspace_entry_id",
    "hala_circuit_workspace_entry_integration_target",
    "hala_circuit_workspace_entry_integration_targets",
    "hala_circuit_workspace_entry_public_sample_package",
    "hala_circuit_workspace_entry_public_sample_packages",
    "hala_circuit_workspace_entry_route_contract",
    "hala_circuit_workspace_entry_route_contracts",
    "hala_circuit_workspace_entry_template_asset",
    "hala_circuit_workspace_entry_template_assets",
    "hala_circuit_workspace_entry_workflow_review_derived_output_deliverable",
    "hala_circuit_workspace_entry_workflow_review_derived_output_deliverables",
    "hala_circuit_workspace_entry_workflow_review",
    "hala_circuit_workspace_entry_workflow_reviews",
    "hala_circuit_workspace_routes",
]
