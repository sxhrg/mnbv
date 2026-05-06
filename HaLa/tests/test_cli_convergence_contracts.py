import json
from pathlib import Path

from hala.cli.main import main as cli_main


def test_cli_workspace_rebuild_lists_routes_and_exports(tmp_path, capsys):
    assert cli_main(["workspace", "rebuild", "--root", str(tmp_path), "--json"]) == 0
    summary_payload = json.loads(capsys.readouterr().out)

    assert summary_payload["registered_package_count"] >= 4
    assert summary_payload["registered_workspace_entry_count"] >= 10
    assert summary_payload["registered_route_count"] >= 10
    assert Path(summary_payload["index_path"]).exists()

    assert (
        cli_main(
            [
                "workspace",
                "list",
                "--root",
                str(tmp_path),
                "--kind",
                "entries",
                "--route-target",
                "project_space",
                "--text",
                "notebook",
                "--json",
            ]
        )
        == 0
    )
    entries_payload = json.loads(capsys.readouterr().out)
    assert entries_payload
    assert any("workspace_entry" in item["asset_path"] for item in entries_payload)

    assert (
        cli_main(
            [
                "workspace",
                "list",
                "--root",
                str(tmp_path),
                "--kind",
                "packages",
                "--text",
                "multiprecision",
                "--json",
            ]
        )
        == 0
    )
    packages_payload = json.loads(capsys.readouterr().out)
    assert packages_payload
    assert packages_payload[0]["package_id"] == "project_package.multiprecision_foundation"

    assert (
        cli_main(
            [
                "workspace",
                "routes",
                "--root",
                str(tmp_path),
                "--foundation",
                "numeric_multiprecision",
                "--json",
            ]
        )
        == 0
    )
    routes_payload = json.loads(capsys.readouterr().out)
    assert "numeric_multiprecision" in routes_payload
    assert any("hala://project/" in route for route in routes_payload["numeric_multiprecision"])

    export_path = tmp_path / "project-space-export.json"
    assert (
        cli_main(
            [
                "workspace",
                "export",
                "--root",
                str(tmp_path),
                "--destination",
                str(export_path),
                "--json",
            ]
        )
        == 0
    )
    export_payload = json.loads(capsys.readouterr().out)
    assert export_payload["export_path"] == str(export_path)
    assert export_path.exists()


def test_cli_workspace_registry_summarizes_direction_entries(capsys):
    assert cli_main(["workspace", "registry", "--summary", "--json"]) == 0
    summary_payload = json.loads(capsys.readouterr().out)

    assert summary_payload["packet"] == "P1-WORKSPACE-ENTRY-REGISTRY-001"
    assert summary_payload["record_count"] >= 10
    assert summary_payload["crate_count"] >= 8
    assert summary_payload["target_coverage"]["desktop_shell.workspace"] >= 3

    assert (
        cli_main(
            [
                "workspace",
                "registry",
                "--target",
                "desktop_shell.workspace",
                "--crate",
                "hala-linalg",
                "--json",
            ]
        )
        == 0
    )
    records_payload = json.loads(capsys.readouterr().out)
    assert records_payload
    assert records_payload[0]["crate"] == "hala-linalg"
    assert "desktop_shell.workspace" in records_payload[0]["canonical_targets"]
