import hala
from hala.core import (
    phase1_delivery_guard_bundle_document,
    foundation_manifest,
    phase1_release_train_bundle_document,
    publish_offline_delivery_manifest,
    units_offline_delivery_bundle_document,
    units_offline_package_index_document,
    units_distribution_manifest_document,
)


def test_publish_offline_delivery_manifest_is_public_and_traces_native_registry():
    manifest = publish_offline_delivery_manifest()
    top_level_manifest = hala.publish_offline_delivery_manifest()

    assert top_level_manifest["packet"] == manifest["packet"]
    assert manifest["packet"] == "P1-PUBLISH-OFFLINE-DELIVERY-001"
    assert manifest["stage"] == "first_usable_capability"
    assert manifest["version_tag"] == "hala.publish.offline_delivery.v1"
    assert manifest["plan_reference"] == "HaLa-PLAN-01"
    assert manifest["formal_objects"] == [
        "installation_image",
        "component_manifest",
        "driver_check_result",
        "incremental_patch",
        "rollback_image",
        "offline_package_index",
    ]
    assert manifest["acceptance_report"]["has_minimum_desktop_delivery_set"] is True
    assert manifest["acceptance_report"]["has_full_release_set"] is True
    assert "csrc/include/hala/shell/delivery_registry.h" in manifest["source_docs"]["native_surface"]
    assert "csrc/include/hala/shell/offline_distribution_registry.h" in manifest["source_docs"]["native_surface"]
    assert "csrc/include/hala/shell/release_train_registry.h" in manifest["source_docs"]["native_surface"]
    assert "csrc/shell/delivery/delivery_registry.cpp" in manifest["source_docs"]["native_surface"]
    assert "csrc/shell/delivery/offline_distribution_registry.cpp" in manifest["source_docs"]["native_surface"]
    assert "csrc/shell/delivery/release_train_registry.cpp" in manifest["source_docs"]["native_surface"]
    assert "csrc/tests/test_shell_delivery_registry.cpp" in manifest["source_docs"]["validation_surface"]
    assert "csrc/tests/test_shell_offline_distribution.cpp" in manifest["source_docs"]["validation_surface"]
    assert "csrc/tests/test_shell_release_train_registry.cpp" in manifest["source_docs"]["validation_surface"]
    assert "ops/scripts/run_phase1_installed_package_smoke.ps1" in manifest["asset_paths"]
    assert "rsrc/hala-numeric/distribution/units_offline_distribution_manifest.json" in manifest["asset_paths"]
    assert "rsrc/hala-numeric/distribution/units_offline_delivery_bundle.json" in manifest["asset_paths"]
    assert "rsrc/hala-numeric/distribution/units_offline_package_index.json" in manifest["asset_paths"]
    assert "rsrc/hala-numeric/distribution/phase1_delivery_guard_bundle.json" in manifest["asset_paths"]
    assert "rsrc/hala-numeric/distribution/phase1_release_train_bundle.json" in manifest["asset_paths"]
    assert any(item["object_id"] == "rollback_image" and item["state"] == "available" for item in manifest["artifacts"])
    assert any(item["object_id"] == "incremental_patch" and item["artifact_id"] == "incremental_patch.core" for item in manifest["artifacts"])
    assert any(
        item["object_id"] == "offline_package_index"
        and item["source_path"] == "rsrc/hala-numeric/distribution/units_offline_package_index.json"
        for item in manifest["artifacts"]
    )


def test_publish_offline_delivery_is_part_of_foundation_manifest():
    manifest = foundation_manifest()

    assert "publish_offline_delivery" in manifest
    assert manifest["publish_offline_delivery"]["packet"] == "P1-PUBLISH-OFFLINE-DELIVERY-001"
    assert manifest["master_application_integration"]["priority_recommendation"]["lane_id"] == "publish_offline_delivery"


def test_units_distribution_manifest_document_stays_available():
    document = units_distribution_manifest_document()

    assert document["manifest_id"] == "distribution_manifest.units_foundation"
    assert document["delivery_routes"]["publish_distribution"] == "hala://distribution/numeric/units"
    assert "violation_diagnostic_evidence" in document["required_formal_objects"]


def test_units_offline_delivery_bundle_document_stays_available():
    document = units_offline_delivery_bundle_document()

    assert document["package_id"] == "package.enterprise.units_bundle"
    assert document["entry_id"] == "workspace_entry.direction01.offline_delivery"
    assert len(document["artifacts"]) == 6
    assert any(item["kind"] == "offline_package_index" for item in document["artifacts"])
    assert any(
        item["artifact_id"] == "units_offline_package_index"
        and item["source_path"] == "rsrc/hala-numeric/distribution/units_offline_package_index.json"
        for item in document["artifacts"]
    )


def test_units_offline_package_index_document_tracks_full_release_inventory():
    document = units_offline_package_index_document()

    assert document["package_id"] == "package.enterprise.units_foundation"
    assert len(document["artifacts"]) == 6
    assert any(
        item["artifact_id"] == "incremental_patch.core"
        and item["logical_asset"] == "delivery/incremental_patch.msp"
        for item in document["artifacts"]
    )
    assert any(
        item["artifact_id"] == "rollback_image.core"
        and item["logical_asset"] == "delivery/rollback_image.zip"
        for item in document["artifacts"]
    )


def test_phase1_release_train_bundle_document_stays_available():
    document = phase1_release_train_bundle_document()

    assert document["release_candidate_id"] == "release_candidate.2026.03"
    assert len(document["direction_convergence"]) == 2
    assert len(document["release_batches"]) == 1


def test_phase1_delivery_guard_bundle_document_stays_available():
    document = phase1_delivery_guard_bundle_document()

    assert document["bundle_id"] == "delivery_guard.phase1.windows"
    assert document["manifest_source_path"] == "rsrc/hala-numeric/distribution/units_offline_distribution_manifest.json"
    assert len(document["evidence"]) == 4
    assert any(item["kind"] == "windows_regression_gate_script" for item in document["evidence"])
