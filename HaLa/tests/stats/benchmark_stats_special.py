from __future__ import annotations

import argparse
import csv
import json
import platform
import sys
import time
import warnings
from dataclasses import asdict, dataclass
from pathlib import Path
from typing import Callable

import numpy as np

from hala.stats import (
    corrcoef,
    cov,
    linregress,
    mean,
    median,
    norm,
    pearsonr,
    ttest_1samp,
    ttest_ind,
)
from hala.stats.copula import GaussianCopula, copula_select
from hala.stats.mixture import BernoulliMixture, GaussianMixture


@dataclass(frozen=True)
class BenchmarkCase:
    group: str
    name: str
    warmup_iterations: int
    measured_iterations: int
    dataset_note: str
    random_seed: str
    runner: Callable[[], float]


@dataclass
class BenchmarkRow:
    group: str
    case: str
    warmup_iterations: int
    measured_iterations: int
    total_seconds: float
    ms_per_call: float
    checksum: float
    dataset_note: str
    random_seed: str


def _build_cases() -> list[BenchmarkCase]:
    descriptive_data = np.array([1.0, 2.0, 3.0, 4.0, 5.0], dtype=float)
    median_even_data = np.array([1.0, 2.0, 3.0, 4.0], dtype=float)
    linregress_x = np.array([1.0, 2.0, 3.0, 4.0, 5.0], dtype=float)
    linregress_y = (2.0 * linregress_x) + 1.0

    distribution_points = np.linspace(-3.0, 3.0, 257, dtype=float)

    np.random.seed(42)
    ttest_one_data = np.random.randn(100)
    np.random.seed(42)
    ttest_ind_a = np.random.randn(100)
    np.random.seed(42)
    ttest_ind_b = np.random.randn(100) + 3.0
    np.random.seed(42)
    pearson_noise = np.random.randn(100) * 0.1
    pearson_x = np.arange(100, dtype=float)
    pearson_y = (2.0 * pearson_x) + 1.0 + pearson_noise

    np.random.seed(42)
    cov_data = np.random.randn(100, 3)
    np.random.seed(42)
    corr_data = np.random.randn(100, 2)

    np.random.seed(42)
    gmm_fit_data = np.vstack(
        [
            np.random.randn(50, 2) + np.array([2.0, 2.0]),
            np.random.randn(50, 2) + np.array([-2.0, -2.0]),
        ]
    )
    np.random.seed(42)
    gmm_predict_data = np.vstack(
        [
            np.random.randn(50, 2) + np.array([5.0, 5.0]),
            np.random.randn(50, 2) + np.array([-5.0, -5.0]),
        ]
    )
    np.random.seed(42)
    bernoulli_data = np.random.randint(0, 2, (100, 5)).astype(float)

    np.random.seed(42)
    copula_fit_data = np.random.rand(100, 2)
    np.random.seed(42)
    copula_select_data = np.random.rand(100, 2)

    def descriptive_runner() -> float:
        mean_value = float(mean(descriptive_data))
        median_value = float(median(descriptive_data))
        even_median = float(median(median_even_data))
        reg = linregress(linregress_x, linregress_y)
        if abs(mean_value - 3.0) > 1.0e-12:
            raise AssertionError(f"mean drifted: {mean_value}")
        if abs(median_value - 3.0) > 1.0e-12:
            raise AssertionError(f"median drifted: {median_value}")
        if abs(even_median - 2.5) > 1.0e-12:
            raise AssertionError(f"even median drifted: {even_median}")
        if abs(reg.slope - 2.0) > 1.0e-12 or abs(reg.intercept - 1.0) > 1.0e-12:
            raise AssertionError(f"linregress drifted: slope={reg.slope}, intercept={reg.intercept}")
        return mean_value + median_value + even_median + float(reg.slope) + float(reg.intercept)

    def distribution_runner() -> float:
        pdf_values = np.asarray(norm.pdf(distribution_points), dtype=float)
        cdf_values = np.asarray(norm.cdf(distribution_points), dtype=float)
        if pdf_values.shape != distribution_points.shape:
            raise AssertionError("norm.pdf shape drifted")
        if cdf_values.shape != distribution_points.shape:
            raise AssertionError("norm.cdf shape drifted")
        if not np.all(np.isfinite(pdf_values)) or not np.all(np.isfinite(cdf_values)):
            raise AssertionError("distribution outputs must stay finite")
        return float(pdf_values.sum() + cdf_values.sum())

    def hypothesis_runner() -> float:
        t1 = ttest_1samp(ttest_one_data, 0.0)
        t2 = ttest_ind(ttest_ind_a, ttest_ind_b)
        pr = pearsonr(pearson_x, pearson_y)
        if t1.pvalue <= 0.05:
            raise AssertionError(f"ttest_1samp pvalue drifted: {t1.pvalue}")
        if t2.pvalue >= 0.05:
            raise AssertionError(f"ttest_ind pvalue drifted: {t2.pvalue}")
        if pr.statistic <= 0.99:
            raise AssertionError(f"pearsonr drifted: {pr.statistic}")
        return float(t1.pvalue + t2.pvalue + pr.statistic + pr.pvalue)

    def multivariate_runner() -> float:
        cov_matrix = np.asarray(cov(cov_data), dtype=float)
        corr_matrix = np.asarray(corrcoef(corr_data), dtype=float)
        if cov_matrix.shape != (3, 3):
            raise AssertionError(f"cov shape drifted: {cov_matrix.shape}")
        if corr_matrix.shape != (2, 2):
            raise AssertionError(f"corrcoef shape drifted: {corr_matrix.shape}")
        if not np.allclose(cov_matrix, cov_matrix.T, atol=1.0e-10):
            raise AssertionError("covariance matrix lost symmetry")
        if not np.allclose(np.diag(corr_matrix), np.ones(2), atol=1.0e-10):
            raise AssertionError("corrcoef diagonal drifted")
        return float(cov_matrix.trace() + corr_matrix.trace())

    def mixture_runner() -> float:
        gmm = GaussianMixture(n_components=2, max_iter=40, random_state=42)
        gmm.fit(gmm_fit_data)
        labels = gmm.predict(gmm_predict_data)
        bernoulli = BernoulliMixture(n_components=2, max_iter=40, random_state=42)
        bernoulli.fit(bernoulli_data)
        if not np.isclose(gmm.weights.sum(), 1.0):
            raise AssertionError(f"GaussianMixture weights drifted: {gmm.weights}")
        if set(np.asarray(labels, dtype=int).tolist()) != {0, 1}:
            raise AssertionError(f"GaussianMixture labels drifted: {set(labels.tolist())}")
        if not np.all((bernoulli.probs >= 0.0) & (bernoulli.probs <= 1.0)):
            raise AssertionError("BernoulliMixture probabilities left [0, 1]")
        return float(gmm.weights.sum() + labels[:8].sum() + bernoulli.probs.sum())

    def copula_runner() -> float:
        # copula_select intentionally probes several families; suppress those
        # expected fit warnings so the benchmark log only reports benchmark data.
        with warnings.catch_warnings():
            warnings.filterwarnings(
                "ignore",
                category=UserWarning,
                module=r"hala\.stats\.copula",
            )
            copula = GaussianCopula.fit(copula_fit_data)
            selection = copula_select(copula_select_data)
        if copula.corr.shape != (2, 2):
            raise AssertionError(f"GaussianCopula corr drifted: {copula.corr.shape}")
        if "best_copula" not in selection or "scores" not in selection:
            raise AssertionError("copula_select lost required keys")
        if not selection["scores"]:
            raise AssertionError("copula_select returned no scores")
        best_name = selection["best_copula"]
        return float(np.sum(copula.corr) + len(selection["scores"]) + (len(best_name) if best_name else 0))

    return [
        BenchmarkCase(
            group="descriptive",
            name="mean_median_linregress",
            warmup_iterations=32,
            measured_iterations=4000,
            dataset_note="mean([1,2,3,4,5]); median([1,2,3,4,5]); median([1,2,3,4]); linregress(y=2x+1)",
            random_seed="none",
            runner=descriptive_runner,
        ),
        BenchmarkCase(
            group="distribution",
            name="norm_pdf_cdf",
            warmup_iterations=32,
            measured_iterations=4000,
            dataset_note="norm.pdf/norm.cdf over linspace(-3,3,257)",
            random_seed="none",
            runner=distribution_runner,
        ),
        BenchmarkCase(
            group="hypothesis",
            name="ttest_and_pearsonr",
            warmup_iterations=16,
            measured_iterations=2000,
            dataset_note="ttest_1samp(randn(100)); ttest_ind(randn(100), randn(100)+3); pearsonr(arange(100), 2x+1+noise)",
            random_seed="numpy.random.seed(42)",
            runner=hypothesis_runner,
        ),
        BenchmarkCase(
            group="multivariate",
            name="cov_corrcoef",
            warmup_iterations=16,
            measured_iterations=2000,
            dataset_note="cov(randn(100,3)); corrcoef(randn(100,2))",
            random_seed="numpy.random.seed(42)",
            runner=multivariate_runner,
        ),
        BenchmarkCase(
            group="mixture",
            name="gaussian_and_bernoulli_fit",
            warmup_iterations=2,
            measured_iterations=8,
            dataset_note="GaussianMixture.fit/predict on two-cluster 100x2 data; BernoulliMixture.fit on binary 100x5 data",
            random_seed="numpy.random.seed(42)",
            runner=mixture_runner,
        ),
        BenchmarkCase(
            group="copula",
            name="gaussian_fit_and_select",
            warmup_iterations=2,
            measured_iterations=4,
            dataset_note="GaussianCopula.fit on rand(100,2); copula_select(rand(100,2))",
            random_seed="numpy.random.seed(42)",
            runner=copula_runner,
        ),
    ]


def _benchmark_case(case: BenchmarkCase) -> BenchmarkRow:
    checksum = 0.0

    for _ in range(case.warmup_iterations):
        checksum = case.runner()

    started = time.perf_counter()
    for _ in range(case.measured_iterations):
        checksum = case.runner()
    elapsed = time.perf_counter() - started

    return BenchmarkRow(
        group=case.group,
        case=case.name,
        warmup_iterations=case.warmup_iterations,
        measured_iterations=case.measured_iterations,
        total_seconds=elapsed,
        ms_per_call=(elapsed * 1000.0) / float(case.measured_iterations),
        checksum=float(checksum),
        dataset_note=case.dataset_note,
        random_seed=case.random_seed,
    )


def _write_csv(path: Path, rows: list[BenchmarkRow]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8", newline="") as handle:
        writer = csv.DictWriter(
            handle,
            fieldnames=[
                "group",
                "case",
                "warmup_iterations",
                "measured_iterations",
                "total_seconds",
                "ms_per_call",
                "checksum",
                "dataset_note",
                "random_seed",
            ],
        )
        writer.writeheader()
        for row in rows:
            writer.writerow(asdict(row))


def _write_json(path: Path, rows: list[BenchmarkRow]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    payload = {
        "status": "passed",
        "python_version": platform.python_version(),
        "platform": platform.platform(),
        "row_count": len(rows),
        "groups": sorted({row.group for row in rows}),
        "cases": [row.case for row in rows],
        "total_duration_seconds": sum(row.total_seconds for row in rows),
        "rows": [asdict(row) for row in rows],
    }
    path.write_text(json.dumps(payload, indent=2), encoding="utf-8")


def _parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Run the Phase 1 deterministic stats/special benchmark harness."
    )
    parser.add_argument(
        "--csv",
        default="ops/benchmarks/p1_stats_special_windows.csv",
        help="CSV output path.",
    )
    parser.add_argument(
        "--json",
        default="ops/benchmarks/p1_stats_special_windows.json",
        help="JSON summary output path.",
    )
    return parser.parse_args()


def main() -> int:
    args = _parse_args()
    rows = [_benchmark_case(case) for case in _build_cases()]

    csv_path = Path(args.csv)
    json_path = Path(args.json)
    _write_csv(csv_path, rows)
    _write_json(json_path, rows)

    print("HaLa Phase 1 Stats/Special Benchmark")
    for row in rows:
        print(
            f"{row.group} {row.case} "
            f"ms/call={row.ms_per_call:.6f} "
            f"iterations={row.measured_iterations} "
            f"checksum={row.checksum:.6f}"
        )
    print(f"CSV: {csv_path.as_posix()}")
    print(f"JSON: {json_path.as_posix()}")
    print(f"Rows: {len(rows)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
