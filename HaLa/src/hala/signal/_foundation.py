"""Foundation-frozen contracts for discrete signal representation."""

from __future__ import annotations

import io
import json
import re
import time
import wave
from dataclasses import dataclass, fields
from enum import Enum
from functools import lru_cache
from pathlib import Path
from typing import Any, Dict, Mapping, Optional, Sequence, Tuple

import numpy as np

from hala._paths import hala_project_root, hala_resource_root
from hala.core.foundation import (
    DenseDescriptor,
    DiagnosticRecord,
    DiagnosticSeverity,
    describe_dense,
)
from hala.core.results import dense_array_diagnostics, merge_diagnostics
from hala.numeric._surface import PythonSurfaceBackendPacket, python_surface_backend_packet


HALA_SIGNAL_OBJECT_SCHEMA_VERSION = 1
HALA_SIGNAL_OBJECT_WIRE_VERSION = 2
HALA_SIGNAL_OBJECT_VERSION_TAG = "hala.signal.representation.v1"
HALA_SIGNAL_FOUNDATION_PACKET = "P1-SIGNAL-FOUNDATION-001"
_SIGNAL_RESOURCE_PREFIX = "rsrc/hala-signal"
HALA_SIGNAL_RESULT_OBJECT_PACK_ROUTE = "signal_link_result_object_pack/discrete_signal_object"
HALA_SIGNAL_SPECTRUM_CACHE_PACK_ROUTE = "spectrum_timefreq_cache_pack/discrete_signal_object"
HALA_SIGNAL_AUDIO_REGRESSION_PACK_ROUTE = "audio_communication_regression_pack/bpsk_frame_baseline"
HALA_SIGNAL_ACCEPTANCE_REPORT_ROUTE = "regression_samples/signal_acceptance_report"
HALA_SIGNAL_PERFORMANCE_PROFILE_ROUTE = "performance_profiles/discrete_signal_serialization_baseline"
HALA_SIGNAL_FOUNDATION_MANIFEST_ROUTE = "foundation_stage_manifest/discrete_signal_representation"
HALA_SIGNAL_WORKSPACE_ENTRY_ROUTE = "desktop_shell.workspace/discrete_signal_workspace_entry"
HALA_SIGNAL_TASK_SCHEDULER_ROUTE = "task_scheduler/discrete_signal_workflow_dispatch"
HALA_SIGNAL_PROJECT_SPACE_ROUTE = "project_space/discrete_signal_artifact_entry"

_SIGNAL_PUBLIC_OPERATIONS = (
    "signal_object_modeling_and_sampling_boundary_confirmation",
    "data_ingestion_and_stream_format_loading",
    "algorithm_selection_and_chain_configuration",
    "signal_acceptance_report",
    "signal_workspace_entry",
)

_SIGNAL_INTEGRATION_TARGET_ROUTES = {
    "desktop_shell.workspace": HALA_SIGNAL_WORKSPACE_ENTRY_ROUTE,
    "task_scheduler": HALA_SIGNAL_TASK_SCHEDULER_ROUTE,
    "project_space": HALA_SIGNAL_PROJECT_SPACE_ROUTE,
}

_SIGNAL_DOMAINS = {"time", "frequency", "cepstral", "wavelet", "unknown"}
_SIGNAL_AMP_UNITS = {"normalized", "volt", "pascal", "db", "dbfs", "dbspl", "ampere", "custom"}
_SIGNAL_TIME_UNITS = {"second", "millisecond", "microsecond", "sample"}
_SIGNAL_FREQUENCY_UNITS = {"hz", "khz", "mhz", "rads"}
_SIGNAL_DEFAULT_CHANNEL_AXIS_LIMIT = 16

_SIGNAL_RESOURCE_FILES = {
    "foundation_freeze_asset": Path("assets/discrete_signal_foundation_freeze.json"),
    "foundation_freeze": Path("foundation_freeze.json"),
    "stage_manifest": Path("foundation_stage_manifest.json"),
    "teaching_sample": Path("teaching_samples/discrete_signal_representation.json"),
    "research_sample": Path("research_samples/fft_spectrum_reproduction.json"),
    "sampling_boundary_sample": Path("regression_samples/sampling_boundary_confirmation.json"),
    "audio_regression_sample": Path("audio_communication_regression_pack/bpsk_frame_baseline.json"),
    "acceptance_report": Path("regression_samples/signal_acceptance_report.json"),
    "performance_profile": Path("performance_profiles/discrete_signal_serialization_baseline.json"),
    "workspace_entry": Path("workspace_entry/signal_workspace_entry.json"),
}

_SIGNAL_NATIVE_CONTRACT_EXPORTS = (
    "hala_signal_schema_version",
    "hala_signal_wire_version",
    "hala_signal_version_tag",
    "hala_signal_result_object_pack_route",
    "hala_signal_spectrum_cache_pack_route",
    "hala_signal_audio_regression_pack_route",
    "hala_signal_acceptance_report_route",
    "hala_signal_performance_profile_route",
    "hala_signal_foundation_manifest_route",
    "hala_signal_workspace_entry_route",
    "hala_signal_task_scheduler_route",
    "hala_signal_project_space_route",
    "hala_signal_foundation_stage",
    "hala_signal_public_capability_count",
    "hala_signal_public_capability",
    "hala_signal_internal_validation_capability_count",
    "hala_signal_internal_validation_capability",
    "hala_signal_integration_target_count",
    "hala_signal_integration_target",
    "hala_signal_hardware_lane_count",
    "hala_signal_hardware_lane",
    "hala_signal_asset_path_count",
    "hala_signal_asset_path",
    "hala_signal_reference_profile_count",
    "hala_signal_reference_profile",
    "hala_signal_shared_foundation_alignment_count",
    "hala_signal_shared_foundation_alignment_get",
    "hala_signal_formal_object_count",
    "hala_signal_formal_object_get",
    "hala_signal_workflow_contract_count",
    "hala_signal_workflow_contract_get",
    "hala_signal_acceptance_gate_count",
    "hala_signal_acceptance_gate_get",
    "hala_signal_acceptance_case_count",
    "hala_signal_acceptance_case_get",
    "hala_signal_template_asset_count",
    "hala_signal_template_asset_get",
    "hala_signal_stage_deliverable_count",
    "hala_signal_stage_deliverable_get",
    "hala_signal_capability_contract_count",
    "hala_signal_capability_contract_get",
    "hala_signal_relationship_contract_count",
    "hala_signal_relationship_contract_get",
    "hala_signal_delivery_contract_count",
    "hala_signal_delivery_contract_get",
    "hala_signal_user_role_contract_count",
    "hala_signal_user_role_contract_get",
    "hala_signal_acceptance_threshold_profile_get",
    "hala_signal_external_bridge_plan_get",
    "hala_signal_native_contract_surface_get",
    "hala_signal_foundation_integrity_report_get",
    "hala_signal_first_usable_readiness_report_get",
)

_SIGNAL_NATIVE_PARITY_SECTIONS = (
    "schema_version",
    "version_tag",
    "stage",
    "native_asset_route_surface",
    "public_capabilities",
    "internal_validation_capabilities",
    "integration_targets",
    "hardware_evaluation_lanes",
    "asset_paths",
    "reference_profiles",
    "formal_objects",
    "workflows",
    "acceptance_gates",
    "acceptance_cases",
    "template_assets",
    "stage_deliverables",
    "shared_foundation_alignment",
    "capability_commitments",
    "relationship_contracts",
    "delivery_checklist",
    "user_role_profiles",
    "acceptance_thresholds",
    "external_bridge_plan",
)

_SIGNAL_NATIVE_CONTRACT_SOURCE_FILES = (
    "csrc/signal/hala_signal_object.h",
    "csrc/signal/signal_object.cpp",
)

_SIGNAL_NATIVE_SOURCE_ARRAY_SECTIONS = (
    ("public_capabilities", "s_signal_public_capabilities"),
    ("internal_validation_capabilities", "s_signal_internal_validation_capabilities"),
    ("integration_targets", "s_signal_integration_targets"),
    ("hardware_evaluation_lanes", "s_signal_hardware_lanes"),
    ("asset_paths", "s_signal_asset_paths"),
    ("reference_profiles", "s_signal_reference_profiles"),
)

_SIGNAL_NATIVE_ASSET_ROUTE_FIELDS = (
    "result_object_pack_route",
    "spectrum_cache_pack_route",
    "audio_regression_pack_route",
    "acceptance_report_route",
    "performance_profile_route",
    "foundation_manifest_route",
    "workspace_entry_route",
    "task_scheduler_route",
    "project_space_route",
)

_SIGNAL_SAMPLE_ASSET_PATHS = {
    "signal_teaching_sine_8k": f"{_SIGNAL_RESOURCE_PREFIX}/teaching_samples/discrete_signal_representation.json",
    "signal_research_multitone_fft": f"{_SIGNAL_RESOURCE_PREFIX}/research_samples/fft_spectrum_reproduction.json",
    "signal_nonuniform_sensor_jitter": f"{_SIGNAL_RESOURCE_PREFIX}/regression_samples/sampling_boundary_confirmation.json",
    "signal_audio_comm_bpsk_burst": f"{_SIGNAL_RESOURCE_PREFIX}/audio_communication_regression_pack/bpsk_frame_baseline.json",
}

_SIGNAL_SAMPLE_ASSET_ALIASES = {
    "teaching_sample": "signal_teaching_sine_8k",
    "research_sample": "signal_research_multitone_fft",
    "sampling_boundary_sample": "signal_nonuniform_sensor_jitter",
    "audio_regression_sample": "signal_audio_comm_bpsk_burst",
}

_SIGNAL_SAMPLE_REFERENCE_PROFILES = {
    "signal_teaching_sine_8k": "matlab_signal_processing_workflow_reference",
    "signal_research_multitone_fft": "communications_toolbox_result_interpretation_reference",
    "signal_nonuniform_sensor_jitter": "matlab_signal_processing_workflow_reference",
    "signal_audio_comm_bpsk_burst": "gnuradio_stream_template_reference",
}

_SIGNAL_SAMPLE_REQUIRED_GATES = {
    "signal_teaching_sine_8k": (
        "functional_object_coverage",
        "workflow_closure",
        "metadata_roundtrip_stability",
    ),
    "signal_research_multitone_fft": (
        "functional_object_coverage",
        "workflow_closure",
        "metadata_roundtrip_stability",
    ),
    "signal_nonuniform_sensor_jitter": (
        "functional_object_coverage",
        "metadata_roundtrip_stability",
    ),
    "signal_audio_comm_bpsk_burst": (
        "functional_object_coverage",
        "workflow_closure",
        "metadata_roundtrip_stability",
        "frozen_baseline_metadata_throughput",
    ),
}

_SIGNAL_SAMPLE_READY_MESSAGES = {
    "signal_teaching_sine_8k": "discrete signal teaching sample is frozen for object semantics, spectrum cache preview and workflow rehearsal",
    "signal_research_multitone_fft": "FFT and spectrum analysis reproduction sample is frozen for research reuse and result interpretation review",
    "signal_nonuniform_sensor_jitter": "sampling boundary confirmation sample is frozen for nonuniform acquisition review and time axis archive regression",
    "signal_audio_comm_bpsk_burst": "audio communication regression baseline is frozen as the public regression sample pack for stream loading and algorithm configuration",
}


class SignalStage(str, Enum):
    FOUNDATION_FREEZE = "foundation_freeze"
    FIRST_USABLE = "first_usable_capability"
    CROSS_MODULE = "cross_module_coordination"
    PERFORMANCE_CLOSURE = "performance_closure"


class SignalCommitmentLevel(str, Enum):
    PUBLIC_MAINLINE = "public_mainline"
    INTERNAL_VALIDATION = "internal_validation"


class SignalGateDimension(str, Enum):
    FUNCTIONAL_COMPLETENESS = "functional_completeness"
    NUMERICAL_STABILITY = "numerical_stability"
    PERFORMANCE_CEILING = "performance_ceiling"


class SignalRelationshipType(str, Enum):
    DIRECT_WORKFLOW_SERVICE = "direct_workflow_service"
    REFERENCE_ONLY = "reference_only"
    SHARED_FOUNDATION_DEPENDENCY = "shared_foundation_dependency"


class SignalDeliveryCategory(str, Enum):
    FUNCTIONALITY = "functionality"
    PERFORMANCE = "performance"
    DIAGNOSTICS = "diagnostics"
    DOCUMENTATION = "documentation"
    TEMPLATES = "templates"
    PUBLIC_SAMPLES = "public_samples"


class SignalCapabilityDisposition(str, Enum):
    FROZEN_PUBLIC = "frozen_public"
    REVIEW_FOR_PUBLIC_MAINLINE = "review_for_public_mainline"
    VALIDATION_ONLY_REPLACE_OR_RETIRE = "validation_only_replace_or_retire"


class SignalUserRoleMode(str, Enum):
    CONTRACT_AUTHORING = "contract_authoring"
    WORKFLOW_ORIENTED = "workflow_oriented"


_SIGNAL_REQUIRED_DELIVERY_CATEGORY_FIELDS = (
    (SignalDeliveryCategory.FUNCTIONALITY, "functionality"),
    (SignalDeliveryCategory.PERFORMANCE, "performance"),
    (SignalDeliveryCategory.DIAGNOSTICS, "diagnostics"),
    (SignalDeliveryCategory.DOCUMENTATION, "documentation"),
    (SignalDeliveryCategory.TEMPLATES, "templates"),
    (SignalDeliveryCategory.PUBLIC_SAMPLES, "public_samples"),
)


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


def _ordered_unique_strings(values: Sequence[str]) -> Tuple[str, ...]:
    ordered: list[str] = []
    seen: set[str] = set()
    for value in values:
        text = str(value)
        if not text or text in seen:
            continue
        seen.add(text)
        ordered.append(text)
    return tuple(ordered)


def _workspace_record(kind: str, version_tag: str, payload: Any) -> Dict[str, Any]:
    return {
        "artifact_family": "signal",
        "artifact_kind": kind,
        "version_tag": version_tag,
        "payload": payload.to_dict(),
    }


def _workspace_record_with_payload(kind: str, version_tag: str, payload: Mapping[str, Any]) -> Dict[str, Any]:
    return {
        "artifact_family": "signal",
        "artifact_kind": kind,
        "version_tag": version_tag,
        "payload": _plain_value(dict(payload)),
    }


def _metadata_snapshot_bytes(value: Any) -> int:
    payload = json.dumps(_plain_value(value), sort_keys=True, separators=(",", ":"), ensure_ascii=False)
    return len(payload.encode("utf-8"))


def _project_root() -> Path:
    return hala_project_root(__file__)


def _asset_root() -> Path:
    return hala_resource_root(__file__, "hala-signal")


def _asset_path() -> Path:
    return _asset_root() / _SIGNAL_RESOURCE_FILES["foundation_freeze_asset"]


def signal_resource_root() -> Path:
    return _asset_root()


def _signal_resource_file_path(asset_id: str) -> str:
    return f"{_SIGNAL_RESOURCE_PREFIX}/{_SIGNAL_RESOURCE_FILES[asset_id].as_posix()}"


def _normalize_signal_asset_key(value: str | Path) -> str:
    return str(value).strip().replace("\\", "/").lower()


def _signal_resolve_existing_file_path(path: str | Path) -> Path:
    requested = Path(path).expanduser()
    candidates = [requested]
    if not requested.is_absolute():
        candidates.append(_project_root() / requested)
        candidates.append(signal_resource_root() / requested)
    for candidate in candidates:
        if candidate.exists():
            return candidate
    raise FileNotFoundError(f"signal stream file does not exist: {path!r}")


def _signal_decode_wav_pcm_frames(frame_bytes: bytes, *, sample_width: int) -> np.ndarray:
    if sample_width == 1:
        values = np.frombuffer(frame_bytes, dtype=np.uint8).astype(np.float64)
        return (values - 128.0) / 128.0

    if sample_width == 2:
        return np.frombuffer(frame_bytes, dtype="<i2").astype(np.float64) / 32768.0

    if sample_width == 3:
        raw = np.frombuffer(frame_bytes, dtype=np.uint8)
        if raw.size % 3 != 0:
            raise ValueError("24-bit wav payload size must be divisible by 3")
        triplets = raw.reshape(-1, 3)
        values = (
            triplets[:, 0].astype(np.int32)
            | (triplets[:, 1].astype(np.int32) << 8)
            | (triplets[:, 2].astype(np.int32) << 16)
        )
        sign_bit = 1 << 23
        values = (values ^ sign_bit) - sign_bit
        return values.astype(np.float64) / float(1 << 23)

    if sample_width == 4:
        return np.frombuffer(frame_bytes, dtype="<i4").astype(np.float64) / float(1 << 31)

    raise ValueError(f"unsupported wav sample width: {sample_width} bytes")


def _signal_object_from_wav_bytes(
    wav_bytes: bytes,
    *,
    signal_name: str,
    source_kind: str,
) -> "SignalObject":
    try:
        with wave.open(io.BytesIO(wav_bytes), "rb") as handle:
            frame_count = int(handle.getnframes())
            sample_width = int(handle.getsampwidth())
            num_channels = int(handle.getnchannels())
            sample_rate = float(handle.getframerate())
            frame_bytes = handle.readframes(frame_count)
    except wave.Error as exc:
        raise ValueError(f"unsupported wav stream: {exc}") from exc

    expected_value_count = frame_count * num_channels
    values = _signal_decode_wav_pcm_frames(frame_bytes, sample_width=sample_width)
    if values.size != expected_value_count:
        raise ValueError("wav payload size does not match the declared frame count and channel count")

    if num_channels == 1:
        samples: np.ndarray = np.asarray(values, dtype=np.float64)
        channel_layout = "mono"
    else:
        samples = np.asarray(values.reshape(frame_count, num_channels), dtype=np.float64)
        channel_layout = "interleaved"

    return signal_object(
        samples,
        signal_id=str(signal_name),
        name=str(signal_name),
        domain="time",
        source_kind=str(source_kind),
        sampling_spec=signal_sampling_spec_table(
            sample_rate=sample_rate,
            dtype="float64",
            num_channels=num_channels,
            channel_layout=channel_layout,
            bit_depth=sample_width * 8,
            endian="little",
        ),
        time_axis=signal_time_axis_archive(
            sample_count=frame_count,
            sample_rate=sample_rate,
        ),
        units=signal_unit_explanation_card(amplitude_unit="normalized"),
    )


@lru_cache(maxsize=1)
def _signal_sample_asset_case_lookup() -> Dict[str, str]:
    lookup: Dict[str, str] = {}
    project_root = _project_root()
    asset_root = _asset_root()
    for asset_id, case_id in _SIGNAL_SAMPLE_ASSET_ALIASES.items():
        relative_path = _SIGNAL_RESOURCE_FILES[asset_id]
        registered_path = _SIGNAL_SAMPLE_ASSET_PATHS[case_id]
        keys = (
            asset_id,
            case_id,
            relative_path.name,
            relative_path.as_posix(),
            f"{_SIGNAL_RESOURCE_PREFIX}/{relative_path.as_posix()}",
            registered_path,
            asset_root / relative_path,
            project_root / registered_path,
        )
        for key in keys:
            lookup[_normalize_signal_asset_key(key)] = case_id
    return lookup


@lru_cache(maxsize=1)
def _foundation_asset() -> Dict[str, Any]:
    with _asset_path().open("r", encoding="utf-8") as handle:
        return json.load(handle)


def _labels_for_units(
    amplitude_unit: str,
    time_unit: str,
    frequency_unit: str,
    amplitude_label: Optional[str],
    time_label: Optional[str],
    frequency_label: Optional[str],
) -> tuple[str, str, str]:
    amp = str(amplitude_label).strip() if amplitude_label is not None else amplitude_unit
    time_axis = str(time_label).strip() if time_label is not None else time_unit
    freq = str(frequency_label).strip() if frequency_label is not None else frequency_unit
    if amplitude_unit == "custom" and not amp:
        raise ValueError("amplitude_label must be provided when amplitude_unit is 'custom'")
    return amp, time_axis, freq


def _normalized_layout(layout: str) -> str:
    normalized = str(layout).strip().lower()
    if normalized not in {"mono", "interleaved", "planar"}:
        raise ValueError(f"unsupported signal channel layout: {layout}")
    return normalized


def _infer_default_sampling_layout(array: np.ndarray) -> tuple[str, int]:
    if array.ndim == 1:
        return "mono", 1
    if array.ndim != 2:
        raise ValueError("discrete signal representation only freezes rank-1 or rank-2 arrays")

    dim0 = int(array.shape[0])
    dim1 = int(array.shape[1])
    if dim0 == 1 or dim1 == 1:
        return "mono", 1

    if dim0 <= _SIGNAL_DEFAULT_CHANNEL_AXIS_LIMIT < dim1:
        return "planar", dim0
    if dim1 <= _SIGNAL_DEFAULT_CHANNEL_AXIS_LIMIT < dim0:
        return "interleaved", dim1

    raise ValueError(
        "rank-2 signal samples require an explicit sampling_spec to freeze channel_layout and num_channels"
    )


def _sample_count(array: np.ndarray, num_channels: int, channel_layout: str) -> int:
    layout = _normalized_layout(channel_layout)
    if array.ndim == 1:
        if num_channels != 1:
            raise ValueError("multi-channel signal data requires a rank-2 array")
        return int(array.shape[0])
    if array.ndim != 2:
        raise ValueError("discrete signal representation only freezes rank-1 or rank-2 arrays")

    if num_channels <= 0:
        raise ValueError("num_channels must be positive")

    if layout == "planar":
        if int(array.shape[0]) != num_channels:
            raise ValueError("planar signal data must have shape [num_channels, num_samples]")
        return int(array.shape[1])

    if layout == "interleaved":
        if int(array.shape[1]) != num_channels:
            raise ValueError("interleaved signal data must have shape [num_samples, num_channels]")
        return int(array.shape[0])

    if num_channels != 1:
        raise ValueError("mono layout requires num_channels == 1")
    if 1 in array.shape:
        return int(max(array.shape))
    raise ValueError("mono signal data must be rank-1 or have a singleton channel dimension")


def _coerce_samples(value: Any) -> np.ndarray:
    array = np.asarray(value)
    if array.ndim == 0:
        raise ValueError("signal samples must not be scalar")
    return np.asarray(array)


def _monotonic_preview(timestamps: Sequence[float]) -> Tuple[float, ...]:
    return tuple(float(value) for value in timestamps[: min(len(timestamps), 16)])


def _primary_signal_series(signal: "SignalObject") -> np.ndarray:
    array = np.asarray(signal.samples, dtype=np.float64)
    if array.ndim == 1:
        return array
    if signal.sampling_spec.channel_layout == "planar":
        return np.asarray(array[0], dtype=np.float64)
    return np.asarray(array[:, 0], dtype=np.float64)


def _spectral_reference_caches(signal: "SignalObject") -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    series = _primary_signal_series(signal)
    if series.size == 0:
        return (
            np.asarray([], dtype=np.float64),
            np.asarray([], dtype=np.float64),
            np.asarray([], dtype=np.float64).reshape(0, 0),
        )

    frequency_axis = np.fft.rfftfreq(series.size, d=1.0 / signal.sampling_spec.sample_rate)
    spectrum_cache = np.abs(np.fft.rfft(series))
    timefreq_cache = np.abs(spectrum_cache)[np.newaxis, :]
    return (
        np.asarray(frequency_axis, dtype=np.float64),
        np.asarray(spectrum_cache, dtype=np.float64),
        np.asarray(timefreq_cache, dtype=np.float64),
    )


def _relative_error(reference: np.ndarray, candidate: np.ndarray) -> float:
    ref = np.asarray(reference, dtype=np.float64).reshape(-1)
    cand = np.asarray(candidate, dtype=np.float64).reshape(-1)
    if ref.shape != cand.shape:
        raise ValueError("reference and candidate shapes must match")
    scale = float(np.max(np.abs(ref))) if ref.size else 0.0
    denom = max(scale, 1.0)
    if ref.size == 0:
        return 0.0
    return float(np.max(np.abs(ref - cand)) / denom)


def _workflow_contract_map() -> Dict[str, "SignalWorkflowContract"]:
    return {item.workflow_id: item for item in signal_workflow_contracts()}


def _acceptance_comparator_passed(comparator: str, measured_value: float, threshold: float) -> bool:
    if comparator == ">=":
        return measured_value >= threshold
    if comparator == "<=":
        return measured_value <= threshold
    raise ValueError(f"unsupported comparator: {comparator}")


def _reference_profiles() -> Tuple[str, ...]:
    profiles = {item.reference_profile for item in signal_template_assets()}
    profiles.add("matlab_signal_processing_workflow_reference")
    profiles.add("communications_toolbox_result_interpretation_reference")
    profiles.add("gnuradio_stream_template_reference")
    return tuple(sorted(profiles))


def _external_bridge_policy() -> Dict[str, Any]:
    return {
        str(key): _plain_value(value)
        for key, value in _foundation_asset().get("external_bridge_policy", {}).items()
    }


def _bridge_scope_items(policy: Mapping[str, Any]) -> Tuple[str, ...]:
    scope_text = str(policy.get("temporary_bridge_scope", "")).lower()
    scopes = []
    if "matlab" in scope_text:
        scopes.append("matlab_mat_bridge")
    if "json" in scope_text:
        scopes.append("json_validation_bridge")
    if "wav" in scope_text:
        scopes.append("wav_stream_bridge")
    if not scopes and scope_text:
        scopes.append(scope_text)
    return tuple(scopes)


def _signal_case_asset_path(case_id: str) -> str:
    return _SIGNAL_SAMPLE_ASSET_PATHS[case_id]


def _signal_case_reference_profile(case_id: str) -> str:
    return _SIGNAL_SAMPLE_REFERENCE_PROFILES[case_id]


def _signal_case_required_gates(case_id: str) -> Tuple[str, ...]:
    return _SIGNAL_SAMPLE_REQUIRED_GATES[case_id]


def _signal_case_ready_message(case_id: str) -> str:
    return _SIGNAL_SAMPLE_READY_MESSAGES[case_id]


@dataclass(frozen=True)
class SignalSamplingSpecTable:
    version_tag: str
    sample_rate: float
    bit_depth: int
    dtype: str
    num_channels: int
    channel_layout: str
    endian: str
    nyquist_freq: float
    sample_period: float
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_SIGNAL_OBJECT_SCHEMA_VERSION
    asset_path: str = "signal_link_result_object_pack/sampling_spec_table"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("sampling_spec_table", self.version_tag, self)


@dataclass(frozen=True)
class SignalTimeAxisArchive:
    version_tag: str
    start_time: float
    duration_seconds: float
    sample_count: int
    timebase: str
    timestamp_precision: float
    nonuniform: bool
    axis_preview: Tuple[float, ...]
    timestamps: Tuple[float, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_SIGNAL_OBJECT_SCHEMA_VERSION
    asset_path: str = "signal_link_result_object_pack/time_axis_archive"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("time_axis_archive", self.version_tag, self)


@dataclass(frozen=True)
class SignalUnitExplanationCard:
    version_tag: str
    amplitude_unit: str
    time_unit: str
    frequency_unit: str
    amplitude_scale: float
    amplitude_offset: float
    time_scale: float
    frequency_scale: float
    amplitude_label: str
    time_label: str
    frequency_label: str
    interpretation: str
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_SIGNAL_OBJECT_SCHEMA_VERSION
    asset_path: str = "signal_link_result_object_pack/unit_explanation_card"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("unit_explanation_card", self.version_tag, self)


@dataclass(frozen=True)
class SignalObject:
    version_tag: str
    signal_id: str
    name: str
    domain: str
    source_kind: str
    samples: np.ndarray
    shape: Tuple[int, ...]
    descriptor: DenseDescriptor
    sampling_spec: SignalSamplingSpecTable
    time_axis: SignalTimeAxisArchive
    units: SignalUnitExplanationCard
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_SIGNAL_OBJECT_SCHEMA_VERSION
    asset_path: str = HALA_SIGNAL_RESULT_OBJECT_PACK_ROUTE

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("signal_object", self.version_tag, self)


@dataclass(frozen=True)
class SignalResultObjectPack:
    version_tag: str
    signal: SignalObject
    workspace_targets: Tuple[str, ...]
    workflow_bindings: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    asset_path: str = HALA_SIGNAL_RESULT_OBJECT_PACK_ROUTE

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("signal_result_object_pack", self.version_tag, self)


@dataclass(frozen=True)
class SignalSpectrumCachePack:
    version_tag: str
    signal_id: str
    sample_rate: float
    frequency_axis: Optional[np.ndarray]
    spectrum_cache: Optional[np.ndarray]
    timefreq_cache: Optional[np.ndarray]
    workspace_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    asset_path: str = HALA_SIGNAL_SPECTRUM_CACHE_PACK_ROUTE

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("signal_spectrum_cache_pack", self.version_tag, self)


@dataclass(frozen=True)
class SignalAcceptanceCase:
    case_id: str
    stage: str
    scenario: str
    sample_rate: float
    samples: Tuple[float, ...]
    domain: str
    channel_layout: str
    num_channels: int
    amplitude_unit: str
    timebase: str
    expected_tags: Tuple[str, ...]
    thresholds: Mapping[str, float]
    workflow_lanes: Tuple[str, ...]
    public: bool
    timestamps: Tuple[float, ...] = ()

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("acceptance_case", HALA_SIGNAL_OBJECT_VERSION_TAG, self)

    def sample_array(self) -> np.ndarray:
        return np.asarray(self.samples, dtype=np.float64)

    def to_signal_object(self) -> SignalObject:
        return _signal_object_from_acceptance_case(self, source_kind="acceptance_case")


def _signal_object_from_acceptance_case(
    case: SignalAcceptanceCase,
    *,
    source_kind: str,
) -> SignalObject:
    return signal_object(
        case.sample_array(),
        signal_id=case.case_id,
        name=case.case_id,
        domain=case.domain,
        source_kind=source_kind,
        sampling_spec=signal_sampling_spec_table(
            sample_rate=case.sample_rate,
            dtype="float64",
            num_channels=case.num_channels,
            channel_layout=case.channel_layout,
        ),
        time_axis=signal_time_axis_archive(
            sample_count=len(case.samples),
            sample_rate=case.sample_rate,
            timebase=case.timebase,
            timestamps=case.timestamps or None,
        ),
        units=signal_unit_explanation_card(amplitude_unit=case.amplitude_unit),
    )


@dataclass(frozen=True)
class SignalFormalObject:
    object_id: str
    display_name: str
    asset_path: str
    commitment: SignalCommitmentLevel
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    schema_version: int = HALA_SIGNAL_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_SIGNAL_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalWorkflowContract:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    commitment: SignalCommitmentLevel
    reference_profile: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalAcceptanceGate:
    gate_id: str
    dimension: SignalGateDimension
    metric_id: str
    comparator: str
    threshold: float
    unit: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalTemplateAsset:
    template_id: str
    scenario: str
    workflow_id: str
    asset_path: str
    commitment: SignalCommitmentLevel
    reference_profile: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalSampleAssetRoute:
    asset_id: str
    case_id: str
    asset_path: str
    commitment: SignalCommitmentLevel
    workflow_lanes: Tuple[str, ...]
    reference_profile: str
    required_gates: Tuple[str, ...]
    ready_message: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalSharedFoundationAlignment:
    alignment_key: str
    alignment_value: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalCapabilityCommitment:
    capability_id: str
    display_name: str
    commitment: SignalCommitmentLevel
    current_stage: SignalStage
    mainline_decision_stage: SignalStage
    disposition: SignalCapabilityDisposition
    served_workflows: Tuple[str, ...]
    evidence_assets: Tuple[str, ...]
    integration_targets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalRelationshipContract:
    relationship_id: str
    counterpart_id: str
    relationship_type: SignalRelationshipType
    summary: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalDeliveryChecklistItem:
    delivery_id: str
    category: SignalDeliveryCategory
    commitment: SignalCommitmentLevel
    asset_paths: Tuple[str, ...]
    acceptance_gates: Tuple[str, ...]
    ready: bool
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalUserRoleProfile:
    role_id: str
    display_name: str
    working_mode: SignalUserRoleMode
    served_workflows: Tuple[str, ...]
    required_capabilities: Tuple[str, ...]
    evidence_assets: Tuple[str, ...]
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalAcceptanceThresholdProfile:
    required_formal_objects: int
    required_workflows: int
    required_asset_routes: int
    roundtrip_relative_error: float
    time_axis_duration_error_seconds: float
    unit_scale_error: float
    serialization_throughput_mb_s: float
    metadata_build_ns: float
    max_serialized_metadata_bytes: float
    hardware_evaluation_lanes: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalDeliveryCoverage:
    functionality: Tuple[str, ...]
    performance: Tuple[str, ...]
    diagnostics: Tuple[str, ...]
    documentation: Tuple[str, ...]
    templates: Tuple[str, ...]
    public_samples: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalFoundationIntegrityReport:
    report_id: str
    passes: bool
    issues: Tuple[DiagnosticRecord, ...]
    checked_workflows: Tuple[str, ...]
    checked_native_contract_exports: Tuple[str, ...]
    checked_native_parity_sections: Tuple[str, ...]
    checked_native_asset_route_keys: Tuple[str, ...]
    checked_native_wire_version: int
    checked_native_source_contract_files: Tuple[str, ...]
    checked_native_source_snapshot_sections: Tuple[str, ...]
    native_source_mismatched_sections: Tuple[str, ...]
    checked_shared_foundation_alignment_keys: Tuple[str, ...]
    checked_relationship_ids: Tuple[str, ...]
    checked_reference_profiles: Tuple[str, ...]
    checked_delivery_categories: Tuple[str, ...]
    checked_external_bridge_scope: Tuple[str, ...]
    checked_external_bridge_exit_conditions: Tuple[str, ...]
    checked_template_count: int
    required_formal_object_ids: Tuple[str, ...]
    required_asset_routes: Tuple[str, ...]
    public_sample_case_ids: Tuple[str, ...]
    delivery_count: int
    stage_deliverable_count: int
    reference_profile_count: int
    integration_target_count: int
    version_tag: str = HALA_SIGNAL_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalFirstUsableReadinessReport:
    report_id: str
    current_stage: SignalStage
    target_stage: SignalStage
    target_stage_focus: str
    status: str
    foundation_integrity_passes: bool
    acceptance_all_passed: bool
    public_capability_count: int
    internal_validation_capability_count: int
    deliverable_count: int
    integration_target_count: int
    reference_profile_count: int
    hardware_evaluation_lane_count: int
    native_promotion_evidence: SignalNativeRoundtripReport
    pending_promotion_capability_ids: Tuple[str, ...]
    blocking_bridge_ids: Tuple[str, ...]
    missing_delivery_categories: Tuple[str, ...]
    blocking_reasons: Tuple[str, ...]
    version_tag: str = HALA_SIGNAL_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalWorkflowBundle:
    workflow_id: str
    display_name: str
    signal: SignalObject
    result_object_pack: SignalResultObjectPack
    spectrum_cache_pack: Optional[SignalSpectrumCachePack]
    integration_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = HALA_SIGNAL_OBJECT_VERSION_TAG
    asset_path: str = "signal_link_result_object_pack/workflow_bundle"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("signal_workflow_bundle", self.version_tag, self)


@dataclass(frozen=True)
class SignalGateEvaluation:
    gate: SignalAcceptanceGate
    measured_value: float
    passed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalThresholdEvaluation:
    metric_id: str
    threshold: float
    measured_value: Optional[float]
    passed: bool
    comparator: str = "<="
    gate_id: str = ""
    unit: str = ""

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalAcceptanceCaseReport:
    case: SignalAcceptanceCase
    signal: SignalObject
    workflow_bundles: Tuple[SignalWorkflowBundle, ...]
    metrics: Mapping[str, float]
    diagnostics: Tuple[DiagnosticRecord, ...]
    passed: bool
    threshold_evaluations: Tuple[SignalThresholdEvaluation, ...] = ()
    version_tag: str = HALA_SIGNAL_OBJECT_VERSION_TAG
    asset_path: str = "audio_communication_regression_pack/acceptance_case_report"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        payload = self.to_dict()
        metrics = dict(payload.get("metrics", {}))
        metrics.pop("metadata_build_ns", None)
        payload["metrics"] = metrics
        return _workspace_record_with_payload("signal_acceptance_case_report", self.version_tag, payload)

    @property
    def evaluations(self) -> Tuple[SignalThresholdEvaluation, ...]:
        return self.threshold_evaluations

    @property
    def gate_evaluations(self) -> Tuple[SignalThresholdEvaluation, ...]:
        return self.threshold_evaluations


@dataclass(frozen=True)
class SignalAcceptanceReport:
    report_id: str
    case_reports: Tuple[SignalAcceptanceCaseReport, ...]
    evaluations: Tuple[SignalGateEvaluation, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    passed: bool
    version_tag: str = HALA_SIGNAL_OBJECT_VERSION_TAG
    asset_path: str = HALA_SIGNAL_ACCEPTANCE_REPORT_ROUTE

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("signal_acceptance_report", self.version_tag, self)

    @property
    def gate_evaluations(self) -> Tuple[SignalGateEvaluation, ...]:
        return self.evaluations


@dataclass(frozen=True)
class SignalSerializationPerformanceProfile:
    profile_id: str
    scenario: str
    workflow_id: str
    case_ids: Tuple[str, ...]
    average_serialized_metadata_bytes: float
    max_serialized_metadata_bytes: float
    byte_budget: float
    serialized_metadata_baseline_ratio: float
    hardware_evaluation_lanes: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = HALA_SIGNAL_OBJECT_VERSION_TAG
    asset_path: str = HALA_SIGNAL_PERFORMANCE_PROFILE_ROUTE

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("signal_serialization_performance_profile", self.version_tag, self)


@dataclass(frozen=True)
class SignalNativeRoundtripCaseReport:
    case_id: str
    asset_path: str
    public: bool
    sample_rate: float
    sample_count: int
    num_channels: int
    serialized_bytes: int
    roundtrip_relative_error: float
    metadata_stable: bool
    passed: bool
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = HALA_SIGNAL_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalNativeRoundtripReport:
    report_id: str
    case_reports: Tuple[SignalNativeRoundtripCaseReport, ...]
    max_roundtrip_relative_error: float
    max_serialized_bytes: int
    passed: bool
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = HALA_SIGNAL_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalNativeFoundationParityReport:
    report_id: str
    compared_sections: Tuple[str, ...]
    mismatched_sections: Tuple[str, ...]
    shipped_snapshot: Mapping[str, Any]
    native_snapshot: Mapping[str, Any]
    passed: bool
    diagnostics: Tuple[DiagnosticRecord, ...]
    bridge_ready: bool = True
    missing_contract_exports: Tuple[str, ...] = ()
    source_defined_missing_contract_exports: Tuple[str, ...] = ()
    source_contract_files: Tuple[str, ...] = ()
    rebuild_recommended: bool = False
    library_path: Optional[str] = None
    version_tag: str = HALA_SIGNAL_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalNativeContractSurface:
    contract_id: str
    required_exports: Tuple[str, ...]
    parity_sections: Tuple[str, ...]
    source_contract_files: Tuple[str, ...]
    rebuild_required_when_missing: bool
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = HALA_SIGNAL_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalNativeAssetRouteSurface:
    surface_id: str
    wire_version: int
    result_object_pack_route: str
    spectrum_cache_pack_route: str
    audio_regression_pack_route: str
    acceptance_report_route: str
    performance_profile_route: str
    foundation_manifest_route: str
    workspace_entry_route: str
    task_scheduler_route: str
    project_space_route: str
    formal_object_routes: Mapping[str, str]
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = HALA_SIGNAL_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalNativePromotionHelperSurface:
    surface_id: str
    loader_entrypoint_ids: Tuple[str, ...]
    asset_helper_ids: Tuple[str, ...]
    stream_file_helper_ids: Tuple[str, ...]
    wav_file_helper_ids: Tuple[str, ...]
    wav_memory_helper_ids: Tuple[str, ...]
    formal_object_ids: Tuple[str, ...]
    workflow_ids: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = HALA_SIGNAL_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalExternalBridgePlan:
    bridge_id: str
    active_bridge: str
    scope: Tuple[str, ...]
    blocks_first_usable: bool
    replacement_stage: SignalStage
    replacement_plan: str
    exit_conditions: Tuple[str, ...]
    commitment: SignalCommitmentLevel
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = HALA_SIGNAL_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("signal_external_bridge_plan", self.version_tag, self)


@dataclass(frozen=True)
class SignalStageDeliverable:
    deliverable_id: str
    category: SignalDeliveryCategory
    asset_path: str
    stage: SignalStage
    commitment: SignalCommitmentLevel
    audience: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SignalFoundationPacket:
    packet: str
    stage: SignalStage
    surface_packet: PythonSurfaceBackendPacket
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    formal_objects: Tuple[SignalFormalObject, ...]
    workflows: Tuple[SignalWorkflowContract, ...]
    acceptance_gates: Tuple[SignalAcceptanceGate, ...]
    acceptance_cases: Tuple[SignalAcceptanceCase, ...]
    template_assets: Tuple[SignalTemplateAsset, ...]
    stage_deliverables: Tuple[SignalStageDeliverable, ...]
    capability_commitments: Tuple[SignalCapabilityCommitment, ...]
    relationship_contracts: Tuple[SignalRelationshipContract, ...]
    delivery_checklist: Tuple[SignalDeliveryChecklistItem, ...]
    user_role_profiles: Tuple[SignalUserRoleProfile, ...]
    acceptance_thresholds: Mapping[str, Any]
    asset_paths: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    reference_profiles: Tuple[str, ...]
    shared_foundation_alignment: Mapping[str, str]
    hardware_evaluation_lanes: Tuple[str, ...]
    external_bridge_plan: SignalExternalBridgePlan
    external_bridge_policy: Mapping[str, Any]
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = HALA_SIGNAL_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("foundation_freeze", self.version_tag, self)


@dataclass(frozen=True)
class SignalWorkspaceEntry:
    entry_id: str
    stage: SignalStage
    foundation_packet: SignalFoundationPacket
    acceptance_report: SignalAcceptanceReport
    public_sample_reports: Tuple[SignalAcceptanceCaseReport, ...]
    performance_profile: SignalSerializationPerformanceProfile
    native_contract_surface: SignalNativeContractSurface
    native_asset_route_surface: SignalNativeAssetRouteSurface
    integration_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = HALA_SIGNAL_OBJECT_VERSION_TAG
    asset_path: str = HALA_SIGNAL_WORKSPACE_ENTRY_ROUTE

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("workspace_entry", self.version_tag, self)


@dataclass(frozen=True)
class SignalIntegrationRecord:
    target_id: str
    route: str
    signal_id: str
    artifact_kind: str
    payload: Mapping[str, Any]
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = HALA_SIGNAL_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


def _signal_integration_record_batch(
    route: SignalSampleAssetRoute,
    *,
    include_result_object_pack: bool,
    source_kind: str,
    workflow_ids: Optional[Sequence[str]],
) -> Dict[str, Any]:
    return {
        "asset_id": route.asset_id,
        "case_id": route.case_id,
        "asset_path": route.asset_path,
        "records": [
            _plain_value(record)
            for record in signal_integration_records_for_asset(
                route.asset_id,
                include_result_object_pack=include_result_object_pack,
                source_kind=source_kind,
                workflow_ids=workflow_ids,
            )
        ],
    }


def signal_sampling_spec_table(
    *,
    sample_rate: float,
    dtype: str = "float64",
    num_channels: int = 1,
    channel_layout: str = "mono",
    bit_depth: int = 0,
    endian: str = "native",
) -> SignalSamplingSpecTable:
    sample_rate = float(sample_rate)
    bit_depth = int(bit_depth)
    num_channels = int(num_channels)
    channel_layout = _normalized_layout(channel_layout)
    endian = str(endian).strip().lower()
    dtype = str(dtype).strip()

    if not np.isfinite(sample_rate) or sample_rate <= 0.0:
        raise ValueError("sample_rate must be positive")
    if bit_depth < 0:
        raise ValueError("bit_depth must be non-negative")
    if num_channels < 1:
        raise ValueError("num_channels must be positive")
    if endian not in {"little", "big", "native"}:
        raise ValueError("endian must be 'little', 'big', or 'native'")
    if channel_layout == "mono" and num_channels != 1:
        raise ValueError("mono layout requires num_channels == 1")
    if not dtype:
        raise ValueError("dtype must be a non-empty string")

    diagnostics = (
        DiagnosticRecord(
            code="HALA_SIGNAL_SAMPLING_SPEC_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="sampling specification table is aligned with the shared runtime contract",
            context={
                "sample_rate": sample_rate,
                "num_channels": num_channels,
                "channel_layout": channel_layout,
            },
        ),
    )
    return SignalSamplingSpecTable(
        version_tag=HALA_SIGNAL_OBJECT_VERSION_TAG,
        sample_rate=sample_rate,
        bit_depth=bit_depth,
        dtype=dtype,
        num_channels=num_channels,
        channel_layout=channel_layout,
        endian=endian,
        nyquist_freq=sample_rate * 0.5,
        sample_period=1.0 / sample_rate,
        diagnostics=diagnostics,
    )


def signal_time_axis_archive(
    *,
    sample_count: int,
    sample_rate: float,
    start_time: float = 0.0,
    duration_seconds: Optional[float] = None,
    timebase: str = "relative",
    timestamp_precision: float = 1e-9,
    timestamps: Optional[Sequence[float]] = None,
) -> SignalTimeAxisArchive:
    sample_count = int(sample_count)
    sample_rate = float(sample_rate)
    start_time = float(start_time)
    timestamp_precision = float(timestamp_precision)
    timebase = str(timebase).strip().lower()

    if sample_count < 0:
        raise ValueError("sample_count must be non-negative")
    if not np.isfinite(sample_rate) or sample_rate <= 0.0:
        raise ValueError("sample_rate must be positive")
    if not np.isfinite(start_time):
        raise ValueError("start_time must be finite")
    if timebase not in {"relative", "absolute", "custom"}:
        raise ValueError("timebase must be 'relative', 'absolute', or 'custom'")
    if not np.isfinite(timestamp_precision) or timestamp_precision <= 0.0:
        raise ValueError("timestamp_precision must be positive")

    if timestamps is None:
        duration = float(sample_count) / sample_rate if duration_seconds is None else float(duration_seconds)
        if not np.isfinite(duration) or duration < 0.0:
            raise ValueError("duration_seconds must be finite and non-negative")
        diagnostics = (
            DiagnosticRecord(
                code="HALA_SIGNAL_UNIFORM_TIME_AXIS",
                severity=DiagnosticSeverity.INFO,
                message="time axis archive uses uniform sampling semantics",
                context={"sample_count": sample_count, "sample_rate": sample_rate},
            ),
        )
        return SignalTimeAxisArchive(
            version_tag=HALA_SIGNAL_OBJECT_VERSION_TAG,
            start_time=start_time,
            duration_seconds=duration,
            sample_count=sample_count,
            timebase=timebase,
            timestamp_precision=timestamp_precision,
            nonuniform=False,
            axis_preview=(),
            timestamps=(),
            diagnostics=diagnostics,
        )

    axis = np.asarray(timestamps, dtype=np.float64)
    if axis.ndim != 1:
        raise ValueError("timestamps must be one-dimensional")
    if len(axis) != sample_count:
        raise ValueError("timestamps length must equal sample_count")
    if axis.size > 0 and not np.all(np.isfinite(axis)):
        raise ValueError("timestamps must be finite")
    if len(axis) > 1 and np.any(np.diff(axis) <= 0.0):
        raise ValueError("timestamps must be strictly increasing")

    duration = float(axis[-1]) if duration_seconds is None and len(axis) > 0 else float(duration_seconds or 0.0)
    if not np.isfinite(duration) or duration < 0.0:
        raise ValueError("duration_seconds must be finite and non-negative")
    if len(axis) > 0 and duration + timestamp_precision < float(axis[-1]):
        raise ValueError("duration_seconds must cover the final timestamp")
    diagnostics = (
        DiagnosticRecord(
            code="HALA_SIGNAL_NONUNIFORM_TIME_AXIS",
            severity=DiagnosticSeverity.INFO,
            message="time axis archive freezes a nonuniform sampling boundary",
            context={"sample_count": sample_count, "preview": _monotonic_preview(axis)},
        ),
    )
    return SignalTimeAxisArchive(
        version_tag=HALA_SIGNAL_OBJECT_VERSION_TAG,
        start_time=start_time,
        duration_seconds=duration,
        sample_count=sample_count,
        timebase=timebase,
        timestamp_precision=timestamp_precision,
        nonuniform=True,
        axis_preview=_monotonic_preview(axis),
        timestamps=tuple(float(value) for value in axis),
        diagnostics=diagnostics,
    )


def signal_unit_explanation_card(
    *,
    amplitude_unit: str = "normalized",
    time_unit: str = "second",
    frequency_unit: str = "hz",
    amplitude_label: Optional[str] = None,
    time_label: Optional[str] = None,
    frequency_label: Optional[str] = None,
    amplitude_scale: float = 1.0,
    amplitude_offset: float = 0.0,
    time_scale: float = 1.0,
    frequency_scale: float = 1.0,
    interpretation: str = "Discrete signal amplitude, time and frequency annotations share the runtime-wide diagnostic and unit semantics.",
) -> SignalUnitExplanationCard:
    amplitude_unit = str(amplitude_unit).strip().lower()
    time_unit = str(time_unit).strip().lower()
    frequency_unit = str(frequency_unit).strip().lower()
    amplitude_scale = float(amplitude_scale)
    amplitude_offset = float(amplitude_offset)
    time_scale = float(time_scale)
    frequency_scale = float(frequency_scale)

    if amplitude_unit not in _SIGNAL_AMP_UNITS:
        raise ValueError(f"unsupported amplitude_unit: {amplitude_unit}")
    if time_unit not in _SIGNAL_TIME_UNITS:
        raise ValueError(f"unsupported time_unit: {time_unit}")
    if frequency_unit not in _SIGNAL_FREQUENCY_UNITS:
        raise ValueError(f"unsupported frequency_unit: {frequency_unit}")
    if amplitude_scale <= 0.0 or time_scale <= 0.0 or frequency_scale <= 0.0:
        raise ValueError("unit scales must be positive")

    amp_label, time_axis_label, freq_label = _labels_for_units(
        amplitude_unit,
        time_unit,
        frequency_unit,
        amplitude_label,
        time_label,
        frequency_label,
    )
    diagnostics = (
        DiagnosticRecord(
            code="HALA_SIGNAL_UNIT_CARD_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="unit explanation card is aligned with shared diagnostic tags",
            context={
                "amplitude_unit": amplitude_unit,
                "time_unit": time_unit,
                "frequency_unit": frequency_unit,
            },
        ),
    )
    return SignalUnitExplanationCard(
        version_tag=HALA_SIGNAL_OBJECT_VERSION_TAG,
        amplitude_unit=amplitude_unit,
        time_unit=time_unit,
        frequency_unit=frequency_unit,
        amplitude_scale=amplitude_scale,
        amplitude_offset=amplitude_offset,
        time_scale=time_scale,
        frequency_scale=frequency_scale,
        amplitude_label=amp_label,
        time_label=time_axis_label,
        frequency_label=freq_label,
        interpretation=str(interpretation),
        diagnostics=diagnostics,
    )


def signal_object(
    samples: Any,
    *,
    signal_id: str = "signal_object",
    name: str = "signal_object",
    domain: str = "time",
    source_kind: str = "python",
    sampling_spec: Optional[SignalSamplingSpecTable] = None,
    time_axis: Optional[SignalTimeAxisArchive] = None,
    units: Optional[SignalUnitExplanationCard] = None,
) -> SignalObject:
    array = _coerce_samples(samples)
    domain = str(domain).strip().lower()
    source_kind = str(source_kind)

    if domain not in _SIGNAL_DOMAINS:
        raise ValueError(f"unsupported signal domain: {domain}")

    if sampling_spec is None:
        inferred_layout, inferred_channels = _infer_default_sampling_layout(array)
        sampling_spec = signal_sampling_spec_table(
            sample_rate=1.0,
            dtype=str(array.dtype),
            num_channels=inferred_channels,
            channel_layout=inferred_layout,
        )

    sample_count = _sample_count(array, sampling_spec.num_channels, sampling_spec.channel_layout)
    if time_axis is None:
        time_axis = signal_time_axis_archive(
            sample_count=sample_count,
            sample_rate=sampling_spec.sample_rate,
        )
    if units is None:
        units = signal_unit_explanation_card()
    if time_axis.sample_count != sample_count:
        raise ValueError("time axis sample_count does not match the signal samples")
    if sampling_spec.dtype != str(array.dtype):
        raise ValueError("sampling_spec.dtype must match the signal samples dtype")

    descriptor = describe_dense(array, name=name)
    diagnostics = list(
        merge_diagnostics(
            dense_array_diagnostics(array, name=f"{name}_samples"),
            sampling_spec.diagnostics,
            time_axis.diagnostics,
            units.diagnostics,
        )
    )
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_SIGNAL_OBJECT_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="signal object freezes the four formal representation objects as a single carrier",
            context={
                "signal_id": signal_id,
                "domain": domain,
                "sample_count": sample_count,
            },
        )
    )
    return SignalObject(
        version_tag=HALA_SIGNAL_OBJECT_VERSION_TAG,
        signal_id=str(signal_id),
        name=str(name),
        domain=domain,
        source_kind=source_kind,
        samples=np.asarray(array),
        shape=tuple(int(dim) for dim in array.shape),
        descriptor=descriptor,
        sampling_spec=sampling_spec,
        time_axis=time_axis,
        units=units,
        diagnostics=tuple(diagnostics),
    )


def signal_result_object_pack(signal: SignalObject) -> SignalResultObjectPack:
    asset = _foundation_asset()
    workspace_targets = tuple(str(item) for item in asset.get("integration_targets", ()))
    workflow_bindings = tuple(str(item["workflow_id"]) for item in asset.get("workflows_served", ()))
    diagnostics = merge_diagnostics(
        signal.diagnostics,
        (
            DiagnosticRecord(
                code="HALA_SIGNAL_RESULT_PACK_READY",
                severity=DiagnosticSeverity.INFO,
                message="signal result object pack is ready for workspace, scheduler, and project integration",
                context={"workspace_targets": list(workspace_targets)},
            ),
        ),
    )
    return SignalResultObjectPack(
        version_tag=HALA_SIGNAL_OBJECT_VERSION_TAG,
        signal=signal,
        workspace_targets=workspace_targets,
        workflow_bindings=workflow_bindings,
        diagnostics=diagnostics,
    )


def signal_workspace_records(
    signal: SignalObject,
    *,
    include_result_object_pack: bool = True,
) -> Tuple[Dict[str, Any], ...]:
    """Freeze one signal into the canonical workspace-record batch used by the desktop shell."""
    formal_payloads = {
        "signal_object": signal,
        "sampling_spec_table": signal.sampling_spec,
        "time_axis_archive": signal.time_axis,
        "unit_explanation_card": signal.units,
    }
    records = [
        formal_payloads[item.object_id].to_workspace_record()
        for item in signal_formal_objects()
    ]
    if include_result_object_pack:
        records.append(signal_result_object_pack(signal).to_workspace_record())
    return tuple(records)


def signal_workspace_records_for_asset(
    asset_id_or_path: str | Path,
    *,
    include_result_object_pack: bool = True,
    source_kind: str = "stream_loader",
) -> Tuple[Dict[str, Any], ...]:
    """Build the canonical workspace-record batch directly from a frozen sample asset alias or path."""
    signal = signal_load_acceptance_asset(asset_id_or_path, source_kind=str(source_kind))
    return signal_workspace_records(
        signal,
        include_result_object_pack=bool(include_result_object_pack),
    )


def signal_public_sample_workspace_record_batches(
    *,
    source_kind: str = "stream_loader",
) -> Tuple[Dict[str, Any], ...]:
    """Build the canonical workspace-record batches for the frozen public sample inventory."""
    return tuple(
        {
            "asset_id": route.asset_id,
            "case_id": route.case_id,
            "asset_path": route.asset_path,
            "records": list(
                signal_workspace_records_for_asset(
                    route.asset_id,
                    source_kind=source_kind,
                )
            ),
        }
        for route in signal_sample_asset_registry(public_only=True)
    )


def _signal_integration_route(target_id: str) -> str:
    return _SIGNAL_INTEGRATION_TARGET_ROUTES.get(
        target_id,
        f"{target_id}/discrete_signal_representation",
    )


def _signal_integration_sample_asset_path(signal_id: str) -> Optional[str]:
    return _SIGNAL_SAMPLE_ASSET_PATHS.get(signal_id)


def signal_integration_records(
    signal: SignalObject,
    *,
    include_result_object_pack: bool = True,
    workflow_ids: Optional[Sequence[str]] = None,
) -> Tuple[SignalIntegrationRecord, ...]:
    """Project one frozen signal into the canonical desktop, scheduler and project handoff records."""
    result_pack = signal_result_object_pack(signal)
    formal_object_routes = signal_formal_object_routes()
    selected_workflow_ids = _ordered_unique_strings(
        workflow_ids or result_pack.workflow_bindings
    )
    sample_asset_path = _signal_integration_sample_asset_path(signal.signal_id)
    workspace_records = signal_workspace_records(
        signal,
        include_result_object_pack=bool(include_result_object_pack),
    )
    signal_summary = {
        "signal_id": signal.signal_id,
        "name": signal.name,
        "domain": signal.domain,
        "source_kind": signal.source_kind,
        "sample_rate": signal.sampling_spec.sample_rate,
        "sample_count": int(signal.time_axis.sample_count),
        "sample_shape": list(signal.shape),
        "num_channels": signal.sampling_spec.num_channels,
        "channel_layout": signal.sampling_spec.channel_layout,
        "sample_asset_path": sample_asset_path,
    }
    records = []
    for target_id in result_pack.workspace_targets:
        route = _signal_integration_route(target_id)
        if target_id == "desktop_shell.workspace":
            artifact_kind = "workspace_entry"
            payload = {
                "workspace_entry_route": HALA_SIGNAL_WORKSPACE_ENTRY_ROUTE,
                "workspace_records": list(workspace_records),
                "integration_targets": list(result_pack.workspace_targets),
                "signal_summary": dict(signal_summary),
            }
            diagnostics = (
                DiagnosticRecord(
                    code="HALA_SIGNAL_WORKSPACE_DISPATCH_READY",
                    severity=DiagnosticSeverity.INFO,
                    message="signal workspace batch is ready for the discrete signal desktop-shell entry",
                    context={
                        "signal_id": signal.signal_id,
                        "workspace_record_count": len(workspace_records),
                    },
                ),
            )
        elif target_id == "task_scheduler":
            artifact_kind = "workflow_dispatch"
            payload = {
                "workflow_ids": list(selected_workflow_ids),
                "formal_object_routes": dict(formal_object_routes),
                "result_object_pack_route": (
                    result_pack.asset_path if include_result_object_pack else None
                ),
                "acceptance_report_route": HALA_SIGNAL_ACCEPTANCE_REPORT_ROUTE,
                "signal_summary": dict(signal_summary),
            }
            diagnostics = (
                DiagnosticRecord(
                    code="HALA_SIGNAL_TASK_SCHEDULER_READY",
                    severity=DiagnosticSeverity.INFO,
                    message="signal workflow dispatch is ready for the task scheduler integration lane",
                    context={
                        "signal_id": signal.signal_id,
                        "workflow_ids": list(selected_workflow_ids),
                    },
                ),
            )
        elif target_id == "project_space":
            artifact_kind = "artifact_entry"
            payload = {
                "formal_object_routes": dict(formal_object_routes),
                "result_object_pack_route": (
                    result_pack.asset_path if include_result_object_pack else None
                ),
                "workspace_entry_route": HALA_SIGNAL_WORKSPACE_ENTRY_ROUTE,
                "foundation_manifest_route": HALA_SIGNAL_FOUNDATION_MANIFEST_ROUTE,
                "performance_profile_route": HALA_SIGNAL_PERFORMANCE_PROFILE_ROUTE,
                "signal_summary": dict(signal_summary),
            }
            diagnostics = (
                DiagnosticRecord(
                    code="HALA_SIGNAL_PROJECT_SPACE_READY",
                    severity=DiagnosticSeverity.INFO,
                    message="signal artifact entry is ready for project-space archival and reopen flows",
                    context={
                        "signal_id": signal.signal_id,
                        "sample_asset_path": sample_asset_path,
                    },
                ),
            )
        else:
            artifact_kind = "integration_record"
            payload = {"signal_summary": dict(signal_summary)}
            diagnostics = ()

        records.append(
            SignalIntegrationRecord(
                target_id=target_id,
                route=route,
                signal_id=signal.signal_id,
                artifact_kind=artifact_kind,
                payload=payload,
                diagnostics=diagnostics,
            )
        )
    return tuple(records)


def signal_integration_records_for_asset(
    asset_id_or_path: str | Path,
    *,
    include_result_object_pack: bool = True,
    source_kind: str = "stream_loader",
    workflow_ids: Optional[Sequence[str]] = None,
) -> Tuple[SignalIntegrationRecord, ...]:
    """Project a frozen sample asset into the canonical whole-machine handoff records."""
    signal = signal_load_acceptance_asset(asset_id_or_path, source_kind=str(source_kind))
    return signal_integration_records(
        signal,
        include_result_object_pack=bool(include_result_object_pack),
        workflow_ids=workflow_ids,
    )


def signal_public_sample_integration_record_batches(
    *,
    include_result_object_pack: bool = True,
    source_kind: str = "stream_loader",
    workflow_ids: Optional[Sequence[str]] = None,
) -> Tuple[Dict[str, Any], ...]:
    """Build canonical whole-machine handoff batches for every frozen public sample."""
    return tuple(
        _signal_integration_record_batch(
            route,
            include_result_object_pack=bool(include_result_object_pack),
            source_kind=str(source_kind),
            workflow_ids=workflow_ids,
        )
        for route in signal_sample_asset_registry(public_only=True)
    )


def signal_spectrum_cache_pack(
    signal: SignalObject,
    *,
    frequency_axis: Optional[Any] = None,
    spectrum_cache: Optional[Any] = None,
    timefreq_cache: Optional[Any] = None,
) -> SignalSpectrumCachePack:
    asset = _foundation_asset()
    workspace_targets = tuple(str(item) for item in asset.get("integration_targets", ()))
    diagnostics = []

    freq_axis_arr = None if frequency_axis is None else np.asarray(frequency_axis)
    spectrum_arr = None if spectrum_cache is None else np.asarray(spectrum_cache)
    timefreq_arr = None if timefreq_cache is None else np.asarray(timefreq_cache)

    if freq_axis_arr is not None and freq_axis_arr.ndim != 1:
        raise ValueError("frequency_axis must be one-dimensional")
    if spectrum_arr is not None and spectrum_arr.ndim != 1:
        raise ValueError("spectrum_cache must be one-dimensional")
    if timefreq_arr is not None and timefreq_arr.ndim < 1:
        raise ValueError("timefreq_cache must have at least one dimension")
    if freq_axis_arr is not None and spectrum_arr is not None and len(freq_axis_arr) != len(spectrum_arr):
        raise ValueError("frequency_axis and spectrum_cache must have the same length")
    if spectrum_arr is not None and timefreq_arr is not None and int(timefreq_arr.shape[-1]) != len(spectrum_arr):
        raise ValueError("timefreq_cache trailing dimension must match spectrum_cache length")

    if freq_axis_arr is not None:
        diagnostics.extend(dense_array_diagnostics(freq_axis_arr, name="signal_frequency_axis"))
    if spectrum_arr is not None:
        diagnostics.extend(dense_array_diagnostics(spectrum_arr, name="signal_spectrum_cache"))
    if timefreq_arr is not None:
        diagnostics.extend(dense_array_diagnostics(timefreq_arr, name="signal_timefreq_cache"))

    diagnostics.append(
        DiagnosticRecord(
            code="HALA_SIGNAL_CACHE_PACK_READY",
            severity=DiagnosticSeverity.INFO,
            message="spectrum and time-frequency cache pack is aligned with the frozen signal object",
            context={"signal_id": signal.signal_id},
        )
    )

    return SignalSpectrumCachePack(
        version_tag=HALA_SIGNAL_OBJECT_VERSION_TAG,
        signal_id=signal.signal_id,
        sample_rate=signal.sampling_spec.sample_rate,
        frequency_axis=None if freq_axis_arr is None else np.asarray(freq_axis_arr),
        spectrum_cache=None if spectrum_arr is None else np.asarray(spectrum_arr),
        timefreq_cache=None if timefreq_arr is None else np.asarray(timefreq_arr),
        workspace_targets=workspace_targets,
        diagnostics=tuple(diagnostics),
    )


def signal_workflow_bundle(
    workflow_id: str,
    signal: SignalObject,
    *,
    frequency_axis: Optional[Any] = None,
    spectrum_cache: Optional[Any] = None,
    timefreq_cache: Optional[Any] = None,
) -> SignalWorkflowBundle:
    contract_map = _workflow_contract_map()
    if workflow_id not in contract_map:
        raise ValueError(f"unsupported workflow_id: {workflow_id}")

    contract = contract_map[workflow_id]
    result_pack = signal_result_object_pack(signal)
    cache_pack = None
    if "signal_spectrum_cache_pack" in contract.outputs:
        if frequency_axis is None and spectrum_cache is None and timefreq_cache is None:
            frequency_axis, spectrum_cache, timefreq_cache = _spectral_reference_caches(signal)
        cache_pack = signal_spectrum_cache_pack(
            signal,
            frequency_axis=frequency_axis,
            spectrum_cache=spectrum_cache,
            timefreq_cache=timefreq_cache,
        )

    diagnostics = list(result_pack.diagnostics)
    if cache_pack is not None:
        diagnostics.extend(cache_pack.diagnostics)
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_SIGNAL_WORKFLOW_BUNDLE_READY",
            severity=DiagnosticSeverity.INFO,
            message=f"{contract.display_name} is served by the frozen discrete signal contracts",
            context={
                "workflow_id": workflow_id,
                "reference_profile": contract.reference_profile,
                "integration_targets": list(result_pack.workspace_targets),
            },
        )
    )
    return SignalWorkflowBundle(
        workflow_id=contract.workflow_id,
        display_name=contract.display_name,
        signal=signal,
        result_object_pack=result_pack,
        spectrum_cache_pack=cache_pack,
        integration_targets=result_pack.workspace_targets,
        diagnostics=tuple(diagnostics),
    )


def signal_modeling_workflow_bundle(
    samples: Any,
    *,
    signal_id: str = "signal_modeling_workflow_signal",
    name: str = "signal_modeling_workflow_signal",
    domain: str = "time",
    source_kind: str = "signal_modeling_workflow",
    sampling_spec: Optional[SignalSamplingSpecTable] = None,
    time_axis: Optional[SignalTimeAxisArchive] = None,
    units: Optional[SignalUnitExplanationCard] = None,
) -> SignalWorkflowBundle:
    signal = signal_object(
        samples,
        signal_id=signal_id,
        name=name,
        domain=domain,
        source_kind=source_kind,
        sampling_spec=sampling_spec,
        time_axis=time_axis,
        units=units,
    )
    return signal_workflow_bundle(
        "signal_object_modeling_and_sampling_boundary_confirmation",
        signal,
    )


def signal_ingestion_workflow_bundle(
    samples: Any,
    *,
    signal_id: str = "signal_ingestion_workflow_signal",
    name: str = "signal_ingestion_workflow_signal",
    domain: str = "time",
    source_kind: str = "stream_loader",
    sampling_spec: Optional[SignalSamplingSpecTable] = None,
    time_axis: Optional[SignalTimeAxisArchive] = None,
    units: Optional[SignalUnitExplanationCard] = None,
) -> SignalWorkflowBundle:
    signal = signal_object(
        samples,
        signal_id=signal_id,
        name=name,
        domain=domain,
        source_kind=source_kind,
        sampling_spec=sampling_spec,
        time_axis=time_axis,
        units=units,
    )
    return signal_workflow_bundle(
        "data_ingestion_and_stream_format_loading",
        signal,
    )


def signal_algorithm_workflow_bundle(
    samples: Any,
    *,
    signal_id: str = "signal_algorithm_workflow_signal",
    name: str = "signal_algorithm_workflow_signal",
    domain: str = "time",
    source_kind: str = "algorithm_configuration",
    sampling_spec: Optional[SignalSamplingSpecTable] = None,
    time_axis: Optional[SignalTimeAxisArchive] = None,
    units: Optional[SignalUnitExplanationCard] = None,
    frequency_axis: Optional[Any] = None,
    spectrum_cache: Optional[Any] = None,
    timefreq_cache: Optional[Any] = None,
) -> SignalWorkflowBundle:
    signal = signal_object(
        samples,
        signal_id=signal_id,
        name=name,
        domain=domain,
        source_kind=source_kind,
        sampling_spec=sampling_spec,
        time_axis=time_axis,
        units=units,
    )
    return signal_workflow_bundle(
        "algorithm_selection_and_chain_configuration",
        signal,
        frequency_axis=frequency_axis,
        spectrum_cache=spectrum_cache,
        timefreq_cache=timefreq_cache,
    )


def signal_acceptance_suite(*, public_only: bool = False) -> Tuple[SignalAcceptanceCase, ...]:
    cases = []
    for item in _foundation_asset().get("acceptance_cases", ()):
        case = SignalAcceptanceCase(
            case_id=str(item["case_id"]),
            stage=str(item.get("stage", SignalStage.FOUNDATION_FREEZE.value)),
            scenario=str(item["scenario"]),
            sample_rate=float(item["sample_rate"]),
            samples=tuple(float(value) for value in item["samples"]),
            domain=str(item.get("domain", "time")),
            channel_layout=str(item.get("channel_layout", "mono")),
            num_channels=int(item.get("num_channels", 1)),
            amplitude_unit=str(item.get("amplitude_unit", "normalized")),
            timebase=str(item.get("timebase", "relative")),
            expected_tags=tuple(str(tag) for tag in item.get("expected_tags", ())),
            thresholds={str(key): float(value) for key, value in item.get("thresholds", {}).items()},
            workflow_lanes=tuple(str(name) for name in item.get("workflow_lanes", ())),
            public=bool(item.get("public", True)),
            timestamps=tuple(float(value) for value in item.get("timestamps", ())),
        )
        if not public_only or case.public:
            cases.append(case)
    return tuple(cases)


def signal_formal_objects() -> Tuple[SignalFormalObject, ...]:
    return tuple(
        SignalFormalObject(
            object_id=str(item["object_id"]),
            display_name=str(item["display_name"]),
            asset_path=str(item["asset_path"]),
            commitment=SignalCommitmentLevel(str(item["commitment"])),
            required_by_workflows=tuple(str(name) for name in item.get("required_by_workflows", ())),
            integration_targets=tuple(str(name) for name in item.get("integration_targets", ())),
        )
        for item in _foundation_asset().get("formal_objects", ())
    )


def signal_workflow_contracts() -> Tuple[SignalWorkflowContract, ...]:
    return tuple(
        SignalWorkflowContract(
            workflow_id=str(item["workflow_id"]),
            display_name=str(item["display_name"]),
            required_objects=tuple(str(name) for name in item.get("required_objects", ())),
            outputs=tuple(str(name) for name in item.get("outputs", ())),
            commitment=SignalCommitmentLevel(str(item["commitment"])),
            reference_profile=str(item.get("reference_profile", "matlab_signal_processing_workflow_reference")),
        )
        for item in _foundation_asset().get("workflows_served", ())
    )


def signal_acceptance_gates() -> Tuple[SignalAcceptanceGate, ...]:
    return tuple(
        SignalAcceptanceGate(
            gate_id=str(item["gate_id"]),
            dimension=SignalGateDimension(str(item["dimension"])),
            metric_id=str(item["metric_id"]),
            comparator=str(item["comparator"]),
            threshold=float(item["threshold"]),
            unit=str(item["unit"]),
            evidence_assets=tuple(str(asset) for asset in item.get("evidence_assets", ())),
        )
        for item in _foundation_asset().get("acceptance_gates", ())
    )


def signal_template_assets() -> Tuple[SignalTemplateAsset, ...]:
    return tuple(
        SignalTemplateAsset(
            template_id=str(item["template_id"]),
            scenario=str(item["scenario"]),
            workflow_id=str(item["workflow_id"]),
            asset_path=str(item["asset_path"]),
            commitment=SignalCommitmentLevel(str(item["commitment"])),
            reference_profile=str(item["reference_profile"]),
        )
        for item in _foundation_asset().get("template_assets", ())
    )


def signal_stage_deliverables() -> Tuple[SignalStageDeliverable, ...]:
    return tuple(
        SignalStageDeliverable(
            deliverable_id=str(item["deliverable_id"]),
            category=SignalDeliveryCategory(str(item["category"])),
            asset_path=str(item["asset_path"]),
            stage=SignalStage(str(item["stage"])),
            commitment=SignalCommitmentLevel(str(item["commitment"])),
            audience=tuple(str(name) for name in item.get("audience", ())),
        )
        for item in _foundation_asset().get("stage_deliverables", ())
    )


def signal_stage_deliverable(
    deliverable_id: str,
) -> Optional[SignalStageDeliverable]:
    deliverable_id = str(deliverable_id)
    for deliverable in signal_stage_deliverables():
        if deliverable.deliverable_id == deliverable_id:
            return deliverable
    return None


def signal_shared_foundation_alignment() -> Tuple[SignalSharedFoundationAlignment, ...]:
    return tuple(
        SignalSharedFoundationAlignment(
            alignment_key=str(key),
            alignment_value=str(value),
        )
        for key, value in _foundation_asset().get("shared_foundation_alignment", {}).items()
    )


def signal_capability_commitments() -> Tuple[SignalCapabilityCommitment, ...]:
    return tuple(
        SignalCapabilityCommitment(
            capability_id=str(item["capability_id"]),
            display_name=str(item["display_name"]),
            commitment=SignalCommitmentLevel(str(item["commitment"])),
            current_stage=SignalStage(str(item.get("current_stage", SignalStage.FOUNDATION_FREEZE.value))),
            mainline_decision_stage=SignalStage(
                str(item.get("mainline_decision_stage", SignalStage.FOUNDATION_FREEZE.value))
            ),
            disposition=SignalCapabilityDisposition(
                str(item.get("disposition", SignalCapabilityDisposition.FROZEN_PUBLIC.value))
            ),
            served_workflows=tuple(str(name) for name in item.get("served_workflows", ())),
            evidence_assets=tuple(str(path) for path in item.get("evidence_assets", ())),
            integration_targets=tuple(str(name) for name in item.get("integration_targets", ())),
        )
        for item in _foundation_asset().get("capability_commitments", ())
    )


def signal_capability_commitment(capability_id: str) -> Optional[SignalCapabilityCommitment]:
    capability_id = str(capability_id)
    for commitment in signal_capability_commitments():
        if commitment.capability_id == capability_id:
            return commitment
    return None


@lru_cache(maxsize=1)
def _signal_first_usable_capability_blocking_overrides() -> Dict[str, bool]:
    overrides: Dict[str, bool] = {}
    for item in _foundation_asset().get("capability_commitments", ()):
        capability_id = str(item.get("capability_id", "")).strip()
        if not capability_id or "blocks_first_usable" not in item:
            continue
        overrides[capability_id] = bool(item.get("blocks_first_usable"))
    return overrides


def _signal_capability_blocks_first_usable(commitment: SignalCapabilityCommitment) -> bool:
    override = _signal_first_usable_capability_blocking_overrides().get(commitment.capability_id)
    if override is not None:
        return override
    return (
        commitment.current_stage == SignalStage.FOUNDATION_FREEZE
        and commitment.mainline_decision_stage == SignalStage.FIRST_USABLE
        and commitment.disposition != SignalCapabilityDisposition.FROZEN_PUBLIC
    )


def signal_relationship_contracts() -> Tuple[SignalRelationshipContract, ...]:
    return tuple(
        SignalRelationshipContract(
            relationship_id=str(item["relationship_id"]),
            counterpart_id=str(item["counterpart_id"]),
            relationship_type=SignalRelationshipType(str(item["relationship_type"])),
            summary=str(item["summary"]),
            evidence_assets=tuple(str(path) for path in item.get("evidence_assets", ())),
        )
        for item in _foundation_asset().get("relationship_matrix", ())
    )


def signal_relationship_contract(relationship_id: str) -> Optional[SignalRelationshipContract]:
    relationship_id = str(relationship_id)
    for contract in signal_relationship_contracts():
        if contract.relationship_id == relationship_id:
            return contract
    return None


def signal_delivery_checklist() -> Tuple[SignalDeliveryChecklistItem, ...]:
    return tuple(
        SignalDeliveryChecklistItem(
            delivery_id=str(item["delivery_id"]),
            category=SignalDeliveryCategory(str(item["category"])),
            commitment=SignalCommitmentLevel(
                str(item.get("commitment", SignalCommitmentLevel.PUBLIC_MAINLINE.value))
            ),
            asset_paths=tuple(str(path) for path in item.get("asset_paths", ())),
            acceptance_gates=tuple(str(gate_id) for gate_id in item.get("acceptance_gates", ())),
            ready=bool(item.get("ready", False)),
            summary=str(item["summary"]),
        )
        for item in _foundation_asset().get("delivery_checklist", ())
    )


def signal_delivery_checklist_item(delivery_id: str) -> Optional[SignalDeliveryChecklistItem]:
    delivery_id = str(delivery_id)
    for item in signal_delivery_checklist():
        if item.delivery_id == delivery_id:
            return item
    return None


def signal_user_role_profiles() -> Tuple[SignalUserRoleProfile, ...]:
    return tuple(
        SignalUserRoleProfile(
            role_id=str(item["role_id"]),
            display_name=str(item["display_name"]),
            working_mode=SignalUserRoleMode(str(item["working_mode"])),
            served_workflows=tuple(str(name) for name in item.get("served_workflows", ())),
            required_capabilities=tuple(str(name) for name in item.get("required_capabilities", ())),
            evidence_assets=tuple(str(path) for path in item.get("evidence_assets", ())),
            summary=str(item["summary"]),
        )
        for item in _foundation_asset().get("user_role_profiles", ())
    )


def signal_user_role_profile(role_id: str) -> Optional[SignalUserRoleProfile]:
    role_id = str(role_id)
    for profile in signal_user_role_profiles():
        if profile.role_id == role_id:
            return profile
    return None


def signal_acceptance_threshold_profile() -> SignalAcceptanceThresholdProfile:
    thresholds = _foundation_asset().get("acceptance_thresholds", {})
    functional = thresholds.get("functional_completeness", {})
    numerical = thresholds.get("numerical_stability", {})
    performance = thresholds.get("performance_ceiling", {})
    return SignalAcceptanceThresholdProfile(
        required_formal_objects=int(functional.get("required_formal_objects", 0)),
        required_workflows=int(functional.get("required_workflows", 0)),
        required_asset_routes=int(functional.get("required_asset_routes", 0)),
        roundtrip_relative_error=float(numerical.get("roundtrip_relative_error", 0.0)),
        time_axis_duration_error_seconds=float(numerical.get("time_axis_duration_error_seconds", 0.0)),
        unit_scale_error=float(numerical.get("unit_scale_error", 0.0)),
        serialization_throughput_mb_s=float(performance.get("serialization_throughput_mb_s", 0.0)),
        metadata_build_ns=float(performance.get("metadata_build_ns", 0.0)),
        max_serialized_metadata_bytes=float(performance.get("max_serialized_metadata_bytes", 0.0)),
        hardware_evaluation_lanes=tuple(str(item) for item in performance.get("hardware_evaluation_lanes", ())),
    )


def signal_native_contract_surface() -> SignalNativeContractSurface:
    diagnostics = (
        DiagnosticRecord(
            code="HALA_SIGNAL_NATIVE_CONTRACT_SURFACE_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message=(
                "native signal contract surface freezes the required export set for parity checks and rebuild gates"
            ),
            context={
                "required_export_count": len(_SIGNAL_NATIVE_CONTRACT_EXPORTS),
                "parity_section_count": len(_SIGNAL_NATIVE_PARITY_SECTIONS),
                "source_contract_files": list(_SIGNAL_NATIVE_CONTRACT_SOURCE_FILES),
            },
        ),
    )
    return SignalNativeContractSurface(
        contract_id="signal_native_foundation_contract_surface",
        required_exports=_SIGNAL_NATIVE_CONTRACT_EXPORTS,
        parity_sections=_SIGNAL_NATIVE_PARITY_SECTIONS,
        source_contract_files=_SIGNAL_NATIVE_CONTRACT_SOURCE_FILES,
        rebuild_required_when_missing=True,
        diagnostics=diagnostics,
    )


@lru_cache(maxsize=1)
def signal_native_asset_route_surface() -> SignalNativeAssetRouteSurface:
    formal_object_routes = _signal_formal_object_routes()
    diagnostics = (
        DiagnosticRecord(
            code="HALA_SIGNAL_NATIVE_ASSET_ROUTE_SURFACE_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message=(
                "native signal asset route surface freezes the wire version, formal object carriers and whole-machine logical routes"
            ),
            context={
                "wire_version": HALA_SIGNAL_OBJECT_WIRE_VERSION,
                "route_count": len(_SIGNAL_NATIVE_ASSET_ROUTE_FIELDS) + len(formal_object_routes),
                "formal_object_route_count": len(formal_object_routes),
            },
        ),
    )
    return SignalNativeAssetRouteSurface(
        surface_id="signal_native_asset_route_surface",
        wire_version=HALA_SIGNAL_OBJECT_WIRE_VERSION,
        result_object_pack_route=HALA_SIGNAL_RESULT_OBJECT_PACK_ROUTE,
        spectrum_cache_pack_route=HALA_SIGNAL_SPECTRUM_CACHE_PACK_ROUTE,
        audio_regression_pack_route=HALA_SIGNAL_AUDIO_REGRESSION_PACK_ROUTE,
        acceptance_report_route=HALA_SIGNAL_ACCEPTANCE_REPORT_ROUTE,
        performance_profile_route=HALA_SIGNAL_PERFORMANCE_PROFILE_ROUTE,
        foundation_manifest_route=HALA_SIGNAL_FOUNDATION_MANIFEST_ROUTE,
        workspace_entry_route=HALA_SIGNAL_WORKSPACE_ENTRY_ROUTE,
        task_scheduler_route=HALA_SIGNAL_TASK_SCHEDULER_ROUTE,
        project_space_route=HALA_SIGNAL_PROJECT_SPACE_ROUTE,
        formal_object_routes=formal_object_routes,
        diagnostics=diagnostics,
    )


@lru_cache(maxsize=1)
def signal_native_promotion_helper_surface() -> SignalNativePromotionHelperSurface:
    loader_entrypoint_ids = (
        "signal_native_stream_load_file",
        "signal_native_load_wav_file",
        "signal_native_load_wav_memory",
    )
    asset_helper_ids = (
        "signal_native_load_acceptance_asset",
        "signal_native_load_formal_object",
        "signal_native_result_object_pack_for_asset",
        "signal_native_workspace_records_for_asset",
        "signal_native_workflow_bundle_for_asset",
        "signal_native_modeling_workflow_bundle_for_asset",
        "signal_native_ingestion_workflow_bundle_for_asset",
        "signal_native_algorithm_workflow_bundle_for_asset",
    )
    stream_file_helper_ids = (
        "signal_native_load_formal_object_from_stream_file",
        "signal_native_result_object_pack_from_stream_file",
        "signal_native_workspace_records_from_stream_file",
        "signal_native_workflow_bundle_from_stream_file",
        "signal_native_modeling_workflow_bundle_from_stream_file",
        "signal_native_ingestion_workflow_bundle_from_stream_file",
        "signal_native_algorithm_workflow_bundle_from_stream_file",
    )
    wav_file_helper_ids = (
        "signal_native_load_formal_object_from_wav_file",
        "signal_native_result_object_pack_from_wav_file",
        "signal_native_workspace_records_from_wav_file",
        "signal_native_workflow_bundle_from_wav_file",
        "signal_native_modeling_workflow_bundle_from_wav_file",
        "signal_native_ingestion_workflow_bundle_from_wav_file",
        "signal_native_algorithm_workflow_bundle_from_wav_file",
    )
    wav_memory_helper_ids = (
        "signal_native_load_formal_object_from_wav_memory",
        "signal_native_result_object_pack_from_wav_memory",
        "signal_native_workspace_records_from_wav_memory",
        "signal_native_workflow_bundle_from_wav_memory",
        "signal_native_modeling_workflow_bundle_from_wav_memory",
        "signal_native_ingestion_workflow_bundle_from_wav_memory",
        "signal_native_algorithm_workflow_bundle_from_wav_memory",
    )
    formal_object_ids = tuple(item.object_id for item in signal_formal_objects())
    workflow_ids = tuple(item.workflow_id for item in signal_workflow_contracts())
    diagnostics = (
        DiagnosticRecord(
            code="HALA_SIGNAL_NATIVE_PROMOTION_HELPER_SURFACE_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message=(
                "native signal promotion helper surface freezes the asset, stream-file, wav-file and wav-memory helper families"
            ),
            context={
                "loader_entrypoint_count": len(loader_entrypoint_ids),
                "asset_helper_count": len(asset_helper_ids),
                "stream_file_helper_count": len(stream_file_helper_ids),
                "wav_file_helper_count": len(wav_file_helper_ids),
                "wav_memory_helper_count": len(wav_memory_helper_ids),
                "formal_object_count": len(formal_object_ids),
                "workflow_count": len(workflow_ids),
            },
        ),
    )
    return SignalNativePromotionHelperSurface(
        surface_id="signal_native_promotion_helper_surface",
        loader_entrypoint_ids=loader_entrypoint_ids,
        asset_helper_ids=asset_helper_ids,
        stream_file_helper_ids=stream_file_helper_ids,
        wav_file_helper_ids=wav_file_helper_ids,
        wav_memory_helper_ids=wav_memory_helper_ids,
        formal_object_ids=formal_object_ids,
        workflow_ids=workflow_ids,
        diagnostics=diagnostics,
    )


def _signal_source_contract_path(relative_path: str) -> Path:
    return _project_root() / relative_path


def _signal_source_contract_text(relative_path: str) -> str:
    return _signal_source_contract_path(relative_path).read_text(encoding="utf-8", errors="ignore")


def _signal_source_string_array(relative_path: str, symbol: str) -> Tuple[str, ...]:
    text = _signal_source_contract_text(relative_path)
    match = re.search(
        rf"static\s+const\s+char\*\s+{re.escape(symbol)}\[\]\s*=\s*\{{(?P<body>.*?)\}};",
        text,
        re.DOTALL,
    )
    if match is None:
        raise RuntimeError(f"signal native source array not found: {symbol} in {relative_path}")
    return tuple(re.findall(r'"([^"]*)"', match.group("body")))


@lru_cache(maxsize=1)
def _signal_native_source_contract_snapshot_cached() -> Dict[str, Tuple[str, ...]]:
    relative_path = "csrc/signal/signal_object.cpp"
    return {
        section: _signal_source_string_array(relative_path, symbol)
        for section, symbol in _SIGNAL_NATIVE_SOURCE_ARRAY_SECTIONS
    }


def signal_native_source_contract_snapshot() -> Dict[str, Tuple[str, ...]]:
    return {
        section: tuple(values)
        for section, values in _signal_native_source_contract_snapshot_cached().items()
    }


def signal_public_capabilities() -> Tuple[str, ...]:
    return tuple(str(item) for item in _foundation_asset().get("public_capabilities", ()))


def _internal_validation_capabilities_from_asset(asset: Mapping[str, Any]) -> Tuple[str, ...]:
    values = asset.get("internal_validation_capabilities")
    if values is None:
        values = asset.get("internal_validation_only_capabilities", ())
    return tuple(str(item) for item in values)


def signal_internal_validation_capabilities() -> Tuple[str, ...]:
    return _internal_validation_capabilities_from_asset(_foundation_asset())


def signal_hardware_evaluation_lanes() -> Tuple[str, ...]:
    return signal_acceptance_threshold_profile().hardware_evaluation_lanes


def _signal_native_source_contract_expected_snapshot(
    packet: SignalFoundationPacket,
) -> Dict[str, Tuple[str, ...]]:
    return {
        "public_capabilities": tuple(packet.public_capabilities),
        "internal_validation_capabilities": tuple(packet.internal_validation_capabilities),
        "integration_targets": tuple(packet.integration_targets),
        "hardware_evaluation_lanes": tuple(packet.hardware_evaluation_lanes),
        "asset_paths": tuple(packet.asset_paths),
        "reference_profiles": tuple(packet.reference_profiles),
    }


def _signal_delivery_coverage_from_packet(packet: SignalFoundationPacket) -> SignalDeliveryCoverage:
    coverage: Dict[str, list[str]] = {
        field_name: [] for _category, field_name in _SIGNAL_REQUIRED_DELIVERY_CATEGORY_FIELDS
    }
    category_fields = dict(_SIGNAL_REQUIRED_DELIVERY_CATEGORY_FIELDS)

    for item in packet.delivery_checklist:
        field_name = category_fields.get(item.category)
        if field_name is None or not item.ready:
            continue
        coverage[field_name].extend(item.asset_paths)

    return SignalDeliveryCoverage(
        functionality=_ordered_unique_strings(coverage["functionality"]),
        performance=_ordered_unique_strings(
            list(coverage["performance"]) + list(packet.hardware_evaluation_lanes)
        ),
        diagnostics=_ordered_unique_strings(coverage["diagnostics"]),
        documentation=_ordered_unique_strings(coverage["documentation"]),
        templates=_ordered_unique_strings(coverage["templates"]),
        public_samples=_ordered_unique_strings(coverage["public_samples"]),
        public_capabilities=packet.public_capabilities,
        internal_validation_capabilities=packet.internal_validation_capabilities,
    )


def _signal_delivery_ids_for_asset_path(
    packet: SignalFoundationPacket,
    asset_path: str,
    *,
    ready_only: bool = True,
) -> Tuple[str, ...]:
    requested_path = _normalize_signal_asset_key(asset_path)
    delivery_ids: list[str] = []
    for item in packet.delivery_checklist:
        if ready_only and not item.ready:
            continue
        if requested_path in {_normalize_signal_asset_key(path) for path in item.asset_paths}:
            delivery_ids.append(item.delivery_id)
    return tuple(delivery_ids)


@lru_cache(maxsize=1)
def signal_delivery_coverage() -> SignalDeliveryCoverage:
    return _signal_delivery_coverage_from_packet(signal_foundation_packet())


def _signal_integrity_issue(code: str, message: str, context: Mapping[str, Any]) -> DiagnosticRecord:
    return DiagnosticRecord(
        code=code,
        severity=DiagnosticSeverity.WARNING,
        message=message,
        context=dict(context),
    )


def _signal_foundation_integrity_report_from_workspace(
    workspace_entry: SignalWorkspaceEntry,
) -> SignalFoundationIntegrityReport:
    packet = workspace_entry.foundation_packet
    acceptance_report = workspace_entry.acceptance_report
    performance_profile = workspace_entry.performance_profile
    native_contract_surface = workspace_entry.native_contract_surface
    native_asset_route_surface = workspace_entry.native_asset_route_surface
    bridge_plan = packet.external_bridge_plan
    threshold_profile = signal_acceptance_threshold_profile()
    foundation_freeze = signal_load_formal_asset("foundation_freeze")
    stage_manifest = signal_load_formal_asset("stage_manifest")
    acceptance_asset = signal_load_formal_asset("acceptance_report")
    performance_asset = signal_load_formal_asset("performance_profile")
    workspace_asset = signal_load_formal_asset("workspace_entry")

    formal_object_ids = tuple(item.object_id for item in packet.formal_objects)
    workflow_ids = tuple(item.workflow_id for item in packet.workflows)
    relationship_ids = tuple(item.relationship_id for item in packet.relationship_contracts)
    stage_deliverable_ids = tuple(item.deliverable_id for item in packet.stage_deliverables)
    delivery_ids = tuple(item.delivery_id for item in packet.delivery_checklist)
    reference_profiles = packet.reference_profiles
    delivery_coverage = _signal_delivery_coverage_from_packet(packet)
    public_sample_case_ids = tuple(report.case.case_id for report in workspace_entry.public_sample_reports)
    native_contract_exports = native_contract_surface.required_exports
    native_parity_sections = native_contract_surface.parity_sections
    native_asset_route_keys = _SIGNAL_NATIVE_ASSET_ROUTE_FIELDS
    native_source_contract_files = native_contract_surface.source_contract_files
    native_source_contract_snapshot = signal_native_source_contract_snapshot()
    native_source_snapshot_sections = tuple(native_source_contract_snapshot)
    native_source_expected_snapshot = _signal_native_source_contract_expected_snapshot(packet)
    native_source_mismatched_sections = tuple(
        section
        for section in native_source_snapshot_sections
        if tuple(native_source_contract_snapshot.get(section, ()))
        != tuple(native_source_expected_snapshot.get(section, ()))
    )
    shared_foundation_alignment_keys = tuple(sorted(packet.shared_foundation_alignment))
    delivery_categories = tuple(category.value for category, _field_name in _SIGNAL_REQUIRED_DELIVERY_CATEGORY_FIELDS)
    external_bridge_scope = bridge_plan.scope
    external_bridge_exit_conditions = bridge_plan.exit_conditions
    public_sample_workspace_record_batches = _plain_value(
        _signal_public_sample_workspace_record_batches(workspace_entry.public_sample_reports)
    )
    ready_delivery_ids = tuple(item.delivery_id for item in packet.delivery_checklist if item.ready)
    issues: list[DiagnosticRecord] = []

    if len(packet.formal_objects) != threshold_profile.required_formal_objects:
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_FORMAL_OBJECT_COUNT",
                "signal formal object count no longer matches the frozen acceptance threshold",
                {
                    "expected": threshold_profile.required_formal_objects,
                    "actual": len(packet.formal_objects),
                },
            )
        )
    if len(packet.workflows) != threshold_profile.required_workflows:
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_WORKFLOW_COUNT",
                "signal workflow count no longer matches the frozen acceptance threshold",
                {
                    "expected": threshold_profile.required_workflows,
                    "actual": len(packet.workflows),
                },
            )
        )
    if len(packet.asset_paths) < threshold_profile.required_asset_routes:
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_ASSET_ROUTE_COUNT",
                "signal asset route coverage fell below the frozen acceptance threshold",
                {
                    "minimum_expected": threshold_profile.required_asset_routes,
                    "actual": len(packet.asset_paths),
                },
            )
        )
    if len(ready_delivery_ids) != len(packet.delivery_checklist):
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_DELIVERY_READINESS",
                "at least one signal delivery checklist item is no longer ready",
                {
                    "ready_delivery_ids": list(ready_delivery_ids),
                    "total_delivery_ids": list(delivery_ids),
                },
            )
        )
    if native_source_mismatched_sections:
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_NATIVE_SOURCE_CONTRACT_DRIFT",
                "native signal source contract arrays diverge from the runtime foundation packet",
                {
                    "source_contract_files": list(native_source_contract_files),
                    "mismatched_sections": list(native_source_mismatched_sections),
                },
            )
        )
    if tuple(foundation_freeze.get("formal_object_ids", ())) != formal_object_ids:
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_SHIPPED_FORMAL_OBJECTS",
                "shipped signal foundation freeze formal objects diverge from the runtime contracts",
                {
                    "shipped": list(foundation_freeze.get("formal_object_ids", ())),
                    "runtime": list(formal_object_ids),
                },
            )
        )
    if tuple(foundation_freeze.get("workflow_ids", ())) != workflow_ids:
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_SHIPPED_WORKFLOWS",
                "shipped signal foundation freeze workflows diverge from the runtime contracts",
                {
                    "shipped": list(foundation_freeze.get("workflow_ids", ())),
                    "runtime": list(workflow_ids),
                },
            )
        )
    if tuple(foundation_freeze.get("relationship_ids", ())) != relationship_ids:
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_SHIPPED_RELATIONSHIPS",
                "shipped signal relationship ids diverge from the runtime foundation freeze",
                {
                    "shipped": list(foundation_freeze.get("relationship_ids", ())),
                    "runtime": list(relationship_ids),
                },
            )
        )
    if tuple(foundation_freeze.get("reference_profiles", ())) != reference_profiles:
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_SHIPPED_REFERENCES",
                "shipped signal reference profiles diverge from the runtime foundation freeze",
                {
                    "shipped": list(foundation_freeze.get("reference_profiles", ())),
                    "runtime": list(reference_profiles),
                },
            )
        )
    if _plain_value(foundation_freeze.get("delivery_coverage", {})) != delivery_coverage.to_dict():
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_SHIPPED_DELIVERY_COVERAGE",
                "shipped signal delivery coverage diverges from the runtime foundation freeze",
                {
                    "shipped": _plain_value(foundation_freeze.get("delivery_coverage", {})),
                    "runtime": delivery_coverage.to_dict(),
                },
            )
        )
    if tuple(foundation_freeze.get("public_capabilities", ())) != packet.public_capabilities:
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_SHIPPED_PUBLIC_CAPABILITIES",
                "shipped signal public capabilities diverge from the runtime foundation freeze",
                {
                    "shipped": list(foundation_freeze.get("public_capabilities", ())),
                    "runtime": list(packet.public_capabilities),
                },
            )
        )
    if tuple(foundation_freeze.get("internal_validation_capabilities", ())) != packet.internal_validation_capabilities:
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_SHIPPED_INTERNAL_CAPABILITIES",
                "shipped signal internal validation capabilities diverge from the runtime foundation freeze",
                {
                    "shipped": list(foundation_freeze.get("internal_validation_capabilities", ())),
                    "runtime": list(packet.internal_validation_capabilities),
                },
            )
        )
    if tuple(stage_manifest.get("integration_targets", ())) != packet.integration_targets:
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_STAGE_MANIFEST_TARGETS",
                "shipped signal stage manifest integration targets diverge from the runtime foundation freeze",
                {
                    "shipped": list(stage_manifest.get("integration_targets", ())),
                    "runtime": list(packet.integration_targets),
                },
            )
        )
    if _plain_value(stage_manifest.get("native_contract_surface", {})) != native_contract_surface.to_dict():
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_STAGE_NATIVE_CONTRACT_SURFACE",
                "shipped signal stage manifest native contract surface diverges from the runtime workspace entry",
                {
                    "shipped": _plain_value(stage_manifest.get("native_contract_surface", {})),
                    "runtime": native_contract_surface.to_dict(),
                },
            )
        )
    if _plain_value(stage_manifest.get("native_asset_route_surface", {})) != native_asset_route_surface.to_dict():
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_STAGE_NATIVE_ASSET_ROUTE_SURFACE",
                "shipped signal stage manifest native asset route surface diverges from the runtime workspace entry",
                {
                    "shipped": _plain_value(stage_manifest.get("native_asset_route_surface", {})),
                    "runtime": native_asset_route_surface.to_dict(),
                },
            )
        )
    if _plain_value(stage_manifest.get("native_source_contract_snapshot", {})) != _plain_value(
        native_source_contract_snapshot
    ):
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_STAGE_NATIVE_SOURCE_CONTRACT_SNAPSHOT",
                "shipped signal stage manifest native source contract snapshot diverges from the runtime source tables",
                {
                    "shipped": _plain_value(stage_manifest.get("native_source_contract_snapshot", {})),
                    "runtime": _plain_value(native_source_contract_snapshot),
                },
            )
        )
    if _plain_value(stage_manifest.get("external_bridge_plan", {})) != bridge_plan.to_dict():
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_STAGE_EXTERNAL_BRIDGE_PLAN",
                "shipped signal stage manifest external bridge plan diverges from the runtime foundation freeze",
                {
                    "shipped": _plain_value(stage_manifest.get("external_bridge_plan", {})),
                    "runtime": bridge_plan.to_dict(),
                },
            )
        )
    if _plain_value(stage_manifest.get("delivery_coverage", {})) != delivery_coverage.to_dict():
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_STAGE_DELIVERY_COVERAGE",
                "shipped signal stage manifest delivery coverage diverges from the runtime foundation freeze",
                {
                    "shipped": _plain_value(stage_manifest.get("delivery_coverage", {})),
                    "runtime": delivery_coverage.to_dict(),
                },
            )
        )
    if tuple(item.get("deliverable_id", "") for item in stage_manifest.get("stage_deliverables", ())) != stage_deliverable_ids:
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_STAGE_DELIVERABLES",
                "shipped signal stage deliverables diverge from the runtime foundation freeze",
                {
                    "shipped": [item.get("deliverable_id", "") for item in stage_manifest.get("stage_deliverables", ())],
                    "runtime": list(stage_deliverable_ids),
                },
            )
        )
    if dict(stage_manifest.get("shared_foundation_alignment", {})) != dict(packet.shared_foundation_alignment):
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_STAGE_SHARED_ALIGNMENT",
                "shipped signal stage manifest shared foundation alignment diverges from the runtime foundation freeze",
                {
                    "shipped": dict(stage_manifest.get("shared_foundation_alignment", {})),
                    "runtime": dict(packet.shared_foundation_alignment),
                },
            )
        )
    if tuple(workspace_asset.get("public_sample_case_ids", ())) != public_sample_case_ids:
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_WORKSPACE_PUBLIC_SAMPLES",
                "shipped signal workspace entry public sample ids diverge from the runtime workspace entry",
                {
                    "shipped": list(workspace_asset.get("public_sample_case_ids", ())),
                    "runtime": list(public_sample_case_ids),
                },
            )
        )
    if tuple(workspace_asset.get("workflow_ids", ())) != workflow_ids:
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_WORKSPACE_WORKFLOWS",
                "shipped signal workspace entry workflows diverge from the runtime foundation freeze",
                {
                    "shipped": list(workspace_asset.get("workflow_ids", ())),
                    "runtime": list(workflow_ids),
                },
            )
        )
    if _plain_value(workspace_asset.get("native_contract_surface", {})) != native_contract_surface.to_dict():
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_WORKSPACE_NATIVE_CONTRACT_SURFACE",
                "shipped signal workspace entry native contract surface diverges from the runtime workspace entry",
                {
                    "shipped": _plain_value(workspace_asset.get("native_contract_surface", {})),
                    "runtime": native_contract_surface.to_dict(),
                },
            )
        )
    if _plain_value(workspace_asset.get("native_asset_route_surface", {})) != native_asset_route_surface.to_dict():
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_WORKSPACE_NATIVE_ASSET_ROUTE_SURFACE",
                "shipped signal workspace entry native asset route surface diverges from the runtime workspace entry",
                {
                    "shipped": _plain_value(workspace_asset.get("native_asset_route_surface", {})),
                    "runtime": native_asset_route_surface.to_dict(),
                },
            )
        )
    if _plain_value(workspace_asset.get("native_source_contract_snapshot", {})) != _plain_value(
        native_source_contract_snapshot
    ):
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_WORKSPACE_NATIVE_SOURCE_CONTRACT_SNAPSHOT",
                "shipped signal workspace entry native source contract snapshot diverges from the runtime source tables",
                {
                    "shipped": _plain_value(workspace_asset.get("native_source_contract_snapshot", {})),
                    "runtime": _plain_value(native_source_contract_snapshot),
                },
            )
        )
    if _plain_value(workspace_asset.get("external_bridge_plan", {})) != bridge_plan.to_dict():
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_WORKSPACE_EXTERNAL_BRIDGE_PLAN",
                "shipped signal workspace entry external bridge plan diverges from the runtime foundation freeze",
                {
                    "shipped": _plain_value(workspace_asset.get("external_bridge_plan", {})),
                    "runtime": bridge_plan.to_dict(),
                },
            )
        )
    if tuple(workspace_asset.get("reference_profiles", ())) != packet.reference_profiles:
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_WORKSPACE_REFERENCES",
                "shipped signal workspace entry reference profiles diverge from the runtime foundation freeze",
                {
                    "shipped": list(workspace_asset.get("reference_profiles", ())),
                    "runtime": list(packet.reference_profiles),
                },
            )
        )
    if _plain_value(workspace_asset.get("delivery_coverage", {})) != delivery_coverage.to_dict():
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_WORKSPACE_DELIVERY_COVERAGE",
                "shipped signal workspace entry delivery coverage diverges from the runtime foundation freeze",
                {
                    "shipped": _plain_value(workspace_asset.get("delivery_coverage", {})),
                    "runtime": delivery_coverage.to_dict(),
                },
            )
        )
    if dict(workspace_asset.get("shared_foundation_alignment", {})) != dict(packet.shared_foundation_alignment):
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_WORKSPACE_SHARED_ALIGNMENT",
                "shipped signal workspace entry shared foundation alignment diverges from the runtime foundation freeze",
                {
                    "shipped": dict(workspace_asset.get("shared_foundation_alignment", {})),
                    "runtime": dict(packet.shared_foundation_alignment),
                },
            )
        )
    if _plain_value(workspace_asset.get("public_sample_workspace_record_batches", ())) != public_sample_workspace_record_batches:
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_WORKSPACE_RECORD_BATCHES",
                "shipped signal workspace entry public sample workspace records diverge from the runtime asset batches",
                {
                    "shipped": _plain_value(workspace_asset.get("public_sample_workspace_record_batches", ())),
                    "runtime": public_sample_workspace_record_batches,
                },
            )
        )
    if dict(workspace_asset.get("formal_object_routes", {})) != _signal_formal_object_routes():
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_WORKSPACE_FORMAL_ROUTES",
                "shipped signal workspace entry formal object routes diverge from the runtime routes",
                {
                    "shipped": dict(workspace_asset.get("formal_object_routes", {})),
                    "runtime": _signal_formal_object_routes(),
                },
            )
        )
    if tuple(performance_asset.get("case_ids", ())) != performance_profile.case_ids:
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_PERFORMANCE_CASE_IDS",
                "shipped signal performance profile case coverage diverges from the runtime acceptance suite",
                {
                    "shipped": list(performance_asset.get("case_ids", ())),
                    "runtime": list(performance_profile.case_ids),
                },
            )
        )
    if bool(acceptance_asset.get("passed", False)) != bool(acceptance_report.passed):
        issues.append(
            _signal_integrity_issue(
                "HALA_SIGNAL_INTEGRITY_ACCEPTANCE_STATUS",
                "shipped signal acceptance status diverges from the runtime acceptance suite",
                {
                    "shipped": bool(acceptance_asset.get("passed", False)),
                    "runtime": bool(acceptance_report.passed),
                },
            )
        )

    return SignalFoundationIntegrityReport(
        report_id="signal_foundation_integrity_report",
        passes=not issues,
        issues=tuple(issues),
        checked_workflows=workflow_ids,
        checked_native_contract_exports=native_contract_exports,
        checked_native_parity_sections=native_parity_sections,
        checked_native_asset_route_keys=native_asset_route_keys,
        checked_native_wire_version=native_asset_route_surface.wire_version,
        checked_native_source_contract_files=native_source_contract_files,
        checked_native_source_snapshot_sections=native_source_snapshot_sections,
        native_source_mismatched_sections=native_source_mismatched_sections,
        checked_shared_foundation_alignment_keys=shared_foundation_alignment_keys,
        checked_relationship_ids=relationship_ids,
        checked_reference_profiles=reference_profiles,
        checked_delivery_categories=delivery_categories,
        checked_external_bridge_scope=external_bridge_scope,
        checked_external_bridge_exit_conditions=external_bridge_exit_conditions,
        checked_template_count=len(packet.template_assets),
        required_formal_object_ids=formal_object_ids,
        required_asset_routes=packet.asset_paths,
        public_sample_case_ids=public_sample_case_ids,
        delivery_count=len(packet.delivery_checklist),
        stage_deliverable_count=len(packet.stage_deliverables),
        reference_profile_count=len(packet.reference_profiles),
        integration_target_count=len(packet.integration_targets),
    )


@lru_cache(maxsize=1)
def signal_foundation_integrity_report() -> SignalFoundationIntegrityReport:
    return _signal_foundation_integrity_report_from_workspace(signal_workspace_entry())


def signal_foundation_is_consistent() -> bool:
    return bool(signal_foundation_integrity_report().passes)


def _signal_external_bridge_blocks_first_usable(bridge_plan: SignalExternalBridgePlan) -> bool:
    return bool(bridge_plan.blocks_first_usable)


@lru_cache(maxsize=1)
def _signal_native_public_roundtrip_promotion_evidence() -> SignalNativeRoundtripReport:
    import hala.signal as signal_api

    return signal_api.signal_native_public_roundtrip_report(public_only=True)


def _signal_first_usable_readiness_report_from_workspace(
    workspace_entry: SignalWorkspaceEntry,
    integrity_report: SignalFoundationIntegrityReport | None = None,
    delivery_coverage: SignalDeliveryCoverage | None = None,
) -> SignalFirstUsableReadinessReport:
    packet = workspace_entry.foundation_packet
    acceptance_report = workspace_entry.acceptance_report
    integrity = signal_foundation_integrity_report() if integrity_report is None else integrity_report
    coverage = signal_delivery_coverage() if delivery_coverage is None else delivery_coverage
    bridge_plan = packet.external_bridge_plan
    native_promotion_evidence = _signal_native_public_roundtrip_promotion_evidence()
    pending_promotion_capability_ids = tuple(
        sorted(
            item.capability_id
            for item in packet.capability_commitments
            if _signal_capability_blocks_first_usable(item)
        )
    )
    # Validation-only bridge/reference lanes can remain documented after the
    # first usable promotion lands, but they should stop gating readiness once
    # the foundation policy marks them as non-blocking.
    blocking_bridge_ids = (
        (bridge_plan.bridge_id,)
        if bridge_plan.scope and _signal_external_bridge_blocks_first_usable(bridge_plan)
        else ()
    )
    missing_delivery_categories = tuple(
        category.value
        for category, field_name in _SIGNAL_REQUIRED_DELIVERY_CATEGORY_FIELDS
        if len(getattr(coverage, field_name)) == 0
    )

    blocking_reasons = []
    if not integrity.passes:
        blocking_reasons.append("foundation_integrity")
    if not acceptance_report.passed:
        blocking_reasons.append("acceptance_gates")
    if missing_delivery_categories:
        blocking_reasons.append("delivery_coverage")
    if pending_promotion_capability_ids:
        blocking_reasons.append("pending_promotions")
    if blocking_bridge_ids:
        blocking_reasons.append("external_bridges")

    return SignalFirstUsableReadinessReport(
        report_id="signal_first_usable_readiness_report",
        current_stage=packet.stage,
        target_stage=SignalStage.FIRST_USABLE,
        target_stage_focus=bridge_plan.replacement_plan,
        status="ready" if not blocking_reasons else "blocked",
        foundation_integrity_passes=integrity.passes,
        acceptance_all_passed=acceptance_report.passed,
        public_capability_count=len(packet.public_capabilities),
        internal_validation_capability_count=len(packet.internal_validation_capabilities),
        deliverable_count=len(packet.stage_deliverables),
        integration_target_count=len(packet.integration_targets),
        reference_profile_count=len(packet.reference_profiles),
        hardware_evaluation_lane_count=len(packet.hardware_evaluation_lanes),
        native_promotion_evidence=native_promotion_evidence,
        pending_promotion_capability_ids=pending_promotion_capability_ids,
        blocking_bridge_ids=blocking_bridge_ids,
        missing_delivery_categories=missing_delivery_categories,
        blocking_reasons=tuple(blocking_reasons),
    )


@lru_cache(maxsize=1)
def signal_first_usable_readiness_report() -> SignalFirstUsableReadinessReport:
    workspace_entry = signal_workspace_entry()
    integrity = _signal_foundation_integrity_report_from_workspace(workspace_entry)
    coverage = _signal_delivery_coverage_from_packet(workspace_entry.foundation_packet)
    return _signal_first_usable_readiness_report_from_workspace(
        workspace_entry,
        integrity_report=integrity,
        delivery_coverage=coverage,
    )


def signal_asset_paths() -> Tuple[str, ...]:
    return tuple(str(item) for item in _foundation_asset().get("asset_paths", ()))


def signal_public_sample_ids() -> Tuple[str, ...]:
    return tuple(case.case_id for case in signal_acceptance_suite(public_only=True))


def signal_sample_asset_registry(*, public_only: bool = False) -> Tuple[SignalSampleAssetRoute, ...]:
    """Return the frozen sample-asset registry used by formal ingestion and workflow entry points."""
    asset_ids_by_case = {case_id: asset_id for asset_id, case_id in _SIGNAL_SAMPLE_ASSET_ALIASES.items()}
    routes = []
    for case in signal_acceptance_suite(public_only=public_only):
        asset_id = asset_ids_by_case.get(case.case_id)
        if asset_id is None:
            raise KeyError(f"missing signal sample asset alias for acceptance case: {case.case_id}")
        routes.append(
            SignalSampleAssetRoute(
                asset_id=asset_id,
                case_id=case.case_id,
                asset_path=_signal_case_asset_path(case.case_id),
                commitment=(
                    SignalCommitmentLevel.PUBLIC_MAINLINE
                    if case.public
                    else SignalCommitmentLevel.INTERNAL_VALIDATION
                ),
                workflow_lanes=case.workflow_lanes,
                reference_profile=_signal_case_reference_profile(case.case_id),
                required_gates=_signal_case_required_gates(case.case_id),
                ready_message=_signal_case_ready_message(case.case_id),
            )
        )
    return tuple(routes)


def signal_sample_asset_route_find(
    asset_id_or_path: str | Path,
    *,
    public_only: bool = False,
) -> Optional[SignalSampleAssetRoute]:
    """Resolve one frozen sample-asset registry entry by alias or path."""
    requested_key = _normalize_signal_asset_key(asset_id_or_path)
    case_id = _signal_sample_asset_case_lookup().get(requested_key)
    if case_id is None:
        return None
    for route in signal_sample_asset_registry(public_only=public_only):
        if route.case_id == case_id:
            return route
    return None


def signal_reference_profiles() -> Tuple[str, ...]:
    return _reference_profiles()


def signal_load_formal_asset(
    asset_id_or_path: str | Path,
    *,
    root: str | Path | None = None,
) -> Any:
    requested_key = str(asset_id_or_path).replace("\\", "/")
    requested = Path(asset_id_or_path)
    asset_lookup = {
        "foundation_freeze_asset": _SIGNAL_RESOURCE_FILES["foundation_freeze_asset"],
        "foundation_freeze": _SIGNAL_RESOURCE_FILES["foundation_freeze"],
        "foundation_packet": _SIGNAL_RESOURCE_FILES["foundation_freeze"],
        "foundation_snapshot": _SIGNAL_RESOURCE_FILES["foundation_freeze"],
        "stage_manifest": _SIGNAL_RESOURCE_FILES["stage_manifest"],
        "teaching_sample": _SIGNAL_RESOURCE_FILES["teaching_sample"],
        "research_sample": _SIGNAL_RESOURCE_FILES["research_sample"],
        "sampling_boundary_sample": _SIGNAL_RESOURCE_FILES["sampling_boundary_sample"],
        "audio_regression_sample": _SIGNAL_RESOURCE_FILES["audio_regression_sample"],
        "acceptance_report": _SIGNAL_RESOURCE_FILES["acceptance_report"],
        "performance_profile": _SIGNAL_RESOURCE_FILES["performance_profile"],
        "workspace_entry": _SIGNAL_RESOURCE_FILES["workspace_entry"],
    }
    for case_id, asset_path in _SIGNAL_SAMPLE_ASSET_PATHS.items():
        relative = Path(asset_path)
        try:
            asset_lookup[case_id] = relative.relative_to(_SIGNAL_RESOURCE_PREFIX)
        except ValueError:
            asset_lookup[case_id] = relative

    if not requested.suffix:
        mapped = asset_lookup.get(requested_key)
        if mapped is None:
            available = ", ".join(sorted(asset_lookup))
            raise KeyError(
                f"unknown signal formal asset {requested_key!r}; available assets: {available}"
            )
        requested = mapped

    if requested.is_absolute():
        target = requested
    else:
        normalized = requested.as_posix()
        if normalized.startswith(f"{_SIGNAL_RESOURCE_PREFIX}/"):
            target = _project_root() / normalized
        else:
            asset_root = Path(root) if root is not None else signal_resource_root()
            target = asset_root / requested
    return json.loads(target.read_text(encoding="utf-8"))


def signal_external_bridge_plan() -> SignalExternalBridgePlan:
    policy = _external_bridge_policy()
    diagnostics = (
        DiagnosticRecord(
            code="HALA_SIGNAL_EXTERNAL_BRIDGE_SCOPE",
            severity=DiagnosticSeverity.WARNING,
            message="temporary external signal bridges remain limited to validation and asset migration lanes",
            context={"scope": policy.get("temporary_bridge_scope", "")},
        ),
        DiagnosticRecord(
            code="HALA_SIGNAL_EXTERNAL_BRIDGE_REPLACEMENT",
            severity=DiagnosticSeverity.INFO,
            message="native signal object and stream loader promotion is the required replacement path",
            context={"replacement_plan": policy.get("replacement_plan", "")},
        ),
        DiagnosticRecord(
            code="HALA_SIGNAL_EXTERNAL_BRIDGE_EXIT",
            severity=DiagnosticSeverity.INFO,
            message="external bridges must exit once all public assets roundtrip through the native signal packages",
            context={"exit_condition": policy.get("exit_condition", "")},
        ),
    )
    return SignalExternalBridgePlan(
        bridge_id="signal_external_format_bridge",
        active_bridge=str(policy.get("temporary_bridge_scope", "")),
        scope=_bridge_scope_items(policy),
        blocks_first_usable=bool(policy.get("blocks_first_usable", False)),
        replacement_stage=SignalStage.FIRST_USABLE,
        replacement_plan=str(policy.get("replacement_plan", "")),
        exit_conditions=(
            str(policy.get("exit_condition", "")),
            "native_signal_result_object_pack_roundtrip",
        ),
        commitment=SignalCommitmentLevel.INTERNAL_VALIDATION,
        diagnostics=diagnostics,
    )


def signal_acceptance_case_by_id(case_id: str) -> SignalAcceptanceCase:
    for case in signal_acceptance_suite():
        if case.case_id == case_id:
            return case
    raise ValueError(f"unknown signal acceptance case: {case_id}")


def signal_acceptance_case_for_asset(asset_id_or_path: str | Path) -> SignalAcceptanceCase:
    """Resolve a frozen sample asset alias or path back to its canonical acceptance case."""
    requested_key = _normalize_signal_asset_key(asset_id_or_path)
    case_id = _signal_sample_asset_case_lookup().get(requested_key)
    if case_id is None:
        available = ", ".join(
            sorted(
                set(_SIGNAL_SAMPLE_ASSET_ALIASES)
                | set(_SIGNAL_SAMPLE_ASSET_PATHS)
            )
        )
        raise KeyError(
            f"unknown signal sample asset {asset_id_or_path!r}; available sample assets: {available}"
        )
    return signal_acceptance_case_by_id(case_id)


def _signal_formal_object_id(object_id_or_route: str | Path) -> str:
    requested = str(object_id_or_route).strip().replace("\\", "/")
    routes = signal_formal_object_routes()
    if requested in routes:
        return requested

    for object_id, route in routes.items():
        if requested == route:
            return object_id

    available = ", ".join(sorted(set(routes) | set(routes.values())))
    raise KeyError(
        f"unknown signal formal object {object_id_or_route!r}; available objects and routes: {available}"
    )


def signal_load_acceptance_asset(
    asset_id_or_path: str | Path,
    *,
    source_kind: str = "stream_loader",
) -> SignalObject:
    """Build a frozen signal object from a registered sample asset alias or path."""
    case = signal_acceptance_case_for_asset(asset_id_or_path)
    return _signal_object_from_acceptance_case(case, source_kind=str(source_kind))


def signal_load_formal_object(
    asset_id_or_path: str | Path,
    object_id_or_route: str | Path,
    *,
    source_kind: str = "formal_asset",
) -> SignalObject | SignalSamplingSpecTable | SignalTimeAxisArchive | SignalUnitExplanationCard:
    """Resolve one frozen formal object from a registered sample asset alias/path and object id/route."""
    signal = signal_load_acceptance_asset(asset_id_or_path, source_kind=str(source_kind))
    return _signal_formal_object_from_signal(signal, object_id_or_route)


def _signal_formal_object_from_signal(
    signal: SignalObject,
    object_id_or_route: str | Path,
) -> SignalObject | SignalSamplingSpecTable | SignalTimeAxisArchive | SignalUnitExplanationCard:
    object_id = _signal_formal_object_id(object_id_or_route)
    if object_id == "signal_object":
        return signal
    if object_id == "sampling_spec_table":
        return signal.sampling_spec
    if object_id == "time_axis_archive":
        return signal.time_axis
    if object_id == "unit_explanation_card":
        return signal.units
    raise KeyError(f"unsupported signal formal object: {object_id_or_route!r}")


def signal_load_wav_memory(
    wav_bytes: bytes | bytearray | memoryview,
    *,
    source_kind: str = "stream_loader",
) -> SignalObject:
    """Load a wav byte stream into the frozen signal object contract."""
    blob = bytes(wav_bytes)
    if not blob:
        raise ValueError("wav_bytes must not be empty")
    return _signal_object_from_wav_bytes(
        blob,
        signal_name="wav_stream",
        source_kind=str(source_kind),
    )


def signal_load_wav_file(
    path: str | Path,
    *,
    source_kind: str = "stream_loader",
) -> SignalObject:
    """Load a wav file into the frozen signal object contract."""
    resolved = _signal_resolve_existing_file_path(path)
    return _signal_object_from_wav_bytes(
        resolved.read_bytes(),
        signal_name=resolved.name or "wav_stream",
        source_kind=str(source_kind),
    )


def signal_stream_load_file(
    path: str | Path,
    *,
    source_kind: str = "stream_loader",
) -> SignalObject:
    """Load a registered json sample asset or wav file into the frozen signal object contract."""
    requested = Path(str(path).strip())
    suffix = requested.suffix.lower()
    if suffix == ".wav":
        return signal_load_wav_file(path, source_kind=source_kind)
    if suffix == ".json":
        return signal_load_acceptance_asset(
            _signal_resolve_existing_file_path(path),
            source_kind=str(source_kind),
        )
    if not suffix:
        return signal_load_acceptance_asset(path, source_kind=str(source_kind))
    raise ValueError(f"unsupported signal stream format: {path!r}")


def signal_load_formal_object_from_stream_file(
    path: str | Path,
    object_id_or_route: str | Path,
    *,
    source_kind: str = "formal_asset",
) -> SignalObject | SignalSamplingSpecTable | SignalTimeAxisArchive | SignalUnitExplanationCard:
    """Resolve one frozen formal object from a registered json sample asset or wav file path."""
    signal = signal_stream_load_file(path, source_kind=str(source_kind))
    return _signal_formal_object_from_signal(signal, object_id_or_route)


def signal_load_formal_object_from_wav_file(
    path: str | Path,
    object_id_or_route: str | Path,
    *,
    source_kind: str = "formal_asset",
) -> SignalObject | SignalSamplingSpecTable | SignalTimeAxisArchive | SignalUnitExplanationCard:
    """Resolve one frozen formal object from a wav file path."""
    signal = signal_load_wav_file(path, source_kind=str(source_kind))
    return _signal_formal_object_from_signal(signal, object_id_or_route)


def signal_load_formal_object_from_wav_memory(
    wav_bytes: bytes | bytearray | memoryview,
    object_id_or_route: str | Path,
    *,
    source_kind: str = "formal_asset",
) -> SignalObject | SignalSamplingSpecTable | SignalTimeAxisArchive | SignalUnitExplanationCard:
    """Resolve one frozen formal object from wav bytes."""
    signal = signal_load_wav_memory(wav_bytes, source_kind=str(source_kind))
    return _signal_formal_object_from_signal(signal, object_id_or_route)


def signal_result_object_pack_for_asset(
    asset_id_or_path: str | Path,
    *,
    source_kind: str = "stream_loader",
) -> SignalResultObjectPack:
    """Build the frozen result object pack directly from a frozen sample asset alias or path."""
    signal = signal_load_acceptance_asset(asset_id_or_path, source_kind=str(source_kind))
    return signal_result_object_pack(signal)


def signal_result_object_pack_from_stream_file(
    path: str | Path,
    *,
    source_kind: str = "stream_loader",
) -> SignalResultObjectPack:
    """Build the frozen result object pack directly from a registered json sample asset or wav file."""
    signal = signal_stream_load_file(path, source_kind=str(source_kind))
    return signal_result_object_pack(signal)


def signal_result_object_pack_from_wav_file(
    path: str | Path,
    *,
    source_kind: str = "stream_loader",
) -> SignalResultObjectPack:
    """Build the frozen result object pack directly from a wav file path."""
    signal = signal_load_wav_file(path, source_kind=str(source_kind))
    return signal_result_object_pack(signal)


def signal_result_object_pack_from_wav_memory(
    wav_bytes: bytes | bytearray | memoryview,
    *,
    source_kind: str = "stream_loader",
) -> SignalResultObjectPack:
    """Build the frozen result object pack directly from wav bytes."""
    signal = signal_load_wav_memory(wav_bytes, source_kind=str(source_kind))
    return signal_result_object_pack(signal)


def signal_workspace_records_from_stream_file(
    path: str | Path,
    *,
    include_result_object_pack: bool = True,
    source_kind: str = "stream_loader",
) -> Tuple[Dict[str, Any], ...]:
    """Build the canonical workspace-record batch from a registered json sample asset or wav file."""
    signal = signal_stream_load_file(path, source_kind=str(source_kind))
    return signal_workspace_records(
        signal,
        include_result_object_pack=bool(include_result_object_pack),
    )


def signal_workspace_records_from_wav_file(
    path: str | Path,
    *,
    include_result_object_pack: bool = True,
    source_kind: str = "stream_loader",
) -> Tuple[Dict[str, Any], ...]:
    """Build the canonical workspace-record batch from a wav file path."""
    signal = signal_load_wav_file(path, source_kind=str(source_kind))
    return signal_workspace_records(
        signal,
        include_result_object_pack=bool(include_result_object_pack),
    )


def signal_workspace_records_from_wav_memory(
    wav_bytes: bytes | bytearray | memoryview,
    *,
    include_result_object_pack: bool = True,
    source_kind: str = "stream_loader",
) -> Tuple[Dict[str, Any], ...]:
    """Build the canonical workspace-record batch from wav bytes."""
    signal = signal_load_wav_memory(wav_bytes, source_kind=str(source_kind))
    return signal_workspace_records(
        signal,
        include_result_object_pack=bool(include_result_object_pack),
    )


def signal_integration_records_from_stream_file(
    path: str | Path,
    *,
    include_result_object_pack: bool = True,
    source_kind: str = "stream_loader",
    workflow_ids: Optional[Sequence[str]] = None,
) -> Tuple[SignalIntegrationRecord, ...]:
    """Project a registered json sample asset or wav file into whole-machine handoff records."""
    signal = signal_stream_load_file(path, source_kind=str(source_kind))
    return signal_integration_records(
        signal,
        include_result_object_pack=bool(include_result_object_pack),
        workflow_ids=workflow_ids,
    )


def signal_integration_records_from_wav_file(
    path: str | Path,
    *,
    include_result_object_pack: bool = True,
    source_kind: str = "stream_loader",
    workflow_ids: Optional[Sequence[str]] = None,
) -> Tuple[SignalIntegrationRecord, ...]:
    """Project a wav file into whole-machine handoff records."""
    signal = signal_load_wav_file(path, source_kind=str(source_kind))
    return signal_integration_records(
        signal,
        include_result_object_pack=bool(include_result_object_pack),
        workflow_ids=workflow_ids,
    )


def signal_integration_records_from_wav_memory(
    wav_bytes: bytes | bytearray | memoryview,
    *,
    include_result_object_pack: bool = True,
    source_kind: str = "stream_loader",
    workflow_ids: Optional[Sequence[str]] = None,
) -> Tuple[SignalIntegrationRecord, ...]:
    """Project wav bytes into whole-machine handoff records."""
    signal = signal_load_wav_memory(wav_bytes, source_kind=str(source_kind))
    return signal_integration_records(
        signal,
        include_result_object_pack=bool(include_result_object_pack),
        workflow_ids=workflow_ids,
    )


def signal_workflow_bundle_for_asset(
    asset_id_or_path: str | Path,
    workflow_id: str,
    *,
    source_kind: str = "stream_loader",
) -> SignalWorkflowBundle:
    """Build one frozen workflow bundle directly from a frozen sample asset alias or path."""
    signal = signal_load_acceptance_asset(asset_id_or_path, source_kind=str(source_kind))
    return signal_workflow_bundle(workflow_id, signal)


def signal_workflow_bundle_from_stream_file(
    path: str | Path,
    workflow_id: str,
    *,
    source_kind: str = "stream_loader",
) -> SignalWorkflowBundle:
    """Build one frozen workflow bundle directly from a registered json sample asset or wav file."""
    signal = signal_stream_load_file(path, source_kind=str(source_kind))
    return signal_workflow_bundle(workflow_id, signal)


def signal_workflow_bundle_from_wav_file(
    path: str | Path,
    workflow_id: str,
    *,
    source_kind: str = "stream_loader",
) -> SignalWorkflowBundle:
    """Build one frozen workflow bundle directly from a wav file path."""
    signal = signal_load_wav_file(path, source_kind=str(source_kind))
    return signal_workflow_bundle(workflow_id, signal)


def signal_workflow_bundle_from_wav_memory(
    wav_bytes: bytes | bytearray | memoryview,
    workflow_id: str,
    *,
    source_kind: str = "stream_loader",
) -> SignalWorkflowBundle:
    """Build one frozen workflow bundle directly from wav bytes."""
    signal = signal_load_wav_memory(wav_bytes, source_kind=str(source_kind))
    return signal_workflow_bundle(workflow_id, signal)


def signal_modeling_workflow_bundle_for_asset(
    asset_id_or_path: str | Path,
    *,
    source_kind: str = "stream_loader",
) -> SignalWorkflowBundle:
    """Build the modeling workflow bundle directly from a frozen sample asset alias or path."""
    return signal_workflow_bundle_for_asset(
        asset_id_or_path,
        "signal_object_modeling_and_sampling_boundary_confirmation",
        source_kind=source_kind,
    )


def signal_modeling_workflow_bundle_from_stream_file(
    path: str | Path,
    *,
    source_kind: str = "stream_loader",
) -> SignalWorkflowBundle:
    """Build the modeling workflow bundle directly from a registered json sample asset or wav file."""
    return signal_workflow_bundle_from_stream_file(
        path,
        "signal_object_modeling_and_sampling_boundary_confirmation",
        source_kind=source_kind,
    )


def signal_modeling_workflow_bundle_from_wav_file(
    path: str | Path,
    *,
    source_kind: str = "stream_loader",
) -> SignalWorkflowBundle:
    """Build the modeling workflow bundle directly from a wav file path."""
    return signal_workflow_bundle_from_wav_file(
        path,
        "signal_object_modeling_and_sampling_boundary_confirmation",
        source_kind=source_kind,
    )


def signal_modeling_workflow_bundle_from_wav_memory(
    wav_bytes: bytes | bytearray | memoryview,
    *,
    source_kind: str = "stream_loader",
) -> SignalWorkflowBundle:
    """Build the modeling workflow bundle directly from wav bytes."""
    return signal_workflow_bundle_from_wav_memory(
        wav_bytes,
        "signal_object_modeling_and_sampling_boundary_confirmation",
        source_kind=source_kind,
    )


def signal_ingestion_workflow_bundle_for_asset(
    asset_id_or_path: str | Path,
    *,
    source_kind: str = "stream_loader",
) -> SignalWorkflowBundle:
    """Build the ingestion workflow bundle directly from a frozen sample asset alias or path."""
    return signal_workflow_bundle_for_asset(
        asset_id_or_path,
        "data_ingestion_and_stream_format_loading",
        source_kind=source_kind,
    )


def signal_ingestion_workflow_bundle_from_stream_file(
    path: str | Path,
    *,
    source_kind: str = "stream_loader",
) -> SignalWorkflowBundle:
    """Build the ingestion workflow bundle directly from a registered json sample asset or wav file."""
    return signal_workflow_bundle_from_stream_file(
        path,
        "data_ingestion_and_stream_format_loading",
        source_kind=source_kind,
    )


def signal_ingestion_workflow_bundle_from_wav_file(
    path: str | Path,
    *,
    source_kind: str = "stream_loader",
) -> SignalWorkflowBundle:
    """Build the ingestion workflow bundle directly from a wav file path."""
    return signal_workflow_bundle_from_wav_file(
        path,
        "data_ingestion_and_stream_format_loading",
        source_kind=source_kind,
    )


def signal_ingestion_workflow_bundle_from_wav_memory(
    wav_bytes: bytes | bytearray | memoryview,
    *,
    source_kind: str = "stream_loader",
) -> SignalWorkflowBundle:
    """Build the ingestion workflow bundle directly from wav bytes."""
    return signal_workflow_bundle_from_wav_memory(
        wav_bytes,
        "data_ingestion_and_stream_format_loading",
        source_kind=source_kind,
    )


def signal_algorithm_workflow_bundle_for_asset(
    asset_id_or_path: str | Path,
    *,
    source_kind: str = "stream_loader",
) -> SignalWorkflowBundle:
    """Build the algorithm workflow bundle directly from a frozen sample asset alias or path."""
    return signal_workflow_bundle_for_asset(
        asset_id_or_path,
        "algorithm_selection_and_chain_configuration",
        source_kind=source_kind,
    )


def signal_algorithm_workflow_bundle_from_stream_file(
    path: str | Path,
    *,
    source_kind: str = "stream_loader",
) -> SignalWorkflowBundle:
    """Build the algorithm workflow bundle directly from a registered json sample asset or wav file."""
    return signal_workflow_bundle_from_stream_file(
        path,
        "algorithm_selection_and_chain_configuration",
        source_kind=source_kind,
    )


def signal_algorithm_workflow_bundle_from_wav_file(
    path: str | Path,
    *,
    source_kind: str = "stream_loader",
) -> SignalWorkflowBundle:
    """Build the algorithm workflow bundle directly from a wav file path."""
    return signal_workflow_bundle_from_wav_file(
        path,
        "algorithm_selection_and_chain_configuration",
        source_kind=source_kind,
    )


def signal_algorithm_workflow_bundle_from_wav_memory(
    wav_bytes: bytes | bytearray | memoryview,
    *,
    source_kind: str = "stream_loader",
) -> SignalWorkflowBundle:
    """Build the algorithm workflow bundle directly from wav bytes."""
    return signal_workflow_bundle_from_wav_memory(
        wav_bytes,
        "algorithm_selection_and_chain_configuration",
        source_kind=source_kind,
    )


def _signal_serialization_performance_profile_from_reports(
    case_reports: Sequence[SignalAcceptanceCaseReport],
) -> SignalSerializationPerformanceProfile:
    report_list = tuple(case_reports)
    if not report_list:
        raise ValueError("signal serialization performance profile requires at least one case report")

    byte_budget = float(
        _foundation_asset()
        .get("acceptance_thresholds", {})
        .get("performance_ceiling", {})
        .get("max_serialized_metadata_bytes", 32768.0)
    )
    serialized_metadata_bytes = tuple(
        float(_metadata_snapshot_bytes(report.to_workspace_record())) for report in report_list
    )
    max_serialized_metadata_bytes = max(serialized_metadata_bytes)
    average_serialized_metadata_bytes = sum(serialized_metadata_bytes) / len(serialized_metadata_bytes)
    serialized_metadata_baseline_ratio = (
        float(byte_budget / max_serialized_metadata_bytes)
        if max_serialized_metadata_bytes > 0.0
        else float("inf")
    )
    diagnostics = (
        DiagnosticRecord(
            code="HALA_SIGNAL_SERIALIZATION_BASELINE_READY",
            severity=DiagnosticSeverity.INFO,
            message="signal metadata serialization baseline is frozen as a deterministic byte-budget profile",
            context={
                "case_ids": [report.case.case_id for report in report_list],
                "max_serialized_metadata_bytes": max_serialized_metadata_bytes,
                "byte_budget": byte_budget,
            },
        ),
    )
    return SignalSerializationPerformanceProfile(
        profile_id="signal_serialization_baseline",
        scenario="deterministic signal metadata serialization baseline",
        workflow_id="algorithm_selection_and_chain_configuration",
        case_ids=tuple(report.case.case_id for report in report_list),
        average_serialized_metadata_bytes=average_serialized_metadata_bytes,
        max_serialized_metadata_bytes=max_serialized_metadata_bytes,
        byte_budget=byte_budget,
        serialized_metadata_baseline_ratio=serialized_metadata_baseline_ratio,
        hardware_evaluation_lanes=tuple(str(item) for item in _foundation_asset().get("hardware_evaluation_lanes", ())),
        diagnostics=diagnostics,
    )


def signal_acceptance_case_report(case: SignalAcceptanceCase) -> SignalAcceptanceCaseReport:
    started_ns = time.perf_counter_ns()
    signal = case.to_signal_object()
    workflow_bundles = tuple(signal_workflow_bundle(workflow_id, signal) for workflow_id in case.workflow_lanes)
    elapsed_ns = float(time.perf_counter_ns() - started_ns)
    gate_map = {gate.metric_id: gate for gate in signal_acceptance_gates()}

    expected_duration = (
        float(case.timestamps[-1])
        if case.timestamps
        else float(signal.time_axis.sample_count) / signal.sampling_spec.sample_rate
    )
    metrics = {
        "roundtrip_relative_error": _relative_error(case.sample_array(), signal.samples),
        "time_axis_duration_error_seconds": abs(signal.time_axis.duration_seconds - expected_duration),
        "unit_scale_error": abs(signal.units.amplitude_scale - 1.0),
        "metadata_build_ns": elapsed_ns,
    }

    diagnostics = list(signal.diagnostics)
    threshold_evaluations = []
    for bundle in workflow_bundles:
        diagnostics.extend(bundle.diagnostics)

    passed = True
    for metric_id, threshold in case.thresholds.items():
        measured_value = metrics.get(metric_id)
        gate = gate_map.get(metric_id)
        comparator = gate.comparator if gate is not None else "<="
        evaluation_passed = measured_value is not None and measured_value <= threshold
        if measured_value is None:
            threshold_evaluations.append(
                SignalThresholdEvaluation(
                    metric_id=metric_id,
                    threshold=float(threshold),
                    measured_value=None,
                    passed=False,
                    comparator=comparator,
                    gate_id="" if gate is None else gate.gate_id,
                    unit="" if gate is None else gate.unit,
                )
            )
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_SIGNAL_ACCEPTANCE_METRIC_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message=f"{case.case_id} requested a metric that is not produced by the frozen acceptance report",
                    context={"metric_id": metric_id},
                )
            )
            passed = False
            continue
        threshold_evaluations.append(
            SignalThresholdEvaluation(
                metric_id=metric_id,
                threshold=float(threshold),
                measured_value=float(measured_value),
                passed=evaluation_passed,
                comparator=comparator,
                gate_id="" if gate is None else gate.gate_id,
                unit="" if gate is None else gate.unit,
            )
        )
        if not evaluation_passed:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_SIGNAL_ACCEPTANCE_CASE_FAILED",
                    severity=DiagnosticSeverity.WARNING,
                    message=f"{case.case_id} exceeded the configured acceptance threshold",
                    context={
                        "metric_id": metric_id,
                        "measured_value": measured_value,
                        "threshold": threshold,
                    },
                )
            )
            passed = False

    diagnostics.append(
        DiagnosticRecord(
            code="HALA_SIGNAL_ACCEPTANCE_CASE_READY",
            severity=DiagnosticSeverity.INFO,
            message="signal acceptance case report is ready for frozen regression review",
            context={
                "case_id": case.case_id,
                "workflow_lane_count": len(case.workflow_lanes),
                "expected_tags": list(case.expected_tags),
                "public": case.public,
            },
        )
    )

    final_metrics = dict(metrics)
    serialized_metadata_bytes = 0.0
    for _ in range(3):
        final_metrics["serialized_metadata_bytes"] = serialized_metadata_bytes
        report = SignalAcceptanceCaseReport(
            case=case,
            signal=signal,
            workflow_bundles=workflow_bundles,
            metrics=final_metrics,
            diagnostics=tuple(diagnostics),
            passed=passed,
            threshold_evaluations=tuple(threshold_evaluations),
        )
        next_size = float(_metadata_snapshot_bytes(report.to_workspace_record()))
        if next_size == serialized_metadata_bytes:
            return report
        serialized_metadata_bytes = next_size
    final_metrics["serialized_metadata_bytes"] = serialized_metadata_bytes
    return SignalAcceptanceCaseReport(
        case=case,
        signal=signal,
        workflow_bundles=workflow_bundles,
        metrics=final_metrics,
        diagnostics=tuple(diagnostics),
        passed=passed,
    )


def signal_acceptance_report(
    cases: Optional[Sequence[SignalAcceptanceCase]] = None,
) -> SignalAcceptanceReport:
    case_list = tuple(signal_acceptance_suite() if cases is None else cases)
    if not case_list:
        raise ValueError("signal acceptance report requires at least one acceptance case")

    case_reports = tuple(signal_acceptance_case_report(case) for case in case_list)
    performance_profile = _signal_serialization_performance_profile_from_reports(case_reports)
    workflow_ids = {item.workflow_id for item in signal_workflow_contracts()}
    covered_workflows = {workflow_id for report in case_reports for workflow_id in report.case.workflow_lanes}
    average_metadata_build_ns = sum(report.metrics["metadata_build_ns"] for report in case_reports) / len(case_reports)

    metrics = {
        "formal_object_coverage_ratio": 1.0
        if all(
            report.signal.sampling_spec is not None
            and report.signal.time_axis is not None
            and report.signal.units is not None
            for report in case_reports
        )
        else 0.0,
        "required_workflow_coverage_ratio": (
            float(len(covered_workflows) / len(workflow_ids)) if workflow_ids else 1.0
        ),
        "max_roundtrip_relative_error": max(report.metrics["roundtrip_relative_error"] for report in case_reports),
        "serialized_metadata_baseline_ratio": performance_profile.serialized_metadata_baseline_ratio,
        "average_serialized_metadata_bytes": performance_profile.average_serialized_metadata_bytes,
        "max_serialized_metadata_bytes": performance_profile.max_serialized_metadata_bytes,
        "average_metadata_build_ns": average_metadata_build_ns,
    }

    evaluations = []
    diagnostics = []
    for report in case_reports:
        diagnostics.extend(report.diagnostics)
    diagnostics.extend(performance_profile.diagnostics)

    for gate in signal_acceptance_gates():
        measured_value = float(metrics[gate.metric_id])
        passed = _acceptance_comparator_passed(gate.comparator, measured_value, gate.threshold)
        evaluations.append(SignalGateEvaluation(gate=gate, measured_value=measured_value, passed=passed))
        if not passed:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_SIGNAL_ACCEPTANCE_GATE_FAILED",
                    severity=DiagnosticSeverity.WARNING,
                    message=f"{gate.gate_id} failed for the frozen signal acceptance suite",
                    context={
                        "metric_id": gate.metric_id,
                        "measured_value": measured_value,
                        "threshold": gate.threshold,
                    },
                )
            )

    diagnostics.append(
        DiagnosticRecord(
            code="HALA_SIGNAL_ACCEPTANCE_REPORT_READY",
            severity=DiagnosticSeverity.INFO,
            message="frozen signal acceptance report covers the formal objects, workflows, numerical stability and performance ceiling",
            context={
                "case_ids": [report.case.case_id for report in case_reports],
                "covered_workflows": sorted(covered_workflows),
            },
        )
    )

    return SignalAcceptanceReport(
        report_id="signal_foundation_freeze_acceptance_report",
        case_reports=case_reports,
        evaluations=tuple(evaluations),
        diagnostics=tuple(diagnostics),
        passed=all(evaluation.passed for evaluation in evaluations),
    )


def signal_teaching_sample_report() -> SignalAcceptanceCaseReport:
    return signal_acceptance_case_report(signal_acceptance_case_by_id("signal_teaching_sine_8k"))


def signal_fft_reproduction_report() -> SignalAcceptanceCaseReport:
    return signal_acceptance_case_report(signal_acceptance_case_by_id("signal_research_multitone_fft"))


def signal_audio_regression_report() -> SignalAcceptanceCaseReport:
    return signal_acceptance_case_report(signal_acceptance_case_by_id("signal_audio_comm_bpsk_burst"))


def signal_sampling_boundary_confirmation_report() -> SignalAcceptanceCaseReport:
    return signal_acceptance_case_report(signal_acceptance_case_by_id("signal_nonuniform_sensor_jitter"))


def signal_serialization_performance_profile(
    cases: Optional[Sequence[SignalAcceptanceCase]] = None,
) -> SignalSerializationPerformanceProfile:
    case_list = tuple(signal_acceptance_suite() if cases is None else cases)
    if not case_list:
        raise ValueError("signal serialization performance profile requires at least one acceptance case")
    case_reports = tuple(signal_acceptance_case_report(case) for case in case_list)
    return _signal_serialization_performance_profile_from_reports(case_reports)


def signal_pack_to_json(value: Any, *, indent: int = 2) -> str:
    return json.dumps(_plain_value(value), indent=indent, ensure_ascii=False, sort_keys=False)


def signal_write_asset(path: str | Path, value: Any, *, indent: int = 2) -> Path:
    output_path = Path(path)
    output_path.parent.mkdir(parents=True, exist_ok=True)
    output_path.write_text(signal_pack_to_json(value, indent=indent), encoding="utf-8")
    return output_path


def signal_formal_object_routes() -> Dict[str, str]:
    """Return the frozen result-pack routes for the four formal discrete-signal objects."""
    return {item.object_id: item.asset_path for item in signal_formal_objects()}


def _signal_formal_object_routes() -> Dict[str, str]:
    return signal_formal_object_routes()


def _signal_sample_asset_summary(report: SignalAcceptanceCaseReport) -> Dict[str, Any]:
    case = report.case
    signal = report.signal
    foundation_packet = signal_foundation_packet()
    sample_asset_path = _signal_case_asset_path(case.case_id)
    cache_pack = next(
        (bundle.spectrum_cache_pack for bundle in report.workflow_bundles if bundle.spectrum_cache_pack is not None),
        None,
    )
    frequency_bin_count = int(len(cache_pack.frequency_axis)) if cache_pack and cache_pack.frequency_axis is not None else 0
    metric_keys = (
        "roundtrip_relative_error",
        "time_axis_duration_error_seconds",
        "unit_scale_error",
        "serialized_metadata_bytes",
    )
    acceptance_metrics = {
        key: float(report.metrics[key])
        for key in metric_keys
        if key in report.metrics
    }
    workflow_contracts = [
        {
            "workflow_id": bundle.workflow_id,
            "display_name": bundle.display_name,
            "integration_targets": list(bundle.integration_targets),
            "result_object_pack_route": bundle.result_object_pack.asset_path,
            "spectrum_cache_pack_route": (
                bundle.spectrum_cache_pack.asset_path if bundle.spectrum_cache_pack is not None else None
            ),
        }
        for bundle in report.workflow_bundles
    ]
    threshold_evaluations = [
        {
            "metric_id": evaluation.metric_id,
            "threshold": float(evaluation.threshold),
            "measured_value": (
                None if evaluation.measured_value is None else float(evaluation.measured_value)
            ),
            "passed": bool(evaluation.passed),
            "comparator": evaluation.comparator,
            "gate_id": evaluation.gate_id,
            "unit": evaluation.unit,
        }
        for evaluation in report.threshold_evaluations
    ]
    return {
        "sample_pack_id": case.case_id,
        "stage": case.stage,
        "version_tag": HALA_SIGNAL_OBJECT_VERSION_TAG,
        "schema_version": HALA_SIGNAL_OBJECT_SCHEMA_VERSION,
        "scenario": case.scenario,
        "reference_profile": _signal_case_reference_profile(case.case_id),
        "public": case.public,
        "passed": report.passed,
        "expected_tags": list(case.expected_tags),
        "workflow_ids": list(case.workflow_lanes),
        "workflow_contracts": workflow_contracts,
        "formal_object_routes": _signal_formal_object_routes(),
        "stage_manifest_asset": _signal_resource_file_path("stage_manifest"),
        "signal_summary": {
            "domain": signal.domain,
            "sample_rate": float(signal.sampling_spec.sample_rate),
            "sample_count": int(signal.time_axis.sample_count),
            "sample_preview": [float(value) for value in signal.samples.reshape(-1)[:8]],
            "channel_layout": signal.sampling_spec.channel_layout,
            "amplitude_unit": signal.units.amplitude_unit,
            "frequency_bin_count": frequency_bin_count,
        },
        "result_object_pack_route": report.workflow_bundles[0].result_object_pack.asset_path
        if report.workflow_bundles
        else "signal_link_result_object_pack/discrete_signal_object",
        "spectrum_cache_pack_route": cache_pack.asset_path
        if cache_pack is not None
        else "spectrum_timefreq_cache_pack/discrete_signal_object",
        "acceptance_metrics": acceptance_metrics,
        "required_gate_ids": list(_signal_case_required_gates(case.case_id)),
        "threshold_evaluations": threshold_evaluations,
        "integration_targets": list(foundation_packet.integration_targets),
        "supported_role_ids": [item.role_id for item in foundation_packet.user_role_profiles],
        "delivery_ids": list(
            _signal_delivery_ids_for_asset_path(
                foundation_packet,
                sample_asset_path,
            )
        ),
        "diagnostics": [
            {
                "code": "HALA_SIGNAL_SAMPLE_READY",
                "severity": "info",
                "message": _signal_case_ready_message(case.case_id),
                "context": {"case_id": case.case_id},
            }
        ],
    }


def _signal_acceptance_report_summary(report: SignalAcceptanceReport) -> Dict[str, Any]:
    threshold_profile = signal_acceptance_threshold_profile()
    return {
        "report_id": report.report_id,
        "stage": SignalStage.FOUNDATION_FREEZE.value,
        "version_tag": HALA_SIGNAL_OBJECT_VERSION_TAG,
        "schema_version": HALA_SIGNAL_OBJECT_SCHEMA_VERSION,
        "passed": report.passed,
        "case_assets": [_signal_case_asset_path(item.case.case_id) for item in report.case_reports],
        "case_results": [
            {
                "case_id": case_report.case.case_id,
                "asset_path": _signal_case_asset_path(case_report.case.case_id),
                "reference_profile": _signal_case_reference_profile(case_report.case.case_id),
                "public": case_report.case.public,
                "passed": case_report.passed,
                "workflow_ids": list(case_report.case.workflow_lanes),
                "expected_tags": list(case_report.case.expected_tags),
                "acceptance_metrics": {
                    key: float(value)
                    for key, value in case_report.metrics.items()
                    if key != "metadata_build_ns"
                },
                "threshold_evaluations": [
                    {
                        "metric_id": evaluation.metric_id,
                        "threshold": float(evaluation.threshold),
                        "measured_value": (
                            None if evaluation.measured_value is None else float(evaluation.measured_value)
                        ),
                        "passed": bool(evaluation.passed),
                        "comparator": evaluation.comparator,
                        "gate_id": evaluation.gate_id,
                        "unit": evaluation.unit,
                    }
                    for evaluation in case_report.threshold_evaluations
                ],
            }
            for case_report in report.case_reports
        ],
        "gate_values": [
            {
                "gate_id": evaluation.gate.gate_id,
                "metric_id": evaluation.gate.metric_id,
                "measured_value": float(evaluation.measured_value),
                "passed": bool(evaluation.passed),
                "threshold": float(evaluation.gate.threshold),
                "comparator": evaluation.gate.comparator,
                "unit": evaluation.gate.unit,
            }
            for evaluation in report.evaluations
        ],
        "threshold_profile": threshold_profile.to_dict(),
        "hardware_evaluation_lanes": list(threshold_profile.hardware_evaluation_lanes),
        "performance_profile_asset": _signal_resource_file_path("performance_profile"),
        "diagnostics": [
            {
                "code": "HALA_SIGNAL_ACCEPTANCE_REPORT_READY",
                "severity": "info",
                "message": "frozen signal acceptance report confirms functional completeness, numerical stability and metadata serialization ceiling",
                "context": {
                    "public_case_count": sum(1 for item in report.case_reports if item.case.public),
                    "all_gates_passed": report.passed,
                },
            }
        ],
    }


def _signal_performance_profile_summary(profile: SignalSerializationPerformanceProfile) -> Dict[str, Any]:
    return {
        "profile_id": profile.profile_id,
        "stage": SignalStage.FOUNDATION_FREEZE.value,
        "version_tag": HALA_SIGNAL_OBJECT_VERSION_TAG,
        "schema_version": HALA_SIGNAL_OBJECT_SCHEMA_VERSION,
        "scenario": profile.scenario,
        "workflow_id": profile.workflow_id,
        "case_ids": list(profile.case_ids),
        "average_serialized_metadata_bytes": float(profile.average_serialized_metadata_bytes),
        "max_serialized_metadata_bytes": float(profile.max_serialized_metadata_bytes),
        "byte_budget": float(profile.byte_budget),
        "serialized_metadata_baseline_ratio": float(profile.serialized_metadata_baseline_ratio),
        "hardware_evaluation_lanes": list(profile.hardware_evaluation_lanes),
        "diagnostics": [
            {
                "code": "HALA_SIGNAL_SERIALIZATION_BASELINE_READY",
                "severity": "info",
                "message": "signal metadata serialization baseline is frozen as a deterministic byte-budget profile",
                "context": {
                    "max_serialized_metadata_bytes": float(profile.max_serialized_metadata_bytes),
                    "byte_budget": float(profile.byte_budget),
                },
            }
        ],
    }


def _signal_foundation_freeze_summary_from_packet(packet: SignalFoundationPacket) -> Dict[str, Any]:
    delivery_coverage = _signal_delivery_coverage_from_packet(packet)
    return {
        "packet": packet.packet,
        "stage": packet.stage.value,
        "version_tag": packet.version_tag,
        "schema_version": HALA_SIGNAL_OBJECT_SCHEMA_VERSION,
        "formal_object_ids": [item.object_id for item in packet.formal_objects],
        "workflow_ids": [item.workflow_id for item in packet.workflows],
        "acceptance_gate_ids": [item.gate_id for item in packet.acceptance_gates],
        "template_asset_ids": [item.template_id for item in packet.template_assets],
        "stage_deliverable_ids": [item.deliverable_id for item in packet.stage_deliverables],
        "capability_contract_ids": [item.capability_id for item in packet.capability_commitments],
        "relationship_ids": [item.relationship_id for item in packet.relationship_contracts],
        "delivery_ids": [item.delivery_id for item in packet.delivery_checklist],
        "user_role_ids": [item.role_id for item in packet.user_role_profiles],
        "public_capabilities": list(packet.public_capabilities),
        "internal_validation_capabilities": list(packet.internal_validation_capabilities),
        "integration_targets": list(packet.integration_targets),
        "asset_paths": list(packet.asset_paths),
        "reference_profiles": list(packet.reference_profiles),
        "delivery_coverage": delivery_coverage.to_dict(),
        "stage_manifest_asset": _signal_resource_file_path("stage_manifest"),
        "diagnostics": [
            {
                "code": "HALA_SIGNAL_FOUNDATION_FROZEN",
                "severity": "info",
                "message": "discrete signal representation freezes the four formal objects, the acceptance gate set and the whole-machine workspace route",
                "context": {
                    "workspace_entry_asset": _signal_resource_file_path("workspace_entry"),
                    "ready_delivery_categories": [
                        item.category.value for item in packet.delivery_checklist if item.ready
                    ],
                },
            }
        ],
    }


def _signal_foundation_freeze_summary() -> Dict[str, Any]:
    return _signal_foundation_freeze_summary_from_packet(signal_foundation_packet())


def _signal_public_sample_workspace_record_batches(
    sample_reports: Sequence[SignalAcceptanceCaseReport],
) -> Tuple[Dict[str, Any], ...]:
    expected_case_ids = tuple(report.case.case_id for report in sample_reports)
    batches = signal_public_sample_workspace_record_batches()
    runtime_case_ids = tuple(batch["case_id"] for batch in batches)
    if runtime_case_ids != expected_case_ids:
        raise ValueError(
            "public sample workspace-record batches no longer match the acceptance report order"
        )
    return batches


def _signal_workspace_entry_summary(entry: SignalWorkspaceEntry) -> Dict[str, Any]:
    delivery_coverage = _signal_delivery_coverage_from_packet(entry.foundation_packet)
    integrity_report = _signal_foundation_integrity_report_from_workspace(entry)
    readiness_report = _signal_first_usable_readiness_report_from_workspace(
        entry,
        integrity_report=integrity_report,
        delivery_coverage=delivery_coverage,
    )
    public_sample_workspace_record_batches = _signal_public_sample_workspace_record_batches(
        entry.public_sample_reports
    )
    native_source_contract_snapshot = signal_native_source_contract_snapshot()
    return {
        "entry_id": entry.entry_id,
        "stage": entry.stage.value,
        "version_tag": HALA_SIGNAL_OBJECT_VERSION_TAG,
        "schema_version": HALA_SIGNAL_OBJECT_SCHEMA_VERSION,
        "foundation_freeze_asset": _signal_resource_file_path("foundation_freeze"),
        "stage_manifest_asset": _signal_resource_file_path("stage_manifest"),
        "acceptance_report_asset": _signal_resource_file_path("acceptance_report"),
        "public_sample_assets": [
            _signal_case_asset_path(report.case.case_id)
            for report in entry.public_sample_reports
        ],
        "public_sample_case_ids": [report.case.case_id for report in entry.public_sample_reports],
        "public_sample_workspace_record_batches": _plain_value(public_sample_workspace_record_batches),
        "performance_profile_asset": _signal_resource_file_path("performance_profile"),
        "native_contract_surface": entry.native_contract_surface.to_dict(),
        "native_asset_route_surface": entry.native_asset_route_surface.to_dict(),
        "native_promotion_helper_surface": signal_native_promotion_helper_surface().to_dict(),
        "native_source_contract_snapshot": _plain_value(native_source_contract_snapshot),
        "external_bridge_plan": entry.foundation_packet.external_bridge_plan.to_dict(),
        "shared_foundation_alignment": dict(entry.foundation_packet.shared_foundation_alignment),
        "formal_object_routes": _signal_formal_object_routes(),
        "workflow_ids": [item.workflow_id for item in entry.foundation_packet.workflows],
        "reference_profiles": list(entry.foundation_packet.reference_profiles),
        "integration_targets": list(entry.integration_targets),
        "delivery_ids": [item.delivery_id for item in entry.foundation_packet.delivery_checklist],
        "user_role_ids": [item.role_id for item in entry.foundation_packet.user_role_profiles],
        "delivery_coverage": delivery_coverage.to_dict(),
        "foundation_integrity_report": integrity_report.to_dict(),
        "first_usable_readiness_report": readiness_report.to_dict(),
        "diagnostics": [
            {
                "code": "HALA_SIGNAL_WORKSPACE_ENTRY_FROZEN",
                "severity": "info",
                "message": "discrete signal workspace entry is frozen for desktop shell, task scheduler and project routing",
                "context": {
                    "public_sample_count": len(entry.public_sample_reports),
                    "acceptance_report_asset": _signal_resource_file_path("acceptance_report"),
                    "native_contract_export_count": len(entry.native_contract_surface.required_exports),
                    "native_source_contract_section_count": len(native_source_contract_snapshot),
                    "shared_foundation_alignment_count": len(
                        entry.foundation_packet.shared_foundation_alignment
                    ),
                    "ready_delivery_count": sum(
                        1 for item in entry.foundation_packet.delivery_checklist if item.ready
                    ),
                    "foundation_integrity_passes": integrity_report.passes,
                    "first_usable_status": readiness_report.status,
                },
            }
        ],
    }


def _signal_workspace_entry_from_artifacts(
    foundation_packet: SignalFoundationPacket,
    acceptance_report: SignalAcceptanceReport,
    performance_profile: SignalSerializationPerformanceProfile,
) -> SignalWorkspaceEntry:
    public_sample_reports = tuple(report for report in acceptance_report.case_reports if report.case.public)
    native_contract_surface = signal_native_contract_surface()
    native_asset_route_surface = signal_native_asset_route_surface()
    diagnostics = list(foundation_packet.diagnostics)
    diagnostics.extend(acceptance_report.diagnostics)
    diagnostics.extend(performance_profile.diagnostics)
    diagnostics.extend(native_contract_surface.diagnostics)
    diagnostics.extend(native_asset_route_surface.diagnostics)
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_SIGNAL_WORKSPACE_ENTRY_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="discrete signal workspace entry is ready for desktop shell, task scheduler and project routing",
            context={
                "public_sample_case_ids": [report.case.case_id for report in public_sample_reports],
                "integration_targets": list(foundation_packet.integration_targets),
                "delivery_ids": [item.delivery_id for item in foundation_packet.delivery_checklist],
                "native_contract_export_count": len(native_contract_surface.required_exports),
                "native_wire_version": native_asset_route_surface.wire_version,
            },
        )
    )
    return SignalWorkspaceEntry(
        entry_id="workspace_entry.discrete_signal_representation",
        stage=foundation_packet.stage,
        foundation_packet=foundation_packet,
        acceptance_report=acceptance_report,
        public_sample_reports=public_sample_reports,
        performance_profile=performance_profile,
        native_contract_surface=native_contract_surface,
        native_asset_route_surface=native_asset_route_surface,
        integration_targets=foundation_packet.integration_targets,
        diagnostics=tuple(diagnostics),
    )


def _signal_foundation_manifest_payload(
    foundation_packet: SignalFoundationPacket,
    workspace_entry: SignalWorkspaceEntry,
) -> Dict[str, Any]:
    delivery_coverage = _signal_delivery_coverage_from_packet(foundation_packet)
    integrity_report = _signal_foundation_integrity_report_from_workspace(workspace_entry)
    readiness_report = _signal_first_usable_readiness_report_from_workspace(
        workspace_entry,
        integrity_report=integrity_report,
        delivery_coverage=delivery_coverage,
    )
    native_source_contract_snapshot = signal_native_source_contract_snapshot()
    manifest = dict(_foundation_asset())
    legacy_internal_validation_capabilities = manifest.pop("internal_validation_only_capabilities", None)
    if "internal_validation_capabilities" not in manifest:
        manifest["internal_validation_capabilities"] = list(
            legacy_internal_validation_capabilities or foundation_packet.internal_validation_capabilities
        )
    manifest.update(
        {
            "foundation_freeze": _plain_value(foundation_packet),
            "acceptance_report": _signal_acceptance_report_summary(workspace_entry.acceptance_report),
            "performance_profile": _signal_performance_profile_summary(workspace_entry.performance_profile),
            "native_contract_surface": workspace_entry.native_contract_surface.to_dict(),
            "native_asset_route_surface": workspace_entry.native_asset_route_surface.to_dict(),
            "native_promotion_helper_surface": signal_native_promotion_helper_surface().to_dict(),
            "native_source_contract_snapshot": _plain_value(native_source_contract_snapshot),
            "external_bridge_plan": foundation_packet.external_bridge_plan.to_dict(),
            "workspace_entry": _signal_workspace_entry_summary(workspace_entry),
            "public_sample_reports": [
                _signal_sample_asset_summary(report)
                for report in workspace_entry.public_sample_reports
            ],
            "stage_deliverables": _plain_value(foundation_packet.stage_deliverables),
            "delivery_coverage": _plain_value(delivery_coverage),
            "foundation_integrity_report": _plain_value(integrity_report),
            "first_usable_readiness_report": _plain_value(readiness_report),
            "stage_manifest_asset": _signal_resource_file_path("stage_manifest"),
            "diagnostics": [
                {
                    "code": "HALA_SIGNAL_STAGE_MANIFEST_READY",
                    "severity": "info",
                    "message": "signal foundation stage manifest freezes public commitments, validation-only lanes and the whole-machine entry checklist",
                    "context": {
                    "public_capability_count": len(foundation_packet.public_capabilities),
                    "internal_validation_capability_count": len(
                        foundation_packet.internal_validation_capabilities
                    ),
                    "native_contract_export_count": len(
                        workspace_entry.native_contract_surface.required_exports
                    ),
                    "native_source_contract_section_count": len(native_source_contract_snapshot),
                    "foundation_integrity_passes": integrity_report.passes,
                    "first_usable_status": readiness_report.status,
                    "stage_deliverable_ids": [
                        item.deliverable_id for item in foundation_packet.stage_deliverables
                    ],
                    },
                }
            ],
        }
    )
    return manifest


def signal_foundation_manifest() -> Dict[str, Any]:
    workspace_entry = signal_workspace_entry()
    return _signal_foundation_manifest_payload(workspace_entry.foundation_packet, workspace_entry)


def signal_write_foundation_assets(root: str | Path | None = None) -> Tuple[Path, ...]:
    asset_root = Path(root) if root is not None else signal_resource_root()
    workspace_entry = signal_workspace_entry()
    foundation_packet = workspace_entry.foundation_packet
    acceptance_report = workspace_entry.acceptance_report
    performance_profile = workspace_entry.performance_profile
    sample_reports = {report.case.case_id: report for report in acceptance_report.case_reports}
    assets = (
        ("foundation_freeze_asset", _foundation_asset()),
        ("foundation_freeze", _signal_foundation_freeze_summary_from_packet(foundation_packet)),
        ("stage_manifest", _signal_foundation_manifest_payload(foundation_packet, workspace_entry)),
        ("teaching_sample", _signal_sample_asset_summary(sample_reports["signal_teaching_sine_8k"])),
        ("research_sample", _signal_sample_asset_summary(sample_reports["signal_research_multitone_fft"])),
        (
            "sampling_boundary_sample",
            _signal_sample_asset_summary(sample_reports["signal_nonuniform_sensor_jitter"]),
        ),
        (
            "audio_regression_sample",
            _signal_sample_asset_summary(sample_reports["signal_audio_comm_bpsk_burst"]),
        ),
        ("acceptance_report", _signal_acceptance_report_summary(acceptance_report)),
        ("performance_profile", _signal_performance_profile_summary(performance_profile)),
        ("workspace_entry", _signal_workspace_entry_summary(workspace_entry)),
    )
    written_paths = []
    for asset_id, payload in assets:
        written_paths.append(signal_write_asset(asset_root / _SIGNAL_RESOURCE_FILES[asset_id], payload))
    # Workspace and stage manifest summaries both embed integrity views that
    # depend on the currently shipped copies of these two assets. Refresh them
    # against the newly written JSON until the generated bundle reaches a fixed
    # point, keeping a single call deterministic for downstream asset checks.
    for _ in range(4):
        comparison = signal_compare_generated_to_shipped_assets()
        if comparison == {"added": [], "removed": [], "changed": []}:
            break
        generated = signal_generated_assets()
        for asset_id in ("workspace_entry", "stage_manifest"):
            written_paths.append(
                signal_write_asset(
                    asset_root / _SIGNAL_RESOURCE_FILES[asset_id],
                    generated[asset_id],
                )
            )
    return tuple(written_paths)


def signal_generated_assets() -> Dict[str, Any]:
    workspace_entry = signal_workspace_entry()
    foundation_packet = workspace_entry.foundation_packet
    acceptance_report = workspace_entry.acceptance_report
    performance_profile = workspace_entry.performance_profile
    sample_reports = {report.case.case_id: report for report in acceptance_report.case_reports}

    return {
        "foundation_freeze_asset": _plain_value(_foundation_asset()),
        "foundation_freeze": _plain_value(
            _signal_foundation_freeze_summary_from_packet(foundation_packet)
        ),
        "stage_manifest": _plain_value(
            _signal_foundation_manifest_payload(foundation_packet, workspace_entry)
        ),
        "teaching_sample": _plain_value(
            _signal_sample_asset_summary(sample_reports["signal_teaching_sine_8k"])
        ),
        "research_sample": _plain_value(
            _signal_sample_asset_summary(sample_reports["signal_research_multitone_fft"])
        ),
        "sampling_boundary_sample": _plain_value(
            _signal_sample_asset_summary(sample_reports["signal_nonuniform_sensor_jitter"])
        ),
        "audio_regression_sample": _plain_value(
            _signal_sample_asset_summary(sample_reports["signal_audio_comm_bpsk_burst"])
        ),
        "acceptance_report": _plain_value(_signal_acceptance_report_summary(acceptance_report)),
        "performance_profile": _plain_value(_signal_performance_profile_summary(performance_profile)),
        "workspace_entry": _plain_value(_signal_workspace_entry_summary(workspace_entry)),
    }


def signal_compare_generated_to_shipped_assets() -> Dict[str, Any]:
    from .assets import signal_assets, signal_compare_assets

    return signal_compare_assets(signal_assets(), signal_generated_assets())


def signal_workspace_entry() -> SignalWorkspaceEntry:
    foundation_packet = signal_foundation_packet()
    acceptance_report = signal_acceptance_report()
    performance_profile = _signal_serialization_performance_profile_from_reports(acceptance_report.case_reports)
    return _signal_workspace_entry_from_artifacts(
        foundation_packet,
        acceptance_report,
        performance_profile,
    )


def signal_foundation_packet() -> SignalFoundationPacket:
    asset = _foundation_asset()
    surface_packet = python_surface_backend_packet("signal", _SIGNAL_PUBLIC_OPERATIONS)
    bridge_plan = signal_external_bridge_plan()
    threshold_profile = signal_acceptance_threshold_profile()
    shared_alignment = signal_shared_foundation_alignment()
    stage_deliverables = signal_stage_deliverables()
    capability_commitments = signal_capability_commitments()
    relationship_contracts = signal_relationship_contracts()
    delivery_checklist = signal_delivery_checklist()
    user_role_profiles = signal_user_role_profiles()
    diagnostics = list(surface_packet.diagnostics)
    diagnostics.extend(bridge_plan.diagnostics)
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_SIGNAL_FOUNDATION_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="discrete signal representation freezes the four formal objects and the whole-machine integration routes",
            context={
                "formal_objects": [item.object_id for item in signal_formal_objects()],
                "integration_targets": list(asset.get("integration_targets", ())),
            },
        )
    )
    diagnostics.extend(
        (
            DiagnosticRecord(
                code="HALA_SIGNAL_CAPABILITY_COMMITMENTS_READY",
                severity=DiagnosticSeverity.INFO,
                message="signal capability commitments distinguish public mainline contracts from validation-only lanes",
                context={
                    "public_commitment_count": sum(
                        1
                        for item in capability_commitments
                        if item.commitment == SignalCommitmentLevel.PUBLIC_MAINLINE
                    ),
                    "internal_commitment_count": sum(
                        1
                        for item in capability_commitments
                        if item.commitment == SignalCommitmentLevel.INTERNAL_VALIDATION
                    ),
                },
            ),
            DiagnosticRecord(
                code="HALA_SIGNAL_RELATIONSHIP_MATRIX_READY",
                severity=DiagnosticSeverity.INFO,
                message="signal relationship matrix freezes workflow, reference and shared-foundation dependencies",
                context={
                    "relationship_ids": [item.relationship_id for item in relationship_contracts],
                },
            ),
            DiagnosticRecord(
                code="HALA_SIGNAL_DELIVERY_CHECKLIST_READY",
                severity=DiagnosticSeverity.INFO,
                message="signal delivery checklist freezes functional, performance, diagnostic, documentation, template and public-sample evidence",
                context={
                    "delivery_ids": [item.delivery_id for item in delivery_checklist],
                },
            ),
            DiagnosticRecord(
                code="HALA_SIGNAL_STAGE_DELIVERABLES_READY",
                severity=DiagnosticSeverity.INFO,
                message="signal foundation stage deliverables freeze the formal handoff checklist for function, performance, diagnostics, documentation, templates, samples and workspace entry",
                context={
                    "stage_deliverable_ids": [item.deliverable_id for item in stage_deliverables],
                },
            ),
            DiagnosticRecord(
                code="HALA_SIGNAL_ROLE_PROFILES_READY",
                severity=DiagnosticSeverity.INFO,
                message="signal role profiles freeze how algorithm engineers and application researchers consume the contracts",
                context={
                    "role_ids": [item.role_id for item in user_role_profiles],
                },
            ),
        )
    )
    diagnostics.extend(
        (
            DiagnosticRecord(
                code="HALA_SIGNAL_REFERENCE_MATLAB_SPT",
                severity=DiagnosticSeverity.INFO,
                message="MATLAB Signal Processing Toolbox is used as a workflow organization reference only",
                context={"reference_profile": "matlab_signal_processing_workflow_reference"},
            ),
            DiagnosticRecord(
                code="HALA_SIGNAL_REFERENCE_COMM_TOOLBOX",
                severity=DiagnosticSeverity.INFO,
                message="MATLAB Communications Toolbox defines result interpretation and capability thresholds only",
                context={"reference_profile": "communications_toolbox_result_interpretation_reference"},
            ),
            DiagnosticRecord(
                code="HALA_SIGNAL_REFERENCE_GNURADIO",
                severity=DiagnosticSeverity.INFO,
                message="GNU Radio is used as a stream template and migration threshold reference only",
                context={"reference_profile": "gnuradio_stream_template_reference"},
            ),
        )
    )

    return SignalFoundationPacket(
        packet=str(asset["packet"]),
        stage=SignalStage(str(asset["stage"])),
        surface_packet=surface_packet,
        public_capabilities=tuple(str(item) for item in asset.get("public_capabilities", ())),
        internal_validation_capabilities=_internal_validation_capabilities_from_asset(asset),
        formal_objects=signal_formal_objects(),
        workflows=signal_workflow_contracts(),
        acceptance_gates=signal_acceptance_gates(),
        acceptance_cases=signal_acceptance_suite(),
        template_assets=signal_template_assets(),
        stage_deliverables=stage_deliverables,
        capability_commitments=capability_commitments,
        relationship_contracts=relationship_contracts,
        delivery_checklist=delivery_checklist,
        user_role_profiles=user_role_profiles,
        acceptance_thresholds=threshold_profile.to_dict(),
        asset_paths=signal_asset_paths(),
        integration_targets=tuple(str(item) for item in asset.get("integration_targets", ())),
        reference_profiles=signal_reference_profiles(),
        shared_foundation_alignment={
            item.alignment_key: item.alignment_value for item in shared_alignment
        },
        hardware_evaluation_lanes=threshold_profile.hardware_evaluation_lanes,
        external_bridge_plan=bridge_plan,
        external_bridge_policy=_external_bridge_policy(),
        diagnostics=tuple(diagnostics),
    )


__all__ = [
    "HALA_SIGNAL_FOUNDATION_PACKET",
    "HALA_SIGNAL_OBJECT_SCHEMA_VERSION",
    "HALA_SIGNAL_OBJECT_VERSION_TAG",
    "SignalAcceptanceCase",
    "SignalAcceptanceCaseReport",
    "SignalAcceptanceGate",
    "SignalAcceptanceReport",
    "SignalAcceptanceThresholdProfile",
    "SignalNativeFoundationParityReport",
    "SignalNativeRoundtripCaseReport",
    "SignalNativeRoundtripReport",
    "SignalThresholdEvaluation",
    "SignalCapabilityCommitment",
    "SignalCapabilityDisposition",
    "SignalCommitmentLevel",
    "SignalDeliveryCoverage",
    "SignalDeliveryCategory",
    "SignalDeliveryChecklistItem",
    "SignalExternalBridgePlan",
    "SignalNativeAssetRouteSurface",
    "SignalNativeContractSurface",
    "SignalNativePromotionHelperSurface",
    "SignalFirstUsableReadinessReport",
    "SignalFoundationPacket",
    "SignalFoundationIntegrityReport",
    "SignalFormalObject",
    "SignalGateDimension",
    "SignalGateEvaluation",
    "SignalIntegrationRecord",
    "SignalObject",
    "SignalResultObjectPack",
    "SignalRelationshipContract",
    "SignalRelationshipType",
    "SignalSamplingSpecTable",
    "SignalSampleAssetRoute",
    "SignalSerializationPerformanceProfile",
    "SignalSharedFoundationAlignment",
    "SignalSpectrumCachePack",
    "SignalStageDeliverable",
    "SignalStage",
    "SignalTemplateAsset",
    "SignalTimeAxisArchive",
    "SignalUnitExplanationCard",
    "SignalUserRoleMode",
    "SignalUserRoleProfile",
    "SignalWorkspaceEntry",
    "SignalWorkflowBundle",
    "SignalWorkflowContract",
    "signal_acceptance_case_by_id",
    "signal_acceptance_case_for_asset",
    "signal_acceptance_case_report",
    "signal_acceptance_gates",
    "signal_acceptance_report",
    "signal_acceptance_threshold_profile",
    "signal_acceptance_suite",
    "signal_algorithm_workflow_bundle",
    "signal_asset_paths",
    "signal_audio_regression_report",
    "signal_capability_commitment",
    "signal_capability_commitments",
    "signal_delivery_coverage",
    "signal_delivery_checklist",
    "signal_delivery_checklist_item",
    "signal_external_bridge_plan",
    "signal_fft_reproduction_report",
    "signal_formal_object_routes",
    "signal_formal_objects",
    "signal_foundation_manifest",
    "signal_foundation_integrity_report",
    "signal_foundation_is_consistent",
    "signal_foundation_packet",
    "signal_first_usable_readiness_report",
    "signal_ingestion_workflow_bundle",
    "signal_hardware_evaluation_lanes",
    "signal_integration_records",
    "signal_integration_records_for_asset",
    "signal_integration_records_from_stream_file",
    "signal_integration_records_from_wav_file",
    "signal_integration_records_from_wav_memory",
    "signal_internal_validation_capabilities",
    "signal_load_acceptance_asset",
    "signal_load_formal_object",
    "signal_modeling_workflow_bundle",
    "signal_native_asset_route_surface",
    "signal_native_contract_surface",
    "signal_native_promotion_helper_surface",
    "signal_native_source_contract_snapshot",
    "signal_object",
    "signal_pack_to_json",
    "signal_public_capabilities",
    "signal_public_sample_integration_record_batches",
    "signal_public_sample_workspace_record_batches",
    "signal_public_sample_ids",
    "signal_sample_asset_registry",
    "signal_sample_asset_route_find",
    "signal_reference_profiles",
    "signal_relationship_contract",
    "signal_relationship_contracts",
    "signal_resource_root",
    "signal_result_object_pack_for_asset",
    "signal_result_object_pack",
    "signal_workspace_records",
    "signal_workflow_bundle_for_asset",
    "signal_shared_foundation_alignment",
    "signal_sampling_spec_table",
    "signal_sampling_boundary_confirmation_report",
    "signal_serialization_performance_profile",
    "signal_spectrum_cache_pack",
    "signal_stage_deliverable",
    "signal_stage_deliverables",
    "signal_teaching_sample_report",
    "signal_template_assets",
    "signal_time_axis_archive",
    "signal_unit_explanation_card",
    "signal_user_role_profile",
    "signal_user_role_profiles",
    "signal_load_formal_asset",
    "signal_modeling_workflow_bundle_for_asset",
    "signal_ingestion_workflow_bundle_for_asset",
    "signal_algorithm_workflow_bundle_for_asset",
    "signal_compare_generated_to_shipped_assets",
    "signal_generated_assets",
    "signal_write_asset",
    "signal_write_foundation_assets",
    "signal_workspace_entry",
    "signal_workflow_bundle",
    "signal_workflow_contracts",
    "signal_workspace_records_for_asset",
]
