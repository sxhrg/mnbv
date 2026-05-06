import unittest

from hala.finance import (
    hala_finance_market_data_factor_library_exposure_bundle_asset,
    hala_finance_market_data_missing_value_repair,
    hala_finance_market_data_missing_value_repair_policies,
    hala_finance_market_data_missing_value_repair_sample,
    hala_finance_market_data_outlier_clipping,
    hala_finance_market_data_outlier_clipping_input_sample,
    hala_finance_market_data_outlier_clipping_policies,
    hala_finance_market_data_outlier_clipping_sample,
    hala_finance_market_data_permissioned_tick_feature_sample,
    hala_finance_market_data_workflow_session_asset_bundle,
)
from hala.finance.market_data import PermissionedTickFeatureRow


class MarketDataFirstUsableCapabilityTest(unittest.TestCase):
    def test_missing_value_repair_sample_matches_cross_language_benchmark(self) -> None:
        policies = hala_finance_market_data_missing_value_repair_policies()
        sample = hala_finance_market_data_permissioned_tick_feature_sample()
        result = hala_finance_market_data_missing_value_repair_sample()

        self.assertEqual(len(policies), 4)
        self.assertEqual(len(sample), 9)
        self.assertEqual(result.summary.row_count, 9)
        self.assertEqual(result.summary.field_count, 36)
        self.assertEqual(result.summary.missing_before_count, 13)
        self.assertEqual(result.summary.repaired_count, 13)
        self.assertEqual(result.summary.unresolved_count, 0)
        self.assertEqual(result.summary.forward_fill_count, 5)
        self.assertEqual(result.summary.backward_fill_count, 4)
        self.assertEqual(result.summary.baseline_fill_count, 4)
        self.assertEqual(
            result.summary.sample_asset,
            "public_samples/permissioned_tick_to_feature_pipeline",
        )
        self.assertEqual(
            result.summary.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_MISSING_VALUE_REPAIR_READY",
        )
        self.assertAlmostEqual(result.repaired_rows[0].last_price or 0.0, 101.24)
        self.assertAlmostEqual(result.repaired_rows[1].spread_bps or 0.0, 7.2)
        self.assertAlmostEqual(result.repaired_rows[8].last_price or 0.0, 101.436)
        self.assertAlmostEqual(
            result.repaired_rows[8].volume_ratio_5m or 0.0,
            1.0316666666666667,
        )

    def test_missing_value_repair_empty_input_returns_empty_diagnostic(self) -> None:
        result = hala_finance_market_data_missing_value_repair(())

        self.assertEqual(result.repaired_rows, ())
        self.assertEqual(result.summary.row_count, 0)
        self.assertEqual(result.summary.field_count, 0)
        self.assertEqual(result.summary.repaired_ratio, 1.0)
        self.assertEqual(result.summary.unresolved_ratio, 0.0)
        self.assertEqual(
            result.summary.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_MISSING_VALUE_REPAIR_EMPTY",
        )

    def test_outlier_clipping_sample_matches_cross_language_benchmark(self) -> None:
        policies = hala_finance_market_data_outlier_clipping_policies()
        input_rows = hala_finance_market_data_outlier_clipping_input_sample()
        result = hala_finance_market_data_outlier_clipping_sample()

        self.assertEqual(len(policies), 4)
        self.assertEqual(len(input_rows), 9)
        self.assertEqual(result.summary.row_count, 9)
        self.assertEqual(result.summary.field_count, 36)
        self.assertEqual(result.summary.clipped_count, 4)
        self.assertEqual(result.summary.lower_clipped_count, 1)
        self.assertEqual(result.summary.upper_clipped_count, 3)
        self.assertEqual(result.summary.unchanged_count, 32)
        self.assertEqual(
            result.summary.sample_asset,
            "public_samples/permissioned_tick_to_feature_pipeline",
        )
        self.assertEqual(
            result.summary.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_OUTLIER_CLIPPING_READY",
        )
        self.assertLess(
            result.clipped_rows[4].last_price or 0.0,
            input_rows[4].last_price or 0.0,
        )
        self.assertLess(
            result.clipped_rows[5].spread_bps or 0.0,
            input_rows[5].spread_bps or 0.0,
        )
        self.assertLess(
            result.clipped_rows[6].volume_ratio_5m or 0.0,
            input_rows[6].volume_ratio_5m or 0.0,
        )
        self.assertGreater(
            result.clipped_rows[8].microprice_bias or 0.0,
            input_rows[8].microprice_bias or 0.0,
        )
        self.assertEqual(result.clipped_rows[2], input_rows[2])
        self.assertAlmostEqual(result.clipped_rows[4].last_price or 0.0, 104.436)
        self.assertAlmostEqual(result.clipped_rows[8].microprice_bias or 0.0, -0.187912)

    def test_outlier_clipping_empty_input_returns_empty_diagnostic(self) -> None:
        result = hala_finance_market_data_outlier_clipping(())

        self.assertEqual(result.clipped_rows, ())
        self.assertEqual(result.summary.row_count, 0)
        self.assertEqual(result.summary.field_count, 0)
        self.assertEqual(result.summary.clipped_ratio, 0.0)
        self.assertEqual(
            result.summary.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_OUTLIER_CLIPPING_EMPTY",
        )

    def test_outlier_clipping_without_injected_outliers_reports_no_changes(self) -> None:
        repaired_rows = hala_finance_market_data_missing_value_repair_sample().repaired_rows
        result = hala_finance_market_data_outlier_clipping(repaired_rows)

        self.assertEqual(result.summary.field_count, 36)
        self.assertEqual(result.summary.clipped_count, 0)
        self.assertEqual(result.summary.unchanged_count, 36)
        self.assertEqual(
            result.summary.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_OUTLIER_CLIPPING_NO_CHANGES",
        )
        self.assertEqual(result.clipped_rows, repaired_rows)

    def test_outlier_clipping_without_observations_reports_no_observations(self) -> None:
        rows = (
            PermissionedTickFeatureRow(
                row_id="tick_feature_cn_a_20260324_093000",
                session_date="2026-03-24",
                bucket_start="09:30:00",
                instrument_id="600000.SH",
                permission_scope="research_restricted",
                last_price=None,
                spread_bps=None,
                volume_ratio_5m=None,
                microprice_bias=None,
            ),
        )

        result = hala_finance_market_data_outlier_clipping(rows)

        self.assertEqual(result.summary.row_count, 1)
        self.assertEqual(result.summary.field_count, 0)
        self.assertEqual(result.summary.clipped_count, 0)
        self.assertEqual(result.summary.unchanged_count, 0)
        self.assertEqual(
            result.summary.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_OUTLIER_CLIPPING_NO_OBSERVATIONS",
        )
        self.assertEqual(result.clipped_rows, rows)

    def test_sequence_workflow_session_bundle_promotes_factor_bundle(self) -> None:
        workflow_bundle = hala_finance_market_data_workflow_session_asset_bundle(
            "sequence_cleaning_and_feature_construction",
            "quant_researcher",
            "2026-03-22",
        )
        factor_bundle = hala_finance_market_data_factor_library_exposure_bundle_asset()

        self.assertIsNotNone(workflow_bundle.factor_library_exposure_bundle)
        if workflow_bundle.factor_library_exposure_bundle is None:
            self.fail("expected sequence workflow session bundle to resolve factor bundle")
        self.assertEqual(
            workflow_bundle.factor_library_exposure_bundle.to_dict(),
            factor_bundle.to_dict(),
        )
        self.assertIn(
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_FACTOR_BUNDLE_RESOLVED",
            tuple(record.code for record in workflow_bundle.diagnostics),
        )


if __name__ == "__main__":
    unittest.main()
