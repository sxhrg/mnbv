import unittest

from hala.visualization import VISUALIZATION_2D_EXTERNAL_BRIDGE_PLAN
from hala.visualization.visualization_assets import (
    hala_visualization_2d_assets,
    hala_visualization_2d_compare_assets,
    hala_visualization_2d_foundation_asset_validation_summary,
    hala_visualization_2d_frozen_asset_alignment_report,
)


class VisualizationAssetContractTests(unittest.TestCase):
    def test_top_level_exports_external_bridge_plan_asset(self) -> None:
        self.assertEqual(
            VISUALIZATION_2D_EXTERNAL_BRIDGE_PLAN["bridge_id"],
            "vis2d_native_preview_exit_archive",
        )
        self.assertEqual(
            VISUALIZATION_2D_EXTERNAL_BRIDGE_PLAN["replacement_stage"],
            "first_usable_capability",
        )

    def test_compare_assets_uses_frozen_asset_name_key(self) -> None:
        left = hala_visualization_2d_assets()
        right = dict(left)
        right["visualization_2d_acceptance_gates"] = {"contract_changed": True}

        comparison = hala_visualization_2d_compare_assets(left, right)

        self.assertEqual(len(comparison["changed"]), 1)
        self.assertEqual(
            comparison["changed"][0]["asset_name"],
            "visualization_2d_acceptance_gates",
        )
        self.assertNotIn("asset", comparison["changed"][0])

    def test_compare_assets_reports_additions_and_removals(self) -> None:
        comparison = hala_visualization_2d_compare_assets(
            {
                "left_only": {"side": "left"},
                "shared": {"stable": True},
            },
            {
                "right_only": {"side": "right"},
                "shared": {"stable": True},
            },
        )

        self.assertEqual(comparison["added"], ["right_only"])
        self.assertEqual(comparison["removed"], ["left_only"])
        self.assertEqual(comparison["changed"], [])

    def test_foundation_asset_validation_summary_passes_for_frozen_assets(self) -> None:
        summary = hala_visualization_2d_foundation_asset_validation_summary()

        self.assertTrue(summary["passed"])
        self.assertEqual(summary["version_tag"], "hala.visualization.2d.foundation.v1")
        self.assertEqual(summary["stage"], "foundation_frozen")
        self.assertEqual(
            summary["public_capability_ids"],
            [
                "formal_chart_object",
                "formal_axis_config_table",
                "formal_series_style_archive",
                "formal_result_description_card",
                "result_object_package_entry",
                "scene_cache_package_entry",
                "visual_regression_gallery_entry",
            ],
        )
        self.assertEqual(
            summary["internal_validation_sample_ids"],
            ["vis2d_regression_gallery_case"],
        )
        self.assertEqual(
            summary["formal_object_ids"],
            [
                "chart_object",
                "axis_config_table",
                "series_style_archive",
                "result_description_card",
            ],
        )
        self.assertEqual(
            summary["whole_machine_route_ids"],
            [
                "desktop_shell.workspace",
                "task_scheduler",
                "project_space",
            ],
        )
        self.assertEqual(
            summary["acceptance_gate_dimensions"],
            [
                "functional_completeness",
                "numerical_stability",
                "performance_ceiling",
            ],
        )
        self.assertEqual(summary["preview_surface_id"], "native_svg_preview_surface")
        self.assertEqual(
            summary["preview_surface_asset"],
            "visual_regression_gallery/plot_preview.svg",
        )
        self.assertEqual(summary["missing_assets"]["manifest_assets"], [])
        self.assertTrue(summary["checks"]["deliverable_categories_complete"])
        self.assertTrue(summary["checks"]["bridge_governance_frozen"])
        self.assertTrue(summary["checks"]["formal_objects_frozen"])
        self.assertTrue(summary["checks"]["whole_machine_routes_frozen"])
        self.assertTrue(summary["checks"]["preview_surface_routed"])

    def test_foundation_asset_validation_summary_reports_broken_public_sample_closure(self) -> None:
        assets = hala_visualization_2d_assets()
        assets["visualization_2d_foundation_freeze_manifest"]["public_sample_ids"] = [
            "vis2d_teaching_sample_case",
        ]
        assets["visualization_2d_backflow_contract"]["supporting_assets"].append(
            "visualization_2d_missing_asset"
        )

        summary = hala_visualization_2d_foundation_asset_validation_summary(assets)

        self.assertFalse(summary["passed"])
        self.assertFalse(summary["checks"]["public_samples_frozen"])
        self.assertFalse(summary["checks"]["supporting_assets_registered"])
        self.assertEqual(
            summary["missing_assets"]["supporting_assets"],
            ["visualization_2d_missing_asset"],
        )

    def test_foundation_asset_validation_summary_reports_unfrozen_bridge_governance(self) -> None:
        assets = hala_visualization_2d_assets()
        assets["visualization_2d_external_bridge_plan"]["replacement_stage"] = "foundation_frozen"
        assets["visualization_2d_external_bridge_plan"]["exit_conditions"] = []

        summary = hala_visualization_2d_foundation_asset_validation_summary(assets)

        self.assertFalse(summary["passed"])
        self.assertFalse(summary["checks"]["bridge_governance_frozen"])

    def test_foundation_asset_validation_summary_reports_missing_core_assets_without_raising(self) -> None:
        assets = hala_visualization_2d_assets()
        del assets["visualization_2d_foundation_freeze_manifest"]
        del assets["visualization_2d_backflow_contract"]
        del assets["visualization_2d_workspace_templates"]
        del assets["visualization_2d_acceptance_gates"]

        summary = hala_visualization_2d_foundation_asset_validation_summary(assets)

        self.assertFalse(summary["passed"])
        self.assertEqual(
            summary["missing_assets"]["manifest_assets"],
            ["visualization_2d_foundation_freeze_manifest"],
        )
        self.assertEqual(
            summary["missing_assets"]["governance_assets"],
            [
                "visualization_2d_backflow_contract",
                "visualization_2d_workspace_templates",
            ],
        )
        self.assertEqual(
            summary["missing_assets"]["supporting_assets"],
            ["visualization_2d_acceptance_gates"],
        )
        self.assertFalse(summary["checks"]["manifest_assets_registered"])
        self.assertFalse(summary["checks"]["governance_assets_registered"])
        self.assertFalse(summary["checks"]["supporting_assets_registered"])
        self.assertFalse(summary["checks"]["public_capabilities_frozen"])
        self.assertFalse(summary["checks"]["deliverable_categories_complete"])
        self.assertFalse(summary["checks"]["formal_objects_frozen"])
        self.assertFalse(summary["checks"]["whole_machine_routes_frozen"])
        self.assertFalse(summary["checks"]["preview_surface_routed"])

    def test_foundation_asset_validation_summary_reports_object_route_and_preview_drift(self) -> None:
        assets = hala_visualization_2d_assets()
        assets["visualization_2d_workspace_templates"]["formal_object_templates"] = (
            assets["visualization_2d_workspace_templates"]["formal_object_templates"][:-1]
        )
        assets["visualization_2d_workspace_templates"]["whole_machine_entries"][1]["entry_id"] = (
            "scheduler_v2"
        )
        assets["visualization_2d_workspace_templates"]["whole_machine_entries"][0][
            "default_preview_asset"
        ] = "visual_regression_gallery/preview_mismatch.svg"

        summary = hala_visualization_2d_foundation_asset_validation_summary(assets)

        self.assertFalse(summary["passed"])
        self.assertFalse(summary["checks"]["formal_objects_frozen"])
        self.assertFalse(summary["checks"]["whole_machine_routes_frozen"])
        self.assertFalse(summary["checks"]["preview_surface_routed"])

    def test_frozen_asset_alignment_report_passes_for_current_assets(self) -> None:
        report = hala_visualization_2d_frozen_asset_alignment_report()

        self.assertTrue(report["passed"])
        self.assertEqual(report["missing_assets"], [])
        self.assertEqual(report["unexpected_assets"], [])
        self.assertEqual(report["drifted_assets"], [])
        self.assertIn("visualization_2d_foundation_freeze_manifest", report["aligned_assets"])

    def test_frozen_asset_alignment_report_detects_payload_and_top_level_field_drift(self) -> None:
        assets = hala_visualization_2d_assets()
        assets["visualization_2d_acceptance_gates"]["gates"][0]["threshold"] = 0.5
        del assets["visualization_2d_external_bridge_plan"]["diagnostics"]

        report = hala_visualization_2d_frozen_asset_alignment_report(assets)
        drifted = {item["asset_name"]: item for item in report["drifted_assets"]}

        self.assertFalse(report["passed"])
        self.assertEqual(report["missing_assets"], [])
        self.assertEqual(report["unexpected_assets"], [])
        self.assertEqual(
            sorted(drifted),
            [
                "visualization_2d_acceptance_gates",
                "visualization_2d_external_bridge_plan",
            ],
        )
        self.assertEqual(
            drifted["visualization_2d_external_bridge_plan"]["missing_top_level_fields"],
            ["diagnostics"],
        )


if __name__ == "__main__":
    unittest.main()
