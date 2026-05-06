"""Formal units foundation assets for the HaLa numeric surface."""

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
    Dimension,
    Unit,
    UnitAutoConversionRecord,
    UnitConstraintCard,
    UnitViolationEvidence,
    unit_convert_record,
    unit_lookup,
    unit_violation_evidence,
)


HALA_UNITS_FOUNDATION_PACKET = "P1-UNITS-FOUNDATION-001"
HALA_UNITS_SCHEMA_VERSION = 1
HALA_UNITS_VERSION_TAG = "hala.numeric.units.foundation.v1"

_REPO_ROOT = hala_project_root(__file__)

_FORMAL_OBJECT_IDS = (
    "unit_system_registry",
    "dimension_constraint_card",
    "auto_conversion_record",
    "violation_diagnostic_evidence",
)

_WORKFLOW_BINDINGS = (
    "baseline_regression_evolution",
    "numeric_object_precision_confirmation",
    "input_unit_normalization",
)

_INTEGRATION_TARGETS = (
    "publish_distribution",
    "desktop_shell_workspace",
    "task_scheduler",
)

_PUBLIC_CAPABILITIES = (
    "hala.numeric.Dimension",
    "hala.numeric.Unit",
    "hala.numeric.UnitConstraintCard",
    "hala.numeric.UnitAutoConversionRecord",
    "hala.numeric.UnitViolationEvidence",
    "hala.numeric.unit_lookup",
    "hala.numeric.unit_convert_record",
    "hala.numeric.unit_violation_evidence",
    "hala.numeric.units_foundation_packet",
)

_INTERNAL_VALIDATION_CAPABILITIES = (
    "low_end_cpu_full_fallback_lane",
    "avx2_scalar_error_analysis_batch_lane",
    "avx512_interval_special_batch_lane",
)

_SHARED_FOUNDATION_DEPENDENCIES = {
    "数值与特殊函数核心": "reuse shared diagnostic tags for unit mismatch and conversion diagnostics",
    "线性代数与稀疏求解": "unit constraints must stay consumable by numeric-object and solver setup workflows",
    "图与几何引擎": "dimension-aware carriers must stay alignable with geometry-style coordinate and extent semantics",
}

_SERVED_ROLES = (
    "性能工程师",
    "质量与验收负责人",
)

_WHOLE_MACHINE_ROUTE_PREFIXES = {
    "publish_distribution": "hala://distribution/numeric/units",
    "desktop_shell_workspace": "hala://desktop/numeric/units",
    "task_scheduler": "hala://scheduler/numeric/units",
}

_RESULT_OBJECT_PACK_ID = "units_result_object_pack"
_HELP_TEMPLATE_BUNDLE_ID = "help_template.units_foundation"
_DISTRIBUTION_MANIFEST_ID = "distribution_manifest.units_foundation"
_WORKSPACE_ENTRY_ID = "workspace_entry.numeric_units_foundation"

_FOUNDATION_ASSET_PATH = "rsrc/hala-numeric/assets/units_foundation_freeze.json"
_RESULT_OBJECT_PACK_ASSET_PATH = "rsrc/hala-numeric/packages/units_result_object_pack.json"
_HELP_TEMPLATE_BUNDLE_ASSET_PATH = "rsrc/hala-numeric/templates/units_help_template_bundle.json"
_DISTRIBUTION_MANIFEST_ASSET_PATH = "rsrc/hala-numeric/distribution/units_offline_distribution_manifest.json"
_FOUNDATION_CONTRACT_ASSET_PATH = "rsrc/hala-numeric/documentation/units_foundation_contract.json"
_PUBLIC_SAMPLES_ASSET_PATH = "rsrc/hala-numeric/public_samples/units_public_samples.json"
_WORKSPACE_ENTRY_ASSET_PATH = "rsrc/hala-numeric/workspace_entry/units_workspace_entry.json"
_ACCEPTANCE_REPORT_ASSET_PATH = "rsrc/hala-numeric/acceptance_reports/units_foundation_freeze_regression.json"
_ASSET_PATHS = (
    _FOUNDATION_ASSET_PATH,
    _RESULT_OBJECT_PACK_ASSET_PATH,
    _HELP_TEMPLATE_BUNDLE_ASSET_PATH,
    _DISTRIBUTION_MANIFEST_ASSET_PATH,
    _FOUNDATION_CONTRACT_ASSET_PATH,
    _PUBLIC_SAMPLES_ASSET_PATH,
    _WORKSPACE_ENTRY_ASSET_PATH,
    _ACCEPTANCE_REPORT_ASSET_PATH,
)

_REQUIRED_SYMBOLS = ("m", "km", "s", "K", "degC", "eV", "J", "N")


class UnitsStage(str, Enum):
    FOUNDATION_FREEZE = "foundation_freeze"


class UnitsGateDimension(str, Enum):
    VERSION_MAINTAINABILITY = "version_maintainability"
    FUNCTIONAL_COMPLETENESS = "functional_completeness"
    NUMERICAL_STABILITY = "numerical_stability"


@dataclass(frozen=True)
class UnitsFormalObject:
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
class UnitsObjectSemantics:
    object_id: str
    semantic_scope: str
    publish_route: str
    desktop_route: str
    scheduler_route: str
    workflow_bindings: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class UnitsAcceptanceAxis:
    axis_id: str
    summary: str
    quantitative: bool
    frozen_in_stage: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class UnitsRouteContract:
    route_id: str
    target_surface: str
    required_objects: Tuple[str, ...]
    asset_bundle: str
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class UnitsTemplateAsset:
    asset_id: str
    workflow: str
    summary: str
    asset_bundle: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class UnitsAcceptanceGate:
    gate_id: str
    dimension: UnitsGateDimension
    threshold: Mapping[str, Any]
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class UnitsGateResult:
    gate_id: str
    dimension: UnitsGateDimension
    passed: bool
    measured: Mapping[str, Any]
    threshold: Mapping[str, Any]
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class UnitsAcceptanceReport:
    passed: bool
    maintainability_pass: bool
    functionality_pass: bool
    numerical_stability_pass: bool
    gate_results: Tuple[UnitsGateResult, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class UnitsScenarioSample:
    sample_id: str
    user_role: str
    workflow: str
    summary: str
    frozen_objects: Tuple[str, ...]
    asset_bundle: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class UnitsResultObjectPack:
    pack_id: str
    formal_objects: Tuple[str, ...]
    carrier_routes: Mapping[str, str]
    asset_bundle: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class UnitsHelpTemplateBundle:
    bundle_id: str
    template_assets: Tuple[str, ...]
    supported_workflows: Tuple[str, ...]
    served_roles: Tuple[str, ...]
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class UnitsOfflineDistributionManifest:
    manifest_id: str
    required_formal_objects: Tuple[str, ...]
    delivery_routes: Mapping[str, str]
    template_bundle_id: str
    public_sample_ids: Tuple[str, ...]
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class UnitsWorkspaceEntry:
    entry_id: str
    integration_targets: Tuple[str, ...]
    formal_object_entry_routes: Mapping[str, Mapping[str, str]]
    route_contracts: Tuple[UnitsRouteContract, ...]
    template_assets: Tuple[str, ...]
    public_sample_packages: Tuple[str, ...]
    distribution_manifests: Tuple[str, ...]
    public_sample_ids: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class UnitsFoundationPacket:
    packet: str
    stage: UnitsStage
    schema_version: int
    version_tag: str
    formal_objects: Tuple[str, ...]
    formal_object_catalog: Tuple[UnitsFormalObject, ...]
    formal_object_semantics: Tuple[UnitsObjectSemantics, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    workflow_bindings: Tuple[str, ...]
    shared_foundation_dependencies: Mapping[str, str]
    served_roles: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    whole_machine_routes: Mapping[str, str]
    acceptance_axes: Tuple[UnitsAcceptanceAxis, ...]
    route_contracts: Tuple[UnitsRouteContract, ...]
    template_assets: Tuple[UnitsTemplateAsset, ...]
    public_sample_packages: Tuple[str, ...]
    sample_registry: Mapping[str, Any]
    sample_constraint_card: Mapping[str, Any]
    sample_conversion_record: Mapping[str, Any]
    sample_violation_evidence: Mapping[str, Any]
    result_object_pack: UnitsResultObjectPack
    help_template_bundle: UnitsHelpTemplateBundle
    distribution_manifest: UnitsOfflineDistributionManifest
    workspace_entry: UnitsWorkspaceEntry
    public_samples: Tuple[UnitsScenarioSample, ...]
    acceptance_gates: Tuple[UnitsAcceptanceGate, ...]
    acceptance_report: UnitsAcceptanceReport | None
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


def _dimension_to_dict(value: Dimension) -> Dict[str, int]:
    return {
        "length": int(value.length),
        "mass": int(value.mass),
        "time": int(value.time),
        "current": int(value.current),
        "temperature": int(value.temperature),
        "amount": int(value.amount),
        "luminosity": int(value.luminosity),
    }


def _unit_to_dict(value: Unit | None) -> Dict[str, Any] | None:
    if value is None:
        return None
    return {
        "symbol": value.symbol,
        "scale": float(value.scale),
        "offset": float(value.offset),
        "dimension": _dimension_to_dict(value.dimension),
    }


def _constraint_card_to_dict(value: UnitConstraintCard) -> Dict[str, Any]:
    return {
        "expected_dimension": _dimension_to_dict(value.expected_dimension),
        "canonical_unit": _unit_to_dict(value.canonical_unit),
        "require_exact_unit": bool(value.require_exact_unit),
        "allow_auto_convert": bool(value.allow_auto_convert),
        "context": value.context,
    }


def _conversion_record_to_dict(value: UnitAutoConversionRecord) -> Dict[str, Any]:
    return {
        "status": int(value.status),
        "input_value": float(value.input_value),
        "output_value": float(value.output_value),
        "si_value": float(value.si_value),
        "scale_ratio": float(value.scale_ratio),
        "source_offset": float(value.source_offset),
        "target_offset": float(value.target_offset),
        "source_unit": _unit_to_dict(value.source_unit),
        "target_unit": _unit_to_dict(value.target_unit),
        "context": value.context,
        "compatible": bool(value.compatible),
        "exact_match": bool(value.exact_match),
        "used_auto_conversion": bool(value.used_auto_conversion),
    }


def _violation_evidence_to_dict(value: UnitViolationEvidence) -> Dict[str, Any]:
    return {
        "context": value.context,
        "reason": value.reason,
        "axis_name": value.axis_name,
        "expected_symbol": value.expected_symbol,
        "observed_symbol": value.observed_symbol,
        "expected_dimension": _dimension_to_dict(value.expected_dimension),
        "observed_dimension": _dimension_to_dict(value.observed_dimension),
        "compatible": bool(value.compatible),
        "exact_match": bool(value.exact_match),
        "auto_convert_available": bool(value.auto_convert_available),
        "first_mismatch_axis": int(value.first_mismatch_axis),
        "expected_exponent": int(value.expected_exponent),
        "observed_exponent": int(value.observed_exponent),
    }


def _info(code: str, message: str, **context: Any) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=DiagnosticSeverity.INFO, message=message, context=context)


def _warning(code: str, message: str, **context: Any) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=DiagnosticSeverity.WARNING, message=message, context=context)


def _runtime_probe() -> tuple[Dict[str, Any], Tuple[DiagnosticRecord, ...]]:
    diagnostics = []
    registry = {symbol: unit_lookup(symbol) for symbol in _REQUIRED_SYMBOLS}
    required_units_ready = all(registry.values())
    if required_units_ready:
        diagnostics.append(
            _info(
                "HALA_UNITS_REGISTRY_READY",
                "units foundation runtime probe resolved the required registry symbols",
                symbols=_REQUIRED_SYMBOLS,
            )
        )
    else:
        diagnostics.append(
            _warning(
                "HALA_UNITS_REGISTRY_INCOMPLETE",
                "one or more required unit symbols are missing from the runtime registry",
                missing=tuple(symbol for symbol, unit in registry.items() if unit is None),
            )
        )

    meter = registry["m"] if registry["m"] is not None else Unit.meter()
    kilometer = registry["km"] if registry["km"] is not None else Unit.kilometer()
    kelvin = registry["K"] if registry["K"] is not None else Unit.kelvin()
    celsius = registry["degC"] if registry["degC"] is not None else Unit.celsius()
    joule = registry["J"] if registry["J"] is not None else Unit.joule()
    electronvolt = registry["eV"] if registry["eV"] is not None else Unit.electronvolt()
    second = registry["s"] if registry["s"] is not None else Unit.second()

    card = UnitConstraintCard.from_unit(meter, require_exact_unit=False, allow_auto_convert=True, context="mesh_spacing")
    exact_card = UnitConstraintCard.from_unit(meter, require_exact_unit=True, allow_auto_convert=False, context="mesh_spacing")
    record = unit_convert_record(1.25, kilometer, meter, "mesh_spacing")
    evidence = unit_violation_evidence(exact_card, second)

    return (
        {
            "registry": registry,
            "card": card,
            "record": record,
            "evidence": evidence,
            "km_to_m": float(record.output_value),
            "c_to_k": float(unit_convert_record(25.0, celsius, kelvin, "temperature").output_value),
            "ev_to_j": float(unit_convert_record(1.0, electronvolt, joule, "energy").output_value),
            "distance_accepts_km": bool(card.accepts(kilometer)),
        },
        tuple(diagnostics),
    )


def units_formal_objects() -> Tuple[UnitsFormalObject, ...]:
    return (
        UnitsFormalObject(
            object_id="unit_system_registry",
            display_name="单位体系表",
            public_object="hala.numeric.Unit",
            summary="freeze the registry-backed unit identities, canonical symbols, and dimension bindings as a formal engineering carrier",
            version_semantics="canonical symbols, scale/offset meaning, and dimension bindings are frozen during foundation_freeze",
            workflow_bindings=("numeric_object_precision_confirmation", "input_unit_normalization"),
            integration_targets=_INTEGRATION_TARGETS,
        ),
        UnitsFormalObject(
            object_id="dimension_constraint_card",
            display_name="量纲约束卡",
            public_object="hala.numeric.UnitConstraintCard",
            summary="freeze exact-unit and compatible-dimension policies as a formal input-validation object rather than scattered local checks",
            version_semantics="constraint-card policy flags, context semantics, and expected-dimension meaning are frozen during foundation_freeze",
            workflow_bindings=("numeric_object_precision_confirmation", "input_unit_normalization"),
            integration_targets=_INTEGRATION_TARGETS,
        ),
        UnitsFormalObject(
            object_id="auto_conversion_record",
            display_name="自动换算记录",
            public_object="hala.numeric.UnitAutoConversionRecord",
            summary="freeze conversion evidence, offsets, scale ratios, and context tags as a formal audit carrier for unit normalization workflows",
            version_semantics="conversion-record fields and audit wording are frozen during foundation_freeze",
            workflow_bindings=("baseline_regression_evolution", "input_unit_normalization"),
            integration_targets=_INTEGRATION_TARGETS,
        ),
        UnitsFormalObject(
            object_id="violation_diagnostic_evidence",
            display_name="违规诊断证据",
            public_object="hala.numeric.UnitViolationEvidence",
            summary="freeze mismatch-axis, expected/observed symbols, and diagnostic reasoning as a formal evidence object for blocked workflows",
            version_semantics="violation reason ids, mismatch-axis semantics, and diagnostic evidence fields are frozen during foundation_freeze",
            workflow_bindings=("baseline_regression_evolution", "input_unit_normalization"),
            integration_targets=_INTEGRATION_TARGETS,
        ),
    )


def units_formal_object_semantics() -> Tuple[UnitsObjectSemantics, ...]:
    return tuple(
        UnitsObjectSemantics(
            object_id=object_id,
            semantic_scope=display_name,
            publish_route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['publish_distribution']}/{object_id}",
            desktop_route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['desktop_shell_workspace']}/{object_id}",
            scheduler_route=f"{_WHOLE_MACHINE_ROUTE_PREFIXES['task_scheduler']}/{object_id}",
            workflow_bindings=bindings,
        )
        for object_id, display_name, bindings in (
            ("unit_system_registry", "单位体系表", ("numeric_object_precision_confirmation", "input_unit_normalization")),
            ("dimension_constraint_card", "量纲约束卡", ("numeric_object_precision_confirmation", "input_unit_normalization")),
            ("auto_conversion_record", "自动换算记录", ("baseline_regression_evolution", "input_unit_normalization")),
            ("violation_diagnostic_evidence", "违规诊断证据", ("baseline_regression_evolution", "input_unit_normalization")),
        )
    )


def units_acceptance_axes() -> Tuple[UnitsAcceptanceAxis, ...]:
    return (
        UnitsAcceptanceAxis("version_maintainability", "formal object ids, canonical symbols, and packet semantics remain stable until an explicit version-tag change", False, UnitsStage.FOUNDATION_FREEZE.value),
        UnitsAcceptanceAxis("functionality", "registry lookup, constraint cards, conversion audit, and violation diagnostics remain usable on the public surface", True, UnitsStage.FOUNDATION_FREEZE.value),
        UnitsAcceptanceAxis("numerical_stability", "scale and offset conversions remain stable for the frozen reference cases", True, UnitsStage.FOUNDATION_FREEZE.value),
        UnitsAcceptanceAxis("documentation_usability", "help/template assets and public samples explain unit normalization without relying on internal scripts", False, UnitsStage.FOUNDATION_FREEZE.value),
        UnitsAcceptanceAxis("integration_readiness", "publish distribution, desktop workspace, and task scheduler routes remain aligned to the same formal objects", False, UnitsStage.FOUNDATION_FREEZE.value),
    )


def units_route_contracts() -> Tuple[UnitsRouteContract, ...]:
    return (
        UnitsRouteContract(
            route_id="units_publish_distribution_contract",
            target_surface="publish_distribution",
            required_objects=_FORMAL_OBJECT_IDS,
            asset_bundle=_DISTRIBUTION_MANIFEST_ID,
            summary="offline distribution must ship the unit registry, constraint cards, conversion audit, and violation evidence with stable ids and template references",
        ),
        UnitsRouteContract(
            route_id="units_desktop_workspace_contract",
            target_surface="desktop_shell_workspace",
            required_objects=("unit_system_registry", "dimension_constraint_card"),
            asset_bundle=_HELP_TEMPLATE_BUNDLE_ID,
            summary="desktop workspace must surface canonical unit selection and dimension-constraint guidance as first-class input-normalization assets",
        ),
        UnitsRouteContract(
            route_id="units_task_scheduler_contract",
            target_surface="task_scheduler",
            required_objects=("dimension_constraint_card", "auto_conversion_record", "violation_diagnostic_evidence"),
            asset_bundle="numeric_result_pack.units_foundation",
            summary="task scheduler must preserve conversion audit and violation diagnostics so batch runs remain reproducible and reviewable",
        ),
    )


def units_template_assets() -> Tuple[UnitsTemplateAsset, ...]:
    return (
        UnitsTemplateAsset(
            asset_id="units_float_model_teaching_template",
            workflow="input_unit_normalization",
            summary="freeze the teaching template that pairs float-model precision policy with canonical unit selection and conversion audit",
            asset_bundle=_HELP_TEMPLATE_BUNDLE_ID,
        ),
        UnitsTemplateAsset(
            asset_id="units_error_propagation_repro_template",
            workflow="baseline_regression_evolution",
            summary="freeze the reproducibility template that couples unit constraints and violation diagnostics to long-term regression and report delivery",
            asset_bundle=_HELP_TEMPLATE_BUNDLE_ID,
        ),
    )


def units_acceptance_gates() -> Tuple[UnitsAcceptanceGate, ...]:
    return (
        UnitsAcceptanceGate(
            gate_id="units_version_contract_gate",
            dimension=UnitsGateDimension.VERSION_MAINTAINABILITY,
            threshold={"required_symbols": _REQUIRED_SYMBOLS, "context": "mesh_spacing", "reason": "dimension_mismatch"},
            summary="foundation_freeze requires canonical unit symbols, context wording, and mismatch reasons to stay stable across the public surface",
        ),
        UnitsAcceptanceGate(
            gate_id="units_functionality_gate",
            dimension=UnitsGateDimension.FUNCTIONAL_COMPLETENESS,
            threshold={"distance_accepts_km": True, "required_formal_objects": len(_FORMAL_OBJECT_IDS), "asset_count": len(_ASSET_PATHS)},
            summary="foundation_freeze requires the registry, constraint cards, conversion records, and violation evidence to stay loadable and routable",
        ),
        UnitsAcceptanceGate(
            gate_id="units_numerical_stability_gate",
            dimension=UnitsGateDimension.NUMERICAL_STABILITY,
            threshold={"km_to_m": 1250.0, "c_to_k": 298.15, "ev_to_j": 1.602176634e-19, "abs_tol": 1.0e-12, "ev_abs_tol": 1.0e-30},
            summary="foundation_freeze requires scale and offset conversions to remain numerically stable for the frozen reference cases",
        ),
    )


def units_result_object_pack() -> UnitsResultObjectPack:
    return UnitsResultObjectPack(
        pack_id=_RESULT_OBJECT_PACK_ID,
        formal_objects=_FORMAL_OBJECT_IDS,
        carrier_routes={
            object_id: f"{_WHOLE_MACHINE_ROUTE_PREFIXES['desktop_shell_workspace']}/result-pack/{object_id}"
            for object_id in _FORMAL_OBJECT_IDS
        },
        asset_bundle="numeric_result_pack.units_foundation",
    )


def units_help_template_bundle() -> UnitsHelpTemplateBundle:
    return UnitsHelpTemplateBundle(
        bundle_id=_HELP_TEMPLATE_BUNDLE_ID,
        template_assets=tuple(asset.asset_id for asset in units_template_assets()),
        supported_workflows=_WORKFLOW_BINDINGS,
        served_roles=_SERVED_ROLES,
        summary="freeze the help/template assets that make unit normalization, regression, and audit flows usable without memorizing internal semantics",
    )


def units_offline_distribution_manifest() -> UnitsOfflineDistributionManifest:
    return UnitsOfflineDistributionManifest(
        manifest_id=_DISTRIBUTION_MANIFEST_ID,
        required_formal_objects=_FORMAL_OBJECT_IDS,
        delivery_routes=dict(_WHOLE_MACHINE_ROUTE_PREFIXES),
        template_bundle_id=_HELP_TEMPLATE_BUNDLE_ID,
        public_sample_ids=("float_model_units_teaching_sample", "error_propagation_units_repro_sample"),
        summary="freeze the offline distribution manifest so release artifacts always carry the formal unit objects, help templates, and public sample identifiers together",
    )


def units_workspace_entry() -> UnitsWorkspaceEntry:
    return UnitsWorkspaceEntry(
        entry_id=_WORKSPACE_ENTRY_ID,
        integration_targets=_INTEGRATION_TARGETS,
        formal_object_entry_routes={
            target: {
                object_id: f"{_WHOLE_MACHINE_ROUTE_PREFIXES[target]}/{object_id}"
                for object_id in _FORMAL_OBJECT_IDS
            }
            for target in _INTEGRATION_TARGETS
        },
        route_contracts=units_route_contracts(),
        template_assets=tuple(asset.asset_id for asset in units_template_assets()),
        public_sample_packages=("units_public_samples",),
        distribution_manifests=(_DISTRIBUTION_MANIFEST_ID,),
        public_sample_ids=("float_model_units_teaching_sample", "error_propagation_units_repro_sample"),
    )


def units_public_samples() -> Tuple[UnitsScenarioSample, ...]:
    return (
        UnitsScenarioSample(
            sample_id="float_model_units_teaching_sample",
            user_role="性能工程师",
            workflow="input_unit_normalization",
            summary="teach users how float-model precision choices stay aligned with canonical units, exact-unit policies, and audited conversion records",
            frozen_objects=_FORMAL_OBJECT_IDS,
            asset_bundle=_HELP_TEMPLATE_BUNDLE_ID,
        ),
        UnitsScenarioSample(
            sample_id="error_propagation_units_repro_sample",
            user_role="质量与验收负责人",
            workflow="baseline_regression_evolution",
            summary="replay an error-propagation experiment with explicit unit constraints, conversion evidence, and violation diagnostics preserved in the result carrier",
            frozen_objects=_FORMAL_OBJECT_IDS,
            asset_bundle=_DISTRIBUTION_MANIFEST_ID,
        ),
    )


def units_acceptance_report() -> UnitsAcceptanceReport:
    probe, diagnostics = _runtime_probe()
    gates = units_acceptance_gates()

    registry_symbols = tuple(symbol for symbol, unit in probe["registry"].items() if unit is not None)
    evidence: UnitViolationEvidence = probe["evidence"]
    record: UnitAutoConversionRecord = probe["record"]

    gate_results = (
        UnitsGateResult(
            gate_id=gates[0].gate_id,
            dimension=gates[0].dimension,
            passed=(registry_symbols == _REQUIRED_SYMBOLS and evidence.context == "mesh_spacing" and evidence.reason == "dimension_mismatch"),
            measured={"registry_symbols": registry_symbols, "context": evidence.context, "reason": evidence.reason},
            threshold=gates[0].threshold,
            summary=gates[0].summary,
        ),
        UnitsGateResult(
            gate_id=gates[1].gate_id,
            dimension=gates[1].dimension,
            passed=bool(probe["distance_accepts_km"]) and len(_FORMAL_OBJECT_IDS) == 4 and len(_ASSET_PATHS) == 8,
            measured={
                "distance_accepts_km": bool(probe["distance_accepts_km"]),
                "required_formal_objects": len(_FORMAL_OBJECT_IDS),
                "asset_count": len(_ASSET_PATHS),
                "record_compatible": bool(record.compatible),
                "record_used_auto_conversion": bool(record.used_auto_conversion),
            },
            threshold=gates[1].threshold,
            summary=gates[1].summary,
        ),
        UnitsGateResult(
            gate_id=gates[2].gate_id,
            dimension=gates[2].dimension,
            passed=(
                math.isclose(float(probe["km_to_m"]), 1250.0, abs_tol=1.0e-12)
                and math.isclose(float(probe["c_to_k"]), 298.15, abs_tol=1.0e-12)
                and math.isclose(float(probe["ev_to_j"]), 1.602176634e-19, abs_tol=1.0e-30)
            ),
            measured={"km_to_m": float(probe["km_to_m"]), "c_to_k": float(probe["c_to_k"]), "ev_to_j": float(probe["ev_to_j"])},
            threshold=gates[2].threshold,
            summary=gates[2].summary,
        ),
    )

    if all(result.passed for result in gate_results):
        diagnostics = diagnostics + (
            _info(
                "HALA_UNITS_FOUNDATION_FROZEN",
                "units foundation packet freezes registry, constraint, conversion, and violation carriers for Topic 16",
                formal_objects=len(_FORMAL_OBJECT_IDS),
                workflows=len(_WORKFLOW_BINDINGS),
                integration_targets=len(_INTEGRATION_TARGETS),
            ),
        )

    return UnitsAcceptanceReport(
        passed=all(result.passed for result in gate_results),
        maintainability_pass=gate_results[0].passed,
        functionality_pass=gate_results[1].passed,
        numerical_stability_pass=gate_results[2].passed,
        gate_results=gate_results,
        diagnostics=diagnostics,
    )


def units_foundation_packet() -> UnitsFoundationPacket:
    backend = python_surface_backend_packet(
        "numeric_units",
        ("unit_registry", "dimension_constraints", "conversion_audit"),
    )
    probe, probe_diagnostics = _runtime_probe()
    packet = UnitsFoundationPacket(
        packet=HALA_UNITS_FOUNDATION_PACKET,
        stage=UnitsStage.FOUNDATION_FREEZE,
        schema_version=HALA_UNITS_SCHEMA_VERSION,
        version_tag=HALA_UNITS_VERSION_TAG,
        formal_objects=_FORMAL_OBJECT_IDS,
        formal_object_catalog=units_formal_objects(),
        formal_object_semantics=units_formal_object_semantics(),
        public_capabilities=_PUBLIC_CAPABILITIES,
        internal_validation_capabilities=_INTERNAL_VALIDATION_CAPABILITIES,
        workflow_bindings=_WORKFLOW_BINDINGS,
        shared_foundation_dependencies=_SHARED_FOUNDATION_DEPENDENCIES,
        served_roles=_SERVED_ROLES,
        integration_targets=_INTEGRATION_TARGETS,
        whole_machine_routes=_WHOLE_MACHINE_ROUTE_PREFIXES,
        acceptance_axes=units_acceptance_axes(),
        route_contracts=units_route_contracts(),
        template_assets=units_template_assets(),
        public_sample_packages=("units_public_samples",),
        sample_registry={symbol: _unit_to_dict(unit) for symbol, unit in probe["registry"].items()},
        sample_constraint_card=_constraint_card_to_dict(probe["card"]),
        sample_conversion_record=_conversion_record_to_dict(probe["record"]),
        sample_violation_evidence=_violation_evidence_to_dict(probe["evidence"]),
        result_object_pack=units_result_object_pack(),
        help_template_bundle=units_help_template_bundle(),
        distribution_manifest=units_offline_distribution_manifest(),
        workspace_entry=units_workspace_entry(),
        public_samples=units_public_samples(),
        acceptance_gates=units_acceptance_gates(),
        acceptance_report=None,
        asset_paths=_ASSET_PATHS,
        surface_packet=backend,
        diagnostics=backend.diagnostics + probe_diagnostics,
    )
    report = units_acceptance_report()
    return replace(packet, acceptance_report=report, diagnostics=packet.diagnostics + report.diagnostics)


def units_foundation_asset_document() -> Mapping[str, Any]:
    return units_foundation_packet().to_dict()


def units_result_object_pack_document() -> Mapping[str, Any]:
    return units_result_object_pack().to_dict()


def units_help_template_bundle_document() -> Mapping[str, Any]:
    return units_help_template_bundle().to_dict()


def units_offline_distribution_manifest_document() -> Mapping[str, Any]:
    return units_offline_distribution_manifest().to_dict()


def units_workspace_entry_document() -> Mapping[str, Any]:
    return units_workspace_entry().to_dict()


def units_public_samples_document() -> Mapping[str, Any]:
    return {
        "sample_bundle": "units_public_samples",
        "stage": UnitsStage.FOUNDATION_FREEZE.value,
        "samples": [sample.to_dict() for sample in units_public_samples()],
    }


def units_acceptance_report_document() -> Mapping[str, Any]:
    return units_acceptance_report().to_dict()


def units_foundation_contract_document() -> Mapping[str, Any]:
    return {
        "document_id": "units_foundation_contract",
        "stage": UnitsStage.FOUNDATION_FREEZE.value,
        "version_tag": HALA_UNITS_VERSION_TAG,
        "formal_objects": list(_FORMAL_OBJECT_IDS),
        "workflow_bindings": list(_WORKFLOW_BINDINGS),
        "integration_targets": list(_INTEGRATION_TARGETS),
        "public_capabilities": list(_PUBLIC_CAPABILITIES),
        "internal_validation_capabilities": list(_INTERNAL_VALIDATION_CAPABILITIES),
        "served_roles": list(_SERVED_ROLES),
        "shared_foundation_dependencies": dict(_SHARED_FOUNDATION_DEPENDENCIES),
        "whole_machine_routes": dict(_WHOLE_MACHINE_ROUTE_PREFIXES),
        "formal_object_catalog": [item.to_dict() for item in units_formal_objects()],
        "formal_object_semantics": [item.to_dict() for item in units_formal_object_semantics()],
        "acceptance_axes": [item.to_dict() for item in units_acceptance_axes()],
        "acceptance_gates": [item.to_dict() for item in units_acceptance_gates()],
        "route_contracts": [item.to_dict() for item in units_route_contracts()],
        "template_assets": [item.to_dict() for item in units_template_assets()],
        "help_template_bundle": units_help_template_bundle().to_dict(),
        "distribution_manifest": units_offline_distribution_manifest().to_dict(),
        "public_samples": [item.to_dict() for item in units_public_samples()],
        "formal_processes": [
            {
                "process_id": "units_foundation_asset_writeback",
                "entrypoint": "hala.numeric.units_write_foundation_assets",
                "summary": "write the generated units foundation packet, result-object pack, template bundle, distribution manifest, contract, public samples, workspace entry, and acceptance report back into rsrc/hala-numeric",
                "stage": UnitsStage.FOUNDATION_FREEZE.value,
            }
        ],
    }


def units_asset_documents() -> Mapping[str, Mapping[str, Any]]:
    return {
        _FOUNDATION_ASSET_PATH: units_foundation_asset_document(),
        _RESULT_OBJECT_PACK_ASSET_PATH: units_result_object_pack_document(),
        _HELP_TEMPLATE_BUNDLE_ASSET_PATH: units_help_template_bundle_document(),
        _DISTRIBUTION_MANIFEST_ASSET_PATH: units_offline_distribution_manifest_document(),
        _FOUNDATION_CONTRACT_ASSET_PATH: units_foundation_contract_document(),
        _PUBLIC_SAMPLES_ASSET_PATH: units_public_samples_document(),
        _WORKSPACE_ENTRY_ASSET_PATH: units_workspace_entry_document(),
        _ACCEPTANCE_REPORT_ASSET_PATH: units_acceptance_report_document(),
    }


def units_write_asset(path: str | Path, value: Any, *, indent: int = 2) -> Path:
    output_path = Path(path)
    output_path.parent.mkdir(parents=True, exist_ok=True)
    payload = json.dumps(_plain_value(value), ensure_ascii=False, indent=indent) + "\n"
    output_path.write_text(payload, encoding="utf-8")
    return output_path


def units_write_foundation_assets(
    root: str | Path | None = None,
    *,
    indent: int = 2,
) -> Tuple[Path, ...]:
    root_path = Path(root) if root is not None else _REPO_ROOT
    written_paths = []
    for relative_path, document in units_asset_documents().items():
        written_paths.append(units_write_asset(root_path / relative_path, document, indent=indent))
    return tuple(written_paths)


def units_foundation_manifest() -> Mapping[str, Any]:
    return units_foundation_packet().to_dict()


__all__ = [
    "HALA_UNITS_FOUNDATION_PACKET",
    "HALA_UNITS_SCHEMA_VERSION",
    "HALA_UNITS_VERSION_TAG",
    "UnitsAcceptanceAxis",
    "UnitsAcceptanceGate",
    "UnitsAcceptanceReport",
    "UnitsFoundationPacket",
    "UnitsFormalObject",
    "UnitsGateDimension",
    "UnitsGateResult",
    "UnitsHelpTemplateBundle",
    "UnitsObjectSemantics",
    "UnitsOfflineDistributionManifest",
    "UnitsResultObjectPack",
    "UnitsRouteContract",
    "UnitsScenarioSample",
    "UnitsStage",
    "UnitsTemplateAsset",
    "UnitsWorkspaceEntry",
    "units_acceptance_axes",
    "units_acceptance_gates",
    "units_acceptance_report",
    "units_acceptance_report_document",
    "units_asset_documents",
    "units_formal_objects",
    "units_formal_object_semantics",
    "units_foundation_asset_document",
    "units_foundation_contract_document",
    "units_foundation_manifest",
    "units_foundation_packet",
    "units_help_template_bundle",
    "units_help_template_bundle_document",
    "units_offline_distribution_manifest",
    "units_offline_distribution_manifest_document",
    "units_public_samples",
    "units_public_samples_document",
    "units_result_object_pack",
    "units_result_object_pack_document",
    "units_route_contracts",
    "units_template_assets",
    "units_workspace_entry",
    "units_workspace_entry_document",
    "units_write_asset",
    "units_write_foundation_assets",
]
