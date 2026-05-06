"""Foundation-freeze contracts and acceptance scaffolding for FFT and spectral analysis."""

from __future__ import annotations

from dataclasses import dataclass, fields
from enum import Enum
from functools import lru_cache
import json
from pathlib import Path
from typing import Any, Dict, Mapping, Tuple

import numpy as np

from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from hala.numeric._surface import PythonSurfaceBackendPacket, python_surface_backend_packet
from hala.numeric.fft import fft as _fft
from hala.numeric.fft import ifft as _ifft
from hala.numeric.fft import power_spectrum as _power_spectrum


HALA_FFT_OBJECT_SCHEMA_VERSION = 1
HALA_FFT_FOUNDATION_VERSION_SEMANTICS = "hala.fft.foundation.v1"
HALA_FFT_FOUNDATION_FREEZE_PACKET = "P1-FFT-FOUNDATION-001"
HALA_FFT_FOUNDATION_PACKET = HALA_FFT_FOUNDATION_FREEZE_PACKET
HALA_FFT_WORKSPACE_ENTRY_ID = "workspace_entry.fft.signal_analysis"

HALA_FFT_REFERENCE_ONLY_LANE = "MATLAB Communications Toolbox"

_FFT_WORKFLOW_IDS = (
    "data_ingestion_and_stream_format_loading",
    "algorithm_selection_and_chain_configuration",
    "execution_scheduling_and_realtime_pipeline_running",
)
_FFT_INTEGRATION_TARGETS = (
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space",
)
_FFT_PUBLIC_ASSET_FILES = {
    "foundation_freeze": "src/hala/fft/assets/fft_foundation_freeze_manifest.json",
    "workspace_entry": "src/hala/fft/assets/fft_workspace_entry.json",
    "public_sample:fft_impulse_response": "src/hala/fft/assets/fft_impulse_response_sample.json",
    "public_sample:fft_roundtrip_reference": "src/hala/fft/assets/fft_roundtrip_reference_sample.json",
    "public_sample:fft_single_tone_power_spectrum": "src/hala/fft/assets/fft_single_tone_power_spectrum_sample.json",
}
_FFT_COMPATIBILITY_ALIAS_ASSETS = {
    "fft_foundation_packet": "src/hala/fft/assets/fft_foundation_packet.json",
}
_FFT_COMPATIBILITY_ALIASES = {
    "fft_foundation_packet": "fft_foundation_freeze",
    "fft_foundation_manifest": "fft_foundation_freeze_manifest",
    "foundation_packet": "foundation_freeze",
}
_FFT_ALIAS_SURFACE_NAMES = frozenset(_FFT_COMPATIBILITY_ALIASES)
_FFT_SURFACE_OPERATIONS = (
    "fft",
    "ifft",
    "fft2",
    "ifft2",
    "fftn",
    "ifftn",
    "rfft",
    "irfft",
    "rfft2",
    "irfft2",
    "fftfreq",
    "rfftfreq",
    "fftshift",
    "ifftshift",
    "power_spectrum",
    "spectrogram",
    "hilbert",
)
_FFT_FORMAL_OBJECT_DEFAULTS = (
    {
        "object_id": "fft_signal_frame",
        "display_name": "FFT Signal Frame",
        "asset_path": "fft_signal_frame",
        "required_by_workflows": (
            "data_ingestion_and_stream_format_loading",
            "execution_scheduling_and_realtime_pipeline_running",
        ),
    },
    {
        "object_id": "fft_stream_format_record",
        "display_name": "FFT Stream Format Record",
        "asset_path": "fft_stream_format_record",
        "required_by_workflows": (
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
        ),
    },
    {
        "object_id": "fft_chain_configuration",
        "display_name": "FFT Chain Configuration",
        "asset_path": "fft_chain_configuration",
        "required_by_workflows": (
            "algorithm_selection_and_chain_configuration",
            "execution_scheduling_and_realtime_pipeline_running",
        ),
    },
    {
        "object_id": "fft_spectrum_result",
        "display_name": "FFT Spectrum Result",
        "asset_path": "fft_spectrum_result",
        "required_by_workflows": (
            "algorithm_selection_and_chain_configuration",
            "execution_scheduling_and_realtime_pipeline_running",
        ),
    },
    {
        "object_id": "fft_execution_schedule",
        "display_name": "FFT Execution Schedule",
        "asset_path": "fft_execution_schedule",
        "required_by_workflows": ("execution_scheduling_and_realtime_pipeline_running",),
    },
)
_FFT_SAMPLE_DOCS = {
    "public_sample:fft_impulse_response": {
        "sample_id": "fft_impulse_response",
        "title": "Impulse spectrum reference",
        "workflow_ids": ("data_ingestion_and_stream_format_loading",),
        "workflow_role": "stream_ingress_reference",
        "reference_profile": "matlab_communications_toolbox_reference_only_lane",
        "signal": (1.0, 0.0, 0.0, 0.0),
        "expected_magnitude": (1.0, 1.0, 1.0, 1.0),
    },
    "public_sample:fft_roundtrip_reference": {
        "sample_id": "fft_roundtrip_reference",
        "title": "Roundtrip reconstruction reference",
        "workflow_ids": ("algorithm_selection_and_chain_configuration",),
        "workflow_role": "algorithm_chain_regression",
        "reference_profile": "matlab_communications_toolbox_reference_only_lane",
        "signal": (0.0, 1.0, 0.5, -0.5, -1.0, 0.25, 0.75, -0.25),
    },
    "public_sample:fft_single_tone_power_spectrum": {
        "sample_id": "fft_single_tone_power_spectrum",
        "title": "Single-tone power spectrum reference",
        "workflow_ids": ("execution_scheduling_and_realtime_pipeline_running",),
        "workflow_role": "realtime_pipeline_peak_validation",
        "reference_profile": "matlab_communications_toolbox_reference_only_lane",
        "sample_rate_hz": 64.0,
        "signal_frequency_hz": 8.0,
        "sample_count": 64,
    },
}


class FFTFoundationStage(str, Enum):
    FOUNDATION_FREEZE = "foundation_freeze"


class FFTCommitmentLevel(str, Enum):
    PUBLIC_MAINLINE = "public_mainline"
    INTERNAL_VALIDATION = "internal_validation"


class FFTGateDimension(str, Enum):
    FUNCTIONAL_COMPLETENESS = "functional_completeness"
    NUMERICAL_STABILITY = "numerical_stability"
    PERFORMANCE_CEILING = "performance_ceiling"


class FFTRelationshipType(str, Enum):
    WORKFLOW_SERVICE = "workflow_service"
    REFERENCE_ONLY = "reference_only"
    SHARED_FOUNDATION_DEPENDENCY = "shared_foundation_dependency"


class FFTDeliveryCategory(str, Enum):
    FUNCTIONALITY = "functionality"
    PERFORMANCE = "performance"
    DIAGNOSTICS = "diagnostics"
    DOCUMENTATION = "documentation"
    TEMPLATES = "templates"
    PUBLIC_SAMPLES = "public_samples"


class FFTCapabilityDisposition(str, Enum):
    FROZEN_PUBLIC = "frozen_public"
    COMPATIBILITY_ALIAS = "compatibility_alias"
    INTERNAL_VALIDATION_ONLY = "internal_validation_only"


@dataclass(frozen=True)
class FFTFormalObject:
    object_id: str
    display_name: str
    asset_path: str
    commitment: FFTCommitmentLevel
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    schema_version: int = HALA_FFT_OBJECT_SCHEMA_VERSION
    version_semantics: str = HALA_FFT_FOUNDATION_VERSION_SEMANTICS

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FFTWorkflowContract:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    commitment: FFTCommitmentLevel
    reference_profile: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FFTSharedFoundationAlignment:
    alignment_key: str
    alignment_value: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FFTCapabilityCommitment:
    capability_id: str
    display_name: str
    commitment: FFTCommitmentLevel
    current_stage: FFTFoundationStage
    mainline_decision_stage: FFTFoundationStage
    disposition: FFTCapabilityDisposition
    served_workflows: Tuple[str, ...]
    evidence_assets: Tuple[str, ...]
    integration_targets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FFTRelationshipContract:
    relationship_id: str
    counterpart_id: str
    relationship_type: FFTRelationshipType
    summary: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FFTDeliveryChecklistItem:
    delivery_id: str
    category: FFTDeliveryCategory
    commitment: FFTCommitmentLevel
    asset_paths: Tuple[str, ...]
    acceptance_gates: Tuple[str, ...]
    ready: bool
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FFTDeliveryCoverage:
    functionality: bool
    performance: bool
    diagnostics: bool
    documentation: bool
    templates: bool
    public_samples: bool
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FFTAcceptanceGate:
    gate_id: str
    dimension: FFTGateDimension
    metric_id: str
    comparator: str
    threshold: float
    actual: float
    unit: str
    passed: bool
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FFTAcceptanceSample:
    sample_id: str
    title: str
    asset_path: str
    workflow_ids: Tuple[str, ...]
    workflow_role: str
    gate_ids: Tuple[str, ...]
    reference_profile: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FFTAcceptanceReport:
    passed: bool
    metrics: Mapping[str, float]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FFTWorkspaceEntry:
    entry_id: str
    display_name: str
    workflow_ids: Tuple[str, ...]
    focus_workflows: Tuple[str, ...]
    public_sample_ids: Tuple[str, ...]
    foundation_freeze_asset: str
    reference_profiles: Tuple[str, ...]
    asset_manifest: Mapping[str, str]
    acceptance_report: FFTAcceptanceReport

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FFTFoundationFreeze:
    packet: str
    stage: FFTFoundationStage
    version_semantics: str
    surface_packet: PythonSurfaceBackendPacket
    workspace_entry_id: str
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    formal_objects: Tuple[FFTFormalObject, ...]
    workflows: Tuple[FFTWorkflowContract, ...]
    capability_commitments: Tuple[FFTCapabilityCommitment, ...]
    relationship_matrix: Tuple[FFTRelationshipContract, ...]
    delivery_checklist: Tuple[FFTDeliveryChecklistItem, ...]
    delivery_coverage: FFTDeliveryCoverage
    shared_foundation_alignment: Tuple[FFTSharedFoundationAlignment, ...]
    reference_profiles: Tuple[str, ...]
    acceptance_gates: Tuple[FFTAcceptanceGate, ...]
    acceptance_samples: Tuple[FFTAcceptanceSample, ...]
    acceptance_report: FFTAcceptanceReport
    asset_paths: Tuple[str, ...]
    compatibility_aliases: Mapping[str, str]
    compatibility_alias_assets: Mapping[str, str]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


FFTFoundationPacket = FFTFoundationFreeze


def _plain_value(value: Any) -> Any:
    if isinstance(value, Enum):
        return value.value
    if hasattr(value, "to_dict"):
        return value.to_dict()
    if isinstance(value, np.ndarray):
        return value.tolist()
    if isinstance(value, np.generic):
        return value.item()
    if isinstance(value, tuple):
        return [_plain_value(item) for item in value]
    if isinstance(value, list):
        return [_plain_value(item) for item in value]
    if isinstance(value, dict):
        return {key: _plain_value(item) for key, item in value.items()}
    return value


def _dataclass_to_dict(value: Any) -> Dict[str, Any]:
    return {field.name: _plain_value(getattr(value, field.name)) for field in fields(value)}


def _asset_dir() -> Path:
    return Path(__file__).with_name("assets")


def _asset_path(name: str) -> Path:
    filename = name if name.endswith(".json") else f"{name}.json"
    return _asset_dir() / filename


@lru_cache(maxsize=None)
def fft_asset(name: str) -> Any:
    return json.loads(_asset_path(name).read_text(encoding="utf-8"))


@lru_cache(maxsize=1)
def _asset_lookup() -> Dict[str, str]:
    lookup: Dict[str, str] = {}
    for asset_id, relative_path in _FFT_PUBLIC_ASSET_FILES.items():
        filename = Path(relative_path).name
        sample_id = str(_FFT_SAMPLE_DOCS.get(asset_id, {}).get("sample_id", "")).strip()
        keys = {
            asset_id,
            relative_path,
            filename,
            filename.removesuffix(".json"),
            sample_id,
        }
        for key in keys:
            if key:
                lookup[str(key).strip().replace("\\", "/").lower()] = asset_id
    for alias in _FFT_COMPATIBILITY_ALIASES:
        lookup[alias.lower()] = "foundation_freeze"
        lookup[f"{alias}.json".lower()] = "foundation_freeze"
    lookup["fft_foundation_freeze"] = "foundation_freeze"
    lookup["fft_foundation_freeze_manifest"] = "foundation_freeze"
    lookup["fft_foundation_freeze_manifest.json"] = "foundation_freeze"
    return lookup


def _canonical_asset_id(name: str) -> str:
    key = str(name).strip().replace("\\", "/").lower()
    asset_id = _asset_lookup().get(key)
    if asset_id is None:
        raise KeyError(f"unknown fft formal asset: {name}")
    return asset_id


def fft_load_formal_asset(name: str) -> Any:
    asset_id = _canonical_asset_id(name)
    relative_path = _FFT_PUBLIC_ASSET_FILES[asset_id]
    return json.loads((Path(__file__).resolve().parents[3] / relative_path).read_text(encoding="utf-8"))


def fft_asset_manifest() -> Dict[str, str]:
    return dict(_FFT_PUBLIC_ASSET_FILES)


def fft_asset_names() -> Tuple[str, ...]:
    return tuple(fft_asset_manifest())


def fft_assets() -> Dict[str, Any]:
    return {name: fft_load_formal_asset(name) for name in fft_asset_names()}


def fft_surface_packet() -> PythonSurfaceBackendPacket:
    return python_surface_backend_packet("fft", _FFT_SURFACE_OPERATIONS)


def fft_reference_profiles() -> Tuple[str, ...]:
    return ("matlab_communications_toolbox_reference_only_lane",)


def fft_shared_foundation_alignment() -> Tuple[FFTSharedFoundationAlignment, ...]:
    return (
        FFTSharedFoundationAlignment(
            alignment_key="unified_memory_allocator_and_object_pool",
            alignment_value="reuse hala.core runtime allocation and object pool semantics for FFT frames and cached plans",
        ),
        FFTSharedFoundationAlignment(
            alignment_key="array_tensor_and_sparse_container",
            alignment_value="reuse shared dense array, tensor view, and sparse container descriptors for ingress and spectrum outputs",
        ),
        FFTSharedFoundationAlignment(
            alignment_key="numeric_and_special_function_core",
            alignment_value="reuse shared numeric kernels for normalization, window scaling, and stable spectral postprocessing",
        ),
        FFTSharedFoundationAlignment(
            alignment_key="linear_algebra_and_sparse_solve",
            alignment_value="reuse shared linear algebra and sparse solve contracts for batched transforms and downstream spectral operators",
        ),
    )


def fft_formal_objects() -> Tuple[FFTFormalObject, ...]:
    return tuple(
        FFTFormalObject(
            object_id=item["object_id"],
            display_name=item["display_name"],
            asset_path=item["asset_path"],
            commitment=FFTCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=tuple(item["required_by_workflows"]),
            integration_targets=_FFT_INTEGRATION_TARGETS,
        )
        for item in _FFT_FORMAL_OBJECT_DEFAULTS
    )


def fft_workflow_contracts() -> Tuple[FFTWorkflowContract, ...]:
    return (
        FFTWorkflowContract(
            workflow_id="data_ingestion_and_stream_format_loading",
            display_name="Data Ingestion And Stream Format Loading",
            required_objects=("fft_signal_frame", "fft_stream_format_record"),
            outputs=("fft_signal_frame", "fft_stream_format_record"),
            commitment=FFTCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="matlab_communications_toolbox_reference_only_lane",
        ),
        FFTWorkflowContract(
            workflow_id="algorithm_selection_and_chain_configuration",
            display_name="Algorithm Selection And Chain Configuration",
            required_objects=("fft_stream_format_record", "fft_chain_configuration"),
            outputs=("fft_chain_configuration", "fft_spectrum_result"),
            commitment=FFTCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="matlab_communications_toolbox_reference_only_lane",
        ),
        FFTWorkflowContract(
            workflow_id="execution_scheduling_and_realtime_pipeline_running",
            display_name="Execution Scheduling And Realtime Pipeline Running",
            required_objects=("fft_signal_frame", "fft_chain_configuration", "fft_execution_schedule"),
            outputs=("fft_execution_schedule", "fft_spectrum_result"),
            commitment=FFTCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="matlab_communications_toolbox_reference_only_lane",
        ),
    )


def fft_capability_commitments() -> Tuple[FFTCapabilityCommitment, ...]:
    return (
        FFTCapabilityCommitment(
            capability_id="fft_foundation_freeze",
            display_name="FFT Foundation Freeze",
            commitment=FFTCommitmentLevel.PUBLIC_MAINLINE,
            current_stage=FFTFoundationStage.FOUNDATION_FREEZE,
            mainline_decision_stage=FFTFoundationStage.FOUNDATION_FREEZE,
            disposition=FFTCapabilityDisposition.FROZEN_PUBLIC,
            served_workflows=_FFT_WORKFLOW_IDS,
            evidence_assets=(
                _FFT_PUBLIC_ASSET_FILES["foundation_freeze"],
                _FFT_PUBLIC_ASSET_FILES["workspace_entry"],
            ),
            integration_targets=_FFT_INTEGRATION_TARGETS,
        ),
        FFTCapabilityCommitment(
            capability_id="workflow_data_ingestion_and_stream_format_loading",
            display_name="FFT Stream Ingress Workflow",
            commitment=FFTCommitmentLevel.PUBLIC_MAINLINE,
            current_stage=FFTFoundationStage.FOUNDATION_FREEZE,
            mainline_decision_stage=FFTFoundationStage.FOUNDATION_FREEZE,
            disposition=FFTCapabilityDisposition.FROZEN_PUBLIC,
            served_workflows=("data_ingestion_and_stream_format_loading",),
            evidence_assets=(_FFT_PUBLIC_ASSET_FILES["public_sample:fft_impulse_response"],),
            integration_targets=("desktop_shell.workspace", "project_space"),
        ),
        FFTCapabilityCommitment(
            capability_id="workflow_algorithm_selection_and_chain_configuration",
            display_name="FFT Chain Configuration Workflow",
            commitment=FFTCommitmentLevel.PUBLIC_MAINLINE,
            current_stage=FFTFoundationStage.FOUNDATION_FREEZE,
            mainline_decision_stage=FFTFoundationStage.FOUNDATION_FREEZE,
            disposition=FFTCapabilityDisposition.FROZEN_PUBLIC,
            served_workflows=("algorithm_selection_and_chain_configuration",),
            evidence_assets=(_FFT_PUBLIC_ASSET_FILES["public_sample:fft_roundtrip_reference"],),
            integration_targets=("desktop_shell.workspace", "project_space"),
        ),
        FFTCapabilityCommitment(
            capability_id="workflow_execution_scheduling_and_realtime_pipeline_running",
            display_name="FFT Realtime Pipeline Workflow",
            commitment=FFTCommitmentLevel.PUBLIC_MAINLINE,
            current_stage=FFTFoundationStage.FOUNDATION_FREEZE,
            mainline_decision_stage=FFTFoundationStage.FOUNDATION_FREEZE,
            disposition=FFTCapabilityDisposition.FROZEN_PUBLIC,
            served_workflows=("execution_scheduling_and_realtime_pipeline_running",),
            evidence_assets=(_FFT_PUBLIC_ASSET_FILES["public_sample:fft_single_tone_power_spectrum"],),
            integration_targets=("desktop_shell.workspace", "task_scheduler", "project_space"),
        ),
        FFTCapabilityCommitment(
            capability_id="fft_foundation_packet_compatibility_alias",
            display_name="FFT Legacy Packet Alias",
            commitment=FFTCommitmentLevel.INTERNAL_VALIDATION,
            current_stage=FFTFoundationStage.FOUNDATION_FREEZE,
            mainline_decision_stage=FFTFoundationStage.FOUNDATION_FREEZE,
            disposition=FFTCapabilityDisposition.COMPATIBILITY_ALIAS,
            served_workflows=_FFT_WORKFLOW_IDS,
            evidence_assets=(next(iter(_FFT_COMPATIBILITY_ALIAS_ASSETS.values())),),
            integration_targets=tuple(),
        ),
    )


def fft_relationship_matrix() -> Tuple[FFTRelationshipContract, ...]:
    return (
        FFTRelationshipContract(
            relationship_id="fft_to_stream_ingress_workflow",
            counterpart_id="data_ingestion_and_stream_format_loading",
            relationship_type=FFTRelationshipType.WORKFLOW_SERVICE,
            summary="FFT stream ingress freezes signal frames and format records before any transform plan is selected.",
            evidence_assets=(
                _FFT_PUBLIC_ASSET_FILES["public_sample:fft_impulse_response"],
                _FFT_PUBLIC_ASSET_FILES["workspace_entry"],
            ),
        ),
        FFTRelationshipContract(
            relationship_id="fft_to_chain_configuration_workflow",
            counterpart_id="algorithm_selection_and_chain_configuration",
            relationship_type=FFTRelationshipType.WORKFLOW_SERVICE,
            summary="FFT chain configuration freezes transform family selection and spectrum result packaging without introducing new algorithm surface.",
            evidence_assets=(
                _FFT_PUBLIC_ASSET_FILES["public_sample:fft_roundtrip_reference"],
                _FFT_PUBLIC_ASSET_FILES["foundation_freeze"],
            ),
        ),
        FFTRelationshipContract(
            relationship_id="fft_to_realtime_pipeline_workflow",
            counterpart_id="execution_scheduling_and_realtime_pipeline_running",
            relationship_type=FFTRelationshipType.WORKFLOW_SERVICE,
            summary="FFT execution scheduling freezes realtime pipeline orchestration as a workflow contract backed by the current scalar FFT surface.",
            evidence_assets=(
                _FFT_PUBLIC_ASSET_FILES["public_sample:fft_single_tone_power_spectrum"],
                "src/hala/parallel/assets/scheduler_foundation_packet.json",
            ),
        ),
        FFTRelationshipContract(
            relationship_id="fft_to_matlab_communications_toolbox_reference",
            counterpart_id=HALA_FFT_REFERENCE_ONLY_LANE,
            relationship_type=FFTRelationshipType.REFERENCE_ONLY,
            summary="MATLAB Communications Toolbox remains reference-only for result interpretation and workflow comparison; frozen public objects and assets stay hala-owned.",
            evidence_assets=(
                _FFT_PUBLIC_ASSET_FILES["foundation_freeze"],
                _FFT_PUBLIC_ASSET_FILES["workspace_entry"],
            ),
        ),
        FFTRelationshipContract(
            relationship_id="fft_to_unified_memory_allocator_and_object_pool",
            counterpart_id="unified_memory_allocator_and_object_pool",
            relationship_type=FFTRelationshipType.SHARED_FOUNDATION_DEPENDENCY,
            summary="FFT frames and transient work buffers must reuse the shared allocator and object pool semantics.",
            evidence_assets=("src/hala/core/runtime.py", "src/hala/core/foundation.py"),
        ),
        FFTRelationshipContract(
            relationship_id="fft_to_array_tensor_and_sparse_container",
            counterpart_id="array_tensor_and_sparse_container",
            relationship_type=FFTRelationshipType.SHARED_FOUNDATION_DEPENDENCY,
            summary="FFT ingress and spectral outputs must travel through shared dense, tensor, and sparse container descriptors.",
            evidence_assets=("src/hala/core/foundation.py", "src/hala/fft/foundation.py"),
        ),
        FFTRelationshipContract(
            relationship_id="fft_to_numeric_and_special_function_core",
            counterpart_id="numeric_and_special_function_core",
            relationship_type=FFTRelationshipType.SHARED_FOUNDATION_DEPENDENCY,
            summary="FFT normalization, windowing, and spectrum metrics must reuse the shared numeric and special-function core.",
            evidence_assets=("src/hala/numeric/fft.py", _FFT_PUBLIC_ASSET_FILES["public_sample:fft_single_tone_power_spectrum"]),
        ),
        FFTRelationshipContract(
            relationship_id="fft_to_linear_algebra_and_sparse_solve",
            counterpart_id="linear_algebra_and_sparse_solve",
            relationship_type=FFTRelationshipType.SHARED_FOUNDATION_DEPENDENCY,
            summary="FFT freeze scaffolding points batched transforms and downstream spectral operators at the shared linear algebra and sparse solve lane.",
            evidence_assets=("src/hala/linalg/foundation.py", _FFT_PUBLIC_ASSET_FILES["foundation_freeze"]),
        ),
    )


def _evaluate_gate(comparator: str, actual: float, threshold: float) -> bool:
    if comparator == "<=":
        return bool(actual <= threshold)
    if comparator == ">=":
        return bool(actual >= threshold)
    if comparator == "==":
        return bool(actual == threshold)
    raise ValueError(f"unsupported comparator: {comparator}")


def _acceptance_metrics() -> Dict[str, float]:
    impulse_sample = fft_load_formal_asset("public_sample:fft_impulse_response")
    roundtrip_sample = fft_load_formal_asset("public_sample:fft_roundtrip_reference")
    spectrum_sample = fft_load_formal_asset("public_sample:fft_single_tone_power_spectrum")

    impulse_signal = np.asarray(impulse_sample["signal"], dtype=float)
    impulse_expected = np.asarray(impulse_sample["expected_magnitude"], dtype=float)
    impulse_fft = _fft(impulse_signal).data
    impulse_error = float(np.max(np.abs(np.abs(impulse_fft) - impulse_expected)))

    roundtrip_signal = np.asarray(roundtrip_sample["signal"], dtype=float)
    roundtrip_recovered = _ifft(_fft(roundtrip_signal)).data.real
    roundtrip_error = float(np.max(np.abs(roundtrip_signal - roundtrip_recovered)))

    sample_rate_hz = float(spectrum_sample["sample_rate_hz"])
    signal_frequency_hz = float(spectrum_sample["signal_frequency_hz"])
    sample_count = int(spectrum_sample["sample_count"])
    timeline = np.arange(sample_count, dtype=float) / sample_rate_hz
    single_tone = np.sin(2.0 * np.pi * signal_frequency_hz * timeline)
    freq, psd = _power_spectrum(single_tone, fs=sample_rate_hz)
    peak_index = int(np.argmax(psd.data))
    peak_frequency_error = float(abs(freq.data[peak_index] - signal_frequency_hz))

    return {
        "impulse_magnitude_max_error": impulse_error,
        "roundtrip_max_error": roundtrip_error,
        "power_spectrum_peak_frequency_error_hz": peak_frequency_error,
    }


@lru_cache(maxsize=1)
def fft_acceptance_gates() -> Tuple[FFTAcceptanceGate, ...]:
    metrics = _acceptance_metrics()
    gate_specs = (
        (
            "fft_impulse_response_error",
            FFTGateDimension.NUMERICAL_STABILITY,
            "impulse_magnitude_max_error",
            "<=",
            1e-12,
            "abs_error",
            (_FFT_PUBLIC_ASSET_FILES["public_sample:fft_impulse_response"],),
        ),
        (
            "fft_roundtrip_error",
            FFTGateDimension.NUMERICAL_STABILITY,
            "roundtrip_max_error",
            "<=",
            1e-10,
            "abs_error",
            (_FFT_PUBLIC_ASSET_FILES["public_sample:fft_roundtrip_reference"],),
        ),
        (
            "fft_power_spectrum_peak_alignment",
            FFTGateDimension.FUNCTIONAL_COMPLETENESS,
            "power_spectrum_peak_frequency_error_hz",
            "<=",
            0.5,
            "Hz",
            (_FFT_PUBLIC_ASSET_FILES["public_sample:fft_single_tone_power_spectrum"],),
        ),
    )
    return tuple(
        FFTAcceptanceGate(
            gate_id=gate_id,
            dimension=dimension,
            metric_id=metric_id,
            comparator=comparator,
            threshold=threshold,
            actual=metrics[metric_id],
            unit=unit,
            passed=_evaluate_gate(comparator, metrics[metric_id], threshold),
            evidence_assets=evidence_assets,
        )
        for gate_id, dimension, metric_id, comparator, threshold, unit, evidence_assets in gate_specs
    )


def fft_acceptance_samples() -> Tuple[FFTAcceptanceSample, ...]:
    return (
        FFTAcceptanceSample(
            sample_id="fft_impulse_response",
            title="Impulse spectrum reference",
            asset_path=_FFT_PUBLIC_ASSET_FILES["public_sample:fft_impulse_response"],
            workflow_ids=("data_ingestion_and_stream_format_loading",),
            workflow_role="stream_ingress_reference",
            gate_ids=("fft_impulse_response_error",),
            reference_profile="matlab_communications_toolbox_reference_only_lane",
        ),
        FFTAcceptanceSample(
            sample_id="fft_roundtrip_reference",
            title="Roundtrip reconstruction reference",
            asset_path=_FFT_PUBLIC_ASSET_FILES["public_sample:fft_roundtrip_reference"],
            workflow_ids=("algorithm_selection_and_chain_configuration",),
            workflow_role="algorithm_chain_regression",
            gate_ids=("fft_roundtrip_error",),
            reference_profile="matlab_communications_toolbox_reference_only_lane",
        ),
        FFTAcceptanceSample(
            sample_id="fft_single_tone_power_spectrum",
            title="Single-tone power spectrum reference",
            asset_path=_FFT_PUBLIC_ASSET_FILES["public_sample:fft_single_tone_power_spectrum"],
            workflow_ids=("execution_scheduling_and_realtime_pipeline_running",),
            workflow_role="realtime_pipeline_peak_validation",
            gate_ids=("fft_power_spectrum_peak_alignment",),
            reference_profile="matlab_communications_toolbox_reference_only_lane",
        ),
    )


@lru_cache(maxsize=1)
def fft_acceptance_report() -> FFTAcceptanceReport:
    diagnostics = []
    for gate in fft_acceptance_gates():
        if not gate.passed:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_FFT_ACCEPTANCE_GATE_FAILED",
                    severity=DiagnosticSeverity.WARNING,
                    message=f"{gate.gate_id} exceeded the frozen threshold",
                    context={
                        "metric_id": gate.metric_id,
                        "actual": gate.actual,
                        "threshold": gate.threshold,
                    },
                )
            )
    if not diagnostics:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_FFT_ACCEPTANCE_GATES_PASSED",
                severity=DiagnosticSeverity.INFO,
                message="fft foundation-freeze acceptance gates matched the frozen thresholds",
                context={"gate_count": len(fft_acceptance_gates())},
            )
        )
    return FFTAcceptanceReport(
        passed=all(gate.passed for gate in fft_acceptance_gates()),
        metrics={gate.metric_id: gate.actual for gate in fft_acceptance_gates()},
        diagnostics=tuple(diagnostics),
    )


def fft_delivery_checklist() -> Tuple[FFTDeliveryChecklistItem, ...]:
    return (
        FFTDeliveryChecklistItem(
            delivery_id="fft_delivery_functionality",
            category=FFTDeliveryCategory.FUNCTIONALITY,
            commitment=FFTCommitmentLevel.PUBLIC_MAINLINE,
            asset_paths=(
                _FFT_PUBLIC_ASSET_FILES["foundation_freeze"],
                _FFT_PUBLIC_ASSET_FILES["workspace_entry"],
            ),
            acceptance_gates=("fft_impulse_response_error", "fft_roundtrip_error"),
            ready=True,
            summary="formal objects, workflows, and capability commitments are frozen on the existing FFT surface",
        ),
        FFTDeliveryChecklistItem(
            delivery_id="fft_delivery_performance",
            category=FFTDeliveryCategory.PERFORMANCE,
            commitment=FFTCommitmentLevel.PUBLIC_MAINLINE,
            asset_paths=(_FFT_PUBLIC_ASSET_FILES["public_sample:fft_single_tone_power_spectrum"],),
            acceptance_gates=("fft_power_spectrum_peak_alignment",),
            ready=True,
            summary="scalar peak-alignment baseline is frozen for pipeline and scheduling discussions without widening the algorithm lane",
        ),
        FFTDeliveryChecklistItem(
            delivery_id="fft_delivery_diagnostics",
            category=FFTDeliveryCategory.DIAGNOSTICS,
            commitment=FFTCommitmentLevel.PUBLIC_MAINLINE,
            asset_paths=(
                _FFT_PUBLIC_ASSET_FILES["foundation_freeze"],
                _FFT_PUBLIC_ASSET_FILES["workspace_entry"],
            ),
            acceptance_gates=("fft_impulse_response_error", "fft_roundtrip_error", "fft_power_spectrum_peak_alignment"),
            ready=True,
            summary="acceptance diagnostics are frozen around impulse, roundtrip, and peak-alignment evidence",
        ),
        FFTDeliveryChecklistItem(
            delivery_id="fft_delivery_documentation",
            category=FFTDeliveryCategory.DOCUMENTATION,
            commitment=FFTCommitmentLevel.PUBLIC_MAINLINE,
            asset_paths=(
                _FFT_PUBLIC_ASSET_FILES["foundation_freeze"],
                _FFT_PUBLIC_ASSET_FILES["workspace_entry"],
            ),
            acceptance_gates=tuple(),
            ready=True,
            summary="foundation-freeze and workspace entry documents now describe the public FFT contract instead of the packet-era surface",
        ),
        FFTDeliveryChecklistItem(
            delivery_id="fft_delivery_templates",
            category=FFTDeliveryCategory.TEMPLATES,
            commitment=FFTCommitmentLevel.PUBLIC_MAINLINE,
            asset_paths=(_FFT_PUBLIC_ASSET_FILES["workspace_entry"],),
            acceptance_gates=tuple(),
            ready=True,
            summary="workflow templates stay implicit in the frozen workspace entry until first-usable promotion",
        ),
        FFTDeliveryChecklistItem(
            delivery_id="fft_delivery_public_samples",
            category=FFTDeliveryCategory.PUBLIC_SAMPLES,
            commitment=FFTCommitmentLevel.PUBLIC_MAINLINE,
            asset_paths=(
                _FFT_PUBLIC_ASSET_FILES["public_sample:fft_impulse_response"],
                _FFT_PUBLIC_ASSET_FILES["public_sample:fft_roundtrip_reference"],
                _FFT_PUBLIC_ASSET_FILES["public_sample:fft_single_tone_power_spectrum"],
            ),
            acceptance_gates=("fft_impulse_response_error", "fft_roundtrip_error", "fft_power_spectrum_peak_alignment"),
            ready=True,
            summary="three public samples freeze the ingress, chain configuration, and realtime pipeline story without adding new algorithms",
        ),
    )


def fft_delivery_coverage() -> FFTDeliveryCoverage:
    ready = {item.category: item.ready for item in fft_delivery_checklist()}
    return FFTDeliveryCoverage(
        functionality=ready.get(FFTDeliveryCategory.FUNCTIONALITY, False),
        performance=ready.get(FFTDeliveryCategory.PERFORMANCE, False),
        diagnostics=ready.get(FFTDeliveryCategory.DIAGNOSTICS, False),
        documentation=ready.get(FFTDeliveryCategory.DOCUMENTATION, False),
        templates=ready.get(FFTDeliveryCategory.TEMPLATES, False),
        public_samples=ready.get(FFTDeliveryCategory.PUBLIC_SAMPLES, False),
        public_capabilities=_fft_public_capabilities(),
        internal_validation_capabilities=_fft_internal_validation_capabilities(),
    )


def _fft_public_capabilities() -> Tuple[str, ...]:
    return (
        "fft_surface_packet",
        "fft_foundation_freeze",
        "fft_foundation_freeze_manifest",
        "fft_workspace_entry",
        "fft_asset_manifest",
        "fft_load_formal_asset",
        "fft_acceptance_gates",
        "fft_acceptance_samples",
        "fft_acceptance_report",
        "fft_capability_commitments",
        "fft_relationship_matrix",
        "fft_delivery_checklist",
        "fft_delivery_coverage",
        "fft_reference_profiles",
        "fft_shared_foundation_alignment",
        "power_spectrum",
        "spectrogram",
        "hilbert",
    )


def _fft_internal_validation_capabilities() -> Tuple[str, ...]:
    return (
        "fft_foundation_packet",
        "fft_foundation_manifest",
        "fft_asset",
        "fft_assets",
        "fft_generated_assets",
        "fft_compare_generated_to_shipped_assets",
    )


@lru_cache(maxsize=1)
def fft_workspace_entry() -> FFTWorkspaceEntry:
    sample_ids = tuple(sample.sample_id for sample in fft_acceptance_samples())
    return FFTWorkspaceEntry(
        entry_id=HALA_FFT_WORKSPACE_ENTRY_ID,
        display_name="FFT And Spectral Analysis Foundation Workspace",
        workflow_ids=_FFT_WORKFLOW_IDS,
        focus_workflows=_FFT_WORKFLOW_IDS,
        public_sample_ids=sample_ids,
        foundation_freeze_asset=_FFT_PUBLIC_ASSET_FILES["foundation_freeze"],
        reference_profiles=fft_reference_profiles(),
        asset_manifest=fft_asset_manifest(),
        acceptance_report=fft_acceptance_report(),
    )


def _foundation_diagnostics() -> Tuple[DiagnosticRecord, ...]:
    public_capabilities = set(_fft_public_capabilities())
    public_asset_names = set(fft_asset_names())
    diagnostics = [
        DiagnosticRecord(
            code="HALA_FFT_REFERENCE_LANE_IS_REFERENCE_ONLY",
            severity=DiagnosticSeverity.INFO,
            message="MATLAB Communications Toolbox is frozen as a reference-only lane for FFT and spectral analysis",
            context={"reference_lane": HALA_FFT_REFERENCE_ONLY_LANE},
        )
    ]
    leaked_aliases = sorted(public_capabilities & _FFT_ALIAS_SURFACE_NAMES)
    if leaked_aliases:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_FFT_COMPATIBILITY_ALIAS_LEAK",
                severity=DiagnosticSeverity.WARNING,
                message="legacy packet aliases leaked onto the public FFT surface",
                context={"aliases": leaked_aliases},
            )
        )
    else:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_FFT_COMPATIBILITY_ALIASES_CONTAINED",
                severity=DiagnosticSeverity.INFO,
                message="legacy packet aliases are retained only for compatibility and not advertised as the formal public surface",
                context={"asset_names": sorted(public_asset_names)},
            )
        )
    return tuple(diagnostics)


@lru_cache(maxsize=1)
def fft_foundation_freeze() -> FFTFoundationFreeze:
    return FFTFoundationFreeze(
        packet=HALA_FFT_FOUNDATION_FREEZE_PACKET,
        stage=FFTFoundationStage.FOUNDATION_FREEZE,
        version_semantics=HALA_FFT_FOUNDATION_VERSION_SEMANTICS,
        surface_packet=fft_surface_packet(),
        workspace_entry_id=HALA_FFT_WORKSPACE_ENTRY_ID,
        public_capabilities=_fft_public_capabilities(),
        internal_validation_capabilities=_fft_internal_validation_capabilities(),
        formal_objects=fft_formal_objects(),
        workflows=fft_workflow_contracts(),
        capability_commitments=fft_capability_commitments(),
        relationship_matrix=fft_relationship_matrix(),
        delivery_checklist=fft_delivery_checklist(),
        delivery_coverage=fft_delivery_coverage(),
        shared_foundation_alignment=fft_shared_foundation_alignment(),
        reference_profiles=fft_reference_profiles(),
        acceptance_gates=fft_acceptance_gates(),
        acceptance_samples=fft_acceptance_samples(),
        acceptance_report=fft_acceptance_report(),
        asset_paths=tuple(_FFT_PUBLIC_ASSET_FILES.values()) + tuple(_FFT_COMPATIBILITY_ALIAS_ASSETS.values()),
        compatibility_aliases=dict(_FFT_COMPATIBILITY_ALIASES),
        compatibility_alias_assets=dict(_FFT_COMPATIBILITY_ALIAS_ASSETS),
        diagnostics=_foundation_diagnostics(),
    )


def fft_foundation_packet() -> FFTFoundationPacket:
    return fft_foundation_freeze()


def fft_foundation_freeze_manifest() -> Dict[str, Any]:
    foundation = fft_foundation_freeze()
    workspace = fft_workspace_entry()
    return {
        "object_type": "hala.fft.foundation_freeze_manifest",
        **foundation.to_dict(),
        "workspace_entry": workspace.to_dict(),
        "workspace_entry_id": workspace.entry_id,
        "asset_manifest": dict(fft_asset_manifest()),
    }


def fft_foundation_manifest() -> Dict[str, Any]:
    return fft_foundation_freeze_manifest()


def fft_generated_assets() -> Dict[str, Any]:
    generated = {
        "foundation_freeze": fft_foundation_freeze_manifest(),
        "workspace_entry": fft_workspace_entry().to_dict(),
    }
    for asset_id, document in _FFT_SAMPLE_DOCS.items():
        generated[asset_id] = _plain_value(document)
    return generated


def fft_compare_generated_to_shipped_assets() -> Dict[str, Any]:
    generated = fft_generated_assets()
    shipped = fft_assets()
    added = sorted(name for name in generated if name not in shipped)
    removed = sorted(name for name in shipped if name not in generated)
    changed = []
    for name in sorted(set(generated) & set(shipped)):
        if json.dumps(generated[name], ensure_ascii=True, sort_keys=True) != json.dumps(
            shipped[name], ensure_ascii=True, sort_keys=True
        ):
            changed.append(name)
    return {"added": added, "removed": removed, "changed": changed}


__all__ = [
    "HALA_FFT_FOUNDATION_FREEZE_PACKET",
    "HALA_FFT_FOUNDATION_PACKET",
    "HALA_FFT_REFERENCE_ONLY_LANE",
    "HALA_FFT_WORKSPACE_ENTRY_ID",
    "FFTAcceptanceGate",
    "FFTAcceptanceReport",
    "FFTAcceptanceSample",
    "FFTCapabilityCommitment",
    "FFTCommitmentLevel",
    "FFTDeliveryCategory",
    "FFTDeliveryChecklistItem",
    "FFTDeliveryCoverage",
    "FFTFoundationFreeze",
    "FFTFoundationPacket",
    "FFTFoundationStage",
    "FFTFormalObject",
    "FFTGateDimension",
    "FFTRelationshipContract",
    "FFTRelationshipType",
    "FFTSharedFoundationAlignment",
    "FFTWorkflowContract",
    "FFTWorkspaceEntry",
    "PythonSurfaceBackendPacket",
    "fft_acceptance_gates",
    "fft_acceptance_report",
    "fft_acceptance_samples",
    "fft_asset",
    "fft_asset_manifest",
    "fft_asset_names",
    "fft_assets",
    "fft_capability_commitments",
    "fft_compare_generated_to_shipped_assets",
    "fft_delivery_checklist",
    "fft_delivery_coverage",
    "fft_formal_objects",
    "fft_foundation_freeze",
    "fft_foundation_freeze_manifest",
    "fft_foundation_manifest",
    "fft_foundation_packet",
    "fft_generated_assets",
    "fft_load_formal_asset",
    "fft_reference_profiles",
    "fft_relationship_matrix",
    "fft_shared_foundation_alignment",
    "fft_surface_packet",
    "fft_workflow_contracts",
    "fft_workspace_entry",
]
