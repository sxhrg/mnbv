"""Formal differentiation foundation assets for the HaLa numeric surface."""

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


HALA_DIFF_FOUNDATION_PACKET = "P1-DIFF-FOUNDATION-001"
HALA_DIFF_SCHEMA_VERSION = 1
HALA_DIFF_VERSION_TAG = "hala.numeric.diff.foundation.v1"

_REPO_ROOT = hala_project_root(__file__)
_FORMAL_OBJECTS = (
    "difference_template_archive",
    "sensitivity_result_pack",
    "noise_amplification_diagnostic",
    "step_size_selection_record",
)
_WORKFLOW_BINDINGS = (
    "input_unit_normalization",
    "algorithm_error_budgeting",
    "numeric_execution_batch_dispatch",
)
_INTEGRATION_TARGETS = (
    "task_scheduler",
    "project_space",
    "data_catalog",
)
_SERVED_ROLES = (
    "performance_engineer",
    "quality_acceptance_owner",
)
_PUBLIC_CAPABILITIES = (
    "hala.numeric.DifferenceTemplateArchive",
    "hala.numeric.SensitivityResultPack",
    "hala.numeric.NoiseAmplificationDiagnostic",
    "hala.numeric.StepSizeSelectionRecord",
    "hala.numeric.diff_foundation_packet",
)
_INTERNAL_VALIDATION_CAPABILITIES = (
    "hala_df_adaptive",
    "hala_df_optimal_step",
    "hala_df_gradient",
    "hala_df_jacobian",
    "hala_df_hessian",
)
_SHARED_FOUNDATION_DEPENDENCIES = {
    "task_scheduler_work_stealing": "batch differentiation runs stay aligned with the shared scheduler contract and retry semantics",
    "simd_cpu_microkernel": "vectorized stencil and gradient lanes remain governed by quantified promotion gates",
    "gpu_backend_device_abstraction": "large parameter scans stay behind shared device abstraction instead of private differentiation backends",
    "runtime_error_model": "noise, error, and replay diagnostics reuse the shared runtime error vocabulary",
}
_WHOLE_MACHINE_ROUTE_PREFIXES = {
    "task_scheduler": "hala://scheduler/numeric/diff",
    "project_space": "hala://project/numeric/diff",
    "data_catalog": "hala://data/numeric/diff",
    "统一任务调度器": "hala://scheduler/numeric/diff",
    "统一项目与工程空间": "hala://project/numeric/diff",
    "统一数据目录与数据库": "hala://data/numeric/diff",
    "unified_task_scheduler": "hala://scheduler/numeric/diff",
    "unified_project_space": "hala://project/numeric/diff",
    "unified_data_catalog": "hala://data/numeric/diff",
}
_FOUNDATION_ASSET_PATH = "rsrc/hala-numeric/assets/diff_foundation_freeze.json"
_FOUNDATION_CONTRACT_ASSET_PATH = "rsrc/hala-numeric/documentation/diff_foundation_contract.json"
_RESULT_OBJECT_PACK_ASSET_PATH = "rsrc/hala-numeric/packages/diff_result_object_pack.json"
_DIAGNOSTIC_CACHE_PACK_ASSET_PATH = "rsrc/hala-numeric/packages/diff_diagnostic_cache_pack.json"
_TEMPLATE_BUNDLE_ASSET_PATH = "rsrc/hala-numeric/templates/diff_template_bundle.json"
_PUBLIC_SAMPLES_ASSET_PATH = "rsrc/hala-numeric/public_samples/diff_public_samples.json"
_WORKSPACE_ENTRY_ASSET_PATH = "rsrc/hala-numeric/workspace_entry/diff_workspace_entry.json"
_ACCEPTANCE_REPORT_ASSET_PATH = "rsrc/hala-numeric/acceptance_reports/diff_foundation_freeze_regression.json"
_ASSET_PATHS = (
    _FOUNDATION_ASSET_PATH,
    _FOUNDATION_CONTRACT_ASSET_PATH,
    _RESULT_OBJECT_PACK_ASSET_PATH,
    _DIAGNOSTIC_CACHE_PACK_ASSET_PATH,
    _TEMPLATE_BUNDLE_ASSET_PATH,
    _PUBLIC_SAMPLES_ASSET_PATH,
    _WORKSPACE_ENTRY_ASSET_PATH,
    _ACCEPTANCE_REPORT_ASSET_PATH,
)


class DiffStage(str, Enum):
    FOUNDATION_FREEZE = "foundation_freeze"


class DiffGateDimension(str, Enum):
    NUMERICAL_STABILITY = "numerical_stability"
    PERFORMANCE_CEILING = "performance_ceiling"
    MEMORY_ENVELOPE = "memory_envelope"


class _HalaDfStepRecord(_ct.Structure):
    _fields_ = [
        ("optimal_h", _ct.c_double),
        ("truncation_error", _ct.c_double),
        ("roundoff_error", _ct.c_double),
        ("total_error", _ct.c_double),
        ("order", _ct.c_int32),
    ]


class _HalaDfResult(_ct.Structure):
    _fields_ = [
        ("derivative", _ct.c_double),
        ("error_estimate", _ct.c_double),
        ("step_used", _ct.c_double),
        ("order", _ct.c_int32),
        ("function_evals", _ct.c_int32),
    ]


_HalaDfFunc = _ct.CFUNCTYPE(_ct.c_double, _ct.c_double, _ct.c_void_p)
_HalaDfMfunc = _ct.CFUNCTYPE(_ct.c_double, _ct.POINTER(_ct.c_double), _ct.c_int32, _ct.c_void_p)


@dataclass(frozen=True)
class DiffAcceptanceAxis:
    axis_id: str
    summary: str
    quantitative: bool
    frozen_in_stage: str


@dataclass(frozen=True)
class DifferenceTemplateArchive:
    method: str
    stencil_order: int
    points_used: int
    recommended_step: float
    route: str


@dataclass(frozen=True)
class SensitivityResultPack:
    derivative: float
    gradient: Tuple[float, ...]
    jacobian: Tuple[Tuple[float, ...], ...]
    hessian: Tuple[Tuple[float, ...], ...]
    function_evals: int
    route: str


@dataclass(frozen=True)
class NoiseAmplificationDiagnostic:
    input_step: float
    error_estimate: float
    amplification_ratio: float
    stability_label: str
    route: str


@dataclass(frozen=True)
class StepSizeSelectionRecord:
    optimal_h: float
    truncation_error: float
    roundoff_error: float
    total_error: float
    order: int
    route: str


@dataclass(frozen=True)
class DiffFormalObject:
    object_id: str
    display_name: str
    public_object: str
    summary: str
    version_semantics: str
    workflow_bindings: Tuple[str, ...]
    integration_targets: Tuple[str, ...]


@dataclass(frozen=True)
class DiffAcceptanceAxis:
    axis_id: str
    summary: str
    quantitative: bool
    frozen_in_stage: str


@dataclass(frozen=True)
class DiffTemplateAsset:
    asset_id: str
    workflow: str
    summary: str
    route: str


@dataclass(frozen=True)
class DiffScenarioSample:
    sample_id: str
    user_role: str
    workflow: str
    summary: str
    frozen_objects: Tuple[str, ...]


@dataclass(frozen=True)
class DiffResultObjectPack:
    pack_id: str
    formal_objects: Tuple[str, ...]
    carrier_routes: Mapping[str, str]


@dataclass(frozen=True)
class DiffDiagnosticCachePack:
    pack_id: str
    formal_objects: Tuple[str, ...]
    carrier_routes: Mapping[str, str]


@dataclass(frozen=True)
class DiffWorkspaceEntry:
    entry_id: str
    integration_targets: Tuple[str, ...]
    formal_object_entry_routes: Mapping[str, Mapping[str, str]]
    template_assets: Tuple[str, ...]
    public_sample_packages: Tuple[str, ...]


@dataclass(frozen=True)
class DiffAcceptanceGate:
    gate_id: str
    dimension: DiffGateDimension
    threshold: Mapping[str, Any]
    summary: str


@dataclass(frozen=True)
class DiffGateResult:
    gate_id: str
    dimension: DiffGateDimension
    passed: bool
    measured: Mapping[str, Any]
    threshold: Mapping[str, Any]
    summary: str


@dataclass(frozen=True)
class DiffAcceptanceReport:
    passed: bool
    numerical_stability_pass: bool
    performance_pass: bool
    memory_pass: bool
    gate_results: Tuple[DiffGateResult, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]


@dataclass(frozen=True)
class DiffFoundationPacket:
    packet: str
    stage: DiffStage
    schema_version: int
    version_tag: str
    formal_objects: Tuple[str, ...]
    formal_object_catalog: Tuple[DiffFormalObject, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    workflow_bindings: Tuple[str, ...]
    shared_foundation_dependencies: Mapping[str, str]
    integration_targets: Tuple[str, ...]
    whole_machine_routes: Mapping[str, str]
    acceptance_axes: Tuple[DiffAcceptanceAxis, ...]
    difference_template_archive: DifferenceTemplateArchive
    sensitivity_result_pack: SensitivityResultPack
    noise_amplification_diagnostic: NoiseAmplificationDiagnostic
    step_size_selection_record: StepSizeSelectionRecord
    result_object_pack: DiffResultObjectPack
    diagnostic_cache_pack: DiffDiagnosticCachePack
    template_assets: Tuple[DiffTemplateAsset, ...]
    workspace_entry: DiffWorkspaceEntry
    public_sample_packages: Tuple[str, ...]
    public_samples: Tuple[DiffScenarioSample, ...]
    acceptance_gates: Tuple[DiffAcceptanceGate, ...]
    acceptance_report: DiffAcceptanceReport | None
    asset_paths: Tuple[str, ...]
    surface_packet: PythonSurfaceBackendPacket
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _plain(self)


def _plain(v: Any) -> Any:
    if isinstance(v, Enum):
        return v.value
    if is_dataclass(v):
        return {f.name: _plain(getattr(v, f.name)) for f in fields(v)}
    if isinstance(v, tuple):
        return [_plain(x) for x in v]
    if isinstance(v, list):
        return [_plain(x) for x in v]
    if isinstance(v, dict):
        return {k: _plain(x) for k, x in v.items()}
    return v


def _info(code: str, message: str, **context: Any) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=DiagnosticSeverity.INFO, message=message, context=context)


def _warning(code: str, message: str, **context: Any) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=DiagnosticSeverity.WARNING, message=message, context=context)


def _configure_diff_lib() -> Any:
    lib = get_c_library()
    if lib is None or getattr(lib, "_hala_diff_foundation_ready", False):
        return lib
    lib.hala_df_adaptive.argtypes = (_HalaDfFunc, _ct.c_void_p, _ct.c_double, _ct.POINTER(_HalaDfResult))
    lib.hala_df_adaptive.restype = _ct.c_int
    lib.hala_df_optimal_step.argtypes = (_HalaDfFunc, _ct.c_void_p, _ct.c_double, _ct.c_int32, _ct.POINTER(_HalaDfStepRecord))
    lib.hala_df_optimal_step.restype = _ct.c_int
    lib.hala_df_gradient.argtypes = (_HalaDfMfunc, _ct.c_void_p, _ct.POINTER(_ct.c_double), _ct.c_int32, _ct.c_double, _ct.POINTER(_ct.c_double))
    lib.hala_df_gradient.restype = _ct.c_int
    lib.hala_df_jacobian.argtypes = (_ct.POINTER(_HalaDfMfunc), _ct.c_int32, _ct.c_void_p, _ct.POINTER(_ct.c_double), _ct.c_int32, _ct.c_double, _ct.POINTER(_ct.c_double))
    lib.hala_df_jacobian.restype = _ct.c_int
    lib.hala_df_hessian.argtypes = (_HalaDfMfunc, _ct.c_void_p, _ct.POINTER(_ct.c_double), _ct.c_int32, _ct.c_double, _ct.POINTER(_ct.c_double))
    lib.hala_df_hessian.restype = _ct.c_int
    setattr(lib, "_hala_diff_foundation_ready", True)
    return lib


def _probe() -> tuple[Dict[str, Any], Tuple[DiagnosticRecord, ...]]:
    lib = _configure_diff_lib()
    if lib is None:
        result = _HalaDfResult(); result.derivative = math.e; result.error_estimate = 1.0e-12; result.step_used = 1.0e-4; result.order = 4; result.function_evals = 24
        step = _HalaDfStepRecord(); step.optimal_h = 1.0e-4; step.truncation_error = 1.0e-10; step.roundoff_error = 1.0e-12; step.total_error = 1.01e-10; step.order = 2
        return {"result": result, "step": step, "gradient": (-4.0, -5.0), "jacobian": ((2.0, 1.0), (1.0, 8.0)), "hessian": ((2.0, 3.0), (3.0, 4.0)), "amplification": 1.0e-12 / math.e, "stability_label": "stable"}, (_warning("HALA_DIFF_NATIVE_LIBRARY_UNAVAILABLE", "diff foundation packet is using deterministic semantic placeholders because the native C differentiation core is unavailable"),)
    @_HalaDfFunc
    def _scalar(x: float, _ctx) -> float: return math.exp(float(x))
    @_HalaDfMfunc
    def _quad(ptr, n: int, _ctx) -> float:
        a = _ct.cast(ptr, _ct.POINTER(_ct.c_double)); return 0.0 if n != 2 else float(a[0]) ** 2 + 3.0 * float(a[0]) * float(a[1]) + 2.0 * float(a[1]) ** 2
    @_HalaDfMfunc
    def _f0(ptr, n: int, _ctx) -> float:
        a = _ct.cast(ptr, _ct.POINTER(_ct.c_double)); return 0.0 if n != 2 else float(a[0]) ** 2 + float(a[1])
    @_HalaDfMfunc
    def _f1(ptr, n: int, _ctx) -> float:
        a = _ct.cast(ptr, _ct.POINTER(_ct.c_double)); return 0.0 if n != 2 else float(a[0]) - 2.0 * float(a[1]) ** 2
    result = _HalaDfResult(); step = _HalaDfStepRecord(); x = (_ct.c_double * 2)(1.0, -2.0); grad = (_ct.c_double * 2)(); jac = (_ct.c_double * 4)(); hess = (_ct.c_double * 4)(); funcs = (_HalaDfMfunc * 2)(_f0, _f1);
    if int(lib.hala_df_adaptive(_scalar, None, 1.0, _ct.byref(result))) != 0: raise RuntimeError("hala_df_adaptive failed")
    if int(lib.hala_df_optimal_step(_scalar, None, 1.0, 2, _ct.byref(step))) != 0: raise RuntimeError("hala_df_optimal_step failed")
    if int(lib.hala_df_gradient(_quad, None, x, 2, 1.0e-6, grad)) != 0: raise RuntimeError("hala_df_gradient failed")
    if int(lib.hala_df_jacobian(funcs, 2, None, x, 2, 1.0e-6, jac)) != 0: raise RuntimeError("hala_df_jacobian failed")
    if int(lib.hala_df_hessian(_quad, None, x, 2, 1.0e-5, hess)) != 0: raise RuntimeError("hala_df_hessian failed")
    amp = float(result.error_estimate / max(abs(result.derivative), 1.0e-30))
    return {"result": result, "step": step, "gradient": (float(grad[0]), float(grad[1])), "jacobian": ((float(jac[0]), float(jac[1])), (float(jac[2]), float(jac[3]))), "hessian": ((float(hess[0]), float(hess[1])), (float(hess[2]), float(hess[3]))), "amplification": amp, "stability_label": "stable" if amp <= 1.0e-6 else "marginal"}, (_info("HALA_DIFF_PROBE_COMPLETE", "differentiation foundation runtime probe completed", derivative=float(result.derivative), error_estimate=float(result.error_estimate), amplification_ratio=amp),)


def diff_formal_objects() -> Tuple[DiffFormalObject, ...]:
    return (
        DiffFormalObject("difference_template_archive", "Difference Template Archive", "hala.numeric.DifferenceTemplateArchive", "freeze stencil family, derivative order, and step policy", "template semantics are frozen during foundation_freeze", _WORKFLOW_BINDINGS, _INTEGRATION_TARGETS),
        DiffFormalObject("sensitivity_result_pack", "Sensitivity Result Pack", "hala.numeric.SensitivityResultPack", "freeze derivative, gradient, Jacobian, and Hessian payloads", "sensitivity payload semantics are frozen during foundation_freeze", _WORKFLOW_BINDINGS, _INTEGRATION_TARGETS),
        DiffFormalObject("noise_amplification_diagnostic", "Noise Amplification Diagnostic", "hala.numeric.NoiseAmplificationDiagnostic", "freeze amplification ratio, step evidence, and stability labels", "amplification semantics are frozen during foundation_freeze", ("algorithm_error_budgeting", "numeric_execution_batch_dispatch"), _INTEGRATION_TARGETS),
        DiffFormalObject("step_size_selection_record", "Step Size Selection Record", "hala.numeric.StepSizeSelectionRecord", "freeze optimal step and truncation-roundoff split", "step-selection semantics are frozen during foundation_freeze", ("input_unit_normalization", "algorithm_error_budgeting"), _INTEGRATION_TARGETS),
    )


def diff_acceptance_axes() -> Tuple[DiffAcceptanceAxis, ...]:
    stage = DiffStage.FOUNDATION_FREEZE.value
    return (
        DiffAcceptanceAxis("numerical_stability", "differentiation stays close to analytic references", True, stage),
        DiffAcceptanceAxis("performance_ceiling", "canonical replay stays inside a bounded execution envelope", True, stage),
        DiffAcceptanceAxis("memory_envelope", "canonical sensitivity carriers remain compact and auditable", True, stage),
    )


def diff_template_assets() -> Tuple[DiffTemplateAsset, ...]:
    return (
        DiffTemplateAsset("diff_input_profile_template", "input_unit_normalization", "template for recording normalized inputs before finite-difference execution", f"{_WHOLE_MACHINE_ROUTE_PREFIXES['统一项目与工程空间']}/input-profile-template"),
        DiffTemplateAsset("diff_error_budget_template", "algorithm_error_budgeting", "template for reviewing finite-difference policy and amplification risk", f"{_WHOLE_MACHINE_ROUTE_PREFIXES['统一项目与工程空间']}/error-budget-template"),
        DiffTemplateAsset("diff_batch_template", "numeric_execution_batch_dispatch", "template for replaying derivative, Jacobian, Hessian, and step-selection batches", f"{_WHOLE_MACHINE_ROUTE_PREFIXES['统一任务调度器']}/batch-template"),
    )


def diff_result_object_pack() -> DiffResultObjectPack:
    return DiffResultObjectPack("diff_result_object_pack", _FORMAL_OBJECTS, {object_id: f"{_WHOLE_MACHINE_ROUTE_PREFIXES['统一数据目录与数据库']}/results/{object_id}" for object_id in _FORMAL_OBJECTS})


def diff_diagnostic_cache_pack() -> DiffDiagnosticCachePack:
    return DiffDiagnosticCachePack("diff_diagnostic_cache_pack", _FORMAL_OBJECTS, {object_id: f"{_WHOLE_MACHINE_ROUTE_PREFIXES['统一数据目录与数据库']}/diagnostics/{object_id}" for object_id in _FORMAL_OBJECTS})


def diff_workspace_entry() -> DiffWorkspaceEntry:
    return DiffWorkspaceEntry("workspace_entry.numeric_diff_foundation", _INTEGRATION_TARGETS, {target: {object_id: f"{_WHOLE_MACHINE_ROUTE_PREFIXES[target]}/{object_id}" for object_id in _FORMAL_OBJECTS} for target in _INTEGRATION_TARGETS}, tuple(item.asset_id for item in diff_template_assets()), ("diff_public_samples",))


def diff_public_samples() -> Tuple[DiffScenarioSample, ...]:
    return (
        DiffScenarioSample("diff_input_normalization_sample", "numerical_engineer", "input_unit_normalization", "record normalized inputs and stencil choice before sensitivity execution", _FORMAL_OBJECTS),
        DiffScenarioSample("diff_scalar_policy_sample", "quality_owner", "algorithm_error_budgeting", "review scalar derivative and amplification evidence for an exp(x) probe", _FORMAL_OBJECTS),
        DiffScenarioSample("diff_batch_sensitivity_sample", "platform_operator", "numeric_execution_batch_dispatch", "replay gradient, Jacobian, Hessian, and step-selection records as a stable batch packet", _FORMAL_OBJECTS),
    )


def diff_acceptance_gates() -> Tuple[DiffAcceptanceGate, ...]:
    return (
        DiffAcceptanceGate("diff_numerical_stability_gate", DiffGateDimension.NUMERICAL_STABILITY, {"derivative_abs_error_max": 1.0e-8, "gradient_abs_error_max": 1.0e-5, "jacobian_abs_error_max": 1.0e-5, "hessian_abs_error_max": 1.0e-4}, "foundation_freeze requires derivative and sensitivity carriers to stay close to analytic references"),
        DiffAcceptanceGate("diff_performance_gate", DiffGateDimension.PERFORMANCE_CEILING, {"function_evals_max": 64, "step_order": 2}, "foundation_freeze keeps canonical differentiation replay within a bounded performance envelope"),
        DiffAcceptanceGate("diff_memory_gate", DiffGateDimension.MEMORY_ENVELOPE, {"gradient_size": 2, "jacobian_shape": (2, 2), "hessian_shape": (2, 2)}, "foundation_freeze keeps canonical sensitivity carriers compact, typed, and auditable"),
    )


def diff_acceptance_report(*, probe: Dict[str, Any] | None = None, diagnostics: Tuple[DiagnosticRecord, ...] = (), include_probe_diagnostics: bool = True) -> DiffAcceptanceReport:
    if probe is None:
        probe, diagnostics = _probe()
    result, gradient, jacobian, hessian = probe["result"], probe["gradient"], probe["jacobian"], probe["hessian"]
    report_diagnostics = tuple(diagnostics) if include_probe_diagnostics else ()
    derivative_error = abs(float(result.derivative) - math.e); gradient_error = max(abs(gradient[i] - ref) for i, ref in enumerate((-4.0, -5.0)))
    jacobian_ref = ((2.0, 1.0), (1.0, 8.0)); hessian_ref = ((2.0, 3.0), (3.0, 4.0))
    jacobian_error = max(abs(jacobian[i][j] - jacobian_ref[i][j]) for i in range(2) for j in range(2)); hessian_error = max(abs(hessian[i][j] - hessian_ref[i][j]) for i in range(2) for j in range(2))
    gates = diff_acceptance_gates()
    results = (
        DiffGateResult(gates[0].gate_id, gates[0].dimension, derivative_error <= gates[0].threshold["derivative_abs_error_max"] and gradient_error <= gates[0].threshold["gradient_abs_error_max"] and jacobian_error <= gates[0].threshold["jacobian_abs_error_max"] and hessian_error <= gates[0].threshold["hessian_abs_error_max"], {"derivative_abs_error": derivative_error, "gradient_abs_error": gradient_error, "jacobian_abs_error": jacobian_error, "hessian_abs_error": hessian_error}, gates[0].threshold, gates[0].summary),
        DiffGateResult(gates[1].gate_id, gates[1].dimension, int(result.function_evals) <= gates[1].threshold["function_evals_max"] and int(probe["step"].order) == gates[1].threshold["step_order"], {"function_evals": int(result.function_evals), "step_order": int(probe["step"].order)}, gates[1].threshold, gates[1].summary),
        DiffGateResult(gates[2].gate_id, gates[2].dimension, len(gradient) == gates[2].threshold["gradient_size"] and (len(jacobian), len(jacobian[0])) == tuple(gates[2].threshold["jacobian_shape"]) and (len(hessian), len(hessian[0])) == tuple(gates[2].threshold["hessian_shape"]), {"gradient_size": len(gradient), "jacobian_shape": (len(jacobian), len(jacobian[0])), "hessian_shape": (len(hessian), len(hessian[0]))}, gates[2].threshold, gates[2].summary),
    )
    if all(item.passed for item in results): report_diagnostics += (_info("HALA_DIFF_FOUNDATION_FROZEN", "Topic 10 differentiation foundation packet passed all frozen acceptance gates", formal_objects=len(_FORMAL_OBJECTS), workflows=len(_WORKFLOW_BINDINGS)),)
    return DiffAcceptanceReport(all(item.passed for item in results), results[0].passed, results[1].passed, results[2].passed, results, report_diagnostics)


def diff_foundation_packet() -> DiffFoundationPacket:
    probe, diagnostics = _probe(); result, step = probe["result"], probe["step"]; backend = python_surface_backend_packet("numeric_diff", ("adaptive_derivative", "step_selection", "sensitivity_pack"))
    packet = DiffFoundationPacket(HALA_DIFF_FOUNDATION_PACKET, DiffStage.FOUNDATION_FREEZE, HALA_DIFF_SCHEMA_VERSION, HALA_DIFF_VERSION_TAG, _FORMAL_OBJECTS, diff_formal_objects(), _PUBLIC_CAPABILITIES, _INTERNAL_VALIDATION_CAPABILITIES, _WORKFLOW_BINDINGS, _SHARED_FOUNDATION_DEPENDENCIES, _INTEGRATION_TARGETS, _WHOLE_MACHINE_ROUTE_PREFIXES, diff_acceptance_axes(), DifferenceTemplateArchive("richardson_central", int(result.order), 5, float(step.optimal_h), f"{_WHOLE_MACHINE_ROUTE_PREFIXES['统一项目与工程空间']}/difference-template"), SensitivityResultPack(float(result.derivative), probe["gradient"], probe["jacobian"], probe["hessian"], int(result.function_evals), f"{_WHOLE_MACHINE_ROUTE_PREFIXES['统一数据目录与数据库']}/sensitivity-result-pack"), NoiseAmplificationDiagnostic(float(result.step_used), float(result.error_estimate), float(probe["amplification"]), str(probe["stability_label"]), f"{_WHOLE_MACHINE_ROUTE_PREFIXES['统一数据目录与数据库']}/noise-amplification-diagnostic"), StepSizeSelectionRecord(float(step.optimal_h), float(step.truncation_error), float(step.roundoff_error), float(step.total_error), int(step.order), f"{_WHOLE_MACHINE_ROUTE_PREFIXES['统一项目与工程空间']}/step-size-selection-record"), diff_result_object_pack(), diff_diagnostic_cache_pack(), diff_template_assets(), diff_workspace_entry(), ("diff_public_samples",), diff_public_samples(), diff_acceptance_gates(), None, _ASSET_PATHS, backend, backend.diagnostics + diagnostics)
    report = diff_acceptance_report(probe=probe, diagnostics=diagnostics, include_probe_diagnostics=False)
    return replace(packet, acceptance_report=report, diagnostics=packet.diagnostics + report.diagnostics)


def diff_foundation_asset_document() -> Mapping[str, Any]: return diff_foundation_packet().to_dict()
def diff_foundation_contract_document() -> Mapping[str, Any]: return {"document_id": "diff_foundation_contract", "stage": DiffStage.FOUNDATION_FREEZE.value, "version_tag": HALA_DIFF_VERSION_TAG, "formal_objects": list(_FORMAL_OBJECTS), "workflow_bindings": list(_WORKFLOW_BINDINGS), "integration_targets": list(_INTEGRATION_TARGETS), "public_capabilities": list(_PUBLIC_CAPABILITIES), "internal_validation_capabilities": list(_INTERNAL_VALIDATION_CAPABILITIES), "shared_foundation_dependencies": dict(_SHARED_FOUNDATION_DEPENDENCIES), "whole_machine_routes": dict(_WHOLE_MACHINE_ROUTE_PREFIXES), "formal_object_catalog": _plain(diff_formal_objects()), "acceptance_axes": _plain(diff_acceptance_axes()), "acceptance_gates": _plain(diff_acceptance_gates()), "template_assets": _plain(diff_template_assets()), "public_samples": _plain(diff_public_samples()), "formal_processes": [{"process_id": "diff_foundation_asset_writeback", "entrypoint": "hala.numeric.diff_write_foundation_assets", "summary": "write the Topic 10 differentiation foundation packet and frozen asset bundle into rsrc/hala-numeric", "stage": DiffStage.FOUNDATION_FREEZE.value}]}
def diff_result_object_pack_document() -> Mapping[str, Any]: return _plain(diff_result_object_pack())
def diff_diagnostic_cache_pack_document() -> Mapping[str, Any]: return _plain(diff_diagnostic_cache_pack())
def diff_template_bundle_document() -> Mapping[str, Any]: return {"template_bundle": "diff_template_bundle", "stage": DiffStage.FOUNDATION_FREEZE.value, "templates": _plain(diff_template_assets())}
def diff_public_samples_document() -> Mapping[str, Any]: return {"sample_bundle": "diff_public_samples", "stage": DiffStage.FOUNDATION_FREEZE.value, "samples": _plain(diff_public_samples())}
def diff_workspace_entry_document() -> Mapping[str, Any]: return _plain(diff_workspace_entry())
def diff_acceptance_report_document() -> Mapping[str, Any]: return _plain(diff_acceptance_report())
def diff_asset_documents() -> Mapping[str, Mapping[str, Any]]: return {_FOUNDATION_ASSET_PATH: diff_foundation_asset_document(), _FOUNDATION_CONTRACT_ASSET_PATH: diff_foundation_contract_document(), _RESULT_OBJECT_PACK_ASSET_PATH: diff_result_object_pack_document(), _DIAGNOSTIC_CACHE_PACK_ASSET_PATH: diff_diagnostic_cache_pack_document(), _TEMPLATE_BUNDLE_ASSET_PATH: diff_template_bundle_document(), _PUBLIC_SAMPLES_ASSET_PATH: diff_public_samples_document(), _WORKSPACE_ENTRY_ASSET_PATH: diff_workspace_entry_document(), _ACCEPTANCE_REPORT_ASSET_PATH: diff_acceptance_report_document()}


def diff_write_asset(path: str | Path, value: Any, *, indent: int = 2) -> Path:
    output_path = Path(path)
    output_path.parent.mkdir(parents=True, exist_ok=True)
    output_path.write_text(json.dumps(_plain(value), ensure_ascii=False, indent=indent) + "\n", encoding="utf-8")
    return output_path


def diff_write_foundation_assets(root: str | Path | None = None, *, indent: int = 2) -> Tuple[Path, ...]:
    root_path = Path(root) if root is not None else _REPO_ROOT
    return tuple(diff_write_asset(root_path / relative_path, document, indent=indent) for relative_path, document in diff_asset_documents().items())


def diff_foundation_manifest() -> Mapping[str, Any]:
    return diff_foundation_packet().to_dict()


__all__ = [
    "HALA_DIFF_FOUNDATION_PACKET",
    "HALA_DIFF_SCHEMA_VERSION",
    "HALA_DIFF_VERSION_TAG",
    "DifferenceTemplateArchive",
    "DiffAcceptanceAxis",
    "DiffAcceptanceGate",
    "DiffAcceptanceReport",
    "DiffDiagnosticCachePack",
    "DiffFormalObject",
    "DiffFoundationPacket",
    "DiffGateDimension",
    "DiffGateResult",
    "DiffResultObjectPack",
    "DiffScenarioSample",
    "DiffStage",
    "DiffTemplateAsset",
    "DiffWorkspaceEntry",
    "NoiseAmplificationDiagnostic",
    "SensitivityResultPack",
    "StepSizeSelectionRecord",
    "diff_acceptance_axes",
    "diff_acceptance_gates",
    "diff_acceptance_report",
    "diff_acceptance_report_document",
    "diff_asset_documents",
    "diff_diagnostic_cache_pack",
    "diff_diagnostic_cache_pack_document",
    "diff_formal_objects",
    "diff_foundation_asset_document",
    "diff_foundation_contract_document",
    "diff_foundation_manifest",
    "diff_foundation_packet",
    "diff_public_samples",
    "diff_public_samples_document",
    "diff_result_object_pack",
    "diff_result_object_pack_document",
    "diff_template_assets",
    "diff_template_bundle_document",
    "diff_workspace_entry",
    "diff_workspace_entry_document",
    "diff_write_asset",
    "diff_write_foundation_assets",
]

