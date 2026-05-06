"""
稀疏矩阵基准测试（SpMV、求解器）
"""
import numpy as np
from typing import List, Dict, Any
import scipy.sparse as sp
import scipy.sparse.linalg as spla


class SparseBenchmark:
    """稀疏矩阵基准测试"""

    def __init__(self):
        self.sizes = [1000, 5000, 10000, 20000]
        self.densities = [0.01, 0.001]  # 稀疏度

    def get_benchmarks(self) -> List[Dict[str, Any]]:
        """获取所有稀疏矩阵基准测试"""
        benchmarks = []

        # SpMV操作
        benchmarks.extend(self._spmv_benchmarks())

        # 稀疏求解器
        benchmarks.extend(self._solver_benchmarks())

        # 稀疏分解
        benchmarks.extend(self._decomposition_benchmarks())

        return benchmarks

    def _spmv_benchmarks(self) -> List[Dict[str, Any]]:
        """稀疏矩阵-向量乘法基准测试"""
        benchmarks = []

        for size in self.sizes:
            for density in self.densities:
                # CSR格式
                benchmarks.append({
                    'name': f'Sparse_SpMV_CSR_n{size}_d{density}',
                    'func': self._spmv_csr,
                    'args': [size, density],
                    'category': 'Sparse_SpMV',
                    'metadata': {
                        'size': size,
                        'density': density,
                        'format': 'CSR',
                    },
                })

                # CSC格式
                benchmarks.append({
                    'name': f'Sparse_SpMV_CSC_n{size}_d{density}',
                    'func': self._spmv_csc,
                    'args': [size, density],
                    'category': 'Sparse_SpMV',
                    'metadata': {
                        'size': size,
                        'density': density,
                        'format': 'CSC',
                    },
                })

        return benchmarks

    def _solver_benchmarks(self) -> List[Dict[str, Any]]:
        """稀疏求解器基准测试"""
        benchmarks = []

        for size in [1000, 5000, 10000]:
            density = 0.01

            # CG求解器
            benchmarks.append({
                'name': f'Sparse_CG_n{size}',
                'func': self._solve_cg,
                'args': [size, density],
                'category': 'Sparse_Solver',
                'metadata': {
                    'size': size,
                    'solver': 'CG',
                },
            })

            # GMRES求解器
            benchmarks.append({
                'name': f'Sparse_GMRES_n{size}',
                'func': self._solve_gmres,
                'args': [size, density],
                'category': 'Sparse_Solver',
                'metadata': {
                    'size': size,
                    'solver': 'GMRES',
                },
            })

            # BiCGSTAB求解器
            benchmarks.append({
                'name': f'Sparse_BiCGSTAB_n{size}',
                'func': self._solve_bicgstab,
                'args': [size, density],
                'category': 'Sparse_Solver',
                'metadata': {
                    'size': size,
                    'solver': 'BiCGSTAB',
                },
            })

        return benchmarks

    def _decomposition_benchmarks(self) -> List[Dict[str, Any]]:
        """稀疏分解基准测试"""
        benchmarks = []

        for size in [1000, 5000]:
            density = 0.01

            # LU分解
            benchmarks.append({
                'name': f'Sparse_LU_n{size}',
                'func': self._sparse_lu,
                'args': [size, density],
                'category': 'Sparse_Decomposition',
                'metadata': {
                    'size': size,
                    'operation': 'LU',
                },
            })

        return benchmarks

    # SpMV实现
    def _spmv_csr(self, n: int, density: float):
        """CSR格式SpMV"""
        A = sp.random(n, n, density=density, format='csr')
        x = np.random.randn(n)
        return A.dot(x)

    def _spmv_csc(self, n: int, density: float):
        """CSC格式SpMV"""
        A = sp.random(n, n, density=density, format='csc')
        x = np.random.randn(n)
        return A.dot(x)

    # 求解器实现
    def _solve_cg(self, n: int, density: float):
        """CG求解器"""
        A = sp.random(n, n, density=density, format='csr')
        A = A + A.T + sp.eye(n) * n  # Make SPD
        b = np.random.randn(n)
        return spla.cg(A, b, maxiter=100)

    def _solve_gmres(self, n: int, density: float):
        """GMRES求解器"""
        A = sp.random(n, n, density=density, format='csr')
        A = A + sp.eye(n) * n  # Make diagonally dominant
        b = np.random.randn(n)
        return spla.gmres(A, b, maxiter=100)

    def _solve_bicgstab(self, n: int, density: float):
        """BiCGSTAB求解器"""
        A = sp.random(n, n, density=density, format='csr')
        A = A + sp.eye(n) * n  # Make diagonally dominant
        b = np.random.randn(n)
        return spla.bicgstab(A, b, maxiter=100)

    # 分解实现
    def _sparse_lu(self, n: int, density: float):
        """稀疏LU分解"""
        A = sp.random(n, n, density=density, format='csc')
        A = A + sp.eye(n) * n  # Make non-singular
        return spla.splu(A)
