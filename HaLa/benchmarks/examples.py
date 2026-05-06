"""
示例：如何使用基准测试API
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent.parent))

from benchmarks.utils.benchmark_runner import BenchmarkRunner
from benchmarks.utils.timer import benchmark, BenchmarkTimer
import numpy as np


# 示例1: 使用装饰器
@benchmark(warmup=3, repeat=10)
def my_matrix_multiply(n):
    """自定义矩阵乘法"""
    A = np.random.randn(n, n)
    B = np.random.randn(n, n)
    return np.dot(A, B)


# 示例2: 使用BenchmarkTimer
def example_timer():
    """使用BenchmarkTimer的示例"""
    timer = BenchmarkTimer(warmup=3, repeat=10)

    def my_function(n):
        A = np.random.randn(n, n)
        return np.linalg.svd(A)

    result = timer.run(my_function, 100)
    print(f"Mean time: {result['mean']*1000:.2f}ms")
    print(f"Std dev: {result['std']*1000:.2f}ms")


# 示例3: 使用BenchmarkRunner
def example_runner():
    """使用BenchmarkRunner的示例"""
    runner = BenchmarkRunner(output_dir='my_benchmarks')

    # 定义测试函数
    def test_matmul(n):
        A = np.random.randn(n, n)
        B = np.random.randn(n, n)
        return np.dot(A, B)

    def test_svd(n):
        A = np.random.randn(n, n)
        return np.linalg.svd(A)

    # 运行基准测试
    runner.run_benchmark(
        name='MatMul_1000',
        func=test_matmul,
        args=[1000],
        category='MyTests',
        metadata={'size': 1000}
    )

    runner.run_benchmark(
        name='SVD_1000',
        func=test_svd,
        args=[1000],
        category='MyTests',
        metadata={'size': 1000}
    )

    # 保存结果
    runner.save_results()
    runner.print_summary()


# 示例4: 运行一组基准测试
def example_suite():
    """运行一组基准测试的示例"""
    runner = BenchmarkRunner(output_dir='my_benchmarks')

    # 定义基准测试套件
    benchmarks = []
    for size in [100, 500, 1000]:
        benchmarks.append({
            'name': f'MatMul_{size}',
            'func': lambda n: np.dot(np.random.randn(n, n), np.random.randn(n, n)),
            'args': [size],
            'category': 'MatrixOps',
            'metadata': {'size': size},
        })

    # 运行套件
    runner.run_suite(benchmarks)
    runner.save_results()
    runner.print_summary()


if __name__ == '__main__':
    print("Example 1: Using decorator")
    result = my_matrix_multiply(100)
    print(f"Mean time: {result['mean']*1000:.2f}ms\n")

    print("Example 2: Using BenchmarkTimer")
    example_timer()
    print()

    print("Example 3: Using BenchmarkRunner")
    example_runner()
    print()

    print("Example 4: Running a suite")
    example_suite()
