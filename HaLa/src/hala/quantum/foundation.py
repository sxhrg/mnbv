"""Foundation-freeze contracts and formal assets for quantum state representation."""

from __future__ import annotations

import copy
import hashlib
import json
import math
from dataclasses import dataclass, fields, replace
from enum import Enum
from functools import lru_cache
from pathlib import Path
from time import time_ns
from typing import Any, Dict, Mapping, Optional, Sequence, Tuple

from hala._paths import hala_project_root
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity


QUANTUM_STATE_FOUNDATION_PACKET = "P1-QUANTUM-STATE-FOUNDATION-001"
QUANTUM_STATE_FOUNDATION_STAGE = "foundation_freeze"
QUANTUM_STATE_FOUNDATION_VERSION = "quantum-state.foundation.v1"


class QuantumAssetKind(str, Enum):
    STATE = "state"
    SNAPSHOT = "snapshot"
    MEASUREMENT_ARCHIVE = "measurement_archive"
    NOISE_TEMPLATE = "noise_template"
    VARIATIONAL_RECORD = "variational_record"
    CIRCUIT_PACKAGE = "circuit_package"


class QuantumStorageKind(str, Enum):
    STATE_VECTOR = "state_vector"
    DENSITY_MATRIX = "density_matrix"
    STABILIZER = "stabilizer"
    SPARSE_STATE = "sparse_state"


class QuantumEncoding(str, Enum):
    AMPLITUDE = "amplitude"
    DENSITY_ROW_MAJOR = "density_row_major"
    STABILIZER_BINARY = "stabilizer_binary"
    SPARSE_COO = "sparse_coo"


class QuantumInteropFormat(str, Enum):
    NONE = "none"
    OPENQASM3 = "openqasm3"
    QIR = "qir"
    QISKIT = "qiskit"
    CIRQ = "cirq"
    QUTIP = "qutip"


class QuantumNoiseChannel(str, Enum):
    IDENTITY = "identity"
    DEPOLARIZING = "depolarizing"
    AMPLITUDE_DAMPING = "amplitude_damping"
    PHASE_DAMPING = "phase_damping"
    READOUT = "readout"
    KRAUS_TEMPLATE = "kraus_template"


def _plain_value(value: Any) -> Any:
    if isinstance(value, Enum):
        return value.value
    if isinstance(value, complex):
        return f"{value.real}{value.imag:+}j"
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


def _workspace_record(family: str, kind: str, version_tag: str, payload: Any) -> Dict[str, Any]:
    return {
        "artifact_family": family,
        "artifact_kind": kind,
        "version_tag": version_tag,
        "payload": _plain_value(payload),
    }


def _now_us() -> int:
    return int(time_ns() // 1000)


def _diag(code: str, severity: DiagnosticSeverity, message: str, context: Optional[Mapping[str, Any]] = None) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=severity, message=message, context=context or {})


def _project_root() -> Path:
    return hala_project_root(__file__)


def _asset_dir() -> Path:
    return Path(__file__).with_name("assets")


_ASSET_FILES = {
    "quantum_foundation_freeze_manifest": "quantum_foundation_freeze_manifest.json",
    "quantum_acceptance_samples": "quantum_acceptance_samples.json",
    "quantum_noise_model_templates": "quantum_noise_model_templates.json",
    "quantum_circuit_engineering_package_template": "quantum_circuit_engineering_package_template.json",
    "quantum_public_examples": "quantum_public_examples.json",
}


def _hala_quantum_asset_path(name: str) -> Path:
    try:
        filename = _ASSET_FILES[name]
    except KeyError as exc:
        raise KeyError(f"unknown quantum asset: {name}") from exc
    return _asset_dir() / filename


@lru_cache(maxsize=None)
def _hala_quantum_asset_text(name: str) -> str:
    return _hala_quantum_asset_path(name).read_text(encoding="utf-8")


@lru_cache(maxsize=None)
def _hala_quantum_asset_json(name: str) -> Any:
    return json.loads(_hala_quantum_asset_text(name))


def _hala_quantum_canonical(value: Any) -> str:
    return json.dumps(value, indent=2, sort_keys=True, ensure_ascii=True)


@dataclass(frozen=True)
class QuantumVersion:
    major: int
    minor: int
    patch: int
    revision: int = 0

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumVersionTrace:
    schema_version: QuantumVersion
    payload_version: QuantumVersion
    created_at_us: int
    updated_at_us: int
    parent_asset_id: str
    version_note: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumCircuitPackageRef:
    package_id: str
    workspace_path: str
    qasm_entry: str
    qir_entry: str
    rewrite_chain_id: str
    version: QuantumVersion

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumMetadata:
    asset_kind: QuantumAssetKind
    storage_kind: QuantumStorageKind
    encoding: QuantumEncoding
    source_format: QuantumInteropFormat
    target_format: QuantumInteropFormat
    unit_kind: str
    scalar_type: str
    object_family: str
    object_role: str
    asset_id: str
    display_name: str
    workspace_path: str
    producer: str
    scenario_tag: str
    workflow_tag: str
    workflow_lanes: Tuple[str, ...]
    diagnostic_tag: str
    version_trace: QuantumVersionTrace
    circuit_package: QuantumCircuitPackageRef

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumAcceptanceGate:
    min_state_fidelity: float
    max_norm_error: float
    max_trace_error: float
    min_sampling_confidence: float
    min_dense_qubit_capacity: int
    min_sparse_terms: int
    min_measurement_shots: int
    require_noise_diagnostics: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumStateSummary:
    qubit_count: int
    basis_size: int
    logical_terms: int
    storage_bytes: int
    norm_l2_sq: float
    trace_real: float
    purity_hint: float

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumMeasurementBin:
    outcome_bits: str
    shots: int
    probability: float
    expectation: float

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumNoiseParameter:
    name: str
    value: float
    min_value: float
    max_value: float

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumNoiseDiagnostic:
    code: str
    status: str
    severity: float
    message: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumVariationalIteration:
    iteration: int
    objective: float
    gradient_norm: float
    parameter_norm: float
    shot_budget: float

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumStateAsset:
    metadata: QuantumMetadata
    acceptance: QuantumAcceptanceGate
    summary: QuantumStateSummary
    diagnostics: Tuple[DiagnosticRecord, ...]
    qubit_count: int
    amplitudes: Tuple[complex, ...] = ()
    matrix: Tuple[Tuple[complex, ...], ...] = ()
    generators: Tuple[str, ...] = ()
    terms: Tuple[Tuple[int, complex], ...] = ()

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("quantum", "state_asset", QUANTUM_STATE_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class QuantumSnapshotAsset:
    metadata: QuantumMetadata
    source_summary: QuantumStateSummary
    diagnostics: Tuple[DiagnosticRecord, ...]
    source_state_id: str
    circuit_step: int
    measurement_epoch: int
    workflow_phase: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("quantum", "snapshot_asset", QUANTUM_STATE_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class QuantumMeasurementArchiveAsset:
    metadata: QuantumMetadata
    source_summary: QuantumStateSummary
    diagnostics: Tuple[DiagnosticRecord, ...]
    qubit_count: int
    shot_count: int
    bins: Tuple[QuantumMeasurementBin, ...]
    source_snapshot_id: str
    basis_tag: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("quantum", "measurement_archive_asset", QUANTUM_STATE_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class QuantumNoiseTemplateAsset:
    metadata: QuantumMetadata
    diagnostics: Tuple[DiagnosticRecord, ...]
    channel: QuantumNoiseChannel
    qubit_arity: int
    parameters: Tuple[QuantumNoiseParameter, ...]
    diagnostic_log: Tuple[QuantumNoiseDiagnostic, ...]
    bridge_scope: str
    replacement_plan: str
    exit_condition: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("quantum", "noise_template_asset", QUANTUM_STATE_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class QuantumVariationalExperimentRecord:
    metadata: QuantumMetadata
    diagnostics: Tuple[DiagnosticRecord, ...]
    parameter_count: int
    iteration_count: int
    best_objective: float
    best_iteration: int
    best_snapshot_id: str
    circuit_package_id: str
    measurement_archive_id: str
    optimizer_tag: str
    initial_parameters: Tuple[float, ...]
    iterations: Tuple[QuantumVariationalIteration, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("quantum", "variational_record_asset", QUANTUM_STATE_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class QuantumCircuitEngineeringPackage:
    metadata: QuantumMetadata
    diagnostics: Tuple[DiagnosticRecord, ...]
    qubit_count: int
    operation_count: int
    rewrite_stage_count: int
    rewrite_stages: Tuple[str, ...]
    interop_formats: Tuple[QuantumInteropFormat, ...]
    integration_targets: Tuple[str, ...]
    qasm_entry: str
    qir_entry: str
    rewrite_chain_id: str
    state_asset_id: str
    noise_template_id: str
    measurement_archive_id: str
    variational_record_id: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("quantum", "circuit_package_asset", QUANTUM_STATE_FOUNDATION_VERSION, self)

    def to_circuit_package_ref(self) -> QuantumCircuitPackageRef:
        return QuantumCircuitPackageRef(
            package_id=self.metadata.asset_id,
            workspace_path=self.metadata.workspace_path,
            qasm_entry=self.qasm_entry,
            qir_entry=self.qir_entry,
            rewrite_chain_id=self.rewrite_chain_id,
            version=self.metadata.version_trace.payload_version,
        )


@dataclass(frozen=True)
class QuantumWorkspaceBundle:
    example_id: str
    scenario: str
    workflow_lanes: Tuple[str, ...]
    circuit_package: QuantumCircuitEngineeringPackage
    state: QuantumStateAsset
    snapshot: QuantumSnapshotAsset
    measurement_archive: QuantumMeasurementArchiveAsset
    noise_template: QuantumNoiseTemplateAsset
    variational_record: QuantumVariationalExperimentRecord
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("quantum", "workspace_bundle", QUANTUM_STATE_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class QuantumAcceptanceCase:
    case_id: str
    stage: str
    scenario: str
    public: bool
    workflow_lanes: Tuple[str, ...]
    asset_kind: QuantumAssetKind
    storage_kind: QuantumStorageKind
    thresholds: Mapping[str, float]
    state: QuantumStateAsset
    expected_summary: Mapping[str, float]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("quantum", "acceptance_case", QUANTUM_STATE_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class QuantumCapabilityPromotion:
    capability_id: str
    current_commitment: str
    current_stage: str
    promotion_stage: str
    promotion_target: str
    required_gate_ids: Tuple[str, ...]
    shared_foundations: Tuple[str, ...]
    deliverables: Tuple[str, ...]
    exit_condition: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumModuleRelation:
    relation_id: str
    peer: str
    scope: str
    contract: str
    shared_foundations: Tuple[str, ...]
    required_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumWorkspaceAsset:
    object_id: str
    asset_kind: QuantumAssetKind
    storage_kinds: Tuple[QuantumStorageKind, ...]
    display_name: str
    asset_path: str
    commitment: str
    workflow_ids: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    compare_anchor: str
    archive_scope: Tuple[str, ...]
    trace_anchor: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumArchiveRecord:
    object_id: str
    asset_kind: QuantumAssetKind
    storage_kinds: Tuple[QuantumStorageKind, ...]
    display_name: str
    workflow_ids: Tuple[str, ...]
    asset_path: str
    version_tag: str
    commitment: str
    integration_targets: Tuple[str, ...]
    archive_scope: Tuple[str, ...]
    trace_anchor: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumWorkspaceArtifactRecord:
    asset_id: str
    asset_kind: QuantumAssetKind
    storage_kind: QuantumStorageKind
    object_family: str
    object_role: str
    unit_kind: str
    source_format: QuantumInteropFormat
    target_format: QuantumInteropFormat
    display_name: str
    workspace_path: str
    scenario: str
    workflow_ids: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    source_id: str
    source_kind: str
    compare_anchor: str
    archive_scope: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    trace_anchor: Tuple[str, ...]
    public_sample: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("quantum", "workspace_artifact", QUANTUM_STATE_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class QuantumWorkspaceArtifactCompareReport:
    left_asset_id: str
    right_asset_id: str
    left_asset_kind: QuantumAssetKind
    right_asset_kind: QuantumAssetKind
    left_storage_kind: QuantumStorageKind
    right_storage_kind: QuantumStorageKind
    left_unit_kind: str
    right_unit_kind: str
    left_source_format: QuantumInteropFormat
    right_source_format: QuantumInteropFormat
    left_target_format: QuantumInteropFormat
    right_target_format: QuantumInteropFormat
    comparable: bool
    same_asset_kind: bool
    same_storage_kind: bool
    same_unit_kind: bool
    same_source_format: bool
    same_target_format: bool
    same_scenario: bool
    same_source_kind: bool
    same_workflow_ids: bool
    same_compare_anchor: bool
    same_archive_scope: bool
    same_diagnostic_tags: bool
    same_trace_anchor: bool
    same_public_sample: bool
    shared_workflow_count: int
    difference_count: int

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumMetricObservation:
    metric_id: str
    value: float
    evidence_asset: str = ""

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumGateEvaluation:
    gate_id: str
    dimension: str
    metric_id: str
    comparator: str
    threshold: float
    observed_value: float
    unit: str
    evidence_assets: Tuple[str, ...]
    diagnostic_tag: str
    passed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumAcceptanceReport:
    packet: str
    stage: str
    gate_count: int
    passed_gate_count: int
    failed_gate_count: int
    pass_ratio: float
    all_passed: bool
    evaluations: Tuple[QuantumGateEvaluation, ...]

    @property
    def packet_id(self) -> str:
        return self.packet

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumDeliveryCoverage:
    function: Tuple[str, ...]
    performance: Tuple[str, ...]
    diagnostic: Tuple[str, ...]
    documentation: Tuple[str, ...]
    template: Tuple[str, ...]
    public_sample: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumPhaseProgressionStep:
    stage: str
    focus: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumFreezeReadinessReport:
    packet: str
    stage: str
    status: str
    acceptance_all_passed: bool
    function_count: int
    performance_count: int
    diagnostic_count: int
    documentation_count: int
    template_count: int
    public_sample_count: int
    public_capability_count: int
    internal_validation_capability_count: int
    frozen_object_count: int
    workflow_count: int
    stage_deliverable_count: int
    acceptance_case_count: int
    public_example_count: int
    workspace_asset_count: int
    archive_record_count: int
    promotion_track_count: int
    external_bridge_count: int
    missing_delivery_categories: Tuple[str, ...]
    missing_required_public_capabilities: Tuple[str, ...]
    missing_required_promotion_tracks: Tuple[str, ...]
    missing_required_module_relations: Tuple[str, ...]
    missing_workspace_entry_public_examples: Tuple[str, ...]
    missing_workspace_entry_acceptance_cases: Tuple[str, ...]
    failed_acceptance_gate_ids: Tuple[str, ...]
    pending_first_usable_promotions: Tuple[str, ...]
    blocking_reasons: Tuple[str, ...]

    @property
    def packet_id(self) -> str:
        return self.packet

    @property
    def ready(self) -> bool:
        return self.status == "ready"

    @property
    def missing_delivery_category_count(self) -> int:
        return len(self.missing_delivery_categories)

    @property
    def missing_required_public_capability_count(self) -> int:
        return len(self.missing_required_public_capabilities)

    @property
    def missing_required_promotion_track_count(self) -> int:
        return len(self.missing_required_promotion_tracks)

    @property
    def missing_required_module_relation_count(self) -> int:
        return len(self.missing_required_module_relations)

    @property
    def missing_workspace_entry_public_example_count(self) -> int:
        return len(self.missing_workspace_entry_public_examples)

    @property
    def missing_workspace_entry_acceptance_case_count(self) -> int:
        return len(self.missing_workspace_entry_acceptance_cases)

    @property
    def failed_acceptance_gate_count(self) -> int:
        return len(self.failed_acceptance_gate_ids)

    @property
    def pending_first_usable_promotion_count(self) -> int:
        return len(self.pending_first_usable_promotions)

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumFirstUsableReadinessReport:
    packet: str
    current_stage: str
    target_stage: str
    target_stage_focus: str
    status: str
    foundation_ready: bool
    acceptance_all_passed: bool
    public_capability_count: int
    internal_validation_capability_count: int
    deliverable_count: int
    runtime_alignment_count: int
    integration_target_count: int
    reference_profile_count: int
    hardware_lane_count: int
    external_bridge_count: int
    pending_promotion_capability_ids: Tuple[str, ...]
    blocking_bridge_ids: Tuple[str, ...]
    missing_delivery_categories: Tuple[str, ...]
    blocking_reasons: Tuple[str, ...]

    @property
    def packet_id(self) -> str:
        return self.packet

    @property
    def ready(self) -> bool:
        return self.status == "ready"

    @property
    def pending_promotion_count(self) -> int:
        return len(self.pending_promotion_capability_ids)

    @property
    def blocking_bridge_count(self) -> int:
        return len(self.blocking_bridge_ids)

    @property
    def blocking_reason_count(self) -> int:
        return len(self.blocking_reasons)

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumCrossModuleReadinessReport:
    packet: str
    current_stage: str
    target_stage: str
    target_stage_focus: str
    status: str
    foundation_ready: bool
    first_usable_ready: bool
    acceptance_all_passed: bool
    deliverable_count: int
    workflow_count: int
    module_relation_count: int
    integration_target_count: int
    workspace_asset_count: int
    archive_record_count: int
    pending_promotion_capability_ids: Tuple[str, ...]
    missing_required_module_relations: Tuple[str, ...]
    blocking_reasons: Tuple[str, ...]

    @property
    def packet_id(self) -> str:
        return self.packet

    @property
    def ready(self) -> bool:
        return self.status == "ready"

    @property
    def pending_promotion_count(self) -> int:
        return len(self.pending_promotion_capability_ids)

    @property
    def missing_required_module_relation_count(self) -> int:
        return len(self.missing_required_module_relations)

    @property
    def blocking_reason_count(self) -> int:
        return len(self.blocking_reasons)

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumFoundationPacket:
    packet: str
    stage: str
    version_semantics: str
    frozen_objects: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_only_capabilities: Tuple[str, ...]
    promotion_tracks: Tuple[QuantumCapabilityPromotion, ...]
    workflows_served: Tuple["QuantumFoundationWorkflow", ...]
    module_relations: Tuple[QuantumModuleRelation, ...]
    shared_foundation_alignment: Mapping[str, str]
    acceptance_thresholds: "QuantumAcceptanceThresholds"
    acceptance_baseline_observations: Tuple[QuantumMetricObservation, ...]
    acceptance_report: QuantumAcceptanceReport
    template_assets: Tuple[str, ...]
    public_example_assets: Tuple[str, ...]
    acceptance_assets: Tuple[str, ...]
    asset_paths: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    hardware_evaluation_lanes: Tuple[str, ...]
    external_bridge_policy: "QuantumFoundationExternalBridgePolicy"
    docs_required: Tuple[str, ...]
    delivery_coverage: QuantumDeliveryCoverage
    freeze_readiness_report: QuantumFreezeReadinessReport
    first_usable_readiness_report: QuantumFirstUsableReadinessReport
    cross_module_readiness_report: QuantumCrossModuleReadinessReport
    workspace_assets: Tuple[QuantumWorkspaceAsset, ...]
    archive_records: Tuple[QuantumArchiveRecord, ...]
    acceptance_cases: Tuple[QuantumAcceptanceCase, ...]
    noise_templates: Tuple[QuantumNoiseTemplateAsset, ...]
    public_examples: Tuple[QuantumWorkspaceBundle, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    @property
    def packet_id(self) -> str:
        return self.packet

    @property
    def public_capability_count(self) -> int:
        return len(self.public_capabilities)

    @property
    def internal_validation_capability_count(self) -> int:
        return len(self.internal_validation_only_capabilities)

    @property
    def integration_target_count(self) -> int:
        return len(self.integration_targets)

    @property
    def hardware_lane_count(self) -> int:
        return len(self.hardware_evaluation_lanes)

    @property
    def workflow_count(self) -> int:
        return len(self.workflows_served)

    @property
    def acceptance_gate_count(self) -> int:
        return len(self.acceptance_report.evaluations)

    @property
    def template_asset_count(self) -> int:
        return len(self.template_assets)

    @property
    def promotion_track_count(self) -> int:
        return len(self.promotion_tracks)

    @property
    def module_relation_count(self) -> int:
        return len(self.module_relations)

    @property
    def public_example_count(self) -> int:
        return len(self.public_examples)

    @property
    def acceptance_case_count(self) -> int:
        return len(self.acceptance_cases)

    @property
    def acceptance_baseline_observation_count(self) -> int:
        return len(self.acceptance_baseline_observations)

    @property
    def workspace_entry_count(self) -> int:
        return 1

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("quantum", "foundation_packet", QUANTUM_STATE_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class QuantumFoundationWorkflow:
    workflow_id: str
    name: str
    required_objects: Tuple[str, ...]

    @property
    def display_name(self) -> str:
        return self.name

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumAcceptanceThresholds:
    correctness: Mapping[str, float]
    scale: Mapping[str, float]
    noise_and_sampling: Mapping[str, float]
    performance: Mapping[str, float]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumFoundationExternalBridgePolicy:
    allowed_reference_projects: Tuple[str, ...]
    temporary_bridge_scope: str
    replacement_plan: str
    exit_condition: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumFormalObject:
    object_id: str
    display_name: str
    asset_path: str
    asset_kind: QuantumAssetKind
    storage_kinds: Tuple[QuantumStorageKind, ...]
    commitment: str
    required_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumWorkflowContract:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    commitment: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumAcceptanceGateContract:
    gate_id: str
    dimension: str
    metric_id: str
    comparator: str
    threshold: float
    unit: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumTemplateAssetContract:
    template_id: str
    scenario: str
    workflow_id: str
    asset_path: str
    commitment: str
    reference_profile: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumStageDeliverable:
    deliverable_id: str
    category: str
    asset_path: str
    stage: str
    commitment: str
    audience: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumExternalBridge:
    bridge_id: str
    upstream: str
    scope: str
    commitment: str
    replacement_plan: str
    exit_condition: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumPublicExampleReference:
    example_id: str
    scenario: str
    workflow_ids: Tuple[str, ...]
    circuit_package_id: str
    state_asset_id: str
    snapshot_asset_id: str
    measurement_archive_id: str
    noise_template_id: str
    variational_record_id: str
    asset_path: str
    public_sample: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class QuantumWorkspaceEntry:
    entry_id: str
    packet_id: str
    public_example_ids: Tuple[str, ...]
    acceptance_case_ids: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    asset_path: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("quantum", "workspace_entry", QUANTUM_STATE_FOUNDATION_VERSION, self)


def _parse_complex(value: complex | str | float | int) -> complex:
    if isinstance(value, complex):
        return value
    if isinstance(value, (float, int)):
        return complex(float(value), 0.0)
    return complex(str(value).replace(" ", ""))


def _parse_version(value: Mapping[str, Any] | None) -> QuantumVersion:
    value = value or {}
    return QuantumVersion(
        major=int(value.get("major", 1)),
        minor=int(value.get("minor", 0)),
        patch=int(value.get("patch", 0)),
        revision=int(value.get("revision", 0)),
    )


def _empty_circuit_package_ref() -> QuantumCircuitPackageRef:
    return QuantumCircuitPackageRef(
        package_id="",
        workspace_path="",
        qasm_entry="",
        qir_entry="",
        rewrite_chain_id="",
        version=QuantumVersion(major=1, minor=0, patch=0, revision=0),
    )


def _parse_version_trace(value: Mapping[str, Any] | None) -> QuantumVersionTrace:
    value = value or {}
    now_us = _now_us()
    return QuantumVersionTrace(
        schema_version=_parse_version(value.get("schema_version")),
        payload_version=_parse_version(value.get("payload_version")),
        created_at_us=int(value.get("created_at_us", now_us)),
        updated_at_us=int(value.get("updated_at_us", now_us)),
        parent_asset_id=str(value.get("parent_asset_id", "")),
        version_note=str(value.get("version_note", "")),
    )


def _default_encoding(storage_kind: QuantumStorageKind) -> QuantumEncoding:
    mapping = {
        QuantumStorageKind.STATE_VECTOR: QuantumEncoding.AMPLITUDE,
        QuantumStorageKind.DENSITY_MATRIX: QuantumEncoding.DENSITY_ROW_MAJOR,
        QuantumStorageKind.STABILIZER: QuantumEncoding.STABILIZER_BINARY,
        QuantumStorageKind.SPARSE_STATE: QuantumEncoding.SPARSE_COO,
    }
    return mapping[storage_kind]


def _hala_quantum_object_family(asset_kind: QuantumAssetKind) -> str:
    mapping = {
        QuantumAssetKind.STATE: "unified_quantum_state",
        QuantumAssetKind.SNAPSHOT: "state_snapshot_asset",
        QuantumAssetKind.MEASUREMENT_ARCHIVE: "measurement_archive_asset",
        QuantumAssetKind.NOISE_TEMPLATE: "noise_model_template_asset",
        QuantumAssetKind.VARIATIONAL_RECORD: "variational_experiment_record_asset",
        QuantumAssetKind.CIRCUIT_PACKAGE: "circuit_engineering_package_asset",
    }
    return mapping.get(asset_kind, "quantum_asset")


def _hala_quantum_object_role(
    asset_kind: QuantumAssetKind,
    storage_kind: QuantumStorageKind,
) -> str:
    if asset_kind == QuantumAssetKind.STATE:
        return storage_kind.value
    mapping = {
        QuantumAssetKind.SNAPSHOT: "snapshot",
        QuantumAssetKind.MEASUREMENT_ARCHIVE: "measurement_archive",
        QuantumAssetKind.NOISE_TEMPLATE: "noise_template",
        QuantumAssetKind.VARIATIONAL_RECORD: "variational_record",
        QuantumAssetKind.CIRCUIT_PACKAGE: "circuit_package",
    }
    return mapping.get(asset_kind, asset_kind.value)


def _hala_quantum_acceptance_diagnostic_tag(dimension: str) -> str:
    if dimension == "scale":
        return "quantum.acceptance.scale"
    if dimension == "noise_and_sampling":
        return "quantum.acceptance.noise_sampling"
    if dimension == "performance":
        return "quantum.acceptance.performance"
    return "quantum.acceptance.correctness"


def _hala_quantum_comparator_passes(comparator: str, observed_value: float, threshold: float) -> bool:
    if comparator == ">=":
        return observed_value >= threshold
    if comparator == "<=":
        return observed_value <= threshold
    if comparator == ">":
        return observed_value > threshold
    if comparator == "<":
        return observed_value < threshold
    if comparator == "==":
        return observed_value == threshold
    raise ValueError(f"unsupported comparator: {comparator}")


def _ordered_unique_strings(values: Sequence[str]) -> Tuple[str, ...]:
    ordered = []
    seen = set()
    for value in values:
        text = str(value)
        if not text or text in seen:
            continue
        seen.add(text)
        ordered.append(text)
    return tuple(ordered)


def _metadata_workflow_lanes(
    value: Mapping[str, Any] | None,
    *,
    workflow_tag: str,
    workflow_lanes: Sequence[str] = (),
) -> Tuple[str, ...]:
    value = value or {}
    explicit_lanes = tuple(str(item) for item in value.get("workflow_lanes", ()))
    return _ordered_unique_strings(
        tuple(str(item) for item in workflow_lanes)
        + explicit_lanes
        + ((workflow_tag,) if workflow_tag else ())
    )


def _merge_metadata_workflow_lanes(
    metadata: QuantumMetadata,
    workflow_lanes: Sequence[str] = (),
) -> QuantumMetadata:
    merged_lanes = _ordered_unique_strings(
        tuple(str(item) for item in workflow_lanes)
        + metadata.workflow_lanes
        + ((metadata.workflow_tag,) if metadata.workflow_tag else ())
    )
    workflow_tag = metadata.workflow_tag or (merged_lanes[0] if merged_lanes else "")
    if merged_lanes == metadata.workflow_lanes and workflow_tag == metadata.workflow_tag:
        return metadata
    return replace(metadata, workflow_tag=workflow_tag, workflow_lanes=merged_lanes)


def _metadata_workflow_diagnostics(metadata: QuantumMetadata) -> Tuple[DiagnosticRecord, ...]:
    if not metadata.workflow_lanes:
        return (
            _diag(
                "HALA_QUANTUM_METADATA_WORKFLOW_LANES_MISSING",
                DiagnosticSeverity.WARNING,
                "quantum asset metadata must preserve at least one workflow lane",
                {"asset_id": metadata.asset_id},
            ),
        )
    if metadata.workflow_tag not in metadata.workflow_lanes:
        return (
            _diag(
                "HALA_QUANTUM_METADATA_WORKFLOW_TAG_UNTRACKED",
                DiagnosticSeverity.WARNING,
                "primary workflow_tag must be included in the frozen workflow_lanes metadata",
                {
                    "asset_id": metadata.asset_id,
                    "workflow_tag": metadata.workflow_tag,
                    "workflow_lanes": metadata.workflow_lanes,
                },
            ),
        )
    return ()


def _metadata_object_identity_diagnostics(metadata: QuantumMetadata) -> Tuple[DiagnosticRecord, ...]:
    diagnostics = []
    expected_family = _hala_quantum_object_family(metadata.asset_kind)
    expected_role = _hala_quantum_object_role(metadata.asset_kind, metadata.storage_kind)
    if metadata.object_family != expected_family:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_METADATA_OBJECT_FAMILY_MISMATCH",
                DiagnosticSeverity.WARNING,
                "quantum asset metadata object_family must match the frozen formal object contract",
                {
                    "asset_id": metadata.asset_id,
                    "expected_object_family": expected_family,
                    "got_object_family": metadata.object_family,
                },
            )
        )
    if metadata.object_role != expected_role:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_METADATA_OBJECT_ROLE_MISMATCH",
                DiagnosticSeverity.WARNING,
                "quantum asset metadata object_role must match the frozen object semantics",
                {
                    "asset_id": metadata.asset_id,
                    "expected_object_role": expected_role,
                    "got_object_role": metadata.object_role,
                },
            )
        )
    return tuple(diagnostics)


_QUANTUM_REFERENCE_PROFILES: Tuple[str, ...] = (
    "qiskit_workflow_reference",
    "cirq_object_model_reference",
    "qutip_capability_threshold",
)

_QUANTUM_PHASE_PROGRESSION: Tuple[QuantumPhaseProgressionStep, ...] = (
    QuantumPhaseProgressionStep(
        stage="foundation_freeze",
        focus="Freeze the formal state, measurement, noise, and workspace bundle contracts.",
    ),
    QuantumPhaseProgressionStep(
        stage="first_usable",
        focus="Promote HaLa-owned gate execution and rewrite-chain paths into stable public workflows.",
    ),
    QuantumPhaseProgressionStep(
        stage="cross_module",
        focus="Bind noise propagation and archived evidence into cross-module reporting and data consumers.",
    ),
    QuantumPhaseProgressionStep(
        stage="performance_closure",
        focus="Graduate SIMD and GPU lanes with explicit fallback guarantees and user-visible speedup evidence.",
    ),
    QuantumPhaseProgressionStep(
        stage="industry_template",
        focus="Package repeatable domain templates around the stabilized runtime and bundle surfaces.",
    ),
    QuantumPhaseProgressionStep(
        stage="long_term_maintenance",
        focus="Sustain compatibility, regression archives, and bridge retirement without reopening the frozen contract.",
    ),
)

_QUANTUM_REQUIRED_PUBLIC_CAPABILITIES: Tuple[str, ...] = (
    "state_vector_object",
    "density_matrix_object",
    "stabilizer_state_object",
    "sparse_state_object",
    "state_snapshot_object",
    "circuit_engineering_package_object",
    "formal_metadata_header",
    "formal_workspace_record",
    "measurement_archive_object",
    "noise_model_template_object",
    "variational_experiment_record_object",
    "openqasm3_boundary",
    "qir_boundary",
)

_QUANTUM_REQUIRED_DELIVERY_CATEGORIES: Tuple[str, ...] = (
    "function",
    "performance",
    "diagnostic",
    "documentation",
    "template",
    "public_sample",
)

_QUANTUM_REQUIRED_PROMOTION_TRACKS: Tuple[str, ...] = (
    "complex_gate_matrix_update_core",
    "circuit_rewrite_execution_chain",
)

_QUANTUM_REQUIRED_MODULE_RELATION_PEERS: Tuple[str, ...] = (
    "circuit_modeling_validation",
    "gate_noise_simulation",
    "qiskit",
    "runtime.error_model",
)

_HALA_QUANTUM_SUMMARY_INTEGER_FIELDS = {
    "qubit_count",
    "basis_size",
    "logical_terms",
    "storage_bytes",
}

_QUANTUM_FORMAL_OBJECTS: Tuple[QuantumFormalObject, ...] = (
    QuantumFormalObject(
        object_id="unified_quantum_state",
        display_name="Unified Quantum State",
        asset_path="workspace/quantum/formal_objects/unified_quantum_state",
        asset_kind=QuantumAssetKind.STATE,
        storage_kinds=tuple(QuantumStorageKind),
        commitment="public_mainline",
        required_workflows=(
            "circuit_modeling_validation",
            "gate_noise_simulation",
            "variational_algorithm_experiment",
        ),
        integration_targets=(
            "desktop_shell_workspace",
            "task_scheduler",
            "project_engineering_space",
        ),
        diagnostic_tags=("quantum.state", "quantum.acceptance"),
    ),
    QuantumFormalObject(
        object_id="state_snapshot_asset",
        display_name="State Snapshot Asset",
        asset_path="workspace/quantum/formal_objects/state_snapshot_asset",
        asset_kind=QuantumAssetKind.SNAPSHOT,
        storage_kinds=tuple(QuantumStorageKind),
        commitment="public_mainline",
        required_workflows=(
            "circuit_modeling_validation",
            "gate_noise_simulation",
            "variational_algorithm_experiment",
        ),
        integration_targets=(
            "desktop_shell_workspace",
            "project_engineering_space",
            "unified_reporting",
        ),
        diagnostic_tags=("quantum.snapshot", "quantum.state"),
    ),
    QuantumFormalObject(
        object_id="measurement_archive_asset",
        display_name="Measurement Archive Asset",
        asset_path="workspace/quantum/formal_objects/measurement_archive_asset",
        asset_kind=QuantumAssetKind.MEASUREMENT_ARCHIVE,
        storage_kinds=tuple(QuantumStorageKind),
        commitment="public_mainline",
        required_workflows=(
            "gate_noise_simulation",
            "variational_algorithm_experiment",
            "circuit_modeling_validation",
        ),
        integration_targets=(
            "desktop_shell_workspace",
            "unified_reporting",
            "unified_database_consumers",
        ),
        diagnostic_tags=("quantum.measurement", "quantum.state"),
    ),
    QuantumFormalObject(
        object_id="noise_model_template_asset",
        display_name="Noise Model Template Asset",
        asset_path="src/hala/quantum/assets/quantum_noise_model_templates.json",
        asset_kind=QuantumAssetKind.NOISE_TEMPLATE,
        storage_kinds=(
            QuantumStorageKind.STATE_VECTOR,
            QuantumStorageKind.DENSITY_MATRIX,
        ),
        commitment="public_mainline",
        required_workflows=(
            "gate_noise_simulation",
            "variational_algorithm_experiment",
        ),
        integration_targets=(
            "project_engineering_space",
            "unified_reporting",
            "unified_database_consumers",
        ),
        diagnostic_tags=("quantum.noise.template", "quantum.measurement"),
    ),
    QuantumFormalObject(
        object_id="variational_experiment_record_asset",
        display_name="Variational Experiment Record Asset",
        asset_path="workspace/quantum/formal_objects/variational_experiment_record_asset",
        asset_kind=QuantumAssetKind.VARIATIONAL_RECORD,
        storage_kinds=(
            QuantumStorageKind.STATE_VECTOR,
            QuantumStorageKind.SPARSE_STATE,
        ),
        commitment="public_mainline",
        required_workflows=("variational_algorithm_experiment",),
        integration_targets=(
            "desktop_shell_workspace",
            "project_engineering_space",
            "unified_database_consumers",
        ),
        diagnostic_tags=("quantum.variational", "quantum.measurement"),
    ),
    QuantumFormalObject(
        object_id="circuit_engineering_package_asset",
        display_name="Circuit Engineering Package Asset",
        asset_path="src/hala/quantum/assets/quantum_circuit_engineering_package_template.json",
        asset_kind=QuantumAssetKind.CIRCUIT_PACKAGE,
        storage_kinds=tuple(QuantumStorageKind),
        commitment="public_mainline",
        required_workflows=(
            "circuit_modeling_validation",
            "gate_noise_simulation",
            "variational_algorithm_experiment",
        ),
        integration_targets=(
            "desktop_shell_workspace",
            "task_scheduler",
            "project_engineering_space",
            "unified_visualization",
            "unified_reporting",
            "unified_database_consumers",
        ),
        diagnostic_tags=("quantum.circuit.package", "quantum.state"),
    ),
)

_QUANTUM_WORKFLOW_CONTRACTS: Tuple[QuantumWorkflowContract, ...] = (
    QuantumWorkflowContract(
        workflow_id="circuit_modeling_validation",
        display_name="Circuit Modeling Validation",
        required_objects=(
            "circuit_engineering_package_asset",
            "unified_quantum_state",
            "state_snapshot_asset",
        ),
        outputs=("state_snapshot_asset", "measurement_archive_asset"),
        commitment="public_mainline",
    ),
    QuantumWorkflowContract(
        workflow_id="gate_noise_simulation",
        display_name="Gate Noise Simulation",
        required_objects=(
            "circuit_engineering_package_asset",
            "unified_quantum_state",
            "noise_model_template_asset",
            "measurement_archive_asset",
        ),
        outputs=("measurement_archive_asset", "noise_model_template_asset"),
        commitment="public_mainline",
    ),
    QuantumWorkflowContract(
        workflow_id="variational_algorithm_experiment",
        display_name="Variational Algorithm Experiment",
        required_objects=(
            "circuit_engineering_package_asset",
            "unified_quantum_state",
            "measurement_archive_asset",
            "variational_experiment_record_asset",
        ),
        outputs=(
            "state_snapshot_asset",
            "measurement_archive_asset",
            "variational_experiment_record_asset",
        ),
        commitment="public_mainline",
    ),
)

_QUANTUM_ACCEPTANCE_GATE_CONTRACTS: Tuple[QuantumAcceptanceGateContract, ...] = (
    QuantumAcceptanceGateContract(
        gate_id="state_fidelity_correctness",
        dimension="correctness",
        metric_id="state_fidelity",
        comparator=">=",
        threshold=0.999999,
        unit="ratio",
        evidence_assets=("src/hala/quantum/assets/quantum_acceptance_samples.json#bell_state_vector",),
    ),
    QuantumAcceptanceGateContract(
        gate_id="norm_error_correctness",
        dimension="correctness",
        metric_id="norm_error",
        comparator="<=",
        threshold=1.0e-9,
        unit="l2_error",
        evidence_assets=(
            "src/hala/quantum/assets/quantum_acceptance_samples.json#bell_state_vector",
            "src/hala/quantum/assets/quantum_acceptance_samples.json#vqe_sparse_ansatz",
        ),
    ),
    QuantumAcceptanceGateContract(
        gate_id="trace_error_correctness",
        dimension="correctness",
        metric_id="trace_error",
        comparator="<=",
        threshold=1.0e-9,
        unit="trace_error",
        evidence_assets=("src/hala/quantum/assets/quantum_acceptance_samples.json#bell_density_with_noise",),
    ),
    QuantumAcceptanceGateContract(
        gate_id="dense_scale_floor",
        dimension="scale",
        metric_id="dense_qubit_capacity",
        comparator=">=",
        threshold=8.0,
        unit="qubits",
        evidence_assets=("src/hala/quantum/assets/quantum_foundation_freeze_manifest.json",),
    ),
    QuantumAcceptanceGateContract(
        gate_id="sparse_scale_floor",
        dimension="scale",
        metric_id="sparse_terms",
        comparator=">=",
        threshold=1.0,
        unit="terms",
        evidence_assets=("src/hala/quantum/assets/quantum_acceptance_samples.json#vqe_sparse_ansatz",),
    ),
    QuantumAcceptanceGateContract(
        gate_id="sampling_confidence",
        dimension="noise_and_sampling",
        metric_id="sampling_confidence",
        comparator=">=",
        threshold=0.95,
        unit="ratio",
        evidence_assets=(
            "src/hala/quantum/assets/quantum_public_examples.json#example.teaching.bell",
            "src/hala/quantum/assets/quantum_public_examples.json#example.vqe.h2",
        ),
    ),
    QuantumAcceptanceGateContract(
        gate_id="measurement_shots",
        dimension="noise_and_sampling",
        metric_id="measurement_shots",
        comparator=">=",
        threshold=1024.0,
        unit="shots",
        evidence_assets=(
            "src/hala/quantum/assets/quantum_acceptance_samples.json#bell_state_vector",
            "src/hala/quantum/assets/quantum_public_examples.json#example.vqe.h2",
        ),
    ),
    QuantumAcceptanceGateContract(
        gate_id="avx2_promotion_target",
        dimension="performance",
        metric_id="avx2_gate_update_speedup",
        comparator=">=",
        threshold=1.15,
        unit="speedup",
        evidence_assets=("src/hala/quantum/assets/quantum_foundation_freeze_manifest.json",),
    ),
    QuantumAcceptanceGateContract(
        gate_id="low_end_fallback_regression",
        dimension="performance",
        metric_id="low_end_fallback_regression",
        comparator="<=",
        threshold=0.05,
        unit="ratio",
        evidence_assets=("src/hala/quantum/assets/quantum_foundation_freeze_manifest.json",),
    ),
)

_QUANTUM_TEMPLATE_ASSET_CONTRACTS: Tuple[QuantumTemplateAssetContract, ...] = (
    QuantumTemplateAssetContract(
        template_id="quantum_circuit_engineering_package_template",
        scenario="baseline_workspace_asset",
        workflow_id="circuit_modeling_validation",
        asset_path="src/hala/quantum/assets/quantum_circuit_engineering_package_template.json",
        commitment="public_mainline",
        reference_profile="qiskit_workflow_reference",
    ),
    QuantumTemplateAssetContract(
        template_id="quantum_noise_model_templates",
        scenario="noise_diagnostics_traceable",
        workflow_id="gate_noise_simulation",
        asset_path="src/hala/quantum/assets/quantum_noise_model_templates.json",
        commitment="public_mainline",
        reference_profile="qutip_capability_threshold",
    ),
    QuantumTemplateAssetContract(
        template_id="quantum_acceptance_samples",
        scenario="foundation_acceptance_suite",
        workflow_id="circuit_modeling_validation",
        asset_path="src/hala/quantum/assets/quantum_acceptance_samples.json",
        commitment="public_mainline",
        reference_profile="qutip_capability_threshold",
    ),
    QuantumTemplateAssetContract(
        template_id="quantum_public_examples",
        scenario="official_workspace_examples",
        workflow_id="variational_algorithm_experiment",
        asset_path="src/hala/quantum/assets/quantum_public_examples.json",
        commitment="public_mainline",
        reference_profile="cirq_object_model_reference",
    ),
    QuantumTemplateAssetContract(
        template_id="external_bridge_exit_plan",
        scenario="bridge_exit",
        workflow_id="gate_noise_simulation",
        asset_path="src/hala/quantum/assets/quantum_foundation_freeze_manifest.json",
        commitment="internal_validation",
        reference_profile="qiskit_workflow_reference",
    ),
    QuantumTemplateAssetContract(
        template_id="hardware_promotion_plan",
        scenario="hardware_assessment",
        workflow_id="gate_noise_simulation",
        asset_path="src/hala/quantum/assets/quantum_foundation_freeze_manifest.json",
        commitment="internal_validation",
        reference_profile="qutip_capability_threshold",
    ),
)

_QUANTUM_STAGE_DELIVERABLES: Tuple[QuantumStageDeliverable, ...] = (
    QuantumStageDeliverable(
        deliverable_id="foundation_function_contracts",
        category="function",
        asset_path="workspace/quantum/formal_objects",
        stage=QUANTUM_STATE_FOUNDATION_STAGE,
        commitment="public_mainline",
        audience=("quantum_algorithm_researcher", "quantum_simulation_engineer"),
    ),
    QuantumStageDeliverable(
        deliverable_id="foundation_performance_baseline",
        category="performance",
        asset_path="src/hala/quantum/assets/quantum_foundation_freeze_manifest.json",
        stage=QUANTUM_STATE_FOUNDATION_STAGE,
        commitment="public_mainline",
        audience=("quantum_simulation_engineer",),
    ),
    QuantumStageDeliverable(
        deliverable_id="foundation_diagnostic_contracts",
        category="diagnostics",
        asset_path="workspace/quantum/formal_objects/diagnostic_contracts",
        stage=QUANTUM_STATE_FOUNDATION_STAGE,
        commitment="public_mainline",
        audience=("quantum_algorithm_researcher", "quantum_simulation_engineer"),
    ),
    QuantumStageDeliverable(
        deliverable_id="foundation_reference_documentation",
        category="documentation",
        asset_path="src/hala/quantum/assets/quantum_foundation_freeze_manifest.json",
        stage=QUANTUM_STATE_FOUNDATION_STAGE,
        commitment="public_mainline",
        audience=("quantum_algorithm_researcher", "quantum_simulation_engineer"),
    ),
    QuantumStageDeliverable(
        deliverable_id="foundation_template_assets",
        category="templates",
        asset_path="src/hala/quantum/assets/quantum_circuit_engineering_package_template.json",
        stage=QUANTUM_STATE_FOUNDATION_STAGE,
        commitment="public_mainline",
        audience=("quantum_algorithm_researcher", "quantum_simulation_engineer"),
    ),
    QuantumStageDeliverable(
        deliverable_id="foundation_public_samples",
        category="public_samples",
        asset_path="src/hala/quantum/assets/quantum_public_examples.json",
        stage=QUANTUM_STATE_FOUNDATION_STAGE,
        commitment="public_mainline",
        audience=("quantum_algorithm_researcher", "quantum_simulation_engineer"),
    ),
)

_QUANTUM_EXTERNAL_BRIDGES: Tuple[QuantumExternalBridge, ...] = (
    QuantumExternalBridge(
        bridge_id="qiskit_workflow_bridge",
        upstream="Qiskit",
        scope="workflow organization, import_export compatibility, and acceptance crosscheck only",
        commitment="internal_validation",
        replacement_plan="promote HaLa-owned circuit package, state, snapshot, and measurement assets before first_usable",
        exit_condition="no production workflow depends on Qiskit runtime objects after foundation_freeze",
    ),
    QuantumExternalBridge(
        bridge_id="cirq_object_model_bridge",
        upstream="Cirq",
        scope="object model wording, template ergonomics, and user prompt comparison only",
        commitment="internal_validation",
        replacement_plan="keep Cirq as a migration reference while formal HaLa object names stay authoritative",
        exit_condition="public workspace bundles no longer require Cirq-side naming or packaging references",
    ),
    QuantumExternalBridge(
        bridge_id="qutip_capability_bridge",
        upstream="QuTiP",
        scope="capability threshold, test corpus, and format compatibility reference only",
        commitment="internal_validation",
        replacement_plan="retain only acceptance thresholds after HaLa-owned density-matrix and sparse-state baselines are complete",
        exit_condition="capability validation and interoperability evidence are produced only from HaLa-owned assets",
    ),
)

_QUANTUM_WORKSPACE_ENTRY = QuantumWorkspaceEntry(
    entry_id="workspace.quantum.state_representation.foundation",
    packet_id=QUANTUM_STATE_FOUNDATION_PACKET,
    public_example_ids=("example.teaching.bell", "example.vqe.h2"),
    acceptance_case_ids=(
        "bell_state_vector",
        "bell_density_with_noise",
        "ghz_stabilizer",
        "vqe_sparse_ansatz",
    ),
    integration_targets=(
        "desktop_shell_workspace",
        "task_scheduler",
        "project_engineering_space",
        "unified_visualization",
        "unified_reporting",
        "unified_database_consumers",
    ),
    asset_path="workspace/quantum/foundation_bundle",
)


def hala_quantum_acceptance_gate_default() -> QuantumAcceptanceGate:
    return QuantumAcceptanceGate(
        min_state_fidelity=0.999999,
        max_norm_error=1.0e-9,
        max_trace_error=1.0e-9,
        min_sampling_confidence=0.95,
        min_dense_qubit_capacity=8,
        min_sparse_terms=1,
        min_measurement_shots=1024,
        require_noise_diagnostics=True,
    )


_HALA_QUANTUM_STATE_VALIDATION_CODES = {
    "HALA_QUANTUM_STATE_VECTOR_SHAPE_MISMATCH",
    "HALA_QUANTUM_DENSITY_MATRIX_SHAPE_MISMATCH",
    "HALA_QUANTUM_DENSITY_MATRIX_HERMITIAN_MISMATCH",
    "HALA_QUANTUM_DENSITY_MATRIX_DIAGONAL_NEGATIVE",
    "HALA_QUANTUM_STABILIZER_LAYOUT_MISMATCH",
    "HALA_QUANTUM_STABILIZER_GENERATOR_WIDTH_MISMATCH",
    "HALA_QUANTUM_STABILIZER_GENERATOR_SYMBOL_INVALID",
    "HALA_QUANTUM_SPARSE_INDEX_OUT_OF_RANGE",
    "HALA_QUANTUM_SPARSE_INDEX_DUPLICATE",
    "HALA_QUANTUM_SPARSE_INDEX_ORDER_INVALID",
    "HALA_QUANTUM_SPARSE_ZERO_AMPLITUDE",
    "HALA_QUANTUM_NORM_OUT_OF_GATE",
    "HALA_QUANTUM_TRACE_OUT_OF_GATE",
    "HALA_QUANTUM_STATE_ACCEPTANCE_READY",
}


def hala_quantum_basis_size(qubit_count: int) -> int:
    if qubit_count < 0 or qubit_count >= 62:
        raise ValueError("qubit_count must be in [0, 61]")
    return 1 << int(qubit_count)


def _stabilizer_generator_body(generator: str) -> str:
    if generator[:1] in {"+", "-"}:
        return generator[1:]
    return generator


def _complex_is_effectively_zero(value: complex, *, tolerance: float) -> bool:
    return abs(value) <= max(tolerance, 1.0e-12)


def _metadata_from_mapping(
    value: Mapping[str, Any] | None,
    *,
    asset_kind: QuantumAssetKind,
    storage_kind: QuantumStorageKind,
    circuit_package: Optional[QuantumCircuitPackageRef] = None,
    workflow_lanes: Sequence[str] = (),
) -> QuantumMetadata:
    value = value or {}
    encoding = QuantumEncoding(value.get("encoding", _default_encoding(storage_kind).value))
    source_format = QuantumInteropFormat(value.get("source_format", QuantumInteropFormat.NONE.value))
    target_format = QuantumInteropFormat(value.get("target_format", QuantumInteropFormat.NONE.value))
    version_trace = _parse_version_trace(value.get("version_trace"))
    workflow_tag = str(value.get("workflow_tag", ""))
    normalized_workflow_lanes = _metadata_workflow_lanes(
        value,
        workflow_tag=workflow_tag,
        workflow_lanes=workflow_lanes,
    )
    if not workflow_tag and normalized_workflow_lanes:
        workflow_tag = normalized_workflow_lanes[0]
    object_family = str(value.get("object_family", _hala_quantum_object_family(asset_kind)))
    object_role = str(value.get("object_role", _hala_quantum_object_role(asset_kind, storage_kind)))
    return QuantumMetadata(
        asset_kind=asset_kind,
        storage_kind=storage_kind,
        encoding=encoding,
        source_format=source_format,
        target_format=target_format,
        unit_kind=str(value.get("unit_kind", "dimensionless")),
        scalar_type=str(value.get("scalar_type", "complex128" if storage_kind != QuantumStorageKind.STABILIZER else "uint8")),
        object_family=object_family,
        object_role=object_role,
        asset_id=str(value.get("asset_id", "")),
        display_name=str(value.get("display_name", "")),
        workspace_path=str(value.get("workspace_path", "")),
        producer=str(value.get("producer", "hala_quantum")),
        scenario_tag=str(value.get("scenario_tag", "")),
        workflow_tag=workflow_tag,
        workflow_lanes=normalized_workflow_lanes,
        diagnostic_tag=str(value.get("diagnostic_tag", f"quantum.{asset_kind.value}")),
        version_trace=version_trace,
        circuit_package=circuit_package or _empty_circuit_package_ref(),
    )


def _state_storage_bytes(storage_kind: QuantumStorageKind, scalar_type: str, logical_terms: int, qubit_count: int) -> int:
    scalar_bytes = {
        "complex64": 8,
        "complex128": 16,
        "float64": 8,
        "uint8": 1,
        "bool": 1,
    }.get(scalar_type, 16)
    if storage_kind == QuantumStorageKind.STABILIZER:
        if qubit_count <= 0 or logical_terms <= 0:
            return 0
        word_count = (int(qubit_count) + 63) // 64
        return int(logical_terms * (2 * word_count * 8 + 1))
    if storage_kind == QuantumStorageKind.SPARSE_STATE:
        return int(logical_terms * (scalar_bytes + 2 * 8))
    return int(logical_terms * scalar_bytes)


def _density_purity(matrix: Sequence[Sequence[complex]]) -> float:
    size = len(matrix)
    total = 0j
    for row in range(size):
        for col in range(size):
            total += matrix[row][col] * matrix[col][row]
    return float(total.real)


def _density_matrix_semantic_issues(
    matrix: Sequence[Sequence[complex]],
    *,
    tolerance: float,
) -> Tuple[Dict[str, Any], ...]:
    issues = []
    size = len(matrix)
    for row in range(size):
        diagonal = matrix[row][row]
        if abs(diagonal.imag) > tolerance:
            issues.append(
                {
                    "issue": "diagonal_imaginary",
                    "row": row,
                    "imaginary": diagonal.imag,
                    "tolerance": tolerance,
                }
            )
        if diagonal.real < -tolerance:
            issues.append(
                {
                    "issue": "diagonal_negative",
                    "row": row,
                    "real": diagonal.real,
                    "tolerance": tolerance,
                }
            )
        for col in range(row + 1, size):
            forward = matrix[row][col]
            backward = matrix[col][row]
            if abs(forward.real - backward.real) > tolerance or abs(forward.imag + backward.imag) > tolerance:
                issues.append(
                    {
                        "issue": "hermitian_mismatch",
                        "row": row,
                        "col": col,
                        "forward": str(forward),
                        "backward": str(backward),
                        "tolerance": tolerance,
                    }
                )
    return tuple(issues)


def hala_quantum_state_summary_from_payload(
    *,
    storage_kind: QuantumStorageKind,
    qubit_count: int,
    scalar_type: str,
    amplitudes: Sequence[complex] = (),
    matrix: Sequence[Sequence[complex]] = (),
    generators: Sequence[str] = (),
    terms: Sequence[Tuple[int, complex]] = (),
) -> QuantumStateSummary:
    basis_size = hala_quantum_basis_size(qubit_count)
    if storage_kind == QuantumStorageKind.STATE_VECTOR:
        norm_l2_sq = float(sum(abs(value) ** 2 for value in amplitudes))
        logical_terms = len(tuple(amplitudes))
        return QuantumStateSummary(
            qubit_count=qubit_count,
            basis_size=basis_size,
            logical_terms=logical_terms,
            storage_bytes=_state_storage_bytes(storage_kind, scalar_type, logical_terms, qubit_count),
            norm_l2_sq=norm_l2_sq,
            trace_real=1.0,
            purity_hint=1.0,
        )
    if storage_kind == QuantumStorageKind.DENSITY_MATRIX:
        flat = [cell for row in matrix for cell in row]
        trace_real = float(sum(matrix[i][i].real for i in range(len(matrix))))
        norm_l2_sq = float(sum(abs(value) ** 2 for value in flat))
        logical_terms = len(flat)
        return QuantumStateSummary(
            qubit_count=qubit_count,
            basis_size=basis_size,
            logical_terms=logical_terms,
            storage_bytes=_state_storage_bytes(storage_kind, scalar_type, logical_terms, qubit_count),
            norm_l2_sq=norm_l2_sq,
            trace_real=trace_real,
            purity_hint=_density_purity(matrix) if matrix else 0.0,
        )
    if storage_kind == QuantumStorageKind.STABILIZER:
        logical_terms = len(tuple(generators))
        return QuantumStateSummary(
            qubit_count=qubit_count,
            basis_size=basis_size,
            logical_terms=logical_terms,
            storage_bytes=_state_storage_bytes(storage_kind, scalar_type, logical_terms, qubit_count),
            norm_l2_sq=1.0,
            trace_real=1.0,
            purity_hint=1.0,
        )
    norm_l2_sq = float(sum(abs(amplitude) ** 2 for _, amplitude in terms))
    logical_terms = len(tuple(terms))
    return QuantumStateSummary(
        qubit_count=qubit_count,
        basis_size=basis_size,
        logical_terms=logical_terms,
        storage_bytes=_state_storage_bytes(storage_kind, scalar_type, logical_terms, qubit_count),
        norm_l2_sq=norm_l2_sq,
        trace_real=1.0,
        purity_hint=1.0,
    )


def hala_quantum_validate_state_asset(state: QuantumStateAsset) -> Tuple[DiagnosticRecord, ...]:
    diagnostics = [
        item for item in state.diagnostics if item.code not in _HALA_QUANTUM_STATE_VALIDATION_CODES
    ]
    basis_size = hala_quantum_basis_size(state.qubit_count)
    gate = state.acceptance
    norm_error = abs(state.summary.norm_l2_sq - 1.0)
    trace_error = (
        0.0
        if state.metadata.storage_kind != QuantumStorageKind.DENSITY_MATRIX
        else abs(state.summary.trace_real - 1.0)
    )

    if state.metadata.storage_kind == QuantumStorageKind.STATE_VECTOR and len(state.amplitudes) != basis_size:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_STATE_VECTOR_SHAPE_MISMATCH",
                DiagnosticSeverity.WARNING,
                "state-vector basis size does not match qubit count",
                {"expected": basis_size, "got": len(state.amplitudes)},
            )
        )
    elif state.metadata.storage_kind == QuantumStorageKind.DENSITY_MATRIX:
        rows = len(state.matrix)
        cols = 0 if not state.matrix else len(state.matrix[0])
        shape_valid = rows == basis_size and cols == basis_size and all(len(row) == cols for row in state.matrix)
        if not shape_valid:
            diagnostics.append(
                _diag(
                    "HALA_QUANTUM_DENSITY_MATRIX_SHAPE_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "density-matrix shape does not match qubit count",
                    {"expected": [basis_size, basis_size], "got": [rows, cols]},
                )
            )
        else:
            semantic_issues = _density_matrix_semantic_issues(
                state.matrix,
                tolerance=gate.max_trace_error,
            )
            hermitian_issues = tuple(
                item
                for item in semantic_issues
                if item["issue"] in {"diagonal_imaginary", "hermitian_mismatch"}
            )
            if hermitian_issues:
                diagnostics.append(
                    _diag(
                        "HALA_QUANTUM_DENSITY_MATRIX_HERMITIAN_MISMATCH",
                        DiagnosticSeverity.WARNING,
                        "density matrix must remain Hermitian under the frozen state contract",
                        {"issues": hermitian_issues[:8]},
                    )
                )
            negative_diagonal = tuple(
                item for item in semantic_issues if item["issue"] == "diagonal_negative"
            )
            if negative_diagonal:
                diagnostics.append(
                    _diag(
                        "HALA_QUANTUM_DENSITY_MATRIX_DIAGONAL_NEGATIVE",
                        DiagnosticSeverity.WARNING,
                        "density matrix diagonal entries must remain non-negative probabilities",
                        {"issues": negative_diagonal[:8]},
                    )
                )
    elif state.metadata.storage_kind == QuantumStorageKind.STABILIZER:
        if len(state.generators) > state.qubit_count:
            diagnostics.append(
                _diag(
                    "HALA_QUANTUM_STABILIZER_LAYOUT_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "stabilizer generator count exceeds qubit count",
                    {"generator_count": len(state.generators), "qubit_count": state.qubit_count},
                )
            )
        bad_widths = [
            {
                "index": index,
                "generator": generator,
                "expected_width": state.qubit_count,
                "got_width": len(_stabilizer_generator_body(generator)),
            }
            for index, generator in enumerate(state.generators)
            if len(_stabilizer_generator_body(generator)) != state.qubit_count
        ]
        if bad_widths:
            diagnostics.append(
                _diag(
                    "HALA_QUANTUM_STABILIZER_GENERATOR_WIDTH_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "stabilizer generator width does not match qubit count",
                    {"invalid_generators": bad_widths[:8], "qubit_count": state.qubit_count},
                )
            )
        invalid_symbols = []
        for index, generator in enumerate(state.generators):
            body = _stabilizer_generator_body(generator)
            bad_symbols = sorted({symbol for symbol in body if symbol not in {"I", "X", "Y", "Z"}})
            if bad_symbols:
                invalid_symbols.append(
                    {
                        "index": index,
                        "generator": generator,
                        "invalid_symbols": bad_symbols,
                    }
                )
        if invalid_symbols:
            diagnostics.append(
                _diag(
                    "HALA_QUANTUM_STABILIZER_GENERATOR_SYMBOL_INVALID",
                    DiagnosticSeverity.WARNING,
                    "stabilizer generator contains symbols outside the frozen Pauli alphabet",
                    {"invalid_generators": invalid_symbols[:8]},
                )
            )
    elif state.metadata.storage_kind == QuantumStorageKind.SPARSE_STATE:
        bad_indices = [index for index, _ in state.terms if index < 0 or index >= basis_size]
        if bad_indices:
            diagnostics.append(
                _diag(
                    "HALA_QUANTUM_SPARSE_INDEX_OUT_OF_RANGE",
                    DiagnosticSeverity.WARNING,
                    "sparse-state term index is outside the basis range",
                    {"invalid_indices": bad_indices[:8], "basis_size": basis_size},
                )
            )
        seen_indices: Dict[int, int] = {}
        duplicate_indices = []
        bad_order = []
        zero_terms = []
        previous_index: Optional[int] = None
        for position, (basis_index, amplitude) in enumerate(state.terms):
            if basis_index in seen_indices:
                duplicate_indices.append(
                    {
                        "basis_index": basis_index,
                        "first_position": seen_indices[basis_index],
                        "duplicate_position": position,
                    }
                )
            else:
                seen_indices[basis_index] = position
            if previous_index is not None and basis_index <= previous_index:
                bad_order.append(
                    {
                        "position": position,
                        "previous_basis_index": previous_index,
                        "basis_index": basis_index,
                    }
                )
            previous_index = basis_index
            if _complex_is_effectively_zero(amplitude, tolerance=gate.max_norm_error):
                zero_terms.append(
                    {
                        "position": position,
                        "basis_index": basis_index,
                        "amplitude": amplitude,
                    }
                )
        if duplicate_indices:
            diagnostics.append(
                _diag(
                    "HALA_QUANTUM_SPARSE_INDEX_DUPLICATE",
                    DiagnosticSeverity.WARNING,
                    "sparse-state basis indices must remain unique under the frozen asset contract",
                    {"duplicate_terms": duplicate_indices[:8]},
                )
            )
        if bad_order:
            diagnostics.append(
                _diag(
                    "HALA_QUANTUM_SPARSE_INDEX_ORDER_INVALID",
                    DiagnosticSeverity.WARNING,
                    "sparse-state basis indices must be strictly increasing for stable compare and archive flows",
                    {"invalid_order_terms": bad_order[:8]},
                )
            )
        if zero_terms:
            diagnostics.append(
                _diag(
                    "HALA_QUANTUM_SPARSE_ZERO_AMPLITUDE",
                    DiagnosticSeverity.WARNING,
                    "sparse-state zero-amplitude terms are not allowed in frozen workspace assets",
                    {"zero_terms": zero_terms[:8]},
                )
            )

    if state.metadata.storage_kind != QuantumStorageKind.DENSITY_MATRIX and norm_error > gate.max_norm_error:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_NORM_OUT_OF_GATE",
                DiagnosticSeverity.WARNING,
                "state norm exceeds the frozen acceptance gate",
                {"norm_error": norm_error, "limit": gate.max_norm_error},
            )
        )
    if trace_error > gate.max_trace_error:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_TRACE_OUT_OF_GATE",
                DiagnosticSeverity.WARNING,
                "density-matrix trace exceeds the frozen acceptance gate",
                {"trace_error": trace_error, "limit": gate.max_trace_error},
            )
        )
    if not any(item.severity == DiagnosticSeverity.WARNING for item in diagnostics):
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_STATE_ACCEPTANCE_READY",
                DiagnosticSeverity.INFO,
                "state satisfies the frozen foundation-freeze acceptance gates",
                {"storage_kind": state.metadata.storage_kind.value, "qubit_count": state.qubit_count},
            )
        )
    return tuple(diagnostics)


def hala_quantum_state_asset_from_mapping(
    value: Mapping[str, Any],
    *,
    asset_kind: QuantumAssetKind = QuantumAssetKind.STATE,
    circuit_package: Optional[QuantumCircuitPackageRef] = None,
    acceptance: Optional[QuantumAcceptanceGate] = None,
    workflow_lanes: Sequence[str] = (),
) -> QuantumStateAsset:
    storage_kind = QuantumStorageKind(value.get("storage_kind", value.get("kind", "state_vector")))
    metadata = _metadata_from_mapping(
        value,
        asset_kind=asset_kind,
        storage_kind=storage_kind,
        circuit_package=circuit_package,
        workflow_lanes=workflow_lanes,
    )
    qubit_count = int(value.get("qubit_count", 0))
    amplitudes = tuple(_parse_complex(item) for item in value.get("amplitudes", ()))
    matrix = tuple(tuple(_parse_complex(cell) for cell in row) for row in value.get("matrix", ()))
    generators = tuple(str(item) for item in value.get("generators", ()))
    terms = tuple((int(item["basis_index"]), _parse_complex(item["amplitude"])) for item in value.get("terms", ()))
    gate = acceptance or hala_quantum_acceptance_gate_default()
    summary = hala_quantum_state_summary_from_payload(
        storage_kind=storage_kind,
        qubit_count=qubit_count,
        scalar_type=metadata.scalar_type,
        amplitudes=amplitudes,
        matrix=matrix,
        generators=generators,
        terms=terms,
    )
    state = QuantumStateAsset(
        metadata=metadata,
        acceptance=gate,
        summary=summary,
        diagnostics=(),
        qubit_count=qubit_count,
        amplitudes=amplitudes,
        matrix=matrix,
        generators=generators,
        terms=terms,
    )
    diagnostics = list(_metadata_workflow_diagnostics(metadata))
    diagnostics.extend(_metadata_object_identity_diagnostics(metadata))
    diagnostics.extend(hala_quantum_validate_state_asset(state))
    expected_encoding = {
        QuantumStorageKind.STATE_VECTOR: QuantumEncoding.AMPLITUDE,
        QuantumStorageKind.DENSITY_MATRIX: QuantumEncoding.DENSITY_ROW_MAJOR,
        QuantumStorageKind.STABILIZER: QuantumEncoding.STABILIZER_BINARY,
        QuantumStorageKind.SPARSE_STATE: QuantumEncoding.SPARSE_COO,
    }[storage_kind]
    if metadata.encoding != expected_encoding:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_STATE_ENCODING_MISMATCH",
                DiagnosticSeverity.WARNING,
                "state encoding does not match the frozen storage-kind contract",
                {"storage_kind": storage_kind.value, "expected": expected_encoding.value, "got": metadata.encoding.value},
            )
        )
    if storage_kind == QuantumStorageKind.STABILIZER:
        valid_scalar_types = {"uint8", "bool"}
    else:
        valid_scalar_types = {"complex64", "complex128"}
    if metadata.scalar_type not in valid_scalar_types:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_STATE_SCALAR_TYPE_MISMATCH",
                DiagnosticSeverity.WARNING,
                "state scalar type does not match the frozen storage-kind contract",
                {"storage_kind": storage_kind.value, "expected_any_of": tuple(sorted(valid_scalar_types)), "got": metadata.scalar_type},
            )
        )
    return replace(state, diagnostics=tuple(diagnostics))


def hala_quantum_snapshot_asset_from_mapping(
    value: Mapping[str, Any],
    *,
    state: QuantumStateAsset,
    circuit_package: Optional[QuantumCircuitPackageRef] = None,
    workflow_lanes: Sequence[str] = (),
) -> QuantumSnapshotAsset:
    metadata = _metadata_from_mapping(
        value,
        asset_kind=QuantumAssetKind.SNAPSHOT,
        storage_kind=state.metadata.storage_kind,
        circuit_package=circuit_package or state.metadata.circuit_package,
        workflow_lanes=workflow_lanes,
    )
    diagnostics = list(_metadata_workflow_diagnostics(metadata))
    diagnostics.extend(_metadata_object_identity_diagnostics(metadata))
    source_state_id = str(value.get("source_state_id", state.metadata.asset_id))
    if source_state_id != state.metadata.asset_id:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_SNAPSHOT_SOURCE_MISMATCH",
                DiagnosticSeverity.WARNING,
                "snapshot source_state_id does not match the bound state asset",
                {"expected": state.metadata.asset_id, "got": source_state_id},
            )
        )
    if not diagnostics:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_SNAPSHOT_READY",
                DiagnosticSeverity.INFO,
                "snapshot is linked to a formal quantum state asset",
                {"source_state_id": state.metadata.asset_id},
            )
        )
    return QuantumSnapshotAsset(
        metadata=metadata,
        source_summary=state.summary,
        diagnostics=tuple(diagnostics),
        source_state_id=source_state_id,
        circuit_step=int(value.get("circuit_step", 0)),
        measurement_epoch=int(value.get("measurement_epoch", 0)),
        workflow_phase=str(value.get("workflow_phase", state.metadata.workflow_tag or "execution")),
    )


def hala_quantum_measurement_archive_asset_from_mapping(
    value: Mapping[str, Any],
    *,
    snapshot: QuantumSnapshotAsset,
    circuit_package: Optional[QuantumCircuitPackageRef] = None,
    workflow_lanes: Sequence[str] = (),
) -> QuantumMeasurementArchiveAsset:
    metadata = _metadata_from_mapping(
        value,
        asset_kind=QuantumAssetKind.MEASUREMENT_ARCHIVE,
        storage_kind=snapshot.metadata.storage_kind,
        circuit_package=circuit_package or snapshot.metadata.circuit_package,
        workflow_lanes=workflow_lanes,
    )
    bins = tuple(
        QuantumMeasurementBin(
            outcome_bits=str(item["outcome_bits"]),
            shots=int(item["shots"]),
            probability=float(item["probability"]),
            expectation=float(item.get("expectation", 0.0)),
        )
        for item in value.get("bins", ())
    )
    shot_count = int(sum(item.shots for item in bins))
    archive_qubit_count = int(value.get("qubit_count", snapshot.source_summary.qubit_count))
    diagnostics = list(_metadata_workflow_diagnostics(metadata))
    diagnostics.extend(_metadata_object_identity_diagnostics(metadata))
    source_snapshot_id = str(value.get("source_snapshot_id", snapshot.metadata.asset_id))
    if source_snapshot_id != snapshot.metadata.asset_id:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_MEASUREMENT_SOURCE_MISMATCH",
                DiagnosticSeverity.WARNING,
                "measurement archive source_snapshot_id does not match the bound snapshot asset",
                {"expected": snapshot.metadata.asset_id, "got": source_snapshot_id},
            )
        )
    if archive_qubit_count != snapshot.source_summary.qubit_count:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_MEASUREMENT_QUBIT_COUNT_MISMATCH",
                DiagnosticSeverity.WARNING,
                "measurement archive qubit_count does not match the bound snapshot summary",
                {
                    "expected": snapshot.source_summary.qubit_count,
                    "got": archive_qubit_count,
                },
            )
        )
    probability_sum = sum(item.probability for item in bins)
    if bins and abs(probability_sum - 1.0) > 1.0e-6:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_MEASUREMENT_PROBABILITY_SUM",
                DiagnosticSeverity.WARNING,
                "measurement archive probabilities do not sum to one",
                {"probability_sum": probability_sum},
            )
        )
    if bins and shot_count <= 0:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_MEASUREMENT_SHOT_COUNT_INVALID",
                DiagnosticSeverity.WARNING,
                "measurement archive bins must resolve to a positive total shot count",
                {"shot_count": shot_count},
            )
        )
    if bins:
        invalid_bins = []
        for item in bins:
            if len(item.outcome_bits) != snapshot.source_summary.qubit_count:
                invalid_bins.append(
                    {
                        "outcome_bits": item.outcome_bits,
                        "issue": "bit_length",
                        "expected_length": snapshot.source_summary.qubit_count,
                    }
                )
                continue
            if any(bit not in {"0", "1"} for bit in item.outcome_bits):
                invalid_bins.append(
                    {
                        "outcome_bits": item.outcome_bits,
                        "issue": "non_binary_symbol",
                    }
                )
                continue
            if item.shots <= 0:
                invalid_bins.append(
                    {
                        "outcome_bits": item.outcome_bits,
                        "issue": "non_positive_shots",
                        "shots": item.shots,
                    }
                )
                continue
            if not 0.0 <= item.probability <= 1.0:
                invalid_bins.append(
                    {
                        "outcome_bits": item.outcome_bits,
                        "issue": "probability_out_of_range",
                        "probability": item.probability,
                    }
                )
                continue
            if shot_count > 0:
                expected_probability = float(item.shots) / float(shot_count)
            else:
                expected_probability = 0.0
            if shot_count > 0 and abs(item.probability - expected_probability) > 1.0e-6:
                invalid_bins.append(
                    {
                        "outcome_bits": item.outcome_bits,
                        "issue": "probability_shot_mismatch",
                        "expected_probability": expected_probability,
                        "got": item.probability,
                    }
                )
        if invalid_bins:
            diagnostics.append(
                _diag(
                    "HALA_QUANTUM_MEASUREMENT_BIN_CONTRACT_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "measurement archive bins are not consistent with qubit width or shot counts",
                    {"invalid_bins": invalid_bins[:8]},
                )
            )
    sampling_confidence = 0.0 if shot_count <= 0 else 1.0 - 1.0 / math.sqrt(float(shot_count))
    if shot_count > 0 and sampling_confidence < hala_quantum_acceptance_gate_default().min_sampling_confidence:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_MEASUREMENT_CONFIDENCE_LOW",
                DiagnosticSeverity.WARNING,
                "measurement archive shot count is below the frozen confidence gate",
                {"sampling_confidence": sampling_confidence},
            )
        )
    if not diagnostics:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_MEASUREMENT_ARCHIVE_READY",
                DiagnosticSeverity.INFO,
                "measurement archive is linked to a real workflow snapshot",
                {"shot_count": shot_count},
            )
        )
    return QuantumMeasurementArchiveAsset(
        metadata=metadata,
        source_summary=snapshot.source_summary,
        diagnostics=tuple(diagnostics),
        qubit_count=archive_qubit_count,
        shot_count=shot_count,
        bins=bins,
        source_snapshot_id=source_snapshot_id,
        basis_tag=str(value.get("basis_tag", "computational_z")),
    )


def hala_quantum_noise_template_asset_from_mapping(
    value: Mapping[str, Any],
    *,
    workflow_lanes: Sequence[str] = (),
) -> QuantumNoiseTemplateAsset:
    metadata = _metadata_from_mapping(
        value.get("metadata"),
        asset_kind=QuantumAssetKind.NOISE_TEMPLATE,
        storage_kind=QuantumStorageKind.DENSITY_MATRIX,
        workflow_lanes=workflow_lanes,
    )
    bridge_policy = value.get("bridge_policy", {})
    diagnostic_log = tuple(
        QuantumNoiseDiagnostic(
            code=str(item["code"]),
            status=str(item.get("status", "")),
            severity=float(item.get("severity", 0.0)),
            message=str(item.get("message", "")),
        )
        for item in value.get("diagnostic_log", ())
    )
    diagnostics = list(_metadata_workflow_diagnostics(metadata))
    diagnostics.extend(_metadata_object_identity_diagnostics(metadata))
    if not diagnostic_log:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_NOISE_TEMPLATE_DIAGNOSTIC_LOG_MISSING",
                DiagnosticSeverity.WARNING,
                "noise template is missing the diagnostic history required by the frozen asset contract",
                {"asset_id": metadata.asset_id},
            )
        )
    if not bridge_policy.get("replacement_plan"):
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_NOISE_TEMPLATE_REPLACEMENT_PLAN_MISSING",
                DiagnosticSeverity.WARNING,
                "noise template bridge policy is missing a replacement plan",
                {"asset_id": metadata.asset_id},
            )
        )
    if not bridge_policy.get("exit_condition"):
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_NOISE_TEMPLATE_EXIT_CONDITION_MISSING",
                DiagnosticSeverity.WARNING,
                "noise template bridge policy is missing an exit condition",
                {"asset_id": metadata.asset_id},
            )
        )
    parameter_issues = []
    for item in value.get("parameters", ()):
        min_value = float(item.get("min_value", item["value"]))
        max_value = float(item.get("max_value", item["value"]))
        current_value = float(item["value"])
        if min_value > max_value or current_value < min_value or current_value > max_value:
            parameter_issues.append(
                {
                    "name": str(item["name"]),
                    "value": current_value,
                    "min_value": min_value,
                    "max_value": max_value,
                }
            )
    if parameter_issues:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_NOISE_TEMPLATE_PARAMETER_RANGE_INVALID",
                DiagnosticSeverity.WARNING,
                "noise template parameters fall outside their frozen value ranges",
                {"parameter_issues": parameter_issues[:8]},
            )
        )
    if not any(item.severity == DiagnosticSeverity.WARNING for item in diagnostics):
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_NOISE_TEMPLATE_READY",
                DiagnosticSeverity.INFO,
                "noise template carries metadata, diagnostics, and version trace",
                {"asset_id": metadata.asset_id},
            )
        )
    return QuantumNoiseTemplateAsset(
        metadata=metadata,
        diagnostics=tuple(diagnostics),
        channel=QuantumNoiseChannel(value.get("channel", QuantumNoiseChannel.IDENTITY.value)),
        qubit_arity=int(value.get("qubit_arity", 1)),
        parameters=tuple(
            QuantumNoiseParameter(
                name=str(item["name"]),
                value=float(item["value"]),
                min_value=float(item.get("min_value", item["value"])),
                max_value=float(item.get("max_value", item["value"])),
            )
            for item in value.get("parameters", ())
        ),
        diagnostic_log=diagnostic_log,
        bridge_scope=str(bridge_policy.get("bridge_scope", "")),
        replacement_plan=str(bridge_policy.get("replacement_plan", "")),
        exit_condition=str(bridge_policy.get("exit_condition", "")),
    )


def hala_quantum_variational_record_asset_from_mapping(
    value: Mapping[str, Any],
    *,
    circuit_package: QuantumCircuitEngineeringPackage,
    measurement_archive: QuantumMeasurementArchiveAsset,
    workflow_lanes: Sequence[str] = (),
) -> QuantumVariationalExperimentRecord:
    metadata = _metadata_from_mapping(
        value,
        asset_kind=QuantumAssetKind.VARIATIONAL_RECORD,
        storage_kind=measurement_archive.metadata.storage_kind,
        circuit_package=circuit_package.to_circuit_package_ref(),
        workflow_lanes=workflow_lanes,
    )
    iterations = tuple(
        QuantumVariationalIteration(
            iteration=int(item["iteration"]),
            objective=float(item["objective"]),
            gradient_norm=float(item["gradient_norm"]),
            parameter_norm=float(item["parameter_norm"]),
            shot_budget=float(item["shot_budget"]),
        )
        for item in value.get("iterations", ())
    )
    best_objective = float(min((item.objective for item in iterations), default=float("inf")))
    best_iteration = int(min((item.iteration for item in iterations if item.objective == best_objective), default=-1))
    diagnostics = list(_metadata_workflow_diagnostics(metadata))
    diagnostics.extend(_metadata_object_identity_diagnostics(metadata))
    if str(value.get("circuit_package_id", circuit_package.metadata.asset_id)) != circuit_package.metadata.asset_id:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_VARIATIONAL_PACKAGE_MISMATCH",
                DiagnosticSeverity.WARNING,
                "variational record does not point at the bound circuit package asset",
                {"expected": circuit_package.metadata.asset_id, "got": value.get("circuit_package_id")},
            )
        )
    if str(value.get("measurement_archive_id", measurement_archive.metadata.asset_id)) != measurement_archive.metadata.asset_id:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_VARIATIONAL_MEASUREMENT_MISMATCH",
                DiagnosticSeverity.WARNING,
                "variational record does not point at the bound measurement archive asset",
                {"expected": measurement_archive.metadata.asset_id, "got": value.get("measurement_archive_id")},
            )
        )
    parameter_count = int(value.get("parameter_count", 0))
    initial_parameters = tuple(float(item) for item in value.get("initial_parameters", ()))
    if parameter_count <= 0 or (initial_parameters and len(initial_parameters) != parameter_count):
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_VARIATIONAL_PARAMETER_COUNT_MISMATCH",
                DiagnosticSeverity.WARNING,
                "variational record parameter count does not match its frozen parameter payload",
                {"parameter_count": parameter_count, "initial_parameter_count": len(initial_parameters)},
            )
        )
    if not iterations:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_VARIATIONAL_ITERATIONS_MISSING",
                DiagnosticSeverity.WARNING,
                "variational record must carry at least one frozen iteration for replay and comparison",
                {"asset_id": metadata.asset_id},
            )
        )
    best_snapshot_id = str(value.get("best_snapshot_id", measurement_archive.source_snapshot_id))
    if best_snapshot_id != measurement_archive.source_snapshot_id:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_VARIATIONAL_SNAPSHOT_MISMATCH",
                DiagnosticSeverity.WARNING,
                "variational record best snapshot does not match the bound measurement archive snapshot",
                {"expected": measurement_archive.source_snapshot_id, "got": best_snapshot_id},
            )
        )
    if any(item.shot_budget <= 0.0 for item in iterations):
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_VARIATIONAL_SHOT_BUDGET_INVALID",
                DiagnosticSeverity.WARNING,
                "variational record contains a non-positive shot budget",
                {"asset_id": metadata.asset_id},
            )
        )
    if not diagnostics:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_VARIATIONAL_RECORD_READY",
                DiagnosticSeverity.INFO,
                "variational record is recognized as a formal workspace object",
                {"iteration_count": len(iterations)},
            )
        )
    return QuantumVariationalExperimentRecord(
        metadata=metadata,
        diagnostics=tuple(diagnostics),
        parameter_count=parameter_count,
        iteration_count=len(iterations),
        best_objective=best_objective,
        best_iteration=best_iteration,
        best_snapshot_id=best_snapshot_id,
        circuit_package_id=str(value.get("circuit_package_id", circuit_package.metadata.asset_id)),
        measurement_archive_id=str(value.get("measurement_archive_id", measurement_archive.metadata.asset_id)),
        optimizer_tag=str(value.get("optimizer_tag", "")),
        initial_parameters=initial_parameters,
        iterations=iterations,
    )


def hala_quantum_circuit_engineering_package_from_mapping(
    value: Mapping[str, Any],
    *,
    state_asset_id: str = "",
    noise_template_id: str = "",
    measurement_archive_id: str = "",
    variational_record_id: str = "",
    workflow_lanes: Sequence[str] = (),
) -> QuantumCircuitEngineeringPackage:
    metadata = _metadata_from_mapping(
        value,
        asset_kind=QuantumAssetKind.CIRCUIT_PACKAGE,
        storage_kind=QuantumStorageKind.STATE_VECTOR,
        workflow_lanes=workflow_lanes,
    )
    diagnostics = list(_metadata_workflow_diagnostics(metadata))
    diagnostics.extend(_metadata_object_identity_diagnostics(metadata))
    explicit_state_asset_id = str(value.get("state_asset_id", ""))
    explicit_noise_template_id = str(value.get("noise_template_id", ""))
    explicit_measurement_archive_id = str(value.get("measurement_archive_id", ""))
    explicit_variational_record_id = str(value.get("variational_record_id", ""))
    if not value.get("qasm_entry") and not value.get("interop_boundaries", {}).get("openqasm3"):
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_CIRCUIT_PACKAGE_QASM_MISSING",
                DiagnosticSeverity.WARNING,
                "circuit package template is missing an OpenQASM3 boundary",
                {"asset_id": metadata.asset_id},
            )
        )
    if not value.get("qir_entry") and not value.get("interop_boundaries", {}).get("qir"):
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_CIRCUIT_PACKAGE_QIR_MISSING",
                DiagnosticSeverity.WARNING,
                "circuit package template is missing a QIR boundary",
                {"asset_id": metadata.asset_id},
            )
        )
    interop_formats = tuple(
        QuantumInteropFormat(item)
        for item in value.get(
            "interop_formats",
            tuple(key for key in value.get("interop_boundaries", {}).keys() if key in QuantumInteropFormat._value2member_map_),
        )
    )
    rewrite_stages = tuple(str(item) for item in value.get("rewrite_chain", {}).get("stages", ()))
    if not value.get("rewrite_chain_id") and not value.get("rewrite_chain", {}).get("rewrite_chain_id"):
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_CIRCUIT_PACKAGE_REWRITE_CHAIN_MISSING",
                DiagnosticSeverity.WARNING,
                "circuit package is missing the stable rewrite-chain identifier required for diagnostics and comparison",
                {"asset_id": metadata.asset_id},
            )
        )
    if not rewrite_stages and int(value.get("rewrite_stage_count", 0)) <= 0:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_CIRCUIT_PACKAGE_REWRITE_STAGES_MISSING",
                DiagnosticSeverity.WARNING,
                "circuit package must freeze at least one rewrite stage",
                {"asset_id": metadata.asset_id},
            )
        )
    elif rewrite_stages and int(value.get("rewrite_stage_count", len(rewrite_stages))) != len(rewrite_stages):
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_CIRCUIT_PACKAGE_REWRITE_STAGE_COUNT_MISMATCH",
                DiagnosticSeverity.WARNING,
                "circuit package rewrite_stage_count does not match the preserved rewrite chain",
                {
                    "asset_id": metadata.asset_id,
                    "rewrite_stage_count": int(value.get("rewrite_stage_count", len(rewrite_stages))),
                    "actual_stages": len(rewrite_stages),
                },
            )
        )
    if metadata.source_format != QuantumInteropFormat.NONE and metadata.source_format not in interop_formats:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_CIRCUIT_PACKAGE_SOURCE_FORMAT_UNTRACKED",
                DiagnosticSeverity.WARNING,
                "circuit package source format is not listed in its interop formats",
                {"asset_id": metadata.asset_id, "source_format": metadata.source_format.value},
            )
        )
    if metadata.target_format != QuantumInteropFormat.NONE and metadata.target_format not in interop_formats:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_CIRCUIT_PACKAGE_TARGET_FORMAT_UNTRACKED",
                DiagnosticSeverity.WARNING,
                "circuit package target format is not listed in its interop formats",
                {"asset_id": metadata.asset_id, "target_format": metadata.target_format.value},
            )
        )
    integration_targets = tuple(str(item) for item in value.get("integration_targets", ()))
    unexpected_targets = tuple(sorted(set(integration_targets) - set(hala_quantum_integration_targets())))
    if unexpected_targets:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_CIRCUIT_PACKAGE_INTEGRATION_TARGET_UNKNOWN",
                DiagnosticSeverity.WARNING,
                "circuit package declares integration targets outside the frozen foundation packet",
                {"asset_id": metadata.asset_id, "unexpected_targets": unexpected_targets},
            )
        )
    archive_slots = tuple(str(item) for item in value.get("archive_slots", ()))
    missing_archive_slots = tuple(
        slot
        for slot in ("circuit_package", "state_snapshot", "measurement_archive", "noise_template", "variational_record")
        if archive_slots and slot not in archive_slots
    )
    if missing_archive_slots:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_CIRCUIT_PACKAGE_ARCHIVE_SLOT_MISSING",
                DiagnosticSeverity.WARNING,
                "circuit package template archive slots do not cover the frozen formal asset chain",
                {"asset_id": metadata.asset_id, "missing_archive_slots": missing_archive_slots},
            )
        )
    for missing_code, mismatch_code, label, explicit_asset_id, expected_asset_id in (
        (
            "HALA_QUANTUM_CIRCUIT_PACKAGE_STATE_LINK_MISSING",
            "HALA_QUANTUM_CIRCUIT_PACKAGE_STATE_LINK_MISMATCH",
            "state asset",
            explicit_state_asset_id,
            state_asset_id,
        ),
        (
            "HALA_QUANTUM_CIRCUIT_PACKAGE_NOISE_TEMPLATE_LINK_MISSING",
            "HALA_QUANTUM_CIRCUIT_PACKAGE_NOISE_TEMPLATE_LINK_MISMATCH",
            "noise template",
            explicit_noise_template_id,
            noise_template_id,
        ),
        (
            "HALA_QUANTUM_CIRCUIT_PACKAGE_MEASUREMENT_LINK_MISSING",
            "HALA_QUANTUM_CIRCUIT_PACKAGE_MEASUREMENT_LINK_MISMATCH",
            "measurement archive",
            explicit_measurement_archive_id,
            measurement_archive_id,
        ),
        (
            "HALA_QUANTUM_CIRCUIT_PACKAGE_VARIATIONAL_LINK_MISSING",
            "HALA_QUANTUM_CIRCUIT_PACKAGE_VARIATIONAL_LINK_MISMATCH",
            "variational record",
            explicit_variational_record_id,
            variational_record_id,
        ),
    ):
        if expected_asset_id and not explicit_asset_id:
            diagnostics.append(
                _diag(
                    missing_code,
                    DiagnosticSeverity.WARNING,
                    f"circuit package is missing the explicit {label} link required for frozen workspace replay",
                    {
                        "asset_id": metadata.asset_id,
                        "expected_asset_id": expected_asset_id,
                    },
                )
            )
        elif expected_asset_id and explicit_asset_id != expected_asset_id:
            diagnostics.append(
                _diag(
                    mismatch_code,
                    DiagnosticSeverity.WARNING,
                    f"circuit package explicit {label} link diverges from the bound workspace object",
                    {
                        "asset_id": metadata.asset_id,
                        "expected_asset_id": expected_asset_id,
                        "explicit_asset_id": explicit_asset_id,
                    },
                )
            )
    if not diagnostics:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_CIRCUIT_PACKAGE_READY",
                DiagnosticSeverity.INFO,
                "circuit engineering package is ready for comparison and archiving",
                {"asset_id": metadata.asset_id},
            )
        )
    return QuantumCircuitEngineeringPackage(
        metadata=metadata,
        diagnostics=tuple(diagnostics),
        qubit_count=int(value.get("qubit_count", 0)),
        operation_count=int(value.get("operation_count", 0)),
        rewrite_stage_count=int(value.get("rewrite_stage_count", len(rewrite_stages))),
        rewrite_stages=rewrite_stages,
        interop_formats=interop_formats,
        integration_targets=integration_targets,
        qasm_entry=str(value.get("qasm_entry", value.get("interop_boundaries", {}).get("openqasm3", ""))),
        qir_entry=str(value.get("qir_entry", value.get("interop_boundaries", {}).get("qir", ""))),
        rewrite_chain_id=str(value.get("rewrite_chain_id", value.get("rewrite_chain", {}).get("rewrite_chain_id", ""))),
        state_asset_id=explicit_state_asset_id or state_asset_id,
        noise_template_id=explicit_noise_template_id or noise_template_id,
        measurement_archive_id=explicit_measurement_archive_id or measurement_archive_id,
        variational_record_id=explicit_variational_record_id or variational_record_id,
    )


@lru_cache(maxsize=1)
def hala_quantum_noise_model_templates() -> Tuple[QuantumNoiseTemplateAsset, ...]:
    return tuple(hala_quantum_noise_template_asset_from_mapping(item) for item in _hala_quantum_asset_json("quantum_noise_model_templates"))


def hala_quantum_foundation_manifest_json() -> str:
    return hala_quantum_asset_text("quantum_foundation_freeze_manifest")


def hala_quantum_noise_template_assets() -> Tuple[QuantumNoiseTemplateAsset, ...]:
    return hala_quantum_noise_model_templates()


@lru_cache(maxsize=1)
def hala_quantum_noise_template_index() -> Mapping[str, QuantumNoiseTemplateAsset]:
    return {item.metadata.asset_id: item for item in hala_quantum_noise_model_templates()}


def hala_quantum_noise_template_asset(template_id: str) -> Optional[QuantumNoiseTemplateAsset]:
    return hala_quantum_noise_template(template_id)


def hala_quantum_noise_template(template_id: str) -> Optional[QuantumNoiseTemplateAsset]:
    return hala_quantum_noise_template_index().get(template_id)


def _hala_quantum_metadata_scenario_matches(metadata: QuantumMetadata, scenario: str) -> bool:
    return not metadata.scenario_tag or metadata.scenario_tag == scenario


def _hala_quantum_noise_template_supports_state(
    noise_template: QuantumNoiseTemplateAsset,
    state: QuantumStateAsset,
) -> bool:
    return 0 < noise_template.qubit_arity <= state.qubit_count


def _hala_quantum_mapping_string_path(
    value: Mapping[str, Any],
    path: Sequence[str],
) -> str:
    current: Any = value
    for key in path:
        if not isinstance(current, Mapping) or key not in current:
            return ""
        current = current[key]
    return "" if current is None else str(current)


def _hala_quantum_public_example_component_id(
    value: Mapping[str, Any],
    field_name: str,
    *candidate_paths: Sequence[str],
) -> str:
    component = value.get(field_name)
    if not isinstance(component, Mapping):
        raise KeyError(field_name)
    for path in candidate_paths:
        component_id = _hala_quantum_mapping_string_path(component, path)
        if component_id:
            return component_id
    raise KeyError(f"{field_name}_asset_id")


def _hala_quantum_public_example_reference_from_mapping(
    value: Mapping[str, Any],
) -> QuantumPublicExampleReference:
    example_id = str(value["example_id"])
    return QuantumPublicExampleReference(
        example_id=example_id,
        scenario=str(value["scenario"]),
        workflow_ids=tuple(str(item) for item in value.get("workflow_lanes", ())),
        circuit_package_id=_hala_quantum_public_example_component_id(
            value,
            "circuit_package",
            ("asset_id",),
            ("metadata", "asset_id"),
        ),
        state_asset_id=_hala_quantum_public_example_component_id(
            value,
            "state",
            ("asset_id",),
            ("metadata", "asset_id"),
        ),
        snapshot_asset_id=_hala_quantum_public_example_component_id(
            value,
            "snapshot",
            ("asset_id",),
            ("metadata", "asset_id"),
        ),
        measurement_archive_id=_hala_quantum_public_example_component_id(
            value,
            "measurement_archive",
            ("asset_id",),
            ("metadata", "asset_id"),
        ),
        noise_template_id=_hala_quantum_public_example_component_id(
            value,
            "noise_template",
            ("template_id",),
            ("asset_id",),
            ("metadata", "asset_id"),
        ),
        variational_record_id=_hala_quantum_public_example_component_id(
            value,
            "variational_record",
            ("asset_id",),
            ("metadata", "asset_id"),
        ),
        asset_path=f"src/hala/quantum/assets/quantum_public_examples.json#{example_id}",
        public_sample=bool(value.get("public_sample", True)),
    )


def _hala_quantum_public_example_bundle_matches_reference(
    bundle: QuantumWorkspaceBundle,
    reference: QuantumPublicExampleReference,
) -> bool:
    return (
        bundle.example_id == reference.example_id
        and bundle.scenario == reference.scenario
        and bundle.workflow_lanes == reference.workflow_ids
        and bundle.circuit_package.metadata.asset_id == reference.circuit_package_id
        and bundle.state.metadata.asset_id == reference.state_asset_id
        and bundle.snapshot.metadata.asset_id == reference.snapshot_asset_id
        and bundle.measurement_archive.metadata.asset_id == reference.measurement_archive_id
        and bundle.noise_template.metadata.asset_id == reference.noise_template_id
        and bundle.variational_record.metadata.asset_id == reference.variational_record_id
    )


def _hala_quantum_workspace_bundle_contract_diagnostics(
    *,
    example_id: str,
    scenario: str,
    circuit_package: QuantumCircuitEngineeringPackage,
    state: QuantumStateAsset,
    snapshot: QuantumSnapshotAsset,
    measurement_archive: QuantumMeasurementArchiveAsset,
    noise_template: QuantumNoiseTemplateAsset,
    variational_record: QuantumVariationalExperimentRecord,
) -> Tuple[DiagnosticRecord, ...]:
    diagnostics = []
    scenario_drift_assets = tuple(
        metadata.asset_id
        for metadata in (
            circuit_package.metadata,
            state.metadata,
            snapshot.metadata,
            measurement_archive.metadata,
            variational_record.metadata,
        )
        if not _hala_quantum_metadata_scenario_matches(metadata, scenario)
    )
    if scenario_drift_assets:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_WORKSPACE_SCENARIO_DRIFT",
                DiagnosticSeverity.WARNING,
                "workspace bundle components drift from the declared scenario",
                {
                    "example_id": example_id,
                    "scenario": scenario,
                    "drift_asset_ids": scenario_drift_assets,
                },
            )
        )
    if circuit_package.qubit_count != state.qubit_count:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_WORKSPACE_QUBIT_COUNT_MISMATCH",
                DiagnosticSeverity.WARNING,
                "workspace bundle circuit package qubit_count does not match the bound state asset",
                {
                    "example_id": example_id,
                    "package_asset_id": circuit_package.metadata.asset_id,
                    "state_asset_id": state.metadata.asset_id,
                    "package_qubit_count": circuit_package.qubit_count,
                    "state_qubit_count": state.qubit_count,
                },
            )
        )
    if not _hala_quantum_noise_template_supports_state(noise_template, state):
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_WORKSPACE_NOISE_TEMPLATE_ARITY_INVALID",
                DiagnosticSeverity.WARNING,
                "workspace bundle noise template arity is incompatible with the bound state asset",
                {
                    "example_id": example_id,
                    "noise_template_id": noise_template.metadata.asset_id,
                    "noise_qubit_arity": noise_template.qubit_arity,
                    "state_asset_id": state.metadata.asset_id,
                    "state_qubit_count": state.qubit_count,
                },
            )
        )
    return tuple(diagnostics)


def _hala_quantum_workspace_bundle_reference_diagnostics(
    bundle: QuantumWorkspaceBundle,
    reference: QuantumPublicExampleReference,
) -> Tuple[DiagnosticRecord, ...]:
    if _hala_quantum_public_example_bundle_matches_reference(bundle, reference):
        return ()
    mismatched_fields = []
    for field_name, actual, expected in (
        ("scenario", bundle.scenario, reference.scenario),
        ("workflow_lanes", bundle.workflow_lanes, reference.workflow_ids),
        ("circuit_package_id", bundle.circuit_package.metadata.asset_id, reference.circuit_package_id),
        ("state_asset_id", bundle.state.metadata.asset_id, reference.state_asset_id),
        ("snapshot_asset_id", bundle.snapshot.metadata.asset_id, reference.snapshot_asset_id),
        ("measurement_archive_id", bundle.measurement_archive.metadata.asset_id, reference.measurement_archive_id),
        ("noise_template_id", bundle.noise_template.metadata.asset_id, reference.noise_template_id),
        ("variational_record_id", bundle.variational_record.metadata.asset_id, reference.variational_record_id),
    ):
        if actual != expected:
            mismatched_fields.append(field_name)
    return (
        _diag(
            "HALA_QUANTUM_WORKSPACE_REFERENCE_DRIFT",
            DiagnosticSeverity.WARNING,
            "workspace bundle drifts from its frozen public example reference",
            {
                "example_id": bundle.example_id,
                "reference_asset_path": reference.asset_path,
                "mismatched_fields": tuple(mismatched_fields),
            },
        ),
    )


def hala_quantum_workspace_bundle_from_mapping(value: Mapping[str, Any]) -> QuantumWorkspaceBundle:
    bundle_workflow_lanes = tuple(str(item) for item in value.get("workflow_lanes", ()))
    noise_template_ref = str(value.get("noise_template", {}).get("template_id", ""))
    noise_template = hala_quantum_noise_template_index()[noise_template_ref]
    package_pre = hala_quantum_circuit_engineering_package_from_mapping(
        value["circuit_package"],
        workflow_lanes=bundle_workflow_lanes,
    )
    package_ref = package_pre.to_circuit_package_ref()
    state = hala_quantum_state_asset_from_mapping(
        value["state"],
        circuit_package=package_ref,
        workflow_lanes=bundle_workflow_lanes,
    )
    snapshot = hala_quantum_snapshot_asset_from_mapping(
        value["snapshot"],
        state=state,
        circuit_package=package_ref,
        workflow_lanes=bundle_workflow_lanes,
    )
    measurement = hala_quantum_measurement_archive_asset_from_mapping(
        value["measurement_archive"],
        snapshot=snapshot,
        circuit_package=package_ref,
        workflow_lanes=bundle_workflow_lanes,
    )
    noise_template = replace(
        noise_template,
        metadata=_merge_metadata_workflow_lanes(noise_template.metadata, bundle_workflow_lanes),
    )
    variational = hala_quantum_variational_record_asset_from_mapping(
        value["variational_record"],
        circuit_package=package_pre,
        measurement_archive=measurement,
        workflow_lanes=bundle_workflow_lanes,
    )
    package = hala_quantum_circuit_engineering_package_from_mapping(
        value["circuit_package"],
        state_asset_id=state.metadata.asset_id,
        noise_template_id=noise_template.metadata.asset_id,
        measurement_archive_id=measurement.metadata.asset_id,
        variational_record_id=variational.metadata.asset_id,
        workflow_lanes=bundle_workflow_lanes,
    )
    bundle_diagnostics = list(package.diagnostics)
    bundle_diagnostics.extend(
        _hala_quantum_workspace_bundle_contract_diagnostics(
            example_id=str(value["example_id"]),
            scenario=str(value["scenario"]),
            circuit_package=package,
            state=state,
            snapshot=snapshot,
            measurement_archive=measurement,
            noise_template=noise_template,
            variational_record=variational,
        )
    )
    if snapshot.source_state_id != state.metadata.asset_id:
        bundle_diagnostics.append(
            _diag(
                "HALA_QUANTUM_WORKSPACE_SNAPSHOT_LINK",
                DiagnosticSeverity.WARNING,
                "workspace bundle snapshot is not linked to the primary state asset",
                {"state_asset_id": state.metadata.asset_id, "snapshot_source_state_id": snapshot.source_state_id},
            )
        )
    if measurement.source_snapshot_id != snapshot.metadata.asset_id:
        bundle_diagnostics.append(
            _diag(
                "HALA_QUANTUM_WORKSPACE_MEASUREMENT_LINK",
                DiagnosticSeverity.WARNING,
                "workspace bundle measurement archive is not linked to the snapshot asset",
                {"snapshot_asset_id": snapshot.metadata.asset_id, "measurement_source_snapshot_id": measurement.source_snapshot_id},
            )
        )
    if variational.circuit_package_id != package.metadata.asset_id:
        bundle_diagnostics.append(
            _diag(
                "HALA_QUANTUM_WORKSPACE_VARIATIONAL_PACKAGE_LINK",
                DiagnosticSeverity.WARNING,
                "workspace bundle variational record is not linked to the circuit package asset",
                {"package_asset_id": package.metadata.asset_id, "variational_circuit_package_id": variational.circuit_package_id},
            )
        )
    if not any(item.severity == DiagnosticSeverity.WARNING for item in bundle_diagnostics):
        bundle_diagnostics.append(
            _diag(
                "HALA_QUANTUM_WORKSPACE_BUNDLE_READY",
                DiagnosticSeverity.INFO,
                "workspace bundle ties circuit package, state, snapshot, measurement, noise, and variational records together",
                {"example_id": value["example_id"]},
            )
        )
    bundle = QuantumWorkspaceBundle(
        example_id=str(value["example_id"]),
        scenario=str(value["scenario"]),
        workflow_lanes=bundle_workflow_lanes,
        circuit_package=package,
        state=state,
        snapshot=snapshot,
        measurement_archive=measurement,
        noise_template=noise_template,
        variational_record=variational,
        diagnostics=tuple(bundle_diagnostics),
    )
    reference_diagnostics = _hala_quantum_workspace_bundle_reference_diagnostics(
        bundle,
        _hala_quantum_public_example_reference_from_mapping(value),
    )
    if reference_diagnostics:
        bundle = replace(
            bundle,
            diagnostics=tuple(
                item
                for item in bundle.diagnostics
                if item.code != "HALA_QUANTUM_WORKSPACE_BUNDLE_READY"
            )
            + reference_diagnostics,
        )
    return bundle


@lru_cache(maxsize=1)
def hala_quantum_public_examples() -> Tuple[QuantumWorkspaceBundle, ...]:
    return tuple(hala_quantum_workspace_bundle_from_mapping(item) for item in _hala_quantum_asset_json("quantum_public_examples"))


def hala_quantum_public_example_assets() -> Tuple[QuantumWorkspaceBundle, ...]:
    return hala_quantum_public_examples()


@lru_cache(maxsize=1)
def _hala_quantum_public_example_index() -> Mapping[str, QuantumWorkspaceBundle]:
    return {item.example_id: item for item in hala_quantum_public_examples()}


def hala_quantum_public_example_asset(example_id: str) -> Optional[QuantumWorkspaceBundle]:
    return hala_quantum_public_example_bundle(example_id)


def hala_quantum_public_example_bundle(example_id: str) -> Optional[QuantumWorkspaceBundle]:
    return _hala_quantum_public_example_index().get(example_id)


def hala_quantum_workspace_bundle(example_id: str) -> Optional[QuantumWorkspaceBundle]:
    return hala_quantum_public_example_bundle(example_id)


def _hala_quantum_acceptance_gate_from_thresholds(
    thresholds: Mapping[str, Any] | None,
) -> QuantumAcceptanceGate:
    if not thresholds:
        return hala_quantum_acceptance_gate_default()
    gate = hala_quantum_acceptance_gate_default()
    if "min_state_fidelity" in thresholds:
        gate = replace(gate, min_state_fidelity=float(thresholds["min_state_fidelity"]))
    if "max_norm_error" in thresholds:
        gate = replace(gate, max_norm_error=float(thresholds["max_norm_error"]))
    if "max_trace_error" in thresholds:
        gate = replace(gate, max_trace_error=float(thresholds["max_trace_error"]))
    if "min_sampling_confidence" in thresholds:
        gate = replace(gate, min_sampling_confidence=float(thresholds["min_sampling_confidence"]))
    if "min_dense_qubits" in thresholds:
        gate = replace(gate, min_dense_qubit_capacity=int(thresholds["min_dense_qubits"]))
    if "min_sparse_terms" in thresholds:
        gate = replace(gate, min_sparse_terms=int(thresholds["min_sparse_terms"]))
    if "min_measurement_shots" in thresholds:
        gate = replace(gate, min_measurement_shots=int(thresholds["min_measurement_shots"]))
    if "require_noise_diagnostics" in thresholds:
        gate = replace(
            gate,
            require_noise_diagnostics=bool(thresholds["require_noise_diagnostics"]),
        )
    return gate


def _hala_quantum_state_mapping_from_acceptance_case(value: Mapping[str, Any]) -> Dict[str, Any]:
    workflow_lanes = tuple(str(item) for item in value.get("workflow_lanes", ()))
    case_id = str(value["case_id"])
    state = dict(value.get("state", {}))
    state.setdefault("storage_kind", str(value["storage_kind"]))
    state.setdefault("qubit_count", int(value.get("qubit_count", 0)))
    state.setdefault("workspace_path", f"workspace/quantum/acceptance/{case_id}.json")
    state.setdefault("producer", "hala_quantum")
    state.setdefault("scenario_tag", str(value.get("scenario", "")))
    state.setdefault("workflow_tag", workflow_lanes[0] if workflow_lanes else "")
    state.setdefault("diagnostic_tag", "quantum.state")
    state.setdefault("source_format", QuantumInteropFormat.NONE.value)
    state.setdefault("target_format", QuantumInteropFormat.NONE.value)
    state.setdefault("unit_kind", "dimensionless")
    version_trace = dict(state.get("version_trace", {}))
    version_trace.setdefault("version_note", "acceptance_sample")
    state["version_trace"] = version_trace
    return state


def hala_quantum_acceptance_suite(*, public_only: bool = False, workflow: Optional[str] = None) -> Tuple[QuantumAcceptanceCase, ...]:
    cases = []
    for item in _hala_quantum_asset_json("quantum_acceptance_samples"):
        workflow_lanes = tuple(str(value) for value in item.get("workflow_lanes", ()))
        thresholds = {str(key): float(value) for key, value in item.get("thresholds", {}).items()}
        state = hala_quantum_state_asset_from_mapping(
            _hala_quantum_state_mapping_from_acceptance_case(item),
            acceptance=_hala_quantum_acceptance_gate_from_thresholds(thresholds),
            workflow_lanes=workflow_lanes,
        )
        case = QuantumAcceptanceCase(
            case_id=str(item["case_id"]),
            stage=str(item.get("stage", QUANTUM_STATE_FOUNDATION_STAGE)),
            scenario=str(item["scenario"]),
            public=bool(item.get("public", False)),
            workflow_lanes=workflow_lanes,
            asset_kind=QuantumAssetKind(str(item.get("asset_kind", QuantumAssetKind.STATE.value))),
            storage_kind=QuantumStorageKind(str(item["storage_kind"])),
            thresholds=thresholds,
            state=state,
            expected_summary={str(key): float(value) for key, value in item.get("expected_summary", {}).items()},
        )
        if public_only and not case.public:
            continue
        if workflow is not None and workflow not in case.workflow_lanes:
            continue
        cases.append(case)
    return tuple(cases)


def hala_quantum_acceptance_cases() -> Tuple[QuantumAcceptanceCase, ...]:
    return hala_quantum_acceptance_suite()


def hala_quantum_acceptance_case_names() -> Tuple[str, ...]:
    return tuple(item.case_id for item in hala_quantum_acceptance_suite())


def hala_quantum_acceptance_case_asset(case_id: str) -> Optional[QuantumAcceptanceCase]:
    return hala_quantum_acceptance_case(case_id)


def hala_quantum_acceptance_case(case_id: str) -> Optional[QuantumAcceptanceCase]:
    for item in hala_quantum_acceptance_suite():
        if item.case_id == case_id:
            return item
    return None


def _hala_quantum_summary_tolerance(case: QuantumAcceptanceCase, field: str) -> float:
    gate = case.state.acceptance
    if field == "norm_l2_sq":
        return max(float(gate.max_norm_error), 1.0e-12)
    if field == "trace_real":
        return max(float(gate.max_trace_error), 1.0e-12)
    if field == "purity_hint":
        return max(float(gate.max_norm_error), float(gate.max_trace_error), 1.0e-12)
    return 0.0


def hala_quantum_acceptance_case_summary_diagnostics(
    case: QuantumAcceptanceCase,
) -> Tuple[DiagnosticRecord, ...]:
    if not case.expected_summary:
        return (
            _diag(
                "HALA_QUANTUM_ACCEPTANCE_SUMMARY_MISSING",
                DiagnosticSeverity.WARNING,
                "acceptance case does not freeze an expected summary payload",
                {"case_id": case.case_id},
            ),
        )
    mismatches = []
    unknown_fields = []
    for field_name, expected_value in case.expected_summary.items():
        if not hasattr(case.state.summary, field_name):
            unknown_fields.append(field_name)
            continue
        actual_value = getattr(case.state.summary, field_name)
        if field_name in _HALA_QUANTUM_SUMMARY_INTEGER_FIELDS:
            expected_int = int(round(float(expected_value)))
            actual_int = int(actual_value)
            if expected_int != actual_int:
                mismatches.append(
                    {
                        "field": field_name,
                        "expected": expected_int,
                        "actual": actual_int,
                    }
                )
            continue
        tolerance = _hala_quantum_summary_tolerance(case, field_name)
        if math.isnan(float(actual_value)) or abs(float(actual_value) - float(expected_value)) > tolerance:
            mismatches.append(
                {
                    "field": field_name,
                    "expected": float(expected_value),
                    "actual": float(actual_value),
                    "tolerance": tolerance,
                }
            )
    diagnostics = []
    if unknown_fields:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_ACCEPTANCE_SUMMARY_FIELD_UNKNOWN",
                DiagnosticSeverity.WARNING,
                "acceptance summary references fields that are not part of the frozen state summary",
                {"case_id": case.case_id, "unknown_fields": unknown_fields},
            )
        )
    if mismatches:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_ACCEPTANCE_SUMMARY_MISMATCH",
                DiagnosticSeverity.WARNING,
                "acceptance summary no longer matches the frozen state summary semantics",
                {"case_id": case.case_id, "mismatches": mismatches},
            )
        )
    if not diagnostics:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_ACCEPTANCE_SUMMARY_READY",
                DiagnosticSeverity.INFO,
                "acceptance summary matches the frozen state summary semantics",
                {
                    "case_id": case.case_id,
                    "checked_fields": tuple(sorted(case.expected_summary.keys())),
                },
            )
        )
    return tuple(diagnostics)


def hala_quantum_circuit_engineering_package_template() -> QuantumCircuitEngineeringPackage:
    return hala_quantum_circuit_engineering_package_from_mapping(_hala_quantum_asset_json("quantum_circuit_engineering_package_template"))


def hala_quantum_asset_names() -> Tuple[str, ...]:
    return tuple(_ASSET_FILES.keys())


def hala_quantum_asset(name: str) -> Any:
    return copy.deepcopy(_hala_quantum_asset_json(name))


def hala_quantum_asset_text(name: str) -> str:
    return _hala_quantum_asset_text(name)


def hala_quantum_asset_path(name: str) -> str:
    return str(_hala_quantum_asset_path(name))


def _hala_quantum_version_string(value: Mapping[str, Any] | None) -> str:
    if not isinstance(value, Mapping):
        return ""
    return (
        f"{int(value.get('major', 1))}."
        f"{int(value.get('minor', 0))}."
        f"{int(value.get('patch', 0))}"
        f"+r{int(value.get('revision', 0))}"
    )


def hala_quantum_asset_version(name: str) -> str:
    asset = _hala_quantum_asset_json(name)
    if isinstance(asset, Mapping):
        if name == "quantum_foundation_freeze_manifest":
            return str(asset.get("version_semantics", QUANTUM_STATE_FOUNDATION_VERSION))
        version_trace = asset.get("version_trace")
        if isinstance(version_trace, Mapping):
            version = _hala_quantum_version_string(version_trace.get("payload_version"))
            if version:
                return version
    if isinstance(asset, list) and asset:
        first = asset[0]
        if isinstance(first, Mapping):
            version_trace = first.get("version_trace")
            if isinstance(version_trace, Mapping):
                version = _hala_quantum_version_string(version_trace.get("payload_version"))
                if version:
                    return version
    return QUANTUM_STATE_FOUNDATION_VERSION


def hala_quantum_asset_digest(name: str) -> str:
    payload = _hala_quantum_asset_text(name).encode("utf-8")
    return hashlib.sha256(payload).hexdigest()


def hala_quantum_assets() -> Dict[str, Any]:
    return {name: hala_quantum_asset(name) for name in hala_quantum_asset_names()}


def hala_quantum_compare_assets(left: Mapping[str, Any], right: Mapping[str, Any]) -> Dict[str, Any]:
    left_names = set(left.keys())
    right_names = set(right.keys())
    changed = []
    for name in sorted(left_names & right_names):
        left_blob = _hala_quantum_canonical(left[name])
        right_blob = _hala_quantum_canonical(right[name])
        if left_blob != right_blob:
            changed.append(
                {
                    "asset": name,
                    "left_digest": hashlib.sha256(left_blob.encode("utf-8")).hexdigest(),
                    "right_digest": hashlib.sha256(right_blob.encode("utf-8")).hexdigest(),
                }
            )
    return {"added": sorted(right_names - left_names), "removed": sorted(left_names - right_names), "changed": changed}


def hala_quantum_asset_manifest() -> list[Dict[str, str]]:
    return [
        {
            "asset_name": name,
            "version": hala_quantum_asset_version(name),
            "sha256": hala_quantum_asset_digest(name),
            "asset_path": hala_quantum_asset_path(name),
        }
        for name in hala_quantum_asset_names()
    ]


def hala_quantum_asset_manifest_json() -> str:
    return _hala_quantum_canonical(hala_quantum_asset_manifest())


def hala_quantum_archive_assets(root: str | Path) -> Dict[str, str]:
    root_path = Path(root)
    root_path.mkdir(parents=True, exist_ok=True)
    written: Dict[str, str] = {}
    for name, filename in _ASSET_FILES.items():
        target = root_path / filename
        target.write_text(_hala_quantum_asset_text(name), encoding="utf-8")
        written[name] = str(target)
    manifest_target = root_path / "asset_manifest.json"
    manifest_target.write_text(hala_quantum_asset_manifest_json(), encoding="utf-8")
    written["asset_manifest"] = str(manifest_target)
    return written


def hala_quantum_public_capabilities() -> Tuple[str, ...]:
    return tuple(str(item) for item in _hala_quantum_asset_json("quantum_foundation_freeze_manifest").get("public_capabilities", ()))


def hala_quantum_internal_validation_capabilities() -> Tuple[str, ...]:
    return tuple(
        str(item)
        for item in _hala_quantum_asset_json("quantum_foundation_freeze_manifest").get(
            "internal_validation_only_capabilities",
            (),
        )
    )


def hala_quantum_runtime_alignment() -> Tuple[str, ...]:
    asset = _hala_quantum_asset_json("quantum_foundation_freeze_manifest")
    return (
        "runtime.error_model",
        "runtime.diagnostic_tags",
        "memory.object_pool",
        "array.tensor_sparse_container",
        "numeric.special_function_core",
        "optim.autodiff_escalation",
        "scheduler.simd_gpu_promotion",
    ) if asset else ()


def hala_quantum_integration_targets() -> Tuple[str, ...]:
    return tuple(str(item) for item in _hala_quantum_asset_json("quantum_foundation_freeze_manifest").get("integration_targets", ()))


def hala_quantum_reference_profiles() -> Tuple[str, ...]:
    return _QUANTUM_REFERENCE_PROFILES


def hala_quantum_hardware_lanes() -> Tuple[str, ...]:
    return tuple(str(item) for item in _hala_quantum_asset_json("quantum_foundation_freeze_manifest").get("hardware_evaluation_lanes", ()))


def _hala_quantum_foundation_workflow_from_mapping(value: Mapping[str, Any]) -> QuantumFoundationWorkflow:
    return QuantumFoundationWorkflow(
        workflow_id=str(value.get("workflow_id", "")),
        name=str(value.get("name", value.get("display_name", ""))),
        required_objects=tuple(str(item) for item in value.get("required_objects", ())),
    )


def _hala_quantum_numeric_threshold_map(value: Mapping[str, Any]) -> Dict[str, float]:
    return {str(key): float(item) for key, item in value.items()}


def _hala_quantum_acceptance_thresholds_from_mapping(
    value: Mapping[str, Any],
) -> QuantumAcceptanceThresholds:
    return QuantumAcceptanceThresholds(
        correctness=_hala_quantum_numeric_threshold_map(
            value.get("correctness", {}) if isinstance(value, Mapping) else {}
        ),
        scale=_hala_quantum_numeric_threshold_map(
            value.get("scale", {}) if isinstance(value, Mapping) else {}
        ),
        noise_and_sampling=_hala_quantum_numeric_threshold_map(
            value.get("noise_and_sampling", {}) if isinstance(value, Mapping) else {}
        ),
        performance=_hala_quantum_numeric_threshold_map(
            value.get("performance", {}) if isinstance(value, Mapping) else {}
        ),
    )


def _hala_quantum_foundation_external_bridge_policy_from_mapping(
    value: Mapping[str, Any],
) -> QuantumFoundationExternalBridgePolicy:
    return QuantumFoundationExternalBridgePolicy(
        allowed_reference_projects=tuple(
            str(item) for item in value.get("allowed_reference_projects", ())
        ),
        temporary_bridge_scope=str(value.get("temporary_bridge_scope", "")),
        replacement_plan=str(value.get("replacement_plan", "")),
        exit_condition=str(value.get("exit_condition", "")),
    )


def hala_quantum_formal_objects() -> Tuple[QuantumFormalObject, ...]:
    return _QUANTUM_FORMAL_OBJECTS


def hala_quantum_formal_objects_json(
    objects: Optional[Sequence[QuantumFormalObject]] = None,
) -> str:
    if objects is None:
        objects = hala_quantum_formal_objects()
    return _hala_quantum_canonical([_plain_value(item) for item in objects])


def hala_quantum_formal_object(object_id: str) -> Optional[QuantumFormalObject]:
    for item in _QUANTUM_FORMAL_OBJECTS:
        if item.object_id == object_id:
            return item
    return None


def hala_quantum_workflow_contracts() -> Tuple[QuantumWorkflowContract, ...]:
    return _QUANTUM_WORKFLOW_CONTRACTS


def hala_quantum_workflow_contracts_json(
    contracts: Optional[Sequence[QuantumWorkflowContract]] = None,
) -> str:
    if contracts is None:
        contracts = hala_quantum_workflow_contracts()
    return _hala_quantum_canonical([_plain_value(item) for item in contracts])


def hala_quantum_workflow_contract(workflow_id: str) -> Optional[QuantumWorkflowContract]:
    for item in _QUANTUM_WORKFLOW_CONTRACTS:
        if item.workflow_id == workflow_id:
            return item
    return None


def hala_quantum_acceptance_gate_contracts() -> Tuple[QuantumAcceptanceGateContract, ...]:
    return _QUANTUM_ACCEPTANCE_GATE_CONTRACTS


def hala_quantum_acceptance_gate_contracts_json(
    contracts: Optional[Sequence[QuantumAcceptanceGateContract]] = None,
) -> str:
    if contracts is None:
        contracts = hala_quantum_acceptance_gate_contracts()
    return _hala_quantum_canonical([_plain_value(item) for item in contracts])


def hala_quantum_template_asset_contracts() -> Tuple[QuantumTemplateAssetContract, ...]:
    return _QUANTUM_TEMPLATE_ASSET_CONTRACTS


def hala_quantum_template_asset_contracts_json(
    contracts: Optional[Sequence[QuantumTemplateAssetContract]] = None,
) -> str:
    if contracts is None:
        contracts = hala_quantum_template_asset_contracts()
    return _hala_quantum_canonical([_plain_value(item) for item in contracts])


def hala_quantum_stage_deliverables() -> Tuple[QuantumStageDeliverable, ...]:
    return _QUANTUM_STAGE_DELIVERABLES


def hala_quantum_external_bridges() -> Tuple[QuantumExternalBridge, ...]:
    return _QUANTUM_EXTERNAL_BRIDGES


@lru_cache(maxsize=1)
def hala_quantum_promotion_tracks() -> Tuple[QuantumCapabilityPromotion, ...]:
    asset = _hala_quantum_asset_json("quantum_foundation_freeze_manifest")
    return tuple(
        QuantumCapabilityPromotion(
            capability_id=str(item["capability_id"]),
            current_commitment=str(item.get("current_commitment", "internal_validation")),
            current_stage=str(item.get("current_stage", QUANTUM_STATE_FOUNDATION_STAGE)),
            promotion_stage=str(item.get("promotion_stage", QUANTUM_STATE_FOUNDATION_STAGE)),
            promotion_target=str(item.get("promotion_target", "")),
            required_gate_ids=tuple(str(value) for value in item.get("required_gate_ids", ())),
            shared_foundations=tuple(str(value) for value in item.get("shared_foundations", ())),
            deliverables=tuple(str(value) for value in item.get("deliverables", ())),
            exit_condition=str(item.get("exit_condition", "")),
        )
        for item in asset.get("promotion_tracks", ())
    )


def hala_quantum_promotion_track(capability_id: str) -> Optional[QuantumCapabilityPromotion]:
    for item in hala_quantum_promotion_tracks():
        if item.capability_id == capability_id:
            return item
    return None


def hala_quantum_phase_progression() -> Tuple[QuantumPhaseProgressionStep, ...]:
    return _QUANTUM_PHASE_PROGRESSION


def hala_quantum_phase_progression_step(stage: str) -> Optional[QuantumPhaseProgressionStep]:
    for item in _QUANTUM_PHASE_PROGRESSION:
        if item.stage == stage:
            return item
    return None


_QUANTUM_STAGE_RANK = {item.stage: index for index, item in enumerate(_QUANTUM_PHASE_PROGRESSION)}


def _hala_quantum_stage_rank(stage: str) -> int:
    return _QUANTUM_STAGE_RANK.get(stage, -1)


def _hala_quantum_promotion_is_complete(promotion: QuantumCapabilityPromotion) -> bool:
    return _hala_quantum_stage_rank(promotion.current_stage) >= _hala_quantum_stage_rank(
        promotion.promotion_stage
    )


def _hala_quantum_pending_promotions(target_stage: str) -> Tuple[str, ...]:
    return tuple(
        sorted(
            item.capability_id
            for item in hala_quantum_promotion_tracks()
            if item.promotion_stage == target_stage
            and not _hala_quantum_promotion_is_complete(item)
        )
    )


def _hala_quantum_pending_first_usable_promotions() -> Tuple[str, ...]:
    return _hala_quantum_pending_promotions("first_usable")


def _hala_quantum_first_usable_blocking_bridges() -> Tuple[str, ...]:
    gate_update_ready = any(
        item.capability_id == "complex_gate_matrix_update_core"
        and _hala_quantum_promotion_is_complete(item)
        for item in hala_quantum_promotion_tracks()
    )
    rewrite_chain_ready = any(
        item.capability_id == "circuit_rewrite_execution_chain"
        and _hala_quantum_promotion_is_complete(item)
        for item in hala_quantum_promotion_tracks()
    )
    return tuple(
        bridge.bridge_id
        for bridge in hala_quantum_external_bridges()
        if bridge.bridge_id == "qiskit_workflow_bridge"
        and not (gate_update_ready and rewrite_chain_ready)
    )


@lru_cache(maxsize=1)
def hala_quantum_module_relations() -> Tuple[QuantumModuleRelation, ...]:
    asset = _hala_quantum_asset_json("quantum_foundation_freeze_manifest")
    return tuple(
        QuantumModuleRelation(
            relation_id=str(item["relation_id"]),
            peer=str(item.get("peer", "")),
            scope=str(item.get("scope", "")),
            contract=str(item.get("contract", "")),
            shared_foundations=tuple(str(value) for value in item.get("shared_foundations", ())),
            required_assets=tuple(str(value) for value in item.get("required_assets", ())),
        )
        for item in asset.get("module_relations", ())
    )


def hala_quantum_module_relation(relation_id: str) -> Optional[QuantumModuleRelation]:
    for item in hala_quantum_module_relations():
        if item.relation_id == relation_id:
            return item
    return None


@lru_cache(maxsize=1)
def hala_quantum_workspace_assets() -> Tuple[QuantumWorkspaceAsset, ...]:
    return tuple(
        QuantumWorkspaceAsset(
            object_id=item.object_id,
            asset_kind=item.asset_kind,
            storage_kinds=item.storage_kinds,
            display_name=item.display_name,
            asset_path=item.asset_path,
            commitment=item.commitment,
            workflow_ids=item.required_workflows,
            integration_targets=item.integration_targets,
            diagnostic_tags=item.diagnostic_tags,
            compare_anchor=item.asset_path,
            archive_scope=item.required_workflows,
            trace_anchor=item.diagnostic_tags,
        )
        for item in hala_quantum_formal_objects()
    )


def hala_quantum_workspace_assets_json(
    assets: Optional[Sequence[QuantumWorkspaceAsset]] = None,
) -> str:
    if assets is None:
        assets = hala_quantum_workspace_assets()
    return _hala_quantum_canonical([_plain_value(item) for item in assets])


def hala_quantum_workspace_asset(object_id: str) -> Optional[QuantumWorkspaceAsset]:
    for item in hala_quantum_workspace_assets():
        if item.object_id == object_id:
            return item
    return None


def _hala_quantum_require_integration_target(integration_target: str) -> None:
    if integration_target not in hala_quantum_integration_targets():
        raise KeyError(f"unknown quantum integration target: {integration_target}")


def hala_quantum_workflow_assets(workflow_id: str) -> Tuple[QuantumWorkspaceAsset, ...]:
    if hala_quantum_workflow_contract(workflow_id) is None:
        raise KeyError(f"unknown quantum workflow: {workflow_id}")
    return tuple(item for item in hala_quantum_workspace_assets() if workflow_id in item.workflow_ids)


def hala_quantum_workflow_assets_json(workflow_id: str) -> str:
    return hala_quantum_workspace_assets_json(hala_quantum_workflow_assets(workflow_id))


def hala_quantum_integration_target_assets(
    integration_target: str,
) -> Tuple[QuantumWorkspaceAsset, ...]:
    _hala_quantum_require_integration_target(integration_target)
    return tuple(
        item
        for item in hala_quantum_workspace_assets()
        if integration_target in item.integration_targets
    )


def hala_quantum_integration_target_assets_json(integration_target: str) -> str:
    return hala_quantum_workspace_assets_json(
        hala_quantum_integration_target_assets(integration_target)
    )


@lru_cache(maxsize=1)
def hala_quantum_archive_records() -> Tuple[QuantumArchiveRecord, ...]:
    return tuple(
        QuantumArchiveRecord(
            object_id=item.object_id,
            asset_kind=item.asset_kind,
            storage_kinds=item.storage_kinds,
            display_name=item.display_name,
            workflow_ids=item.required_workflows,
            asset_path=item.asset_path,
            version_tag=QUANTUM_STATE_FOUNDATION_VERSION,
            commitment=item.commitment,
            integration_targets=item.integration_targets,
            archive_scope=item.required_workflows,
            trace_anchor=item.diagnostic_tags,
        )
        for item in hala_quantum_formal_objects()
    )


def hala_quantum_archive_record(object_id: str) -> Optional[QuantumArchiveRecord]:
    for item in hala_quantum_archive_records():
        if item.object_id == object_id:
            return item
    return None


def _hala_quantum_merge_ordered_values(*groups: Sequence[str]) -> Tuple[str, ...]:
    values = []
    seen = set()
    for group in groups:
        for item in group:
            token = str(item)
            if token and token not in seen:
                seen.add(token)
                values.append(token)
    return tuple(values)


def _hala_quantum_shared_ordered_value_count(left: Sequence[str], right: Sequence[str]) -> int:
    return len(set(str(item) for item in left) & set(str(item) for item in right))


def _hala_quantum_workspace_artifact_integration_targets(
    asset_kind: QuantumAssetKind,
) -> Tuple[str, ...]:
    object_id = {
        QuantumAssetKind.STATE: "unified_quantum_state",
        QuantumAssetKind.SNAPSHOT: "state_snapshot_asset",
        QuantumAssetKind.MEASUREMENT_ARCHIVE: "measurement_archive_asset",
        QuantumAssetKind.NOISE_TEMPLATE: "noise_model_template_asset",
        QuantumAssetKind.VARIATIONAL_RECORD: "variational_experiment_record_asset",
        QuantumAssetKind.CIRCUIT_PACKAGE: "circuit_engineering_package_asset",
    }.get(asset_kind)
    if object_id is None:
        return ()
    formal_object = hala_quantum_formal_object(object_id)
    return () if formal_object is None else formal_object.integration_targets


def _hala_quantum_workspace_artifact_record_from_metadata(
    metadata: QuantumMetadata,
    *,
    scenario: str,
    workflow_ids: Sequence[str],
    source_id: str,
    source_kind: str,
    compare_anchor: str,
    public_sample: bool,
) -> QuantumWorkspaceArtifactRecord:
    merged_workflows = _hala_quantum_merge_ordered_values(
        workflow_ids,
        metadata.workflow_lanes,
        (metadata.workflow_tag,),
    )
    diagnostic_tags = _hala_quantum_merge_ordered_values((metadata.diagnostic_tag,))
    trace_anchor = _hala_quantum_merge_ordered_values(
        (source_id,),
        (metadata.version_trace.parent_asset_id,),
        diagnostic_tags,
    )
    return QuantumWorkspaceArtifactRecord(
        asset_id=metadata.asset_id,
        asset_kind=metadata.asset_kind,
        storage_kind=metadata.storage_kind,
        object_family=metadata.object_family,
        object_role=metadata.object_role,
        unit_kind=metadata.unit_kind,
        source_format=metadata.source_format,
        target_format=metadata.target_format,
        display_name=metadata.display_name,
        workspace_path=metadata.workspace_path,
        scenario=scenario or metadata.scenario_tag,
        workflow_ids=merged_workflows,
        integration_targets=_hala_quantum_workspace_artifact_integration_targets(metadata.asset_kind),
        source_id=source_id,
        source_kind=source_kind,
        compare_anchor=compare_anchor,
        archive_scope=merged_workflows,
        diagnostic_tags=diagnostic_tags,
        trace_anchor=trace_anchor,
        public_sample=public_sample,
    )


def hala_quantum_workspace_bundle_artifacts(example_id: str) -> Tuple[QuantumWorkspaceArtifactRecord, ...]:
    bundle = hala_quantum_workspace_bundle(example_id)
    if bundle is None:
        raise KeyError(f"unknown quantum workspace bundle: {example_id}")
    reference = hala_quantum_public_example_reference(example_id)
    compare_anchor = f"src/hala/quantum/assets/quantum_public_examples.json#{example_id}"
    workflow_ids = bundle.workflow_lanes
    public_sample = True if reference is None else reference.public_sample
    return (
        _hala_quantum_workspace_artifact_record_from_metadata(
            bundle.circuit_package.metadata,
            scenario=bundle.scenario,
            workflow_ids=workflow_ids,
            source_id=example_id,
            source_kind="public_example",
            compare_anchor=compare_anchor,
            public_sample=public_sample,
        ),
        _hala_quantum_workspace_artifact_record_from_metadata(
            bundle.state.metadata,
            scenario=bundle.scenario,
            workflow_ids=workflow_ids,
            source_id=example_id,
            source_kind="public_example",
            compare_anchor=compare_anchor,
            public_sample=public_sample,
        ),
        _hala_quantum_workspace_artifact_record_from_metadata(
            bundle.snapshot.metadata,
            scenario=bundle.scenario,
            workflow_ids=workflow_ids,
            source_id=example_id,
            source_kind="public_example",
            compare_anchor=compare_anchor,
            public_sample=public_sample,
        ),
        _hala_quantum_workspace_artifact_record_from_metadata(
            bundle.measurement_archive.metadata,
            scenario=bundle.scenario,
            workflow_ids=workflow_ids,
            source_id=example_id,
            source_kind="public_example",
            compare_anchor=compare_anchor,
            public_sample=public_sample,
        ),
        _hala_quantum_workspace_artifact_record_from_metadata(
            bundle.noise_template.metadata,
            scenario=bundle.noise_template.metadata.scenario_tag or bundle.scenario,
            workflow_ids=workflow_ids,
            source_id=example_id,
            source_kind="public_example",
            compare_anchor=compare_anchor,
            public_sample=public_sample,
        ),
        _hala_quantum_workspace_artifact_record_from_metadata(
            bundle.variational_record.metadata,
            scenario=bundle.scenario,
            workflow_ids=workflow_ids,
            source_id=example_id,
            source_kind="public_example",
            compare_anchor=compare_anchor,
            public_sample=public_sample,
        ),
    )


@lru_cache(maxsize=1)
def hala_quantum_workspace_artifacts() -> Tuple[QuantumWorkspaceArtifactRecord, ...]:
    artifacts = []
    seen_asset_ids = set()
    for bundle in hala_quantum_public_examples():
        for item in hala_quantum_workspace_bundle_artifacts(bundle.example_id):
            if item.asset_id not in seen_asset_ids:
                seen_asset_ids.add(item.asset_id)
                artifacts.append(item)
    for case in hala_quantum_acceptance_suite():
        compare_anchor = f"src/hala/quantum/assets/quantum_acceptance_samples.json#{case.case_id}"
        item = _hala_quantum_workspace_artifact_record_from_metadata(
            case.state.metadata,
            scenario=case.scenario,
            workflow_ids=case.workflow_lanes,
            source_id=case.case_id,
            source_kind="acceptance_case",
            compare_anchor=compare_anchor,
            public_sample=case.public,
        )
        if item.asset_id not in seen_asset_ids:
            seen_asset_ids.add(item.asset_id)
            artifacts.append(item)
    return tuple(artifacts)


def hala_quantum_workspace_artifact(asset_id: str) -> Optional[QuantumWorkspaceArtifactRecord]:
    for item in hala_quantum_workspace_artifacts():
        if item.asset_id == asset_id:
            return item
    return None


def hala_quantum_integration_target_artifacts(
    integration_target: str,
) -> Tuple[QuantumWorkspaceArtifactRecord, ...]:
    _hala_quantum_require_integration_target(integration_target)
    return tuple(
        item
        for item in hala_quantum_workspace_artifacts()
        if integration_target in item.integration_targets
    )


def hala_quantum_integration_target_artifacts_json(integration_target: str) -> str:
    return hala_quantum_workspace_artifacts_json(
        hala_quantum_integration_target_artifacts(integration_target)
    )


def hala_quantum_workflow_artifacts(
    workflow_id: str,
) -> Tuple[QuantumWorkspaceArtifactRecord, ...]:
    if not workflow_id:
        raise ValueError("quantum workspace artifact lookup requires a non-empty workflow id")
    artifacts = tuple(
        item
        for item in hala_quantum_workspace_artifacts()
        if workflow_id in item.workflow_ids
    )
    if artifacts or hala_quantum_workflow_contract(workflow_id) is not None:
        return artifacts
    raise KeyError(f"unknown quantum workflow: {workflow_id}")


def hala_quantum_workflow_artifacts_json(workflow_id: str) -> str:
    return hala_quantum_workspace_artifacts_json(hala_quantum_workflow_artifacts(workflow_id))


def hala_quantum_workspace_bundle_artifacts_json(example_id: str) -> str:
    return hala_quantum_workspace_artifacts_json(hala_quantum_workspace_bundle_artifacts(example_id))


def hala_quantum_workspace_artifacts_json(
    artifacts: Optional[Sequence[QuantumWorkspaceArtifactRecord]] = None,
) -> str:
    if artifacts is None:
        artifacts = hala_quantum_workspace_artifacts()
    return _hala_quantum_canonical([_plain_value(item) for item in artifacts])


def _hala_quantum_workspace_artifact_compare_report(
    left: QuantumWorkspaceArtifactRecord,
    right: QuantumWorkspaceArtifactRecord,
) -> QuantumWorkspaceArtifactCompareReport:
    same_asset_kind = left.asset_kind == right.asset_kind
    same_storage_kind = left.storage_kind == right.storage_kind
    same_unit_kind = left.unit_kind == right.unit_kind
    same_source_format = left.source_format == right.source_format
    same_target_format = left.target_format == right.target_format
    same_scenario = left.scenario == right.scenario
    same_source_kind = left.source_kind == right.source_kind
    same_workflow_ids = left.workflow_ids == right.workflow_ids
    same_compare_anchor = left.compare_anchor == right.compare_anchor
    same_archive_scope = left.archive_scope == right.archive_scope
    same_diagnostic_tags = left.diagnostic_tags == right.diagnostic_tags
    same_trace_anchor = left.trace_anchor == right.trace_anchor
    same_public_sample = left.public_sample == right.public_sample
    difference_count = sum(
        1
        for same in (
            same_asset_kind,
            same_storage_kind,
            same_unit_kind,
            same_source_format,
            same_target_format,
            same_scenario,
            same_source_kind,
            same_workflow_ids,
            same_compare_anchor,
            same_archive_scope,
            same_diagnostic_tags,
            same_trace_anchor,
            same_public_sample,
        )
        if not same
    )
    return QuantumWorkspaceArtifactCompareReport(
        left_asset_id=left.asset_id,
        right_asset_id=right.asset_id,
        left_asset_kind=left.asset_kind,
        right_asset_kind=right.asset_kind,
        left_storage_kind=left.storage_kind,
        right_storage_kind=right.storage_kind,
        left_unit_kind=left.unit_kind,
        right_unit_kind=right.unit_kind,
        left_source_format=left.source_format,
        right_source_format=right.source_format,
        left_target_format=left.target_format,
        right_target_format=right.target_format,
        comparable=same_asset_kind,
        same_asset_kind=same_asset_kind,
        same_storage_kind=same_storage_kind,
        same_unit_kind=same_unit_kind,
        same_source_format=same_source_format,
        same_target_format=same_target_format,
        same_scenario=same_scenario,
        same_source_kind=same_source_kind,
        same_workflow_ids=same_workflow_ids,
        same_compare_anchor=same_compare_anchor,
        same_archive_scope=same_archive_scope,
        same_diagnostic_tags=same_diagnostic_tags,
        same_trace_anchor=same_trace_anchor,
        same_public_sample=same_public_sample,
        shared_workflow_count=_hala_quantum_shared_ordered_value_count(
            left.workflow_ids,
            right.workflow_ids,
        ),
        difference_count=difference_count,
    )


def _hala_quantum_workspace_artifact_compare_reports_for_records(
    artifacts: Sequence[QuantumWorkspaceArtifactRecord],
) -> Tuple[QuantumWorkspaceArtifactCompareReport, ...]:
    sorted_artifacts = sorted(
        artifacts,
        key=lambda item: (item.asset_id, item.asset_kind.value, item.storage_kind.value),
    )
    reports = []
    seen_pairs = set()
    for left_index, left in enumerate(sorted_artifacts):
        for right in sorted_artifacts[left_index + 1 :]:
            if left.asset_kind != right.asset_kind:
                continue
            pair = (left.asset_id, right.asset_id)
            if pair in seen_pairs:
                continue
            seen_pairs.add(pair)
            reports.append(_hala_quantum_workspace_artifact_compare_report(left, right))
    return tuple(reports)


@lru_cache(maxsize=1)
def hala_quantum_workspace_artifact_compare_reports() -> Tuple[QuantumWorkspaceArtifactCompareReport, ...]:
    return _hala_quantum_workspace_artifact_compare_reports_for_records(
        hala_quantum_workspace_artifacts()
    )


def hala_quantum_integration_target_artifact_compare_reports(
    integration_target: str,
) -> Tuple[QuantumWorkspaceArtifactCompareReport, ...]:
    return _hala_quantum_workspace_artifact_compare_reports_for_records(
        hala_quantum_integration_target_artifacts(integration_target)
    )


def hala_quantum_workflow_artifact_compare_reports(
    workflow_id: str,
) -> Tuple[QuantumWorkspaceArtifactCompareReport, ...]:
    return _hala_quantum_workspace_artifact_compare_reports_for_records(
        hala_quantum_workflow_artifacts(workflow_id)
    )


def hala_quantum_workspace_bundle_artifact_compare_reports(
    example_id: str,
) -> Tuple[QuantumWorkspaceArtifactCompareReport, ...]:
    bundle_asset_ids = {item.asset_id for item in hala_quantum_workspace_bundle_artifacts(example_id)}
    return tuple(
        report
        for report in hala_quantum_workspace_artifact_compare_reports()
        if report.left_asset_id in bundle_asset_ids or report.right_asset_id in bundle_asset_ids
    )


def hala_quantum_workflow_artifact_compare_reports_json(workflow_id: str) -> str:
    return hala_quantum_workspace_artifact_compare_reports_json(
        hala_quantum_workflow_artifact_compare_reports(workflow_id)
    )


def hala_quantum_integration_target_artifact_compare_reports_json(
    integration_target: str,
) -> str:
    return hala_quantum_workspace_artifact_compare_reports_json(
        hala_quantum_integration_target_artifact_compare_reports(integration_target)
    )


def hala_quantum_workspace_bundle_artifact_compare_reports_json(example_id: str) -> str:
    return hala_quantum_workspace_artifact_compare_reports_json(
        hala_quantum_workspace_bundle_artifact_compare_reports(example_id)
    )


def hala_quantum_workspace_artifact_compare(
    left_asset_id: str,
    right_asset_id: str,
) -> QuantumWorkspaceArtifactCompareReport:
    if not left_asset_id or not right_asset_id:
        raise ValueError("quantum workspace artifact comparison requires non-empty asset ids")
    left = hala_quantum_workspace_artifact(left_asset_id)
    if left is None:
        raise KeyError(f"unknown quantum workspace artifact: {left_asset_id}")
    right = hala_quantum_workspace_artifact(right_asset_id)
    if right is None:
        raise KeyError(f"unknown quantum workspace artifact: {right_asset_id}")
    return _hala_quantum_workspace_artifact_compare_report(left, right)


def _hala_quantum_asset_repo_path(name: str) -> str:
    return f"src/hala/quantum/assets/{_ASSET_FILES[name]}"


@lru_cache(maxsize=1)
def _hala_quantum_asset_reference_catalog() -> Dict[str, Optional[set[str]]]:
    return {
        _hala_quantum_asset_repo_path("quantum_foundation_freeze_manifest"): None,
        _hala_quantum_asset_repo_path("quantum_acceptance_samples"): {
            item.case_id for item in hala_quantum_acceptance_suite()
        },
        _hala_quantum_asset_repo_path("quantum_noise_model_templates"): {
            item.metadata.asset_id for item in hala_quantum_noise_model_templates()
        },
        _hala_quantum_asset_repo_path("quantum_circuit_engineering_package_template"): None,
        _hala_quantum_asset_repo_path("quantum_public_examples"): {
            item.example_id for item in hala_quantum_public_example_catalog()
        },
    }


def _hala_quantum_asset_reference_issue(asset_ref: str, *, code: str, message: str) -> Optional[DiagnosticRecord]:
    path, anchor = (asset_ref.split("#", 1) + [""])[:2]
    reference_catalog = _hala_quantum_asset_reference_catalog()
    anchors = reference_catalog.get(path)
    if anchors is None and path not in reference_catalog:
        return _diag(
            code,
            DiagnosticSeverity.WARNING,
            message,
            {"asset_ref": asset_ref, "issue": "unknown_asset_path"},
        )
    if anchor and anchors is None:
        return _diag(
            code,
            DiagnosticSeverity.WARNING,
            message,
            {"asset_ref": asset_ref, "issue": "anchor_not_supported"},
        )
    if anchor and anchors is not None and anchor not in anchors:
        return _diag(
            code,
            DiagnosticSeverity.WARNING,
            message,
            {"asset_ref": asset_ref, "issue": "unknown_anchor"},
        )
    return None


@lru_cache(maxsize=1)
def _hala_quantum_foundation_consistency_diagnostics() -> Tuple[DiagnosticRecord, ...]:
    diagnostics = []
    manifest = _hala_quantum_asset_json("quantum_foundation_freeze_manifest")
    frozen_objects = {str(item) for item in manifest.get("frozen_objects", ())}
    formal_object_ids = {item.object_id for item in hala_quantum_formal_objects()}
    if frozen_objects != formal_object_ids:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_FROZEN_OBJECT_FORMAL_OBJECT_MISMATCH",
                DiagnosticSeverity.WARNING,
                "foundation manifest frozen objects diverge from the formal object inventory",
                {
                    "missing_in_formal_objects": tuple(sorted(frozen_objects - formal_object_ids)),
                    "missing_in_manifest": tuple(sorted(formal_object_ids - frozen_objects)),
                },
            )
        )
    for asset_group_key in ("template_assets", "public_example_assets", "acceptance_assets"):
        unknown_assets = tuple(
            sorted(str(item) for item in manifest.get(asset_group_key, ()) if str(item) not in _ASSET_FILES)
        )
        if unknown_assets:
            diagnostics.append(
                _diag(
                    "HALA_QUANTUM_MANIFEST_ASSET_GROUP_UNKNOWN",
                    DiagnosticSeverity.WARNING,
                    "foundation manifest references assets outside the frozen quantum asset inventory",
                    {"asset_group": asset_group_key, "unknown_assets": unknown_assets},
                )
            )
    workspace_targets = set(hala_quantum_workspace_entry().integration_targets)
    manifest_targets = set(hala_quantum_integration_targets())
    unexpected_workspace_targets = tuple(sorted(workspace_targets - manifest_targets))
    if unexpected_workspace_targets:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_WORKSPACE_ENTRY_TARGET_UNKNOWN",
                DiagnosticSeverity.WARNING,
                "workspace entry integration targets fall outside the frozen foundation packet",
                {"unexpected_targets": unexpected_workspace_targets},
            )
        )
    for relation in hala_quantum_module_relations():
        unknown_assets = tuple(sorted(item for item in relation.required_assets if item not in _ASSET_FILES))
        if unknown_assets:
            diagnostics.append(
                _diag(
                    "HALA_QUANTUM_MODULE_RELATION_ASSET_UNKNOWN",
                    DiagnosticSeverity.WARNING,
                    "module relation requires assets that are not part of the frozen quantum asset inventory",
                    {"relation_id": relation.relation_id, "unknown_assets": unknown_assets},
                )
            )
    gate_ids = {item.gate_id for item in hala_quantum_acceptance_gate_contracts()}
    for promotion in hala_quantum_promotion_tracks():
        unknown_gate_ids = tuple(sorted(item for item in promotion.required_gate_ids if item not in gate_ids))
        if unknown_gate_ids:
            diagnostics.append(
                _diag(
                    "HALA_QUANTUM_PROMOTION_GATE_UNKNOWN",
                    DiagnosticSeverity.WARNING,
                    "promotion track references acceptance gates outside the frozen gate contract set",
                    {"capability_id": promotion.capability_id, "unknown_gate_ids": unknown_gate_ids},
                )
            )
    for gate in hala_quantum_acceptance_gate_contracts():
        for asset_ref in gate.evidence_assets:
            issue = _hala_quantum_asset_reference_issue(
                asset_ref,
                code="HALA_QUANTUM_ACCEPTANCE_EVIDENCE_REFERENCE_INVALID",
                message="acceptance gate evidence points at an unknown frozen asset reference",
            )
            if issue is not None:
                diagnostics.append(issue)
    for observation in hala_quantum_acceptance_baseline_observations():
        issue = _hala_quantum_asset_reference_issue(
            observation.evidence_asset,
            code="HALA_QUANTUM_BASELINE_EVIDENCE_REFERENCE_INVALID",
            message="acceptance baseline observation points at an unknown frozen asset reference",
        )
        if issue is not None:
            diagnostics.append(issue)
    for reference in hala_quantum_public_example_catalog():
        issue = _hala_quantum_asset_reference_issue(
            reference.asset_path,
            code="HALA_QUANTUM_PUBLIC_EXAMPLE_REFERENCE_INVALID",
            message="public example catalog points at an unknown frozen asset reference",
        )
        if issue is not None:
            diagnostics.append(issue)
    public_asset_kinds = {
        item.asset_kind for item in hala_quantum_workspace_artifacts() if item.public_sample
    }
    missing_public_asset_kinds = tuple(
        kind.value
        for kind in (
            QuantumAssetKind.STATE,
            QuantumAssetKind.SNAPSHOT,
            QuantumAssetKind.MEASUREMENT_ARCHIVE,
            QuantumAssetKind.NOISE_TEMPLATE,
            QuantumAssetKind.VARIATIONAL_RECORD,
            QuantumAssetKind.CIRCUIT_PACKAGE,
        )
        if kind not in public_asset_kinds
    )
    if missing_public_asset_kinds:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_PUBLIC_WORKSPACE_ASSET_MISSING",
                DiagnosticSeverity.WARNING,
                "public workflow bundles do not cover every required formal asset kind",
                {"missing_asset_kinds": missing_public_asset_kinds},
            )
        )
    return tuple(diagnostics)


@lru_cache(maxsize=1)
def hala_quantum_acceptance_baseline_observations() -> Tuple[QuantumMetricObservation, ...]:
    asset = _hala_quantum_asset_json("quantum_foundation_freeze_manifest")
    return tuple(
        QuantumMetricObservation(
            metric_id=str(item["metric_id"]),
            value=float(item["value"]),
            evidence_asset=str(item.get("evidence_asset", "")),
        )
        for item in asset.get("acceptance_baseline_observations", ())
    )


def _hala_quantum_metric_observation_index(
    observations: Mapping[str, float] | Sequence[QuantumMetricObservation | Mapping[str, Any]],
) -> Dict[str, QuantumMetricObservation]:
    index: Dict[str, QuantumMetricObservation] = {}
    if isinstance(observations, Mapping):
        for metric_id, value in observations.items():
            index[str(metric_id)] = QuantumMetricObservation(metric_id=str(metric_id), value=float(value))
        return index
    for item in observations:
        if isinstance(item, QuantumMetricObservation):
            observation = item
        else:
            observation = QuantumMetricObservation(
                metric_id=str(item["metric_id"]),
                value=float(item["value"]),
                evidence_asset=str(item.get("evidence_asset", "")),
            )
        index[observation.metric_id] = observation
    return index


def hala_quantum_acceptance_gate_evaluate(gate_id: str, observed_value: float) -> QuantumGateEvaluation:
    contract = next((item for item in hala_quantum_acceptance_gate_contracts() if item.gate_id == gate_id), None)
    if contract is None:
        raise KeyError(f"unknown quantum acceptance gate: {gate_id}")
    return QuantumGateEvaluation(
        gate_id=contract.gate_id,
        dimension=contract.dimension,
        metric_id=contract.metric_id,
        comparator=contract.comparator,
        threshold=contract.threshold,
        observed_value=float(observed_value),
        unit=contract.unit,
        evidence_assets=contract.evidence_assets,
        diagnostic_tag=_hala_quantum_acceptance_diagnostic_tag(contract.dimension),
        passed=_hala_quantum_comparator_passes(contract.comparator, float(observed_value), contract.threshold),
    )


def hala_quantum_acceptance_report_evaluate(
    observations: Mapping[str, float] | Sequence[QuantumMetricObservation | Mapping[str, Any]],
) -> QuantumAcceptanceReport:
    observation_index = _hala_quantum_metric_observation_index(observations)
    evaluations = []
    missing = []
    for contract in hala_quantum_acceptance_gate_contracts():
        observation = observation_index.get(contract.metric_id)
        if observation is None:
            missing.append(contract.metric_id)
            continue
        evaluations.append(hala_quantum_acceptance_gate_evaluate(contract.gate_id, observation.value))
    if missing:
        missing_csv = ", ".join(missing)
        raise KeyError(f"missing quantum acceptance observations: {missing_csv}")
    passed_gate_count = sum(1 for item in evaluations if item.passed)
    gate_count = len(evaluations)
    failed_gate_count = gate_count - passed_gate_count
    return QuantumAcceptanceReport(
        packet=QUANTUM_STATE_FOUNDATION_PACKET,
        stage=QUANTUM_STATE_FOUNDATION_STAGE,
        gate_count=gate_count,
        passed_gate_count=passed_gate_count,
        failed_gate_count=failed_gate_count,
        pass_ratio=1.0 if gate_count == 0 else float(passed_gate_count) / float(gate_count),
        all_passed=failed_gate_count == 0,
        evaluations=tuple(evaluations),
    )


@lru_cache(maxsize=1)
def hala_quantum_delivery_coverage() -> QuantumDeliveryCoverage:
    stage_deliverables = hala_quantum_stage_deliverables()
    acceptance_gate_contracts = hala_quantum_acceptance_gate_contracts()
    formal_objects = hala_quantum_formal_objects()
    template_assets = hala_quantum_template_asset_contracts()
    public_examples = hala_quantum_public_example_catalog()
    acceptance_cases = hala_quantum_acceptance_suite()
    docs_required = tuple(
        str(item)
        for item in _hala_quantum_asset_json("quantum_foundation_freeze_manifest").get(
            "docs_required", ()
        )
    )

    return QuantumDeliveryCoverage(
        function=tuple(item.object_id for item in formal_objects),
        performance=_ordered_unique_strings(
            [
                item.asset_path
                for item in stage_deliverables
                if item.category == "performance"
            ]
            + [
                evidence
                for item in acceptance_gate_contracts
                if item.dimension == "performance"
                for evidence in item.evidence_assets
            ]
            + list(hala_quantum_hardware_lanes())
        ),
        diagnostic=_ordered_unique_strings(
            [
                item.asset_path
                for item in stage_deliverables
                if item.category == "diagnostics"
            ]
            + [tag for item in formal_objects for tag in item.diagnostic_tags]
        ),
        documentation=_ordered_unique_strings(
            [
                item.asset_path
                for item in stage_deliverables
                if item.category == "documentation"
            ]
            + list(docs_required)
        ),
        template=_ordered_unique_strings(item.asset_path for item in template_assets),
        public_sample=_ordered_unique_strings(
            [item.asset_path for item in public_examples]
            + [item.state.metadata.workspace_path for item in acceptance_cases if item.public]
        ),
        public_capabilities=hala_quantum_public_capabilities(),
        internal_validation_capabilities=hala_quantum_internal_validation_capabilities(),
    )


@lru_cache(maxsize=1)
def hala_quantum_freeze_readiness_report() -> QuantumFreezeReadinessReport:
    asset = _hala_quantum_asset_json("quantum_foundation_freeze_manifest")
    coverage = hala_quantum_delivery_coverage()
    acceptance_cases = hala_quantum_acceptance_suite()
    public_examples = hala_quantum_public_example_catalog()
    promotion_tracks = hala_quantum_promotion_tracks()
    module_relations = hala_quantum_module_relations()
    workspace_assets = hala_quantum_workspace_assets()
    archive_records = hala_quantum_archive_records()
    workspace_entry = hala_quantum_workspace_entry()
    public_capabilities = hala_quantum_public_capabilities()
    acceptance_report = hala_quantum_acceptance_report_evaluate(
        hala_quantum_acceptance_baseline_observations()
    )
    consistency_diagnostics = _hala_quantum_foundation_consistency_diagnostics()

    public_example_ids = {item.example_id for item in public_examples}
    acceptance_case_ids = {item.case_id for item in acceptance_cases}
    promotion_ids = {item.capability_id for item in promotion_tracks}
    relation_peers = {item.peer for item in module_relations}

    missing_delivery_categories = tuple(
        category
        for category in _QUANTUM_REQUIRED_DELIVERY_CATEGORIES
        if len(getattr(coverage, category)) == 0
    )
    missing_required_public_capabilities = tuple(
        sorted(set(_QUANTUM_REQUIRED_PUBLIC_CAPABILITIES) - set(public_capabilities))
    )
    missing_required_promotion_tracks = tuple(
        sorted(set(_QUANTUM_REQUIRED_PROMOTION_TRACKS) - promotion_ids)
    )
    missing_required_module_relations = tuple(
        sorted(set(_QUANTUM_REQUIRED_MODULE_RELATION_PEERS) - relation_peers)
    )
    missing_workspace_entry_public_examples = tuple(
        sorted(set(workspace_entry.public_example_ids) - public_example_ids)
    )
    missing_workspace_entry_acceptance_cases = tuple(
        sorted(set(workspace_entry.acceptance_case_ids) - acceptance_case_ids)
    )
    failed_acceptance_gate_ids = tuple(
        item.gate_id for item in acceptance_report.evaluations if not item.passed
    )
    pending_first_usable_promotions = _hala_quantum_pending_first_usable_promotions()

    blocking_reasons = []
    if missing_delivery_categories:
        blocking_reasons.append("delivery_coverage")
    if failed_acceptance_gate_ids:
        blocking_reasons.append("acceptance_gates")
    if missing_required_public_capabilities:
        blocking_reasons.append("public_capabilities")
    if missing_required_promotion_tracks:
        blocking_reasons.append("promotion_tracks")
    if missing_required_module_relations:
        blocking_reasons.append("module_relations")
    if missing_workspace_entry_public_examples:
        blocking_reasons.append("workspace_entry_public_examples")
    if missing_workspace_entry_acceptance_cases:
        blocking_reasons.append("workspace_entry_acceptance_cases")
    if not workspace_assets or not archive_records:
        blocking_reasons.append("workspace_archive_inventory")
    if any(item.severity == DiagnosticSeverity.WARNING for item in consistency_diagnostics):
        blocking_reasons.append("foundation_consistency")

    return QuantumFreezeReadinessReport(
        packet=str(asset.get("packet", QUANTUM_STATE_FOUNDATION_PACKET)),
        stage=str(asset.get("stage", QUANTUM_STATE_FOUNDATION_STAGE)),
        status="ready" if not blocking_reasons else "blocked",
        acceptance_all_passed=acceptance_report.all_passed,
        function_count=len(coverage.function),
        performance_count=len(coverage.performance),
        diagnostic_count=len(coverage.diagnostic),
        documentation_count=len(coverage.documentation),
        template_count=len(coverage.template),
        public_sample_count=len(coverage.public_sample),
        public_capability_count=len(coverage.public_capabilities),
        internal_validation_capability_count=len(
            coverage.internal_validation_capabilities
        ),
        frozen_object_count=len(tuple(asset.get("frozen_objects", ()))),
        workflow_count=len(hala_quantum_workflow_contracts()),
        stage_deliverable_count=len(hala_quantum_stage_deliverables()),
        acceptance_case_count=len(acceptance_cases),
        public_example_count=len(public_examples),
        workspace_asset_count=len(workspace_assets),
        archive_record_count=len(archive_records),
        promotion_track_count=len(promotion_tracks),
        external_bridge_count=len(hala_quantum_external_bridges()),
        missing_delivery_categories=missing_delivery_categories,
        missing_required_public_capabilities=missing_required_public_capabilities,
        missing_required_promotion_tracks=missing_required_promotion_tracks,
        missing_required_module_relations=missing_required_module_relations,
        missing_workspace_entry_public_examples=missing_workspace_entry_public_examples,
        missing_workspace_entry_acceptance_cases=missing_workspace_entry_acceptance_cases,
        failed_acceptance_gate_ids=failed_acceptance_gate_ids,
        pending_first_usable_promotions=pending_first_usable_promotions,
        blocking_reasons=tuple(blocking_reasons),
    )


@lru_cache(maxsize=1)
def hala_quantum_first_usable_readiness_report() -> QuantumFirstUsableReadinessReport:
    freeze = hala_quantum_freeze_readiness_report()
    pending_promotion_capability_ids = _hala_quantum_pending_promotions("first_usable")
    blocking_bridge_ids = _hala_quantum_first_usable_blocking_bridges()
    phase = hala_quantum_phase_progression_step("first_usable")
    blocking_reasons = []
    if freeze.status != "ready":
        blocking_reasons.append("foundation_freeze")
    if pending_promotion_capability_ids:
        blocking_reasons.append("promotion_candidates")
    if blocking_bridge_ids:
        blocking_reasons.append("external_bridges")
    current_stage = "first_usable" if not blocking_reasons else freeze.stage
    return QuantumFirstUsableReadinessReport(
        packet=freeze.packet,
        current_stage=current_stage,
        target_stage="first_usable",
        target_stage_focus=phase.focus if phase is not None else "",
        status="ready" if not blocking_reasons else "blocked",
        foundation_ready=freeze.status == "ready",
        acceptance_all_passed=freeze.acceptance_all_passed,
        public_capability_count=freeze.public_capability_count,
        internal_validation_capability_count=freeze.internal_validation_capability_count,
        deliverable_count=len(hala_quantum_stage_deliverables()),
        runtime_alignment_count=len(hala_quantum_runtime_alignment()),
        integration_target_count=len(hala_quantum_integration_targets()),
        reference_profile_count=len(hala_quantum_reference_profiles()),
        hardware_lane_count=len(hala_quantum_hardware_lanes()),
        external_bridge_count=len(hala_quantum_external_bridges()),
        pending_promotion_capability_ids=pending_promotion_capability_ids,
        blocking_bridge_ids=blocking_bridge_ids,
        missing_delivery_categories=freeze.missing_delivery_categories,
        blocking_reasons=tuple(blocking_reasons),
    )


@lru_cache(maxsize=1)
def hala_quantum_cross_module_readiness_report() -> QuantumCrossModuleReadinessReport:
    freeze = hala_quantum_freeze_readiness_report()
    first_usable = hala_quantum_first_usable_readiness_report()
    pending_promotion_capability_ids = _hala_quantum_pending_promotions("cross_module")
    phase = hala_quantum_phase_progression_step("cross_module")
    missing_required_module_relations = freeze.missing_required_module_relations
    blocking_reasons = []

    if freeze.status != "ready":
        blocking_reasons.append("foundation_freeze")
    elif first_usable.status != "ready":
        blocking_reasons.append("first_usable")
    if pending_promotion_capability_ids:
        blocking_reasons.append("promotion_candidates")
    if missing_required_module_relations:
        blocking_reasons.append("module_relations")

    current_stage = "cross_module" if not blocking_reasons else first_usable.current_stage
    return QuantumCrossModuleReadinessReport(
        packet=freeze.packet,
        current_stage=current_stage,
        target_stage="cross_module",
        target_stage_focus=phase.focus if phase is not None else "",
        status="ready" if not blocking_reasons else "blocked",
        foundation_ready=freeze.status == "ready",
        first_usable_ready=first_usable.status == "ready",
        acceptance_all_passed=freeze.acceptance_all_passed,
        deliverable_count=len(hala_quantum_stage_deliverables()),
        workflow_count=len(hala_quantum_workflow_contracts()),
        module_relation_count=len(hala_quantum_module_relations()),
        integration_target_count=len(hala_quantum_integration_targets()),
        workspace_asset_count=len(hala_quantum_workspace_assets()),
        archive_record_count=len(hala_quantum_archive_records()),
        pending_promotion_capability_ids=pending_promotion_capability_ids,
        missing_required_module_relations=missing_required_module_relations,
        blocking_reasons=tuple(blocking_reasons),
    )


@lru_cache(maxsize=1)
def hala_quantum_public_example_catalog() -> Tuple[QuantumPublicExampleReference, ...]:
    return tuple(
        _hala_quantum_public_example_reference_from_mapping(item)
        for item in _hala_quantum_asset_json("quantum_public_examples")
    )


def hala_quantum_public_example_catalog_json(
    references: Optional[Sequence[QuantumPublicExampleReference]] = None,
) -> str:
    if references is None:
        references = hala_quantum_public_example_catalog()
    return _hala_quantum_canonical([_plain_value(item) for item in references])


def hala_quantum_public_example_reference(example_id: str) -> Optional[QuantumPublicExampleReference]:
    for item in hala_quantum_public_example_catalog():
        if item.example_id == example_id:
            return item
    return None


def hala_quantum_workspace_entry() -> QuantumWorkspaceEntry:
    return _QUANTUM_WORKSPACE_ENTRY


def hala_quantum_workspace_entry_json(
    entry: Optional[QuantumWorkspaceEntry] = None,
) -> str:
    if entry is None:
        entry = hala_quantum_workspace_entry()
    return _hala_quantum_canonical(_plain_value(entry))


def hala_quantum_workspace_bundle_names() -> Tuple[str, ...]:
    return tuple(item.example_id for item in hala_quantum_public_example_catalog())


def hala_quantum_acceptance_report_json(
    report: Optional[QuantumAcceptanceReport] = None,
) -> str:
    if report is None:
        report = hala_quantum_acceptance_report_evaluate(
            hala_quantum_acceptance_baseline_observations()
        )
    return _hala_quantum_canonical(_plain_value(report))


def hala_quantum_delivery_coverage_json(
    coverage: Optional[QuantumDeliveryCoverage] = None,
) -> str:
    if coverage is None:
        coverage = hala_quantum_delivery_coverage()
    return _hala_quantum_canonical(_plain_value(coverage))


def hala_quantum_freeze_readiness_report_json(
    report: Optional[QuantumFreezeReadinessReport] = None,
) -> str:
    if report is None:
        report = hala_quantum_freeze_readiness_report()
    return _hala_quantum_canonical(_plain_value(report))


def hala_quantum_phase_progression_json(
    steps: Optional[Sequence[QuantumPhaseProgressionStep]] = None,
) -> str:
    if steps is None:
        steps = hala_quantum_phase_progression()
    return _hala_quantum_canonical([_plain_value(item) for item in steps])


def hala_quantum_first_usable_readiness_report_json(
    report: Optional[QuantumFirstUsableReadinessReport] = None,
) -> str:
    if report is None:
        report = hala_quantum_first_usable_readiness_report()
    return _hala_quantum_canonical(_plain_value(report))


def hala_quantum_cross_module_readiness_report_json(
    report: Optional[QuantumCrossModuleReadinessReport] = None,
) -> str:
    if report is None:
        report = hala_quantum_cross_module_readiness_report()
    return _hala_quantum_canonical(_plain_value(report))


def hala_quantum_workspace_artifact_compare_report_json(
    report: QuantumWorkspaceArtifactCompareReport,
) -> str:
    return _hala_quantum_canonical(_plain_value(report))


def hala_quantum_workspace_artifact_compare_reports_json(
    reports: Optional[Sequence[QuantumWorkspaceArtifactCompareReport]] = None,
) -> str:
    if reports is None:
        reports = hala_quantum_workspace_artifact_compare_reports()
    return _hala_quantum_canonical([_plain_value(item) for item in reports])


def hala_quantum_archive_records_json(
    records: Optional[Sequence[QuantumArchiveRecord]] = None,
) -> str:
    if records is None:
        records = hala_quantum_archive_records()
    return _hala_quantum_canonical([_plain_value(item) for item in records])


def hala_quantum_workspace_bundle_json(example_id: str) -> str:
    bundle = hala_quantum_workspace_bundle(example_id)
    if bundle is None:
        raise KeyError(f"unknown quantum workspace bundle: {example_id}")
    reference = hala_quantum_public_example_reference(example_id)
    if reference is None:
        raise KeyError(f"missing quantum public example reference: {example_id}")
    payload = {
        "workspace_entry": _plain_value(hala_quantum_workspace_entry()),
        "foundation_packet": _plain_value(hala_quantum_foundation_packet()),
        "asset_manifest": hala_quantum_asset_manifest(),
        "formal_objects": [_plain_value(item) for item in hala_quantum_formal_objects()],
        "workflow_contracts": [_plain_value(item) for item in hala_quantum_workflow_contracts()],
        "acceptance_gate_contracts": [_plain_value(item) for item in hala_quantum_acceptance_gate_contracts()],
        "template_assets": [_plain_value(item) for item in hala_quantum_template_asset_contracts()],
        "stage_deliverables": [_plain_value(item) for item in hala_quantum_stage_deliverables()],
        "external_bridges": [_plain_value(item) for item in hala_quantum_external_bridges()],
        "promotion_tracks": [_plain_value(item) for item in hala_quantum_promotion_tracks()],
        "module_relations": [_plain_value(item) for item in hala_quantum_module_relations()],
        "workspace_assets": [_plain_value(item) for item in hala_quantum_workspace_assets()],
        "archive_records": [_plain_value(item) for item in hala_quantum_archive_records()],
        "acceptance_baseline_observations": [
            _plain_value(item) for item in hala_quantum_acceptance_baseline_observations()
        ],
        "acceptance_report": _plain_value(
            hala_quantum_acceptance_report_evaluate(hala_quantum_acceptance_baseline_observations())
        ),
        "delivery_coverage": _plain_value(hala_quantum_delivery_coverage()),
        "freeze_readiness_report": _plain_value(hala_quantum_freeze_readiness_report()),
        "phase_progression": [_plain_value(item) for item in hala_quantum_phase_progression()],
        "first_usable_readiness_report": _plain_value(hala_quantum_first_usable_readiness_report()),
        "cross_module_readiness_report": _plain_value(hala_quantum_cross_module_readiness_report()),
        "public_example_reference": _plain_value(reference),
        "workspace_bundle_artifacts": [
            _plain_value(item) for item in hala_quantum_workspace_bundle_artifacts(example_id)
        ],
        "workspace_artifact_compare_reports": [
            _plain_value(item)
            for item in hala_quantum_workspace_bundle_artifact_compare_reports(example_id)
        ],
        "workspace_bundle": bundle.to_workspace_record(),
    }
    return json.dumps(payload, indent=2, sort_keys=True, ensure_ascii=True)


def hala_quantum_workspace_bundles() -> Dict[str, str]:
    return {name: hala_quantum_workspace_bundle_json(name) for name in hala_quantum_workspace_bundle_names()}


def hala_quantum_archive_workspace(root: str | Path) -> Dict[str, str]:
    root_path = Path(root)
    root_path.mkdir(parents=True, exist_ok=True)
    written: Dict[str, str] = {}
    bundle_root = root_path / "workspace_bundles"

    for name, path in hala_quantum_archive_assets(root_path / "assets").items():
        written[f"asset:{name}"] = path

    payloads = {
        "asset_manifest.json": hala_quantum_asset_manifest_json(),
        "formal_objects.json": hala_quantum_formal_objects_json(),
        "workflow_contracts.json": hala_quantum_workflow_contracts_json(),
        "acceptance_gate_contracts.json": hala_quantum_acceptance_gate_contracts_json(),
        "template_assets.json": hala_quantum_template_asset_contracts_json(),
        "stage_deliverables.json": [_plain_value(item) for item in hala_quantum_stage_deliverables()],
        "external_bridges.json": [_plain_value(item) for item in hala_quantum_external_bridges()],
        "promotion_tracks.json": [_plain_value(item) for item in hala_quantum_promotion_tracks()],
        "module_relations.json": [_plain_value(item) for item in hala_quantum_module_relations()],
        "workspace_assets.json": hala_quantum_workspace_assets_json(),
        "archive_records.json": hala_quantum_archive_records_json(),
        "acceptance_baseline_observations.json": [
            _plain_value(item) for item in hala_quantum_acceptance_baseline_observations()
        ],
        "acceptance_report.json": _plain_value(
            hala_quantum_acceptance_report_evaluate(hala_quantum_acceptance_baseline_observations())
        ),
        "delivery_coverage.json": _plain_value(hala_quantum_delivery_coverage()),
        "freeze_readiness_report.json": _plain_value(hala_quantum_freeze_readiness_report()),
        "phase_progression.json": [_plain_value(item) for item in hala_quantum_phase_progression()],
        "first_usable_readiness_report.json": _plain_value(hala_quantum_first_usable_readiness_report()),
        "cross_module_readiness_report.json": _plain_value(hala_quantum_cross_module_readiness_report()),
        "public_example_catalog.json": hala_quantum_public_example_catalog_json(),
        "workspace_artifacts.json": hala_quantum_workspace_artifacts_json(),
        "workspace_artifact_compare_reports.json": [
            _plain_value(item) for item in hala_quantum_workspace_artifact_compare_reports()
        ],
        "workspace_entry.json": hala_quantum_workspace_entry_json(),
        "foundation_packet.json": _plain_value(hala_quantum_foundation_packet()),
    }

    for filename, payload in payloads.items():
        target = root_path / filename
        if isinstance(payload, str):
            target.write_text(payload, encoding="utf-8")
        else:
            target.write_text(
                json.dumps(payload, indent=2, sort_keys=True, ensure_ascii=True),
                encoding="utf-8",
            )
        written[filename[:-5]] = str(target)

    bundle_root.mkdir(parents=True, exist_ok=True)
    for name, payload in hala_quantum_workspace_bundles().items():
        target = bundle_root / f"{name}.json"
        target.write_text(payload, encoding="utf-8")
        written[f"workspace_bundle:{name}"] = str(target)

    return written


def hala_quantum_foundation_packet_json(
    packet: Optional[QuantumFoundationPacket] = None,
) -> str:
    if packet is None:
        packet = hala_quantum_foundation_packet()
    return _hala_quantum_canonical(_plain_value(packet))


def hala_quantum_foundation_packet() -> QuantumFoundationPacket:
    asset = _hala_quantum_asset_json("quantum_foundation_freeze_manifest")
    diagnostics = list(_hala_quantum_foundation_consistency_diagnostics())
    for relative_path in asset.get("asset_paths", ()):
        absolute_path = _project_root() / str(relative_path)
        if not absolute_path.exists():
            diagnostics.append(
                _diag(
                    "HALA_QUANTUM_ASSET_PATH_MISSING",
                    DiagnosticSeverity.WARNING,
                    "quantum foundation asset path is missing from the repository",
                    {"expected_path": str(absolute_path)},
                )
            )
    acceptance_cases = hala_quantum_acceptance_suite()
    noise_templates = hala_quantum_noise_model_templates()
    public_examples = hala_quantum_public_examples()
    promotion_tracks = hala_quantum_promotion_tracks()
    module_relations = hala_quantum_module_relations()
    public_capabilities = hala_quantum_public_capabilities()
    workspace_assets = hala_quantum_workspace_assets()
    archive_records = hala_quantum_archive_records()
    acceptance_observations = hala_quantum_acceptance_baseline_observations()
    acceptance_report = hala_quantum_acceptance_report_evaluate(acceptance_observations)
    delivery_coverage = hala_quantum_delivery_coverage()
    freeze_readiness_report = hala_quantum_freeze_readiness_report()
    first_usable_readiness_report = hala_quantum_first_usable_readiness_report()
    cross_module_readiness_report = hala_quantum_cross_module_readiness_report()
    workspace_entry = hala_quantum_workspace_entry()
    public_example_ids = {item.example_id for item in hala_quantum_public_example_catalog()}
    acceptance_case_ids = {item.case_id for item in acceptance_cases}
    missing_public_examples = sorted(set(workspace_entry.public_example_ids) - public_example_ids)
    missing_acceptance_cases = sorted(set(workspace_entry.acceptance_case_ids) - acceptance_case_ids)
    if missing_public_examples:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_WORKSPACE_ENTRY_PUBLIC_EXAMPLE_MISSING",
                DiagnosticSeverity.WARNING,
                "workspace entry references a public example that is not present in the foundation bundle",
                {"missing_public_example_ids": missing_public_examples},
            )
        )
    if missing_acceptance_cases:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_WORKSPACE_ENTRY_ACCEPTANCE_CASE_MISSING",
                DiagnosticSeverity.WARNING,
                "workspace entry references an acceptance case that is not present in the foundation bundle",
                {"missing_acceptance_case_ids": missing_acceptance_cases},
            )
        )
    missing_public_capabilities = sorted(set(_QUANTUM_REQUIRED_PUBLIC_CAPABILITIES) - set(public_capabilities))
    if missing_public_capabilities:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_PUBLIC_CAPABILITY_MISSING",
                DiagnosticSeverity.WARNING,
                "foundation packet is missing one or more required public capabilities",
                {"missing_capability_ids": missing_public_capabilities},
            )
        )
    if not public_examples:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_PUBLIC_EXAMPLES_MISSING",
                DiagnosticSeverity.WARNING,
                "quantum foundation bundle has no public workflow examples",
                {},
                )
            )
    promotion_ids = {item.capability_id for item in promotion_tracks}
    required_promotions = set(_QUANTUM_REQUIRED_PROMOTION_TRACKS)
    missing_promotions = sorted(required_promotions - promotion_ids)
    if missing_promotions:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_PROMOTION_TRACK_MISSING",
                DiagnosticSeverity.WARNING,
                "foundation packet is missing one or more required promotion tracks",
                {"missing_capability_ids": missing_promotions},
            )
        )
    relation_peers = {item.peer for item in module_relations}
    required_relation_peers = set(_QUANTUM_REQUIRED_MODULE_RELATION_PEERS)
    missing_relation_peers = sorted(required_relation_peers - relation_peers)
    if missing_relation_peers:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_MODULE_RELATION_MISSING",
                DiagnosticSeverity.WARNING,
                "foundation packet is missing one or more required module relations",
                {"missing_peers": missing_relation_peers},
            )
        )
    if not workspace_assets:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_WORKSPACE_ASSETS_MISSING",
                DiagnosticSeverity.WARNING,
                "workspace asset inventory is empty",
                {},
            )
        )
    if not archive_records:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_ARCHIVE_RECORDS_MISSING",
                DiagnosticSeverity.WARNING,
                "archive record inventory is empty",
                {},
            )
        )
    frozen_object_ids = {str(item) for item in asset.get("frozen_objects", ())}
    workspace_asset_ids = {item.object_id for item in workspace_assets}
    archive_record_ids = {item.object_id for item in archive_records}
    missing_workspace_frozen_objects = sorted(frozen_object_ids - workspace_asset_ids)
    missing_archive_frozen_objects = sorted(frozen_object_ids - archive_record_ids)
    if missing_workspace_frozen_objects:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_FROZEN_OBJECT_WORKSPACE_MISSING",
                DiagnosticSeverity.WARNING,
                "one or more frozen objects are missing from the workspace asset inventory",
                {"missing_object_ids": missing_workspace_frozen_objects},
            )
        )
    if missing_archive_frozen_objects:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_FROZEN_OBJECT_ARCHIVE_MISSING",
                DiagnosticSeverity.WARNING,
                "one or more frozen objects are missing from the archive record inventory",
                {"missing_object_ids": missing_archive_frozen_objects},
            )
        )
    if not acceptance_report.all_passed:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_ACCEPTANCE_REPORT_FAILED",
                DiagnosticSeverity.WARNING,
                "foundation acceptance baseline does not satisfy the frozen quantitative gates",
                {
                    "passed_gate_count": acceptance_report.passed_gate_count,
                    "failed_gate_count": acceptance_report.failed_gate_count,
                },
            )
        )
    for case in acceptance_cases:
        summary_diagnostics = hala_quantum_acceptance_case_summary_diagnostics(case)
        warning_codes = [item.code for item in case.state.diagnostics if item.severity == DiagnosticSeverity.WARNING]
        warning_codes.extend(item.code for item in summary_diagnostics if item.severity == DiagnosticSeverity.WARNING)
        if warning_codes:
            diagnostics.append(
                _diag(
                    "HALA_QUANTUM_ACCEPTANCE_CASE_INVALID",
                    DiagnosticSeverity.WARNING,
                    "acceptance case state failed the frozen validation checks",
                    {"case_id": case.case_id, "warning_codes": warning_codes},
                )
            )
    for bundle in public_examples:
        component_warning_codes = {
            item.code
            for diagnostics_group in (
                bundle.circuit_package.diagnostics,
                bundle.state.diagnostics,
                bundle.snapshot.diagnostics,
                bundle.measurement_archive.diagnostics,
                bundle.noise_template.diagnostics,
                bundle.variational_record.diagnostics,
            )
            for item in diagnostics_group
            if item.severity == DiagnosticSeverity.WARNING
        }
        bundle_warnings = {
            "circuit_package": [item.code for item in bundle.circuit_package.diagnostics if item.severity == DiagnosticSeverity.WARNING],
            "state": [item.code for item in bundle.state.diagnostics if item.severity == DiagnosticSeverity.WARNING],
            "snapshot": [item.code for item in bundle.snapshot.diagnostics if item.severity == DiagnosticSeverity.WARNING],
            "measurement_archive": [item.code for item in bundle.measurement_archive.diagnostics if item.severity == DiagnosticSeverity.WARNING],
            "noise_template": [item.code for item in bundle.noise_template.diagnostics if item.severity == DiagnosticSeverity.WARNING],
            "variational_record": [item.code for item in bundle.variational_record.diagnostics if item.severity == DiagnosticSeverity.WARNING],
            "workspace_bundle": [
                item.code
                for item in bundle.diagnostics
                if item.severity == DiagnosticSeverity.WARNING and item.code not in component_warning_codes
            ],
        }
        bundle_warnings = {key: value for key, value in bundle_warnings.items() if value}
        if bundle_warnings:
            diagnostics.append(
                _diag(
                    "HALA_QUANTUM_PUBLIC_EXAMPLE_INVALID",
                    DiagnosticSeverity.WARNING,
                    "public example bundle contains validation warnings",
                    {"example_id": bundle.example_id, "warning_codes": bundle_warnings},
                )
            )
    if not diagnostics:
        diagnostics.append(
            _diag(
                "HALA_QUANTUM_FOUNDATION_PACKET_READY",
                DiagnosticSeverity.INFO,
                "quantum state representation foundation packet is frozen with formal assets and examples",
                {
                    "acceptance_case_count": len(acceptance_cases),
                    "noise_template_count": len(noise_templates),
                    "public_example_count": len(public_examples),
                    "workspace_asset_count": len(workspace_assets),
                    "archive_record_count": len(archive_records),
                    "promotion_track_count": len(promotion_tracks),
                },
            )
        )
    return QuantumFoundationPacket(
        packet=str(asset.get("packet", QUANTUM_STATE_FOUNDATION_PACKET)),
        stage=str(asset.get("stage", QUANTUM_STATE_FOUNDATION_STAGE)),
        version_semantics=str(asset.get("version_semantics", QUANTUM_STATE_FOUNDATION_VERSION)),
        frozen_objects=tuple(str(item) for item in asset.get("frozen_objects", ())),
        public_capabilities=tuple(str(item) for item in asset.get("public_capabilities", ())),
        internal_validation_only_capabilities=tuple(str(item) for item in asset.get("internal_validation_only_capabilities", ())),
        promotion_tracks=promotion_tracks,
        workflows_served=tuple(
            _hala_quantum_foundation_workflow_from_mapping(item)
            for item in asset.get("workflows_served", ())
        ),
        module_relations=module_relations,
        shared_foundation_alignment=dict(asset.get("shared_foundation_alignment", {})),
        acceptance_thresholds=_hala_quantum_acceptance_thresholds_from_mapping(
            asset.get("acceptance_thresholds", {})
        ),
        acceptance_baseline_observations=acceptance_observations,
        acceptance_report=acceptance_report,
        template_assets=tuple(str(item) for item in asset.get("template_assets", ())),
        public_example_assets=tuple(str(item) for item in asset.get("public_example_assets", ())),
        acceptance_assets=tuple(str(item) for item in asset.get("acceptance_assets", ())),
        asset_paths=tuple(str(item) for item in asset.get("asset_paths", ())),
        integration_targets=tuple(str(item) for item in asset.get("integration_targets", ())),
        hardware_evaluation_lanes=tuple(str(item) for item in asset.get("hardware_evaluation_lanes", ())),
        external_bridge_policy=_hala_quantum_foundation_external_bridge_policy_from_mapping(
            asset.get("external_bridge_policy", {})
        ),
        docs_required=tuple(str(item) for item in asset.get("docs_required", ())),
        delivery_coverage=delivery_coverage,
        freeze_readiness_report=freeze_readiness_report,
        first_usable_readiness_report=first_usable_readiness_report,
        cross_module_readiness_report=cross_module_readiness_report,
        workspace_assets=workspace_assets,
        archive_records=archive_records,
        acceptance_cases=acceptance_cases,
        noise_templates=noise_templates,
        public_examples=public_examples,
        diagnostics=tuple(diagnostics),
    )


__all__ = [
    "QUANTUM_STATE_FOUNDATION_PACKET",
    "QUANTUM_STATE_FOUNDATION_STAGE",
    "QUANTUM_STATE_FOUNDATION_VERSION",
    "QuantumAcceptanceCase",
    "QuantumAcceptanceGate",
    "QuantumAcceptanceReport",
    "QuantumAssetKind",
    "QuantumArchiveRecord",
    "QuantumCapabilityPromotion",
    "QuantumDeliveryCoverage",
    "QuantumCircuitEngineeringPackage",
    "QuantumCircuitPackageRef",
    "QuantumCrossModuleReadinessReport",
    "QuantumEncoding",
    "QuantumAcceptanceThresholds",
    "QuantumFirstUsableReadinessReport",
    "QuantumFreezeReadinessReport",
    "QuantumFoundationExternalBridgePolicy",
    "QuantumFoundationPacket",
    "QuantumFoundationWorkflow",
    "QuantumGateEvaluation",
    "QuantumInteropFormat",
    "QuantumMeasurementArchiveAsset",
    "QuantumMeasurementBin",
    "QuantumMetadata",
    "QuantumMetricObservation",
    "QuantumModuleRelation",
    "QuantumNoiseChannel",
    "QuantumNoiseDiagnostic",
    "QuantumNoiseParameter",
    "QuantumPhaseProgressionStep",
    "QuantumNoiseTemplateAsset",
    "QuantumSnapshotAsset",
    "QuantumStateAsset",
    "QuantumStateSummary",
    "QuantumStorageKind",
    "QuantumVariationalExperimentRecord",
    "QuantumVariationalIteration",
    "QuantumVersion",
    "QuantumVersionTrace",
    "QuantumWorkspaceBundle",
    "QuantumWorkspaceAsset",
    "QuantumWorkspaceArtifactRecord",
    "QuantumWorkspaceArtifactCompareReport",
    "hala_quantum_acceptance_gate_default",
    "hala_quantum_acceptance_baseline_observations",
    "hala_quantum_acceptance_case_summary_diagnostics",
    "QuantumAcceptanceGateContract",
    "hala_quantum_acceptance_gate_evaluate",
    "hala_quantum_acceptance_report_evaluate",
    "hala_quantum_acceptance_report_json",
    "hala_quantum_acceptance_case_asset",
    "hala_quantum_acceptance_cases",
    "hala_quantum_acceptance_suite",
    "QuantumExternalBridge",
    "QuantumFormalObject",
    "hala_quantum_delivery_coverage",
    "hala_quantum_delivery_coverage_json",
    "hala_quantum_cross_module_readiness_report",
    "hala_quantum_cross_module_readiness_report_json",
    "hala_quantum_archive_assets",
    "hala_quantum_archive_record",
    "hala_quantum_archive_records",
    "hala_quantum_archive_records_json",
    "hala_quantum_archive_workspace",
    "hala_quantum_asset",
    "hala_quantum_asset_digest",
    "hala_quantum_asset_manifest",
    "hala_quantum_asset_manifest_json",
    "hala_quantum_foundation_manifest_json",
    "hala_quantum_asset_names",
    "hala_quantum_asset_path",
    "hala_quantum_asset_text",
    "hala_quantum_asset_version",
    "hala_quantum_assets",
    "hala_quantum_acceptance_gate_contracts",
    "hala_quantum_acceptance_gate_contracts_json",
    "hala_quantum_basis_size",
    "hala_quantum_circuit_engineering_package_from_mapping",
    "hala_quantum_circuit_engineering_package_template",
    "hala_quantum_compare_assets",
    "hala_quantum_external_bridges",
    "hala_quantum_foundation_packet",
    "hala_quantum_foundation_packet_json",
    "hala_quantum_first_usable_readiness_report",
    "hala_quantum_first_usable_readiness_report_json",
    "hala_quantum_freeze_readiness_report",
    "hala_quantum_freeze_readiness_report_json",
    "hala_quantum_formal_object",
    "hala_quantum_formal_objects",
    "hala_quantum_formal_objects_json",
    "hala_quantum_hardware_lanes",
    "hala_quantum_integration_targets",
    "hala_quantum_integration_target_artifacts",
    "hala_quantum_integration_target_artifacts_json",
    "hala_quantum_integration_target_artifact_compare_reports",
    "hala_quantum_integration_target_artifact_compare_reports_json",
    "hala_quantum_integration_target_assets",
    "hala_quantum_integration_target_assets_json",
    "hala_quantum_internal_validation_capabilities",
    "hala_quantum_measurement_archive_asset_from_mapping",
    "hala_quantum_module_relations",
    "hala_quantum_noise_model_templates",
    "hala_quantum_noise_template_assets",
    "hala_quantum_noise_template_asset",
    "hala_quantum_noise_template_index",
    "hala_quantum_noise_template_asset_from_mapping",
    "hala_quantum_phase_progression",
    "hala_quantum_phase_progression_json",
    "hala_quantum_phase_progression_step",
    "hala_quantum_public_examples",
    "hala_quantum_public_example_assets",
    "hala_quantum_public_example_asset",
    "hala_quantum_public_example_bundle",
    "hala_quantum_public_example_catalog",
    "hala_quantum_public_example_catalog_json",
    "hala_quantum_public_example_reference",
    "hala_quantum_public_capabilities",
    "hala_quantum_promotion_tracks",
    "hala_quantum_reference_profiles",
    "hala_quantum_runtime_alignment",
    "hala_quantum_snapshot_asset_from_mapping",
    "hala_quantum_stage_deliverables",
    "hala_quantum_state_asset_from_mapping",
    "hala_quantum_state_summary_from_payload",
    "hala_quantum_template_asset_contracts",
    "hala_quantum_template_asset_contracts_json",
    "hala_quantum_validate_state_asset",
    "hala_quantum_variational_record_asset_from_mapping",
    "hala_quantum_workflow_contract",
    "hala_quantum_workflow_contracts",
    "hala_quantum_workflow_contracts_json",
    "hala_quantum_workflow_assets",
    "hala_quantum_workflow_assets_json",
    "hala_quantum_workflow_artifacts",
    "hala_quantum_workflow_artifacts_json",
    "hala_quantum_workspace_bundle",
    "hala_quantum_workspace_bundle_json",
    "hala_quantum_workspace_bundle_names",
    "hala_quantum_workspace_bundles",
    "hala_quantum_workspace_bundle_from_mapping",
    "hala_quantum_workspace_bundle_artifacts",
    "hala_quantum_workspace_bundle_artifacts_json",
    "hala_quantum_workspace_bundle_artifact_compare_reports",
    "hala_quantum_workspace_bundle_artifact_compare_reports_json",
    "hala_quantum_workspace_asset",
    "hala_quantum_workspace_assets",
    "hala_quantum_workspace_assets_json",
    "hala_quantum_workspace_artifact",
    "hala_quantum_workspace_artifact_compare",
    "hala_quantum_workspace_artifact_compare_report_json",
    "hala_quantum_workspace_artifact_compare_reports",
    "hala_quantum_workspace_artifact_compare_reports_json",
    "hala_quantum_workflow_artifact_compare_reports",
    "hala_quantum_workflow_artifact_compare_reports_json",
    "hala_quantum_workspace_artifacts",
    "hala_quantum_workspace_artifacts_json",
    "hala_quantum_workspace_entry",
    "hala_quantum_workspace_entry_json",
    "QuantumPublicExampleReference",
    "QuantumStageDeliverable",
    "QuantumTemplateAssetContract",
    "QuantumWorkflowContract",
    "QuantumWorkspaceEntry",
]
