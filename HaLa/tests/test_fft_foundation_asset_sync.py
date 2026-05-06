import json
import unittest
from pathlib import Path

from hala.fft import (
    fft_asset_names,
    fft_assets,
    fft_compare_generated_to_shipped_assets,
    fft_delivery_checklist,
    fft_delivery_coverage,
    fft_foundation_packet,
    fft_generated_assets,
    fft_load_formal_asset,
    fft_reference_profiles,
    fft_relationship_matrix,
    fft_shared_foundation_alignment,
    fft_workspace_entry,
)


class FFTFoundationAssetSyncTest(unittest.TestCase):
    def test_generated_assets_match_shipped_assets(self) -> None:
        comparison = fft_compare_generated_to_shipped_assets()

        self.assertEqual(comparison["added"], [], comparison)
        self.assertEqual(comparison["removed"], [], comparison)
        self.assertEqual(comparison["changed"], [], comparison)

    def test_public_assets_use_foundation_freeze_as_canonical_name(self) -> None:
        shipped = fft_assets()
        generated = fft_generated_assets()
        foundation = fft_foundation_packet()

        self.assertIn("foundation_freeze", fft_asset_names())
        self.assertNotIn("foundation_packet", fft_asset_names())
        self.assertNotIn("fft_foundation_packet", fft_asset_names())
        self.assertIn("foundation_freeze", shipped)
        self.assertIn("foundation_freeze", generated)
        self.assertNotIn("foundation_packet", shipped)
        self.assertNotIn("foundation_packet", generated)
        self.assertEqual(
            fft_load_formal_asset("foundation_freeze"),
            fft_load_formal_asset("fft_foundation_packet"),
        )
        self.assertIn("fft_foundation_freeze", foundation.public_capabilities)
        self.assertNotIn("fft_foundation_packet", foundation.public_capabilities)
        self.assertIn("fft_foundation_packet", foundation.internal_validation_capabilities)

    def test_compatibility_alias_file_is_explicit(self) -> None:
        alias_path = Path(__file__).resolve().parents[1] / "src/hala/fft/assets/fft_foundation_packet.json"
        alias_doc = json.loads(alias_path.read_text(encoding="utf-8"))
        workspace = fft_workspace_entry()

        self.assertEqual(alias_doc["object_type"], "hala.fft.foundation_packet_compatibility_alias")
        self.assertTrue(alias_doc["compatibility_only"])
        self.assertEqual(
            alias_doc["alias_of"],
            "src/hala/fft/assets/fft_foundation_freeze_manifest.json",
        )
        self.assertEqual(
            workspace.foundation_freeze_asset,
            "src/hala/fft/assets/fft_foundation_freeze_manifest.json",
        )

    def test_relationship_delivery_and_alignment_contracts_remain_frozen(self) -> None:
        relationships = fft_relationship_matrix()
        relationship_map = {}
        for item in relationships:
            relationship_map.setdefault(item.relationship_type.value, set()).add(item.counterpart_id)

        checklist = fft_delivery_checklist()
        coverage = fft_delivery_coverage()
        reference_profiles = fft_reference_profiles()
        shared_alignment = fft_shared_foundation_alignment()

        self.assertEqual(
            relationship_map,
            {
                "workflow_service": {
                    "data_ingestion_and_stream_format_loading",
                    "algorithm_selection_and_chain_configuration",
                    "execution_scheduling_and_realtime_pipeline_running",
                },
                "reference_only": {"MATLAB Communications Toolbox"},
                "shared_foundation_dependency": {
                    "unified_memory_allocator_and_object_pool",
                    "array_tensor_and_sparse_container",
                    "numeric_and_special_function_core",
                    "linear_algebra_and_sparse_solve",
                },
            },
        )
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
        self.assertTrue(all(item.ready for item in checklist))
        self.assertTrue(coverage.functionality)
        self.assertTrue(coverage.performance)
        self.assertTrue(coverage.diagnostics)
        self.assertTrue(coverage.documentation)
        self.assertTrue(coverage.templates)
        self.assertTrue(coverage.public_samples)
        self.assertEqual(
            reference_profiles,
            ("matlab_communications_toolbox_reference_only_lane",),
        )
        self.assertEqual(
            {item.alignment_key: item.alignment_value for item in shared_alignment},
            {
                "unified_memory_allocator_and_object_pool": (
                    "reuse hala.core runtime allocation and object pool semantics for FFT frames and cached plans"
                ),
                "array_tensor_and_sparse_container": (
                    "reuse shared dense array, tensor view, and sparse container descriptors for ingress and spectrum outputs"
                ),
                "numeric_and_special_function_core": (
                    "reuse shared numeric kernels for normalization, window scaling, and stable spectral postprocessing"
                ),
                "linear_algebra_and_sparse_solve": (
                    "reuse shared linear algebra and sparse solve contracts for batched transforms and downstream spectral operators"
                ),
            },
        )


if __name__ == "__main__":
    unittest.main()
