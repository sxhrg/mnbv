"""Foundation-frozen contracts for the HaLa interactive notebook kernel."""

from __future__ import annotations

from collections.abc import Mapping as MappingABC
from dataclasses import MISSING, dataclass, fields
from enum import Enum
from functools import lru_cache
import hashlib
import inspect
import json
from pathlib import Path
from typing import Any, Dict, Mapping, Optional, Sequence, Tuple, get_args, get_origin, get_type_hints

import numpy as np

from hala._paths import hala_resource_root
from hala.core.foundation import (
    DiagnosticRecord,
    DiagnosticSeverity,
    describe_dense,
    describe_sparse,
)
from hala.numeric._surface import PythonSurfaceBackendPacket


HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION = 1
HALA_NOTEBOOK_OBJECT_VERSION_TAG = "hala.notebook.foundation.v1"
HALA_NOTEBOOK_FOUNDATION_PACKET = "P1-NOTEBOOK-FOUNDATION-013"
HALA_NOTEBOOK_HARDWARE_EVALUATION_PACKET = "P1-NOTEBOOK-HARDWARE-EVAL-013"
HALA_NOTEBOOK_WORKSPACE_ENTRY = "hala.workspace.interactive_notebook_kernel"
HALA_NOTEBOOK_SCHEDULER_ENTRY = "hala.scheduler.interactive_notebook_kernel"
HALA_NOTEBOOK_PROJECT_ENTRY = "hala.project.interactive_notebook_kernel"
HALA_NOTEBOOK_WORKSPACE_ENTRY_ID = "workspace_entry.interactive_notebook_kernel"
HALA_NOTEBOOK_WORKSPACE_ROUTE_CATALOG = "hala.route_catalog.interactive_notebook_kernel"
HALA_NOTEBOOK_WORKSPACE_PACKET = "P1-NOTEBOOK-WORKSPACE-013"
HALA_NOTEBOOK_FOUNDATION_BUNDLE_PACKET = "P1-NOTEBOOK-BUNDLE-013"
HALA_NOTEBOOK_SHELL_BRIDGE_PACKET = "P1-NOTEBOOK-SHELL-BRIDGE-013"

_NOTEBOOK_PUBLIC_OPERATIONS = (
    "workbench_object_modeling_and_interaction_boundary_confirmation",
    "document_and_engineering_asset_loading",
    "execution_configuration_and_debug_strategy",
    "workspace_result_package_routing",
    "execution_recovery_cache_routing",
    "workspace_entry",
)

_NOTEBOOK_PUBLIC_CAPABILITIES = (
    "formal_notebook_session_object",
    "formal_cell_execution_trace",
    "formal_variable_snapshot",
    "formal_recovery_record",
    "formal_workspace_session_result_object_pack",
    "formal_execution_recovery_cache_pack",
    "formal_usability_interaction_regression_sample_pack",
    "formal_notebook_workspace_entry",
)

_NOTEBOOK_INTERNAL_VALIDATION_CAPABILITIES = (
    "jupyterlab_workflow_reference",
    "vscode_notebook_capability_threshold",
    "matlab_live_editor_result_interpretation_threshold",
    "avx2_document_index_batch_evaluation",
    "avx512_large_table_diff_evaluation",
    "gpu_panel_composition_evaluation",
    "external_ipynb_bridge_exit_plan",
)

_NOTEBOOK_INTEGRATION_TARGETS = (
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space",
)

_NOTEBOOK_CANONICAL_INTEGRATION_TARGETS = (
    "desktop_shell.workspace",
    "unified_task_scheduler",
    "project_space",
)

_NOTEBOOK_WORKSPACE_ROUTE_SPECS = (
    {
        "route_id": "hala.notebook.desktop_workspace_entry",
        "target_surface": "desktop_shell.workspace",
        "logical_asset": "desktop_shell.workspace/notebook_workspace_entry",
        "frozen_entry_id": HALA_NOTEBOOK_WORKSPACE_ENTRY,
        "object_type": "hala.notebook.workspace_entry",
    },
    {
        "route_id": "hala.notebook.task_scheduler_entry",
        "target_surface": "task_scheduler",
        "logical_asset": "task_scheduler/workspace_session_result_object_pack",
        "frozen_entry_id": HALA_NOTEBOOK_SCHEDULER_ENTRY,
        "object_type": "hala.notebook.scheduler_entry",
    },
    {
        "route_id": "hala.notebook.project_space_entry",
        "target_surface": "project_space",
        "logical_asset": "project_space/execution_recovery_cache_pack",
        "frozen_entry_id": HALA_NOTEBOOK_PROJECT_ENTRY,
        "object_type": "hala.notebook.project_entry",
    },
)

_NOTEBOOK_RUNTIME_ALIGNMENT = (
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
)

_NOTEBOOK_REFERENCE_PROFILES = (
    "jupyterlab_workflow_reference",
    "vscode_notebook_capability_threshold",
    "matlab_live_editor_result_interpretation_threshold",
)

_NOTEBOOK_REFERENCE_THRESHOLD_SEMANTICS = {
    "jupyterlab_workflow_reference": (
        "JupyterLab defines workflow organization reference only; no public workflow depends on the "
        "JupyterLab runtime as part of the frozen notebook foundation"
    ),
    "vscode_notebook_capability_threshold": (
        "VS Code Notebook defines the capability threshold only; the self-hosted notebook experience "
        "must meet that floor without depending on the VS Code runtime"
    ),
    "matlab_live_editor_result_interpretation_threshold": (
        "MATLAB Live Editor defines the result interpretation threshold only; archived notebook outputs "
        "must remain stable without MATLAB replay"
    ),
}

_NOTEBOOK_REQUIRED_STAGE_DELIVERABLE_CATEGORIES = (
    "function",
    "performance",
    "diagnostics",
    "documentation",
    "template",
    "public_sample",
    "integration",
)

_NOTEBOOK_DIAGNOSTIC_TAGS = (
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "notebook.session_object",
    "notebook.execution_trace",
    "notebook.variable_snapshot",
    "notebook.recovery_record",
)

_NOTEBOOK_RUNTIME_STATUS_ALLOWLIST = ("HALA_OK",)
_NOTEBOOK_RUNTIME_STATUS_PREFIXES = ("HALA_ERR_", "HALA_STATUS_")
_NOTEBOOK_ERROR_DOMAIN_PREFIX = "HALA_DOMAIN_"
_NOTEBOOK_PRIVATE_RUNTIME_PREFIXES = ("NOTEBOOK_", "HALA_NOTEBOOK_")
_NOTEBOOK_PRIVATE_ERROR_DOMAIN_PREFIXES = ("NOTEBOOK_", "HALA_DOMAIN_NOTEBOOK")

_NOTEBOOK_FROZEN_OBJECTS = (
    "notebook_session_object",
    "cell_execution_trace",
    "variable_snapshot",
    "recovery_record",
)

_NOTEBOOK_FROZEN_AVAILABLE_BACKENDS = {
    "c_ctypes": False,
    "c_pybind": False,
    "rust": False,
    "zig": False,
}

_NOTEBOOK_RESOURCE_FILES = {
    "asset_manifest": Path("asset_manifest.json"),
    "foundation_packet": Path("foundation_packet.json"),
    "foundation_bundle": Path("foundation_bundle.json"),
    "foundation_freeze_readiness_report": Path("foundation_freeze_readiness_report.json"),
    "workspace_entry": Path("workspace_entry/notebook_workspace_entry.json"),
    "workspace_route_catalog": Path("workspace_entry/notebook_workspace_routes.json"),
    "notebook_kernel_teaching_sample": Path("teaching_samples/notebook_kernel_teaching_sample.json"),
    "script_engineering_reproduction_experiment": Path("research_samples/script_engineering_reproduction_experiment.json"),
    "interactive_usability_regression_pack": Path("regression_samples/interactive_usability_regression_pack.json"),
    "hardware_promotion_evaluation": Path("performance_profiles/hardware_promotion_evaluation.json"),
}

_NOTEBOOK_LOGICAL_ASSET_ALIASES = {
    "desktop_shell.workspace/notebook_workspace_entry": _NOTEBOOK_RESOURCE_FILES["workspace_entry"],
    "desktop_shell.workspace/notebook_workspace_routes": _NOTEBOOK_RESOURCE_FILES["workspace_route_catalog"],
}


def _notebook_shell_bridge_asset_id(sample_pack_id: str) -> str:
    return f"shell_workspace_bridge:{sample_pack_id}"


def _notebook_shell_bridge_asset_path(sample_pack_id: str) -> str:
    return f"shell_workspace_bridges/{sample_pack_id}"


def _notebook_shell_bridge_resource_path(sample_pack_id: str) -> Path:
    return Path("shell_workspace_bridges") / f"{sample_pack_id}.json"


def _notebook_workspace_bundle_asset_id(sample_pack_id: str) -> str:
    return f"workspace_bundle:{sample_pack_id}"


def _notebook_workspace_bundle_resource_path(sample_pack_id: str) -> Path:
    return Path("workspace_bundles") / f"{sample_pack_id}.json"


def _notebook_workspace_result_pack_asset_id(sample_pack_id: str) -> str:
    return f"workspace_session_result_object_pack:{sample_pack_id}"


def _notebook_workspace_result_pack_resource_path(sample_pack_id: str) -> Path:
    return Path("workspace_session_result_packs") / f"{sample_pack_id}.json"


def _notebook_recovery_cache_pack_asset_id(sample_pack_id: str) -> str:
    return f"execution_recovery_cache_pack:{sample_pack_id}"


def _notebook_recovery_cache_pack_resource_path(sample_pack_id: str) -> Path:
    return Path("execution_recovery_cache_packs") / f"{sample_pack_id}.json"


def _notebook_reference_ipynb_asset_id(sample_pack_id: str) -> str:
    return f"reference_ipynb:{sample_pack_id}"


def _notebook_reference_ipynb_resource_path(sample_pack_id: str) -> Path:
    return Path("reference_ipynb") / f"{sample_pack_id.replace('-', '_')}.ipynb"

_NOTEBOOK_SAMPLE_DEFAULT_METRICS = {
    "notebook-kernel-teaching-sample": {
        "max_relative_numeric_drift": 1.0e-10,
        "p95_restore_latency_ms": 118.0,
    },
    "script-engineering-reproduction-experiment": {
        "max_relative_numeric_drift": 3.5e-10,
        "p95_restore_latency_ms": 132.0,
    },
    "interactive-usability-regression-pack": {
        "max_relative_numeric_drift": 8.0e-10,
        "p95_restore_latency_ms": 86.0,
    },
}

_NOTEBOOK_SAMPLE_SPECS = {
    "teaching": {
        "sample_pack_id": "notebook-kernel-teaching-sample",
        "session_id": "notebook-teaching-session",
        "scenario": "Interactive notebook kernel teaching sample",
        "workflow_id": "document_and_engineering_asset_loading",
        "reference_profile": "jupyterlab_workflow_reference",
        "required_gate_ids": (
            "functional_object_coverage",
            "workflow_coverage",
            "numerical_replay_stability",
        ),
        "notebook_path": "workspace/notebooks/notebook_kernel_teaching_sample.hnb",
        "attached_documents": ("workspace/docs/notebook_kernel_teaching_sample.md",),
        "cell_order": ("cell-001", "cell-002", "cell-003"),
        "active_cell_id": "cell-003",
        "execution_profile_id": "exec.default",
        "debug_profile_id": "debug.step",
        "workflow_outputs": (
            "workspace_session_result_object_pack",
            "execution_recovery_cache_pack",
        ),
        "diagnostic_message": "Interactive notebook kernel teaching sample assets are ready for frozen-stage validation",
        "traces": (
            {
                "cell_id": "cell-001",
                "execution_index": 1,
                "started_at_ns": 1_000_000,
                "finished_at_ns": 12_500_000,
                "input_summary": "load_teaching_bundle()",
                "output_assets": ("workspace_session_result_object_pack",),
                "referenced_snapshot_ids": (),
                "engine_profile": "python_surface",
            },
            {
                "cell_id": "cell-002",
                "execution_index": 2,
                "started_at_ns": 14_000_000,
                "finished_at_ns": 46_000_000,
                "input_summary": "run_teaching_model_and_capture_snapshot()",
                "output_assets": ("execution_recovery_cache_pack",),
                "referenced_snapshot_ids": ("snap-teaching-grid", "snap-teaching-error"),
                "engine_profile": "python_surface",
            },
        ),
        "snapshots": (
            {
                "snapshot_id": "snap-teaching-grid",
                "variable_name": "state_grid",
                "value": np.array([[1.0, 2.0], [3.0, 4.0]], dtype=np.float64),
            },
            {
                "snapshot_id": "snap-teaching-error",
                "variable_name": "error_norm",
                "value": 1.0e-10,
            },
        ),
        "recovery_record": {
            "record_id": "notebook-teaching-session-recovery",
            "resume_token": "notebook-teaching-session-resume-token",
            "trigger": "autosave_restore",
            "restored_cell_ids": ("cell-002", "cell-003"),
            "snapshot_ids": ("snap-teaching-grid", "snap-teaching-error"),
            "clean_shutdown": False,
        },
    },
    "research": {
        "sample_pack_id": "script-engineering-reproduction-experiment",
        "session_id": "notebook-research-session",
        "scenario": "Script editor and engineering editor scientific reproduction experiment",
        "workflow_id": "execution_configuration_and_debug_strategy",
        "reference_profile": "matlab_live_editor_result_interpretation_threshold",
        "required_gate_ids": (
            "workflow_coverage",
            "numerical_replay_stability",
            "interaction_restore_latency",
        ),
        "notebook_path": "workspace/notebooks/script_engineering_reproduction_experiment.hnb",
        "attached_documents": ("workspace/docs/script_engineering_reproduction_experiment.md",),
        "cell_order": ("cell-101", "cell-102", "cell-103"),
        "active_cell_id": "cell-103",
        "execution_profile_id": "exec.research.replay",
        "debug_profile_id": "debug.research.repro",
        "workflow_outputs": (
            "workspace_session_result_object_pack",
            "execution_recovery_cache_pack",
        ),
        "diagnostic_message": "Script editor and engineering editor scientific reproduction experiment assets are ready for frozen-stage validation",
        "traces": (
            {
                "cell_id": "cell-101",
                "execution_index": 1,
                "started_at_ns": 2_500_000,
                "finished_at_ns": 19_500_000,
                "input_summary": "mount_reproduction_bundle()",
                "output_assets": ("workspace_session_result_object_pack",),
                "referenced_snapshot_ids": (),
                "engine_profile": "python_surface",
            },
            {
                "cell_id": "cell-102",
                "execution_index": 2,
                "started_at_ns": 24_000_000,
                "finished_at_ns": 81_000_000,
                "input_summary": "replay_script_and_engineering_editors()",
                "output_assets": ("execution_recovery_cache_pack",),
                "referenced_snapshot_ids": ("snap-research-sweep", "snap-research-drift"),
                "engine_profile": "python_surface",
            },
        ),
        "snapshots": (
            {
                "snapshot_id": "snap-research-sweep",
                "variable_name": "sweep_summary",
                "value": np.array(
                    [
                        [0.25, 0.98, 0.01],
                        [0.50, 0.87, 0.02],
                        [0.75, 0.81, 0.04],
                    ],
                    dtype=np.float64,
                ),
            },
            {
                "snapshot_id": "snap-research-drift",
                "variable_name": "replay_drift_ratio",
                "value": 3.5e-10,
            },
        ),
        "recovery_record": {
            "record_id": "notebook-research-session-recovery",
            "resume_token": "notebook-research-session-resume-token",
            "trigger": "reproduction_resume",
            "restored_cell_ids": ("cell-102", "cell-103"),
            "snapshot_ids": ("snap-research-sweep", "snap-research-drift"),
            "clean_shutdown": False,
        },
    },
    "regression": {
        "sample_pack_id": "interactive-usability-regression-pack",
        "session_id": "notebook-regression-session",
        "scenario": "Interactive usability regression pack",
        "workflow_id": "execution_configuration_and_debug_strategy",
        "reference_profile": "vscode_notebook_capability_threshold",
        "required_gate_ids": (
            "functional_object_coverage",
            "workflow_coverage",
            "numerical_replay_stability",
            "interaction_restore_latency",
        ),
        "notebook_path": "workspace/notebooks/interactive_usability_regression_pack.hnb",
        "attached_documents": ("workspace/docs/interactive_usability_regression_pack.md",),
        "cell_order": ("cell-201", "cell-202", "cell-203"),
        "active_cell_id": "cell-203",
        "execution_profile_id": "exec.interaction.regression",
        "debug_profile_id": "debug.interaction.regression",
        "workflow_outputs": (
            "workspace_session_result_object_pack",
            "execution_recovery_cache_pack",
        ),
        "diagnostic_message": "Interactive usability regression pack assets are ready for frozen-stage validation",
        "traces": (
            {
                "cell_id": "cell-201",
                "execution_index": 1,
                "started_at_ns": 3_000_000,
                "finished_at_ns": 16_000_000,
                "input_summary": "restore_interaction_baseline()",
                "output_assets": ("workspace_session_result_object_pack",),
                "referenced_snapshot_ids": (),
                "engine_profile": "python_surface",
            },
            {
                "cell_id": "cell-202",
                "execution_index": 2,
                "started_at_ns": 18_500_000,
                "finished_at_ns": 61_500_000,
                "input_summary": "diff_interaction_expectations()",
                "output_assets": ("execution_recovery_cache_pack",),
                "referenced_snapshot_ids": ("snap-regression-diff", "snap-regression-margin"),
                "engine_profile": "python_surface",
            },
        ),
        "snapshots": (
            {
                "snapshot_id": "snap-regression-diff",
                "variable_name": "interaction_diff_table",
                "value": np.array(
                    [
                        [0.0, 0.0, 0.0],
                        [0.0, 1.0, 0.0],
                        [0.0, 0.0, 0.0],
                    ],
                    dtype=np.float64,
                ),
            },
            {
                "snapshot_id": "snap-regression-margin",
                "variable_name": "restore_budget_margin_ms",
                "value": 64.0,
            },
        ),
        "recovery_record": {
            "record_id": "notebook-regression-session-recovery",
            "resume_token": "notebook-regression-session-resume-token",
            "trigger": "interaction_regression_restore",
            "restored_cell_ids": ("cell-202", "cell-203"),
            "snapshot_ids": ("snap-regression-diff", "snap-regression-margin"),
            "clean_shutdown": False,
        },
    },
}

_NOTEBOOK_HARDWARE_PROMOTION_CANDIDATES = (
    {
        "lane": "avx2_document_index_batch",
        "baseline_metric_id": "p95_document_index_latency_ms",
        "baseline_value": 84.0,
        "candidate_value": 51.0,
        "promotion_condition": "candidate_value <= 0.75 * baseline_value",
        "user_visible_gain_required": True,
        "user_workflow": "document_and_engineering_asset_loading",
    },
    {
        "lane": "avx512_large_table_diff",
        "baseline_metric_id": "p95_large_table_diff_latency_ms",
        "baseline_value": 132.0,
        "candidate_value": 79.0,
        "promotion_condition": "candidate_value <= 0.75 * baseline_value",
        "user_visible_gain_required": True,
        "user_workflow": "execution_configuration_and_debug_strategy",
    },
    {
        "lane": "gpu_panel_composition",
        "baseline_metric_id": "p95_panel_composition_latency_ms",
        "baseline_value": 41.0,
        "candidate_value": 22.0,
        "promotion_condition": "candidate_value <= 0.75 * baseline_value",
        "user_visible_gain_required": True,
        "user_workflow": "workbench_object_modeling_and_interaction_boundary_confirmation",
    },
)


class NotebookStage(str, Enum):
    FOUNDATION_FROZEN = "foundation_frozen"
    FIRST_USABLE = "first_usable_capability"
    CROSS_MODULE = "cross_module_coordination"
    PERFORMANCE_CLOSURE = "performance_closure"


class NotebookCommitmentLevel(str, Enum):
    PUBLIC_MAINLINE = "public_mainline"
    INTERNAL_VALIDATION = "internal_validation"


class NotebookGateDimension(str, Enum):
    FUNCTIONAL_COMPLETENESS = "functional_completeness"
    NUMERICAL_STABILITY = "numerical_stability"
    PERFORMANCE_CEILING = "performance_ceiling"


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


def _diagnostic_key(record: DiagnosticRecord) -> Tuple[str, str, str, str]:
    severity = record.severity.value if isinstance(record.severity, Enum) else str(record.severity)
    context_json = json.dumps(_plain_value(record.context), ensure_ascii=False, sort_keys=True)
    return (record.code, severity, record.message, context_json)


def _normalized_shape(value: Any) -> Tuple[int, ...]:
    try:
        array = np.asarray(value)
    except Exception:
        return ()
    return tuple(int(dim) for dim in array.shape)


def _normalized_dtype(value: Any) -> str:
    try:
        return str(np.asarray(value).dtype)
    except Exception:
        return type(value).__name__


def _preview_value(value: Any, *, max_items: int = 8) -> Any:
    if isinstance(value, np.ndarray):
        flat = value.reshape(-1)
        return flat[:max_items].tolist()
    if isinstance(value, (list, tuple)):
        return [_preview_value(item, max_items=max_items) for item in list(value)[:max_items]]
    if isinstance(value, dict):
        keys = list(value)[:max_items]
        return {str(key): _preview_value(value[key], max_items=max_items) for key in keys}
    if isinstance(value, (str, int, float, bool)) or value is None:
        return value
    return repr(value)[:160]


def _descriptor_for_value(value: Any) -> Tuple[str, Dict[str, Any]]:
    if getattr(value, "_is_sparse", False):
        descriptor = describe_sparse(value, name="variable_snapshot")
        return "sparse_array", descriptor.to_dict()
    if isinstance(value, (np.ndarray, list, tuple)) or hasattr(value, "data"):
        descriptor = describe_dense(value, name="variable_snapshot")
        return "dense_array", descriptor.to_dict()
    if isinstance(value, dict):
        return "mapping", {"size": len(value)}
    if np.isscalar(value):
        return "scalar", {"dtype": _normalized_dtype(value)}
    return "object", {"python_type": type(value).__name__}


def _metric_passes(comparator: str, actual: float, threshold: float) -> bool:
    if comparator == ">=":
        return actual >= threshold
    if comparator == "<=":
        return actual <= threshold
    if comparator == ">":
        return actual > threshold
    if comparator == "<":
        return actual < threshold
    if comparator == "==":
        return actual == threshold
    raise ValueError(f"unsupported comparator: {comparator}")


def _notebook_frozen_surface_packet() -> PythonSurfaceBackendPacket:
    return PythonSurfaceBackendPacket(
        surface="notebook",
        selected_backend="python",
        fallback_backend="python",
        native_library_loaded=False,
        available_backends=dict(_NOTEBOOK_FROZEN_AVAILABLE_BACKENDS),
        operations=_NOTEBOOK_PUBLIC_OPERATIONS,
        diagnostics=(
            DiagnosticRecord(
                code="HALA_NOTEBOOK_PYTHON_FALLBACK",
                severity=DiagnosticSeverity.WARNING,
                message="notebook surface is using the Python fallback because no native backend is currently available",
                context={"preferred_backend": "c_ctypes"},
            ),
        ),
    )


@dataclass(frozen=True)
class NotebookSessionObject:
    session_id: str
    notebook_path: str
    kernel_name: str
    kernel_language: str
    execution_profile_id: str
    debug_profile_id: str
    attached_documents: Tuple[str, ...]
    cell_order: Tuple[str, ...]
    active_cell_id: Optional[str]
    workspace_targets: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    workspace_entry: str = HALA_NOTEBOOK_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_NOTEBOOK_SCHEDULER_ENTRY
    project_entry: str = HALA_NOTEBOOK_PROJECT_ENTRY
    schema_version: int = HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_NOTEBOOK_OBJECT_VERSION_TAG
    asset_path: str = "workspace_session_result_object_pack/notebook_session_object"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookCellExecutionTrace:
    session_id: str
    cell_id: str
    execution_index: int
    runtime_status: str
    error_domain: str
    diagnostic_tags: Tuple[str, ...]
    started_at_ns: int
    finished_at_ns: int
    duration_ms: float
    input_summary: str
    output_assets: Tuple[str, ...]
    referenced_snapshot_ids: Tuple[str, ...]
    engine_profile: str
    workspace_entry: str = HALA_NOTEBOOK_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_NOTEBOOK_SCHEDULER_ENTRY
    project_entry: str = HALA_NOTEBOOK_PROJECT_ENTRY
    schema_version: int = HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_NOTEBOOK_OBJECT_VERSION_TAG
    asset_path: str = "execution_recovery_cache_pack/cell_execution_trace"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookVariableSnapshot:
    session_id: str
    snapshot_id: str
    variable_name: str
    runtime_status: str
    diagnostic_tags: Tuple[str, ...]
    storage_kind: str
    shape: Tuple[int, ...]
    dtype: str
    preview: Any
    descriptor: Mapping[str, Any]
    workspace_entry: str = HALA_NOTEBOOK_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_NOTEBOOK_SCHEDULER_ENTRY
    project_entry: str = HALA_NOTEBOOK_PROJECT_ENTRY
    schema_version: int = HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_NOTEBOOK_OBJECT_VERSION_TAG
    asset_path: str = "execution_recovery_cache_pack/variable_snapshot"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookRecoveryRecord:
    record_id: str
    session_id: str
    resume_token: str
    trigger: str
    runtime_status: str
    error_domain: str
    diagnostic_tags: Tuple[str, ...]
    restored_cell_ids: Tuple[str, ...]
    snapshot_ids: Tuple[str, ...]
    clean_shutdown: bool
    cache_asset_path: str
    workspace_entry: str = HALA_NOTEBOOK_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_NOTEBOOK_SCHEDULER_ENTRY
    project_entry: str = HALA_NOTEBOOK_PROJECT_ENTRY
    schema_version: int = HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_NOTEBOOK_OBJECT_VERSION_TAG
    asset_path: str = "execution_recovery_cache_pack/recovery_record"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookWorkspaceSessionResultObjectPack:
    session_object: NotebookSessionObject
    execution_traces: Tuple[NotebookCellExecutionTrace, ...]
    variable_snapshots: Tuple[NotebookVariableSnapshot, ...]
    workflow_outputs: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    workspace_entry: str = HALA_NOTEBOOK_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_NOTEBOOK_SCHEDULER_ENTRY
    project_entry: str = HALA_NOTEBOOK_PROJECT_ENTRY
    schema_version: int = HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_NOTEBOOK_OBJECT_VERSION_TAG
    asset_path: str = "workspace_session_result_object_pack"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookExecutionRecoveryCachePack:
    session_id: str
    execution_traces: Tuple[NotebookCellExecutionTrace, ...]
    variable_snapshots: Tuple[NotebookVariableSnapshot, ...]
    recovery_record: NotebookRecoveryRecord
    debug_profile_id: str
    diagnostics: Tuple[DiagnosticRecord, ...]
    workspace_entry: str = HALA_NOTEBOOK_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_NOTEBOOK_SCHEDULER_ENTRY
    project_entry: str = HALA_NOTEBOOK_PROJECT_ENTRY
    schema_version: int = HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_NOTEBOOK_OBJECT_VERSION_TAG
    asset_path: str = "execution_recovery_cache_pack"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookUsabilityInteractionRegressionSamplePack:
    sample_pack_id: str
    scenario: str
    workflow_id: str
    workspace_result_pack: NotebookWorkspaceSessionResultObjectPack
    recovery_cache_pack: NotebookExecutionRecoveryCachePack
    reference_profile: str
    required_gate_ids: Tuple[str, ...]
    expected_diagnostic_tags: Tuple[str, ...]
    workspace_entry: str = HALA_NOTEBOOK_WORKSPACE_ENTRY
    scheduler_entry: str = HALA_NOTEBOOK_SCHEDULER_ENTRY
    project_entry: str = HALA_NOTEBOOK_PROJECT_ENTRY
    schema_version: int = HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_NOTEBOOK_OBJECT_VERSION_TAG
    asset_path: str = "usability_interaction_regression_sample_pack"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookFormalObject:
    object_id: str
    display_name: str
    asset_path: str
    commitment: NotebookCommitmentLevel
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    schema_version: int = HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_NOTEBOOK_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookFormalAssetPack:
    pack_id: str
    display_name: str
    asset_path: str
    included_objects: Tuple[str, ...]
    commitment: NotebookCommitmentLevel
    integration_targets: Tuple[str, ...]
    schema_version: int = HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_NOTEBOOK_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookWorkflowContract:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    produced_assets: Tuple[str, ...]
    commitment: NotebookCommitmentLevel

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookCapabilityContract:
    capability_id: str
    commitment: NotebookCommitmentLevel
    promotion_stage: NotebookStage
    promotion_rule: str
    workflows: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookWorkflowServiceBinding:
    workflow_id: str
    commitment: NotebookCommitmentLevel
    entrypoints: Tuple[str, ...]
    relation_notes: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookSharedFoundationAlignment:
    runtime_error_model: str
    diagnostic_tags: str
    allocator_and_object_pool: str
    array_tensor_sparse_container: str
    numeric_special_core: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookAcceptanceGate:
    gate_id: str
    dimension: NotebookGateDimension
    metric_id: str
    comparator: str
    threshold: float
    unit: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookTemplateAsset:
    template_id: str
    scenario: str
    workflow_id: str
    asset_path: str
    commitment: NotebookCommitmentLevel
    reference_profile: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookStageDeliverable:
    deliverable_id: str
    category: str
    asset_path: str
    stage: NotebookStage
    commitment: NotebookCommitmentLevel
    audience: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookExternalBridge:
    bridge_id: str
    upstream: str
    scope: str
    commitment: NotebookCommitmentLevel
    replacement_plan: str
    exit_condition: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookFoundationFreezeReadinessReport:
    report_id: str
    asset_path: str
    packet: str
    current_stage: NotebookStage
    foundation_ready: bool
    native_runtime_pending: bool
    public_capabilities: Tuple[str, ...]
    internal_validation_only_capabilities: Tuple[str, ...]
    first_usable_blockers: Tuple[str, ...]
    ipynb_import_export_bridge_exit_condition: str
    reference_threshold_semantics: Mapping[str, str]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookAcceptanceEvaluation:
    metrics: Mapping[str, float]
    passed: bool
    failing_gate_ids: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookFoundationPacket:
    packet: str
    stage: NotebookStage
    surface_packet: PythonSurfaceBackendPacket
    version_semantics: str
    frozen_objects: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    internal_validation_only_capabilities: Tuple[str, ...]
    capability_contracts: Tuple[NotebookCapabilityContract, ...]
    workflow_service_bindings: Tuple[NotebookWorkflowServiceBinding, ...]
    shared_foundation_alignment: NotebookSharedFoundationAlignment
    formal_objects: Tuple[NotebookFormalObject, ...]
    formal_asset_packs: Tuple[NotebookFormalAssetPack, ...]
    workflows: Tuple[NotebookWorkflowContract, ...]
    acceptance_gates: Tuple[NotebookAcceptanceGate, ...]
    template_assets: Tuple[NotebookTemplateAsset, ...]
    stage_deliverables: Tuple[NotebookStageDeliverable, ...]
    external_bridges: Tuple[NotebookExternalBridge, ...]
    runtime_alignment: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    reference_profiles: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookHardwarePromotionCandidate:
    lane: str
    baseline_metric_id: str
    baseline_value: float
    candidate_value: float
    promotion_condition: str
    user_visible_gain_required: bool
    user_workflow: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookHardwarePromotionEvaluation:
    packet: str
    stage: NotebookStage
    exit_rule: str
    promotion_candidates: Tuple[NotebookHardwarePromotionCandidate, ...]
    runtime_alignment: Tuple[str, ...]
    schema_version: int = HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_NOTEBOOK_OBJECT_VERSION_TAG
    asset_path: str = "performance_profiles/hardware_promotion_evaluation"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookWorkspaceRoute:
    route_id: str
    target_surface: str
    canonical_surface: str
    logical_asset: str
    frozen_entry_id: str
    object_type: str
    public_surface: bool = True
    version_tag: str = HALA_NOTEBOOK_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookWorkspaceRouteBinding:
    route_id: str
    entry_id: str
    surface_name: str
    canonical_surface: str
    logical_asset: str
    object_type: str
    frozen_entry_id: str
    public_surface: bool = True
    version_tag: str = HALA_NOTEBOOK_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookWorkspaceRouteCatalog:
    catalog_id: str
    workspace_entry_id: str
    minimum_integration_targets: Tuple[str, ...]
    minimum_canonical_surfaces: Tuple[str, ...]
    routes: Tuple[NotebookWorkspaceRoute, ...]
    registry_bindings: Tuple[NotebookWorkspaceRouteBinding, ...]
    route_count: int
    canonical_surface_count: int
    present_surfaces: Tuple[str, ...]
    missing_surfaces: Tuple[str, ...]
    has_minimum_integration_set: bool
    schema_version: int = HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_NOTEBOOK_OBJECT_VERSION_TAG
    asset_path: str = "desktop_shell.workspace/notebook_workspace_routes"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookWorkspaceEntry:
    entry_id: str
    foundation_packet: NotebookFoundationPacket
    regression_samples: Tuple[NotebookUsabilityInteractionRegressionSamplePack, ...]
    hardware_promotion_evaluation: NotebookHardwarePromotionEvaluation
    workspace_entry: str
    scheduler_entry: str
    project_entry: str
    integration_targets: Tuple[str, ...]
    route_catalog: NotebookWorkspaceRouteCatalog
    minimum_integration_set_complete: bool
    diagnostics: Tuple[DiagnosticRecord, ...]
    packet: str = HALA_NOTEBOOK_WORKSPACE_PACKET
    schema_version: int = HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_NOTEBOOK_OBJECT_VERSION_TAG
    asset_path: str = "desktop_shell.workspace/notebook_workspace_entry"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookValidationReport:
    validation_id: str
    valid: bool
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookShellWorkspaceBridge:
    packet: str
    sample_pack_id: str
    session_id: str
    workspace_session_payload: Mapping[str, Any]
    active_context_payload: Mapping[str, Any]
    layout_payload: Mapping[str, Any]
    result_dock_payload: Mapping[str, Any]
    crash_recovery_snapshot_payload: Mapping[str, Any]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_NOTEBOOK_OBJECT_VERSION_TAG
    asset_path: str = ""
    workspace_session_json: str = ""
    active_context_json: str = ""
    layout_state_json: str = ""
    result_dock_json: str = ""
    crash_recovery_snapshot_json: str = ""

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookFoundationBundle:
    packet: str
    foundation_packet: NotebookFoundationPacket
    workspace_entry: NotebookWorkspaceEntry
    foundation_freeze_readiness_report: NotebookFoundationFreezeReadinessReport
    asset_manifest: Mapping[str, str]
    formal_objects: Tuple[NotebookFormalObject, ...]
    formal_asset_packs: Tuple[NotebookFormalAssetPack, ...]
    workflow_contracts: Tuple[NotebookWorkflowContract, ...]
    acceptance_gates: Tuple[NotebookAcceptanceGate, ...]
    template_assets: Tuple[NotebookTemplateAsset, ...]
    stage_deliverables: Tuple[NotebookStageDeliverable, ...]
    external_bridges: Tuple[NotebookExternalBridge, ...]
    hardware_promotion_evaluation: NotebookHardwarePromotionEvaluation
    regression_samples: Tuple[NotebookUsabilityInteractionRegressionSamplePack, ...]
    sample_acceptance: Mapping[str, NotebookAcceptanceEvaluation]
    shell_workspace_bridges: Tuple[NotebookShellWorkspaceBridge, ...]
    validation: NotebookValidationReport
    schema_version: int = HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_NOTEBOOK_OBJECT_VERSION_TAG
    asset_path: str = "foundation_bundle"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NotebookWorkspaceBundle:
    workspace_entry: NotebookWorkspaceEntry
    foundation_packet: NotebookFoundationPacket
    workspace_route_catalog: NotebookWorkspaceRouteCatalog
    asset_manifest: Mapping[str, str]
    formal_objects: Tuple[NotebookFormalObject, ...]
    formal_asset_packs: Tuple[NotebookFormalAssetPack, ...]
    workflow_contracts: Tuple[NotebookWorkflowContract, ...]
    acceptance_gates: Tuple[NotebookAcceptanceGate, ...]
    template_assets: Tuple[NotebookTemplateAsset, ...]
    stage_deliverables: Tuple[NotebookStageDeliverable, ...]
    external_bridges: Tuple[NotebookExternalBridge, ...]
    hardware_promotion_evaluation: NotebookHardwarePromotionEvaluation
    sample_validation: NotebookValidationReport
    sample_acceptance: NotebookAcceptanceEvaluation
    shell_workspace_bridge: NotebookShellWorkspaceBridge
    workspace_bundle: NotebookUsabilityInteractionRegressionSamplePack

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


def hala_notebook_formal_objects() -> Tuple[NotebookFormalObject, ...]:
    return (
        NotebookFormalObject(
            object_id="notebook_session_object",
            display_name="Notebook Session Object",
            asset_path="workspace_session_result_object_pack/notebook_session_object",
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(
                "workbench_object_modeling_and_interaction_boundary_confirmation",
                "document_and_engineering_asset_loading",
                "execution_configuration_and_debug_strategy",
            ),
            integration_targets=_NOTEBOOK_INTEGRATION_TARGETS,
        ),
        NotebookFormalObject(
            object_id="cell_execution_trace",
            display_name="Cell Execution Trace",
            asset_path="execution_recovery_cache_pack/cell_execution_trace",
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(
                "document_and_engineering_asset_loading",
                "execution_configuration_and_debug_strategy",
            ),
            integration_targets=_NOTEBOOK_INTEGRATION_TARGETS,
        ),
        NotebookFormalObject(
            object_id="variable_snapshot",
            display_name="Variable Snapshot",
            asset_path="execution_recovery_cache_pack/variable_snapshot",
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=("execution_configuration_and_debug_strategy",),
            integration_targets=_NOTEBOOK_INTEGRATION_TARGETS,
        ),
        NotebookFormalObject(
            object_id="recovery_record",
            display_name="Recovery Record",
            asset_path="execution_recovery_cache_pack/recovery_record",
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=("execution_configuration_and_debug_strategy",),
            integration_targets=_NOTEBOOK_INTEGRATION_TARGETS,
        ),
    )


def hala_notebook_formal_asset_packs() -> Tuple[NotebookFormalAssetPack, ...]:
    return (
        NotebookFormalAssetPack(
            pack_id="workspace_session_result_object_pack",
            display_name="Workspace Session Result Object Pack",
            asset_path="workspace_session_result_object_pack",
            included_objects=("notebook_session_object",),
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            integration_targets=_NOTEBOOK_INTEGRATION_TARGETS,
        ),
        NotebookFormalAssetPack(
            pack_id="execution_recovery_cache_pack",
            display_name="Execution Recovery Cache Pack",
            asset_path="execution_recovery_cache_pack",
            included_objects=("cell_execution_trace", "variable_snapshot", "recovery_record"),
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            integration_targets=_NOTEBOOK_INTEGRATION_TARGETS,
        ),
        NotebookFormalAssetPack(
            pack_id="usability_interaction_regression_sample_pack",
            display_name="Usability Interaction Regression Sample Pack",
            asset_path="usability_interaction_regression_sample_pack",
            included_objects=(
                "notebook_session_object",
                "cell_execution_trace",
                "variable_snapshot",
                "recovery_record",
            ),
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            integration_targets=_NOTEBOOK_INTEGRATION_TARGETS,
        ),
    )


def hala_notebook_workflow_contracts() -> Tuple[NotebookWorkflowContract, ...]:
    return (
        NotebookWorkflowContract(
            workflow_id="workbench_object_modeling_and_interaction_boundary_confirmation",
            display_name="Workbench Object Modeling And Interaction Boundary Confirmation",
            required_objects=("notebook_session_object",),
            produced_assets=("workspace_session_result_object_pack",),
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
        ),
        NotebookWorkflowContract(
            workflow_id="document_and_engineering_asset_loading",
            display_name="Document And Engineering Asset Loading",
            required_objects=("notebook_session_object", "cell_execution_trace"),
            produced_assets=("workspace_session_result_object_pack", "execution_recovery_cache_pack"),
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
        ),
        NotebookWorkflowContract(
            workflow_id="execution_configuration_and_debug_strategy",
            display_name="Execution Configuration And Debug Strategy",
            required_objects=(
                "notebook_session_object",
                "cell_execution_trace",
                "variable_snapshot",
                "recovery_record",
            ),
            produced_assets=("execution_recovery_cache_pack", "usability_interaction_regression_sample_pack"),
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
        ),
    )


def hala_notebook_capability_contracts() -> Tuple[NotebookCapabilityContract, ...]:
    return (
        NotebookCapabilityContract(
            capability_id="formal_notebook_session_object",
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=NotebookStage.FOUNDATION_FROZEN,
            promotion_rule="notebook_session_object_aligns_with_runtime_error_model_and_workspace_scheduler_project_routing",
            workflows=(
                "workbench_object_modeling_and_interaction_boundary_confirmation",
                "document_and_engineering_asset_loading",
                "execution_configuration_and_debug_strategy",
            ),
        ),
        NotebookCapabilityContract(
            capability_id="formal_cell_execution_trace",
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=NotebookStage.FOUNDATION_FROZEN,
            promotion_rule="cell_execution_trace_reuses_shared_runtime_diagnostics_and_execution_recovery_cache_pack",
            workflows=(
                "document_and_engineering_asset_loading",
                "execution_configuration_and_debug_strategy",
            ),
        ),
        NotebookCapabilityContract(
            capability_id="formal_variable_snapshot",
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=NotebookStage.FOUNDATION_FROZEN,
            promotion_rule="variable_snapshot_reuses_tensor_sparse_container_and_shared_diagnostic_tags",
            workflows=("execution_configuration_and_debug_strategy",),
        ),
        NotebookCapabilityContract(
            capability_id="formal_recovery_record",
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=NotebookStage.FOUNDATION_FROZEN,
            promotion_rule="recovery_record_routes_resume_semantics_through_execution_recovery_cache_pack",
            workflows=("execution_configuration_and_debug_strategy",),
        ),
        NotebookCapabilityContract(
            capability_id="formal_workspace_session_result_object_pack",
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=NotebookStage.FOUNDATION_FROZEN,
            promotion_rule="workspace_session_result_object_pack_is_the_primary_workspace_scheduler_and_project_asset",
            workflows=(
                "workbench_object_modeling_and_interaction_boundary_confirmation",
                "document_and_engineering_asset_loading",
            ),
        ),
        NotebookCapabilityContract(
            capability_id="formal_execution_recovery_cache_pack",
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=NotebookStage.FOUNDATION_FROZEN,
            promotion_rule="execution_recovery_cache_pack_carries_trace_snapshot_and_recovery_record_without_private_cache_models",
            workflows=(
                "document_and_engineering_asset_loading",
                "execution_configuration_and_debug_strategy",
            ),
        ),
        NotebookCapabilityContract(
            capability_id="formal_usability_interaction_regression_sample_pack",
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=NotebookStage.FOUNDATION_FROZEN,
            promotion_rule="teaching_research_and_regression_samples_pass_quantified_acceptance_gates_under_long_horizon_replay",
            workflows=("execution_configuration_and_debug_strategy",),
        ),
        NotebookCapabilityContract(
            capability_id="formal_notebook_workspace_entry",
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=NotebookStage.FOUNDATION_FROZEN,
            promotion_rule="desktop_shell_scheduler_and_project_entries_are_registered_with_frozen_notebook_assets",
            workflows=(
                "workbench_object_modeling_and_interaction_boundary_confirmation",
                "document_and_engineering_asset_loading",
                "execution_configuration_and_debug_strategy",
            ),
        ),
        NotebookCapabilityContract(
            capability_id="workflow_workbench_object_modeling_and_interaction_boundary_confirmation",
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=NotebookStage.FOUNDATION_FROZEN,
            promotion_rule="session_object_is_the_primary_interaction_boundary_carrier",
            workflows=("workbench_object_modeling_and_interaction_boundary_confirmation",),
        ),
        NotebookCapabilityContract(
            capability_id="workflow_document_and_engineering_asset_loading",
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=NotebookStage.FOUNDATION_FROZEN,
            promotion_rule="asset_loading_uses_formal_session_trace_and_pack_paths_without_ad_hoc_scripts",
            workflows=("document_and_engineering_asset_loading",),
        ),
        NotebookCapabilityContract(
            capability_id="workflow_execution_configuration_and_debug_strategy",
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=NotebookStage.FOUNDATION_FROZEN,
            promotion_rule="debug_strategy_uses_variable_snapshot_and_recovery_record_under_shared_runtime_error_model",
            workflows=("execution_configuration_and_debug_strategy",),
        ),
        NotebookCapabilityContract(
            capability_id="jupyterlab_workflow_reference",
            commitment=NotebookCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=NotebookStage.FIRST_USABLE,
            promotion_rule="jupyterlab_reference_remains_limited_to_workflow_organization_and_migration_checks",
            workflows=(
                "workbench_object_modeling_and_interaction_boundary_confirmation",
                "document_and_engineering_asset_loading",
            ),
        ),
        NotebookCapabilityContract(
            capability_id="vscode_notebook_capability_threshold",
            commitment=NotebookCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=NotebookStage.FIRST_USABLE,
            promotion_rule="self_hosted_notebook_experience_matches_threshold_without_relying_on_vscode_runtime",
            workflows=("execution_configuration_and_debug_strategy",),
        ),
        NotebookCapabilityContract(
            capability_id="matlab_live_editor_result_interpretation_threshold",
            commitment=NotebookCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=NotebookStage.FIRST_USABLE,
            promotion_rule="result_interpretation_is_stable_without_external_live_editor_replay",
            workflows=("execution_configuration_and_debug_strategy",),
        ),
        NotebookCapabilityContract(
            capability_id="avx2_document_index_batch_evaluation",
            commitment=NotebookCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=NotebookStage.PERFORMANCE_CLOSURE,
            promotion_rule="avx2_lane_beats_frozen_baseline_for_document_index_batch_workloads_with_visible_user_gain",
            workflows=("document_and_engineering_asset_loading",),
        ),
        NotebookCapabilityContract(
            capability_id="avx512_large_table_diff_evaluation",
            commitment=NotebookCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=NotebookStage.PERFORMANCE_CLOSURE,
            promotion_rule="avx512_lane_beats_frozen_baseline_for_large_table_diff_workloads_with_visible_user_gain",
            workflows=("execution_configuration_and_debug_strategy",),
        ),
        NotebookCapabilityContract(
            capability_id="gpu_panel_composition_evaluation",
            commitment=NotebookCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=NotebookStage.PERFORMANCE_CLOSURE,
            promotion_rule="gpu_lane_improves_embedded_visual_panel_composition_without_breaking_formal_object_paths",
            workflows=("workbench_object_modeling_and_interaction_boundary_confirmation",),
        ),
        NotebookCapabilityContract(
            capability_id="external_ipynb_bridge_exit_plan",
            commitment=NotebookCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=NotebookStage.FIRST_USABLE,
            promotion_rule="all_public_assets_load_without_relying_on_transient_ipynb_bridge_metadata",
            workflows=(
                "document_and_engineering_asset_loading",
                "execution_configuration_and_debug_strategy",
            ),
        ),
    )


def hala_notebook_workflow_service_bindings() -> Tuple[NotebookWorkflowServiceBinding, ...]:
    return (
        NotebookWorkflowServiceBinding(
            workflow_id="workbench_object_modeling_and_interaction_boundary_confirmation",
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            entrypoints=("notebook_session_object",),
            relation_notes=(
                "notebook_session_object_is_the_primary_workbench_interaction_boundary_object",
                "jupyterlab_only_informs_workflow_arrangement_not_runtime_or_object_semantics",
            ),
        ),
        NotebookWorkflowServiceBinding(
            workflow_id="document_and_engineering_asset_loading",
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            entrypoints=("notebook_session_object", "cell_execution_trace"),
            relation_notes=(
                "documents_and_engineering_assets_flow_into_workspace_session_result_object_pack_and_execution_recovery_cache_pack",
                "asset_loading_reuses_runtime_error_model_and_shared_diagnostic_tags",
            ),
        ),
        NotebookWorkflowServiceBinding(
            workflow_id="execution_configuration_and_debug_strategy",
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            entrypoints=(
                "notebook_session_object",
                "cell_execution_trace",
                "variable_snapshot",
                "recovery_record",
            ),
            relation_notes=(
                "variable_snapshot_and_recovery_record_are_the_formal_debug_and_restore_entrypoints",
                "vscode_notebook_and_matlab_live_editor_only_define_capability_and_result_interpretation_thresholds",
            ),
        ),
    )


def hala_notebook_shared_foundation_alignment() -> NotebookSharedFoundationAlignment:
    return NotebookSharedFoundationAlignment(
        runtime_error_model="runtime.error_model",
        diagnostic_tags="runtime.diagnostic_tags",
        allocator_and_object_pool="memory.object_pool",
        array_tensor_sparse_container="array.tensor_sparse_container",
        numeric_special_core="numeric.special_function_core",
    )


def hala_notebook_acceptance_gates() -> Tuple[NotebookAcceptanceGate, ...]:
    return (
        NotebookAcceptanceGate(
            gate_id="functional_object_coverage",
            dimension=NotebookGateDimension.FUNCTIONAL_COMPLETENESS,
            metric_id="formal_object_coverage_ratio",
            comparator=">=",
            threshold=1.0,
            unit="ratio",
            evidence_assets=(
                "workspace_session_result_object_pack/notebook_session_object",
                "execution_recovery_cache_pack/cell_execution_trace",
                "execution_recovery_cache_pack/variable_snapshot",
                "execution_recovery_cache_pack/recovery_record",
            ),
        ),
        NotebookAcceptanceGate(
            gate_id="workflow_coverage",
            dimension=NotebookGateDimension.FUNCTIONAL_COMPLETENESS,
            metric_id="required_workflow_coverage_ratio",
            comparator=">=",
            threshold=1.0,
            unit="ratio",
            evidence_assets=(
                "workbench_object_modeling_and_interaction_boundary_confirmation",
                "document_and_engineering_asset_loading",
                "execution_configuration_and_debug_strategy",
            ),
        ),
        NotebookAcceptanceGate(
            gate_id="numerical_replay_stability",
            dimension=NotebookGateDimension.NUMERICAL_STABILITY,
            metric_id="max_relative_numeric_drift",
            comparator="<=",
            threshold=1.0e-9,
            unit="relative_error",
            evidence_assets=(
                "teaching_samples/notebook_kernel_teaching_sample",
                "research_samples/script_engineering_reproduction_experiment",
            ),
        ),
        NotebookAcceptanceGate(
            gate_id="interaction_restore_latency",
            dimension=NotebookGateDimension.PERFORMANCE_CEILING,
            metric_id="p95_restore_latency_ms",
            comparator="<=",
            threshold=150.0,
            unit="ms",
            evidence_assets=(
                "usability_interaction_regression_sample_pack",
                "performance_profiles/hardware_promotion_evaluation",
            ),
        ),
    )


def hala_notebook_template_assets() -> Tuple[NotebookTemplateAsset, ...]:
    return (
        NotebookTemplateAsset(
            template_id="notebook_kernel_teaching_sample",
            scenario="Interactive notebook kernel teaching sample",
            workflow_id="document_and_engineering_asset_loading",
            asset_path="teaching_samples/notebook_kernel_teaching_sample",
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="jupyterlab_workflow_reference",
        ),
        NotebookTemplateAsset(
            template_id="script_engineering_reproduction_experiment",
            scenario="Script editor and engineering editor scientific reproduction experiment",
            workflow_id="execution_configuration_and_debug_strategy",
            asset_path="research_samples/script_engineering_reproduction_experiment",
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="matlab_live_editor_result_interpretation_threshold",
        ),
        NotebookTemplateAsset(
            template_id="interactive_usability_regression_pack",
            scenario="Interactive usability and regression validation pack",
            workflow_id="execution_configuration_and_debug_strategy",
            asset_path="regression_samples/interactive_usability_regression_pack",
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="vscode_notebook_capability_threshold",
        ),
        NotebookTemplateAsset(
            template_id="hardware_promotion_evaluation",
            scenario="AVX2 AVX512 GPU hardware promotion evaluation",
            workflow_id="execution_configuration_and_debug_strategy",
            asset_path="performance_profiles/hardware_promotion_evaluation",
            commitment=NotebookCommitmentLevel.INTERNAL_VALIDATION,
            reference_profile="vscode_notebook_capability_threshold",
        ),
    )


def hala_notebook_stage_deliverables() -> Tuple[NotebookStageDeliverable, ...]:
    audience = (
        "interactive_development_algorithm_engineer",
        "interactive_development_application_researcher",
    )
    return (
        NotebookStageDeliverable(
            deliverable_id="foundation_function_contracts",
            category="function",
            asset_path="workspace_session_result_object_pack",
            stage=NotebookStage.FOUNDATION_FROZEN,
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            audience=audience,
        ),
        NotebookStageDeliverable(
            deliverable_id="foundation_performance_evaluation",
            category="performance",
            asset_path="performance_profiles/hardware_promotion_evaluation",
            stage=NotebookStage.FOUNDATION_FROZEN,
            commitment=NotebookCommitmentLevel.INTERNAL_VALIDATION,
            audience=("interactive_development_algorithm_engineer",),
        ),
        NotebookStageDeliverable(
            deliverable_id="foundation_diagnostic_contracts",
            category="diagnostics",
            asset_path="runtime.error_model",
            stage=NotebookStage.FOUNDATION_FROZEN,
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            audience=audience,
        ),
        NotebookStageDeliverable(
            deliverable_id="foundation_documentation_assets",
            category="documentation",
            asset_path="foundation_packet.json",
            stage=NotebookStage.FOUNDATION_FROZEN,
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            audience=audience,
        ),
        NotebookStageDeliverable(
            deliverable_id="foundation_template_assets",
            category="template",
            asset_path="teaching_samples/notebook_kernel_teaching_sample",
            stage=NotebookStage.FOUNDATION_FROZEN,
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            audience=audience,
        ),
        NotebookStageDeliverable(
            deliverable_id="foundation_public_regression_samples",
            category="public_sample",
            asset_path="regression_samples/interactive_usability_regression_pack",
            stage=NotebookStage.FOUNDATION_FROZEN,
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            audience=audience,
        ),
        NotebookStageDeliverable(
            deliverable_id="foundation_shell_workspace_bridge",
            category="integration",
            asset_path="shell_workspace_bridges",
            stage=NotebookStage.FOUNDATION_FROZEN,
            commitment=NotebookCommitmentLevel.PUBLIC_MAINLINE,
            audience=audience,
        ),
    )


def hala_notebook_external_bridges() -> Tuple[NotebookExternalBridge, ...]:
    return (
        NotebookExternalBridge(
            bridge_id="ipynb_import_export_bridge",
            upstream="jupyter.ipynb",
            scope="import_export_only",
            commitment=NotebookCommitmentLevel.INTERNAL_VALIDATION,
            replacement_plan="retain ipynb as migration and acceptance reference while promoting workspace and recovery packs as the primary official assets",
            exit_condition="workspace_session_result_object_pack and execution_recovery_cache_pack cover all frozen workflows without relying on transient bridge metadata",
        ),
    )


def _notebook_resource_root_candidates() -> Tuple[Path, ...]:
    return (hala_resource_root(__file__, "hala-notebook"),)


def hala_notebook_resource_root() -> Path:
    for candidate in _notebook_resource_root_candidates():
        if candidate.exists():
            return candidate
    return _notebook_resource_root_candidates()[0]


def hala_notebook_list_formal_assets() -> Tuple[str, ...]:
    return tuple(sorted(_notebook_asset_lookup_table()))


def hala_notebook_load_formal_asset(asset_id_or_path: str | Path) -> Dict[str, Any]:
    requested_key = str(asset_id_or_path)
    if ":" in requested_key and not Path(requested_key).suffix:
        return _plain_value(_notebook_formal_asset_payload(requested_key))
    requested = Path(asset_id_or_path)
    if not requested.suffix:
        mapped = _notebook_asset_lookup_table().get(requested_key)
        if mapped is not None:
            requested = mapped
    target = requested if requested.is_absolute() else hala_notebook_resource_root() / requested
    return json.loads(target.read_text(encoding="utf-8"))


@lru_cache(maxsize=None)
def _notebook_dataclass_field_types(dataclass_type: type[Any]) -> Dict[str, Any]:
    return get_type_hints(dataclass_type)


def _notebook_is_dataclass_type(annotation: Any) -> bool:
    return isinstance(annotation, type) and hasattr(annotation, "__dataclass_fields__")


def _notebook_value_from_annotation(annotation: Any, value: Any) -> Any:
    if annotation is Any:
        return value

    if _notebook_is_dataclass_type(annotation):
        if isinstance(value, annotation):
            return value
        if not isinstance(value, MappingABC):
            raise TypeError(f"expected mapping for {annotation.__name__}, received {type(value).__name__}")
        return _notebook_dataclass_from_mapping(annotation, value)

    if isinstance(annotation, type) and issubclass(annotation, Enum):
        if isinstance(value, annotation):
            return value
        return annotation(value)

    origin = get_origin(annotation)
    args = get_args(annotation)

    if value is None:
        if type(None) in args:
            return None
        raise TypeError(f"null value is not valid for {annotation!r}")

    if origin in (tuple, Tuple):
        if not isinstance(value, (list, tuple)):
            raise TypeError(f"expected sequence for {annotation!r}, received {type(value).__name__}")
        if len(args) == 2 and args[1] is Ellipsis:
            return tuple(_notebook_value_from_annotation(args[0], item) for item in value)
        if args and len(args) != len(value):
            raise TypeError(f"expected {len(args)} tuple items for {annotation!r}, received {len(value)}")
        if not args:
            return tuple(value)
        return tuple(_notebook_value_from_annotation(item_type, item) for item_type, item in zip(args, value))

    if origin in (dict, Dict, MappingABC):
        if not isinstance(value, MappingABC):
            raise TypeError(f"expected mapping for {annotation!r}, received {type(value).__name__}")
        key_type, value_type = args if len(args) == 2 else (Any, Any)
        converted = {}
        for key, item in value.items():
            converted_key = key if key_type is Any else _notebook_value_from_annotation(key_type, key)
            converted[converted_key] = item if value_type is Any else _notebook_value_from_annotation(value_type, item)
        return converted

    if args and type(None) in args:
        for candidate in args:
            if candidate is type(None):
                continue
            try:
                return _notebook_value_from_annotation(candidate, value)
            except (TypeError, ValueError, KeyError):
                continue
        raise TypeError(f"unable to coerce {value!r} into {annotation!r}")

    if annotation is str:
        return str(value)
    if annotation is int:
        return int(value)
    if annotation is float:
        return float(value)
    if annotation is bool:
        return bool(value)

    return value


def _notebook_dataclass_from_mapping(dataclass_type: type[Any], value: Mapping[str, Any]) -> Any:
    if isinstance(value, dataclass_type):
        return value
    if not isinstance(value, MappingABC):
        raise TypeError(f"expected mapping for {dataclass_type.__name__}, received {type(value).__name__}")

    field_types = _notebook_dataclass_field_types(dataclass_type)
    kwargs: Dict[str, Any] = {}
    for field in fields(dataclass_type):
        if field.name in value:
            annotation = field_types.get(field.name, field.type)
            kwargs[field.name] = _notebook_value_from_annotation(annotation, value[field.name])
            continue
        if field.default is not MISSING or field.default_factory is not MISSING:
            continue
        raise KeyError(f"missing required field {field.name!r} for {dataclass_type.__name__}")
    return dataclass_type(**kwargs)


def hala_notebook_sample_pack_from_mapping(
    value: Mapping[str, Any],
) -> NotebookUsabilityInteractionRegressionSamplePack:
    return _notebook_dataclass_from_mapping(NotebookUsabilityInteractionRegressionSamplePack, value)


def hala_notebook_hardware_promotion_evaluation_from_mapping(
    value: Mapping[str, Any],
) -> NotebookHardwarePromotionEvaluation:
    return _notebook_dataclass_from_mapping(NotebookHardwarePromotionEvaluation, value)


def hala_notebook_workspace_route_catalog_from_mapping(
    value: Mapping[str, Any],
) -> NotebookWorkspaceRouteCatalog:
    return _notebook_dataclass_from_mapping(NotebookWorkspaceRouteCatalog, value)


def hala_notebook_foundation_packet_from_mapping(value: Mapping[str, Any]) -> NotebookFoundationPacket:
    return _notebook_dataclass_from_mapping(NotebookFoundationPacket, value)


def hala_notebook_foundation_freeze_readiness_report_from_mapping(
    value: Mapping[str, Any],
) -> NotebookFoundationFreezeReadinessReport:
    return _notebook_dataclass_from_mapping(NotebookFoundationFreezeReadinessReport, value)


def hala_notebook_workspace_entry_from_mapping(value: Mapping[str, Any]) -> NotebookWorkspaceEntry:
    return _notebook_dataclass_from_mapping(NotebookWorkspaceEntry, value)


def hala_notebook_shell_workspace_bridge_from_mapping(
    value: Mapping[str, Any],
) -> NotebookShellWorkspaceBridge:
    return _notebook_dataclass_from_mapping(NotebookShellWorkspaceBridge, value)


def hala_notebook_workspace_bundle_from_mapping(value: Mapping[str, Any]) -> NotebookWorkspaceBundle:
    return _notebook_dataclass_from_mapping(NotebookWorkspaceBundle, value)


def hala_notebook_foundation_bundle_from_mapping(value: Mapping[str, Any]) -> NotebookFoundationBundle:
    return _notebook_dataclass_from_mapping(NotebookFoundationBundle, value)


def _notebook_top_level_asset_type(
    value: Mapping[str, Any],
    *,
    asset_id_or_path: str | Path | None = None,
) -> Any:
    requested = str(asset_id_or_path).replace("\\", "/") if asset_id_or_path is not None else ""
    requested_path = Path(requested)
    if requested and not requested_path.suffix:
        if requested in {"asset_manifest"}:
            return Dict[str, str]
        if requested in {"foundation_packet"}:
            return NotebookFoundationPacket
        if requested in {"foundation_bundle"}:
            return NotebookFoundationBundle
        if requested in {"foundation_freeze_readiness_report"}:
            return NotebookFoundationFreezeReadinessReport
        if requested in {
            "workspace_entry",
            "desktop_shell.workspace/notebook_workspace_entry",
        }:
            return NotebookWorkspaceEntry
        if requested in {
            "workspace_route_catalog",
            "desktop_shell.workspace/notebook_workspace_routes",
        }:
            return NotebookWorkspaceRouteCatalog
        if requested in {
            "notebook_kernel_teaching_sample",
            "script_engineering_reproduction_experiment",
            "interactive_usability_regression_pack",
        }:
            return NotebookUsabilityInteractionRegressionSamplePack
        if requested in {"hardware_promotion_evaluation"}:
            return NotebookHardwarePromotionEvaluation
        if requested.startswith("workspace_session_result_object_pack:"):
            return NotebookWorkspaceSessionResultObjectPack
        if requested.startswith("execution_recovery_cache_pack:"):
            return NotebookExecutionRecoveryCachePack
        if requested.startswith("workspace_bundle:"):
            return NotebookWorkspaceBundle
        if requested.startswith("shell_workspace_bridge:"):
            return NotebookShellWorkspaceBridge
        if requested.startswith("reference_ipynb:"):
            return Dict[str, Any]
        if requested.startswith("notebook_session_object:"):
            return NotebookSessionObject
        if requested.startswith("cell_execution_trace:"):
            return NotebookCellExecutionTrace
        if requested.startswith("variable_snapshot:"):
            return NotebookVariableSnapshot
        if requested.startswith("recovery_record:"):
            return NotebookRecoveryRecord

    if requested.endswith("asset_manifest.json"):
        return Dict[str, str]
    if requested.endswith("foundation_packet.json"):
        return NotebookFoundationPacket
    if requested.endswith("foundation_bundle.json"):
        return NotebookFoundationBundle
    if requested.endswith("foundation_freeze_readiness_report.json"):
        return NotebookFoundationFreezeReadinessReport
    if requested.endswith("workspace_entry/notebook_workspace_entry.json"):
        return NotebookWorkspaceEntry
    if requested.endswith("workspace_entry/notebook_workspace_routes.json"):
        return NotebookWorkspaceRouteCatalog
    if requested.endswith(".ipynb") or "/reference_ipynb/" in requested:
        return Dict[str, Any]
    if "/workspace_session_result_packs/" in requested:
        return NotebookWorkspaceSessionResultObjectPack
    if "/execution_recovery_cache_packs/" in requested:
        return NotebookExecutionRecoveryCachePack
    if "/workspace_bundles/" in requested:
        return NotebookWorkspaceBundle
    if "/shell_workspace_bridges/" in requested:
        return NotebookShellWorkspaceBridge
    if "/performance_profiles/hardware_promotion_evaluation.json" in requested:
        return NotebookHardwarePromotionEvaluation
    if any(segment in requested for segment in ("/teaching_samples/", "/research_samples/", "/regression_samples/")):
        return NotebookUsabilityInteractionRegressionSamplePack

    keys = set(value)
    if {
        "foundation_bundle",
        "workspace_entry",
        "workspace_route_catalog",
    } <= keys and all(isinstance(item, str) for item in value.values()):
        return Dict[str, str]
    if {"metadata", "cells", "nbformat", "nbformat_minor"} <= keys:
        return Dict[str, Any]
    if {"session_object", "execution_traces", "variable_snapshots", "workflow_outputs", "diagnostics"} <= keys:
        return NotebookWorkspaceSessionResultObjectPack
    if {"session_id", "execution_traces", "variable_snapshots", "recovery_record", "debug_profile_id", "diagnostics"} <= keys:
        return NotebookExecutionRecoveryCachePack
    if {
        "session_id",
        "notebook_path",
        "kernel_name",
        "kernel_language",
        "execution_profile_id",
        "debug_profile_id",
        "cell_order",
        "workspace_targets",
    } <= keys:
        return NotebookSessionObject
    if {
        "session_id",
        "cell_id",
        "execution_index",
        "runtime_status",
        "error_domain",
        "started_at_ns",
        "finished_at_ns",
        "duration_ms",
        "input_summary",
        "referenced_snapshot_ids",
    } <= keys:
        return NotebookCellExecutionTrace
    if {
        "session_id",
        "snapshot_id",
        "variable_name",
        "runtime_status",
        "storage_kind",
        "shape",
        "dtype",
        "preview",
        "descriptor",
    } <= keys:
        return NotebookVariableSnapshot
    if {
        "record_id",
        "session_id",
        "resume_token",
        "trigger",
        "runtime_status",
        "error_domain",
        "restored_cell_ids",
        "snapshot_ids",
        "clean_shutdown",
        "cache_asset_path",
    } <= keys:
        return NotebookRecoveryRecord
    if {"workspace_result_pack", "recovery_cache_pack"} <= keys:
        return NotebookUsabilityInteractionRegressionSamplePack
    if {"workspace_session_payload", "active_context_payload", "layout_payload", "result_dock_payload"} <= keys:
        return NotebookShellWorkspaceBridge
    if {"sample_validation", "sample_acceptance", "shell_workspace_bridge", "workspace_bundle"} <= keys:
        return NotebookWorkspaceBundle
    if {
        "current_stage",
        "foundation_ready",
        "native_runtime_pending",
        "public_capabilities",
        "first_usable_blockers",
        "ipynb_import_export_bridge_exit_condition",
        "reference_threshold_semantics",
        "diagnostics",
    } <= keys:
        return NotebookFoundationFreezeReadinessReport
    if {"sample_acceptance", "shell_workspace_bridges", "validation"} <= keys:
        return NotebookFoundationBundle
    if {"catalog_id", "routes", "registry_bindings", "has_minimum_integration_set"} <= keys:
        return NotebookWorkspaceRouteCatalog
    if {"entry_id", "foundation_packet", "regression_samples"} <= keys:
        return NotebookWorkspaceEntry
    if {"promotion_candidates", "exit_rule"} <= keys:
        return NotebookHardwarePromotionEvaluation
    if {"surface_packet", "formal_objects", "acceptance_gates"} <= keys:
        return NotebookFoundationPacket
    raise KeyError("unable to determine notebook formal asset type from mapping")


def hala_notebook_formal_asset_from_mapping(
    value: Mapping[str, Any],
    *,
    asset_id_or_path: str | Path | None = None,
) -> Any:
    asset_type = _notebook_top_level_asset_type(value, asset_id_or_path=asset_id_or_path)
    if _notebook_is_dataclass_type(asset_type):
        return _notebook_dataclass_from_mapping(asset_type, value)
    return _notebook_value_from_annotation(asset_type, value)


def hala_notebook_formal_asset_from_json(
    value: str | bytes | bytearray,
    *,
    asset_id_or_path: str | Path | None = None,
) -> Any:
    if isinstance(value, (bytes, bytearray)):
        value = value.decode("utf-8")
    asset_mapping = json.loads(value)
    if not isinstance(asset_mapping, MappingABC):
        raise TypeError(
            "expected top-level notebook formal asset object in JSON payload"
        )
    return hala_notebook_formal_asset_from_mapping(
        asset_mapping,
        asset_id_or_path=asset_id_or_path,
    )


def hala_notebook_load_typed_formal_asset(asset_id_or_path: str | Path) -> Any:
    asset_mapping = hala_notebook_load_formal_asset(asset_id_or_path)
    return hala_notebook_formal_asset_from_mapping(asset_mapping, asset_id_or_path=asset_id_or_path)


def _notebook_validation_record(
    code: str,
    severity: DiagnosticSeverity,
    message: str,
    **context: Any,
) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=severity, message=message, context=context)


def _notebook_stable_uuid(label: str) -> str:
    digest = hashlib.md5(label.encode("utf-8")).hexdigest()
    return f"{digest[:8]}-{digest[8:12]}-{digest[12:16]}-{digest[16:20]}-{digest[20:32]}"


def _notebook_compact_json(value: Any) -> str:
    return json.dumps(_plain_value(value), ensure_ascii=False, sort_keys=True, separators=(",", ":"))


def _notebook_canonical_surface_name(surface: str) -> str:
    mapping = {
        "desktop_shell.workspace": "desktop_shell.workspace",
        "desktop_workspace": "desktop_shell.workspace",
        "task_scheduler": "unified_task_scheduler",
        "unified_task_scheduler": "unified_task_scheduler",
        "project_space": "project_space",
    }
    try:
        return mapping[str(surface)]
    except KeyError as exc:
        raise KeyError(f"unsupported notebook workspace surface: {surface}") from exc


def _notebook_asset_lookup_table() -> Dict[str, Path]:
    lookup = dict(_NOTEBOOK_RESOURCE_FILES)
    lookup.update(_NOTEBOOK_LOGICAL_ASSET_ALIASES)
    for name in hala_notebook_workspace_bundle_names():
        lookup[_notebook_workspace_result_pack_asset_id(name)] = _notebook_workspace_result_pack_resource_path(name)
        lookup[_notebook_recovery_cache_pack_asset_id(name)] = _notebook_recovery_cache_pack_resource_path(name)
        lookup[_notebook_workspace_bundle_asset_id(name)] = _notebook_workspace_bundle_resource_path(name)
        lookup[_notebook_shell_bridge_asset_id(name)] = _notebook_shell_bridge_resource_path(name)
        lookup[_notebook_reference_ipynb_asset_id(name)] = _notebook_reference_ipynb_resource_path(name)
    return lookup


def _notebook_trace_key(trace: NotebookCellExecutionTrace) -> Tuple[str, int]:
    return trace.cell_id, trace.execution_index


def _notebook_snapshot_result_type(snapshot: NotebookVariableSnapshot) -> str:
    if snapshot.storage_kind == "scalar":
        return "Scalar"
    if len(snapshot.shape) == 2:
        return "Table"
    if snapshot.storage_kind in {"dense", "dense_array", "sparse", "sparse_array"}:
        return "Array"
    return "Custom"


def _notebook_snapshot_nbytes(snapshot: NotebookVariableSnapshot) -> int:
    descriptor = dict(snapshot.descriptor)
    raw_nbytes = descriptor.get("nbytes")
    if isinstance(raw_nbytes, int):
        return max(raw_nbytes, 1)
    if isinstance(raw_nbytes, float):
        return max(int(raw_nbytes), 1)
    preview_text = _notebook_compact_json(snapshot.preview)
    return max(len(preview_text.encode("utf-8")), 1)


def _notebook_sample_pack_by_id(sample_pack_id: str) -> NotebookUsabilityInteractionRegressionSamplePack:
    for sample_pack in hala_notebook_regression_sample_packs():
        if sample_pack.sample_pack_id == sample_pack_id:
            return sample_pack
    raise KeyError(f"unknown notebook workspace bundle: {sample_pack_id}")


def _notebook_workspace_route_bindings(
    routes: Sequence[NotebookWorkspaceRoute],
    *,
    workspace_entry_id: str = HALA_NOTEBOOK_WORKSPACE_ENTRY_ID,
) -> Tuple[NotebookWorkspaceRouteBinding, ...]:
    return tuple(
        NotebookWorkspaceRouteBinding(
            route_id=route.route_id,
            entry_id=workspace_entry_id,
            surface_name=route.target_surface,
            canonical_surface=route.canonical_surface,
            logical_asset=route.logical_asset,
            object_type=route.object_type,
            frozen_entry_id=route.frozen_entry_id,
            public_surface=route.public_surface,
            version_tag=route.version_tag,
        )
        for route in routes
    )


def _notebook_workspace_route_catalog_from_routes(
    routes: Sequence[NotebookWorkspaceRoute],
    *,
    workspace_entry_id: str = HALA_NOTEBOOK_WORKSPACE_ENTRY_ID,
) -> NotebookWorkspaceRouteCatalog:
    active_routes = tuple(routes)
    present_surfaces = tuple(
        canonical_surface
        for canonical_surface in dict.fromkeys(route.canonical_surface for route in active_routes)
    )
    missing_surfaces = tuple(
        surface
        for surface in _NOTEBOOK_CANONICAL_INTEGRATION_TARGETS
        if surface not in present_surfaces
    )
    return NotebookWorkspaceRouteCatalog(
        catalog_id=HALA_NOTEBOOK_WORKSPACE_ROUTE_CATALOG,
        workspace_entry_id=workspace_entry_id,
        minimum_integration_targets=_NOTEBOOK_INTEGRATION_TARGETS,
        minimum_canonical_surfaces=_NOTEBOOK_CANONICAL_INTEGRATION_TARGETS,
        routes=active_routes,
        registry_bindings=_notebook_workspace_route_bindings(
            active_routes,
            workspace_entry_id=workspace_entry_id,
        ),
        route_count=len(active_routes),
        canonical_surface_count=len(present_surfaces),
        present_surfaces=present_surfaces,
        missing_surfaces=missing_surfaces,
        has_minimum_integration_set=not missing_surfaces,
    )


def _notebook_formal_asset_payload(asset_id: str) -> Any:
    from hala.notebook.ipynb import sample_pack_to_ipynb

    asset_builders = {
        "asset_manifest": hala_notebook_asset_manifest,
        "foundation_packet": hala_notebook_foundation_packet,
        "foundation_bundle": hala_notebook_foundation_bundle,
        "foundation_freeze_readiness_report": hala_notebook_foundation_freeze_readiness_report,
        "workspace_entry": hala_notebook_workspace_entry,
        "workspace_route_catalog": hala_notebook_workspace_route_catalog,
        "desktop_shell.workspace/notebook_workspace_entry": hala_notebook_workspace_entry,
        "desktop_shell.workspace/notebook_workspace_routes": hala_notebook_workspace_route_catalog,
        "notebook_kernel_teaching_sample": hala_notebook_teaching_sample_pack,
        "script_engineering_reproduction_experiment": hala_notebook_research_reproduction_sample_pack,
        "interactive_usability_regression_pack": hala_notebook_interactive_usability_regression_pack,
        "hardware_promotion_evaluation": hala_notebook_hardware_promotion_evaluation,
    }
    if asset_id in asset_builders:
        return asset_builders[asset_id]()
    if asset_id.startswith("workspace_session_result_object_pack:"):
        return hala_notebook_workspace_session_result_object_pack(asset_id.split(":", 1)[1])
    if asset_id.startswith("execution_recovery_cache_pack:"):
        return hala_notebook_execution_recovery_cache_pack(asset_id.split(":", 1)[1])
    if asset_id.startswith("workspace_bundle:"):
        return hala_notebook_workspace_bundle(asset_id.split(":", 1)[1])
    if asset_id.startswith("shell_workspace_bridge:"):
        return hala_notebook_shell_workspace_bridge(asset_id.split(":", 1)[1])
    if asset_id.startswith("reference_ipynb:"):
        return sample_pack_to_ipynb(asset_id.split(":", 1)[1])
    if asset_id.startswith("notebook_session_object:"):
        sample_pack = _notebook_sample_pack_by_id(asset_id.split(":", 1)[1])
        return sample_pack.workspace_result_pack.session_object
    if asset_id.startswith("recovery_record:"):
        sample_pack = _notebook_sample_pack_by_id(asset_id.split(":", 1)[1])
        return sample_pack.recovery_cache_pack.recovery_record
    if asset_id.startswith("cell_execution_trace:"):
        _, sample_pack_id, trace_key = asset_id.split(":", 2)
        cell_id, execution_index_text = trace_key.rsplit("#", 1)
        execution_index = int(execution_index_text)
        sample_pack = _notebook_sample_pack_by_id(sample_pack_id)
        for trace in sample_pack.recovery_cache_pack.execution_traces:
            if trace.cell_id == cell_id and trace.execution_index == execution_index:
                return trace
        raise KeyError(f"unknown notebook execution trace asset: {asset_id}")
    if asset_id.startswith("variable_snapshot:"):
        _, sample_pack_id, snapshot_id = asset_id.split(":", 2)
        sample_pack = _notebook_sample_pack_by_id(sample_pack_id)
        for snapshot in sample_pack.recovery_cache_pack.variable_snapshots:
            if snapshot.snapshot_id == snapshot_id:
                return snapshot
        raise KeyError(f"unknown notebook variable snapshot asset: {asset_id}")
    raise KeyError(f"unsupported notebook asset id: {asset_id}")


@lru_cache(maxsize=1)
def hala_notebook_workspace_routes() -> Tuple[NotebookWorkspaceRoute, ...]:
    return tuple(
        NotebookWorkspaceRoute(
            route_id=str(item["route_id"]),
            target_surface=str(item["target_surface"]),
            canonical_surface=_notebook_canonical_surface_name(str(item["target_surface"])),
            logical_asset=str(item["logical_asset"]),
            frozen_entry_id=str(item["frozen_entry_id"]),
            object_type=str(item["object_type"]),
            public_surface=bool(item.get("public_surface", True)),
        )
        for item in _NOTEBOOK_WORKSPACE_ROUTE_SPECS
    )


@lru_cache(maxsize=1)
def hala_notebook_workspace_route_catalog() -> NotebookWorkspaceRouteCatalog:
    return _notebook_workspace_route_catalog_from_routes(hala_notebook_workspace_routes())


_NOTEBOOK_ROUTE_REGISTRATION_ARGUMENT_NAMES = (
    "route_id",
    "entry_id",
    "surface_name",
    "logical_asset",
    "object_type",
    "version_tag",
    "public_surface",
)


def _notebook_route_registration_call_kwargs(
    binding: NotebookWorkspaceRouteBinding,
) -> Dict[str, Any]:
    return {
        "route_id": binding.route_id,
        "entry_id": binding.entry_id,
        "surface_name": binding.surface_name,
        "logical_asset": binding.logical_asset,
        "object_type": binding.object_type,
        "version_tag": binding.version_tag,
        "public_surface": binding.public_surface,
    }


def _notebook_signature_accepts_route_registration_kwargs(
    signature: inspect.Signature,
    argument_names: Sequence[str],
) -> bool:
    names = set(argument_names)
    accepts_extra_keywords = False
    accepted_keywords = set()
    for parameter in signature.parameters.values():
        if parameter.kind == inspect.Parameter.VAR_KEYWORD:
            accepts_extra_keywords = True
            continue
        if parameter.kind == inspect.Parameter.POSITIONAL_ONLY:
            if parameter.default is inspect.Signature.empty:
                return False
            continue
        if parameter.kind in (
            inspect.Parameter.POSITIONAL_OR_KEYWORD,
            inspect.Parameter.KEYWORD_ONLY,
        ):
            accepted_keywords.add(parameter.name)
            if parameter.default is inspect.Signature.empty and parameter.name not in names:
                return False
    return accepts_extra_keywords or names <= accepted_keywords


def _notebook_signature_accepts_route_registration_args(
    signature: inspect.Signature,
    argument_count: int,
) -> bool:
    required = 0
    accepted = 0
    for parameter in signature.parameters.values():
        if parameter.kind == inspect.Parameter.VAR_POSITIONAL:
            return True
        if parameter.kind not in (
            inspect.Parameter.POSITIONAL_ONLY,
            inspect.Parameter.POSITIONAL_OR_KEYWORD,
        ):
            continue
        accepted += 1
        if parameter.default is inspect.Signature.empty:
            required += 1
    return required <= argument_count <= accepted


def _notebook_invoke_route_registrar_callable(
    registrar: Any,
    binding: NotebookWorkspaceRouteBinding,
) -> Any:
    binding_payload = binding.to_dict()
    call_kwargs = _notebook_route_registration_call_kwargs(binding)
    call_args = tuple(
        call_kwargs[name] for name in _NOTEBOOK_ROUTE_REGISTRATION_ARGUMENT_NAMES
    )
    try:
        signature = inspect.signature(registrar)
    except (TypeError, ValueError):
        signature = None

    if signature is not None:
        if _notebook_signature_accepts_route_registration_kwargs(
            signature,
            tuple(binding_payload.keys()),
        ):
            return registrar(**binding_payload)
        if _notebook_signature_accepts_route_registration_kwargs(
            signature,
            _NOTEBOOK_ROUTE_REGISTRATION_ARGUMENT_NAMES,
        ):
            return registrar(**call_kwargs)
        if _notebook_signature_accepts_route_registration_args(signature, len(call_args)):
            return registrar(*call_args)

    return registrar(binding_payload)


def _notebook_route_registration_succeeded(result: Any) -> bool:
    if result is None:
        return True
    if isinstance(result, bool):
        return result
    if isinstance(result, int):
        return result == 0
    if isinstance(result, str):
        normalized = result.strip().lower()
        return normalized in {"0", "ok", "shellstatus.ok"}
    if isinstance(result, MappingABC):
        if "ok" in result:
            return _notebook_route_registration_succeeded(result["ok"])
        if "status" in result:
            return _notebook_route_registration_succeeded(result["status"])
        if "name" in result and isinstance(result["name"], str):
            return result["name"].lower() == "ok"
        if "value" in result:
            return _notebook_route_registration_succeeded(result["value"])
        return True

    ok = getattr(result, "ok", None)
    if callable(ok):
        try:
            return bool(ok())
        except TypeError:
            pass

    status = getattr(result, "status", None)
    if callable(status):
        try:
            return _notebook_route_registration_succeeded(status())
        except TypeError:
            pass
    elif status is not None:
        return _notebook_route_registration_succeeded(status)

    name = getattr(result, "name", None)
    if isinstance(name, str):
        return name.lower() == "ok"

    value = getattr(result, "value", None)
    if isinstance(value, int):
        return value == 0

    return True


def hala_notebook_register_workspace_entry_routes(
    registrar: Any | None = None,
) -> NotebookWorkspaceRouteCatalog:
    catalog = hala_notebook_workspace_route_catalog()
    if registrar is None:
        return catalog

    register_route = getattr(registrar, "register_route", None)
    if callable(register_route):
        for binding in catalog.registry_bindings:
            result = register_route(
                binding.route_id,
                binding.entry_id,
                binding.surface_name,
                binding.logical_asset,
                binding.object_type,
                binding.version_tag,
                binding.public_surface,
            )
            if not _notebook_route_registration_succeeded(result):
                raise RuntimeError(
                    "failed to register notebook workspace route "
                    f"{binding.route_id!r} for {binding.surface_name!r}"
                )
        return catalog

    if callable(registrar):
        for binding in catalog.registry_bindings:
            result = _notebook_invoke_route_registrar_callable(registrar, binding)
            if not _notebook_route_registration_succeeded(result):
                raise RuntimeError(
                    "failed to register notebook workspace route "
                    f"{binding.route_id!r} for {binding.surface_name!r}"
                )
        return catalog

    raise TypeError("registrar must be callable or expose register_route(...)")


def _notebook_validate_frozen_object_contract(
    *,
    sample_pack_id: str,
    object_kind: str,
    object_id: str,
    schema_version: int,
    version_tag: str,
    workspace_entry: str,
    scheduler_entry: str,
    project_entry: str,
    diagnostic_tags: Sequence[str],
) -> tuple[bool, tuple[DiagnosticRecord, ...]]:
    diagnostics = []
    valid = True

    if schema_version != HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_OBJECT_SCHEMA_MISMATCH",
                DiagnosticSeverity.WARNING,
                "frozen notebook object does not use the shared schema version",
                sample_pack_id=sample_pack_id,
                object_kind=object_kind,
                object_id=object_id,
                schema_version=schema_version,
                expected_schema_version=HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION,
            )
        )
        valid = False

    if version_tag != HALA_NOTEBOOK_OBJECT_VERSION_TAG:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_OBJECT_VERSION_TAG_MISMATCH",
                DiagnosticSeverity.WARNING,
                "frozen notebook object does not use the shared version semantics tag",
                sample_pack_id=sample_pack_id,
                object_kind=object_kind,
                object_id=object_id,
                version_tag=version_tag,
                expected_version_tag=HALA_NOTEBOOK_OBJECT_VERSION_TAG,
            )
        )
        valid = False

    route_mismatches = []
    if workspace_entry != HALA_NOTEBOOK_WORKSPACE_ENTRY:
        route_mismatches.append(
            {
                "field": "workspace_entry",
                "actual": workspace_entry,
                "expected": HALA_NOTEBOOK_WORKSPACE_ENTRY,
            }
        )
    if scheduler_entry != HALA_NOTEBOOK_SCHEDULER_ENTRY:
        route_mismatches.append(
            {
                "field": "scheduler_entry",
                "actual": scheduler_entry,
                "expected": HALA_NOTEBOOK_SCHEDULER_ENTRY,
            }
        )
    if project_entry != HALA_NOTEBOOK_PROJECT_ENTRY:
        route_mismatches.append(
            {
                "field": "project_entry",
                "actual": project_entry,
                "expected": HALA_NOTEBOOK_PROJECT_ENTRY,
            }
        )
    if route_mismatches:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_OBJECT_ROUTE_MISMATCH",
                DiagnosticSeverity.WARNING,
                "frozen notebook object is not routed through the shared workspace, scheduler, and project entrypoints",
                sample_pack_id=sample_pack_id,
                object_kind=object_kind,
                object_id=object_id,
                route_mismatches=route_mismatches,
            )
        )
        valid = False

    invalid_diagnostic_tags = sorted(set(diagnostic_tags) - set(_NOTEBOOK_DIAGNOSTIC_TAGS))
    if invalid_diagnostic_tags:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_OBJECT_DIAGNOSTIC_TAG_INVALID",
                DiagnosticSeverity.WARNING,
                "frozen notebook object carries diagnostic tags outside the shared runtime diagnostic tag set",
                sample_pack_id=sample_pack_id,
                object_kind=object_kind,
                object_id=object_id,
                invalid_diagnostic_tags=invalid_diagnostic_tags,
                expected_diagnostic_tags=list(_NOTEBOOK_DIAGNOSTIC_TAGS),
            )
        )
        valid = False

    return valid, tuple(diagnostics)


def _notebook_runtime_status_is_shared(runtime_status: str) -> bool:
    status = str(runtime_status)
    if status in _NOTEBOOK_RUNTIME_STATUS_ALLOWLIST:
        return True
    if status.startswith(_NOTEBOOK_PRIVATE_RUNTIME_PREFIXES):
        return False
    return status.startswith(_NOTEBOOK_RUNTIME_STATUS_PREFIXES)


def _notebook_error_domain_is_shared(error_domain: str) -> bool:
    domain = str(error_domain)
    return domain.startswith(_NOTEBOOK_ERROR_DOMAIN_PREFIX) and not domain.startswith(
        _NOTEBOOK_PRIVATE_ERROR_DOMAIN_PREFIXES
    )


def _notebook_validate_runtime_error_model_contract(
    *,
    sample_pack_id: str,
    object_kind: str,
    object_id: str,
    runtime_status: str,
    error_domain: Optional[str] = None,
) -> tuple[bool, tuple[DiagnosticRecord, ...]]:
    diagnostics = []
    valid = True

    if not _notebook_runtime_status_is_shared(runtime_status):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_RUNTIME_STATUS_INVALID",
                DiagnosticSeverity.WARNING,
                "frozen notebook object runtime status is outside the shared runtime status namespace",
                sample_pack_id=sample_pack_id,
                object_kind=object_kind,
                object_id=object_id,
                runtime_status=runtime_status,
                expected_runtime_status_namespace=[
                    *_NOTEBOOK_RUNTIME_STATUS_ALLOWLIST,
                    *[f"{prefix}*" for prefix in _NOTEBOOK_RUNTIME_STATUS_PREFIXES],
                ],
            )
        )
        valid = False

    if error_domain is not None and not _notebook_error_domain_is_shared(error_domain):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_ERROR_DOMAIN_INVALID",
                DiagnosticSeverity.WARNING,
                "frozen notebook object error domain is outside the shared runtime error-domain namespace",
                sample_pack_id=sample_pack_id,
                object_kind=object_kind,
                object_id=object_id,
                error_domain=error_domain,
                expected_error_domain_namespace=f"{_NOTEBOOK_ERROR_DOMAIN_PREFIX}*",
            )
        )
        valid = False

    return valid, tuple(diagnostics)


def _notebook_validate_pack_route_contract(
    *,
    sample_pack_id: str,
    pack_kind: str,
    asset_path: str,
    schema_version: int,
    version_tag: str,
    workspace_entry: str,
    scheduler_entry: str,
    project_entry: str,
) -> tuple[bool, tuple[DiagnosticRecord, ...]]:
    diagnostics = []
    valid = True

    version_valid, version_diagnostics = _notebook_validate_schema_and_version_contract(
        validation_prefix="HALA_NOTEBOOK_SAMPLE_PACK",
        object_kind=pack_kind,
        schema_version=schema_version,
        version_tag=version_tag,
        sample_pack_id=sample_pack_id,
        asset_path=asset_path,
    )
    diagnostics.extend(version_diagnostics)
    if not version_valid:
        valid = False

    route_mismatches = []
    if workspace_entry != HALA_NOTEBOOK_WORKSPACE_ENTRY:
        route_mismatches.append(
            {
                "field": "workspace_entry",
                "actual": workspace_entry,
                "expected": HALA_NOTEBOOK_WORKSPACE_ENTRY,
            }
        )
    if scheduler_entry != HALA_NOTEBOOK_SCHEDULER_ENTRY:
        route_mismatches.append(
            {
                "field": "scheduler_entry",
                "actual": scheduler_entry,
                "expected": HALA_NOTEBOOK_SCHEDULER_ENTRY,
            }
        )
    if project_entry != HALA_NOTEBOOK_PROJECT_ENTRY:
        route_mismatches.append(
            {
                "field": "project_entry",
                "actual": project_entry,
                "expected": HALA_NOTEBOOK_PROJECT_ENTRY,
            }
        )
    if route_mismatches:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_PACK_ROUTE_MISMATCH",
                DiagnosticSeverity.WARNING,
                "frozen notebook asset pack is not routed through the shared workspace, scheduler, and project entrypoints",
                sample_pack_id=sample_pack_id,
                pack_kind=pack_kind,
                asset_path=asset_path,
                route_mismatches=route_mismatches,
            )
        )
        valid = False

    return valid, tuple(diagnostics)


def _notebook_validate_top_level_contract(
    *,
    validation_prefix: str,
    object_kind: str,
    packet: str,
    expected_packet: str,
    schema_version: int,
    version_tag: str,
    **context: Any,
) -> tuple[bool, tuple[DiagnosticRecord, ...]]:
    diagnostics = []
    valid = True

    packet_valid, packet_diagnostics = _notebook_validate_packet_contract(
        validation_prefix=validation_prefix,
        object_kind=object_kind,
        packet=packet,
        expected_packet=expected_packet,
        **context,
    )
    diagnostics.extend(packet_diagnostics)
    if not packet_valid:
        valid = False

    version_valid, version_diagnostics = _notebook_validate_schema_and_version_contract(
        validation_prefix=validation_prefix,
        object_kind=object_kind,
        schema_version=schema_version,
        version_tag=version_tag,
        **context,
    )
    diagnostics.extend(version_diagnostics)
    if not version_valid:
        valid = False

    return valid, tuple(diagnostics)


def _notebook_validate_packet_contract(
    *,
    validation_prefix: str,
    object_kind: str,
    packet: str,
    expected_packet: str,
    **context: Any,
) -> tuple[bool, tuple[DiagnosticRecord, ...]]:
    diagnostics = []
    valid = True

    if packet != expected_packet:
        diagnostics.append(
            _notebook_validation_record(
                f"{validation_prefix}_PACKET_INVALID",
                DiagnosticSeverity.WARNING,
                f"{object_kind} does not use the frozen notebook packet id",
                packet=packet,
                expected_packet=expected_packet,
                **context,
            )
        )
        valid = False

    return valid, tuple(diagnostics)


def _notebook_validate_schema_and_version_contract(
    *,
    validation_prefix: str,
    object_kind: str,
    schema_version: int,
    version_tag: str,
    **context: Any,
) -> tuple[bool, tuple[DiagnosticRecord, ...]]:
    diagnostics = []
    valid = True

    if schema_version != HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION:
        diagnostics.append(
            _notebook_validation_record(
                f"{validation_prefix}_SCHEMA_MISMATCH",
                DiagnosticSeverity.WARNING,
                f"{object_kind} does not use the frozen notebook schema version",
                schema_version=schema_version,
                expected_schema_version=HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION,
                **context,
            )
        )
        valid = False

    if version_tag != HALA_NOTEBOOK_OBJECT_VERSION_TAG:
        diagnostics.append(
            _notebook_validation_record(
                f"{validation_prefix}_VERSION_TAG_MISMATCH",
                DiagnosticSeverity.WARNING,
                f"{object_kind} does not use the frozen notebook version tag",
                version_tag=version_tag,
                expected_version_tag=HALA_NOTEBOOK_OBJECT_VERSION_TAG,
                **context,
            )
        )
        valid = False

    return valid, tuple(diagnostics)


def _notebook_validate_foundation_packet_contract(
    foundation_packet: NotebookFoundationPacket,
) -> tuple[bool, tuple[DiagnosticRecord, ...]]:
    diagnostics = []
    valid = True

    packet_valid, packet_diagnostics = _notebook_validate_packet_contract(
        validation_prefix="HALA_NOTEBOOK_FOUNDATION_PACKET",
        object_kind="foundation packet",
        packet=foundation_packet.packet,
        expected_packet=HALA_NOTEBOOK_FOUNDATION_PACKET,
        stage=foundation_packet.stage.value,
    )
    diagnostics.extend(packet_diagnostics)
    if not packet_valid:
        valid = False

    if foundation_packet.version_semantics != HALA_NOTEBOOK_OBJECT_VERSION_TAG:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_FOUNDATION_PACKET_VERSION_SEMANTICS_MISMATCH",
                DiagnosticSeverity.WARNING,
                "foundation packet does not use the frozen notebook version semantics tag",
                version_semantics=foundation_packet.version_semantics,
                expected_version_semantics=HALA_NOTEBOOK_OBJECT_VERSION_TAG,
            )
        )
        valid = False

    return valid, tuple(diagnostics)


def _notebook_validate_workspace_route_catalog_contract(
    route_catalog: NotebookWorkspaceRouteCatalog,
) -> tuple[bool, tuple[DiagnosticRecord, ...]]:
    diagnostics = []
    valid = True

    if route_catalog.catalog_id != HALA_NOTEBOOK_WORKSPACE_ROUTE_CATALOG:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_ROUTE_CATALOG_ID_INVALID",
                DiagnosticSeverity.WARNING,
                "workspace route catalog does not use the frozen notebook route catalog identifier",
                catalog_id=route_catalog.catalog_id,
                expected_catalog_id=HALA_NOTEBOOK_WORKSPACE_ROUTE_CATALOG,
            )
        )
        valid = False

    version_valid, version_diagnostics = _notebook_validate_schema_and_version_contract(
        validation_prefix="HALA_NOTEBOOK_WORKSPACE_ROUTE_CATALOG",
        object_kind="workspace route catalog",
        schema_version=route_catalog.schema_version,
        version_tag=route_catalog.version_tag,
        catalog_id=route_catalog.catalog_id,
    )
    diagnostics.extend(version_diagnostics)
    if not version_valid:
        valid = False

    return valid, tuple(diagnostics)


def _notebook_validate_hardware_promotion_evaluation_contract(
    evaluation: NotebookHardwarePromotionEvaluation,
) -> tuple[bool, tuple[DiagnosticRecord, ...]]:
    return _notebook_validate_top_level_contract(
        validation_prefix="HALA_NOTEBOOK_HARDWARE_EVALUATION",
        object_kind="hardware promotion evaluation",
        packet=evaluation.packet,
        expected_packet=HALA_NOTEBOOK_HARDWARE_EVALUATION_PACKET,
        schema_version=evaluation.schema_version,
        version_tag=evaluation.version_tag,
        asset_path=evaluation.asset_path,
    )


def _notebook_validate_foundation_freeze_readiness_report_contract(
    report: NotebookFoundationFreezeReadinessReport,
) -> tuple[bool, tuple[DiagnosticRecord, ...]]:
    diagnostics = []
    valid = True

    if report.report_id != "foundation_freeze_readiness_report":
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_ID_INVALID",
                DiagnosticSeverity.WARNING,
                "foundation freeze readiness report does not use the frozen report identifier",
                report_id=report.report_id,
                expected_report_id="foundation_freeze_readiness_report",
            )
        )
        valid = False

    packet_valid, packet_diagnostics = _notebook_validate_packet_contract(
        validation_prefix="HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT",
        object_kind="foundation freeze readiness report",
        packet=report.packet,
        expected_packet=HALA_NOTEBOOK_FOUNDATION_PACKET,
        report_id=report.report_id,
    )
    diagnostics.extend(packet_diagnostics)
    if not packet_valid:
        valid = False

    return valid, tuple(diagnostics)


def _notebook_validate_session_workspace_targets(
    sample_pack_id: str,
    session_object: NotebookSessionObject,
) -> tuple[bool, tuple[DiagnosticRecord, ...]]:
    if set(session_object.workspace_targets) == set(_NOTEBOOK_INTEGRATION_TARGETS):
        return True, ()

    return (
        False,
        (
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_SESSION_TARGET_MISMATCH",
                DiagnosticSeverity.WARNING,
                "notebook session object workspace targets do not match the frozen integration target set",
                sample_pack_id=sample_pack_id,
                session_id=session_object.session_id,
                workspace_targets=list(session_object.workspace_targets),
                expected_workspace_targets=list(_NOTEBOOK_INTEGRATION_TARGETS),
            ),
        ),
    )


def hala_notebook_validate_sample_pack(
    sample_pack: NotebookUsabilityInteractionRegressionSamplePack,
) -> NotebookValidationReport:
    diagnostics = []
    valid = True
    session_object = sample_pack.workspace_result_pack.session_object
    recovery_cache_pack = sample_pack.recovery_cache_pack
    workflow_map = {workflow.workflow_id: workflow for workflow in hala_notebook_workflow_contracts()}
    acceptance_gate_ids = {gate.gate_id for gate in hala_notebook_acceptance_gates()}
    internal_validation_capability_ids = {
        contract.capability_id
        for contract in hala_notebook_capability_contracts()
        if contract.commitment is NotebookCommitmentLevel.INTERNAL_VALIDATION
    }
    session_snapshot_ids = {snapshot.snapshot_id for snapshot in sample_pack.workspace_result_pack.variable_snapshots}
    recovery_snapshot_ids = {snapshot.snapshot_id for snapshot in recovery_cache_pack.variable_snapshots}
    session_trace_keys = {_notebook_trace_key(trace) for trace in sample_pack.workspace_result_pack.execution_traces}
    recovery_trace_keys = {_notebook_trace_key(trace) for trace in recovery_cache_pack.execution_traces}
    object_valid, object_diagnostics = _notebook_validate_frozen_object_contract(
        sample_pack_id=sample_pack.sample_pack_id,
        object_kind="notebook_session_object",
        object_id=session_object.session_id,
        schema_version=session_object.schema_version,
        version_tag=session_object.version_tag,
        workspace_entry=session_object.workspace_entry,
        scheduler_entry=session_object.scheduler_entry,
        project_entry=session_object.project_entry,
        diagnostic_tags=session_object.diagnostic_tags,
    )
    diagnostics.extend(object_diagnostics)
    if not object_valid:
        valid = False

    target_valid, target_diagnostics = _notebook_validate_session_workspace_targets(
        sample_pack.sample_pack_id,
        session_object,
    )
    diagnostics.extend(target_diagnostics)
    if not target_valid:
        valid = False

    if sample_pack.reference_profile not in _NOTEBOOK_REFERENCE_PROFILES:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_REFERENCE_PROFILE_INVALID",
                DiagnosticSeverity.WARNING,
                "sample pack reference profile is not part of the frozen notebook reference profile set",
                sample_pack_id=sample_pack.sample_pack_id,
                reference_profile=sample_pack.reference_profile,
                expected_reference_profiles=list(_NOTEBOOK_REFERENCE_PROFILES),
            )
        )
        valid = False
    elif sample_pack.reference_profile not in internal_validation_capability_ids:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_REFERENCE_PROFILE_UNBOUND",
                DiagnosticSeverity.WARNING,
                "sample pack reference profile is not backed by an internal validation capability contract",
                sample_pack_id=sample_pack.sample_pack_id,
                reference_profile=sample_pack.reference_profile,
                internal_validation_capabilities=sorted(internal_validation_capability_ids),
            )
        )
        valid = False

    if sample_pack.workflow_id not in workflow_map:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_WORKFLOW_MISSING",
                DiagnosticSeverity.WARNING,
                "sample pack references an unknown frozen workflow",
                sample_pack_id=sample_pack.sample_pack_id,
                workflow_id=sample_pack.workflow_id,
            )
        )
        valid = False
    else:
        workflow = workflow_map[sample_pack.workflow_id]
        actual_outputs = set(sample_pack.workspace_result_pack.workflow_outputs)
        actual_outputs.add(sample_pack.workspace_result_pack.asset_path)
        actual_outputs.add(sample_pack.recovery_cache_pack.asset_path)
        actual_outputs.add(sample_pack.asset_path)
        if not set(workflow.produced_assets).issubset(actual_outputs):
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_SAMPLE_WORKFLOW_OUTPUT_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "sample pack workflow outputs do not cover the frozen workflow contract",
                    sample_pack_id=sample_pack.sample_pack_id,
                    workflow_id=sample_pack.workflow_id,
                    expected_outputs=list(workflow.produced_assets),
                    actual_outputs=sorted(actual_outputs),
                )
            )
            valid = False

    missing_gate_ids = sorted(set(sample_pack.required_gate_ids) - acceptance_gate_ids)
    if missing_gate_ids:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_GATE_MISSING",
                DiagnosticSeverity.WARNING,
                "sample pack references acceptance gates that are not frozen",
                sample_pack_id=sample_pack.sample_pack_id,
                missing_gate_ids=missing_gate_ids,
            )
        )
        valid = False

    if session_object.active_cell_id is not None and session_object.active_cell_id not in set(session_object.cell_order):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_ACTIVE_CELL_INVALID",
                DiagnosticSeverity.WARNING,
                "sample pack active cell is not present in the frozen cell order",
                sample_pack_id=sample_pack.sample_pack_id,
                active_cell_id=session_object.active_cell_id,
            )
        )
        valid = False

    if sample_pack.workspace_result_pack.workspace_entry != HALA_NOTEBOOK_WORKSPACE_ENTRY:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_WORKSPACE_ENTRY_INVALID",
                DiagnosticSeverity.WARNING,
                "sample pack workspace result pack is not routed through the frozen workspace entry",
                sample_pack_id=sample_pack.sample_pack_id,
                workspace_entry=sample_pack.workspace_result_pack.workspace_entry,
            )
        )
        valid = False

    workspace_pack_valid, workspace_pack_diagnostics = _notebook_validate_pack_route_contract(
        sample_pack_id=sample_pack.sample_pack_id,
        pack_kind="workspace_session_result_object_pack",
        asset_path=sample_pack.workspace_result_pack.asset_path,
        schema_version=sample_pack.workspace_result_pack.schema_version,
        version_tag=sample_pack.workspace_result_pack.version_tag,
        workspace_entry=sample_pack.workspace_result_pack.workspace_entry,
        scheduler_entry=sample_pack.workspace_result_pack.scheduler_entry,
        project_entry=sample_pack.workspace_result_pack.project_entry,
    )
    diagnostics.extend(workspace_pack_diagnostics)
    if not workspace_pack_valid:
        valid = False

    recovery_pack_valid, recovery_pack_diagnostics = _notebook_validate_pack_route_contract(
        sample_pack_id=sample_pack.sample_pack_id,
        pack_kind="execution_recovery_cache_pack",
        asset_path=recovery_cache_pack.asset_path,
        schema_version=recovery_cache_pack.schema_version,
        version_tag=recovery_cache_pack.version_tag,
        workspace_entry=recovery_cache_pack.workspace_entry,
        scheduler_entry=recovery_cache_pack.scheduler_entry,
        project_entry=recovery_cache_pack.project_entry,
    )
    diagnostics.extend(recovery_pack_diagnostics)
    if not recovery_pack_valid:
        valid = False

    if recovery_cache_pack.session_id != session_object.session_id:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_SESSION_MISMATCH",
                DiagnosticSeverity.WARNING,
                "recovery cache pack session id does not match the notebook session object",
                sample_pack_id=sample_pack.sample_pack_id,
                workspace_session_id=session_object.session_id,
                recovery_session_id=recovery_cache_pack.session_id,
            )
        )
        valid = False

    if session_trace_keys != recovery_trace_keys:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_TRACE_MISMATCH",
                DiagnosticSeverity.WARNING,
                "workspace and recovery packs do not carry the same execution traces",
                sample_pack_id=sample_pack.sample_pack_id,
                workspace_trace_count=len(session_trace_keys),
                recovery_trace_count=len(recovery_trace_keys),
            )
        )
        valid = False

    if session_snapshot_ids != recovery_snapshot_ids:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_SNAPSHOT_MISMATCH",
                DiagnosticSeverity.WARNING,
                "workspace and recovery packs do not carry the same variable snapshots",
                sample_pack_id=sample_pack.sample_pack_id,
                workspace_snapshot_count=len(session_snapshot_ids),
                recovery_snapshot_count=len(recovery_snapshot_ids),
            )
        )
        valid = False

    for trace in sample_pack.workspace_result_pack.execution_traces:
        object_valid, object_diagnostics = _notebook_validate_frozen_object_contract(
            sample_pack_id=sample_pack.sample_pack_id,
            object_kind="cell_execution_trace",
            object_id=f"{trace.cell_id}#{trace.execution_index}",
            schema_version=trace.schema_version,
            version_tag=trace.version_tag,
            workspace_entry=trace.workspace_entry,
            scheduler_entry=trace.scheduler_entry,
            project_entry=trace.project_entry,
            diagnostic_tags=trace.diagnostic_tags,
        )
        diagnostics.extend(object_diagnostics)
        if not object_valid:
            valid = False
        runtime_valid, runtime_diagnostics = _notebook_validate_runtime_error_model_contract(
            sample_pack_id=sample_pack.sample_pack_id,
            object_kind="cell_execution_trace",
            object_id=f"{trace.cell_id}#{trace.execution_index}",
            runtime_status=trace.runtime_status,
            error_domain=trace.error_domain,
        )
        diagnostics.extend(runtime_diagnostics)
        if not runtime_valid:
            valid = False
        if trace.session_id != session_object.session_id:
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_SAMPLE_TRACE_SESSION_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "execution trace session id does not match the notebook session object",
                    sample_pack_id=sample_pack.sample_pack_id,
                    cell_id=trace.cell_id,
                    trace_session_id=trace.session_id,
                    session_id=session_object.session_id,
                )
            )
            valid = False
        if trace.cell_id not in set(session_object.cell_order):
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_SAMPLE_TRACE_CELL_MISSING",
                    DiagnosticSeverity.WARNING,
                    "execution trace references a cell that is not present in the frozen session object",
                    sample_pack_id=sample_pack.sample_pack_id,
                    cell_id=trace.cell_id,
                )
            )
            valid = False
        if not set(trace.referenced_snapshot_ids).issubset(session_snapshot_ids):
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_SAMPLE_TRACE_SNAPSHOT_MISSING",
                    DiagnosticSeverity.WARNING,
                    "execution trace references snapshots that are not present in the frozen sample pack",
                    sample_pack_id=sample_pack.sample_pack_id,
                    cell_id=trace.cell_id,
                    referenced_snapshot_ids=list(trace.referenced_snapshot_ids),
                )
            )
            valid = False

    for snapshot in sample_pack.workspace_result_pack.variable_snapshots:
        object_valid, object_diagnostics = _notebook_validate_frozen_object_contract(
            sample_pack_id=sample_pack.sample_pack_id,
            object_kind="variable_snapshot",
            object_id=snapshot.snapshot_id,
            schema_version=snapshot.schema_version,
            version_tag=snapshot.version_tag,
            workspace_entry=snapshot.workspace_entry,
            scheduler_entry=snapshot.scheduler_entry,
            project_entry=snapshot.project_entry,
            diagnostic_tags=snapshot.diagnostic_tags,
        )
        diagnostics.extend(object_diagnostics)
        if not object_valid:
            valid = False
        runtime_valid, runtime_diagnostics = _notebook_validate_runtime_error_model_contract(
            sample_pack_id=sample_pack.sample_pack_id,
            object_kind="variable_snapshot",
            object_id=snapshot.snapshot_id,
            runtime_status=snapshot.runtime_status,
        )
        diagnostics.extend(runtime_diagnostics)
        if not runtime_valid:
            valid = False
        if snapshot.session_id != session_object.session_id:
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_SAMPLE_SNAPSHOT_SESSION_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "variable snapshot session id does not match the notebook session object",
                    sample_pack_id=sample_pack.sample_pack_id,
                    snapshot_id=snapshot.snapshot_id,
                    snapshot_session_id=snapshot.session_id,
                    session_id=session_object.session_id,
                )
            )
            valid = False

    recovery_record = recovery_cache_pack.recovery_record
    object_valid, object_diagnostics = _notebook_validate_frozen_object_contract(
        sample_pack_id=sample_pack.sample_pack_id,
        object_kind="recovery_record",
        object_id=recovery_record.record_id,
        schema_version=recovery_record.schema_version,
        version_tag=recovery_record.version_tag,
        workspace_entry=recovery_record.workspace_entry,
        scheduler_entry=recovery_record.scheduler_entry,
        project_entry=recovery_record.project_entry,
        diagnostic_tags=recovery_record.diagnostic_tags,
    )
    diagnostics.extend(object_diagnostics)
    if not object_valid:
        valid = False
    runtime_valid, runtime_diagnostics = _notebook_validate_runtime_error_model_contract(
        sample_pack_id=sample_pack.sample_pack_id,
        object_kind="recovery_record",
        object_id=recovery_record.record_id,
        runtime_status=recovery_record.runtime_status,
        error_domain=recovery_record.error_domain,
    )
    diagnostics.extend(runtime_diagnostics)
    if not runtime_valid:
        valid = False
    if recovery_record.session_id != session_object.session_id:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_RECOVERY_SESSION_MISMATCH",
                DiagnosticSeverity.WARNING,
                "recovery record session id does not match the notebook session object",
                sample_pack_id=sample_pack.sample_pack_id,
                recovery_session_id=recovery_record.session_id,
                session_id=session_object.session_id,
            )
        )
        valid = False

    if recovery_record.cache_asset_path != recovery_cache_pack.asset_path:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_RECOVERY_CACHE_ASSET_MISMATCH",
                DiagnosticSeverity.WARNING,
                "recovery record cache asset path does not point at the frozen execution recovery cache pack",
                sample_pack_id=sample_pack.sample_pack_id,
                record_id=recovery_record.record_id,
                cache_asset_path=recovery_record.cache_asset_path,
                expected_cache_asset_path=recovery_cache_pack.asset_path,
            )
        )
        valid = False

    if not set(recovery_record.snapshot_ids).issubset(session_snapshot_ids):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_RECOVERY_SNAPSHOT_MISSING",
                DiagnosticSeverity.WARNING,
                "recovery record references snapshots that are not present in the frozen sample pack",
                sample_pack_id=sample_pack.sample_pack_id,
                snapshot_ids=list(recovery_record.snapshot_ids),
            )
        )
        valid = False

    if not set(recovery_record.restored_cell_ids).issubset(set(session_object.cell_order)):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_RECOVERY_CELL_MISSING",
                DiagnosticSeverity.WARNING,
                "recovery record references restored cells that are not present in the frozen session object",
                sample_pack_id=sample_pack.sample_pack_id,
                restored_cell_ids=list(recovery_record.restored_cell_ids),
            )
        )
        valid = False

    if recovery_cache_pack.debug_profile_id != session_object.debug_profile_id:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_DEBUG_PROFILE_MISMATCH",
                DiagnosticSeverity.WARNING,
                "recovery cache pack debug profile does not match the notebook session object",
                sample_pack_id=sample_pack.sample_pack_id,
                workspace_debug_profile_id=session_object.debug_profile_id,
                recovery_debug_profile_id=recovery_cache_pack.debug_profile_id,
            )
        )
        valid = False

    if not set(sample_pack.expected_diagnostic_tags).issubset(set(_NOTEBOOK_DIAGNOSTIC_TAGS)):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_DIAGNOSTIC_TAG_INVALID",
                DiagnosticSeverity.WARNING,
                "sample pack expected diagnostic tags are not aligned with the frozen notebook diagnostic tags",
                sample_pack_id=sample_pack.sample_pack_id,
                expected_diagnostic_tags=list(sample_pack.expected_diagnostic_tags),
            )
        )
        valid = False

    if valid:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SAMPLE_VALIDATED",
                DiagnosticSeverity.INFO,
                "sample pack satisfies frozen notebook object and workflow invariants",
                sample_pack_id=sample_pack.sample_pack_id,
                workflow_id=sample_pack.workflow_id,
                snapshot_count=len(session_snapshot_ids),
                trace_count=len(session_trace_keys),
            )
        )

    return NotebookValidationReport(
        validation_id=f"sample_pack.{sample_pack.sample_pack_id}",
        valid=valid,
        diagnostics=tuple(diagnostics),
    )


def hala_notebook_validate_workspace_entry(
    workspace_entry: NotebookWorkspaceEntry,
) -> NotebookValidationReport:
    diagnostics = []
    valid = True
    top_level_valid, top_level_diagnostics = _notebook_validate_top_level_contract(
        validation_prefix="HALA_NOTEBOOK_WORKSPACE_ENTRY",
        object_kind="workspace entry",
        packet=workspace_entry.packet,
        expected_packet=HALA_NOTEBOOK_WORKSPACE_PACKET,
        schema_version=workspace_entry.schema_version,
        version_tag=workspace_entry.version_tag,
        entry_id=workspace_entry.entry_id,
    )
    diagnostics.extend(top_level_diagnostics)
    if not top_level_valid:
        valid = False
    foundation_packet_valid, foundation_packet_diagnostics = _notebook_validate_foundation_packet_contract(
        workspace_entry.foundation_packet
    )
    diagnostics.extend(foundation_packet_diagnostics)
    if not foundation_packet_valid:
        valid = False
    route_catalog = workspace_entry.route_catalog
    route_catalog_valid, route_catalog_diagnostics = _notebook_validate_workspace_route_catalog_contract(
        route_catalog
    )
    diagnostics.extend(route_catalog_diagnostics)
    if not route_catalog_valid:
        valid = False
    hardware_evaluation_valid, hardware_evaluation_diagnostics = (
        _notebook_validate_hardware_promotion_evaluation_contract(
            workspace_entry.hardware_promotion_evaluation
        )
    )
    diagnostics.extend(hardware_evaluation_diagnostics)
    if not hardware_evaluation_valid:
        valid = False
    sample_ids = [sample.sample_pack_id for sample in workspace_entry.regression_samples]
    duplicate_sample_ids = sorted({sample_id for sample_id in sample_ids if sample_ids.count(sample_id) > 1})
    reference_profiles = set(workspace_entry.foundation_packet.reference_profiles)
    internal_validation_capabilities = set(workspace_entry.foundation_packet.internal_validation_capabilities)
    route_ids = [route.route_id for route in route_catalog.routes]
    duplicate_route_ids = sorted({route_id for route_id in route_ids if route_ids.count(route_id) > 1})
    target_surfaces = [route.target_surface for route in route_catalog.routes]
    duplicate_target_surfaces = sorted(
        {target_surface for target_surface in target_surfaces if target_surfaces.count(target_surface) > 1}
    )
    canonical_surfaces = tuple(
        canonical_surface
        for canonical_surface in dict.fromkeys(route.canonical_surface for route in route_catalog.routes)
    )
    expected_missing_surfaces = tuple(
        surface
        for surface in _NOTEBOOK_CANONICAL_INTEGRATION_TARGETS
        if surface not in canonical_surfaces
    )
    expected_surface_entries = {
        str(item["target_surface"]): str(item["frozen_entry_id"])
        for item in _NOTEBOOK_WORKSPACE_ROUTE_SPECS
    }

    if workspace_entry.workspace_entry != HALA_NOTEBOOK_WORKSPACE_ENTRY:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_ENTRY_ID_INVALID",
                DiagnosticSeverity.WARNING,
                "workspace entry is not using the frozen notebook workspace route",
                workspace_entry=workspace_entry.workspace_entry,
            )
        )
        valid = False

    if workspace_entry.scheduler_entry != HALA_NOTEBOOK_SCHEDULER_ENTRY:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_SCHEDULER_INVALID",
                DiagnosticSeverity.WARNING,
                "workspace entry is not using the frozen notebook scheduler route",
                scheduler_entry=workspace_entry.scheduler_entry,
            )
        )
        valid = False

    if workspace_entry.project_entry != HALA_NOTEBOOK_PROJECT_ENTRY:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_PROJECT_INVALID",
                DiagnosticSeverity.WARNING,
                "workspace entry is not using the frozen notebook project route",
                project_entry=workspace_entry.project_entry,
            )
        )
        valid = False

    if tuple(workspace_entry.integration_targets) != _NOTEBOOK_INTEGRATION_TARGETS:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_TARGET_MISMATCH",
                DiagnosticSeverity.WARNING,
                "workspace entry integration targets do not match the frozen notebook targets",
                integration_targets=list(workspace_entry.integration_targets),
                expected_targets=list(_NOTEBOOK_INTEGRATION_TARGETS),
            )
        )
        valid = False

    if route_catalog.workspace_entry_id != workspace_entry.entry_id:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_ROUTE_ENTRY_MISMATCH",
                DiagnosticSeverity.WARNING,
                "workspace route catalog is not bound to the frozen notebook workspace entry identifier",
                route_catalog_workspace_entry_id=route_catalog.workspace_entry_id,
                workspace_entry_id=workspace_entry.entry_id,
            )
        )
        valid = False

    if tuple(route_catalog.minimum_integration_targets) != _NOTEBOOK_INTEGRATION_TARGETS:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_ROUTE_TARGET_SET_INVALID",
                DiagnosticSeverity.WARNING,
                "workspace route catalog minimum integration targets do not match the frozen notebook target set",
                route_catalog_targets=list(route_catalog.minimum_integration_targets),
                expected_targets=list(_NOTEBOOK_INTEGRATION_TARGETS),
            )
        )
        valid = False

    if tuple(route_catalog.minimum_canonical_surfaces) != _NOTEBOOK_CANONICAL_INTEGRATION_TARGETS:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_ROUTE_CANONICAL_SET_INVALID",
                DiagnosticSeverity.WARNING,
                "workspace route catalog canonical minimum surfaces do not match the frozen notebook whole-machine minimum set",
                route_catalog_canonical_surfaces=list(route_catalog.minimum_canonical_surfaces),
                expected_canonical_surfaces=list(_NOTEBOOK_CANONICAL_INTEGRATION_TARGETS),
            )
        )
        valid = False

    if len(route_catalog.routes) != len(_NOTEBOOK_WORKSPACE_ROUTE_SPECS):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_ROUTE_COUNT_INVALID",
                DiagnosticSeverity.WARNING,
                "workspace route catalog does not expose exactly the frozen notebook minimum three routes",
                route_count=len(route_catalog.routes),
                expected_route_count=len(_NOTEBOOK_WORKSPACE_ROUTE_SPECS),
            )
        )
        valid = False

    if duplicate_route_ids:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_ROUTE_ID_DUPLICATE",
                DiagnosticSeverity.WARNING,
                "workspace route catalog contains duplicate route identifiers",
                duplicate_route_ids=duplicate_route_ids,
            )
        )
        valid = False

    if duplicate_target_surfaces:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_ROUTE_SURFACE_DUPLICATE",
                DiagnosticSeverity.WARNING,
                "workspace route catalog contains duplicate target surfaces",
                duplicate_target_surfaces=duplicate_target_surfaces,
            )
        )
        valid = False

    for route in route_catalog.routes:
        expected_frozen_entry_id = expected_surface_entries.get(route.target_surface)
        if expected_frozen_entry_id is None:
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_WORKSPACE_ROUTE_SURFACE_UNKNOWN",
                    DiagnosticSeverity.WARNING,
                    "workspace route catalog contains a target surface outside the frozen minimum notebook integration set",
                    route_id=route.route_id,
                    target_surface=route.target_surface,
                )
            )
            valid = False
            continue
        if route.canonical_surface != _notebook_canonical_surface_name(route.target_surface):
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_WORKSPACE_ROUTE_CANONICAL_SURFACE_INVALID",
                    DiagnosticSeverity.WARNING,
                    "workspace route canonical surface does not normalize from the declared route target surface",
                    route_id=route.route_id,
                    target_surface=route.target_surface,
                    canonical_surface=route.canonical_surface,
                )
            )
            valid = False
        if route.frozen_entry_id != expected_frozen_entry_id:
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_WORKSPACE_ROUTE_FROZEN_ENTRY_INVALID",
                    DiagnosticSeverity.WARNING,
                    "workspace route catalog does not preserve the frozen entry identifier for its target surface",
                    route_id=route.route_id,
                    target_surface=route.target_surface,
                    frozen_entry_id=route.frozen_entry_id,
                    expected_frozen_entry_id=expected_frozen_entry_id,
                )
            )
            valid = False
        if not route.logical_asset:
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_WORKSPACE_ROUTE_LOGICAL_ASSET_MISSING",
                    DiagnosticSeverity.WARNING,
                    "workspace route catalog route is missing a logical asset identifier",
                    route_id=route.route_id,
                )
            )
            valid = False

    if route_catalog.route_count != len(route_catalog.routes):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_ROUTE_COUNT_FIELD_MISMATCH",
                DiagnosticSeverity.WARNING,
                "workspace route catalog route_count does not match the number of declared routes",
                route_count=route_catalog.route_count,
                declared_route_count=len(route_catalog.routes),
            )
        )
        valid = False

    if route_catalog.canonical_surface_count != len(canonical_surfaces):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_ROUTE_CANONICAL_COUNT_MISMATCH",
                DiagnosticSeverity.WARNING,
                "workspace route catalog canonical surface count does not match the normalized route surfaces",
                canonical_surface_count=route_catalog.canonical_surface_count,
                normalized_canonical_surface_count=len(canonical_surfaces),
            )
        )
        valid = False

    if tuple(route_catalog.present_surfaces) != canonical_surfaces:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_ROUTE_PRESENT_SURFACES_MISMATCH",
                DiagnosticSeverity.WARNING,
                "workspace route catalog present surfaces do not match the normalized route surfaces",
                present_surfaces=list(route_catalog.present_surfaces),
                normalized_present_surfaces=list(canonical_surfaces),
            )
        )
        valid = False

    if tuple(route_catalog.missing_surfaces) != expected_missing_surfaces:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_ROUTE_MISSING_SURFACES_MISMATCH",
                DiagnosticSeverity.WARNING,
                "workspace route catalog missing surfaces do not match the normalized notebook minimum integration gaps",
                missing_surfaces=list(route_catalog.missing_surfaces),
                expected_missing_surfaces=list(expected_missing_surfaces),
            )
        )
        valid = False

    if route_catalog.has_minimum_integration_set != (not expected_missing_surfaces):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_ROUTE_MINIMUM_COVERAGE_FLAG_INVALID",
                DiagnosticSeverity.WARNING,
                "workspace route catalog minimum integration coverage flag does not match the normalized route surfaces",
                has_minimum_integration_set=route_catalog.has_minimum_integration_set,
                expected_has_minimum_integration_set=not expected_missing_surfaces,
            )
        )
        valid = False

    if len(route_catalog.registry_bindings) != len(route_catalog.routes):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_ROUTE_BINDING_COUNT_INVALID",
                DiagnosticSeverity.WARNING,
                "workspace route catalog registry adapter payload count does not match the formal route count",
                binding_count=len(route_catalog.registry_bindings),
                route_count=len(route_catalog.routes),
            )
        )
        valid = False
    else:
        for route, binding in zip(route_catalog.routes, route_catalog.registry_bindings):
            if binding.entry_id != workspace_entry.entry_id or binding.route_id != route.route_id:
                diagnostics.append(
                    _notebook_validation_record(
                        "HALA_NOTEBOOK_WORKSPACE_ROUTE_BINDING_INVALID",
                        DiagnosticSeverity.WARNING,
                        "workspace route registry adapter payload is not aligned with the frozen route catalog",
                        route_id=route.route_id,
                        binding_entry_id=binding.entry_id,
                        binding_route_id=binding.route_id,
                        workspace_entry_id=workspace_entry.entry_id,
                    )
                )
                valid = False
            if (
                binding.surface_name != route.target_surface
                or binding.canonical_surface != route.canonical_surface
                or binding.logical_asset != route.logical_asset
                or binding.object_type != route.object_type
                or binding.frozen_entry_id != route.frozen_entry_id
            ):
                diagnostics.append(
                    _notebook_validation_record(
                        "HALA_NOTEBOOK_WORKSPACE_ROUTE_BINDING_PAYLOAD_MISMATCH",
                        DiagnosticSeverity.WARNING,
                        "workspace route registry adapter payload fields diverge from the frozen route catalog",
                        route_id=route.route_id,
                        binding=binding.to_dict(),
                        route=route.to_dict(),
                    )
                )
                valid = False

    if workspace_entry.minimum_integration_set_complete != route_catalog.has_minimum_integration_set:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_MINIMUM_COVERAGE_FLAG_MISMATCH",
                DiagnosticSeverity.WARNING,
                "workspace entry minimum integration coverage flag does not match the notebook route catalog",
                minimum_integration_set_complete=workspace_entry.minimum_integration_set_complete,
                route_catalog_has_minimum_integration_set=route_catalog.has_minimum_integration_set,
            )
        )
        valid = False

    if not workspace_entry.minimum_integration_set_complete:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_MINIMUM_COVERAGE_NOT_MET",
                DiagnosticSeverity.WARNING,
                "workspace entry does not satisfy the frozen notebook minimum integration route set",
                entry_id=workspace_entry.entry_id,
            )
        )
        valid = False

    missing_reference_capabilities = sorted(reference_profiles - internal_validation_capabilities)
    if missing_reference_capabilities:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_REFERENCE_PROFILE_UNBOUND",
                DiagnosticSeverity.WARNING,
                "workspace entry foundation packet exposes reference profiles that are not backed by internal validation capabilities",
                reference_profiles=sorted(reference_profiles),
                internal_validation_capabilities=sorted(internal_validation_capabilities),
                missing_reference_capabilities=missing_reference_capabilities,
            )
        )
        valid = False

    if duplicate_sample_ids:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_DUPLICATE_SAMPLE_ID",
                DiagnosticSeverity.WARNING,
                "workspace entry contains duplicate regression sample identifiers",
                duplicate_sample_ids=duplicate_sample_ids,
            )
        )
        valid = False

    for sample_pack in workspace_entry.regression_samples:
        sample_validation = hala_notebook_validate_sample_pack(sample_pack)
        diagnostics.extend(sample_validation.diagnostics)
        if not sample_validation.valid:
            valid = False
        acceptance = hala_notebook_acceptance_for_sample_pack(sample_pack)
        if not acceptance.passed:
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_WORKSPACE_ACCEPTANCE_FAILED",
                    DiagnosticSeverity.WARNING,
                    "workspace entry references a regression sample that does not satisfy the frozen acceptance gates",
                    sample_pack_id=sample_pack.sample_pack_id,
                    failing_gate_ids=list(acceptance.failing_gate_ids),
                )
            )
            valid = False

    if workspace_entry.hardware_promotion_evaluation.runtime_alignment != workspace_entry.foundation_packet.runtime_alignment:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_RUNTIME_ALIGNMENT_MISMATCH",
                DiagnosticSeverity.WARNING,
                "workspace entry hardware evaluation runtime alignment does not match the frozen foundation packet",
                hardware_runtime_alignment=list(workspace_entry.hardware_promotion_evaluation.runtime_alignment),
                foundation_runtime_alignment=list(workspace_entry.foundation_packet.runtime_alignment),
            )
        )
        valid = False

    if valid:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_ENTRY_VALIDATED",
                DiagnosticSeverity.INFO,
                "workspace entry is aligned with frozen notebook samples, acceptance gates, and the minimum three-route notebook integration set",
                regression_sample_count=len(workspace_entry.regression_samples),
                integration_target_count=len(workspace_entry.integration_targets),
                route_count=len(route_catalog.routes),
            )
        )

    return NotebookValidationReport(
        validation_id="workspace_entry.interactive_notebook_kernel",
        valid=valid,
        diagnostics=tuple(diagnostics),
    )


def hala_notebook_asset_manifest() -> Dict[str, str]:
    return {
        asset_id: relative_path.as_posix()
        for asset_id, relative_path in _notebook_asset_lookup_table().items()
    }


def hala_notebook_asset_manifest_json(*, indent: int = 2) -> str:
    return hala_notebook_pack_to_json(hala_notebook_asset_manifest(), indent=indent)


def hala_notebook_foundation_validation() -> NotebookValidationReport:
    return hala_notebook_validate_foundation_bundle()


def _notebook_bridge_by_id(bridge_id: str) -> NotebookExternalBridge:
    for bridge in hala_notebook_external_bridges():
        if bridge.bridge_id == bridge_id:
            return bridge
    raise KeyError(f"unknown notebook external bridge: {bridge_id}")


def _notebook_first_usable_blockers(
    foundation_packet: NotebookFoundationPacket,
) -> Tuple[str, ...]:
    blockers = []
    if not foundation_packet.surface_packet.native_library_loaded:
        blockers.append("native_runtime_pending")
    blockers.extend(
        contract.capability_id
        for contract in foundation_packet.capability_contracts
        if contract.commitment is NotebookCommitmentLevel.INTERNAL_VALIDATION
        and contract.promotion_stage is NotebookStage.FIRST_USABLE
    )
    return tuple(dict.fromkeys(blockers))


def hala_notebook_foundation_freeze_readiness_report() -> NotebookFoundationFreezeReadinessReport:
    foundation_packet = hala_notebook_foundation_packet()
    workspace_entry = hala_notebook_workspace_entry()
    regression_samples = hala_notebook_regression_sample_packs()
    sample_acceptance = {
        sample_pack.sample_pack_id: hala_notebook_acceptance_for_sample_pack(sample_pack)
        for sample_pack in regression_samples
    }
    shell_workspace_bridges = tuple(
        hala_notebook_build_shell_workspace_bridge(sample_pack) for sample_pack in regression_samples
    )
    validation = _notebook_foundation_bundle_validation(
        bundle_packet=HALA_NOTEBOOK_FOUNDATION_BUNDLE_PACKET,
        bundle_schema_version=HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION,
        bundle_version_tag=HALA_NOTEBOOK_OBJECT_VERSION_TAG,
        workspace_entry=workspace_entry,
        asset_manifest=hala_notebook_asset_manifest(),
        sample_acceptance=sample_acceptance,
        shell_workspace_bridges=shell_workspace_bridges,
        regression_samples=regression_samples,
        formal_objects=hala_notebook_formal_objects(),
        formal_asset_packs=hala_notebook_formal_asset_packs(),
        template_assets=hala_notebook_template_assets(),
        stage_deliverables=hala_notebook_stage_deliverables(),
        hardware_promotion_evaluation=hala_notebook_hardware_promotion_evaluation(),
        foundation_freeze_readiness_report=None,
        require_freeze_readiness_report=False,
    )
    native_runtime_pending = not foundation_packet.surface_packet.native_library_loaded
    first_usable_blockers = _notebook_first_usable_blockers(foundation_packet)
    ipynb_bridge = _notebook_bridge_by_id("ipynb_import_export_bridge")
    diagnostics = []
    diagnostics.append(
        DiagnosticRecord(
            code=(
                "HALA_NOTEBOOK_FOUNDATION_FREEZE_READY"
                if validation.valid
                else "HALA_NOTEBOOK_FOUNDATION_FREEZE_BLOCKED"
            ),
            severity=DiagnosticSeverity.INFO if validation.valid else DiagnosticSeverity.WARNING,
            message=(
                "interactive notebook kernel foundation freeze is formally ready"
                if validation.valid
                else "interactive notebook kernel foundation freeze is blocked by bundle validation failures"
            ),
            context={
                "current_stage": foundation_packet.stage.value,
                "foundation_ready": validation.valid,
                "first_usable_blocker_count": len(first_usable_blockers),
            },
        )
    )
    diagnostics.append(
        DiagnosticRecord(
            code=(
                "HALA_NOTEBOOK_FOUNDATION_NATIVE_PENDING"
                if native_runtime_pending
                else "HALA_NOTEBOOK_FOUNDATION_NATIVE_READY"
            ),
            severity=DiagnosticSeverity.WARNING if native_runtime_pending else DiagnosticSeverity.INFO,
            message=(
                "native notebook runtime remains pending while the frozen foundation stays formalized"
                if native_runtime_pending
                else "native notebook runtime is aligned with the frozen foundation"
            ),
            context={
                "native_runtime_pending": native_runtime_pending,
                "selected_backend": foundation_packet.surface_packet.selected_backend,
                "native_library_loaded": foundation_packet.surface_packet.native_library_loaded,
            },
        )
    )
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_NOTEBOOK_FOUNDATION_IPYNB_EXIT_TRACKED",
            severity=DiagnosticSeverity.INFO,
            message="ipynb import/export bridge exit condition is frozen as part of the notebook foundation readiness report",
            context={
                "bridge_id": ipynb_bridge.bridge_id,
                "upstream": ipynb_bridge.upstream,
                "exit_condition": ipynb_bridge.exit_condition,
            },
        )
    )
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_NOTEBOOK_FOUNDATION_REFERENCE_THRESHOLDS_TRACKED",
            severity=DiagnosticSeverity.INFO,
            message="JupyterLab, VS Code Notebook, and MATLAB Live Editor remain reference-threshold lanes only",
            context={
                "reference_threshold_semantics": dict(_NOTEBOOK_REFERENCE_THRESHOLD_SEMANTICS),
            },
        )
    )
    if not validation.valid:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_NOTEBOOK_FOUNDATION_BUNDLE_VALIDATION_PENDING",
                severity=DiagnosticSeverity.WARNING,
                message="foundation freeze readiness is gated by unresolved bundle validation diagnostics",
                context={
                    "validation_id": validation.validation_id,
                    "failing_diagnostic_codes": [
                        record.code
                        for record in validation.diagnostics
                        if record.severity != DiagnosticSeverity.INFO
                    ],
                },
            )
        )
    return NotebookFoundationFreezeReadinessReport(
        report_id="foundation_freeze_readiness_report",
        asset_path="foundation_freeze_readiness_report",
        packet=foundation_packet.packet,
        current_stage=foundation_packet.stage,
        foundation_ready=validation.valid,
        native_runtime_pending=native_runtime_pending,
        public_capabilities=foundation_packet.public_capabilities,
        internal_validation_only_capabilities=foundation_packet.internal_validation_only_capabilities,
        first_usable_blockers=first_usable_blockers,
        ipynb_import_export_bridge_exit_condition=ipynb_bridge.exit_condition,
        reference_threshold_semantics=dict(_NOTEBOOK_REFERENCE_THRESHOLD_SEMANTICS),
        diagnostics=tuple(diagnostics),
    )


def hala_notebook_foundation_freeze_readiness_report_json(
    report: NotebookFoundationFreezeReadinessReport | None = None,
    *,
    indent: int = 2,
) -> str:
    active_report = report if report is not None else hala_notebook_foundation_freeze_readiness_report()
    return hala_notebook_pack_to_json(active_report, indent=indent)


def hala_notebook_foundation_packet_json(
    foundation_packet: NotebookFoundationPacket | None = None,
    *,
    indent: int = 2,
) -> str:
    active_packet = foundation_packet if foundation_packet is not None else hala_notebook_foundation_packet()
    return hala_notebook_pack_to_json(active_packet, indent=indent)


def hala_notebook_foundation_bundle_json(
    foundation_bundle: NotebookFoundationBundle | None = None,
    *,
    indent: int = 2,
) -> str:
    active_bundle = foundation_bundle if foundation_bundle is not None else hala_notebook_foundation_bundle()
    return hala_notebook_pack_to_json(active_bundle, indent=indent)


def hala_notebook_write_foundation_freeze_readiness_report(
    root: str | Path | None = None,
) -> Path:
    asset_root = Path(root) if root is not None else hala_notebook_resource_root()
    return hala_notebook_write_asset(
        asset_root / _NOTEBOOK_RESOURCE_FILES["foundation_freeze_readiness_report"],
        hala_notebook_foundation_freeze_readiness_report(),
    )


def hala_notebook_validate_foundation_freeze_readiness_report(
    report: NotebookFoundationFreezeReadinessReport | None = None,
) -> NotebookValidationReport:
    expected_report = hala_notebook_foundation_freeze_readiness_report()
    active_report = report if report is not None else expected_report
    diagnostics = []
    valid = True

    contract_valid, contract_diagnostics = (
        _notebook_validate_foundation_freeze_readiness_report_contract(active_report)
    )
    diagnostics.extend(contract_diagnostics)
    if not contract_valid:
        valid = False

    field_expectations = (
        (
            "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_ASSET_PATH_INVALID",
            "foundation freeze readiness report does not use the frozen asset path",
            active_report.asset_path,
            expected_report.asset_path,
            "asset_path",
        ),
        (
            "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_STAGE_MISMATCH",
            "foundation freeze readiness report stage does not match the frozen notebook stage",
            active_report.current_stage.value,
            expected_report.current_stage.value,
            "current_stage",
        ),
        (
            "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_FOUNDATION_READY_MISMATCH",
            "foundation freeze readiness report foundation_ready flag does not match the frozen notebook readiness state",
            active_report.foundation_ready,
            expected_report.foundation_ready,
            "foundation_ready",
        ),
        (
            "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_NATIVE_RUNTIME_PENDING_MISMATCH",
            "foundation freeze readiness report native runtime status does not match the frozen notebook runtime state",
            active_report.native_runtime_pending,
            expected_report.native_runtime_pending,
            "native_runtime_pending",
        ),
        (
            "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_PUBLIC_CAPABILITY_MISMATCH",
            "foundation freeze readiness report public capabilities do not match the frozen notebook packet",
            tuple(active_report.public_capabilities),
            tuple(expected_report.public_capabilities),
            "public_capabilities",
        ),
        (
            "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_INTERNAL_CAPABILITY_MISMATCH",
            "foundation freeze readiness report internal-validation-only capabilities do not match the frozen notebook packet",
            tuple(active_report.internal_validation_only_capabilities),
            tuple(expected_report.internal_validation_only_capabilities),
            "internal_validation_only_capabilities",
        ),
        (
            "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_FIRST_USABLE_BLOCKER_MISMATCH",
            "foundation freeze readiness report first-usable blockers do not match the frozen notebook promotion blockers",
            tuple(active_report.first_usable_blockers),
            tuple(expected_report.first_usable_blockers),
            "first_usable_blockers",
        ),
        (
            "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_IPYNB_EXIT_CONDITION_MISMATCH",
            "foundation freeze readiness report ipynb bridge exit condition does not match the frozen notebook bridge contract",
            active_report.ipynb_import_export_bridge_exit_condition,
            expected_report.ipynb_import_export_bridge_exit_condition,
            "ipynb_import_export_bridge_exit_condition",
        ),
        (
            "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_REFERENCE_THRESHOLD_MISMATCH",
            "foundation freeze readiness report reference threshold semantics do not match the frozen notebook references",
            dict(active_report.reference_threshold_semantics),
            dict(expected_report.reference_threshold_semantics),
            "reference_threshold_semantics",
        ),
    )
    for code, message, actual_value, expected_value, field_name in field_expectations:
        if _notebook_compact_json(actual_value) == _notebook_compact_json(expected_value):
            continue
        diagnostics.append(
            _notebook_validation_record(
                code,
                DiagnosticSeverity.WARNING,
                message,
                field_name=field_name,
                actual=actual_value,
                expected=expected_value,
            )
        )
        valid = False

    if valid:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_VALIDATED",
                DiagnosticSeverity.INFO,
                "foundation freeze readiness report is synchronized with the frozen notebook foundation state",
                foundation_ready=active_report.foundation_ready,
                native_runtime_pending=active_report.native_runtime_pending,
                current_stage=active_report.current_stage.value,
            )
        )

    return NotebookValidationReport(
        validation_id="foundation_freeze_readiness_report.interactive_notebook_kernel",
        valid=valid,
        diagnostics=tuple(diagnostics),
    )


def hala_notebook_workspace_route_catalog_json(
    route_catalog: NotebookWorkspaceRouteCatalog | None = None,
    *,
    indent: int = 2,
) -> str:
    active_catalog = route_catalog if route_catalog is not None else hala_notebook_workspace_route_catalog()
    return hala_notebook_pack_to_json(active_catalog, indent=indent)


def hala_notebook_workspace_entry_json(
    workspace_entry: NotebookWorkspaceEntry | None = None,
    *,
    indent: int = 2,
) -> str:
    active_entry = workspace_entry if workspace_entry is not None else hala_notebook_workspace_entry()
    return hala_notebook_pack_to_json(active_entry, indent=indent)


def hala_notebook_workspace_bundle_names() -> Tuple[str, ...]:
    return tuple(sample_pack.sample_pack_id for sample_pack in hala_notebook_regression_sample_packs())


def hala_notebook_workspace_session_result_object_pack(
    sample_pack_id: str,
) -> NotebookWorkspaceSessionResultObjectPack:
    return _notebook_sample_pack_by_id(sample_pack_id).workspace_result_pack


def hala_notebook_workspace_session_result_object_pack_json(
    sample_pack_id: str,
    *,
    indent: int = 2,
) -> str:
    return hala_notebook_pack_to_json(
        hala_notebook_workspace_session_result_object_pack(sample_pack_id),
        indent=indent,
    )


def hala_notebook_execution_recovery_cache_pack(
    sample_pack_id: str,
) -> NotebookExecutionRecoveryCachePack:
    return _notebook_sample_pack_by_id(sample_pack_id).recovery_cache_pack


def hala_notebook_execution_recovery_cache_pack_json(
    sample_pack_id: str,
    *,
    indent: int = 2,
) -> str:
    return hala_notebook_pack_to_json(
        hala_notebook_execution_recovery_cache_pack(sample_pack_id),
        indent=indent,
    )


def hala_notebook_workspace_bundle(sample_pack_id: str) -> NotebookWorkspaceBundle:
    sample_pack = _notebook_sample_pack_by_id(sample_pack_id)
    return NotebookWorkspaceBundle(
        workspace_entry=hala_notebook_workspace_entry(),
        foundation_packet=hala_notebook_foundation_packet(),
        workspace_route_catalog=hala_notebook_workspace_route_catalog(),
        asset_manifest=hala_notebook_asset_manifest(),
        formal_objects=hala_notebook_formal_objects(),
        formal_asset_packs=hala_notebook_formal_asset_packs(),
        workflow_contracts=hala_notebook_workflow_contracts(),
        acceptance_gates=hala_notebook_acceptance_gates(),
        template_assets=hala_notebook_template_assets(),
        stage_deliverables=hala_notebook_stage_deliverables(),
        external_bridges=hala_notebook_external_bridges(),
        hardware_promotion_evaluation=hala_notebook_hardware_promotion_evaluation(),
        sample_validation=hala_notebook_validate_sample_pack(sample_pack),
        sample_acceptance=hala_notebook_acceptance_for_sample_pack(sample_pack),
        shell_workspace_bridge=hala_notebook_build_shell_workspace_bridge(sample_pack),
        workspace_bundle=sample_pack,
    )


def hala_notebook_validate_workspace_bundle(
    workspace_bundle: NotebookWorkspaceBundle | str,
) -> NotebookValidationReport:
    if isinstance(workspace_bundle, str):
        active_bundle = hala_notebook_workspace_bundle(workspace_bundle)
    elif isinstance(workspace_bundle, NotebookWorkspaceBundle):
        active_bundle = workspace_bundle
    else:
        raise TypeError(
            "workspace_bundle must be a sample pack id or NotebookWorkspaceBundle"
        )

    diagnostics = []
    valid = True
    sample_pack = active_bundle.workspace_bundle
    sample_pack_id = sample_pack.sample_pack_id
    known_sample_pack_ids = set(hala_notebook_workspace_bundle_names())

    workspace_entry_validation = hala_notebook_validate_workspace_entry(
        active_bundle.workspace_entry
    )
    diagnostics.extend(workspace_entry_validation.diagnostics)
    if not workspace_entry_validation.valid:
        valid = False

    foundation_packet_valid, foundation_packet_diagnostics = (
        _notebook_validate_foundation_packet_contract(active_bundle.foundation_packet)
    )
    diagnostics.extend(foundation_packet_diagnostics)
    if not foundation_packet_valid:
        valid = False

    hardware_evaluation_valid, hardware_evaluation_diagnostics = (
        _notebook_validate_hardware_promotion_evaluation_contract(
            active_bundle.hardware_promotion_evaluation
        )
    )
    diagnostics.extend(hardware_evaluation_diagnostics)
    if not hardware_evaluation_valid:
        valid = False

    shared_foundation_views = (
        ("workspace_entry", active_bundle.workspace_entry, hala_notebook_workspace_entry()),
        (
            "foundation_packet",
            active_bundle.foundation_packet,
            hala_notebook_foundation_packet(),
        ),
        (
            "workspace_route_catalog",
            active_bundle.workspace_route_catalog,
            hala_notebook_workspace_route_catalog(),
        ),
        ("asset_manifest", active_bundle.asset_manifest, hala_notebook_asset_manifest()),
        ("formal_objects", active_bundle.formal_objects, hala_notebook_formal_objects()),
        (
            "formal_asset_packs",
            active_bundle.formal_asset_packs,
            hala_notebook_formal_asset_packs(),
        ),
        (
            "workflow_contracts",
            active_bundle.workflow_contracts,
            hala_notebook_workflow_contracts(),
        ),
        (
            "acceptance_gates",
            active_bundle.acceptance_gates,
            hala_notebook_acceptance_gates(),
        ),
        ("template_assets", active_bundle.template_assets, hala_notebook_template_assets()),
        (
            "stage_deliverables",
            active_bundle.stage_deliverables,
            hala_notebook_stage_deliverables(),
        ),
        (
            "external_bridges",
            active_bundle.external_bridges,
            hala_notebook_external_bridges(),
        ),
        (
            "hardware_promotion_evaluation",
            active_bundle.hardware_promotion_evaluation,
            hala_notebook_hardware_promotion_evaluation(),
        ),
    )
    for field_name, actual_value, expected_value in shared_foundation_views:
        if _notebook_compact_json(actual_value) == _notebook_compact_json(expected_value):
            continue
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_BUNDLE_SHARED_VIEW_MISMATCH",
                DiagnosticSeverity.WARNING,
                "workspace bundle shared foundation view diverges from the frozen notebook foundation assets",
                sample_pack_id=sample_pack_id,
                field_name=field_name,
            )
        )
        valid = False

    if sample_pack_id not in known_sample_pack_ids:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_BUNDLE_SAMPLE_ID_UNKNOWN",
                DiagnosticSeverity.WARNING,
                "workspace bundle does not reference a frozen regression sample pack id",
                sample_pack_id=sample_pack_id,
                expected_sample_pack_ids=sorted(known_sample_pack_ids),
            )
        )
        valid = False
    else:
        expected_sample_pack = _notebook_sample_pack_by_id(sample_pack_id)
        if _notebook_compact_json(sample_pack) != _notebook_compact_json(
            expected_sample_pack
        ):
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_WORKSPACE_BUNDLE_SAMPLE_PACK_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "workspace bundle sample payload diverges from the frozen regression sample asset",
                    sample_pack_id=sample_pack_id,
                    expected_asset_path=str(
                        _notebook_workspace_bundle_resource_path(sample_pack_id).as_posix()
                    ),
                )
            )
            valid = False

    sample_validation = hala_notebook_validate_sample_pack(sample_pack)
    diagnostics.extend(sample_validation.diagnostics)
    if not sample_validation.valid:
        valid = False
    if _notebook_compact_json(active_bundle.sample_validation) != _notebook_compact_json(
        sample_validation
    ):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_BUNDLE_SAMPLE_VALIDATION_MISMATCH",
                DiagnosticSeverity.WARNING,
                "workspace bundle sample validation payload is not synchronized with the bundled sample pack",
                sample_pack_id=sample_pack_id,
            )
        )
        valid = False

    sample_acceptance = hala_notebook_acceptance_for_sample_pack(sample_pack)
    if _notebook_compact_json(active_bundle.sample_acceptance) != _notebook_compact_json(
        sample_acceptance
    ):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_BUNDLE_SAMPLE_ACCEPTANCE_MISMATCH",
                DiagnosticSeverity.WARNING,
                "workspace bundle acceptance payload is not synchronized with the bundled sample pack",
                sample_pack_id=sample_pack_id,
            )
        )
        valid = False

    bridge_validation = hala_notebook_validate_shell_workspace_bridge(
        sample_pack,
        bridge=active_bundle.shell_workspace_bridge,
    )
    diagnostics.extend(bridge_validation.diagnostics)
    if not bridge_validation.valid:
        valid = False
    expected_bridge = hala_notebook_build_shell_workspace_bridge(sample_pack)
    if _notebook_compact_json(active_bundle.shell_workspace_bridge) != _notebook_compact_json(
        expected_bridge
    ):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_BUNDLE_SHELL_BRIDGE_MISMATCH",
                DiagnosticSeverity.WARNING,
                "workspace bundle shell bridge payload is not synchronized with the bundled sample pack",
                sample_pack_id=sample_pack_id,
                bridge_asset_path=active_bundle.shell_workspace_bridge.asset_path,
            )
        )
        valid = False

    if valid:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_WORKSPACE_BUNDLE_VALIDATED",
                DiagnosticSeverity.INFO,
                "workspace bundle preserves the frozen notebook route catalog, sample, acceptance, and shell integration views",
                sample_pack_id=sample_pack_id,
                workspace_bundle_asset_id=_notebook_workspace_bundle_asset_id(sample_pack_id),
            )
        )

    return NotebookValidationReport(
        validation_id=f"workspace_bundle.{sample_pack_id}",
        valid=valid,
        diagnostics=tuple(diagnostics),
    )


def hala_notebook_shell_workspace_bridge(sample_pack_id: str) -> NotebookShellWorkspaceBridge:
    return hala_notebook_build_shell_workspace_bridge(_notebook_sample_pack_by_id(sample_pack_id))


def hala_notebook_shell_workspace_bridge_json(sample_pack_id: str) -> str:
    return hala_notebook_pack_to_json(hala_notebook_shell_workspace_bridge(sample_pack_id))


def hala_notebook_shell_workspace_bridges() -> Tuple[NotebookShellWorkspaceBridge, ...]:
    return tuple(
        hala_notebook_shell_workspace_bridge(sample_pack.sample_pack_id)
        for sample_pack in hala_notebook_regression_sample_packs()
    )


def hala_notebook_sample_validation(sample_pack_id: str) -> NotebookValidationReport:
    return hala_notebook_validate_sample_pack(_notebook_sample_pack_by_id(sample_pack_id))


def hala_notebook_sample_acceptance(sample_pack_id: str) -> NotebookAcceptanceEvaluation:
    return hala_notebook_acceptance_for_sample_pack(_notebook_sample_pack_by_id(sample_pack_id))


def hala_notebook_session_object(
    *,
    session_id: str,
    notebook_path: str,
    kernel_name: str = "hala",
    kernel_language: str = "python",
    execution_profile_id: str = "default_execution_profile",
    debug_profile_id: str = "default_debug_profile",
    attached_documents: Sequence[str] = (),
    cell_order: Sequence[str] = (),
    active_cell_id: Optional[str] = None,
    diagnostic_tags: Sequence[str] = _NOTEBOOK_DIAGNOSTIC_TAGS,
) -> NotebookSessionObject:
    return NotebookSessionObject(
        session_id=session_id,
        notebook_path=notebook_path,
        kernel_name=kernel_name,
        kernel_language=kernel_language,
        execution_profile_id=execution_profile_id,
        debug_profile_id=debug_profile_id,
        attached_documents=tuple(attached_documents),
        cell_order=tuple(cell_order),
        active_cell_id=active_cell_id,
        workspace_targets=_NOTEBOOK_INTEGRATION_TARGETS,
        diagnostic_tags=tuple(diagnostic_tags),
    )


def hala_notebook_cell_execution_trace(
    *,
    session_id: str,
    cell_id: str,
    execution_index: int,
    started_at_ns: int,
    finished_at_ns: int,
    runtime_status: str = "HALA_OK",
    error_domain: str = "HALA_DOMAIN_CORE",
    diagnostic_tags: Sequence[str] = _NOTEBOOK_DIAGNOSTIC_TAGS,
    input_summary: str = "",
    output_assets: Sequence[str] = (),
    referenced_snapshot_ids: Sequence[str] = (),
    engine_profile: str = "python_surface",
) -> NotebookCellExecutionTrace:
    duration_ms = max(0.0, float(finished_at_ns - started_at_ns) / 1_000_000.0)
    return NotebookCellExecutionTrace(
        session_id=session_id,
        cell_id=cell_id,
        execution_index=int(execution_index),
        runtime_status=runtime_status,
        error_domain=error_domain,
        diagnostic_tags=tuple(diagnostic_tags),
        started_at_ns=int(started_at_ns),
        finished_at_ns=int(finished_at_ns),
        duration_ms=duration_ms,
        input_summary=input_summary,
        output_assets=tuple(output_assets),
        referenced_snapshot_ids=tuple(referenced_snapshot_ids),
        engine_profile=engine_profile,
    )


def hala_notebook_variable_snapshot_from_value(
    *,
    session_id: str,
    snapshot_id: str,
    variable_name: str,
    value: Any,
    runtime_status: str = "HALA_OK",
    diagnostic_tags: Sequence[str] = _NOTEBOOK_DIAGNOSTIC_TAGS,
) -> NotebookVariableSnapshot:
    storage_kind, descriptor = _descriptor_for_value(value)
    return NotebookVariableSnapshot(
        session_id=session_id,
        snapshot_id=snapshot_id,
        variable_name=variable_name,
        runtime_status=runtime_status,
        diagnostic_tags=tuple(diagnostic_tags),
        storage_kind=storage_kind,
        shape=_normalized_shape(value),
        dtype=_normalized_dtype(value),
        preview=_preview_value(value),
        descriptor=descriptor,
    )


def hala_notebook_recovery_record(
    *,
    record_id: str,
    session_id: str,
    resume_token: str,
    trigger: str,
    restored_cell_ids: Sequence[str],
    snapshot_ids: Sequence[str],
    clean_shutdown: bool,
    runtime_status: str = "HALA_OK",
    error_domain: str = "HALA_DOMAIN_CORE",
    diagnostic_tags: Sequence[str] = _NOTEBOOK_DIAGNOSTIC_TAGS,
) -> NotebookRecoveryRecord:
    return NotebookRecoveryRecord(
        record_id=record_id,
        session_id=session_id,
        resume_token=resume_token,
        trigger=trigger,
        runtime_status=runtime_status,
        error_domain=error_domain,
        diagnostic_tags=tuple(diagnostic_tags),
        restored_cell_ids=tuple(restored_cell_ids),
        snapshot_ids=tuple(snapshot_ids),
        clean_shutdown=bool(clean_shutdown),
        cache_asset_path="execution_recovery_cache_pack",
    )


def hala_notebook_build_workspace_session_result_object_pack(
    session_object: NotebookSessionObject,
    *,
    execution_traces: Sequence[NotebookCellExecutionTrace] = (),
    variable_snapshots: Sequence[NotebookVariableSnapshot] = (),
    workflow_outputs: Sequence[str] = (),
    diagnostics: Sequence[DiagnosticRecord] = (),
) -> NotebookWorkspaceSessionResultObjectPack:
    return NotebookWorkspaceSessionResultObjectPack(
        session_object=session_object,
        execution_traces=tuple(execution_traces),
        variable_snapshots=tuple(variable_snapshots),
        workflow_outputs=tuple(workflow_outputs),
        diagnostics=tuple(diagnostics),
    )


def hala_notebook_build_execution_recovery_cache_pack(
    *,
    session_id: str,
    execution_traces: Sequence[NotebookCellExecutionTrace],
    variable_snapshots: Sequence[NotebookVariableSnapshot],
    recovery_record: NotebookRecoveryRecord,
    debug_profile_id: str,
    diagnostics: Sequence[DiagnosticRecord] = (),
) -> NotebookExecutionRecoveryCachePack:
    return NotebookExecutionRecoveryCachePack(
        session_id=session_id,
        execution_traces=tuple(execution_traces),
        variable_snapshots=tuple(variable_snapshots),
        recovery_record=recovery_record,
        debug_profile_id=debug_profile_id,
        diagnostics=tuple(diagnostics),
    )


def hala_notebook_build_usability_interaction_regression_sample_pack(
    *,
    sample_pack_id: str,
    scenario: str,
    workflow_id: str,
    workspace_result_pack: NotebookWorkspaceSessionResultObjectPack,
    recovery_cache_pack: NotebookExecutionRecoveryCachePack,
    reference_profile: str,
    required_gate_ids: Sequence[str],
    expected_diagnostic_tags: Sequence[str] = _NOTEBOOK_DIAGNOSTIC_TAGS,
) -> NotebookUsabilityInteractionRegressionSamplePack:
    return NotebookUsabilityInteractionRegressionSamplePack(
        sample_pack_id=sample_pack_id,
        scenario=scenario,
        workflow_id=workflow_id,
        workspace_result_pack=workspace_result_pack,
        recovery_cache_pack=recovery_cache_pack,
        reference_profile=reference_profile,
        required_gate_ids=tuple(required_gate_ids),
        expected_diagnostic_tags=tuple(expected_diagnostic_tags),
    )


def _notebook_sample_ready_diagnostic(spec: Mapping[str, Any]) -> DiagnosticRecord:
    return DiagnosticRecord(
        code="HALA_NOTEBOOK_SAMPLE_READY",
        severity=DiagnosticSeverity.INFO,
        message=str(spec["diagnostic_message"]),
        context={
            "session_id": str(spec["session_id"]),
            "sample_pack_id": str(spec["sample_pack_id"]),
            "workflow_id": str(spec["workflow_id"]),
        },
    )


def _notebook_sample_pack_from_spec(spec: Mapping[str, Any]) -> NotebookUsabilityInteractionRegressionSamplePack:
    diagnostics = (_notebook_sample_ready_diagnostic(spec),)
    session_object = hala_notebook_session_object(
        session_id=str(spec["session_id"]),
        notebook_path=str(spec["notebook_path"]),
        execution_profile_id=str(spec["execution_profile_id"]),
        debug_profile_id=str(spec["debug_profile_id"]),
        attached_documents=tuple(str(item) for item in spec["attached_documents"]),
        cell_order=tuple(str(item) for item in spec["cell_order"]),
        active_cell_id=str(spec["active_cell_id"]),
    )
    execution_traces = tuple(
        hala_notebook_cell_execution_trace(
            session_id=str(spec["session_id"]),
            cell_id=str(trace["cell_id"]),
            execution_index=int(trace["execution_index"]),
            started_at_ns=int(trace["started_at_ns"]),
            finished_at_ns=int(trace["finished_at_ns"]),
            input_summary=str(trace["input_summary"]),
            output_assets=tuple(str(item) for item in trace["output_assets"]),
            referenced_snapshot_ids=tuple(str(item) for item in trace["referenced_snapshot_ids"]),
            engine_profile=str(trace["engine_profile"]),
        )
        for trace in spec["traces"]
    )
    variable_snapshots = tuple(
        hala_notebook_variable_snapshot_from_value(
            session_id=str(spec["session_id"]),
            snapshot_id=str(snapshot["snapshot_id"]),
            variable_name=str(snapshot["variable_name"]),
            value=snapshot["value"],
        )
        for snapshot in spec["snapshots"]
    )
    recovery_spec = spec["recovery_record"]
    recovery_record = hala_notebook_recovery_record(
        record_id=str(recovery_spec["record_id"]),
        session_id=str(spec["session_id"]),
        resume_token=str(recovery_spec["resume_token"]),
        trigger=str(recovery_spec["trigger"]),
        restored_cell_ids=tuple(str(item) for item in recovery_spec["restored_cell_ids"]),
        snapshot_ids=tuple(str(item) for item in recovery_spec["snapshot_ids"]),
        clean_shutdown=bool(recovery_spec["clean_shutdown"]),
    )
    workspace_pack = hala_notebook_build_workspace_session_result_object_pack(
        session_object,
        execution_traces=execution_traces,
        variable_snapshots=variable_snapshots,
        workflow_outputs=tuple(str(item) for item in spec["workflow_outputs"]),
        diagnostics=diagnostics,
    )
    recovery_cache_pack = hala_notebook_build_execution_recovery_cache_pack(
        session_id=str(spec["session_id"]),
        execution_traces=execution_traces,
        variable_snapshots=variable_snapshots,
        recovery_record=recovery_record,
        debug_profile_id=str(spec["debug_profile_id"]),
        diagnostics=diagnostics,
    )
    return hala_notebook_build_usability_interaction_regression_sample_pack(
        sample_pack_id=str(spec["sample_pack_id"]),
        scenario=str(spec["scenario"]),
        workflow_id=str(spec["workflow_id"]),
        workspace_result_pack=workspace_pack,
        recovery_cache_pack=recovery_cache_pack,
        reference_profile=str(spec["reference_profile"]),
        required_gate_ids=tuple(str(item) for item in spec["required_gate_ids"]),
    )


def hala_notebook_teaching_sample_pack() -> NotebookUsabilityInteractionRegressionSamplePack:
    return _notebook_sample_pack_from_spec(_NOTEBOOK_SAMPLE_SPECS["teaching"])


def hala_notebook_research_reproduction_sample_pack() -> NotebookUsabilityInteractionRegressionSamplePack:
    return _notebook_sample_pack_from_spec(_NOTEBOOK_SAMPLE_SPECS["research"])


def hala_notebook_interactive_usability_regression_pack() -> NotebookUsabilityInteractionRegressionSamplePack:
    return _notebook_sample_pack_from_spec(_NOTEBOOK_SAMPLE_SPECS["regression"])


def hala_notebook_build_teaching_sample_pack() -> NotebookUsabilityInteractionRegressionSamplePack:
    return hala_notebook_teaching_sample_pack()


def hala_notebook_build_research_reproduction_sample_pack() -> NotebookUsabilityInteractionRegressionSamplePack:
    return hala_notebook_research_reproduction_sample_pack()


def hala_notebook_regression_sample_packs() -> Tuple[NotebookUsabilityInteractionRegressionSamplePack, ...]:
    return (
        hala_notebook_teaching_sample_pack(),
        hala_notebook_research_reproduction_sample_pack(),
        hala_notebook_interactive_usability_regression_pack(),
    )


def hala_notebook_acceptance_metrics_from_sample_pack(
    sample_pack: NotebookUsabilityInteractionRegressionSamplePack,
    *,
    numeric_drift: float | None = None,
    restore_latency_ms: float | None = None,
) -> Dict[str, float]:
    present_objects = {
        "notebook_session_object": sample_pack.workspace_result_pack.session_object is not None,
        "cell_execution_trace": bool(sample_pack.workspace_result_pack.execution_traces)
        and bool(sample_pack.recovery_cache_pack.execution_traces),
        "variable_snapshot": bool(sample_pack.workspace_result_pack.variable_snapshots)
        and bool(sample_pack.recovery_cache_pack.variable_snapshots),
        "recovery_record": sample_pack.recovery_cache_pack.recovery_record is not None,
    }
    formal_object_coverage_ratio = float(
        sum(1 for present in present_objects.values() if present) / max(len(present_objects), 1)
    )
    workflow_ids = {workflow.workflow_id for workflow in hala_notebook_workflow_contracts()}
    required_workflow_coverage_ratio = 1.0 if sample_pack.workflow_id in workflow_ids and len(workflow_ids) == 3 else 0.0
    defaults = _NOTEBOOK_SAMPLE_DEFAULT_METRICS.get(sample_pack.sample_pack_id, {})
    return {
        "formal_object_coverage_ratio": formal_object_coverage_ratio,
        "required_workflow_coverage_ratio": required_workflow_coverage_ratio,
        "max_relative_numeric_drift": float(
            defaults.get("max_relative_numeric_drift", 1.0e-9)
            if numeric_drift is None
            else numeric_drift
        ),
        "p95_restore_latency_ms": float(
            defaults.get("p95_restore_latency_ms", 150.0)
            if restore_latency_ms is None
            else restore_latency_ms
        ),
    }


def hala_notebook_acceptance_for_sample_pack(
    sample_pack: NotebookUsabilityInteractionRegressionSamplePack,
    *,
    numeric_drift: float | None = None,
    restore_latency_ms: float | None = None,
    gates: Sequence[NotebookAcceptanceGate] | None = None,
) -> NotebookAcceptanceEvaluation:
    return hala_notebook_evaluate_acceptance(
        hala_notebook_acceptance_metrics_from_sample_pack(
            sample_pack,
            numeric_drift=numeric_drift,
            restore_latency_ms=restore_latency_ms,
        ),
        gates=gates,
    )


def hala_notebook_build_shell_workspace_bridge(
    sample_pack: NotebookUsabilityInteractionRegressionSamplePack,
) -> NotebookShellWorkspaceBridge:
    validation = hala_notebook_validate_sample_pack(sample_pack)
    session_object = sample_pack.workspace_result_pack.session_object
    recovery_record = sample_pack.recovery_cache_pack.recovery_record
    execution_traces = sample_pack.workspace_result_pack.execution_traces
    created_at_ns = min((trace.started_at_ns for trace in execution_traces), default=0)
    last_active_at_ns = max((trace.finished_at_ns for trace in execution_traces), default=created_at_ns)
    project_id = _notebook_stable_uuid(f"{sample_pack.sample_pack_id}:project")
    notebook_document_id = _notebook_stable_uuid(f"{sample_pack.sample_pack_id}:document:{session_object.notebook_path}")
    notebook_panel_id = _notebook_stable_uuid(f"{sample_pack.sample_pack_id}:panel:notebook")
    result_panel_id = _notebook_stable_uuid(f"{sample_pack.sample_pack_id}:panel:results")
    context_id = _notebook_stable_uuid(f"{sample_pack.sample_pack_id}:context")
    dock_id = _notebook_stable_uuid(f"{sample_pack.sample_pack_id}:result-dock")
    layout_id = _notebook_stable_uuid(f"{sample_pack.sample_pack_id}:layout")
    workspace_shell_session_id = _notebook_stable_uuid(f"{sample_pack.sample_pack_id}:workspace-session")
    active_cell_id = session_object.active_cell_id or ""

    notebook_binding_payload = {
        "binding_id": _notebook_stable_uuid(f"{sample_pack.sample_pack_id}:binding"),
        "sample_pack_id": sample_pack.sample_pack_id,
        "workspace_session_id": workspace_shell_session_id,
        "session_id": session_object.session_id,
        "notebook_path": session_object.notebook_path,
        "kernel_name": session_object.kernel_name,
        "kernel_language": session_object.kernel_language,
        "execution_profile_id": session_object.execution_profile_id,
        "debug_profile_id": session_object.debug_profile_id,
        "active_cell_id": active_cell_id,
        "workspace_result_asset_path": sample_pack.workspace_result_pack.asset_path,
        "recovery_cache_asset_path": sample_pack.recovery_cache_pack.asset_path,
        "recovery_record_id": recovery_record.record_id,
        "workspace_entry": HALA_NOTEBOOK_WORKSPACE_ENTRY,
        "scheduler_entry": HALA_NOTEBOOK_SCHEDULER_ENTRY,
        "project_entry": HALA_NOTEBOOK_PROJECT_ENTRY,
    }

    workspace_session_payload = {
        "session_id": workspace_shell_session_id,
        "session_name": f"Notebook Workspace {sample_pack.sample_pack_id}",
        "created_at": int(created_at_ns),
        "last_active_at": int(last_active_at_ns),
        "state": "Active",
        "active_project_id": project_id,
        "notebook_binding": notebook_binding_payload,
        "environment_variables": {
            "HALA_NOTEBOOK_SAMPLE_PACK": sample_pack.sample_pack_id,
            "HALA_NOTEBOOK_SESSION_ID": session_object.session_id,
            "HALA_NOTEBOOK_PATH": session_object.notebook_path,
            "HALA_NOTEBOOK_KERNEL": session_object.kernel_name,
            "HALA_NOTEBOOK_EXECUTION_PROFILE": session_object.execution_profile_id,
            "HALA_NOTEBOOK_DEBUG_PROFILE": session_object.debug_profile_id,
            "HALA_WORKSPACE_ENTRY": HALA_NOTEBOOK_WORKSPACE_ENTRY,
            "HALA_SCHEDULER_ENTRY": HALA_NOTEBOOK_SCHEDULER_ENTRY,
            "HALA_PROJECT_ENTRY": HALA_NOTEBOOK_PROJECT_ENTRY,
        },
    }
    workspace_session_json = _notebook_compact_json(workspace_session_payload)

    breadcrumb = [
        {
            "context_type": "Notebook",
            "label": Path(session_object.notebook_path).name or session_object.notebook_path,
            "target_id": notebook_document_id,
            "timestamp": int(created_at_ns),
        }
    ]
    for index, document_path in enumerate(session_object.attached_documents, start=1):
        breadcrumb.append(
            {
                "context_type": "Editor",
                "label": Path(document_path).name or document_path,
                "target_id": _notebook_stable_uuid(f"{sample_pack.sample_pack_id}:document:{document_path}"),
                "timestamp": int(created_at_ns + index),
            }
        )
    breadcrumb.append(
        {
            "context_type": "ResultView",
            "label": f"{sample_pack.sample_pack_id} results",
            "target_id": result_panel_id,
            "timestamp": int(last_active_at_ns),
        }
    )
    notebook_focus_payload = {
        "sample_pack_id": sample_pack.sample_pack_id,
        "workspace_session_id": workspace_shell_session_id,
        "session_id": session_object.session_id,
        "active_cell_id": active_cell_id,
        "notebook_document_id": notebook_document_id,
        "notebook_panel_id": notebook_panel_id,
        "result_panel_id": result_panel_id,
        "workspace_result_asset_path": sample_pack.workspace_result_pack.asset_path,
        "recovery_record_id": recovery_record.record_id,
    }
    active_context_payload = {
        "context_id": context_id,
        "context_type": "Notebook",
        "active_document_id": notebook_document_id,
        "active_panel_id": notebook_panel_id,
        "active_project_id": project_id,
        "notebook_focus": notebook_focus_payload,
        "breadcrumb": breadcrumb,
        "forward_stack": [],
    }
    active_context_json = _notebook_compact_json(active_context_payload)

    layout_payload = {
        "layout_id": layout_id,
        "layout_name": f"Notebook Workspace {sample_pack.sample_pack_id}",
        "root": {
            "panel_id": notebook_panel_id,
            "title": Path(session_object.notebook_path).name or "Interactive Notebook",
            "dock_position": "Center",
            "visible": True,
            "minimized": False,
            "locked": False,
            "width_ratio": 0.72,
            "height_ratio": 0.76,
            "min_width": 320,
            "min_height": 220,
            "tab_group_id": None,
            "panel_role": "notebook_editor",
            "document_role": "notebook_session",
            "document_id": notebook_document_id,
            "session_id": session_object.session_id,
            "active_cell_id": active_cell_id,
        },
        "floating_panels": [
            {
                "panel_id": result_panel_id,
                "title": f"{sample_pack.sample_pack_id} result dock",
                "dock_position": "Bottom",
                "visible": True,
                "minimized": False,
                "locked": False,
                "width_ratio": 0.72,
                "height_ratio": 0.24,
                "min_width": 320,
                "min_height": 180,
                "tab_group_id": None,
                "panel_role": "result_dock",
                "sample_pack_id": sample_pack.sample_pack_id,
                "session_id": session_object.session_id,
                "recovery_record_id": recovery_record.record_id,
            }
        ],
    }
    layout_state_json = _notebook_compact_json(layout_payload)

    snapshot_finish_times: Dict[str, int] = {}
    for trace in execution_traces:
        for snapshot_id in trace.referenced_snapshot_ids:
            snapshot_finish_times[snapshot_id] = max(snapshot_finish_times.get(snapshot_id, 0), trace.finished_at_ns)

    result_entries = [
        {
            "result_id": _notebook_stable_uuid(f"{sample_pack.sample_pack_id}:result:session-pack"),
            "source_task_id": _notebook_stable_uuid(f"{sample_pack.sample_pack_id}:task:session-pack"),
            "result_type": "Report",
            "title": f"{sample_pack.sample_pack_id} workspace package",
            "summary": sample_pack.scenario,
            "created_at": int(created_at_ns),
            "pinned": True,
            "data_size_bytes": max(len(sample_pack.scenario.encode("utf-8")), 128),
            "metadata": {
                "asset_path": sample_pack.workspace_result_pack.asset_path,
                "workflow_id": sample_pack.workflow_id,
                "notebook_path": session_object.notebook_path,
                "session_id": session_object.session_id,
            },
        }
    ]

    for trace in execution_traces:
        result_entries.append(
            {
                "result_id": _notebook_stable_uuid(
                    f"{sample_pack.sample_pack_id}:result:trace:{trace.cell_id}:{trace.execution_index}"
                ),
                "source_task_id": _notebook_stable_uuid(
                    f"{sample_pack.sample_pack_id}:task:trace:{trace.cell_id}:{trace.execution_index}"
                ),
                "result_type": "Log",
                "title": f"{trace.cell_id} execution trace",
                "summary": trace.input_summary or trace.runtime_status,
                "created_at": int(trace.finished_at_ns),
                "pinned": False,
                "data_size_bytes": max(len((trace.input_summary or trace.runtime_status).encode("utf-8")), 64),
                "metadata": {
                    "asset_path": trace.asset_path,
                    "cell_id": trace.cell_id,
                    "engine_profile": trace.engine_profile,
                    "runtime_status": trace.runtime_status,
                },
            }
        )

    recovery_snapshot_ids = set(recovery_record.snapshot_ids)
    for snapshot in sample_pack.workspace_result_pack.variable_snapshots:
        shape_label = "x".join(str(dim) for dim in snapshot.shape) if snapshot.shape else "scalar"
        result_entries.append(
            {
                "result_id": _notebook_stable_uuid(f"{sample_pack.sample_pack_id}:result:snapshot:{snapshot.snapshot_id}"),
                "source_task_id": _notebook_stable_uuid(f"{sample_pack.sample_pack_id}:task:snapshot:{snapshot.snapshot_id}"),
                "result_type": _notebook_snapshot_result_type(snapshot),
                "title": snapshot.variable_name,
                "summary": f"{snapshot.dtype} {shape_label}",
                "created_at": int(snapshot_finish_times.get(snapshot.snapshot_id, last_active_at_ns)),
                "pinned": snapshot.snapshot_id in recovery_snapshot_ids,
                "data_size_bytes": _notebook_snapshot_nbytes(snapshot),
                "metadata": {
                    "asset_path": snapshot.asset_path,
                    "snapshot_id": snapshot.snapshot_id,
                    "storage_kind": snapshot.storage_kind,
                    "dtype": snapshot.dtype,
                    "shape": _notebook_compact_json(snapshot.shape),
                },
            }
        )

    result_entries.append(
        {
            "result_id": _notebook_stable_uuid(f"{sample_pack.sample_pack_id}:result:recovery-record"),
            "source_task_id": _notebook_stable_uuid(f"{sample_pack.sample_pack_id}:task:recovery-record"),
            "result_type": "Report",
            "title": f"{sample_pack.sample_pack_id} recovery record",
            "summary": recovery_record.trigger,
            "created_at": int(last_active_at_ns),
            "pinned": True,
            "data_size_bytes": max(len(recovery_record.resume_token.encode("utf-8")), 64),
            "metadata": {
                "asset_path": recovery_record.asset_path,
                "record_id": recovery_record.record_id,
                "resume_token": recovery_record.resume_token,
                "clean_shutdown": "true" if recovery_record.clean_shutdown else "false",
            },
        }
    )

    total_result_bytes = sum(int(entry["data_size_bytes"]) for entry in result_entries)
    result_dock_payload = {
        "dock_id": dock_id,
        "max_entries": max(len(result_entries) + 8, 32),
        "max_total_bytes": max(total_result_bytes + 2048, 4096),
        "entries": result_entries,
    }
    result_dock_json = _notebook_compact_json(result_dock_payload)

    open_documents = [
        {
            "document_id": notebook_document_id,
            "file_path": session_object.notebook_path,
            "cursor_line": max(len(session_object.cell_order), 1),
            "cursor_column": 1,
            "scroll_position": max(len(session_object.cell_order) - 1, 0),
            "is_modified": not recovery_record.clean_shutdown,
            "document_role": "notebook_session",
            "sample_pack_id": sample_pack.sample_pack_id,
            "session_id": session_object.session_id,
            "active_cell_id": active_cell_id,
        }
    ]
    for index, document_path in enumerate(session_object.attached_documents, start=1):
        open_documents.append(
            {
                "document_id": _notebook_stable_uuid(f"{sample_pack.sample_pack_id}:document:{document_path}"),
                "file_path": document_path,
                "cursor_line": index,
                "cursor_column": 1,
                "scroll_position": max(index - 1, 0),
                "is_modified": False,
                "document_role": "attached_document",
                "sample_pack_id": sample_pack.sample_pack_id,
                "session_id": session_object.session_id,
                "linked_notebook_document_id": notebook_document_id,
            }
        )

    unsaved_changes = []
    if not recovery_record.clean_shutdown:
        unsaved_changes.append(
            {
                "document_id": notebook_document_id,
                "change_type": 0,
                "description": f"{sample_pack.sample_pack_id} notebook autosave recovery bridge",
                "backup_path": f"recovery/{sample_pack.sample_pack_id}/{Path(session_object.notebook_path).name}.autosave",
                "sample_pack_id": sample_pack.sample_pack_id,
                "session_id": session_object.session_id,
                "record_id": recovery_record.record_id,
                "resume_token": recovery_record.resume_token,
                "active_cell_id": active_cell_id,
            }
        )

    notebook_recovery_state = {
        "sample_pack_id": sample_pack.sample_pack_id,
        "workspace_session_id": workspace_shell_session_id,
        "active_context_id": context_id,
        "layout_id": layout_id,
        "result_dock_id": dock_id,
        "session_id": session_object.session_id,
        "record_id": recovery_record.record_id,
        "resume_token": recovery_record.resume_token,
        "trigger": recovery_record.trigger,
        "notebook_path": session_object.notebook_path,
        "active_cell_id": active_cell_id,
        "restored_cell_ids": list(recovery_record.restored_cell_ids),
        "snapshot_ids": list(recovery_record.snapshot_ids),
        "clean_shutdown": recovery_record.clean_shutdown,
        "cache_asset_path": recovery_record.cache_asset_path,
        "recovery_record_asset_path": recovery_record.asset_path,
        "workspace_result_asset_path": sample_pack.workspace_result_pack.asset_path,
    }
    crash_recovery_snapshot_payload = {
        "snapshot_id": _notebook_stable_uuid(f"{recovery_record.record_id}:snapshot"),
        "created_at": int(last_active_at_ns),
        "session_state_json": workspace_session_json,
        "layout_state_json": layout_state_json,
        "active_context_json": active_context_json,
        "notebook_recovery_state": notebook_recovery_state,
        "open_documents": open_documents,
        "unsaved_changes": unsaved_changes,
    }
    crash_recovery_snapshot_json = _notebook_compact_json(crash_recovery_snapshot_payload)

    diagnostics = list(validation.diagnostics)
    diagnostics.append(
        _notebook_validation_record(
            "HALA_NOTEBOOK_SHELL_BRIDGE_READY",
            DiagnosticSeverity.INFO if validation.valid else DiagnosticSeverity.WARNING,
            "notebook sample pack has been projected into workspace session, active context, result dock, and crash recovery shell payloads",
            sample_pack_id=sample_pack.sample_pack_id,
            result_entry_count=len(result_entries),
            open_document_count=len(open_documents),
        )
    )

    return NotebookShellWorkspaceBridge(
        packet=HALA_NOTEBOOK_SHELL_BRIDGE_PACKET,
        sample_pack_id=sample_pack.sample_pack_id,
        session_id=session_object.session_id,
        workspace_session_payload=workspace_session_payload,
        active_context_payload=active_context_payload,
        layout_payload=layout_payload,
        result_dock_payload=result_dock_payload,
        crash_recovery_snapshot_payload=crash_recovery_snapshot_payload,
        diagnostics=tuple(diagnostics),
        asset_path=_notebook_shell_bridge_asset_path(sample_pack.sample_pack_id),
        workspace_session_json=workspace_session_json,
        active_context_json=active_context_json,
        layout_state_json=layout_state_json,
        result_dock_json=result_dock_json,
        crash_recovery_snapshot_json=crash_recovery_snapshot_json,
    )


def hala_notebook_validate_shell_workspace_bridge(
    sample_pack: (
        str
        | NotebookUsabilityInteractionRegressionSamplePack
        | NotebookShellWorkspaceBridge
    ),
    bridge: NotebookShellWorkspaceBridge | None = None,
) -> NotebookValidationReport:
    if isinstance(sample_pack, NotebookShellWorkspaceBridge):
        if bridge is not None:
            raise TypeError(
                "bridge must be omitted when sample_pack is already a NotebookShellWorkspaceBridge"
            )
        bridge = sample_pack
        sample_pack = _notebook_sample_pack_by_id(bridge.sample_pack_id)
    elif isinstance(sample_pack, str):
        sample_pack = _notebook_sample_pack_by_id(sample_pack)
    elif not isinstance(sample_pack, NotebookUsabilityInteractionRegressionSamplePack):
        raise TypeError(
            "sample_pack must be a sample pack id, NotebookUsabilityInteractionRegressionSamplePack, "
            "or NotebookShellWorkspaceBridge"
        )

    bridge = bridge if bridge is not None else hala_notebook_build_shell_workspace_bridge(sample_pack)
    diagnostics = []
    valid = True
    top_level_valid, top_level_diagnostics = _notebook_validate_top_level_contract(
        validation_prefix="HALA_NOTEBOOK_SHELL_BRIDGE",
        object_kind="shell workspace bridge",
        packet=bridge.packet,
        expected_packet=HALA_NOTEBOOK_SHELL_BRIDGE_PACKET,
        schema_version=bridge.schema_version,
        version_tag=bridge.version_tag,
        sample_pack_id=sample_pack.sample_pack_id,
        session_id=bridge.session_id,
    )
    diagnostics.extend(top_level_diagnostics)
    if not top_level_valid:
        valid = False
    session_object = sample_pack.workspace_result_pack.session_object
    recovery_record = sample_pack.recovery_cache_pack.recovery_record
    trace_entries = tuple(sample_pack.workspace_result_pack.execution_traces)
    snapshot_entries = tuple(sample_pack.workspace_result_pack.variable_snapshots)
    workspace_payload = dict(bridge.workspace_session_payload)
    active_context_payload = dict(bridge.active_context_payload)
    layout_payload = dict(bridge.layout_payload)
    result_dock_payload = dict(bridge.result_dock_payload)
    recovery_snapshot_payload = dict(bridge.crash_recovery_snapshot_payload)
    environment_variables = dict(workspace_payload.get("environment_variables") or {})
    result_entries = tuple(result_dock_payload.get("entries") or ())
    open_documents = tuple(recovery_snapshot_payload.get("open_documents") or ())
    unsaved_changes = tuple(recovery_snapshot_payload.get("unsaved_changes") or ())
    expected_trace_count = len(trace_entries)
    expected_snapshot_count = len(snapshot_entries)
    expected_active_cell_id = session_object.active_cell_id or ""
    expected_workspace_session_json = _notebook_compact_json(workspace_payload)
    expected_active_context_json = _notebook_compact_json(active_context_payload)
    expected_layout_state_json = _notebook_compact_json(layout_payload)
    expected_result_dock_json = _notebook_compact_json(result_dock_payload)
    expected_crash_recovery_snapshot_json = _notebook_compact_json(recovery_snapshot_payload)
    workspace_session_id = workspace_payload.get("session_id")
    notebook_binding_payload = workspace_payload.get("notebook_binding")
    notebook_focus_payload = active_context_payload.get("notebook_focus")
    notebook_recovery_state = recovery_snapshot_payload.get("notebook_recovery_state")
    layout_root_payload = layout_payload.get("root")
    floating_panels = tuple(
        panel
        for panel in layout_payload.get("floating_panels") or ()
        if isinstance(panel, Mapping)
    )

    if bridge.packet != HALA_NOTEBOOK_SHELL_BRIDGE_PACKET:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_PACKET_INVALID",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge does not use the frozen notebook shell bridge packet id",
                sample_pack_id=sample_pack.sample_pack_id,
                packet=bridge.packet,
            )
        )
        valid = False

    if bridge.sample_pack_id != sample_pack.sample_pack_id:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_SAMPLE_ID_MISMATCH",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge sample id does not match the frozen sample pack",
                bridge_sample_pack_id=bridge.sample_pack_id,
                sample_pack_id=sample_pack.sample_pack_id,
            )
        )
        valid = False

    if bridge.session_id != session_object.session_id:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_SESSION_ID_MISMATCH",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge session id does not match the notebook session object",
                bridge_session_id=bridge.session_id,
                session_id=session_object.session_id,
            )
        )
        valid = False

    expected_asset_path = _notebook_shell_bridge_asset_path(sample_pack.sample_pack_id)
    if bridge.asset_path != expected_asset_path:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_ASSET_PATH_INVALID",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge asset path is not aligned with the frozen desktop shell bridge route",
                sample_pack_id=sample_pack.sample_pack_id,
                expected_asset_path=expected_asset_path,
                actual_asset_path=bridge.asset_path,
            )
        )
        valid = False

    for json_field, actual_value, expected_value in (
        ("workspace_session_json", bridge.workspace_session_json, expected_workspace_session_json),
        ("active_context_json", bridge.active_context_json, expected_active_context_json),
        ("layout_state_json", bridge.layout_state_json, expected_layout_state_json),
        ("result_dock_json", bridge.result_dock_json, expected_result_dock_json),
        (
            "crash_recovery_snapshot_json",
            bridge.crash_recovery_snapshot_json,
            expected_crash_recovery_snapshot_json,
        ),
    ):
        if actual_value != expected_value:
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_SHELL_BRIDGE_NATIVE_JSON_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "shell workspace bridge shell-state json mirror is not aligned with the structured payload",
                    sample_pack_id=sample_pack.sample_pack_id,
                    json_field=json_field,
                    expected_value=expected_value,
                    actual_value=actual_value,
                )
            )
            valid = False

    for recovery_field, expected_value in (
        ("session_state_json", bridge.workspace_session_json),
        ("active_context_json", bridge.active_context_json),
        ("layout_state_json", bridge.layout_state_json),
    ):
        actual_value = recovery_snapshot_payload.get(recovery_field)
        if not isinstance(actual_value, str):
            actual_value = None
        if actual_value != expected_value:
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_SHELL_BRIDGE_RECOVERY_JSON_REFERENCE_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "shell workspace bridge recovery snapshot payload does not reference the canonical shell-state json mirrors",
                    sample_pack_id=sample_pack.sample_pack_id,
                    recovery_field=recovery_field,
                    expected_value=expected_value,
                    actual_value=actual_value,
                )
            )
            valid = False

    expected_env = {
        "HALA_NOTEBOOK_SAMPLE_PACK": sample_pack.sample_pack_id,
        "HALA_NOTEBOOK_SESSION_ID": session_object.session_id,
        "HALA_NOTEBOOK_PATH": session_object.notebook_path,
        "HALA_NOTEBOOK_KERNEL": session_object.kernel_name,
        "HALA_NOTEBOOK_EXECUTION_PROFILE": session_object.execution_profile_id,
        "HALA_NOTEBOOK_DEBUG_PROFILE": session_object.debug_profile_id,
        "HALA_WORKSPACE_ENTRY": HALA_NOTEBOOK_WORKSPACE_ENTRY,
        "HALA_SCHEDULER_ENTRY": HALA_NOTEBOOK_SCHEDULER_ENTRY,
        "HALA_PROJECT_ENTRY": HALA_NOTEBOOK_PROJECT_ENTRY,
    }
    for key, expected_value in expected_env.items():
        if environment_variables.get(key) != expected_value:
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_SHELL_BRIDGE_ENVIRONMENT_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "shell workspace bridge environment variables do not match the frozen notebook contracts",
                    sample_pack_id=sample_pack.sample_pack_id,
                    environment_key=key,
                    expected_value=expected_value,
                    actual_value=environment_variables.get(key),
                )
            )
            valid = False

    expected_binding = {
        "sample_pack_id": sample_pack.sample_pack_id,
        "workspace_session_id": workspace_session_id,
        "session_id": session_object.session_id,
        "notebook_path": session_object.notebook_path,
        "kernel_name": session_object.kernel_name,
        "kernel_language": session_object.kernel_language,
        "execution_profile_id": session_object.execution_profile_id,
        "debug_profile_id": session_object.debug_profile_id,
        "active_cell_id": expected_active_cell_id,
        "workspace_result_asset_path": sample_pack.workspace_result_pack.asset_path,
        "recovery_cache_asset_path": sample_pack.recovery_cache_pack.asset_path,
        "recovery_record_id": recovery_record.record_id,
        "workspace_entry": HALA_NOTEBOOK_WORKSPACE_ENTRY,
        "scheduler_entry": HALA_NOTEBOOK_SCHEDULER_ENTRY,
        "project_entry": HALA_NOTEBOOK_PROJECT_ENTRY,
    }
    if not isinstance(notebook_binding_payload, Mapping):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_NOTEBOOK_BINDING_MISSING",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge session payload is missing the typed notebook binding contract",
                sample_pack_id=sample_pack.sample_pack_id,
            )
        )
        valid = False
    else:
        for key, expected_value in expected_binding.items():
            if notebook_binding_payload.get(key) != expected_value:
                diagnostics.append(
                    _notebook_validation_record(
                        "HALA_NOTEBOOK_SHELL_BRIDGE_NOTEBOOK_BINDING_MISMATCH",
                        DiagnosticSeverity.WARNING,
                        "shell workspace bridge typed notebook binding does not match the frozen notebook session contract",
                        sample_pack_id=sample_pack.sample_pack_id,
                        binding_key=key,
                        expected_value=expected_value,
                        actual_value=notebook_binding_payload.get(key),
                    )
                )
                valid = False

    expected_focus = {
        "sample_pack_id": sample_pack.sample_pack_id,
        "workspace_session_id": workspace_session_id,
        "session_id": session_object.session_id,
        "active_cell_id": expected_active_cell_id,
        "notebook_document_id": active_context_payload.get("active_document_id"),
        "notebook_panel_id": active_context_payload.get("active_panel_id"),
        "result_panel_id": floating_panels[0].get("panel_id") if floating_panels else None,
        "workspace_result_asset_path": sample_pack.workspace_result_pack.asset_path,
        "recovery_record_id": recovery_record.record_id,
    }
    if not isinstance(notebook_focus_payload, Mapping):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_NOTEBOOK_FOCUS_MISSING",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge active context is missing the typed notebook focus contract",
                sample_pack_id=sample_pack.sample_pack_id,
            )
        )
        valid = False
    else:
        for key, expected_value in expected_focus.items():
            if notebook_focus_payload.get(key) != expected_value:
                diagnostics.append(
                    _notebook_validation_record(
                        "HALA_NOTEBOOK_SHELL_BRIDGE_NOTEBOOK_FOCUS_MISMATCH",
                        DiagnosticSeverity.WARNING,
                        "shell workspace bridge notebook focus payload does not match the frozen notebook interaction anchors",
                        sample_pack_id=sample_pack.sample_pack_id,
                        focus_key=key,
                        expected_value=expected_value,
                        actual_value=notebook_focus_payload.get(key),
                    )
                )
                valid = False

    if not isinstance(layout_root_payload, Mapping) or layout_root_payload.get("panel_role") != "notebook_editor":
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_ROOT_PANEL_ROLE_INVALID",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge layout root does not identify the notebook editor panel",
                sample_pack_id=sample_pack.sample_pack_id,
                panel_role=layout_root_payload.get("panel_role") if isinstance(layout_root_payload, Mapping) else None,
            )
        )
        valid = False
    elif (
        layout_root_payload.get("document_id") != active_context_payload.get("active_document_id")
        or layout_root_payload.get("session_id") != session_object.session_id
        or layout_root_payload.get("active_cell_id") != expected_active_cell_id
    ):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_ROOT_PANEL_BINDING_MISMATCH",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge layout root is not bound to the frozen notebook document and active cell",
                sample_pack_id=sample_pack.sample_pack_id,
                active_document_id=active_context_payload.get("active_document_id"),
                panel_document_id=layout_root_payload.get("document_id"),
                expected_active_cell_id=expected_active_cell_id,
                actual_active_cell_id=layout_root_payload.get("active_cell_id"),
            )
        )
        valid = False

    if not floating_panels or floating_panels[0].get("panel_role") != "result_dock":
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_RESULT_PANEL_ROLE_INVALID",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge layout does not identify the notebook result dock panel",
                sample_pack_id=sample_pack.sample_pack_id,
                panel_role=floating_panels[0].get("panel_role") if floating_panels else None,
            )
        )
        valid = False

    if workspace_payload.get("state") != "Active":
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_WORKSPACE_STATE_INVALID",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge session payload is not marked active",
                sample_pack_id=sample_pack.sample_pack_id,
                state=workspace_payload.get("state"),
            )
        )
        valid = False

    if active_context_payload.get("context_type") != "Notebook":
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_CONTEXT_TYPE_INVALID",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge active context is not anchored to the notebook context type",
                sample_pack_id=sample_pack.sample_pack_id,
                context_type=active_context_payload.get("context_type"),
            )
        )
        valid = False

    if not active_context_payload.get("active_document_id"):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_ACTIVE_DOCUMENT_MISSING",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge active context is missing the active notebook document id",
                sample_pack_id=sample_pack.sample_pack_id,
            )
        )
        valid = False

    if not active_context_payload.get("active_panel_id"):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_ACTIVE_PANEL_MISSING",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge active context is missing the active notebook panel id",
                sample_pack_id=sample_pack.sample_pack_id,
            )
        )
        valid = False

    if not active_context_payload.get("active_project_id"):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_ACTIVE_PROJECT_MISSING",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge active context is missing the active project id",
                sample_pack_id=sample_pack.sample_pack_id,
            )
        )
        valid = False

    expected_recovery_state = {
        "sample_pack_id": sample_pack.sample_pack_id,
        "workspace_session_id": workspace_session_id,
        "active_context_id": active_context_payload.get("context_id"),
        "layout_id": layout_payload.get("layout_id"),
        "result_dock_id": result_dock_payload.get("dock_id"),
        "session_id": session_object.session_id,
        "record_id": recovery_record.record_id,
        "resume_token": recovery_record.resume_token,
        "trigger": recovery_record.trigger,
        "notebook_path": session_object.notebook_path,
        "active_cell_id": expected_active_cell_id,
        "restored_cell_ids": list(recovery_record.restored_cell_ids),
        "snapshot_ids": list(recovery_record.snapshot_ids),
        "clean_shutdown": recovery_record.clean_shutdown,
        "cache_asset_path": recovery_record.cache_asset_path,
        "recovery_record_asset_path": recovery_record.asset_path,
        "workspace_result_asset_path": sample_pack.workspace_result_pack.asset_path,
    }
    if not isinstance(notebook_recovery_state, Mapping):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_RECOVERY_STATE_MISSING",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge crash recovery payload is missing the typed notebook recovery state",
                sample_pack_id=sample_pack.sample_pack_id,
            )
        )
        valid = False
    else:
        for key, expected_value in expected_recovery_state.items():
            if notebook_recovery_state.get(key) != expected_value:
                diagnostics.append(
                    _notebook_validation_record(
                        "HALA_NOTEBOOK_SHELL_BRIDGE_RECOVERY_STATE_MISMATCH",
                        DiagnosticSeverity.WARNING,
                        "shell workspace bridge typed notebook recovery state does not match the frozen recovery record contract",
                        sample_pack_id=sample_pack.sample_pack_id,
                        recovery_key=key,
                        expected_value=expected_value,
                        actual_value=notebook_recovery_state.get(key),
                    )
                )
                valid = False

    expected_result_entry_count = expected_trace_count + expected_snapshot_count + 2
    if len(result_entries) != expected_result_entry_count:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_RESULT_COUNT_MISMATCH",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge result dock does not cover the frozen workspace pack, traces, snapshots, and recovery record one-to-one",
                sample_pack_id=sample_pack.sample_pack_id,
                expected_result_entry_count=expected_result_entry_count,
                actual_result_entry_count=len(result_entries),
            )
        )
        valid = False

    if int(result_dock_payload.get("max_entries", 0)) < len(result_entries):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_RESULT_CAPACITY_INVALID",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge result dock capacity is smaller than the emitted result entry set",
                sample_pack_id=sample_pack.sample_pack_id,
                max_entries=result_dock_payload.get("max_entries"),
                actual_result_entry_count=len(result_entries),
            )
        )
        valid = False

    total_result_bytes = sum(
        int(entry.get("data_size_bytes", 0))
        for entry in result_entries
        if isinstance(entry, Mapping)
    )
    if int(result_dock_payload.get("max_total_bytes", 0)) < total_result_bytes:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_RESULT_BYTES_INVALID",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge result dock byte capacity is smaller than the emitted result payload size",
                sample_pack_id=sample_pack.sample_pack_id,
                max_total_bytes=result_dock_payload.get("max_total_bytes"),
                emitted_result_bytes=total_result_bytes,
            )
        )
        valid = False

    report_entries = [
        entry
        for entry in result_entries
        if isinstance(entry, Mapping) and entry.get("result_type") == "Report"
    ]
    log_entries = [
        entry
        for entry in result_entries
        if isinstance(entry, Mapping) and entry.get("result_type") == "Log"
    ]
    trace_log_keys = {
        (
            str(entry.get("metadata", {}).get("cell_id", "")),
            str(entry.get("title", "")),
        )
        for entry in log_entries
        if isinstance(entry.get("metadata"), Mapping)
    }
    expected_trace_log_keys = {
        (trace.cell_id, f"{trace.cell_id} execution trace")
        for trace in trace_entries
    }
    if trace_log_keys != expected_trace_log_keys:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_TRACE_ENTRY_MISMATCH",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge trace entries do not match the frozen execution trace set",
                sample_pack_id=sample_pack.sample_pack_id,
                expected_trace_entries=sorted(expected_trace_log_keys),
                actual_trace_entries=sorted(trace_log_keys),
            )
        )
        valid = False

    snapshot_result_ids = {
        str(entry.get("metadata", {}).get("snapshot_id", ""))
        for entry in result_entries
        if isinstance(entry, Mapping) and isinstance(entry.get("metadata"), Mapping)
        and entry.get("metadata", {}).get("snapshot_id")
    }
    expected_snapshot_ids = {snapshot.snapshot_id for snapshot in snapshot_entries}
    if snapshot_result_ids != expected_snapshot_ids:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_SNAPSHOT_ENTRY_MISMATCH",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge snapshot entries do not match the frozen variable snapshot set",
                sample_pack_id=sample_pack.sample_pack_id,
                expected_snapshot_ids=sorted(expected_snapshot_ids),
                actual_snapshot_ids=sorted(snapshot_result_ids),
            )
        )
        valid = False

    session_report_found = any(
        isinstance(entry, Mapping)
        and isinstance(entry.get("metadata"), Mapping)
        and entry.get("metadata", {}).get("asset_path") == sample_pack.workspace_result_pack.asset_path
        and entry.get("metadata", {}).get("session_id") == session_object.session_id
        for entry in report_entries
    )
    if not session_report_found:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_SESSION_REPORT_MISSING",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge does not expose the frozen workspace session result pack in the result dock",
                sample_pack_id=sample_pack.sample_pack_id,
                asset_path=sample_pack.workspace_result_pack.asset_path,
            )
        )
        valid = False

    recovery_report_found = any(
        isinstance(entry, Mapping)
        and isinstance(entry.get("metadata"), Mapping)
        and entry.get("metadata", {}).get("asset_path") == recovery_record.asset_path
        and entry.get("metadata", {}).get("record_id") == recovery_record.record_id
        for entry in report_entries
    )
    if not recovery_report_found:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_RECOVERY_REPORT_MISSING",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge does not expose the frozen recovery record in the result dock",
                sample_pack_id=sample_pack.sample_pack_id,
                asset_path=recovery_record.asset_path,
                record_id=recovery_record.record_id,
            )
        )
        valid = False

    if len(open_documents) != 1 + len(session_object.attached_documents):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_OPEN_DOCUMENT_COUNT_MISMATCH",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge crash recovery payload does not carry the notebook and attached documents one-to-one",
                sample_pack_id=sample_pack.sample_pack_id,
                expected_open_document_count=1 + len(session_object.attached_documents),
                actual_open_document_count=len(open_documents),
            )
        )
        valid = False

    if not open_documents or open_documents[0].get("file_path") != session_object.notebook_path:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_NOTEBOOK_DOCUMENT_MISSING",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge crash recovery payload does not start with the frozen notebook document",
                sample_pack_id=sample_pack.sample_pack_id,
                notebook_path=session_object.notebook_path,
            )
        )
        valid = False
    elif (
        open_documents[0].get("document_role") != "notebook_session"
        or open_documents[0].get("session_id") != session_object.session_id
        or open_documents[0].get("active_cell_id") != expected_active_cell_id
    ):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_NOTEBOOK_DOCUMENT_BINDING_MISMATCH",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge notebook recovery document entry does not preserve the frozen notebook session binding",
                sample_pack_id=sample_pack.sample_pack_id,
                document_role=open_documents[0].get("document_role"),
                session_id=open_documents[0].get("session_id"),
                active_cell_id=open_documents[0].get("active_cell_id"),
            )
        )
        valid = False

    for document in open_documents[1:]:
        if (
            document.get("document_role") != "attached_document"
            or document.get("session_id") != session_object.session_id
            or document.get("linked_notebook_document_id") != open_documents[0].get("document_id")
        ):
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_SHELL_BRIDGE_ATTACHED_DOCUMENT_BINDING_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "shell workspace bridge attached documents are not tied back to the frozen notebook session entry",
                    sample_pack_id=sample_pack.sample_pack_id,
                    document_role=document.get("document_role"),
                    session_id=document.get("session_id"),
                    linked_notebook_document_id=document.get("linked_notebook_document_id"),
                )
            )
            valid = False
            break

    if not recovery_record.clean_shutdown and not unsaved_changes:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_UNSAVED_CHANGE_MISSING",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge recovery payload is missing autosave recovery data for an unclean shutdown sample",
                sample_pack_id=sample_pack.sample_pack_id,
            )
        )
        valid = False

    if recovery_record.clean_shutdown and unsaved_changes:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_UNSAVED_CHANGE_UNEXPECTED",
                DiagnosticSeverity.WARNING,
                "shell workspace bridge recovery payload carries unsaved changes even though the sample was marked clean shutdown",
                sample_pack_id=sample_pack.sample_pack_id,
                unsaved_change_count=len(unsaved_changes),
            )
        )
        valid = False

    for change in unsaved_changes:
        if (
            change.get("sample_pack_id") != sample_pack.sample_pack_id
            or change.get("session_id") != session_object.session_id
            or change.get("record_id") != recovery_record.record_id
            or change.get("resume_token") != recovery_record.resume_token
            or change.get("active_cell_id") != expected_active_cell_id
        ):
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_SHELL_BRIDGE_UNSAVED_CHANGE_BINDING_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "shell workspace bridge unsaved-change payload is not tied to the frozen notebook recovery state",
                    sample_pack_id=sample_pack.sample_pack_id,
                    record_id=change.get("record_id"),
                    resume_token=change.get("resume_token"),
                    active_cell_id=change.get("active_cell_id"),
                )
            )
            valid = False
            break

    if valid:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_SHELL_BRIDGE_VALIDATED",
                DiagnosticSeverity.INFO,
                "shell workspace bridge covers the frozen notebook workspace, trace, snapshot, and recovery objects for desktop shell integration",
                sample_pack_id=sample_pack.sample_pack_id,
                trace_count=expected_trace_count,
                snapshot_count=expected_snapshot_count,
                result_entry_count=len(result_entries),
            )
        )

    return NotebookValidationReport(
        validation_id=f"shell_workspace_bridge.{sample_pack.sample_pack_id}",
        valid=valid,
        diagnostics=tuple(diagnostics),
    )


def _notebook_foundation_bundle_validation(
    *,
    bundle_packet: str,
    bundle_schema_version: int,
    bundle_version_tag: str,
    workspace_entry: NotebookWorkspaceEntry,
    asset_manifest: Mapping[str, str],
    sample_acceptance: Mapping[str, NotebookAcceptanceEvaluation],
    shell_workspace_bridges: Sequence[NotebookShellWorkspaceBridge],
    regression_samples: Sequence[NotebookUsabilityInteractionRegressionSamplePack],
    formal_objects: Sequence[NotebookFormalObject],
    formal_asset_packs: Sequence[NotebookFormalAssetPack],
    template_assets: Sequence[NotebookTemplateAsset],
    stage_deliverables: Sequence[NotebookStageDeliverable],
    hardware_promotion_evaluation: NotebookHardwarePromotionEvaluation,
    foundation_freeze_readiness_report: NotebookFoundationFreezeReadinessReport | None = None,
    require_freeze_readiness_report: bool = True,
) -> NotebookValidationReport:
    diagnostics = []
    valid = True
    top_level_valid, top_level_diagnostics = _notebook_validate_top_level_contract(
        validation_prefix="HALA_NOTEBOOK_FOUNDATION_BUNDLE",
        object_kind="foundation bundle",
        packet=bundle_packet,
        expected_packet=HALA_NOTEBOOK_FOUNDATION_BUNDLE_PACKET,
        schema_version=bundle_schema_version,
        version_tag=bundle_version_tag,
        asset_path="foundation_bundle",
    )
    diagnostics.extend(top_level_diagnostics)
    if not top_level_valid:
        valid = False
    workspace_validation = hala_notebook_validate_workspace_entry(workspace_entry)
    diagnostics.extend(workspace_validation.diagnostics)
    if not workspace_validation.valid:
        valid = False

    expected_sample_ids = {sample.sample_pack_id for sample in regression_samples}
    actual_sample_ids = set(sample_acceptance)
    bridge_sample_ids = {bridge.sample_pack_id for bridge in shell_workspace_bridges}
    sample_pack_by_id = {
        sample.sample_pack_id: sample for sample in regression_samples
    }

    missing_acceptance = sorted(expected_sample_ids - actual_sample_ids)
    if missing_acceptance:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_FOUNDATION_BUNDLE_ACCEPTANCE_MISSING",
                DiagnosticSeverity.WARNING,
                "foundation bundle is missing acceptance evaluations for frozen notebook samples",
                missing_sample_ids=missing_acceptance,
            )
        )
        valid = False

    failing_acceptance = sorted(
        sample_pack_id for sample_pack_id, evaluation in sample_acceptance.items() if not evaluation.passed
    )
    if failing_acceptance:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_FOUNDATION_BUNDLE_ACCEPTANCE_FAILED",
                DiagnosticSeverity.WARNING,
                "foundation bundle acceptance evaluations contain failing frozen notebook samples",
                failing_sample_ids=failing_acceptance,
            )
        )
        valid = False

    if bridge_sample_ids != expected_sample_ids:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_FOUNDATION_BUNDLE_BRIDGE_MISMATCH",
                DiagnosticSeverity.WARNING,
                "foundation bundle shell workspace bridges do not cover the frozen regression samples one-to-one",
                expected_sample_ids=sorted(expected_sample_ids),
                bridge_sample_ids=sorted(bridge_sample_ids),
            )
        )
        valid = False

    for bridge in shell_workspace_bridges:
        sample_pack = sample_pack_by_id.get(bridge.sample_pack_id)
        if sample_pack is None:
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_FOUNDATION_BUNDLE_BRIDGE_SAMPLE_MISSING",
                    DiagnosticSeverity.WARNING,
                    "foundation bundle contains a shell workspace bridge that does not map to a frozen regression sample",
                    bridge_sample_pack_id=bridge.sample_pack_id,
                )
            )
            valid = False
            continue
        bridge_validation = hala_notebook_validate_shell_workspace_bridge(sample_pack, bridge=bridge)
        diagnostics.extend(bridge_validation.diagnostics)
        if not bridge_validation.valid:
            valid = False

    if "foundation_bundle" not in asset_manifest:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_FOUNDATION_BUNDLE_ASSET_MISSING",
                DiagnosticSeverity.WARNING,
                "foundation bundle asset manifest does not expose the bundle entry itself",
                manifest_keys=sorted(asset_manifest),
            )
        )
        valid = False

    if require_freeze_readiness_report and "foundation_freeze_readiness_report" not in asset_manifest:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_FOUNDATION_BUNDLE_READINESS_ASSET_MISSING",
                DiagnosticSeverity.WARNING,
                "foundation bundle asset manifest does not expose the frozen notebook foundation freeze readiness report",
                manifest_keys=sorted(asset_manifest),
            )
        )
        valid = False

    if "workspace_route_catalog" not in asset_manifest:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_FOUNDATION_BUNDLE_ROUTE_CATALOG_ASSET_MISSING",
                DiagnosticSeverity.WARNING,
                "foundation bundle asset manifest does not expose the frozen notebook workspace route catalog",
                manifest_keys=sorted(asset_manifest),
            )
        )
        valid = False

    if require_freeze_readiness_report and foundation_freeze_readiness_report is None:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_FOUNDATION_BUNDLE_READINESS_REPORT_MISSING",
                DiagnosticSeverity.WARNING,
                "foundation bundle does not carry the frozen notebook foundation freeze readiness report object",
            )
        )
        valid = False

    if foundation_freeze_readiness_report is not None:
        readiness_valid, readiness_diagnostics = _notebook_validate_foundation_freeze_readiness_report_contract(
            foundation_freeze_readiness_report
        )
        diagnostics.extend(readiness_diagnostics)
        if not readiness_valid:
            valid = False
        if foundation_freeze_readiness_report.current_stage != workspace_entry.foundation_packet.stage:
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_FOUNDATION_BUNDLE_READINESS_STAGE_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "foundation freeze readiness report stage does not match the frozen notebook foundation packet stage",
                    readiness_stage=foundation_freeze_readiness_report.current_stage.value,
                    foundation_stage=workspace_entry.foundation_packet.stage.value,
                )
            )
            valid = False
        if (
            foundation_freeze_readiness_report.public_capabilities
            != workspace_entry.foundation_packet.public_capabilities
        ):
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_FOUNDATION_BUNDLE_READINESS_PUBLIC_CAPABILITY_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "foundation freeze readiness report public capabilities do not match the frozen notebook foundation packet",
                )
            )
            valid = False
        if (
            foundation_freeze_readiness_report.internal_validation_only_capabilities
            != workspace_entry.foundation_packet.internal_validation_only_capabilities
        ):
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_FOUNDATION_BUNDLE_READINESS_INTERNAL_CAPABILITY_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "foundation freeze readiness report internal-validation-only capabilities do not match the frozen notebook foundation packet",
                )
            )
            valid = False
        ipynb_bridge = next(
            (
                bridge
                for bridge in workspace_entry.foundation_packet.external_bridges
                if bridge.bridge_id == "ipynb_import_export_bridge"
            ),
            None,
        )
        if ipynb_bridge is None:
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_FOUNDATION_BUNDLE_IPYNB_BRIDGE_MISSING",
                    DiagnosticSeverity.WARNING,
                    "foundation packet does not expose the ipynb import/export bridge required by the readiness report",
                )
            )
            valid = False
        elif (
            foundation_freeze_readiness_report.ipynb_import_export_bridge_exit_condition
            != ipynb_bridge.exit_condition
        ):
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_FOUNDATION_BUNDLE_READINESS_BRIDGE_EXIT_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "foundation freeze readiness report ipynb bridge exit condition does not match the frozen bridge contract",
                )
            )
            valid = False

    missing_workspace_bundle_assets = sorted(
        _notebook_workspace_bundle_asset_id(sample_pack_id)
        for sample_pack_id in expected_sample_ids
        if _notebook_workspace_bundle_asset_id(sample_pack_id) not in asset_manifest
    )
    if missing_workspace_bundle_assets:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_FOUNDATION_BUNDLE_WORKSPACE_BUNDLE_ASSET_MISSING",
                DiagnosticSeverity.WARNING,
                "foundation bundle asset manifest does not expose standalone workspace bundles for every frozen regression sample",
                missing_workspace_bundle_assets=missing_workspace_bundle_assets,
            )
        )
        valid = False

    missing_bridge_assets = sorted(
        _notebook_shell_bridge_asset_id(sample_pack_id)
        for sample_pack_id in expected_sample_ids
        if _notebook_shell_bridge_asset_id(sample_pack_id) not in asset_manifest
    )
    if missing_bridge_assets:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_FOUNDATION_BUNDLE_SHELL_BRIDGE_ASSET_MISSING",
                DiagnosticSeverity.WARNING,
                "foundation bundle asset manifest does not expose standalone shell workspace bridge assets for every frozen regression sample",
                missing_bridge_assets=missing_bridge_assets,
            )
        )
        valid = False

    missing_reference_ipynb_assets = sorted(
        _notebook_reference_ipynb_asset_id(sample_pack_id)
        for sample_pack_id in expected_sample_ids
        if _notebook_reference_ipynb_asset_id(sample_pack_id) not in asset_manifest
    )
    if missing_reference_ipynb_assets:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_FOUNDATION_BUNDLE_REFERENCE_IPYNB_ASSET_MISSING",
                DiagnosticSeverity.WARNING,
                "foundation bundle asset manifest does not expose standalone reference ipynb assets for every frozen regression sample",
                missing_reference_ipynb_assets=missing_reference_ipynb_assets,
            )
        )
        valid = False

    missing_workspace_result_pack_assets = sorted(
        _notebook_workspace_result_pack_asset_id(sample_pack_id)
        for sample_pack_id in expected_sample_ids
        if _notebook_workspace_result_pack_asset_id(sample_pack_id) not in asset_manifest
    )
    if missing_workspace_result_pack_assets:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_FOUNDATION_BUNDLE_WORKSPACE_RESULT_PACK_ASSET_MISSING",
                DiagnosticSeverity.WARNING,
                "foundation bundle asset manifest does not expose standalone workspace session result object packs for every frozen regression sample",
                missing_workspace_result_pack_assets=missing_workspace_result_pack_assets,
            )
        )
        valid = False

    missing_recovery_cache_pack_assets = sorted(
        _notebook_recovery_cache_pack_asset_id(sample_pack_id)
        for sample_pack_id in expected_sample_ids
        if _notebook_recovery_cache_pack_asset_id(sample_pack_id) not in asset_manifest
    )
    if missing_recovery_cache_pack_assets:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_FOUNDATION_BUNDLE_RECOVERY_CACHE_PACK_ASSET_MISSING",
                DiagnosticSeverity.WARNING,
                "foundation bundle asset manifest does not expose standalone execution recovery cache packs for every frozen regression sample",
                missing_recovery_cache_pack_assets=missing_recovery_cache_pack_assets,
            )
        )
        valid = False

    foundation_stage_deliverables = tuple(
        deliverable
        for deliverable in stage_deliverables
        if deliverable.stage == NotebookStage.FOUNDATION_FROZEN
    )
    foundation_categories = {
        deliverable.category for deliverable in foundation_stage_deliverables
    }
    missing_categories = sorted(
        category
        for category in _NOTEBOOK_REQUIRED_STAGE_DELIVERABLE_CATEGORIES
        if category not in foundation_categories
    )
    if missing_categories:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_FOUNDATION_BUNDLE_STAGE_DELIVERABLE_CATEGORY_MISSING",
                DiagnosticSeverity.WARNING,
                "foundation bundle stage deliverables do not cover every frozen-stage delivery category",
                missing_categories=missing_categories,
                present_categories=sorted(foundation_categories),
            )
        )
        valid = False

    known_asset_paths: set[str] = set()

    def register_asset(asset_path: str) -> None:
        if not asset_path:
            return
        known_asset_paths.add(asset_path)
        if asset_path.endswith(".json"):
            known_asset_paths.add(asset_path[:-5])
        if asset_path.endswith(".ipynb"):
            known_asset_paths.add(asset_path[:-6])

    for relative_path in asset_manifest.values():
        register_asset(relative_path)
    for formal_object in formal_objects:
        register_asset(formal_object.asset_path)
    for formal_asset_pack in formal_asset_packs:
        register_asset(formal_asset_pack.asset_path)
    for template_asset in template_assets:
        register_asset(template_asset.asset_path)
    for sample_pack in regression_samples:
        register_asset(sample_pack.asset_path)
        register_asset(sample_pack.workspace_result_pack.asset_path)
        register_asset(sample_pack.recovery_cache_pack.asset_path)
    for bridge in shell_workspace_bridges:
        register_asset(bridge.asset_path)
    register_asset(hardware_promotion_evaluation.asset_path)
    if foundation_freeze_readiness_report is not None:
        register_asset(foundation_freeze_readiness_report.asset_path)
    register_asset(workspace_entry.asset_path)
    register_asset(workspace_entry.route_catalog.asset_path)
    register_asset(workspace_entry.foundation_packet.shared_foundation_alignment.runtime_error_model)
    register_asset(workspace_entry.foundation_packet.shared_foundation_alignment.diagnostic_tags)
    register_asset(
        workspace_entry.foundation_packet.shared_foundation_alignment.allocator_and_object_pool
    )
    register_asset(
        workspace_entry.foundation_packet.shared_foundation_alignment.array_tensor_sparse_container
    )
    register_asset(workspace_entry.foundation_packet.shared_foundation_alignment.numeric_special_core)
    for runtime_alignment in workspace_entry.foundation_packet.runtime_alignment:
        register_asset(runtime_alignment)

    unresolved_stage_deliverables = []
    for deliverable in foundation_stage_deliverables:
        if deliverable.asset_path in known_asset_paths:
            continue
        prefix = deliverable.asset_path.rstrip("/") + "/"
        if any(relative_path.startswith(prefix) for relative_path in asset_manifest.values()):
            continue
        if any(
            bridge.asset_path == deliverable.asset_path
            or bridge.asset_path.startswith(prefix)
            for bridge in shell_workspace_bridges
        ):
            continue
        unresolved_stage_deliverables.append(
            {
                "deliverable_id": deliverable.deliverable_id,
                "category": deliverable.category,
                "asset_path": deliverable.asset_path,
            }
        )
    if unresolved_stage_deliverables:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_FOUNDATION_BUNDLE_STAGE_DELIVERABLE_ASSET_UNRESOLVED",
                DiagnosticSeverity.WARNING,
                "foundation bundle stage deliverables are not backed by frozen assets or shared foundation routes",
                unresolved_stage_deliverables=unresolved_stage_deliverables,
            )
        )
        valid = False

    if (
        foundation_freeze_readiness_report is not None
        and foundation_freeze_readiness_report.foundation_ready != valid
    ):
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_FOUNDATION_BUNDLE_READINESS_FLAG_MISMATCH",
                DiagnosticSeverity.WARNING,
                "foundation freeze readiness report foundation_ready flag does not match bundle validation",
                report_foundation_ready=foundation_freeze_readiness_report.foundation_ready,
                bundle_valid=valid,
            )
        )
        valid = False

    if valid:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_FOUNDATION_BUNDLE_VALIDATED",
                DiagnosticSeverity.INFO,
                "foundation bundle aligns workspace entry, acceptance, and shell bridge payloads for the frozen notebook surface",
                regression_sample_count=len(expected_sample_ids),
                shell_bridge_count=len(shell_workspace_bridges),
                manifest_entry_count=len(asset_manifest),
            )
        )

    return NotebookValidationReport(
        validation_id="foundation_bundle.interactive_notebook_kernel",
        valid=valid,
        diagnostics=tuple(diagnostics),
    )


def hala_notebook_validate_foundation_bundle(
    bundle: NotebookFoundationBundle | None = None,
) -> NotebookValidationReport:
    active_bundle = bundle if bundle is not None else hala_notebook_foundation_bundle()
    return _notebook_foundation_bundle_validation(
        bundle_packet=active_bundle.packet,
        bundle_schema_version=active_bundle.schema_version,
        bundle_version_tag=active_bundle.version_tag,
        workspace_entry=active_bundle.workspace_entry,
        asset_manifest=active_bundle.asset_manifest,
        sample_acceptance=active_bundle.sample_acceptance,
        shell_workspace_bridges=active_bundle.shell_workspace_bridges,
        regression_samples=active_bundle.regression_samples,
        formal_objects=active_bundle.formal_objects,
        formal_asset_packs=active_bundle.formal_asset_packs,
        template_assets=active_bundle.template_assets,
        stage_deliverables=active_bundle.stage_deliverables,
        hardware_promotion_evaluation=active_bundle.hardware_promotion_evaluation,
        foundation_freeze_readiness_report=active_bundle.foundation_freeze_readiness_report,
    )


def hala_notebook_foundation_bundle() -> NotebookFoundationBundle:
    foundation_packet = hala_notebook_foundation_packet()
    workspace_entry = hala_notebook_workspace_entry()
    regression_samples = hala_notebook_regression_sample_packs()
    sample_acceptance = {
        sample_pack.sample_pack_id: hala_notebook_acceptance_for_sample_pack(sample_pack)
        for sample_pack in regression_samples
    }
    shell_workspace_bridges = tuple(
        hala_notebook_build_shell_workspace_bridge(sample_pack) for sample_pack in regression_samples
    )
    asset_manifest = hala_notebook_asset_manifest()
    foundation_freeze_readiness_report = hala_notebook_foundation_freeze_readiness_report()
    validation = _notebook_foundation_bundle_validation(
        bundle_packet=HALA_NOTEBOOK_FOUNDATION_BUNDLE_PACKET,
        bundle_schema_version=HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION,
        bundle_version_tag=HALA_NOTEBOOK_OBJECT_VERSION_TAG,
        workspace_entry=workspace_entry,
        asset_manifest=asset_manifest,
        sample_acceptance=sample_acceptance,
        shell_workspace_bridges=shell_workspace_bridges,
        regression_samples=regression_samples,
        formal_objects=hala_notebook_formal_objects(),
        formal_asset_packs=hala_notebook_formal_asset_packs(),
        template_assets=hala_notebook_template_assets(),
        stage_deliverables=hala_notebook_stage_deliverables(),
        hardware_promotion_evaluation=hala_notebook_hardware_promotion_evaluation(),
        foundation_freeze_readiness_report=foundation_freeze_readiness_report,
    )
    return NotebookFoundationBundle(
        packet=HALA_NOTEBOOK_FOUNDATION_BUNDLE_PACKET,
        foundation_packet=foundation_packet,
        workspace_entry=workspace_entry,
        foundation_freeze_readiness_report=foundation_freeze_readiness_report,
        asset_manifest=asset_manifest,
        formal_objects=hala_notebook_formal_objects(),
        formal_asset_packs=hala_notebook_formal_asset_packs(),
        workflow_contracts=hala_notebook_workflow_contracts(),
        acceptance_gates=hala_notebook_acceptance_gates(),
        template_assets=hala_notebook_template_assets(),
        stage_deliverables=hala_notebook_stage_deliverables(),
        external_bridges=hala_notebook_external_bridges(),
        hardware_promotion_evaluation=hala_notebook_hardware_promotion_evaluation(),
        regression_samples=regression_samples,
        sample_acceptance=sample_acceptance,
        shell_workspace_bridges=shell_workspace_bridges,
        validation=validation,
    )


def hala_notebook_foundation_manifest() -> Dict[str, Any]:
    foundation_bundle = hala_notebook_foundation_bundle()
    foundation_packet = foundation_bundle.foundation_packet
    workspace_entry = foundation_bundle.workspace_entry
    route_catalog = workspace_entry.route_catalog
    asset_manifest = dict(hala_notebook_asset_manifest())
    asset_paths = [f"rsrc/hala-notebook/{relative_path}" for relative_path in asset_manifest.values()]
    return {
        "packet": foundation_packet.packet,
        "stage": foundation_packet.stage.value,
        "version_semantics": foundation_packet.version_semantics,
        "surface_packet": foundation_packet.surface_packet.to_dict(),
        "foundation_packet": foundation_packet.to_dict(),
        "foundation_bundle": foundation_bundle.to_dict(),
        "foundation_freeze_readiness_report": foundation_bundle.foundation_freeze_readiness_report.to_dict(),
        "workspace_entry": workspace_entry.to_dict(),
        "workspace_entry_id": workspace_entry.entry_id,
        "workspace_routes": _plain_value(route_catalog.routes),
        "route_catalog": route_catalog.to_dict(),
        "minimum_integration_set_complete": workspace_entry.minimum_integration_set_complete,
        "workspace_bundle_names": list(hala_notebook_workspace_bundle_names()),
        "asset_manifest": asset_manifest,
        "asset_paths": asset_paths,
        "frozen_objects": list(foundation_packet.frozen_objects),
        "public_capabilities": list(foundation_packet.public_capabilities),
        "internal_validation_capabilities": list(foundation_packet.internal_validation_capabilities),
        "internal_validation_only_capabilities": list(foundation_packet.internal_validation_only_capabilities),
        "capability_contracts": _plain_value(foundation_packet.capability_contracts),
        "workflow_service_bindings": _plain_value(foundation_packet.workflow_service_bindings),
        "shared_foundation_alignment": foundation_packet.shared_foundation_alignment.to_dict(),
        "formal_objects": _plain_value(foundation_packet.formal_objects),
        "formal_asset_packs": _plain_value(foundation_packet.formal_asset_packs),
        "workflows": _plain_value(foundation_packet.workflows),
        "acceptance_gates": _plain_value(foundation_packet.acceptance_gates),
        "template_assets": _plain_value(foundation_packet.template_assets),
        "stage_deliverables": _plain_value(foundation_packet.stage_deliverables),
        "external_bridges": _plain_value(foundation_packet.external_bridges),
        "runtime_alignment": list(foundation_packet.runtime_alignment),
        "integration_targets": list(foundation_packet.integration_targets),
        "reference_profiles": list(foundation_packet.reference_profiles),
        "diagnostic_tags": list(foundation_packet.diagnostic_tags),
        "hardware_promotion_evaluation": foundation_bundle.hardware_promotion_evaluation.to_dict(),
        "regression_samples": _plain_value(foundation_bundle.regression_samples),
        "sample_acceptance": _plain_value(foundation_bundle.sample_acceptance),
        "shell_workspace_bridges": _plain_value(foundation_bundle.shell_workspace_bridges),
        "validation": foundation_bundle.validation.to_dict(),
    }


def hala_notebook_workspace_bundle_json(sample_pack_id: str) -> str:
    return hala_notebook_pack_to_json(hala_notebook_workspace_bundle(sample_pack_id))


def hala_notebook_workspace_bundles() -> Dict[str, str]:
    return {name: hala_notebook_workspace_bundle_json(name) for name in hala_notebook_workspace_bundle_names()}


def hala_notebook_write_workspace_bundles(root: str | Path | None = None) -> Tuple[Path, ...]:
    asset_root = Path(root) if root is not None else hala_notebook_resource_root()
    written_paths = []
    for name in hala_notebook_workspace_bundle_names():
        written_paths.append(
            hala_notebook_write_asset(
                asset_root / _notebook_workspace_bundle_resource_path(name),
                hala_notebook_workspace_bundle(name),
            )
        )
    return tuple(written_paths)


def hala_notebook_write_workspace_session_result_object_packs(
    root: str | Path | None = None,
) -> Tuple[Path, ...]:
    asset_root = Path(root) if root is not None else hala_notebook_resource_root()
    written_paths = []
    for name in hala_notebook_workspace_bundle_names():
        written_paths.append(
            hala_notebook_write_asset(
                asset_root / _notebook_workspace_result_pack_resource_path(name),
                hala_notebook_workspace_session_result_object_pack(name),
            )
        )
    return tuple(written_paths)


def hala_notebook_write_execution_recovery_cache_packs(
    root: str | Path | None = None,
) -> Tuple[Path, ...]:
    asset_root = Path(root) if root is not None else hala_notebook_resource_root()
    written_paths = []
    for name in hala_notebook_workspace_bundle_names():
        written_paths.append(
            hala_notebook_write_asset(
                asset_root / _notebook_recovery_cache_pack_resource_path(name),
                hala_notebook_execution_recovery_cache_pack(name),
            )
        )
    return tuple(written_paths)


def hala_notebook_write_workspace_entry_assets(
    root: str | Path | None = None,
) -> Tuple[Path, Path]:
    asset_root = Path(root) if root is not None else hala_notebook_resource_root()
    workspace_entry_path = hala_notebook_write_asset(
        asset_root / _NOTEBOOK_RESOURCE_FILES["workspace_entry"],
        hala_notebook_workspace_entry(),
    )
    route_catalog_path = hala_notebook_write_asset(
        asset_root / _NOTEBOOK_RESOURCE_FILES["workspace_route_catalog"],
        hala_notebook_workspace_route_catalog(),
    )
    return workspace_entry_path, route_catalog_path


def hala_notebook_write_shell_workspace_bridges(root: str | Path | None = None) -> Tuple[Path, ...]:
    asset_root = Path(root) if root is not None else hala_notebook_resource_root()
    written_paths = []
    for name in hala_notebook_workspace_bundle_names():
        written_paths.append(
            hala_notebook_write_asset(
                asset_root / _notebook_shell_bridge_resource_path(name),
                hala_notebook_shell_workspace_bridge(name),
            )
        )
    return tuple(written_paths)


def hala_notebook_archive_workspace(root: str | Path) -> Dict[str, str]:
    root_path = Path(root)
    root_path.mkdir(parents=True, exist_ok=True)
    written: Dict[str, str] = {}
    for asset_id, relative_path in hala_notebook_asset_manifest().items():
        output_path = hala_notebook_write_asset(
            root_path / relative_path,
            _notebook_formal_asset_payload(asset_id),
        )
        written[asset_id] = str(output_path)
    return written


def hala_notebook_validate_archived_workspace(root: str | Path) -> NotebookValidationReport:
    root_path = Path(root)
    diagnostics = []
    valid = True
    expected_manifest = hala_notebook_asset_manifest()
    manifest_path = root_path / "asset_manifest.json"

    if not root_path.exists():
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_ARCHIVE_ROOT_MISSING",
                DiagnosticSeverity.WARNING,
                "archived notebook workspace root does not exist",
                root=str(root_path),
            )
        )
        return NotebookValidationReport(
            validation_id="archived_workspace.interactive_notebook_kernel",
            valid=False,
            diagnostics=tuple(diagnostics),
        )

    if not root_path.is_dir():
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_ARCHIVE_ROOT_INVALID",
                DiagnosticSeverity.WARNING,
                "archived notebook workspace root must be a directory",
                root=str(root_path),
            )
        )
        return NotebookValidationReport(
            validation_id="archived_workspace.interactive_notebook_kernel",
            valid=False,
            diagnostics=tuple(diagnostics),
        )

    if not manifest_path.exists():
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_ARCHIVE_MANIFEST_MISSING",
                DiagnosticSeverity.WARNING,
                "archived notebook workspace is missing the formal asset manifest",
                expected_path=str(manifest_path),
            )
        )
        valid = False
        manifest_mapping: Dict[str, str] = {}
    else:
        try:
            loaded_manifest = hala_notebook_load_typed_formal_asset(manifest_path)
        except (OSError, ValueError, TypeError, KeyError) as exc:
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_ARCHIVE_MANIFEST_LOAD_FAILED",
                    DiagnosticSeverity.WARNING,
                    "archived notebook workspace asset manifest could not be loaded as a formal asset",
                    manifest_path=str(manifest_path),
                    error=str(exc),
                )
            )
            valid = False
            manifest_mapping = {}
        else:
            manifest_mapping = dict(loaded_manifest)
            missing_manifest_entries = sorted(set(expected_manifest) - set(manifest_mapping))
            unexpected_manifest_entries = sorted(set(manifest_mapping) - set(expected_manifest))
            mismatched_manifest_paths = [
                {
                    "asset_id": asset_id,
                    "expected": expected_manifest[asset_id],
                    "actual": manifest_mapping[asset_id],
                }
                for asset_id in sorted(set(expected_manifest) & set(manifest_mapping))
                if manifest_mapping[asset_id] != expected_manifest[asset_id]
            ]
            if missing_manifest_entries or unexpected_manifest_entries or mismatched_manifest_paths:
                diagnostics.append(
                    _notebook_validation_record(
                        "HALA_NOTEBOOK_ARCHIVE_MANIFEST_MISMATCH",
                        DiagnosticSeverity.WARNING,
                        "archived notebook workspace asset manifest does not match the frozen foundation asset set",
                        missing_asset_ids=missing_manifest_entries,
                        unexpected_asset_ids=unexpected_manifest_entries,
                        mismatched_paths=mismatched_manifest_paths,
                    )
                )
                valid = False

    for asset_id, relative_path in expected_manifest.items():
        asset_path = root_path / relative_path
        if not asset_path.exists():
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_ARCHIVE_ASSET_MISSING",
                    DiagnosticSeverity.WARNING,
                    "archived notebook workspace is missing a frozen asset",
                    asset_id=asset_id,
                    expected_path=str(asset_path),
                )
            )
            valid = False
            continue

        try:
            loaded_asset = hala_notebook_load_typed_formal_asset(asset_path)
        except (OSError, ValueError, TypeError, KeyError) as exc:
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_ARCHIVE_ASSET_LOAD_FAILED",
                    DiagnosticSeverity.WARNING,
                    "archived notebook workspace asset could not be loaded through the formal typed loader",
                    asset_id=asset_id,
                    asset_path=str(asset_path),
                    error=str(exc),
                )
            )
            valid = False
            continue

        expected_asset = _notebook_formal_asset_payload(asset_id)
        if _notebook_compact_json(loaded_asset) != _notebook_compact_json(expected_asset):
            diagnostics.append(
                _notebook_validation_record(
                    "HALA_NOTEBOOK_ARCHIVE_ASSET_CONTENT_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "archived notebook workspace asset payload diverges from the frozen foundation contract",
                    asset_id=asset_id,
                    asset_path=str(asset_path),
                )
            )
            valid = False

    if valid:
        diagnostics.append(
            _notebook_validation_record(
                "HALA_NOTEBOOK_ARCHIVE_VALIDATED",
                DiagnosticSeverity.INFO,
                "archived notebook workspace preserves the frozen asset manifest and typed asset payloads",
                asset_count=len(expected_manifest),
                root=str(root_path),
            )
        )

    return NotebookValidationReport(
        validation_id="archived_workspace.interactive_notebook_kernel",
        valid=valid,
        diagnostics=tuple(diagnostics),
    )


def hala_notebook_hardware_promotion_evaluation() -> NotebookHardwarePromotionEvaluation:
    return NotebookHardwarePromotionEvaluation(
        packet=HALA_NOTEBOOK_HARDWARE_EVALUATION_PACKET,
        stage=NotebookStage.FOUNDATION_FROZEN,
        exit_rule="promotion remains internal validation until latency gains survive long-horizon regression and end-user interaction review",
        promotion_candidates=tuple(
            NotebookHardwarePromotionCandidate(
                lane=str(item["lane"]),
                baseline_metric_id=str(item["baseline_metric_id"]),
                baseline_value=float(item["baseline_value"]),
                candidate_value=float(item["candidate_value"]),
                promotion_condition=str(item["promotion_condition"]),
                user_visible_gain_required=bool(item["user_visible_gain_required"]),
                user_workflow=str(item["user_workflow"]),
            )
            for item in _NOTEBOOK_HARDWARE_PROMOTION_CANDIDATES
        ),
        runtime_alignment=_NOTEBOOK_RUNTIME_ALIGNMENT,
    )


def hala_notebook_evaluate_acceptance(
    metrics: Mapping[str, float],
    *,
    gates: Sequence[NotebookAcceptanceGate] | None = None,
) -> NotebookAcceptanceEvaluation:
    active_gates = tuple(gates) if gates is not None else hala_notebook_acceptance_gates()
    diagnostics = []
    failing_gate_ids = []

    for gate in active_gates:
        actual = metrics.get(gate.metric_id)
        if actual is None:
            failing_gate_ids.append(gate.gate_id)
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_NOTEBOOK_ACCEPTANCE_METRIC_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message=f"missing acceptance metric: {gate.metric_id}",
                    context={"gate_id": gate.gate_id},
                )
            )
            continue

        if not _metric_passes(gate.comparator, float(actual), gate.threshold):
            failing_gate_ids.append(gate.gate_id)
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_NOTEBOOK_ACCEPTANCE_GATE_FAILED",
                    severity=DiagnosticSeverity.WARNING,
                    message=f"acceptance gate {gate.gate_id} failed",
                    context={
                        "metric_id": gate.metric_id,
                        "actual": float(actual),
                        "threshold": gate.threshold,
                        "comparator": gate.comparator,
                    },
                )
            )

    if not failing_gate_ids:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_NOTEBOOK_ACCEPTANCE_GATE_PASSED",
                severity=DiagnosticSeverity.INFO,
                message="interactive notebook kernel acceptance gates satisfied",
                context={"gate_count": len(active_gates)},
            )
        )

    return NotebookAcceptanceEvaluation(
        metrics=dict(metrics),
        passed=not failing_gate_ids,
        failing_gate_ids=tuple(failing_gate_ids),
        diagnostics=tuple(diagnostics),
    )


def hala_notebook_pack_to_json(value: Any, *, indent: int = 2) -> str:
    return json.dumps(_plain_value(value), indent=indent, ensure_ascii=False, sort_keys=True)


def hala_notebook_write_asset(path: str | Path, value: Any, *, indent: int = 2) -> Path:
    output_path = Path(path)
    output_path.parent.mkdir(parents=True, exist_ok=True)
    output_path.write_text(hala_notebook_pack_to_json(value, indent=indent), encoding="utf-8")
    return output_path


def hala_notebook_workspace_entry() -> NotebookWorkspaceEntry:
    foundation_packet = hala_notebook_foundation_packet()
    regression_samples = hala_notebook_regression_sample_packs()
    hardware_evaluation = hala_notebook_hardware_promotion_evaluation()
    route_catalog = hala_notebook_workspace_route_catalog()
    diagnostics = list(foundation_packet.diagnostics)
    seen = {_diagnostic_key(record) for record in diagnostics}
    for sample in regression_samples:
        for record in sample.workspace_result_pack.diagnostics + sample.recovery_cache_pack.diagnostics:
            key = _diagnostic_key(record)
            if key in seen:
                continue
            diagnostics.append(record)
            seen.add(key)
    workspace_entry_record = DiagnosticRecord(
        code="HALA_NOTEBOOK_WORKSPACE_ENTRY_FROZEN",
        severity=DiagnosticSeverity.INFO,
        message="interactive notebook kernel workspace entry freezes desktop shell, scheduler, and project-space integration",
        context={
            "workspace_entry": HALA_NOTEBOOK_WORKSPACE_ENTRY,
            "scheduler_entry": HALA_NOTEBOOK_SCHEDULER_ENTRY,
            "project_entry": HALA_NOTEBOOK_PROJECT_ENTRY,
            "route_ids": [route.route_id for route in route_catalog.routes],
            "regression_sample_count": len(regression_samples),
        },
    )
    key = _diagnostic_key(workspace_entry_record)
    if key not in seen:
        diagnostics.append(workspace_entry_record)
        seen.add(key)
    return NotebookWorkspaceEntry(
        entry_id=HALA_NOTEBOOK_WORKSPACE_ENTRY_ID,
        foundation_packet=foundation_packet,
        regression_samples=regression_samples,
        hardware_promotion_evaluation=hardware_evaluation,
        workspace_entry=HALA_NOTEBOOK_WORKSPACE_ENTRY,
        scheduler_entry=HALA_NOTEBOOK_SCHEDULER_ENTRY,
        project_entry=HALA_NOTEBOOK_PROJECT_ENTRY,
        integration_targets=_NOTEBOOK_INTEGRATION_TARGETS,
        route_catalog=route_catalog,
        minimum_integration_set_complete=route_catalog.has_minimum_integration_set,
        diagnostics=tuple(diagnostics),
    )


def hala_notebook_write_foundation_assets(root: str | Path | None = None) -> Tuple[Path, ...]:
    asset_root = Path(root) if root is not None else hala_notebook_resource_root()
    written = hala_notebook_archive_workspace(asset_root)
    return tuple(Path(written[asset_id]) for asset_id in hala_notebook_asset_manifest())


def hala_notebook_foundation_packet() -> NotebookFoundationPacket:
    surface_packet = _notebook_frozen_surface_packet()
    diagnostics = list(surface_packet.diagnostics)

    if not surface_packet.native_library_loaded:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_NOTEBOOK_FOUNDATION_NATIVE_PENDING",
                severity=DiagnosticSeverity.WARNING,
                message="notebook foundation contracts are frozen but native kernel runtime integration is not loaded",
                context={"integration_targets": list(_NOTEBOOK_INTEGRATION_TARGETS)},
            )
        )
    else:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_NOTEBOOK_FOUNDATION_FROZEN",
                severity=DiagnosticSeverity.INFO,
                message="interactive notebook kernel foundation contracts are aligned with runtime, memory, and tensor baselines",
                context={"runtime_alignment": list(_NOTEBOOK_RUNTIME_ALIGNMENT)},
            )
        )

    diagnostics.append(
        DiagnosticRecord(
            code="HALA_NOTEBOOK_EXTERNAL_BRIDGE_SCOPED",
            severity=DiagnosticSeverity.INFO,
            message="ipynb compatibility is limited to migration and acceptance bridging, not the primary frozen asset path",
            context={"reference_profiles": list(_NOTEBOOK_REFERENCE_PROFILES)},
        )
    )
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_NOTEBOOK_REFERENCE_PROFILES_SCOPED",
            severity=DiagnosticSeverity.INFO,
            message="JupyterLab defines workflow organization while VS Code Notebook and MATLAB Live Editor define threshold and interpretation references only",
            context={
                "workflow_reference": "jupyterlab_workflow_reference",
                "capability_threshold": "vscode_notebook_capability_threshold",
                "result_interpretation_threshold": "matlab_live_editor_result_interpretation_threshold",
            },
        )
    )
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_NOTEBOOK_WORKSPACE_ENTRY_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="interactive notebook kernel workspace entry is frozen for desktop shell, task scheduler, and project space routing",
            context={"asset_path": "desktop_shell.workspace/notebook_workspace_entry"},
        )
    )

    return NotebookFoundationPacket(
        packet=HALA_NOTEBOOK_FOUNDATION_PACKET,
        stage=NotebookStage.FOUNDATION_FROZEN,
        surface_packet=surface_packet,
        version_semantics=HALA_NOTEBOOK_OBJECT_VERSION_TAG,
        frozen_objects=_NOTEBOOK_FROZEN_OBJECTS,
        public_capabilities=_NOTEBOOK_PUBLIC_CAPABILITIES,
        internal_validation_capabilities=_NOTEBOOK_INTERNAL_VALIDATION_CAPABILITIES,
        internal_validation_only_capabilities=_NOTEBOOK_INTERNAL_VALIDATION_CAPABILITIES,
        capability_contracts=hala_notebook_capability_contracts(),
        workflow_service_bindings=hala_notebook_workflow_service_bindings(),
        shared_foundation_alignment=hala_notebook_shared_foundation_alignment(),
        formal_objects=hala_notebook_formal_objects(),
        formal_asset_packs=hala_notebook_formal_asset_packs(),
        workflows=hala_notebook_workflow_contracts(),
        acceptance_gates=hala_notebook_acceptance_gates(),
        template_assets=hala_notebook_template_assets(),
        stage_deliverables=hala_notebook_stage_deliverables(),
        external_bridges=hala_notebook_external_bridges(),
        runtime_alignment=_NOTEBOOK_RUNTIME_ALIGNMENT,
        integration_targets=_NOTEBOOK_INTEGRATION_TARGETS,
        reference_profiles=_NOTEBOOK_REFERENCE_PROFILES,
        diagnostic_tags=_NOTEBOOK_DIAGNOSTIC_TAGS,
        diagnostics=tuple(diagnostics),
    )


__all__ = [
    "HALA_NOTEBOOK_FOUNDATION_PACKET",
    "HALA_NOTEBOOK_FOUNDATION_BUNDLE_PACKET",
    "HALA_NOTEBOOK_HARDWARE_EVALUATION_PACKET",
    "HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION",
    "HALA_NOTEBOOK_OBJECT_VERSION_TAG",
    "HALA_NOTEBOOK_PROJECT_ENTRY",
    "HALA_NOTEBOOK_SHELL_BRIDGE_PACKET",
    "HALA_NOTEBOOK_SCHEDULER_ENTRY",
    "HALA_NOTEBOOK_WORKSPACE_ENTRY",
    "HALA_NOTEBOOK_WORKSPACE_ENTRY_ID",
    "HALA_NOTEBOOK_WORKSPACE_ROUTE_CATALOG",
    "HALA_NOTEBOOK_WORKSPACE_PACKET",
    "NotebookAcceptanceEvaluation",
    "NotebookAcceptanceGate",
    "NotebookCapabilityContract",
    "NotebookCellExecutionTrace",
    "NotebookCommitmentLevel",
    "NotebookExecutionRecoveryCachePack",
    "NotebookExternalBridge",
    "NotebookFormalAssetPack",
    "NotebookFoundationBundle",
    "NotebookFoundationFreezeReadinessReport",
    "NotebookFormalObject",
    "NotebookFoundationPacket",
    "NotebookGateDimension",
    "NotebookHardwarePromotionCandidate",
    "NotebookHardwarePromotionEvaluation",
    "NotebookRecoveryRecord",
    "NotebookShellWorkspaceBridge",
    "NotebookSharedFoundationAlignment",
    "NotebookSessionObject",
    "NotebookStage",
    "NotebookStageDeliverable",
    "NotebookTemplateAsset",
    "NotebookUsabilityInteractionRegressionSamplePack",
    "NotebookValidationReport",
    "NotebookVariableSnapshot",
    "NotebookWorkflowServiceBinding",
    "NotebookWorkflowContract",
    "NotebookWorkspaceRoute",
    "NotebookWorkspaceRouteBinding",
    "NotebookWorkspaceRouteCatalog",
    "NotebookWorkspaceBundle",
    "NotebookWorkspaceEntry",
    "NotebookWorkspaceSessionResultObjectPack",
    "hala_notebook_archive_workspace",
    "hala_notebook_acceptance_gates",
    "hala_notebook_acceptance_for_sample_pack",
    "hala_notebook_acceptance_metrics_from_sample_pack",
    "hala_notebook_asset_manifest",
    "hala_notebook_asset_manifest_json",
    "hala_notebook_build_execution_recovery_cache_pack",
    "hala_notebook_build_research_reproduction_sample_pack",
    "hala_notebook_build_shell_workspace_bridge",
    "hala_notebook_build_teaching_sample_pack",
    "hala_notebook_build_usability_interaction_regression_sample_pack",
    "hala_notebook_build_workspace_session_result_object_pack",
    "hala_notebook_capability_contracts",
    "hala_notebook_cell_execution_trace",
    "hala_notebook_evaluate_acceptance",
    "hala_notebook_external_bridges",
    "hala_notebook_formal_asset_packs",
    "hala_notebook_foundation_manifest",
    "hala_notebook_foundation_bundle",
    "hala_notebook_foundation_freeze_readiness_report",
    "hala_notebook_foundation_freeze_readiness_report_json",
    "hala_notebook_foundation_validation",
    "hala_notebook_validate_foundation_freeze_readiness_report",
    "hala_notebook_validate_foundation_bundle",
    "hala_notebook_validate_archived_workspace",
    "hala_notebook_formal_objects",
    "hala_notebook_foundation_packet",
    "hala_notebook_foundation_freeze_readiness_report_from_mapping",
    "hala_notebook_hardware_promotion_evaluation",
    "hala_notebook_register_workspace_entry_routes",
    "hala_notebook_interactive_usability_regression_pack",
    "hala_notebook_list_formal_assets",
    "hala_notebook_load_formal_asset",
    "hala_notebook_load_typed_formal_asset",
    "hala_notebook_formal_asset_from_json",
    "hala_notebook_formal_asset_from_mapping",
    "hala_notebook_foundation_bundle_from_mapping",
    "hala_notebook_foundation_packet_from_mapping",
    "hala_notebook_hardware_promotion_evaluation_from_mapping",
    "hala_notebook_workspace_route_catalog_from_mapping",
    "hala_notebook_pack_to_json",
    "hala_notebook_regression_sample_packs",
    "hala_notebook_recovery_record",
    "hala_notebook_research_reproduction_sample_pack",
    "hala_notebook_resource_root",
    "hala_notebook_sample_pack_from_mapping",
    "hala_notebook_sample_acceptance",
    "hala_notebook_sample_validation",
    "hala_notebook_session_object",
    "hala_notebook_shell_workspace_bridge",
    "hala_notebook_shell_workspace_bridge_from_mapping",
    "hala_notebook_shell_workspace_bridge_json",
    "hala_notebook_shell_workspace_bridges",
    "hala_notebook_shared_foundation_alignment",
    "hala_notebook_stage_deliverables",
    "hala_notebook_template_assets",
    "hala_notebook_teaching_sample_pack",
    "hala_notebook_validate_sample_pack",
    "hala_notebook_validate_shell_workspace_bridge",
    "hala_notebook_validate_workspace_bundle",
    "hala_notebook_validate_workspace_entry",
    "hala_notebook_variable_snapshot_from_value",
    "hala_notebook_workspace_route_catalog",
    "hala_notebook_workspace_routes",
    "hala_notebook_workspace_bundle",
    "hala_notebook_workspace_session_result_object_pack",
    "hala_notebook_workspace_session_result_object_pack_json",
    "hala_notebook_execution_recovery_cache_pack",
    "hala_notebook_execution_recovery_cache_pack_json",
    "hala_notebook_workspace_bundle_from_mapping",
    "hala_notebook_workspace_bundle_json",
    "hala_notebook_workspace_bundle_names",
    "hala_notebook_workspace_bundles",
    "hala_notebook_workspace_entry_from_mapping",
    "hala_notebook_workspace_entry_json",
    "hala_notebook_workflow_service_bindings",
    "hala_notebook_workflow_contracts",
    "hala_notebook_write_asset",
    "hala_notebook_write_foundation_assets",
    "hala_notebook_write_foundation_freeze_readiness_report",
    "hala_notebook_foundation_bundle_json",
    "hala_notebook_foundation_packet_json",
    "hala_notebook_write_shell_workspace_bridges",
    "hala_notebook_write_workspace_session_result_object_packs",
    "hala_notebook_write_execution_recovery_cache_packs",
    "hala_notebook_write_workspace_entry_assets",
    "hala_notebook_write_workspace_bundles",
    "hala_notebook_workspace_entry",
    "hala_notebook_workspace_route_catalog_json",
]
