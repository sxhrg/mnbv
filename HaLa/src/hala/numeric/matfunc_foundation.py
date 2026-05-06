"""Formal matrix-function and operator-calculus foundation assets."""

from __future__ import annotations

import json
import math
from dataclasses import dataclass, fields, is_dataclass, replace
from enum import Enum
from pathlib import Path
from typing import Any, Dict, Mapping, Tuple

import numpy as np

from hala._paths import hala_project_root
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity

from ._surface import PythonSurfaceBackendPacket, python_surface_backend_packet

HALA_MATFUNC_FOUNDATION_PACKET = "P1-MATFUNC-FOUNDATION-001"
HALA_MATFUNC_SCHEMA_VERSION = 1
HALA_MATFUNC_VERSION_TAG = "hala.numeric.matfunc.foundation.v1"

_REPO_ROOT = hala_project_root(__file__)
_FORMAL_OBJECTS = (
    "matrix_function_request_record",
    "spectral_decomposition_cache",
    "operator_approximation_log",
    "error_evidence_packet",
)
_WORKFLOW_BINDINGS = (
    "performance_diagnosis_hardware_tuning",
    "report_output_teaching_template",
    "benchmark_regression_long_term_evolution",
)
_INTEGRATION_TARGETS = (
    "unified_log_diagnostic_center",
    "unified_help_template_system",
    "unified_release_offline_distribution",
)
_WHOLE_MACHINE_ROUTE_PREFIXES = {
    "unified_log_diagnostic_center": "hala://diagnostic/numeric/matfunc",
    "unified_help_template_system": "hala://help/numeric/matfunc",
    "unified_release_offline_distribution": "hala://release/numeric/matfunc",
}
_SHARED_FOUNDATION_DEPENDENCIES = {
    "runtime_error_model": "reuse the shared runtime error model so matrix-function diagnostics do not fork a second exception vocabulary",
    "tensor_container_surface": "freeze replay and evidence payloads against the shared dense container surface instead of topic-local wrappers",
    "dense_linalg_foundation": "reuse dense-linalg decomposition, norm, and conditioning semantics for matrix-function interpretation",
    "object_pool": "reuse pooled buffers for replay snapshots and benchmark references instead of topic-local caches",
}
_PUBLIC_CAPABILITIES = (
    "hala.numeric.expm",
    "hala.numeric.powm",
    "hala.numeric.logm",
    "hala.numeric.sinm",
    "hala.numeric.cosm",
    "hala.numeric.sqrtm",
    "hala.linalg.MatrixFunctionResult",
    "hala.numeric.matfunc_foundation_packet",
)
_INTERNAL_VALIDATION_CAPABILITIES = (
    "hala_expm",
    "hala_logm",
    "hala_sqrtm",
    "hala_powm",
    "hala_matfunc",
)
_FOUNDATION_ASSET_PATH = "rsrc/hala-numeric/assets/matfunc_foundation_freeze.json"
_PROJECT_ENGINEERING_ASSET_PATH = "rsrc/hala-numeric/packages/matfunc_project_engineering_package.json"
_REPORT_ARCHIVE_ASSET_PATH = "rsrc/hala-numeric/reports/matfunc_report_archive.json"
_PARAMETER_SCAN_ASSET_PATH = "rsrc/hala-numeric/scans/matfunc_parameter_scan_snapshot.json"
_BENCHMARK_REFERENCE_ASSET_PATH = "rsrc/hala-numeric/packages/matfunc_benchmark_reference_pack.json"
_HELP_TEMPLATE_ASSET_PATH = "rsrc/hala-numeric/templates/matfunc_help_template_bundle.json"
_FOUNDATION_CONTRACT_ASSET_PATH = "rsrc/hala-numeric/documentation/matfunc_foundation_contract.json"
_PUBLIC_SAMPLES_ASSET_PATH = "rsrc/hala-numeric/public_samples/matfunc_public_samples.json"
_WORKSPACE_ENTRY_ASSET_PATH = "rsrc/hala-numeric/workspace_entry/matfunc_workspace_entry.json"
_ACCEPTANCE_REPORT_ASSET_PATH = "rsrc/hala-numeric/acceptance_reports/matfunc_foundation_freeze_regression.json"
_ASSET_PATHS = (
    _FOUNDATION_ASSET_PATH,
    _PROJECT_ENGINEERING_ASSET_PATH,
    _REPORT_ARCHIVE_ASSET_PATH,
    _PARAMETER_SCAN_ASSET_PATH,
    _BENCHMARK_REFERENCE_ASSET_PATH,
    _HELP_TEMPLATE_ASSET_PATH,
    _FOUNDATION_CONTRACT_ASSET_PATH,
    _PUBLIC_SAMPLES_ASSET_PATH,
    _WORKSPACE_ENTRY_ASSET_PATH,
    _ACCEPTANCE_REPORT_ASSET_PATH,
)


class MatfuncStage(str, Enum):
    FOUNDATION_FREEZE = "foundation_freeze"


class MatfuncGateDimension(str, Enum):
    DOCUMENTATION_USABILITY = "documentation_usability"
    INTEGRATION_READINESS = "integration_readiness"
    VERSION_MAINTAINABILITY = "version_maintainability"


@dataclass(frozen=True)
class MatfuncAcceptanceAxis: axis_id: str; summary: str; quantitative: bool; frozen_in_stage: str


@dataclass(frozen=True)
class MatrixFunctionRequestRecord: function_id: str; matrix_shape: Tuple[int, int]; scalar_parameter: float; flags: Tuple[str, ...]; route: str


@dataclass(frozen=True)
class SpectralDecompositionCache: matrix_order: int; eigenvalues: Tuple[float, ...]; spectral_radius: float; schur_diagonal: Tuple[float, ...]; condition_number_estimate: float; route: str


@dataclass(frozen=True)
class OperatorApproximationLog: algorithm: str; reference_function: str; scaling_squarings: int; pade_order: int; input_norm_inf: float; output_norm_inf: float; route: str


@dataclass(frozen=True)
class ErrorEvidencePacket: expm_residual: float; logm_residual: float; sqrtm_residual: float; trace_consistency_error: float; route: str


@dataclass(frozen=True)
class MatfuncFormalObject: object_id: str; display_name: str; public_object: str; summary: str; version_semantics: str; workflow_bindings: Tuple[str, ...]; integration_targets: Tuple[str, ...]


@dataclass(frozen=True)
class MatfuncTemplateAsset: asset_id: str; workflow: str; summary: str; route: str


@dataclass(frozen=True)
class MatfuncScenarioSample: sample_id: str; user_role: str; workflow: str; summary: str; frozen_objects: Tuple[str, ...]


@dataclass(frozen=True)
class MatfuncProjectEngineeringPackage: package_id: str; formal_objects: Tuple[str, ...]; workflow_bindings: Tuple[str, ...]


@dataclass(frozen=True)
class MatfuncReportArchive: archive_id: str; acceptance_axes: Tuple[str, ...]; route: str


@dataclass(frozen=True)
class MatfuncParameterScanSnapshot: snapshot_id: str; function_ids: Tuple[str, ...]; operator_norms: Tuple[float, ...]; residuals: Tuple[float, ...]; route: str


@dataclass(frozen=True)
class MatfuncBenchmarkReferencePack: pack_id: str; case_ids: Tuple[str, ...]; max_residual: float; route: str


@dataclass(frozen=True)
class MatfuncHelpTemplateBundle: bundle_id: str; template_assets: Tuple[str, ...]; route: str


@dataclass(frozen=True)
class MatfuncWorkspaceEntry: entry_id: str; integration_targets: Tuple[str, ...]; formal_object_entry_routes: Mapping[str, Mapping[str, str]]; template_assets: Tuple[str, ...]; public_sample_packages: Tuple[str, ...]


@dataclass(frozen=True)
class MatfuncAcceptanceGate: gate_id: str; dimension: MatfuncGateDimension; threshold: Mapping[str, Any]; summary: str


@dataclass(frozen=True)
class MatfuncGateResult: gate_id: str; dimension: MatfuncGateDimension; passed: bool; measured: Mapping[str, Any]; threshold: Mapping[str, Any]; summary: str


@dataclass(frozen=True)
class MatfuncAcceptanceReport: passed: bool; documentation_pass: bool; integration_pass: bool; maintainability_pass: bool; gate_results: Tuple[MatfuncGateResult, ...]; diagnostics: Tuple[DiagnosticRecord, ...]


@dataclass(frozen=True)
class MatfuncFoundationPacket:
    packet: str; stage: MatfuncStage; schema_version: int; version_tag: str; formal_objects: Tuple[str, ...]; formal_object_catalog: Tuple[MatfuncFormalObject, ...]; public_capabilities: Tuple[str, ...]; internal_validation_capabilities: Tuple[str, ...]; workflow_bindings: Tuple[str, ...]; shared_foundation_dependencies: Mapping[str, str]; integration_targets: Tuple[str, ...]; whole_machine_routes: Mapping[str, str]; acceptance_axes: Tuple[MatfuncAcceptanceAxis, ...]; matrix_function_request_record: MatrixFunctionRequestRecord; spectral_decomposition_cache: SpectralDecompositionCache; operator_approximation_log: OperatorApproximationLog; error_evidence_packet: ErrorEvidencePacket; project_engineering_package: MatfuncProjectEngineeringPackage; report_archive: MatfuncReportArchive; parameter_scan_snapshot: MatfuncParameterScanSnapshot; benchmark_reference_pack: MatfuncBenchmarkReferencePack; template_assets: Tuple[MatfuncTemplateAsset, ...]; help_template_bundle: MatfuncHelpTemplateBundle; workspace_entry: MatfuncWorkspaceEntry; public_sample_packages: Tuple[str, ...]; public_samples: Tuple[MatfuncScenarioSample, ...]; acceptance_gates: Tuple[MatfuncAcceptanceGate, ...]; acceptance_report: MatfuncAcceptanceReport | None; asset_paths: Tuple[str, ...]; surface_packet: PythonSurfaceBackendPacket; diagnostics: Tuple[DiagnosticRecord, ...]


def _plain(value: Any) -> Any:
    if isinstance(value, Enum): return value.value
    if hasattr(value, "to_dict"): return value.to_dict()
    if is_dataclass(value): return {field.name: _plain(getattr(value, field.name)) for field in fields(value)}
    if isinstance(value, tuple): return [_plain(item) for item in value]
    if isinstance(value, list): return [_plain(item) for item in value]
    if isinstance(value, dict): return {key: _plain(item) for key, item in value.items()}
    return value


def _to_dict(value: Any) -> Dict[str, Any]:
    return {field.name: _plain(getattr(value, field.name)) for field in fields(value)}


for _cls in (MatfuncAcceptanceAxis, MatrixFunctionRequestRecord, SpectralDecompositionCache, OperatorApproximationLog, ErrorEvidencePacket, MatfuncFormalObject, MatfuncTemplateAsset, MatfuncScenarioSample, MatfuncProjectEngineeringPackage, MatfuncReportArchive, MatfuncParameterScanSnapshot, MatfuncBenchmarkReferencePack, MatfuncHelpTemplateBundle, MatfuncWorkspaceEntry, MatfuncAcceptanceGate, MatfuncGateResult, MatfuncAcceptanceReport, MatfuncFoundationPacket):
    _cls.to_dict = _to_dict


def _info(code: str, message: str, **context: Any) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=DiagnosticSeverity.INFO, message=message, context=context)


def _as_numpy_matrix(value: Any) -> np.ndarray:
    array = np.asarray(getattr(value, "data", value))
    if np.iscomplexobj(array): array = np.real_if_close(array, tol=1000)
    return np.asarray(array, dtype=np.float64)


def _probe() -> tuple[Dict[str, Any], Tuple[DiagnosticRecord, ...]]:
    from hala.linalg import expm, logm, sqrtm

    exp_input = np.array([[0.0, -1.0], [1.0, 0.0]], dtype=np.float64)
    log_input = np.diag([1.0, math.e]).astype(np.float64)
    sqrt_input = np.diag([1.0, 4.0]).astype(np.float64)
    exp_output = _as_numpy_matrix(expm(exp_input))
    log_output = _as_numpy_matrix(logm(log_input))
    sqrt_output = _as_numpy_matrix(sqrtm(sqrt_input))
    exact_exp = np.array([[math.cos(1.0), -math.sin(1.0)], [math.sin(1.0), math.cos(1.0)]], dtype=np.float64)
    exact_log = np.diag([0.0, 1.0]).astype(np.float64)
    expm_residual = float(np.linalg.norm(exp_output - exact_exp, ord="fro"))
    logm_residual = float(np.linalg.norm(log_output - exact_log, ord="fro"))
    sqrtm_residual = float(np.linalg.norm((sqrt_output @ sqrt_output) - sqrt_input, ord="fro"))
    trace_consistency_error = abs(float(np.trace(log_output)) - 1.0)
    input_norm_inf = float(np.linalg.norm(exp_input, ord=np.inf))
    operator_norms = (float(np.linalg.norm(exp_output, ord=np.inf)), float(np.linalg.norm(log_output, ord=np.inf)), float(np.linalg.norm(sqrt_output, ord=np.inf)))
    residuals = (expm_residual, logm_residual, sqrtm_residual)
    max_residual = max(residuals)
    scale = max(0, int(math.ceil(math.log2(input_norm_inf + 1.0e-16))))
    eigvals = np.real_if_close(np.linalg.eigvals(log_input), tol=1000)
    eigenvalues = tuple(float(item) for item in np.asarray(eigvals, dtype=np.float64))
    schur_diagonal = tuple(float(item) for item in np.diag(log_input))
    diagnostics = (_info("HALA_MATFUNC_PROBE_COMPLETE", "matrix-function foundation runtime probe completed", elapsed_ns=0, max_residual=max_residual, expm_residual=expm_residual, logm_residual=logm_residual, sqrtm_residual=sqrtm_residual),)
    return {
        "request": MatrixFunctionRequestRecord("expm", (2, 2), 0.0, ("pade13", "scaling_squaring", "frozen_reference_case"), f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_help_template_system']}/request-record"),
        "spectral_cache": SpectralDecompositionCache(2, eigenvalues, max(abs(item) for item in eigenvalues), schur_diagonal, float(np.linalg.cond(log_input)), f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_log_diagnostic_center']}/spectral-cache"),
        "approximation_log": OperatorApproximationLog("pade13_scaling_squaring", "expm", scale, 13, input_norm_inf, operator_norms[0], f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_log_diagnostic_center']}/approximation-log"),
        "error_evidence": ErrorEvidencePacket(expm_residual, logm_residual, sqrtm_residual, trace_consistency_error, f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_log_diagnostic_center']}/error-evidence"),
        "parameter_scan_snapshot": MatfuncParameterScanSnapshot("scan_snapshot.matfunc_foundation", ("expm", "logm", "sqrtm"), operator_norms, residuals, f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_log_diagnostic_center']}/parameter-scan-snapshot"),
        "benchmark_reference_pack": MatfuncBenchmarkReferencePack("benchmark_pack.matfunc_foundation", ("rotation_generator_expm", "diagonal_logm", "diagonal_sqrtm"), max_residual, f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_release_offline_distribution']}/benchmark-reference-pack"),
        "max_residual": max_residual,
    }, diagnostics


def matfunc_formal_objects() -> Tuple[MatfuncFormalObject, ...]:
    return (
        MatfuncFormalObject("matrix_function_request_record", "Matrix Function Request Record", "hala.numeric.expm", "freeze matrix-function dispatch intent, matrix shape, and scalar parameter semantics", "request-record semantics are frozen during foundation_freeze", _WORKFLOW_BINDINGS, _INTEGRATION_TARGETS),
        MatfuncFormalObject("spectral_decomposition_cache", "Spectral Decomposition Cache", "spectral_decomposition_cache", "freeze decomposition-side evidence that explains matrix-function conditioning and spectral radius assumptions", "spectral-cache semantics are frozen during foundation_freeze", _WORKFLOW_BINDINGS, _INTEGRATION_TARGETS),
        MatfuncFormalObject("operator_approximation_log", "Operator Approximation Log", "operator_approximation_log", "freeze approximation method, scaling count, and norm envelope used by the operator-calculus replay", "approximation-log semantics are frozen during foundation_freeze", _WORKFLOW_BINDINGS, _INTEGRATION_TARGETS),
        MatfuncFormalObject("error_evidence_packet", "Error Evidence Packet", "error_evidence_packet", "freeze residual and trace-consistency evidence for report delivery and regression replay", "error-evidence semantics are frozen during foundation_freeze", _WORKFLOW_BINDINGS, _INTEGRATION_TARGETS),
    )


def matfunc_acceptance_axes() -> Tuple[MatfuncAcceptanceAxis, ...]:
    return (
        MatfuncAcceptanceAxis("documentation_usability", "help templates and public samples stay concise enough for teaching and delivery workflows", True, MatfuncStage.FOUNDATION_FREEZE.value),
        MatfuncAcceptanceAxis("integration_readiness", "parameter scans, benchmark packs, and workspace routes stay aligned with the shared whole-machine entrypoints", True, MatfuncStage.FOUNDATION_FREEZE.value),
        MatfuncAcceptanceAxis("version_maintainability", "frozen reference matrices remain stable enough for long-term regression and versioned replay", True, MatfuncStage.FOUNDATION_FREEZE.value),
    )


def matfunc_project_engineering_package() -> MatfuncProjectEngineeringPackage: return MatfuncProjectEngineeringPackage("project_package.matfunc_foundation", _FORMAL_OBJECTS, _WORKFLOW_BINDINGS)
def matfunc_report_archive() -> MatfuncReportArchive: return MatfuncReportArchive("report_archive.matfunc_foundation", tuple(axis.axis_id for axis in matfunc_acceptance_axes()), f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_log_diagnostic_center']}/archive")
def matfunc_parameter_scan_snapshot() -> MatfuncParameterScanSnapshot: return _probe()[0]["parameter_scan_snapshot"]
def matfunc_benchmark_reference_pack() -> MatfuncBenchmarkReferencePack: return _probe()[0]["benchmark_reference_pack"]


def matfunc_template_assets() -> Tuple[MatfuncTemplateAsset, ...]:
    return (
        MatfuncTemplateAsset("matfunc_interactive_template", "report_output_teaching_template", "template for interactive exploration, tuning notes, and matrix-function evidence review", f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_help_template_system']}/interactive-template"),
        MatfuncTemplateAsset("matfunc_regression_template", "benchmark_regression_long_term_evolution", "template for benchmark replay, long-term drift tracking, and report handoff", f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_help_template_system']}/regression-template"),
    )


def matfunc_help_template_bundle() -> MatfuncHelpTemplateBundle: return MatfuncHelpTemplateBundle("help_bundle.matfunc_foundation", tuple(asset.asset_id for asset in matfunc_template_assets()), f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_help_template_system']}/bundle")
def matfunc_workspace_entry() -> MatfuncWorkspaceEntry: return MatfuncWorkspaceEntry("workspace_entry.numeric_matfunc_foundation", _INTEGRATION_TARGETS, {target: {object_id: f"{_WHOLE_MACHINE_ROUTE_PREFIXES[target]}/{object_id}" for object_id in _FORMAL_OBJECTS} for target in _INTEGRATION_TARGETS}, tuple(asset.asset_id for asset in matfunc_template_assets()), ("matfunc_public_samples",))


def matfunc_public_samples() -> Tuple[MatfuncScenarioSample, ...]:
    return (
        MatfuncScenarioSample("matfunc_interactive_sample", "数值计算应用研究者", "report_output_teaching_template", "interactive exploration sample for matrix-function tuning, residual explanation, and classroom-style result interpretation", _FORMAL_OBJECTS),
        MatfuncScenarioSample("matfunc_regression_sample", "平台架构师", "benchmark_regression_long_term_evolution", "long-horizon regression sample for benchmark replay, release packaging, and versioned evidence handoff", _FORMAL_OBJECTS),
    )


def matfunc_acceptance_gates() -> Tuple[MatfuncAcceptanceGate, ...]:
    return (
        MatfuncAcceptanceGate("matfunc_documentation_gate", MatfuncGateDimension.DOCUMENTATION_USABILITY, {"template_count": 2, "public_sample_count": 2}, "help templates and public samples remain concise enough for real delivery workflows"),
        MatfuncAcceptanceGate("matfunc_integration_gate", MatfuncGateDimension.INTEGRATION_READINESS, {"scan_case_count": 3, "benchmark_case_count": 3, "integration_target_count": 3}, "parameter scan and benchmark assets stay aligned with the whole-machine integration targets"),
        MatfuncAcceptanceGate("matfunc_version_gate", MatfuncGateDimension.VERSION_MAINTAINABILITY, {"formal_object_count": 4, "asset_path_count": 10, "max_reference_residual_max": 1.0e-10}, "frozen reference matrices remain numerically stable enough for long-term versioned replay"),
    )


def matfunc_acceptance_report(*, probe: Dict[str, Any] | None = None, diagnostics: Tuple[DiagnosticRecord, ...] = (), include_probe_diagnostics: bool = True) -> MatfuncAcceptanceReport:
    if probe is None:
        probe, diagnostics = _probe()
    report_diagnostics = tuple(diagnostics) if include_probe_diagnostics else ()
    snapshot = probe["parameter_scan_snapshot"]; benchmark_pack = probe["benchmark_reference_pack"]; gates = matfunc_acceptance_gates()
    results = (
        MatfuncGateResult(gates[0].gate_id, gates[0].dimension, len(matfunc_template_assets()) == gates[0].threshold["template_count"] and len(matfunc_public_samples()) == gates[0].threshold["public_sample_count"], {"template_count": len(matfunc_template_assets()), "public_sample_count": len(matfunc_public_samples())}, gates[0].threshold, gates[0].summary),
        MatfuncGateResult(gates[1].gate_id, gates[1].dimension, len(snapshot.function_ids) == gates[1].threshold["scan_case_count"] and len(benchmark_pack.case_ids) == gates[1].threshold["benchmark_case_count"] and len(matfunc_workspace_entry().integration_targets) == gates[1].threshold["integration_target_count"], {"scan_case_count": len(snapshot.function_ids), "benchmark_case_count": len(benchmark_pack.case_ids), "integration_target_count": len(matfunc_workspace_entry().integration_targets)}, gates[1].threshold, gates[1].summary),
        MatfuncGateResult(gates[2].gate_id, gates[2].dimension, len(_FORMAL_OBJECTS) == gates[2].threshold["formal_object_count"] and len(_ASSET_PATHS) == gates[2].threshold["asset_path_count"] and probe["max_residual"] <= gates[2].threshold["max_reference_residual_max"], {"formal_object_count": len(_FORMAL_OBJECTS), "asset_path_count": len(_ASSET_PATHS), "max_reference_residual": probe["max_residual"]}, gates[2].threshold, gates[2].summary),
    )
    if all(item.passed for item in results): report_diagnostics += (_info("HALA_MATFUNC_FOUNDATION_FROZEN", "Topic 14 matrix-function foundation packet passed all frozen acceptance gates", formal_objects=len(_FORMAL_OBJECTS), workflows=len(_WORKFLOW_BINDINGS)),)
    return MatfuncAcceptanceReport(all(item.passed for item in results), results[0].passed, results[1].passed, results[2].passed, results, report_diagnostics)


def matfunc_foundation_packet() -> MatfuncFoundationPacket:
    probe, diagnostics = _probe(); backend = python_surface_backend_packet("numeric_matfunc", ("expm", "powm", "logm", "sinm", "cosm", "sqrtm"))
    packet = MatfuncFoundationPacket(HALA_MATFUNC_FOUNDATION_PACKET, MatfuncStage.FOUNDATION_FREEZE, HALA_MATFUNC_SCHEMA_VERSION, HALA_MATFUNC_VERSION_TAG, _FORMAL_OBJECTS, matfunc_formal_objects(), _PUBLIC_CAPABILITIES, _INTERNAL_VALIDATION_CAPABILITIES, _WORKFLOW_BINDINGS, _SHARED_FOUNDATION_DEPENDENCIES, _INTEGRATION_TARGETS, _WHOLE_MACHINE_ROUTE_PREFIXES, matfunc_acceptance_axes(), probe["request"], probe["spectral_cache"], probe["approximation_log"], probe["error_evidence"], matfunc_project_engineering_package(), matfunc_report_archive(), probe["parameter_scan_snapshot"], probe["benchmark_reference_pack"], matfunc_template_assets(), matfunc_help_template_bundle(), matfunc_workspace_entry(), ("matfunc_public_samples",), matfunc_public_samples(), matfunc_acceptance_gates(), None, _ASSET_PATHS, backend, backend.diagnostics + diagnostics)
    report = matfunc_acceptance_report(probe=probe, diagnostics=diagnostics, include_probe_diagnostics=False)
    return replace(packet, acceptance_report=report, diagnostics=packet.diagnostics + report.diagnostics)


def matfunc_foundation_asset_document() -> Mapping[str, Any]: return _plain(matfunc_foundation_packet())
def matfunc_foundation_contract_document() -> Mapping[str, Any]: return {"document_id": "matfunc_foundation_contract", "stage": MatfuncStage.FOUNDATION_FREEZE.value, "version_tag": HALA_MATFUNC_VERSION_TAG, "formal_objects": list(_FORMAL_OBJECTS), "workflow_bindings": list(_WORKFLOW_BINDINGS), "integration_targets": list(_INTEGRATION_TARGETS), "public_capabilities": list(_PUBLIC_CAPABILITIES), "internal_validation_capabilities": list(_INTERNAL_VALIDATION_CAPABILITIES), "shared_foundation_dependencies": dict(_SHARED_FOUNDATION_DEPENDENCIES), "whole_machine_routes": dict(_WHOLE_MACHINE_ROUTE_PREFIXES), "formal_object_catalog": _plain(matfunc_formal_objects()), "acceptance_axes": _plain(matfunc_acceptance_axes()), "acceptance_gates": _plain(matfunc_acceptance_gates()), "template_assets": _plain(matfunc_template_assets()), "public_samples": _plain(matfunc_public_samples())}
def matfunc_project_engineering_package_document() -> Mapping[str, Any]: return _plain(matfunc_project_engineering_package())
def matfunc_report_archive_document() -> Mapping[str, Any]: return _plain(matfunc_report_archive())
def matfunc_parameter_scan_snapshot_document() -> Mapping[str, Any]: return _plain(matfunc_parameter_scan_snapshot())
def matfunc_benchmark_reference_pack_document() -> Mapping[str, Any]: return _plain(matfunc_benchmark_reference_pack())
def matfunc_help_template_bundle_document() -> Mapping[str, Any]: return _plain(matfunc_help_template_bundle())
def matfunc_public_samples_document() -> Mapping[str, Any]: return {"sample_bundle": "matfunc_public_samples", "stage": MatfuncStage.FOUNDATION_FREEZE.value, "samples": _plain(matfunc_public_samples())}
def matfunc_workspace_entry_document() -> Mapping[str, Any]: return _plain(matfunc_workspace_entry())
def matfunc_acceptance_report_document() -> Mapping[str, Any]: return _plain(matfunc_acceptance_report())
def matfunc_asset_documents() -> Mapping[str, Mapping[str, Any]]: return {_FOUNDATION_ASSET_PATH: matfunc_foundation_asset_document(), _PROJECT_ENGINEERING_ASSET_PATH: matfunc_project_engineering_package_document(), _REPORT_ARCHIVE_ASSET_PATH: matfunc_report_archive_document(), _PARAMETER_SCAN_ASSET_PATH: matfunc_parameter_scan_snapshot_document(), _BENCHMARK_REFERENCE_ASSET_PATH: matfunc_benchmark_reference_pack_document(), _HELP_TEMPLATE_ASSET_PATH: matfunc_help_template_bundle_document(), _FOUNDATION_CONTRACT_ASSET_PATH: matfunc_foundation_contract_document(), _PUBLIC_SAMPLES_ASSET_PATH: matfunc_public_samples_document(), _WORKSPACE_ENTRY_ASSET_PATH: matfunc_workspace_entry_document(), _ACCEPTANCE_REPORT_ASSET_PATH: matfunc_acceptance_report_document()}
def matfunc_write_asset(path: str | Path, value: Any, *, indent: int = 2) -> Path: output_path = Path(path); output_path.parent.mkdir(parents=True, exist_ok=True); output_path.write_text(json.dumps(_plain(value), ensure_ascii=False, indent=indent) + "\n", encoding="utf-8"); return output_path
def matfunc_write_foundation_assets(root: str | Path | None = None, *, indent: int = 2) -> Tuple[Path, ...]: root_path = Path(root) if root is not None else _REPO_ROOT; return tuple(matfunc_write_asset(root_path / relative_path, document, indent=indent) for relative_path, document in matfunc_asset_documents().items())
def matfunc_foundation_manifest() -> Mapping[str, Any]: return _plain(matfunc_foundation_packet())


__all__ = [
    "HALA_MATFUNC_FOUNDATION_PACKET",
    "HALA_MATFUNC_SCHEMA_VERSION",
    "HALA_MATFUNC_VERSION_TAG",
    "ErrorEvidencePacket",
    "MatfuncAcceptanceAxis",
    "MatfuncAcceptanceGate",
    "MatfuncAcceptanceReport",
    "MatfuncBenchmarkReferencePack",
    "MatfuncFormalObject",
    "MatfuncFoundationPacket",
    "MatfuncGateDimension",
    "MatfuncGateResult",
    "MatfuncHelpTemplateBundle",
    "MatfuncParameterScanSnapshot",
    "MatfuncProjectEngineeringPackage",
    "MatfuncReportArchive",
    "MatfuncScenarioSample",
    "MatfuncStage",
    "MatfuncTemplateAsset",
    "MatfuncWorkspaceEntry",
    "MatrixFunctionRequestRecord",
    "OperatorApproximationLog",
    "SpectralDecompositionCache",
    "matfunc_acceptance_axes",
    "matfunc_acceptance_gates",
    "matfunc_acceptance_report",
    "matfunc_acceptance_report_document",
    "matfunc_asset_documents",
    "matfunc_benchmark_reference_pack",
    "matfunc_benchmark_reference_pack_document",
    "matfunc_formal_objects",
    "matfunc_foundation_asset_document",
    "matfunc_foundation_contract_document",
    "matfunc_foundation_manifest",
    "matfunc_foundation_packet",
    "matfunc_help_template_bundle",
    "matfunc_help_template_bundle_document",
    "matfunc_parameter_scan_snapshot",
    "matfunc_parameter_scan_snapshot_document",
    "matfunc_project_engineering_package",
    "matfunc_project_engineering_package_document",
    "matfunc_public_samples",
    "matfunc_public_samples_document",
    "matfunc_report_archive",
    "matfunc_report_archive_document",
    "matfunc_template_assets",
    "matfunc_workspace_entry",
    "matfunc_workspace_entry_document",
    "matfunc_write_asset",
    "matfunc_write_foundation_assets",
]
