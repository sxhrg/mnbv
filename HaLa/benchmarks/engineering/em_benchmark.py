"""
电磁场基准测试（标准问题）
"""
import numpy as np
from typing import List, Dict, Any


class EMBenchmark:
    """电磁场基准测试"""

    def __init__(self):
        self.grid_sizes = [32, 64, 128]

    def get_benchmarks(self) -> List[Dict[str, Any]]:
        """获取所有电磁场基准测试"""
        benchmarks = []

        # FDTD方法
        benchmarks.extend(self._fdtd_benchmarks())

        # 静电场
        benchmarks.extend(self._electrostatic_benchmarks())

        # 静磁场
        benchmarks.extend(self._magnetostatic_benchmarks())

        return benchmarks

    def _fdtd_benchmarks(self) -> List[Dict[str, Any]]:
        """FDTD方法基准测试"""
        benchmarks = []

        for size in self.grid_sizes:
            # 1D FDTD
            benchmarks.append({
                'name': f'EM_FDTD_1D_n{size}',
                'func': self._fdtd_1d,
                'args': [size],
                'category': 'EM_FDTD',
                'metadata': {
                    'grid_size': size,
                    'dimension': '1D',
                },
            })

            # 2D FDTD
            benchmarks.append({
                'name': f'EM_FDTD_2D_{size}x{size}',
                'func': self._fdtd_2d,
                'args': [size],
                'category': 'EM_FDTD',
                'metadata': {
                    'grid_size': size,
                    'dimension': '2D',
                },
            })

        return benchmarks

    def _electrostatic_benchmarks(self) -> List[Dict[str, Any]]:
        """静电场基准测试"""
        benchmarks = []

        for size in self.grid_sizes:
            # 泊松方程
            benchmarks.append({
                'name': f'EM_Poisson_2D_{size}x{size}',
                'func': self._poisson_2d,
                'args': [size],
                'category': 'EM_Electrostatic',
                'metadata': {
                    'grid_size': size,
                    'equation': 'Poisson',
                },
            })

            # 拉普拉斯方程
            benchmarks.append({
                'name': f'EM_Laplace_2D_{size}x{size}',
                'func': self._laplace_2d,
                'args': [size],
                'category': 'EM_Electrostatic',
                'metadata': {
                    'grid_size': size,
                    'equation': 'Laplace',
                },
            })

        return benchmarks

    def _magnetostatic_benchmarks(self) -> List[Dict[str, Any]]:
        """静磁场基准测试"""
        benchmarks = []

        for size in [32, 64]:
            # 磁矢量位
            benchmarks.append({
                'name': f'EM_MagneticVector_2D_{size}x{size}',
                'func': self._magnetic_vector_2d,
                'args': [size],
                'category': 'EM_Magnetostatic',
                'metadata': {
                    'grid_size': size,
                    'field': 'vector_potential',
                },
            })

        return benchmarks

    # FDTD实现
    def _fdtd_1d(self, n: int):
        """1D FDTD方法"""
        # 初始化电场和磁场
        E = np.zeros(n)
        H = np.zeros(n)

        dx = 1.0 / n
        dt = dx / (2 * 3e8)  # CFL条件
        c = 3e8  # 光速

        # 时间步进
        for _ in range(100):
            # 更新磁场
            H[:-1] = H[:-1] + dt / dx * (E[1:] - E[:-1])

            # 更新电场
            E[1:] = E[1:] + dt / dx * (H[1:] - H[:-1])

            # 源项（高斯脉冲）
            E[n//2] += np.exp(-((50 - _)**2) / 100)

        return E, H

    def _fdtd_2d(self, n: int):
        """2D FDTD方法（TM模式）"""
        # 初始化场分量
        Ez = np.zeros((n, n))
        Hx = np.zeros((n, n))
        Hy = np.zeros((n, n))

        dx = dy = 1.0 / n
        dt = dx / (2 * 3e8 * np.sqrt(2))  # CFL条件

        # 时间步进
        for _ in range(50):
            # 更新磁场
            Hx[:, :-1] = Hx[:, :-1] - dt / dy * (Ez[:, 1:] - Ez[:, :-1])
            Hy[:-1, :] = Hy[:-1, :] + dt / dx * (Ez[1:, :] - Ez[:-1, :])

            # 更新电场
            Ez[1:, 1:] = Ez[1:, 1:] + dt * (
                (Hy[1:, 1:] - Hy[:-1, 1:]) / dx -
                (Hx[1:, 1:] - Hx[1:, :-1]) / dy
            )

            # 源项
            Ez[n//2, n//2] += np.exp(-((25 - _)**2) / 50)

        return Ez, Hx, Hy

    # 静电场实现
    def _poisson_2d(self, n: int):
        """2D泊松方程求解"""
        # 初始化电位
        phi = np.zeros((n, n))

        # 电荷分布
        rho = np.zeros((n, n))
        rho[n//4:3*n//4, n//4:3*n//4] = 1.0

        dx = dy = 1.0 / n

        # Jacobi迭代
        for _ in range(1000):
            phi_new = (
                np.roll(phi, 1, axis=0) + np.roll(phi, -1, axis=0) +
                np.roll(phi, 1, axis=1) + np.roll(phi, -1, axis=1) -
                dx**2 * rho
            ) / 4

            # 边界条件
            phi_new[0, :] = 0
            phi_new[-1, :] = 0
            phi_new[:, 0] = 0
            phi_new[:, -1] = 0

            phi = phi_new

        return phi

    def _laplace_2d(self, n: int):
        """2D拉普拉斯方程求解"""
        # 初始化电位
        phi = np.zeros((n, n))

        # 边界条件
        phi[0, :] = 1.0  # 顶部电位
        phi[-1, :] = 0.0  # 底部接地

        # Jacobi迭代
        for _ in range(1000):
            phi_new = (
                np.roll(phi, 1, axis=0) + np.roll(phi, -1, axis=0) +
                np.roll(phi, 1, axis=1) + np.roll(phi, -1, axis=1)
            ) / 4

            # 保持边界条件
            phi_new[0, :] = 1.0
            phi_new[-1, :] = 0.0
            phi_new[:, 0] = phi_new[:, 1]
            phi_new[:, -1] = phi_new[:, -2]

            phi = phi_new

        return phi

    # 静磁场实现
    def _magnetic_vector_2d(self, n: int):
        """2D磁矢量位求解"""
        # 初始化矢量位
        A = np.zeros((n, n))

        # 电流分布
        J = np.zeros((n, n))
        J[n//4:3*n//4, n//4:3*n//4] = 1.0

        dx = dy = 1.0 / n
        mu0 = 4 * np.pi * 1e-7

        # Jacobi迭代
        for _ in range(1000):
            A_new = (
                np.roll(A, 1, axis=0) + np.roll(A, -1, axis=0) +
                np.roll(A, 1, axis=1) + np.roll(A, -1, axis=1) -
                dx**2 * mu0 * J
            ) / 4

            # 边界条件
            A_new[0, :] = 0
            A_new[-1, :] = 0
            A_new[:, 0] = 0
            A_new[:, -1] = 0

            A = A_new

        return A
