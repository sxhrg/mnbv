import json
import tempfile
import unittest
from pathlib import Path

from hala.physics.finite_volume import (
    finite_volume_foundation_manifest,
    finite_volume_foundation_packet,
    finite_volume_regression_sample_packs,
    finite_volume_workspace_entry,
)
from hala.physics.finite_volume_assets import (
    PHYSICS_FV_CONTROL_VOLUME_SCALAR_TRANSPORT_TEACHING_SAMPLE,
    PHYSICS_FV_FOUNDATION_FREEZE_MANIFEST,
    PHYSICS_FV_FOUNDATION_FROZEN_FACE_UPDATE_BASELINE,
    PHYSICS_FV_FOUNDATION_PACKET,
    PHYSICS_FV_HARDWARE_PROMOTION_EVALUATION,
    PHYSICS_FV_INDUSTRIAL_REGRESSION_CASE_PACK,
    PHYSICS_FV_MESH_IMPORT_BOUNDARY_REPRODUCTION,
    PHYSICS_FV_WORKSPACE_ENTRY,
    hala_physics_fv_archive_assets,
    hala_physics_fv_asset_digest,
    hala_physics_fv_asset_names,
    hala_physics_fv_asset_path,
    hala_physics_fv_assets,
    hala_physics_fv_compare_assets,
)


def _canonical(value):
    return json.dumps(value, indent=2, sort_keys=True, ensure_ascii=True)


class PhysicsFiniteVolumeFoundationTests(unittest.TestCase):
    def test_foundation_packet_asset_matches_live_builder(self):
        self.assertEqual(
            _canonical(PHYSICS_FV_FOUNDATION_PACKET),
            _canonical(finite_volume_foundation_packet().to_dict()),
        )

    def test_foundation_manifest_root_hardware_lanes_match_live_builder(self):
        live_manifest = finite_volume_foundation_manifest()

        self.assertEqual(
            tuple(PHYSICS_FV_FOUNDATION_FREEZE_MANIFEST["hardware_evaluation_lanes"]),
            tuple(live_manifest["hardware_evaluation_lanes"]),
        )
        self.assertEqual(
            tuple(live_manifest["hardware_evaluation_lanes"]),
            tuple(live_manifest["foundation_packet"]["hardware_evaluation_lanes"]),
        )

    def test_workspace_entry_asset_matches_live_builder(self):
        self.assertEqual(
            _canonical(PHYSICS_FV_WORKSPACE_ENTRY),
            _canonical(finite_volume_workspace_entry().to_dict()),
        )

    def test_sample_assets_match_live_regression_packs(self):
        by_sample_id = {
            pack.sample_id: pack.to_dict() for pack in finite_volume_regression_sample_packs()
        }

        self.assertEqual(
            _canonical(PHYSICS_FV_CONTROL_VOLUME_SCALAR_TRANSPORT_TEACHING_SAMPLE),
            _canonical(by_sample_id["teaching_scalar_transport_1d"]),
        )
        self.assertEqual(
            _canonical(PHYSICS_FV_MESH_IMPORT_BOUNDARY_REPRODUCTION),
            _canonical(by_sample_id["research_mesh_import_boundary_reproduction"]),
        )
        self.assertEqual(
            _canonical(PHYSICS_FV_INDUSTRIAL_REGRESSION_CASE_PACK),
            _canonical(by_sample_id["industrial_regression_mixing_channel"]),
        )

    def test_asset_registry_exposes_complete_bundle(self):
        expected = {
            "finite_volume_foundation_freeze_manifest",
            "foundation_packet",
            "workspace_entry",
            "control_volume_scalar_transport_teaching_sample",
            "mesh_import_boundary_reproduction",
            "industrial_regression_case_pack",
            "foundation_frozen_face_update_baseline",
            "hardware_promotion_evaluation",
        }
        self.assertEqual(set(hala_physics_fv_asset_names()), expected)
        for name in hala_physics_fv_asset_names():
            self.assertTrue(Path(hala_physics_fv_asset_path(name)).is_file())
            self.assertEqual(len(hala_physics_fv_asset_digest(name)), 64)

    def test_asset_archive_and_compare_round_trip(self):
        assets = hala_physics_fv_assets()
        self.assertEqual(
            hala_physics_fv_compare_assets(assets, assets),
            {"added": [], "removed": [], "changed": []},
        )

        with tempfile.TemporaryDirectory() as tmpdir:
            written = hala_physics_fv_archive_assets(tmpdir)
            self.assertEqual(set(written), set(hala_physics_fv_asset_names()))
            for path in written.values():
                self.assertTrue(Path(path).is_file())

    def test_performance_assets_align_with_foundation_manifest(self):
        manifest_lanes = PHYSICS_FV_FOUNDATION_FREEZE_MANIFEST["hardware_evaluation_lanes"]

        self.assertEqual(
            PHYSICS_FV_FOUNDATION_FROZEN_FACE_UPDATE_BASELINE["stage"],
            PHYSICS_FV_FOUNDATION_FREEZE_MANIFEST["stage"],
        )
        self.assertEqual(
            PHYSICS_FV_FOUNDATION_FROZEN_FACE_UPDATE_BASELINE["runtime_alignment"],
            PHYSICS_FV_FOUNDATION_FREEZE_MANIFEST["runtime_alignment"],
        )
        self.assertGreaterEqual(
            len(PHYSICS_FV_FOUNDATION_FROZEN_FACE_UPDATE_BASELINE["baseline_metrics"]),
            3,
        )

        candidate_lanes = [
            candidate["lane"]
            for candidate in PHYSICS_FV_HARDWARE_PROMOTION_EVALUATION["promotion_candidates"]
        ]
        self.assertEqual(candidate_lanes, manifest_lanes)
        self.assertEqual(
            PHYSICS_FV_HARDWARE_PROMOTION_EVALUATION["runtime_alignment"],
            PHYSICS_FV_FOUNDATION_FREEZE_MANIFEST["runtime_alignment"],
        )


if __name__ == "__main__":
    unittest.main()
