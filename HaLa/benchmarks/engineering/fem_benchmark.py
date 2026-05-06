"""
FEM基准测试（标准网格）
"""
import numpy as np
from typing import List, Dict, Any
import scipy.sparse as sp
import scipy.sparse.linalg as spla


class FEMBenchmark:
    """FEM基准测试"""

    def __init__(self):
        self.mesh_sizes = [32, 64, 128]

    def get_benchmarks(self) -> List[Dict[str, Any]]:
        """获取所有FEM基准测试"""
        benchmarks = []

        # 1D FEM
        benchmarks.extend(self._fem_1d_benchmarks())

        # 2D FEM
        benchmarks.extend(self._fem_2d_benchmarks())

        # 装配过程
        benchmarks.extend(self._assembly_benchmarks())

        return benchmarks

    def _fem_1d_benchmarks(self) -> List[Dict[str, Any]]:
        """1D FEM基准测试"""
        benchmarks = []

        for size in self.mesh_sizes:
            benchmarks.append({
                'name': f'FEM_1D_Poisson_n{size}',
                'func': self._fem_1d_poisson,
                'args': [size],
                'category': 'FEM_1D',
                'metadata': {
                    'mesh_size': size,
                    'problem': 'Poisson',
                },
            })

        return benchmarks

    def _fem_2d_benchmarks(self) -> List[Dict[str, Any]]:
        """2D FEM基准测试"""
        benchmarks = []

        for size in [32, 64]:
            # 2D泊松方程
            benchmarks.append({
                'name': f'FEM_2D_Poisson_{size}x{size}',
                'func': self._fem_2d_poisson,
                'args': [size],
                'category': 'FEM_2D',
                'metadata': {
                    'mesh_size': size,
                    'problem': 'Poisson',
                },
            })

            # 2D弹性问题
            benchmarks.append({
                'name': f'FEM_2D_Elasticity_{size}x{size}',
                'func': self._fem_2d_elasticity,
                'args': [size],
                'category': 'FEM_2D',
                'metadata': {
                    'mesh_size': size,
                    'problem': 'Elasticity',
                },
            })

        return benchmarks

    def _assembly_benchmarks(self) -> List[Dict[str, Any]]:
        """装配过程基准测试"""
        benchmarks = []

        for size in self.mesh_sizes:
            benchmarks.append({
                'name': f'FEM_Assembly_n{size}',
                'func': self._fem_assembly,
                'args': [size],
                'category': 'FEM_Assembly',
                'metadata': {
                    'mesh_size': size,
                },
            })

        return benchmarks

    # 1D FEM实现
    def _fem_1d_poisson(self, n: int):
        """1D泊松方程FEM求解"""
        # 网格
        x = np.linspace(0, 1, n)
        h = 1.0 / (n - 1)

        # 刚度矩阵
        K = sp.diags([1, -2, 1], [-1, 0, 1], shape=(n, n)) / h
        K = K.tocsr()

        # 载荷向量
        f = np.ones(n) * h

        # 边界条件
        K = K[1:-1, 1:-1]
        f = f[1:-1]

        # 求解
        u = spla.spsolve(K, f)

        return u

    # 2D FEM实现
    def _fem_2d_poisson(self, n: int):
        """2D泊松方程FEM求解（结构化网格）"""
        # 网格
        h = 1.0 / (n - 1)
        ndof = n * n

        # 构建刚度矩阵（5点模板）
        diagonals = [
            np.ones(ndof) * 4,      # 主对角线
            np.ones(ndof-1) * -1,   # 上下对角线
            np.ones(ndof-n) * -1,   # 左右对角线
        ]
        K = sp.diags(diagonals, [0, 1, n], shape=(ndof, ndof)) / h**2
        K = K.tocsr()

        # 载荷向量
        f = np.ones(ndof) * h**2

        # 边界条件（简化）
        interior = []
        for i in range(1, n-1):
            for j in range(1, n-1):
                interior.append(i * n + j)

        K = K[interior, :][:, interior]
        f = f[interior]

        # 求解
        u = spla.spsolve(K, f)

        return u

    def _fem_2d_elasticity(self, n: int):
        """2D弹性问题FEM求解"""
        # 材料参数
        E = 1e5  # 杨氏模量
        nu = 0.3  # 泊松比

        # 平面应力本构矩阵
        D = E / (1 - nu**2) * np.array([
            [1, nu, 0],
            [nu, 1, 0],
            [0, 0, (1-nu)/2]
        ])

        # 网格
        h = 1.0 / (n - 1)
        ndof = 2 * n * n  # 每个节点2个自由度

        # 构建刚度矩阵（简化版）
        K = sp.lil_matrix((ndof, ndof))

        # 简化的单元刚度矩阵装配
        for i in range(n-1):
            for j in range(n-1):
                # 单元节点
                nodes = [
                    i * n + j,
                    i * n + j + 1,
                    (i+1) * n + j + 1,
                    (i+1) * n + j
                ]

                # 简化的单元刚度矩阵
                ke = np.eye(8) * E * h

                # 装配到全局矩阵
                for ii in range(4):
                    for jj in range(4):
                        for k in range(2):
                            for l in range(2):
                                I = 2 * nodes[ii] + k
                                J = 2 * nodes[jj] + l
                                K[I, J] += ke[2*ii+k, 2*jj+l]

        K = K.tocsr()

        # 载荷向量
        f = np.zeros(ndof)
        f[::2] = 0.1  # x方向载荷

        # 边界条件（固定左边）
        free_dofs = list(range(2*n, ndof))
        K = K[free_dofs, :][:, free_dofs]
        f = f[free_dofs]

        # 求解
        u = spla.spsolve(K, f)

        return u

    # 装配过程
    def _fem_assembly(self, n: int):
        """FEM装配过程基准测试"""
        # 网格
        h = 1.0 / (n - 1)
        ndof = n * n

        # 单元刚度矩阵
        ke = np.array([
            [4, -1, -1, -2],
            [-1, 4, -2, -1],
            [-1, -2, 4, -1],
            [-2, -1, -1, 4]
        ]) / (6 * h)

        # 装配全局刚度矩阵
        K = sp.lil_matrix((ndof, ndof))

        for i in range(n-1):
            for j in range(n-1):
                # 单元节点
                nodes = [
                    i * n + j,
                    i * n + j + 1,
                    (i+1) * n + j + 1,
                    (i+1) * n + j
                ]

                # 装配
                for ii in range(4):
                    for jj in range(4):
                        K[nodes[ii], nodes[jj]] += ke[ii, jj]

        K = K.tocsr()

        return K
