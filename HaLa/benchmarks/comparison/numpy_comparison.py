"""
与NumPy对比基准测试
"""
import numpy as np
from typing import List, Dict, Any


class NumPyComparison:
    """与NumPy对比基准测试"""

    def __init__(self):
        self.sizes = [100, 500, 1000, 2000]

    def get_benchmarks(self) -> List[Dict[str, Any]]:
        """获取所有NumPy对比基准测试"""
        benchmarks = []

        # 基础操作对比
        benchmarks.extend(self._basic_ops_benchmarks())

        # 线性代数对比
        benchmarks.extend(self._linalg_benchmarks())

        # 统计操作对比
        benchmarks.extend(self._stats_benchmarks())

        return benchmarks

    def _basic_ops_benchmarks(self) -> List[Dict[str, Any]]:
        """基础操作对比基准测试"""
        benchmarks = []

        for size in self.sizes:
            # 矩阵乘法
            benchmarks.append({
                'name': f'NumPy_MatMul_n{size}',
                'func': self._numpy_matmul,
                'args': [size],
                'category': 'Comparison_NumPy_Basic',
                'metadata': {
                    'size': size,
                    'operation': 'matmul',
                    'library': 'NumPy',
                },
            })

            # 元素级操作
            benchmarks.append({
                'name': f'NumPy_ElementWise_n{size}',
                'func': self._numpy_elementwise,
                'args': [size],
                'category': 'Comparison_NumPy_Basic',
                'metadata': {
                    'size': size,
                    'operation': 'elementwise',
                    'library': 'NumPy',
                },
            })

            # 归约操作
            benchmarks.append({
                'name': f'NumPy_Reduction_n{size}',
                'func': self._numpy_reduction,
                'args': [size],
                'category': 'Comparison_NumPy_Basic',
                'metadata': {
                    'size': size,
                    'operation': 'reduction',
                    'library': 'NumPy',
                },
            })

        return benchmarks

    def _linalg_benchmarks(self) -> List[Dict[str, Any]]:
        """线性代数对比基准测试"""
        benchmarks = []

        for size in self.sizes:
            # SVD
            benchmarks.append({
                'name': f'NumPy_SVD_n{size}',
                'func': self._numpy_svd,
                'args': [size],
                'category': 'Comparison_NumPy_Linalg',
                'metadata': {
                    'size': size,
                    'operation': 'SVD',
                    'library': 'NumPy',
                },
            })

            # 特征值
            benchmarks.append({
                'name': f'NumPy_Eig_n{size}',
                'func': self._numpy_eig,
                'args': [size],
                'category': 'Comparison_NumPy_Linalg',
                'metadata': {
                    'size': size,
                    'operation': 'eigenvalue',
                    'library': 'NumPy',
                },
            })

            # 求解线性系统
            benchmarks.append({
                'name': f'NumPy_Solve_n{size}',
                'func': self._numpy_solve,
                'args': [size],
                'category': 'Comparison_NumPy_Linalg',
                'metadata': {
                    'size': size,
                    'operation': 'solve',
                    'library': 'NumPy',
                },
            })

        return benchmarks

    def _stats_benchmarks(self) -> List[Dict[str, Any]]:
        """统计操作对比基准测试"""
        benchmarks = []

        for size in self.sizes:
            # 均值和标准差
            benchmarks.append({
                'name': f'NumPy_Stats_n{size}',
                'func': self._numpy_stats,
                'args': [size],
                'category': 'Comparison_NumPy_Stats',
                'metadata': {
                    'size': size,
                    'operation': 'statistics',
                    'library': 'NumPy',
                },
            })

        return benchmarks

    # 基础操作实现
    def _numpy_matmul(self, n: int):
        """NumPy矩阵乘法"""
        A = np.random.randn(n, n)
        B = np.random.randn(n, n)
        return np.dot(A, B)

    def _numpy_elementwise(self, n: int):
        """NumPy元素级操作"""
        A = np.random.randn(n, n)
        B = np.random.randn(n, n)
        return np.sin(A) * np.cos(B) + np.exp(-A**2)

    def _numpy_reduction(self, n: int):
        """NumPy归约操作"""
        A = np.random.randn(n, n)
        return np.sum(A), np.mean(A), np.std(A)

    # 线性代数实现
    def _numpy_svd(self, n: int):
        """NumPy SVD"""
        A = np.random.randn(n, n)
        return np.linalg.svd(A)

    def _numpy_eig(self, n: int):
        """NumPy特征值"""
        A = np.random.randn(n, n)
        return np.linalg.eig(A)

    def _numpy_solve(self, n: int):
        """NumPy求解线性系统"""
        A = np.random.randn(n, n)
        b = np.random.randn(n)
        return np.linalg.solve(A, b)

    # 统计操作实现
    def _numpy_stats(self, n: int):
        """NumPy统计操作"""
        A = np.random.randn(n, n)
        return {
            'mean': np.mean(A),
            'std': np.std(A),
            'var': np.var(A),
            'min': np.min(A),
            'max': np.max(A),
            'median': np.median(A),
        }
