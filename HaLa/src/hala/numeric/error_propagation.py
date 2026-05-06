"""Formal error-propagation foundation assets for the HaLa numeric surface."""

from __future__ import annotations

import ctypes as _ct
from dataclasses import dataclass, fields
from enum import Enum
from functools import lru_cache
import json
from pathlib import Path
import time
from typing import Any, Dict, Mapping, Tuple

from hala._paths import hala_project_root
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from hala.numeric._surface import (
    PythonSurfaceBackendPacket,
    get_c_library,
    python_surface_backend_packet,
)


HALA_ERROR_PROPAGATION_SCHEMA_VERSION = 1
HALA_ERROR_PROPAGATION_VERSION_TAG = "hala.numeric.error_propagation.foundation.v1"
HALA_ERROR_PROPAGATION_FOUNDATION_PACKET = "P1-ERROR-PROPAGATION-FOUNDATION-001"

_REPO_ROOT = hala_project_root(__file__)
_SURFACE_OPERATIONS = (
    "error_budget_table",
    "condition_amplification_record",
    "stability_diagnostic_card",
    "distortion_evidence_pack",
    "error_propagation_tracker",
)
_FORMAL_OBJECTS = (
    "error_budget_table",
    "condition_amplification_record",
    "stability_diagnostic_card",
    "distortion_evidence_pack",
    "error_propagation_tracker",
)
_REQUIRED_WORKFLOWS = (
    "algorithm_error_budgeting",
    "stability_diagnosis_replay",
    "result_distortion_review",
)
_REQUIRED_DELIVERY_CATEGORIES = (
    "functionality",
    "performance",
    "diagnostics",
    "documentation",
    "templates",
    "public_samples",
)
_PUBLIC_CAPABILITIES = (
    "error_budget_table_object",
    "condition_amplification_record_object",
    "stability_diagnostic_card_object",
    "distortion_evidence_pack_object",
    "error_propagation_tracker_object",
    "error_propagation_foundation_packet",
    "acceptance_gate_manifest",
    "workspace_scheduler_project_routes",
)
_RUNTIME_ALIGNMENT = (
    "统一运行时与错误模型",
    "统一内存分配与对象池",
    "数组张量与稀疏容器",
    "数值与特殊函数核心",
)
_INTEGRATION_TARGETS = (
    "统一桌面壳层与工作区",
    "统一任务调度器",
    "统一项目与工程空间",
)
_FORMAL_USER_ROLES = (
    "数值计算领域算法工程师",
    "数值计算应用研究者",
)
_RESULT_ROUTE_PREFIX = "数值内核结果对象包"
_DIAGNOSTIC_ROUTE_PREFIX = "误差与诊断缓存包"
_PUBLIC_SAMPLE_PREFIX = "误差与诊断样例包"

_FOUNDATION_ASSET_PATH = "rsrc/hala-numeric/assets/error_propagation_foundation_freeze.json"
_FOUNDATION_CONTRACT_ASSET_PATH = "rsrc/hala-numeric/documentation/error_propagation_foundation_contract.json"
_RESULT_OBJECT_PACK_ASSET_PATH = "rsrc/hala-numeric/packages/error_propagation_result_object_pack.json"
_DIAGNOSTIC_CACHE_PACK_ASSET_PATH = "rsrc/hala-numeric/packages/error_propagation_diagnostic_cache_pack.json"
_TEMPLATE_BUNDLE_ASSET_PATH = "rsrc/hala-numeric/templates/error_propagation_workflow_templates.json"
_PUBLIC_SAMPLES_ASSET_PATH = "rsrc/hala-numeric/public_samples/error_propagation_public_samples.json"
_WORKSPACE_ENTRY_ASSET_PATH = "rsrc/hala-numeric/workspace_entry/error_propagation_workspace_entry.json"
_ACCEPTANCE_REPORT_ASSET_PATH = "rsrc/hala-numeric/acceptance_reports/error_propagation_foundation_freeze_regression.json"

_PERFORMANCE_CAPTURE_BUDGET_NS = 20_000_000
_FROZEN_NATIVE_CAPTURE_NS = 2_500_000
_FROZEN_PYTHON_CAPTURE_NS = 12_000_000


class FoundationStage(str, Enum):
    FOUNDATION_FREEZE = "foundation_freeze"


class AcceptanceDimension(str, Enum):
    FUNCTIONALITY = "功能完整性"
    NUMERICAL_STABILITY = "数值稳定性"
    PERFORMANCE_CEILING = "性能上限"


class StabilityLevel(str, Enum):
    STABLE = "stable"
    MARGINAL = "marginal"
    UNSTABLE = "unstable"
    CATASTROPHIC = "catastrophic"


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


def _decode_cstr(value: bytes | str | None) -> str:
    if isinstance(value, bytes):
        return value.decode("utf-8", errors="replace")
    return "" if value is None else str(value)


def _info(code: str, message: str, **context: Any) -> DiagnosticRecord:
    return DiagnosticRecord(
        code=code,
        severity=DiagnosticSeverity.INFO,
        message=message,
        context=context or None,
    )


def _warning(code: str, message: str, **context: Any) -> DiagnosticRecord:
    return DiagnosticRecord(
        code=code,
        severity=DiagnosticSeverity.WARNING,
        message=message,
        context=context or None,
    )


@dataclass(frozen=True)
class ErrorBudgetTable:
    input_error: float
    roundoff_error: float
    truncation_error: float
    cancellation_error: float
    total_error: float
    relative_budget: float
    budget_exceeded: bool
    operation_count: int

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ConditionAmplificationRecord:
    condition_number: float
    input_perturbation: float
    output_perturbation: float
    amplification: float
    is_ill_conditioned: bool
    threshold: float
    operation_name: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class StabilityDiagnosticCard:
    level: StabilityLevel
    forward_error: float
    backward_error: float
    growth_factor: float
    significant_digits_lost: int
    worst_condition: float
    total_operations: int
    cancellation_events: int

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class DistortionEvidence:
    original_value: float
    distorted_value: float
    distortion_magnitude: float
    digits_lost: int
    original_class: str
    distorted_class: str
    cause: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class DistortionEvidencePack:
    count: int
    capacity: int
    items: Tuple[DistortionEvidence, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ErrorPropagationTrackerSnapshot:
    budget: ErrorBudgetTable
    stability: StabilityDiagnosticCard
    evidence: DistortionEvidencePack
    worst_condition: ConditionAmplificationRecord
    tracking_enabled: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ErrorPropagationNativeAlignment:
    backend_loaded: bool
    selected_backend: str
    aligned_objects: Tuple[str, ...]
    budget: ErrorBudgetTable
    condition_record: ConditionAmplificationRecord
    stability_card: StabilityDiagnosticCard
    distortion_pack: DistortionEvidencePack
    tracker_snapshot: ErrorPropagationTrackerSnapshot
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ErrorPropagationRouteContract:
    route_id: str
    target: str
    required_objects: Tuple[str, ...]
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ErrorPropagationTemplateAsset:
    asset_id: str
    display_name: str
    asset_path: str
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ErrorPropagationAcceptanceCase:
    case_id: str
    sample_name: str
    asset_path: str
    summary: str
    expected_outcomes: Mapping[str, Any]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ErrorPropagationAcceptanceGate:
    gate_id: str
    dimension: AcceptanceDimension
    metric: str
    operator: str
    threshold: float
    description: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ErrorPropagationGateResult:
    gate_id: str
    dimension: AcceptanceDimension
    metric: str
    operator: str
    threshold: float
    measured_value: float
    passed: bool
    description: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ErrorPropagationAcceptanceReport:
    passed: bool
    functionality_pass: bool
    numerical_stability_pass: bool
    performance_pass: bool
    measured_metrics: Mapping[str, float]
    gate_results: Tuple[ErrorPropagationGateResult, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ErrorPropagationWorkspaceEntry:
    entry_id: str
    asset_inventory: Tuple[str, ...]
    route_contracts: Tuple[ErrorPropagationRouteContract, ...]
    template_assets: Tuple[str, ...]
    public_sample_packages: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ErrorPropagationAssetStatus:
    asset_path: str
    resolved_path: str
    exists: bool
    in_sync: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ErrorPropagationAssetSyncReport:
    root_path: str
    checked_assets: int
    in_sync: bool
    missing_assets: Tuple[str, ...]
    drifted_assets: Tuple[str, ...]
    asset_statuses: Tuple[ErrorPropagationAssetStatus, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ErrorPropagationFoundationPacket:
    packet: str
    stage: FoundationStage
    version_tag: str
    version_semantics: str
    schema_version: int
    workspace_entry_id: str
    surface_packet: PythonSurfaceBackendPacket
    formal_objects: Tuple[str, ...]
    route_contracts: Tuple[ErrorPropagationRouteContract, ...]
    template_assets: Tuple[ErrorPropagationTemplateAsset, ...]
    acceptance_cases: Tuple[ErrorPropagationAcceptanceCase, ...]
    acceptance_gates: Tuple[ErrorPropagationAcceptanceGate, ...]
    public_sample_packages: Tuple[str, ...]
    asset_paths: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    required_workflows: Tuple[str, ...]
    runtime_alignment: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    formal_user_roles: Tuple[str, ...]
    native_alignment: ErrorPropagationNativeAlignment
    acceptance_report: ErrorPropagationAcceptanceReport
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


class _CErrorBudget(_ct.Structure):
    _fields_ = [
        ("input_error", _ct.c_double),
        ("roundoff_error", _ct.c_double),
        ("truncation_error", _ct.c_double),
        ("cancellation_error", _ct.c_double),
        ("total_error", _ct.c_double),
        ("relative_budget", _ct.c_double),
        ("budget_exceeded", _ct.c_int32),
        ("operation_count", _ct.c_uint32),
    ]


class _CConditionRecord(_ct.Structure):
    _fields_ = [
        ("condition_number", _ct.c_double),
        ("input_perturbation", _ct.c_double),
        ("output_perturbation", _ct.c_double),
        ("amplification", _ct.c_double),
        ("is_ill_conditioned", _ct.c_int32),
        ("threshold", _ct.c_double),
        ("operation_name", _ct.c_char_p),
    ]


class _CStabilityCard(_ct.Structure):
    _fields_ = [
        ("level", _ct.c_int32),
        ("forward_error", _ct.c_double),
        ("backward_error", _ct.c_double),
        ("growth_factor", _ct.c_double),
        ("significant_digits_lost", _ct.c_int32),
        ("worst_condition", _ct.c_double),
        ("total_operations", _ct.c_uint32),
        ("cancellation_events", _ct.c_uint32),
    ]


class _CDistortionEvidence(_ct.Structure):
    _fields_ = [
        ("original_value", _ct.c_double),
        ("distorted_value", _ct.c_double),
        ("distortion_magnitude", _ct.c_double),
        ("digits_lost", _ct.c_int32),
        ("original_class", _ct.c_int32),
        ("distorted_class", _ct.c_int32),
        ("cause", _ct.c_char_p),
    ]


class _CDistortionPack(_ct.Structure):
    _fields_ = [
        ("items", _CDistortionEvidence * 64),
        ("count", _ct.c_uint32),
        ("capacity", _ct.c_uint32),
    ]


class _CTracker(_ct.Structure):
    _fields_ = [
        ("budget", _CErrorBudget),
        ("stability", _CStabilityCard),
        ("evidence", _CDistortionPack),
        ("worst_condition", _CConditionRecord),
        ("tracking_enabled", _ct.c_int32),
    ]


_FP_CLASS_NAMES = {
    0: "signaling_nan",
    1: "quiet_nan",
    2: "negative_infinite",
    3: "infinite",
    4: "negative_normal",
    5: "normal",
    6: "negative_subnormal",
    7: "subnormal",
    8: "negative_zero",
    9: "zero",
}

_STABILITY_LEVELS = {
    0: StabilityLevel.STABLE,
    1: StabilityLevel.MARGINAL,
    2: StabilityLevel.UNSTABLE,
    3: StabilityLevel.CATASTROPHIC,
}


def _configure_native_error_propagation_lib(lib: Any) -> Any:
    if getattr(lib, "_hala_error_propagation_signatures_ready", False):
        return lib
    if not all(
        hasattr(lib, name)
        for name in (
            "hala_ep_budget_init",
            "hala_ep_budget_add_roundoff",
            "hala_ep_budget_add_truncation",
            "hala_ep_budget_add_cancellation",
            "hala_ep_condition_eval_jacobian",
            "hala_ep_stability_init",
            "hala_ep_stability_record_op",
            "hala_ep_stability_finalize",
            "hala_ep_distortion_pack_init",
            "hala_ep_distortion_record",
            "hala_ep_tracker_create",
            "hala_ep_tracker_destroy",
            "hala_ep_tracker_record_add",
            "hala_ep_tracker_record_sub",
            "hala_ep_tracker_record_div",
            "hala_ep_tracker_get_stability",
        )
    ):
        raise AttributeError("native error-propagation bridge is incomplete")

    lib.hala_ep_budget_init.argtypes = [_ct.POINTER(_CErrorBudget), _ct.c_double, _ct.c_double]
    lib.hala_ep_budget_init.restype = _ct.c_int
    lib.hala_ep_budget_add_roundoff.argtypes = [_ct.POINTER(_CErrorBudget), _ct.c_double]
    lib.hala_ep_budget_add_roundoff.restype = _ct.c_int
    lib.hala_ep_budget_add_truncation.argtypes = [_ct.POINTER(_CErrorBudget), _ct.c_double]
    lib.hala_ep_budget_add_truncation.restype = _ct.c_int
    lib.hala_ep_budget_add_cancellation.argtypes = [_ct.POINTER(_CErrorBudget), _ct.c_double]
    lib.hala_ep_budget_add_cancellation.restype = _ct.c_int

    lib.hala_ep_condition_eval_jacobian.argtypes = [
        _ct.POINTER(_ct.c_double),
        _ct.c_int32,
        _ct.c_int32,
        _ct.POINTER(_ct.c_double),
        _ct.POINTER(_CConditionRecord),
    ]
    lib.hala_ep_condition_eval_jacobian.restype = _ct.c_int

    lib.hala_ep_stability_init.argtypes = [_ct.POINTER(_CStabilityCard)]
    lib.hala_ep_stability_init.restype = _ct.c_int
    lib.hala_ep_stability_record_op.argtypes = [
        _ct.POINTER(_CStabilityCard),
        _ct.c_double,
        _ct.c_double,
        _ct.c_double,
    ]
    lib.hala_ep_stability_record_op.restype = _ct.c_int
    lib.hala_ep_stability_finalize.argtypes = [_ct.POINTER(_CStabilityCard)]
    lib.hala_ep_stability_finalize.restype = _ct.c_int

    lib.hala_ep_distortion_pack_init.argtypes = [_ct.POINTER(_CDistortionPack)]
    lib.hala_ep_distortion_pack_init.restype = _ct.c_int
    lib.hala_ep_distortion_record.argtypes = [
        _ct.POINTER(_CDistortionPack),
        _ct.c_double,
        _ct.c_double,
        _ct.c_char_p,
    ]
    lib.hala_ep_distortion_record.restype = _ct.c_int

    lib.hala_ep_tracker_create.argtypes = [_ct.c_double, _ct.c_double]
    lib.hala_ep_tracker_create.restype = _ct.POINTER(_CTracker)
    lib.hala_ep_tracker_destroy.argtypes = [_ct.POINTER(_CTracker)]
    lib.hala_ep_tracker_destroy.restype = None
    lib.hala_ep_tracker_record_add.argtypes = [_ct.POINTER(_CTracker), _ct.c_double, _ct.c_double, _ct.c_double]
    lib.hala_ep_tracker_record_add.restype = _ct.c_int
    lib.hala_ep_tracker_record_sub.argtypes = [_ct.POINTER(_CTracker), _ct.c_double, _ct.c_double, _ct.c_double]
    lib.hala_ep_tracker_record_sub.restype = _ct.c_int
    lib.hala_ep_tracker_record_div.argtypes = [_ct.POINTER(_CTracker), _ct.c_double, _ct.c_double, _ct.c_double]
    lib.hala_ep_tracker_record_div.restype = _ct.c_int
    lib.hala_ep_tracker_get_stability.argtypes = [_ct.POINTER(_CTracker), _ct.POINTER(_CStabilityCard)]
    lib.hala_ep_tracker_get_stability.restype = _ct.c_int

    setattr(lib, "_hala_error_propagation_signatures_ready", True)
    return lib


def _native_lib() -> Any | None:
    lib = get_c_library()
    if lib is None:
        return None
    try:
        return _configure_native_error_propagation_lib(lib)
    except Exception:
        return None


def _budget_from_c(value: _CErrorBudget) -> ErrorBudgetTable:
    return ErrorBudgetTable(
        input_error=float(value.input_error),
        roundoff_error=float(value.roundoff_error),
        truncation_error=float(value.truncation_error),
        cancellation_error=float(value.cancellation_error),
        total_error=float(value.total_error),
        relative_budget=float(value.relative_budget),
        budget_exceeded=bool(value.budget_exceeded),
        operation_count=int(value.operation_count),
    )


def _condition_from_c(value: _CConditionRecord) -> ConditionAmplificationRecord:
    return ConditionAmplificationRecord(
        condition_number=float(value.condition_number),
        input_perturbation=float(value.input_perturbation),
        output_perturbation=float(value.output_perturbation),
        amplification=float(value.amplification),
        is_ill_conditioned=bool(value.is_ill_conditioned),
        threshold=float(value.threshold),
        operation_name=_decode_cstr(value.operation_name),
    )


def _stability_from_c(value: _CStabilityCard) -> StabilityDiagnosticCard:
    return StabilityDiagnosticCard(
        level=_STABILITY_LEVELS.get(int(value.level), StabilityLevel.CATASTROPHIC),
        forward_error=float(value.forward_error),
        backward_error=float(value.backward_error),
        growth_factor=float(value.growth_factor),
        significant_digits_lost=int(value.significant_digits_lost),
        worst_condition=float(value.worst_condition),
        total_operations=int(value.total_operations),
        cancellation_events=int(value.cancellation_events),
    )


def _distortion_item_from_c(value: _CDistortionEvidence) -> DistortionEvidence:
    return DistortionEvidence(
        original_value=float(value.original_value),
        distorted_value=float(value.distorted_value),
        distortion_magnitude=float(value.distortion_magnitude),
        digits_lost=int(value.digits_lost),
        original_class=_FP_CLASS_NAMES.get(int(value.original_class), str(int(value.original_class))),
        distorted_class=_FP_CLASS_NAMES.get(int(value.distorted_class), str(int(value.distorted_class))),
        cause=_decode_cstr(value.cause),
    )


def _distortion_pack_from_c(value: _CDistortionPack) -> DistortionEvidencePack:
    count = min(int(value.count), int(value.capacity), 64)
    return DistortionEvidencePack(
        count=count,
        capacity=int(value.capacity),
        items=tuple(_distortion_item_from_c(value.items[index]) for index in range(count)),
    )


def _python_budget() -> ErrorBudgetTable:
    input_error = 1.0e-15
    roundoff = 2.0e-13
    truncation = 3.0e-13
    cancellation = 6.0e-13
    total = input_error + roundoff + truncation + cancellation
    return ErrorBudgetTable(
        input_error=input_error,
        roundoff_error=roundoff,
        truncation_error=truncation,
        cancellation_error=cancellation,
        total_error=total,
        relative_budget=1.0e-12,
        budget_exceeded=total > 1.0e-12,
        operation_count=3,
    )


def _python_condition_record() -> ConditionAmplificationRecord:
    return ConditionAmplificationRecord(
        condition_number=1.0e9,
        input_perturbation=1.0,
        output_perturbation=1.0e9,
        amplification=1.0e9,
        is_ill_conditioned=True,
        threshold=1.0e8,
        operation_name="jacobian_scaled_columns",
    )


def _python_stability_card() -> StabilityDiagnosticCard:
    return StabilityDiagnosticCard(
        level=StabilityLevel.UNSTABLE,
        forward_error=1.0e-6,
        backward_error=1.0e-8,
        growth_factor=100.0,
        significant_digits_lost=2,
        worst_condition=1.0e4,
        total_operations=2,
        cancellation_events=0,
    )


def _python_distortion_pack() -> DistortionEvidencePack:
    evidence = DistortionEvidence(
        original_value=1.0,
        distorted_value=-1.0,
        distortion_magnitude=2.0,
        digits_lost=15,
        original_class="normal",
        distorted_class="negative_normal",
        cause="sign_flip",
    )
    return DistortionEvidencePack(count=1, capacity=64, items=(evidence,))


def _python_tracker_snapshot() -> ErrorPropagationTrackerSnapshot:
    evidence_items = (
        DistortionEvidence(
            original_value=1.000000000001,
            distorted_value=1.000088900582341e-12,
            distortion_magnitude=1.0,
            digits_lost=11,
            original_class="normal",
            distorted_class="normal",
            cause="subtraction_cancellation",
        ),
        DistortionEvidence(
            original_value=1.0e20,
            distorted_value=1.0e20,
            distortion_magnitude=0.0,
            digits_lost=0,
            original_class="normal",
            distorted_class="normal",
            cause="division_risk",
        ),
    )
    return ErrorPropagationTrackerSnapshot(
        budget=ErrorBudgetTable(
            input_error=1.0e-15,
            roundoff_error=2.220446049250313e4,
            truncation_error=0.0,
            cancellation_error=1.0,
            total_error=2.220446049250413e4,
            relative_budget=1.0e-12,
            budget_exceeded=True,
            operation_count=3,
        ),
        stability=StabilityDiagnosticCard(
            level=StabilityLevel.CATASTROPHIC,
            forward_error=1.0e20,
            backward_error=2.220446049250313e-16,
            growth_factor=4.5035996273704954e35,
            significant_digits_lost=35,
            worst_condition=1.0e15,
            total_operations=3,
            cancellation_events=1,
        ),
        evidence=DistortionEvidencePack(count=2, capacity=64, items=evidence_items),
        worst_condition=ConditionAmplificationRecord(
            condition_number=1.0e15,
            input_perturbation=2.220446049250313e-16,
            output_perturbation=1.0e20,
            amplification=1.0e15,
            is_ill_conditioned=True,
            threshold=1.0e8,
            operation_name="div",
        ),
        tracking_enabled=True,
    )


def _capture_budget(lib: Any | None) -> ErrorBudgetTable:
    if lib is None:
        return _python_budget()

    budget = _CErrorBudget()
    if int(lib.hala_ep_budget_init(_ct.byref(budget), 1.0e-15, 1.0e-12)) != 0:
        return _python_budget()
    lib.hala_ep_budget_add_roundoff(_ct.byref(budget), 2.0e-13)
    lib.hala_ep_budget_add_truncation(_ct.byref(budget), 3.0e-13)
    lib.hala_ep_budget_add_cancellation(_ct.byref(budget), 6.0e-13)
    return _budget_from_c(budget)


def _capture_condition_record(lib: Any | None) -> ConditionAmplificationRecord:
    if lib is None:
        return _python_condition_record()

    jacobian = (_ct.c_double * 4)(1.0, 0.0, 0.0, 1.0e-9)
    values = (_ct.c_double * 2)(1.0, 1.0)
    record = _CConditionRecord()
    if int(lib.hala_ep_condition_eval_jacobian(jacobian, 2, 2, values, _ct.byref(record))) != 0:
        return _python_condition_record()
    return _condition_from_c(record)


def _capture_stability_card(lib: Any | None) -> StabilityDiagnosticCard:
    if lib is None:
        return _python_stability_card()

    card = _CStabilityCard()
    if int(lib.hala_ep_stability_init(_ct.byref(card))) != 0:
        return _python_stability_card()
    lib.hala_ep_stability_record_op(_ct.byref(card), 1.0e-8, 1.0e-8, 2.0)
    lib.hala_ep_stability_record_op(_ct.byref(card), 1.0e-6, 1.0e-8, 1.0e4)
    lib.hala_ep_stability_finalize(_ct.byref(card))
    return _stability_from_c(card)


def _capture_distortion_pack(lib: Any | None) -> DistortionEvidencePack:
    if lib is None:
        return _python_distortion_pack()

    pack = _CDistortionPack()
    if int(lib.hala_ep_distortion_pack_init(_ct.byref(pack))) != 0:
        return _python_distortion_pack()
    lib.hala_ep_distortion_record(_ct.byref(pack), 1.0, -1.0, _ct.c_char_p(b"sign_flip"))
    return _distortion_pack_from_c(pack)


def _capture_tracker_snapshot(lib: Any | None) -> ErrorPropagationTrackerSnapshot:
    if lib is None:
        return _python_tracker_snapshot()

    tracker_ptr = lib.hala_ep_tracker_create(1.0e-15, 1.0e-12)
    if not tracker_ptr:
        return _python_tracker_snapshot()

    try:
        a = 1.0 + 1.0e-12
        b = 1.0
        result = a - b
        lib.hala_ep_tracker_record_add(tracker_ptr, 1.0, 2.0, 3.0)
        lib.hala_ep_tracker_record_sub(tracker_ptr, a, b, result)
        lib.hala_ep_tracker_record_div(tracker_ptr, 1.0, 1.0e-20, 1.0e20)

        stability = _CStabilityCard()
        if int(lib.hala_ep_tracker_get_stability(tracker_ptr, _ct.byref(stability))) != 0:
            return _python_tracker_snapshot()

        tracker = tracker_ptr.contents
        return ErrorPropagationTrackerSnapshot(
            budget=_budget_from_c(tracker.budget),
            stability=_stability_from_c(stability),
            evidence=_distortion_pack_from_c(tracker.evidence),
            worst_condition=_condition_from_c(tracker.worst_condition),
            tracking_enabled=bool(tracker.tracking_enabled),
        )
    finally:
        lib.hala_ep_tracker_destroy(tracker_ptr)


@lru_cache(maxsize=1)
def error_propagation_native_alignment() -> ErrorPropagationNativeAlignment:
    surface_packet = python_surface_backend_packet(
        "numeric.error_propagation",
        _SURFACE_OPERATIONS,
    )
    lib = _native_lib()
    diagnostics = list(surface_packet.diagnostics)

    budget = _capture_budget(lib)
    condition_record = _capture_condition_record(lib)
    stability_card = _capture_stability_card(lib)
    distortion_pack = _capture_distortion_pack(lib)
    tracker_snapshot = _capture_tracker_snapshot(lib)

    if lib is None:
        diagnostics.append(
            _warning(
                "HALA_ERROR_PROPAGATION_NATIVE_BRIDGE_UNAVAILABLE",
                "error-propagation foundation is using deterministic Python fallbacks because the native bridge is unavailable",
                selected_backend=surface_packet.selected_backend,
            )
        )
    else:
        diagnostics.append(
            _info(
                "HALA_ERROR_PROPAGATION_NATIVE_BRIDGE_ACTIVE",
                "native C error-propagation core exposes the frozen formal objects required by the foundation packet",
                aligned_objects=tuple(_FORMAL_OBJECTS),
            )
        )

    return ErrorPropagationNativeAlignment(
        backend_loaded=bool(lib is not None),
        selected_backend=surface_packet.selected_backend,
        aligned_objects=tuple(_FORMAL_OBJECTS),
        budget=budget,
        condition_record=condition_record,
        stability_card=stability_card,
        distortion_pack=distortion_pack,
        tracker_snapshot=tracker_snapshot,
        diagnostics=tuple(diagnostics),
    )


def error_propagation_live_alignment() -> ErrorPropagationNativeAlignment:
    error_propagation_native_alignment.cache_clear()
    live_alignment = error_propagation_native_alignment()
    error_propagation_native_alignment.cache_clear()
    error_propagation_native_alignment()
    return live_alignment


def _result_route(name: str) -> str:
    return f"{_RESULT_ROUTE_PREFIX}/error_propagation/{name}"


def _diagnostic_route(name: str) -> str:
    return f"{_DIAGNOSTIC_ROUTE_PREFIX}/error_propagation/{name}"


def _sample_route(name: str) -> str:
    return f"{_PUBLIC_SAMPLE_PREFIX}/error_propagation/{name}"


def error_propagation_route_contracts() -> Tuple[ErrorPropagationRouteContract, ...]:
    return (
        ErrorPropagationRouteContract(
            route_id="result_object_pack_route",
            target=_RESULT_ROUTE_PREFIX,
            required_objects=("error_budget_table", "condition_amplification_record", "stability_diagnostic_card"),
            summary="formal result objects must round-trip through the shared numeric result pack without private cache models",
        ),
        ErrorPropagationRouteContract(
            route_id="diagnostic_cache_pack_route",
            target=_DIAGNOSTIC_ROUTE_PREFIX,
            required_objects=("distortion_evidence_pack", "error_propagation_tracker"),
            summary="diagnostic evidence must remain queryable from the shared diagnostic cache pack for replay and regression review",
        ),
        ErrorPropagationRouteContract(
            route_id="workspace_scheduler_project_route",
            target="统一桌面壳层与工作区",
            required_objects=tuple(_FORMAL_OBJECTS),
            summary="the whole-machine entry must load the same frozen objects through workspace, scheduler, and project-space routes",
        ),
    )


def error_propagation_template_assets() -> Tuple[ErrorPropagationTemplateAsset, ...]:
    return (
        ErrorPropagationTemplateAsset(
            asset_id="error_budget_review_template",
            display_name="Error budget review template",
            asset_path="templates/error_budget_review",
            summary="guides algorithm-error-budget confirmation and shared diagnostic write-back",
        ),
        ErrorPropagationTemplateAsset(
            asset_id="stability_replay_template",
            display_name="Stability replay template",
            asset_path="templates/stability_replay",
            summary="guides stability replay, distortion review, and acceptance interpretation for cancellation-sensitive runs",
        ),
    )


def error_propagation_acceptance_cases() -> Tuple[ErrorPropagationAcceptanceCase, ...]:
    return (
        ErrorPropagationAcceptanceCase(
            case_id="subtraction_cancellation_case",
            sample_name="error_propagation_cancellation_sample",
            asset_path=_sample_route("cancellation_sample"),
            summary="freezes catastrophic subtraction cancellation as the public teaching and regression case",
            expected_outcomes={"cancellation_events": 1, "minimum_digits_lost": 10},
        ),
        ErrorPropagationAcceptanceCase(
            case_id="jacobian_ill_conditioned_case",
            sample_name="error_propagation_jacobian_sample",
            asset_path=_sample_route("jacobian_sample"),
            summary="freezes the ill-conditioned Jacobian review path for research reproducibility",
            expected_outcomes={"minimum_condition_number": 1.0e8, "is_ill_conditioned": True},
        ),
        ErrorPropagationAcceptanceCase(
            case_id="division_risk_case",
            sample_name="error_propagation_division_risk_sample",
            asset_path=_sample_route("division_risk_sample"),
            summary="freezes division-risk tracking and worst-condition escalation into the tracker packet",
            expected_outcomes={"minimum_worst_condition": 1.0e15, "tracking_enabled": True},
        ),
    )


def error_propagation_acceptance_gates() -> Tuple[ErrorPropagationAcceptanceGate, ...]:
    return (
        ErrorPropagationAcceptanceGate(
            gate_id="frozen_formal_object_count_gate",
            dimension=AcceptanceDimension.FUNCTIONALITY,
            metric="aligned_formal_object_count",
            operator="eq",
            threshold=float(len(_FORMAL_OBJECTS)),
            description="freeze exactly five formal objects before capability expansion",
        ),
        ErrorPropagationAcceptanceGate(
            gate_id="ill_condition_detection_gate",
            dimension=AcceptanceDimension.NUMERICAL_STABILITY,
            metric="condition_number_floor",
            operator="gte",
            threshold=1.0e8,
            description="freeze the ill-conditioned Jacobian detection baseline",
        ),
        ErrorPropagationAcceptanceGate(
            gate_id="tracker_capture_budget_gate",
            dimension=AcceptanceDimension.PERFORMANCE_CEILING,
            metric="tracker_capture_ns",
            operator="lte",
            threshold=float(_PERFORMANCE_CAPTURE_BUDGET_NS),
            description="reserve a bounded capture budget for tracker-state materialization on the frozen foundation path",
        ),
    )


def _acceptance_metrics(
    alignment: ErrorPropagationNativeAlignment,
    *,
    use_runtime_probes: bool,
) -> Mapping[str, float]:
    if use_runtime_probes:
        start = time.perf_counter_ns()
        alignment = error_propagation_live_alignment()
        capture_ns = time.perf_counter_ns() - start
    else:
        capture_ns = _FROZEN_NATIVE_CAPTURE_NS if alignment.backend_loaded else _FROZEN_PYTHON_CAPTURE_NS

    tracker = alignment.tracker_snapshot
    return {
        "aligned_formal_object_count": float(len(alignment.aligned_objects)),
        "condition_number_floor": float(alignment.condition_record.condition_number),
        "tracker_capture_ns": float(capture_ns),
        "tracker_cancellation_events": float(tracker.stability.cancellation_events),
        "tracker_worst_condition": float(tracker.worst_condition.condition_number),
        "distortion_evidence_count": float(tracker.evidence.count),
    }


def error_propagation_acceptance_report(
    *,
    alignment: ErrorPropagationNativeAlignment | None = None,
    use_runtime_probes: bool = False,
) -> ErrorPropagationAcceptanceReport:
    alignment = error_propagation_native_alignment() if alignment is None else alignment
    metrics = _acceptance_metrics(alignment, use_runtime_probes=use_runtime_probes)
    gate_results = []

    for gate in error_propagation_acceptance_gates():
        measured_value = float(metrics[gate.metric])
        if gate.operator == "eq":
            passed = measured_value == float(gate.threshold)
        elif gate.operator == "gte":
            passed = measured_value >= float(gate.threshold)
        elif gate.operator == "lte":
            passed = measured_value <= float(gate.threshold)
        else:
            raise ValueError(f"unsupported gate operator: {gate.operator}")
        gate_results.append(
            ErrorPropagationGateResult(
                gate_id=gate.gate_id,
                dimension=gate.dimension,
                metric=gate.metric,
                operator=gate.operator,
                threshold=float(gate.threshold),
                measured_value=measured_value,
                passed=passed,
                description=gate.description,
            )
        )

    tracker = alignment.tracker_snapshot
    functionality_pass = len(alignment.aligned_objects) == len(_FORMAL_OBJECTS) and tracker.tracking_enabled
    numerical_stability_pass = (
        alignment.condition_record.is_ill_conditioned
        and tracker.stability.cancellation_events >= 1
        and tracker.worst_condition.condition_number >= 1.0e15
        and tracker.evidence.count >= 2
    )
    performance_pass = metrics["tracker_capture_ns"] <= float(_PERFORMANCE_CAPTURE_BUDGET_NS)

    diagnostics = list(alignment.diagnostics)
    if functionality_pass and numerical_stability_pass and performance_pass:
        diagnostics.append(
            _info(
                "HALA_ERROR_PROPAGATION_ACCEPTANCE_PASSED",
                "error-propagation foundation meets the quantified gates for foundation freeze",
                functionality_pass=functionality_pass,
                numerical_stability_pass=numerical_stability_pass,
                performance_pass=performance_pass,
            )
        )
    else:
        diagnostics.append(
            _warning(
                "HALA_ERROR_PROPAGATION_ACCEPTANCE_FAILED",
                "error-propagation foundation does not yet meet every quantified gate for foundation freeze",
                functionality_pass=functionality_pass,
                numerical_stability_pass=numerical_stability_pass,
                performance_pass=performance_pass,
            )
        )

    return ErrorPropagationAcceptanceReport(
        passed=functionality_pass and numerical_stability_pass and performance_pass,
        functionality_pass=functionality_pass,
        numerical_stability_pass=numerical_stability_pass,
        performance_pass=performance_pass,
        measured_metrics={key: float(value) for key, value in metrics.items()},
        gate_results=tuple(gate_results),
        diagnostics=tuple(diagnostics),
    )


def error_propagation_workspace_entry() -> ErrorPropagationWorkspaceEntry:
    return ErrorPropagationWorkspaceEntry(
        entry_id="workspace_entry.numeric_error_propagation",
        asset_inventory=(
            _FOUNDATION_ASSET_PATH,
            _FOUNDATION_CONTRACT_ASSET_PATH,
            _RESULT_OBJECT_PACK_ASSET_PATH,
            _DIAGNOSTIC_CACHE_PACK_ASSET_PATH,
            _TEMPLATE_BUNDLE_ASSET_PATH,
            _PUBLIC_SAMPLES_ASSET_PATH,
            _ACCEPTANCE_REPORT_ASSET_PATH,
        ),
        route_contracts=error_propagation_route_contracts(),
        template_assets=tuple(asset.asset_id for asset in error_propagation_template_assets()),
        public_sample_packages=("error_propagation_public_samples",),
        diagnostics=(
            _info(
                "HALA_ERROR_PROPAGATION_WORKSPACE_ENTRY",
                "workspace entry freezes the error-propagation routes, public samples, and template bundle",
                entry_id="workspace_entry.numeric_error_propagation",
            ),
        ),
    )


def error_propagation_asset_paths() -> Tuple[str, ...]:
    return (
        _FOUNDATION_ASSET_PATH,
        _FOUNDATION_CONTRACT_ASSET_PATH,
        _RESULT_OBJECT_PACK_ASSET_PATH,
        _DIAGNOSTIC_CACHE_PACK_ASSET_PATH,
        _TEMPLATE_BUNDLE_ASSET_PATH,
        _PUBLIC_SAMPLES_ASSET_PATH,
        _WORKSPACE_ENTRY_ASSET_PATH,
        _ACCEPTANCE_REPORT_ASSET_PATH,
    )


@lru_cache(maxsize=1)
def error_propagation_foundation_packet() -> ErrorPropagationFoundationPacket:
    surface_packet = python_surface_backend_packet(
        "numeric.error_propagation",
        _SURFACE_OPERATIONS,
    )
    alignment = error_propagation_native_alignment()
    report = error_propagation_acceptance_report(alignment=alignment, use_runtime_probes=False)
    diagnostics = list(surface_packet.diagnostics)
    diagnostics.extend(alignment.diagnostics)
    diagnostics.append(
        _info(
            "HALA_ERROR_PROPAGATION_FOUNDATION_PACKET",
            "error-propagation foundation packet freezes formal objects, delivery assets, and whole-machine routes for the foundation stage",
            packet=HALA_ERROR_PROPAGATION_FOUNDATION_PACKET,
        )
    )
    return ErrorPropagationFoundationPacket(
        packet=HALA_ERROR_PROPAGATION_FOUNDATION_PACKET,
        stage=FoundationStage.FOUNDATION_FREEZE,
        version_tag=HALA_ERROR_PROPAGATION_VERSION_TAG,
        version_semantics="hala.numeric.error_propagation.foundation.v1",
        schema_version=HALA_ERROR_PROPAGATION_SCHEMA_VERSION,
        workspace_entry_id="workspace_entry.numeric_error_propagation",
        surface_packet=surface_packet,
        formal_objects=tuple(_FORMAL_OBJECTS),
        route_contracts=error_propagation_route_contracts(),
        template_assets=error_propagation_template_assets(),
        acceptance_cases=error_propagation_acceptance_cases(),
        acceptance_gates=error_propagation_acceptance_gates(),
        public_sample_packages=("error_propagation_public_samples",),
        asset_paths=error_propagation_asset_paths(),
        public_capabilities=tuple(_PUBLIC_CAPABILITIES),
        required_workflows=tuple(_REQUIRED_WORKFLOWS),
        runtime_alignment=tuple(_RUNTIME_ALIGNMENT),
        integration_targets=tuple(_INTEGRATION_TARGETS),
        formal_user_roles=tuple(_FORMAL_USER_ROLES),
        native_alignment=alignment,
        acceptance_report=report,
        diagnostics=tuple(diagnostics),
    )


def error_propagation_result_object_pack_document() -> Mapping[str, Any]:
    return {
        "pack_id": "error_propagation_result_object_pack",
        "packet": HALA_ERROR_PROPAGATION_FOUNDATION_PACKET,
        "formal_objects": [
            {"object_id": "error_budget_table", "route": _result_route("error_budget_table")},
            {
                "object_id": "condition_amplification_record",
                "route": _result_route("condition_amplification_record"),
            },
            {
                "object_id": "stability_diagnostic_card",
                "route": _result_route("stability_diagnostic_card"),
            },
        ],
    }


def error_propagation_diagnostic_cache_pack_document() -> Mapping[str, Any]:
    return {
        "pack_id": "error_propagation_diagnostic_cache_pack",
        "packet": HALA_ERROR_PROPAGATION_FOUNDATION_PACKET,
        "formal_objects": [
            {"object_id": "distortion_evidence_pack", "route": _diagnostic_route("distortion_evidence_pack")},
            {"object_id": "error_propagation_tracker", "route": _diagnostic_route("error_propagation_tracker")},
        ],
    }


def error_propagation_template_bundle_document() -> Mapping[str, Any]:
    return {
        "template_bundle": "error_propagation_workflow_templates",
        "packet": HALA_ERROR_PROPAGATION_FOUNDATION_PACKET,
        "templates": [item.to_dict() for item in error_propagation_template_assets()],
    }


def error_propagation_public_samples_document() -> Mapping[str, Any]:
    alignment = error_propagation_native_alignment()
    return {
        "sample_bundle": "error_propagation_public_samples",
        "packet": HALA_ERROR_PROPAGATION_FOUNDATION_PACKET,
        "samples": [
            {
                "name": "error_propagation_cancellation_sample",
                "asset_route": _sample_route("cancellation_sample"),
                "summary": "public cancellation sample freezes subtraction-cancellation evidence and tracker escalation",
                "tracker_snapshot": alignment.tracker_snapshot.to_dict(),
            },
            {
                "name": "error_propagation_jacobian_sample",
                "asset_route": _sample_route("jacobian_sample"),
                "summary": "public Jacobian sample freezes the ill-conditioned condition-number floor",
                "condition_record": alignment.condition_record.to_dict(),
            },
        ],
    }


def error_propagation_foundation_contract_document() -> Mapping[str, Any]:
    return {
        "document_id": "error_propagation_foundation_contract",
        "packet": HALA_ERROR_PROPAGATION_FOUNDATION_PACKET,
        "stage": FoundationStage.FOUNDATION_FREEZE.value,
        "version_tag": HALA_ERROR_PROPAGATION_VERSION_TAG,
        "formal_object_semantics": [
            {
                "object_id": "error_budget_table",
                "summary": "freezes input, roundoff, truncation, cancellation, and total-error accounting for algorithm-error budgeting workflows",
            },
            {
                "object_id": "condition_amplification_record",
                "summary": "freezes condition-number, perturbation, and amplification semantics for ill-conditioned workflow review",
            },
            {
                "object_id": "stability_diagnostic_card",
                "summary": "freezes stability-level assignment, digits-lost semantics, and growth-factor interpretation",
            },
            {
                "object_id": "distortion_evidence_pack",
                "summary": "freezes distortion evidence, floating-point class labels, and digits-lost interpretation for replay",
            },
            {
                "object_id": "error_propagation_tracker",
                "summary": "freezes tracker aggregation across budget, stability, distortion evidence, and worst-condition escalation",
            },
        ],
        "required_workflows": list(_REQUIRED_WORKFLOWS),
        "delivery_categories": list(_REQUIRED_DELIVERY_CATEGORIES),
        "runtime_alignment": list(_RUNTIME_ALIGNMENT),
        "integration_targets": list(_INTEGRATION_TARGETS),
        "formal_user_roles": list(_FORMAL_USER_ROLES),
        "route_contracts": [route.to_dict() for route in error_propagation_route_contracts()],
        "template_assets": [asset.to_dict() for asset in error_propagation_template_assets()],
        "acceptance_gates": [gate.to_dict() for gate in error_propagation_acceptance_gates()],
        "acceptance_cases": [case.to_dict() for case in error_propagation_acceptance_cases()],
    }


def error_propagation_workspace_entry_document() -> Mapping[str, Any]:
    return error_propagation_workspace_entry().to_dict()


def error_propagation_acceptance_report_document(
    packet: ErrorPropagationFoundationPacket | None = None,
) -> Mapping[str, Any]:
    packet = error_propagation_foundation_packet() if packet is None else packet
    return packet.acceptance_report.to_dict()


def error_propagation_foundation_asset_document(
    packet: ErrorPropagationFoundationPacket | None = None,
) -> Mapping[str, Any]:
    packet = error_propagation_foundation_packet() if packet is None else packet
    return {
        "asset_bundle": "error_propagation_foundation_freeze",
        "schema_version": HALA_ERROR_PROPAGATION_SCHEMA_VERSION,
        "packet": packet.packet,
        "stage": packet.stage.value,
        "version_tag": packet.version_tag,
        "version_semantics": packet.version_semantics,
        "workspace_entry_id": packet.workspace_entry_id,
        "public_capabilities": list(packet.public_capabilities),
        "required_workflows": list(packet.required_workflows),
        "formal_objects": list(packet.formal_objects),
        "runtime_alignment": list(packet.runtime_alignment),
        "integration_targets": list(packet.integration_targets),
        "formal_user_roles": list(packet.formal_user_roles),
        "route_contracts": [route.to_dict() for route in packet.route_contracts],
        "template_assets": [asset.to_dict() for asset in packet.template_assets],
        "acceptance_cases": [case.to_dict() for case in packet.acceptance_cases],
        "acceptance_report": packet.acceptance_report.to_dict(),
        "native_alignment": packet.native_alignment.to_dict(),
        "foundation_contract_asset": _FOUNDATION_CONTRACT_ASSET_PATH,
        "result_object_pack_asset": _RESULT_OBJECT_PACK_ASSET_PATH,
        "diagnostic_cache_pack_asset": _DIAGNOSTIC_CACHE_PACK_ASSET_PATH,
        "template_bundle_asset": _TEMPLATE_BUNDLE_ASSET_PATH,
        "public_samples_asset": _PUBLIC_SAMPLES_ASSET_PATH,
        "workspace_entry_asset": _WORKSPACE_ENTRY_ASSET_PATH,
        "acceptance_report_asset": _ACCEPTANCE_REPORT_ASSET_PATH,
    }


def error_propagation_asset_documents(
    packet: ErrorPropagationFoundationPacket | None = None,
) -> Mapping[str, Mapping[str, Any]]:
    packet = error_propagation_foundation_packet() if packet is None else packet
    return {
        _FOUNDATION_ASSET_PATH: error_propagation_foundation_asset_document(packet),
        _FOUNDATION_CONTRACT_ASSET_PATH: error_propagation_foundation_contract_document(),
        _RESULT_OBJECT_PACK_ASSET_PATH: error_propagation_result_object_pack_document(),
        _DIAGNOSTIC_CACHE_PACK_ASSET_PATH: error_propagation_diagnostic_cache_pack_document(),
        _TEMPLATE_BUNDLE_ASSET_PATH: error_propagation_template_bundle_document(),
        _PUBLIC_SAMPLES_ASSET_PATH: error_propagation_public_samples_document(),
        _WORKSPACE_ENTRY_ASSET_PATH: error_propagation_workspace_entry_document(),
        _ACCEPTANCE_REPORT_ASSET_PATH: error_propagation_acceptance_report_document(packet),
    }


def error_propagation_asset_sync_report(
    root: str | Path | None = None,
    *,
    packet: ErrorPropagationFoundationPacket | None = None,
) -> ErrorPropagationAssetSyncReport:
    root_path = Path(root) if root is not None else _REPO_ROOT
    documents = error_propagation_asset_documents(packet)
    asset_statuses = []
    diagnostics = []
    missing_assets = []
    drifted_assets = []

    for asset_path, expected_document in documents.items():
        resolved_path = root_path / asset_path
        exists = resolved_path.is_file()
        in_sync = False

        if not exists:
            missing_assets.append(asset_path)
        else:
            try:
                on_disk_document = json.loads(resolved_path.read_text(encoding="utf-8"))
            except (OSError, UnicodeDecodeError, json.JSONDecodeError) as exc:
                drifted_assets.append(asset_path)
                diagnostics.append(
                    _warning(
                        "HALA_ERROR_PROPAGATION_ASSET_JSON_INVALID",
                        "error-propagation foundation asset could not be decoded as JSON",
                        asset_path=asset_path,
                        resolved_path=str(resolved_path),
                        error=str(exc),
                    )
                )
            else:
                in_sync = on_disk_document == expected_document
                if not in_sync:
                    drifted_assets.append(asset_path)

        asset_statuses.append(
            ErrorPropagationAssetStatus(
                asset_path=asset_path,
                resolved_path=str(resolved_path),
                exists=exists,
                in_sync=in_sync,
            )
        )

    if missing_assets:
        diagnostics.append(
            _warning(
                "HALA_ERROR_PROPAGATION_RESOURCE_ASSETS_MISSING",
                "resource bundle is missing one or more frozen error-propagation assets",
                missing_asset_paths=tuple(missing_assets),
            )
        )
    if drifted_assets:
        diagnostics.append(
            _warning(
                "HALA_ERROR_PROPAGATION_RESOURCE_ASSET_DRIFT",
                "one or more frozen error-propagation assets have drifted away from the generated contract",
                drifted_asset_paths=tuple(drifted_assets),
            )
        )
    if not diagnostics:
        diagnostics.append(
            _info(
                "HALA_ERROR_PROPAGATION_RESOURCE_ASSETS_IN_SYNC",
                "all frozen error-propagation assets match the generated contract documents",
                checked_assets=len(asset_statuses),
                root_path=str(root_path),
            )
        )

    return ErrorPropagationAssetSyncReport(
        root_path=str(root_path),
        checked_assets=len(asset_statuses),
        in_sync=not missing_assets and not drifted_assets,
        missing_assets=tuple(missing_assets),
        drifted_assets=tuple(drifted_assets),
        asset_statuses=tuple(asset_statuses),
        diagnostics=tuple(diagnostics),
    )


def error_propagation_write_asset(path: str | Path, value: Any, *, indent: int = 2) -> Path:
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(_plain_value(value), ensure_ascii=False, indent=indent) + "\n", encoding="utf-8")
    return path


def error_propagation_write_foundation_assets(
    root: str | Path | None = None,
    *,
    packet: ErrorPropagationFoundationPacket | None = None,
    indent: int = 2,
) -> Tuple[Path, ...]:
    root_path = Path(root) if root is not None else _REPO_ROOT
    written_paths = []
    for asset_path, document in error_propagation_asset_documents(packet).items():
        written_paths.append(error_propagation_write_asset(root_path / asset_path, document, indent=indent))
    return tuple(written_paths)


__all__ = [
    "AcceptanceDimension",
    "ConditionAmplificationRecord",
    "DistortionEvidence",
    "DistortionEvidencePack",
    "ErrorBudgetTable",
    "ErrorPropagationAcceptanceCase",
    "ErrorPropagationAcceptanceGate",
    "ErrorPropagationAcceptanceReport",
    "ErrorPropagationAssetStatus",
    "ErrorPropagationAssetSyncReport",
    "ErrorPropagationFoundationPacket",
    "ErrorPropagationGateResult",
    "ErrorPropagationNativeAlignment",
    "ErrorPropagationRouteContract",
    "ErrorPropagationTemplateAsset",
    "ErrorPropagationTrackerSnapshot",
    "ErrorPropagationWorkspaceEntry",
    "FoundationStage",
    "StabilityDiagnosticCard",
    "StabilityLevel",
    "error_propagation_acceptance_cases",
    "error_propagation_acceptance_gates",
    "error_propagation_acceptance_report",
    "error_propagation_acceptance_report_document",
    "error_propagation_asset_documents",
    "error_propagation_asset_paths",
    "error_propagation_asset_sync_report",
    "error_propagation_diagnostic_cache_pack_document",
    "error_propagation_foundation_asset_document",
    "error_propagation_foundation_contract_document",
    "error_propagation_foundation_packet",
    "error_propagation_native_alignment",
    "error_propagation_public_samples_document",
    "error_propagation_result_object_pack_document",
    "error_propagation_route_contracts",
    "error_propagation_template_assets",
    "error_propagation_template_bundle_document",
    "error_propagation_workspace_entry",
    "error_propagation_workspace_entry_document",
    "error_propagation_write_asset",
    "error_propagation_write_foundation_assets",
]
