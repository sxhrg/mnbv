from __future__ import annotations

import json
from dataclasses import replace
from pathlib import Path
import tempfile

import pytest

import hala.image as hala_image
import hala.image.foundation as image_foundation


def _patch_frozen_payload(monkeypatch: pytest.MonkeyPatch, asset_name: str, mutator) -> None:
    original = image_foundation._hala_image_frozen_asset_payload

    def _tampered(name: str):
        payload = original(name)
        if name == asset_name:
            mutator(payload)
        return payload

    monkeypatch.setattr(image_foundation, "_hala_image_frozen_asset_payload", _tampered)


def test_frozen_acceptance_report_fails_fast_on_quartet_semantic_drift(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    def _mutate(payload: dict[str, object]) -> None:
        payload["evaluations"][0]["sample_package"]["precision_card"]["stage"] = "first_usable"

    _patch_frozen_payload(
        monkeypatch,
        "image_pixel_colorspace_acceptance_report",
        _mutate,
    )

    with pytest.raises(ValueError, match="precision_stage_not_foundation_frozen"):
        image_foundation.image_acceptance_report(public_only=True)


def test_frozen_workspace_entry_fails_fast_on_quartet_semantic_drift(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    def _mutate(payload: dict[str, object]) -> None:
        payload["precision_card"]["stage"] = "first_usable"

    _patch_frozen_payload(
        monkeypatch,
        "image_pixel_colorspace_visual_result_object_package",
        _mutate,
    )

    with pytest.raises(ValueError, match="precision_stage_not_foundation_frozen"):
        image_foundation.hala_image_workspace_entry()


def test_frozen_visual_result_object_package_fails_fast_on_quartet_semantic_drift(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    def _mutate(payload: dict[str, object]) -> None:
        payload["precision_card"]["stage"] = "first_usable"

    _patch_frozen_payload(
        monkeypatch,
        "image_pixel_colorspace_visual_result_object_package",
        _mutate,
    )

    with pytest.raises(ValueError, match="precision_stage_not_foundation_frozen"):
        image_foundation.frozen_image_visual_result_object_package()


def test_frozen_processing_cache_package_fails_fast_on_quartet_semantic_drift(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    def _mutate(payload: dict[str, object]) -> None:
        payload["conversion_trajectory_record"]["path"] = ["srgb"]

    _patch_frozen_payload(
        monkeypatch,
        "image_pixel_colorspace_processing_cache_package",
        _mutate,
    )

    with pytest.raises(ValueError, match="trace_destination_path_mismatch"):
        image_foundation.frozen_image_processing_cache_package()


def test_build_processing_cache_package_preserves_prophoto_adaptation_trace_contract() -> None:
    package = image_foundation.build_image_processing_cache_package(
        source_pixel_values=(0.8, 0.35, 0.15),
        destination_colorspace="prophoto",
        sample_count=8,
    )

    adaptation = next(
        diag
        for diag in package.conversion_trajectory_record.diagnostics
        if diag.code == "HALA_IMAGE_ILLUMINANT_ADAPTATION_APPLIED"
    )
    assert adaptation.context["adaptation_count"] == 1
    assert adaptation.context["adaptations"] == (
        {
            "edge": "working_rgb_to_destination",
            "source_illuminant": "D65",
            "destination_illuminant": "D50",
            "colorspace": "prophoto",
        },
    )


def test_image_foundation_quartet_rejects_missing_illuminant_adaptation_diagnostic() -> None:
    package = image_foundation.build_image_processing_cache_package(
        source_pixel_values=(0.8, 0.35, 0.15),
        destination_colorspace="prophoto",
        sample_count=8,
    )
    trace = replace(
        package.conversion_trajectory_record,
        diagnostics=tuple(
            diag
            for diag in package.conversion_trajectory_record.diagnostics
            if diag.code != "HALA_IMAGE_ILLUMINANT_ADAPTATION_APPLIED"
        ),
    )

    with pytest.raises(ValueError, match="trace_illuminant_adaptation_diagnostic_missing"):
        image_foundation._require_image_foundation_quartet(
            package.pixel_object,
            package.color_space_table,
            trace,
            package.precision_card,
        )


def test_image_foundation_quartet_rejects_mismatched_illuminant_adaptation_context() -> None:
    package = image_foundation.build_image_processing_cache_package(
        source_pixel_values=(0.8, 0.35, 0.15),
        destination_colorspace="prophoto",
        sample_count=8,
    )
    trace = replace(
        package.conversion_trajectory_record,
        diagnostics=tuple(
            replace(
                diag,
                context={
                    **diag.context,
                    "adaptation_count": 1,
                    "adaptations": (
                        {
                            "edge": "working_rgb_to_destination",
                            "source_illuminant": "D50",
                            "destination_illuminant": "D65",
                            "colorspace": "prophoto",
                        },
                    ),
                },
            )
            if diag.code == "HALA_IMAGE_ILLUMINANT_ADAPTATION_APPLIED"
            else diag
            for diag in package.conversion_trajectory_record.diagnostics
        ),
    )

    with pytest.raises(ValueError, match="trace_illuminant_adaptation_context_mismatch"):
        image_foundation._require_image_foundation_quartet(
            package.pixel_object,
            package.color_space_table,
            trace,
            package.precision_card,
        )


def test_image_foundation_quartet_rejects_trace_ready_diagnostic_context_drift() -> None:
    package = image_foundation.build_image_processing_cache_package()
    trace = replace(
        package.conversion_trajectory_record,
        diagnostics=tuple(
            replace(
                diag,
                context={
                    **diag.context,
                    "path": ("srgb", "lab"),
                },
            )
            if diag.code == "HALA_IMAGE_CONVERSION_TRACE_READY"
            else diag
            for diag in package.conversion_trajectory_record.diagnostics
        ),
    )

    with pytest.raises(ValueError, match="trace_path_diagnostic_mismatch"):
        image_foundation._require_image_foundation_quartet(
            package.pixel_object,
            package.color_space_table,
            trace,
            package.precision_card,
        )


def test_image_foundation_quartet_rejects_color_space_table_diagnostic_context_drift() -> None:
    package = image_foundation.build_image_processing_cache_package()
    color_space_table = replace(
        package.color_space_table,
        diagnostics=tuple(
            replace(
                diag,
                context={
                    **diag.context,
                    "record_count": 1,
                },
            )
            if diag.code == "HALA_IMAGE_COLORSPACE_TABLE_FROZEN"
            else diag
            for diag in package.color_space_table.diagnostics
        ),
    )

    with pytest.raises(ValueError, match="color_space_table_record_count_diagnostic_mismatch"):
        image_foundation._require_image_foundation_quartet(
            package.pixel_object,
            color_space_table,
            package.conversion_trajectory_record,
            package.precision_card,
        )


def test_image_foundation_quartet_rejects_precision_ready_diagnostic_context_drift() -> None:
    package = image_foundation.build_image_processing_cache_package()
    precision_card = replace(
        package.precision_card,
        diagnostics=tuple(
            replace(
                diag,
                context={
                    **diag.context,
                    "contract_level": "internal_validation_only",
                },
            )
            if diag.code == "HALA_IMAGE_PRECISION_CARD_READY"
            else diag
            for diag in package.precision_card.diagnostics
        ),
    )

    with pytest.raises(ValueError, match="precision_contract_level_diagnostic_mismatch"):
        image_foundation._require_image_foundation_quartet(
            package.pixel_object,
            package.color_space_table,
            package.conversion_trajectory_record,
            precision_card,
        )


def test_frozen_acceptance_report_fails_fast_on_public_case_pass_drift(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    def _mutate(payload: dict[str, object]) -> None:
        payload["evaluations"][0]["passed"] = False
        payload["metrics"]["public_acceptance_case_pass_ratio"] = 2.0 / 3.0
        payload["passed"] = False

    _patch_frozen_payload(
        monkeypatch,
        "image_pixel_colorspace_acceptance_report",
        _mutate,
    )

    with pytest.raises(ValueError, match="acceptance_evaluation_passed_mismatch"):
        image_foundation.image_acceptance_report(public_only=True)


def test_frozen_workspace_entry_fails_fast_on_acceptance_report_pass_drift(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    def _mutate(payload: dict[str, object]) -> None:
        payload["passed"] = False

    _patch_frozen_payload(
        monkeypatch,
        "image_pixel_colorspace_acceptance_report",
        _mutate,
    )

    with pytest.raises(ValueError, match="acceptance_report_passed_mismatch"):
        image_foundation.hala_image_workspace_entry()


def test_frozen_foundation_packet_fails_fast_when_external_bridge_exit_plan_drifts(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    def _mutate(payload: dict[str, object]) -> None:
        payload["internal_validation_capabilities"] = [
            item
            for item in payload["internal_validation_capabilities"]
            if item != "external_bridge_exit_plan"
        ]

    _patch_frozen_payload(
        monkeypatch,
        "image_pixel_colorspace_foundation_packet",
        _mutate,
    )

    with pytest.raises(ValueError, match="foundation_external_bridge_exit_plan_missing"):
        image_foundation.frozen_image_foundation_packet()


def test_frozen_foundation_packet_fails_fast_when_public_bundle_absorbs_internal_bridge_sample(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    def _mutate(payload: list[dict[str, object]]) -> None:
        payload[0]["sample_id"] = "image_internal_wide_gamut_bridge"
        payload[0]["asset_path"] = "dataset_and_evaluation_sample_pack/image_internal_wide_gamut_bridge"

    _patch_frozen_payload(
        monkeypatch,
        "image_pixel_colorspace_public_regression_samples",
        _mutate,
    )

    with pytest.raises(ValueError, match="foundation_public_bundle_contains_internal_bridge_sample"):
        image_foundation.frozen_image_foundation_packet()


def test_frozen_foundation_packet_fails_fast_when_public_algorithm_chain_workflow_drifts(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    def _mutate(payload: list[dict[str, object]]) -> None:
        algorithm_chain = next(
            item for item in payload if item["sample_id"] == "image_algorithm_chain_lab_projection"
        )
        algorithm_chain["workflow_id"] = "data_ingress_and_annotation_asset_loading"

    _patch_frozen_payload(
        monkeypatch,
        "image_pixel_colorspace_public_regression_samples",
        _mutate,
    )

    with pytest.raises(ValueError, match="public_regression_sample_workflow_sequence_mismatch"):
        image_foundation.frozen_image_foundation_packet()


def test_public_regression_sample_bundle_fails_fast_when_standalone_sample_asset_drifts(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    def _mutate(payload: dict[str, object]) -> None:
        payload["workflow_id"] = "algorithm_selection_and_processing_chain_configuration"

    _patch_frozen_payload(
        monkeypatch,
        "image_pixel_colorspace_public_teaching_sample",
        _mutate,
    )

    with pytest.raises(
        ValueError,
        match="public_regression_sample_standalone_asset_payload_mismatch",
    ):
        image_foundation.image_regression_sample_packages(public_only=True)


def test_asset_helpers_expose_direct_file_logical_path_and_digest_manifest_parity() -> None:
    manifest_entry = next(
        entry
        for entry in image_foundation.hala_image_asset_manifest()
        if entry["asset_name"] == "image_pixel_colorspace_acceptance_report"
    )

    assert image_foundation.hala_image_asset_file(
        "image_pixel_colorspace_acceptance_report"
    ) == "acceptance/acceptance_report.json"
    assert image_foundation.hala_image_asset_logical_path(
        "image_pixel_colorspace_acceptance_report"
    ) == "foundation/image_pixel_colorspace_packet/acceptance_report"
    assert manifest_entry["digest"] == image_foundation.hala_image_asset_digest(
        "image_pixel_colorspace_acceptance_report"
    )


def test_asset_helpers_resolve_legacy_aliases_to_canonical_assets() -> None:
    assert image_foundation.hala_image_asset(
        "foundation_packet"
    ) == image_foundation.hala_image_asset("image_pixel_colorspace_foundation_packet")
    assert image_foundation.hala_image_asset_file("workspace_entry") == "workspace_entry.json"
    assert image_foundation.hala_image_asset_logical_path(
        "acceptance_report"
    ) == "foundation/image_pixel_colorspace_packet/acceptance_report"
    assert image_foundation.hala_image_asset_digest(
        "image_internal_wide_gamut_bridge"
    ) == image_foundation.hala_image_asset_digest(
        "image_pixel_colorspace_internal_wide_gamut_sample"
    )


def test_direct_frozen_helper_surface_matches_embedded_asset_paths() -> None:
    assert (
        image_foundation.hala_image_teaching_sample().asset_path
        == image_foundation.hala_image_asset_logical_path("image_pixel_colorspace_public_teaching_sample")
    )
    assert (
        image_foundation.hala_image_io_metadata_reproducibility_sample().asset_path
        == image_foundation.hala_image_asset_logical_path("image_pixel_colorspace_public_io_metadata_sample")
    )
    assert (
        image_foundation.hala_image_algorithm_chain_sample().asset_path
        == image_foundation.hala_image_asset_logical_path("image_pixel_colorspace_public_algorithm_chain_sample")
    )
    assert (
        image_foundation.hala_image_internal_wide_gamut_bridge_sample().asset_path
        == image_foundation.hala_image_asset_logical_path("image_pixel_colorspace_internal_wide_gamut_sample")
    )
    assert (
        image_foundation.hala_image_visual_result_object_package().asset_path
        == image_foundation.hala_image_asset_logical_path("image_pixel_colorspace_visual_result_object_package")
    )
    assert (
        image_foundation.hala_image_processing_cache_package().asset_path
        == image_foundation.hala_image_asset_logical_path("image_pixel_colorspace_processing_cache_package")
    )
    assert (
        image_foundation.hala_image_performance_baseline().profile_path
        == image_foundation.hala_image_asset_logical_path("image_pixel_colorspace_performance_baseline")
    )
    assert (
        image_foundation.hala_image_hardware_promotion_evaluation().baseline_profile_path
        == image_foundation.hala_image_asset_logical_path(
            "image_pixel_colorspace_performance_baseline"
        )
    )
    assert image_foundation.hala_image_color_space_table() == image_foundation.build_color_space_table()


def test_direct_frozen_quartet_object_helpers_match_official_quartet_assets() -> None:
    assert image_foundation.hala_image_pixel_object().to_dict() == (
        image_foundation.hala_image_asset("pixel_object")["payload"]
    )
    assert image_foundation.hala_image_color_space_table().to_dict() == (
        image_foundation.hala_image_asset("color_space_table")["payload"]
    )
    assert image_foundation.hala_image_conversion_trajectory_record().to_dict() == (
        image_foundation.hala_image_asset("conversion_trajectory_record")["payload"]
    )
    assert image_foundation.hala_image_precision_card().to_dict() == (
        image_foundation.hala_image_asset("precision_card")["payload"]
    )


def test_direct_frozen_quartet_asset_helpers_match_official_quartet_assets() -> None:
    assert image_foundation.frozen_image_pixel_object().to_dict() == (
        image_foundation.hala_image_asset("pixel_object")["payload"]
    )
    assert image_foundation.frozen_image_color_space_table().to_dict() == (
        image_foundation.hala_image_asset("color_space_table")["payload"]
    )
    assert image_foundation.frozen_image_conversion_trajectory_record().to_dict() == (
        image_foundation.hala_image_asset("conversion_trajectory_record")["payload"]
    )
    assert image_foundation.frozen_image_precision_card().to_dict() == (
        image_foundation.hala_image_asset("precision_card")["payload"]
    )


def test_direct_frozen_quartet_object_helpers_stay_on_official_assets_when_packages_drift(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    def _mutate(payload: dict[str, object]) -> None:
        payload["precision_card"]["stage"] = "first_usable"

    _patch_frozen_payload(
        monkeypatch,
        "image_pixel_colorspace_visual_result_object_package",
        _mutate,
    )
    _patch_frozen_payload(
        monkeypatch,
        "image_pixel_colorspace_processing_cache_package",
        _mutate,
    )

    assert image_foundation.hala_image_pixel_object().to_dict() == (
        image_foundation.hala_image_asset("pixel_object")["payload"]
    )
    assert image_foundation.hala_image_color_space_table().to_dict() == (
        image_foundation.hala_image_asset("color_space_table")["payload"]
    )
    assert image_foundation.hala_image_conversion_trajectory_record().to_dict() == (
        image_foundation.hala_image_asset("conversion_trajectory_record")["payload"]
    )
    assert image_foundation.hala_image_precision_card().to_dict() == (
        image_foundation.hala_image_asset("precision_card")["payload"]
    )


def test_direct_frozen_quartet_asset_helpers_stay_on_official_assets_when_packages_drift(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    def _mutate(payload: dict[str, object]) -> None:
        payload["precision_card"]["stage"] = "first_usable"

    _patch_frozen_payload(
        monkeypatch,
        "image_pixel_colorspace_visual_result_object_package",
        _mutate,
    )
    _patch_frozen_payload(
        monkeypatch,
        "image_pixel_colorspace_processing_cache_package",
        _mutate,
    )

    assert image_foundation.frozen_image_pixel_object().to_dict() == (
        image_foundation.hala_image_asset("pixel_object")["payload"]
    )
    assert image_foundation.frozen_image_color_space_table().to_dict() == (
        image_foundation.hala_image_asset("color_space_table")["payload"]
    )
    assert image_foundation.frozen_image_conversion_trajectory_record().to_dict() == (
        image_foundation.hala_image_asset("conversion_trajectory_record")["payload"]
    )
    assert image_foundation.frozen_image_precision_card().to_dict() == (
        image_foundation.hala_image_asset("precision_card")["payload"]
    )


def test_direct_frozen_pixel_object_helper_fails_fast_on_official_quartet_drift(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    def _mutate(payload: dict[str, object]) -> None:
        payload["stage"] = "first_usable"

    _patch_frozen_payload(
        monkeypatch,
        "image_pixel_colorspace_precision_card",
        _mutate,
    )

    with pytest.raises(ValueError, match="precision_stage_not_foundation_frozen"):
        image_foundation.hala_image_pixel_object()


def test_direct_frozen_color_space_table_helper_fails_fast_on_official_quartet_drift(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    def _mutate(payload: dict[str, object]) -> None:
        payload["stage"] = "first_usable"

    _patch_frozen_payload(
        monkeypatch,
        "image_pixel_colorspace_precision_card",
        _mutate,
    )

    with pytest.raises(ValueError, match="precision_stage_not_foundation_frozen"):
        image_foundation.hala_image_color_space_table()


def test_direct_frozen_conversion_trajectory_helper_fails_fast_on_official_quartet_drift(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    def _mutate(payload: dict[str, object]) -> None:
        payload["stage"] = "first_usable"

    _patch_frozen_payload(
        monkeypatch,
        "image_pixel_colorspace_precision_card",
        _mutate,
    )

    with pytest.raises(ValueError, match="precision_stage_not_foundation_frozen"):
        image_foundation.frozen_image_conversion_trajectory_record()


def test_direct_frozen_precision_card_helper_fails_fast_on_official_quartet_drift(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    def _mutate(payload: dict[str, object]) -> None:
        payload["stage"] = "first_usable"

    _patch_frozen_payload(
        monkeypatch,
        "image_pixel_colorspace_precision_card",
        _mutate,
    )

    with pytest.raises(ValueError, match="precision_stage_not_foundation_frozen"):
        image_foundation.frozen_image_precision_card()


def test_foundation_asset_document_and_status_helpers_preserve_sync_surface() -> None:
    packet = image_foundation.hala_image_foundation_packet()
    workspace_entry = image_foundation.hala_image_workspace_entry()
    documents = image_foundation.hala_image_foundation_asset_documents()
    drift_audit = image_foundation.hala_image_foundation_drift_audit()

    foundation_document = image_foundation.hala_image_foundation_asset_document("foundation_packet")
    workspace_document = image_foundation.hala_image_foundation_asset_document(
        image_foundation.hala_image_asset_logical_path("workspace_entry")
    )

    assert foundation_document == documents["foundation_packet.json"]
    assert foundation_document == packet.to_dict()
    assert workspace_document == documents["workspace_entry.json"]
    assert workspace_document == workspace_entry.to_dict()
    assert documents["quartet/pixel_object.json"] == image_foundation.hala_image_asset("pixel_object")
    assert documents["quartet/color_space_table.json"] == image_foundation.hala_image_asset("color_space_table")
    assert documents["quartet/conversion_trajectory_record.json"] == image_foundation.hala_image_asset(
        "conversion_trajectory_record"
    )
    assert documents["quartet/precision_card.json"] == image_foundation.hala_image_asset("precision_card")
    assert documents["pixel_object"] == documents["quartet/pixel_object.json"]
    assert documents["color_space_table"] == documents["quartet/color_space_table.json"]
    assert documents["conversion_trajectory_record"] == documents["quartet/conversion_trajectory_record.json"]
    assert documents["precision_card"] == documents["quartet/precision_card.json"]
    assert image_foundation.hala_image_foundation_asset_document("pixel_object") == documents["pixel_object"]
    assert image_foundation.hala_image_foundation_asset_document("color_space_table") == (
        documents["color_space_table"]
    )
    assert image_foundation.hala_image_foundation_asset_document("conversion_trajectory_record") == (
        documents["conversion_trajectory_record"]
    )
    assert image_foundation.hala_image_foundation_asset_document("precision_card") == (
        documents["precision_card"]
    )

    foundation_status = image_foundation.hala_image_foundation_asset_status("foundation_packet.json")
    workspace_status = image_foundation.hala_image_foundation_asset_status("workspace_entry")
    pixel_object_status = image_foundation.hala_image_foundation_asset_status("pixel_object")
    color_space_table_status = image_foundation.hala_image_foundation_asset_status("color_space_table")
    conversion_trace_status = image_foundation.hala_image_foundation_asset_status(
        "conversion_trajectory_record"
    )
    precision_card_status = image_foundation.hala_image_foundation_asset_status("precision_card")

    assert foundation_status is not None
    assert workspace_status is not None
    assert pixel_object_status is not None
    assert color_space_table_status is not None
    assert conversion_trace_status is not None
    assert precision_card_status is not None
    assert foundation_status in drift_audit.checks
    assert workspace_status in drift_audit.checks
    assert pixel_object_status in drift_audit.checks
    assert color_space_table_status in drift_audit.checks
    assert conversion_trace_status in drift_audit.checks
    assert precision_card_status in drift_audit.checks
    assert foundation_status.passed and foundation_status.status == "aligned"
    assert workspace_status.passed and workspace_status.status == "aligned"
    assert pixel_object_status.passed and pixel_object_status.status == "aligned"
    assert color_space_table_status.passed and color_space_table_status.status == "aligned"
    assert conversion_trace_status.passed and conversion_trace_status.status == "aligned"
    assert precision_card_status.passed and precision_card_status.status == "aligned"
    assert foundation_status.logical_asset_path == image_foundation.hala_image_asset_logical_path(
        "foundation_packet"
    )
    assert workspace_status.logical_asset_path == image_foundation.hala_image_asset_logical_path(
        "workspace_entry"
    )
    assert pixel_object_status.asset_file == "pixel_object.json"
    assert color_space_table_status.asset_file == "color_space_table.json"
    assert conversion_trace_status.asset_file == "conversion_trajectory_record.json"
    assert precision_card_status.asset_file == "precision_card.json"

    assert json.loads(
        image_foundation.hala_image_foundation_asset_document_read("foundation_packet.json")
    ) == foundation_document
    assert json.loads(
        image_foundation.hala_image_foundation_asset_document_read("workspace_entry")
    ) == workspace_document

    assert image_foundation.hala_image_foundation_asset_document("missing_asset") is None
    assert image_foundation.hala_image_foundation_asset_status("missing_asset") is None
    with pytest.raises(KeyError, match="unknown image foundation asset document"):
        image_foundation.hala_image_foundation_asset_document_read("missing_asset")


def test_object_level_foundation_asset_document_lookup_uses_official_quartet_asset_and_status(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    def _mutate(payload: dict[str, object]) -> None:
        payload["precision_card"]["stage"] = "first_usable"

    _patch_frozen_payload(
        monkeypatch,
        "image_pixel_colorspace_visual_result_object_package",
        _mutate,
    )

    status = image_foundation.hala_image_foundation_asset_status("pixel_object")

    assert image_foundation.hala_image_foundation_asset_document("pixel_object") == (
        image_foundation.hala_image_asset("pixel_object")
    )
    assert status is not None
    assert status.passed
    assert status.status == "aligned"
    assert status.asset_file == "pixel_object.json"


def test_foundation_asset_write_helpers_materialize_real_quartet_asset_files() -> None:
    documents = image_foundation.hala_image_foundation_asset_documents()
    asset_documents = {
        image_foundation.hala_image_asset_file(name): documents[image_foundation.hala_image_asset_file(name)]
        for name in image_foundation.hala_image_asset_names()
    }

    with tempfile.TemporaryDirectory() as root:
        root_path = Path(root)
        visual_result_path = image_foundation.hala_image_write_foundation_asset_document(
            image_foundation.hala_image_asset_logical_path(
                "image_pixel_colorspace_visual_result_object_package"
            ),
            root=root,
        )
        pixel_object_path = image_foundation.hala_image_write_foundation_asset_document(
            "pixel_object",
            root=root,
        )

        assert json.loads(visual_result_path.read_text(encoding="utf-8")) == asset_documents[
            "object_packs/visual_result_object_package.json"
        ]
        assert pixel_object_path == root_path / "quartet" / "pixel_object.json"
        assert json.loads(pixel_object_path.read_text(encoding="utf-8")) == asset_documents[
            "quartet/pixel_object.json"
        ]

        written_paths = image_foundation.hala_image_write_foundation_assets(root=root)
        assert written_paths == tuple(
            root_path / image_foundation.hala_image_asset_file(name)
            for name in image_foundation.hala_image_asset_names()
        )
        assert json.loads((root_path / "foundation_packet.json").read_text(encoding="utf-8")) == (
            asset_documents["foundation_packet.json"]
        )
        assert json.loads((root_path / "workspace_entry.json").read_text(encoding="utf-8")) == (
            asset_documents["workspace_entry.json"]
        )
        assert json.loads(
            (root_path / "object_packs/visual_result_object_package.json").read_text(
                encoding="utf-8"
            )
        ) == asset_documents["object_packs/visual_result_object_package.json"]
        assert json.loads((root_path / "quartet" / "pixel_object.json").read_text(encoding="utf-8")) == (
            asset_documents["quartet/pixel_object.json"]
        )

        with pytest.raises(KeyError, match="unknown image foundation asset document"):
            image_foundation.hala_image_write_foundation_asset_document("missing_asset", root=root)


def test_foundation_asset_sync_audit_public_batch_write_stays_green() -> None:
    with tempfile.TemporaryDirectory() as root:
        root_path = Path(root)
        written = image_foundation.hala_image_write_foundation_asset_documents(
            root=root,
            public_only=True,
        )
        audit = image_foundation.hala_image_foundation_asset_sync_audit(
            root=root,
            public_only=True,
        )

        assert len(written) == len(image_foundation.hala_image_asset_names()) - 1
        assert "image_pixel_colorspace_internal_wide_gamut_sample" not in written
        assert written["image_pixel_colorspace_acceptance_report"] == (
            root_path / "acceptance/acceptance_report.json"
        )
        assert written["image_pixel_colorspace_pixel_object"] == (root_path / "quartet/pixel_object.json")
        assert written["image_pixel_colorspace_workspace_entry"] == (root_path / "workspace_entry.json")
        assert (root_path / "quartet").exists()
        assert audit.report_id == "hala.image.asset_sync_audit.foundation.v1"
        assert audit.stage == image_foundation.ImageStage.FOUNDATION_FROZEN
        assert audit.checked_assets == tuple(written.keys())
        assert audit.missing_written_assets == ()
        assert audit.changed_assets == ()
        assert audit.passed
        assert all(check.passed and check.status == "aligned" for check in audit.checks)
        workspace_check = next(
            check
            for check in audit.checks
            if check.asset_name == "image_pixel_colorspace_workspace_entry"
        )
        assert workspace_check.asset_file == "workspace_entry.json"
        assert workspace_check.logical_asset_path == image_foundation.hala_image_asset_logical_path(
            "workspace_entry"
        )


def test_foundation_asset_sync_audit_reports_public_missing_and_changed_assets() -> None:
    with tempfile.TemporaryDirectory() as root:
        written = image_foundation.hala_image_write_foundation_asset_documents(
            root=root,
            public_only=True,
        )
        acceptance_path = written["image_pixel_colorspace_acceptance_report"]
        workspace_path = written["image_pixel_colorspace_workspace_entry"]

        acceptance_path.unlink()
        workspace_path.write_text('{"kind":"tampered"}\n', encoding="utf-8")

        audit = image_foundation.hala_image_foundation_asset_sync_audit(
            root=root,
            public_only=True,
        )

        assert not audit.passed
        assert audit.missing_written_assets == ("image_pixel_colorspace_acceptance_report",)
        assert audit.changed_assets == ("image_pixel_colorspace_workspace_entry",)
        acceptance_check = next(
            check
            for check in audit.checks
            if check.asset_name == "image_pixel_colorspace_acceptance_report"
        )
        workspace_check = next(
            check
            for check in audit.checks
            if check.asset_name == "image_pixel_colorspace_workspace_entry"
        )
        assert acceptance_check.status == "missing_written"
        assert acceptance_check.written_digest is None
        assert workspace_check.status == "changed"
        assert workspace_check.written_digest is not None


def test_workspace_record_helpers_expose_formal_workspace_bundle_and_aliases() -> None:
    records = image_foundation.hala_image_workspace_records()
    generated = image_foundation.hala_image_generated_workspace_records()
    record_manifest = image_foundation.hala_image_workspace_record_manifest()
    manifest = image_foundation.image_foundation_manifest()

    assert hala_image.hala_image_workspace_record_names() == image_foundation.hala_image_workspace_record_names()
    assert hala_image.hala_image_generated_workspace_records() == generated
    assert hala_image.hala_image_workspace_record_manifest() == record_manifest
    assert len(generated) == len(image_foundation.hala_image_workspace_record_names())
    assert len(record_manifest) == len(image_foundation.hala_image_workspace_record_names())
    assert json.loads(generated["performance_baseline"]) == records["performance_baseline"]
    assert json.loads(image_foundation.hala_image_workspace_record_text("workspace_entry")) == (
        records["workspace_entry"]
    )
    assert image_foundation.hala_image_workspace_record_text("missing_workspace_record") is None
    assert records["foundation_packet"] == image_foundation.hala_image_foundation_packet().to_workspace_record()
    assert records["capability_commitment_matrix"] == (
        image_foundation.hala_image_capability_commitment_matrix().to_workspace_record()
    )
    assert records["visual_result_object_package"] == (
        image_foundation.frozen_image_visual_result_object_package().to_workspace_record()
    )
    assert records["processing_cache_package"] == (
        image_foundation.frozen_image_processing_cache_package().to_workspace_record()
    )
    assert records["performance_baseline"] == (
        image_foundation.hala_image_performance_baseline().to_workspace_record()
    )
    assert records["hardware_promotion_evaluation"] == (
        image_foundation.hala_image_hardware_promotion_evaluation().to_workspace_record()
    )
    assert records["workspace_entry"] == image_foundation.hala_image_workspace_entry().to_workspace_record()
    assert records["pixel_object"] == image_foundation.hala_image_pixel_object().to_workspace_record()
    assert records["color_space_table"] == image_foundation.hala_image_color_space_table().to_workspace_record()
    assert records["conversion_trajectory_record"] == (
        image_foundation.hala_image_conversion_trajectory_record().to_workspace_record()
    )
    assert records["precision_card"] == image_foundation.hala_image_precision_card().to_workspace_record()
    assert records["pixel_and_colorspace_teaching_sample"] == (
        image_foundation.hala_image_teaching_sample().to_workspace_record()
    )
    assert records["image_io_metadata_reproducibility_sample"] == (
        image_foundation.hala_image_io_metadata_reproducibility_sample().to_workspace_record()
    )
    assert records["image_algorithm_chain_lab_projection"] == (
        image_foundation.hala_image_algorithm_chain_sample().to_workspace_record()
    )

    assert image_foundation.hala_image_workspace_record("teaching_sample") == (
        records["pixel_and_colorspace_teaching_sample"]
    )
    assert image_foundation.hala_image_workspace_record_file("teaching_sample") == (
        "teaching_samples/pixel_and_colorspace_teaching_sample.json"
    )
    assert image_foundation.hala_image_workspace_record(
        "teaching_samples/pixel_and_colorspace_teaching_sample.json"
    ) == records["pixel_and_colorspace_teaching_sample"]
    assert image_foundation.hala_image_workspace_record("image_pixel_colorspace_public_io_metadata_sample") == (
        records["image_io_metadata_reproducibility_sample"]
    )
    assert image_foundation.hala_image_workspace_record_file("io_metadata_sample") == (
        "research_samples/image_io_metadata_reproducibility_sample.json"
    )
    assert image_foundation.hala_image_workspace_record("image_pixel_colorspace_performance_baseline") == (
        records["performance_baseline"]
    )
    assert image_foundation.hala_image_workspace_record(
        "performance_profiles/foundation_frozen_scalar_baseline.json"
    ) == records["performance_baseline"]
    assert image_foundation.hala_image_workspace_record_file("capability_commitment_matrix") == (
        "foundation/capability_commitment_matrix.json"
    )
    assert image_foundation.hala_image_workspace_record(
        "image_pixel_colorspace_capability_commitment_matrix"
    ) == records["capability_commitment_matrix"]
    assert image_foundation.hala_image_workspace_record_file("hardware_promotion_evaluation") == (
        "performance_profiles/hardware_promotion_evaluation.json"
    )
    assert image_foundation.hala_image_workspace_record(
        "research_samples/image_io_metadata_reproducibility_sample.json"
    ) == records["image_io_metadata_reproducibility_sample"]
    assert image_foundation.hala_image_workspace_record(
        "regression_samples/image_algorithm_chain_lab_projection.json"
    ) == records["image_algorithm_chain_lab_projection"]
    assert image_foundation.hala_image_workspace_record("missing_workspace_record") is None

    assert manifest["workspace_records"]["workspace_entry"] == records["workspace_entry"]
    assert manifest["workspace_records"]["pixel_object"] == records["pixel_object"]
    assert (
        manifest["workspace_records"]["capability_commitment_matrix"]
        == records["capability_commitment_matrix"]
    )
    assert manifest["workspace_records"]["performance_baseline"] == records["performance_baseline"]
    assert (
        manifest["workspace_records"]["hardware_promotion_evaluation"]
        == records["hardware_promotion_evaluation"]
    )
    assert manifest["workspace_record_manifest"] == list(record_manifest)

    manifest_by_name = {entry["record_name"]: entry for entry in record_manifest}
    workspace_entry = manifest_by_name["workspace_entry"]
    capability_matrix = manifest_by_name["capability_commitment_matrix"]
    teaching_sample = manifest_by_name["pixel_and_colorspace_teaching_sample"]
    workspace_status = image_foundation.hala_image_workspace_record_status("workspace_entry")
    assert workspace_status is not None
    assert workspace_entry["filename"] == "workspace_entry.json"
    assert workspace_entry["kind"] == "image_workspace_entry"
    assert workspace_entry["source_reference"] == "image_pixel_colorspace_workspace_entry"
    assert workspace_entry["generated_digest"] == workspace_status.generated_digest
    assert capability_matrix["filename"] == "foundation/capability_commitment_matrix.json"
    assert capability_matrix["kind"] == "image_capability_commitment_matrix"
    assert capability_matrix["source_reference"] == "image_pixel_colorspace_capability_commitment_matrix"
    assert teaching_sample["filename"] == "teaching_samples/pixel_and_colorspace_teaching_sample.json"
    assert teaching_sample["kind"] == "image_dataset_sample_package"
    assert teaching_sample["source_reference"] == "image_pixel_colorspace_public_teaching_sample"


def test_workspace_record_write_helpers_materialize_workspace_bundle_with_stable_layout() -> None:
    records = image_foundation.hala_image_workspace_records()

    with tempfile.TemporaryDirectory() as root:
        root_path = Path(root)
        pixel_object_path = image_foundation.hala_image_write_workspace_record("pixel_object", root=root)
        capability_path = image_foundation.hala_image_write_workspace_record(
            "capability_commitment_matrix",
            root=root,
        )
        performance_path = image_foundation.hala_image_write_workspace_record(
            "performance_baseline",
            root=root,
        )
        hardware_path = image_foundation.hala_image_write_workspace_record(
            "image_pixel_colorspace_hardware_promotion_evaluation",
            root=root,
        )
        teaching_path = image_foundation.hala_image_write_workspace_record("teaching_sample", root=root)
        io_metadata_path = image_foundation.hala_image_write_workspace_record("io_metadata_sample", root=root)
        algorithm_path = image_foundation.hala_image_write_workspace_record(
            "algorithm_chain_sample",
            root=root,
        )

        assert pixel_object_path == root_path / "quartet" / "pixel_object.json"
        assert json.loads(pixel_object_path.read_text(encoding="utf-8")) == records["pixel_object"]
        assert capability_path == root_path / "foundation" / "capability_commitment_matrix.json"
        assert json.loads(capability_path.read_text(encoding="utf-8")) == (
            records["capability_commitment_matrix"]
        )
        assert performance_path == (
            root_path / "performance_profiles" / "foundation_frozen_scalar_baseline.json"
        )
        assert json.loads(performance_path.read_text(encoding="utf-8")) == records["performance_baseline"]
        assert hardware_path == root_path / "performance_profiles" / "hardware_promotion_evaluation.json"
        assert json.loads(hardware_path.read_text(encoding="utf-8")) == (
            records["hardware_promotion_evaluation"]
        )
        assert teaching_path == (
            root_path / "teaching_samples" / "pixel_and_colorspace_teaching_sample.json"
        )
        assert json.loads(teaching_path.read_text(encoding="utf-8")) == (
            records["pixel_and_colorspace_teaching_sample"]
        )
        assert io_metadata_path == (
            root_path / "research_samples" / "image_io_metadata_reproducibility_sample.json"
        )
        assert json.loads(io_metadata_path.read_text(encoding="utf-8")) == (
            records["image_io_metadata_reproducibility_sample"]
        )
        assert algorithm_path == (
            root_path / "regression_samples" / "image_algorithm_chain_lab_projection.json"
        )
        assert json.loads(algorithm_path.read_text(encoding="utf-8")) == (
            records["image_algorithm_chain_lab_projection"]
        )

        written_paths = image_foundation.hala_image_write_workspace_records(root=root)
        assert written_paths == tuple(
            root_path / image_foundation.hala_image_workspace_record_file(name)
            for name in image_foundation.hala_image_workspace_record_names()
        )
        assert json.loads((root_path / "foundation_packet.json").read_text(encoding="utf-8")) == (
            records["foundation_packet"]
        )
        assert json.loads((root_path / "workspace_entry.json").read_text(encoding="utf-8")) == (
            records["workspace_entry"]
        )
        assert json.loads(
            (root_path / "acceptance" / "acceptance_report.json").read_text(encoding="utf-8")
        ) == records["acceptance_report"]
        assert json.loads(
            (root_path / "performance_profiles" / "foundation_frozen_scalar_baseline.json").read_text(
                encoding="utf-8"
            )
        ) == records["performance_baseline"]
        assert json.loads(
            (root_path / "performance_profiles" / "hardware_promotion_evaluation.json").read_text(
                encoding="utf-8"
            )
        ) == records["hardware_promotion_evaluation"]

        with pytest.raises(KeyError, match="unknown image workspace record"):
            image_foundation.hala_image_write_workspace_record("missing_workspace_record", root=root)


def test_workspace_record_status_reports_missing_changed_and_unknown_records() -> None:
    with tempfile.TemporaryDirectory() as root:
        root_path = Path(root)
        missing_status = image_foundation.hala_image_workspace_record_status("precision_card", root=root)

        assert missing_status is not None
        assert missing_status.record_name == "precision_card"
        assert missing_status.record_file == "quartet/precision_card.json"
        assert missing_status.source_reference == "precision_card"
        assert missing_status.status == "missing_written"
        assert not missing_status.passed
        assert missing_status.written_digest is None

        performance_path = image_foundation.hala_image_write_workspace_record(
            "performance_baseline",
            root=root,
        )
        assert performance_path == root_path / "performance_profiles" / "foundation_frozen_scalar_baseline.json"
        aligned_status = image_foundation.hala_image_workspace_record_status(
            "performance_profiles/foundation_frozen_scalar_baseline.json",
            root=root,
        )
        assert aligned_status is not None
        assert aligned_status.record_name == "performance_baseline"
        assert aligned_status.source_reference == "image_pixel_colorspace_performance_baseline"
        assert aligned_status.status == "aligned"
        assert aligned_status.passed
        assert aligned_status.written_digest == aligned_status.generated_digest

        workspace_path = image_foundation.hala_image_write_workspace_record("workspace_entry", root=root)
        workspace_path.write_text('{"kind":"tampered"}\n', encoding="utf-8")
        changed_status = image_foundation.hala_image_workspace_record_status(
            "image_pixel_colorspace_workspace_entry",
            root=root,
        )
        assert changed_status is not None
        assert changed_status.record_name == "workspace_entry"
        assert changed_status.status == "changed"
        assert not changed_status.passed
        assert changed_status.written_digest != changed_status.generated_digest

        assert image_foundation.hala_image_workspace_record_status(
            "missing_workspace_record",
            root=root,
        ) is None


def test_workspace_record_sync_audit_reports_green_and_drifted_bundle() -> None:
    with tempfile.TemporaryDirectory() as root:
        root_path = Path(root)
        written = image_foundation.hala_image_write_workspace_records(root=root)
        audit = image_foundation.hala_image_workspace_record_sync_audit(root=root)

        assert written == tuple(
            root_path / image_foundation.hala_image_workspace_record_file(name)
            for name in image_foundation.hala_image_workspace_record_names()
        )
        assert audit.report_id == "hala.image.workspace_record_sync_audit.foundation.v1"
        assert audit.stage == image_foundation.ImageStage.FOUNDATION_FROZEN
        assert audit.checked_records == image_foundation.hala_image_workspace_record_names()
        assert audit.missing_written_records == ()
        assert audit.changed_records == ()
        assert audit.passed
        assert all(check.passed and check.status == "aligned" for check in audit.checks)
        workspace_check = next(check for check in audit.checks if check.record_name == "workspace_entry")
        assert workspace_check.record_file == "workspace_entry.json"
        assert workspace_check.source_reference == "image_pixel_colorspace_workspace_entry"

    with tempfile.TemporaryDirectory() as root:
        image_foundation.hala_image_write_workspace_records(root=root)
        teaching_path = Path(root) / image_foundation.hala_image_workspace_record_file("teaching_sample")
        workspace_path = Path(root) / image_foundation.hala_image_workspace_record_file("workspace_entry")
        teaching_path.unlink()
        workspace_path.write_text('{"kind":"tampered"}\n', encoding="utf-8")

        audit = image_foundation.hala_image_workspace_record_sync_audit(root=root)

        assert not audit.passed
        assert audit.missing_written_records == ("pixel_and_colorspace_teaching_sample",)
        assert audit.changed_records == ("workspace_entry",)
        teaching_check = next(
            check for check in audit.checks if check.record_name == "pixel_and_colorspace_teaching_sample"
        )
        workspace_check = next(check for check in audit.checks if check.record_name == "workspace_entry")
        assert teaching_check.status == "missing_written"
        assert teaching_check.written_digest is None
        assert workspace_check.status == "changed"
        assert workspace_check.written_digest != workspace_check.generated_digest


def test_foundation_readiness_snapshot_exposes_single_green_workspace_gate() -> None:
    snapshot = image_foundation.hala_image_foundation_readiness_snapshot()

    assert snapshot.snapshot_id == "hala.image.foundation_readiness_snapshot.v1"
    assert snapshot.stage is image_foundation.ImageStage.FOUNDATION_FROZEN
    assert snapshot.passed
    assert snapshot.blocking_failure_codes == ()
    assert snapshot.workspace_entry_id == image_foundation.HALA_IMAGE_WORKSPACE_ENTRY_ID
    assert snapshot.frozen_objects == ("pixel_object", "color_space_table", "conversion_trajectory_record", "precision_card")
    assert snapshot.freeze_audit.passed
    assert snapshot.drift_audit.passed
    assert snapshot.acceptance_report.passed
    assert snapshot.asset_sync_audit is None
    assert snapshot.workspace_record_sync_audit is None
    assert snapshot.diagnostics[0].code == "HALA_IMAGE_FOUNDATION_READINESS_READY"
    assert snapshot.to_workspace_record()["kind"] == "image_foundation_readiness_snapshot"
    assert hala_image.hala_image_foundation_readiness_snapshot() == snapshot
    assert hala_image.image_foundation_readiness_snapshot() == snapshot


def test_foundation_readiness_snapshot_reports_sync_blockers_when_requested() -> None:
    with tempfile.TemporaryDirectory() as asset_root, tempfile.TemporaryDirectory() as workspace_root:
        image_foundation.hala_image_write_foundation_assets(root=asset_root)
        image_foundation.hala_image_write_workspace_records(root=workspace_root)
        acceptance_asset = Path(asset_root) / image_foundation.hala_image_asset_file("acceptance_report")
        workspace_entry = Path(workspace_root) / image_foundation.hala_image_workspace_record_file("workspace_entry")
        acceptance_asset.unlink()
        workspace_entry.write_text('{"kind":"tampered"}\n', encoding="utf-8")

        snapshot = image_foundation.hala_image_foundation_readiness_snapshot(
            asset_root=asset_root,
            workspace_root=workspace_root,
        )

    assert not snapshot.passed
    assert snapshot.blocking_failure_codes == (
        "foundation_asset_sync_failed",
        "workspace_record_sync_failed",
    )
    assert snapshot.asset_sync_audit is not None
    assert snapshot.workspace_record_sync_audit is not None
    assert snapshot.asset_sync_audit.missing_written_assets == ("image_pixel_colorspace_acceptance_report",)
    assert snapshot.workspace_record_sync_audit.changed_records == ("workspace_entry",)
    assert snapshot.diagnostics[0].code == "HALA_IMAGE_FOUNDATION_READINESS_BLOCKED"


def test_generated_assets_match_frozen_bundle() -> None:
    comparison = image_foundation.hala_image_compare_assets(
        image_foundation.hala_image_assets(),
        image_foundation.hala_image_generated_assets(public_only=False),
    )

    assert comparison["added"] == []
    assert comparison["removed"] == []
    assert comparison["changed"] == []


def test_foundation_freeze_audit_flags_formal_package_payload_drift(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    def _mutate(payload: dict[str, object]) -> None:
        payload["package_id"] = "hala.image.visual_result_object_pack.v1.drifted"

    _patch_frozen_payload(
        monkeypatch,
        "image_pixel_colorspace_visual_result_object_package",
        _mutate,
    )

    audit = image_foundation.hala_image_foundation_freeze_audit()
    check_by_id = {check.check_id: check for check in audit.checks}

    assert not audit.passed
    assert not check_by_id["formal_package_assets_match_embedded_payloads"].passed


def test_foundation_freeze_audit_passes() -> None:
    audit = image_foundation.hala_image_foundation_freeze_audit()

    assert audit.stage is image_foundation.ImageStage.FOUNDATION_FROZEN
    assert audit.checked_assets == image_foundation.hala_image_asset_names()
    assert len(audit.checks) == 9
    assert audit.passed
    assert all(check.passed for check in audit.checks)
    assert {
        check.check_id for check in audit.checks
    } >= {
        "formal_package_assets_match_embedded_payloads",
        "formal_quartet_assets_are_first_class_frozen_carriers",
    }
    assert image_foundation.image_foundation_freeze_audit() == audit


def test_foundation_drift_audit_passes_and_covers_all_assets() -> None:
    audit = image_foundation.hala_image_foundation_drift_audit()

    assert audit.stage is image_foundation.ImageStage.FOUNDATION_FROZEN
    assert audit.checked_assets == image_foundation.hala_image_asset_names()
    assert audit.added_assets == ()
    assert audit.removed_assets == ()
    assert len(audit.checks) == len(image_foundation.hala_image_asset_names())
    assert audit.passed
    assert all(check.passed and check.status == "aligned" for check in audit.checks)
    assert {
        check.asset_name
        for check in audit.checks
        if check.kind == "image_performance_baseline"
    } == {"image_pixel_colorspace_performance_baseline"}
    assert {
        check.asset_name
        for check in audit.checks
        if check.kind == "image_hardware_promotion_evaluation"
    } == {"image_pixel_colorspace_hardware_promotion_evaluation"}
    assert image_foundation.image_foundation_drift_audit() == audit


def test_compare_assets_ignores_sub_epsilon_float_noise() -> None:
    comparison = image_foundation.hala_image_compare_assets(
        {
            "image_pixel_colorspace_acceptance_report": {
                "payload": {"value": 0.3, "delta": 0.0}
            }
        },
        {
            "image_pixel_colorspace_acceptance_report": {
                "payload": {"delta": 0.0000000000001, "value": 0.3000000000004}
            }
        },
    )

    assert comparison["added"] == []
    assert comparison["removed"] == []
    assert comparison["changed"] == []


def test_compare_assets_reports_asset_name_digest_entries() -> None:
    comparison = image_foundation.hala_image_compare_assets(
        {"shared": {"value": 0.3}, "left_only": {"side": "left"}},
        {"shared": {"value": 0.31}, "right_only": {"side": "right"}},
    )

    assert comparison["added"] == ["right_only"]
    assert comparison["removed"] == ["left_only"]
    assert len(comparison["changed"]) == 1
    changed = comparison["changed"][0]
    assert changed["asset_name"] == "shared"
    assert "asset" not in changed
    assert changed["left_digest"] != changed["right_digest"]


def test_archive_assets_writes_canonical_files_and_payloads(tmp_path) -> None:
    root = tmp_path / "asset_archive"
    written = image_foundation.hala_image_archive_assets(root)

    assert len(written) == len(image_foundation.hala_image_asset_names())

    acceptance_path = root / "acceptance" / "acceptance_report.json"
    workspace_entry_path = root / "workspace_entry.json"
    internal_sample_path = (
        root / "regression_samples" / "image_internal_wide_gamut_bridge.json"
    )

    assert written["image_pixel_colorspace_acceptance_report"] == str(acceptance_path)
    assert written["image_pixel_colorspace_workspace_entry"] == str(workspace_entry_path)
    assert written["image_pixel_colorspace_internal_wide_gamut_sample"] == str(
        internal_sample_path
    )
    assert acceptance_path.read_text(
        encoding="utf-8"
    ) == image_foundation.hala_image_asset_text("acceptance_report")
    assert workspace_entry_path.read_text(
        encoding="utf-8"
    ) == image_foundation.hala_image_asset_text("workspace_entry")
    assert internal_sample_path.read_text(
        encoding="utf-8"
    ) == image_foundation.hala_image_asset_text("image_internal_wide_gamut_bridge")
