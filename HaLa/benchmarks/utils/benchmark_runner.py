"""
基准测试运行器
"""
import json
import time
from pathlib import Path
from typing import Dict, Any, List, Optional, Callable
from datetime import datetime
import traceback

from .timer import BenchmarkTimer
from .system_info import get_system_info


class BenchmarkRunner:
    """基准测试运行器"""

    def __init__(self, output_dir: str = "benchmark_results"):
        self.output_dir = Path(output_dir)
        self.output_dir.mkdir(parents=True, exist_ok=True)
        self.results: List[Dict[str, Any]] = []
        self.system_info = get_system_info()
        self.session_id = datetime.now().strftime("%Y%m%d_%H%M%S")

    def run_benchmark(self,
                     name: str,
                     func: Callable,
                     *args,
                     warmup: int = 3,
                     repeat: int = 10,
                     category: str = "general",
                     metadata: Optional[Dict[str, Any]] = None,
                     **kwargs) -> Dict[str, Any]:
        """
        运行单个基准测试

        Args:
            name: 基准测试名称
            func: 要测试的函数
            *args: 函数参数
            warmup: 预热次数
            repeat: 重复次数
            category: 测试类别
            metadata: 额外的元数据
            **kwargs: 函数关键字参数

        Returns:
            测试结果字典
        """
        print(f"Running benchmark: {name}...", end=" ", flush=True)

        timer = BenchmarkTimer(warmup=warmup, repeat=repeat)

        try:
            stats = timer.run(func, *args, **kwargs)
            status = "success"
            error = None
            print(f"✓ ({stats['mean']*1000:.2f}ms)")
        except Exception as e:
            stats = {}
            status = "failed"
            error = {
                'type': type(e).__name__,
                'message': str(e),
                'traceback': traceback.format_exc(),
            }
            print(f"✗ ({error['type']})")

        result = {
            'name': name,
            'category': category,
            'timestamp': datetime.now().isoformat(),
            'status': status,
            'stats': stats,
            'error': error,
            'metadata': metadata or {},
        }

        self.results.append(result)
        return result

    def run_suite(self, benchmarks: List[Dict[str, Any]]) -> List[Dict[str, Any]]:
        """
        运行一组基准测试

        Args:
            benchmarks: 基准测试列表，每个元素是包含测试信息的字典

        Returns:
            所有测试结果的列表
        """
        print(f"\n{'='*60}")
        print(f"Running benchmark suite: {len(benchmarks)} tests")
        print(f"{'='*60}\n")

        suite_results = []
        for bench in benchmarks:
            result = self.run_benchmark(
                name=bench['name'],
                func=bench['func'],
                *bench.get('args', []),
                warmup=bench.get('warmup', 3),
                repeat=bench.get('repeat', 10),
                category=bench.get('category', 'general'),
                metadata=bench.get('metadata', {}),
                **bench.get('kwargs', {})
            )
            suite_results.append(result)

        return suite_results

    def save_results(self, filename: Optional[str] = None):
        """保存测试结果到JSON文件"""
        if filename is None:
            filename = f"benchmark_{self.session_id}.json"

        output_path = self.output_dir / filename

        data = {
            'session_id': self.session_id,
            'timestamp': datetime.now().isoformat(),
            'system_info': self.system_info,
            'results': self.results,
            'summary': self._compute_summary(),
        }

        with open(output_path, 'w') as f:
            json.dump(data, f, indent=2)

        print(f"\nResults saved to: {output_path}")
        return output_path

    def _compute_summary(self) -> Dict[str, Any]:
        """计算测试摘要"""
        total = len(self.results)
        success = sum(1 for r in self.results if r['status'] == 'success')
        failed = total - success

        categories = {}
        for result in self.results:
            cat = result['category']
            if cat not in categories:
                categories[cat] = {'total': 0, 'success': 0, 'failed': 0}
            categories[cat]['total'] += 1
            if result['status'] == 'success':
                categories[cat]['success'] += 1
            else:
                categories[cat]['failed'] += 1

        return {
            'total': total,
            'success': success,
            'failed': failed,
            'success_rate': success / total if total > 0 else 0,
            'categories': categories,
        }

    def print_summary(self):
        """打印测试摘要"""
        summary = self._compute_summary()

        print(f"\n{'='*60}")
        print("Benchmark Summary")
        print(f"{'='*60}")
        print(f"Total tests: {summary['total']}")
        print(f"Success: {summary['success']}")
        print(f"Failed: {summary['failed']}")
        print(f"Success rate: {summary['success_rate']*100:.1f}%")

        print(f"\nBy category:")
        for cat, stats in summary['categories'].items():
            print(f"  {cat}: {stats['success']}/{stats['total']} passed")

        # 显示最慢的测试
        successful = [r for r in self.results if r['status'] == 'success']
        if successful:
            print(f"\nSlowest tests:")
            sorted_results = sorted(successful,
                                  key=lambda x: x['stats']['mean'],
                                  reverse=True)
            for i, result in enumerate(sorted_results[:5], 1):
                mean_ms = result['stats']['mean'] * 1000
                print(f"  {i}. {result['name']}: {mean_ms:.2f}ms")

        print(f"{'='*60}\n")
