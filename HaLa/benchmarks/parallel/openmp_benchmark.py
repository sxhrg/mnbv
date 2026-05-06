"""
OpenMP扩展性测试
"""
import numpy as np
from typing import List, Dict, Any
import os


class OpenMPBenchmark:
    """OpenMP扩展性基准测试"""

    def __init__(self):
        self.sizes = [1000, 5000, 10000]
        self.thread_counts = [1, 2, 4, 8]

    def get_benchmarks(self) -> List[Dict[str, Any]]:
        """获取所有OpenMP基准测试"""
        benchmarks = []

        # 矩阵乘法扩展性
        benchmarks.extend(self._matmul_scaling_benchmarks())

        # 向量操作扩展性
        benchmarks.extend(self._vector_scaling_benchmarks())

        # 归约操作扩展性
        benchmarks.extend(self._reduction_scaling_benchmarks())

        return benchmarks

    def _matmul_scaling_benchmarks(self) -> List[Dict[str, Any]]:
        """矩阵乘法扩展性基准测试"""
        benchmarks = []

        for size in self.sizes:
            for threads in self.thread_counts:
                benchmarks.append({
                    'name': f'OpenMP_MatMul_n{size}_t{threads}',
                    'func': self._matmul_parallel,
                    'args': [size, threads],
                    'category': 'OpenMP_MatMul',
                    'metadata': {
                        'size': size,
                        'threads': threads,
                    },
                })

        return benchmarks

    def _vector_scaling_benchmarks(self) -> List[Dict[str, Any]]:
        """向量操作扩展性基准测试"""
        benchmarks = []

        for size in [10000, 50000, 100000]:
            for threads in self.thread_counts:
                benchmarks.append({
                    'name': f'OpenMP_VectorAdd_n{size}_t{threads}',
                    'func': self._vector_add_parallel,
                    'args': [size, threads],
                    'category': 'OpenMP_Vector',
                    'metadata': {
                        'size': size,
                        'threads': threads,
                    },
                })

        return benchmarks

    def _reduction_scaling_benchmarks(self) -> List[Dict[str, Any]]:
        """归约操作扩展性基准测试"""
        benchmarks = []

        for size in [10000, 50000, 100000]:
            for threads in self.thread_counts:
                benchmarks.append({
                    'name': f'OpenMP_Reduction_n{size}_t{threads}',
                    'func': self._reduction_parallel,
                    'args': [size, threads],
                    'category': 'OpenMP_Reduction',
                    'metadata': {
                        'size': size,
                        'threads': threads,
                    },
                })

        return benchmarks

    # 实现
    def _matmul_parallel(self, n: int, threads: int):
        """并行矩阵乘法"""
        # 设置线程数
        old_threads = os.environ.get('OMP_NUM_THREADS', None)
        os.environ['OMP_NUM_THREADS'] = str(threads)

        try:
            A = np.random.randn(n, n)
            B = np.random.randn(n, n)
            C = np.dot(A, B)
            return C
        finally:
            if old_threads is not None:
                os.environ['OMP_NUM_THREADS'] = old_threads
            else:
                os.environ.pop('OMP_NUM_THREADS', None)

    def _vector_add_parallel(self, n: int, threads: int):
        """并行向量加法"""
        old_threads = os.environ.get('OMP_NUM_THREADS', None)
        os.environ['OMP_NUM_THREADS'] = str(threads)

        try:
            a = np.random.randn(n)
            b = np.random.randn(n)
            c = a + b
            return c
        finally:
            if old_threads is not None:
                os.environ['OMP_NUM_THREADS'] = old_threads
            else:
                os.environ.pop('OMP_NUM_THREADS', None)

    def _reduction_parallel(self, n: int, threads: int):
        """并行归约操作"""
        old_threads = os.environ.get('OMP_NUM_THREADS', None)
        os.environ['OMP_NUM_THREADS'] = str(threads)

        try:
            a = np.random.randn(n)
            result = np.sum(a)
            return result
        finally:
            if old_threads is not None:
                os.environ['OMP_NUM_THREADS'] = old_threads
            else:
                os.environ.pop('OMP_NUM_THREADS', None)
