import json
import tempfile
from pathlib import Path
from typing import Any

import hala.numeric.float_model as _float_model_module

from hala.numeric import (
    FloatModelAlgorithmErrorBudgetingEntry,
    FloatModelAssetStatus,
    FloatModelFormalObjectEnvelope,
    FloatModelInputUnitNormalizationEntry,
    FloatModelPrecisionPolicyConfirmationEntry,
    PrecisionFamilyName,
    ReferenceCompareRequest,
    RoundingMode,
    error_stability_repro_sample,
    error_stability_repro_sample_document,
    execute_reference_compare_batch,
    exception_flag_record,
    exception_flag_record_document,
    float_model_acceptance_cases,
    float_model_acceptance_cases_document,
    float_model_acceptance_metrics,
    float_model_acceptance_metrics_document,
    float_model_live_acceptance_metrics,
    float_model_live_acceptance_metrics_document,
    float_model_acceptance_report,
    float_model_live_acceptance_report,
    float_model_acceptance_report_document,
    float_model_live_acceptance_report_document,
    float_model_acceptance_gates,
    float_model_acceptance_gates_document,
    float_model_acceptance_thresholds,
    float_model_acceptance_thresholds_document,
    float_model_document,
    float_model_document_asset_path,
    float_model_document_asset_paths,
    float_model_document_read,
    float_model_document_status,
    float_model_write_foundation_document,
    float_model_write_foundation_documents,
    float_model_algorithm_error_budgeting_entry,
    float_model_algorithm_error_budgeting_entry_document,
    float_model_live_algorithm_error_budgeting_entry_document,
    float_model_live_algorithm_error_budgeting_entry,
    float_model_asset_document,
    float_model_asset_document_read,
    float_model_asset_status,
    float_model_bridge_plan_document,
    float_model_bridge_plans,
    float_model_bridge_plans_document,
    float_model_capability_boundaries,
    float_model_capability_boundaries_document,
    float_model_foundation_asset_document,
    float_model_foundation_contract_document,
    float_model_foundation_packet,
    float_model_hardware_paths,
    float_model_hardware_paths_document,
    float_model_hardware_profile_document,
    float_model_asset_sync_report,
    float_model_asset_sync_report_document,
    float_model_asset_documents,
    float_model_asset_paths,
    float_model_delivery_checklist,
    float_model_delivery_checklist_document,
    float_model_delivery_manifest_document,
    float_model_diagnostic_cache_pack_document,
    float_model_diagnostic_snapshot,
    float_model_diagnostic_snapshot_document,
    float_model_live_diagnostic_snapshot,
    float_model_live_diagnostic_snapshot_document,
    float_model_exception_flag_record_batch_replay,
    float_model_exception_flag_record_batch_replay_document,
    float_model_live_exception_flag_record_batch_replay,
    float_model_live_exception_flag_record_batch_replay_document,
    float_model_external_reference_policy_document,
    float_model_foundation_backflow_targets_document,
    float_model_formal_object_catalog_document,
    float_model_formal_object_envelope,
    float_model_formal_object_envelope_document,
    float_model_formal_object_envelopes,
    float_model_formal_object_envelopes_document,
    float_model_formal_objects,
    float_model_input_unit_normalization_entry,
    float_model_input_unit_normalization_entry_document,
    float_model_live_input_unit_normalization_entry_document,
    float_model_live_input_unit_normalization_entry,
    float_model_input_unit_normalization_sample,
    float_model_input_unit_normalization_sample_document,
    float_model_live_alignment,
    float_model_live_alignment_document,
    float_model_internal_validation_sample_catalog_document,
    float_model_formal_object_semantics,
    float_model_formal_object_semantics_document,
    float_model_native_alignment,
    float_model_native_alignment_document,
    float_model_public_sample_catalog_document,
    float_model_relationship_matrix,
    float_model_relationship_matrix_document,
    float_model_precision_policy_confirmation_entry,
    float_model_precision_policy_confirmation_entry_document,
    float_model_live_precision_policy_confirmation_entry_document,
    float_model_live_precision_policy_confirmation_entry,
    float_model_reference_compare_batch_validation,
    float_model_reference_compare_batch_validation_document,
    float_model_live_reference_compare_batch_validation,
    float_model_live_reference_compare_batch_validation_document,
    float_model_shared_foundation_dependencies_document,
    float_model_stage_commitments,
    float_model_stage_commitments_document,
    float_model_result_object_pack_document,
    float_model_template_asset_catalog_document,
    float_model_template_bundle_document,
    float_model_write_foundation_asset_document,
    float_model_write_foundation_assets,
    float_model_workspace_entry_document,
    float_model_teaching_sample,
    float_model_teaching_sample_document,
    float_model_warning_snapshot,
    float_model_live_warning_snapshot,
    float_model_warning_snapshot_document,
    float_model_live_warning_snapshot_document,
    float_model_whole_machine_routes_document,
    float_model_workflow_contracts,
    float_model_workflow_contracts_document,
    native_wide_precision_descriptors,
    native_wide_precision_descriptors_document,
    precision_family_declaration,
    precision_family_declaration_document,
    reference_compare_batch_document,
    reference_comparison_archive,
    reference_comparison_archive_document,
    reference_comparison_archive_f128_qd,
    reference_comparison_archive_f128_qd_document,
    reference_comparison_archive_f80_dd,
    reference_comparison_archive_f80_dd_document,
    rounding_mode_snapshot,
    rounding_mode_snapshot_document,
)


def test_float_model_precision_policy_confirmation_entry_type_exports_through_numeric_facade() -> None:
    entry = float_model_precision_policy_confirmation_entry(use_runtime_probe=False)

    assert isinstance(entry, FloatModelPrecisionPolicyConfirmationEntry)
    assert entry.workflow_id == "precision_policy_confirmation"


def test_float_model_input_unit_normalization_entry_type_exports_through_numeric_facade() -> None:
    entry = float_model_input_unit_normalization_entry(use_runtime_probe=False)

    assert isinstance(entry, FloatModelInputUnitNormalizationEntry)
    assert entry.workflow_id == "input_unit_normalization"


def test_float_model_formal_object_envelope_exports_through_numeric_facade() -> None:
    envelope = float_model_formal_object_envelope("rounding_mode_snapshot")
    document = float_model_formal_object_envelope_document("rounding_mode_snapshot")
    envelopes = float_model_formal_object_envelopes()
    envelope_documents = float_model_formal_object_envelopes_document()

    assert isinstance(envelope, FloatModelFormalObjectEnvelope)
    assert document == envelope.to_dict()
    assert tuple(item.object_id for item in envelopes) == (
        "precision_family_declaration",
        "rounding_mode_snapshot",
        "exception_flag_record",
        "reference_comparison_archive",
    )
    assert envelope_documents == tuple(item.to_dict() for item in envelopes)
    assert envelope.result_object_pack_id == "float_model_result_object_pack"
    assert envelope.diagnostic_cache_pack_id == "float_model_diagnostic_cache_pack"
    assert envelope.workspace_entry_id == "workspace_entry.numeric_float_model"
    assert set(envelope.workspace_entry_routes) == {
        "desktop_shell.workspace",
        "task_scheduler",
        "project_space",
    }
    assert "precision_policy_confirmation" in envelope.workflow_bindings


def test_float_model_asset_sync_report_document_exports_frozen_asset_status() -> None:
    report = float_model_asset_sync_report()
    document = float_model_asset_sync_report_document()

    assert document["root_path"] == report.root_path
    assert document["checked_assets"] == report.checked_assets
    assert document["in_sync"] is report.in_sync
    assert document["missing_assets"] == list(report.missing_assets)
    assert document["drifted_assets"] == list(report.drifted_assets)
    assert {status["asset_path"] for status in document["asset_statuses"]} == {
        status.asset_path for status in report.asset_statuses
    }
    assert document["diagnostics"][0]["code"] == report.diagnostics[0].code


def test_float_model_readonly_asset_helpers_accept_positional_packet_overload() -> None:
    packet = float_model_foundation_packet()
    foundation_asset_path = "rsrc/hala-numeric/assets/float_model_foundation_freeze.json"
    workspace_key = packet.workspace_entry.entry_id

    report = float_model_asset_sync_report(packet)
    report_document = float_model_asset_sync_report_document(packet)
    foundation_status = float_model_asset_status(foundation_asset_path, packet)
    workspace_status = float_model_document_status(workspace_key, packet)

    assert report.in_sync is True
    assert report_document["in_sync"] is True
    assert foundation_status is not None
    assert workspace_status is not None
    assert foundation_status.in_sync is True
    assert workspace_status.in_sync is True
    assert json.loads(float_model_asset_document_read(foundation_asset_path, packet)) == (
        float_model_asset_document(foundation_asset_path, packet)
    )
    assert json.loads(float_model_document_read(workspace_key, packet)) == (
        float_model_workspace_entry_document(packet)
    )

    try:
        float_model_asset_sync_report(packet, packet=packet)
    except TypeError as exc:
        assert "either a positional packet or packet=" in str(exc)
    else:
        raise AssertionError("expected duplicate packet binding to raise TypeError")


def test_float_model_asset_document_and_status_helpers_preserve_sync_surface() -> None:
    packet = float_model_foundation_packet()
    documents = float_model_asset_documents()
    sync_report = float_model_asset_sync_report()

    foundation_asset_path = "rsrc/hala-numeric/assets/float_model_foundation_freeze.json"
    workspace_asset_path = "rsrc/hala-numeric/workspace_entry/float_model_workspace_entry.json"
    foundation_document = float_model_asset_document(foundation_asset_path)
    workspace_document = float_model_asset_document(workspace_asset_path)

    assert foundation_document == documents[foundation_asset_path]
    assert foundation_document == float_model_foundation_asset_document(packet)
    assert workspace_document == documents[workspace_asset_path]
    assert workspace_document == float_model_workspace_entry_document(packet)

    foundation_status = float_model_asset_status(foundation_asset_path)
    workspace_status = float_model_asset_status(workspace_asset_path)
    assert isinstance(foundation_status, FloatModelAssetStatus)
    assert isinstance(workspace_status, FloatModelAssetStatus)
    assert foundation_status in sync_report.asset_statuses
    assert workspace_status in sync_report.asset_statuses
    assert foundation_status.exists is True
    assert workspace_status.exists is True
    assert foundation_status.in_sync is True
    assert workspace_status.in_sync is True

    assert json.loads(float_model_asset_document_read(foundation_asset_path)) == foundation_document
    assert json.loads(float_model_asset_document_read(workspace_asset_path)) == workspace_document

    assert float_model_asset_document("missing_asset") is None
    assert float_model_asset_status("missing_asset") is None
    try:
        float_model_asset_document_read("missing_asset")
    except KeyError as exc:
        assert "unknown float-model foundation asset document" in str(exc)
    else:
        raise AssertionError("expected missing asset read to raise KeyError")


def test_float_model_document_helpers_resolve_semantic_asset_keys() -> None:
    packet = float_model_foundation_packet()
    document_asset_paths = float_model_document_asset_paths(packet)
    foundation_asset = float_model_foundation_asset_document(packet)
    foundation_contract = float_model_foundation_contract_document()

    assert foundation_asset["document_asset_paths"] == dict(document_asset_paths)
    assert foundation_contract["document_asset_paths"] == dict(document_asset_paths)
    assert packet.workspace_entry.document_asset_paths == document_asset_paths
    assert tuple(packet.workspace_entry.asset_inventory) == tuple(packet.asset_paths)
    assert set(document_asset_paths.values()) == set(packet.workspace_entry.asset_inventory)
    assert document_asset_paths["float_model_foundation_freeze"].endswith(
        "float_model_foundation_freeze.json"
    )
    assert document_asset_paths["float_model_foundation_contract"].endswith(
        "float_model_foundation_contract.json"
    )
    assert document_asset_paths["precision_family_declaration"].endswith(
        "float_model_precision_family_declaration_object.json"
    )
    assert document_asset_paths["rounding_mode_snapshot"].endswith(
        "float_model_rounding_mode_snapshot_object.json"
    )
    assert document_asset_paths["exception_flag_record"].endswith(
        "float_model_exception_flag_record_object.json"
    )
    assert document_asset_paths["reference_comparison_archive"].endswith(
        "float_model_reference_comparison_archive_object.json"
    )
    assert document_asset_paths["float_model_teaching_sample"].endswith(
        "float_model_teaching_sample.json"
    )
    assert document_asset_paths["input_unit_normalization_sample"].endswith(
        "input_unit_normalization_sample.json"
    )
    assert document_asset_paths["error_stability_repro_sample"].endswith(
        "error_stability_repro_sample.json"
    )
    assert document_asset_paths[packet.result_object_pack.pack_id] == packet.result_object_pack.asset_path
    assert document_asset_paths[packet.workspace_entry.entry_id] == packet.workspace_entry.asset_path
    assert document_asset_paths["precision_policy_confirmation"] == foundation_contract["workflow_entry_assets"][
        "precision_policy_confirmation"
    ]

    assert float_model_document(packet.result_object_pack.pack_id, packet) == (
        float_model_result_object_pack_document(packet)
    )
    assert float_model_document(packet.workspace_entry.entry_id, packet) == (
        float_model_workspace_entry_document(packet)
    )
    assert float_model_document("precision_policy_confirmation") == (
        float_model_precision_policy_confirmation_entry_document()
    )
    assert float_model_document("float_model_teaching_sample") == float_model_teaching_sample_document()
    assert float_model_document("input_unit_normalization_sample") == (
        float_model_input_unit_normalization_sample_document()
    )
    assert float_model_document("error_stability_repro_sample") == (
        error_stability_repro_sample_document()
    )
    assert float_model_document("reference_compare_batch_validation") == (
        float_model_reference_compare_batch_validation_document()
    )
    precision_family_object = float_model_document("precision_family_declaration")
    rounding_object = float_model_document("rounding_mode_snapshot")
    exception_object = float_model_document("exception_flag_record")
    reference_object = float_model_document("reference_comparison_archive")
    assert precision_family_object["formal_object"]["object_id"] == "precision_family_declaration"
    assert tuple(item["name"] for item in precision_family_object["declared_families"]) == (
        "float32",
        "float64",
        "float80",
        "float128",
    )
    assert rounding_object["formal_object"]["object_id"] == "rounding_mode_snapshot"
    assert rounding_object["frozen_default_snapshot"]["current_mode"] == "nearest_even"
    assert exception_object["formal_object"]["object_id"] == "exception_flag_record"
    assert exception_object["frozen_empty_record"]["active_flags"] == []
    assert reference_object["formal_object"]["object_id"] == "reference_comparison_archive"
    assert reference_object["baseline_archive"]["passed"] is True
    assert reference_object["baseline_archive"]["tolerance_ulp"] == 4
    assert float_model_document_asset_path("exception_flag_record_batch_replay") == (
        document_asset_paths["exception_flag_record_batch_replay"]
    )

    assert float_model_document_status(packet.workspace_entry.entry_id) == float_model_asset_status(
        packet.workspace_entry.asset_path
    )
    assert json.loads(float_model_document_read(packet.workspace_entry.entry_id)) == (
        float_model_workspace_entry_document(packet)
    )

    assert float_model_document("missing_document") is None
    assert float_model_document_asset_path("missing_document") is None
    assert float_model_document_status("missing_document") is None
    try:
        float_model_document_read("missing_document")
    except KeyError as exc:
        assert "unknown float-model foundation document" in str(exc)
    else:
        raise AssertionError("expected missing document read to raise KeyError")


def test_float_model_foundation_asset_write_helper_preserves_generated_document() -> None:
    documents = float_model_asset_documents()
    foundation_asset_path = "rsrc/hala-numeric/assets/float_model_foundation_freeze.json"
    workspace_asset_path = "rsrc/hala-numeric/workspace_entry/float_model_workspace_entry.json"

    with tempfile.TemporaryDirectory() as root:
        root_path = Path(root)
        foundation_path = float_model_write_foundation_asset_document(
            foundation_asset_path,
            root=root,
        )

        assert json.loads(foundation_path.read_text(encoding="utf-8")) == documents[foundation_asset_path]
        assert not (root_path / workspace_asset_path).exists()

        written_paths = float_model_write_foundation_assets(root=root)
        assert written_paths == tuple(root_path / asset for asset in documents)
        assert json.loads((root_path / workspace_asset_path).read_text(encoding="utf-8")) == (
            documents[workspace_asset_path]
        )

        foundation_status = float_model_asset_status(foundation_asset_path, root=root)
        workspace_status = float_model_asset_status(workspace_asset_path, root=root)
        assert isinstance(foundation_status, FloatModelAssetStatus)
        assert isinstance(workspace_status, FloatModelAssetStatus)
        assert foundation_status.in_sync is True
        assert workspace_status.in_sync is True
        assert float_model_asset_sync_report(root=root).in_sync is True

        try:
            float_model_write_foundation_asset_document("missing_asset", root=root)
        except KeyError as exc:
            assert "unknown float-model foundation asset document" in str(exc)
        else:
            raise AssertionError("expected missing asset write to raise KeyError")


def test_float_model_document_write_helpers_preserve_semantic_key_routes() -> None:
    packet = float_model_foundation_packet()
    workspace_key = packet.workspace_entry.entry_id
    precision_key = "precision_policy_confirmation"

    with tempfile.TemporaryDirectory() as root:
        root_path = Path(root)
        workspace_path = float_model_write_foundation_document(workspace_key, root=root)
        assert workspace_path == root_path / packet.workspace_entry.asset_path
        assert json.loads(workspace_path.read_text(encoding="utf-8")) == (
            float_model_workspace_entry_document(packet)
        )

        written_paths = float_model_write_foundation_documents(
            (precision_key, workspace_key),
            root=root,
        )
        assert written_paths == (
            root_path / float_model_document_asset_path(precision_key, packet),
            root_path / packet.workspace_entry.asset_path,
        )
        assert json.loads(written_paths[0].read_text(encoding="utf-8")) == (
            float_model_precision_policy_confirmation_entry_document()
        )

        try:
            float_model_write_foundation_document("missing_document", root=root)
        except KeyError as exc:
            assert "unknown float-model foundation document" in str(exc)
        else:
            raise AssertionError("expected missing document write to raise KeyError")


def test_float_model_workflow_entry_assets_are_promoted_to_frozen_docs() -> None:
    foundation_asset = float_model_foundation_asset_document()
    foundation_contract = float_model_foundation_contract_document()
    sync_report = float_model_asset_sync_report_document()
    workflow_entry_assets = {
        "rsrc/hala-numeric/documentation/float_model_precision_policy_confirmation_entry.json",
        "rsrc/hala-numeric/documentation/float_model_input_unit_normalization_entry.json",
        "rsrc/hala-numeric/documentation/float_model_algorithm_error_budgeting_entry.json",
    }

    assert set(foundation_asset["workflow_entry_assets"]) == workflow_entry_assets
    assert foundation_contract["workflow_entry_assets"] == {
        "precision_policy_confirmation": "rsrc/hala-numeric/documentation/float_model_precision_policy_confirmation_entry.json",
        "input_unit_normalization": "rsrc/hala-numeric/documentation/float_model_input_unit_normalization_entry.json",
        "algorithm_error_budgeting": "rsrc/hala-numeric/documentation/float_model_algorithm_error_budgeting_entry.json",
    }
    assert workflow_entry_assets.issubset(
        set(sync_report["missing_assets"])
        | {status["asset_path"] for status in sync_report["asset_statuses"]}
    )


def test_float_model_contract_metadata_documents_export_direct_frozen_views() -> None:
    catalog_document = float_model_formal_object_catalog_document()
    semantics_document = float_model_formal_object_semantics_document()
    workflow_document = float_model_workflow_contracts_document()
    boundaries_document = float_model_capability_boundaries_document()
    commitments_document = float_model_stage_commitments_document()
    relationship_document = float_model_relationship_matrix_document()

    assert catalog_document == tuple(item.to_dict() for item in float_model_formal_objects())
    assert semantics_document == tuple(item.to_dict() for item in float_model_formal_object_semantics())
    assert workflow_document == tuple(item.to_dict() for item in float_model_workflow_contracts())
    assert boundaries_document == tuple(item.to_dict() for item in float_model_capability_boundaries())
    assert commitments_document == tuple(item.to_dict() for item in float_model_stage_commitments())
    assert relationship_document == tuple(item.to_dict() for item in float_model_relationship_matrix())


def test_float_model_foundation_contract_reuses_direct_metadata_documents() -> None:
    contract = float_model_foundation_contract_document()

    assert contract["formal_object_semantics"] == list(float_model_formal_object_semantics_document())
    assert contract["workflow_contracts"] == list(float_model_workflow_contracts_document())
    assert contract["capability_boundaries"] == list(float_model_capability_boundaries_document())
    assert contract["stage_commitments"] == list(float_model_stage_commitments_document())
    assert contract["relationship_matrix"] == list(float_model_relationship_matrix_document())


def test_float_model_workflow_contracts_freeze_public_asset_routes() -> None:
    contracts = {item.workflow_id: item for item in float_model_workflow_contracts()}
    contract_document = float_model_foundation_contract_document()
    contract_documents = {
        item["workflow_id"]: item for item in contract_document["workflow_contracts"]
    }

    assert contracts["precision_policy_confirmation"].promoted_assets == (
        "数值内核结果对象包/precision_family_declaration",
        "templates/precision_policy_confirmation",
    )
    assert contracts["input_unit_normalization"].promoted_assets == (
        "误差与诊断缓存包/rounding_mode_snapshot",
        "templates/input_unit_rounding_normalization",
        "高精度与可信计算样例包/input_unit_normalization_sample",
    )
    assert contracts["algorithm_error_budgeting"].promoted_assets == (
        "数值内核结果对象包/reference_comparison_archive",
        "templates/algorithm_error_budget_alignment",
        "高精度与可信计算样例包/error_stability_repro_sample",
    )
    assert "误差与诊断缓存包/reference_compare_batch_validation" not in contracts[
        "algorithm_error_budgeting"
    ].promoted_assets
    assert contract_documents["algorithm_error_budgeting"]["promoted_assets"] == list(
        contracts["algorithm_error_budgeting"].promoted_assets
    )


def test_float_model_dependency_route_documents_export_direct_frozen_views() -> None:
    packet = float_model_foundation_packet()

    assert float_model_external_reference_policy_document() == {
        "matlab_basic_math_toolbox": "workflow organization reference only",
        "wolfram_function_system": "capability threshold and result interpretation reference only",
        "scipy": "result explanation and template wording reference only",
    }
    assert float_model_shared_foundation_dependencies_document() == dict(
        packet.shared_foundation_dependencies
    )
    assert float_model_shared_foundation_dependencies_document(packet) == dict(
        packet.shared_foundation_dependencies
    )
    assert float_model_whole_machine_routes_document() == dict(packet.whole_machine_routes)
    assert float_model_whole_machine_routes_document(packet) == dict(packet.whole_machine_routes)
    assert float_model_foundation_backflow_targets_document() == tuple(
        packet.foundation_backflow_targets
    )
    assert float_model_foundation_backflow_targets_document(packet) == tuple(
        packet.foundation_backflow_targets
    )


def test_float_model_foundation_contract_reuses_dependency_route_documents() -> None:
    contract = float_model_foundation_contract_document()

    assert contract["external_reference_policy"] == float_model_external_reference_policy_document()
    assert contract["shared_foundation_dependencies"] == float_model_shared_foundation_dependencies_document()
    assert contract["whole_machine_routes"] == float_model_whole_machine_routes_document()
    assert contract["document_asset_paths"] == dict(float_model_document_asset_paths())
    assert contract["foundation_backflow_targets"] == list(float_model_foundation_backflow_targets_document())


def test_float_model_acceptance_metadata_documents_export_direct_frozen_views() -> None:
    thresholds_document = float_model_acceptance_thresholds_document()
    gates_document = float_model_acceptance_gates_document()
    cases_document = float_model_acceptance_cases_document()

    assert thresholds_document == {
        section: dict(values) for section, values in float_model_acceptance_thresholds().items()
    }
    assert gates_document == tuple(item.to_dict() for item in float_model_acceptance_gates())
    assert cases_document == tuple(item.to_dict() for item in float_model_acceptance_cases())


def test_float_model_foundation_asset_reuses_direct_acceptance_documents() -> None:
    asset = float_model_foundation_asset_document()

    assert asset["formal_object_catalog"] == list(float_model_formal_object_catalog_document())
    assert asset["acceptance_thresholds"] == float_model_acceptance_thresholds_document()
    assert asset["acceptance_gates"] == list(float_model_acceptance_gates_document())
    assert asset["acceptance_cases"] == list(float_model_acceptance_cases_document())


def test_float_model_catalog_documents_export_direct_frozen_views() -> None:
    packet = float_model_foundation_packet()
    template_bundle = float_model_template_bundle_document()

    assert float_model_delivery_manifest_document() == {
        category: list(paths) for category, paths in packet.deliverables.items()
    }
    assert float_model_template_asset_catalog_document() == tuple(
        item.to_dict() for item in packet.template_assets
    )
    assert float_model_public_sample_catalog_document() == tuple(
        item.to_dict() for item in packet.public_samples
    )
    assert float_model_internal_validation_sample_catalog_document() == tuple(
        item.to_dict() for item in packet.internal_validation_samples
    )
    assert template_bundle["templates"] == list(float_model_template_asset_catalog_document())


def test_input_unit_normalization_public_sample_is_frozen_in_public_catalog() -> None:
    sample = float_model_input_unit_normalization_sample()
    catalog = float_model_public_sample_catalog_document()

    assert sample.workflow_binding == "input_unit_normalization"
    assert sample.asset_route.endswith("/input_unit_normalization_sample")
    assert any(
        record.code == "HALA_FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_SAMPLE"
        for record in sample.diagnostics
    )
    assert any(item["name"] == "input_unit_normalization_sample" for item in catalog)
    assert any(
        item["name"] == "input_unit_normalization_sample"
        and item["workflow_binding"] == "input_unit_normalization"
        for item in catalog
    )
    assert float_model_input_unit_normalization_sample_document() == sample.to_dict()
    assert float_model_document("input_unit_normalization_sample") == sample.to_dict()


def test_float_model_teaching_sample_freezes_halfway_rounding_outputs() -> None:
    sample = float_model_teaching_sample()
    catalog = float_model_public_sample_catalog_document()
    diagnostic_context = sample.diagnostics[0].context
    evidence = tuple(diagnostic_context["halfway_rounding_evidence"])
    evidence_by_input = {item["input"]: item for item in evidence}
    teaching_document = next(
        item for item in catalog if item["name"] == "float_model_teaching_sample"
    )

    assert sample.workflow_binding == "precision_policy_confirmation"
    assert diagnostic_context["rounding_policy"] == "nearest_even"
    assert tuple(diagnostic_context["halfway_cases"]) == (0.5, 1.5, 2.5, 3.5)
    assert diagnostic_context["passed_cases"] == 4
    assert evidence_by_input == {
        0.5: {"input": 0.5, "expected_output": 0.0, "rounded_output": 0.0, "passed": True},
        1.5: {"input": 1.5, "expected_output": 2.0, "rounded_output": 2.0, "passed": True},
        2.5: {"input": 2.5, "expected_output": 2.0, "rounded_output": 2.0, "passed": True},
        3.5: {"input": 3.5, "expected_output": 4.0, "rounded_output": 4.0, "passed": True},
    }
    assert teaching_document["diagnostics"][0]["context"] == {
        "rounding_policy": "nearest_even",
        "halfway_cases": [0.5, 1.5, 2.5, 3.5],
        "halfway_rounding_evidence": [
            {"input": 0.5, "expected_output": 0.0, "rounded_output": 0.0, "passed": True},
            {"input": 1.5, "expected_output": 2.0, "rounded_output": 2.0, "passed": True},
            {"input": 2.5, "expected_output": 2.0, "rounded_output": 2.0, "passed": True},
            {"input": 3.5, "expected_output": 4.0, "rounded_output": 4.0, "passed": True},
        ],
        "passed_cases": 4,
    }
    assert float_model_teaching_sample_document() == sample.to_dict()
    assert float_model_document("float_model_teaching_sample") == sample.to_dict()


def test_error_stability_repro_public_sample_freezes_cancellation_evidence() -> None:
    sample = error_stability_repro_sample()
    catalog = float_model_public_sample_catalog_document()
    diagnostic_context = sample.diagnostics[0].context
    repro_document = next(
        item for item in catalog if item["name"] == "error_stability_repro_sample"
    )
    expected_context = {
        "scenario": "error_propagation_and_stability_diagnosis",
        "cancellation_expression": "(1.0e16 + 1.0) - 1.0e16",
        "computed_output": 0.0,
        "reference_output": 1.0,
        "absolute_error": 1.0,
        "relative_error": 1.0,
        "ulp_error": 4607182418800017408,
        "within_abs_tol": True,
        "within_rel_tol": True,
        "within_ulp_tol": False,
        "failing_gates": ("within_ulp_tol",),
        "passed": False,
        "catastrophic_cancellation_observed": True,
    }

    assert sample.workflow_binding == "algorithm_error_budgeting"
    assert sample.reference_archive.computed == 0.0
    assert sample.reference_archive.reference == 1.0
    assert sample.reference_archive.absolute_error == 1.0
    assert sample.reference_archive.relative_error == 1.0
    assert sample.reference_archive.ulp_error == 4607182418800017408
    assert sample.reference_archive.within_abs_tol is True
    assert sample.reference_archive.within_rel_tol is True
    assert sample.reference_archive.within_ulp_tol is False
    assert sample.reference_archive.passed is False
    assert diagnostic_context == expected_context
    assert error_stability_repro_sample_document() == sample.to_dict()
    assert float_model_document("error_stability_repro_sample") == sample.to_dict()
    assert repro_document["diagnostics"][0]["message"] == (
        "repro sample freezes cancellation-sensitive comparison evidence for stability diagnosis"
    )
    assert repro_document["diagnostics"][0]["context"] == {
        **expected_context,
        "failing_gates": ["within_ulp_tol"],
    }


def test_float_model_foundation_asset_reuses_direct_catalog_documents() -> None:
    asset = float_model_foundation_asset_document()

    assert asset["deliverables"] == float_model_delivery_manifest_document()
    assert asset["template_assets"] == list(float_model_template_asset_catalog_document())
    assert asset["public_samples"] == list(float_model_public_sample_catalog_document())
    assert asset["internal_validation_samples"] == list(
        float_model_internal_validation_sample_catalog_document()
    )


def test_float_model_packet_pack_documents_export_direct_frozen_views() -> None:
    packet = float_model_foundation_packet()

    assert float_model_result_object_pack_document() == packet.result_object_pack.to_dict()
    assert float_model_result_object_pack_document(packet) == packet.result_object_pack.to_dict()
    assert float_model_diagnostic_cache_pack_document() == packet.diagnostic_cache_pack.to_dict()
    assert float_model_diagnostic_cache_pack_document(packet) == packet.diagnostic_cache_pack.to_dict()
    assert float_model_workspace_entry_document() == packet.workspace_entry.to_dict()
    assert float_model_workspace_entry_document(packet) == packet.workspace_entry.to_dict()
    assert float_model_workspace_entry_document()["asset_inventory"] == list(packet.asset_paths)
    assert float_model_workspace_entry_document()["document_asset_paths"] == dict(
        float_model_document_asset_paths(packet)
    )


def test_float_model_asset_documents_reuse_packet_pack_documents() -> None:
    packet = float_model_foundation_packet()
    asset = float_model_foundation_asset_document(packet)
    documents = float_model_asset_documents(packet)

    assert set(float_model_asset_paths()) == set(documents)
    assert documents[packet.result_object_pack.asset_path] == float_model_result_object_pack_document(packet)
    assert documents[packet.diagnostic_cache_pack.asset_path] == (
        float_model_diagnostic_cache_pack_document(packet)
    )
    assert documents[packet.workspace_entry.asset_path] == float_model_workspace_entry_document(packet)
    assert asset["result_object_pack"] == documents[packet.result_object_pack.asset_path]
    assert asset["diagnostic_cache_pack"] == documents[packet.diagnostic_cache_pack.asset_path]
    assert asset["workspace_entry"] == documents[packet.workspace_entry.asset_path]


def test_float_model_runtime_metadata_documents_export_direct_frozen_views() -> None:
    native_alignment_document = float_model_native_alignment_document()
    native_alignment = float_model_native_alignment()
    delivery_document = float_model_delivery_checklist_document()
    bridge_document = float_model_bridge_plans_document()
    hardware_document = float_model_hardware_paths_document()

    assert native_alignment_document["backend_loaded"] == native_alignment.backend_loaded
    assert native_alignment_document["selected_backend"] == native_alignment.selected_backend
    assert native_alignment_document["aligned_objects"] == list(native_alignment.aligned_objects)
    assert native_alignment_document["wide_precision_descriptors"] == [
        item.to_dict() for item in native_alignment.wide_precision_descriptors
    ]
    assert native_alignment_document["precision_family"] == (
        native_alignment.precision_family.to_dict() if native_alignment.precision_family is not None else None
    )
    assert native_alignment_document["precision_family_catalog"] == [
        item.to_dict() for item in native_alignment.precision_family_catalog
    ]
    assert native_alignment_document["diagnostics"] == [
        item.to_dict() for item in native_alignment.diagnostics
    ]
    if native_alignment.rounding_snapshot is not None:
        assert native_alignment_document["rounding_snapshot"]["current_mode"] == native_alignment.rounding_snapshot.current_mode.value
        assert native_alignment_document["rounding_snapshot"]["previous_mode"] == native_alignment.rounding_snapshot.previous_mode.value
    else:
        assert native_alignment_document["rounding_snapshot"] is None
    assert delivery_document == tuple(item.to_dict() for item in float_model_delivery_checklist())
    assert bridge_document == tuple(item.to_dict() for item in float_model_bridge_plans())
    assert hardware_document == tuple(item.to_dict() for item in float_model_hardware_paths())


def test_float_model_native_alignment_cache_freezes_snapshot_until_live_probe() -> None:
    float_model_native_alignment.cache_clear()
    frozen_alignment = float_model_native_alignment()
    cached_alignment = float_model_native_alignment()

    assert frozen_alignment is cached_alignment

    live_alignment = float_model_live_alignment()
    refreshed_alignment = float_model_native_alignment()

    assert live_alignment is not refreshed_alignment
    assert refreshed_alignment is not frozen_alignment
    assert live_alignment.backend_loaded == refreshed_alignment.backend_loaded
    assert live_alignment.selected_backend == refreshed_alignment.selected_backend
    assert live_alignment.aligned_objects == refreshed_alignment.aligned_objects
    assert live_alignment.wide_precision_descriptors == refreshed_alignment.wide_precision_descriptors
    assert live_alignment.precision_family_catalog == refreshed_alignment.precision_family_catalog


def test_float_model_live_alignment_document_tracks_explicit_live_probe() -> None:
    float_model_native_alignment.cache_clear()
    frozen_alignment = float_model_native_alignment()
    frozen_document = float_model_native_alignment_document()

    live_alignment = float_model_live_alignment()
    live_document = float_model_live_alignment_document()
    refreshed_alignment = float_model_native_alignment()

    assert frozen_document == frozen_alignment.to_dict()
    assert live_alignment is not refreshed_alignment
    assert live_document["backend_loaded"] == live_alignment.backend_loaded
    assert live_document["selected_backend"] == live_alignment.selected_backend
    assert live_document["aligned_objects"] == list(live_alignment.aligned_objects)
    assert live_document["wide_precision_descriptors"] == [
        item.to_dict() for item in live_alignment.wide_precision_descriptors
    ]
    assert live_document["precision_family_catalog"] == [
        item.to_dict() for item in live_alignment.precision_family_catalog
    ]
    assert live_document["diagnostics"] == [item.to_dict() for item in live_alignment.diagnostics]
    if live_alignment.precision_family is None:
        assert live_document["precision_family"] is None
    else:
        assert live_document["precision_family"] == live_alignment.precision_family.to_dict()
    if live_alignment.rounding_snapshot is None:
        assert live_document["rounding_snapshot"] is None
    else:
        assert (
            live_document["rounding_snapshot"]["current_mode"]
            == live_alignment.rounding_snapshot.current_mode.value
        )
        assert (
            live_document["rounding_snapshot"]["previous_mode"]
            == live_alignment.rounding_snapshot.previous_mode.value
        )
    if live_alignment.exception_record is None:
        assert live_document["exception_record"] is None
    else:
        assert live_document["exception_record"] == live_alignment.exception_record.to_dict()
    if live_alignment.reference_archive is None:
        assert live_document["reference_archive"] is None
    else:
        assert live_document["reference_archive"] == live_alignment.reference_archive.to_dict()


def test_float_model_native_alignment_exports_full_precision_family_catalog() -> None:
    alignment = float_model_native_alignment()
    packet = float_model_foundation_packet()
    diagnostic_codes = {record.code for record in packet.diagnostics}

    if not alignment.backend_loaded:
        assert alignment.precision_family_catalog == ()
        return

    assert tuple(family.name.value for family in alignment.precision_family_catalog) == (
        PrecisionFamilyName.FLOAT32.value,
        PrecisionFamilyName.FLOAT64.value,
        PrecisionFamilyName.FLOAT80.value,
        PrecisionFamilyName.FLOAT128.value,
    )
    assert alignment.precision_family is not None
    assert alignment.precision_family.name == PrecisionFamilyName.FLOAT64
    assert alignment.precision_family in alignment.precision_family_catalog
    assert "HALA_FLOAT_MODEL_NATIVE_PRECISION_CATALOG_INCOMPLETE" not in diagnostic_codes


def test_float_model_foundation_packet_cache_freezes_session_contract() -> None:
    float_model_foundation_packet.cache_clear()
    frozen_packet = float_model_foundation_packet()
    cached_packet = float_model_foundation_packet()

    assert frozen_packet is cached_packet

    float_model_foundation_packet.cache_clear()
    refreshed_packet = float_model_foundation_packet()

    assert refreshed_packet is not frozen_packet
    assert refreshed_packet.packet == frozen_packet.packet
    assert refreshed_packet.version_tag == frozen_packet.version_tag
    assert refreshed_packet.formal_objects == frozen_packet.formal_objects
    assert refreshed_packet.workflow_bindings == frozen_packet.workflow_bindings
    assert refreshed_packet.workspace_entry == frozen_packet.workspace_entry


def test_float_model_foundation_documents_reuse_runtime_metadata_documents() -> None:
    contract = float_model_foundation_contract_document()
    bridge_plan = float_model_bridge_plan_document()
    hardware_profile = float_model_hardware_profile_document()

    assert contract["delivery_checklist"] == list(float_model_delivery_checklist_document())
    assert contract["bridge_plans"] == list(float_model_bridge_plans_document())
    assert contract["hardware_paths"] == list(float_model_hardware_paths_document())
    assert bridge_plan["bridges"] == list(float_model_bridge_plans_document())
    assert hardware_profile["hardware_paths"] == list(float_model_hardware_paths_document())


def test_float_model_frozen_assets_stay_in_sync() -> None:
    report = float_model_asset_sync_report()

    assert report.in_sync is True
    assert report.missing_assets == ()
    assert report.drifted_assets == ()


def test_float_model_exception_replay_exports_through_numeric_facade() -> None:
    sample = float_model_exception_flag_record_batch_replay()
    document = float_model_exception_flag_record_batch_replay_document()
    diagnostic_context = sample.diagnostics[0].context

    assert sample.name == "exception_flag_record_batch_replay"
    assert sample.workflow_binding == "algorithm_error_budgeting"
    assert sample.commitment_level.value == "internal_validation"
    assert sample.asset_route.endswith("/exception_flag_record_batch_replay")
    assert diagnostic_context["batch_size"] == 256
    assert diagnostic_context["native_probe_source"] == "frozen_baseline"
    assert diagnostic_context["native_probe_batch_size"] == 256
    assert diagnostic_context["native_probe_active_exception_count"] == 5
    assert tuple(diagnostic_context["replayed_exceptions"]) == (
        "invalid",
        "division_by_zero",
        "overflow",
        "underflow",
        "inexact",
    )
    assert tuple(diagnostic_context["native_probe_replayed_exceptions"]) == (
        "invalid",
        "division_by_zero",
        "overflow",
        "underflow",
        "inexact",
    )
    assert diagnostic_context["trigger_count_by_exception"] == {
        "invalid": 256,
        "division_by_zero": 256,
        "overflow": 256,
        "underflow": 256,
        "inexact": 256,
    }
    assert diagnostic_context["native_probe_trigger_count_by_exception"] == {
        "invalid": 256,
        "division_by_zero": 256,
        "overflow": 256,
        "underflow": 256,
        "inexact": 256,
    }
    assert diagnostic_context["first_trigger_locations"] == {
        "invalid": "batch-invalid",
        "division_by_zero": "batch-divzero",
        "overflow": "batch-overflow",
        "underflow": "batch-underflow",
        "inexact": "batch-inexact",
    }
    assert diagnostic_context["native_probe_first_trigger_locations"] == {
        "invalid": "batch-invalid",
        "division_by_zero": "batch-divzero",
        "overflow": "batch-overflow",
        "underflow": "batch-underflow",
        "inexact": "batch-inexact",
    }
    assert diagnostic_context["evidence_batch_size"] == 256
    assert diagnostic_context["evidence_active_exception_count"] == 5
    assert tuple(diagnostic_context["evidence_replayed_exceptions"]) == (
        "invalid",
        "division_by_zero",
        "overflow",
        "underflow",
        "inexact",
    )
    assert diagnostic_context["evidence_trigger_count_by_exception"] == {
        "invalid": 256,
        "division_by_zero": 256,
        "overflow": 256,
        "underflow": 256,
        "inexact": 256,
    }
    assert diagnostic_context["evidence_first_trigger_locations"] == {
        "invalid": "batch-invalid",
        "division_by_zero": "batch-divzero",
        "overflow": "batch-overflow",
        "underflow": "batch-underflow",
        "inexact": "batch-inexact",
    }
    assert document["name"] == sample.name
    assert document["asset_route"] == sample.asset_route
    assert document["diagnostics"][0]["context"] == {
        **diagnostic_context,
        "replayed_exceptions": list(diagnostic_context["replayed_exceptions"]),
        "native_probe_replayed_exceptions": list(diagnostic_context["native_probe_replayed_exceptions"]),
        "evidence_replayed_exceptions": list(diagnostic_context["evidence_replayed_exceptions"]),
        "required_objects": list(diagnostic_context["required_objects"]),
    }


def test_float_model_exception_replay_stays_frozen_until_explicit_live_probe() -> None:
    native_record = exception_flag_record(
        (
            ("invalid", 1.0, "native-invalid"),
            ("overflow", 2.0, "native-overflow"),
        )
    )
    original_probe = _float_model_module._native_exception_batch_replay_record

    try:
        _float_model_module._native_exception_batch_replay_record = (
            lambda iterations=256: (native_record, 8)
        )
        frozen_sample = float_model_exception_flag_record_batch_replay()
        frozen_document = float_model_exception_flag_record_batch_replay_document()
        live_sample = float_model_live_exception_flag_record_batch_replay()
        live_document = float_model_live_exception_flag_record_batch_replay_document()
    finally:
        _float_model_module._native_exception_batch_replay_record = original_probe

    frozen_context = frozen_sample.diagnostics[0].context
    live_context = live_sample.diagnostics[0].context

    assert frozen_context["batch_size"] == 256
    assert frozen_context["native_probe_source"] == "frozen_baseline"
    assert frozen_context["native_probe_batch_size"] == 256
    assert frozen_context["native_probe_active_exception_count"] == 5
    assert tuple(frozen_context["replayed_exceptions"]) == (
        "invalid",
        "division_by_zero",
        "overflow",
        "underflow",
        "inexact",
    )
    assert tuple(frozen_context["native_probe_replayed_exceptions"]) == (
        "invalid",
        "division_by_zero",
        "overflow",
        "underflow",
        "inexact",
    )
    assert frozen_context["first_trigger_locations"]["invalid"] == "batch-invalid"
    assert frozen_context["trigger_count_by_exception"]["invalid"] == 256
    assert frozen_context["evidence_batch_size"] == 256
    assert frozen_document["diagnostics"][0]["context"]["batch_size"] == 256

    assert live_context["batch_size"] == 8
    assert live_context["native_probe_source"] == "runtime_probe"
    assert live_context["native_probe_batch_size"] == 8
    assert live_context["native_probe_active_exception_count"] == 2
    assert tuple(live_context["replayed_exceptions"]) == ("invalid", "overflow")
    assert tuple(live_context["native_probe_replayed_exceptions"]) == (
        "invalid",
        "overflow",
    )
    assert live_context["first_trigger_locations"] == {
        "invalid": "native-invalid",
        "overflow": "native-overflow",
    }
    assert live_context["native_probe_first_trigger_locations"] == {
        "invalid": "native-invalid",
        "overflow": "native-overflow",
    }
    assert live_context["trigger_count_by_exception"] == {
        "invalid": 1,
        "overflow": 1,
    }
    assert live_context["native_probe_trigger_count_by_exception"] == {
        "invalid": 1,
        "overflow": 1,
    }
    assert live_context["evidence_batch_size"] == 256
    assert tuple(live_context["evidence_replayed_exceptions"]) == (
        "invalid",
        "division_by_zero",
        "overflow",
        "underflow",
        "inexact",
    )
    assert live_document == live_sample.to_dict()
    assert live_document["diagnostics"][0]["context"]["native_probe_source"] == "runtime_probe"
    assert live_sample.diagnostics[1].code == "HALA_FLOAT_MODEL_EXCEPTION_BATCH_REPLAY_PROBE_DRIFT"
    assert live_sample.diagnostics[1].context["native_probe_batch_size"] == 8
    assert live_sample.diagnostics[1].context["evidence_batch_size"] == 256


def test_float_model_workflow_entries_stay_frozen_until_explicit_live_probe() -> None:
    native_rounding = rounding_mode_snapshot(
        RoundingMode.TOWARD_ZERO,
        previous_mode=RoundingMode.NEAREST_EVEN,
        switch_count=7,
    )
    native_exception = exception_flag_record(
        (
            ("invalid", 1.0, "native-invalid"),
            ("overflow", 2.0, "native-overflow"),
        )
    )
    original_rounding_probe = _float_model_module._runtime_rounding_snapshot
    original_exception_probe = _float_model_module._runtime_exception_flag_record

    try:
        _float_model_module._runtime_rounding_snapshot = lambda: native_rounding
        _float_model_module._runtime_exception_flag_record = lambda: native_exception

        frozen_precision = float_model_precision_policy_confirmation_entry()
        frozen_input = float_model_input_unit_normalization_entry()
        frozen_budget = float_model_algorithm_error_budgeting_entry()
        live_precision = float_model_live_precision_policy_confirmation_entry()
        live_input = float_model_live_input_unit_normalization_entry()
        live_budget = float_model_live_algorithm_error_budgeting_entry()
    finally:
        _float_model_module._runtime_rounding_snapshot = original_rounding_probe
        _float_model_module._runtime_exception_flag_record = original_exception_probe

    assert frozen_precision.runtime_probed is False
    assert frozen_precision.rounding_snapshot.current_mode == RoundingMode.NEAREST_EVEN
    assert live_precision.runtime_probed is True
    assert live_precision.rounding_snapshot.current_mode == native_rounding.current_mode
    assert live_precision.rounding_snapshot.switch_count == native_rounding.switch_count

    assert frozen_input.runtime_probed is False
    assert frozen_input.rounding_snapshot.current_mode == RoundingMode.NEAREST_EVEN
    assert frozen_input.exception_record.active_flags == ()
    assert live_input.runtime_probed is True
    assert live_input.rounding_snapshot.current_mode == native_rounding.current_mode
    assert tuple(flag.value for flag in live_input.exception_record.active_flags) == (
        "invalid",
        "overflow",
    )

    assert frozen_budget.runtime_probed is False
    assert frozen_budget.exception_record.active_flags == ()
    assert live_budget.runtime_probed is True
    assert tuple(flag.value for flag in live_budget.exception_record.active_flags) == (
        "invalid",
        "overflow",
    )


def test_float_model_live_workflow_entry_documents_require_explicit_live_probe() -> None:
    native_rounding = rounding_mode_snapshot(
        RoundingMode.TOWARD_ZERO,
        previous_mode=RoundingMode.NEAREST_EVEN,
        switch_count=9,
    )
    native_exception = exception_flag_record(
        (
            ("invalid", 1.0, "native-invalid"),
            ("overflow", 2.0, "native-overflow"),
        )
    )
    original_rounding_probe = _float_model_module._runtime_rounding_snapshot
    original_exception_probe = _float_model_module._runtime_exception_flag_record

    try:
        _float_model_module._runtime_rounding_snapshot = lambda: native_rounding
        _float_model_module._runtime_exception_flag_record = lambda: native_exception

        frozen_precision_document = float_model_precision_policy_confirmation_entry_document()
        frozen_input_document = float_model_input_unit_normalization_entry_document()
        frozen_budget_document = float_model_algorithm_error_budgeting_entry_document()
        live_precision_document = float_model_live_precision_policy_confirmation_entry_document()
        live_input_document = float_model_live_input_unit_normalization_entry_document()
        live_budget_document = float_model_live_algorithm_error_budgeting_entry_document()
    finally:
        _float_model_module._runtime_rounding_snapshot = original_rounding_probe
        _float_model_module._runtime_exception_flag_record = original_exception_probe

    assert frozen_precision_document["runtime_probed"] is False
    assert frozen_precision_document["rounding_snapshot"]["current_mode"] == "nearest_even"
    assert live_precision_document["runtime_probed"] is True
    assert live_precision_document["rounding_snapshot"]["current_mode"] == native_rounding.current_mode.value
    assert live_precision_document["rounding_snapshot"]["switch_count"] == native_rounding.switch_count

    assert frozen_input_document["runtime_probed"] is False
    assert frozen_input_document["rounding_snapshot"]["current_mode"] == "nearest_even"
    assert frozen_input_document["exception_record"]["active_flags"] == []
    assert live_input_document["runtime_probed"] is True
    assert live_input_document["rounding_snapshot"]["current_mode"] == native_rounding.current_mode.value
    assert live_input_document["exception_record"]["active_flags"] == ["invalid", "overflow"]

    assert frozen_budget_document["runtime_probed"] is False
    assert frozen_budget_document["exception_record"]["active_flags"] == []
    assert live_budget_document["runtime_probed"] is True
    assert live_budget_document["exception_record"]["active_flags"] == ["invalid", "overflow"]


def test_float_model_runtime_snapshots_stay_frozen_until_explicit_live_probe() -> None:
    native_rounding = rounding_mode_snapshot(
        RoundingMode.TOWARD_ZERO,
        previous_mode=RoundingMode.NEAREST_EVEN,
        switch_count=11,
    )
    native_exception = exception_flag_record(
        (
            ("division_by_zero", 3.0, "native-divzero"),
            ("inexact", 4.0, "native-inexact"),
        )
    )
    original_rounding_probe = _float_model_module._runtime_rounding_snapshot
    original_exception_probe = _float_model_module._runtime_exception_flag_record

    try:
        _float_model_module._runtime_rounding_snapshot = lambda: native_rounding
        _float_model_module._runtime_exception_flag_record = lambda: native_exception

        frozen_warning = float_model_warning_snapshot()
        frozen_diagnostic = float_model_diagnostic_snapshot()
        frozen_warning_document = float_model_warning_snapshot_document()
        frozen_diagnostic_document = float_model_diagnostic_snapshot_document()
        live_warning = float_model_live_warning_snapshot()
        live_diagnostic = float_model_live_diagnostic_snapshot()
        live_warning_document = float_model_live_warning_snapshot_document()
        live_diagnostic_document = float_model_live_diagnostic_snapshot_document()
    finally:
        _float_model_module._runtime_rounding_snapshot = original_rounding_probe
        _float_model_module._runtime_exception_flag_record = original_exception_probe

    assert frozen_warning.runtime_probed is False
    assert frozen_warning.rounding_snapshot.current_mode == RoundingMode.NEAREST_EVEN
    assert frozen_warning.exception_record.active_flags == ()
    assert frozen_diagnostic.warning_snapshot.runtime_probed is False
    assert frozen_warning_document == frozen_warning.to_dict()
    assert frozen_diagnostic_document == frozen_diagnostic.to_dict()

    assert live_warning.runtime_probed is True
    assert live_warning.rounding_snapshot.current_mode == native_rounding.current_mode
    assert live_warning.rounding_snapshot.switch_count == native_rounding.switch_count
    assert tuple(flag.value for flag in live_warning.exception_record.active_flags) == (
        "division_by_zero",
        "inexact",
    )
    assert live_diagnostic.warning_snapshot.runtime_probed is True
    assert live_diagnostic.warning_snapshot.rounding_snapshot.current_mode == native_rounding.current_mode
    assert live_warning_document == live_warning.to_dict()
    assert live_diagnostic_document == live_diagnostic.to_dict()


def test_float_model_acceptance_surfaces_stay_frozen_until_explicit_live_probe() -> None:
    probe_calls = {"round": 0, "batch": 0, "exception_batch": 0}
    original_round_probe = _float_model_module._native_round_snapshot_average_ns
    original_batch_probe = _float_model_module._native_reference_compare_batch_probe
    original_exception_batch_probe = _float_model_module._native_exception_batch_replay_record

    def round_probe() -> int:
        probe_calls["round"] += 1
        return 123456

    def batch_probe() -> tuple[int, int]:
        probe_calls["batch"] += 1
        return (4096, 2048)

    def exception_batch_probe(iterations: int = 256) -> tuple[Any, int]:
        probe_calls["exception_batch"] += 1
        return (
            exception_flag_record(
                (
                    ("invalid", 1.0, "native-invalid"),
                    ("overflow", 2.0, "native-overflow"),
                )
            ),
            8,
        )

    try:
        _float_model_module._native_round_snapshot_average_ns = round_probe
        _float_model_module._native_reference_compare_batch_probe = batch_probe
        _float_model_module._native_exception_batch_replay_record = exception_batch_probe

        frozen_metrics = float_model_acceptance_metrics()
        frozen_metrics_document = float_model_acceptance_metrics_document()
        frozen_report = float_model_acceptance_report()
        assert probe_calls == {"round": 0, "batch": 0, "exception_batch": 0}

        live_metrics = float_model_live_acceptance_metrics()
        live_metrics_document = float_model_live_acceptance_metrics_document()
        live_report = float_model_live_acceptance_report()
        live_report_document = float_model_live_acceptance_report_document()
    finally:
        _float_model_module._native_round_snapshot_average_ns = original_round_probe
        _float_model_module._native_reference_compare_batch_probe = original_batch_probe
        _float_model_module._native_exception_batch_replay_record = original_exception_batch_probe

    performance_section = _float_model_module._FLOAT_MODEL_PERFORMANCE_CEILING_SECTION
    performance_metrics = live_metrics[performance_section]
    performance_sources = live_report.metric_sources[performance_section]

    assert frozen_report.runtime_probes_enabled is False
    assert frozen_report.metric_sources[performance_section]["round_mode_switch_snapshot_ns_budget"] == "threshold_baseline"
    assert frozen_metrics[performance_section]["reference_compare_batch_size"] != 4096
    assert frozen_metrics_document == {
        section: dict(values) for section, values in frozen_metrics.items()
    }

    assert probe_calls == {"round": 4, "batch": 4, "exception_batch": 4}
    assert live_report.runtime_probes_enabled is True
    assert performance_metrics["round_mode_switch_snapshot_ns_budget"] == 123456
    assert performance_metrics["reference_compare_batch_size"] == 4096
    assert performance_metrics["formal_object_batch_validation_size"] == 2048
    assert performance_sources == {
        "round_mode_switch_snapshot_ns_budget": "native_probe",
        "reference_compare_batch_size": "native_probe",
        "formal_object_batch_validation_size": "native_probe",
    }
    assert live_metrics_document == {section: dict(values) for section, values in live_metrics.items()}
    assert live_report_document == live_report.to_dict()
    assert "HALA_FLOAT_MODEL_ACCEPTANCE_EXCEPTION_BATCH_REPLAY_DRIFT" in {
        record.code for record in live_report.diagnostics
    }


def test_float_model_reference_compare_batch_validation_document_exports_batch_evidence() -> None:
    sample = float_model_reference_compare_batch_validation()
    document = float_model_reference_compare_batch_validation_document()
    diagnostic_context = sample.diagnostics[0].context

    assert sample.name == "reference_compare_batch_validation"
    assert sample.workflow_binding == "algorithm_error_budgeting"
    assert sample.commitment_level.value == "internal_validation"
    assert sample.asset_route.endswith("/reference_compare_batch_validation")
    assert sample.reference_archive.passed is True
    assert diagnostic_context["batch_size"] == 1024
    assert diagnostic_context["formal_object_batch_size"] == 256
    assert diagnostic_context["native_probe_source"] == "frozen_baseline"
    assert diagnostic_context["native_probe_batch_size"] == 1024
    assert diagnostic_context["native_probe_passed_count"] == 1024
    assert diagnostic_context["native_probe_failed_count"] == 0
    assert diagnostic_context["native_probe_worst_ulp_error"] == 1
    assert diagnostic_context["native_probe_formal_object_batch_size"] == 256
    assert diagnostic_context["evidence_request_count"] == 4
    assert diagnostic_context["evidence_passed_count"] == 4
    assert diagnostic_context["evidence_failed_count"] == 0
    assert diagnostic_context["evidence_worst_case_label"] == "sqrt2_reference"
    assert diagnostic_context["evidence_worst_ulp_error"] == sample.reference_archive.ulp_error
    assert diagnostic_context["evidence_precision_family"] == "float64"
    assert document["name"] == sample.name
    assert document["asset_route"] == sample.asset_route
    assert document["reference_archive"] == sample.reference_archive.to_dict()
    assert document["diagnostics"][0]["context"] == {
        **diagnostic_context,
        "required_objects": list(diagnostic_context["required_objects"]),
    }


def test_float_model_reference_compare_batch_validation_stays_frozen_until_explicit_live_probe() -> None:
    original_probe = _float_model_module._native_reference_compare_batch_probe

    try:
        _float_model_module._native_reference_compare_batch_probe = (
            lambda iterations=1024: (2048, 2040, 3, 512)
        )
        frozen_sample = float_model_reference_compare_batch_validation()
        frozen_document = float_model_reference_compare_batch_validation_document()
        live_sample = float_model_live_reference_compare_batch_validation()
        live_document = float_model_live_reference_compare_batch_validation_document()
    finally:
        _float_model_module._native_reference_compare_batch_probe = original_probe

    frozen_context = frozen_sample.diagnostics[0].context
    live_context = live_sample.diagnostics[0].context

    assert frozen_context["native_probe_source"] == "frozen_baseline"
    assert frozen_context["batch_size"] == 1024
    assert frozen_context["formal_object_batch_size"] == 256
    assert frozen_context["native_probe_batch_size"] == 1024
    assert frozen_context["native_probe_passed_count"] == 1024
    assert frozen_context["native_probe_failed_count"] == 0
    assert frozen_context["native_probe_worst_ulp_error"] == 1
    assert frozen_context["native_probe_formal_object_batch_size"] == 256
    assert frozen_document["diagnostics"][0]["context"]["native_probe_source"] == "frozen_baseline"
    assert frozen_document["diagnostics"][0]["context"]["native_probe_passed_count"] == 1024

    assert live_context["native_probe_source"] == "runtime_probe"
    assert live_context["batch_size"] == 2048
    assert live_context["formal_object_batch_size"] == 512
    assert live_context["native_probe_batch_size"] == 2048
    assert live_context["native_probe_passed_count"] == 2040
    assert live_context["native_probe_failed_count"] == 8
    assert live_context["native_probe_worst_ulp_error"] == 3
    assert live_context["native_probe_formal_object_batch_size"] == 512
    assert live_document == live_sample.to_dict()
    assert live_document["diagnostics"][0]["context"]["native_probe_source"] == "runtime_probe"


def test_float_model_input_unit_normalization_entry_document_exports_formal_routes() -> None:
    entry = float_model_input_unit_normalization_entry(use_runtime_probe=False)
    document = float_model_input_unit_normalization_entry_document()

    assert entry.workflow_id == "input_unit_normalization"
    assert entry.commitment_level.value == "public_mainline"
    assert entry.template_asset_path == "templates/input_unit_rounding_normalization"
    assert entry.required_objects == (
        "precision_family_declaration",
        "rounding_mode_snapshot",
        "exception_flag_record",
    )
    assert entry.diagnostic_tags == (
        "runtime.error_model",
        "runtime.diagnostic_tags",
        "numeric.float_model",
    )
    assert entry.diagnostic_cache_routes == {
        "precision_family_declaration": "误差与诊断缓存包/precision_family_declaration",
        "rounding_mode_snapshot": "误差与诊断缓存包/rounding_mode_snapshot",
        "exception_flag_record": "误差与诊断缓存包/exception_flag_record",
    }
    assert document["workflow_id"] == entry.workflow_id
    assert document["required_objects"] == list(entry.required_objects)
    assert document["diagnostic_tags"] == list(entry.diagnostic_tags)
    assert document["diagnostic_cache_routes"] == entry.diagnostic_cache_routes
    assert document["workspace_entry_routes"]["task_scheduler"] == {
        "precision_family_declaration": "hala://scheduler/numeric/float-model/diagnostic-batch/precision_family_declaration",
        "rounding_mode_snapshot": "hala://scheduler/numeric/float-model/diagnostic-batch/rounding_mode_snapshot",
        "exception_flag_record": "hala://scheduler/numeric/float-model/diagnostic-batch/exception_flag_record",
    }
    assert document["runtime_probed"] is False


def test_float_model_algorithm_error_budgeting_entry_type_exports_through_numeric_facade() -> None:
    entry = float_model_algorithm_error_budgeting_entry(use_runtime_probe=False)

    assert isinstance(entry, FloatModelAlgorithmErrorBudgetingEntry)
    assert entry.workflow_id == "algorithm_error_budgeting"
    assert entry.commitment_level.value == "public_mainline"
    assert entry.template_asset_path == "templates/algorithm_error_budget_alignment"
    assert entry.required_objects == (
        "precision_family_declaration",
        "exception_flag_record",
        "reference_comparison_archive",
    )
    assert entry.diagnostic_tags == (
        "runtime.error_model",
        "runtime.diagnostic_tags",
        "numeric.float_model",
    )
    assert entry.reference_archive.passed is True
    assert entry.reference_archive.tolerance_ulp == 4
    assert entry.diagnostic_cache_routes["reference_comparison_archive"].endswith("/reference_comparison_archive")
    assert entry.workspace_entry_routes["task_scheduler"] == {
        "precision_family_declaration": "hala://scheduler/numeric/float-model/diagnostic-batch/precision_family_declaration",
        "exception_flag_record": "hala://scheduler/numeric/float-model/diagnostic-batch/exception_flag_record",
        "reference_comparison_archive": "hala://scheduler/numeric/float-model/diagnostic-batch/reference_comparison_archive",
    }


def test_float_model_algorithm_error_budgeting_entry_document_exports_frozen_archive_routes() -> None:
    entry = float_model_algorithm_error_budgeting_entry(use_runtime_probe=False)
    document = float_model_algorithm_error_budgeting_entry_document()

    assert document["workflow_id"] == entry.workflow_id
    assert document["required_objects"] == list(entry.required_objects)
    assert document["diagnostic_tags"] == list(entry.diagnostic_tags)
    assert document["template_asset_path"] == entry.template_asset_path
    assert document["diagnostic_cache_routes"] == entry.diagnostic_cache_routes
    assert document["reference_archive"] == entry.reference_archive.to_dict()
    assert document["workspace_entry_routes"]["project_space"] == {
        "precision_family_declaration": "hala://project/numeric/float-model-assets/precision_family_declaration",
        "exception_flag_record": "hala://project/numeric/float-model-assets/exception_flag_record",
        "reference_comparison_archive": "hala://project/numeric/float-model-assets/reference_comparison_archive",
    }
    assert document["runtime_probed"] is False


def test_float_model_acceptance_cases_stay_bound_to_declared_gates_and_samples() -> None:
    packet = float_model_foundation_packet()
    gate_ids = {gate.gate_id for gate in packet.acceptance_gates}
    sample_by_name = {
        sample.name: sample for sample in (*packet.public_samples, *packet.internal_validation_samples)
    }
    diagnostic_codes = {record.code for record in packet.diagnostics}
    display_names = {case.case_id: case.display_name for case in packet.acceptance_cases}

    assert "HALA_FLOAT_MODEL_ACCEPTANCE_CASE_GATE_DRIFT" not in diagnostic_codes
    assert "HALA_FLOAT_MODEL_ACCEPTANCE_CASE_ROUTE_DRIFT" not in diagnostic_codes
    assert "HALA_FLOAT_MODEL_ACCEPTANCE_CASE_WORKFLOW_DRIFT" not in diagnostic_codes
    assert "HALA_FLOAT_MODEL_ACCEPTANCE_CASE_BOUNDARY_DRIFT" not in diagnostic_codes
    assert "HALA_FLOAT_MODEL_WORKFLOW_PROMOTED_ASSET_DRIFT" not in diagnostic_codes
    assert display_names == {
        "teaching_halfway_rounding_policy": "浮点模型与舍入行为 教学样例",
        "input_unit_normalization_public_case": "输入数据与单位量纲规范化 正式样例",
        "error_stability_repro_case": "误差传播与稳定性诊断 科研复现实验",
        "reference_compare_batch_validation": "参考比较批量验证入口",
        "exception_flag_record_batch_replay": "异常标志记录批量回放验证",
    }

    for case in packet.acceptance_cases:
        sample = sample_by_name[case.sample_name]
        assert set(case.gate_ids).issubset(gate_ids)
        assert case.asset_path == sample.asset_route
        assert case.workflow_id == sample.workflow_binding
        assert case.commitment_level == sample.commitment_level


def test_float_model_acceptance_report_document_exports_metric_sources() -> None:
    document = float_model_acceptance_report_document()
    foundation_document = float_model_foundation_asset_document()
    embedded_report = foundation_document["acceptance_report"]

    assert document["runtime_probes_enabled"] is False
    assert document["metric_sources"] == {
        "功能完整性": {
            "formal_objects": "packet_contract",
            "public_samples": "packet_contract",
            "workflow_bindings": "packet_contract",
            "integration_targets": "packet_contract",
            "delivery_categories": "packet_contract",
            "input_unit_normalization_public_sample": "public_sample_diagnostic",
        },
        "数值稳定性": {
            "sqrt2_reference_max_ulp": "comparison_policy",
            "paired_nan_policy": "comparison_policy",
            "paired_inf_policy": "comparison_policy",
            "teaching_halfway_cases": "public_sample_diagnostic",
        },
        "性能上限": {
            "round_mode_switch_snapshot_ns_budget": "threshold_baseline",
            "reference_compare_batch_size": "internal_validation_sample",
            "formal_object_batch_validation_size": "internal_validation_sample",
        },
    }
    assert embedded_report["runtime_probes_enabled"] is False
    assert embedded_report["metric_sources"] == document["metric_sources"]


def test_float_model_precision_policy_confirmation_entry_document_exports_result_routes() -> None:
    entry = float_model_precision_policy_confirmation_entry(use_runtime_probe=False)
    document = float_model_precision_policy_confirmation_entry_document()

    assert entry.workflow_id == "precision_policy_confirmation"
    assert entry.commitment_level.value == "public_mainline"
    assert entry.template_asset_path == "templates/precision_policy_confirmation"
    assert entry.required_objects == (
        "precision_family_declaration",
        "rounding_mode_snapshot",
    )
    assert entry.diagnostic_tags == (
        "runtime.error_model",
        "runtime.diagnostic_tags",
        "numeric.float_model",
    )
    assert entry.result_object_routes == {
        "precision_family_declaration": "数值内核结果对象包/precision_family_declaration",
        "rounding_mode_snapshot": "数值内核结果对象包/rounding_mode_snapshot",
    }
    assert document["workflow_id"] == entry.workflow_id
    assert document["required_objects"] == list(entry.required_objects)
    assert document["diagnostic_tags"] == list(entry.diagnostic_tags)
    assert document["result_object_routes"] == entry.result_object_routes
    assert document["workspace_entry_routes"]["project_space"] == {
        "precision_family_declaration": "hala://project/numeric/float-model-assets/precision_family_declaration",
        "rounding_mode_snapshot": "hala://project/numeric/float-model-assets/rounding_mode_snapshot",
    }
    assert document["runtime_probed"] is False


def test_native_wide_precision_descriptors_export_bridge_catalog() -> None:
    descriptors = native_wide_precision_descriptors()

    assert tuple(descriptor.name.value for descriptor in descriptors) == ("float80", "float128")

    float80, float128 = descriptors
    assert float80.backing_precision == "dd"
    assert float80.native_roundtrip_ready is True
    assert float80.surface_range_proxy is True
    assert float80.min_subnormal_exp2 == -16445

    assert float128.backing_precision == "qd"
    assert float128.native_roundtrip_ready is False
    assert float128.surface_range_proxy is True
    assert float128.min_subnormal_exp2 == -16494


def test_native_wide_precision_descriptors_document_exports_bridge_catalog() -> None:
    descriptors = native_wide_precision_descriptors()
    document = native_wide_precision_descriptors_document()

    assert document == tuple(descriptor.to_dict() for descriptor in descriptors)
    assert tuple(item["name"] for item in document) == ("float80", "float128")
    assert document[0]["native_roundtrip_ready"] is True
    assert document[1]["native_roundtrip_ready"] is False


def test_precision_family_rounding_and_exception_documents_export_frozen_objects() -> None:
    family = precision_family_declaration(PrecisionFamilyName.FLOAT80)
    family_document = precision_family_declaration_document(PrecisionFamilyName.FLOAT80)
    snapshot = rounding_mode_snapshot(
        "toward_zero",
        previous_mode="nearest_even",
        switch_count=2,
        timestamp_ns=1234,
    )
    snapshot_document = rounding_mode_snapshot_document(
        "toward_zero",
        previous_mode="nearest_even",
        switch_count=2,
        timestamp_ns=1234,
    )
    events = (
        ("overflow", 1.0e308, "float-model.test.overflow"),
        ("overflow", 2.0e308, "float-model.test.overflow-repeat"),
        ("inexact", 1.0 / 3.0, "float-model.test.inexact"),
    )
    exception_record = exception_flag_record(events)
    exception_document = exception_flag_record_document(events)

    assert family_document == family.to_dict()
    assert family_document["name"] == "float80"
    assert family_document["mantissa_bits"] == 63
    assert isinstance(family_document["diagnostics"], list)
    assert family_document["diagnostics"][0]["code"] in {
        "HALA_FLOAT_MODEL_NATIVE_WIDE_PRECISION",
        "HALA_FLOAT_MODEL_WIDE_PRECISION_PROXY",
        "HALA_FLOAT_MODEL_NATIVE_WIDE_PRECISION_READY",
    }

    assert snapshot_document == snapshot.to_dict()
    assert snapshot_document == {
        "current_mode": "toward_zero",
        "previous_mode": "nearest_even",
        "timestamp_ns": 1234,
        "switch_count": 2,
        "thread_local": True,
    }

    assert exception_record.active_flags == ("overflow", "inexact")
    assert exception_document["active_flags"] == ["overflow", "inexact"]
    assert exception_document["overflow"]["trigger_count"] == 2
    assert exception_document["overflow"]["first_trigger_location"] == "float-model.test.overflow"
    assert exception_document["overflow"]["last_trigger_value"] == float("inf")
    assert exception_document["inexact"]["trigger_count"] == 1
    assert exception_document["overflow"]["last_trigger_ns"] >= exception_document["overflow"]["first_trigger_ns"]
    assert exception_document["diagnostic_tags"] == [
        "runtime.error_model",
        "runtime.diagnostic_tags",
        "numeric.float_model",
    ]


def test_reference_comparison_archive_document_exports_formal_result_object() -> None:
    archive = reference_comparison_archive(
        1.0 + 2.220446049250313e-16,
        1.0,
        tolerance_abs=3.0e-16,
        tolerance_rel=3.0e-16,
        tolerance_ulp=1,
    )
    document = reference_comparison_archive_document(
        1.0 + 2.220446049250313e-16,
        1.0,
        tolerance_abs=3.0e-16,
        tolerance_rel=3.0e-16,
        tolerance_ulp=1,
    )

    assert document == archive.to_dict()
    assert document["ulp_error"] == 1
    assert document["passed"] is True
    assert document["interpretation"] == "comparison passes only when abs, rel, and ulp gates all pass"


def test_reference_comparison_archive_f80_dd_document_exports_bridge_result_object() -> None:
    archive = reference_comparison_archive_f80_dd(
        (1.0, 0.0),
        (1.0, 0.0),
        tolerance_abs=0.0,
        tolerance_rel=0.0,
        tolerance_ulp=0,
    )
    document = reference_comparison_archive_f80_dd_document(
        (1.0, 0.0),
        (1.0, 0.0),
        tolerance_abs=0.0,
        tolerance_rel=0.0,
        tolerance_ulp=0,
    )

    assert document == archive.to_dict()
    assert document["ulp_error"] == 0
    assert document["passed"] is True
    assert document["interpretation"] in {
        "float80/DD bridge comparison passes only when abs, rel, and float80-ulp gates all pass",
        "native reference comparison archive mirrored from the C float-model core",
    }


def test_reference_comparison_archive_f128_qd_document_exports_bridge_result_object() -> None:
    ulp128 = 2.0**-112
    archive = reference_comparison_archive_f128_qd(
        (1.0, ulp128, 0.0, 0.0),
        (1.0, 0.0, 0.0, 0.0),
        tolerance_abs=2.0 * ulp128,
        tolerance_rel=2.0 * ulp128,
        tolerance_ulp=1,
    )
    document = reference_comparison_archive_f128_qd_document(
        (1.0, ulp128, 0.0, 0.0),
        (1.0, 0.0, 0.0, 0.0),
        tolerance_abs=2.0 * ulp128,
        tolerance_rel=2.0 * ulp128,
        tolerance_ulp=1,
    )

    assert document == archive.to_dict()
    assert archive.ulp_error == 1
    assert archive.passed is True
    assert archive.interpretation in {
        "float128/QD proxy comparison passes only when abs, rel, and float128-ulp gates all pass",
        "native reference comparison archive mirrored from the C float-model core",
    }


def test_reference_compare_batch_document_exports_frozen_formal_context() -> None:
    requests = (
        ReferenceCompareRequest.new("sqrt2", 2.0**0.5, 2.0**0.5, 0.0),
        ReferenceCompareRequest.with_policy(
            "float128-proxy",
            (1.0, 2.0**-112, 0.0, 0.0),
            (1.0, 0.0, 0.0, 0.0),
            tolerance_abs=2.0 * (2.0**-112),
            tolerance_rel=2.0 * (2.0**-112),
            tolerance_ulp=1,
        ),
    )
    snapshot = rounding_mode_snapshot(
        "nearest_away",
        previous_mode="nearest_even",
        switch_count=1,
        timestamp_ns=222,
    )
    exception_record = exception_flag_record((("underflow", 1.0e-308, "float-model.test.underflow"),))

    document = reference_compare_batch_document(
        requests,
        precision_family=PrecisionFamilyName.FLOAT128,
        rounding_snapshot=snapshot,
        exception_record=exception_record,
    )
    batch = execute_reference_compare_batch(
        requests,
        precision_family=PrecisionFamilyName.FLOAT128,
        rounding_snapshot=snapshot,
        exception_record=exception_record,
    )

    assert document == batch.to_dict()
    assert document["request_count"] == 2
    assert document["passed_count"] == 2
    assert document["failed_count"] == 0
    assert document["formal_context"]["precision_family"]["name"] == "float128"
    assert document["formal_context"]["rounding_snapshot"]["current_mode"] == "nearest_away"
    assert document["formal_context"]["exception_flag_record"]["active_flags"] == ["underflow"]
    assert document["requests"][1]["computed"] == [1.0, 2.0**-112, 0.0, 0.0]
    assert document["archives"][1]["interpretation"] in {
        "float128/QD proxy comparison passes only when abs, rel, and float128-ulp gates all pass",
        "native reference comparison archive mirrored from the C float-model core",
    }


def test_reference_compare_batch_uses_float128_qd_policy_when_family_requests_it() -> None:
    ulp128 = 2.0**-112
    batch = execute_reference_compare_batch(
        (
            ReferenceCompareRequest(
                label="float128-bridge-batch",
                computed=(1.0, ulp128, 0.0, 0.0),
                reference=(1.0, 0.0, 0.0, 0.0),
                tolerance_abs=2.0 * ulp128,
                tolerance_rel=2.0 * ulp128,
                tolerance_ulp=1,
            ),
        ),
        precision_family=PrecisionFamilyName.FLOAT128,
    )

    assert batch.formal_context.precision_family.name == PrecisionFamilyName.FLOAT128
    assert batch.requests[0].computed == (1.0, ulp128, 0.0, 0.0)
    assert batch.archives[0].ulp_error == 1
    assert batch.archives[0].passed is True
    assert batch.archives[0].interpretation in {
        "float128/QD proxy comparison passes only when abs, rel, and float128-ulp gates all pass",
        "native reference comparison archive mirrored from the C float-model core",
    }
