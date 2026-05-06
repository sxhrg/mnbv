from __future__ import annotations

from dataclasses import dataclass, field, is_dataclass
from datetime import datetime, timezone
from hashlib import sha256
import json
from pathlib import Path
from time import perf_counter
from typing import Any, Dict, List, Mapping, Optional, Sequence, Union

import numpy as np

from hala.control.analysis import dcgain, is_stable, poles, zeros
from hala.control.core import StateSpace, TransferFunction
from hala.control.freqresp import bode, freqresp


WORKFLOW_MODEL_BOUNDARY = "control_object_model_boundary_confirm"
WORKFLOW_IDENTIFICATION_PREP = "object_loading_identification_data_prepare"
WORKFLOW_TUNING_CONFIG = "controller_selection_tuning_config"

RESULT_OBJECT_PACKAGE = "control_identification_result_object_package"
TUNING_CACHE_PACKAGE = "tuning_closed_loop_cache_package"
REGRESSION_SAMPLE_PACKAGE = "bench_regression_sample_package"

FORMAL_OBJECT_SCHEMA = "hala.control.classic"
FORMAL_PACKAGE_SCHEMA = "hala.control.classic.package"
FORMAL_VERSION = "1.0.0"

ENTRY_TARGETS = [
    "desktop_workspace",
    "task_scheduler",
    "project_space",
]

WORKFLOW_SERVICES = [
    WORKFLOW_MODEL_BOUNDARY,
    WORKFLOW_IDENTIFICATION_PREP,
    WORKFLOW_TUNING_CONFIG,
]

SHARED_FOUNDATION = {
    "runtime_error_model": "hala_runtime",
    "diagnostic_labels": "hala_warning_set",
    "allocator_object_pool": "hala_mempool",
    "memory_pool": "hala_mempool",
    "array_tensor_sparse": "hala_array",
    "numeric_special_core": "hala_numcore",
}

REFERENCE_ALIGNMENT = {
    "workflow_reference": "MATLAB Control System Toolbox",
    "capability_thresholds": ["Simulink Control Design", "Scilab/Xcos"],
    "implementation_policy": "self_developed_primary",
}

CONTROL_OBJECT_KIND = "control_object"
FREQUENCY_RESPONSE_RECORD_KIND = "frequency_response_record"
STABILITY_MARGIN_ARCHIVE_KIND = "stability_margin_archive"
EXPLANATION_REPORT_KIND = "explanation_report"

SHARED_FOUNDATION_DIAGNOSTIC_TAGS = (
    "runtime_error_model_aligned",
    "diagnostic_labels_aligned",
    "allocator_object_pool_aligned",
    "array_container_reuse_target",
    "numeric_core_reuse_target",
)

ACCEPTANCE_NOTE_FREQUENCY_GRID_BELOW_MINIMUM_POINTS = "frequency_grid_below_minimum_points"
ACCEPTANCE_NOTE_PHASE_MARGIN_BELOW_TARGET = "phase_margin_below_target"
ACCEPTANCE_NOTE_GAIN_MARGIN_BELOW_TARGET = "gain_margin_below_target"
ACCEPTANCE_NOTE_FORMAL_OBJECT_LINKAGE_INCOMPLETE = "formal_object_linkage_incomplete"
ACCEPTANCE_NOTE_NUMERIC_STABILITY_GATE_FAILED = "numeric_stability_gate_failed"
ACCEPTANCE_NOTE_BUILD_TIME_EXCEEDS_BUDGET = "build_time_exceeds_budget"

_ACCEPTANCE_NOTE_MESSAGES = {
    ACCEPTANCE_NOTE_FREQUENCY_GRID_BELOW_MINIMUM_POINTS: "Frequency grid density is below the frozen minimum point count.",
    ACCEPTANCE_NOTE_PHASE_MARGIN_BELOW_TARGET: "Phase margin is below the frozen target.",
    ACCEPTANCE_NOTE_GAIN_MARGIN_BELOW_TARGET: "Gain margin is below the frozen target.",
    ACCEPTANCE_NOTE_FORMAL_OBJECT_LINKAGE_INCOMPLETE: "Formal object linkage is incomplete.",
    ACCEPTANCE_NOTE_NUMERIC_STABILITY_GATE_FAILED: "Numeric stability gate did not pass.",
    ACCEPTANCE_NOTE_BUILD_TIME_EXCEEDS_BUDGET: "Package build time exceeds the frozen performance budget.",
}

_PACKAGE_KINDS = {
    RESULT_OBJECT_PACKAGE,
    TUNING_CACHE_PACKAGE,
    REGRESSION_SAMPLE_PACKAGE,
}

_REPORT_AUDIENCES = {
    "control_system_algorithm_engineer",
    "control_system_application_researcher",
}

_FROZEN_OBJECT_KIND_BY_FIELD = {
    "control_object": CONTROL_OBJECT_KIND,
    "frequency_response_record": FREQUENCY_RESPONSE_RECORD_KIND,
    "stability_margin_archive": STABILITY_MARGIN_ARCHIVE_KIND,
    "explanation_report": EXPLANATION_REPORT_KIND,
}


def _utc_now() -> str:
    return datetime.now(timezone.utc).replace(microsecond=0).isoformat().replace("+00:00", "Z")


def _asset_dirs() -> List[Path]:
    here = Path(__file__).resolve()
    candidates = [here.with_name("assets")]
    candidates.extend(
        parent / "rsrc" / "hala-control" / "assets"
        for parent in here.parents[:5]
    )
    out: List[Path] = []
    for candidate in candidates:
        if candidate.exists() and candidate not in out:
            out.append(candidate)
    return out


def _asset_dir_rank(path: Path) -> tuple[int, str]:
    normalized = path.as_posix().lower()
    if normalized.endswith("/rsrc/hala-control/assets"):
        return (0, normalized)
    if normalized.endswith("/src/hala/control/assets"):
        return (1, normalized)
    return (2, normalized)


def _load_asset_json(name: str) -> Dict[str, Any]:
    filename = name if name.endswith(".json") else f"{name}.json"
    for asset_dir in sorted(_asset_dirs(), key=_asset_dir_rank):
        path = asset_dir / filename
        if path.exists():
            return json.loads(path.read_text(encoding="utf-8"))
    raise FileNotFoundError(filename)


def _float_or_none(value: Any) -> Optional[float]:
    if value is None:
        return None
    numeric = float(value)
    if np.isfinite(numeric):
        return numeric
    return None


def _complex_pairs(values: Sequence[complex]) -> List[Dict[str, float]]:
    out: List[Dict[str, float]] = []
    for value in values:
        z = complex(value)
        out.append({"real": float(z.real), "imag": float(z.imag)})
    return out


def _coerce_system(system: Union[TransferFunction, StateSpace, Sequence[Any]]) -> Union[TransferFunction, StateSpace]:
    if isinstance(system, (TransferFunction, StateSpace)):
        return system
    if isinstance(system, Sequence) and len(system) == 2:
        num, den = system
        return TransferFunction(num, den)
    raise TypeError("system must be TransferFunction, StateSpace, or (num, den)")


def _system_payload(system: Union[TransferFunction, StateSpace]) -> Dict[str, Any]:
    if isinstance(system, TransferFunction):
        return {
            "representation": "transfer_function",
            "num": np.asarray(system.num, dtype=float).tolist(),
            "den": np.asarray(system.den, dtype=float).tolist(),
            "sample_time_s": _float_or_none(system.dt),
        }
    return {
        "representation": "state_space",
        "A": np.asarray(system.A, dtype=float).tolist(),
        "B": np.asarray(system.B, dtype=float).tolist(),
        "C": np.asarray(system.C, dtype=float).tolist(),
        "D": np.asarray(system.D, dtype=float).tolist(),
        "sample_time_s": _float_or_none(system.dt),
    }


def _stable_id(kind: str, object_name: str, payload: Mapping[str, Any]) -> str:
    blob = json.dumps(
        {"kind": kind, "object_name": object_name, "payload": payload},
        sort_keys=True,
        ensure_ascii=False,
        separators=(",", ":"),
    )
    return sha256(blob.encode("utf-8")).hexdigest()[:16]


def _as_jsonable(value: Any) -> Any:
    if is_dataclass(value):
        return {key: _as_jsonable(getattr(value, key)) for key in value.__dataclass_fields__}
    if isinstance(value, np.ndarray):
        return value.tolist()
    if isinstance(value, (np.floating, np.integer)):
        return value.item()
    if isinstance(value, Mapping):
        return {str(key): _as_jsonable(item) for key, item in value.items()}
    if isinstance(value, (list, tuple)):
        return [_as_jsonable(item) for item in value]
    return value


def _coerce_acceptance_profile(
    profile: Optional[Union[str, Mapping[str, Any], "ClassicControlAcceptanceProfile"]],
) -> "ClassicControlAcceptanceProfile":
    if profile is None:
        return ClassicControlAcceptanceProfile.from_dict(
            _load_asset_json("classic_control_default_acceptance")
        )
    if isinstance(profile, ClassicControlAcceptanceProfile):
        return profile
    if isinstance(profile, str):
        return ClassicControlAcceptanceProfile.from_dict(_load_asset_json(profile))
    return ClassicControlAcceptanceProfile.from_dict(dict(profile))


def _default_metadata() -> Dict[str, Any]:
    return {
        "shared_foundation": dict(SHARED_FOUNDATION),
        "reference_alignment": dict(REFERENCE_ALIGNMENT),
        "formal_stage": "foundation_freeze",
    }


def _merge_metadata(metadata: Optional[Mapping[str, Any]]) -> Dict[str, Any]:
    out = _default_metadata()
    if metadata:
        out.update(dict(metadata))
    return out


def _append_unique_note(notes: List[str], note_id: str) -> None:
    if note_id not in notes:
        notes.append(note_id)


def _shared_foundation_tags() -> List[str]:
    return list(SHARED_FOUNDATION_DIAGNOSTIC_TAGS)


def _validate_primary_workflow(primary_workflow: str) -> str:
    workflow = str(primary_workflow)
    if workflow not in WORKFLOW_SERVICES:
        raise ValueError(f"primary_workflow must be one of {WORKFLOW_SERVICES}")
    return workflow


def describe_acceptance_note(note_id: str) -> str:
    return _ACCEPTANCE_NOTE_MESSAGES.get(note_id, note_id.replace("_", " "))


def _normalize_external_bridge(external_bridge: Optional[Mapping[str, Any]]) -> Dict[str, Any]:
    if not external_bridge:
        return {}
    out = dict(external_bridge)
    scope = str(out.get("scope", "")).strip()
    if not scope:
        return {}
    replacement_plan = str(out.get("replacement_plan", "")).strip()
    exit_condition = str(out.get("exit_condition", "")).strip()
    if not replacement_plan or not exit_condition:
        raise ValueError("external bridge with scope requires replacement_plan and exit_condition")
    out["scope"] = scope
    out["replacement_plan"] = replacement_plan
    out["exit_condition"] = exit_condition
    return out


def _package_identity_payload(
    package_kind: str,
    control_object: "ControlObject",
    freq_record: "FrequencyResponseRecord",
    archive: "StabilityMarginArchive",
    report: "ExplanationReport",
    controller_configuration: Mapping[str, Any],
    closed_loop_cache: Mapping[str, Any],
    regression_assets: Mapping[str, Any],
    external_bridge: Mapping[str, Any],
) -> Dict[str, Any]:
    payload: Dict[str, Any] = {
        "package_kind": package_kind,
        "control_object_id": control_object.identity.object_id,
        "frequency_response_record_id": freq_record.identity.object_id,
        "stability_margin_archive_id": archive.identity.object_id,
        "explanation_report_id": report.identity.object_id,
    }

    if controller_configuration:
        payload["controller_configuration"] = _as_jsonable(controller_configuration)
    if regression_assets:
        payload["regression_assets"] = _as_jsonable(regression_assets)
    if external_bridge:
        payload["external_bridge"] = _as_jsonable(external_bridge)
    if closed_loop_cache:
        payload["closed_loop_cache"] = {
            "control_object_id": (
                closed_loop_cache.get("control_object", {})
                .get("identity", {})
                .get("object_id")
            ),
            "frequency_response_record_id": (
                closed_loop_cache.get("frequency_response_record", {})
                .get("identity", {})
                .get("object_id")
            ),
            "stability_margin_archive_id": (
                closed_loop_cache.get("stability_margin_archive", {})
                .get("identity", {})
                .get("object_id")
            ),
        }
    return payload


def _margin_from_record(
    omega_rad_s: Sequence[float],
    magnitude_db: Sequence[float],
    phase_deg: Sequence[float],
) -> Dict[str, Any]:
    omega = np.asarray(omega_rad_s, dtype=float)
    mag_db = np.asarray(magnitude_db, dtype=float)
    phase = np.asarray(phase_deg, dtype=float)

    gain_margin_linear: Optional[float] = None
    gain_margin_db: Optional[float] = None
    phase_margin_deg: Optional[float] = None
    gain_crossover_rad_s: Optional[float] = None
    phase_crossover_rad_s: Optional[float] = None
    phase_crossings = 0
    gain_crossings = 0

    phase_shifted = phase + 180.0
    for index in range(len(phase_shifted) - 1):
        y0 = phase_shifted[index]
        y1 = phase_shifted[index + 1]
        if (y0 == 0.0) or (y1 == 0.0) or (y0 < 0.0 < y1) or (y1 < 0.0 < y0):
            phase_crossings += 1
            denom = y1 - y0
            frac = 0.0 if denom == 0.0 else -y0 / denom
            freq = omega[index] + frac * (omega[index + 1] - omega[index])
            mag_cross_db = mag_db[index] + frac * (mag_db[index + 1] - mag_db[index])
            gm_db_candidate = -mag_cross_db
            gm_linear_candidate = 10.0 ** (gm_db_candidate / 20.0)
            if gain_margin_db is None or gm_db_candidate < gain_margin_db:
                gain_margin_db = float(gm_db_candidate)
                gain_margin_linear = float(gm_linear_candidate)
                phase_crossover_rad_s = float(freq)

    for index in range(len(mag_db) - 1):
        y0 = mag_db[index]
        y1 = mag_db[index + 1]
        if (y0 == 0.0) or (y1 == 0.0) or (y0 < 0.0 < y1) or (y1 < 0.0 < y0):
            gain_crossings += 1
            denom = y1 - y0
            frac = 0.0 if denom == 0.0 else -y0 / denom
            freq = omega[index] + frac * (omega[index + 1] - omega[index])
            phase_cross = phase[index] + frac * (phase[index + 1] - phase[index])
            phase_margin_deg = float(phase_cross + 180.0)
            gain_crossover_rad_s = float(freq)
            break

    return {
        "gain_margin_linear": gain_margin_linear,
        "gain_margin_db": gain_margin_db,
        "phase_margin_deg": phase_margin_deg,
        "gain_crossover_rad_s": gain_crossover_rad_s,
        "phase_crossover_rad_s": phase_crossover_rad_s,
        "gain_crossings": gain_crossings,
        "phase_crossings": phase_crossings,
    }


def _stability_score(
    freq_record: "FrequencyResponseRecord",
    archive: "StabilityMarginArchive",
    minimum_frequency_points: int,
) -> float:
    omega = np.asarray(freq_record.omega_rad_s, dtype=float)
    mag_db = np.asarray(freq_record.magnitude_db, dtype=float)
    phase = np.asarray(freq_record.phase_deg, dtype=float)

    finite_terms = [
        float(np.isfinite(omega).mean()) if omega.size else 0.0,
        float(np.isfinite(mag_db).mean()) if mag_db.size else 0.0,
        float(np.isfinite(phase).mean()) if phase.size else 0.0,
    ]
    score = float(sum(finite_terms) / len(finite_terms))

    if omega.size < minimum_frequency_points:
        score *= omega.size / max(minimum_frequency_points, 1)
    if omega.size > 1 and not np.all(np.diff(omega) > 0.0):
        score *= 0.5
    if archive.gain_crossings == 0 and archive.phase_crossings == 0:
        score *= 0.9
    return max(0.0, min(score, 1.0))


def _completeness_score(
    control_object: "ControlObject",
    freq_record: "FrequencyResponseRecord",
    archive: "StabilityMarginArchive",
    report: "ExplanationReport",
) -> float:
    checks = [
        bool(control_object.identity.object_id),
        bool(freq_record.identity.object_id),
        bool(archive.identity.object_id),
        bool(report.identity.object_id),
        control_object.identity.object_id == freq_record.control_object_id,
        control_object.identity.object_id == archive.control_object_id,
        control_object.identity.object_id == report.control_object_id,
        bool(report.technical_summary),
    ]
    return float(sum(1 for item in checks if item) / len(checks))


@dataclass
class FormalIdentity:
    schema: str
    version: str
    kind: str
    object_id: str
    object_name: str
    primary_workflow: str
    workflow_services: List[str]
    created_at: str

    @classmethod
    def create(
        cls,
        kind: str,
        object_name: str,
        primary_workflow: str,
        payload: Mapping[str, Any],
        schema: str = FORMAL_OBJECT_SCHEMA,
        version: str = FORMAL_VERSION,
    ) -> "FormalIdentity":
        return cls(
            schema=schema,
            version=version,
            kind=kind,
            object_id=_stable_id(kind, object_name, payload),
            object_name=object_name,
            primary_workflow=primary_workflow,
            workflow_services=list(WORKFLOW_SERVICES),
            created_at=_utc_now(),
        )

    @classmethod
    def from_dict(cls, data: Mapping[str, Any]) -> "FormalIdentity":
        return cls(
            schema=str(data["schema"]),
            version=str(data["version"]),
            kind=str(data["kind"]),
            object_id=str(data["object_id"]),
            object_name=str(data["object_name"]),
            primary_workflow=str(data["primary_workflow"]),
            workflow_services=list(data.get("workflow_services", WORKFLOW_SERVICES)),
            created_at=str(data["created_at"]),
        )


@dataclass
class ControlObject:
    identity: FormalIdentity
    representation: str
    sample_time_s: Optional[float]
    state_count: int
    input_count: int
    output_count: int
    numerator: Optional[List[float]] = None
    denominator: Optional[List[float]] = None
    A: Optional[List[List[float]]] = None
    B: Optional[List[List[float]]] = None
    C: Optional[List[List[float]]] = None
    D: Optional[List[List[float]]] = None
    dc_gain: Optional[float] = None
    open_loop_stable: bool = False
    pole_locations: List[Dict[str, float]] = field(default_factory=list)
    zero_locations: List[Dict[str, float]] = field(default_factory=list)
    boundary_tags: List[str] = field(default_factory=list)
    diagnostic_tags: List[str] = field(default_factory=list)
    entry_targets: List[str] = field(default_factory=lambda: list(ENTRY_TARGETS))
    shared_foundation: Dict[str, str] = field(default_factory=lambda: dict(SHARED_FOUNDATION))
    metadata: Dict[str, Any] = field(default_factory=dict)

    def system(self) -> Union[TransferFunction, StateSpace]:
        if self.representation == "transfer_function":
            return TransferFunction(self.numerator, self.denominator, dt=self.sample_time_s)
        return StateSpace(self.A, self.B, self.C, self.D, dt=self.sample_time_s)

    @classmethod
    def from_dict(cls, data: Mapping[str, Any]) -> "ControlObject":
        return cls(
            identity=FormalIdentity.from_dict(data["identity"]),
            representation=str(data["representation"]),
            sample_time_s=data.get("sample_time_s"),
            state_count=int(data["state_count"]),
            input_count=int(data["input_count"]),
            output_count=int(data["output_count"]),
            numerator=data.get("numerator"),
            denominator=data.get("denominator"),
            A=data.get("A"),
            B=data.get("B"),
            C=data.get("C"),
            D=data.get("D"),
            dc_gain=data.get("dc_gain"),
            open_loop_stable=bool(data.get("open_loop_stable", False)),
            pole_locations=list(data.get("pole_locations", [])),
            zero_locations=list(data.get("zero_locations", [])),
            boundary_tags=list(data.get("boundary_tags", [])),
            diagnostic_tags=list(data.get("diagnostic_tags", [])),
            entry_targets=list(data.get("entry_targets", ENTRY_TARGETS)),
            shared_foundation=dict(data.get("shared_foundation", SHARED_FOUNDATION)),
            metadata=dict(data.get("metadata", {})),
        )


@dataclass
class FrequencyResponseRecord:
    identity: FormalIdentity
    control_object_id: str
    omega_rad_s: List[float]
    magnitude_db: List[float]
    phase_deg: List[float]
    magnitude_abs: List[float]
    peak_gain_db: Optional[float]
    peak_gain_rad_s: Optional[float]
    evaluation_time_ms: float
    diagnostic_tags: List[str] = field(default_factory=list)
    metadata: Dict[str, Any] = field(default_factory=dict)

    @classmethod
    def from_dict(cls, data: Mapping[str, Any]) -> "FrequencyResponseRecord":
        return cls(
            identity=FormalIdentity.from_dict(data["identity"]),
            control_object_id=str(data["control_object_id"]),
            omega_rad_s=list(data["omega_rad_s"]),
            magnitude_db=list(data["magnitude_db"]),
            phase_deg=list(data["phase_deg"]),
            magnitude_abs=list(data["magnitude_abs"]),
            peak_gain_db=data.get("peak_gain_db"),
            peak_gain_rad_s=data.get("peak_gain_rad_s"),
            evaluation_time_ms=float(data["evaluation_time_ms"]),
            diagnostic_tags=list(data.get("diagnostic_tags", [])),
            metadata=dict(data.get("metadata", {})),
        )


@dataclass
class StabilityMarginArchive:
    identity: FormalIdentity
    control_object_id: str
    gain_margin_linear: Optional[float]
    gain_margin_db: Optional[float]
    phase_margin_deg: Optional[float]
    gain_crossover_rad_s: Optional[float]
    phase_crossover_rad_s: Optional[float]
    gain_crossings: int
    phase_crossings: int
    diagnostic_tags: List[str] = field(default_factory=list)
    metadata: Dict[str, Any] = field(default_factory=dict)

    @classmethod
    def from_dict(cls, data: Mapping[str, Any]) -> "StabilityMarginArchive":
        return cls(
            identity=FormalIdentity.from_dict(data["identity"]),
            control_object_id=str(data["control_object_id"]),
            gain_margin_linear=data.get("gain_margin_linear"),
            gain_margin_db=data.get("gain_margin_db"),
            phase_margin_deg=data.get("phase_margin_deg"),
            gain_crossover_rad_s=data.get("gain_crossover_rad_s"),
            phase_crossover_rad_s=data.get("phase_crossover_rad_s"),
            gain_crossings=int(data.get("gain_crossings", 0)),
            phase_crossings=int(data.get("phase_crossings", 0)),
            diagnostic_tags=list(data.get("diagnostic_tags", [])),
            metadata=dict(data.get("metadata", {})),
        )


@dataclass
class ClassicControlAcceptanceProfile:
    profile_name: str
    minimum_functional_completeness: float = 1.0
    minimum_numeric_stability: float = 0.99
    maximum_build_time_ms: float = 250.0
    minimum_frequency_points: int = 512
    target_phase_margin_deg: float = 35.0
    target_gain_margin_db: float = 6.0

    @classmethod
    def from_dict(cls, data: Mapping[str, Any]) -> "ClassicControlAcceptanceProfile":
        return cls(
            profile_name=str(data["profile_name"]),
            minimum_functional_completeness=float(data.get("minimum_functional_completeness", 1.0)),
            minimum_numeric_stability=float(data.get("minimum_numeric_stability", 0.99)),
            maximum_build_time_ms=float(data.get("maximum_build_time_ms", 250.0)),
            minimum_frequency_points=int(data.get("minimum_frequency_points", 512)),
            target_phase_margin_deg=float(data.get("target_phase_margin_deg", 35.0)),
            target_gain_margin_db=float(data.get("target_gain_margin_db", 6.0)),
        )


@dataclass
class ClassicControlAcceptanceGate:
    profile_name: str
    functional_completeness: float
    numeric_stability: float
    build_time_ms: float
    performance_budget_ms: float
    functionality_passed: bool
    numeric_passed: bool
    performance_passed: bool
    overall_passed: bool
    notes: List[str] = field(default_factory=list)

    @classmethod
    def from_dict(cls, data: Mapping[str, Any]) -> "ClassicControlAcceptanceGate":
        return cls(
            profile_name=str(data["profile_name"]),
            functional_completeness=float(data["functional_completeness"]),
            numeric_stability=float(data["numeric_stability"]),
            build_time_ms=float(data["build_time_ms"]),
            performance_budget_ms=float(data["performance_budget_ms"]),
            functionality_passed=bool(data["functionality_passed"]),
            numeric_passed=bool(data["numeric_passed"]),
            performance_passed=bool(data["performance_passed"]),
            overall_passed=bool(data["overall_passed"]),
            notes=list(data.get("notes", [])),
        )


@dataclass
class ExplanationReport:
    identity: FormalIdentity
    control_object_id: str
    technical_summary: str
    operator_summary: str
    workflow_summary: Dict[str, str]
    interpretation_notes: List[str]
    audiences: List[str] = field(
        default_factory=lambda: [
            "control_system_algorithm_engineer",
            "control_system_application_researcher",
        ]
    )
    diagnostic_tags: List[str] = field(default_factory=list)
    metadata: Dict[str, Any] = field(default_factory=dict)

    @classmethod
    def from_dict(cls, data: Mapping[str, Any]) -> "ExplanationReport":
        return cls(
            identity=FormalIdentity.from_dict(data["identity"]),
            control_object_id=str(data["control_object_id"]),
            technical_summary=str(data["technical_summary"]),
            operator_summary=str(data["operator_summary"]),
            workflow_summary=dict(data.get("workflow_summary", {})),
            interpretation_notes=list(data.get("interpretation_notes", [])),
            audiences=list(data.get("audiences", [])),
            diagnostic_tags=list(data.get("diagnostic_tags", [])),
            metadata=dict(data.get("metadata", {})),
        )


@dataclass
class ClassicControlAssetPackage:
    schema: str
    version: str
    package_id: str
    package_name: str
    package_kind: str
    created_at: str
    control_object: ControlObject
    stability_margin_archive: StabilityMarginArchive
    frequency_response_record: FrequencyResponseRecord
    explanation_report: ExplanationReport
    acceptance_gate: ClassicControlAcceptanceGate
    entry_targets: List[str] = field(default_factory=lambda: list(ENTRY_TARGETS))
    shared_foundation: Dict[str, str] = field(default_factory=lambda: dict(SHARED_FOUNDATION))
    reference_alignment: Dict[str, Any] = field(default_factory=lambda: dict(REFERENCE_ALIGNMENT))
    controller_configuration: Dict[str, Any] = field(default_factory=dict)
    closed_loop_cache: Dict[str, Any] = field(default_factory=dict)
    regression_assets: Dict[str, Any] = field(default_factory=dict)
    external_bridge: Dict[str, Any] = field(default_factory=dict)
    metadata: Dict[str, Any] = field(default_factory=dict)

    def to_dict(self) -> Dict[str, Any]:
        return _as_jsonable(self)

    def save(self, path: Union[str, Path]) -> Path:
        return save_formal_asset_package(self, path)

    @classmethod
    def from_dict(cls, data: Mapping[str, Any]) -> "ClassicControlAssetPackage":
        return cls(
            schema=str(data["schema"]),
            version=str(data["version"]),
            package_id=str(data["package_id"]),
            package_name=str(data["package_name"]),
            package_kind=str(data["package_kind"]),
            created_at=str(data["created_at"]),
            control_object=ControlObject.from_dict(data["control_object"]),
            stability_margin_archive=StabilityMarginArchive.from_dict(data["stability_margin_archive"]),
            frequency_response_record=FrequencyResponseRecord.from_dict(data["frequency_response_record"]),
            explanation_report=ExplanationReport.from_dict(data["explanation_report"]),
            acceptance_gate=ClassicControlAcceptanceGate.from_dict(data["acceptance_gate"]),
            entry_targets=list(data.get("entry_targets", ENTRY_TARGETS)),
            shared_foundation=dict(data.get("shared_foundation", SHARED_FOUNDATION)),
            reference_alignment=dict(data.get("reference_alignment", REFERENCE_ALIGNMENT)),
            controller_configuration=dict(data.get("controller_configuration", {})),
            closed_loop_cache=dict(data.get("closed_loop_cache", {})),
            regression_assets=dict(data.get("regression_assets", {})),
            external_bridge=dict(data.get("external_bridge", {})),
            metadata=dict(data.get("metadata", {})),
        )


@dataclass(frozen=True)
class ClassicControlFormalObjectBundleValidation:
    control_object_id: str
    primary_workflow: str
    required_acceptance_summary: bool
    passed: bool
    check_results: Dict[str, bool]
    failing_checks: Tuple[str, ...]
    object_ids: Dict[str, str]
    workflow_services: Tuple[str, ...]
    shared_foundation_keys: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _as_jsonable(self)


def evaluate_formal_object_bundle(
    control_object: ControlObject,
    freq_record: FrequencyResponseRecord,
    archive: StabilityMarginArchive,
    report: ExplanationReport,
    *,
    require_acceptance_summary: bool = False,
) -> ClassicControlFormalObjectBundleValidation:
    object_ids = {
        "control_object": str(control_object.identity.object_id),
        "frequency_response_record": str(freq_record.identity.object_id),
        "stability_margin_archive": str(archive.identity.object_id),
        "explanation_report": str(report.identity.object_id),
    }
    try:
        primary_workflow = _validate_primary_workflow(
            control_object.identity.primary_workflow
        )
        control_object_primary_workflow_valid = True
    except ValueError:
        primary_workflow = str(control_object.identity.primary_workflow)
        control_object_primary_workflow_valid = False

    workflow_summary_complete = set(WORKFLOW_SERVICES).issubset(
        report.workflow_summary
    ) and all(
        str(report.workflow_summary.get(workflow_id, "")).strip()
        for workflow_id in WORKFLOW_SERVICES
    )
    shared_foundation_tag_owners = (
        control_object.diagnostic_tags,
        freq_record.diagnostic_tags,
        archive.diagnostic_tags,
        report.diagnostic_tags,
    )
    metadata_stage_aligned = all(
        item.metadata.get("formal_stage") == "foundation_freeze"
        for item in (control_object, freq_record, archive, report)
    )
    check_results = {
        "control_object_primary_workflow": control_object_primary_workflow_valid,
        "schema_alignment": all(
            item.identity.schema == FORMAL_OBJECT_SCHEMA
            for item in (control_object, freq_record, archive, report)
        ),
        "version_alignment": all(
            item.identity.version == FORMAL_VERSION
            for item in (control_object, freq_record, archive, report)
        ),
        "kind_alignment": (
            control_object.identity.kind == CONTROL_OBJECT_KIND
            and freq_record.identity.kind == FREQUENCY_RESPONSE_RECORD_KIND
            and archive.identity.kind == STABILITY_MARGIN_ARCHIVE_KIND
            and report.identity.kind == EXPLANATION_REPORT_KIND
        ),
        "primary_workflow_alignment": control_object_primary_workflow_valid and all(
            item.identity.primary_workflow == primary_workflow
            for item in (freq_record, archive, report)
        ),
        "object_linkage": (
            bool(control_object.identity.object_id)
            and control_object.identity.object_id == freq_record.control_object_id
            and control_object.identity.object_id == archive.control_object_id
            and control_object.identity.object_id == report.control_object_id
        ),
        "workflow_services_complete": set(WORKFLOW_SERVICES).issubset(
            control_object.identity.workflow_services
        ),
        "entry_targets_complete": set(ENTRY_TARGETS).issubset(
            control_object.entry_targets
        ),
        "shared_foundation_mapping_complete": set(SHARED_FOUNDATION).issubset(
            control_object.shared_foundation
        ),
        "shared_foundation_tags_complete": all(
            set(SHARED_FOUNDATION_DIAGNOSTIC_TAGS).issubset(tags)
            for tags in shared_foundation_tag_owners
        ),
        "metadata_stage_alignment": metadata_stage_aligned,
        "report_audiences_complete": set(_REPORT_AUDIENCES).issubset(
            report.audiences
        ),
        "report_workflow_summaries_complete": workflow_summary_complete,
        "report_dual_role_ready": "dual_role_ready" in report.diagnostic_tags,
        "report_workflow_linked": "workflow_linked" in report.diagnostic_tags,
        "report_acceptance_summary": (
            not require_acceptance_summary
            or "acceptance_summarized" in report.diagnostic_tags
        ),
    }
    failing_checks = tuple(
        name for name, passed in check_results.items() if not passed
    )
    return ClassicControlFormalObjectBundleValidation(
        control_object_id=str(control_object.identity.object_id),
        primary_workflow=primary_workflow,
        required_acceptance_summary=bool(require_acceptance_summary),
        passed=not failing_checks,
        check_results=check_results,
        failing_checks=failing_checks,
        object_ids=object_ids,
        workflow_services=tuple(control_object.identity.workflow_services),
        shared_foundation_keys=tuple(sorted(control_object.shared_foundation)),
    )


def validate_formal_object_bundle(
    control_object: ControlObject,
    freq_record: FrequencyResponseRecord,
    archive: StabilityMarginArchive,
    report: ExplanationReport,
    *,
    require_acceptance_summary: bool = False,
) -> ClassicControlFormalObjectBundleValidation:
    validation = evaluate_formal_object_bundle(
        control_object,
        freq_record,
        archive,
        report,
        require_acceptance_summary=require_acceptance_summary,
    )
    if not validation.passed:
        failing = ", ".join(validation.failing_checks)
        raise ValueError(f"formal object bundle failed checks: {failing}")
    return validation


def validate_formal_asset_package(package: ClassicControlAssetPackage) -> ClassicControlAssetPackage:
    if package.schema != FORMAL_PACKAGE_SCHEMA:
        raise ValueError(f"unexpected package schema: {package.schema}")
    if package.version != FORMAL_VERSION:
        raise ValueError(f"unexpected package version: {package.version}")
    if package.package_kind not in _PACKAGE_KINDS:
        raise ValueError(f"unexpected package kind: {package.package_kind}")
    if not package.package_id:
        raise ValueError("package_id is required")
    if not package.package_name:
        raise ValueError("package_name is required")
    if not set(ENTRY_TARGETS).issubset(package.entry_targets):
        raise ValueError("entry_targets must cover desktop workspace, task scheduler, and project space")
    if not set(SHARED_FOUNDATION).issubset(package.shared_foundation):
        raise ValueError("shared_foundation must retain all frozen shared-base alignments")
    if package.reference_alignment.get("implementation_policy") != "self_developed_primary":
        raise ValueError("implementation policy must remain self_developed_primary")
    validate_formal_object_bundle(
        package.control_object,
        package.frequency_response_record,
        package.stability_margin_archive,
        package.explanation_report,
        require_acceptance_summary=True,
    )
    if package.metadata.get("formal_stage") != "foundation_freeze":
        raise ValueError("package metadata must retain formal_stage=foundation_freeze")
    if package.reference_alignment.get("workflow_reference") != "MATLAB Control System Toolbox":
        raise ValueError("workflow reference must remain MATLAB Control System Toolbox")
    threshold_refs = set(package.reference_alignment.get("capability_thresholds", ()))
    if not {"Simulink Control Design", "Scilab/Xcos"}.issubset(threshold_refs):
        raise ValueError("capability_thresholds must retain Simulink Control Design and Scilab/Xcos")
    if not package.acceptance_gate.overall_passed:
        raise ValueError("acceptance_gate must pass before the package enters the frozen asset path")
    normalized_bridge = _normalize_external_bridge(package.external_bridge)
    if package.external_bridge and not normalized_bridge:
        raise ValueError("external_bridge scope requires replacement_plan and exit_condition")
    if package.package_kind == TUNING_CACHE_PACKAGE:
        if not package.controller_configuration and not package.closed_loop_cache:
            raise ValueError("tuning_closed_loop_cache_package requires controller_configuration or closed_loop_cache")
    if package.package_kind == REGRESSION_SAMPLE_PACKAGE and not package.regression_assets:
        raise ValueError("bench_regression_sample_package requires regression_assets")
    return package


def freeze_control_object(
    system: Union[TransferFunction, StateSpace, Sequence[Any]],
    object_name: str,
    primary_workflow: str = WORKFLOW_MODEL_BOUNDARY,
    boundary_tags: Optional[Sequence[str]] = None,
    metadata: Optional[Mapping[str, Any]] = None,
) -> ControlObject:
    sys = _coerce_system(system)
    workflow = _validate_primary_workflow(primary_workflow)
    payload = _system_payload(sys)
    representation = payload["representation"]
    boundary_list = sorted(set(boundary_tags or []))

    if isinstance(sys, TransferFunction):
        state_count = max(len(np.asarray(sys.den, dtype=float)) - 1, 0)
        input_count = 1
        output_count = 1
        numerator = payload["num"]
        denominator = payload["den"]
        matrices = {"A": None, "B": None, "C": None, "D": None}
    else:
        A = np.atleast_2d(np.asarray(sys.A, dtype=float))
        B = np.atleast_2d(np.asarray(sys.B, dtype=float))
        C = np.atleast_2d(np.asarray(sys.C, dtype=float))
        D = np.atleast_2d(np.asarray(sys.D, dtype=float))
        state_count = int(A.shape[0])
        input_count = int(B.shape[1]) if B.ndim == 2 else 0
        output_count = int(C.shape[0]) if C.ndim == 2 else 0
        numerator = None
        denominator = None
        matrices = {
            "A": payload["A"],
            "B": payload["B"],
            "C": payload["C"],
            "D": payload["D"],
        }

    stable_flag = bool(is_stable(sys))
    diagnostic_tags = _shared_foundation_tags() + [
        "continuous_model" if payload["sample_time_s"] is None else "discrete_model",
        "open_loop_stable" if stable_flag else "open_loop_unstable",
    ]

    identity = FormalIdentity.create(
        kind=CONTROL_OBJECT_KIND,
        object_name=object_name,
        primary_workflow=workflow,
        payload={"system": payload, "boundary_tags": boundary_list},
    )

    return ControlObject(
        identity=identity,
        representation=representation,
        sample_time_s=payload["sample_time_s"],
        state_count=state_count,
        input_count=input_count,
        output_count=output_count,
        numerator=numerator,
        denominator=denominator,
        A=matrices["A"],
        B=matrices["B"],
        C=matrices["C"],
        D=matrices["D"],
        dc_gain=_float_or_none(dcgain(sys)),
        open_loop_stable=stable_flag,
        pole_locations=_complex_pairs(np.atleast_1d(poles(sys))),
        zero_locations=_complex_pairs(np.atleast_1d(zeros(sys))),
        boundary_tags=boundary_list,
        diagnostic_tags=diagnostic_tags,
        metadata=_merge_metadata(metadata),
    )


def freeze_frequency_response_record(
    system: Union[TransferFunction, StateSpace, Sequence[Any]],
    control_object: Optional[ControlObject] = None,
    omega: Optional[Sequence[float]] = None,
    n_points: int = 2000,
    metadata: Optional[Mapping[str, Any]] = None,
) -> FrequencyResponseRecord:
    sys = _coerce_system(system)
    if control_object is None:
        control_object = freeze_control_object(sys, object_name="classic_control_object")

    start = perf_counter()
    omega_out, magnitude_db, phase_deg = bode(sys, omega=omega, n_points=n_points)
    response = freqresp(sys, omega_out)
    evaluation_time_ms = (perf_counter() - start) * 1000.0

    magnitude_abs = np.abs(response)
    peak_index = int(np.argmax(magnitude_abs)) if magnitude_abs.size else 0

    diagnostic_tags = [
        *_shared_foundation_tags(),
        "finite_frequency_grid" if np.all(np.isfinite(omega_out)) else "non_finite_frequency_grid",
        "strictly_increasing_frequency_grid"
        if omega_out.size <= 1 or np.all(np.diff(omega_out) > 0.0)
        else "non_monotonic_frequency_grid",
        "finite_frequency_response"
        if np.all(np.isfinite(magnitude_db)) and np.all(np.isfinite(phase_deg))
        else "non_finite_frequency_response",
    ]

    identity = FormalIdentity.create(
        kind=FREQUENCY_RESPONSE_RECORD_KIND,
        object_name=f"{control_object.identity.object_name}_frequency_response",
        primary_workflow=control_object.identity.primary_workflow,
        payload={
            "control_object_id": control_object.identity.object_id,
            "omega": np.asarray(omega_out, dtype=float).tolist(),
            "n_points": int(len(omega_out)),
        },
    )

    return FrequencyResponseRecord(
        identity=identity,
        control_object_id=control_object.identity.object_id,
        omega_rad_s=np.asarray(omega_out, dtype=float).tolist(),
        magnitude_db=np.asarray(magnitude_db, dtype=float).tolist(),
        phase_deg=np.asarray(phase_deg, dtype=float).tolist(),
        magnitude_abs=np.asarray(magnitude_abs, dtype=float).tolist(),
        peak_gain_db=_float_or_none(magnitude_db[peak_index] if magnitude_abs.size else None),
        peak_gain_rad_s=_float_or_none(omega_out[peak_index] if magnitude_abs.size else None),
        evaluation_time_ms=float(evaluation_time_ms),
        diagnostic_tags=diagnostic_tags,
        metadata=_merge_metadata(metadata),
    )


def freeze_stability_margin_archive(
    system: Optional[Union[TransferFunction, StateSpace, Sequence[Any]]] = None,
    control_object: Optional[ControlObject] = None,
    freq_record: Optional[FrequencyResponseRecord] = None,
    omega: Optional[Sequence[float]] = None,
    n_points: int = 2000,
    metadata: Optional[Mapping[str, Any]] = None,
) -> StabilityMarginArchive:
    if freq_record is None:
        if system is None:
            raise ValueError("system is required when freq_record is not provided")
        sys = _coerce_system(system)
        if control_object is None:
            control_object = freeze_control_object(sys, object_name="classic_control_object")
        freq_record = freeze_frequency_response_record(
            sys,
            control_object=control_object,
            omega=omega,
            n_points=n_points,
        )
    if control_object is None:
        raise ValueError("control_object is required")

    margins = _margin_from_record(
        freq_record.omega_rad_s,
        freq_record.magnitude_db,
        freq_record.phase_deg,
    )
    diagnostic_tags = [
        *_shared_foundation_tags(),
        "phase_crossing_detected" if margins["phase_crossings"] > 0 else "phase_crossing_missing",
        "gain_crossing_detected" if margins["gain_crossings"] > 0 else "gain_crossing_missing",
        "robust_margin_available"
        if margins["phase_margin_deg"] is not None or margins["gain_margin_db"] is not None
        else "robust_margin_missing",
    ]

    identity = FormalIdentity.create(
        kind=STABILITY_MARGIN_ARCHIVE_KIND,
        object_name=f"{control_object.identity.object_name}_stability_margins",
        primary_workflow=control_object.identity.primary_workflow,
        payload={
            "control_object_id": control_object.identity.object_id,
            "gain_margin_db": margins["gain_margin_db"],
            "phase_margin_deg": margins["phase_margin_deg"],
        },
    )

    return StabilityMarginArchive(
        identity=identity,
        control_object_id=control_object.identity.object_id,
        gain_margin_linear=margins["gain_margin_linear"],
        gain_margin_db=margins["gain_margin_db"],
        phase_margin_deg=margins["phase_margin_deg"],
        gain_crossover_rad_s=margins["gain_crossover_rad_s"],
        phase_crossover_rad_s=margins["phase_crossover_rad_s"],
        gain_crossings=int(margins["gain_crossings"]),
        phase_crossings=int(margins["phase_crossings"]),
        diagnostic_tags=diagnostic_tags,
        metadata=_merge_metadata(metadata),
    )


def evaluate_acceptance_gate(
    control_object: ControlObject,
    freq_record: FrequencyResponseRecord,
    archive: StabilityMarginArchive,
    report: ExplanationReport,
    build_time_ms: float,
    acceptance_profile: Optional[Union[str, Mapping[str, Any], ClassicControlAcceptanceProfile]] = None,
) -> ClassicControlAcceptanceGate:
    profile = _coerce_acceptance_profile(acceptance_profile)
    functional_completeness = _completeness_score(control_object, freq_record, archive, report)
    numeric_stability = _stability_score(freq_record, archive, profile.minimum_frequency_points)
    functionality_passed = functional_completeness >= profile.minimum_functional_completeness
    numeric_passed = numeric_stability >= profile.minimum_numeric_stability
    performance_passed = build_time_ms <= profile.maximum_build_time_ms

    notes: List[str] = []
    if len(freq_record.omega_rad_s) < profile.minimum_frequency_points:
        _append_unique_note(notes, ACCEPTANCE_NOTE_FREQUENCY_GRID_BELOW_MINIMUM_POINTS)
    if archive.phase_margin_deg is not None and archive.phase_margin_deg < profile.target_phase_margin_deg:
        _append_unique_note(notes, ACCEPTANCE_NOTE_PHASE_MARGIN_BELOW_TARGET)
    if archive.gain_margin_db is not None and archive.gain_margin_db < profile.target_gain_margin_db:
        _append_unique_note(notes, ACCEPTANCE_NOTE_GAIN_MARGIN_BELOW_TARGET)
    if not functionality_passed:
        _append_unique_note(notes, ACCEPTANCE_NOTE_FORMAL_OBJECT_LINKAGE_INCOMPLETE)
    if not numeric_passed:
        _append_unique_note(notes, ACCEPTANCE_NOTE_NUMERIC_STABILITY_GATE_FAILED)
    if not performance_passed:
        _append_unique_note(notes, ACCEPTANCE_NOTE_BUILD_TIME_EXCEEDS_BUDGET)

    return ClassicControlAcceptanceGate(
        profile_name=profile.profile_name,
        functional_completeness=float(functional_completeness),
        numeric_stability=float(numeric_stability),
        build_time_ms=float(build_time_ms),
        performance_budget_ms=float(profile.maximum_build_time_ms),
        functionality_passed=bool(functionality_passed),
        numeric_passed=bool(numeric_passed),
        performance_passed=bool(performance_passed),
        overall_passed=bool(functionality_passed and numeric_passed and performance_passed),
        notes=notes,
    )


def freeze_explanation_report(
    control_object: ControlObject,
    archive: StabilityMarginArchive,
    freq_record: FrequencyResponseRecord,
    acceptance_gate: Optional[ClassicControlAcceptanceGate] = None,
    metadata: Optional[Mapping[str, Any]] = None,
) -> ExplanationReport:
    if control_object.sample_time_s is None:
        timing_text = "continuous-time"
    else:
        timing_text = f"discrete-time Ts={control_object.sample_time_s:.6g}s"

    technical_summary = (
        f"{control_object.representation} {timing_text} object with "
        f"{control_object.state_count} states, {control_object.input_count} inputs, "
        f"{control_object.output_count} outputs, dc_gain={control_object.dc_gain}."
    )

    operator_summary = (
        f"Open-loop system is {'stable' if control_object.open_loop_stable else 'unstable'}; "
        f"peak gain {freq_record.peak_gain_db} dB near {freq_record.peak_gain_rad_s} rad/s; "
        f"phase margin {archive.phase_margin_deg} deg, gain margin {archive.gain_margin_db} dB."
    )

    omega = np.asarray(freq_record.omega_rad_s, dtype=float)
    freq_span = (
        float(omega[0]) if omega.size else None,
        float(omega[-1]) if omega.size else None,
    )

    workflow_summary = {
        WORKFLOW_MODEL_BOUNDARY: (
            f"Boundary tags: {', '.join(control_object.boundary_tags) or 'none'}; "
            f"representation={control_object.representation}; timing={timing_text}."
        ),
        WORKFLOW_IDENTIFICATION_PREP: (
            f"Recommended excitation span: {freq_span[0]} to {freq_span[1]} rad/s; "
            f"peak-gain region around {freq_record.peak_gain_rad_s} rad/s."
        ),
        WORKFLOW_TUNING_CONFIG: (
            f"Tuning-ready margins: phase={archive.phase_margin_deg} deg, "
            f"gain={archive.gain_margin_db} dB."
        ),
    }

    interpretation_notes = [
        "Result object carries control object, margin archive, frequency record, and explanation report together.",
        "Shared foundation is aligned to unified runtime, diagnostic labels, allocator and object pool, array container, and numeric core.",
        "Workflow organization is benchmarked against MATLAB Control System Toolbox and interpreted with Simulink Control Design and Scilab/Xcos thresholds.",
    ]
    if archive.phase_margin_deg is None:
        interpretation_notes.append("No gain crossover was detected inside the sampled frequency span.")
    elif archive.phase_margin_deg < 30.0:
        interpretation_notes.append("Low phase margin suggests tuning should prioritize damping before bandwidth expansion.")
    if archive.gain_margin_db is None:
        interpretation_notes.append("No phase crossover was detected inside the sampled frequency span.")
    elif archive.gain_margin_db < 6.0:
        interpretation_notes.append("Low gain margin suggests the open-loop configuration is sensitive to parameter drift.")
    if acceptance_gate is not None:
        interpretation_notes.append(
            "Acceptance gate is " + ("passed." if acceptance_gate.overall_passed else "not passed.")
        )
        interpretation_notes.extend(
            describe_acceptance_note(note_id) for note_id in acceptance_gate.notes
        )

    identity = FormalIdentity.create(
        kind=EXPLANATION_REPORT_KIND,
        object_name=f"{control_object.identity.object_name}_report",
        primary_workflow=control_object.identity.primary_workflow,
        payload={
            "control_object_id": control_object.identity.object_id,
            "phase_margin_deg": archive.phase_margin_deg,
            "gain_margin_db": archive.gain_margin_db,
        },
    )

    diagnostic_tags = _shared_foundation_tags() + [
        "dual_role_ready",
        "workflow_linked",
        "acceptance_summarized" if acceptance_gate is not None else "acceptance_pending",
    ]

    return ExplanationReport(
        identity=identity,
        control_object_id=control_object.identity.object_id,
        technical_summary=technical_summary,
        operator_summary=operator_summary,
        workflow_summary=workflow_summary,
        interpretation_notes=interpretation_notes,
        diagnostic_tags=diagnostic_tags,
        metadata=_merge_metadata(metadata),
    )


def _build_package(
    package_kind: str,
    system: Union[TransferFunction, StateSpace, Sequence[Any]],
    object_name: str,
    primary_workflow: str,
    boundary_tags: Optional[Sequence[str]] = None,
    omega: Optional[Sequence[float]] = None,
    n_points: int = 2000,
    acceptance_profile: Optional[Union[str, Mapping[str, Any], ClassicControlAcceptanceProfile]] = None,
    metadata: Optional[Mapping[str, Any]] = None,
    controller_configuration: Optional[Mapping[str, Any]] = None,
    closed_loop_system: Optional[Union[TransferFunction, StateSpace, Sequence[Any]]] = None,
    regression_assets: Optional[Mapping[str, Any]] = None,
    external_bridge: Optional[Mapping[str, Any]] = None,
) -> ClassicControlAssetPackage:
    started = perf_counter()
    controller_payload = dict(controller_configuration or {})
    regression_payload = dict(regression_assets or {})
    normalized_bridge = _normalize_external_bridge(external_bridge)
    control_object = freeze_control_object(
        system,
        object_name=object_name,
        primary_workflow=primary_workflow,
        boundary_tags=boundary_tags,
        metadata=metadata,
    )
    freq_record = freeze_frequency_response_record(
        system,
        control_object=control_object,
        omega=omega,
        n_points=n_points,
        metadata=metadata,
    )
    archive = freeze_stability_margin_archive(
        control_object=control_object,
        freq_record=freq_record,
        metadata=metadata,
    )
    report = freeze_explanation_report(
        control_object,
        archive,
        freq_record,
        metadata=metadata,
    )
    build_time_ms = (perf_counter() - started) * 1000.0
    gate = evaluate_acceptance_gate(
        control_object,
        freq_record,
        archive,
        report,
        build_time_ms=build_time_ms,
        acceptance_profile=acceptance_profile,
    )
    report = freeze_explanation_report(
        control_object,
        archive,
        freq_record,
        acceptance_gate=gate,
        metadata=metadata,
    )

    closed_loop_cache: Dict[str, Any] = {}
    if closed_loop_system is not None:
        closed_loop_object = freeze_control_object(
            closed_loop_system,
            object_name=f"{object_name}_closed_loop",
            primary_workflow=WORKFLOW_TUNING_CONFIG,
            boundary_tags=["closed_loop"],
            metadata=metadata,
        )
        closed_loop_record = freeze_frequency_response_record(
            closed_loop_system,
            control_object=closed_loop_object,
            omega=omega,
            n_points=n_points,
            metadata=metadata,
        )
        closed_loop_archive = freeze_stability_margin_archive(
            control_object=closed_loop_object,
            freq_record=closed_loop_record,
            metadata=metadata,
        )
        closed_loop_cache = {
            "control_object": _as_jsonable(closed_loop_object),
            "frequency_response_record": _as_jsonable(closed_loop_record),
            "stability_margin_archive": _as_jsonable(closed_loop_archive),
        }
    elif package_kind == TUNING_CACHE_PACKAGE and not controller_payload:
        controller_payload = {
            "configuration_state": "baseline_open_loop_snapshot",
            "tuning_stage": "foundation_freeze",
            "source_package_kind": TUNING_CACHE_PACKAGE,
        }

    if package_kind == REGRESSION_SAMPLE_PACKAGE and not regression_payload:
        regression_payload = {
            "scenario": object_name,
            "sample_family": "generic_classic_control_regression",
            "stage": "foundation_freeze",
        }

    package_payload = _package_identity_payload(
        package_kind,
        control_object,
        freq_record,
        archive,
        report,
        controller_payload,
        closed_loop_cache,
        regression_payload,
        normalized_bridge,
    )
    package_id = _stable_id(package_kind, object_name, package_payload)
    package_metadata = _merge_metadata(metadata)
    package_metadata["acceptance_profile"] = _as_jsonable(_coerce_acceptance_profile(acceptance_profile))
    package = ClassicControlAssetPackage(
        schema=FORMAL_PACKAGE_SCHEMA,
        version=FORMAL_VERSION,
        package_id=package_id,
        package_name=object_name,
        package_kind=package_kind,
        created_at=_utc_now(),
        control_object=control_object,
        stability_margin_archive=archive,
        frequency_response_record=freq_record,
        explanation_report=report,
        acceptance_gate=gate,
        controller_configuration=controller_payload,
        closed_loop_cache=closed_loop_cache,
        regression_assets=regression_payload,
        external_bridge=normalized_bridge,
        metadata=package_metadata,
    )
    return validate_formal_asset_package(package)


def build_result_object_package(
    system: Union[TransferFunction, StateSpace, Sequence[Any]],
    object_name: str,
    primary_workflow: str = WORKFLOW_MODEL_BOUNDARY,
    boundary_tags: Optional[Sequence[str]] = None,
    omega: Optional[Sequence[float]] = None,
    n_points: int = 2000,
    acceptance_profile: Optional[Union[str, Mapping[str, Any], ClassicControlAcceptanceProfile]] = None,
    metadata: Optional[Mapping[str, Any]] = None,
    external_bridge: Optional[Mapping[str, Any]] = None,
) -> ClassicControlAssetPackage:
    return _build_package(
        RESULT_OBJECT_PACKAGE,
        system=system,
        object_name=object_name,
        primary_workflow=primary_workflow,
        boundary_tags=boundary_tags,
        omega=omega,
        n_points=n_points,
        acceptance_profile=acceptance_profile,
        metadata=metadata,
        external_bridge=external_bridge,
    )


def build_tuning_cache_package(
    system: Union[TransferFunction, StateSpace, Sequence[Any]],
    object_name: str,
    controller_configuration: Optional[Mapping[str, Any]] = None,
    closed_loop_system: Optional[Union[TransferFunction, StateSpace, Sequence[Any]]] = None,
    boundary_tags: Optional[Sequence[str]] = None,
    omega: Optional[Sequence[float]] = None,
    n_points: int = 2000,
    acceptance_profile: Optional[Union[str, Mapping[str, Any], ClassicControlAcceptanceProfile]] = None,
    metadata: Optional[Mapping[str, Any]] = None,
    external_bridge: Optional[Mapping[str, Any]] = None,
) -> ClassicControlAssetPackage:
    return _build_package(
        TUNING_CACHE_PACKAGE,
        system=system,
        object_name=object_name,
        primary_workflow=WORKFLOW_TUNING_CONFIG,
        boundary_tags=boundary_tags,
        omega=omega,
        n_points=n_points,
        acceptance_profile=acceptance_profile,
        metadata=metadata,
        controller_configuration=controller_configuration,
        closed_loop_system=closed_loop_system,
        external_bridge=external_bridge,
    )


def build_regression_sample_package(
    system: Union[TransferFunction, StateSpace, Sequence[Any]],
    object_name: str,
    primary_workflow: str = WORKFLOW_MODEL_BOUNDARY,
    boundary_tags: Optional[Sequence[str]] = None,
    omega: Optional[Sequence[float]] = None,
    n_points: int = 2000,
    acceptance_profile: Optional[Union[str, Mapping[str, Any], ClassicControlAcceptanceProfile]] = None,
    metadata: Optional[Mapping[str, Any]] = None,
    regression_assets: Optional[Mapping[str, Any]] = None,
    external_bridge: Optional[Mapping[str, Any]] = None,
) -> ClassicControlAssetPackage:
    return _build_package(
        REGRESSION_SAMPLE_PACKAGE,
        system=system,
        object_name=object_name,
        primary_workflow=primary_workflow,
        boundary_tags=boundary_tags,
        omega=omega,
        n_points=n_points,
        acceptance_profile=acceptance_profile,
        metadata=metadata,
        regression_assets=regression_assets,
        external_bridge=external_bridge,
    )


def save_formal_asset_package(
    package: ClassicControlAssetPackage,
    path: Union[str, Path],
) -> Path:
    target = Path(path)
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(
        json.dumps(package.to_dict(), ensure_ascii=False, indent=2, sort_keys=False),
        encoding="utf-8",
    )
    return target


def load_formal_asset_package(path: Union[str, Path]) -> ClassicControlAssetPackage:
    data = json.loads(Path(path).read_text(encoding="utf-8"))
    return ClassicControlAssetPackage.from_dict(data)


def list_formal_templates() -> List[str]:
    names = set()
    for asset_dir in sorted(_asset_dirs(), key=_asset_dir_rank):
        for path in asset_dir.glob("*.json"):
            try:
                payload = json.loads(path.read_text(encoding="utf-8"))
            except (OSError, ValueError):
                continue
            if "template_name" in payload and "system" in payload:
                names.add(path.stem)
    return sorted(names)


def load_formal_template(name: str) -> Dict[str, Any]:
    payload = _load_asset_json(name)
    if "template_name" not in payload or "system" not in payload:
        raise ValueError(f"{name} is not a formal template asset")
    return payload


def load_acceptance_profile(name: str = "classic_control_default_acceptance") -> ClassicControlAcceptanceProfile:
    return ClassicControlAcceptanceProfile.from_dict(_load_asset_json(name))


def _load_frozen_case_package(name: str) -> ClassicControlAssetPackage:
    payload = _load_asset_json(name)
    return validate_formal_asset_package(ClassicControlAssetPackage.from_dict(payload))


def make_foundation_case_package(case_id: str) -> ClassicControlAssetPackage:
    normalized_case_id = str(case_id).strip()
    case_builders = {
        "classic_control_teaching_case_v1": make_teaching_example_package,
        "classic_control_frequency_research_case_v1": make_frequency_research_package,
        "classic_control_result_object_case_v1": make_result_object_foundation_package,
        "classic_control_tuning_cache_case_v1": make_tuning_cache_foundation_package,
    }
    if normalized_case_id not in case_builders:
        raise ValueError(f"unknown classic control foundation case: {case_id}")
    return case_builders[normalized_case_id]()


def make_teaching_example_package() -> ClassicControlAssetPackage:
    try:
        template = load_formal_template("classic_control_teaching_template")
    except (FileNotFoundError, ValueError):
        return _load_frozen_case_package("classic_control_teaching_case_package")
    system = TransferFunction(
        template["system"]["num"],
        template["system"]["den"],
        dt=template["system"].get("dt"),
    )
    return build_regression_sample_package(
        system=system,
        object_name=template["object_name"],
        primary_workflow=template["primary_workflow"],
        boundary_tags=template.get("boundary_tags"),
        acceptance_profile=template.get("acceptance_profile"),
        metadata={
            "template_name": template["template_name"],
            "template_category": template["template_category"],
        },
        regression_assets=template.get("regression_assets"),
    )


def make_frequency_research_package() -> ClassicControlAssetPackage:
    try:
        template = load_formal_template("classic_control_frequency_research_template")
    except (FileNotFoundError, ValueError):
        return _load_frozen_case_package("classic_control_frequency_research_case_package")
    system = TransferFunction(
        template["system"]["num"],
        template["system"]["den"],
        dt=template["system"].get("dt"),
    )
    return build_regression_sample_package(
        system=system,
        object_name=template["object_name"],
        primary_workflow=template["primary_workflow"],
        boundary_tags=template.get("boundary_tags"),
        acceptance_profile=template.get("acceptance_profile"),
        metadata={
            "template_name": template["template_name"],
            "template_category": template["template_category"],
        },
        regression_assets=template.get("regression_assets"),
    )


def make_result_object_foundation_package() -> ClassicControlAssetPackage:
    try:
        template = load_formal_template("classic_control_teaching_template")
    except (FileNotFoundError, ValueError):
        return _load_frozen_case_package("classic_control_result_object_case_package")
    system = TransferFunction(
        template["system"]["num"],
        template["system"]["den"],
        dt=template["system"].get("dt"),
    )
    return build_result_object_package(
        system=system,
        object_name="model_boundary_servo_result_case",
        primary_workflow=WORKFLOW_MODEL_BOUNDARY,
        boundary_tags=tuple(template.get("boundary_tags", ())) + ("formal_result_case",),
        n_points=512,
        acceptance_profile=template.get("acceptance_profile"),
        metadata={
            "template_name": template["template_name"],
            "template_category": template["template_category"],
            "formal_case_kind": RESULT_OBJECT_PACKAGE,
            "formal_case_id": "classic_control_result_object_case_v1",
        },
    )


def make_tuning_cache_foundation_package() -> ClassicControlAssetPackage:
    try:
        template = load_formal_template("classic_control_teaching_template")
    except (FileNotFoundError, ValueError):
        return _load_frozen_case_package("classic_control_tuning_cache_case_package")
    system = TransferFunction(
        template["system"]["num"],
        template["system"]["den"],
        dt=template["system"].get("dt"),
    )
    closed_loop_system = TransferFunction(
        [50.0],
        [1.0, 4.0, 75.0],
        dt=template["system"].get("dt"),
    )
    return build_tuning_cache_package(
        system=system,
        object_name="servo_tuning_cache_case",
        controller_configuration={
            "controller_kind": "P",
            "kp": 2.0,
            "ki": 0.0,
            "kd": 0.0,
            "configuration_state": "foundation_frozen_pid_seed",
            "tuning_stage": "foundation_freeze",
            "controller_profile": "unity_feedback_gain_seed",
            "closed_loop_snapshot_id": "servo_tuning_closed_loop_v1",
        },
        closed_loop_system=closed_loop_system,
        boundary_tags=tuple(template.get("boundary_tags", ())) + ("formal_tuning_case",),
        n_points=512,
        acceptance_profile=template.get("acceptance_profile"),
        metadata={
            "template_name": template["template_name"],
            "template_category": template["template_category"],
            "formal_case_kind": TUNING_CACHE_PACKAGE,
            "formal_case_id": "classic_control_tuning_cache_case_v1",
        },
    )


hala_control_classic_validate_formal_asset_package = validate_formal_asset_package
hala_control_classic_evaluate_formal_object_bundle = evaluate_formal_object_bundle
hala_control_classic_validate_formal_object_bundle = validate_formal_object_bundle
hala_control_classic_freeze_control_object = freeze_control_object
hala_control_classic_freeze_frequency_response_record = freeze_frequency_response_record
hala_control_classic_freeze_stability_margin_archive = freeze_stability_margin_archive
hala_control_classic_freeze_explanation_report = freeze_explanation_report
hala_control_classic_evaluate_acceptance_gate = evaluate_acceptance_gate
hala_control_classic_build_result_object_package = build_result_object_package
hala_control_classic_build_tuning_cache_package = build_tuning_cache_package
hala_control_classic_build_regression_sample_package = build_regression_sample_package
hala_control_classic_save_formal_asset_package = save_formal_asset_package
hala_control_classic_load_formal_asset_package = load_formal_asset_package
hala_control_classic_load_acceptance_profile = load_acceptance_profile
hala_control_classic_list_formal_templates = list_formal_templates
hala_control_classic_load_formal_template = load_formal_template
hala_control_classic_describe_acceptance_note = describe_acceptance_note
hala_control_classic_make_foundation_case_package = make_foundation_case_package
hala_control_classic_make_teaching_example_package = make_teaching_example_package
hala_control_classic_make_frequency_research_package = make_frequency_research_package
hala_control_classic_make_result_object_foundation_package = make_result_object_foundation_package
hala_control_classic_make_tuning_cache_foundation_package = make_tuning_cache_foundation_package


__all__ = [
    "WORKFLOW_MODEL_BOUNDARY",
    "WORKFLOW_IDENTIFICATION_PREP",
    "WORKFLOW_TUNING_CONFIG",
    "RESULT_OBJECT_PACKAGE",
    "TUNING_CACHE_PACKAGE",
    "REGRESSION_SAMPLE_PACKAGE",
    "CONTROL_OBJECT_KIND",
    "FREQUENCY_RESPONSE_RECORD_KIND",
    "STABILITY_MARGIN_ARCHIVE_KIND",
    "EXPLANATION_REPORT_KIND",
    "SHARED_FOUNDATION_DIAGNOSTIC_TAGS",
    "ACCEPTANCE_NOTE_FREQUENCY_GRID_BELOW_MINIMUM_POINTS",
    "ACCEPTANCE_NOTE_PHASE_MARGIN_BELOW_TARGET",
    "ACCEPTANCE_NOTE_GAIN_MARGIN_BELOW_TARGET",
    "ACCEPTANCE_NOTE_FORMAL_OBJECT_LINKAGE_INCOMPLETE",
    "ACCEPTANCE_NOTE_NUMERIC_STABILITY_GATE_FAILED",
    "ACCEPTANCE_NOTE_BUILD_TIME_EXCEEDS_BUDGET",
    "FormalIdentity",
    "ControlObject",
    "FrequencyResponseRecord",
    "StabilityMarginArchive",
    "ClassicControlAcceptanceProfile",
    "ClassicControlAcceptanceGate",
    "ExplanationReport",
    "ClassicControlAssetPackage",
    "ClassicControlFormalObjectBundleValidation",
    "evaluate_formal_object_bundle",
    "validate_formal_object_bundle",
    "validate_formal_asset_package",
    "freeze_control_object",
    "freeze_frequency_response_record",
    "freeze_stability_margin_archive",
    "freeze_explanation_report",
    "evaluate_acceptance_gate",
    "build_result_object_package",
    "build_tuning_cache_package",
    "build_regression_sample_package",
    "save_formal_asset_package",
    "load_formal_asset_package",
    "load_acceptance_profile",
    "list_formal_templates",
    "load_formal_template",
    "describe_acceptance_note",
    "make_foundation_case_package",
    "make_teaching_example_package",
    "make_frequency_research_package",
    "make_result_object_foundation_package",
    "make_tuning_cache_foundation_package",
    "hala_control_classic_evaluate_formal_object_bundle",
    "hala_control_classic_validate_formal_object_bundle",
    "hala_control_classic_validate_formal_asset_package",
    "hala_control_classic_freeze_control_object",
    "hala_control_classic_freeze_frequency_response_record",
    "hala_control_classic_freeze_stability_margin_archive",
    "hala_control_classic_freeze_explanation_report",
    "hala_control_classic_evaluate_acceptance_gate",
    "hala_control_classic_build_result_object_package",
    "hala_control_classic_build_tuning_cache_package",
    "hala_control_classic_build_regression_sample_package",
    "hala_control_classic_save_formal_asset_package",
    "hala_control_classic_load_formal_asset_package",
    "hala_control_classic_load_acceptance_profile",
    "hala_control_classic_list_formal_templates",
    "hala_control_classic_load_formal_template",
    "hala_control_classic_describe_acceptance_note",
    "hala_control_classic_make_foundation_case_package",
    "hala_control_classic_make_teaching_example_package",
    "hala_control_classic_make_frequency_research_package",
    "hala_control_classic_make_result_object_foundation_package",
    "hala_control_classic_make_tuning_cache_foundation_package",
]
