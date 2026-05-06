import json
from pathlib import Path

import hala


def test_project_engineering_space_manifest_is_public_and_quantified():
    from hala.core import project_engineering_space_manifest

    manifest = project_engineering_space_manifest()
    top_level_manifest = hala.project_engineering_space_manifest()

    assert top_level_manifest["packet"] == manifest["packet"]
    assert manifest["packet"] == "P1-PROJECT-ENGINEERING-SPACE-001"
    assert manifest["stage"] == "first_usable_capability"
    assert manifest["version_tag"] == "hala.project.engineering_space.v1"
    assert manifest["plan_reference"] == "HaLa-PLAN-01"
    assert manifest["acceptance_report"]["passed"] is True
    assert manifest["registered_package_count"] >= 4
    assert manifest["registered_workspace_entry_count"] >= 10
    assert manifest["registered_route_count"] >= 10
    assert manifest["registered_foundation_count"] >= 10
    assert manifest["formal_objects"] == [
        "project_package_catalog",
        "workspace_entry_catalog",
        "route_alias_index",
    ]
    assert manifest["whole_machine_routes"]["project_package_catalog"] == "hala://project/catalog/packages"
    assert manifest["asset_paths"][0].endswith("project_space_index.json")
    assert "src/hala/core/project_engineering_space.py" in manifest["source_docs"]["python_surface"]
    assert "tests/test_project_engineering_space.py" in manifest["source_docs"]["validation_surface"]
    assert any(
        path.endswith("csrc/include/hala/shell/workspace_session.h")
        for path in manifest["source_docs"]["native_surface"]
    )
    assert any(
        path.endswith("csrc/shell/route/route_registry.cpp")
        for path in manifest["source_docs"]["native_surface"]
    )
    assert manifest["sample_project_packages"]
    assert manifest["sample_workspace_entries"]


def test_project_engineering_space_registry_rebuilds_and_supports_queries(tmp_path):
    from hala.core import ProjectEngineeringSpaceRegistry, foundation_manifest

    snapshot = foundation_manifest()
    registry = ProjectEngineeringSpaceRegistry(tmp_path)
    summary = registry.rebuild_from_snapshot(snapshot)

    assert Path(summary.index_path).exists()
    assert summary.registered_package_count >= 4
    assert summary.registered_workspace_entry_count >= 10
    assert summary.registered_route_count >= 10
    assert summary.registered_foundation_count >= 10

    package_hits = registry.list_project_packages(text="multiprecision", limit=32)
    assert package_hits
    assert package_hits[0].package_id == "project_package.multiprecision_foundation"
    assert "project_space" in package_hits[0].integration_targets

    workspace_hits = registry.list_workspace_entries(
        route_target="project_space",
        text="notebook",
        limit=64,
    )
    assert workspace_hits
    assert any("workspace_entry" in record.asset_path for record in workspace_hits)

    foundation_ids = registry.foundation_ids()
    assert "numeric_multiprecision" in foundation_ids
    assert "notebook_foundation" in foundation_ids

    route_index = registry.route_index()
    assert "numeric_multiprecision" in route_index
    assert any("hala://project/" in route for route in route_index["numeric_multiprecision"])
    assert "project_space" in route_index["notebook_foundation"]

    exported = registry.export_snapshot()
    assert exported.exists()
    payload = json.loads(exported.read_text(encoding="utf-8"))
    assert payload["summary"]["registered_package_count"] == summary.registered_package_count
    assert payload["project_packages"]
    assert payload["workspace_entries"]
