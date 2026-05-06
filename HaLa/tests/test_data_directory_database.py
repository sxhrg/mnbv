import json
from pathlib import Path

import hala


def test_data_directory_database_manifest_is_public_and_quantified():
    from hala.core import data_directory_database_manifest

    manifest = data_directory_database_manifest()
    top_level_manifest = hala.data_directory_database_manifest()

    assert top_level_manifest["packet"] == manifest["packet"]
    assert manifest["packet"] == "P1-DATA-DIRECTORY-DATABASE-001"
    assert manifest["stage"] == "first_usable_capability"
    assert manifest["version_tag"] == "hala.data.directory.database.v1"
    assert manifest["plan_reference"] == "HaLa-PLAN-01"
    assert manifest["registered_foundation_count"] >= 1
    assert manifest["registered_asset_count"] >= 1
    assert manifest["registered_route_count"] >= 1
    assert manifest["acceptance_report"]["passed"] is True
    assert manifest["formal_objects"] == ["catalog_records", "route_aliases", "catalog_audit"]
    assert manifest["asset_paths"][0].endswith("hala_catalog.sqlite3")
    assert "catalog_records" in manifest["registry_tables"]
    assert "route_aliases" in manifest["registry_tables"]
    assert manifest["whole_machine_routes"]["catalog_records"] == "hala://data/catalog/records"
    assert "tests/test_data_directory_database.py" in manifest["source_docs"]["validation_surface"]
    assert manifest["top_foundation_asset_counts"]
    assert manifest["top_foundation_asset_counts"][0]["asset_count"] >= 1
    assert manifest["sample_route_aliases"]


def test_data_directory_database_registry_rebuilds_and_supports_queries(tmp_path):
    from hala.core import (
        DataDirectoryDatabaseRegistry,
        collect_data_catalog_records,
        foundation_manifest,
    )

    snapshot = foundation_manifest()
    registry = DataDirectoryDatabaseRegistry(tmp_path)
    summary = registry.rebuild_from_snapshot(snapshot)

    assert Path(summary.database_path).exists()
    assert summary.registered_foundation_count >= 1
    assert summary.registered_asset_count == len(collect_data_catalog_records(snapshot))
    assert summary.registered_route_count >= 1

    units_records = registry.list_records(foundation_id="numeric_units", limit=64)
    assert units_records
    assert any(record.asset_kind == "distribution_manifest" for record in units_records)
    assert any("numeric_units" in record.tags for record in units_records)

    data_records = registry.list_records(route_prefix="hala://data/", limit=64)
    assert data_records
    assert any(record.route_hint.startswith("hala://data/") for record in data_records)

    workspace_hits = registry.list_records(text="workspace_entry", limit=64)
    assert workspace_hits
    assert any(record.asset_kind == "workspace_entry" for record in workspace_hits)

    foundation_ids = registry.foundation_ids()
    assert "numeric_units" in foundation_ids

    route_index = registry.route_index()
    assert "numeric_units" in route_index
    assert any(route.startswith("hala://scheduler/") for route in route_index["numeric_units"])

    audit = registry.audit_snapshot()
    assert audit["summary"]["registered_asset_count"] == summary.registered_asset_count
    assert "catalog_records" in audit["registry_tables"]

    export_path = registry.export_catalog_snapshot()
    assert export_path.exists()
    payload = json.loads(export_path.read_text(encoding="utf-8"))
    assert payload["summary"]["registered_route_count"] == summary.registered_route_count
    assert payload["records"]
