#!/usr/bin/env python3
"""
HaLa性能基准测试主运行脚本
"""
import argparse
import sys
from pathlib import Path

# 添加项目路径
sys.path.insert(0, str(Path(__file__).parent.parent))

from benchmarks.utils.benchmark_runner import BenchmarkRunner
from benchmarks.utils.report_generator import ReportGenerator

# 导入所有基准测试
from benchmarks.core import (
    BLASBenchmark,
    LinalgBenchmark,
    SparseBenchmark,
    FFTBenchmark,
    OptimBenchmark,
)
from benchmarks.engineering import (
    CFDBenchmark,
    EMBenchmark,
    FEMBenchmark,
)
from benchmarks.parallel import (
    OpenMPBenchmark,
    CUDABenchmark,
    DistributedBenchmark,
)
from benchmarks.comparison import (
    NumPyComparison,
    SciPyComparison,
    MATLABComparison,
)


def run_all_benchmarks(args):
    """运行所有基准测试"""
    runner = BenchmarkRunner(output_dir=args.output_dir)

    all_benchmarks = []

    # 核心性能基准
    if args.core or args.all:
        print("\n=== Core Performance Benchmarks ===")
        if args.blas or args.all:
            all_benchmarks.extend(BLASBenchmark().get_benchmarks())
        if args.linalg or args.all:
            all_benchmarks.extend(LinalgBenchmark().get_benchmarks())
        if args.sparse or args.all:
            all_benchmarks.extend(SparseBenchmark().get_benchmarks())
        if args.fft or args.all:
            all_benchmarks.extend(FFTBenchmark().get_benchmarks())
        if args.optim or args.all:
            all_benchmarks.extend(OptimBenchmark().get_benchmarks())

    # 工程仿真基准
    if args.engineering or args.all:
        print("\n=== Engineering Simulation Benchmarks ===")
        if args.cfd or args.all:
            all_benchmarks.extend(CFDBenchmark().get_benchmarks())
        if args.em or args.all:
            all_benchmarks.extend(EMBenchmark().get_benchmarks())
        if args.fem or args.all:
            all_benchmarks.extend(FEMBenchmark().get_benchmarks())

    # 并行性能基准
    if args.parallel or args.all:
        print("\n=== Parallel Performance Benchmarks ===")
        if args.openmp or args.all:
            all_benchmarks.extend(OpenMPBenchmark().get_benchmarks())
        if args.cuda or args.all:
            all_benchmarks.extend(CUDABenchmark().get_benchmarks())
        if args.distributed or args.all:
            all_benchmarks.extend(DistributedBenchmark().get_benchmarks())

    # 对比基准
    if args.comparison or args.all:
        print("\n=== Comparison Benchmarks ===")
        if args.numpy or args.all:
            all_benchmarks.extend(NumPyComparison().get_benchmarks())
        if args.scipy or args.all:
            all_benchmarks.extend(SciPyComparison().get_benchmarks())
        if args.matlab or args.all:
            all_benchmarks.extend(MATLABComparison().get_benchmarks())

    # 运行基准测试
    if not all_benchmarks:
        print("No benchmarks selected. Use --all or specify categories.")
        return

    runner.run_suite(all_benchmarks)

    # 保存结果
    results_file = runner.save_results()

    # 打印摘要
    runner.print_summary()

    # 生成HTML报告
    if args.html:
        report_gen = ReportGenerator()
        html_file = Path(args.output_dir) / f"report_{runner.session_id}.html"
        report_gen.generate(results_file, html_file)


def main():
    parser = argparse.ArgumentParser(
        description='HaLa Performance Benchmark Suite',
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""
Examples:
  # Run all benchmarks
  python run_benchmarks.py --all

  # Run only core benchmarks
  python run_benchmarks.py --core

  # Run specific benchmarks
  python run_benchmarks.py --blas --linalg --fft

  # Run with HTML report
  python run_benchmarks.py --all --html

  # Specify output directory
  python run_benchmarks.py --all --output-dir ./my_results
        """
    )

    # 输出选项
    parser.add_argument('--output-dir', default='benchmark_results',
                       help='Output directory for results')
    parser.add_argument('--html', action='store_true',
                       help='Generate HTML report')

    # 基准测试类别
    parser.add_argument('--all', action='store_true',
                       help='Run all benchmarks')

    # 核心性能基准
    core_group = parser.add_argument_group('Core Performance Benchmarks')
    core_group.add_argument('--core', action='store_true',
                           help='Run all core benchmarks')
    core_group.add_argument('--blas', action='store_true',
                           help='Run BLAS benchmarks')
    core_group.add_argument('--linalg', action='store_true',
                           help='Run linear algebra benchmarks')
    core_group.add_argument('--sparse', action='store_true',
                           help='Run sparse matrix benchmarks')
    core_group.add_argument('--fft', action='store_true',
                           help='Run FFT benchmarks')
    core_group.add_argument('--optim', action='store_true',
                           help='Run optimization benchmarks')

    # 工程仿真基准
    eng_group = parser.add_argument_group('Engineering Simulation Benchmarks')
    eng_group.add_argument('--engineering', action='store_true',
                          help='Run all engineering benchmarks')
    eng_group.add_argument('--cfd', action='store_true',
                          help='Run CFD benchmarks')
    eng_group.add_argument('--em', action='store_true',
                          help='Run electromagnetic benchmarks')
    eng_group.add_argument('--fem', action='store_true',
                          help='Run FEM benchmarks')

    # 并行性能基准
    par_group = parser.add_argument_group('Parallel Performance Benchmarks')
    par_group.add_argument('--parallel', action='store_true',
                          help='Run all parallel benchmarks')
    par_group.add_argument('--openmp', action='store_true',
                          help='Run OpenMP benchmarks')
    par_group.add_argument('--cuda', action='store_true',
                          help='Run CUDA benchmarks')
    par_group.add_argument('--distributed', action='store_true',
                          help='Run distributed benchmarks')

    # 对比基准
    comp_group = parser.add_argument_group('Comparison Benchmarks')
    comp_group.add_argument('--comparison', action='store_true',
                           help='Run all comparison benchmarks')
    comp_group.add_argument('--numpy', action='store_true',
                           help='Run NumPy comparison')
    comp_group.add_argument('--scipy', action='store_true',
                           help='Run SciPy comparison')
    comp_group.add_argument('--matlab', action='store_true',
                           help='Run MATLAB comparison')

    args = parser.parse_args()

    # 如果没有指定任何选项，显示帮助
    if len(sys.argv) == 1:
        parser.print_help()
        sys.exit(1)

    run_all_benchmarks(args)


if __name__ == '__main__':
    main()
