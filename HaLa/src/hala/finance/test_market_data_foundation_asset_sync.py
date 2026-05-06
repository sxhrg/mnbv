import json
from pathlib import Path
import unittest

from hala.finance import (
    hala_finance_market_data_asset_document,
    hala_finance_market_data_asset_document_read,
    hala_finance_market_data_asset_snapshot_by_path,
    hala_finance_market_data_asset_snapshot_by_source_path,
    hala_finance_market_data_asset_snapshot_find,
    hala_finance_market_data_asset_snapshots,
    hala_finance_market_data_asset_sync_status,
    hala_finance_market_data_access_strategy_contract_for_workflow_role,
    hala_finance_market_data_access_strategy_registry_json,
    hala_finance_market_data_access_strategy_registry_snapshot,
    hala_finance_market_data_catalog_asset_json,
    hala_finance_market_data_catalog_compare,
    hala_finance_market_data_catalog_entry_find,
    hala_finance_market_data_catalog_entries_for_data_kind,
    hala_finance_market_data_catalog_entries_for_format,
    hala_finance_market_data_catalog_entries_for_permission,
    hala_finance_market_data_catalog_entries_for_workflow,
    hala_finance_market_data_corporate_action_adjustment_benchmark_json,
    hala_finance_market_data_corporate_action_adjustment_benchmark_snapshot,
    hala_finance_market_data_directory_archive_manifest,
    hala_finance_market_data_directory_archive_manifest_json,
    hala_finance_market_data_directory_asset,
    hala_finance_market_data_directory_refresh_bundle_asset,
    hala_finance_market_data_directory_refresh_bundle_entries_for_workflow,
    hala_finance_market_data_directory_refresh_bundle_json,
    hala_finance_market_data_directory_refresh_bundle_return_paths_for_workflow,
    hala_finance_market_data_directory_refresh_bundle_snapshot,
    hala_finance_market_data_dataset_access_registry_json,
    hala_finance_market_data_factor_exposure_report_trace_bundle_json,
    hala_finance_market_data_factor_exposure_report_trace_bundle_snapshot,
    hala_finance_market_data_factor_exposure_report_json,
    hala_finance_market_data_factor_exposure_report_snapshot,
    hala_finance_market_data_factor_library_asset_json,
    hala_finance_market_data_factor_library_asset_snapshot,
    hala_finance_market_data_factor_library_exposure_bundle_asset,
    hala_finance_market_data_factor_library_exposure_bundle_json,
    hala_finance_market_data_factor_library_exposure_bundle_snapshot,
    hala_finance_market_data_factor_library_trace_bundle_json,
    hala_finance_market_data_factor_library_trace_bundle_snapshot,
    hala_finance_market_data_foundation_asset_validation,
    hala_finance_market_data_foundation_asset_validation_json,
    hala_finance_market_data_foundation_packet,
    hala_finance_market_data_foundation_packet_diagnostic_find,
    hala_finance_market_data_foundation_packet_diagnostics,
    hala_finance_market_data_formal_asset_return_paths_for_format,
    hala_finance_market_data_formal_asset_return_paths_for_return_target,
    hala_finance_market_data_formal_asset_return_paths_for_workflow,
    hala_finance_market_data_first_usable_readiness_json,
    hala_finance_market_data_first_usable_readiness_report,
    hala_finance_market_data_freeze_readiness_report,
    hala_finance_market_data_freeze_readiness_report_json,
    hala_finance_market_data_governance_freeze_asset,
    hala_finance_market_data_governance_freeze_json,
    hala_finance_market_data_greeks_result_warehouse_json,
    hala_finance_market_data_greeks_result_warehouse_snapshot,
    hala_finance_market_data_monte_carlo_pricing_benchmark_json,
    hala_finance_market_data_monte_carlo_pricing_benchmark_snapshot,
    hala_finance_market_data_workflow_entry_ids,
    hala_finance_market_data_workflow_session_bundle_archive,
    hala_finance_market_data_workflow_session_bundle_archive_find,
    hala_finance_market_data_workflow_session_bundle_archive_json,
    hala_finance_market_data_workflow_session_asset_bundle,
    hala_finance_market_data_workflow_session_asset_bundle_json,
    hala_finance_market_data_trading_calendar_schedule,
    hala_finance_market_data_trading_calendar_schedule_feedback_bundle,
    hala_finance_market_data_trading_calendar_schedule_feedback_bundle_json,
    hala_finance_market_data_trading_calendar_service_coverage,
    hala_finance_market_data_workflow_contract_find,
    hala_finance_market_data_volatility_surface_interpolation_benchmark_json,
    hala_finance_market_data_volatility_surface_interpolation_benchmark_snapshot,
    hala_finance_market_data_yield_curve_fitting_bridge_validation_json,
    hala_finance_market_data_yield_curve_fitting_bridge_validation_snapshot,
    hala_finance_market_data_yield_curve_panel_trace_bundle_json,
    hala_finance_market_data_yield_curve_panel_trace_bundle_snapshot,
    hala_finance_market_data_yield_curve_panel_warehouse_json,
    hala_finance_market_data_yield_curve_panel_warehouse_snapshot,
    hala_finance_market_data_yield_curve_panel_warehouse_archives_format,
    hala_finance_market_data_yield_curve_panel_versions_for_diagnostic_status,
    hala_finance_market_data_yield_curve_panel_versions_for_storage_layout,
)
from hala.finance.market_data import (
    HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION,
    HALA_FINANCE_MARKET_DATA_VERSION_TAG,
    hala_finance_market_data_foundation_json,
)


class MarketDataFoundationAssetSyncTest(unittest.TestCase):
    def test_market_data_catalog_asset_matches_generated_snapshot(self) -> None:
        asset_path = (
            Path(__file__).resolve().parents[3]
            / "rsrc"
            / "hala-finance"
            / "assets"
            / "market_data_catalog_asset.json"
        )
        asset_payload = json.loads(asset_path.read_text(encoding="utf-8"))
        generated_payload = json.loads(hala_finance_market_data_catalog_asset_json())

        self.assertEqual(asset_payload["asset_id"], "market_data_catalog")
        self.assertEqual(asset_payload["asset_path"], "market_data_directory/catalog_asset")
        self.assertEqual(
            tuple(asset_payload["comparison_keys"]),
            (
                "data_kind",
                "provider",
                "permission_scope",
                "formats",
                "latest_version_tag",
            ),
        )
        self.assertEqual(tuple(asset_payload["archive_formats"]), ("json", "csv", "parquet"))
        self.assertEqual(len(asset_payload["entries"]), 6)
        self.assertEqual(asset_payload, generated_payload)

    def test_formal_freeze_asset_matches_generated_snapshot(self) -> None:
        asset_path = (
            Path(__file__).resolve().parents[3]
            / "rsrc"
            / "hala-finance"
            / "assets"
            / "market_data_foundation_freeze.json"
        )
        asset_payload = json.loads(asset_path.read_text(encoding="utf-8"))
        generated_payload = json.loads(hala_finance_market_data_foundation_json())

        self.assertIn("monte_carlo_pricing_european_call", asset_payload)
        self.assertIn("market_data_access_strategy_registry", asset_payload)
        self.assertIn(
            "market_data_directory/access_strategy_registry",
            asset_payload["asset_paths"],
        )
        self.assertEqual(asset_payload, generated_payload)

    def test_formal_freeze_asset_validation_confirms_disk_contract(self) -> None:
        validation = hala_finance_market_data_foundation_asset_validation()
        validation_payload = json.loads(
            hala_finance_market_data_foundation_asset_validation_json()
        )

        self.assertEqual(validation.snapshot_id, "market_data_foundation_freeze")
        self.assertEqual(
            validation.source_path,
            "rsrc/hala-finance/assets/market_data_foundation_freeze.json",
        )
        self.assertTrue(validation.exists)
        self.assertTrue(validation.valid_json)
        self.assertTrue(validation.packet_matches)
        self.assertTrue(validation.stage_matches)
        self.assertTrue(validation.schema_version_matches)
        self.assertTrue(validation.version_tag_matches)
        self.assertTrue(validation.formal_object_ids_match)
        self.assertTrue(validation.formal_object_asset_paths_match)
        self.assertEqual(
            validation.validated_formal_object_ids,
            (
                "market_data_catalog",
                "trading_calendar_service",
                "dataset_access_grant",
                "market_data_access_strategy",
                "yield_curve_panel_warehouse",
                "factor_library",
                "factor_exposure_report",
            ),
        )
        self.assertEqual(validation.missing_formal_object_ids, ())
        self.assertEqual(validation.drift_fields, ())
        self.assertEqual(
            validation.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_FOUNDATION_ASSET_VALIDATION_READY",
        )
        self.assertEqual(validation_payload, validation.to_dict())

    def test_directory_archive_manifest_asset_matches_generated_snapshot(self) -> None:
        asset_path = (
            Path(__file__).resolve().parents[3]
            / "rsrc"
            / "hala-finance"
            / "assets"
            / "market_data_directory_archive_manifest_asset.json"
        )
        asset_payload = json.loads(asset_path.read_text(encoding="utf-8"))
        generated_payload = json.loads(hala_finance_market_data_directory_archive_manifest_json())
        manifest_payload = hala_finance_market_data_directory_archive_manifest().to_dict()
        directory_payload = hala_finance_market_data_directory_asset().to_dict()

        self.assertEqual(asset_payload["asset_id"], "market_data_directory")
        self.assertEqual(asset_payload["asset_path"], "market_data_directory")
        self.assertEqual(
            asset_payload["catalog_asset_path"],
            "market_data_directory/catalog_asset",
        )
        self.assertEqual(tuple(asset_payload["archive_formats"]), ("json", "csv", "parquet"))
        self.assertEqual(tuple(asset_payload["workspace_targets"]), ("desktop_shell.workspace", "task_scheduler", "project_space"))
        self.assertEqual(asset_payload["entry_count"], 6)
        self.assertEqual(asset_payload, generated_payload)
        self.assertEqual(asset_payload, manifest_payload)
        self.assertEqual(asset_payload, directory_payload)

    def test_package_surface_exports_freeze_readiness_report(self) -> None:
        report = hala_finance_market_data_freeze_readiness_report()

        self.assertEqual(report.report_id, "market_data_foundation_readiness")
        self.assertEqual(
            report.asset_path,
            "foundation_readiness/market_data_foundation_readiness",
        )
        self.assertTrue(report.freeze_ready)

    def test_freeze_readiness_asset_matches_generated_snapshot(self) -> None:
        asset_path = (
            Path(__file__).resolve().parents[3]
            / "rsrc"
            / "hala-finance"
            / "assets"
            / "market_data_foundation_readiness.json"
        )
        asset_payload = json.loads(asset_path.read_text(encoding="utf-8"))
        generated_payload = json.loads(hala_finance_market_data_freeze_readiness_report_json())
        report_payload = hala_finance_market_data_freeze_readiness_report().to_dict()

        self.assertEqual(asset_payload["report_id"], "market_data_foundation_readiness")
        self.assertEqual(
            asset_payload["asset_path"],
            "foundation_readiness/market_data_foundation_readiness",
        )
        self.assertEqual(asset_payload["current_stage"], "foundation_frozen")
        self.assertEqual(asset_payload["promotion_target"], "first_usable_capability")
        self.assertEqual(asset_payload["status"], "ready")
        self.assertTrue(asset_payload["freeze_ready"])
        self.assertTrue(asset_payload["promotion_ready"])
        self.assertEqual(asset_payload["public_capability_count"], 12)
        self.assertEqual(asset_payload["formal_object_count"], 7)
        self.assertEqual(asset_payload["promotion_blocker_count"], 0)
        self.assertEqual(asset_payload["blocking_items"], [])
        self.assertEqual(asset_payload, generated_payload)
        self.assertEqual(asset_payload, report_payload)

    def test_package_surface_exports_first_usable_readiness_report(self) -> None:
        report = hala_finance_market_data_first_usable_readiness_report()

        self.assertEqual(report.report_id, "market_data_first_usable_readiness")
        self.assertEqual(
            report.asset_path,
            "first_usable_readiness/market_data_first_usable_readiness",
        )
        self.assertTrue(report.ready)
        self.assertEqual(report.pending_first_usable_promotion_lane_ids, ())

    def test_first_usable_readiness_asset_matches_generated_snapshot(self) -> None:
        asset_path = (
            Path(__file__).resolve().parents[3]
            / "rsrc"
            / "hala-finance"
            / "assets"
            / "market_data_first_usable_readiness.json"
        )
        asset_payload = json.loads(asset_path.read_text(encoding="utf-8"))
        generated_payload = json.loads(hala_finance_market_data_first_usable_readiness_json())
        report_payload = hala_finance_market_data_first_usable_readiness_report().to_dict()

        self.assertEqual(asset_payload["report_id"], "market_data_first_usable_readiness")
        self.assertEqual(
            asset_payload["asset_path"],
            "first_usable_readiness/market_data_first_usable_readiness",
        )
        self.assertEqual(asset_payload["current_stage"], "foundation_frozen")
        self.assertEqual(asset_payload["target_stage"], "first_usable_capability")
        self.assertEqual(asset_payload["status"], "ready")
        self.assertTrue(asset_payload["ready"])
        self.assertTrue(asset_payload["foundation_ready"])
        self.assertEqual(asset_payload["first_usable_promotion_lane_count"], 2)
        self.assertEqual(asset_payload["ready_first_usable_promotion_lane_count"], 2)
        self.assertEqual(asset_payload["pending_first_usable_promotion_lane_ids"], [])
        self.assertEqual(asset_payload["first_usable_bridge_plan_ids"], ["quantlib_reference"])
        self.assertEqual(asset_payload["blocking_items"], [])
        self.assertEqual(asset_payload, generated_payload)
        self.assertEqual(asset_payload, report_payload)

    def test_governance_freeze_asset_matches_generated_snapshot(self) -> None:
        asset_path = (
            Path(__file__).resolve().parents[3]
            / "rsrc"
            / "hala-finance"
            / "assets"
            / "market_data_governance_freeze_asset.json"
        )
        asset_payload = json.loads(asset_path.read_text(encoding="utf-8"))
        generated_payload = json.loads(hala_finance_market_data_governance_freeze_json())
        governance_payload = hala_finance_market_data_governance_freeze_asset().to_dict()

        self.assertEqual(asset_payload["asset_id"], "market_data_governance_freeze")
        self.assertEqual(
            asset_payload["asset_path"],
            "foundation_readiness/market_data_governance_freeze",
        )
        self.assertEqual(asset_payload["current_stage"], "foundation_frozen")
        self.assertEqual(asset_payload["promotion_target"], "first_usable_capability")
        self.assertEqual(asset_payload["public_mainline_capability_ids"][0], "unified_ingestion_and_permission_governance")
        self.assertEqual(asset_payload["internal_validation_capability_ids"][0], "missing_value_repair")
        self.assertIn("corporate_action_adjustment_benchmark_lane", asset_payload["promotion_ready_lane_ids"])
        self.assertIn(
            "market_data_access_strategy",
            asset_payload["public_mainline_capabilities"][0]["formal_objects"],
        )
        self.assertEqual(asset_payload["pending_promotion_lane_ids"], [])
        self.assertEqual(len(asset_payload["public_mainline_capabilities"]), 5)
        self.assertEqual(len(asset_payload["internal_validation_capabilities"]), 5)
        self.assertEqual(asset_payload, generated_payload)
        self.assertEqual(asset_payload, governance_payload)

    def test_asset_snapshot_registry_exposes_frozen_assets(self) -> None:
        snapshots = hala_finance_market_data_asset_snapshots()
        catalog = hala_finance_market_data_asset_snapshot_find("market data catalog")
        foundation = hala_finance_market_data_asset_snapshot_by_source_path(
            "rsrc/hala-finance/assets/market data foundation freeze.json"
        )
        directory = hala_finance_market_data_asset_snapshot_by_path(
            "market_data_directory"
        )
        access_strategy = hala_finance_market_data_asset_snapshot_find(
            "market data access strategy"
        )
        readiness = hala_finance_market_data_asset_snapshot_find(
            "market_data_foundation_readiness"
        )
        first_usable = hala_finance_market_data_asset_snapshot_find(
            "market_data_first_usable_readiness"
        )
        governance = hala_finance_market_data_asset_snapshot_by_path(
            "foundation_readiness/market_data_governance_freeze"
        )
        directory_refresh = hala_finance_market_data_asset_snapshot_find(
            "market data directory refresh bundle"
        )
        bundle = hala_finance_market_data_asset_snapshot_find(
            "Trading Calendar Schedule Feedback Bundle"
        )
        option_surface = hala_finance_market_data_asset_snapshot_find(
            "option research us equity surface"
        )
        fixed_income = hala_finance_market_data_asset_snapshot_by_path(
            "public_samples/fixed_income_cny_curve_pack"
        )
        permissioned_pipeline = hala_finance_market_data_asset_snapshot_by_source_path(
            "rsrc/hala-finance/assets/permissioned_tick_to_feature_pipeline_asset.json"
        )
        corporate_action = hala_finance_market_data_asset_snapshot_find(
            "corporate action adjustment benchmark"
        )
        volatility_surface = hala_finance_market_data_asset_snapshot_by_path(
            "internal samples/volatility surface interpolation benchmark"
        )
        curve_panel = hala_finance_market_data_asset_snapshot_by_path(
            "fixed income/yield curve panel warehouse"
        )
        curve_panel_trace = hala_finance_market_data_asset_snapshot_by_path(
            "fixed_income/yield_curve_panel_warehouse/yield_curve_panel_trace_bundle"
        )
        factor_library = hala_finance_market_data_asset_snapshot_find("factor library")
        factor_library_trace = hala_finance_market_data_asset_snapshot_find(
            "factor library trace bundle"
        )
        factor_exposure = hala_finance_market_data_asset_snapshot_by_path(
            "factor_research/exposure_reports/latest"
        )
        factor_exposure_trace = hala_finance_market_data_asset_snapshot_by_path(
            "factor_research/exposure_reports/latest/factor_exposure_report_trace_bundle"
        )
        monte_carlo = hala_finance_market_data_asset_snapshot_find(
            "monte carlo pricing benchmark"
        )
        greeks = hala_finance_market_data_asset_snapshot_by_source_path(
            "rsrc/hala-finance/assets/greeks_result_warehouse_asset.json"
        )

        self.assertEqual(len(snapshots), 25)
        self.assertEqual(
            tuple(snapshot.snapshot_id for snapshot in snapshots),
            (
                "market_data_catalog",
                "market_data_directory",
                "market_data_foundation_freeze",
                "dataset_access_grant",
                "market_data_access_strategy",
                "market_data_foundation_readiness",
                "market_data_first_usable_readiness",
                "market_data_governance_freeze",
                "market_data_directory_refresh_bundle",
                "trading_calendar_schedule_feedback_bundle",
                "yield_curve_panel_trace_bundle",
                "factor_library_trace_bundle",
                "factor_exposure_report_trace_bundle",
                "option_research_us_equity_surface",
                "fixed_income_cny_curve_pack",
                "permissioned_tick_to_feature_pipeline",
                "corporate_action_adjustment_benchmark",
                "volatility_surface_interpolation_benchmark",
                "yield_curve_panel_warehouse",
                "yield_curve_fitting_bridge_validation",
                "factor_library",
                "factor_exposure_report",
                "factor_library_exposure_bundle",
                "monte_carlo_pricing_benchmark",
                "greeks_result_warehouse",
            ),
        )
        self.assertIsNotNone(catalog)
        self.assertIsNotNone(foundation)
        self.assertIsNotNone(directory)
        self.assertIsNotNone(access_strategy)
        self.assertIsNotNone(readiness)
        self.assertIsNotNone(first_usable)
        self.assertIsNotNone(governance)
        self.assertIsNotNone(directory_refresh)
        self.assertIsNotNone(bundle)
        self.assertIsNotNone(option_surface)
        self.assertIsNotNone(fixed_income)
        self.assertIsNotNone(permissioned_pipeline)
        self.assertIsNotNone(corporate_action)
        self.assertIsNotNone(volatility_surface)
        self.assertIsNotNone(curve_panel)
        self.assertIsNotNone(curve_panel_trace)
        self.assertIsNotNone(factor_library)
        self.assertIsNotNone(factor_library_trace)
        self.assertIsNotNone(factor_exposure)
        self.assertIsNotNone(factor_exposure_trace)
        self.assertIsNotNone(monte_carlo)
        self.assertIsNotNone(greeks)
        if (
            catalog is None
            or foundation is None
            or directory is None
            or access_strategy is None
            or readiness is None
            or first_usable is None
            or governance is None
            or directory_refresh is None
            or bundle is None
            or option_surface is None
            or fixed_income is None
            or permissioned_pipeline is None
            or corporate_action is None
            or volatility_surface is None
            or curve_panel is None
            or curve_panel_trace is None
            or factor_library is None
            or factor_library_trace is None
            or factor_exposure is None
            or factor_exposure_trace is None
            or monte_carlo is None
            or greeks is None
        ):
            self.fail("expected frozen market-data assets to be discoverable via the snapshot registry")

        self.assertEqual(catalog.asset_path, "market_data_directory/catalog_asset")
        self.assertEqual(
            catalog.source_path,
            "rsrc/hala-finance/assets/market_data_catalog_asset.json",
        )
        self.assertEqual(catalog.json_payload, hala_finance_market_data_catalog_asset_json())
        self.assertIn('"asset_id": "market_data_catalog"', catalog.json_payload)

        self.assertEqual(foundation.snapshot_id, "market_data_foundation_freeze")
        self.assertIsNone(foundation.asset_path)
        self.assertEqual(
            foundation.source_path,
            "rsrc/hala-finance/assets/market_data_foundation_freeze.json",
        )
        self.assertEqual(foundation.json_payload, hala_finance_market_data_foundation_json())
        self.assertIn('"packet": "P1-FIN-MARKET-DATA-001"', foundation.json_payload)

        self.assertEqual(directory.snapshot_id, "market_data_directory")
        self.assertEqual(directory.asset_path, "market_data_directory")
        self.assertEqual(
            directory.source_path,
            "rsrc/hala-finance/assets/market_data_directory_archive_manifest_asset.json",
        )
        self.assertEqual(
            directory.json_payload,
            hala_finance_market_data_directory_archive_manifest_json(),
        )

        self.assertEqual(access_strategy.asset_path, "market_data_directory/access_strategy_registry")
        self.assertEqual(
            access_strategy.source_path,
            "rsrc/hala-finance/assets/market_data_access_strategy_registry_asset.json",
        )
        self.assertEqual(
            access_strategy.json_payload,
            hala_finance_market_data_access_strategy_registry_json(),
        )
        self.assertIn('"asset_id": "market_data_access_strategy"', access_strategy.json_payload)

        self.assertEqual(readiness.asset_path, "foundation_readiness/market_data_foundation_readiness")
        self.assertEqual(readiness.json_payload, hala_finance_market_data_freeze_readiness_report_json())
        self.assertIn('"status": "ready"', readiness.json_payload)

        self.assertEqual(
            first_usable.asset_path,
            "first_usable_readiness/market_data_first_usable_readiness",
        )
        self.assertEqual(
            first_usable.json_payload,
            hala_finance_market_data_first_usable_readiness_json(),
        )
        self.assertIn('"target_stage": "first_usable_capability"', first_usable.json_payload)

        self.assertEqual(
            governance.json_payload,
            hala_finance_market_data_governance_freeze_json(),
        )
        self.assertIn('"asset_id": "market_data_governance_freeze"', governance.json_payload)

        self.assertEqual(
            directory_refresh.asset_path,
            "market_data_directory/market_data_directory_refresh_bundle",
        )
        self.assertEqual(
            directory_refresh.json_payload,
            hala_finance_market_data_directory_refresh_bundle_json(),
        )
        self.assertIn(
            '"asset_id": "market_data_directory_refresh_bundle"',
            directory_refresh.json_payload,
        )

        self.assertEqual(
            bundle.json_payload,
            hala_finance_market_data_trading_calendar_schedule_feedback_bundle_json("2026-03-22"),
        )
        self.assertIn('"coverage_ratio": 1.0', bundle.json_payload)

        self.assertEqual(
            option_surface.asset_path,
            "public_samples/option_research_us_equity_surface",
        )
        self.assertIn('"asset_id": "option_research_us_equity_surface"', option_surface.json_payload)
        self.assertEqual(
            fixed_income.asset_path,
            "public_samples/fixed_income_cny_curve_pack",
        )
        self.assertIn('"asset_id": "fixed_income_cny_curve_pack"', fixed_income.json_payload)
        self.assertEqual(
            permissioned_pipeline.asset_path,
            "public_samples/permissioned_tick_to_feature_pipeline",
        )
        self.assertIn(
            '"asset_id": "permissioned_tick_to_feature_pipeline"',
            permissioned_pipeline.json_payload,
        )

        self.assertEqual(
            corporate_action.json_payload,
            hala_finance_market_data_corporate_action_adjustment_benchmark_json(),
        )
        self.assertIn('"asset_id": "corporate_action_adjustment_benchmark"', corporate_action.json_payload)

        self.assertEqual(
            volatility_surface.json_payload,
            hala_finance_market_data_volatility_surface_interpolation_benchmark_json(),
        )
        self.assertIn(
            '"asset_id": "volatility_surface_interpolation_benchmark"',
            volatility_surface.json_payload,
        )

        self.assertEqual(curve_panel.snapshot_id, "yield_curve_panel_warehouse")
        self.assertEqual(
            curve_panel.json_payload,
            hala_finance_market_data_yield_curve_panel_warehouse_json(),
        )
        self.assertEqual(
            curve_panel_trace.json_payload,
            hala_finance_market_data_yield_curve_panel_trace_bundle_json(),
        )
        self.assertIn(
            '"asset_id": "yield_curve_panel_trace_bundle"',
            curve_panel_trace.json_payload,
        )
        self.assertEqual(
            monte_carlo.asset_path,
            "internal_samples/monte_carlo_pricing_european_call",
        )
        self.assertEqual(
            monte_carlo.json_payload,
            hala_finance_market_data_monte_carlo_pricing_benchmark_json(),
        )
        self.assertIn('"asset_id": "monte_carlo_pricing_benchmark"', monte_carlo.json_payload)
        self.assertEqual(greeks.snapshot_id, "greeks_result_warehouse")
        self.assertEqual(
            greeks.json_payload,
            hala_finance_market_data_greeks_result_warehouse_json(),
        )
        self.assertIn('"asset_id": "greeks_result_warehouse"', greeks.json_payload)
        self.assertEqual(
            factor_library_trace.json_payload,
            hala_finance_market_data_factor_library_trace_bundle_json(),
        )
        self.assertIn(
            '"asset_id": "factor_library_trace_bundle"',
            factor_library_trace.json_payload,
        )
        self.assertEqual(
            factor_exposure_trace.json_payload,
            hala_finance_market_data_factor_exposure_report_trace_bundle_json(),
        )
        self.assertIn(
            '"asset_id": "factor_exposure_report_trace_bundle"',
            factor_exposure_trace.json_payload,
        )

        self.assertIsNone(hala_finance_market_data_asset_snapshot_find("unknown snapshot"))
        self.assertEqual(
            hala_finance_market_data_asset_snapshot_by_path("market_data_directory"),
            hala_finance_market_data_asset_snapshot_find("market_data_directory"),
        )
        self.assertIsNone(
            hala_finance_market_data_asset_snapshot_by_source_path("rsrc/hala-finance/assets/unknown.json")
        )

    def test_asset_snapshot_registry_covers_permission_curve_and_factor_assets(self) -> None:
        directory = hala_finance_market_data_asset_snapshot_find("market_data_directory")
        grants = hala_finance_market_data_asset_snapshot_find("dataset access grant")
        corporate_action = hala_finance_market_data_asset_snapshot_by_source_path(
            "rsrc/hala-finance/assets/corporate action adjustment benchmark asset.json"
        )
        volatility_surface = hala_finance_market_data_asset_snapshot_find(
            "volatility surface interpolation benchmark"
        )
        bridge = hala_finance_market_data_asset_snapshot_find(
            "yield curve fitting bridge validation"
        )
        factor_library = hala_finance_market_data_asset_snapshot_find("factor library")
        factor_exposure = hala_finance_market_data_asset_snapshot_by_path(
            "factor_research/exposure_reports/latest"
        )
        factor_bundle = hala_finance_market_data_asset_snapshot_by_path(
            "templates/factor_library_exposure_bundle"
        )

        self.assertIsNotNone(directory)
        self.assertIsNotNone(grants)
        self.assertIsNotNone(corporate_action)
        self.assertIsNotNone(volatility_surface)
        self.assertIsNotNone(bridge)
        self.assertIsNotNone(factor_library)
        self.assertIsNotNone(factor_exposure)
        self.assertIsNotNone(factor_bundle)
        if (
            directory is None
            or grants is None
            or corporate_action is None
            or volatility_surface is None
            or bridge is None
            or factor_library is None
            or factor_exposure is None
            or factor_bundle is None
        ):
            self.fail(
                "expected asset snapshot registry to cover directory, permission, benchmark, curve, and factor assets"
            )

        self.assertEqual(directory.asset_path, "market_data_directory")
        self.assertEqual(
            directory.json_payload,
            hala_finance_market_data_directory_archive_manifest_json(),
        )
        self.assertIn('"asset_id": "market_data_directory"', directory.json_payload)
        self.assertIn('"asset_path": "market_data_directory"', directory.json_payload)

        self.assertEqual(
            grants.json_payload,
            hala_finance_market_data_dataset_access_registry_json(),
        )
        self.assertIn(
            '"asset_path": "market_data_directory/dataset_access_grant_registry"',
            grants.json_payload,
        )

        self.assertEqual(
            corporate_action.json_payload,
            hala_finance_market_data_corporate_action_adjustment_benchmark_json(),
        )
        self.assertIn(
            '"asset_path": "internal_samples/corporate_action_adjustment_benchmark"',
            corporate_action.json_payload,
        )

        self.assertEqual(
            volatility_surface.json_payload,
            hala_finance_market_data_volatility_surface_interpolation_benchmark_json(),
        )
        self.assertIn(
            '"asset_path": "internal_samples/volatility_surface_interpolation_benchmark"',
            volatility_surface.json_payload,
        )

        self.assertEqual(
            bridge.json_payload,
            hala_finance_market_data_yield_curve_fitting_bridge_validation_json(),
        )
        self.assertIn('"asset_id": "yield_curve_fitting_bridge_validation"', bridge.json_payload)

        self.assertEqual(
            factor_library.json_payload,
            hala_finance_market_data_factor_library_asset_json(),
        )
        self.assertIn('"asset_id": "factor_library"', factor_library.json_payload)

        self.assertEqual(
            factor_exposure.json_payload,
            hala_finance_market_data_factor_exposure_report_json(),
        )
        self.assertIn(
            '"report_id": "factor_exposure.cn_a.large_cap.2026-03-20"',
            factor_exposure.json_payload,
        )

        self.assertEqual(
            factor_bundle.json_payload,
            hala_finance_market_data_factor_library_exposure_bundle_json(),
        )
        self.assertIn(
            '"asset_path": "templates/factor_library_exposure_bundle"',
            factor_bundle.json_payload,
        )

    def test_asset_document_and_sync_status_helpers_follow_snapshot_registry(self) -> None:
        first_usable_document = hala_finance_market_data_asset_document(
            "market data first usable readiness"
        )
        directory_refresh_document = hala_finance_market_data_asset_document(
            "market data directory refresh bundle"
        )
        factor_bundle_document = hala_finance_market_data_asset_document(
            "templates/factor library exposure bundle"
        )
        curve_trace_document = hala_finance_market_data_asset_document(
            "fixed_income/yield_curve_panel_warehouse/yield_curve_panel_trace_bundle"
        )
        factor_library_trace_document = hala_finance_market_data_asset_document(
            "factor library trace bundle"
        )
        factor_exposure_trace_document = hala_finance_market_data_asset_document(
            "factor_exposure_report_trace_bundle"
        )
        monte_carlo_document = hala_finance_market_data_asset_document(
            "internal_samples/monte_carlo_pricing_european_call"
        )
        first_usable_status = hala_finance_market_data_asset_sync_status(
            "first usable readiness/market_data first usable readiness"
        )
        directory_refresh_status = hala_finance_market_data_asset_sync_status(
            "market_data_directory/market_data_directory_refresh_bundle"
        )
        factor_bundle_status = hala_finance_market_data_asset_sync_status(
            "rsrc/hala-finance/assets/factor library exposure bundle asset.json"
        )
        curve_trace_status = hala_finance_market_data_asset_sync_status(
            "yield curve panel trace bundle"
        )
        factor_library_trace_status = hala_finance_market_data_asset_sync_status(
            "rsrc/hala-finance/assets/factor_library_trace_bundle_asset.json"
        )
        factor_exposure_trace_status = hala_finance_market_data_asset_sync_status(
            "factor_research/exposure_reports/latest/factor_exposure_report_trace_bundle"
        )
        factor_library_status = hala_finance_market_data_asset_sync_status(
            "factor_research/factor_library"
        )
        factor_exposure_status = hala_finance_market_data_asset_sync_status(
            "factor exposure report"
        )
        greeks_status = hala_finance_market_data_asset_sync_status(
            "pricing/monte_carlo/greeks_result_warehouse/cn_a_call_9m_atm"
        )
        factor_library_document = hala_finance_market_data_asset_document("factor library")
        factor_exposure_document = hala_finance_market_data_asset_document(
            "factor_research/exposure_reports/latest"
        )

        self.assertEqual(
            first_usable_document,
            hala_finance_market_data_first_usable_readiness_report().to_dict(),
        )
        self.assertEqual(
            directory_refresh_document,
            hala_finance_market_data_directory_refresh_bundle_snapshot(),
        )
        self.assertEqual(
            factor_bundle_document,
            hala_finance_market_data_factor_library_exposure_bundle_snapshot(),
        )
        self.assertEqual(
            curve_trace_document,
            hala_finance_market_data_yield_curve_panel_trace_bundle_snapshot(),
        )
        self.assertEqual(
            factor_library_trace_document,
            hala_finance_market_data_factor_library_trace_bundle_snapshot(),
        )
        self.assertEqual(
            factor_exposure_trace_document,
            hala_finance_market_data_factor_exposure_report_trace_bundle_snapshot(),
        )
        self.assertEqual(
            factor_library_document,
            hala_finance_market_data_factor_library_asset_snapshot(),
        )
        self.assertEqual(
            factor_exposure_document,
            hala_finance_market_data_factor_exposure_report_snapshot(),
        )
        self.assertEqual(
            monte_carlo_document,
            hala_finance_market_data_monte_carlo_pricing_benchmark_snapshot(),
        )
        self.assertEqual(
            json.loads(
                hala_finance_market_data_asset_document_read(
                    "market_data_first_usable_readiness"
                )
            ),
            first_usable_document,
        )
        self.assertEqual(
            json.loads(
                hala_finance_market_data_asset_document_read(
                    "market_data_directory_refresh_bundle"
                )
            ),
            directory_refresh_document,
        )
        self.assertEqual(
            json.loads(
                hala_finance_market_data_asset_document_read(
                    "rsrc/hala-finance/assets/factor_library_exposure_bundle_asset.json"
                )
            ),
            factor_bundle_document,
        )
        self.assertEqual(
            json.loads(
                hala_finance_market_data_asset_document_read(
                    "yield_curve_panel_trace_bundle"
                )
            ),
            curve_trace_document,
        )
        self.assertEqual(
            json.loads(
                hala_finance_market_data_asset_document_read(
                    "rsrc/hala-finance/assets/factor_library_trace_bundle_asset.json"
                )
            ),
            factor_library_trace_document,
        )
        self.assertEqual(
            json.loads(
                hala_finance_market_data_asset_document_read(
                    "factor_exposure_report_trace_bundle"
                )
            ),
            factor_exposure_trace_document,
        )
        self.assertEqual(
            json.loads(
                hala_finance_market_data_asset_document_read(
                    "rsrc/hala-finance/assets/factor_library_asset.json"
                )
            ),
            factor_library_document,
        )
        self.assertEqual(
            json.loads(
                hala_finance_market_data_asset_document_read(
                    "rsrc/hala-finance/assets/factor_exposure_report_asset.json"
                )
            ),
            factor_exposure_document,
        )
        self.assertEqual(
            json.loads(
                hala_finance_market_data_asset_document_read(
                    "monte carlo pricing benchmark"
                )
            ),
            monte_carlo_document,
        )

        self.assertIsNotNone(first_usable_status)
        self.assertIsNotNone(directory_refresh_status)
        self.assertIsNotNone(factor_bundle_status)
        self.assertIsNotNone(curve_trace_status)
        self.assertIsNotNone(factor_library_trace_status)
        self.assertIsNotNone(factor_exposure_trace_status)
        self.assertIsNotNone(factor_library_status)
        self.assertIsNotNone(factor_exposure_status)
        self.assertIsNotNone(greeks_status)
        if (
            first_usable_status is None
            or directory_refresh_status is None
            or factor_bundle_status is None
            or curve_trace_status is None
            or factor_library_trace_status is None
            or factor_exposure_trace_status is None
            or factor_library_status is None
            or factor_exposure_status is None
            or greeks_status is None
        ):
            self.fail("expected sync-status helpers to resolve known market-data assets")

        self.assertTrue(first_usable_status.exists)
        self.assertTrue(first_usable_status.in_sync)
        self.assertEqual(first_usable_status.drift_fields, ())
        self.assertEqual(
            first_usable_status.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_ASSET_SYNC_READY",
        )
        self.assertTrue(directory_refresh_status.exists)
        self.assertTrue(directory_refresh_status.in_sync)
        self.assertEqual(directory_refresh_status.drift_fields, ())
        self.assertEqual(
            directory_refresh_status.source_path,
            "rsrc/hala-finance/assets/market_data_directory_refresh_bundle_asset.json",
        )
        self.assertTrue(factor_bundle_status.exists)
        self.assertTrue(factor_bundle_status.in_sync)
        self.assertEqual(factor_bundle_status.drift_fields, ())
        self.assertEqual(
            factor_bundle_status.source_path,
            "rsrc/hala-finance/assets/factor_library_exposure_bundle_asset.json",
        )
        self.assertTrue(curve_trace_status.exists)
        self.assertTrue(curve_trace_status.in_sync)
        self.assertEqual(curve_trace_status.drift_fields, ())
        self.assertEqual(
            curve_trace_status.source_path,
            "rsrc/hala-finance/assets/yield_curve_panel_trace_bundle_asset.json",
        )
        self.assertTrue(factor_library_trace_status.exists)
        self.assertTrue(factor_library_trace_status.in_sync)
        self.assertEqual(factor_library_trace_status.drift_fields, ())
        self.assertEqual(
            factor_library_trace_status.source_path,
            "rsrc/hala-finance/assets/factor_library_trace_bundle_asset.json",
        )
        self.assertTrue(factor_exposure_trace_status.exists)
        self.assertTrue(factor_exposure_trace_status.in_sync)
        self.assertEqual(factor_exposure_trace_status.drift_fields, ())
        self.assertEqual(
            factor_exposure_trace_status.source_path,
            "rsrc/hala-finance/assets/factor_exposure_report_trace_bundle_asset.json",
        )
        self.assertTrue(factor_library_status.exists)
        self.assertTrue(factor_library_status.in_sync)
        self.assertEqual(factor_library_status.drift_fields, ())
        self.assertEqual(
            factor_library_status.source_path,
            "rsrc/hala-finance/assets/factor_library_asset.json",
        )
        self.assertTrue(factor_exposure_status.exists)
        self.assertTrue(factor_exposure_status.in_sync)
        self.assertEqual(factor_exposure_status.drift_fields, ())
        self.assertEqual(
            factor_exposure_status.source_path,
            "rsrc/hala-finance/assets/factor_exposure_report_asset.json",
        )
        self.assertTrue(greeks_status.exists)
        self.assertTrue(greeks_status.in_sync)
        self.assertEqual(greeks_status.drift_fields, ())
        self.assertEqual(
            greeks_status.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_ASSET_SYNC_READY",
        )
        self.assertEqual(
            greeks_status.source_path,
            "rsrc/hala-finance/assets/greeks_result_warehouse_asset.json",
        )

        self.assertIsNone(hala_finance_market_data_asset_document("missing asset"))
        self.assertIsNone(hala_finance_market_data_asset_sync_status("missing asset"))
        with self.assertRaisesRegex(KeyError, "unknown market-data asset document"):
            hala_finance_market_data_asset_document_read("missing asset")

    def test_catalog_entries_can_be_filtered_by_data_kind(self) -> None:
        yield_curve_entries = hala_finance_market_data_catalog_entries_for_data_kind(
            "yield_curve_panel"
        )
        factor_entries = hala_finance_market_data_catalog_entries_for_data_kind(
            " CUSTOM_FACTOR "
        )
        missing_entries = hala_finance_market_data_catalog_entries_for_data_kind(
            "nonexistent_kind"
        )

        self.assertEqual(
            tuple(entry.entry_id for entry in yield_curve_entries),
            ("cny_irs_yield_curve_panel",),
        )
        self.assertEqual(
            tuple(entry.entry_id for entry in factor_entries),
            ("cn_equity_style_factor_pack",),
        )
        self.assertEqual(missing_entries, ())

    def test_catalog_entries_can_be_filtered_by_permission_and_workflow(self) -> None:
        public_entries = hala_finance_market_data_catalog_entries_for_permission(
            " RESEARCH_PUBLIC "
        )
        pricing_entries = hala_finance_market_data_catalog_entries_for_workflow(
            " Pricing_And_Calibration_Experiments "
        )

        self.assertEqual(
            tuple(entry.entry_id for entry in public_entries),
            (
                "historical_equity_1d_bars_cn_a",
                "macro_indicator_monthly_cn_cpi",
            ),
        )
        self.assertEqual(
            tuple(entry.entry_id for entry in pricing_entries),
            (
                "futures_tick_trades_cffex_if",
                "options_l2_order_book_sse50etf",
                "cny_irs_yield_curve_panel",
                "cn_equity_style_factor_pack",
            ),
        )

    def test_catalog_entry_find_and_compare_accept_humanized_identifier_variants(self) -> None:
        entry = hala_finance_market_data_catalog_entry_find("CNY IRS Yield Curve Panel")
        comparison = hala_finance_market_data_catalog_compare(
            "historical equity 1d bars cn a",
            "macro-indicator-monthly-cn-cpi",
        )

        self.assertIsNotNone(entry)
        if entry is None:
            self.fail("expected normalized catalog entry lookup to resolve a formal market data asset")
        self.assertEqual(entry.entry_id, "cny_irs_yield_curve_panel")
        self.assertEqual(
            entry.asset_path,
            "fixed_income/yield_curve_panel_warehouse/cny_irs_yield_curve_panel",
        )
        self.assertIsNotNone(comparison)
        if comparison is None:
            self.fail("expected normalized catalog comparison to resolve both formal market data assets")
        self.assertEqual(comparison.left_entry_id, "historical_equity_1d_bars_cn_a")
        self.assertEqual(comparison.right_entry_id, "macro_indicator_monthly_cn_cpi")
        self.assertEqual(comparison.shared_formats, ("csv", "tsv"))
        self.assertEqual(
            comparison.permission_scope_pair,
            ("research_public", "research_public"),
        )

    def test_public_queries_accept_humanized_identifier_variants(self) -> None:
        factor_entries = hala_finance_market_data_catalog_entries_for_data_kind(
            "Custom Factor"
        )
        restricted_entries = hala_finance_market_data_catalog_entries_for_permission(
            "research restricted"
        )
        snapshot_entries = hala_finance_market_data_catalog_entries_for_format(
            "vendor-snapshot"
        )
        pricing_entries = hala_finance_market_data_catalog_entries_for_workflow(
            "Pricing And Calibration Experiments"
        )
        schedule = hala_finance_market_data_trading_calendar_schedule(
            "Pricing-And-Calibration-Experiments",
            "2026-03-22",
        )

        self.assertEqual(
            tuple(entry.entry_id for entry in factor_entries),
            ("cn_equity_style_factor_pack",),
        )
        self.assertEqual(
            tuple(entry.entry_id for entry in restricted_entries),
            (
                "futures_tick_trades_cffex_if",
                "cn_equity_style_factor_pack",
            ),
        )
        self.assertEqual(
            tuple(entry.entry_id for entry in snapshot_entries),
            (
                "futures_tick_trades_cffex_if",
                "options_l2_order_book_sse50etf",
            ),
        )
        self.assertEqual(
            tuple(entry.entry_id for entry in pricing_entries),
            (
                "futures_tick_trades_cffex_if",
                "options_l2_order_book_sse50etf",
                "cny_irs_yield_curve_panel",
                "cn_equity_style_factor_pack",
            ),
        )
        self.assertEqual(
            schedule.workflow_id,
            "pricing_and_calibration_experiments",
        )
        self.assertEqual(
            schedule.effective_session_date,
            "2026-03-23",
        )
        self.assertEqual(
            schedule.required_objects,
            (
                "market_data_catalog",
                "trading_calendar_service",
                "yield_curve_panel_warehouse",
                "factor_exposure_report",
            ),
        )
        self.assertIn(
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_SCHEDULE_READY",
            tuple(record.code for record in schedule.diagnostics),
        )

    def test_trading_calendar_schedule_accepts_normalized_workflow_variants(self) -> None:
        canonical_schedule = hala_finance_market_data_trading_calendar_schedule(
            "pricing_and_calibration_experiments",
            "2026-03-22",
        )
        variant_schedule = hala_finance_market_data_trading_calendar_schedule(
            " Pricing_And_Calibration_Experiments ",
            "2026-03-22",
        )

        self.assertEqual(variant_schedule.workflow_id, canonical_schedule.workflow_id)
        self.assertEqual(
            variant_schedule.effective_session_date,
            canonical_schedule.effective_session_date,
        )
        self.assertEqual(
            variant_schedule.workspace_target,
            canonical_schedule.workspace_target,
        )
        self.assertEqual(
            variant_schedule.required_objects,
            canonical_schedule.required_objects,
        )
        self.assertIn(
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_SCHEDULE_READY",
            tuple(record.code for record in variant_schedule.diagnostics),
        )

    def test_workflow_entry_ids_freeze_explicit_catalog_coverage(self) -> None:
        pricing_entry_ids = hala_finance_market_data_workflow_entry_ids(
            "Pricing And Calibration Experiments"
        )
        sequence_entry_ids = hala_finance_market_data_workflow_entry_ids(
            "sequence_cleaning_and_feature_construction"
        )

        self.assertEqual(
            pricing_entry_ids,
            (
                "futures_tick_trades_cffex_if",
                "options_l2_order_book_sse50etf",
                "cny_irs_yield_curve_panel",
                "cn_equity_style_factor_pack",
            ),
        )
        self.assertEqual(
            sequence_entry_ids,
            (
                "historical_equity_1d_bars_cn_a",
                "macro_indicator_monthly_cn_cpi",
                "futures_tick_trades_cffex_if",
                "cn_equity_style_factor_pack",
            ),
        )

    def test_workflow_session_asset_bundle_resolves_pricing_lane_assets(self) -> None:
        bundle = hala_finance_market_data_workflow_session_asset_bundle(
            "Pricing And Calibration Experiments",
            "Financial Engineering Algorithm Engineer",
            "2026-03-22",
        )
        strategy_contract = hala_finance_market_data_access_strategy_contract_for_workflow_role(
            "Pricing And Calibration Experiments",
            "Financial Engineering Algorithm Engineer",
        )
        bundle_payload = json.loads(
            hala_finance_market_data_workflow_session_asset_bundle_json(
                "Pricing And Calibration Experiments",
                "Financial Engineering Algorithm Engineer",
                "2026-03-22",
            )
        )

        self.assertIsNotNone(strategy_contract)
        if strategy_contract is None:
            self.fail("expected pricing workflow access strategy contract to resolve")
        self.assertEqual(bundle.workflow_id, "pricing_and_calibration_experiments")
        self.assertEqual(
            bundle.role_id,
            "financial_engineering_algorithm_engineer",
        )
        self.assertEqual(bundle.effective_session_date, "2026-03-23")
        self.assertEqual(
            bundle.asset_path,
            "market_data_directory/workflow_session_asset_bundle/pricing_and_calibration_experiments/financial_engineering_algorithm_engineer/2026-03-23",
        )
        self.assertEqual(
            tuple(entry.entry_id for entry in bundle.catalog_entries),
            (
                "futures_tick_trades_cffex_if",
                "options_l2_order_book_sse50etf",
                "cny_irs_yield_curve_panel",
                "cn_equity_style_factor_pack",
            ),
        )
        self.assertEqual(
            bundle.authorized_entry_ids,
            (
                "options_l2_order_book_sse50etf",
                "cny_irs_yield_curve_panel",
            ),
        )
        self.assertEqual(
            strategy_contract.requested_entry_ids,
            bundle.authorized_entry_ids,
        )
        self.assertEqual(
            strategy_contract.served_assets,
            bundle.served_assets,
        )
        self.assertEqual(bundle.denied_entry_ids, ())
        self.assertIsNone(bundle.factor_library)
        self.assertIsNotNone(bundle.yield_curve_version)
        self.assertIsNotNone(bundle.factor_exposure_report)
        if bundle.yield_curve_version is None or bundle.factor_exposure_report is None:
            self.fail("expected workflow session asset bundle to resolve curve and factor assets")
        self.assertEqual(bundle.yield_curve_version.version_id, "curve.cny_irs.20260320.v3")
        self.assertEqual(
            bundle.factor_exposure_report.report_id,
            "factor_exposure.cn_a.large_cap.2026-03-20",
        )
        self.assertEqual(bundle_payload["workflow_id"], bundle.workflow_id)
        self.assertEqual(bundle_payload["asset_path"], bundle.asset_path)
        self.assertEqual(
            tuple(bundle_payload["authorized_entry_ids"]),
            bundle.authorized_entry_ids,
        )
        self.assertIn(
            "HALA_FINANCE_MARKET_DATA_CALENDAR_ROLLED_FORWARD",
            tuple(record.code for record in bundle.diagnostics),
        )
        self.assertIn(
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_ASSET_BUNDLE_READY",
            tuple(record.code for record in bundle.diagnostics),
        )

    def test_workflow_session_asset_bundle_resolves_sequence_lane_factor_library(self) -> None:
        bundle = hala_finance_market_data_workflow_session_asset_bundle(
            "sequence_cleaning_and_feature_construction",
            "quant_researcher",
            "2026-03-22",
        )
        strategy_contract = hala_finance_market_data_access_strategy_contract_for_workflow_role(
            "sequence_cleaning_and_feature_construction",
            "quant_researcher",
        )
        bundle_payload = json.loads(
            hala_finance_market_data_workflow_session_asset_bundle_json(
                "sequence_cleaning_and_feature_construction",
                "quant_researcher",
                "2026-03-22",
            )
        )

        self.assertIsNotNone(strategy_contract)
        if strategy_contract is None:
            self.fail("expected sequence workflow access strategy contract to resolve")
        self.assertEqual(bundle.workflow_id, "sequence_cleaning_and_feature_construction")
        self.assertEqual(bundle.role_id, "quant_researcher")
        self.assertEqual(bundle.effective_session_date, "2026-03-23")
        self.assertEqual(
            bundle.asset_path,
            "market_data_directory/workflow_session_asset_bundle/sequence_cleaning_and_feature_construction/quant_researcher/2026-03-23",
        )
        self.assertEqual(
            bundle.served_assets,
            (
                "market_data_catalog",
                "trading_calendar_service",
                "factor_library",
                "factor_exposure_report",
            ),
        )
        self.assertEqual(
            bundle.authorized_entry_ids,
            (
                "futures_tick_trades_cffex_if",
                "cn_equity_style_factor_pack",
            ),
        )
        self.assertEqual(
            strategy_contract.requested_entry_ids,
            bundle.authorized_entry_ids,
        )
        self.assertEqual(
            strategy_contract.served_assets,
            bundle.served_assets,
        )
        self.assertEqual(bundle.denied_entry_ids, ())
        self.assertIsNotNone(bundle.factor_library)
        self.assertIsNotNone(bundle.factor_exposure_report)
        self.assertIsNotNone(bundle.factor_library_exposure_bundle)
        if (
            bundle.factor_library is None
            or bundle.factor_exposure_report is None
            or bundle.factor_library_exposure_bundle is None
        ):
            self.fail(
                "expected sequence-cleaning bundle to resolve factor library, factor report, and factor bundle"
            )
        self.assertEqual(bundle.factor_library.asset_id, "factor_library")
        self.assertEqual(bundle.factor_library.factor_set_id, "cn_equity_style_factor_pack")
        self.assertEqual(
            bundle.factor_exposure_report.report_id,
            "factor_exposure.cn_a.large_cap.2026-03-20",
        )
        self.assertEqual(
            bundle.factor_library_exposure_bundle.factor_library.to_dict(),
            bundle.factor_library.to_dict(),
        )
        self.assertEqual(
            bundle.factor_library_exposure_bundle.factor_exposure_report.to_dict(),
            bundle.factor_exposure_report.to_dict(),
        )
        self.assertEqual(bundle_payload["workflow_id"], bundle.workflow_id)
        self.assertEqual(bundle_payload["asset_path"], bundle.asset_path)
        self.assertEqual(
            bundle_payload["factor_library"]["asset_path"],
            "factor_research/factor_library",
        )
        self.assertEqual(
            bundle_payload["factor_exposure_report"]["report_id"],
            "factor_exposure.cn_a.large_cap.2026-03-20",
        )
        self.assertEqual(
            bundle_payload["factor_library_exposure_bundle"]["asset_id"],
            "factor_library_exposure_bundle",
        )
        self.assertIn(
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_FACTOR_LIBRARY_RESOLVED",
            tuple(record.code for record in bundle.diagnostics),
        )
        self.assertIn(
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_FACTOR_REPORT_RESOLVED",
            tuple(record.code for record in bundle.diagnostics),
        )
        self.assertIn(
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_FACTOR_BUNDLE_RESOLVED",
            tuple(record.code for record in bundle.diagnostics),
        )

    def test_trading_calendar_service_coverage_matches_public_workflows(self) -> None:
        coverage = hala_finance_market_data_trading_calendar_service_coverage()

        self.assertEqual(coverage.coverage_ratio, 1.0)
        self.assertEqual(coverage.uncovered_workflows, ())
        self.assertEqual(
            coverage.evidence_bindings,
            (
                "binding_market_data_access_and_permission_management",
                "binding_sequence_cleaning_and_feature_construction",
                "binding_pricing_and_calibration_experiments",
            ),
        )

    def test_foundation_packet_diagnostics_support_list_and_lookup_access(self) -> None:
        packet = hala_finance_market_data_foundation_packet()
        diagnostics = hala_finance_market_data_foundation_packet_diagnostics()
        governance = hala_finance_market_data_foundation_packet_diagnostic_find(
            "HALA_FINANCE_MARKET_DATA_GOVERNANCE_FROZEN"
        )
        missing = hala_finance_market_data_foundation_packet_diagnostic_find(
            "HALA_FINANCE_MARKET_DATA_UNKNOWN"
        )

        self.assertEqual(diagnostics, packet.diagnostics)
        self.assertEqual(
            tuple(record.code for record in diagnostics),
            (
                "HALA_FINANCE_MARKET_DATA_FOUNDATION_FROZEN",
                "HALA_FINANCE_MARKET_DATA_GOVERNANCE_FROZEN",
                "HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_WORKFLOW_SERVICE_COVERAGE_READY",
                "HALA_FINANCE_MARKET_DATA_DELIVERY_COVERAGE_FROZEN",
                "HALA_FINANCE_MARKET_DATA_PROMOTION_READY",
            ),
        )
        self.assertIsNotNone(governance)
        if governance is None:
            self.fail("expected governance packet diagnostic to be discoverable by code")
        self.assertEqual(governance.code, "HALA_FINANCE_MARKET_DATA_GOVERNANCE_FROZEN")
        self.assertEqual(governance.context["formal_asset_return_paths"], 5)
        self.assertEqual(packet.market_data_access_strategy_registry.asset_id, "market_data_access_strategy")
        self.assertEqual(packet.market_data_access_strategy_registry.workflow_coverage_ratio, 1.0)
        self.assertIn(
            "market_data_access_strategy",
            tuple(formal_object.object_id for formal_object in packet.formal_objects),
        )
        self.assertIsNone(missing)

    def test_trading_calendar_schedule_feedback_bundle_matches_public_workflow_contracts(self) -> None:
        bundle = hala_finance_market_data_trading_calendar_schedule_feedback_bundle("2026-03-22")
        expected_workflows = (
            "market_data_access_and_permission_management",
            "sequence_cleaning_and_feature_construction",
            "pricing_and_calibration_experiments",
        )
        expected_workspace_targets = {
            "market_data_access_and_permission_management": "task_scheduler",
            "sequence_cleaning_and_feature_construction": "desktop_shell.workspace",
            "pricing_and_calibration_experiments": "project_space",
        }

        self.assertEqual(bundle.asset_id, "trading_calendar_schedule_feedback_bundle")
        self.assertEqual(
            bundle.asset_path,
            "market_data_directory/trading_calendar_service/trading_calendar_schedule_feedback_bundle",
        )
        self.assertEqual(bundle.schema_version, HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION)
        self.assertEqual(bundle.version_tag, HALA_FINANCE_MARKET_DATA_VERSION_TAG)
        self.assertEqual(bundle.public_workflows, expected_workflows)
        self.assertEqual(bundle.covered_workflows, expected_workflows)
        self.assertEqual(len(bundle.schedules), 3)
        self.assertEqual(
            tuple(schedule.workflow_id for schedule in bundle.schedules),
            expected_workflows,
        )
        self.assertEqual(bundle.uncovered_workflows, ())
        self.assertEqual(bundle.coverage_ratio, 1.0)
        self.assertEqual(
            bundle.evidence_bindings,
            (
                "binding_market_data_access_and_permission_management",
                "binding_sequence_cleaning_and_feature_construction",
                "binding_pricing_and_calibration_experiments",
            ),
        )

        for schedule in bundle.schedules:
            contract = hala_finance_market_data_workflow_contract_find(schedule.workflow_id)
            self.assertIsNotNone(contract)
            if contract is None:
                continue
            self.assertEqual(schedule.workflow_id, contract.workflow_id)
            self.assertEqual(
                schedule.workspace_target,
                expected_workspace_targets[schedule.workflow_id],
            )
            self.assertEqual(schedule.required_objects, contract.required_objects)
            self.assertIn(
                "HALA_FINANCE_MARKET_DATA_WORKFLOW_SCHEDULE_READY",
                tuple(record.code for record in schedule.diagnostics),
            )

    def test_trading_calendar_schedule_feedback_bundle_asset_matches_generated_snapshot(self) -> None:
        asset_path = (
            Path(__file__).resolve().parents[3]
            / "rsrc"
            / "hala-finance"
            / "assets"
            / "trading_calendar_schedule_feedback_bundle.json"
        )
        asset_payload = json.loads(asset_path.read_text(encoding="utf-8"))
        generated_payload = json.loads(
            hala_finance_market_data_trading_calendar_schedule_feedback_bundle_json("2026-03-22")
        )

        self.assertEqual(
            asset_payload["asset_path"],
            "market_data_directory/trading_calendar_service/trading_calendar_schedule_feedback_bundle",
        )
        self.assertEqual(
            tuple(asset_payload["public_workflows"]),
            (
                "market_data_access_and_permission_management",
                "sequence_cleaning_and_feature_construction",
                "pricing_and_calibration_experiments",
            ),
        )
        self.assertEqual(asset_payload, generated_payload)

    def test_workflow_session_bundle_archive_asset_matches_generated_snapshot(self) -> None:
        asset_path = (
            Path(__file__).resolve().parents[3]
            / "rsrc"
            / "hala-finance"
            / "assets"
            / "workflow_session_bundle_archive_asset.json"
        )
        asset_payload = json.loads(asset_path.read_text(encoding="utf-8"))
        generated_payload = json.loads(
            hala_finance_market_data_workflow_session_bundle_archive_json("2026-03-22")
        )
        archive = hala_finance_market_data_workflow_session_bundle_archive("2026-03-22")
        pricing_bundle = hala_finance_market_data_workflow_session_bundle_archive_find(
            "pricing_and_calibration_experiments",
            "financial_engineering_algorithm_engineer",
            "2026-03-22",
        )

        self.assertEqual(asset_payload["asset_id"], "workflow_session_bundle_archive")
        self.assertEqual(
            asset_payload["asset_path"],
            "market_data_directory/workflow_session_asset_bundle/archive",
        )
        self.assertEqual(
            tuple(asset_payload["public_workflows"]),
            (
                "market_data_access_and_permission_management",
                "sequence_cleaning_and_feature_construction",
                "pricing_and_calibration_experiments",
            ),
        )
        self.assertEqual(tuple(asset_payload["covered_workflows"]), tuple(asset_payload["public_workflows"]))
        self.assertEqual(asset_payload["uncovered_workflows"], [])
        self.assertEqual(asset_payload["coverage_ratio"], 1.0)
        self.assertEqual(asset_payload["bundle_count"], 3)
        self.assertEqual(
            tuple(asset_payload["workflow_ids"]),
            (
                "market_data_access_and_permission_management",
                "sequence_cleaning_and_feature_construction",
                "pricing_and_calibration_experiments",
            ),
        )
        self.assertEqual(
            tuple(asset_payload["role_ids"]),
            (
                "quant_researcher",
                "financial_engineering_algorithm_engineer",
            ),
        )
        self.assertEqual(tuple(asset_payload["effective_session_dates"]), ("2026-03-23",))
        self.assertEqual(
            tuple(asset_payload["workspace_targets"]),
            ("task_scheduler", "desktop_shell.workspace", "project_space"),
        )
        self.assertEqual(asset_payload["authorized_entry_count"], 6)
        self.assertEqual(asset_payload["denied_entry_count"], 0)
        self.assertEqual(len(asset_payload["bundles"]), 3)
        self.assertEqual(
            asset_payload["diagnostics"][0]["code"],
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_ARCHIVE_READY",
        )
        self.assertEqual(asset_payload, generated_payload)
        self.assertEqual(asset_payload, archive.to_dict())
        self.assertIsNotNone(pricing_bundle)
        if pricing_bundle is None:
            self.fail("expected workflow session archive to resolve the pricing workflow bundle")
        self.assertEqual(
            pricing_bundle.bundle_id,
            "workflow_session_asset_bundle.pricing_and_calibration_experiments.financial_engineering_algorithm_engineer.2026-03-23",
        )
        self.assertEqual(pricing_bundle.denied_entry_ids, ())

    def test_formal_return_bundle_assets_match_generated_snapshots(self) -> None:
        base_path = Path(__file__).resolve().parents[3] / "rsrc" / "hala-finance" / "assets"
        cases = (
            (
                "market_data_directory_refresh_bundle_asset.json",
                hala_finance_market_data_directory_refresh_bundle_json(),
                hala_finance_market_data_directory_refresh_bundle_snapshot(),
                "market_data_directory_refresh_bundle",
                "market_data_directory/market_data_directory_refresh_bundle",
            ),
            (
                "yield_curve_panel_trace_bundle_asset.json",
                hala_finance_market_data_yield_curve_panel_trace_bundle_json(),
                hala_finance_market_data_yield_curve_panel_trace_bundle_snapshot(),
                "yield_curve_panel_trace_bundle",
                "fixed_income/yield_curve_panel_warehouse/yield_curve_panel_trace_bundle",
            ),
            (
                "factor_library_trace_bundle_asset.json",
                hala_finance_market_data_factor_library_trace_bundle_json(),
                hala_finance_market_data_factor_library_trace_bundle_snapshot(),
                "factor_library_trace_bundle",
                "factor_research/factor_library/factor_library_trace_bundle",
            ),
            (
                "factor_exposure_report_trace_bundle_asset.json",
                hala_finance_market_data_factor_exposure_report_trace_bundle_json(),
                hala_finance_market_data_factor_exposure_report_trace_bundle_snapshot(),
                "factor_exposure_report_trace_bundle",
                "factor_research/exposure_reports/latest/factor_exposure_report_trace_bundle",
            ),
        )

        for filename, generated_json, snapshot_payload, asset_id, asset_path in cases:
            with self.subTest(filename=filename):
                asset_payload = json.loads((base_path / filename).read_text(encoding="utf-8"))
                generated_payload = json.loads(generated_json)

                self.assertEqual(asset_payload["asset_id"], asset_id)
                self.assertEqual(asset_payload["asset_path"], asset_path)
                self.assertEqual(asset_payload["schema_version"], HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION)
                self.assertEqual(asset_payload["version_tag"], HALA_FINANCE_MARKET_DATA_VERSION_TAG)
                self.assertEqual(asset_payload, generated_payload)
                self.assertEqual(asset_payload, snapshot_payload)

    def test_yield_curve_panel_warehouse_asset_matches_generated_snapshot(self) -> None:
        asset_path = (
            Path(__file__).resolve().parents[3]
            / "rsrc"
            / "hala-finance"
            / "assets"
            / "yield_curve_panel_warehouse_asset.json"
        )
        asset_payload = json.loads(asset_path.read_text(encoding="utf-8"))
        generated_payload = json.loads(hala_finance_market_data_yield_curve_panel_warehouse_json())
        snapshot_payload = hala_finance_market_data_yield_curve_panel_warehouse_snapshot()

        self.assertEqual(asset_payload["asset_id"], "yield_curve_panel_warehouse")
        self.assertEqual(
            asset_payload["asset_path"],
            "fixed_income/yield_curve_panel_warehouse",
        )
        self.assertEqual(asset_payload["schema_version"], HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION)
        self.assertEqual(asset_payload["version_tag"], HALA_FINANCE_MARKET_DATA_VERSION_TAG)
        self.assertEqual(
            asset_payload["warehouse"]["metadata_asset"],
            "fixed_income/yield_curve_panel_warehouse/metadata",
        )
        self.assertEqual(
            tuple(version["version_id"] for version in asset_payload["warehouse"]["versions"]),
            (
                "curve.cny_irs.20260318.v1",
                "curve.cny_irs.20260319.v2",
                "curve.cny_irs.20260320.v3",
            ),
        )
        self.assertEqual(
            asset_payload["diagnostics_summary"]["latest_version_id"],
            "curve.cny_irs.20260320.v3",
        )
        self.assertEqual(asset_payload["diagnostic_status_counts"], {"pass_with_warnings": 1, "pass": 2})
        self.assertEqual(snapshot_payload, generated_payload)
        self.assertEqual(asset_payload, generated_payload)

    def test_yield_curve_panel_warehouse_versions_are_queryable_for_reuse(self) -> None:
        passing_versions = hala_finance_market_data_yield_curve_panel_versions_for_diagnostic_status("pass")
        warning_versions = hala_finance_market_data_yield_curve_panel_versions_for_diagnostic_status(
            "Pass With Warnings"
        )
        dense_versions = hala_finance_market_data_yield_curve_panel_versions_for_storage_layout(
            "parquet arrow dense panel"
        )

        self.assertEqual(
            tuple(version.version_id for version in passing_versions),
            ("curve.cny_irs.20260319.v2", "curve.cny_irs.20260320.v3"),
        )
        self.assertEqual(
            tuple(version.version_id for version in warning_versions),
            ("curve.cny_irs.20260318.v1",),
        )
        self.assertEqual(len(dense_versions), 3)
        self.assertTrue(hala_finance_market_data_yield_curve_panel_warehouse_archives_format("parquet"))
        self.assertTrue(hala_finance_market_data_yield_curve_panel_warehouse_archives_format("Arrow"))
        self.assertTrue(hala_finance_market_data_yield_curve_panel_warehouse_archives_format("hdf5"))
        self.assertFalse(hala_finance_market_data_yield_curve_panel_warehouse_archives_format("vendor_snapshot"))

    def test_corporate_action_adjustment_benchmark_asset_matches_generated_snapshot(self) -> None:
        asset_path = (
            Path(__file__).resolve().parents[3]
            / "rsrc"
            / "hala-finance"
            / "assets"
            / "corporate_action_adjustment_benchmark_asset.json"
        )
        asset_payload = json.loads(asset_path.read_text(encoding="utf-8"))
        generated_payload = json.loads(
            hala_finance_market_data_corporate_action_adjustment_benchmark_json()
        )
        snapshot_payload = hala_finance_market_data_corporate_action_adjustment_benchmark_snapshot()

        self.assertEqual(asset_payload["asset_id"], "corporate_action_adjustment_benchmark")
        self.assertEqual(
            asset_payload["asset_path"],
            "internal_samples/corporate_action_adjustment_benchmark",
        )
        self.assertEqual(asset_payload["schema_version"], HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION)
        self.assertEqual(asset_payload["version_tag"], HALA_FINANCE_MARKET_DATA_VERSION_TAG)
        self.assertEqual(
            asset_payload["diagnostics_asset"],
            "internal_samples/corporate_action_adjustment_benchmark/diagnostics",
        )
        self.assertEqual(len(asset_payload["events"]), 2)
        self.assertEqual(len(asset_payload["raw_rows"]), 6)
        self.assertEqual(len(asset_payload["adjusted_reference_rows"]), 6)
        self.assertEqual(len(asset_payload["adjusted_rows"]), 6)
        self.assertEqual(
            asset_payload["summary"]["diagnostic_code"],
            "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_BENCHMARK_READY",
        )
        self.assertEqual(snapshot_payload, generated_payload)
        self.assertEqual(asset_payload, generated_payload)

    def test_volatility_surface_interpolation_benchmark_asset_matches_generated_snapshot(self) -> None:
        asset_path = (
            Path(__file__).resolve().parents[3]
            / "rsrc"
            / "hala-finance"
            / "assets"
            / "volatility_surface_interpolation_benchmark_asset.json"
        )
        asset_payload = json.loads(asset_path.read_text(encoding="utf-8"))
        generated_payload = json.loads(
            hala_finance_market_data_volatility_surface_interpolation_benchmark_json()
        )
        snapshot_payload = hala_finance_market_data_volatility_surface_interpolation_benchmark_snapshot()

        self.assertEqual(asset_payload["asset_id"], "volatility_surface_interpolation_benchmark")
        self.assertEqual(
            asset_payload["asset_path"],
            "internal_samples/volatility_surface_interpolation_benchmark",
        )
        self.assertEqual(asset_payload["schema_version"], HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION)
        self.assertEqual(asset_payload["version_tag"], HALA_FINANCE_MARKET_DATA_VERSION_TAG)
        self.assertEqual(
            asset_payload["diagnostics_asset"],
            "internal_samples/volatility_surface_interpolation_benchmark/diagnostics",
        )
        self.assertEqual(len(asset_payload["nodes"]), 9)
        self.assertEqual(len(asset_payload["queries"]), 5)
        self.assertEqual(len(asset_payload["interpolated_reference_rows"]), 5)
        self.assertEqual(len(asset_payload["interpolated_rows"]), 5)
        self.assertEqual(
            asset_payload["summary"]["diagnostic_code"],
            "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_BENCHMARK_READY",
        )
        self.assertEqual(snapshot_payload, generated_payload)
        self.assertEqual(asset_payload, generated_payload)

    def test_yield_curve_fitting_bridge_validation_asset_matches_generated_snapshot(self) -> None:
        asset_path = (
            Path(__file__).resolve().parents[3]
            / "rsrc"
            / "hala-finance"
            / "assets"
            / "yield_curve_fitting_bridge_validation_asset.json"
        )
        asset_payload = json.loads(asset_path.read_text(encoding="utf-8"))
        generated_payload = json.loads(
            hala_finance_market_data_yield_curve_fitting_bridge_validation_json()
        )
        snapshot_payload = hala_finance_market_data_yield_curve_fitting_bridge_validation_snapshot()

        self.assertEqual(asset_payload["asset_id"], "yield_curve_fitting_bridge_validation")
        self.assertEqual(
            asset_payload["asset_path"],
            "internal_samples/yield_curve_fitting_bridge_validation",
        )
        self.assertEqual(asset_payload["schema_version"], HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION)
        self.assertEqual(asset_payload["version_tag"], HALA_FINANCE_MARKET_DATA_VERSION_TAG)
        self.assertEqual(
            asset_payload["diagnostics_asset"],
            "internal_samples/yield_curve_fitting_bridge_validation/diagnostics",
        )
        self.assertEqual(
            tuple(dict.fromkeys(quote["workflow_id"] for quote in asset_payload["quotes"])),
            (
                "market_data_access_and_permission_management",
                "sequence_cleaning_and_feature_construction",
                "pricing_and_calibration_experiments",
            ),
        )
        self.assertEqual(
            tuple(query["query_id"] for query in asset_payload["queries"]),
            (
                "curve_fit_query_3m",
                "curve_fit_query_9m",
                "curve_fit_query_18m",
                "curve_fit_query_42m",
                "curve_fit_query_60m",
            ),
        )
        self.assertEqual(
            asset_payload["summary"]["diagnostic_code"],
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_BENCHMARK_READY",
        )
        self.assertAlmostEqual(asset_payload["summary"]["max_abs_reference_error_bps"], 0.0)
        self.assertEqual(snapshot_payload, generated_payload)
        self.assertEqual(asset_payload, generated_payload)

    def test_factor_library_exposure_bundle_asset_matches_generated_snapshot(self) -> None:
        asset_path = (
            Path(__file__).resolve().parents[3]
            / "rsrc"
            / "hala-finance"
            / "assets"
            / "factor_library_exposure_bundle_asset.json"
        )
        asset_payload = json.loads(asset_path.read_text(encoding="utf-8"))
        generated_payload = json.loads(hala_finance_market_data_factor_library_exposure_bundle_json())
        snapshot_payload = hala_finance_market_data_factor_library_exposure_bundle_snapshot()
        bundle = hala_finance_market_data_factor_library_exposure_bundle_asset()
        workflow_bundle = hala_finance_market_data_workflow_session_asset_bundle(
            "sequence_cleaning_and_feature_construction",
            "quant_researcher",
            "2026-03-22",
        )

        self.assertEqual(asset_payload["asset_id"], "factor_library_exposure_bundle")
        self.assertEqual(asset_payload["asset_path"], "templates/factor_library_exposure_bundle")
        self.assertEqual(asset_payload["workflow_id"], "sequence_cleaning_and_feature_construction")
        self.assertEqual(asset_payload["schema_version"], HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION)
        self.assertEqual(asset_payload["version_tag"], HALA_FINANCE_MARKET_DATA_VERSION_TAG)
        self.assertEqual(
            tuple(asset_payload["frozen_formal_objects"]),
            ("factor_library", "factor_exposure_report"),
        )
        self.assertEqual(
            tuple(asset_payload["factor_ids"]),
            (
                "value_book_to_price",
                "quality_return_on_equity",
                "low_volatility_63d",
                "liquidity_turnover_21d",
            ),
        )
        self.assertEqual(tuple(asset_payload["watch_factor_ids"]), ("liquidity_turnover_21d",))
        self.assertEqual(
            tuple(asset_payload["template_consumers"]),
            ("desktop_shell.workspace", "project_space"),
        )
        self.assertEqual(
            asset_payload["factor_library"]["asset_path"],
            "factor_research/factor_library",
        )
        self.assertEqual(
            asset_payload["factor_exposure_report"]["asset_path"],
            "factor_research/exposure_reports/latest",
        )
        self.assertEqual(bundle.factor_exposure_report_summary.watch_factor_count, 1)
        self.assertIsNotNone(workflow_bundle.factor_library)
        self.assertIsNotNone(workflow_bundle.factor_exposure_report)
        if workflow_bundle.factor_library is None or workflow_bundle.factor_exposure_report is None:
            self.fail("expected sequence workflow bundle to resolve factor assets for bundle parity")
        self.assertEqual(bundle.factor_library.to_dict(), workflow_bundle.factor_library.to_dict())
        self.assertEqual(
            bundle.factor_exposure_report.to_dict(),
            workflow_bundle.factor_exposure_report.to_dict(),
        )
        self.assertEqual(snapshot_payload, generated_payload)
        self.assertEqual(asset_payload, generated_payload)

    def test_factor_library_exposure_bundle_asset_can_resolve_historical_reports(self) -> None:
        bundle = hala_finance_market_data_factor_library_exposure_bundle_asset("2026-03-19")
        bundle_payload = json.loads(
            hala_finance_market_data_factor_library_exposure_bundle_json("2026-03-19")
        )
        workflow_bundle = hala_finance_market_data_workflow_session_asset_bundle(
            "sequence_cleaning_and_feature_construction",
            "quant_researcher",
            "2026-03-19",
        )

        self.assertEqual(
            bundle.factor_exposure_report.report_id,
            "factor_exposure.cn_a.large_cap.2026-03-19",
        )
        self.assertIsNotNone(workflow_bundle.factor_exposure_report)
        if workflow_bundle.factor_exposure_report is None:
            self.fail("expected historical sequence workflow bundle to resolve factor exposure")
        self.assertEqual(
            bundle.factor_exposure_report.to_dict(),
            workflow_bundle.factor_exposure_report.to_dict(),
        )
        self.assertEqual(bundle.factor_exposure_report_summary.report_id, bundle.factor_exposure_report.report_id)
        self.assertEqual(bundle.factor_exposure_report_summary.watch_factor_count, 1)
        self.assertEqual(
            bundle_payload["factor_exposure_report"]["report_id"],
            "factor_exposure.cn_a.large_cap.2026-03-19",
        )
        with self.assertRaises(KeyError):
            hala_finance_market_data_factor_library_exposure_bundle_asset("2026-03-17")

    def test_factor_library_asset_matches_generated_snapshot(self) -> None:
        asset_path = (
            Path(__file__).resolve().parents[3]
            / "rsrc"
            / "hala-finance"
            / "assets"
            / "factor_library_asset.json"
        )
        asset_payload = json.loads(asset_path.read_text(encoding="utf-8"))
        generated_payload = json.loads(hala_finance_market_data_factor_library_asset_json())
        snapshot_payload = hala_finance_market_data_factor_library_asset_snapshot()

        self.assertEqual(asset_payload["asset_id"], "factor_library")
        self.assertEqual(asset_payload["asset_path"], "factor_research/factor_library")
        self.assertEqual(asset_payload["schema_version"], HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION)
        self.assertEqual(asset_payload["version_tag"], HALA_FINANCE_MARKET_DATA_VERSION_TAG)
        self.assertEqual(asset_payload["factor_set_id"], "cn_equity_style_factor_pack")
        self.assertEqual(len(asset_payload["factors"]), 4)
        self.assertEqual(
            tuple(asset_payload["supported_workflows"]),
            (
                "sequence_cleaning_and_feature_construction",
                "pricing_and_calibration_experiments",
            ),
        )
        self.assertEqual(snapshot_payload, generated_payload)
        self.assertEqual(asset_payload, generated_payload)

    def test_factor_exposure_report_asset_matches_generated_snapshot(self) -> None:
        asset_path = (
            Path(__file__).resolve().parents[3]
            / "rsrc"
            / "hala-finance"
            / "assets"
            / "factor_exposure_report_asset.json"
        )
        asset_payload = json.loads(asset_path.read_text(encoding="utf-8"))
        generated_payload = json.loads(hala_finance_market_data_factor_exposure_report_json())
        snapshot_payload = hala_finance_market_data_factor_exposure_report_snapshot()

        self.assertEqual(
            asset_payload["report_id"],
            "factor_exposure.cn_a.large_cap.2026-03-20",
        )
        self.assertEqual(
            asset_payload["asset_path"],
            "factor_research/exposure_reports/latest",
        )
        self.assertEqual(asset_payload["schema_version"], HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION)
        self.assertEqual(asset_payload["version_tag"], HALA_FINANCE_MARKET_DATA_VERSION_TAG)
        self.assertEqual(asset_payload["factor_set_id"], "cn_equity_style_factor_pack")
        self.assertEqual(asset_payload["universe_id"], "cn_a_large_cap")
        self.assertEqual(len(asset_payload["exposures"]), 4)
        self.assertEqual(
            asset_payload["lineage_asset"],
            "factor_research/exposure_reports/latest/lineage",
        )
        self.assertEqual(snapshot_payload, generated_payload)
        self.assertEqual(asset_payload, generated_payload)

    def test_dataset_access_grant_registry_asset_matches_generated_snapshot(self) -> None:
        asset_path = (
            Path(__file__).resolve().parents[3]
            / "rsrc"
            / "hala-finance"
            / "assets"
            / "dataset_access_grant_registry_asset.json"
        )
        asset_payload = json.loads(asset_path.read_text(encoding="utf-8"))
        generated_payload = json.loads(hala_finance_market_data_dataset_access_registry_json())

        self.assertEqual(asset_payload["asset_id"], "dataset_access_grant")
        self.assertEqual(
            asset_payload["asset_path"],
            "market_data_directory/dataset_access_grant_registry",
        )
        self.assertEqual(asset_payload["schema_version"], HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION)
        self.assertEqual(asset_payload["version_tag"], HALA_FINANCE_MARKET_DATA_VERSION_TAG)
        self.assertEqual(len(asset_payload["grants"]), 6)
        self.assertEqual(
            tuple(asset_payload["roles"]),
            (
                "quant_researcher",
                "financial_engineering_algorithm_engineer",
            ),
        )
        self.assertEqual(
            tuple(asset_payload["permission_scopes"]),
            (
                "research_public",
                "research_restricted",
                "desk_restricted",
            ),
        )
        self.assertEqual(asset_payload["catalog_entry_coverage_ratio"], 1.0)
        self.assertEqual(asset_payload, generated_payload)

    def test_market_data_access_strategy_registry_asset_matches_generated_snapshot(self) -> None:
        asset_path = (
            Path(__file__).resolve().parents[3]
            / "rsrc"
            / "hala-finance"
            / "assets"
            / "market_data_access_strategy_registry_asset.json"
        )
        asset_payload = json.loads(asset_path.read_text(encoding="utf-8"))
        generated_payload = json.loads(hala_finance_market_data_access_strategy_registry_json())
        snapshot_payload = hala_finance_market_data_access_strategy_registry_snapshot()
        pricing_contract = hala_finance_market_data_access_strategy_contract_for_workflow_role(
            "pricing_and_calibration_experiments",
            "financial_engineering_algorithm_engineer",
        )

        self.assertIsNotNone(pricing_contract)
        if pricing_contract is None:
            self.fail("expected pricing workflow access strategy contract to resolve")

        self.assertEqual(asset_payload["asset_id"], "market_data_access_strategy")
        self.assertEqual(
            asset_payload["asset_path"],
            "market_data_directory/access_strategy_registry",
        )
        self.assertEqual(asset_payload["workflow_coverage_ratio"], 1.0)
        self.assertEqual(
            tuple(asset_payload["workflow_ids"]),
            (
                "market_data_access_and_permission_management",
                "sequence_cleaning_and_feature_construction",
                "pricing_and_calibration_experiments",
            ),
        )
        self.assertEqual(
            tuple(asset_payload["role_ids"]),
            (
                "quant_researcher",
                "financial_engineering_algorithm_engineer",
            ),
        )
        self.assertEqual(len(asset_payload["strategies"]), 3)
        self.assertEqual(
            pricing_contract.strategy_id,
            "access_strategy.pricing_and_calibration_experiments.financial_engineering_algorithm_engineer",
        )
        self.assertEqual(
            pricing_contract.requested_entry_ids,
            (
                "options_l2_order_book_sse50etf",
                "cny_irs_yield_curve_panel",
            ),
        )
        self.assertEqual(
            pricing_contract.served_assets,
            (
                "market_data_catalog",
                "trading_calendar_service",
                "yield_curve_panel_warehouse",
                "factor_exposure_report",
            ),
        )
        self.assertEqual(asset_payload, generated_payload)
        self.assertEqual(asset_payload, snapshot_payload)

    def test_option_research_public_sample_asset_matches_generated_snapshot(self) -> None:
        asset_path = (
            Path(__file__).resolve().parents[3]
            / "rsrc"
            / "hala-finance"
            / "assets"
            / "option_research_us_equity_surface_asset.json"
        )
        asset_payload = json.loads(asset_path.read_text(encoding="utf-8"))
        generated_payload = hala_finance_market_data_asset_document(
            "public_samples/option_research_us_equity_surface"
        )

        self.assertIsNotNone(generated_payload)
        if generated_payload is None:
            self.fail("expected option public sample snapshot to resolve")

        self.assertEqual(asset_payload["asset_id"], "option_research_us_equity_surface")
        self.assertEqual(asset_payload["asset_path"], "public_samples/option_research_us_equity_surface")
        self.assertEqual(asset_payload["acceptance_case"]["case_id"], "option_research_us_equity_surface")
        self.assertEqual(
            asset_payload["workflow_session_asset_bundle"]["workflow_id"],
            "pricing_and_calibration_experiments",
        )
        self.assertEqual(
            asset_payload["workflow_session_asset_bundle"]["effective_session_date"],
            "2026-03-23",
        )
        self.assertEqual(
            asset_payload["market_data_entry"]["entry_id"],
            "options_l2_order_book_sse50etf",
        )
        self.assertEqual(asset_payload["pricing_task_ticket"]["scenario_id"], "option_research_us_equity_surface")
        self.assertEqual(len(asset_payload["greek_rows"]), 5)
        self.assertEqual(asset_payload, generated_payload)

    def test_fixed_income_public_sample_asset_matches_generated_snapshot(self) -> None:
        asset_path = (
            Path(__file__).resolve().parents[3]
            / "rsrc"
            / "hala-finance"
            / "assets"
            / "fixed_income_cny_curve_pack_asset.json"
        )
        asset_payload = json.loads(asset_path.read_text(encoding="utf-8"))
        generated_payload = hala_finance_market_data_asset_document(
            "public_samples/fixed_income_cny_curve_pack"
        )

        self.assertIsNotNone(generated_payload)
        if generated_payload is None:
            self.fail("expected fixed-income public sample snapshot to resolve")

        self.assertEqual(asset_payload["asset_id"], "fixed_income_cny_curve_pack")
        self.assertEqual(asset_payload["asset_path"], "public_samples/fixed_income_cny_curve_pack")
        self.assertEqual(asset_payload["acceptance_case"]["case_id"], "fixed_income_cny_curve_pack")
        self.assertEqual(
            asset_payload["workflow_session_asset_bundle"]["workflow_id"],
            "pricing_and_calibration_experiments",
        )
        self.assertEqual(
            asset_payload["market_data_entry"]["entry_id"],
            "cny_irs_yield_curve_panel",
        )
        self.assertEqual(
            asset_payload["yield_curve_panel_diagnostics_summary"]["latest_version_id"],
            "curve.cny_irs.20260320.v3",
        )
        self.assertEqual(len(asset_payload["yield_curve_quotes"]), 15)
        self.assertEqual(len(asset_payload["yield_curve_reference_rows"]), 12)
        self.assertEqual(asset_payload, generated_payload)

    def test_permissioned_pipeline_public_sample_asset_matches_generated_snapshot(self) -> None:
        asset_path = (
            Path(__file__).resolve().parents[3]
            / "rsrc"
            / "hala-finance"
            / "assets"
            / "permissioned_tick_to_feature_pipeline_asset.json"
        )
        asset_payload = json.loads(asset_path.read_text(encoding="utf-8"))
        generated_payload = hala_finance_market_data_asset_document(
            "public_samples/permissioned_tick_to_feature_pipeline"
        )

        self.assertIsNotNone(generated_payload)
        if generated_payload is None:
            self.fail("expected permissioned pipeline public sample snapshot to resolve")

        self.assertEqual(asset_payload["asset_id"], "permissioned_tick_to_feature_pipeline")
        self.assertEqual(
            asset_payload["asset_path"],
            "public_samples/permissioned_tick_to_feature_pipeline",
        )
        self.assertEqual(
            asset_payload["workflow_session_asset_bundle"]["workflow_id"],
            "sequence_cleaning_and_feature_construction",
        )
        self.assertEqual(
            tuple(item["entry_id"] for item in asset_payload["required_market_data_entries"]),
            (
                "futures_tick_trades_cffex_if",
                "cn_equity_style_factor_pack",
            ),
        )
        self.assertEqual(len(asset_payload["input_rows"]), 9)
        self.assertEqual(asset_payload["missing_value_repair"]["summary"]["repaired_count"], 13)
        self.assertEqual(asset_payload["outlier_clipping"]["summary"]["clipped_count"], 4)
        self.assertEqual(
            asset_payload["factor_library_exposure_bundle"]["asset_id"],
            "factor_library_exposure_bundle",
        )
        self.assertEqual(
            asset_payload["workflow_session_asset_bundle"]["factor_library_exposure_bundle"]["asset_id"],
            "factor_library_exposure_bundle",
        )
        self.assertEqual(
            asset_payload["factor_library_exposure_bundle"]["factor_library"],
            asset_payload["workflow_session_asset_bundle"]["factor_library"],
        )
        self.assertEqual(
            asset_payload["factor_library_exposure_bundle"]["factor_exposure_report"],
            asset_payload["workflow_session_asset_bundle"]["factor_exposure_report"],
        )
        self.assertEqual(
            asset_payload["factor_library_exposure_bundle"],
            asset_payload["workflow_session_asset_bundle"]["factor_library_exposure_bundle"],
        )
        self.assertEqual(asset_payload, generated_payload)


if __name__ == "__main__":
    unittest.main()
