"""
HaLa 统计分析模块测试
"""

import pytest
import numpy as np


class TestDescriptive:
    """描述统计测试"""

    def test_mean(self):
        """均值"""
        from hala.stats import mean

        data = [1, 2, 3, 4, 5]
        assert abs(mean(data) - 3.0) < 1e-10

    def test_median(self):
        """中位数"""
        from hala.stats import median

        data = [1, 3, 5, 7, 9]
        assert abs(median(data) - 5.0) < 1e-10

        data_even = [1, 2, 3, 4]
        assert abs(median(data_even) - 2.5) < 1e-10

    def test_var_std(self):
        """方差和标准差"""
        from hala.stats import var, std

        data = [2, 4, 4, 4, 5, 5, 7, 9]
        v = var(data)
        s = std(data)
        assert v > 0
        assert abs(s - np.sqrt(v)) < 1e-10

    def test_skewness_kurtosis(self):
        """偏度和峰度"""
        from hala.stats import skewness, kurtosis

        # 对称分布偏度接近 0
        data = np.random.randn(10000)
        sk = skewness(data)
        assert abs(sk) < 0.1

    def test_quantile(self):
        """分位数"""
        from hala.stats import quantile

        data = list(range(1, 101))
        q50 = quantile(data, 0.5)
        assert abs(q50 - 50.5) < 1.0


class TestDistributions:
    """概率分布测试"""

    def test_norm_pdf(self):
        """正态分布 PDF"""
        from hala.stats import norm

        # 标准正态分布在 x=0 处的 PDF
        p = norm.pdf(0)
        expected = 1 / np.sqrt(2 * np.pi)
        assert abs(p - expected) < 1e-10

    def test_norm_cdf(self):
        """正态分布 CDF"""
        from hala.stats import norm

        # 标准正态分布 CDF(0) = 0.5
        c = norm.cdf(0)
        assert abs(c - 0.5) < 1e-10

    def test_norm_rvs(self):
        """正态分布随机采样"""
        from hala.stats import norm

        samples = norm.rvs(size=10000)
        assert abs(np.mean(samples)) < 0.1
        assert abs(np.std(samples) - 1.0) < 0.1

    def test_kde_stable_export(self):
        """kde 在 loader 双态下都应是稳定导出"""
        import hala.stats as hs
        from hala.backends._clib import get_lib

        data = np.array([-1.0, 0.0, 1.0, 2.0], dtype=float)
        eval_points = np.array([-1.0, 0.0, 1.0], dtype=float)
        density = hs.kde(data, eval_points, bandwidth=0.5)

        z = (eval_points[:, None] - data[None, :]) / 0.5
        expected = np.exp(-0.5 * z * z).sum(axis=1)
        expected /= len(data) * 0.5 * np.sqrt(2.0 * np.pi)

        assert hasattr(hs, "kde")
        assert np.allclose(density, expected, atol=1e-12)

        contract = hs._stats_public_contract()
        assert "kde" in contract["stable_public_exports"]
        assert "kde" in contract["shared_c_hot_path_exports"]
        if get_lib() is None:
            assert contract["active_native_exports"] == ()
        else:
            assert "kde" in contract["active_native_exports"]

    def test_stats_public_contract_matrix(self):
        """shared C hot-path 与 Python-only 边界应可审计"""
        import hala.stats as hs

        contract = hs._stats_public_contract()
        assert contract["shared_c_hot_path_exports"] == (
            "kde", "linregress", "ols", "ttest_1samp", "ttest_ind"
        )
        assert contract["shared_c_hot_path_methods"]["norm"] == (
            "cdf", "pdf", "ppf"
        )
        assert "cov" in contract["python_only_public_exports"]
        assert "corrcoef" in contract["python_only_public_exports"]
        assert "GaussianMixture" in contract["python_only_public_exports"]
        assert "BernoulliMixture" in contract["python_only_public_exports"]
        assert "copula_select" in contract["python_only_public_exports"]


class TestHypothesis:
    """假设检验测试"""

    def test_ttest_1samp(self):
        """单样本 t 检验"""
        from hala.stats import ttest_1samp

        # 均值为 0 的样本，检验均值是否为 0
        np.random.seed(42)
        data = np.random.randn(100)
        stat, pvalue = ttest_1samp(data, 0)

        # p 值应较大（不拒绝原假设）
        assert pvalue > 0.05

    def test_ttest_ind(self):
        """独立样本 t 检验"""
        from hala.stats import ttest_ind

        np.random.seed(42)
        a = np.random.randn(100)
        b = np.random.randn(100) + 3  # 均值差异明显

        stat, pvalue = ttest_ind(a, b)
        # p 值应很小（拒绝原假设）
        assert pvalue < 0.05

    def test_pearsonr(self):
        """Pearson 相关系数"""
        from hala.stats import pearsonr

        x = np.arange(100, dtype=float)
        y = 2 * x + 1 + np.random.randn(100) * 0.1

        r, p = pearsonr(x, y)
        assert r > 0.99  # 强正相关


class TestRegression:
    """回归分析测试"""

    def test_linregress(self):
        """线性回归"""
        from hala.stats import linregress

        x = np.array([1, 2, 3, 4, 5], dtype=float)
        y = 2 * x + 1

        result = linregress(x, y)
        # 斜率应为 2，截距应为 1
        if hasattr(result, 'slope'):
            assert abs(result.slope - 2.0) < 1e-10
            assert abs(result.intercept - 1.0) < 1e-10
        else:
            slope, intercept = result[0], result[1]
            assert abs(slope - 2.0) < 1e-10
            assert abs(intercept - 1.0) < 1e-10


class TestMultivariate:
    """多元统计测试"""

    def test_cov(self):
        """协方差矩阵"""
        from hala.stats import cov

        np.random.seed(42)
        x = np.random.randn(100, 3)
        C = cov(x)

        # 协方差矩阵应为对称矩阵
        if hasattr(C, 'data'):
            C = C.data if hasattr(C, 'data') else np.array(C)
        C = np.array(C)
        assert C.shape == (3, 3)
        assert np.allclose(C, C.T, atol=1e-10)

    def test_corrcoef(self):
        """相关系数矩阵"""
        from hala.stats import corrcoef

        np.random.seed(42)
        x = np.random.randn(100, 2)
        R = corrcoef(x)

        R = np.array(R)
        # 对角线应为 1
        assert abs(R[0, 0] - 1.0) < 1e-10
        assert abs(R[1, 1] - 1.0) < 1e-10


class TestFoundationFreezeBoundaries:
    def test_public_frozen_exports_exclude_internal_validation_assets(self):
        import json

        from hala.stats import (
            hala_stats_foundation_manifest,
            hala_stats_foundation_stage_checklist,
            hala_stats_frozen_asset_bundle,
            hala_stats_workspace_entry,
        )

        manifest = hala_stats_foundation_manifest()
        checklist = hala_stats_foundation_stage_checklist().to_dict()
        workspace = hala_stats_workspace_entry().to_dict()
        bundle = hala_stats_frozen_asset_bundle()
        public_snapshot = json.dumps(
            {
                "manifest": manifest,
                "checklist": checklist,
                "workspace": workspace,
                "bundle_keys": sorted(bundle),
            },
            sort_keys=True,
        )

        assert "internal_weighted_summary_benchmark_v1" not in public_snapshot
        assert "validation_sample_case:" not in public_snapshot
        assert "validation_sample_package:" not in public_snapshot
        assert "hardware_promotion_evaluation.json" not in public_snapshot
        assert checklist.get("internal_validation_asset_inventory", {}) == {}
        assert "public_samples/internal_weighted_summary_benchmark_v1.json" not in bundle
        assert "public_samples/internal_weighted_summary_benchmark_package_v1.json" not in bundle
        assert "performance_profiles/hardware_promotion_evaluation.json" not in bundle

    def test_public_static_documents_match_live_exports(self):
        import json
        from pathlib import Path

        from hala.stats import (
            hala_stats_capability_commitment_contract,
            hala_stats_external_reference_exit_plan,
            hala_stats_foundation_backflow_contract,
            hala_stats_foundation_manifest,
            hala_stats_foundation_stage_checklist,
            hala_stats_workspace_entry,
        )

        root = Path(__file__).resolve().parents[1]
        public_exports = {
            "rsrc/hala-stats/assets/stats_foundation_freeze.json": hala_stats_foundation_manifest(),
            "rsrc/hala-stats/documentation/stats_foundation_stage_checklist.json": (
                hala_stats_foundation_stage_checklist().to_dict()
            ),
            "rsrc/hala-stats/documentation/stats_capability_commitment_contract.json": (
                hala_stats_capability_commitment_contract()
            ),
            "rsrc/hala-stats/documentation/stats_foundation_backflow_contract.json": (
                hala_stats_foundation_backflow_contract()
            ),
            "rsrc/hala-stats/bridge_plans/external_reference_exit.json": (
                hala_stats_external_reference_exit_plan()
            ),
            "rsrc/hala-stats/workspace_entry/stats_workspace_entry.json": (
                hala_stats_workspace_entry().to_dict()
            ),
        }

        for relative_path, runtime_export in public_exports.items():
            disk_export = json.loads((root / relative_path).read_text(encoding="utf-8"))
            assert disk_export == runtime_export, relative_path

        checklist = public_exports[
            "rsrc/hala-stats/documentation/stats_foundation_stage_checklist.json"
        ]
        workspace = public_exports["rsrc/hala-stats/workspace_entry/stats_workspace_entry.json"]
        public_surface = json.dumps({"checklist": checklist, "workspace": workspace}, sort_keys=True)

        assert checklist.get("internal_validation_asset_inventory", {}) == {}
        assert "internal_validation_asset_inventory" not in workspace
        assert "internal_weighted_summary_benchmark_v1" not in public_surface
        assert "hardware_promotion_evaluation.json" not in public_surface

    def test_workspace_entry_exposes_formal_result_package_contract_signal(self):
        import hala.stats as hala_stats

        public_contract = hala_stats._stats_public_contract()
        workspace = hala_stats.hala_stats_workspace_entry().to_dict()
        result_package = workspace["result_package"]

        assert result_package["entry_export"] == public_contract["formal_result_package_entry_export"]
        assert result_package["asset_bundle_export"] == public_contract[
            "formal_result_package_asset_bundle_export"
        ]
        assert result_package["asset_writer_export"] == public_contract[
            "formal_result_package_asset_writer_export"
        ]
        assert result_package["asset_path"] == "stats_result_object_package"
        assert result_package["written_asset"] == (
            "stats_result_object_package/result_object_package.json"
        )
        assert result_package["contract_asset"] == (
            "rsrc/hala-stats/documentation/stats_result_object_package_contract.json"
        )

    def test_internal_only_frozen_asset_bundle_keeps_internal_benchmark(self):
        from hala.stats import (
            hala_stats_internal_frozen_asset_bundle,
            hala_stats_internal_frozen_asset_registry,
        )

        bundle = hala_stats_internal_frozen_asset_bundle()
        registry = hala_stats_internal_frozen_asset_registry()

        assert bundle == registry
        assert "public_samples/internal_weighted_summary_benchmark_v1.json" in bundle
        assert "public_samples/internal_weighted_summary_benchmark_package_v1.json" in bundle
        assert "performance_profiles/hardware_promotion_evaluation.json" in bundle
        assert (
            bundle["public_samples/internal_weighted_summary_benchmark_v1.json"]["case_id"]
            == "internal_weighted_summary_benchmark_v1"
        )

    def test_public_acceptance_report_stays_aligned_with_public_packet_and_workspace(self):
        from hala.stats import (
            hala_stats_acceptance_suite,
            hala_stats_foundation_packet,
            hala_stats_workspace_entry,
        )

        public_report = hala_stats_acceptance_suite(public_only=True)
        packet = hala_stats_foundation_packet()
        workspace = hala_stats_workspace_entry()

        assert public_report.sample_ids == (
            "descriptive_teaching_case_v1",
            "distribution_family_replication_case_v1",
        )
        assert tuple(case.case_id for case in packet.acceptance_suite.cases) == public_report.sample_ids
        assert workspace.acceptance_report.sample_ids == public_report.sample_ids
        assert "rsrc/hala-stats/performance_profiles/hardware_promotion_evaluation.json" not in packet.asset_paths
        assert "rsrc/hala-stats/public_samples/internal_weighted_summary_benchmark_v1.json" not in packet.asset_paths


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
