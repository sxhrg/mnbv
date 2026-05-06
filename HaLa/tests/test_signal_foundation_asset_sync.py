import json
import tempfile
import unittest
from pathlib import Path

from hala.signal import (
    signal_archive_assets,
    signal_asset_names,
    signal_assets,
    signal_compare_generated_to_shipped_assets,
    signal_delivery_checklist,
    signal_delivery_coverage,
    signal_first_usable_readiness_report,
    signal_foundation_packet,
    signal_generated_assets,
    signal_load_formal_asset,
    signal_reference_profiles,
    signal_relationship_contracts,
    signal_shared_foundation_alignment,
)


_LEGACY_SIGNAL_FREEZE_NAMES = (
    "foundation_packet",
    "foundation_snapshot",
    "signal_foundation_packet",
    "rsrc/hala-signal/foundation_packet.json",
)


class SignalFoundationAssetSyncTest(unittest.TestCase):
    def assertNoLegacyFreezeNames(self, payload) -> None:
        text = json.dumps(payload, ensure_ascii=True, sort_keys=True)
        for name in _LEGACY_SIGNAL_FREEZE_NAMES:
            self.assertNotIn(name, text, text)

    def test_generated_assets_match_shipped_assets(self) -> None:
        comparison = signal_compare_generated_to_shipped_assets()

        self.assertIn("added", comparison)
        self.assertIn("removed", comparison)
        self.assertIn("changed", comparison)
        self.assertEqual(comparison["added"], [], comparison)
        self.assertEqual(comparison["removed"], [], comparison)
        self.assertEqual(comparison["changed"], [], comparison)

    def test_first_usable_bridge_policy_uses_boolean_false_and_ready_status(self) -> None:
        packet = signal_foundation_packet()

        self.assertIn("blocks_first_usable", packet.external_bridge_policy)
        blocks_first_usable = packet.external_bridge_policy["blocks_first_usable"]
        self.assertIs(type(blocks_first_usable), bool)
        self.assertFalse(blocks_first_usable)

        readiness_report = signal_first_usable_readiness_report()

        self.assertEqual(readiness_report.status, "ready")

    def test_public_generated_and_shipped_assets_only_expose_foundation_freeze_name(self) -> None:
        shipped_assets = signal_assets()
        generated_assets = signal_generated_assets()
        stage_manifest = signal_load_formal_asset("stage_manifest")

        self.assertIn("foundation_freeze_asset", shipped_assets)
        self.assertIn("foundation_freeze", shipped_assets)
        self.assertNotIn("foundation_packet", signal_asset_names())
        self.assertNotIn("foundation_snapshot", signal_asset_names())
        self.assertNotIn("foundation_packet", shipped_assets)
        self.assertNotIn("foundation_snapshot", shipped_assets)
        self.assertNotIn("foundation_packet", generated_assets)
        self.assertNotIn("foundation_snapshot", generated_assets)
        self.assertIn("foundation_freeze", stage_manifest)
        self.assertNotIn("foundation_packet", stage_manifest)

        self.assertNoLegacyFreezeNames(shipped_assets)
        self.assertNoLegacyFreezeNames(generated_assets)
        self.assertNoLegacyFreezeNames(stage_manifest)

    def test_archive_integrity_and_first_usable_outputs_keep_foundation_freeze_consistent(self) -> None:
        workspace_entry = signal_load_formal_asset("workspace_entry")
        stage_manifest = signal_load_formal_asset("stage_manifest")

        self.assertEqual(
            workspace_entry["foundation_freeze_asset"],
            "rsrc/hala-signal/foundation_freeze.json",
        )
        self.assertNotIn("foundation_packet_asset", workspace_entry)
        self.assertEqual(
            stage_manifest["workspace_entry"]["foundation_freeze_asset"],
            "rsrc/hala-signal/foundation_freeze.json",
        )
        self.assertNotIn("foundation_packet_asset", stage_manifest["workspace_entry"])
        self.assertTrue(stage_manifest["foundation_integrity_report"]["passes"])
        self.assertEqual(stage_manifest["first_usable_readiness_report"]["status"], "ready")
        self.assertTrue(
            all(
                "foundation_packet.json" not in route
                for route in stage_manifest["foundation_integrity_report"]["required_asset_routes"]
            )
        )

        with tempfile.TemporaryDirectory() as tmpdir:
            archived = signal_archive_assets(tmpdir)

            self.assertIn("foundation_freeze_asset", archived)
            self.assertIn("foundation_freeze", archived)
            self.assertNotIn("foundation_packet", archived)
            self.assertNotIn("foundation_snapshot", archived)
            self.assertTrue((Path(tmpdir) / "foundation_freeze.json").is_file())
            self.assertFalse((Path(tmpdir) / "foundation_packet.json").exists())

            archive_payload = {name: Path(path).relative_to(tmpdir).as_posix() for name, path in archived.items()}
            self.assertNoLegacyFreezeNames(archive_payload)

    def test_compatibility_aliases_resolve_without_leaking_to_public_surfaces(self) -> None:
        canonical = signal_load_formal_asset("foundation_freeze")
        self.assertEqual(canonical, signal_load_formal_asset("foundation_packet"))
        self.assertEqual(canonical, signal_load_formal_asset("foundation_snapshot"))
        self.assertNoLegacyFreezeNames(signal_load_formal_asset("workspace_entry"))

    def test_relationship_contracts_freeze_bottom_stage_discrete_signal_links(self) -> None:
        relationships = signal_relationship_contracts()
        relationship_map = {}
        for item in relationships:
            relationship_map.setdefault(item.relationship_type.value, set()).add(item.counterpart_id)

        self.assertEqual(
            relationship_map,
            {
                "direct_workflow_service": {
                    "signal_object_modeling_and_sampling_boundary_confirmation",
                    "data_ingestion_and_stream_format_loading",
                    "algorithm_selection_and_chain_configuration",
                },
                "reference_only": {
                    "matlab_signal_processing_toolbox",
                    "matlab_communications_toolbox",
                    "gnu_radio",
                },
                "shared_foundation_dependency": {
                    "unified_runtime_and_error_model",
                    "unified_memory_and_object_pool",
                    "array_tensor_and_sparse_container",
                    "numeric_special_function_core",
                },
            },
        )

    def test_delivery_and_reference_contracts_remain_frozen(self) -> None:
        checklist = signal_delivery_checklist()
        coverage = signal_delivery_coverage()
        reference_profiles = signal_reference_profiles()
        shared_alignment = signal_shared_foundation_alignment()

        self.assertEqual(
            {item.category.value for item in checklist},
            {
                "functionality",
                "performance",
                "diagnostics",
                "documentation",
                "templates",
                "public_samples",
            },
        )
        self.assertTrue(all(item.ready for item in checklist), checklist)
        self.assertTrue(coverage.functionality)
        self.assertTrue(coverage.performance)
        self.assertTrue(coverage.diagnostics)
        self.assertTrue(coverage.documentation)
        self.assertTrue(coverage.templates)
        self.assertTrue(coverage.public_samples)
        self.assertEqual(
            reference_profiles,
            (
                "communications_toolbox_result_interpretation_reference",
                "gnuradio_stream_template_reference",
                "matlab_signal_processing_workflow_reference",
            ),
        )
        self.assertEqual(
            {item.alignment_key: item.alignment_value for item in shared_alignment},
            {
                "runtime_error_model": "hala.core.foundation.DiagnosticRecord",
                "allocator_and_object_pool": (
                    "reuse shared contiguous numpy or native array storage without private cache semantics"
                ),
                "array_tensor_sparse_container": (
                    "reuse dense descriptor and array diagnostics for signal containers"
                ),
                "numeric_special_core": (
                    "reuse shared numeric helpers for window, spectrum and unit normalization"
                ),
            },
        )


if __name__ == "__main__":
    unittest.main()
