import json
from dataclasses import replace
from pathlib import Path

import numpy as np
import pytest

import hala.fem as fem
import hala.fem.foundation as fem_foundation


def _valid_weak_form_term() -> fem.FemWeakFormTerm:
    return fem.FemWeakFormTerm(
        term_id="diffusion_bilinear",
        operator="grad_dot_grad",
        side=fem.FemWeakSide.LHS,
        coefficient_refs=("conductivity",),
        field_refs=("u", "v"),
        region_tag="domain",
        linearity=fem.FemWeakLinearity.LINEAR,
        diagnostic_tags=("shared_runtime_error_model",),
    )


def _valid_interpretation_metrics() -> dict[str, float]:
    return {
        "formal_object_coverage_ratio": 1.0,
        "workflow_coverage_ratio": 1.0,
        "solver_residual_ratio": 1.0e-12,
        "reference_error_ratio": 1.0e-12,
        "condition_estimate": 10.0,
        "peak_storage_bytes_per_dof": 128.0,
    }


def test_boundary_scope_aliases_resolve_to_frozen_axis_boundaries() -> None:
    mesh = fem.hala_fem_make_rectangular_tri_mesh(4, 4, 1.0, 1.0)

    assert fem_foundation._hala_fem_boundary_nodes_for_scope(mesh, "left") == (
        fem_foundation._hala_fem_boundary_nodes_for_scope(mesh, "x=0")
    )
    assert fem_foundation._hala_fem_boundary_nodes_for_scope(mesh, "right") == (
        fem_foundation._hala_fem_boundary_nodes_for_scope(mesh, "x=1")
    )
    assert fem_foundation._hala_fem_boundary_nodes_for_scope(mesh, "bottom") == (
        fem_foundation._hala_fem_boundary_nodes_for_scope(mesh, "y=0")
    )
    assert fem_foundation._hala_fem_boundary_nodes_for_scope(mesh, "top") == (
        fem_foundation._hala_fem_boundary_nodes_for_scope(mesh, "y=1")
    )
    assert fem_foundation._hala_fem_boundary_nodes_for_scope(mesh, "left_and_right") == (
        fem_foundation._hala_fem_boundary_nodes_for_scope(mesh, "x=0_and_x=1")
    )
    assert fem_foundation._hala_fem_boundary_edges_for_scope(mesh, "bottom_and_top") == (
        fem_foundation._hala_fem_boundary_edges_for_scope(mesh, "y=0_and_y=1")
    )


def test_boundary_scope_aliases_reject_unknown_frozen_tokens() -> None:
    mesh = fem.hala_fem_make_rectangular_tri_mesh(4, 4, 1.0, 1.0)

    with pytest.raises(NotImplementedError, match="unsupported frozen boundary scope"):
        fem_foundation._hala_fem_boundary_nodes_for_scope(mesh, "west")

    with pytest.raises(NotImplementedError, match="unsupported frozen boundary scope"):
        fem_foundation._hala_fem_boundary_edges_for_scope(mesh, "north")


def test_formal_file_asset_helpers_expose_canonical_file_assets() -> None:
    descriptors = fem.hala_fem_formal_file_assets()

    assert [descriptor.asset_id for descriptor in descriptors] == [
        "foundation_manifest",
        "task_sheet",
        "workspace_entry",
        "diagnostic_contract",
        "performance_baseline",
        "public_workflow_guide",
        "reference_workflow_guide",
        "hardware_promotion_plan",
        "external_bridge_exit_plan",
        "first_usable_readiness_report",
    ]

    workspace_descriptor = fem.hala_fem_formal_file_asset_find("variational_workspace_entry.json")
    assert workspace_descriptor is not None
    assert workspace_descriptor.asset_id == "workspace_entry"
    assert (
        fem.hala_fem_formal_file_asset_find(fem.HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET)
        == workspace_descriptor
    )
    assert (
        fem.hala_fem_formal_file_asset_find("workspace_entry/variational_workspace_entry.json")
        == workspace_descriptor
    )
    assert (
        fem.hala_fem_formal_file_asset_find(
            "rsrc/hala-fem/workspace_entry/variational_workspace_entry.json"
        )
        == workspace_descriptor
    )


def test_formal_file_asset_round_trip_and_validation(tmp_path: Path) -> None:
    workspace_payload = fem.hala_fem_formal_file_asset("workspace_entry")

    written_path = fem.hala_fem_formal_file_asset_write(
        "variational_workspace_entry.json",
        root=tmp_path,
    )
    assert written_path == (
        tmp_path / "rsrc" / "hala-fem" / "workspace_entry" / "variational_workspace_entry.json"
    )
    assert fem.hala_fem_formal_file_asset_read("workspace_entry", root=tmp_path) == workspace_payload
    assert (
        fem.hala_fem_formal_file_asset_read(
            fem.HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET,
            root=tmp_path,
        )
        == workspace_payload
    )
    assert fem.hala_fem_formal_file_asset_validate("workspace_entry", root=tmp_path) is True
    assert (
        fem.hala_fem_formal_file_asset_validate(
            fem.HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET,
            root=tmp_path,
        )
        is True
    )

    drifted_workspace = json.loads(workspace_payload)
    drifted_workspace["entry_id"] = "workspace_entry.invalid"
    written_path.write_text(json.dumps(drifted_workspace), encoding="utf-8")
    with pytest.raises(ValueError):
        fem.hala_fem_formal_file_asset_validate("workspace_entry", root=tmp_path)


def test_formal_asset_validation_accepts_workspace_file_aliases(tmp_path: Path) -> None:
    fem.hala_fem_formal_file_asset_write("workspace_entry", root=tmp_path)

    descriptor = fem.hala_fem_formal_asset_descriptor_find("workspace_entry/variational_workspace_entry.json")
    assert descriptor is not None
    assert descriptor.asset_id == "workspace_entry"
    assert fem.hala_fem_formal_asset_descriptor_find("variational_workspace_entry.json") == descriptor
    logical_descriptor = fem.hala_fem_formal_asset_descriptor_find(
        fem.HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET
    )
    assert logical_descriptor is not None
    assert logical_descriptor.asset_id == fem.HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET
    assert logical_descriptor.file_asset == descriptor.file_asset
    assert logical_descriptor.entry_id == descriptor.entry_id
    assert fem.hala_fem_validate_formal_asset(
        "workspace_entry/variational_workspace_entry.json",
        root=tmp_path,
    )
    assert fem.hala_fem_validate_formal_asset("variational_workspace_entry.json", root=tmp_path)
    assert fem.hala_fem_validate_formal_asset(
        fem.HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET,
        root=tmp_path,
    )


def test_formal_asset_catalog_tracks_file_asset_resolver_aliases() -> None:
    catalog = fem.hala_fem_formal_asset_catalog()
    listed_assets = fem.hala_fem_list_formal_assets()

    workspace_payload = catalog["workspace_entry"]
    readiness_payload = catalog["first_usable_readiness_report"]

    assert catalog[fem.HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET] == workspace_payload
    assert catalog["workspace_entry/variational_workspace_entry.json"] == workspace_payload
    assert catalog["variational_workspace_entry.json"] == workspace_payload
    assert catalog[fem.HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET] == readiness_payload
    assert catalog["assets/variational_first_usable_readiness.json"] == readiness_payload
    assert catalog["variational_first_usable_readiness.json"] == readiness_payload

    assert "workspace_entry/variational_workspace_entry.json" in listed_assets
    assert "variational_workspace_entry.json" in listed_assets
    assert "assets/variational_first_usable_readiness.json" in listed_assets
    assert "variational_first_usable_readiness.json" in listed_assets


def test_first_usable_readiness_asset_round_trip_and_validation(tmp_path: Path) -> None:
    readiness_payload = fem.hala_fem_formal_file_asset("first_usable_readiness_report")

    written_path = fem.hala_fem_formal_file_asset_write(
        "variational_first_usable_readiness.json",
        root=tmp_path,
    )
    assert written_path == (
        tmp_path / "rsrc" / "hala-fem" / "assets" / "variational_first_usable_readiness.json"
    )
    assert (
        fem.hala_fem_formal_file_asset_read("first_usable_readiness_report", root=tmp_path)
        == readiness_payload
    )
    assert (
        fem.hala_fem_formal_file_asset_validate("first_usable_readiness_report", root=tmp_path)
        is True
    )

    drifted_report = json.loads(readiness_payload)
    drifted_report["status"] = "blocked"
    written_path.write_text(json.dumps(drifted_report), encoding="utf-8")
    with pytest.raises(ValueError):
        fem.hala_fem_formal_file_asset_validate("first_usable_readiness_report", root=tmp_path)


def test_foundation_asset_document_helpers_accept_formal_asset_aliases(
    tmp_path: Path,
) -> None:
    documents = fem.hala_fem_foundation_asset_documents()
    manifest_document = fem.hala_fem_foundation_asset_document("foundation_manifest")
    workspace_document = fem.hala_fem_foundation_asset_document(
        fem.HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET
    )
    readiness_document = fem.hala_fem_foundation_asset_document(
        fem.HALA_FEM_FIRST_USABLE_READINESS_ASSET
    )

    assert tuple(documents) == fem.hala_fem_asset_paths()
    assert manifest_document == documents[fem.HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET]
    assert workspace_document == documents[fem.HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET]
    assert readiness_document == documents[fem.HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET]
    assert fem.hala_fem_foundation_asset_document("workspace_entry") == workspace_document
    assert (
        fem.hala_fem_foundation_asset_document("variational_workspace_entry.json")
        == workspace_document
    )
    assert fem.hala_fem_foundation_asset_document("missing_asset") is None

    fem.hala_fem_formal_file_asset_write("foundation_manifest", root=tmp_path)
    fem.hala_fem_formal_file_asset_write("workspace_entry", root=tmp_path)
    fem.hala_fem_formal_file_asset_write("first_usable_readiness_report", root=tmp_path)

    assert (
        json.loads(fem.hala_fem_foundation_asset_document_read("foundation_manifest", root=tmp_path))
        == manifest_document
    )
    assert (
        json.loads(
            fem.hala_fem_foundation_asset_document_read(
                fem.HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET,
                root=tmp_path,
            )
        )
        == workspace_document
    )
    assert (
        json.loads(
            fem.hala_fem_foundation_asset_document_read(
                fem.HALA_FEM_FIRST_USABLE_READINESS_ASSET,
                root=tmp_path,
            )
        )
        == readiness_document
    )

    with pytest.raises(KeyError, match="unknown FEM foundation asset document"):
        fem.hala_fem_foundation_asset_document_read("missing_asset", root=tmp_path)


def test_foundation_asset_status_reports_missing_and_drifted_assets(tmp_path: Path) -> None:
    assert fem.hala_fem_foundation_asset_status("missing_asset", root=tmp_path) is None

    missing_status = fem.hala_fem_foundation_asset_status("workspace_entry", root=tmp_path)
    assert missing_status is not None
    assert missing_status.asset_path == fem.HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET
    assert missing_status.exists is False
    assert missing_status.in_sync is False

    written_path = fem.hala_fem_formal_file_asset_write("workspace_entry", root=tmp_path)
    synced_status = fem.hala_fem_foundation_asset_status("workspace_entry", root=tmp_path)
    assert synced_status is not None
    assert synced_status.asset_path == fem.HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET
    assert Path(synced_status.resolved_path) == written_path
    assert synced_status.exists is True
    assert synced_status.in_sync is True

    drifted_workspace = json.loads(written_path.read_text(encoding="utf-8"))
    drifted_workspace["entry_id"] = "workspace_entry.invalid"
    written_path.write_text(json.dumps(drifted_workspace), encoding="utf-8")

    drifted_status = fem.hala_fem_foundation_asset_status(
        "variational_workspace_entry.json",
        root=tmp_path,
    )
    assert drifted_status is not None
    assert drifted_status.exists is True
    assert drifted_status.in_sync is False


def test_foundation_asset_status_collections_track_shipped_materialized_and_drifted_sets(
    tmp_path: Path,
) -> None:
    descriptors = fem.hala_fem_formal_file_assets()
    shipped_statuses = fem.hala_fem_foundation_asset_statuses()

    assert tuple(status.asset_path for status in shipped_statuses) == tuple(
        descriptor.file_asset for descriptor in descriptors
    )
    assert all(status.exists for status in shipped_statuses)
    assert all(status.in_sync for status in shipped_statuses)
    assert fem.hala_fem_foundation_assets_in_sync() is True

    missing_statuses = fem.hala_fem_foundation_asset_statuses(root=tmp_path)
    assert len(missing_statuses) == len(descriptors)
    assert all(status.exists is False for status in missing_statuses)
    assert all(status.in_sync is False for status in missing_statuses)
    assert fem.hala_fem_foundation_assets_in_sync(root=tmp_path) is False

    fem.hala_fem_write_foundation_assets(root=tmp_path)
    materialized_statuses = fem.hala_fem_foundation_asset_statuses(root=tmp_path)
    assert tuple(status.asset_path for status in materialized_statuses) == tuple(
        descriptor.file_asset for descriptor in descriptors
    )
    assert all(status.exists for status in materialized_statuses)
    assert all(status.in_sync for status in materialized_statuses)
    assert fem.hala_fem_foundation_assets_in_sync(root=tmp_path) is True

    workspace_path = (
        tmp_path / "rsrc" / "hala-fem" / "workspace_entry" / fem.HALA_FEM_WORKSPACE_ENTRY_ASSET
    )
    drifted_workspace = json.loads(workspace_path.read_text(encoding="utf-8"))
    drifted_workspace["entry_id"] = "workspace_entry.invalid"
    workspace_path.write_text(json.dumps(drifted_workspace), encoding="utf-8")

    drifted_statuses = fem.hala_fem_foundation_asset_statuses(root=tmp_path)
    assert any(
        status.asset_path == fem.HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET
        and status.exists is True
        and status.in_sync is False
        for status in drifted_statuses
    )
    assert fem.hala_fem_foundation_assets_in_sync(root=tmp_path) is False


def test_foundation_stage_bundle_freezes_stage_deliverables_and_entrypoints() -> None:
    bundle = fem.hala_fem_foundation_stage_bundle()

    assert bundle.bundle_id == "foundation_stage_bundle.weak_form_variational_framework"
    assert bundle.stage is fem.FemStage.FOUNDATION_FREEZE
    assert len(bundle.stage_deliverables) == 10
    assert {deliverable.category for deliverable in bundle.stage_deliverables} == {
        "function",
        "performance",
        "diagnostics",
        "documentation",
        "workflow_tasks",
        "templates",
        "public_samples",
        "acceptance",
        "bridge_exit",
        "workspace_entry",
    }
    assert len(bundle.task_sheet) == len(bundle.foundation_packet.task_sheet) == 2
    assert len(bundle.regression_samples) == 2
    assert len(bundle.result_object_packs) == 2
    assert len(bundle.assembly_solve_cache_packs) == 2
    assert bundle.workspace_entry.entry_id == "workspace_entry.weak_form_variational_framework"
    assert bundle.first_usable_readiness_report.status == "ready"
    assert {
        descriptor.asset_id for descriptor in bundle.formal_file_assets
    } >= {"workspace_entry", "first_usable_readiness_report"}
    assert any(
        record.code == "HALA_FEM_SHARED_DIAGNOSTIC_TAGS" for record in bundle.diagnostics
    )


def test_foundation_document_find_accepts_category_and_asset_aliases() -> None:
    performance_baseline = fem.hala_fem_foundation_document_find("performance_baseline")

    assert performance_baseline is not None
    assert performance_baseline == fem.hala_fem_foundation_document_find(
        fem.HALA_FEM_PERFORMANCE_BASELINE_ASSET
    )
    assert performance_baseline == fem.hala_fem_foundation_document_find(
        fem.HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET
    )
    assert performance_baseline.document_id == "performance_baseline.weak_form_variational_framework"
    assert fem.hala_fem_foundation_document_find("missing.foundation.document") is None


def test_load_foundation_document_accepts_category_and_asset_aliases(tmp_path: Path) -> None:
    fem.hala_fem_write_foundation_assets(root=tmp_path)
    performance_baseline = fem.hala_fem_performance_baseline()

    assert fem.hala_fem_load_foundation_document("performance_baseline", root=tmp_path) == (
        performance_baseline
    )
    assert fem.hala_fem_load_foundation_document(
        performance_baseline.document_id,
        root=tmp_path,
    ) == performance_baseline
    assert fem.hala_fem_load_foundation_document(
        fem.HALA_FEM_PERFORMANCE_BASELINE_ASSET,
        root=tmp_path,
    ) == performance_baseline
    assert fem.hala_fem_load_foundation_document(
        fem.HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET,
        root=tmp_path,
    ) == performance_baseline

    with pytest.raises(KeyError):
        fem.hala_fem_load_foundation_document("missing.foundation.document", root=tmp_path)


def test_stage_deliverable_asset_descriptor_find_tracks_bundle_and_logical_aliases() -> None:
    function_bundle = fem.hala_fem_stage_deliverable_asset_descriptor_find(
        "foundation_function_contracts"
    )
    workspace_entry = fem.hala_fem_stage_deliverable_asset_descriptor_find(
        "foundation_workspace_entry"
    )

    assert function_bundle is not None
    assert function_bundle.asset_id == "pde_fem_result_object_pack"
    assert function_bundle.storage == "manifest_bundle"
    assert workspace_entry is not None
    assert workspace_entry.asset_id == "workspace_entry"
    assert workspace_entry.logical_asset == fem.HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET
    assert (
        fem.hala_fem_stage_deliverable_asset_descriptor_find("missing.stage.deliverable")
        is None
    )


def test_deliverable_formal_asset_loaders_accept_bundle_jsonl_logical_asset_and_manifest_section(
    tmp_path: Path,
) -> None:
    fem.hala_fem_write_foundation_assets(root=tmp_path)

    function_bundle = fem.hala_fem_load_formal_asset_for_deliverable(
        "foundation_function_contracts",
        root=tmp_path,
    )
    task_sheet = fem.hala_fem_load_formal_asset_for_deliverable(
        "foundation_task_sheet_bundle",
        root=tmp_path,
    )
    workspace_entry = fem.hala_fem_load_formal_asset_for_deliverable(
        "foundation_workspace_entry",
        root=tmp_path,
    )
    public_sample = fem.hala_fem_load_formal_asset_for_deliverable(
        "foundation_public_samples",
        root=tmp_path,
    )

    assert function_bundle["asset_pack"] == fem.hala_fem_formal_asset_pack_find(
        "pde_fem_result_object_pack"
    )
    assert len(function_bundle["result_object_packs"]) == len(fem.hala_fem_result_object_packs())
    assert task_sheet == fem.hala_fem_task_sheet()
    assert workspace_entry == fem.hala_fem_workspace_entry()
    assert public_sample.pack_id == "variational_sample_pack.research_reproduction"
    assert public_sample.sample_id == "fem_variational_research_patch_test"
    assert fem.hala_fem_load_stage_deliverable_asset(
        "foundation_function_contracts",
        root=tmp_path,
    ) == function_bundle
    assert fem.hala_fem_load_stage_deliverable_asset(
        "foundation_task_sheet_bundle",
        root=tmp_path,
    ) == task_sheet
    assert fem.hala_fem_load_stage_deliverable_asset(
        "foundation_workspace_entry",
        root=tmp_path,
    ) == workspace_entry
    assert fem.hala_fem_load_stage_deliverable_asset(
        "foundation_public_samples",
        root=tmp_path,
    ) == public_sample

    with pytest.raises(KeyError):
        fem.hala_fem_load_formal_asset_for_deliverable("missing.stage.deliverable", root=tmp_path)
    with pytest.raises(KeyError):
        fem.hala_fem_load_stage_deliverable_asset("missing.stage.deliverable", root=tmp_path)


def test_load_foundation_stage_bundle_accepts_stage_and_related_asset_aliases(
    tmp_path: Path,
) -> None:
    fem.hala_fem_write_foundation_assets(root=tmp_path)
    bundle = fem.hala_fem_foundation_stage_bundle()

    assert fem.hala_fem_load_foundation_stage_bundle(bundle.bundle_id, root=tmp_path) == bundle
    assert fem.hala_fem_load_foundation_stage_bundle(
        fem.FemStage.FOUNDATION_FREEZE,
        root=tmp_path,
    ) == bundle
    assert fem.hala_fem_load_foundation_stage_bundle(
        bundle.workspace_entry.entry_id,
        root=tmp_path,
    ) == bundle
    assert fem.hala_fem_load_foundation_stage_bundle(
        "workspace_entry",
        root=tmp_path,
    ) == bundle
    assert fem.hala_fem_load_foundation_stage_bundle(
        fem.HALA_FEM_WORKSPACE_ENTRY_ASSET,
        root=tmp_path,
    ) == bundle
    assert fem.hala_fem_load_foundation_stage_bundle(
        "first_usable_readiness_report",
        root=tmp_path,
    ) == bundle
    assert fem.hala_fem_load_foundation_stage_bundle(
        fem.HALA_FEM_FIRST_USABLE_READINESS_ASSET,
        root=tmp_path,
    ) == bundle

    with pytest.raises(KeyError):
        fem.hala_fem_load_foundation_stage_bundle("missing.foundation.bundle", root=tmp_path)


def test_load_first_usable_readiness_report_accepts_stage_and_asset_aliases(
    tmp_path: Path,
) -> None:
    fem.hala_fem_write_foundation_assets(root=tmp_path)
    report = fem.hala_fem_first_usable_readiness_report()

    assert fem.hala_fem_load_first_usable_readiness_report(report.report_id, root=tmp_path) == report
    assert fem.hala_fem_load_first_usable_readiness_report(
        fem.FemStage.FIRST_USABLE,
        root=tmp_path,
    ) == report
    assert fem.hala_fem_load_first_usable_readiness_report(
        "first_usable_readiness_report",
        root=tmp_path,
    ) == report
    assert fem.hala_fem_load_first_usable_readiness_report(
        fem.HALA_FEM_FIRST_USABLE_READINESS_ASSET,
        root=tmp_path,
    ) == report
    assert fem.hala_fem_load_first_usable_readiness_report(
        fem.HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET,
        root=tmp_path,
    ) == report

    with pytest.raises(KeyError):
        fem.hala_fem_load_first_usable_readiness_report("missing.readiness.report", root=tmp_path)


def test_load_formal_asset_accepts_canonical_document_and_readiness_ids(tmp_path: Path) -> None:
    fem.hala_fem_write_foundation_assets(root=tmp_path)

    assert fem.hala_fem_load_formal_asset("diagnostic_contract", root=tmp_path) == (
        fem.hala_fem_diagnostic_contract()
    )
    assert fem.hala_fem_load_formal_asset("performance_baseline", root=tmp_path) == (
        fem.hala_fem_performance_baseline()
    )
    assert fem.hala_fem_load_formal_asset("public_workflow_guide", root=tmp_path) == (
        fem.hala_fem_public_workflow_guide()
    )
    assert fem.hala_fem_load_formal_asset("reference_workflow_guide", root=tmp_path) == (
        fem.hala_fem_reference_workflow_guide()
    )
    assert fem.hala_fem_load_formal_asset("hardware_promotion_plan", root=tmp_path) == (
        fem.hala_fem_hardware_promotion_plan()
    )
    assert fem.hala_fem_load_formal_asset("external_bridge_exit_plan", root=tmp_path) == (
        fem.hala_fem_external_bridge_exit_plan()
    )
    assert fem.hala_fem_load_formal_asset("first_usable_readiness_report", root=tmp_path) == (
        fem.hala_fem_first_usable_readiness_report()
    )
    assert fem.hala_fem_load_formal_asset(
        fem.HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET,
        root=tmp_path,
    ) == fem.hala_fem_workspace_entry()


def test_foundation_stage_bundle_helpers_accept_stage_and_related_asset_aliases() -> None:
    bundle = fem.hala_fem_foundation_stage_bundle()

    assert fem.hala_fem_foundation_stage_bundles() == (bundle,)
    assert fem.hala_fem_foundation_stage_bundle_find(bundle.bundle_id) == bundle
    assert fem.hala_fem_foundation_stage_bundle_find(fem.FemStage.FOUNDATION_FREEZE) == bundle
    assert fem.hala_fem_foundation_stage_bundle_find(bundle.workspace_entry.entry_id) == bundle
    assert fem.hala_fem_foundation_stage_bundle_find("workspace_entry") == bundle
    assert fem.hala_fem_foundation_stage_bundle_find(
        fem.HALA_FEM_WORKSPACE_ENTRY_ASSET
    ) == bundle
    assert fem.hala_fem_foundation_stage_bundle_find("first_usable_readiness_report") == bundle
    assert fem.hala_fem_foundation_stage_bundle_find(
        fem.HALA_FEM_FIRST_USABLE_READINESS_ASSET
    ) == bundle
    assert fem.hala_fem_foundation_stage_bundle_find(
        bundle.first_usable_readiness_report.report_id
    ) == bundle
    assert fem.hala_fem_foundation_stage_bundle_find("missing.foundation.bundle") is None


def test_first_usable_readiness_helpers_accept_stage_and_asset_aliases() -> None:
    report = fem.hala_fem_first_usable_readiness_report()

    assert fem.hala_fem_first_usable_readiness_reports() == (report,)
    assert fem.hala_fem_first_usable_readiness_report_find(report.report_id) == report
    assert fem.hala_fem_first_usable_readiness_report_find(fem.FemStage.FIRST_USABLE) == report
    assert fem.hala_fem_first_usable_readiness_report_find("first_usable_readiness_report") == report
    assert fem.hala_fem_first_usable_readiness_report_find(
        fem.HALA_FEM_FIRST_USABLE_READINESS_ASSET
    ) == report
    assert fem.hala_fem_first_usable_readiness_report_find(
        fem.HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET
    ) == report
    assert fem.hala_fem_first_usable_readiness_report_find("missing.readiness.report") is None


def test_workspace_entry_helpers_accept_entry_and_asset_aliases() -> None:
    entry = fem.hala_fem_workspace_entry()

    assert fem.hala_fem_workspace_entries() == (entry,)
    assert fem.hala_fem_workspace_entry_find("workspace_entry") == entry
    assert fem.hala_fem_workspace_entry_find(entry.entry_id) == entry
    assert fem.hala_fem_workspace_entry_find(entry.asset_path) == entry
    assert fem.hala_fem_workspace_entry_find(fem.HALA_FEM_WORKSPACE_ENTRY_ASSET) == entry
    assert fem.hala_fem_workspace_entry_find(fem.HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET) == entry
    assert fem.hala_fem_workspace_entry_find("missing.workspace.entry") is None


def test_load_workspace_entry_accepts_entry_and_asset_aliases(tmp_path: Path) -> None:
    fem.hala_fem_write_foundation_assets(root=tmp_path)
    entry = fem.hala_fem_workspace_entry()

    assert fem.hala_fem_load_workspace_entry(root=tmp_path) == entry
    assert fem.hala_fem_load_workspace_entry("workspace_entry", root=tmp_path) == entry
    assert fem.hala_fem_load_workspace_entry(entry.entry_id, root=tmp_path) == entry
    assert (
        fem.hala_fem_load_workspace_entry(
            fem.HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET,
            root=tmp_path,
        )
        == entry
    )
    assert (
        fem.hala_fem_load_workspace_entry(
            fem.HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
            root=tmp_path,
        )
        == entry
    )

    with pytest.raises(KeyError):
        fem.hala_fem_load_workspace_entry("missing.workspace.entry", root=tmp_path)


def test_acceptance_report_helpers_accept_report_and_stage_aliases(tmp_path: Path) -> None:
    fem.hala_fem_write_foundation_assets(root=tmp_path)
    report = fem.hala_fem_acceptance_report()

    assert fem.hala_fem_acceptance_report_find("acceptance_report") == report
    assert fem.hala_fem_acceptance_report_find(report.report_id) == report
    assert fem.hala_fem_acceptance_report_find(fem.FemStage.FOUNDATION_FREEZE) == report
    assert fem.hala_fem_acceptance_report_find("missing.acceptance.report") is None

    assert fem.hala_fem_load_acceptance_report(root=tmp_path) == report
    assert fem.hala_fem_load_acceptance_report("acceptance_report", root=tmp_path) == report
    assert fem.hala_fem_load_acceptance_report(report.report_id, root=tmp_path) == report
    assert fem.hala_fem_load_acceptance_report(
        fem.FemStage.FOUNDATION_FREEZE,
        root=tmp_path,
    ) == report

    with pytest.raises(KeyError):
        fem.hala_fem_load_acceptance_report("missing.acceptance.report", root=tmp_path)


def test_top_level_exports_include_readiness_assets_and_stage_bundle() -> None:
    assert fem.HALA_FEM_FIRST_USABLE_READINESS_ASSET == "variational_first_usable_readiness.json"
    assert (
        fem.HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET
        == "rsrc/hala-fem/assets/variational_first_usable_readiness.json"
    )

    bundle = fem.hala_fem_foundation_stage_bundle()
    readiness_payload = fem.hala_fem_formal_file_asset(
        fem.HALA_FEM_FIRST_USABLE_READINESS_ASSET
    )

    assert bundle.formal_file_assets[-1].asset_id == "first_usable_readiness_report"
    assert readiness_payload == fem.hala_fem_formal_file_asset("first_usable_readiness_report")
    assert fem.hala_fem_foundation_stage_bundle_find("foundation_freeze") == bundle


def test_public_workflow_lookup_accepts_result_and_cache_sample_aliases() -> None:
    entry = fem.hala_fem_public_workflow_entry_find("task.fem.weak_form.teaching.001")

    assert entry is not None
    result_alias = entry.result_object_pack.sample_id
    cache_alias = entry.cache_pack.sample_id

    assert fem.hala_fem_public_workflow_entry_find(result_alias) == entry
    assert fem.hala_fem_public_workflow_entry_find(cache_alias) == entry
    assert fem.hala_fem_execute_public_workflow(result_alias).workflow_entry == entry
    assert fem.hala_fem_execute_public_workflow(cache_alias).workflow_entry == entry


def test_load_task_sheet_and_acceptance_evaluation_accept_public_workflow_aliases(
    tmp_path: Path,
) -> None:
    fem.hala_fem_write_foundation_assets(root=tmp_path)
    entry = fem.hala_fem_public_workflow_entry_find("task.fem.weak_form.teaching.001")

    assert entry is not None

    assert fem.hala_fem_load_task_sheet_entry(entry.task.task_id, root=tmp_path) == entry.task
    assert fem.hala_fem_load_task_sheet_entry(entry.entry_id, root=tmp_path) == entry.task
    assert (
        fem.hala_fem_load_task_sheet_entry(
            entry.result_object_pack.sample_id,
            root=tmp_path,
        )
        == entry.task
    )
    assert (
        fem.hala_fem_load_task_sheet_entry(
            entry.cache_pack.asset_path,
            root=tmp_path,
        )
        == entry.task
    )

    assert (
        fem.hala_fem_load_acceptance_evaluation(
            entry.acceptance_case.case_id,
            root=tmp_path,
        )
        == entry.acceptance_evaluation
    )
    assert (
        fem.hala_fem_load_acceptance_evaluation(entry.task.task_id, root=tmp_path)
        == entry.acceptance_evaluation
    )
    assert (
        fem.hala_fem_load_acceptance_evaluation(
            entry.result_object_pack.pack_id,
            root=tmp_path,
        )
        == entry.acceptance_evaluation
    )

    with pytest.raises(KeyError):
        fem.hala_fem_load_task_sheet_entry("missing.task.sheet.entry", root=tmp_path)
    with pytest.raises(KeyError):
        fem.hala_fem_load_acceptance_evaluation(
            "missing.acceptance.evaluation",
            root=tmp_path,
        )


def test_public_workflow_ready_for_first_usable_accepts_existing_aliases() -> None:
    entry = fem.hala_fem_public_workflow_entry_find("task.fem.weak_form.teaching.001")

    assert entry is not None
    assert fem.hala_fem_public_workflow_ready_for_first_usable(entry.task.task_id) == (
        entry.ready_for_first_usable
    )
    assert fem.hala_fem_public_workflow_ready_for_first_usable(
        entry.result_object_pack.sample_id
    ) == entry.ready_for_first_usable
    assert fem.hala_fem_public_workflow_ready_for_first_usable(entry.cache_pack.sample_id) == (
        entry.ready_for_first_usable
    )

    with pytest.raises(KeyError):
        fem.hala_fem_public_workflow_ready_for_first_usable("missing.public.workflow")


def test_load_public_workflow_entry_accepts_result_and_cache_aliases(tmp_path: Path) -> None:
    fem.hala_fem_write_foundation_assets(root=tmp_path)
    entry = fem.hala_fem_public_workflow_entry_find("task.fem.weak_form.teaching.001")

    assert entry is not None

    assert fem.hala_fem_load_public_workflow_entry(entry.entry_id, root=tmp_path) == entry
    assert (
        fem.hala_fem_load_public_workflow_entry(
            entry.result_object_pack.pack_id,
            root=tmp_path,
        )
        == entry
    )
    assert (
        fem.hala_fem_load_public_workflow_entry(
            entry.cache_pack.asset_path,
            root=tmp_path,
        )
        == entry
    )

    with pytest.raises(KeyError):
        fem.hala_fem_load_public_workflow_entry("missing.public.workflow", root=tmp_path)


def test_public_workflow_run_exposes_shared_diagnostic_tags() -> None:
    run = fem.hala_fem_execute_public_workflow("task.fem.weak_form.teaching.001")

    assert run.request_id == "public_workflow_run.task.fem.weak_form.teaching.001"
    assert run.workflow_entry.entry_id == "public_workflow_entry.task.fem.weak_form.teaching.001"
    assert len(run.foundation_asset_statuses) == len(fem.hala_fem_formal_file_assets())
    assert all(status.exists and status.in_sync for status in run.foundation_asset_statuses)
    assert run.foundation_assets_in_sync is True
    assert run.bridge_free is True
    assert run.ready_for_first_usable is True
    assert {
        "shared_runtime_error_model",
        "boundary_confirmation",
        "weak_boundary_confirmation",
        "teaching_example",
        "public_sample",
        "acceptance_passed",
        "bridge_free_route",
        "first_usable_ready",
        "foundation_assets_in_sync",
    }.issubset(set(run.diagnostic_tags))
    assert "foundation_assets_materialized" not in run.diagnostic_tags


def test_weak_boundary_confirmation_reuses_frozen_constraint_semantics() -> None:
    entry = fem.hala_fem_public_workflow_entry_find("task.fem.weak_form.teaching.001")

    assert entry is not None

    confirmation = fem.hala_fem_confirm_weak_boundaries(entry.result_object_pack.pack_id)

    assert confirmation.result_object_pack == entry.result_object_pack
    assert confirmation.weak_form_object == entry.result_object_pack.weak_form_object
    assert confirmation.constraint_records == entry.result_object_pack.constraint_records
    assert confirmation.constraint_channels_declared is True
    assert confirmation.constraint_fields_resolve is True
    assert confirmation.constraint_workflows_resolve is True
    assert confirmation.constraint_weak_form_ids_match is True
    assert confirmation.runtime_diagnostic_reuse is True
    assert confirmation.weak_boundary_diagnostic_reuse is True
    assert confirmation.passed is True
    assert confirmation.diagnostics == ()
    assert fem.hala_fem_weak_boundaries_confirmed(entry.task.task_id) is True
    assert fem.hala_fem_weak_boundaries_confirmed("missing.weak.boundary.confirmation") is False

    with pytest.raises(KeyError):
        fem.hala_fem_confirm_weak_boundaries("missing.weak.boundary.confirmation")


def test_public_workflow_materialization_marks_foundation_asset_diagnostic_tag(
    tmp_path: Path,
) -> None:
    run = fem.hala_fem_execute_public_workflow(
        "task.fem.mesh_research.001",
        root=tmp_path,
        write_foundation_assets=True,
    )

    assert run.materialized_root == str(tmp_path.resolve())
    assert len(run.written_assets) == len(fem.hala_fem_formal_file_assets())
    assert len(run.foundation_asset_statuses) == len(fem.hala_fem_formal_file_assets())
    assert all(status.exists and status.in_sync for status in run.foundation_asset_statuses)
    assert run.foundation_assets_in_sync is True
    assert {
        "shared_runtime_error_model",
        "boundary_confirmation",
        "weak_boundary_confirmation",
        "research_reproduction",
        "public_sample",
        "acceptance_passed",
        "bridge_free_route",
        "first_usable_ready",
        "foundation_assets_in_sync",
        "foundation_assets_materialized",
    }.issubset(set(run.diagnostic_tags))
    assert all(Path(path).exists() for path in run.written_assets)


def test_public_workflow_run_tracks_missing_and_drifted_foundation_assets(
    tmp_path: Path,
) -> None:
    with pytest.raises(FileNotFoundError):
        fem.hala_fem_execute_public_workflow(
            "task.fem.weak_form.teaching.001",
            root=tmp_path,
        )

    fem.hala_fem_write_foundation_assets(root=tmp_path)
    workspace_path = (
        tmp_path / "rsrc" / "hala-fem" / "workspace_entry" / fem.HALA_FEM_WORKSPACE_ENTRY_ASSET
    )
    drifted_workspace = json.loads(workspace_path.read_text(encoding="utf-8"))
    drifted_workspace["entry_id"] = "workspace_entry.invalid"
    workspace_path.write_text(json.dumps(drifted_workspace), encoding="utf-8")

    with pytest.raises(KeyError):
        fem.hala_fem_execute_public_workflow(
            "task.fem.weak_form.teaching.001",
            root=tmp_path,
        )


def test_regression_sample_helpers_accept_pack_and_asset_aliases() -> None:
    entry = fem.hala_fem_public_workflow_entry_find("task.fem.weak_form.teaching.001")

    assert entry is not None
    sample = entry.regression_sample

    assert fem.hala_fem_regression_sample_pack_find(sample.sample_id) == sample
    assert fem.hala_fem_regression_sample_pack_find(sample.pack_id) == sample
    assert fem.hala_fem_regression_sample_pack_find(sample.asset_path) == sample
    assert fem.hala_fem_public_workflow_entry_find(sample.pack_id) == entry
    assert fem.hala_fem_public_workflow_entry_find(sample.asset_path) == entry
    assert fem.hala_fem_execute_public_workflow(sample.pack_id).workflow_entry == entry
    assert fem.hala_fem_execute_public_workflow(sample.asset_path).workflow_entry == entry


def test_result_and_cache_pack_helpers_accept_pack_ids() -> None:
    entry = fem.hala_fem_public_workflow_entry_find("task.fem.weak_form.teaching.001")

    assert entry is not None
    assert fem.hala_fem_result_object_pack_find(entry.result_object_pack.sample_id) == entry.result_object_pack
    assert fem.hala_fem_result_object_pack_find(entry.result_object_pack.pack_id) == entry.result_object_pack
    assert fem.hala_fem_assembly_solve_cache_pack_find(entry.cache_pack.sample_id) == entry.cache_pack
    assert fem.hala_fem_assembly_solve_cache_pack_find(entry.cache_pack.pack_id) == entry.cache_pack


def test_pack_load_helpers_accept_pack_and_asset_aliases(tmp_path: Path) -> None:
    fem.hala_fem_write_foundation_assets(root=tmp_path)
    sample = fem.hala_fem_regression_sample_pack_find("fem_variational_teaching_example")

    assert sample is not None
    assert fem.hala_fem_load_regression_sample_pack(sample.sample_id, root=tmp_path) == sample
    assert fem.hala_fem_load_regression_sample_pack(sample.pack_id, root=tmp_path) == sample
    assert fem.hala_fem_load_regression_sample_pack(sample.asset_path, root=tmp_path) == sample

    result_pack = sample.result_object_pack
    assert fem.hala_fem_result_object_pack_find(result_pack.asset_path) == result_pack
    assert fem.hala_fem_load_result_object_pack(result_pack.sample_id, root=tmp_path) == result_pack
    assert fem.hala_fem_load_result_object_pack(result_pack.pack_id, root=tmp_path) == result_pack
    assert fem.hala_fem_load_result_object_pack(result_pack.asset_path, root=tmp_path) == result_pack

    cache_pack = sample.cache_pack
    assert fem.hala_fem_assembly_solve_cache_pack_find(cache_pack.asset_path) == cache_pack
    assert fem.hala_fem_load_assembly_solve_cache_pack(cache_pack.sample_id, root=tmp_path) == cache_pack
    assert fem.hala_fem_load_assembly_solve_cache_pack(cache_pack.pack_id, root=tmp_path) == cache_pack
    assert fem.hala_fem_load_assembly_solve_cache_pack(cache_pack.asset_path, root=tmp_path) == cache_pack

    with pytest.raises(KeyError):
        fem.hala_fem_load_regression_sample_pack("missing.sample.pack", root=tmp_path)
    with pytest.raises(KeyError):
        fem.hala_fem_load_result_object_pack("missing.result.pack", root=tmp_path)
    with pytest.raises(KeyError):
        fem.hala_fem_load_assembly_solve_cache_pack("missing.cache.pack", root=tmp_path)


@pytest.mark.parametrize(
    ("sample_id", "result_name"),
    (
        ("fem_variational_teaching_example", "temperature"),
        ("fem_variational_research_patch_test", "displacement"),
    ),
)
def test_variational_reference_dispatcher_replays_frozen_public_samples(
    sample_id: str,
    result_name: str,
) -> None:
    sample = fem.hala_fem_regression_sample_pack_find(sample_id)

    assert sample is not None

    execution = fem.hala_fem_execute_variational_reference_case(
        sample.result_object_pack.weak_form_object,
        sample.result_object_pack.formulation_archive,
        sample.result_object_pack.constraint_records,
    )

    assert execution.primary_result_name == result_name
    assert execution.result_values.shape == sample.result_object_pack.result_shape
    assert execution.reference_values.shape == execution.result_values.shape
    assert execution.assembly_route == sample.result_object_pack.formulation_archive.assembly_route
    assert execution.hardware_lane == sample.cache_pack.hardware_lane
    assert execution.solver_name == sample.cache_pack.solver_name
    assert execution.residual_ratio == pytest.approx(sample.cache_pack.solver_residual_ratio)
    assert execution.reference_error_ratio == pytest.approx(
        sample.result_object_pack.interpretation_report.metrics["reference_error_ratio"]
    )
    assert execution.condition_estimate == pytest.approx(sample.cache_pack.condition_estimate)
    assert execution.nnz_estimate == sample.cache_pack.nnz_estimate
    assert execution.estimated_peak_storage_bytes == sample.cache_pack.estimated_peak_storage_bytes
    assert np.allclose(execution.result_values, execution.reference_values, rtol=1.0e-8, atol=1.0e-12)
    assert execution.diagnostics == ()


def test_variational_reference_dispatcher_rejects_non_reference_route() -> None:
    sample = fem.hala_fem_regression_sample_pack_find("fem_variational_teaching_example")

    assert sample is not None

    unsupported_archive = replace(
        sample.result_object_pack.formulation_archive,
        assembly_route="avx2_element_integration_batch",
    )

    with pytest.raises(NotImplementedError, match="python_dense_reference"):
        fem.hala_fem_execute_variational_reference_case(
            sample.result_object_pack.weak_form_object,
            unsupported_archive,
            sample.result_object_pack.constraint_records,
        )


def test_variational_reference_dispatcher_supports_scalar_diffusion_neumann_flux() -> None:
    weak_form = fem.hala_fem_make_weak_form_object(
        object_id="weak_form_object.scalar_diffusion.neumann_flux",
        display_name="Scalar Diffusion With Neumann Flux",
        pde_family="scalar_diffusion",
        domain_dim=2,
        unknown_fields=("u",),
        test_fields=("v",),
        coefficient_fields=("conductivity",),
        term_sequence=(
            replace(
                _valid_weak_form_term(),
                diagnostic_tags=(
                    "shared_runtime_error_model",
                    "weak_boundary_confirmation",
                ),
            ),
        ),
        boundary_channels=("dirichlet", "neumann", "default_natural"),
        workflow_ids=(
            "pde_modeling_and_weak_boundary_confirmation",
            "geometry_mesh_and_material_asset_loading",
            "discretization_strategy_and_solver_configuration",
        ),
        diagnostic_tags=("shared_runtime_error_model",),
    )
    archive = fem.hala_fem_make_variational_archive(
        archive_id="variational_formulation_archive.scalar_diffusion.neumann_flux",
        weak_form_id=weak_form.object_id,
        formulation_kind="continuous_galerkin_scalar_diffusion",
        pde_model_ref="pde.scalar_diffusion.neumann_flux",
        mesh_asset_ref="mesh.unit_square.tri3.4x4",
        material_asset_ref="material.isotropic.conductivity.unit",
        discretization_ref="discretization.tri3.galerkin.scalar",
        solver_config_ref="solver.numpy.direct_dense",
        assembly_route="python_dense_reference",
    )
    constraints = (
        fem.hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.neumann_flux.dirichlet_left",
            weak_form_id=weak_form.object_id,
            constraint_kind=fem.FemConstraintKind.DIRICHLET,
            boundary_scope="x=0",
            target_field="u",
            component=0,
            enforcement="strong_elimination",
            value_expression="u=0",
            reference_values=(0.0,),
            workflow_id="pde_modeling_and_weak_boundary_confirmation",
            diagnostic_tags=("shared_runtime_error_model", "boundary_confirmation"),
        ),
        fem.hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.neumann_flux.right_flux",
            weak_form_id=weak_form.object_id,
            constraint_kind=fem.FemConstraintKind.NEUMANN,
            boundary_scope="x=1",
            target_field="u",
            component=0,
            enforcement="boundary_flux",
            value_expression="q=1",
            reference_values=(1.0,),
            workflow_id="discretization_strategy_and_solver_configuration",
            diagnostic_tags=(
                "shared_runtime_error_model",
                "weak_boundary_confirmation",
            ),
        ),
    )

    execution = fem.hala_fem_execute_variational_reference_case(
        weak_form,
        archive,
        constraints,
    )

    x_coordinates = np.asarray(execution.mesh.nodes, dtype=np.float64)[:, 0]

    assert execution.primary_result_name == "temperature"
    assert execution.load.shape == execution.result_values.shape
    assert np.linalg.norm(execution.load) > 0.0
    assert execution.residual_ratio <= 1.0e-9
    assert np.allclose(execution.reference_values, x_coordinates, rtol=1.0e-8, atol=1.0e-12)
    assert np.allclose(execution.result_values, execution.reference_values, rtol=1.0e-8, atol=1.0e-12)
    assert execution.diagnostics == ()


def test_variational_reference_dispatcher_supports_scalar_diffusion_constant_source() -> None:
    sample = fem.hala_fem_regression_sample_pack_find("fem_variational_teaching_example")

    assert sample is not None

    archive = replace(
        sample.result_object_pack.formulation_archive,
        archive_id="variational_formulation_archive.scalar_diffusion.constant_source",
        pde_model_ref="pde.scalar_diffusion.unit_square_quadratic_profile",
    )
    constraints = (
        fem.hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.constant_source.left_dirichlet",
            weak_form_id=sample.result_object_pack.weak_form_object.object_id,
            constraint_kind=fem.FemConstraintKind.DIRICHLET,
            boundary_scope="x=0",
            target_field="u",
            component=0,
            enforcement="strong_elimination",
            value_expression="u=0",
            reference_values=(0.0,),
            workflow_id="pde_modeling_and_weak_boundary_confirmation",
            diagnostic_tags=("shared_runtime_error_model", "boundary_confirmation"),
        ),
        fem.hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.constant_source.right_dirichlet",
            weak_form_id=sample.result_object_pack.weak_form_object.object_id,
            constraint_kind=fem.FemConstraintKind.DIRICHLET,
            boundary_scope="x=1",
            target_field="u",
            component=0,
            enforcement="strong_elimination",
            value_expression="u=0",
            reference_values=(0.0,),
            workflow_id="pde_modeling_and_weak_boundary_confirmation",
            diagnostic_tags=("shared_runtime_error_model", "boundary_confirmation"),
        ),
        fem.hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.constant_source.default_natural",
            weak_form_id=sample.result_object_pack.weak_form_object.object_id,
            constraint_kind=fem.FemConstraintKind.DEFAULT_NATURAL,
            boundary_scope="y=0_and_y=1",
            target_field="u",
            component=0,
            enforcement="weak_flux_default",
            value_expression="q_n=0",
            reference_values=(0.0,),
            workflow_id="pde_modeling_and_weak_boundary_confirmation",
            diagnostic_tags=("shared_runtime_error_model", "weak_boundary_confirmation"),
        ),
    )

    execution = fem.hala_fem_execute_variational_reference_case(
        sample.result_object_pack.weak_form_object,
        archive,
        constraints,
    )

    x_coordinates = np.asarray(execution.mesh.nodes, dtype=np.float64)[:, 0]
    reference_profile = x_coordinates * (1.0 - x_coordinates)

    assert execution.primary_result_name == "temperature"
    assert np.linalg.norm(execution.load) > 0.0
    assert execution.residual_ratio <= 1.0e-9
    assert np.allclose(execution.reference_values, reference_profile, rtol=1.0e-8, atol=1.0e-12)
    assert np.allclose(execution.result_values, execution.reference_values, rtol=1.0e-8, atol=1.0e-12)
    assert execution.diagnostics == ()


def test_variational_reference_dispatcher_supports_scalar_diffusion_left_neumann_flux() -> None:
    weak_form = fem.hala_fem_make_weak_form_object(
        object_id="weak_form_object.scalar_diffusion.left_neumann_flux",
        display_name="Scalar Diffusion With Left Neumann Flux",
        pde_family="scalar_diffusion",
        domain_dim=2,
        unknown_fields=("u",),
        test_fields=("v",),
        coefficient_fields=("conductivity",),
        term_sequence=(
            replace(
                _valid_weak_form_term(),
                diagnostic_tags=(
                    "shared_runtime_error_model",
                    "weak_boundary_confirmation",
                ),
            ),
        ),
        boundary_channels=("dirichlet", "neumann", "default_natural"),
        workflow_ids=(
            "pde_modeling_and_weak_boundary_confirmation",
            "geometry_mesh_and_material_asset_loading",
            "discretization_strategy_and_solver_configuration",
        ),
        diagnostic_tags=("shared_runtime_error_model",),
    )
    archive = fem.hala_fem_make_variational_archive(
        archive_id="variational_formulation_archive.scalar_diffusion.left_neumann_flux",
        weak_form_id=weak_form.object_id,
        formulation_kind="continuous_galerkin_scalar_diffusion",
        pde_model_ref="pde.scalar_diffusion.left_neumann_flux",
        mesh_asset_ref="mesh.unit_square.tri3.4x4",
        material_asset_ref="material.isotropic.conductivity.unit",
        discretization_ref="discretization.tri3.galerkin.scalar",
        solver_config_ref="solver.numpy.direct_dense",
        assembly_route="python_dense_reference",
    )
    constraints = (
        fem.hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.left_neumann_flux.left_flux",
            weak_form_id=weak_form.object_id,
            constraint_kind=fem.FemConstraintKind.NEUMANN,
            boundary_scope="x=0",
            target_field="u",
            component=0,
            enforcement="boundary_flux",
            value_expression="q=1",
            reference_values=(1.0,),
            workflow_id="discretization_strategy_and_solver_configuration",
            diagnostic_tags=(
                "shared_runtime_error_model",
                "weak_boundary_confirmation",
            ),
        ),
        fem.hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.left_neumann_flux.right_dirichlet",
            weak_form_id=weak_form.object_id,
            constraint_kind=fem.FemConstraintKind.DIRICHLET,
            boundary_scope="x=1",
            target_field="u",
            component=0,
            enforcement="strong_elimination",
            value_expression="u=0",
            reference_values=(0.0,),
            workflow_id="pde_modeling_and_weak_boundary_confirmation",
            diagnostic_tags=("shared_runtime_error_model", "boundary_confirmation"),
        ),
    )

    execution = fem.hala_fem_execute_variational_reference_case(
        weak_form,
        archive,
        constraints,
    )

    x_coordinates = np.asarray(execution.mesh.nodes, dtype=np.float64)[:, 0]

    assert execution.primary_result_name == "temperature"
    assert np.linalg.norm(execution.load) > 0.0
    assert execution.residual_ratio <= 1.0e-9
    assert np.allclose(execution.reference_values, 1.0 - x_coordinates, rtol=1.0e-8, atol=1.0e-12)
    assert np.allclose(execution.result_values, execution.reference_values, rtol=1.0e-8, atol=1.0e-12)
    assert execution.diagnostics == ()


def test_variational_reference_dispatcher_supports_scalar_diffusion_right_robin_boundary() -> None:
    weak_form = fem.hala_fem_make_weak_form_object(
        object_id="weak_form_object.scalar_diffusion.right_robin_boundary",
        display_name="Scalar Diffusion With Right Robin Boundary",
        pde_family="scalar_diffusion",
        domain_dim=2,
        unknown_fields=("u",),
        test_fields=("v",),
        coefficient_fields=("conductivity",),
        term_sequence=(
            replace(
                _valid_weak_form_term(),
                diagnostic_tags=(
                    "shared_runtime_error_model",
                    "weak_boundary_confirmation",
                ),
            ),
        ),
        boundary_channels=("dirichlet", "robin", "default_natural"),
        workflow_ids=(
            "pde_modeling_and_weak_boundary_confirmation",
            "geometry_mesh_and_material_asset_loading",
            "discretization_strategy_and_solver_configuration",
        ),
        diagnostic_tags=("shared_runtime_error_model",),
    )
    archive = fem.hala_fem_make_variational_archive(
        archive_id="variational_formulation_archive.scalar_diffusion.right_robin_boundary",
        weak_form_id=weak_form.object_id,
        formulation_kind="continuous_galerkin_scalar_diffusion",
        pde_model_ref="pde.scalar_diffusion.right_robin_boundary",
        mesh_asset_ref="mesh.unit_square.tri3.4x4",
        material_asset_ref="material.isotropic.conductivity.unit",
        discretization_ref="discretization.tri3.galerkin.scalar",
        solver_config_ref="solver.numpy.direct_dense",
        assembly_route="python_dense_reference",
    )
    constraints = (
        fem.hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.right_robin_boundary.left_dirichlet",
            weak_form_id=weak_form.object_id,
            constraint_kind=fem.FemConstraintKind.DIRICHLET,
            boundary_scope="x=0",
            target_field="u",
            component=0,
            enforcement="strong_elimination",
            value_expression="u=0",
            reference_values=(0.0,),
            workflow_id="pde_modeling_and_weak_boundary_confirmation",
            diagnostic_tags=("shared_runtime_error_model", "boundary_confirmation"),
        ),
        fem.hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.right_robin_boundary.right_robin",
            weak_form_id=weak_form.object_id,
            constraint_kind=fem.FemConstraintKind.ROBIN,
            boundary_scope="x=1",
            target_field="u",
            component=0,
            enforcement="weak_boundary_mix",
            value_expression="q_n + u = 2",
            reference_values=(1.0, 2.0),
            workflow_id="discretization_strategy_and_solver_configuration",
            diagnostic_tags=(
                "shared_runtime_error_model",
                "weak_boundary_confirmation",
            ),
        ),
    )

    execution = fem.hala_fem_execute_variational_reference_case(
        weak_form,
        archive,
        constraints,
    )

    x_coordinates = np.asarray(execution.mesh.nodes, dtype=np.float64)[:, 0]

    assert execution.primary_result_name == "temperature"
    assert np.linalg.norm(execution.load) > 0.0
    assert execution.residual_ratio <= 1.0e-9
    assert np.allclose(execution.reference_values, x_coordinates, rtol=1.0e-8, atol=1.0e-12)
    assert np.allclose(execution.result_values, execution.reference_values, rtol=1.0e-8, atol=1.0e-12)
    assert execution.diagnostics == ()


def test_variational_reference_dispatcher_supports_scalar_diffusion_left_robin_boundary() -> None:
    weak_form = fem.hala_fem_make_weak_form_object(
        object_id="weak_form_object.scalar_diffusion.left_robin_boundary",
        display_name="Scalar Diffusion With Left Robin Boundary",
        pde_family="scalar_diffusion",
        domain_dim=2,
        unknown_fields=("u",),
        test_fields=("v",),
        coefficient_fields=("conductivity",),
        term_sequence=(
            replace(
                _valid_weak_form_term(),
                diagnostic_tags=(
                    "shared_runtime_error_model",
                    "weak_boundary_confirmation",
                ),
            ),
        ),
        boundary_channels=("dirichlet", "robin", "default_natural"),
        workflow_ids=(
            "pde_modeling_and_weak_boundary_confirmation",
            "geometry_mesh_and_material_asset_loading",
            "discretization_strategy_and_solver_configuration",
        ),
        diagnostic_tags=("shared_runtime_error_model",),
    )
    archive = fem.hala_fem_make_variational_archive(
        archive_id="variational_formulation_archive.scalar_diffusion.left_robin_boundary",
        weak_form_id=weak_form.object_id,
        formulation_kind="continuous_galerkin_scalar_diffusion",
        pde_model_ref="pde.scalar_diffusion.left_robin_boundary",
        mesh_asset_ref="mesh.unit_square.tri3.4x4",
        material_asset_ref="material.isotropic.conductivity.unit",
        discretization_ref="discretization.tri3.galerkin.scalar",
        solver_config_ref="solver.numpy.direct_dense",
        assembly_route="python_dense_reference",
    )
    constraints = (
        fem.hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.left_robin_boundary.left_robin",
            weak_form_id=weak_form.object_id,
            constraint_kind=fem.FemConstraintKind.ROBIN,
            boundary_scope="x=0",
            target_field="u",
            component=0,
            enforcement="weak_boundary_mix",
            value_expression="q_n + u = 2",
            reference_values=(1.0, 2.0),
            workflow_id="discretization_strategy_and_solver_configuration",
            diagnostic_tags=(
                "shared_runtime_error_model",
                "weak_boundary_confirmation",
            ),
        ),
        fem.hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.left_robin_boundary.right_dirichlet",
            weak_form_id=weak_form.object_id,
            constraint_kind=fem.FemConstraintKind.DIRICHLET,
            boundary_scope="x=1",
            target_field="u",
            component=0,
            enforcement="strong_elimination",
            value_expression="u=0",
            reference_values=(0.0,),
            workflow_id="pde_modeling_and_weak_boundary_confirmation",
            diagnostic_tags=("shared_runtime_error_model", "boundary_confirmation"),
        ),
    )

    execution = fem.hala_fem_execute_variational_reference_case(
        weak_form,
        archive,
        constraints,
    )

    x_coordinates = np.asarray(execution.mesh.nodes, dtype=np.float64)[:, 0]

    assert execution.primary_result_name == "temperature"
    assert np.linalg.norm(execution.load) > 0.0
    assert execution.residual_ratio <= 1.0e-9
    assert np.allclose(execution.reference_values, 1.0 - x_coordinates, rtol=1.0e-8, atol=1.0e-12)
    assert np.allclose(execution.result_values, execution.reference_values, rtol=1.0e-8, atol=1.0e-12)
    assert execution.diagnostics == ()


def test_variational_reference_dispatcher_supports_scalar_diffusion_y_axis_dirichlet_profile() -> None:
    sample = fem.hala_fem_regression_sample_pack_find("fem_variational_teaching_example")

    assert sample is not None

    constraints = (
        fem.hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.y_axis_dirichlet.bottom_dirichlet",
            weak_form_id=sample.result_object_pack.weak_form_object.object_id,
            constraint_kind=fem.FemConstraintKind.DIRICHLET,
            boundary_scope="y=0",
            target_field="u",
            component=0,
            enforcement="strong_elimination",
            value_expression="u=0",
            reference_values=(0.0,),
            workflow_id="pde_modeling_and_weak_boundary_confirmation",
            diagnostic_tags=("shared_runtime_error_model", "boundary_confirmation"),
        ),
        fem.hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.y_axis_dirichlet.top_dirichlet",
            weak_form_id=sample.result_object_pack.weak_form_object.object_id,
            constraint_kind=fem.FemConstraintKind.DIRICHLET,
            boundary_scope="y=1",
            target_field="u",
            component=0,
            enforcement="strong_elimination",
            value_expression="u=1",
            reference_values=(1.0,),
            workflow_id="pde_modeling_and_weak_boundary_confirmation",
            diagnostic_tags=("shared_runtime_error_model", "boundary_confirmation"),
        ),
        fem.hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.y_axis_dirichlet.default_natural",
            weak_form_id=sample.result_object_pack.weak_form_object.object_id,
            constraint_kind=fem.FemConstraintKind.DEFAULT_NATURAL,
            boundary_scope="x=0_and_x=1",
            target_field="u",
            component=0,
            enforcement="weak_flux_default",
            value_expression="q_n=0",
            reference_values=(0.0,),
            workflow_id="pde_modeling_and_weak_boundary_confirmation",
            diagnostic_tags=("shared_runtime_error_model", "weak_boundary_confirmation"),
        ),
    )

    execution = fem.hala_fem_execute_variational_reference_case(
        sample.result_object_pack.weak_form_object,
        sample.result_object_pack.formulation_archive,
        constraints,
    )

    y_coordinates = np.asarray(execution.mesh.nodes, dtype=np.float64)[:, 1]

    assert execution.primary_result_name == "temperature"
    assert np.linalg.norm(execution.load) == pytest.approx(0.0, abs=1.0e-12)
    assert execution.residual_ratio <= 1.0e-9
    assert np.allclose(execution.reference_values, y_coordinates, rtol=1.0e-8, atol=1.0e-12)
    assert np.allclose(execution.result_values, execution.reference_values, rtol=1.0e-8, atol=1.0e-12)
    assert execution.diagnostics == ()


def test_variational_reference_dispatcher_supports_scalar_diffusion_y_axis_neumann_flux() -> None:
    weak_form = fem.hala_fem_make_weak_form_object(
        object_id="weak_form_object.scalar_diffusion.y_axis_neumann_flux",
        display_name="Scalar Diffusion With Y-Axis Neumann Flux",
        pde_family="scalar_diffusion",
        domain_dim=2,
        unknown_fields=("u",),
        test_fields=("v",),
        coefficient_fields=("conductivity",),
        term_sequence=(
            replace(
                _valid_weak_form_term(),
                diagnostic_tags=(
                    "shared_runtime_error_model",
                    "weak_boundary_confirmation",
                ),
            ),
        ),
        boundary_channels=("dirichlet", "neumann", "default_natural"),
        workflow_ids=(
            "pde_modeling_and_weak_boundary_confirmation",
            "geometry_mesh_and_material_asset_loading",
            "discretization_strategy_and_solver_configuration",
        ),
        diagnostic_tags=("shared_runtime_error_model",),
    )
    archive = fem.hala_fem_make_variational_archive(
        archive_id="variational_formulation_archive.scalar_diffusion.y_axis_neumann_flux",
        weak_form_id=weak_form.object_id,
        formulation_kind="continuous_galerkin_scalar_diffusion",
        pde_model_ref="pde.scalar_diffusion.neumann_flux",
        mesh_asset_ref="mesh.unit_square.tri3.4x4",
        material_asset_ref="material.isotropic.conductivity.unit",
        discretization_ref="discretization.tri3.galerkin.scalar",
        solver_config_ref="solver.numpy.direct_dense",
        assembly_route="python_dense_reference",
    )
    constraints = (
        fem.hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.y_axis_neumann_flux.bottom_dirichlet",
            weak_form_id=weak_form.object_id,
            constraint_kind=fem.FemConstraintKind.DIRICHLET,
            boundary_scope="y=0",
            target_field="u",
            component=0,
            enforcement="strong_elimination",
            value_expression="u=0",
            reference_values=(0.0,),
            workflow_id="pde_modeling_and_weak_boundary_confirmation",
            diagnostic_tags=("shared_runtime_error_model", "boundary_confirmation"),
        ),
        fem.hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.y_axis_neumann_flux.top_flux",
            weak_form_id=weak_form.object_id,
            constraint_kind=fem.FemConstraintKind.NEUMANN,
            boundary_scope="y=1",
            target_field="u",
            component=0,
            enforcement="boundary_flux",
            value_expression="q=1",
            reference_values=(1.0,),
            workflow_id="discretization_strategy_and_solver_configuration",
            diagnostic_tags=(
                "shared_runtime_error_model",
                "weak_boundary_confirmation",
            ),
        ),
    )

    execution = fem.hala_fem_execute_variational_reference_case(
        weak_form,
        archive,
        constraints,
    )

    y_coordinates = np.asarray(execution.mesh.nodes, dtype=np.float64)[:, 1]

    assert execution.primary_result_name == "temperature"
    assert execution.load.shape == execution.result_values.shape
    assert np.linalg.norm(execution.load) > 0.0
    assert execution.residual_ratio <= 1.0e-9
    assert np.allclose(execution.reference_values, y_coordinates, rtol=1.0e-8, atol=1.0e-12)
    assert np.allclose(execution.result_values, execution.reference_values, rtol=1.0e-8, atol=1.0e-12)
    assert execution.diagnostics == ()


def test_variational_reference_dispatcher_accepts_boundary_scope_aliases() -> None:
    sample = fem.hala_fem_regression_sample_pack_find("fem_variational_teaching_example")

    assert sample is not None

    boundary_scope_aliases = {
        "x=0": "left",
        "x=1": "right",
        "y=0_and_y=1": "bottom_and_top",
    }
    aliased_constraints = tuple(
        replace(
            record,
            boundary_scope=boundary_scope_aliases.get(record.boundary_scope, record.boundary_scope),
        )
        for record in sample.result_object_pack.constraint_records
    )

    execution = fem.hala_fem_execute_variational_reference_case(
        sample.result_object_pack.weak_form_object,
        sample.result_object_pack.formulation_archive,
        aliased_constraints,
    )

    x_coordinates = np.asarray(execution.mesh.nodes, dtype=np.float64)[:, 0]

    assert execution.primary_result_name == "temperature"
    assert execution.residual_ratio <= 1.0e-9
    assert np.allclose(execution.reference_values, x_coordinates, rtol=1.0e-8, atol=1.0e-12)
    assert np.allclose(execution.result_values, execution.reference_values, rtol=1.0e-8, atol=1.0e-12)
    assert execution.diagnostics == ()


def test_variational_reference_dispatcher_accepts_edge_scope_aliases() -> None:
    weak_form = fem.hala_fem_make_weak_form_object(
        object_id="weak_form_object.scalar_diffusion.alias_robin_boundary",
        display_name="Scalar Diffusion With Alias Robin Boundary",
        pde_family="scalar_diffusion",
        domain_dim=2,
        unknown_fields=("u",),
        test_fields=("v",),
        coefficient_fields=("conductivity",),
        term_sequence=(
            replace(
                _valid_weak_form_term(),
                diagnostic_tags=(
                    "shared_runtime_error_model",
                    "weak_boundary_confirmation",
                ),
            ),
        ),
        boundary_channels=("dirichlet", "robin", "default_natural"),
        workflow_ids=(
            "pde_modeling_and_weak_boundary_confirmation",
            "geometry_mesh_and_material_asset_loading",
            "discretization_strategy_and_solver_configuration",
        ),
        diagnostic_tags=("shared_runtime_error_model",),
    )
    archive = fem.hala_fem_make_variational_archive(
        archive_id="variational_formulation_archive.scalar_diffusion.alias_robin_boundary",
        weak_form_id=weak_form.object_id,
        formulation_kind="continuous_galerkin_scalar_diffusion",
        pde_model_ref="pde.scalar_diffusion.right_robin_boundary",
        mesh_asset_ref="mesh.unit_square.tri3.4x4",
        material_asset_ref="material.isotropic.conductivity.unit",
        discretization_ref="discretization.tri3.galerkin.scalar",
        solver_config_ref="solver.numpy.direct_dense",
        assembly_route="python_dense_reference",
    )
    constraints = (
        fem.hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.alias_robin_boundary.left_dirichlet",
            weak_form_id=weak_form.object_id,
            constraint_kind=fem.FemConstraintKind.DIRICHLET,
            boundary_scope="left",
            target_field="u",
            component=0,
            enforcement="strong_elimination",
            value_expression="u=0",
            reference_values=(0.0,),
            workflow_id="pde_modeling_and_weak_boundary_confirmation",
            diagnostic_tags=("shared_runtime_error_model", "boundary_confirmation"),
        ),
        fem.hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.alias_robin_boundary.right_robin",
            weak_form_id=weak_form.object_id,
            constraint_kind=fem.FemConstraintKind.ROBIN,
            boundary_scope="right",
            target_field="u",
            component=0,
            enforcement="weak_boundary_mix",
            value_expression="q_n + u = 2",
            reference_values=(1.0, 2.0),
            workflow_id="discretization_strategy_and_solver_configuration",
            diagnostic_tags=(
                "shared_runtime_error_model",
                "weak_boundary_confirmation",
            ),
        ),
    )

    execution = fem.hala_fem_execute_variational_reference_case(
        weak_form,
        archive,
        constraints,
    )

    x_coordinates = np.asarray(execution.mesh.nodes, dtype=np.float64)[:, 0]

    assert execution.primary_result_name == "temperature"
    assert execution.residual_ratio <= 1.0e-9
    assert np.allclose(execution.reference_values, x_coordinates, rtol=1.0e-8, atol=1.0e-12)
    assert np.allclose(execution.result_values, execution.reference_values, rtol=1.0e-8, atol=1.0e-12)
    assert execution.diagnostics == ()


def test_formal_object_load_helpers_round_trip_from_manifest_sections(tmp_path: Path) -> None:
    fem.hala_fem_write_foundation_assets(root=tmp_path)
    sample = fem.hala_fem_regression_sample_pack_find("fem_variational_teaching_example")

    assert sample is not None

    weak_form = sample.result_object_pack.weak_form_object
    archive = sample.result_object_pack.formulation_archive
    constraint = sample.result_object_pack.constraint_records[0]
    report = sample.result_object_pack.interpretation_report

    assert fem.hala_fem_load_weak_form_object(weak_form.object_id, root=tmp_path) == weak_form
    assert (
        fem.hala_fem_load_variational_formulation_archive(archive.archive_id, root=tmp_path)
        == archive
    )
    assert fem.hala_fem_load_constraint_record(constraint.record_id, root=tmp_path) == constraint
    assert fem.hala_fem_load_interpretation_report(report.report_id, root=tmp_path) == report

    with pytest.raises(KeyError):
        fem.hala_fem_load_weak_form_object("missing.weak.form.object", root=tmp_path)
    with pytest.raises(KeyError):
        fem.hala_fem_load_variational_formulation_archive("missing.formulation.archive", root=tmp_path)
    with pytest.raises(KeyError):
        fem.hala_fem_load_constraint_record("missing.constraint.record", root=tmp_path)
    with pytest.raises(KeyError):
        fem.hala_fem_load_interpretation_report("missing.interpretation.report", root=tmp_path)


def test_formal_object_load_helpers_accept_sample_and_workflow_aliases(tmp_path: Path) -> None:
    fem.hala_fem_write_foundation_assets(root=tmp_path)
    sample = fem.hala_fem_regression_sample_pack_find("fem_variational_teaching_example")
    entry = fem.hala_fem_public_workflow_entry_find("task.fem.weak_form.teaching.001")

    assert sample is not None
    assert entry is not None

    weak_form = sample.result_object_pack.weak_form_object
    archive = sample.result_object_pack.formulation_archive
    report = sample.result_object_pack.interpretation_report

    assert fem.hala_fem_load_weak_form_object(sample.pack_id, root=tmp_path) == weak_form
    assert fem.hala_fem_load_weak_form_object(entry.cache_pack.pack_id, root=tmp_path) == weak_form
    assert (
        fem.hala_fem_load_variational_formulation_archive(sample.asset_path, root=tmp_path)
        == archive
    )
    assert (
        fem.hala_fem_load_interpretation_report(entry.result_object_pack.pack_id, root=tmp_path)
        == report
    )
    assert fem.hala_fem_constraint_records_for_sample(sample.pack_id) == sample.result_object_pack.constraint_records
    assert (
        fem.hala_fem_constraint_records_for_sample(entry.entry_id)
        == sample.result_object_pack.constraint_records
    )


def test_result_object_pack_semantics_are_public_freeze_gate_inputs() -> None:
    entry = fem.hala_fem_public_workflow_entry_find("task.fem.weak_form.teaching.001")
    assert entry is not None

    semantics = fem.hala_fem_validate_result_object_pack_semantics(entry.task.task_id)

    assert isinstance(semantics, fem.FemResultObjectPackSemantics)
    assert semantics.result_object_pack == entry.result_object_pack
    assert semantics.formal_object_count == 4
    assert semantics.formal_object_coverage_ratio == 1.0
    assert semantics.version_semantics_frozen is True
    assert semantics.workspace_targets_declared is True
    assert semantics.runtime_diagnostic_reuse is True
    assert semantics.weak_boundary_diagnostic_reuse is True
    assert semantics.interpretation_metrics_frozen is True
    assert semantics.interpretation_thresholds_pass is True
    assert semantics.public_commitment_frozen is True
    assert semantics.passed is True
    assert semantics.diagnostics == ()


def test_result_object_pack_semantics_collection_and_snapshot_are_workspace_visible() -> None:
    entry = fem.hala_fem_public_workflow_entry_find("task.fem.weak_form.teaching.001")
    assert entry is not None

    evaluations = fem.hala_fem_result_object_pack_semantic_evaluations()
    snapshot = fem.hala_fem_foundation_freeze_snapshot()

    assert evaluations
    assert all(item.passed for item in evaluations)
    assert fem.hala_fem_result_object_pack_semantics_find(entry.result_object_pack.pack_id) == (
        fem.hala_fem_validate_result_object_pack_semantics(entry.result_object_pack)
    )
    assert fem.hala_fem_result_object_pack_semantics_find("missing.result.object") is None
    assert snapshot["result_object_semantics_all_passed"] is True
    assert [
        item["result_object_pack"]["pack_id"]
        for item in snapshot["result_object_semantic_evaluations"]
    ] == [item.result_object_pack.pack_id for item in evaluations]


def test_variational_foundation_publication_gate_freezes_public_workflow_release() -> None:
    entry = fem.hala_fem_public_workflow_entry_find("task.fem.weak_form.teaching.001")
    assert entry is not None

    gate = fem.hala_fem_validate_variational_foundation_publication_gate(entry.task.task_id)

    assert isinstance(gate, fem.FemVariationalFoundationPublicationGate)
    assert gate.workflow_entry == entry
    assert gate.formal_object_pack_ready is True
    assert gate.weak_boundaries_confirmed is True
    assert gate.acceptance_ready is True
    assert gate.workspace_entry_ready is True
    assert gate.public_workflow_ready is True
    assert gate.passed is True
    assert gate.diagnostics == ()
    assert gate.result_object_semantics.passed is True
    assert gate.weak_boundary_confirmation.passed is True
    assert gate.acceptance_report == entry.workspace_entry.acceptance_report
    assert gate.asset_path == "desktop_shell.workspace/variational_foundation_publication_gate"


def test_variational_foundation_publication_gate_collection_and_aliases_are_workspace_visible() -> None:
    entry = fem.hala_fem_public_workflow_entry_find("task.fem.mesh_research.001")
    assert entry is not None

    gates = fem.hala_fem_variational_foundation_publication_gates()
    snapshot = fem.hala_fem_foundation_freeze_snapshot()

    assert gates
    assert all(gate.passed for gate in gates)
    assert fem.hala_fem_variational_foundation_publication_gate_find(entry.task.task_id) == (
        fem.hala_fem_validate_variational_foundation_publication_gate(entry)
    )
    assert (
        fem.hala_fem_variational_foundation_publication_gate_find(
            entry.result_object_pack.pack_id
        )
        == fem.hala_fem_validate_variational_foundation_publication_gate(entry)
    )
    assert fem.hala_fem_variational_foundation_publication_gate_find("missing.gate") is None
    assert snapshot["variational_publication_gates_all_passed"] is True
    assert [
        item["workflow_entry"]["task"]["task_id"]
        for item in snapshot["variational_publication_gates"]
    ] == [gate.workflow_entry.task.task_id for gate in gates]


def test_formal_file_asset_helpers_reject_unknown_assets() -> None:
    assert fem.hala_fem_formal_file_asset_find("missing_formal_asset") is None

    with pytest.raises(KeyError):
        fem.hala_fem_formal_file_asset("missing_formal_asset")

    with pytest.raises(KeyError):
        fem.hala_fem_formal_file_asset_read("missing_formal_asset")


def test_builder_entrypoints_freeze_semantics_and_normalize_duplicates() -> None:
    weak_form = fem.hala_fem_make_weak_form_object(
        object_id="weak_form_object.scalar_diffusion.synthetic",
        display_name="Synthetic Scalar Diffusion",
        pde_family="scalar_diffusion",
        domain_dim=2,
        unknown_fields=("u", "u"),
        test_fields=("v", "v"),
        coefficient_fields=("conductivity", "conductivity"),
        term_sequence=(_valid_weak_form_term(),),
        boundary_channels=("dirichlet", "default_natural", "dirichlet"),
        workflow_ids=(
            "pde_modeling_and_weak_boundary_confirmation",
            "geometry_mesh_and_material_asset_loading",
            "geometry_mesh_and_material_asset_loading",
            "discretization_strategy_and_solver_configuration",
        ),
        diagnostic_tags=("shared_runtime_error_model", "shared_runtime_error_model"),
    )

    assert weak_form.unknown_fields == ("u",)
    assert weak_form.test_fields == ("v",)
    assert weak_form.coefficient_fields == ("conductivity",)
    assert weak_form.boundary_channels == ("dirichlet", "default_natural")
    assert weak_form.workflow_ids == (
        "pde_modeling_and_weak_boundary_confirmation",
        "geometry_mesh_and_material_asset_loading",
        "discretization_strategy_and_solver_configuration",
    )
    assert weak_form.diagnostic_tags == ("shared_runtime_error_model",)

    archive = fem.hala_fem_make_variational_archive(
        archive_id="variational_formulation_archive.scalar_diffusion.synthetic",
        weak_form_id=weak_form.object_id,
        formulation_kind="continuous_galerkin_scalar_diffusion",
        pde_model_ref="pde.scalar_diffusion.synthetic_case",
        mesh_asset_ref="mesh.unit_square.synthetic",
        material_asset_ref="material.isotropic.synthetic",
        discretization_ref="discretization.tri3.galerkin.scalar",
        solver_config_ref="solver.numpy.direct_dense",
        assembly_route="python_dense_reference",
    )
    assert archive.assembly_route == "python_dense_reference"

    constraint = fem.hala_fem_make_constraint_record(
        record_id="constraint_record.scalar_diffusion.synthetic_dirichlet",
        weak_form_id=weak_form.object_id,
        constraint_kind=fem.FemConstraintKind.DIRICHLET,
        boundary_scope="x=0",
        target_field="u",
        component=0,
        enforcement="strong_elimination",
        value_expression="u=0",
        reference_values=(0.0, 0.0),
        workflow_id="pde_modeling_and_weak_boundary_confirmation",
        diagnostic_tags=("shared_runtime_error_model", "shared_runtime_error_model"),
    )
    assert constraint.reference_values == (0.0, 0.0)
    assert constraint.diagnostic_tags == ("shared_runtime_error_model",)

    report = fem.hala_fem_make_interpretation_report(
        report_id="interpretation_report.scalar_diffusion.synthetic",
        weak_form_id=weak_form.object_id,
        archive_id=archive.archive_id,
        sample_id="synthetic_scalar_diffusion",
        summary_tags=("teaching_example", "teaching_example"),
        metrics=_valid_interpretation_metrics(),
    )
    assert report.summary_tags == ("teaching_example",)
    assert report.accepted is True


def test_weak_form_builder_rejects_public_workflow_drift() -> None:
    with pytest.raises(ValueError, match="cover all mainline workflow lanes"):
        fem.hala_fem_make_weak_form_object(
            object_id="weak_form_object.scalar_diffusion.incomplete",
            display_name="Incomplete Scalar Diffusion",
            pde_family="scalar_diffusion",
            domain_dim=2,
            unknown_fields=("u",),
            test_fields=("v",),
            coefficient_fields=("conductivity",),
            term_sequence=(_valid_weak_form_term(),),
            boundary_channels=("dirichlet",),
            workflow_ids=("pde_modeling_and_weak_boundary_confirmation",),
            diagnostic_tags=("shared_runtime_error_model",),
        )


def test_archive_and_constraint_builders_reject_freeze_semantic_drift() -> None:
    with pytest.raises(ValueError, match="registered self-hosted FEM route"):
        fem.hala_fem_make_variational_archive(
            archive_id="variational_formulation_archive.scalar_diffusion.bridge",
            weak_form_id="weak_form_object.scalar_diffusion.bridge",
            formulation_kind="continuous_galerkin_scalar_diffusion",
            pde_model_ref="pde.scalar_diffusion.bridge_case",
            mesh_asset_ref="mesh.unit_square.bridge",
            material_asset_ref="material.isotropic.bridge",
            discretization_ref="discretization.tri3.galerkin.scalar",
            solver_config_ref="solver.bridge.external",
            assembly_route="fenicsx_bridge_route",
        )

    with pytest.raises(ValueError, match="shared_runtime_error_model"):
        fem.hala_fem_make_constraint_record(
            record_id="constraint_record.scalar_diffusion.missing_runtime_tag",
            weak_form_id="weak_form_object.scalar_diffusion.synthetic",
            constraint_kind=fem.FemConstraintKind.DIRICHLET,
            boundary_scope="x=0",
            target_field="u",
            component=0,
            enforcement="strong_elimination",
            value_expression="u=0",
            reference_values=(0.0,),
            workflow_id="pde_modeling_and_weak_boundary_confirmation",
            diagnostic_tags=("boundary_confirmation",),
        )


def test_interpretation_report_builder_rejects_metric_drift() -> None:
    metrics = _valid_interpretation_metrics()
    metrics.pop("peak_storage_bytes_per_dof")
    metrics["public_task_sheet_ratio"] = 1.0

    with pytest.raises(ValueError, match="frozen interpretation metric set"):
        fem.hala_fem_make_interpretation_report(
            report_id="interpretation_report.scalar_diffusion.metric_drift",
            weak_form_id="weak_form_object.scalar_diffusion.synthetic",
            archive_id="variational_formulation_archive.scalar_diffusion.synthetic",
            sample_id="synthetic_scalar_diffusion",
            summary_tags=("teaching_example",),
            metrics=metrics,
        )
