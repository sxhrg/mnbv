import json
import tempfile
import unittest
from pathlib import Path

from hala.circuit import (
    hala_circuit_archive_asset,
    hala_circuit_archive_assets,
    hala_circuit_archived_asset,
    hala_circuit_archived_asset_status,
    hala_circuit_archived_asset_text,
    hala_circuit_asset,
    hala_circuit_asset_names,
    hala_circuit_asset_path,
    hala_circuit_verify_archived_assets,
)


class CircuitAssetArchiveTests(unittest.TestCase):
    def test_archive_asset_writes_selected_asset_and_round_trips_queries(self) -> None:
        asset_name = "solver_condition_setup_contract"

        with tempfile.TemporaryDirectory() as temp_dir:
            written_path = Path(hala_circuit_archive_asset(temp_dir, asset_name))

            self.assertTrue(written_path.exists())
            self.assertEqual(
                hala_circuit_archived_asset(temp_dir, asset_name),
                hala_circuit_asset(asset_name),
            )
            self.assertEqual(
                hala_circuit_archived_asset_text(temp_dir, asset_name),
                written_path.read_text(encoding="utf-8"),
            )
            self.assertFalse(
                (Path(temp_dir) / "assets" / "schematic_modeling_foundation_freeze.json").exists()
            )

    def test_archived_asset_status_reports_missing_and_in_sync_states(self) -> None:
        asset_name = "teaching_voltage_divider"

        with tempfile.TemporaryDirectory() as temp_dir:
            missing_status = hala_circuit_archived_asset_status(temp_dir, asset_name)
            hala_circuit_archive_asset(temp_dir, asset_name)
            synced_status = hala_circuit_archived_asset_status(temp_dir, asset_name)

        self.assertFalse(missing_status["exists"])
        self.assertFalse(missing_status["in_sync"])
        self.assertEqual(missing_status["drift_fields"], ("missing",))
        self.assertTrue(synced_status["exists"])
        self.assertTrue(synced_status["in_sync"])
        self.assertEqual(synced_status["drift_fields"], ())
        self.assertTrue(
            hala_circuit_asset_path(asset_name).replace("\\", "/").endswith(
                synced_status["asset_path"]
            )
        )
        self.assertEqual(
            synced_status["expected_digest"],
            synced_status["actual_digest"],
        )

    def test_archived_asset_status_accepts_semantically_equivalent_json(self) -> None:
        asset_name = "device_library_loading_contract"

        with tempfile.TemporaryDirectory() as temp_dir:
            target = Path(hala_circuit_archive_asset(temp_dir, asset_name))
            payload = hala_circuit_asset(asset_name)
            target.write_text(json.dumps(payload, separators=(",", ":")), encoding="utf-8")

            status = hala_circuit_archived_asset_status(temp_dir, asset_name)

        self.assertTrue(status["exists"])
        self.assertTrue(status["in_sync"])
        self.assertEqual(status["drift_fields"], ())

    def test_verify_archived_assets_reports_missing_and_drifted_assets(self) -> None:
        with tempfile.TemporaryDirectory() as temp_dir:
            hala_circuit_archive_assets(temp_dir)

            drifted_path = Path(hala_circuit_archive_asset(temp_dir, "foundation_packet"))
            drifted_payload = hala_circuit_archived_asset(temp_dir, "foundation_packet")
            drifted_payload["topic"] = "drifted_topic"
            drifted_path.write_text(
                json.dumps(drifted_payload, indent=2, sort_keys=True),
                encoding="utf-8",
            )

            missing_path = Path(hala_circuit_archive_asset(temp_dir, "external_reference_exit"))
            missing_path.unlink()

            report = hala_circuit_verify_archived_assets(temp_dir)

        self.assertEqual(report["checked_assets"], len(hala_circuit_asset_names()))
        self.assertFalse(report["in_sync"])
        self.assertEqual(report["missing_assets"], ("external_reference_exit",))
        self.assertEqual(report["drifted_assets"], ("foundation_packet",))
        status_by_name = {
            item["name"]: item for item in report["asset_statuses"]
        }
        self.assertEqual(
            status_by_name["external_reference_exit"]["drift_fields"],
            ("missing",),
        )
        self.assertEqual(
            status_by_name["foundation_packet"]["drift_fields"],
            ("content_mismatch",),
        )


if __name__ == "__main__":
    unittest.main()
