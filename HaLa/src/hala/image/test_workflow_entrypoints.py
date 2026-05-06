from __future__ import annotations

import numpy as np

import hala.image as hala_image
import hala.image.foundation as image_foundation
from hala.image import io as image_io


def test_foundation_workflow_bindings_are_callable_on_public_surface() -> None:
    workflow_ids = tuple(
        binding.workflow_id
        for binding in image_foundation.hala_image_foundation_packet().workflow_service_bindings
    )

    assert workflow_ids == (
        "visual_object_modeling_and_capture_boundary_confirmation",
        "data_ingress_and_annotation_asset_loading",
        "algorithm_selection_and_processing_chain_configuration",
    )
    for workflow_id in workflow_ids:
        assert callable(getattr(hala_image, workflow_id, None))


def test_public_surface_exposes_frozen_quartet_helpers_as_first_class_entrypoints() -> None:
    assert hala_image.frozen_image_pixel_object().to_dict() == (
        image_foundation.frozen_image_pixel_object().to_dict()
    )
    assert hala_image.frozen_image_color_space_table().to_dict() == (
        image_foundation.frozen_image_color_space_table().to_dict()
    )
    assert hala_image.frozen_image_conversion_trajectory_record().to_dict() == (
        image_foundation.frozen_image_conversion_trajectory_record().to_dict()
    )
    assert hala_image.frozen_image_precision_card().to_dict() == (
        image_foundation.frozen_image_precision_card().to_dict()
    )


def test_public_surface_exposes_capability_commitment_matrix_as_stage_boundary_entrypoint() -> None:
    packet = image_foundation.frozen_image_foundation_packet()
    matrix = hala_image.hala_image_capability_commitment_matrix()

    assert isinstance(matrix, hala_image.ImageCapabilityCommitmentMatrix)
    assert matrix == image_foundation.hala_image_capability_commitment_matrix()
    assert matrix.stage == image_foundation.ImageStage.FOUNDATION_FROZEN
    assert matrix.public_mainline_capabilities == packet.public_capabilities
    assert matrix.internal_validation_only_capabilities == packet.internal_validation_only_capabilities
    assert "external_bridge_exit_plan" in matrix.internal_validation_only_capabilities
    assert matrix.promotion_schedule[image_foundation.ImageStage.FOUNDATION_FROZEN.value]
    assert matrix.diagnostics[0].code == "HALA_IMAGE_CAPABILITY_COMMITMENT_MATRIX_READY"
    assert matrix.to_workspace_record()["kind"] == "image_capability_commitment_matrix"
    assert "capability_commitment_matrix" in hala_image.image_surface_packet().operations


def test_public_surface_exposes_frozen_quartet_bundle_as_first_class_entrypoint() -> None:
    bundle = hala_image.frozen_image_foundation_quartet()
    frozen_bundle = image_foundation.frozen_image_foundation_quartet()
    public_bundle = hala_image.hala_image_foundation_quartet()

    assert bundle.to_dict() == frozen_bundle.to_dict()
    assert public_bundle.to_dict() == frozen_bundle.to_dict()
    assert bundle.pixel_object.to_dict() == image_foundation.hala_image_asset("pixel_object")["payload"]
    assert bundle.color_space_table.to_dict() == image_foundation.hala_image_asset("color_space_table")["payload"]
    assert bundle.conversion_trajectory_record.to_dict() == (
        image_foundation.hala_image_asset("conversion_trajectory_record")["payload"]
    )
    assert bundle.precision_card.to_dict() == image_foundation.hala_image_asset("precision_card")["payload"]
    assert bundle.workflow_roles == (
        "visual_object_modeling_and_capture_boundary_confirmation",
        "data_ingress_and_annotation_asset_loading",
        "algorithm_selection_and_processing_chain_configuration",
    )
    assert bundle.workspace_targets == (
        "desktop_shell.workspace",
        "task_scheduler",
        "project_space",
    )
    assert bundle.diagnostics[0].code == "HALA_IMAGE_FOUNDATION_QUARTET_FROZEN"
    assert bundle.diagnostics[0].context["audit_passed"] is True


def test_public_surface_frozen_quartet_helpers_match_official_quartet_assets() -> None:
    assert hala_image.frozen_image_pixel_object().to_dict() == (
        image_foundation.hala_image_asset("pixel_object")["payload"]
    )
    assert hala_image.frozen_image_color_space_table().to_dict() == (
        image_foundation.hala_image_asset("color_space_table")["payload"]
    )
    assert hala_image.frozen_image_conversion_trajectory_record().to_dict() == (
        image_foundation.hala_image_asset("conversion_trajectory_record")["payload"]
    )
    assert hala_image.frozen_image_precision_card().to_dict() == (
        image_foundation.hala_image_asset("precision_card")["payload"]
    )


def test_visual_object_modeling_and_capture_boundary_confirmation_dispatches_formal_visual_pack() -> None:
    package = hala_image.visual_object_modeling_and_capture_boundary_confirmation(
        source_pixel_values=(0.10, 0.60, 0.25),
        source_colorspace="srgb",
        destination_colorspace="hsv",
        sample_count=8,
    )

    assert package.package_id == "hala.image.visual_result_object_pack.v1"
    assert package.pixel_object.colorspace.identifier == "hsv"
    assert package.conversion_trajectory_record.path == ("srgb", "rgb", "hsv")
    dispatch = next(
        diag for diag in package.diagnostics if diag.code == "HALA_IMAGE_WORKFLOW_ENTRY_DISPATCHED"
    )
    assert dispatch.context["workflow_id"] == "visual_object_modeling_and_capture_boundary_confirmation"
    assert dispatch.context["entrypoints"] == (
        "pixel_object",
        "color_space_table",
        "conversion_trajectory_record",
    )


def test_data_ingress_and_annotation_asset_loading_dispatches_formal_io_metadata_package(
    monkeypatch,
) -> None:
    srgb = np.asarray(
        [[[0.10, 0.20, 0.30], [0.40, 0.50, 0.60]]],
        dtype=np.float64,
    )

    monkeypatch.setattr(
        image_io,
        "iminfo",
        lambda path: {
            "dtype": "float64",
            "format": "stub",
            "shape": srgb.shape[:2],
            "channels": 3,
            "colorspace": "srgb",
        },
    )
    monkeypatch.setattr(image_io, "imread", lambda path, dtype=np.float64: srgb.astype(dtype, copy=True))

    package = hala_image.data_ingress_and_annotation_asset_loading(
        "virtual_srgb_asset.dat",
        destination_colorspace="ycbcr601",
        representative_strategy="center",
        sample_count=8,
    )

    assert package.workflow_id == "data_ingress_and_annotation_asset_loading"
    assert package.pixel_object.colorspace.identifier == "ycbcr601"
    assert package.asset_path == "dataset_and_evaluation_sample_pack/virtual_srgb_asset"
    dispatch = next(
        diag for diag in package.diagnostics if diag.code == "HALA_IMAGE_WORKFLOW_ENTRY_DISPATCHED"
    )
    assert dispatch.context["workflow_id"] == "data_ingress_and_annotation_asset_loading"
    assert dispatch.context["entrypoints"] == (
        "pixel_object",
        "color_space_table",
        "precision_card",
    )


def test_algorithm_selection_and_processing_chain_configuration_dispatches_processing_cache_package() -> None:
    package = hala_image.algorithm_selection_and_processing_chain_configuration(
        source_pixel_values=(0.25, 0.50, 0.75),
        source_colorspace="srgb",
        destination_colorspace="lab",
        sample_count=8,
    )

    assert package.package_id == "hala.image.processing_cache_pack.v1"
    assert package.pixel_object.colorspace.identifier == "lab"
    assert package.conversion_trajectory_record.path == ("srgb", "rgb", "lab")
    dispatch = next(
        diag for diag in package.diagnostics if diag.code == "HALA_IMAGE_WORKFLOW_ENTRY_DISPATCHED"
    )
    assert dispatch.context["workflow_id"] == "algorithm_selection_and_processing_chain_configuration"
    assert dispatch.context["entrypoints"] == (
        "pixel_object",
        "color_space_table",
        "conversion_trajectory_record",
        "precision_card",
    )
