"""
BLAS操作基准测试 (Level 1/2/3)
"""
import numpy as np
from typing import List, Dict, Any


class BLASBenchmark:
    """BLAS操作基准测试"""

    def __init__(self):
        self.sizes = [100, 500, 1000, 2000, 5000]

    def get_benchmarks(self) -> List[Dict[str, Any]]:
        """获取所有BLAS基准测试"""
        benchmarks = []

        # Level 1: Vector operations
        benchmarks.extend(self._level1_benchmarks())

        # Level 2: Matrix-vector operations
        benchmarks.extend(self._level2_benchmarks())

        # Level 3: Matrix-matrix operations
        benchmarks.extend(self._level3_benchmarks())

        return benchmarks

    def _level1_benchmarks(self) -> List[Dict[str, Any]]:
        """BLAS Level 1: 向量操作"""
        benchmarks = []

        for size in self.sizes:
            # AXPY: y = a*x + y
            benchmarks.append({
                'name': f'BLAS1_AXPY_n{size}',
                'func': self._axpy,
                'args': [size],
                'category': 'BLAS_Level1',
                'metadata': {'size': size, 'operation': 'axpy'},
            })

            # DOT: x^T * y
            benchmarks.append({
                'name': f'BLAS1_DOT_n{size}',
                'func': self._dot,
                'args': [size],
                'category': 'BLAS_Level1',
                'metadata': {'size': size, 'operation': 'dot'},
            })

            # NRM2: ||x||_2
            benchmarks.append({
                'name': f'BLAS1_NRM2_n{size}',
                'func': self._nrm2,
                'args': [size],
                'category': 'BLAS_Level1',
                'metadata': {'size': size, 'operation': 'nrm2'},
            })

        return benchmarks

    def _level2_benchmarks(self) -> List[Dict[str, Any]]:
        """BLAS Level 2: 矩阵-向量操作"""
        benchmarks = []

        for size in self.sizes:
            # GEMV: y = alpha*A*x + beta*y
            benchmarks.append({
                'name': f'BLAS2_GEMV_n{size}',
                'func': self._gemv,
                'args': [size],
                'category': 'BLAS_Level2',
                'metadata': {'size': size, 'operation': 'gemv'},
            })

            # GER: A = alpha*x*y^T + A
            benchmarks.append({
                'name': f'BLAS2_GER_n{size}',
                'func': self._ger,
                'args': [size],
                'category': 'BLAS_Level2',
                'metadata': {'size': size, 'operation': 'ger'},
            })

        return benchmarks

    def _level3_benchmarks(self) -> List[Dict[str, Any]]:
        """BLAS Level 3: 矩阵-矩阵操作"""
        benchmarks = []

        for size in self.sizes:
            # GEMM: C = alpha*A*B + beta*C
            benchmarks.append({
                'name': f'BLAS3_GEMM_n{size}',
                'func': self._gemm,
                'args': [size],
                'category': 'BLAS_Level3',
                'metadata': {'size': size, 'operation': 'gemm'},
            })

            # SYMM: C = alpha*A*B + beta*C (A symmetric)
            benchmarks.append({
                'name': f'BLAS3_SYMM_n{size}',
                'func': self._symm,
                'args': [size],
                'category': 'BLAS_Level3',
                'metadata': {'size': size, 'operation': 'symm'},
            })

        return benchmarks

    # Level 1 implementations
    def _axpy(self, n: int):
        """AXPY: y = a*x + y"""
        x = np.random.randn(n)
        y = np.random.randn(n)
        a = 2.5
        return a * x + y

    def _dot(self, n: int):
        """DOT: x^T * y"""
        x = np.random.randn(n)
        y = np.random.randn(n)
        return np.dot(x, y)

    def _nrm2(self, n: int):
        """NRM2: ||x||_2"""
        x = np.random.randn(n)
        return np.linalg.norm(x)

    # Level 2 implementations
    def _gemv(self, n: int):
        """GEMV: y = alpha*A*x + beta*y"""
        A = np.random.randn(n, n)
        x = np.random.randn(n)
        y = np.random.randn(n)
        alpha, beta = 1.5, 0.5
        return alpha * np.dot(A, x) + beta * y

    def _ger(self, n: int):
        """GER: A = alpha*x*y^T + A"""
        A = np.random.randn(n, n)
        x = np.random.randn(n)
        y = np.random.randn(n)
        alpha = 1.5
        return alpha * np.outer(x, y) + A

    # Level 3 implementations
    def _gemm(self, n: int):
        """GEMM: C = alpha*A*B + beta*C"""
        A = np.random.randn(n, n)
        B = np.random.randn(n, n)
        C = np.random.randn(n, n)
        alpha, beta = 1.0, 0.0
        return alpha * np.dot(A, B) + beta * C

    def _symm(self, n: int):
        """SYMM: C = alpha*A*B + beta*C (A symmetric)"""
        A = np.random.randn(n, n)
        A = (A + A.T) / 2  # Make symmetric
        B = np.random.randn(n, n)
        C = np.random.randn(n, n)
        alpha, beta = 1.0, 0.0
        return alpha * np.dot(A, B) + beta * C
