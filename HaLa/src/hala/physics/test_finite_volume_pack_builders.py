import json
import tempfile
import unittest
from pathlib import Path

from hala.physics import (
    hala_physics_fv_foundation_asset_document,
    hala_physics_fv_foundation_asset_status,
    hala_physics_fv_load_regression_sample_pack_by_asset_path,
    hala_physics_fv_load_result_object_pack_by_asset_path,
    hala_physics_fv_package_document,
    hala_physics_fv_package_document_status,
    hala_physics_fv_topic_shell_document,
    hala_physics_fv_topic_shell_document_read,
    hala_physics_fv_topic_shell_document_status,
    hala_physics_fv_write_foundation_asset_document,
    hala_physics_fv_write_foundation_asset_documents,
    hala_physics_fv_write_package_document,
    hala_physics_fv_write_package_documents,
    hala_physics_fv_write_topic_shell_document,
    hala_physics_fv_write_topic_shell_documents,
)


class PhysicsFiniteVolumePackBuilderTests(unittest.TestCase):
    def test_write_package_document_exports_single_result_pack_at_canonical_path(self):
        asset_path = (
            "fluid_thermal_result_object_package/result_object_pack/"
            "teaching_scalar_transport_1d"
        )

        with tempfile.TemporaryDirectory() as archive_root:
            written_path = Path(
                hala_physics_fv_write_package_document(
                    f"{asset_path}.json",
                    archive_root,
                )
            )

            self.assertEqual(
                written_path,
                Path(archive_root) / f"{asset_path}.json",
            )
            self.assertEqual(
                json.loads(written_path.read_text(encoding="utf-8")),
                hala_physics_fv_package_document(asset_path),
            )
            self.assertEqual(
                hala_physics_fv_load_result_object_pack_by_asset_path(
                    asset_path,
                    archive_root,
                ).to_dict(),
                hala_physics_fv_package_document(asset_path),
            )

    def test_write_package_documents_exports_selected_subset(self):
        result_asset = (
            "fluid_thermal_result_object_package/result_object_pack/"
            "research_mesh_import_boundary_reproduction"
        )
        regression_asset = (
            "industrial_case_and_public_regression_package/finite_volume_sample_pack/"
            "research_mesh_import_boundary_reproduction"
        )
        omitted_asset = (
            "solver_and_field_cache_package/field_cache_pack/"
            "research_mesh_import_boundary_reproduction"
        )

        with tempfile.TemporaryDirectory() as archive_root:
            written = hala_physics_fv_write_package_documents(
                archive_root,
                [result_asset, f"{regression_asset}.json"],
            )

            self.assertEqual(
                set(written),
                {result_asset, regression_asset},
            )
            self.assertFalse(
                (Path(archive_root) / f"{omitted_asset}.json").exists()
            )
            self.assertEqual(
                hala_physics_fv_load_regression_sample_pack_by_asset_path(
                    regression_asset,
                    archive_root,
                ).to_dict(),
                hala_physics_fv_package_document(regression_asset),
            )

    def test_write_package_document_exports_standalone_control_volume_object(self):
        asset_path = (
            "fluid_thermal_result_object_package/control_volume_object/"
            "teaching_scalar_transport_1d"
        )

        live_status = hala_physics_fv_package_document_status(asset_path)

        self.assertIsNotNone(live_status)
        assert live_status is not None
        self.assertEqual(live_status["package_key"], asset_path)
        self.assertEqual(live_status["asset_path"], f"{asset_path}.json")
        self.assertTrue(live_status["exists"])
        self.assertTrue(live_status["in_sync"])

        with tempfile.TemporaryDirectory() as archive_root:
            written_path = Path(
                hala_physics_fv_write_package_document(
                    asset_path,
                    archive_root,
                )
            )

            self.assertEqual(
                written_path,
                Path(archive_root) / f"{asset_path}.json",
            )
            self.assertEqual(
                json.loads(written_path.read_text(encoding="utf-8")),
                hala_physics_fv_package_document(asset_path),
            )

            archived_status = hala_physics_fv_package_document_status(
                asset_path,
                archive_root,
            )

            self.assertIsNotNone(archived_status)
            assert archived_status is not None
            self.assertTrue(archived_status["exists"])
            self.assertTrue(archived_status["in_sync"])
            self.assertEqual(
                archived_status["resolved_path"],
                str(written_path),
            )
            self.assertEqual(
                archived_status["actual_digest"],
                archived_status["expected_digest"],
            )

    def test_package_document_status_tracks_live_and_archived_package_exports(self):
        asset_path = (
            "fluid_thermal_result_object_package/result_object_pack/"
            "teaching_scalar_transport_1d"
        )

        live_status = hala_physics_fv_package_document_status(asset_path)

        self.assertIsNotNone(live_status)
        assert live_status is not None
        self.assertEqual(live_status["package_key"], asset_path)
        self.assertEqual(live_status["asset_path"], f"{asset_path}.json")
        self.assertEqual(live_status["resolved_path"], f"{asset_path}.json")
        self.assertTrue(live_status["exists"])
        self.assertTrue(live_status["in_sync"])
        self.assertEqual(live_status["actual_digest"], live_status["expected_digest"])
        self.assertEqual(live_status["drift_fields"], ())

        with tempfile.TemporaryDirectory() as archive_root:
            missing_archive_status = hala_physics_fv_package_document_status(
                asset_path,
                archive_root,
            )
            self.assertIsNotNone(missing_archive_status)
            assert missing_archive_status is not None
            self.assertFalse(missing_archive_status["exists"])
            self.assertFalse(missing_archive_status["in_sync"])
            self.assertIsNone(missing_archive_status["actual_digest"])
            self.assertEqual(missing_archive_status["drift_fields"], ())

            written_path = Path(
                hala_physics_fv_write_package_document(asset_path, archive_root)
            )
            archived_status = hala_physics_fv_package_document_status(
                f"{asset_path}.json",
                archive_root,
            )

            self.assertIsNotNone(archived_status)
            assert archived_status is not None
            self.assertEqual(archived_status["resolved_path"], str(written_path))
            self.assertTrue(archived_status["exists"])
            self.assertTrue(archived_status["in_sync"])
            self.assertEqual(
                archived_status["actual_digest"],
                archived_status["expected_digest"],
            )
            self.assertEqual(archived_status["drift_fields"], ())

        self.assertIsNone(hala_physics_fv_package_document_status("missing_package"))

    def test_write_foundation_asset_document_exports_single_manifest(self):
        asset_path = "assets/control_volume_finite_volume_foundation_freeze.json"

        with tempfile.TemporaryDirectory() as archive_root:
            written_path = Path(
                hala_physics_fv_write_foundation_asset_document(
                    asset_path,
                    archive_root,
                )
            )

            self.assertEqual(
                written_path,
                Path(archive_root) / asset_path,
            )
            self.assertEqual(
                json.loads(written_path.read_text(encoding="utf-8")),
                hala_physics_fv_foundation_asset_document(asset_path),
            )
            status = hala_physics_fv_foundation_asset_status(
                asset_path,
                archive_root,
            )

            self.assertEqual(
                status["asset_name"],
                "finite_volume_foundation_freeze_manifest",
            )
            self.assertEqual(status["asset_path"], asset_path)
            self.assertEqual(status["resolved_path"], str(written_path))
            self.assertTrue(status["exists"])
            self.assertTrue(status["in_sync"])
            self.assertEqual(status["drift_fields"], ())
            self.assertEqual(
                status["expected_digest"],
                hala_physics_fv_foundation_asset_status(asset_path)["expected_digest"],
            )

    def test_write_foundation_asset_documents_exports_selected_subset(self):
        selected_assets = (
            "foundation_packet.json",
            "workspace_entry.json",
        )

        with tempfile.TemporaryDirectory() as archive_root:
            written = hala_physics_fv_write_foundation_asset_documents(
                archive_root,
                selected_assets,
            )

            self.assertEqual(set(written), set(selected_assets))
            self.assertFalse(
                (
                    Path(archive_root)
                    / "assets"
                    / "control_volume_finite_volume_foundation_freeze.json"
                ).exists()
            )
            for asset_path in selected_assets:
                self.assertEqual(
                    json.loads(Path(written[asset_path]).read_text(encoding="utf-8")),
                    hala_physics_fv_foundation_asset_document(asset_path),
                )

    def test_topic_shell_document_exposes_mesh_import_as_independent_freeze_shell(self):
        document = hala_physics_fv_topic_shell_document(
            "mesh_asset_and_material_loading"
        )

        self.assertIsNotNone(document)
        self.assertEqual(document["topic_id"], "mesh_asset_and_material_loading")
        self.assertEqual(document["topic_order"], 2)
        self.assertEqual(document["display_name"], "Mesh Asset And Material Loading")
        self.assertEqual(document["stage"], "foundation_freeze")
        self.assertEqual(
            document["asset_path"],
            "topic_shells/mesh_asset_and_material_loading/foundation_freeze.json",
        )
        self.assertEqual(
            document["template_ids"],
            ["mesh_import_boundary_reproduction"],
        )
        self.assertEqual(
            document["sample_ids"],
            ["research_mesh_import_boundary_reproduction"],
        )
        self.assertEqual(
            document["acceptance_case_ids"],
            ["research_mesh_import_boundary_reproduction"],
        )
        self.assertEqual(
            [item["asset_path"] for item in document["template_assets"]],
            ["research_samples/mesh_import_boundary_reproduction"],
        )
        self.assertEqual(
            [item["sample_id"] for item in document["regression_samples"]],
            ["research_mesh_import_boundary_reproduction"],
        )
        self.assertIn("fluid_thermal_result_object_package", document["integration_targets"])
        self.assertIn("unified_task_scheduler", document["whole_machine_targets"])

    def test_write_topic_shell_document_exports_mesh_topic_to_canonical_path(self):
        topic_id = "mesh_asset_and_material_loading"

        with tempfile.TemporaryDirectory() as archive_root:
            written_path = Path(
                hala_physics_fv_write_topic_shell_document(topic_id, archive_root)
            )

            self.assertEqual(
                written_path,
                Path(archive_root)
                / "topic_shells"
                / topic_id
                / "foundation_freeze.json",
            )
            self.assertEqual(
                json.loads(written_path.read_text(encoding="utf-8")),
                hala_physics_fv_topic_shell_document(topic_id),
            )
            self.assertEqual(
                hala_physics_fv_topic_shell_document_read(topic_id, archive_root),
                written_path.read_text(encoding="utf-8"),
            )

    def test_topic_shell_document_status_tracks_live_and_archived_shell_exports(self):
        topic_id = "mesh_asset_and_material_loading"

        live_status = hala_physics_fv_topic_shell_document_status(topic_id)

        self.assertIsNotNone(live_status)
        assert live_status is not None
        self.assertEqual(live_status["topic_id"], topic_id)
        self.assertEqual(live_status["stage"], "foundation_freeze")
        self.assertEqual(
            live_status["asset_path"],
            "topic_shells/mesh_asset_and_material_loading/foundation_freeze.json",
        )
        self.assertEqual(
            live_status["resolved_path"],
            "topic_shells/mesh_asset_and_material_loading/foundation_freeze.json",
        )
        self.assertTrue(live_status["exists"])
        self.assertTrue(live_status["in_sync"])
        self.assertEqual(live_status["actual_digest"], live_status["expected_digest"])
        self.assertEqual(live_status["drift_fields"], ())

        with tempfile.TemporaryDirectory() as archive_root:
            missing_archive_status = hala_physics_fv_topic_shell_document_status(
                topic_id,
                archive_root,
            )
            self.assertIsNotNone(missing_archive_status)
            assert missing_archive_status is not None
            self.assertFalse(missing_archive_status["exists"])
            self.assertFalse(missing_archive_status["in_sync"])
            self.assertIsNone(missing_archive_status["actual_digest"])
            self.assertEqual(missing_archive_status["drift_fields"], ("missing",))

            written_path = Path(
                hala_physics_fv_write_topic_shell_document(topic_id, archive_root)
            )
            archived_status = hala_physics_fv_topic_shell_document_status(
                "topic_shells\\mesh_asset_and_material_loading\\foundation_freeze",
                archive_root,
            )

            self.assertIsNotNone(archived_status)
            assert archived_status is not None
            self.assertEqual(archived_status["stage"], "foundation_freeze")
            self.assertEqual(archived_status["resolved_path"], str(written_path))
            self.assertTrue(archived_status["exists"])
            self.assertTrue(archived_status["in_sync"])
            self.assertEqual(
                archived_status["actual_digest"],
                archived_status["expected_digest"],
            )
            self.assertEqual(archived_status["drift_fields"], ())

        self.assertIsNone(hala_physics_fv_topic_shell_document_status("missing_topic_shell"))

    def test_write_topic_shell_documents_exports_selected_subset(self):
        selected_topics = (
            "mesh_asset_and_material_loading",
            "solver_strategy_and_turbulence_configuration",
        )

        with tempfile.TemporaryDirectory() as archive_root:
            written = hala_physics_fv_write_topic_shell_documents(
                archive_root,
                selected_topics,
            )

            self.assertEqual(set(written), set(selected_topics))
            self.assertFalse(
                (
                    Path(archive_root)
                    / "topic_shells"
                    / "fluid_object_modeling_and_boundary_confirmation"
                    / "foundation_freeze.json"
                ).exists()
            )
            for topic_id in selected_topics:
                self.assertEqual(
                    json.loads(Path(written[topic_id]).read_text(encoding="utf-8")),
                    hala_physics_fv_topic_shell_document(topic_id),
                )


if __name__ == "__main__":
    unittest.main()
