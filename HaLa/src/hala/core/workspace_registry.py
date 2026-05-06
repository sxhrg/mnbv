"""Read-only workspace-entry discovery for HaLa direction assets."""

from __future__ import annotations

import json
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Dict, Iterable, Mapping, Optional, Tuple


WORKSPACE_ENTRY_REGISTRY_PACKET = "P1-WORKSPACE-ENTRY-REGISTRY-001"
WORKSPACE_ENTRY_REGISTRY_STAGE = "foundation_freeze"
WORKSPACE_ENTRY_REGISTRY_VERSION_TAG = "hala.workspace_entry.registry.v1"
WORKSPACE_ENTRY_REGISTRY_PLAN_REFERENCE = "HaLa-PLAN-01"

_PROJECT_ROOT = Path(__file__).resolve().parents[3]
_RSRC_ROOT = _PROJECT_ROOT / "rsrc"
_TARGET_ALIASES = {
    "desktop_shell.workspace": "desktop_shell.workspace",
    "desktop_shell_workspace": "desktop_shell.workspace",
    "desktop_workspace": "desktop_shell.workspace",
    "unified_desktop_shell_workspace": "desktop_shell.workspace",
    "task_scheduler": "task_scheduler",
    "unified_task_scheduler": "task_scheduler",
    "project_space": "project_space",
    "project_engineering_space": "project_space",
    "unified_project_engineering_space": "project_space",
    "unified_project_space": "project_space",
}
_CANONICAL_TARGETS = (
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space",
)


@dataclass(frozen=True)
class WorkspaceEntryRegistryRecord:
    crate: str
    entry_id: str
    asset_path: str
    foundation_packet: str
    canonical_targets: Tuple[str, ...]
    raw_targets: Tuple[str, ...]
    route_ids: Tuple[str, ...]
    schema_style: str

    def to_dict(self) -> Dict[str, Any]:
        return {
            "crate": self.crate,
            "entry_id": self.entry_id,
            "asset_path": self.asset_path,
            "foundation_packet": self.foundation_packet,
            "canonical_targets": list(self.canonical_targets),
            "raw_targets": list(self.raw_targets),
            "route_ids": list(self.route_ids),
            "schema_style": self.schema_style,
        }


def _iter_json_values(value: Any) -> Iterable[Any]:
    yield value
    if isinstance(value, Mapping):
        for item in value.values():
            yield from _iter_json_values(item)
    elif isinstance(value, (list, tuple)):
        for item in value:
            yield from _iter_json_values(item)


def _iter_json_strings(value: Any) -> Iterable[str]:
    for item in _iter_json_values(value):
        if isinstance(item, str):
            yield item


def _relative(path: Path) -> str:
    return path.relative_to(_PROJECT_ROOT).as_posix()


def _entry_paths(rsrc_root: Path = _RSRC_ROOT) -> Tuple[Path, ...]:
    if not rsrc_root.exists():
        return ()
    candidates = []
    for path in rsrc_root.rglob("*.json"):
        if "target" in path.parts:
            continue
        lowered_name = path.name.lower()
        lowered_path = path.as_posix().lower()
        if (
            "workspace_entry" in lowered_name
            or "workspace-entry" in lowered_path
            or "/workspace_entry/" in lowered_path
        ):
            candidates.append(path)
    return tuple(sorted(candidates))


def _crate_name(path: Path, rsrc_root: Path = _RSRC_ROOT) -> str:
    try:
        return path.relative_to(rsrc_root).parts[0]
    except ValueError:
        return path.parts[-2]


def _find_first_string(payload: Mapping[str, Any], keys: Tuple[str, ...]) -> str:
    for key in keys:
        value = payload.get(key)
        if isinstance(value, str) and value:
            return value
    nested = payload.get("payload")
    if isinstance(nested, Mapping):
        return _find_first_string(nested, keys)
    foundation = payload.get("foundation_packet")
    if isinstance(foundation, Mapping):
        return _find_first_string(foundation, keys)
    return ""


def _schema_style(payload: Mapping[str, Any]) -> str:
    if "payload" in payload:
        return "asset_envelope"
    if "acceptance_evaluation" in payload:
        return "acceptance_first"
    if "route_contracts" in payload or "routes" in payload:
        return "route_first"
    return "entry_first"


def _raw_targets(payload: Mapping[str, Any]) -> Tuple[str, ...]:
    targets = []
    for item in _iter_json_values(payload):
        if isinstance(item, Mapping):
            value = item.get("target")
            if isinstance(value, str):
                targets.append(value)
            integration_targets = item.get("integration_targets")
            if isinstance(integration_targets, (list, tuple)):
                targets.extend(str(target) for target in integration_targets if target)
    return tuple(dict.fromkeys(targets))


def _canonical_targets(raw_targets: Iterable[str]) -> Tuple[str, ...]:
    canonical = []
    for target in raw_targets:
        normalized = _TARGET_ALIASES.get(str(target).strip().lower())
        if normalized and normalized not in canonical:
            canonical.append(normalized)
    return tuple(canonical)


def _route_ids(payload: Mapping[str, Any]) -> Tuple[str, ...]:
    routes = []
    for item in _iter_json_values(payload):
        if isinstance(item, Mapping):
            route_id = item.get("route_id")
            if isinstance(route_id, str) and route_id:
                routes.append(route_id)
    for key in ("route_ids", "routes"):
        value = payload.get(key)
        if isinstance(value, (list, tuple)):
            routes.extend(str(route) for route in value if isinstance(route, str))
    return tuple(dict.fromkeys(routes))


def _foundation_packet(payload: Mapping[str, Any]) -> str:
    value = payload.get("foundation_packet")
    if isinstance(value, str):
        return value
    if isinstance(value, Mapping):
        found = _find_first_string(value, ("packet", "packet_id", "foundation_packet"))
        if found:
            return found
    return _find_first_string(payload, ("packet", "packet_id"))


def collect_workspace_entry_registry_records(
    rsrc_root: Optional[str | Path] = None,
) -> Tuple[WorkspaceEntryRegistryRecord, ...]:
    root = Path(rsrc_root) if rsrc_root is not None else _RSRC_ROOT
    records = []
    for path in _entry_paths(root):
        try:
            payload = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError, UnicodeDecodeError):
            continue
        if not isinstance(payload, Mapping):
            continue
        entry_id = _find_first_string(payload, ("workspace_entry_id", "entry_id", "asset_name"))
        raw_targets = _raw_targets(payload)
        canonical_targets = _canonical_targets(raw_targets)
        if not entry_id and not canonical_targets:
            continue
        records.append(
            WorkspaceEntryRegistryRecord(
                crate=_crate_name(path, root),
                entry_id=entry_id,
                asset_path=_relative(path),
                foundation_packet=_foundation_packet(payload),
                canonical_targets=canonical_targets,
                raw_targets=raw_targets,
                route_ids=_route_ids(payload),
                schema_style=_schema_style(payload),
            )
        )
    return tuple(sorted(records, key=lambda item: (item.crate, item.asset_path)))


def workspace_entry_registry_manifest() -> Dict[str, Any]:
    records = collect_workspace_entry_registry_records()
    target_coverage = {
        target: sum(1 for record in records if target in record.canonical_targets)
        for target in _CANONICAL_TARGETS
    }
    schema_styles: Dict[str, int] = {}
    for record in records:
        schema_styles[record.schema_style] = schema_styles.get(record.schema_style, 0) + 1
    return {
        "packet": WORKSPACE_ENTRY_REGISTRY_PACKET,
        "stage": WORKSPACE_ENTRY_REGISTRY_STAGE,
        "version_tag": WORKSPACE_ENTRY_REGISTRY_VERSION_TAG,
        "plan_reference": WORKSPACE_ENTRY_REGISTRY_PLAN_REFERENCE,
        "canonical_targets": list(_CANONICAL_TARGETS),
        "target_aliases": dict(_TARGET_ALIASES),
        "record_count": len(records),
        "crate_count": len({record.crate for record in records}),
        "target_coverage": target_coverage,
        "schema_styles": schema_styles,
        "records": [record.to_dict() for record in records],
        "source_docs": {
            "python_surface": [
                "src/hala/core/workspace_registry.py",
                "src/hala/core/project_engineering_space.py",
                "src/hala/core/master_application_integration.py",
            ],
            "validation_surface": ["tests/test_workspace_entry_registry.py"],
        },
    }


__all__ = [
    "WORKSPACE_ENTRY_REGISTRY_PACKET",
    "WORKSPACE_ENTRY_REGISTRY_PLAN_REFERENCE",
    "WORKSPACE_ENTRY_REGISTRY_STAGE",
    "WORKSPACE_ENTRY_REGISTRY_VERSION_TAG",
    "WorkspaceEntryRegistryRecord",
    "collect_workspace_entry_registry_records",
    "workspace_entry_registry_manifest",
]
