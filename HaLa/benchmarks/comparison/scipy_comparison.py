"""
与SciPy对比基准测试
"""
import numpy as np
from typing import List, Dict, Any
import scipy.linalg as la
import scipy.sparse as sp
import scipy.sparse.linalg as spla
import scipy.optimize as opt
import scipy.fft as fft


class SciPyComparison:
    """与SciPy对比基准测试"""

    def __init__(self):
        self.sizes = [100, 500, 1000]

    def get_benchmarks(self) -> List[Dict[str, Any]]:
        """获取所有SciPy对比基准测试"""
        benchmarks = []

        # 线性代数对比
        benchmarks.extend(self._linalg_benchmarks())

        # 稀疏矩阵对比
        benchmarks.extend(self._sparse_benchmarks())

        # 优化对比
        benchmarks.extend(self._optimize_benchmarks())

        # FFT对比
        benchmarks.extend(self._fft_benchmarks())

        return benchmarks

    def _linalg_benchmarks(self) -> List[Dict[str, Any]]:
        """线性代数对比基准测试"""
        benchmarks = []

        for size in self.sizes:
            # LU分解
            benchmarks.append({
                'name': f'SciPy_LU_n{size}',
                'func': self._scipy_lu,
                'args': [size],
                'category': 'Comparison_SciPy_Linalg',
                'metadata': {
                    'size': size,
                    'operation': 'LU',
                    'library': 'SciPy',
                },
            })

            # QR分解
            benchmarks.append({
                'name': f'SciPy_QR_n{size}',
                'func': self._scipy_qr,
                'args': [size],
                'category': 'Comparison_SciPy_Linalg',
                'metadata': {
                    'size': size,
                    'operation': 'QR',
                    'library': 'SciPy',
                },
            })

            # Cholesky分解
            benchmarks.append({
                'name': f'SciPy_Cholesky_n{size}',
                'func': self._scipy_cholesky,
                'args': [size],
                'category': 'Comparison_SciPy_Linalg',
                'metadata': {
                    'size': size,
                    'operation': 'Cholesky',
                    'library': 'SciPy',
                },
            })

        return benchmarks

    def _sparse_benchmarks(self) -> List[Dict[str, Any]]:
        """稀疏矩阵对比基准测试"""
        benchmarks = []

        for size in [1000, 5000]:
            # SpMV
            benchmarks.append({
                'name': f'SciPy_SpMV_n{size}',
                'func': self._scipy_spmv,
                'args': [size],
                'category': 'Comparison_SciPy_Sparse',
                'metadata': {
                    'size': size,
                    'operation': 'SpMV',
                    'library': 'SciPy',
                },
            })

            # CG求解器
            benchmarks.append({
                'name': f'SciPy_CG_n{size}',
                'func': self._scipy_cg,
                'args': [size],
                'category': 'Comparison_SciPy_Sparse',
                'metadata': {
                    'size': size,
                    'operation': 'CG',
                    'library': 'SciPy',
                },
            })

        return benchmarks

    def _optimize_benchmarks(self) -> List[Dict[str, Any]]:
        """优化对比基准测试"""
        benchmarks = []

        for dim in [10, 50, 100]:
            # BFGS
            benchmarks.append({
                'name': f'SciPy_BFGS_dim{dim}',
                'func': self._scipy_bfgs,
                'args': [dim],
                'category': 'Comparison_SciPy_Optimize',
                'metadata': {
                    'dimension': dim,
                    'method': 'BFGS',
                    'library': 'SciPy',
                },
            })

        return benchmarks

    def _fft_benchmarks(self) -> List[Dict[str, Any]]:
        """FFT对比基准测试"""
        benchmarks = []

        for size in [1024, 4096, 16384]:
            # 1D FFT
            benchmarks.append({
                'name': f'SciPy_FFT_1D_n{size}',
                'func': self._scipy_fft_1d,
                'args': [size],
                'category': 'Comparison_SciPy_FFT',
                'metadata': {
                    'size': size,
                    'operation': 'FFT_1D',
                    'library': 'SciPy',
                },
            })

        return benchmarks

    # 线性代数实现
    def _scipy_lu(self, n: int):
        """SciPy LU分解"""
        A = np.random.randn(n, n)
        return la.lu(A)

    def _scipy_qr(self, n: int):
        """SciPy QR分解"""
        A = np.random.randn(n, n)
        return la.qr(A)

    def _scipy_cholesky(self, n: int):
        """SciPy Cholesky分解"""
        A = np.random.randn(n, n)
        A = np.dot(A.T, A)
        return la.cholesky(A)

    # 稀疏矩阵实现
    def _scipy_spmv(self, n: int):
        """SciPy SpMV"""
        A = sp.random(n, n, density=0.01, format='csr')
        x = np.random.randn(n)
        return A.dot(x)

    def _scipy_cg(self, n: int):
        """SciPy CG求解器"""
        A = sp.random(n, n, density=0.01, format='csr')
        A = A + A.T + sp.eye(n) * n
        b = np.random.randn(n)
        return spla.cg(A, b, maxiter=100)

    # 优化实现
    def _scipy_bfgs(self, dim: int):
        """SciPy BFGS优化"""
        def rosenbrock(x):
            return np.sum(100.0 * (x[1:] - x[:-1]**2)**2 + (1 - x[:-1])**2)

        def rosenbrock_grad(x):
            grad = np.zeros_like(x)
            grad[:-1] = -400 * x[:-1] * (x[1:] - x[:-1]**2) - 2 * (1 - x[:-1])
            grad[1:] += 200 * (x[1:] - x[:-1]**2)
            return grad

        x0 = np.random.randn(dim)
        return opt.minimize(rosenbrock, x0, method='BFGS', jac=rosenbrock_grad)

    # FFT实现
    def _scipy_fft_1d(self, n: int):
        """SciPy 1D FFT"""
        x = np.random.randn(n)
        return fft.fft(x)
