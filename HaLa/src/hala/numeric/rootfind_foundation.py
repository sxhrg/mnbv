"""Formal root-finding foundation assets for the HaLa numeric surface."""

from __future__ import annotations

import json
import math
from dataclasses import dataclass, fields, is_dataclass, replace
from enum import Enum
from pathlib import Path
from typing import Any, Dict, Mapping, Tuple

from hala._paths import hala_project_root
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from hala.numeric._surface import PythonSurfaceBackendPacket, python_surface_backend_packet
from hala.numeric.native_foundations import (
    RootBracket,
    RootCandidate,
    RootConvergenceCard,
    RootMultiplicityReport,
    RootSolverStatus,
    RootSet,
    rootfind_bracket_find,
    rootfind_brent,
    rootfind_detect_multiplicity,
)


HALA_ROOTFIND_FOUNDATION_PACKET = "P1-ROOTFIND-FOUNDATION-001"
HALA_ROOTFIND_SCHEMA_VERSION = 1
HALA_ROOTFIND_VERSION_TAG = "hala.numeric.rootfind.foundation.v1"

_REPO_ROOT = hala_project_root(__file__)

_FORMAL_OBJECT_IDS = (
    "root_candidate_set",
    "bracket_record",
    "convergence_history_card",
    "multiplicity_discrimination_report",
)

_WORKFLOW_BINDINGS = (
    "performance_diagnosis_tuning",
    "report_template_delivery",
    "benchmark_regression",
)

_INTEGRATION_TARGETS = (
    "diagnostic_center",
    "help_template_system",
    "offline_delivery",
)

_SERVED_ROLES = (
    "产品与交付负责人",
    "数值计算领域算法工程师",
)

_PUBLIC_CAPABILITIES = (
    "hala.numeric.RootSet",
    "hala.numeric.RootBracket",
    "hala.numeric.RootConvergenceCard",
    "hala.numeric.RootMultiplicityReport",
    "hala.numeric.rootfind_foundation_packet",
)

_WHOLE_MACHINE_ROUTE_PREFIXES = {
    "diagnostic_center": "hala://diagnostics/numeric/rootfind",
    "help_template_system": "hala://help/numeric/rootfind",
    "offline_delivery": "hala://delivery/numeric/rootfind",
}

_FOUNDATION_ASSET_PATH = "rsrc/hala-numeric/assets/rootfind_foundation_freeze.json"
_RESULT_OBJECT_PACK_ASSET_PATH = "rsrc/hala-numeric/packages/rootfind_result_object_pack.json"
_BENCHMARK_REFERENCE_ASSET_PATH = "rsrc/hala-numeric/packages/rootfind_benchmark_reference_package.json"
_TEMPLATE_BUNDLE_ASSET_PATH = "rsrc/hala-numeric/templates/rootfind_template_bundle.json"
_FOUNDATION_CONTRACT_ASSET_PATH = "rsrc/hala-numeric/documentation/rootfind_foundation_contract.json"
_PUBLIC_SAMPLES_ASSET_PATH = "rsrc/hala-numeric/public_samples/rootfind_public_samples.json"
_WORKSPACE_ENTRY_ASSET_PATH = "rsrc/hala-numeric/workspace_entry/rootfind_workspace_entry.json"
_ACCEPTANCE_REPORT_ASSET_PATH = "rsrc/hala-numeric/acceptance_reports/rootfind_foundation_freeze_regression.json"
_ASSET_PATHS = (
    _FOUNDATION_ASSET_PATH,
    _RESULT_OBJECT_PACK_ASSET_PATH,
    _BENCHMARK_REFERENCE_ASSET_PATH,
    _TEMPLATE_BUNDLE_ASSET_PATH,
    _FOUNDATION_CONTRACT_ASSET_PATH,
    _PUBLIC_SAMPLES_ASSET_PATH,
    _WORKSPACE_ENTRY_ASSET_PATH,
    _ACCEPTANCE_REPORT_ASSET_PATH,
)


class RootfindStage(str, Enum):
    FOUNDATION_FREEZE = "foundation_freeze"


class RootfindGateDimension(str, Enum):
    DOCUMENTATION_USABILITY = "documentation_usability"
    INTEGRABILITY = "integrability"
    VERSION_MAINTAINABILITY = "version_maintainability"


@dataclass(frozen=True)
class RootfindFormalObject:
    object_id: str
    display_name: str
    public_object: str
    summary: str
    version_semantics: str
    workflow_bindings: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class RootfindObjectSemantics:
    object_id: str
    diagnostic_route: str
    help_route: str
    delivery_route: str
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class RootfindAcceptanceAxis:
    axis_id: str
    summary: str
    quantitative: bool
    frozen_in_stage: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class RootfindAcceptanceGate:
    gate_id: str
    dimension: RootfindGateDimension
    threshold: Mapping[str, Any]
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class RootfindGateResult:
    gate_id: str
    dimension: RootfindGateDimension
    passed: bool
    measured: Mapping[str, Any]
    threshold: Mapping[str, Any]
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class RootfindAcceptanceReport:
    passed: bool
    documentation_pass: bool
    integrability_pass: bool
    maintainability_pass: bool
    gate_results: Tuple[RootfindGateResult, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class RootfindScenarioSample:
    sample_id: str
    user_role: str
    workflow: str
    summary: str
    frozen_objects: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class RootfindTemplateAsset:
    asset_id: str
    workflow: str
    summary: str
    route: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class RootfindBenchmarkReferencePackage:
    package_id: str
    benchmark_cases: Tuple[str, ...]
    reference_root_values: Mapping[str, float]
    replay_route: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class RootfindHelpTemplateBundle:
    bundle_id: str
    stage: str
    templates: Tuple[RootfindTemplateAsset, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class RootfindResultObjectPack:
    pack_id: str
    formal_objects: Tuple[str, ...]
    carrier_routes: Mapping[str, str]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class RootfindWorkspaceEntry:
    entry_id: str
    integration_targets: Tuple[str, ...]
    formal_object_entry_routes: Mapping[str, Mapping[str, str]]
    template_assets: Tuple[str, ...]
    public_sample_ids: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class RootfindFoundationPacket:
    packet: str
    stage: RootfindStage
    schema_version: int
    version_tag: str
    formal_objects: Tuple[str, ...]
    formal_object_catalog: Tuple[RootfindFormalObject, ...]
    formal_object_semantics: Tuple[RootfindObjectSemantics, ...]
    public_capabilities: Tuple[str, ...]
    served_roles: Tuple[str, ...]
    workflow_bindings: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    whole_machine_routes: Mapping[str, str]
    acceptance_axes: Tuple[RootfindAcceptanceAxis, ...]
    root_candidate_set: Tuple[RootCandidate, ...]
    bracket_record: RootBracket
    convergence_history_card: RootConvergenceCard
    multiplicity_discrimination_report: RootMultiplicityReport
    result_object_pack: RootfindResultObjectPack
    benchmark_reference_package: RootfindBenchmarkReferencePackage
    help_template_bundle: RootfindHelpTemplateBundle
    template_assets: Tuple[RootfindTemplateAsset, ...]
    workspace_entry: RootfindWorkspaceEntry
    public_samples: Tuple[RootfindScenarioSample, ...]
    acceptance_gates: Tuple[RootfindAcceptanceGate, ...]
    acceptance_report: RootfindAcceptanceReport | None
    asset_paths: Tuple[str, ...]
    surface_packet: PythonSurfaceBackendPacket
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    @property
    def benchmark_reference_pack(self) -> RootfindBenchmarkReferencePackage:
        return self.benchmark_reference_package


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


def _poly(x: float) -> float:
    return x * x - 2.0


def _double_root(x: float) -> float:
    return (x - 1.0) * (x - 1.0)


def _runtime_probe() -> tuple[Dict[str, Any], Tuple[DiagnosticRecord, ...]]:
    diagnostics = []
    try:
        bracket = rootfind_bracket_find(_poly, 0.0, 0.5, max_expand=10)
        card = rootfind_brent(_poly, 0.0, 2.0)
        multiplicity = rootfind_detect_multiplicity(_double_root, 1.0)
        root_set = (
            RootSet()
            .add(1.0, 0.0, 1.0e-12, 1)
            .add(1.0001, 0.0, 1.0e-12, 1)
            .add(-1.0, 0.0, 1.0e-12, 1)
            .dedup(1.0e-3)
        )
        return {
            "roots": root_set.roots,
            "bracket": bracket,
            "card": card,
            "multiplicity": multiplicity,
        }, tuple(diagnostics)
    except Exception as exc:
        diagnostics.append(
            _warning(
                "HALA_ROOTFIND_RUNTIME_PROBE_FAILED",
                "root-finding runtime probe could not be completed",
                error=str(exc),
            )
        )
        return {
            "roots": tuple(),
            "bracket": RootBracket(0.0, 0.0, 0.0, 0.0, False),
            "card": RootConvergenceCard(tuple(), status=RootSolverStatus.DIVERGED, final_x=0.0, final_fx=0.0, final_error=0.0, total_iterations=0, function_evals=0, convergence_rate=0.0),
            "multiplicity": RootMultiplicityReport(1.0, 0, 0.0, 0.0, 0.0, False),
        }, tuple(diagnostics)


def rootfind_formal_objects() -> Tuple[RootfindFormalObject, ...]:
    return (
        RootfindFormalObject(
            object_id="root_candidate_set",
            display_name="根候选集合",
            public_object="hala.numeric.RootSet",
            summary="freeze the deduplicated candidate-set carrier that gathers verified root candidates for replay, benchmarking, and delivery",
            version_semantics="candidate ordering, verification flag semantics, and deduped multiplicity meaning are frozen during foundation_freeze",
            workflow_bindings=("benchmark_regression",),
        ),
        RootfindFormalObject(
            object_id="bracket_record",
            display_name="括区记录",
            public_object="hala.numeric.RootBracket",
            summary="freeze the bracket carrier used to prove sign-change validity and width evolution before solver execution",
            version_semantics="endpoint meaning, validity semantics, and width/midpoint interpretation are frozen during foundation_freeze",
            workflow_bindings=("performance_diagnosis_tuning",),
        ),
        RootfindFormalObject(
            object_id="convergence_history_card",
            display_name="收敛历程卡",
            public_object="hala.numeric.RootConvergenceCard",
            summary="freeze iterative history, status, final error, and convergence-rate semantics for help, diagnostics, and regression replay",
            version_semantics="history entry order, solver status ids, and final-error interpretation are frozen during foundation_freeze",
            workflow_bindings=("performance_diagnosis_tuning", "report_template_delivery"),
        ),
        RootfindFormalObject(
            object_id="multiplicity_discrimination_report",
            display_name="重根判别报告",
            public_object="hala.numeric.RootMultiplicityReport",
            summary="freeze multiplicity confirmation, derivative evidence, and interpretation wording for stable result explanation",
            version_semantics="multiplicity meaning, derivative evidence fields, and confirmation flag semantics are frozen during foundation_freeze",
            workflow_bindings=("report_template_delivery", "benchmark_regression"),
        ),
    )


def rootfind_formal_object_semantics() -> Tuple[RootfindObjectSemantics, ...]:
    return tuple(
        RootfindObjectSemantics(
            object_id=object_id,
            diagnostic_route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['diagnostic_center']}/{object_id}",
            help_route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['help_template_system']}/{object_id}",
            delivery_route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['offline_delivery']}/{object_id}",
            summary=f"{object_id} must remain consumable by diagnostics, help/templates, and offline delivery together",
        )
        for object_id in _FORMAL_OBJECT_IDS
    )


def rootfind_acceptance_axes() -> Tuple[RootfindAcceptanceAxis, ...]:
    return (
        RootfindAcceptanceAxis(
            "documentation_usability",
            "formal samples and help-facing object semantics remain understandable and stable",
            True,
            RootfindStage.FOUNDATION_FREEZE.value,
        ),
        RootfindAcceptanceAxis(
            "integrability",
            "diagnostic/help/delivery route contracts remain stable across the four frozen objects",
            True,
            RootfindStage.FOUNDATION_FREEZE.value,
        ),
        RootfindAcceptanceAxis(
            "version_maintainability",
            "formal object ids, source surfaces, and asset bundle stay stable for long-term regression",
            True,
            RootfindStage.FOUNDATION_FREEZE.value,
        ),
    )


def rootfind_template_assets() -> Tuple[RootfindTemplateAsset, ...]:
    return (
        RootfindTemplateAsset(
            asset_id="rootfind_teaching_template",
            workflow="report_template_delivery",
            summary="teaching template for bracket search, convergence replay, and multiplicity interpretation",
            route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['help_template_system']}/teaching-template",
        ),
        RootfindTemplateAsset(
            asset_id="rootfind_benchmark_template",
            workflow="benchmark_regression",
            summary="benchmark replay template for comparing bracket quality, iteration histories, and convergence-rate summaries",
            route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['help_template_system']}/benchmark-template",
        ),
    )


def rootfind_help_template_bundle() -> RootfindHelpTemplateBundle:
    return RootfindHelpTemplateBundle(
        bundle_id="rootfind_help_template_bundle",
        stage=RootfindStage.FOUNDATION_FREEZE.value,
        templates=rootfind_template_assets(),
    )


def rootfind_result_object_pack() -> RootfindResultObjectPack:
    return RootfindResultObjectPack(
        pack_id="rootfind_result_object_pack",
        formal_objects=_FORMAL_OBJECT_IDS,
        carrier_routes={
            object_id: f"{_WHOLE_MACHINE_ROUTE_PREFIXES['diagnostic_center']}/pack/{object_id}"
            for object_id in _FORMAL_OBJECT_IDS
        },
    )


def rootfind_benchmark_reference_package() -> RootfindBenchmarkReferencePackage:
    return RootfindBenchmarkReferencePackage(
        package_id="benchmark_reference.rootfind_foundation",
        benchmark_cases=(
            "sqrt2_bisection",
            "sqrt2_bracket_probe",
            "double_root_multiplicity_probe",
        ),
        reference_root_values={
            "sqrt2_bisection": math.sqrt(2.0),
            "double_root_multiplicity_probe": 1.0,
        },
        replay_route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['offline_delivery']}/benchmark-reference",
    )


def rootfind_workspace_entry() -> RootfindWorkspaceEntry:
    return RootfindWorkspaceEntry(
        entry_id="workspace_entry.numeric_rootfind_foundation",
        integration_targets=_INTEGRATION_TARGETS,
        formal_object_entry_routes={
            target: {
                object_id: f"{_WHOLE_MACHINE_ROUTE_PREFIXES[target]}/{object_id}"
                for object_id in _FORMAL_OBJECT_IDS
            }
            for target in _INTEGRATION_TARGETS
        },
        template_assets=tuple(item.asset_id for item in rootfind_template_assets()),
        public_sample_ids=("rootfind_teaching_sample", "rootfind_regression_sample"),
    )


def rootfind_public_samples() -> Tuple[RootfindScenarioSample, ...]:
    return (
        RootfindScenarioSample(
            sample_id="rootfind_teaching_sample",
            user_role="产品与交付负责人",
            workflow="report_template_delivery",
            summary="show the bracket, convergence card, and multiplicity report together as a teaching and delivery-facing explanation pack",
            frozen_objects=("bracket_record", "convergence_history_card", "multiplicity_discrimination_report"),
        ),
        RootfindScenarioSample(
            sample_id="rootfind_regression_sample",
            user_role="数值计算领域算法工程师",
            workflow="benchmark_regression",
            summary="replay the deduplicated root candidate set and convergence history as a stable regression baseline",
            frozen_objects=("root_candidate_set", "convergence_history_card"),
        ),
    )


def rootfind_acceptance_gates() -> Tuple[RootfindAcceptanceGate, ...]:
    return (
        RootfindAcceptanceGate(
            gate_id="rootfind_documentation_usability_gate",
            dimension=RootfindGateDimension.DOCUMENTATION_USABILITY,
            threshold={"public_sample_count": 2, "converged": True, "multiplicity_confirmed": True},
            summary="foundation_freeze requires public samples plus stable converged/multiplicity evidence for teaching and delivery",
        ),
        RootfindAcceptanceGate(
            gate_id="rootfind_integrability_gate",
            dimension=RootfindGateDimension.INTEGRABILITY,
            threshold={"integration_targets": 3, "formal_object_count": 4, "bracket_valid": True},
            summary="foundation_freeze requires all four objects to reach diagnostics, help/templates, and offline delivery together",
        ),
        RootfindAcceptanceGate(
            gate_id="rootfind_version_maintainability_gate",
            dimension=RootfindGateDimension.VERSION_MAINTAINABILITY,
            threshold={"deduped_root_count": 2, "history_entries_min": 3, "final_error_max": 1.0e-8},
            summary="foundation_freeze requires a stable deduped root set and a replayable convergence history with bounded final error",
        ),
    )


def rootfind_acceptance_report() -> RootfindAcceptanceReport:
    probe, diagnostics = _runtime_probe()
    gates = rootfind_acceptance_gates()
    bracket: RootBracket = probe["bracket"]
    card: RootConvergenceCard = probe["card"]
    multiplicity: RootMultiplicityReport = probe["multiplicity"]
    roots: Tuple[RootCandidate, ...] = probe["roots"]

    gate_results = (
        RootfindGateResult(
            gate_id=gates[0].gate_id,
            dimension=gates[0].dimension,
            passed=card.converged and multiplicity.confirmed and len(rootfind_public_samples()) == 2,
            measured={
                "public_sample_count": len(rootfind_public_samples()),
                "converged": card.converged,
                "multiplicity_confirmed": multiplicity.confirmed,
            },
            threshold=gates[0].threshold,
            summary=gates[0].summary,
        ),
        RootfindGateResult(
            gate_id=gates[1].gate_id,
            dimension=gates[1].dimension,
            passed=bracket.valid and len(_INTEGRATION_TARGETS) == 3 and len(_FORMAL_OBJECT_IDS) == 4,
            measured={
                "integration_targets": len(_INTEGRATION_TARGETS),
                "formal_object_count": len(_FORMAL_OBJECT_IDS),
                "bracket_valid": bracket.valid,
            },
            threshold=gates[1].threshold,
            summary=gates[1].summary,
        ),
        RootfindGateResult(
            gate_id=gates[2].gate_id,
            dimension=gates[2].dimension,
            passed=len(roots) == 2 and len(card.entries) >= 3 and float(card.final_error) <= 1.0e-8,
            measured={
                "deduped_root_count": len(roots),
                "history_entries": len(card.entries),
                "final_error": float(card.final_error),
            },
            threshold=gates[2].threshold,
            summary=gates[2].summary,
        ),
    )

    if all(item.passed for item in gate_results):
        diagnostics = diagnostics + (
            _info(
                "HALA_ROOTFIND_FOUNDATION_FROZEN",
                "root-finding foundation packet freezes the four Topic 06 formal objects and their route contracts",
                formal_objects=len(_FORMAL_OBJECT_IDS),
                integration_targets=len(_INTEGRATION_TARGETS),
            ),
        )

    return RootfindAcceptanceReport(
        passed=all(item.passed for item in gate_results),
        documentation_pass=gate_results[0].passed,
        integrability_pass=gate_results[1].passed,
        maintainability_pass=gate_results[2].passed,
        gate_results=gate_results,
        diagnostics=diagnostics,
    )


def rootfind_foundation_packet() -> RootfindFoundationPacket:
    backend = python_surface_backend_packet(
        "numeric_rootfind",
        (
            "bracketing",
            "iterative_rootfinding",
            "multiplicity_detection",
        ),
    )
    probe, diagnostics = _runtime_probe()
    packet = RootfindFoundationPacket(
        packet=HALA_ROOTFIND_FOUNDATION_PACKET,
        stage=RootfindStage.FOUNDATION_FREEZE,
        schema_version=HALA_ROOTFIND_SCHEMA_VERSION,
        version_tag=HALA_ROOTFIND_VERSION_TAG,
        formal_objects=_FORMAL_OBJECT_IDS,
        formal_object_catalog=rootfind_formal_objects(),
        formal_object_semantics=rootfind_formal_object_semantics(),
        public_capabilities=_PUBLIC_CAPABILITIES,
        served_roles=_SERVED_ROLES,
        workflow_bindings=_WORKFLOW_BINDINGS,
        integration_targets=_INTEGRATION_TARGETS,
        whole_machine_routes=_WHOLE_MACHINE_ROUTE_PREFIXES,
        acceptance_axes=rootfind_acceptance_axes(),
        root_candidate_set=probe["roots"],
        bracket_record=probe["bracket"],
        convergence_history_card=probe["card"],
        multiplicity_discrimination_report=probe["multiplicity"],
        result_object_pack=rootfind_result_object_pack(),
        benchmark_reference_package=rootfind_benchmark_reference_package(),
        help_template_bundle=rootfind_help_template_bundle(),
        template_assets=rootfind_template_assets(),
        workspace_entry=rootfind_workspace_entry(),
        public_samples=rootfind_public_samples(),
        acceptance_gates=rootfind_acceptance_gates(),
        acceptance_report=None,
        asset_paths=_ASSET_PATHS,
        surface_packet=backend,
        diagnostics=backend.diagnostics + diagnostics,
    )
    report = rootfind_acceptance_report()
    return replace(packet, acceptance_report=report, diagnostics=packet.diagnostics + report.diagnostics)


def rootfind_foundation_asset_document() -> Mapping[str, Any]:
    return rootfind_foundation_packet().to_dict()


def rootfind_result_object_pack_document() -> Mapping[str, Any]:
    return rootfind_result_object_pack().to_dict()


def rootfind_benchmark_reference_package_document() -> Mapping[str, Any]:
    return rootfind_benchmark_reference_package().to_dict()


def rootfind_benchmark_reference_pack() -> RootfindBenchmarkReferencePackage:
    return rootfind_benchmark_reference_package()


def rootfind_benchmark_reference_pack_document() -> Mapping[str, Any]:
    return rootfind_benchmark_reference_package_document()


def rootfind_template_bundle_document() -> Mapping[str, Any]:
    return {
        "template_bundle": "rootfind_template_bundle",
        "stage": RootfindStage.FOUNDATION_FREEZE.value,
        "templates": [item.to_dict() for item in rootfind_template_assets()],
    }


def rootfind_help_template_bundle_document() -> Mapping[str, Any]:
    return rootfind_template_bundle_document()


def rootfind_public_samples_document() -> Mapping[str, Any]:
    return {
        "sample_bundle": "rootfind_public_samples",
        "stage": RootfindStage.FOUNDATION_FREEZE.value,
        "samples": [item.to_dict() for item in rootfind_public_samples()],
    }


def rootfind_parameter_scan_snapshot_document() -> Mapping[str, Any]:
    return rootfind_public_samples_document()


def rootfind_parameter_scan_replay_snapshot_document() -> Mapping[str, Any]:
    return rootfind_public_samples_document()


def rootfind_workspace_entry_document() -> Mapping[str, Any]:
    return rootfind_workspace_entry().to_dict()


def rootfind_acceptance_report_document() -> Mapping[str, Any]:
    return rootfind_acceptance_report().to_dict()


def rootfind_foundation_contract_document() -> Mapping[str, Any]:
    return {
        "document_id": "rootfind_foundation_contract",
        "stage": RootfindStage.FOUNDATION_FREEZE.value,
        "version_tag": HALA_ROOTFIND_VERSION_TAG,
        "formal_objects": list(_FORMAL_OBJECT_IDS),
        "workflow_bindings": list(_WORKFLOW_BINDINGS),
        "integration_targets": list(_INTEGRATION_TARGETS),
        "public_capabilities": list(_PUBLIC_CAPABILITIES),
        "served_roles": list(_SERVED_ROLES),
        "whole_machine_routes": dict(_WHOLE_MACHINE_ROUTE_PREFIXES),
        "formal_object_catalog": [item.to_dict() for item in rootfind_formal_objects()],
        "formal_object_semantics": [item.to_dict() for item in rootfind_formal_object_semantics()],
        "acceptance_axes": [item.to_dict() for item in rootfind_acceptance_axes()],
        "acceptance_gates": [item.to_dict() for item in rootfind_acceptance_gates()],
        "template_assets": [item.to_dict() for item in rootfind_template_assets()],
        "benchmark_reference_package": rootfind_benchmark_reference_package().to_dict(),
        "help_template_bundle": rootfind_help_template_bundle().to_dict(),
        "public_samples": [item.to_dict() for item in rootfind_public_samples()],
        "formal_processes": [
            {
                "process_id": "rootfind_foundation_asset_writeback",
                "entrypoint": "hala.numeric.rootfind_write_foundation_assets",
                "summary": "write the rootfind foundation packet, result-object pack, benchmark/reference package, templates, public samples, workspace entry, and acceptance report back into rsrc/hala-numeric",
                "stage": RootfindStage.FOUNDATION_FREEZE.value,
            }
        ],
    }


def rootfind_asset_documents() -> Mapping[str, Mapping[str, Any]]:
    return {
        _FOUNDATION_ASSET_PATH: rootfind_foundation_asset_document(),
        _RESULT_OBJECT_PACK_ASSET_PATH: rootfind_result_object_pack_document(),
        _BENCHMARK_REFERENCE_ASSET_PATH: rootfind_benchmark_reference_package_document(),
        _TEMPLATE_BUNDLE_ASSET_PATH: rootfind_template_bundle_document(),
        _FOUNDATION_CONTRACT_ASSET_PATH: rootfind_foundation_contract_document(),
        _PUBLIC_SAMPLES_ASSET_PATH: rootfind_public_samples_document(),
        _WORKSPACE_ENTRY_ASSET_PATH: rootfind_workspace_entry_document(),
        _ACCEPTANCE_REPORT_ASSET_PATH: rootfind_acceptance_report_document(),
    }


def rootfind_write_asset(path: str | Path, value: Any, *, indent: int = 2) -> Path:
    output_path = Path(path)
    output_path.parent.mkdir(parents=True, exist_ok=True)
    payload = json.dumps(_plain_value(value), ensure_ascii=False, indent=indent) + "\n"
    output_path.write_text(payload, encoding="utf-8")
    return output_path


def rootfind_write_foundation_assets(
    root: str | Path | None = None,
    *,
    indent: int = 2,
) -> Tuple[Path, ...]:
    root_path = Path(root) if root is not None else _REPO_ROOT
    written_paths = []
    for relative_path, document in rootfind_asset_documents().items():
        written_paths.append(rootfind_write_asset(root_path / relative_path, document, indent=indent))
    return tuple(written_paths)


def rootfind_foundation_manifest() -> Mapping[str, Any]:
    return rootfind_foundation_packet().to_dict()


__all__ = [
    "HALA_ROOTFIND_FOUNDATION_PACKET",
    "HALA_ROOTFIND_SCHEMA_VERSION",
    "HALA_ROOTFIND_VERSION_TAG",
    "RootfindAcceptanceAxis",
    "RootfindAcceptanceGate",
    "RootfindAcceptanceReport",
    "RootfindBenchmarkReferencePack",
    "RootfindBenchmarkReferencePackage",
    "RootfindFormalObject",
    "RootfindFoundationPacket",
    "RootfindGateDimension",
    "RootfindGateResult",
    "RootfindHelpTemplateBundle",
    "RootfindObjectSemantics",
    "RootfindResultObjectPack",
    "RootfindScenarioSample",
    "RootfindStage",
    "RootfindTemplateAsset",
    "RootfindWorkspaceEntry",
    "rootfind_acceptance_axes",
    "rootfind_acceptance_gates",
    "rootfind_acceptance_report",
    "rootfind_acceptance_report_document",
    "rootfind_asset_documents",
    "rootfind_benchmark_reference_pack",
    "rootfind_benchmark_reference_pack_document",
    "rootfind_benchmark_reference_package",
    "rootfind_benchmark_reference_package_document",
    "rootfind_formal_objects",
    "rootfind_formal_object_semantics",
    "rootfind_foundation_asset_document",
    "rootfind_foundation_contract_document",
    "rootfind_foundation_manifest",
    "rootfind_foundation_packet",
    "rootfind_parameter_scan_snapshot_document",
    "rootfind_parameter_scan_replay_snapshot_document",
    "rootfind_public_samples",
    "rootfind_public_samples_document",
    "rootfind_result_object_pack",
    "rootfind_result_object_pack_document",
    "rootfind_help_template_bundle",
    "rootfind_help_template_bundle_document",
    "rootfind_template_assets",
    "rootfind_template_bundle_document",
    "rootfind_workspace_entry",
    "rootfind_workspace_entry_document",
    "rootfind_write_asset",
    "rootfind_write_foundation_assets",
]


RootfindBenchmarkReferencePack = RootfindBenchmarkReferencePackage
