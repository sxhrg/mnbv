"""
CFD基准测试（标准算例）
"""
import numpy as np
from typing import List, Dict, Any


class CFDBenchmark:
    """CFD基准测试"""

    def __init__(self):
        self.grid_sizes = [32, 64, 128]

    def get_benchmarks(self) -> List[Dict[str, Any]]:
        """获取所有CFD基准测试"""
        benchmarks = []

        # 对流扩散方程
        benchmarks.extend(self._advection_diffusion_benchmarks())

        # Navier-Stokes方程
        benchmarks.extend(self._navier_stokes_benchmarks())

        # 激波管问题
        benchmarks.extend(self._shock_tube_benchmarks())

        return benchmarks

    def _advection_diffusion_benchmarks(self) -> List[Dict[str, Any]]:
        """对流扩散方程基准测试"""
        benchmarks = []

        for size in self.grid_sizes:
            benchmarks.append({
                'name': f'CFD_AdvectionDiffusion_1D_n{size}',
                'func': self._advection_diffusion_1d,
                'args': [size],
                'category': 'CFD_AdvectionDiffusion',
                'metadata': {
                    'grid_size': size,
                    'dimension': '1D',
                },
            })

            benchmarks.append({
                'name': f'CFD_AdvectionDiffusion_2D_{size}x{size}',
                'func': self._advection_diffusion_2d,
                'args': [size],
                'category': 'CFD_AdvectionDiffusion',
                'metadata': {
                    'grid_size': size,
                    'dimension': '2D',
                },
            })

        return benchmarks

    def _navier_stokes_benchmarks(self) -> List[Dict[str, Any]]:
        """Navier-Stokes方程基准测试"""
        benchmarks = []

        for size in [32, 64]:
            # 2D腔体流动
            benchmarks.append({
                'name': f'CFD_CavityFlow_2D_{size}x{size}',
                'func': self._cavity_flow_2d,
                'args': [size],
                'category': 'CFD_NavierStokes',
                'metadata': {
                    'grid_size': size,
                    'problem': 'cavity_flow',
                },
            })

        return benchmarks

    def _shock_tube_benchmarks(self) -> List[Dict[str, Any]]:
        """激波管问题基准测试"""
        benchmarks = []

        for size in self.grid_sizes:
            benchmarks.append({
                'name': f'CFD_ShockTube_1D_n{size}',
                'func': self._shock_tube_1d,
                'args': [size],
                'category': 'CFD_ShockTube',
                'metadata': {
                    'grid_size': size,
                    'problem': 'sod_shock_tube',
                },
            })

        return benchmarks

    # 对流扩散实现
    def _advection_diffusion_1d(self, n: int):
        """1D对流扩散方程"""
        # 初始化
        u = np.sin(2 * np.pi * np.linspace(0, 1, n))
        dx = 1.0 / n
        dt = 0.001
        nu = 0.01  # 扩散系数
        c = 1.0    # 对流速度

        # 时间步进（简化版）
        for _ in range(10):
            # 对流项（一阶迎风）
            advection = -c * np.gradient(u, dx)
            # 扩散项（中心差分）
            diffusion = nu * np.gradient(np.gradient(u, dx), dx)
            u = u + dt * (advection + diffusion)

        return u

    def _advection_diffusion_2d(self, n: int):
        """2D对流扩散方程"""
        # 初始化
        x = np.linspace(0, 1, n)
        y = np.linspace(0, 1, n)
        X, Y = np.meshgrid(x, y)
        u = np.sin(2 * np.pi * X) * np.sin(2 * np.pi * Y)

        dx = dy = 1.0 / n
        dt = 0.0001
        nu = 0.01

        # 时间步进（简化版）
        for _ in range(10):
            # Laplacian
            laplacian = (np.roll(u, 1, axis=0) + np.roll(u, -1, axis=0) +
                        np.roll(u, 1, axis=1) + np.roll(u, -1, axis=1) - 4*u) / dx**2
            u = u + dt * nu * laplacian

        return u

    # Navier-Stokes实现
    def _cavity_flow_2d(self, n: int):
        """2D腔体流动（简化版）"""
        # 初始化速度和压力场
        u = np.zeros((n, n))
        v = np.zeros((n, n))
        p = np.zeros((n, n))

        # 顶部边界条件（移动壁面）
        u[-1, :] = 1.0

        dx = dy = 1.0 / n
        dt = 0.001
        nu = 0.01

        # 时间步进（简化版）
        for _ in range(10):
            # 动量方程（简化）
            u_new = u.copy()
            v_new = v.copy()

            # 压力泊松方程（简化）
            for _ in range(5):
                p = (np.roll(p, 1, axis=0) + np.roll(p, -1, axis=0) +
                     np.roll(p, 1, axis=1) + np.roll(p, -1, axis=1)) / 4

            u = u_new
            v = v_new

        return u, v, p

    # 激波管实现
    def _shock_tube_1d(self, n: int):
        """1D激波管问题（Sod问题）"""
        # 初始条件
        rho = np.ones(n)
        u = np.zeros(n)
        p = np.ones(n)

        # 左右状态
        rho[:n//2] = 1.0
        rho[n//2:] = 0.125
        p[:n//2] = 1.0
        p[n//2:] = 0.1

        dx = 1.0 / n
        dt = 0.0001
        gamma = 1.4

        # 时间步进（简化版）
        for _ in range(10):
            # 计算能量
            E = p / (gamma - 1) + 0.5 * rho * u**2

            # 通量计算（简化）
            flux_rho = rho * u
            flux_mom = rho * u**2 + p
            flux_E = (E + p) * u

            # 更新（简化）
            rho = rho - dt/dx * np.gradient(flux_rho, dx)
            u = u - dt/dx * np.gradient(flux_mom, dx) / rho
            E = E - dt/dx * np.gradient(flux_E, dx)
            p = (gamma - 1) * (E - 0.5 * rho * u**2)

        return rho, u, p
