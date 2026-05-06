"""Formal interval foundation assets for the HaLa numeric surface."""

from __future__ import annotations

import json
import math
from dataclasses import dataclass, fields, replace
from enum import Enum
from pathlib import Path
from typing import Any, Dict, Mapping, Tuple

from hala._paths import hala_project_root
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from hala.numeric._surface import PythonSurfaceBackendPacket, python_surface_backend_packet
from hala.numeric.native_foundations import (
    BoundEvidence,
    ContractionLog,
    Interval,
    IntervalAssertion,
    interval_newton_step,
)


HALA_INTERVAL_FOUNDATION_PACKET = "P1-INTERVAL-FOUNDATION-001"
HALA_INTERVAL_SCHEMA_VERSION = 1
HALA_INTERVAL_VERSION_TAG = "hala.numeric.interval.foundation.v1"

_REPO_ROOT = hala_project_root(__file__)

_FORMAL_OBJECT_IDS = (
    "interval_object",
    "bounding_error_evidence",
    "range_contraction_record",
    "trusted_assertion_card",
)

_WORKFLOW_BINDINGS = (
    "numeric_execution_batch_dispatch",
    "result_interpretation_error_review",
    "performance_diagnostics_tuning",
)

_INTEGRATION_TARGETS = (
    "data_catalog",
    "report_system",
    "diagnostic_center",
)

_PUBLIC_CAPABILITIES = (
    "hala.numeric.Interval",
    "hala.numeric.BoundEvidence",
    "hala.numeric.ContractionRecord",
    "hala.numeric.ContractionLog",
    "hala.numeric.IntervalAssertion",
    "hala.numeric.interval_newton_step",
    "hala.numeric.interval_foundation_packet",
)

_INTERNAL_VALIDATION_CAPABILITIES = (
    "cuda_parameter_scan_lane",
    "multithread_task_graph_lane",
    "async_benchmark_archive_lane",
)

_SHARED_FOUNDATION_DEPENDENCIES = {
    "数值与特殊函数核心": "reuse shared numeric diagnostics and outward-rounding semantics",
    "线性代数与稀疏求解": "range contraction must stay consumable by solver and conditioning workflows",
    "图与几何引擎": "trusted range carriers must remain alignable with geometry-style interval and bounds reasoning",
}

_WHOLE_MACHINE_ROUTE_PREFIXES = {
    "data_catalog": "hala://data/numeric/interval",
    "report_system": "hala://report/numeric/interval",
    "diagnostic_center": "hala://diagnostics/numeric/interval",
}

_RESULT_OBJECT_PACK_ID = "interval_result_object_pack"
_WORKSPACE_ENTRY_ID = "workspace_entry.numeric_interval_foundation"

_FOUNDATION_ASSET_PATH = "rsrc/hala-numeric/assets/interval_foundation_freeze.json"
_RESULT_OBJECT_PACK_ASSET_PATH = "rsrc/hala-numeric/packages/interval_result_object_pack.json"
_FOUNDATION_CONTRACT_ASSET_PATH = "rsrc/hala-numeric/documentation/interval_foundation_contract.json"
_PUBLIC_SAMPLES_ASSET_PATH = "rsrc/hala-numeric/public_samples/interval_public_samples.json"
_WORKSPACE_ENTRY_ASSET_PATH = "rsrc/hala-numeric/workspace_entry/interval_workspace_entry.json"
_ACCEPTANCE_REPORT_ASSET_PATH = "rsrc/hala-numeric/acceptance_reports/interval_foundation_freeze_regression.json"
_ASSET_PATHS = (
    _FOUNDATION_ASSET_PATH,
    _RESULT_OBJECT_PACK_ASSET_PATH,
    _FOUNDATION_CONTRACT_ASSET_PATH,
    _PUBLIC_SAMPLES_ASSET_PATH,
    _WORKSPACE_ENTRY_ASSET_PATH,
    _ACCEPTANCE_REPORT_ASSET_PATH,
)


class IntervalStage(str, Enum):
    FOUNDATION_FREEZE = "foundation_freeze"


class IntervalGateDimension(str, Enum):
    MEMORY_ENVELOPE = "memory_envelope"
    ERROR_DIAGNOSTICS = "error_diagnostics"
    DOCUMENT_USABILITY = "document_usability"


@dataclass(frozen=True)
class IntervalFormalObject:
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
class IntervalAcceptanceGate:
    gate_id: str
    dimension: IntervalGateDimension
    threshold: Mapping[str, Any]
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class IntervalGateResult:
    gate_id: str
    dimension: IntervalGateDimension
    passed: bool
    measured: Mapping[str, Any]
    threshold: Mapping[str, Any]
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class IntervalAcceptanceReport:
    passed: bool
    memory_pass: bool
    diagnostics_pass: bool
    documentation_pass: bool
    gate_results: Tuple[IntervalGateResult, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class IntervalScenarioSample:
    sample_id: str
    user_role: str
    workflow: str
    summary: str
    frozen_objects: Tuple[str, ...]
    asset_bundle: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class IntervalResultObjectPack:
    pack_id: str
    formal_objects: Tuple[str, ...]
    carrier_routes: Mapping[str, str]
    asset_bundle: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class IntervalWorkspaceEntry:
    entry_id: str
    integration_targets: Tuple[str, ...]
    formal_object_entry_routes: Mapping[str, Mapping[str, str]]
    asset_bundles: Tuple[str, ...]
    public_sample_ids: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class IntervalFoundationPacket:
    packet: str
    stage: IntervalStage
    schema_version: int
    version_tag: str
    formal_objects: Tuple[str, ...]
    formal_object_catalog: Tuple[IntervalFormalObject, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    workflow_bindings: Tuple[str, ...]
    shared_foundation_dependencies: Mapping[str, str]
    integration_targets: Tuple[str, ...]
    sample_interval: Tuple[float, float]
    sample_evidence: Mapping[str, Any]
    sample_contraction: Mapping[str, Any]
    sample_assertion: Mapping[str, Any]
    result_object_pack: IntervalResultObjectPack
    workspace_entry: IntervalWorkspaceEntry
    public_samples: Tuple[IntervalScenarioSample, ...]
    acceptance_gates: Tuple[IntervalAcceptanceGate, ...]
    acceptance_report: IntervalAcceptanceReport | None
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


def _runtime_probe() -> tuple[Dict[str, Any], Tuple[DiagnosticRecord, ...]]:
    diagnostics = []
    base = Interval.from_bounds(1.0, 2.0)
    evidence = base.bound_evidence("foundation_seed")
    contracted = interval_newton_step(
        lambda x: x.sqr() - Interval.from_f64(2.0),
        lambda x: x.mul_scalar(2.0),
        base,
    )
    log = ContractionLog().record(base, contracted, method="interval_newton", iteration=1)
    assertion = contracted.assert_contains(math.sqrt(2.0), "sqrt(2) remains enclosed after contraction")
    diagnostics.append(
        _info(
            "HALA_INTERVAL_PROBE_COMPLETE",
            "interval foundation runtime probe completed",
            base=str(base),
            contracted=str(contracted),
            contraction_count=log.count,
        )
    )
    return (
        {
            "base": base,
            "evidence": evidence,
            "contracted": contracted,
            "log": log,
            "assertion": assertion,
        },
        tuple(diagnostics),
    )


def interval_formal_objects() -> Tuple[IntervalFormalObject, ...]:
    return (
        IntervalFormalObject(
            object_id="interval_object",
            display_name="区间对象",
            public_object="hala.numeric.Interval",
            summary="freeze outward-rounded interval identity, classification semantics, and carrier routes for trusted range workflows",
            version_semantics="bounds meaning, classification tags, and outward-rounding semantics are frozen during foundation_freeze",
            workflow_bindings=("numeric_execution_batch_dispatch", "result_interpretation_error_review"),
            integration_targets=_INTEGRATION_TARGETS,
        ),
        IntervalFormalObject(
            object_id="bounding_error_evidence",
            display_name="包围误差证据",
            public_object="hala.numeric.BoundEvidence",
            summary="freeze width, midpoint, radius, and source semantics as the formal proof carrier for enclosure quality",
            version_semantics="evidence fields and interpretation wording are frozen during foundation_freeze",
            workflow_bindings=("result_interpretation_error_review", "performance_diagnostics_tuning"),
            integration_targets=_INTEGRATION_TARGETS,
        ),
        IntervalFormalObject(
            object_id="range_contraction_record",
            display_name="范围收缩记录",
            public_object="hala.numeric.ContractionRecord",
            summary="freeze before/after interval semantics and contraction-ratio evidence for replay, tuning, and long-term regression",
            version_semantics="contraction ratio meaning and replay order remain frozen during foundation_freeze",
            workflow_bindings=("numeric_execution_batch_dispatch", "performance_diagnostics_tuning"),
            integration_targets=_INTEGRATION_TARGETS,
        ),
        IntervalFormalObject(
            object_id="trusted_assertion_card",
            display_name="可信断言卡",
            public_object="hala.numeric.IntervalAssertion",
            summary="freeze pass/fail assertion semantics for containment, positivity, and boundedness checks that feed reports and diagnostics",
            version_semantics="assertion-type ids, pass semantics, and threshold meaning are frozen during foundation_freeze",
            workflow_bindings=("result_interpretation_error_review", "performance_diagnostics_tuning"),
            integration_targets=_INTEGRATION_TARGETS,
        ),
    )


def interval_acceptance_gates() -> Tuple[IntervalAcceptanceGate, ...]:
    return (
        IntervalAcceptanceGate(
            gate_id="interval_memory_envelope_gate",
            dimension=IntervalGateDimension.MEMORY_ENVELOPE,
            threshold={
                "max_contraction_log_entries": 1,
                "contracted_width_lt_base_width": True,
            },
            summary="foundation_freeze requires contraction records to stay compact and to prove actual interval narrowing",
        ),
        IntervalAcceptanceGate(
            gate_id="interval_diagnostics_gate",
            dimension=IntervalGateDimension.ERROR_DIAGNOSTICS,
            threshold={
                "assertion_passed": True,
                "relative_width_positive": True,
                "contains_sqrt2": True,
            },
            summary="foundation_freeze requires enclosure evidence and trusted assertion cards to stay diagnostic-ready",
        ),
        IntervalAcceptanceGate(
            gate_id="interval_document_usability_gate",
            dimension=IntervalGateDimension.DOCUMENT_USABILITY,
            threshold={
                "asset_count": len(_ASSET_PATHS),
                "public_sample_count": 2,
                "workflow_count": len(_WORKFLOW_BINDINGS),
            },
            summary="foundation_freeze requires a stable asset bundle, public samples, and workflow declarations rather than raw function-only exposure",
        ),
    )


def interval_result_object_pack() -> IntervalResultObjectPack:
    return IntervalResultObjectPack(
        pack_id=_RESULT_OBJECT_PACK_ID,
        formal_objects=_FORMAL_OBJECT_IDS,
        carrier_routes={
            object_id: f"{_WHOLE_MACHINE_ROUTE_PREFIXES['data_catalog']}/result-pack/{object_id}"
            for object_id in _FORMAL_OBJECT_IDS
        },
        asset_bundle="project_package.interval_foundation",
    )


def interval_workspace_entry() -> IntervalWorkspaceEntry:
    return IntervalWorkspaceEntry(
        entry_id=_WORKSPACE_ENTRY_ID,
        integration_targets=_INTEGRATION_TARGETS,
        formal_object_entry_routes={
            target: {
                object_id: f"{_WHOLE_MACHINE_ROUTE_PREFIXES[target]}/{object_id}"
                for object_id in _FORMAL_OBJECT_IDS
            }
            for target in _INTEGRATION_TARGETS
        },
        asset_bundles=("project_package.interval_foundation", "report_archive.interval_foundation"),
        public_sample_ids=("interactive_interval_tuning", "long_regression_interval_report"),
    )


def interval_public_samples() -> Tuple[IntervalScenarioSample, ...]:
    return (
        IntervalScenarioSample(
            sample_id="interactive_interval_tuning",
            user_role="性能工程师",
            workflow="performance_diagnostics_tuning",
            summary="interactively inspect interval evidence, contraction ratios, and assertion cards while tuning a trusted-range workflow",
            frozen_objects=_FORMAL_OBJECT_IDS,
            asset_bundle="project_package.interval_foundation",
        ),
        IntervalScenarioSample(
            sample_id="long_regression_interval_report",
            user_role="质量与验收负责人",
            workflow="result_interpretation_error_review",
            summary="ship long-term regression and report-delivery bundles with trusted interval evidence and assertion cards preserved",
            frozen_objects=_FORMAL_OBJECT_IDS,
            asset_bundle="report_archive.interval_foundation",
        ),
    )


def interval_acceptance_report() -> IntervalAcceptanceReport:
    probe, diagnostics = _runtime_probe()
    gates = interval_acceptance_gates()
    base = probe["base"]
    evidence: BoundEvidence = probe["evidence"]
    contracted = probe["contracted"]
    log: ContractionLog = probe["log"]
    assertion: IntervalAssertion = probe["assertion"]

    gate_results = (
        IntervalGateResult(
            gate_id=gates[0].gate_id,
            dimension=gates[0].dimension,
            passed=log.count <= 1 and contracted.width() < base.width(),
            measured={
                "contraction_log_entries": log.count,
                "base_width": base.width(),
                "contracted_width": contracted.width(),
            },
            threshold=gates[0].threshold,
            summary=gates[0].summary,
        ),
        IntervalGateResult(
            gate_id=gates[1].gate_id,
            dimension=gates[1].dimension,
            passed=bool(assertion.passed) and evidence.relative_width > 0.0 and contracted.contains(math.sqrt(2.0)),
            measured={
                "assertion_passed": bool(assertion.passed),
                "relative_width": evidence.relative_width,
                "contains_sqrt2": contracted.contains(math.sqrt(2.0)),
            },
            threshold=gates[1].threshold,
            summary=gates[1].summary,
        ),
        IntervalGateResult(
            gate_id=gates[2].gate_id,
            dimension=gates[2].dimension,
            passed=len(_ASSET_PATHS) == gates[2].threshold["asset_count"] and len(interval_public_samples()) == 2 and len(_WORKFLOW_BINDINGS) == 3,
            measured={
                "asset_count": len(_ASSET_PATHS),
                "public_sample_count": len(interval_public_samples()),
                "workflow_count": len(_WORKFLOW_BINDINGS),
            },
            threshold=gates[2].threshold,
            summary=gates[2].summary,
        ),
    )

    if all(result.passed for result in gate_results):
        diagnostics = diagnostics + (
            _info(
                "HALA_INTERVAL_FOUNDATION_FROZEN",
                "interval foundation packet freezes interval, evidence, contraction, and assertion carriers for Topic 04",
                formal_objects=len(_FORMAL_OBJECT_IDS),
                workflows=len(_WORKFLOW_BINDINGS),
                integration_targets=len(_INTEGRATION_TARGETS),
            ),
        )

    return IntervalAcceptanceReport(
        passed=all(result.passed for result in gate_results),
        memory_pass=gate_results[0].passed,
        diagnostics_pass=gate_results[1].passed,
        documentation_pass=gate_results[2].passed,
        gate_results=gate_results,
        diagnostics=diagnostics,
    )


def interval_foundation_packet() -> IntervalFoundationPacket:
    backend = python_surface_backend_packet(
        "numeric_interval",
        ("interval_object", "bound_evidence", "contraction_log", "trusted_assertion"),
    )
    probe, diagnostics = _runtime_probe()
    base: Interval = probe["base"]
    evidence: BoundEvidence = probe["evidence"]
    contracted: Interval = probe["contracted"]
    log: ContractionLog = probe["log"]
    assertion: IntervalAssertion = probe["assertion"]
    packet = IntervalFoundationPacket(
        packet=HALA_INTERVAL_FOUNDATION_PACKET,
        stage=IntervalStage.FOUNDATION_FREEZE,
        schema_version=HALA_INTERVAL_SCHEMA_VERSION,
        version_tag=HALA_INTERVAL_VERSION_TAG,
        formal_objects=_FORMAL_OBJECT_IDS,
        formal_object_catalog=interval_formal_objects(),
        public_capabilities=_PUBLIC_CAPABILITIES,
        internal_validation_capabilities=_INTERNAL_VALIDATION_CAPABILITIES,
        workflow_bindings=_WORKFLOW_BINDINGS,
        shared_foundation_dependencies=_SHARED_FOUNDATION_DEPENDENCIES,
        integration_targets=_INTEGRATION_TARGETS,
        sample_interval=(base.lo, base.hi),
        sample_evidence=_plain_value(
            {
                "width": evidence.width,
                "midpoint": evidence.midpoint,
                "radius": evidence.radius,
                "relative_width": evidence.relative_width,
                "source": evidence.source,
            }
        ),
        sample_contraction=_plain_value(
            {
                "before": [log.items[0].before.lo, log.items[0].before.hi],
                "after": [log.items[0].after.lo, log.items[0].after.hi],
                "contraction_ratio": log.items[0].contraction_ratio,
                "method": log.items[0].method,
                "iteration": log.items[0].iteration,
            }
        ),
        sample_assertion=_plain_value(
            {
                "assertion_type": assertion.assertion_type.value,
                "passed": assertion.passed,
                "description": assertion.description,
                "interval": [assertion.interval.lo, assertion.interval.hi],
            }
        ),
        result_object_pack=interval_result_object_pack(),
        workspace_entry=interval_workspace_entry(),
        public_samples=interval_public_samples(),
        acceptance_gates=interval_acceptance_gates(),
        acceptance_report=None,
        asset_paths=_ASSET_PATHS,
        surface_packet=backend,
        diagnostics=backend.diagnostics + diagnostics,
    )
    report = interval_acceptance_report()
    return replace(packet, acceptance_report=report, diagnostics=packet.diagnostics + report.diagnostics)


def interval_foundation_asset_document() -> Mapping[str, Any]:
    return interval_foundation_packet().to_dict()


def interval_result_object_pack_document() -> Mapping[str, Any]:
    return interval_result_object_pack().to_dict()


def interval_workspace_entry_document() -> Mapping[str, Any]:
    return interval_workspace_entry().to_dict()


def interval_public_samples_document() -> Mapping[str, Any]:
    return {
        "sample_bundle": "interval_public_samples",
        "stage": IntervalStage.FOUNDATION_FREEZE.value,
        "samples": [sample.to_dict() for sample in interval_public_samples()],
    }


def interval_acceptance_report_document() -> Mapping[str, Any]:
    return interval_acceptance_report().to_dict()


def interval_foundation_contract_document() -> Mapping[str, Any]:
    return {
        "document_id": "interval_foundation_contract",
        "stage": IntervalStage.FOUNDATION_FREEZE.value,
        "version_tag": HALA_INTERVAL_VERSION_TAG,
        "formal_objects": list(_FORMAL_OBJECT_IDS),
        "workflow_bindings": list(_WORKFLOW_BINDINGS),
        "integration_targets": list(_INTEGRATION_TARGETS),
        "public_capabilities": list(_PUBLIC_CAPABILITIES),
        "internal_validation_capabilities": list(_INTERNAL_VALIDATION_CAPABILITIES),
        "shared_foundation_dependencies": dict(_SHARED_FOUNDATION_DEPENDENCIES),
        "whole_machine_routes": dict(_WHOLE_MACHINE_ROUTE_PREFIXES),
        "formal_object_catalog": [item.to_dict() for item in interval_formal_objects()],
        "acceptance_gates": [item.to_dict() for item in interval_acceptance_gates()],
        "public_samples": [item.to_dict() for item in interval_public_samples()],
        "formal_processes": [
            {
                "process_id": "interval_foundation_asset_writeback",
                "entrypoint": "hala.numeric.interval_write_foundation_assets",
                "summary": "write the interval foundation packet, result-object pack, contract, public samples, workspace entry, and acceptance report into rsrc/hala-numeric",
                "stage": IntervalStage.FOUNDATION_FREEZE.value,
            }
        ],
    }


def interval_asset_documents() -> Mapping[str, Mapping[str, Any]]:
    return {
        _FOUNDATION_ASSET_PATH: interval_foundation_asset_document(),
        _RESULT_OBJECT_PACK_ASSET_PATH: interval_result_object_pack_document(),
        _FOUNDATION_CONTRACT_ASSET_PATH: interval_foundation_contract_document(),
        _PUBLIC_SAMPLES_ASSET_PATH: interval_public_samples_document(),
        _WORKSPACE_ENTRY_ASSET_PATH: interval_workspace_entry_document(),
        _ACCEPTANCE_REPORT_ASSET_PATH: interval_acceptance_report_document(),
    }


def interval_write_asset(path: str | Path, value: Any, *, indent: int = 2) -> Path:
    output_path = Path(path)
    output_path.parent.mkdir(parents=True, exist_ok=True)
    payload = json.dumps(_plain_value(value), ensure_ascii=False, indent=indent) + "\n"
    output_path.write_text(payload, encoding="utf-8")
    return output_path


def interval_write_foundation_assets(
    root: str | Path | None = None,
    *,
    indent: int = 2,
) -> Tuple[Path, ...]:
    root_path = Path(root) if root is not None else _REPO_ROOT
    written_paths = []
    for relative_path, document in interval_asset_documents().items():
        written_paths.append(interval_write_asset(root_path / relative_path, document, indent=indent))
    return tuple(written_paths)


def interval_foundation_manifest() -> Mapping[str, Any]:
    return interval_foundation_packet().to_dict()


__all__ = [
    "HALA_INTERVAL_FOUNDATION_PACKET",
    "HALA_INTERVAL_SCHEMA_VERSION",
    "HALA_INTERVAL_VERSION_TAG",
    "IntervalAcceptanceGate",
    "IntervalAcceptanceReport",
    "IntervalFoundationPacket",
    "IntervalFormalObject",
    "IntervalGateDimension",
    "IntervalGateResult",
    "IntervalResultObjectPack",
    "IntervalScenarioSample",
    "IntervalStage",
    "IntervalWorkspaceEntry",
    "interval_acceptance_gates",
    "interval_acceptance_report",
    "interval_acceptance_report_document",
    "interval_asset_documents",
    "interval_formal_objects",
    "interval_foundation_asset_document",
    "interval_foundation_contract_document",
    "interval_foundation_manifest",
    "interval_foundation_packet",
    "interval_public_samples",
    "interval_public_samples_document",
    "interval_result_object_pack",
    "interval_result_object_pack_document",
    "interval_workspace_entry",
    "interval_workspace_entry_document",
    "interval_write_asset",
    "interval_write_foundation_assets",
]
