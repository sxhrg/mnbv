#!/usr/bin/env python3
"""
基准测试结果对比工具
"""
import argparse
import json
from pathlib import Path
from typing import Dict, Any, List


def load_results(filepath: Path) -> Dict[str, Any]:
    """加载基准测试结果"""
    with open(filepath, 'r') as f:
        return json.load(f)


def compare_results(baseline: Dict[str, Any],
                   current: Dict[str, Any],
                   threshold: float = 0.1) -> List[Dict[str, Any]]:
    """
    对比两次基准测试结果

    Args:
        baseline: 基线结果
        current: 当前结果
        threshold: 性能回归阈值（默认10%）

    Returns:
        对比结果列表
    """
    comparisons = []

    # 创建基线结果字典
    baseline_dict = {
        r['name']: r for r in baseline['results']
        if r['status'] == 'success'
    }

    # 对比每个测试
    for current_result in current['results']:
        if current_result['status'] != 'success':
            continue

        name = current_result['name']
        if name not in baseline_dict:
            continue

        baseline_result = baseline_dict[name]

        # 计算性能变化
        baseline_time = baseline_result['stats']['mean']
        current_time = current_result['stats']['mean']
        speedup = baseline_time / current_time
        change_percent = (current_time - baseline_time) / baseline_time * 100

        # 判断是否回归
        is_regression = change_percent > threshold * 100

        comparisons.append({
            'name': name,
            'category': current_result['category'],
            'baseline_time': baseline_time,
            'current_time': current_time,
            'speedup': speedup,
            'change_percent': change_percent,
            'is_regression': is_regression,
        })

    return comparisons


def print_comparison(comparisons: List[Dict[str, Any]], threshold: float):
    """打印对比结果"""
    print(f"\n{'='*80}")
    print("Benchmark Comparison Results")
    print(f"{'='*80}\n")

    # 按变化百分比排序
    comparisons.sort(key=lambda x: x['change_percent'], reverse=True)

    # 统计
    total = len(comparisons)
    regressions = sum(1 for c in comparisons if c['is_regression'])
    improvements = sum(1 for c in comparisons if c['change_percent'] < -threshold * 100)

    print(f"Total tests: {total}")
    print(f"Regressions: {regressions}")
    print(f"Improvements: {improvements}")
    print(f"Threshold: {threshold*100:.1f}%\n")

    # 显示回归
    if regressions > 0:
        print(f"{'='*80}")
        print("PERFORMANCE REGRESSIONS:")
        print(f"{'='*80}")
        print(f"{'Test Name':<50} {'Change':>10} {'Speedup':>10}")
        print(f"{'-'*80}")

        for comp in comparisons:
            if comp['is_regression']:
                print(f"{comp['name']:<50} "
                      f"{comp['change_percent']:>9.2f}% "
                      f"{comp['speedup']:>9.2f}x")

    # 显示改进
    if improvements > 0:
        print(f"\n{'='*80}")
        print("PERFORMANCE IMPROVEMENTS:")
        print(f"{'='*80}")
        print(f"{'Test Name':<50} {'Change':>10} {'Speedup':>10}")
        print(f"{'-'*80}")

        for comp in comparisons:
            if comp['change_percent'] < -threshold * 100:
                print(f"{comp['name']:<50} "
                      f"{comp['change_percent']:>9.2f}% "
                      f"{comp['speedup']:>9.2f}x")

    # 显示最大变化
    print(f"\n{'='*80}")
    print("TOP 10 CHANGES:")
    print(f"{'='*80}")
    print(f"{'Test Name':<50} {'Change':>10} {'Speedup':>10}")
    print(f"{'-'*80}")

    for comp in comparisons[:10]:
        print(f"{comp['name']:<50} "
              f"{comp['change_percent']:>9.2f}% "
              f"{comp['speedup']:>9.2f}x")

    print(f"\n{'='*80}\n")


def save_comparison(comparisons: List[Dict[str, Any]], output_file: Path):
    """保存对比结果"""
    with open(output_file, 'w') as f:
        json.dump(comparisons, f, indent=2)
    print(f"Comparison saved to: {output_file}")


def main():
    parser = argparse.ArgumentParser(
        description='Compare benchmark results',
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""
Examples:
  # Compare two results
  python compare_results.py baseline.json current.json

  # Use custom threshold
  python compare_results.py baseline.json current.json --threshold 0.05

  # Save comparison to file
  python compare_results.py baseline.json current.json --output comparison.json
        """
    )

    parser.add_argument('baseline', type=Path,
                       help='Baseline results file')
    parser.add_argument('current', type=Path,
                       help='Current results file')
    parser.add_argument('--threshold', type=float, default=0.1,
                       help='Regression threshold (default: 0.1 = 10%%)')
    parser.add_argument('--output', type=Path,
                       help='Output file for comparison results')
    parser.add_argument('--fail-on-regression', action='store_true',
                       help='Exit with error code if regressions found')

    args = parser.parse_args()

    # 加载结果
    print(f"Loading baseline: {args.baseline}")
    baseline = load_results(args.baseline)

    print(f"Loading current: {args.current}")
    current = load_results(args.current)

    # 对比
    comparisons = compare_results(baseline, current, args.threshold)

    # 打印结果
    print_comparison(comparisons, args.threshold)

    # 保存结果
    if args.output:
        save_comparison(comparisons, args.output)

    # 检查回归
    if args.fail_on_regression:
        regressions = sum(1 for c in comparisons if c['is_regression'])
        if regressions > 0:
            print(f"ERROR: Found {regressions} performance regressions!")
            return 1

    return 0


if __name__ == '__main__':
    exit(main())
