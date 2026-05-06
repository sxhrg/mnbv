import hala
from hala.core import (
    collect_workspace_entry_registry_records,
    workspace_entry_registry_manifest,
)


def test_workspace_entry_registry_discovers_direction_assets_and_aliases():
    manifest = workspace_entry_registry_manifest()
    top_level_manifest = hala.workspace_entry_registry_manifest()

    assert top_level_manifest["packet"] == manifest["packet"]
    assert manifest["packet"] == "P1-WORKSPACE-ENTRY-REGISTRY-001"
    assert manifest["stage"] == "foundation_freeze"
    assert manifest["plan_reference"] == "HaLa-PLAN-01"
    assert manifest["record_count"] >= 10
    assert manifest["crate_count"] >= 8
    assert manifest["target_coverage"]["desktop_shell.workspace"] >= 3
    assert manifest["target_coverage"]["task_scheduler"] >= 3
    assert manifest["target_coverage"]["project_space"] >= 3

    by_asset = {record["asset_path"]: record for record in manifest["records"]}
    assert "rsrc/hala-linalg/workspace-entry/dense_linalg_workspace_entry.json" in by_asset
    assert "rsrc/hala-control/workspace-entry/classic_control_workspace_entry.json" in by_asset
    assert "rsrc/hala-image/workspace_entry.json" in by_asset

    linalg = by_asset["rsrc/hala-linalg/workspace-entry/dense_linalg_workspace_entry.json"]
    assert "unified_desktop_shell_workspace" in linalg["raw_targets"]
    assert linalg["canonical_targets"] == [
        "desktop_shell.workspace",
        "task_scheduler",
        "project_space",
    ]

    control = by_asset["rsrc/hala-control/workspace-entry/classic_control_workspace_entry.json"]
    assert "desktop_workspace" in control["raw_targets"]
    assert "desktop_shell.workspace" in control["canonical_targets"]
    assert "project_space" in control["canonical_targets"]

    image = by_asset["rsrc/hala-image/workspace_entry.json"]
    assert image["schema_style"] == "asset_envelope"
    assert image["entry_id"]
    assert image["foundation_packet"] == "P1-IMAGE-PIXEL-COLORSPACE-001"


def test_workspace_entry_registry_records_are_typed_and_sorted():
    records = collect_workspace_entry_registry_records()

    assert records
    assert records == tuple(sorted(records, key=lambda item: (item.crate, item.asset_path)))
    assert any(record.crate == "hala-optim" for record in records)
    assert any(record.schema_style == "route_first" for record in records)
    assert all(record.asset_path.startswith("rsrc/") for record in records)
