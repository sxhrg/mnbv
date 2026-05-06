import json
from pathlib import Path

import hala.ml as ml
import numpy as np


ROOT = Path(__file__).resolve().parents[1]
HARDWARE_PROMOTION_ASSET = (
    ROOT / "rsrc" / "hala-ml" / "performance_profiles" / "hardware_promotion_evaluation.json"
)


def test_ml_autodiff_foundation_packet_and_workspace_are_consistent():
    packet = ml.hala_ml_autodiff_foundation_packet()
    workspace = ml.hala_ml_autodiff_workspace_entry()

    assert packet.packet == "P1-ML-AUTODIFF-FOUNDATION-001"
    assert packet.stage.value == "foundation_frozen"
    assert packet.surface_packet.surface == "tensor_autodiff"
    assert packet.surface_packet.selected_backend in {"python", "c_ctypes"}
    assert len(packet.formal_objects) == 4
    assert len(packet.acceptance_gates) == 5
    assert len(packet.acceptance_cases) == 4
    assert len(packet.integration_entries) == 3
    assert "formal_gradient_object" in packet.public_capabilities
    assert workspace.entry_id == "hala.ml.autodiff.workspace_entry"
    assert workspace.acceptance_evaluation.passed is True
    assert len(workspace.acceptance_samples) == 4


def test_ml_autodiff_asset_bundle_exposes_frozen_packet_and_workspace():
    bundle = ml.hala_ml_autodiff_asset_bundle()

    assert "foundation_packet.json" in bundle
    assert "workspace_entry.json" in bundle
    assert "regression_reports/acceptance_evaluation.json" in bundle


def test_ml_autodiff_asset_bundle_matches_frozen_assets_on_disk():
    report = ml.hala_ml_autodiff_asset_consistency_report(root="rsrc/hala-ml")

    assert report.passed is True
    assert len(report.checked_assets) == 14
    assert report.missing_assets == ()
    assert report.invalid_assets == ()
    assert report.drifted_assets == ()


def test_ml_autodiff_hardware_promotion_profile_matches_live_governance_semantics():
    profile = json.loads(HARDWARE_PROMOTION_ASSET.read_text(encoding="utf-8"))
    live_lanes = ml.hala_ml_autodiff_hardware_evaluation_lanes()
    live_promotions = ml.hala_ml_autodiff_hardware_lane_promotions()
    live_stage_exit_criteria = ml.hala_ml_autodiff_stage_exit_criteria()
    live_bridge = ml.hala_ml_autodiff_external_bridge_plan()

    assert tuple(profile["hardware_evaluation_lanes"]) == live_lanes
    assert tuple(promotion["lane_id"] for promotion in profile["lane_promotions"]) == live_lanes
    assert tuple(promotion.lane_id for promotion in live_promotions) == live_lanes
    assert [promotion.to_dict() for promotion in live_promotions] == profile["lane_promotions"]
    assert tuple(profile["stage_exit_criteria"]) == live_stage_exit_criteria
    assert profile["external_bridge_plan"] == live_bridge.to_dict()
    assert profile["external_bridge_plan"]["replacement_stage"] == "first_usable_capability"
    assert live_bridge.replacement_stage is ml.AutodiffStage.FIRST_USABLE
    assert live_stage_exit_criteria[-1].startswith(
        "temporary external tensor bridges remain validation-only"
    )

    assert all(
        promotion["current_stage"] == "foundation_frozen"
        for promotion in profile["lane_promotions"]
    )
    assert all(
        promotion["default_status"] == "validation_only"
        for promotion in profile["lane_promotions"]
    )
    assert all(
        promotion.current_stage is ml.AutodiffStage.FOUNDATION_FROZEN
        for promotion in live_promotions
    )
    assert all(promotion.default_status == "validation_only" for promotion in live_promotions)

    cuda_lane_asset = next(
        promotion
        for promotion in profile["lane_promotions"]
        if promotion["lane_id"] == "cuda_training_and_inference_batch_path"
    )
    cuda_lane_live = next(
        promotion
        for promotion in live_promotions
        if promotion.lane_id == "cuda_training_and_inference_batch_path"
    )
    assert "workspace_entry.json" in cuda_lane_asset["evidence_assets"]
    assert ml.HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET in cuda_lane_live.evidence_assets


def test_ml_autodiff_ctypes_backend_activates_when_native_symbols_are_exported():
    packet = ml.hala_ml_autodiff_foundation_packet()
    lib = ml.autodiff._autodiff_native_library()

    if lib is None:
        assert packet.surface_packet.selected_backend == "python"
        return

    assert packet.surface_packet.selected_backend == "c_ctypes"

    X = np.array([[1.0], [2.0], [3.0], [4.0]], dtype=float)
    y = np.array([2.0, 4.0, 6.0, 8.0], dtype=float)
    result = ml.hala_ml_autodiff_linear_reg_fit(
        X,
        y,
        config={"epochs": 20, "learning_rate": 0.05},
    )

    assert result.report.backend == "c_ctypes"
    assert result.report.final_loss < result.report.initial_loss
