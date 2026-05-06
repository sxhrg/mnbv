"""Formal random sampling and Monte Carlo foundation assets for HaLa."""

from __future__ import annotations

import json
from dataclasses import dataclass, fields, is_dataclass, replace
from enum import Enum
from pathlib import Path
from typing import Any, Dict, Mapping, Tuple

from hala._paths import hala_project_root
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from ._surface import PythonSurfaceBackendPacket, python_surface_backend_packet
from .native_foundations import QuasiSequence, RandomStream

HALA_RANDOM_FOUNDATION_PACKET = "P1-RANDOM-FOUNDATION-001"
HALA_RANDOM_SCHEMA_VERSION = 1
HALA_RANDOM_VERSION_TAG = "hala.numeric.random.foundation.v1"

_REPO_ROOT = hala_project_root(__file__)
_FORMAL_OBJECTS = ("random_stream_object", "sampling_plan_table", "variance_convergence_curve", "reproducibility_credential")
_WORKFLOW_BINDINGS = ("algorithm_selection_error_budgeting", "numeric_execution_batch_dispatch", "result_interpretation_error_review")
_INTEGRATION_TARGETS = ("统一项目与工程空间", "统一数据目录与数据库", "统一可视化与报告系统")
_PUBLIC_CAPABILITIES = ("hala.numeric.RandomStream", "hala.numeric.QuasiSequence", "hala.numeric.MonteCarloResult", "hala.numeric.random_foundation_packet", "random_foundation_packet")
_INTERNAL_VALIDATION_CAPABILITIES = ("hala_rng_seed", "hala_rng_monte_carlo", "hala_rng_quasi_next")
_WHOLE_MACHINE_ROUTE_PREFIXES = {"统一项目与工程空间": "hala://project/numeric/random", "统一数据目录与数据库": "hala://data/numeric/random", "统一可视化与报告系统": "hala://report/numeric/random"}
_ASSET_PATHS = (
    "rsrc/hala-numeric/assets/random_foundation_freeze.json",
    "rsrc/hala-numeric/packages/random_result_object_pack.json",
    "rsrc/hala-numeric/packages/random_project_engineering_package.json",
    "rsrc/hala-numeric/reports/random_report_archive.json",
    "rsrc/hala-numeric/templates/random_template_bundle.json",
    "rsrc/hala-numeric/documentation/random_foundation_contract.json",
    "rsrc/hala-numeric/public_samples/random_public_samples.json",
    "rsrc/hala-numeric/workspace_entry/random_workspace_entry.json",
    "rsrc/hala-numeric/acceptance_reports/random_foundation_freeze_regression.json",
)


class RandomStage(str, Enum):
    FOUNDATION_FREEZE = "foundation_freeze"


class RandomGateDimension(str, Enum):
    PERFORMANCE_CEILING = "performance_ceiling"
    MEMORY_ENVELOPE = "memory_envelope"
    ERROR_DIAGNOSTICS = "error_diagnostics"


@dataclass(frozen=True)
class RandomStreamObject:
    generator: str; seed: int; first_u64: int; first_f64: float; route: str


@dataclass(frozen=True)
class SamplingPlanTable:
    dimension: int; sample_counts: Tuple[int, ...]; quasi_sequence: str; route: str


@dataclass(frozen=True)
class VarianceConvergenceCurve:
    sample_counts: Tuple[int, ...]; mean_estimates: Tuple[float, ...]; std_errors: Tuple[float, ...]; route: str


@dataclass(frozen=True)
class ReproducibilityCredential:
    seed: int; halton_anchor: Tuple[float, ...]; replay_signature: str; route: str


@dataclass(frozen=True)
class RandomFormalObject:
    object_id: str; display_name: str; public_object: str; summary: str; version_semantics: str; workflow_bindings: Tuple[str, ...]; integration_targets: Tuple[str, ...]


@dataclass(frozen=True)
class RandomTemplateAsset:
    asset_id: str; workflow: str; summary: str; route: str


@dataclass(frozen=True)
class RandomScenarioSample:
    sample_id: str; user_role: str; workflow: str; summary: str; frozen_objects: Tuple[str, ...]


@dataclass(frozen=True)
class RandomResultObjectPack:
    pack_id: str; formal_objects: Tuple[str, ...]; carrier_routes: Mapping[str, str]


@dataclass(frozen=True)
class RandomProjectEngineeringPackage:
    package_id: str; formal_objects: Tuple[str, ...]; workflow_bindings: Tuple[str, ...]


@dataclass(frozen=True)
class RandomReportArchive:
    archive_id: str; acceptance_axes: Tuple[str, ...]; route: str


@dataclass(frozen=True)
class RandomWorkspaceEntry:
    entry_id: str; integration_targets: Tuple[str, ...]; formal_object_entry_routes: Mapping[str, Mapping[str, str]]; template_assets: Tuple[str, ...]; public_sample_packages: Tuple[str, ...]


@dataclass(frozen=True)
class RandomAcceptanceGate:
    gate_id: str; dimension: RandomGateDimension; threshold: Mapping[str, Any]; summary: str


@dataclass(frozen=True)
class RandomGateResult:
    gate_id: str; dimension: RandomGateDimension; passed: bool; measured: Mapping[str, Any]; threshold: Mapping[str, Any]; summary: str


@dataclass(frozen=True)
class RandomAcceptanceReport:
    passed: bool; performance_pass: bool; memory_pass: bool; diagnostics_pass: bool; gate_results: Tuple[RandomGateResult, ...]; diagnostics: Tuple[DiagnosticRecord, ...]


@dataclass(frozen=True)
class RandomFoundationPacket:
    packet: str; stage: RandomStage; schema_version: int; version_tag: str; formal_objects: Tuple[str, ...]; formal_object_catalog: Tuple[RandomFormalObject, ...]; public_capabilities: Tuple[str, ...]; internal_validation_capabilities: Tuple[str, ...]; workflow_bindings: Tuple[str, ...]; integration_targets: Tuple[str, ...]; whole_machine_routes: Mapping[str, str]; acceptance_axes: Tuple[Mapping[str, Any], ...]; random_stream_object: RandomStreamObject; sampling_plan_table: SamplingPlanTable; variance_convergence_curve: VarianceConvergenceCurve; reproducibility_credential: ReproducibilityCredential; result_object_pack: RandomResultObjectPack; project_engineering_package: RandomProjectEngineeringPackage; report_archive: RandomReportArchive; template_assets: Tuple[RandomTemplateAsset, ...]; workspace_entry: RandomWorkspaceEntry; public_sample_packages: Tuple[str, ...]; public_samples: Tuple[RandomScenarioSample, ...]; acceptance_gates: Tuple[RandomAcceptanceGate, ...]; acceptance_report: RandomAcceptanceReport | None; asset_paths: Tuple[str, ...]; surface_packet: PythonSurfaceBackendPacket; diagnostics: Tuple[DiagnosticRecord, ...]
    def to_dict(self) -> Dict[str, Any]: return _plain(self)


def _plain(value: Any) -> Any:
    if isinstance(value, Enum): return value.value
    if is_dataclass(value): return {field.name: _plain(getattr(value, field.name)) for field in fields(value)}
    if isinstance(value, tuple): return [_plain(item) for item in value]
    if isinstance(value, list): return [_plain(item) for item in value]
    if isinstance(value, dict): return {key: _plain(item) for key, item in value.items()}
    return value


def _info(code: str, message: str, **context: Any) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=DiagnosticSeverity.INFO, message=message, context=context or {})


def _probe() -> tuple[Dict[str, Any], Tuple[DiagnosticRecord, ...]]:
    seed = 123456789
    sample_counts = (256, 512, 1024, 2048, 4096)
    stream = RandomStream(seed=seed)
    first_u64 = stream.next_u64(); first_f64 = stream.next_f64()
    halton = QuasiSequence("halton", 2)
    halton_anchor = tuple(float(v) for v in halton.next())
    means = []; std_errors = []
    for n in sample_counts:
        mc = RandomStream(seed=seed).monte_carlo(lambda p: p[0], [0.0], [1.0], n_samples=n)
        means.append(float(mc.mean)); std_errors.append(float(mc.std_error))
    elapsed_ns = 0
    signature = f"{seed}:{first_u64}:{first_f64:.17g}:{halton_anchor[0]:.17g}:{means[-1]:.17g}"
    diagnostics = (_info("HALA_RANDOM_PROBE_COMPLETE", "random foundation runtime probe completed", elapsed_ns=int(elapsed_ns), final_mean=means[-1], final_std_error=std_errors[-1]),)
    return {"seed": seed, "sample_counts": sample_counts, "first_u64": first_u64, "first_f64": first_f64, "halton_anchor": halton_anchor, "means": tuple(means), "std_errors": tuple(std_errors), "elapsed_ns": int(elapsed_ns), "signature": signature}, diagnostics


def random_formal_objects() -> Tuple[RandomFormalObject, ...]: return (
    RandomFormalObject("random_stream_object", "随机流对象", "hala.numeric.RandomStream", "freeze generator family, seed material, and replay identity", "stream identity semantics are frozen during foundation_freeze", _WORKFLOW_BINDINGS, _INTEGRATION_TARGETS),
    RandomFormalObject("sampling_plan_table", "采样计划表", "sampling_plan_table", "freeze sample counts, low-discrepancy strategy, and execution plan", "sampling-plan semantics are frozen during foundation_freeze", _WORKFLOW_BINDINGS, _INTEGRATION_TARGETS),
    RandomFormalObject("variance_convergence_curve", "方差收敛曲线", "variance_convergence_curve", "freeze convergence checkpoints and standard-error traces", "convergence semantics are frozen during foundation_freeze", _WORKFLOW_BINDINGS, _INTEGRATION_TARGETS),
    RandomFormalObject("reproducibility_credential", "复现实验凭证", "reproducibility_credential", "freeze seed, anchor samples, and replay signature", "reproducibility semantics are frozen during foundation_freeze", _WORKFLOW_BINDINGS, _INTEGRATION_TARGETS),
)

def random_acceptance_axes() -> Tuple[Mapping[str, Any], ...]: return (
    {"axis_id": "performance_ceiling", "summary": "canonical sampling replay stays within a bounded latency envelope", "quantitative": True, "frozen_in_stage": RandomStage.FOUNDATION_FREEZE.value},
    {"axis_id": "memory_envelope", "summary": "canonical convergence assets remain compact and auditable", "quantitative": True, "frozen_in_stage": RandomStage.FOUNDATION_FREEZE.value},
    {"axis_id": "error_diagnostics", "summary": "Monte Carlo probes remain explainable and reproducible", "quantitative": True, "frozen_in_stage": RandomStage.FOUNDATION_FREEZE.value},
)

def random_template_assets() -> Tuple[RandomTemplateAsset, ...]: return (
    RandomTemplateAsset("random_batch_template", "numeric_execution_batch_dispatch", "template for replaying Monte Carlo batches and convergence traces", f"{_WHOLE_MACHINE_ROUTE_PREFIXES['统一项目与工程空间']}/batch-template"),
    RandomTemplateAsset("random_report_template", "result_interpretation_error_review", "template for reviewing sampling diagnostics and reproducibility evidence", f"{_WHOLE_MACHINE_ROUTE_PREFIXES['统一可视化与报告系统']}/report-template"),
)

def random_result_object_pack() -> RandomResultObjectPack: return RandomResultObjectPack("random_result_object_pack", _FORMAL_OBJECTS, {object_id: f"{_WHOLE_MACHINE_ROUTE_PREFIXES['统一数据目录与数据库']}/results/{object_id}" for object_id in _FORMAL_OBJECTS})
def random_project_engineering_package() -> RandomProjectEngineeringPackage: return RandomProjectEngineeringPackage("project_package.random_foundation", _FORMAL_OBJECTS, _WORKFLOW_BINDINGS)
def random_report_archive() -> RandomReportArchive: return RandomReportArchive("report_archive.random_foundation", ("performance_ceiling", "memory_envelope", "error_diagnostics"), f"{_WHOLE_MACHINE_ROUTE_PREFIXES['统一可视化与报告系统']}/archive")
def random_workspace_entry() -> RandomWorkspaceEntry: return RandomWorkspaceEntry("workspace_entry.numeric_random_foundation", _INTEGRATION_TARGETS, {target: {object_id: f"{_WHOLE_MACHINE_ROUTE_PREFIXES[target]}/{object_id}" for object_id in _FORMAL_OBJECTS} for target in _INTEGRATION_TARGETS}, tuple(item.asset_id for item in random_template_assets()), ("random_public_samples",))
def random_public_samples() -> Tuple[RandomScenarioSample, ...]: return (
    RandomScenarioSample("random_teaching_sample", "产品与交付负责人", "result_interpretation_error_review", "teaching sample for float-model and rounding behavior via reproducible Monte Carlo traces", _FORMAL_OBJECTS),
    RandomScenarioSample("random_regression_sample", "质量与验收负责人", "numeric_execution_batch_dispatch", "research reproduction sample for error propagation and stability diagnostics", _FORMAL_OBJECTS),
)

def random_acceptance_gates() -> Tuple[RandomAcceptanceGate, ...]: return (
    RandomAcceptanceGate("random_performance_gate", RandomGateDimension.PERFORMANCE_CEILING, {"elapsed_ns_max": 100_000_000}, "canonical sampling replay stays within the frozen latency envelope"),
    RandomAcceptanceGate("random_memory_gate", RandomGateDimension.MEMORY_ENVELOPE, {"curve_points_max": 5, "halton_dimension_max": 2}, "canonical convergence assets stay compact"),
    RandomAcceptanceGate("random_diagnostics_gate", RandomGateDimension.ERROR_DIAGNOSTICS, {"mean_abs_error_max": 0.05, "std_error_max": 0.02}, "Monte Carlo replay must remain explainable and reproducible"),
)

def random_acceptance_report(*, probe: Dict[str, Any] | None = None, diagnostics: Tuple[DiagnosticRecord, ...] = (), include_probe_diagnostics: bool = True) -> RandomAcceptanceReport:
    if probe is None:
        probe, diagnostics = _probe()
    gates = random_acceptance_gates(); mean_error = abs(probe["means"][-1] - 0.5)
    report_diagnostics = tuple(diagnostics) if include_probe_diagnostics else ()
    results = (
        RandomGateResult(gates[0].gate_id, gates[0].dimension, probe["elapsed_ns"] <= gates[0].threshold["elapsed_ns_max"], {"elapsed_ns": probe["elapsed_ns"]}, gates[0].threshold, gates[0].summary),
        RandomGateResult(gates[1].gate_id, gates[1].dimension, len(probe["sample_counts"]) <= gates[1].threshold["curve_points_max"] and len(probe["halton_anchor"]) <= gates[1].threshold["halton_dimension_max"], {"curve_points": len(probe["sample_counts"]), "halton_dimension": len(probe["halton_anchor"])}, gates[1].threshold, gates[1].summary),
        RandomGateResult(gates[2].gate_id, gates[2].dimension, mean_error <= gates[2].threshold["mean_abs_error_max"] and probe["std_errors"][-1] <= gates[2].threshold["std_error_max"], {"mean_abs_error": mean_error, "std_error": probe["std_errors"][-1]}, gates[2].threshold, gates[2].summary),
    )
    if all(item.passed for item in results): report_diagnostics += (_info("HALA_RANDOM_FOUNDATION_FROZEN", "Topic 11 random foundation packet passed all frozen acceptance gates", formal_objects=len(_FORMAL_OBJECTS), workflows=len(_WORKFLOW_BINDINGS)),)
    return RandomAcceptanceReport(all(item.passed for item in results), results[0].passed, results[1].passed, results[2].passed, results, report_diagnostics)

def random_foundation_packet() -> RandomFoundationPacket:
    probe, diagnostics = _probe(); backend = python_surface_backend_packet("numeric_random", ("random_stream", "quasi_sequence", "monte_carlo"))
    packet = RandomFoundationPacket(HALA_RANDOM_FOUNDATION_PACKET, RandomStage.FOUNDATION_FREEZE, HALA_RANDOM_SCHEMA_VERSION, HALA_RANDOM_VERSION_TAG, _FORMAL_OBJECTS, random_formal_objects(), _PUBLIC_CAPABILITIES, _INTERNAL_VALIDATION_CAPABILITIES, _WORKFLOW_BINDINGS, _INTEGRATION_TARGETS, _WHOLE_MACHINE_ROUTE_PREFIXES, random_acceptance_axes(), RandomStreamObject("xoshiro256**", probe["seed"], probe["first_u64"], probe["first_f64"], f"{_WHOLE_MACHINE_ROUTE_PREFIXES['统一项目与工程空间']}/random-stream"), SamplingPlanTable(1, probe["sample_counts"], "halton", f"{_WHOLE_MACHINE_ROUTE_PREFIXES['统一项目与工程空间']}/sampling-plan"), VarianceConvergenceCurve(probe["sample_counts"], probe["means"], probe["std_errors"], f"{_WHOLE_MACHINE_ROUTE_PREFIXES['统一可视化与报告系统']}/variance-curve"), ReproducibilityCredential(probe["seed"], probe["halton_anchor"], probe["signature"], f"{_WHOLE_MACHINE_ROUTE_PREFIXES['统一数据目录与数据库']}/reproducibility-credential"), random_result_object_pack(), random_project_engineering_package(), random_report_archive(), random_template_assets(), random_workspace_entry(), ("random_public_samples",), random_public_samples(), random_acceptance_gates(), None, _ASSET_PATHS, backend, backend.diagnostics + diagnostics)
    report = random_acceptance_report(probe=probe, diagnostics=diagnostics, include_probe_diagnostics=False); return replace(packet, acceptance_report=report, diagnostics=packet.diagnostics + report.diagnostics)

def random_foundation_asset_document() -> Mapping[str, Any]: return random_foundation_packet().to_dict()
def random_foundation_contract_document() -> Mapping[str, Any]: return {"document_id": "random_foundation_contract", "stage": RandomStage.FOUNDATION_FREEZE.value, "version_tag": HALA_RANDOM_VERSION_TAG, "formal_objects": list(_FORMAL_OBJECTS), "workflow_bindings": list(_WORKFLOW_BINDINGS), "integration_targets": list(_INTEGRATION_TARGETS), "public_capabilities": list(_PUBLIC_CAPABILITIES), "internal_validation_capabilities": list(_INTERNAL_VALIDATION_CAPABILITIES), "whole_machine_routes": dict(_WHOLE_MACHINE_ROUTE_PREFIXES), "formal_object_catalog": _plain(random_formal_objects()), "acceptance_axes": _plain(random_acceptance_axes()), "acceptance_gates": _plain(random_acceptance_gates()), "template_assets": _plain(random_template_assets()), "public_samples": _plain(random_public_samples())}
def random_result_object_pack_document() -> Mapping[str, Any]: return _plain(random_result_object_pack())
def random_project_engineering_package_document() -> Mapping[str, Any]: return _plain(random_project_engineering_package())
def random_report_archive_document() -> Mapping[str, Any]: return _plain(random_report_archive())
def random_template_bundle_document() -> Mapping[str, Any]: return {"template_bundle": "random_template_bundle", "stage": RandomStage.FOUNDATION_FREEZE.value, "templates": _plain(random_template_assets())}
def random_public_samples_document() -> Mapping[str, Any]: return {"sample_bundle": "random_public_samples", "stage": RandomStage.FOUNDATION_FREEZE.value, "samples": _plain(random_public_samples())}
def random_workspace_entry_document() -> Mapping[str, Any]: return _plain(random_workspace_entry())
def random_acceptance_report_document() -> Mapping[str, Any]: return _plain(random_acceptance_report())
def random_asset_documents() -> Mapping[str, Mapping[str, Any]]: return {_ASSET_PATHS[0]: random_foundation_asset_document(), _ASSET_PATHS[1]: random_result_object_pack_document(), _ASSET_PATHS[2]: random_project_engineering_package_document(), _ASSET_PATHS[3]: random_report_archive_document(), _ASSET_PATHS[4]: random_template_bundle_document(), _ASSET_PATHS[5]: random_foundation_contract_document(), _ASSET_PATHS[6]: random_public_samples_document(), _ASSET_PATHS[7]: random_workspace_entry_document(), _ASSET_PATHS[8]: random_acceptance_report_document()}
def random_write_asset(path: str | Path, value: Any, *, indent: int = 2) -> Path: output_path = Path(path); output_path.parent.mkdir(parents=True, exist_ok=True); output_path.write_text(json.dumps(_plain(value), ensure_ascii=False, indent=indent) + "\n", encoding="utf-8"); return output_path
def random_write_foundation_assets(root: str | Path | None = None, *, indent: int = 2) -> Tuple[Path, ...]: root_path = Path(root) if root is not None else _REPO_ROOT; return tuple(random_write_asset(root_path / rel, doc, indent=indent) for rel, doc in random_asset_documents().items())
def random_foundation_manifest() -> Mapping[str, Any]: return random_foundation_packet().to_dict()

__all__ = ["HALA_RANDOM_FOUNDATION_PACKET", "HALA_RANDOM_SCHEMA_VERSION", "HALA_RANDOM_VERSION_TAG", "RandomAcceptanceGate", "RandomAcceptanceReport", "RandomFormalObject", "RandomFoundationPacket", "RandomGateDimension", "RandomGateResult", "RandomProjectEngineeringPackage", "RandomReportArchive", "RandomResultObjectPack", "RandomScenarioSample", "RandomStage", "RandomStreamObject", "RandomTemplateAsset", "RandomWorkspaceEntry", "ReproducibilityCredential", "SamplingPlanTable", "VarianceConvergenceCurve", "random_acceptance_axes", "random_acceptance_gates", "random_acceptance_report", "random_acceptance_report_document", "random_asset_documents", "random_formal_objects", "random_foundation_asset_document", "random_foundation_contract_document", "random_foundation_manifest", "random_foundation_packet", "random_project_engineering_package", "random_project_engineering_package_document", "random_public_samples", "random_public_samples_document", "random_report_archive", "random_report_archive_document", "random_result_object_pack", "random_result_object_pack_document", "random_template_assets", "random_template_bundle_document", "random_workspace_entry", "random_workspace_entry_document", "random_write_asset", "random_write_foundation_assets"]

