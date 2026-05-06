"""
线性代数基准测试（分解、求解）
"""
import numpy as np
from typing import List, Dict, Any
import scipy.linalg as la


class LinalgBenchmark:
    """线性代数基准测试"""

    def __init__(self):
        self.sizes = [100, 500, 1000, 2000]

    def get_benchmarks(self) -> List[Dict[str, Any]]:
        """获取所有线性代数基准测试"""
        benchmarks = []

        # 矩阵分解
        benchmarks.extend(self._decomposition_benchmarks())

        # 线性系统求解
        benchmarks.extend(self._solve_benchmarks())

        # 特征值问题
        benchmarks.extend(self._eigenvalue_benchmarks())

        return benchmarks

    def _decomposition_benchmarks(self) -> List[Dict[str, Any]]:
        """矩阵分解基准测试"""
        benchmarks = []

        for size in self.sizes:
            # LU分解
            benchmarks.append({
                'name': f'Linalg_LU_n{size}',
                'func': self._lu_decomposition,
                'args': [size],
                'category': 'Linalg_Decomposition',
                'metadata': {'size': size, 'operation': 'LU'},
            })

            # QR分解
            benchmarks.append({
                'name': f'Linalg_QR_n{size}',
                'func': self._qr_decomposition,
                'args': [size],
                'category': 'Linalg_Decomposition',
                'metadata': {'size': size, 'operation': 'QR'},
            })

            # Cholesky分解
            benchmarks.append({
                'name': f'Linalg_Cholesky_n{size}',
                'func': self._cholesky_decomposition,
                'args': [size],
                'category': 'Linalg_Decomposition',
                'metadata': {'size': size, 'operation': 'Cholesky'},
            })

            # SVD分解
            benchmarks.append({
                'name': f'Linalg_SVD_n{size}',
                'func': self._svd_decomposition,
                'args': [size],
                'category': 'Linalg_Decomposition',
                'metadata': {'size': size, 'operation': 'SVD'},
            })

        return benchmarks

    def _solve_benchmarks(self) -> List[Dict[str, Any]]:
        """线性系统求解基准测试"""
        benchmarks = []

        for size in self.sizes:
            # 一般线性系统
            benchmarks.append({
                'name': f'Linalg_Solve_n{size}',
                'func': self._solve_general,
                'args': [size],
                'category': 'Linalg_Solve',
                'metadata': {'size': size, 'operation': 'solve'},
            })

            # 对称正定系统
            benchmarks.append({
                'name': f'Linalg_Solve_SPD_n{size}',
                'func': self._solve_spd,
                'args': [size],
                'category': 'Linalg_Solve',
                'metadata': {'size': size, 'operation': 'solve_spd'},
            })

            # 最小二乘
            benchmarks.append({
                'name': f'Linalg_LeastSquares_n{size}',
                'func': self._least_squares,
                'args': [size],
                'category': 'Linalg_Solve',
                'metadata': {'size': size, 'operation': 'lstsq'},
            })

        return benchmarks

    def _eigenvalue_benchmarks(self) -> List[Dict[str, Any]]:
        """特征值问题基准测试"""
        benchmarks = []

        for size in self.sizes:
            # 一般特征值问题
            benchmarks.append({
                'name': f'Linalg_Eig_n{size}',
                'func': self._eigenvalue,
                'args': [size],
                'category': 'Linalg_Eigenvalue',
                'metadata': {'size': size, 'operation': 'eig'},
            })

            # 对称特征值问题
            benchmarks.append({
                'name': f'Linalg_Eigh_n{size}',
                'func': self._eigenvalue_symmetric,
                'args': [size],
                'category': 'Linalg_Eigenvalue',
                'metadata': {'size': size, 'operation': 'eigh'},
            })

        return benchmarks

    # 分解实现
    def _lu_decomposition(self, n: int):
        """LU分解"""
        A = np.random.randn(n, n)
        return la.lu(A)

    def _qr_decomposition(self, n: int):
        """QR分解"""
        A = np.random.randn(n, n)
        return la.qr(A)

    def _cholesky_decomposition(self, n: int):
        """Cholesky分解"""
        A = np.random.randn(n, n)
        A = np.dot(A.T, A)  # Make positive definite
        return la.cholesky(A)

    def _svd_decomposition(self, n: int):
        """SVD分解"""
        A = np.random.randn(n, n)
        return la.svd(A)

    # 求解实现
    def _solve_general(self, n: int):
        """一般线性系统求解"""
        A = np.random.randn(n, n)
        b = np.random.randn(n)
        return la.solve(A, b)

    def _solve_spd(self, n: int):
        """对称正定系统求解"""
        A = np.random.randn(n, n)
        A = np.dot(A.T, A)  # Make positive definite
        b = np.random.randn(n)
        return la.solve(A, b, assume_a='pos')

    def _least_squares(self, n: int):
        """最小二乘"""
        A = np.random.randn(n, n // 2)
        b = np.random.randn(n)
        return la.lstsq(A, b)

    # 特征值实现
    def _eigenvalue(self, n: int):
        """一般特征值问题"""
        A = np.random.randn(n, n)
        return la.eig(A)

    def _eigenvalue_symmetric(self, n: int):
        """对称特征值问题"""
        A = np.random.randn(n, n)
        A = (A + A.T) / 2  # Make symmetric
        return la.eigh(A)
