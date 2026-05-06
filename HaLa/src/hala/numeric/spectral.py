"""
HaLa 谱方法模块

提供基于 Chebyshev 和 Fourier 基函数的谱方法求解器，
适用于高精度 ODE/PDE 求解。
"""

from typing import Union, Callable, Tuple, Optional, List, Any
import numpy as np
from hala.numeric.matrix import Matrix, ArrayLike


# ============================================================
# Chebyshev 谱方法基础工具
# ============================================================

def chebyshev_nodes(n: int, interval: Tuple[float, float] = (-1, 1)) -> np.ndarray:
    """
    Chebyshev-Gauss-Lobatto 节点

    Args:
        n: 节点数量
        interval: 映射区间 [a, b]

    Returns:
        节点数组（从右到左排列）
    """
    j = np.arange(n)
    nodes = np.cos(np.pi * j / (n - 1))
    a, b = interval
    return 0.5 * ((b - a) * nodes + (a + b))


def chebyshev_diff_matrix(n: int) -> np.ndarray:
    """
    Chebyshev 微分矩阵 (D_N)

    在 Chebyshev-Gauss-Lobatto 节点上的谱微分矩阵。

    Args:
        n: 节点数量

    Returns:
        n x n 微分矩阵
    """
    if n == 1:
        return np.array([[0.0]])

    x = np.cos(np.pi * np.arange(n) / (n - 1))
    c = np.ones(n)
    c[0] = 2.0
    c[-1] = 2.0
    c *= (-1.0) ** np.arange(n)

    X = np.outer(x, np.ones(n))
    dX = X - X.T
    D = np.outer(c, 1.0 / c) / (dX + np.eye(n))
    D -= np.diag(D.sum(axis=1))

    return D


def chebyshev_diff_matrix_2nd(n: int) -> np.ndarray:
    """二阶 Chebyshev 微分矩阵 D^2"""
    D = chebyshev_diff_matrix(n)
    return D @ D


def chebyshev_coefficients(values: ArrayLike) -> np.ndarray:
    """
    从节点值计算 Chebyshev 展开系数

    Args:
        values: Chebyshev 节点上的函数值

    Returns:
        Chebyshev 系数
    """
    values = np.asarray(values)
    n = len(values)
    # 使用 DCT 类型 I
    coeffs = np.zeros(n)
    for k in range(n):
        s = 0.0
        for j in range(n):
            s += values[j] * np.cos(np.pi * k * j / (n - 1))
        coeffs[k] = s * 2.0 / (n - 1)
    coeffs[0] /= 2
    coeffs[-1] /= 2
    return coeffs


def chebyshev_interpolate(coeffs: ArrayLike, x: ArrayLike,
                           interval: Tuple[float, float] = (-1, 1)) -> np.ndarray:
    """
    Chebyshev 插值求值

    Args:
        coeffs: Chebyshev 系数
        x: 求值点
        interval: 定义区间

    Returns:
        插值结果
    """
    coeffs = np.asarray(coeffs)
    x = np.asarray(x)
    a, b = interval
    # 映射到 [-1, 1]
    t = (2 * x - (a + b)) / (b - a)

    n = len(coeffs)
    result = np.zeros_like(x, dtype=float)
    for k in range(n):
        result += coeffs[k] * np.cos(k * np.arccos(np.clip(t, -1, 1)))
    return result


# ============================================================
# Fourier 谱方法基础工具
# ============================================================

def fourier_diff_matrix(n: int, L: float = 2 * np.pi) -> np.ndarray:
    """
    Fourier 一阶微分矩阵（周期域）

    Args:
        n: 节点数量（偶数）
        L: 周期长度

    Returns:
        n x n 微分矩阵
    """
    h = L / n
    D = np.zeros((n, n))
    for i in range(n):
        for j in range(n):
            if i != j:
                D[i, j] = 0.5 * (-1) ** (i - j) / np.tan((i - j) * np.pi / n)
    return D * (2 * np.pi / L)


def fourier_diff_matrix_2nd(n: int, L: float = 2 * np.pi) -> np.ndarray:
    """
    Fourier 二阶微分矩阵（周期域）

    Args:
        n: 节点数量（偶数）
        L: 周期长度

    Returns:
        n x n 二阶微分矩阵
    """
    h = L / n
    D2 = np.zeros((n, n))
    for i in range(n):
        for j in range(n):
            if i == j:
                D2[i, j] = -np.pi ** 2 / (3 * h ** 2) - 1.0 / 6
            else:
                D2[i, j] = -0.5 * (-1) ** (i - j) / (np.sin((i - j) * np.pi / n)) ** 2
    return D2 * (2 * np.pi / L) ** 2


# ============================================================
# 谱方法 ODE 求解器
# ============================================================

def spectral_solve_bvp(
    coeffs_fun: Callable,
    rhs_fun: Callable,
    bc: Tuple[float, float],
    n: int = 32,
    interval: Tuple[float, float] = (-1, 1),
) -> Tuple[np.ndarray, np.ndarray]:
    """
    谱方法求解二阶线性 BVP:
        a2(x)*u'' + a1(x)*u' + a0(x)*u = f(x)
        u(a) = bc[0], u(b) = bc[1]

    Args:
        coeffs_fun: 返回 (a2, a1, a0) 的函数 coeffs_fun(x)
        rhs_fun: 右端函数 f(x)
        bc: (u(a), u(b)) 边界值
        n: Chebyshev 节点数
        interval: 求解区间

    Returns:
        (节点坐标, 解向量)

    Examples:
        >>> # u'' = -pi^2 * sin(pi*x), u(-1)=0, u(1)=0
        >>> x, u = spectral_solve_bvp(
        ...     lambda x: (1, 0, 0),
        ...     lambda x: -np.pi**2 * np.sin(np.pi * x),
        ...     (0, 0), n=32
        ... )
    """
    a, b = interval
    x = chebyshev_nodes(n, interval)

    D = chebyshev_diff_matrix(n)
    # 缩放微分矩阵到 [a, b]
    scale = 2.0 / (b - a)
    D_scaled = D * scale
    D2_scaled = D_scaled @ D_scaled

    # 构建算子矩阵
    A = np.zeros((n, n))
    rhs = np.zeros(n)

    for i in range(n):
        a2, a1, a0 = coeffs_fun(x[i])
        A[i, :] = a2 * D2_scaled[i, :] + a1 * D_scaled[i, :] + a0 * np.eye(n)[i, :]
        rhs[i] = rhs_fun(x[i])

    # 应用边界条件（替换第一行和最后一行）
    A[0, :] = 0
    A[0, 0] = 1
    rhs[0] = bc[0]

    A[-1, :] = 0
    A[-1, -1] = 1
    rhs[-1] = bc[1]

    u = np.linalg.solve(A, rhs)
    return x, u


def spectral_solve_eigenvalue(
    coeffs_fun: Callable,
    n: int = 32,
    interval: Tuple[float, float] = (-1, 1),
    n_eigenvalues: int = 5,
) -> Tuple[np.ndarray, np.ndarray]:
    """
    谱方法求解特征值问题:
        a2(x)*u'' + a1(x)*u' + a0(x)*u = λ u
        u(a) = u(b) = 0

    Args:
        coeffs_fun: 返回 (a2, a1, a0) 的函数
        n: Chebyshev 节点数
        interval: 求解区间
        n_eigenvalues: 返回的特征值数量

    Returns:
        (特征值数组, 特征函数矩阵)
    """
    a, b = interval
    x = chebyshev_nodes(n, interval)

    D = chebyshev_diff_matrix(n)
    scale = 2.0 / (b - a)
    D_scaled = D * scale
    D2_scaled = D_scaled @ D_scaled

    # 构建算子矩阵（去掉边界行列）
    A_full = np.zeros((n, n))
    for i in range(n):
        a2, a1, a0 = coeffs_fun(x[i])
        A_full[i, :] = a2 * D2_scaled[i, :] + a1 * D_scaled[i, :] + a0 * np.eye(n)[i, :]

    # 提取内部节点
    A_int = A_full[1:-1, 1:-1]

    eigenvalues, eigenvectors = np.linalg.eig(A_int)

    # 排序（按实部）
    idx = np.argsort(np.real(eigenvalues))
    eigenvalues = np.real(eigenvalues[idx[:n_eigenvalues]])

    # 构建完整特征函数
    eigenfunctions = np.zeros((n_eigenvalues, n))
    for k in range(n_eigenvalues):
        eigenfunctions[k, 1:-1] = np.real(eigenvectors[:, idx[k]])
        norm = np.sqrt(np.sum(eigenfunctions[k] ** 2))
        if norm > 1e-15:
            eigenfunctions[k] /= norm

    return eigenvalues, eigenfunctions


# ============================================================
# 谱方法 PDE 求解器
# ============================================================

def spectral_solve_heat(
    u0_fun: Callable,
    t_span: Tuple[float, float],
    n_x: int = 32,
    n_t: int = 100,
    x_interval: Tuple[float, float] = (-1, 1),
    kappa: float = 1.0,
    bc: Tuple[float, float] = (0, 0),
) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    谱方法求解一维热方程:
        u_t = κ * u_xx,  u(a,t) = bc[0], u(b,t) = bc[1]

    使用 Chebyshev 空间离散 + 隐式 Euler 时间推进。

    Args:
        u0_fun: 初始条件函数
        t_span: 时间区间
        n_x: 空间节点数
        n_t: 时间步数
        x_interval: 空间区间
        kappa: 热扩散系数
        bc: 边界值

    Returns:
        (x, t, u) 其中 u 形状为 (n_t+1, n_x)
    """
    a, b = x_interval
    x = chebyshev_nodes(n_x, x_interval)
    t0, tf = t_span
    dt = (tf - t0) / n_t
    t = np.linspace(t0, tf, n_t + 1)

    D = chebyshev_diff_matrix(n_x)
    scale = 2.0 / (b - a)
    D2 = (D * scale) @ (D * scale)

    u = np.zeros((n_t + 1, n_x))
    u[0] = np.array([u0_fun(xi) for xi in x])

    # 隐式 Euler: (I - dt*kappa*D2) u^{n+1} = u^n
    I = np.eye(n_x)
    A = I - dt * kappa * D2

    # 边界条件行
    A[0, :] = 0; A[0, 0] = 1
    A[-1, :] = 0; A[-1, -1] = 1

    for step in range(n_t):
        rhs = u[step].copy()
        rhs[0] = bc[0]
        rhs[-1] = bc[1]
        u[step + 1] = np.linalg.solve(A, rhs)

    return x, t, u


def spectral_solve_wave(
    u0_fun: Callable,
    v0_fun: Callable,
    t_span: Tuple[float, float],
    n_x: int = 32,
    n_t: int = 200,
    x_interval: Tuple[float, float] = (-1, 1),
    c: float = 1.0,
    bc: Tuple[float, float] = (0, 0),
) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    谱方法求解一维波动方程:
        u_tt = c^2 * u_xx

    使用 Chebyshev 空间离散 + Stormer-Verlet 时间推进。

    Args:
        u0_fun: 初始位移函数
        v0_fun: 初始速度函数
        t_span: 时间区间
        n_x: 空间节点数
        n_t: 时间步数
        x_interval: 空间区间
        c: 波速
        bc: 边界值

    Returns:
        (x, t, u) 其中 u 形状为 (n_t+1, n_x)
    """
    a, b = x_interval
    x = chebyshev_nodes(n_x, x_interval)
    t0, tf = t_span
    dt = (tf - t0) / n_t
    t = np.linspace(t0, tf, n_t + 1)

    D = chebyshev_diff_matrix(n_x)
    scale = 2.0 / (b - a)
    D2 = (D * scale) @ (D * scale)

    u = np.zeros((n_t + 1, n_x))
    u[0] = np.array([u0_fun(xi) for xi in x])

    # 初始速度
    v = np.array([v0_fun(xi) for xi in x])

    # Stormer-Verlet 第一步
    accel = c ** 2 * (D2 @ u[0])
    accel[0] = 0; accel[-1] = 0
    u[1] = u[0] + dt * v + 0.5 * dt ** 2 * accel
    u[1][0] = bc[0]; u[1][-1] = bc[1]

    # 时间推进
    for step in range(1, n_t):
        accel = c ** 2 * (D2 @ u[step])
        accel[0] = 0; accel[-1] = 0
        u[step + 1] = 2 * u[step] - u[step - 1] + dt ** 2 * accel
        u[step + 1][0] = bc[0]
        u[step + 1][-1] = bc[1]

    return x, t, u


def spectral_solve_periodic(
    u0_fun: Callable,
    rhs_fun: Callable,
    t_span: Tuple[float, float],
    n_x: int = 64,
    n_t: int = 200,
    L: float = 2 * np.pi,
) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    Fourier 谱方法求解周期性 PDE:
        u_t = rhs_fun(u, u_x, u_xx, x, t)

    使用 FFT 计算空间导数 + RK4 时间推进。

    Args:
        u0_fun: 初始条件函数
        rhs_fun: 右端函数 rhs(u, ux, uxx, x, t)
        t_span: 时间区间
        n_x: 空间节点数（偶数）
        n_t: 时间步数
        L: 周期长度

    Returns:
        (x, t, u)
    """
    x = np.linspace(0, L, n_x, endpoint=False)
    t0, tf = t_span
    dt = (tf - t0) / n_t
    t = np.linspace(t0, tf, n_t + 1)

    # 波数
    k = np.fft.fftfreq(n_x, d=L / (2 * np.pi * n_x))

    u = np.zeros((n_t + 1, n_x))
    u[0] = np.array([u0_fun(xi) for xi in x])

    def compute_rhs(u_curr, t_curr):
        u_hat = np.fft.fft(u_curr)
        ux_hat = 1j * k * u_hat
        uxx_hat = -(k ** 2) * u_hat
        ux = np.real(np.fft.ifft(ux_hat))
        uxx = np.real(np.fft.ifft(uxx_hat))
        return rhs_fun(u_curr, ux, uxx, x, t_curr)

    # RK4 时间推进
    for step in range(n_t):
        tc = t[step]
        uc = u[step]

        k1 = compute_rhs(uc, tc)
        k2 = compute_rhs(uc + 0.5 * dt * k1, tc + 0.5 * dt)
        k3 = compute_rhs(uc + 0.5 * dt * k2, tc + 0.5 * dt)
        k4 = compute_rhs(uc + dt * k3, tc + dt)

        u[step + 1] = uc + dt / 6 * (k1 + 2 * k2 + 2 * k3 + k4)

    return x, t, u


__all__ = [
    "chebyshev_nodes",
    "chebyshev_diff_matrix",
    "chebyshev_diff_matrix_2nd",
    "chebyshev_coefficients",
    "chebyshev_interpolate",
    "fourier_diff_matrix",
    "fourier_diff_matrix_2nd",
    "spectral_solve_bvp",
    "spectral_solve_eigenvalue",
    "spectral_solve_heat",
    "spectral_solve_wave",
    "spectral_solve_periodic",
]
