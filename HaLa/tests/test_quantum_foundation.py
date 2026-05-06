import os
import json
import subprocess
import tempfile
from pathlib import Path

from hala.quantum import (
    QuantumWorkspaceArtifactCompareReport,
    hala_quantum_archive_workspace,
    hala_quantum_cross_module_readiness_report,
    hala_quantum_delivery_coverage,
    hala_quantum_first_usable_readiness_report,
    hala_quantum_freeze_readiness_report,
    hala_quantum_integration_target_artifact_compare_reports,
    hala_quantum_integration_target_artifact_compare_reports_json,
    hala_quantum_integration_target_artifacts,
    hala_quantum_integration_target_artifacts_json,
    hala_quantum_public_example_catalog,
    hala_quantum_workspace_artifact_compare,
    hala_quantum_workspace_artifact_compare_report_json,
    hala_quantum_workspace_artifact_compare_reports,
    hala_quantum_workspace_artifact_compare_reports_json,
    hala_quantum_workspace_bundle_artifact_compare_reports,
    hala_quantum_workspace_bundle_json,
)

ROOT = Path(__file__).resolve().parents[1]
HALA_COMMON_MANIFEST = "rsrc/hala-common/Cargo.toml"


def _format_command_failure(command, probe):
    return (
        f"command failed: {' '.join(command)}\n"
        f"return code: {probe.returncode}\n"
        f"stdout:\n{probe.stdout}\n"
        f"stderr:\n{probe.stderr}"
    )


def test_rust_stabilizer_contract_cargo_lane():
    env = dict(os.environ)
    compile_command = [
        "cargo",
        "check",
        "--manifest-path",
        HALA_COMMON_MANIFEST,
        "--example",
        "quantum_stabilizer_contract",
    ]
    compile_probe = subprocess.run(
        compile_command,
        cwd=ROOT,
        env=env,
        capture_output=True,
        text=True,
        check=False,
    )

    assert compile_probe.returncode == 0, _format_command_failure(
        compile_command,
        compile_probe,
    )

    if env.get("HALA_C_LIB_DIR"):
        runtime_command = [
            "cargo",
            "run",
            "--manifest-path",
            HALA_COMMON_MANIFEST,
            "--example",
            "quantum_stabilizer_contract",
        ]
        runtime_probe = subprocess.run(
            runtime_command,
            cwd=ROOT,
            env=env,
            capture_output=True,
            text=True,
            check=False,
        )

        assert runtime_probe.returncode == 0, _format_command_failure(
            runtime_command,
            runtime_probe,
        )


def test_workspace_artifact_compare_reports_are_stable():
    reports_first = hala_quantum_workspace_artifact_compare_reports()
    reports_second = hala_quantum_workspace_artifact_compare_reports()

    assert reports_first == reports_second
    assert len(reports_first) == 20
    assert (
        reports_first[0].left_asset_id,
        reports_first[0].right_asset_id,
    ) == ("measurement.teaching.bell.v1", "measurement.vqe.h2.iter12.v1")
    assert (
        reports_first[-1].left_asset_id,
        reports_first[-1].right_asset_id,
    ) == ("variational.teaching.bell.v1", "variational.vqe.h2.v1")


def test_workspace_artifact_compare_report_contract():
    report = hala_quantum_workspace_artifact_compare(
        "measurement.teaching.bell.v1",
        "measurement.vqe.h2.iter12.v1",
    )

    assert isinstance(report, QuantumWorkspaceArtifactCompareReport)
    assert report.comparable is True
    assert report.same_asset_kind is True
    assert report.same_storage_kind is False
    assert report.same_source_kind is True
    assert report.same_public_sample is True
    assert report.shared_workflow_count == 1
    assert report.difference_count == 6


def test_workspace_artifact_compare_report_json_contract():
    reports = hala_quantum_workspace_artifact_compare_reports()
    report = hala_quantum_workspace_artifact_compare(
        "measurement.teaching.bell.v1",
        "measurement.vqe.h2.iter12.v1",
    )

    assert json.loads(hala_quantum_workspace_artifact_compare_report_json(report)) == report.to_dict()
    assert json.loads(hala_quantum_workspace_artifact_compare_reports_json()) == [
        item.to_dict() for item in reports
    ]


def test_integration_target_artifact_views_match_api_contract():
    integration_target = "desktop_shell_workspace"
    artifacts = hala_quantum_integration_target_artifacts(integration_target)
    reports = hala_quantum_integration_target_artifact_compare_reports(integration_target)
    artifact_ids = {artifact.asset_id for artifact in artifacts}
    expected_reports = tuple(
        item
        for item in hala_quantum_workspace_artifact_compare_reports()
        if item.left_asset_id in artifact_ids and item.right_asset_id in artifact_ids
    )

    assert all(integration_target in item.integration_targets for item in artifacts)
    assert json.loads(hala_quantum_integration_target_artifacts_json(integration_target)) == [
        item.to_dict() for item in artifacts
    ]
    assert json.loads(
        hala_quantum_integration_target_artifact_compare_reports_json(integration_target)
    ) == [item.to_dict() for item in reports]
    assert reports == expected_reports


def test_delivery_coverage_freeze_contract():
    coverage = hala_quantum_delivery_coverage()

    for category in (
        "function",
        "performance",
        "diagnostic",
        "documentation",
        "template",
        "public_sample",
    ):
        assert getattr(coverage, category)

    assert {
        "function": len(coverage.function),
        "performance": len(coverage.performance),
        "diagnostic": len(coverage.diagnostic),
        "documentation": len(coverage.documentation),
        "template": len(coverage.template),
        "public_sample": len(coverage.public_sample),
    } == {
        "function": 6,
        "performance": 5,
        "diagnostic": 8,
        "documentation": 7,
        "template": 5,
        "public_sample": 5,
    }
    assert "unified_quantum_state" in coverage.function
    assert "quantum.circuit.package" in coverage.diagnostic
    assert (
        "src/hala/quantum/assets/quantum_public_examples.json#example.vqe.h2"
        in coverage.public_sample
    )


def test_freeze_readiness_report_contract():
    report = hala_quantum_freeze_readiness_report()

    assert report.status == "ready"
    assert report.acceptance_all_passed is True
    assert report.blocking_reasons == ()
    assert report.pending_first_usable_promotions == ()


def test_first_usable_readiness_report_contract():
    report = hala_quantum_first_usable_readiness_report()

    assert report.status == "ready"
    assert report.current_stage == "first_usable"
    assert report.pending_promotion_capability_ids == ()
    assert report.blocking_bridge_ids == ()


def test_cross_module_readiness_report_contract():
    report = hala_quantum_cross_module_readiness_report()

    assert report.status == "blocked"
    assert report.pending_promotion_capability_ids == (
        "density_matrix_noise_propagation_preflight",
    )
    assert report.blocking_reasons == ("promotion_candidates",)


def test_workspace_bundle_and_archive_compare_reports_contract():
    reports = hala_quantum_workspace_artifact_compare_reports()
    bundle_reports = hala_quantum_workspace_bundle_artifact_compare_reports("example.teaching.bell")
    bundle_payload = json.loads(hala_quantum_workspace_bundle_json("example.teaching.bell"))

    assert len(bundle_payload["workspace_artifact_compare_reports"]) == 10
    assert bundle_payload["workspace_artifact_compare_reports"] == [item.to_dict() for item in bundle_reports]

    with tempfile.TemporaryDirectory() as tmpdir:
        written = hala_quantum_archive_workspace(tmpdir)
        compare_reports_path = Path(written["workspace_artifact_compare_reports"])

        assert compare_reports_path.is_file()
        archived_reports = json.loads(compare_reports_path.read_text(encoding="utf-8"))

    assert len(archived_reports) == 20
    assert archived_reports == [item.to_dict() for item in reports]


def test_workspace_bundle_and_archive_freeze_exports_match_api_contract():
    example_id = "example.vqe.h2"
    delivery_coverage = hala_quantum_delivery_coverage()
    freeze_report = hala_quantum_freeze_readiness_report()
    first_usable_report = hala_quantum_first_usable_readiness_report()
    cross_module_report = hala_quantum_cross_module_readiness_report()
    public_example_catalog = hala_quantum_public_example_catalog()
    public_example_reference = next(
        item for item in public_example_catalog if item.example_id == example_id
    )
    bundle_payload = json.loads(hala_quantum_workspace_bundle_json(example_id))

    assert bundle_payload["delivery_coverage"] == delivery_coverage.to_dict()
    assert bundle_payload["freeze_readiness_report"] == freeze_report.to_dict()
    assert bundle_payload["first_usable_readiness_report"] == first_usable_report.to_dict()
    assert bundle_payload["cross_module_readiness_report"] == cross_module_report.to_dict()
    assert bundle_payload["public_example_reference"] == public_example_reference.to_dict()

    with tempfile.TemporaryDirectory() as tmpdir:
        written = hala_quantum_archive_workspace(tmpdir)

        assert json.loads(Path(written["delivery_coverage"]).read_text(encoding="utf-8")) == (
            delivery_coverage.to_dict()
        )
        assert json.loads(
            Path(written["freeze_readiness_report"]).read_text(encoding="utf-8")
        ) == freeze_report.to_dict()
        assert json.loads(
            Path(written["first_usable_readiness_report"]).read_text(encoding="utf-8")
        ) == first_usable_report.to_dict()
        assert json.loads(
            Path(written["cross_module_readiness_report"]).read_text(encoding="utf-8")
        ) == cross_module_report.to_dict()
        assert json.loads(
            Path(written["public_example_catalog"]).read_text(encoding="utf-8")
        ) == [item.to_dict() for item in public_example_catalog]
