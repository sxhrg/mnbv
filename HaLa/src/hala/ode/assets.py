from __future__ import annotations

import copy
from dataclasses import dataclass
from enum import Enum
import hashlib
import json
from functools import lru_cache
from pathlib import Path, PurePosixPath
from typing import Any, Dict, Mapping, Sequence, Tuple, Union

from hala._paths import hala_resource_root

try:
    from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
except ModuleNotFoundError:
    class DiagnosticSeverity(str, Enum):
        INFO = "info"
        WARNING = "warning"
        ERROR = "error"


    @dataclass(frozen=True)
    class DiagnosticRecord:
        code: str
        severity: DiagnosticSeverity
        message: str
        context: Dict[str, Any]

        def to_dict(self) -> Dict[str, Any]:
            return {
                "code": self.code,
                "severity": self.severity.value,
                "message": self.message,
                "context": dict(self.context),
            }


_ASSET_FILES = {
    "foundation_packet": "foundation_packet.json",
    "workspace_entry": "workspace_entry.json",
    "acceptance_report": "acceptance_report.json",
    "workspace_bundle": "workspace_bundle.json",
    "foundation_backflow_contract": "documentation/foundation_backflow_contract.json",
    "ivp_teaching_sample": "teaching_samples/ivp_teaching_sample.json",
    "bvp_shooting_method_reproduction": "research_samples/bvp_shooting_method_reproduction.json",
    "industrial_operating_condition_regression_pack": "regression_samples/industrial_operating_condition_regression_pack.json",
    "foundation_frozen_cpu_baseline": "performance_profiles/foundation_frozen_cpu_baseline.json",
    "hardware_promotion_evaluation": "performance_profiles/hardware_promotion_evaluation.json",
}


def _hala_ode_repo_root() -> Path:
    return hala_resource_root(__file__).parent


def _hala_ode_asset_dir() -> Path:
    return hala_resource_root(__file__, "hala-ode")


def _hala_ode_asset_path(name: str) -> Path:
    try:
        relative_path = _ASSET_FILES[name]
    except KeyError as exc:
        raise KeyError(f"unknown ode asset: {name}") from exc
    return _hala_ode_asset_dir() / relative_path


@lru_cache(maxsize=None)
def _hala_ode_asset_text(name: str) -> str:
    return _hala_ode_asset_path(name).read_text(encoding="utf-8")


@lru_cache(maxsize=None)
def _hala_ode_asset_json(name: str) -> Any:
    return json.loads(_hala_ode_asset_text(name))


def _hala_ode_canonical(value: Any) -> str:
    return json.dumps(value, indent=2, sort_keys=True, ensure_ascii=True)


@dataclass(frozen=True)
class OdeArchiveValidationReport:
    validation_id: str
    valid: bool
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return {
            "validation_id": self.validation_id,
            "valid": self.valid,
            "diagnostics": [item.to_dict() for item in self.diagnostics],
        }


@dataclass(frozen=True)
class OdeArchivedFormalResult:
    archive_root: Path
    workspace_bundle: Any
    validation_report: OdeArchiveValidationReport | None = None

    @property
    def runtime_workspace_bundle(self) -> Any:
        return self.workspace_bundle

    @property
    def system_definition(self) -> Any:
        return self.workspace_bundle.system_definition

    @property
    def initial_values(self) -> Any:
        return self.workspace_bundle.initial_values

    @property
    def step_trace(self) -> Any:
        return self.workspace_bundle.step_trace

    @property
    def event_audit_report(self) -> Any:
        return self.workspace_bundle.event_audit_report

    @property
    def result_archive(self) -> Any:
        return self.workspace_bundle.result_archive

    @property
    def dynamics_result_object_pack(self) -> Any:
        return self.workspace_bundle.dynamics_result_object_pack

    @property
    def time_advance_event_cache_pack(self) -> Any:
        return self.workspace_bundle.time_advance_event_cache_pack

    @property
    def workspace_records(self) -> Tuple[Dict[str, Any], ...]:
        return self.workspace_bundle.workspace_records

    @property
    def records(self) -> Tuple[Dict[str, Any], ...]:
        return self.workspace_bundle.records

    @property
    def solver_name(self) -> str:
        return self.step_trace.solver_name

    @property
    def status(self) -> str:
        return self.result_archive.status

    @property
    def message(self) -> str:
        return self.result_archive.message

    @property
    def success(self) -> bool:
        return self.status in {"success", "event_terminal"}

    @property
    def diagnostics(self) -> Tuple[DiagnosticRecord, ...]:
        return self.result_archive.diagnostics

    @property
    def n_events_found(self) -> int:
        return self.event_audit_report.event_count

    def __getattr__(self, name: str) -> Any:
        return getattr(self.workspace_bundle, name)

    def to_dict(self) -> Dict[str, Any]:
        return {
            "archive_root": str(self.archive_root),
            "validation_report": (
                None
                if self.validation_report is None
                else self.validation_report.to_dict()
            ),
            "solver_name": self.solver_name,
            "status": self.status,
            "message": self.message,
            "success": self.success,
            "n_events_found": self.n_events_found,
            "system_definition": self.system_definition.to_dict(),
            "initial_values": self.initial_values.to_dict(),
            "step_trace": self.step_trace.to_dict(),
            "event_audit_report": self.event_audit_report.to_dict(),
            "result_archive": self.result_archive.to_dict(),
            "dynamics_result_object_pack": self.dynamics_result_object_pack.to_dict(),
            "time_advance_event_cache_pack": self.time_advance_event_cache_pack.to_dict(),
            "workspace_bundle": self.workspace_bundle.to_dict(),
            "workspace_records": [dict(record) for record in self.workspace_records],
            "diagnostics": [item.to_dict() for item in self.diagnostics],
        }


def _hala_ode_archive_validation_record(
    code: str,
    severity: DiagnosticSeverity,
    message: str,
    **context: Any,
) -> DiagnosticRecord:
    return DiagnosticRecord(
        code=code,
        severity=severity,
        message=message,
        context=dict(context),
    )


def hala_ode_asset_names() -> tuple[str, ...]:
    return tuple(_ASSET_FILES.keys())


def hala_ode_asset(name: str) -> Any:
    return copy.deepcopy(_hala_ode_asset_json(name))


def hala_ode_asset_text(name: str) -> str:
    return _hala_ode_asset_text(name)


def hala_ode_asset_path(name: str) -> str:
    return str(_hala_ode_asset_path(name))


def hala_ode_asset_digest(name: str) -> str:
    payload = _hala_ode_asset_text(name).encode("utf-8")
    return hashlib.sha256(payload).hexdigest()


def hala_ode_assets() -> Dict[str, Any]:
    return {name: hala_ode_asset(name) for name in hala_ode_asset_names()}


def hala_ode_compare_assets(
    left: Mapping[str, Any],
    right: Mapping[str, Any],
) -> Dict[str, Any]:
    left_names = set(left.keys())
    right_names = set(right.keys())
    changed = []

    for name in sorted(left_names & right_names):
        left_blob = _hala_ode_canonical(left[name])
        right_blob = _hala_ode_canonical(right[name])
        if left_blob != right_blob:
            changed.append(
                {
                    "asset": name,
                    "left_digest": hashlib.sha256(left_blob.encode("utf-8")).hexdigest(),
                    "right_digest": hashlib.sha256(right_blob.encode("utf-8")).hexdigest(),
                }
            )

    return {
        "added": sorted(right_names - left_names),
        "removed": sorted(left_names - right_names),
        "changed": changed,
    }


def hala_ode_archive_assets(root: Union[str, Path]) -> Dict[str, str]:
    root_path = Path(root)
    root_path.mkdir(parents=True, exist_ok=True)

    written: Dict[str, str] = {}
    for name, relative_path in _ASSET_FILES.items():
        target = root_path / relative_path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(_hala_ode_asset_text(name), encoding="utf-8")
        written[name] = str(target)
    return written


def _hala_ode_record_payload(record: Any) -> Dict[str, Any]:
    if isinstance(record, Mapping):
        return dict(record)

    to_dict = getattr(record, "to_dict", None)
    if callable(to_dict):
        payload = to_dict()
        if not isinstance(payload, Mapping):
            raise TypeError("record.to_dict() must return a mapping")
        return dict(payload)

    raise TypeError("record must be a mapping or define to_dict()")


def _hala_ode_archive_relative_path(asset_path: Any) -> Path:
    normalized = str(asset_path).strip().replace("\\", "/")
    if not normalized:
        raise ValueError("record asset_path must be non-empty")
    if normalized.startswith("/") or (len(normalized) >= 2 and normalized[1] == ":"):
        raise ValueError("record asset_path must be relative to the archive root")

    archive_path = normalized if normalized.endswith(".json") else f"{normalized}.json"
    pure_path = PurePosixPath(archive_path)
    if any(part in {"", ".", ".."} for part in pure_path.parts):
        raise ValueError("record asset_path must not contain '.', '..', or empty path segments")

    return Path(*pure_path.parts)


def _hala_ode_load_archive_mapping(path: Path, *, label: str) -> Dict[str, Any]:
    try:
        payload = json.loads(path.read_text(encoding="utf-8"))
    except OSError as exc:
        raise ValueError(f"{label} could not be read: {exc}") from exc
    except json.JSONDecodeError as exc:
        raise ValueError(f"{label} is not valid JSON: {exc}") from exc

    if not isinstance(payload, Mapping):
        raise ValueError(f"{label} must decode to a mapping")
    return dict(payload)


def _hala_ode_runtime_bundle_mapping(
    payload: Mapping[str, Any],
    field_name: str,
) -> Dict[str, Any]:
    value = payload.get(field_name)
    if not isinstance(value, Mapping):
        raise ValueError(f"runtime_workspace_bundle.{field_name} must be a mapping")
    return dict(value)


def _hala_ode_runtime_bundle_workspace_records(
    payload: Mapping[str, Any],
) -> Tuple[Dict[str, Any], ...]:
    records = payload.get("workspace_records")
    if not isinstance(records, Sequence) or isinstance(records, (str, bytes)):
        raise ValueError("runtime_workspace_bundle.workspace_records must be a sequence")

    normalized = []
    for index, record in enumerate(records):
        if not isinstance(record, Mapping):
            raise ValueError(
                "runtime_workspace_bundle.workspace_records"
                f"[{index}] must be a mapping"
            )
        normalized.append(dict(record))
    return tuple(normalized)


def _hala_ode_expected_archived_runtime_records(
    bundle_payload: Mapping[str, Any],
) -> Tuple[Dict[str, Any], ...]:
    from ._foundation import (
        HALA_ODE_OBJECT_SCHEMA_VERSION,
        HALA_ODE_OBJECT_VERSION_TAG,
        HALA_ODE_PROJECT_ENTRY,
        HALA_ODE_SCHEDULER_ENTRY,
        HALA_ODE_WORKSPACE_ENTRY,
        _ODE_DYNAMICS_RESULT_OBJECT_PACK_ASSET_PATH,
        _ODE_DYNAMICS_RESULT_OBJECT_PACK_ID,
        _ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH,
        _ODE_RUNTIME_WORKSPACE_BUNDLE_ID,
        _ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ASSET_PATH,
        _ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ID,
    )

    dynamics_pack = _hala_ode_runtime_bundle_mapping(
        bundle_payload, "dynamics_result_object_pack"
    )
    time_pack = _hala_ode_runtime_bundle_mapping(
        bundle_payload, "time_advance_event_cache_pack"
    )
    system_definition = _hala_ode_runtime_bundle_mapping(
        dynamics_pack, "system_definition"
    )
    result_archive = _hala_ode_runtime_bundle_mapping(
        dynamics_pack, "result_archive"
    )
    initial_values = _hala_ode_runtime_bundle_mapping(
        time_pack, "initial_values"
    )
    step_trace = _hala_ode_runtime_bundle_mapping(time_pack, "step_trace")
    event_audit_report = _hala_ode_runtime_bundle_mapping(
        time_pack, "event_audit_report"
    )
    workspace_records = _hala_ode_runtime_bundle_workspace_records(bundle_payload)

    _hala_ode_validate_archived_frozen_binding(
        bundle_payload,
        "runtime_workspace_bundle",
        expected_asset_path=_ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH,
        expected_bundle_id=_ODE_RUNTIME_WORKSPACE_BUNDLE_ID,
    )
    _hala_ode_validate_archived_frozen_binding(
        dynamics_pack,
        "dynamics_result_object_pack",
        expected_asset_path=_ODE_DYNAMICS_RESULT_OBJECT_PACK_ASSET_PATH,
        expected_pack_id=_ODE_DYNAMICS_RESULT_OBJECT_PACK_ID,
    )
    _hala_ode_validate_archived_frozen_binding(
        time_pack,
        "time_advance_event_cache_pack",
        expected_asset_path=_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ASSET_PATH,
        expected_pack_id=_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ID,
    )
    _hala_ode_validate_archived_frozen_binding(
        system_definition,
        "system_definition",
        expected_asset_path="dynamics_result_object_pack/system_definition_object",
    )
    _hala_ode_validate_archived_frozen_binding(
        result_archive,
        "result_archive",
        expected_asset_path="dynamics_result_object_pack/result_archive",
    )
    _hala_ode_validate_archived_frozen_binding(
        initial_values,
        "initial_values",
        expected_asset_path="time_advance_event_cache_pack/initial_value_specification",
    )
    _hala_ode_validate_archived_frozen_binding(
        step_trace,
        "step_trace",
        expected_asset_path="time_advance_event_cache_pack/step_trace_record",
    )
    _hala_ode_validate_archived_frozen_binding(
        event_audit_report,
        "event_audit_report",
        expected_asset_path="time_advance_event_cache_pack/event_audit_report",
    )
    if dynamics_pack.get("integration_targets") != time_pack.get("integration_targets"):
        raise ValueError(
            "runtime_workspace_bundle.integration_targets must match across runtime packs"
        )
    if initial_values.get("system_id") != system_definition.get("system_id"):
        raise ValueError(
            "runtime_workspace_bundle.initial_values.system_id must match "
            "dynamics_result_object_pack.system_definition.system_id"
        )
    if step_trace != result_archive.get("step_trace"):
        raise ValueError(
            "runtime_workspace_bundle.step_trace must match "
            "dynamics_result_object_pack.result_archive.step_trace"
        )
    if initial_values != result_archive.get("initial_values"):
        raise ValueError(
            "runtime_workspace_bundle.initial_values must match "
            "dynamics_result_object_pack.result_archive.initial_values"
        )
    if bundle_payload.get("bundle_id") != _ODE_RUNTIME_WORKSPACE_BUNDLE_ID:
        raise ValueError(
            "runtime_workspace_bundle.bundle_id must equal "
            f"{_ODE_RUNTIME_WORKSPACE_BUNDLE_ID}"
        )
    if (
        bundle_payload.get("workspace_entry") != HALA_ODE_WORKSPACE_ENTRY
        or bundle_payload.get("workspace_entry") != dynamics_pack.get("workspace_entry")
        or bundle_payload.get("workspace_entry") != time_pack.get("workspace_entry")
    ):
        raise ValueError(
            "runtime_workspace_bundle.workspace_entry must match runtime pack workspace_entry"
        )
    if (
        bundle_payload.get("scheduler_entry") != HALA_ODE_SCHEDULER_ENTRY
        or bundle_payload.get("scheduler_entry") != dynamics_pack.get("scheduler_entry")
        or bundle_payload.get("scheduler_entry") != time_pack.get("scheduler_entry")
    ):
        raise ValueError(
            "runtime_workspace_bundle.scheduler_entry must match runtime pack scheduler_entry"
        )
    if (
        bundle_payload.get("project_entry") != HALA_ODE_PROJECT_ENTRY
        or bundle_payload.get("project_entry") != dynamics_pack.get("project_entry")
        or bundle_payload.get("project_entry") != time_pack.get("project_entry")
    ):
        raise ValueError(
            "runtime_workspace_bundle.project_entry must match runtime pack project_entry"
        )
    if bundle_payload.get("schema_version") != HALA_ODE_OBJECT_SCHEMA_VERSION:
        raise ValueError(
            "runtime_workspace_bundle.schema_version must equal the frozen ODE object schema version"
        )
    if bundle_payload.get("version_tag") != HALA_ODE_OBJECT_VERSION_TAG:
        raise ValueError(
            "runtime_workspace_bundle.version_tag must equal the frozen ODE object version tag"
        )
    if bundle_payload.get("asset_path") != _ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH:
        raise ValueError(
            "runtime_workspace_bundle.asset_path must equal the frozen asset path "
            f"{_ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH}"
        )

    expected_records = (
        dynamics_pack,
        time_pack,
        system_definition,
        initial_values,
        step_trace,
        event_audit_report,
        result_archive,
    )
    if workspace_records != expected_records:
        raise ValueError(
            "runtime_workspace_bundle.workspace_records must preserve the canonical runtime record ordering"
        )
    return workspace_records


def hala_ode_archive_workspace_records(
    root: Union[str, Path],
    records: Sequence[Any],
) -> Dict[str, str]:
    root_path = Path(root)
    root_path.mkdir(parents=True, exist_ok=True)

    written: Dict[str, str] = {}
    for index, record in enumerate(records):
        payload = _hala_ode_record_payload(record)
        if "asset_path" not in payload:
            raise ValueError(f"workspace record at index {index} must define asset_path")

        relative_path = _hala_ode_archive_relative_path(payload["asset_path"])
        archive_name = relative_path.as_posix()
        if archive_name in written:
            raise ValueError(f"duplicate workspace record asset_path: {payload['asset_path']}")

        target = root_path / relative_path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(_hala_ode_canonical(payload), encoding="utf-8")
        written[archive_name] = str(target)

    return written


def _hala_ode_canonical_workspace_records(formal_result: Any) -> Sequence[Any]:
    from ._foundation import hala_ode_workspace_bundle_from_formal_result

    return hala_ode_workspace_bundle_from_formal_result(formal_result).workspace_records


def _hala_ode_canonical_runtime_workspace_bundle(formal_result: Any) -> Dict[str, Any]:
    from ._foundation import hala_ode_workspace_bundle_from_formal_result

    return hala_ode_workspace_bundle_from_formal_result(formal_result).to_dict()


def hala_ode_archive_runtime_workspace_bundle(
    root: Union[str, Path],
    formal_result: Any,
) -> str:
    root_path = Path(root)
    root_path.mkdir(parents=True, exist_ok=True)
    payload = _hala_ode_canonical_runtime_workspace_bundle(formal_result)
    target = root_path / _hala_ode_archive_relative_path(payload["asset_path"])
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(_hala_ode_canonical(payload), encoding="utf-8")
    return str(target)


def hala_ode_archive_formal_result(root: Union[str, Path], formal_result: Any) -> Dict[str, str]:
    return hala_ode_archive_workspace_records(
        root, _hala_ode_canonical_workspace_records(formal_result)
    )


def hala_ode_archive_workspace_package(
    root: Union[str, Path],
    formal_result: Any,
) -> Dict[str, Any]:
    root_path = Path(root)
    return {
        "foundation_assets": hala_ode_archive_assets(root_path),
        "workspace_records": hala_ode_archive_formal_result(root_path, formal_result),
        "runtime_workspace_bundle": hala_ode_archive_runtime_workspace_bundle(
            root_path, formal_result
        ),
    }


def hala_ode_validate_archived_workspace_package(
    root: Union[str, Path],
) -> OdeArchiveValidationReport:
    from ._foundation import _ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH

    root_path = Path(root)
    diagnostics = []
    valid = True

    if not root_path.exists():
        diagnostics.append(
            _hala_ode_archive_validation_record(
                "HALA_ODE_ARCHIVE_ROOT_MISSING",
                DiagnosticSeverity.WARNING,
                "archived ODE workspace package root does not exist",
                root=str(root_path),
            )
        )
        return OdeArchiveValidationReport(
            validation_id="archived_workspace_package.ode_ivp",
            valid=False,
            diagnostics=tuple(diagnostics),
        )

    if not root_path.is_dir():
        diagnostics.append(
            _hala_ode_archive_validation_record(
                "HALA_ODE_ARCHIVE_ROOT_INVALID",
                DiagnosticSeverity.WARNING,
                "archived ODE workspace package root must be a directory",
                root=str(root_path),
            )
        )
        return OdeArchiveValidationReport(
            validation_id="archived_workspace_package.ode_ivp",
            valid=False,
            diagnostics=tuple(diagnostics),
        )

    for asset_name, relative_path in _ASSET_FILES.items():
        asset_path = root_path / relative_path
        if not asset_path.exists():
            diagnostics.append(
                _hala_ode_archive_validation_record(
                    "HALA_ODE_ARCHIVE_FOUNDATION_ASSET_MISSING",
                    DiagnosticSeverity.WARNING,
                    "archived ODE workspace package is missing a frozen foundation asset",
                    asset_name=asset_name,
                    expected_path=str(asset_path),
                )
            )
            valid = False
            continue

        try:
            archived_asset = _hala_ode_load_archive_mapping(
                asset_path,
                label=f"frozen foundation asset {asset_name}",
            )
        except ValueError as exc:
            diagnostics.append(
                _hala_ode_archive_validation_record(
                    "HALA_ODE_ARCHIVE_FOUNDATION_ASSET_LOAD_FAILED",
                    DiagnosticSeverity.WARNING,
                    "archived ODE foundation asset could not be loaded as a mapping",
                    asset_name=asset_name,
                    asset_path=str(asset_path),
                    error=str(exc),
                )
            )
            valid = False
            continue

        if archived_asset != _hala_ode_asset_json(asset_name):
            diagnostics.append(
                _hala_ode_archive_validation_record(
                    "HALA_ODE_ARCHIVE_FOUNDATION_ASSET_CONTENT_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "archived ODE foundation asset content does not match the frozen resource",
                    asset_name=asset_name,
                    asset_path=str(asset_path),
                )
            )
            valid = False

    runtime_bundle_path = root_path / _hala_ode_archive_relative_path(
        _ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH
    )
    runtime_records: Tuple[Dict[str, Any], ...] = ()
    if not runtime_bundle_path.exists():
        diagnostics.append(
            _hala_ode_archive_validation_record(
                "HALA_ODE_ARCHIVE_RUNTIME_BUNDLE_MISSING",
                DiagnosticSeverity.WARNING,
                "archived ODE workspace package is missing the runtime workspace bundle",
                expected_path=str(runtime_bundle_path),
            )
        )
        valid = False
    else:
        try:
            runtime_bundle = _hala_ode_load_archive_mapping(
                runtime_bundle_path,
                label="runtime workspace bundle",
            )
            runtime_records = _hala_ode_expected_archived_runtime_records(runtime_bundle)
        except ValueError as exc:
            diagnostics.append(
                _hala_ode_archive_validation_record(
                    "HALA_ODE_ARCHIVE_RUNTIME_BUNDLE_INVALID",
                    DiagnosticSeverity.WARNING,
                    "archived ODE runtime workspace bundle does not satisfy the canonical runtime contract",
                    asset_path=str(runtime_bundle_path),
                    error=str(exc),
                )
            )
            valid = False

    seen_record_paths = set()
    for index, record in enumerate(runtime_records):
        asset_path = record.get("asset_path")
        if asset_path in seen_record_paths:
            diagnostics.append(
                _hala_ode_archive_validation_record(
                    "HALA_ODE_ARCHIVE_RUNTIME_RECORD_DUPLICATE",
                    DiagnosticSeverity.WARNING,
                    "archived ODE runtime workspace bundle contains duplicate record asset_path values",
                    asset_path=str(asset_path),
                    record_index=index,
                )
            )
            valid = False
            continue
        seen_record_paths.add(asset_path)

        try:
            record_path = root_path / _hala_ode_archive_relative_path(asset_path)
        except ValueError as exc:
            diagnostics.append(
                _hala_ode_archive_validation_record(
                    "HALA_ODE_ARCHIVE_RUNTIME_RECORD_INVALID_PATH",
                    DiagnosticSeverity.WARNING,
                    "archived ODE runtime workspace record uses an invalid relative asset_path",
                    asset_path=str(asset_path),
                    record_index=index,
                    error=str(exc),
                )
            )
            valid = False
            continue

        if not record_path.exists():
            diagnostics.append(
                _hala_ode_archive_validation_record(
                    "HALA_ODE_ARCHIVE_RUNTIME_RECORD_MISSING",
                    DiagnosticSeverity.WARNING,
                    "archived ODE runtime workspace package is missing a runtime record",
                    asset_path=str(asset_path),
                    expected_path=str(record_path),
                )
            )
            valid = False
            continue

        try:
            archived_record = _hala_ode_load_archive_mapping(
                record_path,
                label=f"runtime workspace record {asset_path}",
            )
        except ValueError as exc:
            diagnostics.append(
                _hala_ode_archive_validation_record(
                    "HALA_ODE_ARCHIVE_RUNTIME_RECORD_LOAD_FAILED",
                    DiagnosticSeverity.WARNING,
                    "archived ODE runtime workspace record could not be loaded as a mapping",
                    asset_path=str(asset_path),
                    record_path=str(record_path),
                    error=str(exc),
                )
            )
            valid = False
            continue

        if archived_record != record:
            diagnostics.append(
                _hala_ode_archive_validation_record(
                    "HALA_ODE_ARCHIVE_RUNTIME_RECORD_CONTENT_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "archived ODE runtime workspace record content does not match the runtime bundle payload",
                    asset_path=str(asset_path),
                    record_path=str(record_path),
                )
            )
            valid = False

    if valid:
        diagnostics.append(
            _hala_ode_archive_validation_record(
                "HALA_ODE_ARCHIVE_VALIDATED",
                DiagnosticSeverity.INFO,
                "archived ODE workspace package matches the canonical frozen assets and runtime bundle records",
                root=str(root_path),
            )
        )

    return OdeArchiveValidationReport(
        validation_id="archived_workspace_package.ode_ivp",
        valid=valid,
        diagnostics=tuple(diagnostics),
    )


def _hala_ode_require_valid_archived_workspace_package(
    root: Union[str, Path],
) -> OdeArchiveValidationReport:
    report = hala_ode_validate_archived_workspace_package(root)
    if report.valid:
        return report

    codes = []
    for item in report.diagnostics:
        if item.code not in codes:
            codes.append(item.code)
    code_summary = ", ".join(codes) if codes else "HALA_ODE_ARCHIVE_VALIDATION_FAILED"
    raise ValueError(
        "archived ODE workspace package failed validation: "
        f"{code_summary}; call hala_ode_validate_archived_workspace_package() "
        "for detailed diagnostics"
    )


def _hala_ode_archived_runtime_bundle_mapping(root: Union[str, Path]) -> Dict[str, Any]:
    from ._foundation import _ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH

    root_path = Path(root)
    if not root_path.exists():
        raise ValueError("archived ODE runtime root does not exist")
    if not root_path.is_dir():
        raise ValueError("archived ODE runtime root must be a directory")

    bundle_path = root_path / _hala_ode_archive_relative_path(
        _ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH
    )
    if not bundle_path.exists():
        raise ValueError("archived ODE runtime workspace bundle is missing")

    bundle_payload = _hala_ode_load_archive_mapping(
        bundle_path,
        label="runtime workspace bundle",
    )
    runtime_records = _hala_ode_expected_archived_runtime_records(bundle_payload)
    seen_record_paths = set()
    for index, record in enumerate(runtime_records):
        asset_path = record.get("asset_path")
        if asset_path in seen_record_paths:
            raise ValueError(
                "archived ODE runtime workspace bundle contains duplicate record "
                f"asset_path values: {asset_path}"
            )
        seen_record_paths.add(asset_path)

        record_path = root_path / _hala_ode_archive_relative_path(asset_path)
        if not record_path.exists():
            raise ValueError(
                "archived ODE runtime workspace package is missing a runtime record: "
                f"{asset_path}"
            )
        archived_record = _hala_ode_load_archive_mapping(
            record_path,
            label=f"runtime workspace record {asset_path}",
        )
        if archived_record != record:
            raise ValueError(
                "archived ODE runtime workspace record content does not match the "
                f"runtime bundle payload: {asset_path}"
            )

    return bundle_payload


def _hala_ode_required_mapping(
    payload: Mapping[str, Any],
    field_name: str,
    owner: str,
) -> Dict[str, Any]:
    value = payload.get(field_name)
    if not isinstance(value, Mapping):
        raise ValueError(f"{owner}.{field_name} must be a mapping")
    return dict(value)


def _hala_ode_optional_mapping(
    payload: Mapping[str, Any],
    field_name: str,
    owner: str,
) -> Dict[str, Any] | None:
    value = payload.get(field_name)
    if value is None:
        return None
    if not isinstance(value, Mapping):
        raise ValueError(f"{owner}.{field_name} must be a mapping when present")
    return dict(value)


def _hala_ode_sequence_items(
    payload: Mapping[str, Any],
    field_name: str,
    owner: str,
) -> Tuple[Any, ...]:
    value = payload.get(field_name, ())
    if not isinstance(value, Sequence) or isinstance(value, (str, bytes)):
        raise ValueError(f"{owner}.{field_name} must be a sequence")
    return tuple(value)


def _hala_ode_required_value(
    payload: Mapping[str, Any],
    field_name: str,
    owner: str,
) -> Any:
    if field_name not in payload:
        raise ValueError(f"{owner}.{field_name} must be present in archived ODE runtime payload")
    return payload[field_name]


def _hala_ode_validate_archived_frozen_binding(
    payload: Mapping[str, Any],
    owner: str,
    *,
    expected_asset_path: str,
    expected_pack_id: str | None = None,
    expected_bundle_id: str | None = None,
) -> None:
    from ._foundation import (
        HALA_ODE_OBJECT_SCHEMA_VERSION,
        HALA_ODE_OBJECT_VERSION_TAG,
        HALA_ODE_PROJECT_ENTRY,
        HALA_ODE_SCHEDULER_ENTRY,
        HALA_ODE_WORKSPACE_ENTRY,
    )

    if expected_pack_id is not None:
        if _hala_ode_required_value(payload, "pack_id", owner) != expected_pack_id:
            raise ValueError(f"{owner}.pack_id must equal the frozen pack id {expected_pack_id}")
    if expected_bundle_id is not None:
        if _hala_ode_required_value(payload, "bundle_id", owner) != expected_bundle_id:
            raise ValueError(
                f"{owner}.bundle_id must equal the frozen bundle id {expected_bundle_id}"
            )
    if _hala_ode_required_value(payload, "workspace_entry", owner) != HALA_ODE_WORKSPACE_ENTRY:
        raise ValueError(
            f"{owner}.workspace_entry must equal the frozen workspace entry {HALA_ODE_WORKSPACE_ENTRY}"
        )
    if _hala_ode_required_value(payload, "scheduler_entry", owner) != HALA_ODE_SCHEDULER_ENTRY:
        raise ValueError(
            f"{owner}.scheduler_entry must equal the frozen scheduler entry {HALA_ODE_SCHEDULER_ENTRY}"
        )
    if _hala_ode_required_value(payload, "project_entry", owner) != HALA_ODE_PROJECT_ENTRY:
        raise ValueError(
            f"{owner}.project_entry must equal the frozen project entry {HALA_ODE_PROJECT_ENTRY}"
        )
    if _hala_ode_required_value(payload, "schema_version", owner) != HALA_ODE_OBJECT_SCHEMA_VERSION:
        raise ValueError(
            f"{owner}.schema_version must equal the frozen ODE object schema version"
        )
    if _hala_ode_required_value(payload, "version_tag", owner) != HALA_ODE_OBJECT_VERSION_TAG:
        raise ValueError(f"{owner}.version_tag must equal the frozen ODE object version tag")
    if _hala_ode_required_value(payload, "asset_path", owner) != expected_asset_path:
        raise ValueError(
            f"{owner}.asset_path must equal the frozen asset path {expected_asset_path}"
        )


def _hala_ode_diagnostic_record_from_mapping(payload: Mapping[str, Any]) -> DiagnosticRecord:
    severity_value = payload.get("severity")
    if isinstance(severity_value, DiagnosticSeverity):
        severity = severity_value
    else:
        try:
            severity = DiagnosticSeverity(str(severity_value))
        except ValueError as exc:
            raise ValueError("diagnostic.severity must be info, warning, or error") from exc

    context = payload.get("context", {})
    if not isinstance(context, Mapping):
        raise ValueError("diagnostic.context must be a mapping")

    return DiagnosticRecord(
        code=str(payload.get("code", "")),
        severity=severity,
        message=str(payload.get("message", "")),
        context=dict(context),
    )


def _hala_ode_parameter_binding_from_mapping(payload: Mapping[str, Any]) -> Any:
    from ._foundation import hala_ode_parameter_binding

    return hala_ode_parameter_binding(
        payload.get("parameter_name", ""),
        payload.get("parameter_value", 0.0),
        payload.get("source_tag", ""),
        role=payload.get("role", "model_parameter"),
    )


def _hala_ode_event_rule_contract_from_mapping(payload: Mapping[str, Any]) -> Any:
    from ._foundation import hala_ode_event_rule_contract

    return hala_ode_event_rule_contract(
        payload.get("rule_name", ""),
        payload.get("direction", ""),
        payload.get("terminal", False),
        payload.get("enabled", False),
        payload.get("source_tag", ""),
    )


def _hala_ode_error_control_profile_from_mapping(payload: Mapping[str, Any]) -> Any:
    from ._foundation import hala_ode_error_control_profile

    return hala_ode_error_control_profile(
        payload.get("solver_name", ""),
        method_family=payload.get("method_family", ""),
        step_controller=payload.get("step_controller", ""),
        tolerance_mode=payload.get("tolerance_mode", ""),
        error_norm_kind=payload.get("error_norm_kind", ""),
        rtol=payload.get("rtol", 0.0),
        atol=payload.get("atol", 0.0),
        max_steps=payload.get("max_steps", 0),
        initial_step=payload.get("initial_step", 0.0),
        min_step=payload.get("min_step", 0.0),
        max_step=payload.get("max_step", 0.0),
        adaptive=payload.get("adaptive", False),
        dense_output=payload.get("dense_output", False),
    )


def _hala_ode_system_definition_from_mapping(payload: Mapping[str, Any]) -> Any:
    from ._foundation import hala_ode_system_definition

    _hala_ode_validate_archived_frozen_binding(
        payload,
        "system_definition",
        expected_asset_path="dynamics_result_object_pack/system_definition_object",
    )
    return hala_ode_system_definition(
        payload.get("system_id", ""),
        payload.get("system_type", ""),
        payload.get("n_vars", 0),
        parameter_names=_hala_ode_sequence_items(
            payload,
            "parameter_names",
            "system_definition",
        ),
        event_rule_names=_hala_ode_sequence_items(
            payload,
            "event_rule_names",
            "system_definition",
        ),
        parameter_bindings=tuple(
            _hala_ode_parameter_binding_from_mapping(item)
            for item in _hala_ode_sequence_items(
                payload,
                "parameter_bindings",
                "system_definition",
            )
        ),
        event_rule_contracts=tuple(
            _hala_ode_event_rule_contract_from_mapping(item)
            for item in _hala_ode_sequence_items(
                payload,
                "event_rule_contracts",
                "system_definition",
            )
        ),
        integration_targets=_hala_ode_sequence_items(
            payload,
            "integration_targets",
            "system_definition",
        ),
    )


def _hala_ode_initial_value_specification_from_mapping(payload: Mapping[str, Any]) -> Any:
    from ._foundation import hala_ode_initial_value_specification

    _hala_ode_validate_archived_frozen_binding(
        payload,
        "initial_values",
        expected_asset_path="time_advance_event_cache_pack/initial_value_specification",
    )
    return hala_ode_initial_value_specification(
        payload.get("system_id", ""),
        payload.get("t0", 0.0),
        _hala_ode_sequence_items(
            payload,
            "state_labels",
            "initial_values",
        ),
        _hala_ode_sequence_items(
            payload,
            "y0",
            "initial_values",
        ),
        payload.get("source_tag", ""),
        payload.get("consistent", False),
    )


def _hala_ode_step_trace_record_from_mapping(
    payload: Mapping[str, Any],
    *,
    system_definition: Any,
    initial_values: Any,
) -> Any:
    from ._foundation import hala_ode_step_trace_record

    _hala_ode_validate_archived_frozen_binding(
        payload,
        "step_trace",
        expected_asset_path="time_advance_event_cache_pack/step_trace_record",
    )
    error_control_payload = _hala_ode_optional_mapping(
        payload,
        "error_control_profile",
        "step_trace",
    )
    return hala_ode_step_trace_record(
        payload.get("system_id", ""),
        payload.get("solver_name", ""),
        {
            "t": _hala_ode_sequence_items(payload, "time_grid", "step_trace"),
            "y": _hala_ode_sequence_items(payload, "state_preview", "step_trace"),
        },
        rejected_steps=payload.get("rejected_steps", 0),
        event_hits=payload.get("event_hits", 0),
        error_control_profile=(
            None
            if error_control_payload is None
            else _hala_ode_error_control_profile_from_mapping(error_control_payload)
        ),
        n_vars=system_definition.n_vars,
        accepted_steps=payload.get("accepted_steps", 0),
        initial_state=initial_values.y0,
    )


def _hala_ode_event_object_from_mapping(payload: Mapping[str, Any], *, system_definition: Any) -> Any:
    from ._foundation import hala_ode_event_object

    _hala_ode_validate_archived_frozen_binding(
        payload,
        "event_object",
        expected_asset_path="time_advance_event_cache_pack/event_object",
    )
    return hala_ode_event_object(
        payload.get("system_id", ""),
        payload.get("rule_name", ""),
        payload.get("event_index", 0),
        payload.get("t_event", 0.0),
        _hala_ode_sequence_items(payload, "state_snapshot", "event_object"),
        payload.get("direction", ""),
        payload.get("terminal", False),
        source_tag=payload.get("source_tag", ""),
        system_definition=system_definition,
    )


def _hala_ode_root_location_record_from_mapping(
    payload: Mapping[str, Any],
    *,
    system_definition: Any,
) -> Any:
    from ._foundation import hala_ode_root_location_record

    _hala_ode_validate_archived_frozen_binding(
        payload,
        "root_location_record",
        expected_asset_path="time_advance_event_cache_pack/root_location_record",
    )
    return hala_ode_root_location_record(
        payload.get("system_id", ""),
        payload.get("rule_name", ""),
        payload.get("event_index", 0),
        payload.get("bracket_start_time", 0.0),
        payload.get("bracket_end_time", 0.0),
        payload.get("located_time", 0.0),
        payload.get("location_method", ""),
        payload.get("direction", ""),
        payload.get("terminal", False),
        source_tag=payload.get("source_tag", ""),
        system_definition=system_definition,
    )


def _hala_ode_jump_state_pack_from_mapping(payload: Mapping[str, Any], *, system_definition: Any) -> Any:
    from ._foundation import hala_ode_jump_state_pack

    _hala_ode_validate_archived_frozen_binding(
        payload,
        "jump_state_pack",
        expected_asset_path="time_advance_event_cache_pack/jump_state_pack",
    )
    return hala_ode_jump_state_pack(
        payload.get("system_id", ""),
        payload.get("rule_name", ""),
        payload.get("event_index", 0),
        payload.get("t_event", 0.0),
        payload.get("pre_event_time", 0.0),
        payload.get("post_event_time", 0.0),
        _hala_ode_sequence_items(payload, "pre_event_state", "jump_state_pack"),
        _hala_ode_sequence_items(payload, "event_state", "jump_state_pack"),
        _hala_ode_sequence_items(payload, "post_event_state", "jump_state_pack"),
        payload.get("jump_applied", False),
        payload.get("terminal", False),
        source_tag=payload.get("source_tag", ""),
        system_definition=system_definition,
    )


def _hala_ode_event_audit_report_from_mapping(
    payload: Mapping[str, Any],
    *,
    system_definition: Any,
    step_trace: Any,
) -> Any:
    from ._foundation import OdeEventAuditReport, hala_ode_validate_event_audit_report

    _hala_ode_validate_archived_frozen_binding(
        payload,
        "event_audit_report",
        expected_asset_path="time_advance_event_cache_pack/event_audit_report",
    )
    report = OdeEventAuditReport(
        system_id=str(payload.get("system_id", "")),
        solver_name=str(payload.get("solver_name", "")),
        event_count=int(payload.get("event_count", 0)),
        terminal_event_count=int(payload.get("terminal_event_count", 0)),
        event_objects=tuple(
            _hala_ode_event_object_from_mapping(item, system_definition=system_definition)
            for item in _hala_ode_sequence_items(
                payload,
                "event_objects",
                "event_audit_report",
            )
        ),
        root_location_records=tuple(
            _hala_ode_root_location_record_from_mapping(
                item,
                system_definition=system_definition,
            )
            for item in _hala_ode_sequence_items(
                payload,
                "root_location_records",
                "event_audit_report",
            )
        ),
        jump_state_packs=tuple(
            _hala_ode_jump_state_pack_from_mapping(
                item,
                system_definition=system_definition,
            )
            for item in _hala_ode_sequence_items(
                payload,
                "jump_state_packs",
                "event_audit_report",
            )
        ),
        diagnostics=tuple(
            _hala_ode_diagnostic_record_from_mapping(item)
            for item in _hala_ode_sequence_items(
                payload,
                "diagnostics",
                "event_audit_report",
            )
        ),
    )
    return hala_ode_validate_event_audit_report(
        report,
        system_definition=system_definition,
        step_trace=step_trace,
    )


def _hala_ode_result_archive_from_mapping(
    payload: Mapping[str, Any],
    *,
    system_definition: Any,
    initial_values: Any,
    step_trace: Any,
) -> Any:
    from ._foundation import hala_ode_build_result_archive

    _hala_ode_validate_archived_frozen_binding(
        payload,
        "result_archive",
        expected_asset_path="dynamics_result_object_pack/result_archive",
    )
    return hala_ode_build_result_archive(
        system_definition,
        initial_values,
        step_trace,
        status=payload.get("status", ""),
        message=payload.get("message", ""),
        diagnostics=tuple(
            _hala_ode_diagnostic_record_from_mapping(item)
            for item in _hala_ode_sequence_items(
                payload,
                "diagnostics",
                "result_archive",
            )
        ),
    )


def _hala_ode_runtime_workspace_bundle_from_mapping(payload: Mapping[str, Any]) -> Any:
    from ._foundation import (
        OdeRuntimeWorkspaceBundle,
        _ODE_DYNAMICS_RESULT_OBJECT_PACK_ASSET_PATH,
        _ODE_DYNAMICS_RESULT_OBJECT_PACK_ID,
        _ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH,
        _ODE_RUNTIME_WORKSPACE_BUNDLE_ID,
        _ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ASSET_PATH,
        _ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ID,
        hala_ode_dynamics_result_object_pack,
        hala_ode_time_advance_event_cache_pack,
        hala_ode_validate_runtime_workspace_bundle,
    )

    _hala_ode_validate_archived_frozen_binding(
        payload,
        "runtime_workspace_bundle",
        expected_asset_path=_ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH,
        expected_bundle_id=_ODE_RUNTIME_WORKSPACE_BUNDLE_ID,
    )
    dynamics_pack_payload = _hala_ode_required_mapping(
        payload,
        "dynamics_result_object_pack",
        "runtime_workspace_bundle",
    )
    time_pack_payload = _hala_ode_required_mapping(
        payload,
        "time_advance_event_cache_pack",
        "runtime_workspace_bundle",
    )
    _hala_ode_validate_archived_frozen_binding(
        dynamics_pack_payload,
        "dynamics_result_object_pack",
        expected_asset_path=_ODE_DYNAMICS_RESULT_OBJECT_PACK_ASSET_PATH,
        expected_pack_id=_ODE_DYNAMICS_RESULT_OBJECT_PACK_ID,
    )
    _hala_ode_validate_archived_frozen_binding(
        time_pack_payload,
        "time_advance_event_cache_pack",
        expected_asset_path=_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ASSET_PATH,
        expected_pack_id=_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ID,
    )

    system_definition = _hala_ode_system_definition_from_mapping(
        _hala_ode_required_mapping(
            dynamics_pack_payload,
            "system_definition",
            "dynamics_result_object_pack",
        )
    )
    initial_values = _hala_ode_initial_value_specification_from_mapping(
        _hala_ode_required_mapping(
            time_pack_payload,
            "initial_values",
            "time_advance_event_cache_pack",
        )
    )
    step_trace = _hala_ode_step_trace_record_from_mapping(
        _hala_ode_required_mapping(
            time_pack_payload,
            "step_trace",
            "time_advance_event_cache_pack",
        ),
        system_definition=system_definition,
        initial_values=initial_values,
    )
    event_audit_report = _hala_ode_event_audit_report_from_mapping(
        _hala_ode_required_mapping(
            time_pack_payload,
            "event_audit_report",
            "time_advance_event_cache_pack",
        ),
        system_definition=system_definition,
        step_trace=step_trace,
    )
    result_archive = _hala_ode_result_archive_from_mapping(
        _hala_ode_required_mapping(
            dynamics_pack_payload,
            "result_archive",
            "dynamics_result_object_pack",
        ),
        system_definition=system_definition,
        initial_values=initial_values,
        step_trace=step_trace,
    )
    dynamics_pack = hala_ode_dynamics_result_object_pack(system_definition, result_archive)
    time_pack = hala_ode_time_advance_event_cache_pack(
        initial_values,
        step_trace,
        event_audit_report,
        integration_targets=_hala_ode_sequence_items(
            time_pack_payload,
            "integration_targets",
            "time_advance_event_cache_pack",
        ),
    )
    bundle = hala_ode_validate_runtime_workspace_bundle(
        OdeRuntimeWorkspaceBundle(
            dynamics_result_object_pack=dynamics_pack,
            time_advance_event_cache_pack=time_pack,
        )
    )
    if bundle.to_dict() != dict(payload):
        raise ValueError(
            "archived ODE runtime workspace bundle payload does not round-trip "
            "through the frozen object constructors"
        )
    return bundle


def hala_ode_load_archived_runtime_workspace_bundle(root: Union[str, Path]) -> Any:
    payload = _hala_ode_archived_runtime_bundle_mapping(root)
    return _hala_ode_runtime_workspace_bundle_from_mapping(payload)


def hala_ode_load_archived_formal_result(root: Union[str, Path]) -> Any:
    root_path = Path(root)
    validation_report = _hala_ode_require_valid_archived_workspace_package(root_path)
    return OdeArchivedFormalResult(
        archive_root=root_path,
        workspace_bundle=hala_ode_load_archived_runtime_workspace_bundle(root_path),
        validation_report=validation_report,
    )


ODE_FOUNDATION_PACKET = hala_ode_asset("foundation_packet")
ODE_WORKSPACE_ENTRY = hala_ode_asset("workspace_entry")
ODE_ACCEPTANCE_REPORT = hala_ode_asset("acceptance_report")
ODE_WORKSPACE_BUNDLE = hala_ode_asset("workspace_bundle")
ODE_FOUNDATION_BACKFLOW_CONTRACT = hala_ode_asset("foundation_backflow_contract")
ODE_IVP_TEACHING_SAMPLE = hala_ode_asset("ivp_teaching_sample")
ODE_BVP_SHOOTING_METHOD_REPRODUCTION = hala_ode_asset("bvp_shooting_method_reproduction")
ODE_INDUSTRIAL_OPERATING_CONDITION_REGRESSION_PACK = hala_ode_asset(
    "industrial_operating_condition_regression_pack"
)
ODE_FOUNDATION_FROZEN_CPU_BASELINE = hala_ode_asset("foundation_frozen_cpu_baseline")
ODE_HARDWARE_PROMOTION_EVALUATION = hala_ode_asset("hardware_promotion_evaluation")


__all__ = [
    "OdeArchivedFormalResult",
    "OdeArchiveValidationReport",
    "ODE_FOUNDATION_PACKET",
    "ODE_WORKSPACE_ENTRY",
    "ODE_ACCEPTANCE_REPORT",
    "ODE_WORKSPACE_BUNDLE",
    "ODE_FOUNDATION_BACKFLOW_CONTRACT",
    "ODE_IVP_TEACHING_SAMPLE",
    "ODE_BVP_SHOOTING_METHOD_REPRODUCTION",
    "ODE_INDUSTRIAL_OPERATING_CONDITION_REGRESSION_PACK",
    "ODE_FOUNDATION_FROZEN_CPU_BASELINE",
    "ODE_HARDWARE_PROMOTION_EVALUATION",
    "hala_ode_asset_names",
    "hala_ode_asset",
    "hala_ode_asset_text",
    "hala_ode_asset_path",
    "hala_ode_asset_digest",
    "hala_ode_assets",
    "hala_ode_compare_assets",
    "hala_ode_archive_assets",
    "hala_ode_archive_formal_result",
    "hala_ode_archive_runtime_workspace_bundle",
    "hala_ode_archive_workspace_package",
    "hala_ode_archive_workspace_records",
    "hala_ode_load_archived_formal_result",
    "hala_ode_load_archived_runtime_workspace_bundle",
    "hala_ode_validate_archived_workspace_package",
]
