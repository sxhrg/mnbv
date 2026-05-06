"""Unified project-engineering-space registry for Direction 01."""

from __future__ import annotations

import copy
import json
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Dict, Iterable, Mapping, Optional, Tuple


PROJECT_ENGINEERING_SPACE_PACKET = "P1-PROJECT-ENGINEERING-SPACE-001"
PROJECT_ENGINEERING_SPACE_STAGE = "first_usable_capability"
PROJECT_ENGINEERING_SPACE_VERSION_TAG = "hala.project.engineering_space.v1"
PROJECT_ENGINEERING_SPACE_PLAN_REFERENCE = "HaLa-PLAN-01"

_PROJECT_ROOT = Path(__file__).resolve().parents[3]
_DEFAULT_INDEX_ROOT = Path("workspace") / "project_engineering_space"
_DEFAULT_INDEX_NAME = "project_space_index.json"
_DEFAULT_ROUTE_INDEX_NAME = "project_space_routes.json"
_FORMAL_OBJECTS = (
    "project_package_catalog",
    "workspace_entry_catalog",
    "route_alias_index",
)
_INTEGRATION_TARGETS = (
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space",
)
_WHOLE_MACHINE_ROUTES = {
    "project_package_catalog": "hala://project/catalog/packages",
    "workspace_entry_catalog": "hala://project/catalog/workspace-entries",
    "route_alias_index": "hala://project/catalog/routes",
}
_PROJECT_ROUTE_ALIASES = {
    "project_space": "project_space",
    "project_engineering_space": "project_space",
    "hala://project": "project_space",
    "hala://project/": "project_space",
}


@dataclass(frozen=True)
class ProjectPackageRecord:
    foundation_id: str
    package_id: str
    asset_path: str
    workspace_entry_id: str
    integration_targets: Tuple[str, ...]
    workflow_bindings: Tuple[str, ...]
    formal_objects: Tuple[str, ...]
    route_hints: Tuple[str, ...]
    exists_on_disk: bool
    tags: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return {
            "foundation_id": self.foundation_id,
            "package_id": self.package_id,
            "asset_path": self.asset_path,
            "workspace_entry_id": self.workspace_entry_id,
            "integration_targets": list(self.integration_targets),
            "workflow_bindings": list(self.workflow_bindings),
            "formal_objects": list(self.formal_objects),
            "route_hints": list(self.route_hints),
            "exists_on_disk": self.exists_on_disk,
            "tags": list(self.tags),
        }


@dataclass(frozen=True)
class ProjectWorkspaceEntryRecord:
    foundation_id: str
    workspace_entry_id: str
    asset_path: str
    integration_targets: Tuple[str, ...]
    route_hints: Tuple[str, ...]
    exists_on_disk: bool
    tags: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return {
            "foundation_id": self.foundation_id,
            "workspace_entry_id": self.workspace_entry_id,
            "asset_path": self.asset_path,
            "integration_targets": list(self.integration_targets),
            "route_hints": list(self.route_hints),
            "exists_on_disk": self.exists_on_disk,
            "tags": list(self.tags),
        }


@dataclass(frozen=True)
class ProjectEngineeringSpaceSummary:
    registered_package_count: int
    registered_workspace_entry_count: int
    registered_route_count: int
    registered_foundation_count: int
    index_path: str

    def to_dict(self) -> Dict[str, Any]:
        return {
            "registered_package_count": self.registered_package_count,
            "registered_workspace_entry_count": self.registered_workspace_entry_count,
            "registered_route_count": self.registered_route_count,
            "registered_foundation_count": self.registered_foundation_count,
            "index_path": self.index_path,
        }


def _iter_strings(value: Any) -> Iterable[str]:
    if value is None:
        return
    if isinstance(value, str):
        yield value
        return
    if isinstance(value, Mapping):
        for key, item in value.items():
            yield str(key)
            yield from _iter_strings(item)
        return
    if isinstance(value, (list, tuple, set)):
        for item in value:
            yield from _iter_strings(item)


def _is_foundation_entry(value: Any) -> bool:
    return (
        isinstance(value, Mapping)
        and "source_docs" in value
        and any(name in value for name in ("packet", "packet_id", "workspace_entry_id"))
    )


def _foundation_entries(snapshot: Mapping[str, Any]) -> Dict[str, Mapping[str, Any]]:
    return {
        str(key): value
        for key, value in snapshot.items()
        if key
        not in {
            "data_directory_database",
            "diagnostics",
            "master_application_integration",
            "native_backends",
            "project_engineering_space",
            "publish_offline_delivery",
        }
        and _is_foundation_entry(value)
    }


def _normalize_target(target: str) -> str:
    lowered = str(target).strip().lower()
    if lowered in _PROJECT_ROUTE_ALIASES:
        return _PROJECT_ROUTE_ALIASES[lowered]
    return str(target)


def _project_targets(entry: Mapping[str, Any]) -> Tuple[str, ...]:
    targets = []
    for token in _iter_strings(entry.get("integration_targets", ())):
        normalized = _normalize_target(token)
        if normalized == "project_space" and normalized not in targets:
            targets.append(normalized)
    package = entry.get("project_engineering_package")
    if isinstance(package, Mapping):
        for token in _iter_strings(package.get("integration_targets", ())):
            normalized = _normalize_target(token)
            if normalized == "project_space" and normalized not in targets:
                targets.append(normalized)
    return tuple(targets)


def _project_route_hints(entry: Mapping[str, Any]) -> Tuple[str, ...]:
    hints = []
    for token in _iter_strings(entry.get("whole_machine_routes", ())):
        if "project" in str(token).lower() and str(token) not in hints:
            hints.append(str(token))
    package = entry.get("project_engineering_package")
    if isinstance(package, Mapping):
        for field_name in ("scheduler_route", "data_catalog_route"):
            value = package.get(field_name)
            if value and str(value) not in hints:
                hints.append(str(value))
    if not hints and _project_targets(entry):
        hints.append(_WHOLE_MACHINE_ROUTES["project_package_catalog"])
    return tuple(hints)


def _record_tags(*values: str) -> Tuple[str, ...]:
    tags = []
    for value in values:
        normalized = str(value)
        if not normalized:
            continue
        if normalized not in tags:
            tags.append(normalized)
        for fragment in normalized.replace("\\", "/").split("/"):
            if fragment and fragment not in tags:
                tags.append(fragment)
    return tuple(sorted(tags))


def collect_project_package_records(snapshot: Mapping[str, Any]) -> Tuple[ProjectPackageRecord, ...]:
    records = []
    for foundation_id, entry in _foundation_entries(snapshot).items():
        package = entry.get("project_engineering_package")
        asset_paths = [str(item) for item in _iter_strings(entry.get("asset_paths", ()))]
        package_asset_path = next(
            (
                item
                for item in asset_paths
                if "project_engineering_package" in item.lower() or "project_package" in item.lower()
            ),
            "",
        )
        if not isinstance(package, Mapping) and not package_asset_path:
            continue
        package_id = (
            str(package.get("package_id", Path(package_asset_path).stem))
            if isinstance(package, Mapping)
            else Path(package_asset_path).stem
        )
        workflow_bindings = (
            tuple(str(item) for item in _iter_strings(package.get("workflow_bindings", ())))
            if isinstance(package, Mapping)
            else ()
        )
        formal_objects = (
            tuple(str(item) for item in _iter_strings(package.get("formal_objects", ())))
            if isinstance(package, Mapping)
            else ()
        )
        integration_targets = _project_targets(entry)
        route_hints = _project_route_hints(entry)
        workspace_entry_id = str(entry.get("workspace_entry_id", ""))
        records.append(
            ProjectPackageRecord(
                foundation_id=foundation_id,
                package_id=package_id,
                asset_path=package_asset_path,
                workspace_entry_id=workspace_entry_id,
                integration_targets=integration_targets,
                workflow_bindings=workflow_bindings,
                formal_objects=formal_objects,
                route_hints=route_hints,
                exists_on_disk=bool(package_asset_path) and (_PROJECT_ROOT / package_asset_path).exists(),
                tags=_record_tags(
                    foundation_id,
                    package_id,
                    package_asset_path,
                    workspace_entry_id,
                    *integration_targets,
                    *workflow_bindings,
                    *formal_objects,
                ),
            )
        )
    return tuple(sorted(records, key=lambda item: (item.foundation_id, item.package_id)))


def collect_project_workspace_entry_records(
    snapshot: Mapping[str, Any]
) -> Tuple[ProjectWorkspaceEntryRecord, ...]:
    records = []
    for foundation_id, entry in _foundation_entries(snapshot).items():
        integration_targets = _project_targets(entry)
        if not integration_targets:
            continue
        workspace_entry_id = str(entry.get("workspace_entry_id", ""))
        asset_paths = [
            str(item)
            for item in _iter_strings(entry.get("asset_paths", ()))
            if "workspace_entry" in str(item).lower()
        ]
        route_hints = _project_route_hints(entry)
        for asset_path in asset_paths:
            records.append(
                ProjectWorkspaceEntryRecord(
                    foundation_id=foundation_id,
                    workspace_entry_id=workspace_entry_id,
                    asset_path=asset_path,
                    integration_targets=integration_targets,
                    route_hints=route_hints,
                    exists_on_disk=(_PROJECT_ROOT / asset_path).exists(),
                    tags=_record_tags(
                        foundation_id,
                        workspace_entry_id,
                        asset_path,
                        *integration_targets,
                    ),
                )
            )
    return tuple(sorted(records, key=lambda item: (item.foundation_id, item.asset_path)))


def collect_project_space_route_index(snapshot: Mapping[str, Any]) -> Dict[str, Tuple[str, ...]]:
    route_index: Dict[str, list[str]] = {}
    for foundation_id, entry in _foundation_entries(snapshot).items():
        routes = []
        for route_hint in _project_route_hints(entry):
            if route_hint not in routes:
                routes.append(route_hint)
        for target in _project_targets(entry):
            if target not in routes:
                routes.append(target)
        if routes:
            route_index[foundation_id] = routes
    return {foundation_id: tuple(values) for foundation_id, values in sorted(route_index.items())}


def build_project_engineering_space_manifest(snapshot: Mapping[str, Any]) -> Dict[str, Any]:
    package_records = collect_project_package_records(snapshot)
    workspace_records = collect_project_workspace_entry_records(snapshot)
    route_index = collect_project_space_route_index(snapshot)
    registered_foundations = sorted(
        {
            *(record.foundation_id for record in package_records),
            *(record.foundation_id for record in workspace_records),
        }
    )
    return {
        "packet": PROJECT_ENGINEERING_SPACE_PACKET,
        "stage": PROJECT_ENGINEERING_SPACE_STAGE,
        "version_tag": PROJECT_ENGINEERING_SPACE_VERSION_TAG,
        "plan_reference": PROJECT_ENGINEERING_SPACE_PLAN_REFERENCE,
        "formal_objects": list(_FORMAL_OBJECTS),
        "integration_targets": list(_INTEGRATION_TARGETS),
        "whole_machine_routes": dict(_WHOLE_MACHINE_ROUTES),
        "asset_paths": [
            str((_DEFAULT_INDEX_ROOT / _DEFAULT_INDEX_NAME).as_posix()),
            str((_DEFAULT_INDEX_ROOT / _DEFAULT_ROUTE_INDEX_NAME).as_posix()),
        ],
        "registered_package_count": len(package_records),
        "registered_workspace_entry_count": len(workspace_records),
        "registered_route_count": sum(len(routes) for routes in route_index.values()),
        "registered_foundation_count": len(registered_foundations),
        "acceptance_report": {
            "passed": bool(package_records) and bool(workspace_records) and bool(route_index),
            "registered_package_count": len(package_records),
            "registered_workspace_entry_count": len(workspace_records),
            "registered_route_count": sum(len(routes) for routes in route_index.values()),
            "registered_foundation_count": len(registered_foundations),
        },
        "sample_project_packages": [record.to_dict() for record in package_records[:4]],
        "sample_workspace_entries": [record.to_dict() for record in workspace_records[:6]],
        "source_docs": {
            "python_surface": [
                "src/hala/core/project_engineering_space.py",
                "src/hala/core/master_application_integration.py",
                "src/hala/core/foundation.py",
                "src/hala/core/__init__.py",
                "src/hala/__init__.py",
            ],
            "native_surface": [
                "csrc/include/hala/shell/workspace_session.h",
                "csrc/include/hala/shell/route_registry.h",
                "csrc/include/hala/shell/recent_projects.h",
                "csrc/shell/workspace/workspace_session.cpp",
                "csrc/shell/route/route_registry.cpp",
                "csrc/shell/recent/recent_projects.cpp",
            ],
            "validation_surface": [
                "tests/test_project_engineering_space.py",
                "tests/test_master_application_integration.py",
                "tests/test_data_directory_database.py",
                "csrc/tests/test_shell_route_registry.cpp",
                "csrc/tests/test_shell_workspace.cpp",
            ],
        },
    }


class ProjectEngineeringSpaceRegistry:
    """Persistent index for project packages and project-space workspace entries."""

    def __init__(self, root: str | Path) -> None:
        self.root = Path(root)
        self.index_root = self.root / _DEFAULT_INDEX_ROOT
        self.index_path = self.index_root / _DEFAULT_INDEX_NAME
        self.route_index_path = self.index_root / _DEFAULT_ROUTE_INDEX_NAME

    def initialize(self) -> Path:
        self.index_root.mkdir(parents=True, exist_ok=True)
        if not self.index_path.exists():
            self.index_path.write_text(
                json.dumps(
                    {
                        "packet": PROJECT_ENGINEERING_SPACE_PACKET,
                        "summary": ProjectEngineeringSpaceSummary(
                            registered_package_count=0,
                            registered_workspace_entry_count=0,
                            registered_route_count=0,
                            registered_foundation_count=0,
                            index_path=str(self.index_path),
                        ).to_dict(),
                        "project_packages": [],
                        "workspace_entries": [],
                    },
                    indent=2,
                    ensure_ascii=False,
                ),
                encoding="utf-8",
            )
        if not self.route_index_path.exists():
            self.route_index_path.write_text("{}", encoding="utf-8")
        return self.index_path

    def rebuild_from_snapshot(
        self,
        snapshot: Optional[Mapping[str, Any]] = None,
    ) -> ProjectEngineeringSpaceSummary:
        if snapshot is None:
            from hala.core.foundation import foundation_manifest

            snapshot = foundation_manifest()
        packages = collect_project_package_records(snapshot)
        workspace_entries = collect_project_workspace_entry_records(snapshot)
        route_index = collect_project_space_route_index(snapshot)
        self.initialize()
        summary = ProjectEngineeringSpaceSummary(
            registered_package_count=len(packages),
            registered_workspace_entry_count=len(workspace_entries),
            registered_route_count=sum(len(routes) for routes in route_index.values()),
            registered_foundation_count=len(
                {
                    *(record.foundation_id for record in packages),
                    *(record.foundation_id for record in workspace_entries),
                }
            ),
            index_path=str(self.index_path),
        )
        self.index_path.write_text(
            json.dumps(
                {
                    "packet": PROJECT_ENGINEERING_SPACE_PACKET,
                    "stage": PROJECT_ENGINEERING_SPACE_STAGE,
                    "version_tag": PROJECT_ENGINEERING_SPACE_VERSION_TAG,
                    "summary": summary.to_dict(),
                    "project_packages": [record.to_dict() for record in packages],
                    "workspace_entries": [record.to_dict() for record in workspace_entries],
                },
                indent=2,
                ensure_ascii=False,
            ),
            encoding="utf-8",
        )
        self.route_index_path.write_text(
            json.dumps(
                {foundation_id: list(routes) for foundation_id, routes in route_index.items()},
                indent=2,
                ensure_ascii=False,
            ),
            encoding="utf-8",
        )
        return summary

    def _load_index(self) -> Dict[str, Any]:
        self.initialize()
        return json.loads(self.index_path.read_text(encoding="utf-8"))

    def _load_route_index(self) -> Dict[str, Tuple[str, ...]]:
        self.initialize()
        payload = json.loads(self.route_index_path.read_text(encoding="utf-8"))
        return {str(foundation_id): tuple(values) for foundation_id, values in payload.items()}

    def list_project_packages(
        self,
        *,
        foundation_id: Optional[str] = None,
        text: Optional[str] = None,
        limit: int = 128,
    ) -> Tuple[ProjectPackageRecord, ...]:
        payload = self._load_index()
        records = []
        for item in payload.get("project_packages", ()):
            if foundation_id and str(item["foundation_id"]) != str(foundation_id):
                continue
            text_blob = json.dumps(item, ensure_ascii=False)
            if text and str(text) not in text_blob:
                continue
            records.append(
                ProjectPackageRecord(
                    foundation_id=str(item["foundation_id"]),
                    package_id=str(item["package_id"]),
                    asset_path=str(item["asset_path"]),
                    workspace_entry_id=str(item["workspace_entry_id"]),
                    integration_targets=tuple(item["integration_targets"]),
                    workflow_bindings=tuple(item["workflow_bindings"]),
                    formal_objects=tuple(item["formal_objects"]),
                    route_hints=tuple(item["route_hints"]),
                    exists_on_disk=bool(item["exists_on_disk"]),
                    tags=tuple(item["tags"]),
                )
            )
            if len(records) >= int(limit):
                break
        return tuple(records)

    def list_workspace_entries(
        self,
        *,
        foundation_id: Optional[str] = None,
        route_target: Optional[str] = None,
        text: Optional[str] = None,
        limit: int = 128,
    ) -> Tuple[ProjectWorkspaceEntryRecord, ...]:
        payload = self._load_index()
        records = []
        for item in payload.get("workspace_entries", ()):
            if foundation_id and str(item["foundation_id"]) != str(foundation_id):
                continue
            if route_target and str(route_target) not in item["integration_targets"]:
                continue
            text_blob = json.dumps(item, ensure_ascii=False)
            if text and str(text) not in text_blob:
                continue
            records.append(
                ProjectWorkspaceEntryRecord(
                    foundation_id=str(item["foundation_id"]),
                    workspace_entry_id=str(item["workspace_entry_id"]),
                    asset_path=str(item["asset_path"]),
                    integration_targets=tuple(item["integration_targets"]),
                    route_hints=tuple(item["route_hints"]),
                    exists_on_disk=bool(item["exists_on_disk"]),
                    tags=tuple(item["tags"]),
                )
            )
            if len(records) >= int(limit):
                break
        return tuple(records)

    def foundation_ids(self) -> Tuple[str, ...]:
        payload = self._load_index()
        foundation_ids = {
            *(str(item["foundation_id"]) for item in payload.get("project_packages", ())),
            *(str(item["foundation_id"]) for item in payload.get("workspace_entries", ())),
        }
        return tuple(sorted(foundation_ids))

    def route_index(self) -> Dict[str, Tuple[str, ...]]:
        return self._load_route_index()

    def summary(self) -> ProjectEngineeringSpaceSummary:
        payload = self._load_index()
        summary = payload.get("summary", {})
        return ProjectEngineeringSpaceSummary(
            registered_package_count=int(summary.get("registered_package_count", 0)),
            registered_workspace_entry_count=int(summary.get("registered_workspace_entry_count", 0)),
            registered_route_count=int(summary.get("registered_route_count", 0)),
            registered_foundation_count=int(summary.get("registered_foundation_count", 0)),
            index_path=str(summary.get("index_path", self.index_path)),
        )

    def export_snapshot(self, destination: Optional[str | Path] = None) -> Path:
        payload = self._load_index()
        export_path = (
            Path(destination)
            if destination is not None
            else self.index_root / "project_space_export.json"
        )
        export_path.parent.mkdir(parents=True, exist_ok=True)
        payload["route_index"] = {
            foundation_id: list(routes) for foundation_id, routes in self.route_index().items()
        }
        export_path.write_text(
            json.dumps(payload, indent=2, ensure_ascii=False),
            encoding="utf-8",
        )
        return export_path


def project_engineering_space_manifest() -> Dict[str, Any]:
    from hala.core.foundation import foundation_manifest

    return copy.deepcopy(foundation_manifest()["project_engineering_space"])


__all__ = [
    "PROJECT_ENGINEERING_SPACE_PACKET",
    "PROJECT_ENGINEERING_SPACE_PLAN_REFERENCE",
    "PROJECT_ENGINEERING_SPACE_STAGE",
    "PROJECT_ENGINEERING_SPACE_VERSION_TAG",
    "ProjectEngineeringSpaceRegistry",
    "ProjectEngineeringSpaceSummary",
    "ProjectPackageRecord",
    "ProjectWorkspaceEntryRecord",
    "build_project_engineering_space_manifest",
    "collect_project_package_records",
    "collect_project_space_route_index",
    "collect_project_workspace_entry_records",
    "project_engineering_space_manifest",
]
