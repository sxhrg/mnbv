"""Unified data-directory and database registry for Direction 01."""

from __future__ import annotations

import copy
import json
import sqlite3
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Dict, Iterable, Mapping, Optional, Tuple


DATA_DIRECTORY_DATABASE_PACKET = "P1-DATA-DIRECTORY-DATABASE-001"
DATA_DIRECTORY_DATABASE_STAGE = "first_usable_capability"
DATA_DIRECTORY_DATABASE_VERSION_TAG = "hala.data.directory.database.v1"
DATA_DIRECTORY_DATABASE_PLAN_REFERENCE = "HaLa-PLAN-01"

_PROJECT_ROOT = Path(__file__).resolve().parents[3]
_DEFAULT_REGISTRY_ROOT = Path("workspace") / "data_directory_database"
_DEFAULT_DATABASE_NAME = "hala_catalog.sqlite3"
_CATALOG_TABLES = (
    "catalog_records",
    "route_aliases",
    "catalog_audit",
)
_FORMAL_OBJECTS = _CATALOG_TABLES
_INTEGRATION_TARGETS = (
    "desktop_shell.workspace",
    "project_space",
    "task_scheduler",
    "diagnostic_center",
)
_WHOLE_MACHINE_ROUTES = {
    "registry_root": "hala://data/catalog",
    "catalog_records": "hala://data/catalog/records",
    "route_aliases": "hala://data/catalog/routes",
    "catalog_audit": "hala://diagnostics/catalog/audit",
}
_REGISTRY_ASSET_PATHS = (
    str((_DEFAULT_REGISTRY_ROOT / _DEFAULT_DATABASE_NAME).as_posix()),
    str((_DEFAULT_REGISTRY_ROOT / "catalog_export.json").as_posix()),
)
_ROUTE_MARKERS = (
    "hala://",
    "database",
    "data_catalog",
    "project_space",
    "reporting.database",
    "routing.database",
)


@dataclass(frozen=True)
class DataCatalogRecord:
    foundation_id: str
    asset_path: str
    asset_kind: str
    route_hint: str
    exists_on_disk: bool
    tags: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return {
            "foundation_id": self.foundation_id,
            "asset_path": self.asset_path,
            "asset_kind": self.asset_kind,
            "route_hint": self.route_hint,
            "exists_on_disk": self.exists_on_disk,
            "tags": list(self.tags),
        }


@dataclass(frozen=True)
class DataDirectoryDatabaseSummary:
    registered_foundation_count: int
    registered_asset_count: int
    registered_route_count: int
    database_path: str

    def to_dict(self) -> Dict[str, Any]:
        return {
            "registered_foundation_count": self.registered_foundation_count,
            "registered_asset_count": self.registered_asset_count,
            "registered_route_count": self.registered_route_count,
            "database_path": self.database_path,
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
            "master_application_integration",
            "native_backends",
            "diagnostics",
        }
        and _is_foundation_entry(value)
    }


def _asset_kind(asset_path: str) -> str:
    lowered = asset_path.lower()
    filename = Path(asset_path).name.lower()
    if "workspace_entry" in lowered:
        return "workspace_entry"
    if "acceptance_report" in lowered or "acceptance" in filename:
        return "acceptance_report"
    if "diagnostic" in lowered:
        return "diagnostic_asset"
    if "report_archive" in lowered or "report" in filename:
        return "report_archive"
    if "template" in lowered:
        return "template_asset"
    if "distribution" in lowered or "offline" in lowered:
        return "distribution_manifest"
    if "result_object_pack" in lowered:
        return "result_object_pack"
    if "project_engineering_package" in lowered or "project_package" in lowered:
        return "project_engineering_package"
    if "public_sample" in lowered or "regression_sample" in lowered:
        return "sample_asset"
    if "foundation_packet" in lowered or filename == "foundation_packet.json":
        return "foundation_packet"
    return "asset"


def _extract_route_hints(entry: Mapping[str, Any]) -> Tuple[str, ...]:
    route_hints = []
    for field_name in (
        "whole_machine_routes",
        "integration_targets",
        "route_contracts",
        "workspace_entry",
        "asset_paths",
    ):
        for token in _iter_strings(entry.get(field_name)):
            lowered = token.lower()
            if any(marker in lowered for marker in _ROUTE_MARKERS):
                if token not in route_hints:
                    route_hints.append(token)
    return tuple(route_hints)


def _extract_asset_paths(entry: Mapping[str, Any]) -> Tuple[str, ...]:
    asset_paths = []
    for token in _iter_strings(entry.get("asset_paths", ())):
        normalized = str(token)
        if normalized and normalized not in asset_paths:
            asset_paths.append(normalized)
    return tuple(asset_paths)


def _record_tags(
    foundation_id: str,
    asset_path: str,
    route_hint: str,
    asset_kind: str,
) -> Tuple[str, ...]:
    tags = {
        foundation_id,
        asset_kind,
        Path(asset_path).stem,
    }
    if route_hint:
        tags.add(route_hint)
    for part in asset_path.replace("\\", "/").split("/"):
        if part:
            tags.add(part)
    return tuple(sorted(tag for tag in tags if tag))


def collect_data_catalog_records(snapshot: Mapping[str, Any]) -> Tuple[DataCatalogRecord, ...]:
    records = []
    for foundation_id, entry in _foundation_entries(snapshot).items():
        asset_paths = _extract_asset_paths(entry)
        route_hints = _extract_route_hints(entry)
        fallback_route = route_hints[0] if route_hints else ""
        for asset_path in asset_paths:
            lowered = asset_path.lower()
            preferred_route = next(
                (
                    route
                    for route in route_hints
                    if any(marker in lowered for marker in route.lower().split("/"))
                ),
                fallback_route,
            )
            asset_kind = _asset_kind(asset_path)
            records.append(
                DataCatalogRecord(
                    foundation_id=foundation_id,
                    asset_path=asset_path,
                    asset_kind=asset_kind,
                    route_hint=preferred_route,
                    exists_on_disk=(_PROJECT_ROOT / asset_path).exists(),
                    tags=_record_tags(
                        foundation_id,
                        asset_path,
                        preferred_route,
                        asset_kind,
                    ),
                )
            )
    return tuple(records)


def collect_route_aliases(snapshot: Mapping[str, Any]) -> Dict[str, Tuple[str, ...]]:
    return {
        foundation_id: _extract_route_hints(entry)
        for foundation_id, entry in _foundation_entries(snapshot).items()
    }


def build_data_directory_database_manifest(snapshot: Mapping[str, Any]) -> Dict[str, Any]:
    records = collect_data_catalog_records(snapshot)
    route_aliases = collect_route_aliases(snapshot)
    per_foundation_counts: Dict[str, int] = {}
    for record in records:
        per_foundation_counts[record.foundation_id] = (
            per_foundation_counts.get(record.foundation_id, 0) + 1
        )
    top_foundations = sorted(
        per_foundation_counts.items(),
        key=lambda item: (-item[1], item[0]),
    )[:8]
    sample_routes = {
        foundation_id: list(routes[:4])
        for foundation_id, routes in sorted(route_aliases.items())[:6]
        if routes
    }
    return {
        "packet": DATA_DIRECTORY_DATABASE_PACKET,
        "stage": DATA_DIRECTORY_DATABASE_STAGE,
        "version_tag": DATA_DIRECTORY_DATABASE_VERSION_TAG,
        "plan_reference": DATA_DIRECTORY_DATABASE_PLAN_REFERENCE,
        "formal_objects": list(_FORMAL_OBJECTS),
        "integration_targets": list(_INTEGRATION_TARGETS),
        "whole_machine_routes": dict(_WHOLE_MACHINE_ROUTES),
        "default_registry_root": str(_DEFAULT_REGISTRY_ROOT).replace("\\", "/"),
        "default_database_path": str(
            _DEFAULT_REGISTRY_ROOT / _DEFAULT_DATABASE_NAME
        ).replace("\\", "/"),
        "asset_paths": list(_REGISTRY_ASSET_PATHS),
        "registry_tables": list(_CATALOG_TABLES),
        "registered_foundation_count": len(per_foundation_counts),
        "registered_asset_count": len(records),
        "registered_route_count": sum(len(routes) for routes in route_aliases.values()),
        "acceptance_report": {
            "passed": bool(records) and bool(route_aliases),
            "registered_foundation_count": len(per_foundation_counts),
            "registered_asset_count": len(records),
            "registered_route_count": sum(len(routes) for routes in route_aliases.values()),
        },
        "top_foundation_asset_counts": [
            {"foundation_id": foundation_id, "asset_count": count}
            for foundation_id, count in top_foundations
        ],
        "sample_route_aliases": sample_routes,
        "source_docs": {
            "python_surface": [
                "src/hala/core/data_directory_database.py",
                "src/hala/core/master_application_integration.py",
                "src/hala/core/__init__.py",
            ],
            "validation_surface": [
                "tests/test_data_directory_database.py",
                "tests/test_master_application_integration.py",
            ],
        },
    }


class DataDirectoryDatabaseRegistry:
    """SQLite-backed registry for whole-machine data assets and routes."""

    def __init__(self, root: str | Path) -> None:
        self.root = Path(root)
        self.registry_root = self.root / _DEFAULT_REGISTRY_ROOT
        self.database_path = self.registry_root / _DEFAULT_DATABASE_NAME

    def initialize(self) -> Path:
        self.registry_root.mkdir(parents=True, exist_ok=True)
        with sqlite3.connect(self.database_path) as connection:
            connection.executescript(
                """
                CREATE TABLE IF NOT EXISTS catalog_records (
                    foundation_id TEXT NOT NULL,
                    asset_path TEXT NOT NULL,
                    asset_kind TEXT NOT NULL,
                    route_hint TEXT NOT NULL,
                    exists_on_disk INTEGER NOT NULL,
                    tags_json TEXT NOT NULL,
                    PRIMARY KEY (foundation_id, asset_path)
                );
                CREATE TABLE IF NOT EXISTS route_aliases (
                    foundation_id TEXT NOT NULL,
                    route_hint TEXT NOT NULL,
                    PRIMARY KEY (foundation_id, route_hint)
                );
                CREATE TABLE IF NOT EXISTS catalog_audit (
                    audit_id INTEGER PRIMARY KEY CHECK (audit_id = 1),
                    registered_foundation_count INTEGER NOT NULL,
                    registered_asset_count INTEGER NOT NULL,
                    registered_route_count INTEGER NOT NULL
                );
                """
            )
        return self.database_path

    def rebuild_from_snapshot(
        self,
        snapshot: Optional[Mapping[str, Any]] = None,
    ) -> DataDirectoryDatabaseSummary:
        if snapshot is None:
            from hala.core.foundation import foundation_manifest

            snapshot = foundation_manifest()
        records = collect_data_catalog_records(snapshot)
        route_aliases = collect_route_aliases(snapshot)
        self.initialize()
        with sqlite3.connect(self.database_path) as connection:
            connection.execute("DELETE FROM catalog_records")
            connection.execute("DELETE FROM route_aliases")
            connection.execute("DELETE FROM catalog_audit")
            connection.executemany(
                """
                INSERT INTO catalog_records (
                    foundation_id,
                    asset_path,
                    asset_kind,
                    route_hint,
                    exists_on_disk,
                    tags_json
                ) VALUES (?, ?, ?, ?, ?, ?)
                """,
                [
                    (
                        record.foundation_id,
                        record.asset_path,
                        record.asset_kind,
                        record.route_hint,
                        1 if record.exists_on_disk else 0,
                        json.dumps(record.tags, ensure_ascii=True),
                    )
                    for record in records
                ],
            )
            connection.executemany(
                "INSERT INTO route_aliases (foundation_id, route_hint) VALUES (?, ?)",
                [
                    (foundation_id, route_hint)
                    for foundation_id, hints in route_aliases.items()
                    for route_hint in hints
                ],
            )
            connection.execute(
                """
                INSERT INTO catalog_audit (
                    audit_id,
                    registered_foundation_count,
                    registered_asset_count,
                    registered_route_count
                ) VALUES (1, ?, ?, ?)
                """,
                (
                    len({record.foundation_id for record in records}),
                    len(records),
                    sum(len(hints) for hints in route_aliases.values()),
                ),
            )
        return self.catalog_summary()

    def list_records(
        self,
        *,
        foundation_id: Optional[str] = None,
        route_prefix: Optional[str] = None,
        text: Optional[str] = None,
        asset_kind: Optional[str] = None,
        limit: int = 128,
    ) -> Tuple[DataCatalogRecord, ...]:
        self.initialize()
        clauses = []
        parameters: list[Any] = []
        if foundation_id:
            clauses.append("foundation_id = ?")
            parameters.append(str(foundation_id))
        if route_prefix:
            clauses.append("route_hint LIKE ?")
            parameters.append(f"{route_prefix}%")
        if text:
            clauses.append(
                "(foundation_id LIKE ? OR asset_path LIKE ? OR tags_json LIKE ? OR route_hint LIKE ?)"
            )
            pattern = f"%{text}%"
            parameters.extend((pattern, pattern, pattern, pattern))
        if asset_kind:
            clauses.append("asset_kind = ?")
            parameters.append(str(asset_kind))
        query = """
            SELECT foundation_id, asset_path, asset_kind, route_hint, exists_on_disk, tags_json
            FROM catalog_records
        """
        if clauses:
            query += " WHERE " + " AND ".join(clauses)
        query += " ORDER BY foundation_id, asset_path LIMIT ?"
        parameters.append(int(limit))
        with sqlite3.connect(self.database_path) as connection:
            rows = connection.execute(query, parameters).fetchall()
        return tuple(
            DataCatalogRecord(
                foundation_id=str(row[0]),
                asset_path=str(row[1]),
                asset_kind=str(row[2]),
                route_hint=str(row[3]),
                exists_on_disk=bool(row[4]),
                tags=tuple(json.loads(row[5])),
            )
            for row in rows
        )

    def route_index(self) -> Dict[str, Tuple[str, ...]]:
        self.initialize()
        with sqlite3.connect(self.database_path) as connection:
            rows = connection.execute(
                """
                SELECT foundation_id, route_hint
                FROM route_aliases
                ORDER BY foundation_id, route_hint
                """
            ).fetchall()
        index: Dict[str, list[str]] = {}
        for foundation_id, route_hint in rows:
            index.setdefault(str(foundation_id), []).append(str(route_hint))
        return {foundation_id: tuple(values) for foundation_id, values in index.items()}

    def foundation_ids(self) -> Tuple[str, ...]:
        self.initialize()
        with sqlite3.connect(self.database_path) as connection:
            rows = connection.execute(
                """
                SELECT DISTINCT foundation_id
                FROM catalog_records
                ORDER BY foundation_id
                """
            ).fetchall()
        return tuple(str(row[0]) for row in rows)

    def catalog_summary(self) -> DataDirectoryDatabaseSummary:
        self.initialize()
        with sqlite3.connect(self.database_path) as connection:
            row = connection.execute(
                """
                SELECT registered_foundation_count, registered_asset_count, registered_route_count
                FROM catalog_audit
                WHERE audit_id = 1
                """
            ).fetchone()
        if row is None:
            return DataDirectoryDatabaseSummary(
                registered_foundation_count=0,
                registered_asset_count=0,
                registered_route_count=0,
                database_path=str(self.database_path),
            )
        return DataDirectoryDatabaseSummary(
            registered_foundation_count=int(row[0]),
            registered_asset_count=int(row[1]),
            registered_route_count=int(row[2]),
            database_path=str(self.database_path),
        )

    def audit_snapshot(self) -> Dict[str, Any]:
        summary = self.catalog_summary()
        return {
            "packet": DATA_DIRECTORY_DATABASE_PACKET,
            "stage": DATA_DIRECTORY_DATABASE_STAGE,
            "version_tag": DATA_DIRECTORY_DATABASE_VERSION_TAG,
            "database_path": str(self.database_path),
            "registry_tables": list(_CATALOG_TABLES),
            "foundation_ids": list(self.foundation_ids()),
            "summary": summary.to_dict(),
        }

    def export_catalog_snapshot(self, destination: Optional[str | Path] = None) -> Path:
        self.initialize()
        export_path = (
            Path(destination)
            if destination is not None
            else self.registry_root / Path(_REGISTRY_ASSET_PATHS[1]).name
        )
        export_path.parent.mkdir(parents=True, exist_ok=True)
        payload = {
            "packet": DATA_DIRECTORY_DATABASE_PACKET,
            "stage": DATA_DIRECTORY_DATABASE_STAGE,
            "version_tag": DATA_DIRECTORY_DATABASE_VERSION_TAG,
            "whole_machine_routes": dict(_WHOLE_MACHINE_ROUTES),
            "summary": self.catalog_summary().to_dict(),
            "foundation_ids": list(self.foundation_ids()),
            "route_index": {
                foundation_id: list(routes)
                for foundation_id, routes in self.route_index().items()
            },
            "records": [record.to_dict() for record in self.list_records(limit=4096)],
        }
        export_path.write_text(
            json.dumps(payload, indent=2, ensure_ascii=False),
            encoding="utf-8",
        )
        return export_path


def data_directory_database_manifest() -> Dict[str, Any]:
    from hala.core.foundation import foundation_manifest

    return copy.deepcopy(build_data_directory_database_manifest(foundation_manifest()))


__all__ = [
    "DATA_DIRECTORY_DATABASE_PACKET",
    "DATA_DIRECTORY_DATABASE_PLAN_REFERENCE",
    "DATA_DIRECTORY_DATABASE_STAGE",
    "DATA_DIRECTORY_DATABASE_VERSION_TAG",
    "DataCatalogRecord",
    "DataDirectoryDatabaseRegistry",
    "DataDirectoryDatabaseSummary",
    "build_data_directory_database_manifest",
    "collect_data_catalog_records",
    "collect_route_aliases",
    "data_directory_database_manifest",
]
