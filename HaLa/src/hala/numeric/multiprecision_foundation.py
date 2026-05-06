"""Formal multiprecision foundation assets for the HaLa numeric surface."""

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
    DoubleDouble,
    PrecisionSession,
    PromotionCard,
    TrustedResult,
    multiprecision_backend_report,
)


HALA_MULTIPRECISION_FOUNDATION_PACKET = "P1-MULTIPRECISION-FOUNDATION-001"
HALA_MULTIPRECISION_SCHEMA_VERSION = 1
HALA_MULTIPRECISION_VERSION_TAG = "hala.numeric.multiprecision.foundation.v1"

_REPO_ROOT = hala_project_root(__file__)

_FORMAL_OBJECT_IDS = (
    "multiprecision_session_summary",
    "precision_switch_trace_archive",
    "promotion_strategy_card_record",
    "trusted_result_archive",
)

_WORKFLOW_BINDINGS = (
    "algorithm_error_budgeting",
    "numeric_execution_batch_dispatch",
    "result_interpretation_error_review",
)

_INTEGRATION_TARGETS = (
    "project_space",
    "data_catalog",
    "report_system",
)

_SERVED_ROLES = (
    "平台架构师",
    "性能工程师",
)

_PUBLIC_CAPABILITIES = (
    "hala.numeric.DoubleDouble",
    "hala.numeric.PrecisionSession",
    "hala.numeric.PrecisionSwitchTrace",
    "hala.numeric.PromotionCard",
    "hala.numeric.TrustedResult",
    "hala.numeric.multiprecision_backend_report",
    "hala.numeric.multiprecision_foundation_packet",
)

_INTERNAL_VALIDATION_CAPABILITIES = (
    "qd_arb_promotion_ladder",
    "mixed_precision_scheduler_lane",
    "wide_precision_proxy_lane",
)

_SHARED_FOUNDATION_DEPENDENCIES = {
    "数组张量与稀疏容器": "route session and archive carriers through the shared project-space and data-catalog contracts",
    "数值与特殊函数核心": "reuse double-double transcendental kernels and result-interpretation semantics",
    "线性代数与稀疏求解": "promotion strategies must remain consumable by solver selection and ill-conditioning diagnostics",
}

_WHOLE_MACHINE_ROUTE_PREFIXES = {
    "project_space": "hala://project/numeric/multiprecision",
    "data_catalog": "hala://data/numeric/multiprecision",
    "report_system": "hala://report/numeric/multiprecision",
}

_RESULT_OBJECT_PACK_ID = "multiprecision_result_object_pack"
_WORKSPACE_ENTRY_ID = "workspace_entry.numeric_multiprecision_foundation"

_FOUNDATION_ASSET_PATH = "rsrc/hala-numeric/assets/multiprecision_foundation_freeze.json"
_RESULT_OBJECT_PACK_ASSET_PATH = "rsrc/hala-numeric/packages/multiprecision_result_object_pack.json"
_PROJECT_PACKAGE_ASSET_PATH = "rsrc/hala-numeric/packages/multiprecision_project_engineering_package.json"
_FOUNDATION_CONTRACT_ASSET_PATH = "rsrc/hala-numeric/documentation/multiprecision_foundation_contract.json"
_TEMPLATE_BUNDLE_ASSET_PATH = "rsrc/hala-numeric/templates/multiprecision_workflow_templates.json"
_PUBLIC_SAMPLES_ASSET_PATH = "rsrc/hala-numeric/public_samples/multiprecision_public_samples.json"
_WORKSPACE_ENTRY_ASSET_PATH = "rsrc/hala-numeric/workspace_entry/multiprecision_workspace_entry.json"
_ACCEPTANCE_REPORT_ASSET_PATH = "rsrc/hala-numeric/acceptance_reports/multiprecision_foundation_freeze_regression.json"
_REPORT_ARCHIVE_ASSET_PATH = "rsrc/hala-numeric/reports/multiprecision_report_archive.json"
_ASSET_PATHS = (
    _FOUNDATION_ASSET_PATH,
    _RESULT_OBJECT_PACK_ASSET_PATH,
    _PROJECT_PACKAGE_ASSET_PATH,
    _FOUNDATION_CONTRACT_ASSET_PATH,
    _TEMPLATE_BUNDLE_ASSET_PATH,
    _PUBLIC_SAMPLES_ASSET_PATH,
    _WORKSPACE_ENTRY_ASSET_PATH,
    _ACCEPTANCE_REPORT_ASSET_PATH,
    _REPORT_ARCHIVE_ASSET_PATH,
)


class MultiprecisionStage(str, Enum):
    FOUNDATION_FREEZE = "foundation_freeze"


class MultiprecisionGateDimension(str, Enum):
    PERFORMANCE_CEILING = "performance_ceiling"
    MEMORY_ENVELOPE = "memory_envelope"
    ERROR_DIAGNOSTICS = "error_diagnostics"


@dataclass(frozen=True)
class MultiprecisionTransitionEvent:
    event_index: int
    from_precision: str
    to_precision: str
    reason: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MultiprecisionSessionSummary:
    session_id: str
    initial_precision: str
    final_precision: str
    promotion_policy: str
    error_budget_digits: int
    operation_count: int
    trace_count: int
    lifecycle_stage: str
    project_package_id: str
    report_archive_id: str
    workspace_route: str
    backend_ready: bool
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class PrecisionSwitchTraceArchive:
    trace_id: str
    current_precision: str
    event_count: int
    events: Tuple[MultiprecisionTransitionEvent, ...]
    monotonic_order: bool
    replay_ready: bool
    task_route: str
    report_archive_id: str
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class PromotionDecisionExample:
    case_id: str
    digits_lost: float
    condition_number: float
    suggested_precision: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class PromotionStrategyCardRecord:
    card_id: str
    policy: str
    max_precision: str
    current_precision: str
    loss_threshold: float
    condition_threshold: float
    promotions_done: int
    demotions_done: int
    decision_examples: Tuple[PromotionDecisionExample, ...]
    allowed_internal_paths: Tuple[str, ...]
    project_package_id: str
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TrustedResultArchive:
    archive_id: str
    value_f64: float
    value_dd_hi: float
    value_dd_lo: float
    computed_at: str
    estimated_error: float
    reliable_digits: int
    verified: bool
    reference_label: str
    provenance_tag: str
    data_catalog_route: str
    report_archive_id: str
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MultiprecisionFormalObject:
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
class MultiprecisionObjectSemantics:
    object_id: str
    semantic_scope: str
    project_route: str
    data_route: str
    report_route: str
    workflow_bindings: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MultiprecisionAcceptanceAxis:
    axis_id: str
    summary: str
    quantitative: bool
    frozen_in_stage: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MultiprecisionRouteContract:
    route_id: str
    target_surface: str
    required_objects: Tuple[str, ...]
    asset_bundle: str
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MultiprecisionTemplateAsset:
    asset_id: str
    workflow: str
    summary: str
    asset_bundle: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MultiprecisionAcceptanceGate:
    gate_id: str
    dimension: MultiprecisionGateDimension
    threshold: Mapping[str, Any]
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MultiprecisionGateResult:
    gate_id: str
    dimension: MultiprecisionGateDimension
    passed: bool
    measured: Mapping[str, Any]
    threshold: Mapping[str, Any]
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MultiprecisionAcceptanceReport:
    passed: bool
    performance_pass: bool
    memory_pass: bool
    diagnostics_pass: bool
    gate_results: Tuple[MultiprecisionGateResult, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MultiprecisionScenarioSample:
    sample_id: str
    user_role: str
    workflow: str
    summary: str
    frozen_objects: Tuple[str, ...]
    expected_precision_path: Tuple[str, ...]
    project_package_id: str
    report_archive_id: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MultiprecisionResultObjectPack:
    pack_id: str
    formal_objects: Tuple[str, ...]
    carrier_routes: Mapping[str, str]
    project_package_id: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MultiprecisionWorkspaceEntry:
    entry_id: str
    integration_targets: Tuple[str, ...]
    formal_object_entry_routes: Mapping[str, Mapping[str, str]]
    route_contracts: Tuple[MultiprecisionRouteContract, ...]
    template_assets: Tuple[str, ...]
    public_sample_packages: Tuple[str, ...]
    project_package_ids: Tuple[str, ...]
    report_archive_ids: Tuple[str, ...]
    public_sample_ids: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MultiprecisionProjectEngineeringPackage:
    package_id: str
    formal_objects: Tuple[str, ...]
    workflow_bindings: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    scheduler_route: str
    data_catalog_route: str
    public_sample_ids: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MultiprecisionReportArchive:
    archive_id: str
    report_system_route: str
    archived_formal_objects: Tuple[str, ...]
    trusted_result_archive_id: str
    switch_trace_archive_id: str
    acceptance_gate_ids: Tuple[str, ...]
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MultiprecisionFoundationPacket:
    packet: str
    stage: MultiprecisionStage
    schema_version: int
    version_tag: str
    formal_objects: Tuple[str, ...]
    formal_object_catalog: Tuple[MultiprecisionFormalObject, ...]
    formal_object_semantics: Tuple[MultiprecisionObjectSemantics, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    workflow_bindings: Tuple[str, ...]
    shared_foundation_dependencies: Mapping[str, str]
    served_roles: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    whole_machine_routes: Mapping[str, str]
    acceptance_axes: Tuple[MultiprecisionAcceptanceAxis, ...]
    route_contracts: Tuple[MultiprecisionRouteContract, ...]
    template_assets: Tuple[MultiprecisionTemplateAsset, ...]
    public_sample_packages: Tuple[str, ...]
    session_summary: MultiprecisionSessionSummary
    switch_trace_archive: PrecisionSwitchTraceArchive
    promotion_strategy_card: PromotionStrategyCardRecord
    trusted_result_archive: TrustedResultArchive
    result_object_pack: MultiprecisionResultObjectPack
    project_engineering_package: MultiprecisionProjectEngineeringPackage
    report_archive: MultiprecisionReportArchive
    workspace_entry: MultiprecisionWorkspaceEntry
    public_samples: Tuple[MultiprecisionScenarioSample, ...]
    acceptance_gates: Tuple[MultiprecisionAcceptanceGate, ...]
    acceptance_report: MultiprecisionAcceptanceReport | None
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


def _warning(code: str, message: str, **context: Any) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=DiagnosticSeverity.WARNING, message=message, context=context)


def _runtime_probe() -> tuple[Dict[str, Any], Tuple[DiagnosticRecord, ...]]:
    backend = multiprecision_backend_report()
    diagnostics = []
    data: Dict[str, Any] = {
        "backend_report": backend,
        "dd_core_ready": bool(backend["dd_core_ready"]),
        "dd_advanced_ready": bool(backend["dd_advanced_ready"]),
        "extended_ladder_ready": bool(backend["extended_promotion_ladder_ready"]),
        "public_objects": tuple(str(item) for item in backend["public_objects"]),
    }

    try:
        session = PrecisionSession("f64", "always")
        data["session_path"] = (
            session.active_precision,
            session.promote("loss_of_digits"),
            session.promote("ill_conditioned"),
            session.promote("catastrophic"),
            session.demote("stabilized"),
            session.demote("restored"),
            session.demote("at_floor"),
        )
        data["trace_count"] = len(session.trace)
        data["operation_count"] = session.operation_count
        data["trace_events"] = tuple(
            {
                "from_precision": event.from_precision,
                "to_precision": event.to_precision,
                "reason": event.reason,
            }
            for event in session.trace
        )
    except Exception as exc:
        diagnostics.append(
            _warning(
                "HALA_MULTIPRECISION_SESSION_PROBE_FAILED",
                "multiprecision session probe could not be completed",
                error=str(exc),
            )
        )

    try:
        card = PromotionCard("on_ill", "arb")
        data["card_path"] = (
            card.check(0.0, 1.0),
            card.check(5.0, 1.0),
            card.check(0.0, 1.0e12),
            card.check(8.0, 1.0e12),
        )
    except Exception as exc:
        diagnostics.append(
            _warning(
                "HALA_MULTIPRECISION_CARD_PROBE_FAILED",
                "promotion strategy probe could not be completed",
                error=str(exc),
            )
        )

    try:
        trusted = TrustedResult.from_dd(DoubleDouble.pi(), 1.0e-20)
        trusted.verify(DoubleDouble.pi())
        pi_value = DoubleDouble.pi().to_float()
        data["trusted_verified"] = bool(trusted.verified)
        data["trusted_digits"] = int(trusted.reliable_digits)
        data["trusted_estimated_error"] = float(trusted.estimated_error)
        data["dd_pi_abs_error"] = abs(pi_value - math.pi)
    except Exception as exc:
        diagnostics.append(
            _warning(
                "HALA_MULTIPRECISION_TRUSTED_RESULT_PROBE_FAILED",
                "trusted-result verification probe could not be completed",
                error=str(exc),
            )
        )

    return data, tuple(diagnostics)


def multiprecision_formal_objects() -> Tuple[MultiprecisionFormalObject, ...]:
    return (
        MultiprecisionFormalObject(
            object_id="multiprecision_session_summary",
            display_name="高精度会话说明",
            public_object="hala.numeric.MultiprecisionSessionSummary",
            summary="freeze session-level precision policy, lifecycle stage, error-budget contract, and whole-machine routes as a stable engineering object",
            version_semantics="session identity, lifecycle fields, and project/report routes are frozen during foundation_freeze",
            workflow_bindings=("algorithm_error_budgeting", "numeric_execution_batch_dispatch"),
            integration_targets=_INTEGRATION_TARGETS,
        ),
        MultiprecisionFormalObject(
            object_id="precision_switch_trace_archive",
            display_name="多精度切换轨迹",
            public_object="hala.numeric.PrecisionSwitchTraceArchive",
            summary="record promotion and demotion order, reasons, and replay-ready transition evidence for batch execution and post-run review",
            version_semantics="transition ordering, reason semantics, and replay-ready archive fields are frozen during foundation_freeze",
            workflow_bindings=("numeric_execution_batch_dispatch", "result_interpretation_error_review"),
            integration_targets=_INTEGRATION_TARGETS,
        ),
        MultiprecisionFormalObject(
            object_id="promotion_strategy_card_record",
            display_name="精度晋升策略卡",
            public_object="hala.numeric.PromotionStrategyCardRecord",
            summary="freeze the rules that decide when f64 promotes to dd/qd/arb and when the workflow returns to a lower precision tier",
            version_semantics="policy names, threshold meanings, and promotion-ladder examples are frozen during foundation_freeze",
            workflow_bindings=("algorithm_error_budgeting", "numeric_execution_batch_dispatch"),
            integration_targets=("project_space", "data_catalog"),
        ),
        MultiprecisionFormalObject(
            object_id="trusted_result_archive",
            display_name="可信结果归档",
            public_object="hala.numeric.TrustedResultArchive",
            summary="archive a verified high-precision result together with provenance, comparison label, and report/data routes",
            version_semantics="verified flag, reliable-digit meaning, and provenance/report routes are frozen during foundation_freeze",
            workflow_bindings=("numeric_execution_batch_dispatch", "result_interpretation_error_review"),
            integration_targets=_INTEGRATION_TARGETS,
        ),
    )


def multiprecision_formal_object_semantics() -> Tuple[MultiprecisionObjectSemantics, ...]:
    return tuple(
        MultiprecisionObjectSemantics(
            object_id=object_id,
            semantic_scope=display_name,
            project_route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['project_space']}/{object_id}",
            data_route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['data_catalog']}/{object_id}",
            report_route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['report_system']}/{object_id}",
            workflow_bindings=bindings,
        )
        for object_id, display_name, bindings in (
            ("multiprecision_session_summary", "高精度会话说明", ("algorithm_error_budgeting", "numeric_execution_batch_dispatch")),
            ("precision_switch_trace_archive", "多精度切换轨迹", ("numeric_execution_batch_dispatch", "result_interpretation_error_review")),
            ("promotion_strategy_card_record", "精度晋升策略卡", ("algorithm_error_budgeting", "numeric_execution_batch_dispatch")),
            ("trusted_result_archive", "可信结果归档", ("numeric_execution_batch_dispatch", "result_interpretation_error_review")),
        )
    )


def multiprecision_acceptance_axes() -> Tuple[MultiprecisionAcceptanceAxis, ...]:
    return (
        MultiprecisionAcceptanceAxis("functionality", "formal objects remain loadable, routable, and usable on the public numeric surface", False, MultiprecisionStage.FOUNDATION_FREEZE.value),
        MultiprecisionAcceptanceAxis("numerical_stability", "trusted results and double-double reference behavior stay stable across source-backed replays", False, MultiprecisionStage.FOUNDATION_FREEZE.value),
        MultiprecisionAcceptanceAxis("performance_ceiling", "native DD core and advanced exports stay promotable only behind quantified gates", True, MultiprecisionStage.FOUNDATION_FREEZE.value),
        MultiprecisionAcceptanceAxis("memory_envelope", "session summaries and switch traces stay bounded and replayable", True, MultiprecisionStage.FOUNDATION_FREEZE.value),
        MultiprecisionAcceptanceAxis("error_diagnostics", "promotion reasons, verification status, and archive provenance remain auditable", True, MultiprecisionStage.FOUNDATION_FREEZE.value),
        MultiprecisionAcceptanceAxis("documentation_usability", "contract and sample bundles explain formal-object usage without requiring runtime internals", False, MultiprecisionStage.FOUNDATION_FREEZE.value),
        MultiprecisionAcceptanceAxis("integration_readiness", "project space, data catalog, and report system routes stay aligned to the same formal objects", False, MultiprecisionStage.FOUNDATION_FREEZE.value),
        MultiprecisionAcceptanceAxis("version_maintainability", "formal-object ids and packet semantics remain stable until an explicit version-tag promotion", False, MultiprecisionStage.FOUNDATION_FREEZE.value),
    )


def multiprecision_route_contracts() -> Tuple[MultiprecisionRouteContract, ...]:
    return (
        MultiprecisionRouteContract(
            route_id="multiprecision_project_space_contract",
            target_surface="project_space",
            required_objects=_FORMAL_OBJECT_IDS,
            asset_bundle="project_package.multiprecision_foundation",
            summary="project space must persist the session summary, switch trace, promotion card, and trusted archive as versioned engineering nodes",
        ),
        MultiprecisionRouteContract(
            route_id="multiprecision_data_catalog_contract",
            target_surface="data_catalog",
            required_objects=_FORMAL_OBJECT_IDS,
            asset_bundle="project_package.multiprecision_foundation",
            summary="data catalog must index precision-switch provenance, promotion triggers, and trusted-result evidence for replay and audit queries",
        ),
        MultiprecisionRouteContract(
            route_id="multiprecision_report_system_contract",
            target_surface="report_system",
            required_objects=("precision_switch_trace_archive", "trusted_result_archive"),
            asset_bundle="report_archive.multiprecision_foundation",
            summary="report system must consume trace and trusted-result carriers together so review reports keep promotion reasons aligned with final evidence",
        ),
    )


def multiprecision_template_assets() -> Tuple[MultiprecisionTemplateAsset, ...]:
    return (
        MultiprecisionTemplateAsset(
            asset_id="multiprecision_enterprise_batch_template",
            workflow="numeric_execution_batch_dispatch",
            summary="freeze the enterprise batch template that promotes precision only when promotion-card evidence and trace replay justify the cost",
            asset_bundle="project_package.multiprecision_foundation",
        ),
        MultiprecisionTemplateAsset(
            asset_id="multiprecision_interactive_review_template",
            workflow="result_interpretation_error_review",
            summary="freeze the interactive review template that pairs trusted-result evidence with the switch-trace archive for report delivery",
            asset_bundle="report_archive.multiprecision_foundation",
        ),
    )


def multiprecision_session_summary() -> MultiprecisionSessionSummary:
    probe, diagnostics = _runtime_probe()
    session_path = tuple(str(item) for item in probe.get("session_path", ("f64",)))
    final_precision = session_path[-1] if session_path else "f64"
    return MultiprecisionSessionSummary(
        session_id="session.numeric.multiprecision.foundation",
        initial_precision=session_path[0] if session_path else "f64",
        final_precision=final_precision,
        promotion_policy="always",
        error_budget_digits=12,
        operation_count=int(probe.get("operation_count", 0)),
        trace_count=int(probe.get("trace_count", 0)),
        lifecycle_stage=MultiprecisionStage.FOUNDATION_FREEZE.value,
        project_package_id="project_package.multiprecision_foundation",
        report_archive_id="report_archive.multiprecision_foundation",
        workspace_route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['project_space']}/session-summary",
        backend_ready=bool(probe.get("dd_core_ready", False)),
        diagnostics=diagnostics,
    )


def precision_switch_trace_archive() -> PrecisionSwitchTraceArchive:
    probe, diagnostics = _runtime_probe()
    raw_events = tuple(probe.get("trace_events", ()))
    events = tuple(
        MultiprecisionTransitionEvent(
            event_index=index,
            from_precision=str(item.get("from_precision", "f64")),
            to_precision=str(item.get("to_precision", "f64")),
            reason=str(item.get("reason", "")),
        )
        for index, item in enumerate(raw_events)
    )
    return PrecisionSwitchTraceArchive(
        trace_id="trace.numeric.multiprecision.foundation",
        current_precision=events[-1].to_precision if events else "f64",
        event_count=len(events),
        events=events,
        monotonic_order=bool(events) or int(probe.get("trace_count", 0)) == 0,
        replay_ready=bool(events),
        task_route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['data_catalog']}/precision-switch-trace",
        report_archive_id="report_archive.multiprecision_foundation",
        diagnostics=diagnostics,
    )


def promotion_strategy_card_record() -> PromotionStrategyCardRecord:
    probe, diagnostics = _runtime_probe()
    decision_path = tuple(str(item) for item in probe.get("card_path", ("f64", "dd", "qd", "arb")))
    examples = (
        PromotionDecisionExample("baseline", 0.0, 1.0, decision_path[0]),
        PromotionDecisionExample("loss_trigger", 5.0, 1.0, decision_path[min(1, len(decision_path) - 1)]),
        PromotionDecisionExample("ill_conditioned_trigger", 0.0, 1.0e12, decision_path[min(2, len(decision_path) - 1)]),
        PromotionDecisionExample("catastrophic_trigger", 8.0, 1.0e12, decision_path[-1]),
    )
    return PromotionStrategyCardRecord(
        card_id="card.numeric.multiprecision.foundation",
        policy="on_ill",
        max_precision="arb",
        current_precision=decision_path[-1],
        loss_threshold=4.0,
        condition_threshold=1.0e8,
        promotions_done=max(0, len(decision_path) - 1),
        demotions_done=0,
        decision_examples=examples,
        allowed_internal_paths=_INTERNAL_VALIDATION_CAPABILITIES,
        project_package_id="project_package.multiprecision_foundation",
        diagnostics=diagnostics,
    )


def trusted_result_archive() -> TrustedResultArchive:
    diagnostics = []
    try:
        trusted = TrustedResult.from_dd(DoubleDouble.pi(), 1.0e-20)
        trusted.verify(DoubleDouble.pi())
        dd_value = trusted.value_dd
        return TrustedResultArchive(
            archive_id="archive.numeric.multiprecision.trusted-pi",
            value_f64=float(trusted.value),
            value_dd_hi=float(dd_value.hi),
            value_dd_lo=float(dd_value.lo),
            computed_at=str(trusted.computed_at),
            estimated_error=float(trusted.estimated_error),
            reliable_digits=int(trusted.reliable_digits),
            verified=bool(trusted.verified),
            reference_label="double_double_pi",
            provenance_tag="foundation_freeze_reference_replay",
            data_catalog_route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['data_catalog']}/trusted-result-archive",
            report_archive_id="report_archive.multiprecision_foundation",
            diagnostics=tuple(diagnostics),
        )
    except Exception as exc:
        diagnostics.append(
            _warning(
                "HALA_MULTIPRECISION_TRUSTED_ARCHIVE_BUILD_FAILED",
                "trusted result archive had to fall back to a semantic placeholder",
                error=str(exc),
            )
        )
        return TrustedResultArchive(
            archive_id="archive.numeric.multiprecision.trusted-placeholder",
            value_f64=math.pi,
            value_dd_hi=math.pi,
            value_dd_lo=0.0,
            computed_at="dd",
            estimated_error=0.0,
            reliable_digits=31,
            verified=False,
            reference_label="double_double_pi",
            provenance_tag="foundation_freeze_placeholder",
            data_catalog_route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['data_catalog']}/trusted-result-archive",
            report_archive_id="report_archive.multiprecision_foundation",
            diagnostics=tuple(diagnostics),
        )


def multiprecision_result_object_pack() -> MultiprecisionResultObjectPack:
    carrier_routes = {
        object_id: f"{_WHOLE_MACHINE_ROUTE_PREFIXES['project_space']}/result-pack/{object_id}"
        for object_id in _FORMAL_OBJECT_IDS
    }
    return MultiprecisionResultObjectPack(
        pack_id=_RESULT_OBJECT_PACK_ID,
        formal_objects=_FORMAL_OBJECT_IDS,
        carrier_routes=carrier_routes,
        project_package_id="project_package.multiprecision_foundation",
    )


def multiprecision_workspace_entry() -> MultiprecisionWorkspaceEntry:
    return MultiprecisionWorkspaceEntry(
        entry_id=_WORKSPACE_ENTRY_ID,
        integration_targets=_INTEGRATION_TARGETS,
        formal_object_entry_routes={
            target: {
                object_id: f"{_WHOLE_MACHINE_ROUTE_PREFIXES[target]}/{object_id}"
                for object_id in _FORMAL_OBJECT_IDS
            }
            for target in _INTEGRATION_TARGETS
        },
        route_contracts=multiprecision_route_contracts(),
        template_assets=tuple(asset.asset_id for asset in multiprecision_template_assets()),
        public_sample_packages=("multiprecision_public_samples",),
        project_package_ids=("project_package.multiprecision_foundation",),
        report_archive_ids=("report_archive.multiprecision_foundation",),
        public_sample_ids=(
            "enterprise_batch_precision_promotion",
            "interactive_precision_review",
        ),
    )


def multiprecision_project_engineering_package() -> MultiprecisionProjectEngineeringPackage:
    return MultiprecisionProjectEngineeringPackage(
        package_id="project_package.multiprecision_foundation",
        formal_objects=_FORMAL_OBJECT_IDS,
        workflow_bindings=_WORKFLOW_BINDINGS,
        integration_targets=_INTEGRATION_TARGETS,
        scheduler_route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['project_space']}/batch-dispatch",
        data_catalog_route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['data_catalog']}/project-package",
        public_sample_ids=(
            "enterprise_batch_precision_promotion",
            "interactive_precision_review",
        ),
    )


def multiprecision_report_archive() -> MultiprecisionReportArchive:
    return MultiprecisionReportArchive(
        archive_id="report_archive.multiprecision_foundation",
        report_system_route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['report_system']}/foundation-archive",
        archived_formal_objects=_FORMAL_OBJECT_IDS,
        trusted_result_archive_id="archive.numeric.multiprecision.trusted-pi",
        switch_trace_archive_id="trace.numeric.multiprecision.foundation",
        acceptance_gate_ids=tuple(gate.gate_id for gate in multiprecision_acceptance_gates()),
        summary="freeze the project-space replay, data-catalog trace, trusted-result evidence, and acceptance report into a report-ready archive for Topic 03",
    )


def multiprecision_public_samples() -> Tuple[MultiprecisionScenarioSample, ...]:
    return (
        MultiprecisionScenarioSample(
            sample_id="enterprise_batch_precision_promotion",
            user_role="性能工程师",
            workflow="numeric_execution_batch_dispatch",
            summary="promote a batch execution from f64 through dd/qd/arb only when the promotion card and session trace justify the extra cost",
            frozen_objects=_FORMAL_OBJECT_IDS,
            expected_precision_path=("f64", "dd", "qd", "arb"),
            project_package_id="project_package.multiprecision_foundation",
            report_archive_id="report_archive.multiprecision_foundation",
        ),
        MultiprecisionScenarioSample(
            sample_id="interactive_precision_review",
            user_role="平台架构师",
            workflow="result_interpretation_error_review",
            summary="inspect the trusted-result archive and the replayable precision-switch trace while tuning the promotion strategy card for a sensitive workflow",
            frozen_objects=_FORMAL_OBJECT_IDS,
            expected_precision_path=("f64", "dd", "f64"),
            project_package_id="project_package.multiprecision_foundation",
            report_archive_id="report_archive.multiprecision_foundation",
        ),
    )


def multiprecision_acceptance_gates() -> Tuple[MultiprecisionAcceptanceGate, ...]:
    return (
        MultiprecisionAcceptanceGate(
            gate_id="dd_native_surface_gate",
            dimension=MultiprecisionGateDimension.PERFORMANCE_CEILING,
            threshold={
                "dd_core_ready": True,
                "dd_advanced_ready": True,
                "max_pi_abs_error": 1.0e-15,
            },
            summary="foundation_freeze requires the native double-double surface and advanced transcendental exports to remain available on the default path",
        ),
        MultiprecisionAcceptanceGate(
            gate_id="session_trace_envelope_gate",
            dimension=MultiprecisionGateDimension.MEMORY_ENVELOPE,
            threshold={
                "max_trace_entries": 6,
                "operation_trace_ratio": "1:1",
                "final_precision": "f64",
            },
            summary="session summaries and trace archives must stay bounded, replay-ready, and capable of returning to the base precision tier",
        ),
        MultiprecisionAcceptanceGate(
            gate_id="trusted_archive_diagnostics_gate",
            dimension=MultiprecisionGateDimension.ERROR_DIAGNOSTICS,
            threshold={
                "verified": True,
                "min_reliable_digits": 31,
                "required_trace_reasons": (
                    "loss_of_digits",
                    "ill_conditioned",
                    "catastrophic",
                    "stabilized",
                    "restored",
                    "at_floor",
                ),
            },
            summary="trusted results, promotion reasons, and replay metadata must stay auditable as formal diagnostic carriers",
        ),
    )


def multiprecision_acceptance_report() -> MultiprecisionAcceptanceReport:
    probe, diagnostics = _runtime_probe()
    gates = multiprecision_acceptance_gates()
    session_path = tuple(str(item) for item in probe.get("session_path", ()))
    trace_events = tuple(probe.get("trace_events", ()))
    trace_reasons = tuple(str(item.get("reason", "")) for item in trace_events)

    gate_results = (
        MultiprecisionGateResult(
            gate_id=gates[0].gate_id,
            dimension=gates[0].dimension,
            passed=bool(probe.get("dd_core_ready")) and bool(probe.get("dd_advanced_ready")) and float(probe.get("dd_pi_abs_error", 1.0)) <= 1.0e-15,
            measured={
                "dd_core_ready": bool(probe.get("dd_core_ready", False)),
                "dd_advanced_ready": bool(probe.get("dd_advanced_ready", False)),
                "pi_abs_error": float(probe.get("dd_pi_abs_error", 1.0)),
            },
            threshold=gates[0].threshold,
            summary=gates[0].summary,
        ),
        MultiprecisionGateResult(
            gate_id=gates[1].gate_id,
            dimension=gates[1].dimension,
            passed=(
                int(probe.get("trace_count", -1)) == int(probe.get("operation_count", -2))
                and int(probe.get("trace_count", 99)) <= 6
                and bool(session_path)
                and session_path[-1] == "f64"
            ),
            measured={
                "trace_count": int(probe.get("trace_count", 0)),
                "operation_count": int(probe.get("operation_count", 0)),
                "final_precision": session_path[-1] if session_path else "unknown",
            },
            threshold=gates[1].threshold,
            summary=gates[1].summary,
        ),
        MultiprecisionGateResult(
            gate_id=gates[2].gate_id,
            dimension=gates[2].dimension,
            passed=bool(probe.get("trusted_verified")) and int(probe.get("trusted_digits", 0)) >= 31 and trace_reasons == gates[2].threshold["required_trace_reasons"],
            measured={
                "trusted_verified": bool(probe.get("trusted_verified", False)),
                "trusted_digits": int(probe.get("trusted_digits", 0)),
                "trace_reasons": trace_reasons,
            },
            threshold=gates[2].threshold,
            summary=gates[2].summary,
        ),
    )

    if all(result.passed for result in gate_results):
        diagnostics = diagnostics + (
            _info(
                "HALA_MULTIPRECISION_FOUNDATION_FROZEN",
                "multiprecision foundation packet freezes session, trace, strategy-card, and trusted-archive carriers for Topic 03",
                formal_objects=len(_FORMAL_OBJECT_IDS),
                workflows=len(_WORKFLOW_BINDINGS),
                integration_targets=len(_INTEGRATION_TARGETS),
            ),
        )

    return MultiprecisionAcceptanceReport(
        passed=all(result.passed for result in gate_results),
        performance_pass=gate_results[0].passed,
        memory_pass=gate_results[1].passed,
        diagnostics_pass=gate_results[2].passed,
        gate_results=gate_results,
        diagnostics=diagnostics,
    )


def multiprecision_foundation_packet() -> MultiprecisionFoundationPacket:
    backend = python_surface_backend_packet(
        "numeric_multiprecision",
        (
            "double_double",
            "precision_promotion",
            "trusted_archive",
        ),
    )
    packet = MultiprecisionFoundationPacket(
        packet=HALA_MULTIPRECISION_FOUNDATION_PACKET,
        stage=MultiprecisionStage.FOUNDATION_FREEZE,
        schema_version=HALA_MULTIPRECISION_SCHEMA_VERSION,
        version_tag=HALA_MULTIPRECISION_VERSION_TAG,
        formal_objects=_FORMAL_OBJECT_IDS,
        formal_object_catalog=multiprecision_formal_objects(),
        formal_object_semantics=multiprecision_formal_object_semantics(),
        public_capabilities=_PUBLIC_CAPABILITIES,
        internal_validation_capabilities=_INTERNAL_VALIDATION_CAPABILITIES,
        workflow_bindings=_WORKFLOW_BINDINGS,
        shared_foundation_dependencies=_SHARED_FOUNDATION_DEPENDENCIES,
        served_roles=_SERVED_ROLES,
        integration_targets=_INTEGRATION_TARGETS,
        whole_machine_routes=_WHOLE_MACHINE_ROUTE_PREFIXES,
        acceptance_axes=multiprecision_acceptance_axes(),
        route_contracts=multiprecision_route_contracts(),
        template_assets=multiprecision_template_assets(),
        public_sample_packages=("multiprecision_public_samples",),
        session_summary=multiprecision_session_summary(),
        switch_trace_archive=precision_switch_trace_archive(),
        promotion_strategy_card=promotion_strategy_card_record(),
        trusted_result_archive=trusted_result_archive(),
        result_object_pack=multiprecision_result_object_pack(),
        project_engineering_package=multiprecision_project_engineering_package(),
        report_archive=multiprecision_report_archive(),
        workspace_entry=multiprecision_workspace_entry(),
        public_samples=multiprecision_public_samples(),
        acceptance_gates=multiprecision_acceptance_gates(),
        acceptance_report=None,
        asset_paths=_ASSET_PATHS,
        surface_packet=backend,
        diagnostics=backend.diagnostics,
    )
    report = multiprecision_acceptance_report()
    return replace(packet, acceptance_report=report, diagnostics=packet.diagnostics + report.diagnostics)


def multiprecision_foundation_asset_document() -> Mapping[str, Any]:
    return multiprecision_foundation_packet().to_dict()


def multiprecision_result_object_pack_document() -> Mapping[str, Any]:
    return multiprecision_result_object_pack().to_dict()


def multiprecision_project_engineering_package_document() -> Mapping[str, Any]:
    return multiprecision_project_engineering_package().to_dict()


def multiprecision_workspace_entry_document() -> Mapping[str, Any]:
    return multiprecision_workspace_entry().to_dict()


def multiprecision_public_samples_document() -> Mapping[str, Any]:
    return {
        "sample_bundle": "multiprecision_public_samples",
        "stage": MultiprecisionStage.FOUNDATION_FREEZE.value,
        "samples": [sample.to_dict() for sample in multiprecision_public_samples()],
    }


def multiprecision_template_bundle_document() -> Mapping[str, Any]:
    return {
        "template_bundle": "multiprecision_workflow_templates",
        "stage": MultiprecisionStage.FOUNDATION_FREEZE.value,
        "templates": [asset.to_dict() for asset in multiprecision_template_assets()],
    }


def multiprecision_acceptance_report_document() -> Mapping[str, Any]:
    return multiprecision_acceptance_report().to_dict()


def multiprecision_report_archive_document() -> Mapping[str, Any]:
    return multiprecision_report_archive().to_dict()


def multiprecision_foundation_contract_document() -> Mapping[str, Any]:
    return {
        "document_id": "multiprecision_foundation_contract",
        "stage": MultiprecisionStage.FOUNDATION_FREEZE.value,
        "version_tag": HALA_MULTIPRECISION_VERSION_TAG,
        "formal_objects": list(_FORMAL_OBJECT_IDS),
        "workflow_bindings": list(_WORKFLOW_BINDINGS),
        "integration_targets": list(_INTEGRATION_TARGETS),
        "public_capabilities": list(_PUBLIC_CAPABILITIES),
        "internal_validation_capabilities": list(_INTERNAL_VALIDATION_CAPABILITIES),
        "served_roles": list(_SERVED_ROLES),
        "shared_foundation_dependencies": dict(_SHARED_FOUNDATION_DEPENDENCIES),
        "whole_machine_routes": dict(_WHOLE_MACHINE_ROUTE_PREFIXES),
        "formal_object_catalog": [item.to_dict() for item in multiprecision_formal_objects()],
        "formal_object_semantics": [item.to_dict() for item in multiprecision_formal_object_semantics()],
        "route_contracts": [item.to_dict() for item in multiprecision_route_contracts()],
        "template_assets": [item.to_dict() for item in multiprecision_template_assets()],
        "acceptance_gates": [item.to_dict() for item in multiprecision_acceptance_gates()],
        "acceptance_axes": [item.to_dict() for item in multiprecision_acceptance_axes()],
        "project_engineering_package": multiprecision_project_engineering_package().to_dict(),
        "report_archive": multiprecision_report_archive().to_dict(),
        "public_samples": [item.to_dict() for item in multiprecision_public_samples()],
        "formal_processes": [
            {
                "process_id": "multiprecision_foundation_asset_writeback",
                "entrypoint": "hala.numeric.multiprecision_write_foundation_assets",
                "summary": "write the generated foundation packet, result-object pack, project package, contract, public samples, workspace entry, report archive, and acceptance report back into rsrc/hala-numeric",
                "stage": MultiprecisionStage.FOUNDATION_FREEZE.value,
            }
        ],
    }


def multiprecision_asset_documents() -> Mapping[str, Mapping[str, Any]]:
    return {
        _FOUNDATION_ASSET_PATH: multiprecision_foundation_asset_document(),
        _RESULT_OBJECT_PACK_ASSET_PATH: multiprecision_result_object_pack_document(),
        _PROJECT_PACKAGE_ASSET_PATH: multiprecision_project_engineering_package_document(),
        _FOUNDATION_CONTRACT_ASSET_PATH: multiprecision_foundation_contract_document(),
        _TEMPLATE_BUNDLE_ASSET_PATH: multiprecision_template_bundle_document(),
        _PUBLIC_SAMPLES_ASSET_PATH: multiprecision_public_samples_document(),
        _WORKSPACE_ENTRY_ASSET_PATH: multiprecision_workspace_entry_document(),
        _ACCEPTANCE_REPORT_ASSET_PATH: multiprecision_acceptance_report_document(),
        _REPORT_ARCHIVE_ASSET_PATH: multiprecision_report_archive_document(),
    }


def multiprecision_write_asset(path: str | Path, value: Any, *, indent: int = 2) -> Path:
    output_path = Path(path)
    output_path.parent.mkdir(parents=True, exist_ok=True)
    payload = json.dumps(_plain_value(value), ensure_ascii=False, indent=indent) + "\n"
    output_path.write_text(payload, encoding="utf-8")
    return output_path


def multiprecision_write_foundation_assets(
    root: str | Path | None = None,
    *,
    indent: int = 2,
) -> Tuple[Path, ...]:
    root_path = Path(root) if root is not None else _REPO_ROOT
    written_paths = []
    for relative_path, document in multiprecision_asset_documents().items():
        written_paths.append(multiprecision_write_asset(root_path / relative_path, document, indent=indent))
    return tuple(written_paths)


def multiprecision_foundation_manifest() -> Mapping[str, Any]:
    return multiprecision_foundation_packet().to_dict()


__all__ = [
    "HALA_MULTIPRECISION_FOUNDATION_PACKET",
    "HALA_MULTIPRECISION_SCHEMA_VERSION",
    "HALA_MULTIPRECISION_VERSION_TAG",
    "MultiprecisionAcceptanceGate",
    "MultiprecisionAcceptanceReport",
    "MultiprecisionFoundationPacket",
    "MultiprecisionFormalObject",
    "MultiprecisionObjectSemantics",
    "MultiprecisionRouteContract",
    "MultiprecisionGateDimension",
    "MultiprecisionGateResult",
    "MultiprecisionProjectEngineeringPackage",
    "MultiprecisionResultObjectPack",
    "MultiprecisionReportArchive",
    "MultiprecisionScenarioSample",
    "MultiprecisionSessionSummary",
    "MultiprecisionStage",
    "MultiprecisionTemplateAsset",
    "MultiprecisionTransitionEvent",
    "MultiprecisionWorkspaceEntry",
    "MultiprecisionAcceptanceAxis",
    "PrecisionSwitchTraceArchive",
    "PromotionDecisionExample",
    "PromotionStrategyCardRecord",
    "TrustedResultArchive",
    "multiprecision_acceptance_gates",
    "multiprecision_acceptance_report",
    "multiprecision_acceptance_report_document",
    "multiprecision_asset_documents",
    "multiprecision_acceptance_axes",
    "multiprecision_formal_objects",
    "multiprecision_formal_object_semantics",
    "multiprecision_foundation_asset_document",
    "multiprecision_foundation_contract_document",
    "multiprecision_foundation_manifest",
    "multiprecision_foundation_packet",
    "multiprecision_project_engineering_package",
    "multiprecision_project_engineering_package_document",
    "multiprecision_public_samples",
    "multiprecision_public_samples_document",
    "multiprecision_route_contracts",
    "multiprecision_report_archive",
    "multiprecision_report_archive_document",
    "multiprecision_result_object_pack",
    "multiprecision_result_object_pack_document",
    "multiprecision_session_summary",
    "multiprecision_template_assets",
    "multiprecision_template_bundle_document",
    "multiprecision_workspace_entry",
    "multiprecision_workspace_entry_document",
    "multiprecision_write_asset",
    "multiprecision_write_foundation_assets",
    "precision_switch_trace_archive",
    "promotion_strategy_card_record",
    "trusted_result_archive",
]
