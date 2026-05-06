#!/usr/bin/env python3
"""
HaLa性能基准测试工具
"""

import argparse
import json
import subprocess
import sys
import time
from pathlib import Path


def run_benchmark(executable, output_file=None):
    """运行性能基准测试"""
    if not Path(executable).exists():
        print(f"Error: Benchmark executable '{executable}' not found")
        return None

    print(f"Running benchmark: {executable}")
    start_time = time.time()

    result = subprocess.run(
        [executable],
        capture_output=True,
        text=True
    )

    elapsed_time = time.time() - start_time

    if result.returncode != 0:
        print(f"Error running benchmark: {result.stderr}")
        return None

    print(result.stdout)

    benchmark_result = {
        "executable": str(executable),
        "elapsed_time": elapsed_time,
        "returncode": result.returncode,
        "stdout": result.stdout,
        "stderr": result.stderr
    }

    if output_file:
        output_path = Path(output_file)
        output_path.parent.mkdir(parents=True, exist_ok=True)
        with open(output_path, 'w') as f:
            json.dump(benchmark_result, f, indent=2)
        print(f"Benchmark results saved to: {output_file}")

    return benchmark_result


def compare_benchmarks(baseline_file, current_file, threshold=0.1):
    """比较两次基准测试结果"""
    baseline_path = Path(baseline_file)
    current_path = Path(current_file)

    if not baseline_path.exists():
        print(f"Error: Baseline file '{baseline_file}' not found")
        return False

    if not current_path.exists():
        print(f"Error: Current file '{current_file}' not found")
        return False

    with open(baseline_path) as f:
        baseline = json.load(f)

    with open(current_path) as f:
        current = json.load(f)

    baseline_time = baseline.get("elapsed_time", 0)
    current_time = current.get("elapsed_time", 0)

    if baseline_time == 0:
        print("Error: Invalid baseline time")
        return False

    diff = current_time - baseline_time
    diff_percent = (diff / baseline_time) * 100

    print(f"\nBenchmark Comparison:")
    print(f"  Baseline: {baseline_time:.3f}s")
    print(f"  Current:  {current_time:.3f}s")
    print(f"  Diff:     {diff:+.3f}s ({diff_percent:+.1f}%)")

    if abs(diff_percent) > threshold * 100:
        if diff_percent > 0:
            print(f"\nWarning: Performance regression detected! ({diff_percent:+.1f}%)")
            return False
        else:
            print(f"\nPerformance improvement detected! ({diff_percent:+.1f}%)")

    return True


def main():
    parser = argparse.ArgumentParser(description="HaLa性能基准测试工具")
    parser.add_argument(
        "action",
        choices=["run", "compare"],
        help="操作类型"
    )
    parser.add_argument(
        "--executable",
        help="基准测试可执行文件"
    )
    parser.add_argument(
        "--output",
        help="输出文件"
    )
    parser.add_argument(
        "--baseline",
        help="基准测试结果文件"
    )
    parser.add_argument(
        "--current",
        help="当前测试结果文件"
    )
    parser.add_argument(
        "--threshold",
        type=float,
        default=0.1,
        help="性能回归阈值 (默认: 0.1 = 10%%)"
    )

    args = parser.parse_args()

    if args.action == "run":
        if not args.executable:
            print("Error: --executable is required for run action")
            sys.exit(1)

        result = run_benchmark(args.executable, args.output)
        if result is None:
            sys.exit(1)

    elif args.action == "compare":
        if not args.baseline or not args.current:
            print("Error: --baseline and --current are required for compare action")
            sys.exit(1)

        if not compare_benchmarks(args.baseline, args.current, args.threshold):
            sys.exit(1)


if __name__ == "__main__":
    main()
