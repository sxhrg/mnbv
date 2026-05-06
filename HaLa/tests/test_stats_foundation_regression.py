import unittest

import numpy as np

from hala.stats import hala_stats_robust_metrics_table


class StatsFoundationRegressionTests(unittest.TestCase):
    def test_large_sample_robust_metrics_stay_finite(self):
        rng = np.random.default_rng(20260321)
        sample = rng.normal(loc=0.0, scale=1.0, size=2048)

        metrics = hala_stats_robust_metrics_table(sample)

        self.assertTrue(np.isfinite(metrics.qn_scale))
        self.assertTrue(np.isfinite(metrics.sn_scale))
        self.assertTrue(np.isfinite(metrics.hodges_lehmann))

    def test_large_sample_robust_metrics_report_bounded_pairwise_subsample(self):
        rng = np.random.default_rng(20260321)
        sample = rng.normal(loc=0.0, scale=1.0, size=2048)

        metrics = hala_stats_robust_metrics_table(sample)
        diagnostic_codes = {record.code for record in metrics.diagnostics}

        self.assertIn("HALA_STATS_PAIRWISE_ROBUST_SUBSAMPLED", diagnostic_codes)


if __name__ == "__main__":
    unittest.main()
