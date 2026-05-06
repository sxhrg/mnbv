import json
import tempfile
from pathlib import Path

import pytest

from hala.quantum import (
    hala_quantum_acceptance_case,
    hala_quantum_acceptance_case_asset,
    hala_quantum_acceptance_cases,
    hala_quantum_acceptance_suite,
    hala_quantum_archive_workspace,
    hala_quantum_archive_records,
    hala_quantum_archive_records_json,
    hala_quantum_asset_text,
    hala_quantum_asset_manifest,
    hala_quantum_asset_manifest_json,
    hala_quantum_foundation_manifest_json,
    hala_quantum_integration_target_artifacts,
    hala_quantum_integration_target_assets,
    hala_quantum_integration_target_assets_json,
    hala_quantum_noise_model_templates,
    hala_quantum_noise_template,
    hala_quantum_noise_template_asset,
    hala_quantum_noise_template_assets,
    hala_quantum_noise_template_index,
    hala_quantum_public_example_assets,
    hala_quantum_public_example_asset,
    hala_quantum_public_example_bundle,
    hala_quantum_public_example_catalog,
    hala_quantum_public_example_catalog_json,
    hala_quantum_public_examples,
    hala_quantum_workspace_bundle,
    hala_quantum_workspace_bundle_names,
    hala_quantum_workflow_artifact_compare_reports,
    hala_quantum_workflow_artifact_compare_reports_json,
    hala_quantum_workflow_assets,
    hala_quantum_workflow_assets_json,
    hala_quantum_workflow_artifacts,
    hala_quantum_workflow_artifacts_json,
    hala_quantum_workspace_assets,
    hala_quantum_workspace_assets_json,
    hala_quantum_workspace_artifacts,
    hala_quantum_workspace_artifacts_json,
    hala_quantum_workspace_bundle_artifact_compare_reports,
    hala_quantum_workspace_bundle_artifact_compare_reports_json,
    hala_quantum_workspace_bundle_artifacts,
    hala_quantum_workspace_bundle_artifacts_json,
    hala_quantum_workspace_entry,
    hala_quantum_workspace_entry_json,
    hala_quantum_state_asset_from_mapping,
)


def test_public_json_helpers_match_typed_exports_and_archive_payloads() -> None:
    asset_manifest_json = hala_quantum_asset_manifest_json()
    archive_records_json = hala_quantum_archive_records_json()
    public_example_catalog_json = hala_quantum_public_example_catalog_json()
    workspace_assets_json = hala_quantum_workspace_assets_json()
    workspace_artifacts_json = hala_quantum_workspace_artifacts_json()
    workspace_entry_json = hala_quantum_workspace_entry_json()

    assert json.loads(asset_manifest_json) == hala_quantum_asset_manifest()
    assert json.loads(archive_records_json) == [
        item.to_dict() for item in hala_quantum_archive_records()
    ]
    assert json.loads(public_example_catalog_json) == [
        item.to_dict() for item in hala_quantum_public_example_catalog()
    ]
    assert json.loads(workspace_assets_json) == [
        item.to_dict() for item in hala_quantum_workspace_assets()
    ]
    assert json.loads(workspace_artifacts_json) == [
        item.to_dict() for item in hala_quantum_workspace_artifacts()
    ]
    assert json.loads(workspace_entry_json) == hala_quantum_workspace_entry().to_dict()

    with tempfile.TemporaryDirectory() as tmpdir:
        written = hala_quantum_archive_workspace(tmpdir)

        assert Path(written["asset_manifest"]).read_text(encoding="utf-8") == asset_manifest_json
        assert Path(written["archive_records"]).read_text(encoding="utf-8") == archive_records_json
        assert (
            Path(written["public_example_catalog"]).read_text(encoding="utf-8")
            == public_example_catalog_json
        )
        assert Path(written["workspace_assets"]).read_text(encoding="utf-8") == workspace_assets_json
        assert Path(written["workspace_artifacts"]).read_text(encoding="utf-8") == workspace_artifacts_json
        assert Path(written["workspace_entry"]).read_text(encoding="utf-8") == workspace_entry_json


def test_integration_target_routes_cover_workspace_assets_and_artifacts() -> None:
    task_scheduler_assets = hala_quantum_integration_target_assets("task_scheduler")
    visualization_artifacts = hala_quantum_integration_target_artifacts("unified_visualization")

    assert [item.object_id for item in task_scheduler_assets] == [
        "unified_quantum_state",
        "circuit_engineering_package_asset",
    ]
    assert [item.asset_id for item in visualization_artifacts] == [
        "package.teaching.bell.v1",
        "package.vqe.h2.v1",
    ]
    assert all("task_scheduler" in item.integration_targets for item in task_scheduler_assets)
    assert all(
        "unified_visualization" in item.integration_targets
        for item in visualization_artifacts
    )


def test_workflow_views_route_real_workspace_artifacts() -> None:
    measurement_artifacts = hala_quantum_workflow_artifacts("measurement_sampling")
    variational_artifacts = hala_quantum_workflow_artifacts("variational_algorithm_experiment")

    assert [item.asset_id for item in measurement_artifacts] == [
        "measurement.teaching.bell.v1",
        "measurement.vqe.h2.iter12.v1",
    ]
    assert all("measurement_sampling" in item.workflow_ids for item in measurement_artifacts)
    assert [item.asset_id for item in variational_artifacts] == [
        "variational.teaching.bell.v1",
        "package.vqe.h2.v1",
        "state.vqe.h2.sparse.v1",
        "snapshot.vqe.h2.iter12.v1",
        "measurement.vqe.h2.iter12.v1",
        "noise.amplitude_damping.1q.v1",
        "variational.vqe.h2.v1",
        "state.vqe_sparse.v1",
    ]


def test_workflow_scoped_artifact_helpers_reject_unknown_workflows() -> None:
    with pytest.raises(ValueError, match="non-empty workflow id"):
        hala_quantum_workflow_artifacts("")

    for helper in (
        hala_quantum_workflow_assets_json,
        hala_quantum_workflow_artifacts,
        hala_quantum_workflow_artifacts_json,
        hala_quantum_workflow_artifact_compare_reports,
        hala_quantum_workflow_artifact_compare_reports_json,
    ):
        with pytest.raises(KeyError, match="unknown quantum workflow: workflow.missing"):
            helper("workflow.missing")


def test_integration_target_asset_json_helpers_reject_unknown_targets() -> None:
    with pytest.raises(KeyError, match="unknown quantum integration target: integration.missing"):
        hala_quantum_integration_target_assets_json("integration.missing")


def test_workspace_artifact_exports_preserve_frozen_object_identity() -> None:
    bell_bundle = hala_quantum_workspace_bundle_artifacts("example.teaching.bell")
    bundle_json = json.loads(hala_quantum_workspace_bundle_artifacts_json("example.teaching.bell"))

    assert [
        (item.asset_id, item.object_family, item.object_role)
        for item in bell_bundle
    ] == [
        ("package.teaching.bell.v1", "circuit_engineering_package_asset", "circuit_package"),
        ("state.teaching.bell.v1", "unified_quantum_state", "state_vector"),
        ("snapshot.teaching.bell.step3.v1", "state_snapshot_asset", "snapshot"),
        ("measurement.teaching.bell.v1", "measurement_archive_asset", "measurement_archive"),
        ("noise.readout.2q.v1", "noise_model_template_asset", "noise_template"),
        ("variational.teaching.bell.v1", "variational_experiment_record_asset", "variational_record"),
    ]
    assert bundle_json[1]["object_family"] == "unified_quantum_state"
    assert bundle_json[1]["object_role"] == "state_vector"
    assert bundle_json[3]["object_family"] == "measurement_archive_asset"
    assert bundle_json[3]["object_role"] == "measurement_archive"


def test_workflow_compare_reports_stay_within_workflow_scope() -> None:
    reports = hala_quantum_workflow_artifact_compare_reports("measurement_sampling")

    assert len(reports) == 1
    assert reports[0].left_asset_id == "measurement.teaching.bell.v1"
    assert reports[0].right_asset_id == "measurement.vqe.h2.iter12.v1"
    assert reports[0].comparable
    assert reports[0].shared_workflow_count == 1
    assert reports[0].difference_count == 6


def test_scoped_workspace_json_helpers_match_typed_exports() -> None:
    workflow_asset_id = "variational_algorithm_experiment"
    workflow_artifact_id = "measurement_sampling"
    integration_target = "unified_visualization"
    example_id = "example.teaching.bell"

    assert json.loads(hala_quantum_workflow_assets_json(workflow_asset_id)) == [
        item.to_dict() for item in hala_quantum_workflow_assets(workflow_asset_id)
    ]
    assert json.loads(hala_quantum_workflow_artifacts_json(workflow_artifact_id)) == [
        item.to_dict() for item in hala_quantum_workflow_artifacts(workflow_artifact_id)
    ]
    assert json.loads(hala_quantum_workflow_artifact_compare_reports_json(workflow_artifact_id)) == [
        item.to_dict() for item in hala_quantum_workflow_artifact_compare_reports(workflow_artifact_id)
    ]
    assert json.loads(hala_quantum_integration_target_assets_json(integration_target)) == [
        item.to_dict() for item in hala_quantum_integration_target_assets(integration_target)
    ]
    assert json.loads(hala_quantum_workspace_bundle_artifacts_json(example_id)) == [
        item.to_dict() for item in hala_quantum_workspace_bundle_artifacts(example_id)
    ]
    assert json.loads(hala_quantum_workspace_bundle_artifact_compare_reports_json(example_id)) == [
        item.to_dict() for item in hala_quantum_workspace_bundle_artifact_compare_reports(example_id)
    ]


def test_frozen_alias_exports_match_typed_asset_lookups() -> None:
    assert hala_quantum_foundation_manifest_json() == hala_quantum_asset_text(
        "quantum_foundation_freeze_manifest"
    )
    assert hala_quantum_acceptance_cases() == hala_quantum_acceptance_suite()
    assert hala_quantum_acceptance_case_asset("ghz_stabilizer") == hala_quantum_acceptance_case(
        "ghz_stabilizer"
    )
    assert hala_quantum_noise_template_assets() == hala_quantum_noise_model_templates()
    assert hala_quantum_noise_template_asset("noise.readout.2q.v1") == hala_quantum_noise_template(
        "noise.readout.2q.v1"
    )
    assert hala_quantum_public_example_asset("example.vqe.h2") == hala_quantum_public_example_bundle(
        "example.vqe.h2"
    )
    assert set(hala_quantum_noise_template_index()) == {
        item.metadata.asset_id for item in hala_quantum_noise_template_assets()
    }


def test_public_example_and_workspace_bundle_aliases_stay_in_sync() -> None:
    public_examples = hala_quantum_public_examples()
    vqe_bundle = hala_quantum_public_example_bundle("example.vqe.h2")

    assert hala_quantum_public_example_assets() == public_examples
    assert hala_quantum_public_example_asset("example.vqe.h2") == vqe_bundle
    assert hala_quantum_workspace_bundle("example.vqe.h2") == vqe_bundle
    assert hala_quantum_workspace_bundle_names() == tuple(
        item.example_id for item in hala_quantum_public_example_assets()
    )


def test_density_matrix_assets_flag_non_hermitian_and_negative_diagonal_semantics() -> None:
    state = hala_quantum_state_asset_from_mapping(
        {
            "asset_id": "state.test.invalid_density.v1",
            "display_name": "invalid_density",
            "workspace_path": "workspace/quantum/tests/invalid_density.json",
            "producer": "hala.quantum.tests",
            "scenario_tag": "unit_test",
            "workflow_tag": "gate_noise_simulation",
            "diagnostic_tag": "quantum.test.invalid_density",
            "source_format": "none",
            "target_format": "none",
            "unit_kind": "probability",
            "storage_kind": "density_matrix",
            "encoding": "density_row_major",
            "scalar_type": "complex128",
            "qubit_count": 1,
            "matrix": [
                [complex(1.1, 0.0001), complex(0.25, 0.5)],
                [complex(0.25, 0.5), complex(-0.1, 0.0)],
            ],
        }
    )

    codes = {item.code for item in state.diagnostics}

    assert "HALA_QUANTUM_DENSITY_MATRIX_HERMITIAN_MISMATCH" in codes
    assert "HALA_QUANTUM_DENSITY_MATRIX_DIAGONAL_NEGATIVE" in codes
    assert "HALA_QUANTUM_STATE_ACCEPTANCE_READY" not in codes


def test_sparse_state_assets_require_unique_sorted_nonzero_terms() -> None:
    state = hala_quantum_state_asset_from_mapping(
        {
            "asset_id": "state.test.invalid_sparse.v1",
            "display_name": "invalid_sparse",
            "workspace_path": "workspace/quantum/tests/invalid_sparse.json",
            "producer": "hala.quantum.tests",
            "scenario_tag": "unit_test",
            "workflow_tag": "variational_algorithm_experiment",
            "diagnostic_tag": "quantum.test.invalid_sparse",
            "source_format": "none",
            "target_format": "none",
            "unit_kind": "probability",
            "storage_kind": "sparse_state",
            "encoding": "sparse_coo",
            "scalar_type": "complex128",
            "qubit_count": 2,
            "terms": [
                {"basis_index": 2, "amplitude": complex(0.0, 1.0)},
                {"basis_index": 2, "amplitude": complex(1.0, 0.0)},
                {"basis_index": 1, "amplitude": complex(0.0, 0.0)},
            ],
        }
    )

    codes = {item.code for item in state.diagnostics}

    assert "HALA_QUANTUM_SPARSE_INDEX_DUPLICATE" in codes
    assert "HALA_QUANTUM_SPARSE_INDEX_ORDER_INVALID" in codes
    assert "HALA_QUANTUM_SPARSE_ZERO_AMPLITUDE" in codes
    assert "HALA_QUANTUM_STATE_ACCEPTANCE_READY" not in codes
