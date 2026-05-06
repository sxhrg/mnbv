from pathlib import Path
from unittest.mock import patch

import hala.fem as fem
import hala.fem.foundation as fem_foundation

_UTF8_BOM = b"\xef\xbb\xbf"


def _rewrite_with_bom_and_crlf(path: Path) -> None:
    original = path.read_text(encoding="utf-8")
    normalized = original.replace("\r\n", "\n").replace("\r", "\n")
    path.write_bytes(_UTF8_BOM + "\r\n".join(normalized.split("\n")).encode("utf-8"))


def test_fem_foundation_packet_and_workspace_are_consistent():
    packet = fem.hala_fem_foundation_packet()
    workspace = fem.hala_fem_workspace_entry()
    report = fem.hala_fem_acceptance_report()
    manifest = fem.hala_fem_foundation_manifest()

    assert packet.packet == "P1-FEM-VARIATIONAL-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.surface_packet.surface == "fem"
    assert packet.surface_packet.selected_backend in {"python", "c_ctypes"}
    assert len(packet.formal_objects) == 4
    assert len(packet.acceptance_gates) == 8
    assert len(packet.workflows) == 3
    assert "formal_weak_form_object" in packet.public_capabilities
    assert workspace.entry_id == "workspace_entry.weak_form_variational_framework"
    assert report.passed is True
    assert len(workspace.regression_samples) == 2
    assert manifest["workspace_entry"]["entry_id"] == workspace.entry_id
    assert manifest["asset_paths"] == list(fem.hala_fem_asset_paths())


def test_fem_foundation_asset_paths_exist():
    root = Path(__file__).resolve().parents[1]

    for relative_path in fem.hala_fem_asset_paths():
        assert (root / relative_path).is_file(), relative_path


def test_fem_stage_deliverable_asset_descriptor_find_exact_result_pack_match():
    descriptor = fem.hala_fem_stage_deliverable_asset_descriptor_find("foundation_function_contracts")

    assert descriptor is not None
    assert descriptor.asset_id == "pde_fem_result_object_pack"
    assert descriptor.kind == "formal_asset_pack_bundle"


def test_fem_stage_deliverable_asset_descriptor_find_workspace_logical_asset_fallback():
    deliverable = fem_foundation.FemStageDeliverable(
        deliverable_id="synthetic.workspace.deliverable",
        category="workspace_entry",
        asset_path="synthetic.workspace.logical_asset",
        stage=fem_foundation.FemStage.FOUNDATION_FREEZE,
        commitment=fem_foundation.FemCommitmentLevel.PUBLIC_MAINLINE,
        audience=("finite_element_algorithm_engineer",),
    )
    descriptors = (
        fem_foundation.FemFormalAssetDescriptor(
            asset_id="workspace_entry",
            kind="workspace_entry",
            storage="json",
            file_asset=fem_foundation.HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
            commitment=fem_foundation.FemCommitmentLevel.PUBLIC_MAINLINE,
            logical_asset="synthetic.workspace.logical_asset",
        ),
    )
    with patch.object(
        fem_foundation,
        "hala_fem_stage_deliverable_find",
        return_value=deliverable,
    ), patch.object(
        fem_foundation,
        "hala_fem_formal_asset_descriptors",
        return_value=descriptors,
    ):
        descriptor = fem.hala_fem_stage_deliverable_asset_descriptor_find(
            "synthetic.workspace.deliverable"
        )

    assert descriptor is not None
    assert descriptor.asset_id == "workspace_entry"
    assert descriptor.logical_asset == "synthetic.workspace.logical_asset"


def test_fem_stage_deliverable_asset_descriptor_find_missing_deliverable_returns_none():
    assert fem.hala_fem_stage_deliverable_asset_descriptor_find("missing.foundation.deliverable") is None


def test_fem_foundation_bom_crlf_loading_preserves_public_contracts(tmp_path: Path):
    fem.hala_fem_write_foundation_assets(root=tmp_path)
    asset_root = tmp_path / "rsrc" / "hala-fem"
    manifest_path = asset_root / "assets" / "variational_foundation_freeze.json"
    task_sheet_path = asset_root / "assets" / "variational_task_sheet.jsonl"
    workspace_entry_path = asset_root / "workspace_entry" / "variational_workspace_entry.json"

    for path in (manifest_path, task_sheet_path, workspace_entry_path):
        _rewrite_with_bom_and_crlf(path)
        payload = path.read_bytes()
        assert payload.startswith(_UTF8_BOM)
        assert b"\r\n" in payload

    manifest = fem.hala_fem_load_foundation_manifest(root=tmp_path)
    task_sheet = fem.hala_fem_load_task_sheet(root=tmp_path)
    workspace = fem.hala_fem_load_workspace_entry(root=tmp_path)

    assert manifest["workspace_entry"]["entry_id"] == "workspace_entry.weak_form_variational_framework"
    assert workspace.foundation_packet.packet == "P1-FEM-VARIATIONAL-001"
    assert len(workspace.regression_samples) == 2
    assert tuple(task.task_id for task in task_sheet) == (
        "task.fem.weak_form.teaching.001",
        "task.fem.mesh_research.001",
    )


def test_fem_foundation_bom_crlf_loading_preserves_document_assets(tmp_path: Path):
    fem.hala_fem_write_foundation_assets(root=tmp_path)
    cases = (
        (
            "diagnostic_contract",
            fem_foundation.HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET,
            "diagnostic_contract.weak_form_variational_framework",
            "diagnostic_contract",
        ),
        (
            "performance_baseline",
            fem_foundation.HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET,
            "performance_baseline.weak_form_variational_framework",
            "performance_baseline",
        ),
        (
            "public_workflow_guide",
            fem_foundation.HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET,
            "public_workflow_guide.weak_form_variational_framework",
            "public_workflow_guide",
        ),
        (
            "reference_workflow_guide",
            fem_foundation.HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET,
            "reference_workflow_guide.weak_form_variational_framework",
            "reference_workflow_guide",
        ),
        (
            "hardware_promotion_plan",
            fem_foundation.HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
            "hardware_promotion_plan.weak_form_variational_framework",
            "hardware_promotion_plan",
        ),
        (
            "external_bridge_exit_plan",
            fem_foundation.HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
            "external_bridge_exit_plan.weak_form_variational_framework",
            "external_bridge_exit_plan",
        ),
    )

    for _, asset_path, _, _ in cases:
        _rewrite_with_bom_and_crlf(tmp_path / asset_path)

    for asset_id, asset_path, document_id, category in cases:
        loaded_by_id = fem.hala_fem_load_formal_asset(asset_id, root=tmp_path)
        loaded_by_alias = fem.hala_fem_load_formal_asset(asset_path, root=tmp_path)

        for loaded in (loaded_by_id, loaded_by_alias):
            assert isinstance(loaded, fem_foundation.FemFoundationDocument)
            assert loaded.document_id == document_id
            assert loaded.category == category
            assert loaded.asset_path == asset_path

        payload = (tmp_path / asset_path).read_bytes()
        assert payload.startswith(_UTF8_BOM)
        assert b"\r\n" in payload
