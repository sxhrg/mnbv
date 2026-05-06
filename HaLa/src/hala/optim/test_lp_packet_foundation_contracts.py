from __future__ import annotations

import ctypes
import json
import math
import shutil
from pathlib import Path

import numpy as np
import pytest

import hala.optim.lp_packet as lp_packet
from hala.optim import (
    HALA_LP_ACCEPTANCE_GATES_ASSET_PATH,
    HALA_LP_ACCEPTANCE_REPORT_ASSET_PATH,
    HALA_LP_CAPABILITY_CONTRACTS_ASSET_PATH,
    HALA_LP_EXTERNAL_BRIDGE_PLAN_ASSET_PATH,
    HALA_LP_FIRST_USABLE_READINESS_REPORT_ASSET_PATH,
    HALA_LP_FOUNDATION_ASSET_PATH,
    HALA_LP_FORMAL_OBJECTS_ASSET_PATH,
    HALA_LP_OBJECT_SEMANTICS_ASSET_PATH,
    HALA_LP_WORKFLOWS_ASSET_PATH,
    HALA_LP_WORKSPACE_ENTRY_ASSET_PATH,
    HALA_LP_WORKSPACE_ROUTES_ASSET_PATH,
)
from hala.optim.lp_packet import (
    HALA_LP_ARCHIVE_ASSET_PATH,
    HALA_LP_BASIS_ASSET_PATH,
    HALA_LP_DENSE_STORAGE_KIND,
    HALA_LP_LOG_ASSET_PATH,
    HALA_LP_MODEL_ASSET_PATH,
    HALA_LP_OPTIMALITY_ASSET_PATH,
    HALA_LP_RESULT_ASSET_PATH,
    HALA_LP_SPARSE_CSR_STORAGE_KIND,
    hala_lp_acceptance_report,
    hala_lp_asset_records,
    hala_lp_capability_contracts,
    hala_lp_constraint_matrix_archive_create_sparse,
    hala_lp_export_foundation_assets,
    hala_lp_external_bridge_plan,
    hala_lp_formal_frozen_asset_by_relative_path,
    hala_lp_first_usable_readiness_report,
    hala_lp_foundation_bundle,
    hala_lp_foundation_packet,
    hala_lp_frozen_asset_by_relative_path,
    hala_lp_frozen_asset_jsons_by_logical_id,
    hala_lp_frozen_assets_by_logical_id,
    hala_lp_load_formal_frozen_asset,
    hala_lp_load_frozen_asset_by_relative_path,
    hala_lp_load_frozen_assets_by_logical_id,
    hala_lp_model_object_create,
    hala_lp_object_semantic_contracts,
    hala_lp_read_json_asset,
    hala_lp_read_lp_format,
    hala_lp_read_mps,
    hala_lp_workflow_contracts,
    hala_lp_write_lp_format,
    hala_lp_write_mps,
)


def test_capability_contract_catalog_is_frozen_with_foundation_assets(tmp_path) -> None:
    contracts = hala_lp_capability_contracts()
    packet = hala_lp_foundation_packet()
    bundle = hala_lp_foundation_bundle()

    assert packet.capability_contracts == contracts
    assert bundle.foundation_packet.capability_contracts == contracts
    assert bundle.capability_contracts == contracts

    asset_record = next(
        record for record in hala_lp_asset_records() if record.asset_id == "capability_contracts"
    )
    assert asset_record.asset_path == HALA_LP_CAPABILITY_CONTRACTS_ASSET_PATH

    frozen_assets = hala_lp_frozen_assets_by_logical_id("capability_contracts")
    assert len(frozen_assets) == 1
    frozen_asset = frozen_assets[0]
    assert frozen_asset.relative_path == f"{HALA_LP_CAPABILITY_CONTRACTS_ASSET_PATH}/catalog.json"

    written = set(hala_lp_export_foundation_assets(tmp_path))
    catalog_path = tmp_path / HALA_LP_CAPABILITY_CONTRACTS_ASSET_PATH / "catalog.json"
    assert tmp_path / "capability_contracts.json" in written
    assert catalog_path in written

    exported = json.loads(catalog_path.read_text(encoding="utf-8"))
    assert [item["capability_id"] for item in exported] == [
        contract.capability_id for contract in contracts
    ]
    assert exported[0]["governance_asset_path"] == contracts[0].governance_asset_path


def test_object_semantic_contract_catalog_freezes_required_formal_fields(tmp_path) -> None:
    contracts = hala_lp_object_semantic_contracts()
    contracts_by_id = {contract.object_id: contract for contract in contracts}
    packet = hala_lp_foundation_packet()
    bundle = hala_lp_foundation_bundle()

    assert set(contracts_by_id) == {
        "lp_model_object",
        "constraint_matrix_archive",
        "basis_record",
        "optimality_report",
    }
    assert bundle.object_semantics == contracts
    assert "foundation_object_semantics_contracts" in packet.public_capabilities

    for object_id, required in {
        "lp_model_object": ("schema_version", "version_tag", "constraint_archive"),
        "constraint_matrix_archive": ("storage_kind", "n_rows", "n_cols"),
        "basis_record": ("variable_status", "constraint_status", "valid"),
        "optimality_report": ("duality_gap", "max_primal_violation", "iterations"),
    }.items():
        contract = contracts_by_id[object_id]
        assert contract.asset_path in {
            HALA_LP_MODEL_ASSET_PATH,
            HALA_LP_ARCHIVE_ASSET_PATH,
            HALA_LP_BASIS_ASSET_PATH,
            HALA_LP_OPTIMALITY_ASSET_PATH,
        }
        assert set(required).issubset(contract.required_fields)
        assert set(contract.required_fields).issubset(contract.field_names)
        assert contract.schema_version == lp_packet.HALA_LP_SCHEMA_VERSION
        assert "runtime.error_model" in contract.shared_foundation_alignment
        assert "array.tensor_sparse_container" in contract.shared_foundation_alignment

    asset_record = next(
        record for record in hala_lp_asset_records() if record.asset_id == "object_semantics"
    )
    assert asset_record.asset_path == HALA_LP_OBJECT_SEMANTICS_ASSET_PATH

    frozen_assets = hala_lp_frozen_assets_by_logical_id("object_semantics")
    assert len(frozen_assets) == 1
    assert (
        frozen_assets[0].relative_path
        == f"{HALA_LP_OBJECT_SEMANTICS_ASSET_PATH}/catalog.json"
    )

    written = set(hala_lp_export_foundation_assets(tmp_path))
    catalog_path = tmp_path / HALA_LP_OBJECT_SEMANTICS_ASSET_PATH / "catalog.json"
    assert tmp_path / "object_semantics.json" in written
    assert catalog_path in written
    exported = hala_lp_read_json_asset(catalog_path)
    assert [item["object_id"] for item in exported] == [item.object_id for item in contracts]

    loaded = hala_lp_load_frozen_assets_by_logical_id("object_semantics", asset_root=tmp_path)
    assert len(loaded) == 1
    assert tuple(item.to_dict() for item in loaded[0]) == tuple(
        item.to_dict() for item in contracts
    )


def test_formal_lp_object_assets_have_official_roots_and_files(tmp_path) -> None:
    records_by_id = {record.asset_id: record for record in hala_lp_asset_records()}
    expected_roots = {
        "lp_model_object": HALA_LP_MODEL_ASSET_PATH,
        "constraint_matrix_archive": HALA_LP_ARCHIVE_ASSET_PATH,
        "basis_record": HALA_LP_BASIS_ASSET_PATH,
        "optimality_report": HALA_LP_OPTIMALITY_ASSET_PATH,
        "result_object_bundle": HALA_LP_RESULT_ASSET_PATH,
        "solve_log_cache_bundle": HALA_LP_LOG_ASSET_PATH,
    }

    for asset_id, asset_root in expected_roots.items():
        assert records_by_id[asset_id].asset_path == asset_root

    archive_asset = hala_lp_frozen_asset_by_relative_path(
        f"{HALA_LP_ARCHIVE_ASSET_PATH}/archive.json"
    )
    assert archive_asset is not None
    assert archive_asset.logical_asset_id == "constraint_matrix_archive"

    basis_asset = hala_lp_formal_frozen_asset_by_relative_path(
        f"{HALA_LP_BASIS_ASSET_PATH}/record.json"
    )
    assert basis_asset is not None
    assert basis_asset.logical_asset_id == "basis_record"

    written = set(hala_lp_export_foundation_assets(tmp_path))
    expected_files = (
        tmp_path / HALA_LP_MODEL_ASSET_PATH / "object.json",
        tmp_path / HALA_LP_ARCHIVE_ASSET_PATH / "archive.json",
        tmp_path / HALA_LP_BASIS_ASSET_PATH / "record.json",
        tmp_path / HALA_LP_OPTIMALITY_ASSET_PATH / "report.json",
        tmp_path / HALA_LP_RESULT_ASSET_PATH / "bundle.json",
        tmp_path / HALA_LP_LOG_ASSET_PATH / "bundle.json",
    )
    for path in expected_files:
        assert path in written

    exported_model = hala_lp_read_json_asset(tmp_path / HALA_LP_MODEL_ASSET_PATH / "object.json")
    assert exported_model["asset_path"] == HALA_LP_MODEL_ASSET_PATH

    exported_archive = hala_lp_read_json_asset(tmp_path / HALA_LP_ARCHIVE_ASSET_PATH / "archive.json")
    assert exported_archive["asset_path"] == HALA_LP_ARCHIVE_ASSET_PATH
    assert exported_archive["storage_kind"] in {
        HALA_LP_DENSE_STORAGE_KIND,
        HALA_LP_SPARSE_CSR_STORAGE_KIND,
    }

    exported_basis = hala_lp_read_json_asset(tmp_path / HALA_LP_BASIS_ASSET_PATH / "record.json")
    assert "basic_columns" in exported_basis
    assert "constraint_status" in exported_basis

    exported_report = hala_lp_read_json_asset(
        tmp_path / HALA_LP_OPTIMALITY_ASSET_PATH / "report.json"
    )
    assert "duality_gap" in exported_report


def test_first_usable_governance_assets_are_frozen_with_official_roots(tmp_path) -> None:
    records_by_id = {record.asset_id: record for record in hala_lp_asset_records()}
    bridge_plan = hala_lp_external_bridge_plan()
    readiness_report = hala_lp_first_usable_readiness_report()

    assert records_by_id["external_bridge_plan"].asset_path == HALA_LP_EXTERNAL_BRIDGE_PLAN_ASSET_PATH
    assert (
        records_by_id["first_usable_readiness_report"].asset_path
        == HALA_LP_FIRST_USABLE_READINESS_REPORT_ASSET_PATH
    )

    bridge_asset = hala_lp_formal_frozen_asset_by_relative_path(
        f"{HALA_LP_EXTERNAL_BRIDGE_PLAN_ASSET_PATH}/plan.json"
    )
    assert bridge_asset is not None
    assert bridge_asset.logical_asset_id == "external_bridge_plan"

    readiness_asset = hala_lp_formal_frozen_asset_by_relative_path(
        f"{HALA_LP_FIRST_USABLE_READINESS_REPORT_ASSET_PATH}/report.json"
    )
    assert readiness_asset is not None
    assert readiness_asset.logical_asset_id == "first_usable_readiness_report"

    written = set(hala_lp_export_foundation_assets(tmp_path))
    bridge_path = tmp_path / HALA_LP_EXTERNAL_BRIDGE_PLAN_ASSET_PATH / "plan.json"
    readiness_path = tmp_path / HALA_LP_FIRST_USABLE_READINESS_REPORT_ASSET_PATH / "report.json"

    assert tmp_path / "external_bridge_plan.json" in written
    assert tmp_path / "first_usable_readiness_report.json" in written
    assert bridge_path in written
    assert readiness_path in written

    exported_bridge = hala_lp_read_json_asset(bridge_path)
    assert exported_bridge["bridge_id"] == bridge_plan.bridge_id
    assert exported_bridge["replacement_stage"] == bridge_plan.replacement_stage.value

    exported_readiness = hala_lp_read_json_asset(readiness_path)
    assert exported_readiness["report_id"] == readiness_report.report_id
    assert exported_readiness["target_stage"] == readiness_report.target_stage.value
    assert exported_readiness["blocking_bridge_ids"] == list(readiness_report.blocking_bridge_ids)


def test_frozen_bridge_governance_assets_ignore_runtime_bridge_availability(
    monkeypatch, tmp_path
) -> None:
    monkeypatch.setattr(lp_packet, "_lp_native_bridge_ready", lambda: True)

    frozen_bridge = hala_lp_external_bridge_plan()
    runtime_bridge = hala_lp_external_bridge_plan(runtime_observed=True)
    frozen_readiness = hala_lp_first_usable_readiness_report()
    runtime_readiness = hala_lp_first_usable_readiness_report(runtime_observed=True)

    assert frozen_bridge.active_bridge == "internal_validation_only"
    assert frozen_bridge.commitment == lp_packet.HalaLpCommitment.INTERNAL_VALIDATION
    assert runtime_bridge.active_bridge == ""
    assert runtime_bridge.commitment == lp_packet.HalaLpCommitment.PUBLIC_MAINLINE

    assert frozen_readiness.blocking_bridge_ids == ("external_bridge_exit_plan",)
    assert "external_bridges" in frozen_readiness.blocking_reasons
    assert runtime_readiness.blocking_bridge_ids == ()
    assert "external_bridges" not in runtime_readiness.blocking_reasons

    written = set(hala_lp_export_foundation_assets(tmp_path))
    bridge_path = tmp_path / HALA_LP_EXTERNAL_BRIDGE_PLAN_ASSET_PATH / "plan.json"
    readiness_path = tmp_path / HALA_LP_FIRST_USABLE_READINESS_REPORT_ASSET_PATH / "report.json"

    assert bridge_path in written
    assert readiness_path in written
    assert hala_lp_read_json_asset(bridge_path)["active_bridge"] == "internal_validation_only"
    assert hala_lp_read_json_asset(readiness_path)["blocking_bridge_ids"] == [
        "external_bridge_exit_plan"
    ]


def test_frozen_acceptance_assets_ignore_runtime_bridge_availability(
    monkeypatch, tmp_path
) -> None:
    monkeypatch.setattr(lp_packet, "_lp_native_bridge_ready", lambda: True)

    sparse_sample = next(
        sample
        for sample in lp_packet.hala_lp_regression_samples()
        if sample.name == "lp_sparse_load_regression_sample"
    )

    frozen_profile = lp_packet.hala_lp_solver_profile_select(
        sparse_sample.model,
        runtime_observed=False,
    )
    runtime_profile = lp_packet.hala_lp_solver_profile_select(
        sparse_sample.model,
        runtime_observed=True,
    )

    assert frozen_profile.resolved == "dual-simplex"
    assert runtime_profile.resolved == "revised-simplex"

    hala_lp_export_foundation_assets(tmp_path)
    sparse_result = hala_lp_read_json_asset(tmp_path / sparse_sample.asset_path / "result.json")
    diagnostics_by_code = {
        item["code"]: item for item in sparse_result["diagnostics"]
    }

    assert (
        diagnostics_by_code["HALA_LP_PROFILE_AUTO_FALLBACK"]["message"]
        == "sparse LP auto-routing stays on the frozen public simplex path during foundation-frozen asset assembly"
    )
    assert (
        diagnostics_by_code["HALA_LP_PROFILE_AUTO_FALLBACK"]["context"]["native_bridge_reason"]
        == lp_packet._HALA_LP_FROZEN_NATIVE_BRIDGE_REASON
    )
    assert (
        diagnostics_by_code["HALA_LP_NATIVE_SHADOW_UNAVAILABLE"]["message"]
        == "native LP shadow validation is intentionally disabled during foundation-frozen asset assembly"
    )
    assert (
        diagnostics_by_code["HALA_LP_NATIVE_SHADOW_UNAVAILABLE"]["context"]["reason"]
        == lp_packet._HALA_LP_FROZEN_NATIVE_BRIDGE_REASON
    )


def test_public_workflow_contracts_materialize_declared_outputs() -> None:
    contracts = hala_lp_workflow_contracts()
    cases = lp_packet.hala_lp_acceptance_case_bundles()
    formal_objects_by_id = {
        item.object_id: item
        for item in lp_packet.hala_lp_formal_objects()
    }
    acceptance_report = hala_lp_acceptance_report()

    assert any(gate.metric_id == "workflow_output_coverage_ratio" for gate in lp_packet.hala_lp_acceptance_gates())

    for contract in contracts:
        assert contract.entrypoint in {"hala_lp_model_object_create", "hala_lp_run_workflow"}
        assert set(contract.outputs) == set(contract.output_bindings)
        for case in cases:
            assert lp_packet._workflow_contract_output_failures(
                contract,
                case,
                formal_objects_by_id,
            ) == ()

    assert acceptance_report.workflow_output_coverage_ratio == pytest.approx(1.0)


def test_formal_objects_required_workflows_align_with_public_workflow_contracts() -> None:
    contracts = hala_lp_workflow_contracts()
    formal_objects = lp_packet.hala_lp_formal_objects()
    workspace_entry = lp_packet.hala_lp_workspace_entry()
    workspace_routes = lp_packet.hala_lp_workspace_routes()

    expected_required_by = {
        item.object_id: tuple(
            contract.workflow_id
            for contract in contracts
            if item.object_id in contract.required_objects
        )
        for item in formal_objects
    }

    for item in formal_objects:
        assert item.required_by_workflows == expected_required_by[item.object_id]

    formal_object_ids = {item.object_id for item in formal_objects}
    assert set(workspace_entry.required_objects) <= formal_object_ids
    assert "regression_sample_bundle" in workspace_entry.required_objects

    for route in workspace_routes:
        assert set(route.required_objects) == set(workspace_entry.required_objects)


def test_workspace_integration_assets_are_frozen_with_official_roots(tmp_path) -> None:
    records_by_id = {record.asset_id: record for record in hala_lp_asset_records()}

    assert records_by_id["workspace_routes"].asset_path == HALA_LP_WORKSPACE_ROUTES_ASSET_PATH
    assert records_by_id["workspace_entry"].asset_path == HALA_LP_WORKSPACE_ENTRY_ASSET_PATH

    routes_asset = hala_lp_formal_frozen_asset_by_relative_path(
        f"{HALA_LP_WORKSPACE_ROUTES_ASSET_PATH}/catalog.json"
    )
    assert routes_asset is not None
    assert routes_asset.logical_asset_id == "workspace_routes"

    entry_asset = hala_lp_formal_frozen_asset_by_relative_path(
        f"{HALA_LP_WORKSPACE_ENTRY_ASSET_PATH}/entry.json"
    )
    assert entry_asset is not None
    assert entry_asset.logical_asset_id == "workspace_entry"

    written = set(hala_lp_export_foundation_assets(tmp_path))
    routes_path = tmp_path / HALA_LP_WORKSPACE_ROUTES_ASSET_PATH / "catalog.json"
    entry_path = tmp_path / HALA_LP_WORKSPACE_ENTRY_ASSET_PATH / "entry.json"

    assert tmp_path / "workspace_routes.json" in written
    assert tmp_path / "workspace_entry.json" in written
    assert routes_path in written
    assert entry_path in written

    exported_routes = hala_lp_read_json_asset(routes_path)
    exported_entry = hala_lp_read_json_asset(entry_path)
    assert {route["target"] for route in exported_routes} == {
        "desktop_shell.workspace",
        "task_scheduler",
        "project_space",
    }
    assert exported_entry["acceptance_report_id"] == lp_packet.HALA_LP_ACCEPTANCE_REPORT_ID
    assert set(exported_entry["required_objects"]) == {
        "lp_model_object",
        "constraint_matrix_archive",
        "basis_record",
        "optimality_report",
        "result_object_bundle",
        "solve_log_cache_bundle",
        "regression_sample_bundle",
    }


def test_checked_in_foundation_assets_stay_synced_with_frozen_export(tmp_path) -> None:
    repo_root = Path(__file__).resolve().parents[3]
    asset_root = repo_root / "rsrc" / "hala-optim" / "assets" / lp_packet.HALA_LP_SCHEMA_VERSION
    written = set(hala_lp_export_foundation_assets(tmp_path))
    expected_relatives = [
        Path("foundation_packet.json"),
        Path("formal_objects.json"),
        Path("workflow_contracts.json"),
        Path("acceptance_gates.json"),
        Path("acceptance_report.json"),
        Path("template_assets.json"),
        Path("template_bundles.json"),
        Path("stage_deliverables.json"),
        Path("promotion_rules.json"),
        Path("capability_contracts.json"),
        Path(HALA_LP_CAPABILITY_CONTRACTS_ASSET_PATH) / "catalog.json",
        Path("external_bridge_plan.json"),
        Path(HALA_LP_EXTERNAL_BRIDGE_PLAN_ASSET_PATH) / "plan.json",
        Path("first_usable_readiness_report.json"),
        Path(HALA_LP_FIRST_USABLE_READINESS_REPORT_ASSET_PATH) / "report.json",
        Path("workspace_routes.json"),
        Path("workspace_entry.json"),
        Path(HALA_LP_FOUNDATION_ASSET_PATH) / "packet.json",
        Path(HALA_LP_FORMAL_OBJECTS_ASSET_PATH) / "catalog.json",
        Path(HALA_LP_WORKFLOWS_ASSET_PATH) / "catalog.json",
        Path(HALA_LP_ACCEPTANCE_GATES_ASSET_PATH) / "catalog.json",
        Path(HALA_LP_ACCEPTANCE_REPORT_ASSET_PATH) / "report.json",
        Path(lp_packet.HALA_LP_TEMPLATE_ASSET_PATH) / "catalog.json",
        Path(lp_packet.HALA_LP_TEMPLATE_BUNDLES_ASSET_PATH) / "catalog.json",
        Path(lp_packet.HALA_LP_STAGE_DELIVERABLES_ASSET_PATH) / "catalog.json",
        Path(lp_packet.HALA_LP_PROMOTION_RULES_ASSET_PATH) / "catalog.json",
        Path(lp_packet.HALA_LP_ASSET_CATALOG_PATH) / "catalog.json",
        Path(HALA_LP_WORKSPACE_ROUTES_ASSET_PATH) / "catalog.json",
        Path(HALA_LP_WORKSPACE_ENTRY_ASSET_PATH) / "entry.json",
        Path(HALA_LP_MODEL_ASSET_PATH) / "object.json",
        Path(HALA_LP_ARCHIVE_ASSET_PATH) / "archive.json",
        Path(HALA_LP_BASIS_ASSET_PATH) / "record.json",
        Path(HALA_LP_OPTIMALITY_ASSET_PATH) / "report.json",
        Path(HALA_LP_RESULT_ASSET_PATH) / "bundle.json",
        Path(HALA_LP_LOG_ASSET_PATH) / "bundle.json",
        Path("asset_catalog.json"),
        Path("foundation_bundle.json"),
        Path("foundation_bundle") / "bundle.json",
    ]

    for case in lp_packet.hala_lp_acceptance_case_bundles():
        sample_paths = (
            Path(case.sample.name),
            Path(case.sample.asset_path),
        )
        for sample_root in sample_paths:
            expected_relatives.extend(
                (
                    sample_root / "sample.json",
                    sample_root / "model.json",
                    sample_root / "result.json",
                    sample_root / "solve_log.json",
                    sample_root / "acceptance.json",
                )
            )
        expected_relatives.append(Path(case.asset_path) / "case_bundle.json")

    for relative_path in expected_relatives:
        assert tmp_path / relative_path in written
        checked_in_path = asset_root / relative_path
        assert checked_in_path.exists()
        assert hala_lp_read_json_asset(checked_in_path) == hala_lp_read_json_asset(
            tmp_path / relative_path
        )


def test_checked_in_regression_samples_and_templates_load_as_typed_assets() -> None:
    loaded_sample = lp_packet.hala_lp_load_regression_sample("lp_teaching_sample")
    expected_sample = next(
        sample for sample in lp_packet.hala_lp_regression_samples() if sample.name == "lp_teaching_sample"
    )
    assert loaded_sample.to_dict() == expected_sample.to_dict()

    loaded_template = lp_packet.hala_lp_load_template_bundle("lp_teaching_template")
    expected_template = next(
        bundle
        for bundle in lp_packet.hala_lp_template_bundles()
        if bundle.template_id == "lp_teaching_template"
    )
    assert loaded_template.to_dict() == expected_template.to_dict()
    assert lp_packet.hala_lp_checked_in_asset_root().name == lp_packet.HALA_LP_SCHEMA_VERSION


def test_checked_in_sample_mirror_paths_resolve_as_formal_assets() -> None:
    sample_name = "lp_teaching_sample"
    canonical_root = Path(lp_packet.HALA_LP_SAMPLE_ASSET_ROOT) / sample_name
    alias_sample = lp_packet.hala_lp_load_frozen_asset_by_relative_path(
        Path(sample_name) / "sample.json"
    )
    canonical_sample = lp_packet.hala_lp_load_frozen_asset_by_relative_path(
        canonical_root / "sample.json"
    )
    alias_model = lp_packet.hala_lp_load_frozen_asset_by_relative_path(
        Path(sample_name) / "model.json"
    )
    alias_asset = lp_packet.hala_lp_frozen_asset_by_relative_path(
        Path(sample_name) / "model.json"
    )

    assert alias_sample is not None
    assert canonical_sample is not None
    assert alias_model is not None
    assert alias_asset is not None
    assert alias_sample.to_dict() == canonical_sample.to_dict()
    assert alias_model.to_dict() == alias_sample.model.to_dict()
    assert alias_asset.relative_path == (canonical_root / "model.json").as_posix()


def test_catalog_backed_sample_loader_supports_relocated_sample_root(tmp_path) -> None:
    sample_name = "lp_teaching_sample"
    written = set(hala_lp_export_foundation_assets(tmp_path))
    canonical_root = tmp_path / lp_packet.HALA_LP_SAMPLE_ASSET_ROOT / sample_name
    mirror_root = tmp_path / sample_name
    relocated_relative = Path("relocated_samples") / sample_name
    relocated_root = tmp_path / relocated_relative
    catalog_paths = (
        tmp_path / "asset_catalog.json",
        tmp_path / lp_packet.HALA_LP_ASSET_CATALOG_PATH / "catalog.json",
    )

    assert canonical_root / "sample.json" in written
    assert mirror_root / "sample.json" in written

    relocated_root.parent.mkdir(parents=True, exist_ok=True)
    canonical_root.rename(relocated_root)
    if mirror_root.exists():
        shutil.rmtree(mirror_root)

    for catalog_path in catalog_paths:
        catalog = json.loads(catalog_path.read_text(encoding="utf-8"))
        for record in catalog:
            if record["asset_id"] == sample_name:
                record["asset_path"] = relocated_relative.as_posix()
        catalog_path.write_text(
            json.dumps(catalog, ensure_ascii=False, indent=2, sort_keys=True),
            encoding="utf-8",
        )

    expected_sample = next(
        sample for sample in lp_packet.hala_lp_regression_samples() if sample.name == sample_name
    )
    loaded_sample = lp_packet.hala_lp_load_regression_sample(sample_name, asset_root=tmp_path)
    alias_sample = lp_packet.hala_lp_load_frozen_asset_by_relative_path(
        Path(sample_name) / "sample.json",
        asset_root=tmp_path,
    )
    alias_model = lp_packet.hala_lp_load_frozen_asset_by_relative_path(
        Path(sample_name) / "model.json",
        asset_root=tmp_path,
    )

    assert loaded_sample.to_dict() == expected_sample.to_dict()
    assert alias_sample is not None
    assert alias_model is not None
    assert alias_sample.to_dict() == expected_sample.to_dict()
    assert alias_model.to_dict() == expected_sample.model.to_dict()


def test_frozen_acceptance_assets_canonicalize_runtime_metrics() -> None:
    cases = lp_packet.hala_lp_acceptance_case_bundles()
    report = lp_packet.hala_lp_acceptance_report()
    bundle = lp_packet.hala_lp_foundation_bundle()

    assert cases
    assert all(case.acceptance.runtime_sec == 0.0 for case in cases)
    assert all(case.result.optimality_report.solve_time_sec == 0.0 for case in cases)
    assert all(all(entry.elapsed_sec == 0.0 for entry in case.log_bundle.entries) for case in cases)
    assert report.max_runtime_sec == 0.0
    assert bundle.acceptance_report.max_runtime_sec == 0.0
    assert all(case.acceptance.runtime_sec == 0.0 for case in bundle.acceptance_cases)


def test_checked_in_foundation_governance_assets_load_as_typed_objects() -> None:
    loaded_packet = lp_packet.hala_lp_load_foundation_packet()
    loaded_bundle = lp_packet.hala_lp_load_foundation_bundle()
    loaded_bridge_plan = lp_packet.hala_lp_load_external_bridge_plan()
    loaded_readiness = lp_packet.hala_lp_load_first_usable_readiness_report()

    assert loaded_packet.to_dict() == lp_packet.hala_lp_foundation_packet().to_dict()
    assert loaded_bundle.to_dict() == lp_packet.hala_lp_foundation_bundle().to_dict()
    assert loaded_bridge_plan.to_dict() == lp_packet.hala_lp_external_bridge_plan().to_dict()
    assert (
        loaded_readiness.to_dict()
        == lp_packet.hala_lp_first_usable_readiness_report().to_dict()
    )
    assert loaded_bundle.foundation_packet.to_dict() == loaded_packet.to_dict()
    assert (
        loaded_bundle.acceptance_report.to_dict()
        == lp_packet.hala_lp_acceptance_report().to_dict()
    )
    assert (
        loaded_bundle.workspace_entry.to_dict()
        == lp_packet.hala_lp_workspace_entry().to_dict()
    )


def test_checked_in_frozen_asset_typed_loaders_support_alias_paths_and_indexes() -> None:
    packet_from_alias = hala_lp_load_frozen_asset_by_relative_path("foundation_packet.json")
    packet_from_canonical = hala_lp_load_frozen_asset_by_relative_path(
        Path(HALA_LP_FOUNDATION_ASSET_PATH) / "packet.json"
    )
    formal_objects = hala_lp_load_formal_frozen_asset("formal_objects_catalog")
    capability_contract_catalogs = hala_lp_load_frozen_assets_by_logical_id(
        "capability_contracts"
    )

    assert packet_from_alias is not None
    assert packet_from_canonical is not None
    assert formal_objects is not None
    assert packet_from_alias.to_dict() == hala_lp_foundation_packet().to_dict()
    assert packet_from_canonical.to_dict() == hala_lp_foundation_packet().to_dict()
    assert tuple(item.to_dict() for item in formal_objects) == tuple(
        item.to_dict() for item in lp_packet.hala_lp_formal_objects()
    )
    assert len(capability_contract_catalogs) == 1
    assert tuple(item.to_dict() for item in capability_contract_catalogs[0]) == tuple(
        item.to_dict() for item in hala_lp_capability_contracts()
    )


def test_checked_in_frozen_asset_relative_path_helpers_support_alias_paths() -> None:
    packet_asset_alias = hala_lp_formal_frozen_asset_by_relative_path("foundation_packet.json")
    packet_asset_canonical = hala_lp_formal_frozen_asset_by_relative_path(
        Path(HALA_LP_FOUNDATION_ASSET_PATH) / "packet.json"
    )
    report_json_alias = lp_packet.hala_lp_formal_frozen_asset_json_by_relative_path(
        "acceptance_report.json"
    )
    report_json_canonical = lp_packet.hala_lp_frozen_asset_json_by_relative_path(
        Path(HALA_LP_ACCEPTANCE_REPORT_ASSET_PATH) / "report.json"
    )

    assert packet_asset_alias is not None
    assert packet_asset_canonical is not None
    assert packet_asset_alias == packet_asset_canonical
    assert packet_asset_alias.logical_asset_id == "foundation_packet"
    assert packet_asset_alias.relative_path == f"{HALA_LP_FOUNDATION_ASSET_PATH}/packet.json"

    assert report_json_alias is not None
    assert report_json_canonical is not None
    assert json.loads(report_json_alias) == json.loads(report_json_canonical)
    assert json.loads(report_json_alias)["report_id"] == hala_lp_acceptance_report().report_id


def test_checked_in_frozen_asset_logical_id_json_helpers_return_all_matches() -> None:
    formal_jsons = lp_packet.hala_lp_formal_frozen_asset_jsons_by_logical_id("lp_model_object")
    compat_jsons = hala_lp_frozen_asset_jsons_by_logical_id("lp_model_object")
    model_assets = hala_lp_frozen_assets_by_logical_id("lp_model_object")
    loaded_models = hala_lp_load_frozen_assets_by_logical_id("lp_model_object")

    assert formal_jsons == compat_jsons
    assert len(formal_jsons) == len(model_assets) == len(loaded_models)
    assert len(formal_jsons) >= 2
    assert model_assets[0].relative_path == f"{HALA_LP_MODEL_ASSET_PATH}/object.json"
    assert tuple(json.loads(payload) for payload in formal_jsons) == tuple(
        model.to_dict() for model in loaded_models
    )


def test_checked_in_frozen_asset_typed_loaders_decode_formal_result_packs() -> None:
    reference_case = hala_lp_foundation_bundle().acceptance_cases[0]

    loaded_model = hala_lp_load_frozen_asset_by_relative_path(
        Path(HALA_LP_MODEL_ASSET_PATH) / "object.json"
    )
    loaded_archive = hala_lp_load_frozen_asset_by_relative_path(
        Path(HALA_LP_ARCHIVE_ASSET_PATH) / "archive.json"
    )
    loaded_basis = hala_lp_load_frozen_asset_by_relative_path(
        Path(HALA_LP_BASIS_ASSET_PATH) / "record.json"
    )
    loaded_optimality = hala_lp_load_frozen_asset_by_relative_path(
        Path(HALA_LP_OPTIMALITY_ASSET_PATH) / "report.json"
    )
    loaded_result = hala_lp_load_frozen_asset_by_relative_path(
        Path(HALA_LP_RESULT_ASSET_PATH) / "bundle.json"
    )
    loaded_log = hala_lp_load_frozen_asset_by_relative_path(
        Path(HALA_LP_LOG_ASSET_PATH) / "bundle.json"
    )

    assert loaded_model is not None
    assert loaded_archive is not None
    assert loaded_basis is not None
    assert loaded_optimality is not None
    assert loaded_result is not None
    assert loaded_log is not None
    assert loaded_model.to_dict() == reference_case.sample.model.to_dict()
    assert loaded_archive.to_dict() == reference_case.sample.model.constraint_archive.to_dict()
    assert loaded_basis.to_dict() == reference_case.result.basis_record.to_dict()
    assert loaded_optimality.to_dict() == reference_case.result.optimality_report.to_dict()
    assert loaded_result.to_dict() == reference_case.result.to_dict()
    assert loaded_log.to_dict() == reference_case.log_bundle.to_dict()


@pytest.mark.parametrize(
    ("model", "expected_constraint_status"),
    [
        pytest.param(
            hala_lp_model_object_create(
                objective=(-1.0,),
                constraint_matrix=((1.0,),),
                constraint_lower=(-math.inf,),
                constraint_upper=(2.0,),
                constraint_types=("le",),
                bounds=((0.0, None),),
                model_name="lp_python_basis_le_sample",
            ),
            ("at_upper",),
            id="le-upper-active",
        ),
        pytest.param(
            hala_lp_model_object_create(
                objective=(-1.0,),
                constraint_matrix=((1.0,),),
                constraint_lower=(1.0,),
                constraint_upper=(3.0,),
                constraint_types=("range",),
                bounds=((0.0, None),),
                model_name="lp_python_basis_range_upper_sample",
            ),
            ("at_upper",),
            id="range-upper-active",
        ),
        pytest.param(
            hala_lp_model_object_create(
                objective=(-1.0,),
                constraint_matrix=((1.0,),),
                constraint_lower=(2.0,),
                constraint_upper=(2.0,),
                constraint_types=("eq",),
                bounds=((0.0, None),),
                model_name="lp_python_basis_eq_sample",
            ),
            ("fixed",),
            id="eq-fixed",
        ),
    ],
)
def test_python_workflow_basis_record_tracks_constraint_status(
    model, expected_constraint_status
) -> None:
    result, _ = lp_packet.hala_lp_run_workflow(model, runtime_observed=False)

    assert result.status == "HALA_OPTIM_CONVERGED"
    assert result.basis_record.constraint_status == expected_constraint_status


def test_checked_in_acceptance_case_can_be_replayed_as_formal_input() -> None:
    loaded_case = lp_packet.hala_lp_load_acceptance_case_bundle("lp_teaching_sample")
    replayed_case = lp_packet.hala_lp_replay_acceptance_case("lp_teaching_sample")

    assert replayed_case.case_id == loaded_case.case_id
    assert replayed_case.sample.to_dict() == loaded_case.sample.to_dict()
    assert replayed_case.result.status == loaded_case.result.status
    assert replayed_case.result.objective_value == pytest.approx(loaded_case.result.objective_value)
    assert np.allclose(replayed_case.result.solution, loaded_case.result.solution)
    assert replayed_case.log_bundle.model_name == loaded_case.log_bundle.model_name
    assert replayed_case.acceptance.passed
    assert (
        replayed_case.acceptance.objective_error
        <= loaded_case.sample.thresholds.max_objective_error
    )
    assert (
        replayed_case.acceptance.solution_error
        <= loaded_case.sample.thresholds.max_solution_error
    )


def test_replay_acceptance_case_preserves_frozen_sparse_routing_when_native_bridge_is_ready(
    monkeypatch,
) -> None:
    monkeypatch.setattr(lp_packet, "_lp_native_bridge_ready", lambda: True)

    loaded_case = lp_packet.hala_lp_load_acceptance_case_bundle(
        "lp_sparse_load_regression_sample"
    )
    replayed_case = lp_packet.hala_lp_replay_acceptance_case(
        "lp_sparse_load_regression_sample"
    )

    assert replayed_case.result.solver_profile.to_dict() == loaded_case.result.solver_profile.to_dict()
    assert replayed_case.result.status == loaded_case.result.status
    assert replayed_case.result.objective_value == pytest.approx(loaded_case.result.objective_value)
    assert np.allclose(replayed_case.result.solution, loaded_case.result.solution)


def _sparse_text_io_model():
    archive = hala_lp_constraint_matrix_archive_create_sparse(
        shape=(2, 3),
        row_ptr=(0, 2, 4),
        col_idx=(0, 2, 0, 1),
        nonzero_values=(1.0, 3.0, 2.5, -4.0),
        row_names=("balance", "capacity"),
        column_names=("x0", "x1", "x2"),
    )
    return hala_lp_model_object_create(
        objective=(4.0, -1.0, 2.0),
        constraint_archive=archive,
        constraint_lower=(1.0, -math.inf),
        constraint_upper=(1.0, 5.0),
        constraint_types=("eq", "le"),
        bounds=((0.0, None), (None, 6.0), (0.0, None)),
        objective_sense="min",
        objective_offset=0.25,
        model_name="lp_sparse_text_sample",
    )


def _empty_sparse_text_io_model():
    archive = hala_lp_constraint_matrix_archive_create_sparse(
        shape=(2, 3),
        row_ptr=(0, 0, 0),
        col_idx=(),
        nonzero_values=(),
        row_names=("balance", "capacity"),
        column_names=("x0", "x1", "x2"),
    )
    return hala_lp_model_object_create(
        objective=(1.0, -2.0, 0.5),
        constraint_archive=archive,
        constraint_lower=(0.0, -math.inf),
        constraint_upper=(0.0, 4.0),
        constraint_types=("eq", "le"),
        bounds=((0.0, 5.0), (0.0, None), (None, None)),
        objective_sense="max",
        objective_offset=-0.5,
        model_name="lp_empty_sparse_text_sample",
    )


def _dense_text_io_model():
    return hala_lp_model_object_create(
        objective=(1.5, -2.0, 0.5),
        constraint_matrix=((1.0, 0.0, 2.0), (-1.0, 3.0, 0.0)),
        constraint_lower=(-math.inf, 4.0),
        constraint_upper=(5.0, 4.0),
        constraint_types=("le", "eq"),
        bounds=((0.0, 6.0), (-2.0, None), (0.0, None)),
        objective_sense="max",
        objective_offset=-1.25,
        model_name="lp_dense_text_sample",
        variable_names=("x0", "x1", "x2"),
        constraint_names=("demand", "balance"),
    )


@pytest.mark.parametrize(
    ("writer", "reader", "filename"),
    [
        pytest.param(hala_lp_write_lp_format, hala_lp_read_lp_format, "sparse.lp", id="lp"),
        pytest.param(hala_lp_write_mps, hala_lp_read_mps, "sparse.mps", id="mps"),
    ],
)
def test_sparse_text_round_trip_preserves_csr_archive(writer, reader, filename, tmp_path) -> None:
    model = _sparse_text_io_model()
    path = tmp_path / filename

    writer(path, model)
    loaded = reader(path)

    assert "STORAGE_KIND sparse_csr" in path.read_text(encoding="utf-8")
    assert loaded.objective == model.objective
    assert loaded.constraint_types == model.constraint_types
    assert loaded.constraint_archive.storage_kind == model.constraint_archive.storage_kind
    assert loaded.constraint_archive.row_ptr == model.constraint_archive.row_ptr
    assert loaded.constraint_archive.col_idx == model.constraint_archive.col_idx
    assert loaded.constraint_archive.nonzero_values == model.constraint_archive.nonzero_values


@pytest.mark.parametrize(
    ("writer", "reader", "filename"),
    [
        pytest.param(hala_lp_write_lp_format, hala_lp_read_lp_format, "empty-sparse.lp", id="lp"),
        pytest.param(hala_lp_write_mps, hala_lp_read_mps, "empty-sparse.mps", id="mps"),
    ],
)
def test_empty_sparse_text_round_trip_preserves_csr_archive(
    writer, reader, filename, tmp_path
) -> None:
    model = _empty_sparse_text_io_model()
    path = tmp_path / filename

    writer(path, model)
    loaded = reader(path)

    assert "STORAGE_KIND sparse_csr" in path.read_text(encoding="utf-8")
    assert loaded.objective == model.objective
    assert loaded.objective_sense == model.objective_sense
    assert loaded.objective_offset == model.objective_offset
    assert loaded.constraint_types == model.constraint_types
    assert loaded.constraint_archive.storage_kind == model.constraint_archive.storage_kind
    assert loaded.constraint_archive.row_ptr == model.constraint_archive.row_ptr
    assert loaded.constraint_archive.col_idx == model.constraint_archive.col_idx
    assert loaded.constraint_archive.nonzero_values == model.constraint_archive.nonzero_values


def _empty_sparse_native_handle():
    n_vars = 3
    n_rows = 2
    objective = (ctypes.c_double * n_vars)()
    lower_bounds = (ctypes.c_double * n_vars)()
    upper_bounds = (ctypes.c_double * n_vars)()
    row_lower = (ctypes.c_double * n_rows)()
    row_upper = (ctypes.c_double * n_rows)()
    con_types = (ctypes.c_int32 * n_rows)()
    row_ptr = (ctypes.c_int64 * (n_rows + 1))(0, 0, 0)
    csr = lp_packet._C_HalaSparseCsr(
        nrows=n_rows,
        ncols=n_vars,
        nnz=0,
        row_ptr=ctypes.cast(row_ptr, ctypes.POINTER(ctypes.c_int64)),
        col_idx=ctypes.POINTER(ctypes.c_int64)(),
        values=ctypes.POINTER(ctypes.c_double)(),
    )
    csr_pointer = ctypes.pointer(csr)
    model = lp_packet._C_HalaLpModel(
        n=n_vars,
        m=n_rows,
        c=ctypes.cast(objective, ctypes.POINTER(ctypes.c_double)),
        obj_offset=0.0,
        sense=1,
        A=ctypes.POINTER(ctypes.c_double)(),
        A_sparse=csr_pointer,
        b_lower=ctypes.cast(row_lower, ctypes.POINTER(ctypes.c_double)),
        b_upper=ctypes.cast(row_upper, ctypes.POINTER(ctypes.c_double)),
        con_types=ctypes.cast(con_types, ctypes.POINTER(ctypes.c_int32)),
        lb=ctypes.cast(lower_bounds, ctypes.POINTER(ctypes.c_double)),
        ub=ctypes.cast(upper_bounds, ctypes.POINTER(ctypes.c_double)),
        var_names=ctypes.POINTER(ctypes.c_char_p)(),
        con_names=ctypes.POINTER(ctypes.c_char_p)(),
        model_name=None,
        _pool=None,
    )
    handle = ctypes.pointer(model)
    keepalive = {
        "objective": objective,
        "lower_bounds": lower_bounds,
        "upper_bounds": upper_bounds,
        "row_lower": row_lower,
        "row_upper": row_upper,
        "con_types": con_types,
        "row_ptr": row_ptr,
        "csr": csr,
        "csr_pointer": csr_pointer,
        "model": model,
    }
    return handle, keepalive


def test_fill_native_model_accepts_empty_sparse_archive(monkeypatch) -> None:
    model = _empty_sparse_text_io_model()
    handle, keepalive = _empty_sparse_native_handle()

    monkeypatch.setattr(lp_packet, "_load_native_name_metadata", lambda *_args: True)
    loaded_names = lp_packet._fill_native_model(object(), handle, model)

    assert loaded_names is True
    assert tuple(np.ctypeslib.as_array(handle.contents.c, shape=(3,))) == model.objective
    assert tuple(keepalive["row_ptr"]) == model.constraint_archive.row_ptr
    assert handle.contents.A_sparse.contents.nnz == 0


def test_native_constraint_archive_reads_empty_sparse_archive() -> None:
    handle, _keepalive = _empty_sparse_native_handle()

    archive = lp_packet._native_constraint_archive(handle)

    assert archive.storage_kind == HALA_LP_SPARSE_CSR_STORAGE_KIND
    assert (archive.n_rows, archive.n_cols) == (2, 3)
    assert archive.row_ptr == (0, 0, 0)
    assert archive.col_idx == ()
    assert archive.nonzero_values == ()


@pytest.mark.parametrize(
    ("writer", "native_reader", "filename"),
    [
        pytest.param(hala_lp_write_lp_format, "hala_lp_read_lp_format", "native-sparse.lp", id="lp"),
        pytest.param(hala_lp_write_mps, "hala_lp_read_mps", "native-sparse.mps", id="mps"),
    ],
)
def test_native_sparse_text_reader_preserves_csr_archive(
    writer, native_reader, filename, tmp_path
) -> None:
    model = _sparse_text_io_model()
    path = tmp_path / filename

    writer(path, model)
    loaded = lp_packet._native_read_lp_text_format(path, native_reader)
    if loaded is None:
        pytest.skip("native LP frozen bridge is unavailable for sparse text import parity")

    assert loaded.objective == model.objective
    assert loaded.constraint_types == model.constraint_types
    assert loaded.constraint_archive.storage_kind == model.constraint_archive.storage_kind
    assert loaded.constraint_archive.row_ptr == model.constraint_archive.row_ptr
    assert loaded.constraint_archive.col_idx == model.constraint_archive.col_idx
    assert loaded.constraint_archive.nonzero_values == model.constraint_archive.nonzero_values


def _native_text_read_status_or_skip(path: Path, native_reader: str) -> tuple[int, bool]:
    lib = lp_packet._configure_lp_native_exports()
    if lib is None:
        pytest.skip("native LP frozen bridge is unavailable for strict text import checks")

    export = lp_packet._native_optional_export(lib, native_reader)
    if export is None:
        pytest.skip(f"native LP frozen bridge does not export {native_reader}")

    path_bytes = lp_packet._native_text_io_path_bytes(path)
    if path_bytes is None:
        pytest.skip("native LP frozen bridge cannot encode this text IO path")

    export.argtypes = [ctypes.c_char_p, ctypes.POINTER(ctypes.POINTER(lp_packet._C_HalaLpModel))]
    export.restype = ctypes.c_int32

    handle = ctypes.POINTER(lp_packet._C_HalaLpModel)()
    status_code = int(export(path_bytes, ctypes.byref(handle)))
    loaded_model = bool(handle)
    if handle:
        lp_packet._free_native_model(lib, handle)
    return status_code, loaded_model


def _mutate_lp_text(path: Path, mutator) -> None:
    lines = path.read_text(encoding="utf-8").splitlines()
    mutator(lines)
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def _insert_unknown_token(lines: list[str]) -> None:
    lines.insert(lines.index("END"), "UNKNOWN_TOKEN 1")


def _drop_variable_name(lines: list[str]) -> None:
    for index, line in enumerate(lines):
        if line.startswith("VAR_NAMES "):
            lines[index] = "VAR_NAMES x0"
            return
    raise AssertionError("VAR_NAMES line not found")


def _remove_last_row(lines: list[str]) -> None:
    for index in range(len(lines) - 1, -1, -1):
        if lines[index].startswith("ROW "):
            lines.pop(index)
            return
    raise AssertionError("ROW line not found")


def _duplicate_first_row(lines: list[str]) -> None:
    for index, line in enumerate(lines):
        if line.startswith("ROW "):
            lines.insert(index + 1, line)
            return
    raise AssertionError("ROW line not found")


def _append_extra_row_coefficient(lines: list[str]) -> None:
    for index, line in enumerate(lines):
        if line.startswith("ROW "):
            lines[index] = f"{line} 9"
            return
    raise AssertionError("ROW line not found")


def _make_sparse_csr_noncanonical(lines: list[str]) -> None:
    for index, line in enumerate(lines):
        if line.startswith("CSR_COL_IDX "):
            lines[index] = "CSR_COL_IDX 2 0 0 1"
        elif line.startswith("CSR_VALUES "):
            lines[index] = "CSR_VALUES 3 1 2.5 -4"


@pytest.mark.parametrize(
    ("model_factory", "mutator"),
    [
        pytest.param(_dense_text_io_model, _insert_unknown_token, id="unknown-token"),
        pytest.param(_dense_text_io_model, _drop_variable_name, id="var-name-count"),
        pytest.param(_dense_text_io_model, _remove_last_row, id="missing-row"),
        pytest.param(_dense_text_io_model, _duplicate_first_row, id="duplicate-row"),
        pytest.param(_dense_text_io_model, _append_extra_row_coefficient, id="row-coeff-count"),
        pytest.param(_sparse_text_io_model, _make_sparse_csr_noncanonical, id="noncanonical-csr"),
    ],
)
def test_native_text_reader_rejects_frozen_contract_breaks(
    model_factory, mutator, tmp_path
) -> None:
    path = tmp_path / "invalid-native.lp"
    hala_lp_write_lp_format(path, model_factory())
    _mutate_lp_text(path, mutator)

    status_code, loaded_model = _native_text_read_status_or_skip(path, "hala_lp_read_lp_format")

    assert not lp_packet._native_status_ok(status_code)
    assert loaded_model is False


def test_sparse_text_writer_allows_native_bridge_path(monkeypatch, tmp_path) -> None:
    model = _sparse_text_io_model()
    path = tmp_path / "native-sparse.lp"

    class _FakeNativeExport:
        def __init__(self) -> None:
            self.argtypes = None
            self.restype = None
            self.calls = []

        def __call__(self, raw_path, handle) -> int:
            target = Path(bytes(raw_path).decode("utf-8"))
            target.write_text("native sparse export\n", encoding="utf-8")
            self.calls.append((target, handle))
            return 0

    fake_export = _FakeNativeExport()
    fake_handle = object()

    monkeypatch.setattr(lp_packet, "_build_native_model", lambda _model: (object(), fake_handle, True))
    monkeypatch.setattr(lp_packet, "_native_optional_export", lambda _lib, _name: fake_export)
    monkeypatch.setattr(lp_packet, "_free_native_model", lambda _lib, _handle: None)
    monkeypatch.setattr(
        lp_packet,
        "_native_text_io_path_bytes",
        lambda target: str(target).encode("utf-8"),
    )

    written = lp_packet._native_write_lp_text_format(path, model, "hala_lp_write_lp_format")

    assert written == path
    assert fake_export.calls == [(path, fake_handle)]
    assert path.read_text(encoding="utf-8") == "native sparse export\n"


@pytest.mark.parametrize(
    ("signature", "self_test_result", "reason_fragment"),
    [
        pytest.param(
            "hala.optim.lp.freeze.v1/native-bridge-selftest-stale",
            1,
            "did not match the frozen bridge signature",
            id="signature-mismatch",
        ),
        pytest.param(
            lp_packet.HALA_LP_NATIVE_BRIDGE_SIGNATURE,
            0,
            "failed the frozen regression self-test",
            id="self-test-failure",
        ),
    ],
)
def test_native_bridge_gate_rejects_stale_signature_or_self_test_failure(
    monkeypatch, signature, self_test_result, reason_fragment
) -> None:
    class _FakeNativeExport:
        def __init__(self, result) -> None:
            self.argtypes = None
            self.restype = None
            self._result = result

        def __call__(self, *_args):
            return self._result

    class _FakeNativeLib:
        def __init__(self) -> None:
            self.hala_lp_model_create = _FakeNativeExport(None)
            self.hala_lp_model_create_sparse = _FakeNativeExport(None)
            self.hala_lp_model_free = _FakeNativeExport(None)
            self.hala_lp_solve = _FakeNativeExport(None)
            self.hala_lp_result_free = _FakeNativeExport(None)
            self.hala_solve_options_default = _FakeNativeExport(None)
            self.hala_lp_frozen_bridge_signature = _FakeNativeExport(signature.encode("utf-8"))
            self.hala_lp_frozen_self_test = _FakeNativeExport(self_test_result)

    monkeypatch.setattr(lp_packet, "_get_c_lib", lambda: _FakeNativeLib())
    monkeypatch.setattr(lp_packet, "_LP_NATIVE_EXPORTS_CONFIGURED", False)
    monkeypatch.setattr(lp_packet, "_LP_NATIVE_BRIDGE_FAILURE_REASON", None)

    assert lp_packet._configure_lp_native_exports() is None
    assert lp_packet._LP_NATIVE_BRIDGE_FAILURE_REASON is not None
    assert reason_fragment in lp_packet._LP_NATIVE_BRIDGE_FAILURE_REASON

    if self_test_result == 1:
        assert lp_packet.HALA_LP_NATIVE_BRIDGE_SIGNATURE in lp_packet._LP_NATIVE_BRIDGE_FAILURE_REASON
        assert signature in lp_packet._LP_NATIVE_BRIDGE_FAILURE_REASON


def _native_dual_snapshot(model):
    lib, handle, _ = lp_packet._build_native_model(model)
    if lib is None or handle is None:
        pytest.skip("native LP frozen bridge is unavailable for dual/basis regression")

    result = None
    try:
        options = lib.hala_solve_options_default()
        options.solver = lp_packet._C_HALA_SOLVER_BY_PROFILE["dual-simplex"]
        options.verbose = 0
        result = lib.hala_lp_solve(handle, ctypes.byref(options))

        n_rows = model.constraint_archive.n_rows
        duals = (
            tuple(
                float(value)
                for value in np.ctypeslib.as_array(result.base.dual_vars, shape=(n_rows,))
            )
            if result.base.dual_vars
            else ()
        )
        con_status = (
            tuple(
                lp_packet._C_HALA_BASIS_STATUS.get(int(result.basis.con_status[index]), "free")
                for index in range(n_rows)
            )
            if result.basis.con_status
            else ()
        )
        return lp_packet._native_status_name(int(result.base.status)), duals, con_status
    finally:
        if result is not None:
            lib.hala_lp_result_free(ctypes.byref(result))
        lp_packet._free_native_model(lib, handle)


@pytest.mark.parametrize(
    ("model", "expected_duals", "expected_con_status"),
    [
        pytest.param(
            hala_lp_model_object_create(
                objective=(-1.0,),
                constraint_matrix=((1.0,),),
                constraint_lower=(-math.inf,),
                constraint_upper=(2.0,),
                constraint_types=("le",),
                bounds=((0.0, None),),
                model_name="lp_native_dual_le_sample",
            ),
            (-1.0,),
            ("at_upper",),
            id="min-le-active-upper",
        ),
        pytest.param(
            hala_lp_model_object_create(
                objective=(1.0,),
                constraint_matrix=((1.0,),),
                constraint_lower=(3.0,),
                constraint_upper=(math.inf,),
                constraint_types=("ge",),
                bounds=((0.0, None),),
                model_name="lp_native_dual_ge_sample",
            ),
            (1.0,),
            ("at_lower",),
            id="min-ge-active-lower",
        ),
        pytest.param(
            hala_lp_model_object_create(
                objective=(1.0,),
                constraint_matrix=((1.0,),),
                constraint_lower=(-math.inf,),
                constraint_upper=(2.0,),
                constraint_types=("le",),
                bounds=((0.0, None),),
                objective_sense="max",
                model_name="lp_native_dual_max_sample",
            ),
            (1.0,),
            ("at_upper",),
            id="max-le-active-upper",
        ),
    ],
)
def test_native_solver_populates_dual_vars_and_constraint_status(
    model, expected_duals, expected_con_status
) -> None:
    status, duals, con_status = _native_dual_snapshot(model)

    assert status == "HALA_OPTIM_CONVERGED"
    assert duals == pytest.approx(expected_duals, abs=1e-8)
    assert con_status == expected_con_status


@pytest.mark.parametrize(
    ("writer", "reader", "filename"),
    [
        pytest.param(hala_lp_write_lp_format, hala_lp_read_lp_format, "sparse-mismatch.lp", id="lp"),
        pytest.param(hala_lp_write_mps, hala_lp_read_mps, "sparse-mismatch.mps", id="mps"),
    ],
)
def test_sparse_text_reader_rejects_row_csr_mismatch(writer, reader, filename, tmp_path) -> None:
    model = _sparse_text_io_model()
    path = tmp_path / filename

    writer(path, model)

    lines = path.read_text(encoding="utf-8").splitlines()
    for index, line in enumerate(lines):
        if line.startswith("ROW 1 "):
            parts = line.split()
            parts[-1] = "7"
            lines[index] = " ".join(parts)
            break
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")

    with pytest.raises(ValueError, match="ROW coefficients disagree with CSR payload"):
        reader(path)


@pytest.mark.parametrize(
    ("writer", "reader", "filename"),
    [
        pytest.param(
            hala_lp_write_lp_format,
            hala_lp_read_lp_format,
            "sparse-noncanonical.lp",
            id="lp",
        ),
        pytest.param(
            hala_lp_write_mps,
            hala_lp_read_mps,
            "sparse-noncanonical.mps",
            id="mps",
        ),
    ],
)
def test_sparse_text_reader_rejects_noncanonical_csr_column_order(
    writer, reader, filename, tmp_path
) -> None:
    model = _sparse_text_io_model()
    path = tmp_path / filename

    writer(path, model)

    lines = path.read_text(encoding="utf-8").splitlines()
    for index, line in enumerate(lines):
        if line.startswith("CSR_COL_IDX "):
            lines[index] = "CSR_COL_IDX 2 0 0 1"
        elif line.startswith("CSR_VALUES "):
            lines[index] = "CSR_VALUES 3 1 2.5 -4"
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")

    with pytest.raises(ValueError, match="strictly increasing"):
        reader(path)


def test_regression_sample_loader_rejects_noncanonical_sparse_archive(tmp_path) -> None:
    source_root = lp_packet.hala_lp_checked_in_asset_root()
    relative_path = (
        Path(lp_packet.HALA_LP_SAMPLE_ASSET_ROOT)
        / "lp_sparse_load_regression_sample"
        / "sample.json"
    )
    target_path = tmp_path / relative_path
    target_path.parent.mkdir(parents=True, exist_ok=True)

    payload = json.loads((source_root / relative_path).read_text(encoding="utf-8"))
    archive = payload["model"]["constraint_archive"]
    archive["col_idx"] = [2, 1, 0, 1, 2]
    archive["nonzero_values"] = [1.0, 1.0, 1.0, 1.0, 1.0]

    target_path.write_text(json.dumps(payload, ensure_ascii=False, indent=2), encoding="utf-8")

    with pytest.raises(ValueError, match="strictly increasing"):
        lp_packet.hala_lp_load_regression_sample(
            "lp_sparse_load_regression_sample",
            asset_root=tmp_path,
        )


@pytest.mark.parametrize(
    ("writer", "reader", "filename"),
    [
        pytest.param(hala_lp_write_lp_format, hala_lp_read_lp_format, "dense.lp", id="lp"),
        pytest.param(hala_lp_write_mps, hala_lp_read_mps, "dense.mps", id="mps"),
    ],
)
def test_dense_text_round_trip_uses_strict_python_reader(
    writer, reader, filename, tmp_path, monkeypatch
) -> None:
    model = _dense_text_io_model()
    path = tmp_path / filename

    writer(path, model)
    text = path.read_text(encoding="utf-8")

    def fail_native_bridge():
        raise AssertionError("public LP text readers should stay on the frozen Python parser")

    monkeypatch.setattr(lp_packet, "_configure_lp_native_exports", fail_native_bridge)
    loaded = reader(path)

    assert f"NAME {model.model_name}" in text
    assert f"OBJ_OFFSET {model.objective_offset}" in text
    assert "VAR_NAMES x0 x1 x2" in text
    assert "CON_NAMES demand balance" in text
    assert "STORAGE_KIND sparse_csr" not in text
    assert loaded.objective == model.objective
    assert loaded.model_name == model.model_name
    assert loaded.objective_sense == model.objective_sense
    assert loaded.objective_offset == model.objective_offset
    assert loaded.variable_names == model.variable_names
    assert loaded.constraint_archive.row_names == model.constraint_archive.row_names
    assert loaded.lower_bounds == model.lower_bounds
    assert loaded.upper_bounds == model.upper_bounds
    assert loaded.constraint_types == model.constraint_types
    assert loaded.constraint_lower == model.constraint_lower
    assert loaded.constraint_upper == model.constraint_upper
    assert loaded.constraint_archive.storage_kind == HALA_LP_DENSE_STORAGE_KIND


@pytest.mark.parametrize(
    ("writer", "reader", "filename"),
    [
        pytest.param(hala_lp_write_lp_format, hala_lp_read_lp_format, "dense-name-mismatch.lp", id="lp"),
        pytest.param(hala_lp_write_mps, hala_lp_read_mps, "dense-name-mismatch.mps", id="mps"),
    ],
)
def test_dense_text_reader_rejects_variable_name_count_mismatch(
    writer, reader, filename, tmp_path
) -> None:
    model = _dense_text_io_model()
    path = tmp_path / filename

    writer(path, model)

    lines = path.read_text(encoding="utf-8").splitlines()
    for index, line in enumerate(lines):
        if line.startswith("VAR_NAMES "):
            lines[index] = "VAR_NAMES x0 x1"
            break
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")

    with pytest.raises(ValueError, match="variable name count mismatch"):
        reader(path)


@pytest.mark.parametrize(
    ("writer", "reader", "filename"),
    [
        pytest.param(hala_lp_write_lp_format, hala_lp_read_lp_format, "dense-unknown-token.lp", id="lp"),
        pytest.param(hala_lp_write_mps, hala_lp_read_mps, "dense-unknown-token.mps", id="mps"),
    ],
)
def test_dense_text_reader_rejects_unknown_tokens(writer, reader, filename, tmp_path) -> None:
    model = _dense_text_io_model()
    path = tmp_path / filename

    writer(path, model)

    lines = path.read_text(encoding="utf-8").splitlines()
    end_index = lines.index("END")
    lines.insert(end_index, "UNKNOWN_TOKEN 1")
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")

    with pytest.raises(ValueError, match="unsupported LP text token: UNKNOWN_TOKEN"):
        reader(path)
