#!/usr/bin/env python3
"""
快速基准测试脚本 - 运行一组精简的基准测试
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent.parent))

from benchmarks.utils.benchmark_runner import BenchmarkRunner
from benchmarks.utils.report_generator import ReportGenerator
from benchmarks.core import BLASBenchmark, LinalgBenchmark, FFTBenchmark


def main():
    """运行快速基准测试"""
    print("Running Quick Benchmark Suite...")
    print("This will run a subset of benchmarks for quick performance check.\n")

    runner = BenchmarkRunner(output_dir='benchmark_results')

    # 精简的基准测试
    benchmarks = []

    # BLAS Level 3 - 只测试几个大小
    blas = BLASBenchmark()
    blas.sizes = [500, 1000, 2000]
    benchmarks.extend([b for b in blas.get_benchmarks()
                      if 'BLAS3_GEMM' in b['name']])

    # 线性代数 - 只测试LU和QR
    linalg = LinalgBenchmark()
    linalg.sizes = [500, 1000]
    benchmarks.extend([b for b in linalg.get_benchmarks()
                      if 'LU' in b['name'] or 'QR' in b['name']])

    # FFT - 只测试1D
    fft = FFTBenchmark()
    fft.sizes_1d = [4096, 16384]
    benchmarks.extend([b for b in fft.get_benchmarks()
                      if 'FFT_1D' in b['name']])

    # 运行基准测试
    runner.run_suite(benchmarks)

    # 保存结果
    results_file = runner.save_results()

    # 打印摘要
    runner.print_summary()

    # 生成HTML报告
    report_gen = ReportGenerator()
    html_file = Path('benchmark_results') / f"quick_report_{runner.session_id}.html"
    report_gen.generate(results_file, html_file)

    print(f"\nQuick benchmark complete!")
    print(f"Results: {results_file}")
    print(f"Report: {html_file}")


if __name__ == '__main__':
    main()
