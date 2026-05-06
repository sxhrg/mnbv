"""Formal quadrature foundation assets for the HaLa numeric surface."""

from __future__ import annotations

import ctypes as _ct
import json
import math
from dataclasses import dataclass, fields, is_dataclass, replace
from enum import Enum
from pathlib import Path
from typing import Any, Dict, Mapping, Tuple

from hala._paths import hala_project_root
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from hala.numeric._surface import PythonSurfaceBackendPacket, get_c_library, python_surface_backend_packet


HALA_QUADRATURE_FOUNDATION_PACKET = "P1-QUADRATURE-FOUNDATION-001"
HALA_QUADRATURE_SCHEMA_VERSION = 1
HALA_QUADRATURE_VERSION_TAG = "hala.numeric.quadrature.foundation.v1"

_REPO_ROOT = hala_project_root(__file__)

_FORMAL_OBJECT_IDS = (
    "integration_domain_object",
    "subinterval_tree_record",
    "error_accumulation_table",
    "adaptive_trace_record",
)

_WORKFLOW_BINDINGS = (
    "numeric_object_precision_confirmation",
    "input_unit_normalization",
    "algorithm_selection_error_budgeting",
)

_INTEGRATION_TARGETS = (
    "desktop_workspace",
    "task_scheduler",
    "project_space",
)

_SERVED_ROLES = (
    "平台架构师",
    "性能工程师",
)

_PUBLIC_CAPABILITIES = (
    "hala.numeric.quadrature_foundation_packet",
    "hala.numeric.QuadratureDomainObject",
    "hala.numeric.SubintervalTreeRecord",
    "hala.numeric.ErrorAccumulationTableRecord",
    "hala.numeric.AdaptiveTraceRecord",
)

_INTERNAL_VALIDATION_CAPABILITIES = (
    "avx2_error_analysis_lane",
    "avx512_interval_lane",
    "mixed_precision_scheduler_lane",
)

_SHARED_FOUNDATION_DEPENDENCIES = {
    "I/O 与格式编解码": "reuse unified diagnostics and frozen asset routes",
    "任务调度与工作窃取": "keep adaptive traces replayable through shared scheduler semantics",
    "SIMD 与 CPU 微内核": "reserve hardware promotion behind quantified gates only",
}

_WHOLE_MACHINE_ROUTE_PREFIXES = {
    "desktop_workspace": "hala://desktop/numeric/quadrature",
    "task_scheduler": "hala://scheduler/numeric/quadrature",
    "project_space": "hala://project/numeric/quadrature",
}

_FOUNDATION_ASSET_PATH = "rsrc/hala-numeric/assets/quadrature_foundation_freeze.json"
_RESULT_OBJECT_PACK_ASSET_PATH = "rsrc/hala-numeric/packages/quadrature_result_object_pack.json"
_DIAGNOSTIC_CACHE_PACK_ASSET_PATH = "rsrc/hala-numeric/packages/quadrature_diagnostic_cache_pack.json"
_FOUNDATION_CONTRACT_ASSET_PATH = "rsrc/hala-numeric/documentation/quadrature_foundation_contract.json"
_TEMPLATE_BUNDLE_ASSET_PATH = "rsrc/hala-numeric/templates/quadrature_template_bundle.json"
_PUBLIC_SAMPLES_ASSET_PATH = "rsrc/hala-numeric/public_samples/quadrature_public_samples.json"
_WORKSPACE_ENTRY_ASSET_PATH = "rsrc/hala-numeric/workspace_entry/quadrature_workspace_entry.json"
_ACCEPTANCE_REPORT_ASSET_PATH = "rsrc/hala-numeric/acceptance_reports/quadrature_foundation_freeze_regression.json"
_ASSET_PATHS = (
    _FOUNDATION_ASSET_PATH,
    _RESULT_OBJECT_PACK_ASSET_PATH,
    _DIAGNOSTIC_CACHE_PACK_ASSET_PATH,
    _FOUNDATION_CONTRACT_ASSET_PATH,
    _TEMPLATE_BUNDLE_ASSET_PATH,
    _PUBLIC_SAMPLES_ASSET_PATH,
    _WORKSPACE_ENTRY_ASSET_PATH,
    _ACCEPTANCE_REPORT_ASSET_PATH,
)


class QuadratureStage(str, Enum):
    FOUNDATION_FREEZE = "foundation_freeze"


class QuadratureGateDimension(str, Enum):
    FUNCTIONAL_COMPLETENESS = "functional_completeness"
    NUMERICAL_STABILITY = "numerical_stability"
    PERFORMANCE_CEILING = "performance_ceiling"


class _HalaQdOptions(_ct.Structure):
    _fields_ = [
        ("tol_abs", _ct.c_double),
        ("tol_rel", _ct.c_double),
        ("max_subdivisions", _ct.c_int32),
        ("max_evals", _ct.c_int32),
        ("gauss_order", _ct.c_int32),
    ]


class _HalaQdResult(_ct.Structure):
    _fields_ = [
        ("value", _ct.c_double),
        ("error_estimate", _ct.c_double),
        ("n_evals", _ct.c_int32),
        ("n_subdivisions", _ct.c_int32),
        ("converged", _ct.c_int32),
    ]


class _HalaQdDomain(_ct.Structure):
    _fields_ = [
        ("kind", _ct.c_int32),
        ("a", _ct.c_double),
        ("b", _ct.c_double),
        ("scale_hint", _ct.c_double),
        ("orientation", _ct.c_int32),
        ("uses_transform", _ct.c_int32),
    ]


class _HalaQdSubinterval(_ct.Structure):
    _fields_ = [
        ("a", _ct.c_double),
        ("b", _ct.c_double),
        ("estimate", _ct.c_double),
        ("error_estimate", _ct.c_double),
        ("depth", _ct.c_int32),
        ("parent_index", _ct.c_int32),
        ("left_child", _ct.c_int32),
        ("right_child", _ct.c_int32),
        ("is_leaf", _ct.c_int32),
        ("accepted", _ct.c_int32),
    ]


class _HalaQdSubintervalTree(_ct.Structure):
    _fields_ = [
        ("nodes", _HalaQdSubinterval * 512),
        ("count", _ct.c_int32),
        ("root_index", _ct.c_int32),
        ("leaf_count", _ct.c_int32),
        ("max_depth_seen", _ct.c_int32),
    ]


class _HalaQdErrorBucket(_ct.Structure):
    _fields_ = [
        ("depth", _ct.c_int32),
        ("visits", _ct.c_int32),
        ("accepted", _ct.c_int32),
        ("total_error", _ct.c_double),
        ("max_error", _ct.c_double),
    ]


class _HalaQdErrorTable(_ct.Structure):
    _fields_ = [
        ("buckets", _HalaQdErrorBucket * 64),
        ("count", _ct.c_int32),
        ("total_error", _ct.c_double),
        ("max_error", _ct.c_double),
    ]


class _HalaQdTraceEntry(_ct.Structure):
    _fields_ = [
        ("a", _ct.c_double),
        ("b", _ct.c_double),
        ("estimate", _ct.c_double),
        ("error_estimate", _ct.c_double),
        ("tolerance", _ct.c_double),
        ("depth", _ct.c_int32),
        ("evals", _ct.c_int32),
        ("accepted", _ct.c_int32),
    ]


class _HalaQdTraceRecord(_ct.Structure):
    _fields_ = [
        ("domain", _HalaQdDomain),
        ("tree", _HalaQdSubintervalTree),
        ("errors", _HalaQdErrorTable),
        ("entries", _HalaQdTraceEntry * 512),
        ("count", _ct.c_int32),
        ("truncated", _ct.c_int32),
        ("converged", _ct.c_int32),
    ]


_HalaQdFunc = _ct.CFUNCTYPE(_ct.c_double, _ct.c_double, _ct.c_void_p)


@dataclass(frozen=True)
class QuadratureFormalObject:
    object_id: str
    display_name: str
    public_object: str
    summary: str
    version_semantics: str
    workflow_bindings: Tuple[str, ...]
    integration_targets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuadratureObjectSemantics:
    object_id: str
    semantic_scope: str
    result_route: str
    diagnostic_route: str
    workspace_route: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuadratureAcceptanceAxis:
    axis_id: str
    summary: str
    quantitative: bool
    frozen_in_stage: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuadratureDomainObject:
    kind: str
    a: float
    b: float
    scale_hint: float
    orientation: int
    uses_transform: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuadratureSubintervalNode:
    a: float
    b: float
    estimate: float
    error_estimate: float
    depth: int
    parent_index: int
    left_child: int
    right_child: int
    is_leaf: bool
    accepted: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SubintervalTreeRecord:
    root_index: int
    count: int
    leaf_count: int
    max_depth_seen: int
    nodes: Tuple[QuadratureSubintervalNode, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ErrorBucketRecord:
    depth: int
    visits: int
    accepted: int
    total_error: float
    max_error: float

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ErrorAccumulationTableRecord:
    count: int
    total_error: float
    max_error: float
    buckets: Tuple[ErrorBucketRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AdaptiveTraceEntryRecord:
    a: float
    b: float
    estimate: float
    error_estimate: float
    tolerance: float
    depth: int
    evals: int
    accepted: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class AdaptiveTraceRecord:
    count: int
    truncated: bool
    converged: bool
    entries: Tuple[AdaptiveTraceEntryRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuadratureAcceptanceGate:
    gate_id: str
    dimension: QuadratureGateDimension
    threshold: Mapping[str, Any]
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuadratureGateResult:
    gate_id: str
    dimension: QuadratureGateDimension
    passed: bool
    measured: Mapping[str, Any]
    threshold: Mapping[str, Any]
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuadratureAcceptanceReport:
    passed: bool
    functionality_pass: bool
    numerical_stability_pass: bool
    performance_pass: bool
    gate_results: Tuple[QuadratureGateResult, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuadratureResultObjectPack:
    pack_id: str
    formal_objects: Tuple[str, ...]
    carrier_routes: Mapping[str, str]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuadratureDiagnosticCachePack:
    pack_id: str
    formal_objects: Tuple[str, ...]
    carrier_routes: Mapping[str, str]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuadratureTemplateAsset:
    asset_id: str
    workflow: str
    summary: str
    route: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuadratureScenarioSample:
    sample_id: str
    user_role: str
    workflow: str
    summary: str
    frozen_objects: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuadratureWorkspaceEntry:
    entry_id: str
    integration_targets: Tuple[str, ...]
    formal_object_entry_routes: Mapping[str, Mapping[str, str]]
    template_assets: Tuple[str, ...]
    public_sample_packages: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuadratureFoundationPacket:
    packet: str
    stage: QuadratureStage
    schema_version: int
    version_tag: str
    formal_objects: Tuple[str, ...]
    formal_object_catalog: Tuple[QuadratureFormalObject, ...]
    formal_object_semantics: Tuple[QuadratureObjectSemantics, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    workflow_bindings: Tuple[str, ...]
    shared_foundation_dependencies: Mapping[str, str]
    served_roles: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    whole_machine_routes: Mapping[str, str]
    acceptance_axes: Tuple[QuadratureAcceptanceAxis, ...]
    integration_domain_object: QuadratureDomainObject
    subinterval_tree_record: SubintervalTreeRecord
    error_accumulation_table: ErrorAccumulationTableRecord
    adaptive_trace_record: AdaptiveTraceRecord
    result_object_pack: QuadratureResultObjectPack
    diagnostic_cache_pack: QuadratureDiagnosticCachePack
    template_assets: Tuple[QuadratureTemplateAsset, ...]
    workspace_entry: QuadratureWorkspaceEntry
    public_samples: Tuple[QuadratureScenarioSample, ...]
    acceptance_gates: Tuple[QuadratureAcceptanceGate, ...]
    acceptance_report: QuadratureAcceptanceReport | None
    asset_paths: Tuple[str, ...]
    surface_packet: PythonSurfaceBackendPacket
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


def _plain_value(value: Any) -> Any:
    if isinstance(value, Enum):
        return value.value
    if hasattr(value, "to_dict"):
        return value.to_dict()
    if is_dataclass(value):
        return {field.name: _plain_value(getattr(value, field.name)) for field in fields(value)}
    if isinstance(value, tuple):
        return [_plain_value(item) for item in value]
    if isinstance(value, list):
        return [_plain_value(item) for item in value]
    if isinstance(value, dict):
        return {key: _plain_value(item) for key, item in value.items()}
    return value


def _dataclass_to_dict(value: Any) -> Dict[str, Any]:
    return {field.name: _plain_value(getattr(value, field.name)) for field in fields(value)}


def _info(code: str, message: str, **context: Any) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=DiagnosticSeverity.INFO, message=message, context=context)


def _warning(code: str, message: str, **context: Any) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=DiagnosticSeverity.WARNING, message=message, context=context)


def _configure_quad_lib() -> Any:
    lib = get_c_library()
    if lib is None:
        return None
    if getattr(lib, "_hala_quadrature_foundation_ready", False):
        return lib
    lib.hala_qd_options_default.argtypes = (_ct.POINTER(_HalaQdOptions),)
    lib.hala_qd_options_default.restype = _ct.c_int
    lib.hala_qd_domain_make.argtypes = (_ct.POINTER(_HalaQdDomain), _ct.c_int32, _ct.c_double, _ct.c_double)
    lib.hala_qd_domain_make.restype = _ct.c_int
    lib.hala_qd_trace_record_init.argtypes = (_ct.POINTER(_HalaQdTraceRecord), _ct.POINTER(_HalaQdDomain))
    lib.hala_qd_trace_record_init.restype = _ct.c_int
    lib.hala_qd_adaptive_trace.argtypes = (
        _HalaQdFunc,
        _ct.c_void_p,
        _ct.c_double,
        _ct.c_double,
        _ct.POINTER(_HalaQdOptions),
        _ct.POINTER(_HalaQdResult),
        _ct.POINTER(_HalaQdTraceRecord),
    )
    lib.hala_qd_adaptive_trace.restype = _ct.c_int
    setattr(lib, "_hala_quadrature_foundation_ready", True)
    return lib


def _copy_domain(domain: _HalaQdDomain) -> QuadratureDomainObject:
    kinds = {0: "finite", 1: "semi_infinite_upper", 2: "semi_infinite_lower", 3: "double_infinite"}
    return QuadratureDomainObject(
        kind=kinds.get(int(domain.kind), f"unknown_{int(domain.kind)}"),
        a=float(domain.a),
        b=float(domain.b),
        scale_hint=float(domain.scale_hint),
        orientation=int(domain.orientation),
        uses_transform=bool(domain.uses_transform),
    )


def _copy_tree(tree: _HalaQdSubintervalTree) -> SubintervalTreeRecord:
    nodes = tuple(
        QuadratureSubintervalNode(
            a=float(tree.nodes[index].a),
            b=float(tree.nodes[index].b),
            estimate=float(tree.nodes[index].estimate),
            error_estimate=float(tree.nodes[index].error_estimate),
            depth=int(tree.nodes[index].depth),
            parent_index=int(tree.nodes[index].parent_index),
            left_child=int(tree.nodes[index].left_child),
            right_child=int(tree.nodes[index].right_child),
            is_leaf=bool(tree.nodes[index].is_leaf),
            accepted=bool(tree.nodes[index].accepted),
        )
        for index in range(int(tree.count))
    )
    return SubintervalTreeRecord(
        root_index=int(tree.root_index),
        count=int(tree.count),
        leaf_count=int(tree.leaf_count),
        max_depth_seen=int(tree.max_depth_seen),
        nodes=nodes,
    )


def _copy_error_table(table: _HalaQdErrorTable) -> ErrorAccumulationTableRecord:
    buckets = tuple(
        ErrorBucketRecord(
            depth=int(table.buckets[index].depth),
            visits=int(table.buckets[index].visits),
            accepted=int(table.buckets[index].accepted),
            total_error=float(table.buckets[index].total_error),
            max_error=float(table.buckets[index].max_error),
        )
        for index in range(int(table.count))
    )
    return ErrorAccumulationTableRecord(
        count=int(table.count),
        total_error=float(table.total_error),
        max_error=float(table.max_error),
        buckets=buckets,
    )


def _copy_trace(trace: _HalaQdTraceRecord) -> AdaptiveTraceRecord:
    entries = tuple(
        AdaptiveTraceEntryRecord(
            a=float(trace.entries[index].a),
            b=float(trace.entries[index].b),
            estimate=float(trace.entries[index].estimate),
            error_estimate=float(trace.entries[index].error_estimate),
            tolerance=float(trace.entries[index].tolerance),
            depth=int(trace.entries[index].depth),
            evals=int(trace.entries[index].evals),
            accepted=bool(trace.entries[index].accepted),
        )
        for index in range(int(trace.count))
    )
    return AdaptiveTraceRecord(
        count=int(trace.count),
        truncated=bool(trace.truncated),
        converged=bool(trace.converged),
        entries=entries,
    )


def _runtime_probe() -> tuple[Dict[str, Any], Tuple[DiagnosticRecord, ...]]:
    lib = _configure_quad_lib()
    if lib is None:
        diagnostics = (
            _warning(
                "HALA_QUADRATURE_NATIVE_LIBRARY_UNAVAILABLE",
                "quadrature foundation packet is using semantic placeholders because the native C quadrature core is unavailable",
            ),
        )
        placeholder_domain = QuadratureDomainObject("finite", 0.0, 1.0, 0.0, 1, False)
        return {
            "domain": placeholder_domain,
            "tree": SubintervalTreeRecord(-1, 0, 0, 0, tuple()),
            "errors": ErrorAccumulationTableRecord(0, 0.0, 0.0, tuple()),
            "trace": AdaptiveTraceRecord(0, False, False, tuple()),
            "result": {"value": (1.0 - math.exp(-50.0)) / 50.0, "error_estimate": 0.0, "n_evals": 0, "n_subdivisions": 0, "converged": False},
        }, diagnostics

    diagnostics: Tuple[DiagnosticRecord, ...] = tuple()
    opts = _HalaQdOptions()
    if int(lib.hala_qd_options_default(_ct.byref(opts))) != 0:
        raise RuntimeError("hala_qd_options_default failed")
    opts.tol_abs = 1.0e-12
    opts.tol_rel = 1.0e-12
    opts.max_subdivisions = 64

    domain = _HalaQdDomain()
    if int(lib.hala_qd_domain_make(_ct.byref(domain), 0, 2.0, -1.0)) != 0:
        raise RuntimeError("hala_qd_domain_make failed")
    trace = _HalaQdTraceRecord()
    if int(lib.hala_qd_trace_record_init(_ct.byref(trace), _ct.byref(domain))) != 0:
        raise RuntimeError("hala_qd_trace_record_init failed")
    result = _HalaQdResult()

    @_HalaQdFunc
    def _fast_decay(x: float, _ctx: int) -> float:
        return math.exp(-50.0 * float(x))

    status = int(lib.hala_qd_adaptive_trace(_fast_decay, None, 0.0, 1.0, _ct.byref(opts), _ct.byref(result), _ct.byref(trace)))
    if status != 0:
        raise RuntimeError(f"hala_qd_adaptive_trace failed with status {status}")

    diagnostics += (
        _info(
            "HALA_QUADRATURE_PROBE_COMPLETE",
            "quadrature foundation runtime probe completed",
            trace_entries=int(trace.count),
            subintervals=int(trace.tree.count),
            converged=bool(result.converged),
        ),
    )
    return {
        "domain": _copy_domain(trace.domain),
        "tree": _copy_tree(trace.tree),
        "errors": _copy_error_table(trace.errors),
        "trace": _copy_trace(trace),
        "result": {
            "value": float(result.value),
            "error_estimate": float(result.error_estimate),
            "n_evals": int(result.n_evals),
            "n_subdivisions": int(result.n_subdivisions),
            "converged": bool(result.converged),
        },
    }, diagnostics


def quadrature_formal_objects() -> Tuple[QuadratureFormalObject, ...]:
    return (
        QuadratureFormalObject(
            object_id="integration_domain_object",
            display_name="积分域对象",
            public_object="hala.numeric.QuadratureDomainObject",
            summary="freeze finite and transformed integration-domain semantics as a stable carrier for adaptive quadrature workflows",
            version_semantics="domain kind, interval bounds, orientation, and transform usage are frozen during foundation_freeze",
            workflow_bindings=_WORKFLOW_BINDINGS,
            integration_targets=_INTEGRATION_TARGETS,
        ),
        QuadratureFormalObject(
            object_id="subinterval_tree_record",
            display_name="子区间树",
            public_object="hala.numeric.SubintervalTreeRecord",
            summary="freeze the adaptive subdivision tree used to explain interval splitting and replay convergence structure",
            version_semantics="node boundaries, parent-child topology, and acceptance flags are frozen during foundation_freeze",
            workflow_bindings=("algorithm_selection_error_budgeting",),
            integration_targets=_INTEGRATION_TARGETS,
        ),
        QuadratureFormalObject(
            object_id="error_accumulation_table",
            display_name="误差累计表",
            public_object="hala.numeric.ErrorAccumulationTableRecord",
            summary="freeze per-depth error buckets and aggregate error accounting as a reusable diagnostics carrier",
            version_semantics="bucket visit counts and accumulated error semantics are frozen during foundation_freeze",
            workflow_bindings=("algorithm_selection_error_budgeting", "numeric_object_precision_confirmation"),
            integration_targets=_INTEGRATION_TARGETS,
        ),
        QuadratureFormalObject(
            object_id="adaptive_trace_record",
            display_name="自适应轨迹记录",
            public_object="hala.numeric.AdaptiveTraceRecord",
            summary="freeze the adaptive acceptance history so desktop workspace, scheduler, and project-space replay stay consistent",
            version_semantics="trace-entry bounds, depth, tolerance, and accepted semantics are frozen during foundation_freeze",
            workflow_bindings=("input_unit_normalization", "algorithm_selection_error_budgeting"),
            integration_targets=_INTEGRATION_TARGETS,
        ),
    )


def quadrature_formal_object_semantics() -> Tuple[QuadratureObjectSemantics, ...]:
    return tuple(
        QuadratureObjectSemantics(
            object_id=object_id,
            semantic_scope="topic09.quadrature.foundation",
            result_route=f"数值内核结果对象包/quadrature/{object_id}",
            diagnostic_route=f"误差与诊断缓存包/quadrature/{object_id}",
            workspace_route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['desktop_workspace']}/{object_id}",
        )
        for object_id in _FORMAL_OBJECT_IDS
    )


def quadrature_acceptance_axes() -> Tuple[QuadratureAcceptanceAxis, ...]:
    return (
        QuadratureAcceptanceAxis("functional_completeness", "frozen domain, tree, error-table, and trace objects stay available together", True, QuadratureStage.FOUNDATION_FREEZE.value),
        QuadratureAcceptanceAxis("numerical_stability", "adaptive trace stays converged and error estimates stay bounded for the frozen sample", True, QuadratureStage.FOUNDATION_FREEZE.value),
        QuadratureAcceptanceAxis("performance_ceiling", "trace evidence remains finite and bounded without exploding subdivisions or evaluations", True, QuadratureStage.FOUNDATION_FREEZE.value),
    )


def quadrature_result_object_pack() -> QuadratureResultObjectPack:
    return QuadratureResultObjectPack(
        pack_id="quadrature_result_object_pack",
        formal_objects=_FORMAL_OBJECT_IDS,
        carrier_routes={object_id: f"数值内核结果对象包/quadrature/{object_id}" for object_id in _FORMAL_OBJECT_IDS},
    )


def quadrature_diagnostic_cache_pack() -> QuadratureDiagnosticCachePack:
    return QuadratureDiagnosticCachePack(
        pack_id="quadrature_diagnostic_cache_pack",
        formal_objects=_FORMAL_OBJECT_IDS,
        carrier_routes={object_id: f"误差与诊断缓存包/quadrature/{object_id}" for object_id in _FORMAL_OBJECT_IDS},
    )


def quadrature_template_assets() -> Tuple[QuadratureTemplateAsset, ...]:
    return (
        QuadratureTemplateAsset(
            asset_id="quadrature_interactive_tuning_template",
            workflow="algorithm_selection_error_budgeting",
            summary="interactive tuning template for trace replay, tolerance changes, and subinterval-tree interpretation",
            route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['desktop_workspace']}/interactive-template",
        ),
        QuadratureTemplateAsset(
            asset_id="quadrature_regression_report_template",
            workflow="numeric_object_precision_confirmation",
            summary="long-term regression template for converged values, error buckets, and evaluation budgets",
            route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['project_space']}/regression-template",
        ),
    )


def quadrature_public_samples() -> Tuple[QuadratureScenarioSample, ...]:
    return (
        QuadratureScenarioSample(
            sample_id="quadrature_interactive_tuning_sample",
            user_role="平台架构师",
            workflow="algorithm_selection_error_budgeting",
            summary="inspect integration-domain, subinterval-tree, and adaptive-trace evidence while tuning tolerances interactively",
            frozen_objects=_FORMAL_OBJECT_IDS,
        ),
        QuadratureScenarioSample(
            sample_id="quadrature_regression_report_sample",
            user_role="性能工程师",
            workflow="numeric_object_precision_confirmation",
            summary="replay error-table and trace evidence as a long-term regression and reporting sample",
            frozen_objects=_FORMAL_OBJECT_IDS,
        ),
    )


def quadrature_workspace_entry() -> QuadratureWorkspaceEntry:
    return QuadratureWorkspaceEntry(
        entry_id="workspace_entry.numeric_quadrature_foundation",
        integration_targets=_INTEGRATION_TARGETS,
        formal_object_entry_routes={
            target: {object_id: f"{_WHOLE_MACHINE_ROUTE_PREFIXES[target]}/{object_id}" for object_id in _FORMAL_OBJECT_IDS}
            for target in _INTEGRATION_TARGETS
        },
        template_assets=tuple(item.asset_id for item in quadrature_template_assets()),
        public_sample_packages=("quadrature_public_samples",),
    )


def quadrature_acceptance_gates() -> Tuple[QuadratureAcceptanceGate, ...]:
    return (
        QuadratureAcceptanceGate(
            gate_id="quadrature_functionality_gate",
            dimension=QuadratureGateDimension.FUNCTIONAL_COMPLETENESS,
            threshold={"trace_count_min": 1, "tree_count_min": 1, "error_bucket_count_min": 1},
            summary="foundation_freeze requires all four frozen objects to be populated by the native adaptive-trace sample",
        ),
        QuadratureAcceptanceGate(
            gate_id="quadrature_numerical_stability_gate",
            dimension=QuadratureGateDimension.NUMERICAL_STABILITY,
            threshold={"converged": True, "value_abs_tol": 1.0e-12, "error_estimate_max": 1.0e-10},
            summary="the frozen adaptive sample must converge to the known exp(-50x) integral with bounded error",
        ),
        QuadratureAcceptanceGate(
            gate_id="quadrature_performance_gate",
            dimension=QuadratureGateDimension.PERFORMANCE_CEILING,
            threshold={"max_evals": 2048, "max_subdivisions": 64, "template_count": 2},
            summary="foundation_freeze requires bounded evaluation/subdivision cost and at least two frozen workflow templates",
        ),
    )


def quadrature_acceptance_report(*, probe: Dict[str, Any] | None = None, diagnostics: Tuple[DiagnosticRecord, ...] = (), include_probe_diagnostics: bool = True) -> QuadratureAcceptanceReport:
    if probe is None:
        probe, diagnostics = _runtime_probe()
    gates = quadrature_acceptance_gates()
    result = probe["result"]
    tree: SubintervalTreeRecord = probe["tree"]
    errors: ErrorAccumulationTableRecord = probe["errors"]
    trace: AdaptiveTraceRecord = probe["trace"]
    expected_value = (1.0 - math.exp(-50.0)) / 50.0
    report_diagnostics = tuple(diagnostics) if include_probe_diagnostics else ()
    gate_results = (
        QuadratureGateResult(
            gate_id=gates[0].gate_id,
            dimension=gates[0].dimension,
            passed=trace.count >= 1 and tree.count >= 1 and errors.count >= 1,
            measured={"trace_count": trace.count, "tree_count": tree.count, "error_bucket_count": errors.count},
            threshold=gates[0].threshold,
            summary=gates[0].summary,
        ),
        QuadratureGateResult(
            gate_id=gates[1].gate_id,
            dimension=gates[1].dimension,
            passed=bool(result["converged"]) and abs(float(result["value"]) - expected_value) <= 1.0e-12 and float(result["error_estimate"]) <= 1.0e-10,
            measured={"converged": bool(result["converged"]), "value_abs_error": abs(float(result["value"]) - expected_value), "error_estimate": float(result["error_estimate"])},
            threshold=gates[1].threshold,
            summary=gates[1].summary,
        ),
        QuadratureGateResult(
            gate_id=gates[2].gate_id,
            dimension=gates[2].dimension,
            passed=int(result["n_evals"]) <= 2048 and int(result["n_subdivisions"]) <= 64 and len(quadrature_template_assets()) == 2,
            measured={"n_evals": int(result["n_evals"]), "n_subdivisions": int(result["n_subdivisions"]), "template_count": len(quadrature_template_assets())},
            threshold=gates[2].threshold,
            summary=gates[2].summary,
        ),
    )
    if all(item.passed for item in gate_results):
        report_diagnostics += (
            _info(
                "HALA_QUADRATURE_FOUNDATION_FROZEN",
                "quadrature foundation packet freezes the four Topic 09 formal objects and their workspace/result/diagnostic routes",
                formal_objects=len(_FORMAL_OBJECT_IDS),
                integration_targets=len(_INTEGRATION_TARGETS),
            ),
        )
    return QuadratureAcceptanceReport(
        passed=all(item.passed for item in gate_results),
        functionality_pass=gate_results[0].passed,
        numerical_stability_pass=gate_results[1].passed,
        performance_pass=gate_results[2].passed,
        gate_results=gate_results,
        diagnostics=report_diagnostics,
    )


def quadrature_foundation_packet() -> QuadratureFoundationPacket:
    backend = python_surface_backend_packet(
        "numeric_quadrature",
        (
            "integration_domain",
            "adaptive_trace",
            "error_table",
        ),
    )
    probe, diagnostics = _runtime_probe()
    packet = QuadratureFoundationPacket(
        packet=HALA_QUADRATURE_FOUNDATION_PACKET,
        stage=QuadratureStage.FOUNDATION_FREEZE,
        schema_version=HALA_QUADRATURE_SCHEMA_VERSION,
        version_tag=HALA_QUADRATURE_VERSION_TAG,
        formal_objects=_FORMAL_OBJECT_IDS,
        formal_object_catalog=quadrature_formal_objects(),
        formal_object_semantics=quadrature_formal_object_semantics(),
        public_capabilities=_PUBLIC_CAPABILITIES,
        internal_validation_capabilities=_INTERNAL_VALIDATION_CAPABILITIES,
        workflow_bindings=_WORKFLOW_BINDINGS,
        shared_foundation_dependencies=_SHARED_FOUNDATION_DEPENDENCIES,
        served_roles=_SERVED_ROLES,
        integration_targets=_INTEGRATION_TARGETS,
        whole_machine_routes=_WHOLE_MACHINE_ROUTE_PREFIXES,
        acceptance_axes=quadrature_acceptance_axes(),
        integration_domain_object=probe["domain"],
        subinterval_tree_record=probe["tree"],
        error_accumulation_table=probe["errors"],
        adaptive_trace_record=probe["trace"],
        result_object_pack=quadrature_result_object_pack(),
        diagnostic_cache_pack=quadrature_diagnostic_cache_pack(),
        template_assets=quadrature_template_assets(),
        workspace_entry=quadrature_workspace_entry(),
        public_samples=quadrature_public_samples(),
        acceptance_gates=quadrature_acceptance_gates(),
        acceptance_report=None,
        asset_paths=_ASSET_PATHS,
        surface_packet=backend,
        diagnostics=backend.diagnostics + diagnostics,
    )
    report = quadrature_acceptance_report(probe=probe, diagnostics=diagnostics, include_probe_diagnostics=False)
    return replace(packet, acceptance_report=report, diagnostics=packet.diagnostics + report.diagnostics)


def quadrature_foundation_asset_document() -> Mapping[str, Any]:
    return quadrature_foundation_packet().to_dict()


def quadrature_result_object_pack_document() -> Mapping[str, Any]:
    return quadrature_result_object_pack().to_dict()


def quadrature_diagnostic_cache_pack_document() -> Mapping[str, Any]:
    return quadrature_diagnostic_cache_pack().to_dict()


def quadrature_template_bundle_document() -> Mapping[str, Any]:
    return {
        "template_bundle": "quadrature_workflow_templates",
        "stage": QuadratureStage.FOUNDATION_FREEZE.value,
        "templates": [item.to_dict() for item in quadrature_template_assets()],
    }


def quadrature_public_samples_document() -> Mapping[str, Any]:
    return {
        "sample_bundle": "quadrature_public_samples",
        "stage": QuadratureStage.FOUNDATION_FREEZE.value,
        "samples": [item.to_dict() for item in quadrature_public_samples()],
    }


def quadrature_workspace_entry_document() -> Mapping[str, Any]:
    return quadrature_workspace_entry().to_dict()


def quadrature_acceptance_report_document() -> Mapping[str, Any]:
    return quadrature_acceptance_report().to_dict()


def quadrature_foundation_contract_document() -> Mapping[str, Any]:
    return {
        "document_id": "quadrature_foundation_contract",
        "stage": QuadratureStage.FOUNDATION_FREEZE.value,
        "version_tag": HALA_QUADRATURE_VERSION_TAG,
        "formal_objects": list(_FORMAL_OBJECT_IDS),
        "workflow_bindings": list(_WORKFLOW_BINDINGS),
        "integration_targets": list(_INTEGRATION_TARGETS),
        "public_capabilities": list(_PUBLIC_CAPABILITIES),
        "served_roles": list(_SERVED_ROLES),
        "whole_machine_routes": dict(_WHOLE_MACHINE_ROUTE_PREFIXES),
        "formal_object_catalog": [item.to_dict() for item in quadrature_formal_objects()],
        "formal_object_semantics": [item.to_dict() for item in quadrature_formal_object_semantics()],
        "acceptance_axes": [item.to_dict() for item in quadrature_acceptance_axes()],
        "acceptance_gates": [item.to_dict() for item in quadrature_acceptance_gates()],
        "template_assets": [item.to_dict() for item in quadrature_template_assets()],
        "public_samples": [item.to_dict() for item in quadrature_public_samples()],
        "formal_processes": [
            {
                "process_id": "quadrature_foundation_asset_writeback",
                "entrypoint": "hala.numeric.quadrature_write_foundation_assets",
                "summary": "write the quadrature foundation packet, result-object pack, diagnostic-cache pack, templates, public samples, workspace entry, and acceptance report back into rsrc/hala-numeric",
                "stage": QuadratureStage.FOUNDATION_FREEZE.value,
            }
        ],
    }


def quadrature_asset_documents() -> Mapping[str, Mapping[str, Any]]:
    return {
        _FOUNDATION_ASSET_PATH: quadrature_foundation_asset_document(),
        _RESULT_OBJECT_PACK_ASSET_PATH: quadrature_result_object_pack_document(),
        _DIAGNOSTIC_CACHE_PACK_ASSET_PATH: quadrature_diagnostic_cache_pack_document(),
        _FOUNDATION_CONTRACT_ASSET_PATH: quadrature_foundation_contract_document(),
        _TEMPLATE_BUNDLE_ASSET_PATH: quadrature_template_bundle_document(),
        _PUBLIC_SAMPLES_ASSET_PATH: quadrature_public_samples_document(),
        _WORKSPACE_ENTRY_ASSET_PATH: quadrature_workspace_entry_document(),
        _ACCEPTANCE_REPORT_ASSET_PATH: quadrature_acceptance_report_document(),
    }


def quadrature_write_asset(path: str | Path, value: Any, *, indent: int = 2) -> Path:
    output_path = Path(path)
    output_path.parent.mkdir(parents=True, exist_ok=True)
    payload = json.dumps(_plain_value(value), ensure_ascii=False, indent=indent) + "\n"
    output_path.write_text(payload, encoding="utf-8")
    return output_path


def quadrature_write_foundation_assets(
    root: str | Path | None = None,
    *,
    indent: int = 2,
) -> Tuple[Path, ...]:
    root_path = Path(root) if root is not None else _REPO_ROOT
    written_paths = []
    for relative_path, document in quadrature_asset_documents().items():
        written_paths.append(quadrature_write_asset(root_path / relative_path, document, indent=indent))
    return tuple(written_paths)


def quadrature_foundation_manifest() -> Mapping[str, Any]:
    return quadrature_foundation_packet().to_dict()


IntegrationDomainObject = QuadratureDomainObject
SubintervalTree = SubintervalTreeRecord
ErrorBucket = ErrorBucketRecord
ErrorAccumulationTable = ErrorAccumulationTableRecord
AdaptiveTraceEntry = AdaptiveTraceEntryRecord


AdaptiveTraceEntry = AdaptiveTraceEntryRecord
ErrorAccumulationTable = ErrorAccumulationTableRecord
ErrorBucket = ErrorBucketRecord
IntegrationDomainObject = QuadratureDomainObject
SubintervalTree = SubintervalTreeRecord


__all__ = [
    "HALA_QUADRATURE_FOUNDATION_PACKET",
    "HALA_QUADRATURE_SCHEMA_VERSION",
    "HALA_QUADRATURE_VERSION_TAG",
    "AdaptiveTraceEntry",
    "AdaptiveTraceEntryRecord",
    "AdaptiveTraceRecord",
    "ErrorAccumulationTable",
    "ErrorAccumulationTableRecord",
    "ErrorBucket",
    "ErrorBucketRecord",
    "IntegrationDomainObject",
    "QuadratureAcceptanceAxis",
    "QuadratureAcceptanceGate",
    "QuadratureAcceptanceReport",
    "QuadratureDiagnosticCachePack",
    "QuadratureDomainObject",
    "QuadratureFormalObject",
    "QuadratureFoundationPacket",
    "QuadratureGateDimension",
    "QuadratureGateResult",
    "QuadratureObjectSemantics",
    "QuadratureResultObjectPack",
    "QuadratureScenarioSample",
    "QuadratureStage",
    "QuadratureSubintervalNode",
    "QuadratureTemplateAsset",
    "QuadratureWorkspaceEntry",
    "SubintervalTree",
    "SubintervalTreeRecord",
    "quadrature_acceptance_axes",
    "quadrature_acceptance_gates",
    "quadrature_acceptance_report",
    "quadrature_acceptance_report_document",
    "quadrature_asset_documents",
    "quadrature_diagnostic_cache_pack",
    "quadrature_diagnostic_cache_pack_document",
    "quadrature_formal_object_semantics",
    "quadrature_formal_objects",
    "quadrature_foundation_asset_document",
    "quadrature_foundation_contract_document",
    "quadrature_foundation_manifest",
    "quadrature_foundation_packet",
    "quadrature_public_samples",
    "quadrature_public_samples_document",
    "quadrature_result_object_pack",
    "quadrature_result_object_pack_document",
    "quadrature_template_assets",
    "quadrature_template_bundle_document",
    "quadrature_workspace_entry",
    "quadrature_workspace_entry_document",
    "quadrature_write_asset",
    "quadrature_write_foundation_assets",
]
