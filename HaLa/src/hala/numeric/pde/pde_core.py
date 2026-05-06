"""
HaLa 边值问题与偏微分方程求解器

完整的 BVP 和 PDE 求解实现，对标 MATLAB 的 bvp4c, pdepe 等。

功能模块：
- 边值问题（BVP）求解器
- 延迟微分方程（DDE）求解器
- 偏微分方程（PDE）求解器
- 有限差分法
- 有限元法基础
- 谱方法

算法参考：
- Ascher, Mattheij & Russell: "Numerical Solution of Boundary Value Problems"
- LeVeque: "Finite Difference Methods for ODEs and PDEs"
- Trefethen: "Spectral Methods in MATLAB"
- Shampine et al.: "Solving Boundary Value Problems for ODEs in MATLAB"

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable, NamedTuple
import math


# ==================== 第一部分：边值问题求解器 ====================

class BVPResult(NamedTuple):
    """边值问题求解结果"""
    x: np.ndarray       # 网格点
    y: np.ndarray       # 解（每列是一个分量）
    success: bool       # 是否成功
    message: str        # 状态信息
    niter: int          # 迭代次数


def bvp_solve(ode_func: Callable, bc_func: Callable,
              x: np.ndarray, y_init: np.ndarray,
              tol: float = 1e-6, max_iter: int = 100) -> BVPResult:
    """
    边值问题求解器（打靶法 + 牛顿迭代）

    求解形如：
        y' = f(x, y)
        g(y(a), y(b)) = 0

    的两点边值问题。

    算法：配点法（Collocation）
    将解表示为分段多项式，在配点处满足 ODE，
    在边界处满足边界条件。

    参考：
    - Ascher et al. (1995): "Numerical Solution of BVPs for ODEs"
    - MATLAB bvp4c 使用 3 阶 Lobatto IIIa 公式

    Args:
        ode_func: ODE 函数 f(x, y) -> dy/dx
        bc_func: 边界条件函数 g(y_a, y_b) -> residual
        x: 初始网格点
        y_init: 初始猜测（n_points × n_vars）
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        BVPResult

    Examples:
        >>> # 求解 y'' + y = 0, y(0) = 0, y(π) = 0
        >>> def ode(x, y):
        ...     return np.array([y[1], -y[0]])
        >>> def bc(ya, yb):
        ...     return np.array([ya[0], yb[0]])
        >>> x = np.linspace(0, np.pi, 10)
        >>> y_init = np.zeros((10, 2))
        >>> y_init[:, 0] = np.sin(x)
        >>> result = bvp_solve(ode, bc, x, y_init)
    """
    x = np.asarray(x)
    y = np.asarray(y_init).copy()

    n_points = len(x)
    n_vars = y.shape[1] if y.ndim > 1 else 1

    if y.ndim == 1:
        y = y.reshape(-1, 1)

    # 使用有限差分离散化
    for iteration in range(max_iter):
        # 构建残差向量
        residual = _bvp_residual(ode_func, bc_func, x, y)
        res_norm = np.linalg.norm(residual)

        if res_norm < tol:
            return BVPResult(
                x=x, y=y, success=True,
                message=f"在 {iteration + 1} 次迭代后收敛",
                niter=iteration + 1
            )

        # 构建 Jacobian 并求解修正
        J = _bvp_jacobian(ode_func, bc_func, x, y)

        try:
            delta = np.linalg.solve(J, -residual)
        except np.linalg.LinAlgError:
            return BVPResult(
                x=x, y=y, success=False,
                message="Jacobian 奇异",
                niter=iteration + 1
            )

        # 更新解
        y_flat = y.flatten()
        y_flat += delta
        y = y_flat.reshape(n_points, n_vars)

    return BVPResult(
        x=x, y=y, success=False,
        message=f"达到最大迭代次数 {max_iter}",
        niter=max_iter
    )


def _bvp_residual(ode_func, bc_func, x, y):
    """计算 BVP 残差"""
    n_points, n_vars = y.shape
    residual = np.zeros(n_points * n_vars)

    # 内部点：使用中心差分近似
    for i in range(1, n_points - 1):
        h_left = x[i] - x[i - 1]
        h_right = x[i + 1] - x[i]

        # 导数近似
        dy = (y[i + 1] - y[i - 1]) / (h_left + h_right)

        # ODE 残差
        f = ode_func(x[i], y[i])
        res = dy - f

        residual[i * n_vars:(i + 1) * n_vars] = res

    # 边界条件
    bc_res = bc_func(y[0], y[-1])
    residual[:n_vars] = bc_res[:n_vars] if len(bc_res) >= n_vars else bc_res
    if len(bc_res) > n_vars:
        residual[-n_vars:] = bc_res[n_vars:]

    return residual


def _bvp_jacobian(ode_func, bc_func, x, y, eps=1e-7):
    """数值计算 BVP 的 Jacobian"""
    n_points, n_vars = y.shape
    n_total = n_points * n_vars

    J = np.zeros((n_total, n_total))
    y_flat = y.flatten()
    res0 = _bvp_residual(ode_func, bc_func, x, y)

    for j in range(n_total):
        y_pert = y_flat.copy()
        y_pert[j] += eps
        y_pert_2d = y_pert.reshape(n_points, n_vars)

        res_pert = _bvp_residual(ode_func, bc_func, x, y_pert_2d)
        J[:, j] = (res_pert - res0) / eps

    return J


def shooting_method(ode_func: Callable, bc_func: Callable,
                    a: float, b: float, y_a: np.ndarray,
                    s_init: np.ndarray, tol: float = 1e-6,
                    max_iter: int = 50) -> Tuple[np.ndarray, np.ndarray]:
    """
    打靶法求解边值问题

    将 BVP 转换为初值问题（IVP）序列。

    对于 y'' = f(x, y, y'), y(a) = α, y(b) = β

    猜测 y'(a) = s，求解 IVP，调整 s 使 y(b) = β。

    算法：
    1. 猜测缺失的初始条件 s
    2. 求解 IVP 到 x = b
    3. 检查边界条件，使用 Newton 法调整 s
    4. 重复直到收敛

    Args:
        ode_func: ODE 函数（一阶系统形式）
        bc_func: 边界残差函数 g(y(b)) -> residual
        a, b: 区间端点
        y_a: 左边界已知的初始值
        s_init: 需要猜测的初始参数
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (x, y): 解的网格点和值
    """
    from hala.numeric.algorithms.ode_core import rk4_solve

    s = np.asarray(s_init).copy()
    n_shoot = len(s)

    for iteration in range(max_iter):
        # 组合完整初始条件
        y0 = np.concatenate([y_a, s])

        # 求解 IVP
        n_steps = 100
        x = np.linspace(a, b, n_steps)
        y = rk4_solve(ode_func, (a, b), y0, n_steps - 1)

        # 计算边界残差
        residual = bc_func(y[-1])

        if np.linalg.norm(residual) < tol:
            return x, y

        # Newton 迭代更新 s
        # 数值计算 Jacobian
        J = np.zeros((len(residual), n_shoot))
        eps = 1e-7

        for j in range(n_shoot):
            s_pert = s.copy()
            s_pert[j] += eps
            y0_pert = np.concatenate([y_a, s_pert])
            y_pert = rk4_solve(ode_func, (a, b), y0_pert, n_steps - 1)
            res_pert = bc_func(y_pert[-1])
            J[:, j] = (res_pert - residual) / eps

        # 求解 Newton 步
        try:
            delta_s = np.linalg.solve(J, -residual)
        except:
            delta_s = np.linalg.lstsq(J, -residual, rcond=None)[0]

        s += delta_s

    return x, y


# ==================== 第二部分：延迟微分方程求解器 ====================

class DDEResult(NamedTuple):
    """延迟微分方程求解结果"""
    t: np.ndarray
    y: np.ndarray
    success: bool
    message: str


def dde_solve(dde_func: Callable, history_func: Callable,
              delays: List[float], t_span: Tuple[float, float],
              t_eval: Optional[np.ndarray] = None,
              max_step: float = 0.01) -> DDEResult:
    """
    延迟微分方程（DDE）求解器

    求解形如：
        y'(t) = f(t, y(t), y(t-τ₁), y(t-τ₂), ...)

    的延迟微分方程。

    算法：方法 of steps
    在每个延迟区间内，DDE 简化为 ODE，可以用标准方法求解。

    参考：
    - Shampine & Thompson (2001): "Solving DDEs in MATLAB"
    - Bellen & Zennaro: "Numerical Methods for Delay Differential Equations"

    Args:
        dde_func: DDE 函数 f(t, y, y_delayed_list) -> dy/dt
        history_func: 历史函数 h(t) 定义 t < t₀ 时的 y 值
        delays: 延迟列表 [τ₁, τ₂, ...]
        t_span: 时间范围 (t₀, t_f)
        t_eval: 输出时间点
        max_step: 最大步长

    Returns:
        DDEResult

    Examples:
        >>> # 求解 y'(t) = -y(t-1), y(t) = 1 for t <= 0
        >>> def dde(t, y, y_delayed):
        ...     return -y_delayed[0]
        >>> def history(t):
        ...     return np.array([1.0])
        >>> result = dde_solve(dde, history, [1.0], (0, 10))
    """
    t0, tf = t_span
    delays = np.asarray(delays)
    max_delay = np.max(delays)

    # 确定输出点
    if t_eval is None:
        n_points = int((tf - t0) / max_step) + 1
        t_eval = np.linspace(t0, tf, n_points)

    # 初始化
    y0 = history_func(t0)
    n_vars = len(y0)

    # 存储解（包括历史）
    t_history = [t0]
    y_history = [y0.copy()]

    def get_y_at_time(t):
        """获取任意时刻的 y 值（通过插值或历史函数）"""
        if t <= t0:
            return history_func(t)

        # 在已计算的解中查找
        t_arr = np.array(t_history)
        idx = np.searchsorted(t_arr, t)

        if idx == 0:
            return history_func(t)
        elif idx >= len(t_arr):
            return y_history[-1]
        else:
            # 线性插值
            t_left, t_right = t_arr[idx - 1], t_arr[idx]
            y_left, y_right = y_history[idx - 1], y_history[idx]
            alpha = (t - t_left) / (t_right - t_left)
            return (1 - alpha) * y_left + alpha * y_right

    # RK4 积分
    t = t0
    y = y0.copy()

    for t_next in t_eval[1:]:
        while t < t_next:
            h = min(max_step, t_next - t)

            # 获取延迟值
            def rhs(t_curr, y_curr):
                y_delayed = [get_y_at_time(t_curr - tau) for tau in delays]
                return dde_func(t_curr, y_curr, y_delayed)

            # RK4 步
            k1 = rhs(t, y)
            k2 = rhs(t + h/2, y + h/2 * k1)
            k3 = rhs(t + h/2, y + h/2 * k2)
            k4 = rhs(t + h, y + h * k3)

            y = y + h/6 * (k1 + 2*k2 + 2*k3 + k4)
            t = t + h

            # 存储
            t_history.append(t)
            y_history.append(y.copy())

    # 在 t_eval 点插值
    y_result = np.zeros((len(t_eval), n_vars))
    for i, t in enumerate(t_eval):
        y_result[i] = get_y_at_time(t)

    return DDEResult(
        t=t_eval,
        y=y_result,
        success=True,
        message="成功"
    )


# ==================== 第三部分：偏微分方程求解器 ====================

class PDEResult(NamedTuple):
    """PDE 求解结果"""
    x: np.ndarray       # 空间网格
    t: np.ndarray       # 时间网格
    u: np.ndarray       # 解（t × x）
    success: bool
    message: str


def heat_equation_1d(u0: np.ndarray, alpha: float,
                     x_span: Tuple[float, float],
                     t_span: Tuple[float, float],
                     bc_type: str = 'dirichlet',
                     bc_values: Tuple[float, float] = (0, 0),
                     method: str = 'crank_nicolson') -> PDEResult:
    """
    一维热方程求解器

    求解：∂u/∂t = α · ∂²u/∂x²

    带有初始条件 u(x, 0) = u₀(x) 和边界条件。

    算法：
    - 'explicit': 显式 FTCS（前向时间中心空间）
    - 'implicit': 隐式后向 Euler
    - 'crank_nicolson': Crank-Nicolson（二阶精度）

    稳定性条件（显式方法）：
    α · Δt / Δx² ≤ 0.5

    参考：
    - LeVeque: "Finite Difference Methods for ODEs and PDEs"

    Args:
        u0: 初始条件（在空间网格上的值）
        alpha: 热扩散系数
        x_span: 空间范围
        t_span: 时间范围
        bc_type: 边界条件类型 ('dirichlet', 'neumann')
        bc_values: 边界值
        method: 数值方法

    Returns:
        PDEResult
    """
    nx = len(u0)
    x = np.linspace(x_span[0], x_span[1], nx)
    dx = x[1] - x[0]

    # 时间步长（确保稳定性）
    if method == 'explicit':
        dt_max = 0.4 * dx ** 2 / alpha  # CFL 条件
    else:
        dt_max = dx  # 隐式方法更宽松

    nt = max(100, int((t_span[1] - t_span[0]) / dt_max))
    t = np.linspace(t_span[0], t_span[1], nt)
    dt = t[1] - t[0]

    # 扩散数
    r = alpha * dt / (dx ** 2)

    # 初始化解矩阵
    u = np.zeros((nt, nx))
    u[0, :] = u0

    if method == 'explicit':
        # FTCS 格式
        # u[n+1,j] = u[n,j] + r*(u[n,j+1] - 2*u[n,j] + u[n,j-1])

        for n in range(nt - 1):
            u[n + 1, 1:-1] = (u[n, 1:-1] +
                              r * (u[n, 2:] - 2 * u[n, 1:-1] + u[n, :-2]))

            # 边界条件
            if bc_type == 'dirichlet':
                u[n + 1, 0] = bc_values[0]
                u[n + 1, -1] = bc_values[1]
            elif bc_type == 'neumann':
                u[n + 1, 0] = u[n + 1, 1] - dx * bc_values[0]
                u[n + 1, -1] = u[n + 1, -2] + dx * bc_values[1]

    elif method == 'implicit':
        # 后向 Euler
        # (I - r*D²)u[n+1] = u[n]

        # 构建三对角矩阵
        A = np.diag(1 + 2 * r * np.ones(nx - 2)) + \
            np.diag(-r * np.ones(nx - 3), 1) + \
            np.diag(-r * np.ones(nx - 3), -1)

        for n in range(nt - 1):
            rhs = u[n, 1:-1].copy()

            # 边界条件
            if bc_type == 'dirichlet':
                rhs[0] += r * bc_values[0]
                rhs[-1] += r * bc_values[1]
                u[n + 1, 0] = bc_values[0]
                u[n + 1, -1] = bc_values[1]

            u[n + 1, 1:-1] = np.linalg.solve(A, rhs)

    elif method == 'crank_nicolson':
        # Crank-Nicolson
        # (I - 0.5*r*D²)u[n+1] = (I + 0.5*r*D²)u[n]

        r2 = r / 2

        # 左侧矩阵
        A = np.diag(1 + 2 * r2 * np.ones(nx - 2)) + \
            np.diag(-r2 * np.ones(nx - 3), 1) + \
            np.diag(-r2 * np.ones(nx - 3), -1)

        # 右侧矩阵
        B = np.diag(1 - 2 * r2 * np.ones(nx - 2)) + \
            np.diag(r2 * np.ones(nx - 3), 1) + \
            np.diag(r2 * np.ones(nx - 3), -1)

        for n in range(nt - 1):
            rhs = B @ u[n, 1:-1]

            if bc_type == 'dirichlet':
                rhs[0] += r2 * (bc_values[0] + bc_values[0])
                rhs[-1] += r2 * (bc_values[1] + bc_values[1])
                u[n + 1, 0] = bc_values[0]
                u[n + 1, -1] = bc_values[1]

            u[n + 1, 1:-1] = np.linalg.solve(A, rhs)

    return PDEResult(x=x, t=t, u=u, success=True, message="成功")


def wave_equation_1d(u0: np.ndarray, v0: np.ndarray, c: float,
                     x_span: Tuple[float, float],
                     t_span: Tuple[float, float],
                     bc_type: str = 'dirichlet',
                     bc_values: Tuple[float, float] = (0, 0)) -> PDEResult:
    """
    一维波动方程求解器

    求解：∂²u/∂t² = c² · ∂²u/∂x²

    初始条件：u(x, 0) = u₀(x), ∂u/∂t(x, 0) = v₀(x)

    算法：显式中心差分
    u[n+1,j] = 2*u[n,j] - u[n-1,j] + r²*(u[n,j+1] - 2*u[n,j] + u[n,j-1])

    稳定性条件（CFL）：r = c·Δt/Δx ≤ 1

    Args:
        u0: 初始位移
        v0: 初始速度
        c: 波速
        x_span: 空间范围
        t_span: 时间范围
        bc_type: 边界条件类型
        bc_values: 边界值

    Returns:
        PDEResult
    """
    nx = len(u0)
    x = np.linspace(x_span[0], x_span[1], nx)
    dx = x[1] - x[0]

    # 时间步长（CFL 条件）
    dt = 0.9 * dx / c  # CFL number < 1
    nt = int((t_span[1] - t_span[0]) / dt) + 1
    t = np.linspace(t_span[0], t_span[1], nt)
    dt = t[1] - t[0]

    r = c * dt / dx
    r2 = r ** 2

    # 初始化
    u = np.zeros((nt, nx))
    u[0, :] = u0

    # 第一步使用初始速度
    u[1, 1:-1] = (u[0, 1:-1] + dt * v0[1:-1] +
                  0.5 * r2 * (u[0, 2:] - 2 * u[0, 1:-1] + u[0, :-2]))

    # 边界条件
    if bc_type == 'dirichlet':
        u[1, 0] = bc_values[0]
        u[1, -1] = bc_values[1]

    # 时间推进
    for n in range(1, nt - 1):
        u[n + 1, 1:-1] = (2 * u[n, 1:-1] - u[n - 1, 1:-1] +
                          r2 * (u[n, 2:] - 2 * u[n, 1:-1] + u[n, :-2]))

        if bc_type == 'dirichlet':
            u[n + 1, 0] = bc_values[0]
            u[n + 1, -1] = bc_values[1]

    return PDEResult(x=x, t=t, u=u, success=True, message="成功")


def laplace_equation_2d(f: np.ndarray, bc: dict,
                        x_span: Tuple[float, float],
                        y_span: Tuple[float, float],
                        tol: float = 1e-6,
                        max_iter: int = 10000) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    二维 Laplace/Poisson 方程求解器

    求解：∇²u = f（Poisson）或 ∇²u = 0（Laplace）

    使用 Gauss-Seidel 迭代和 SOR 加速。

    五点差分格式：
    (u[i+1,j] + u[i-1,j] + u[i,j+1] + u[i,j-1] - 4*u[i,j]) / h² = f[i,j]

    Args:
        f: 源项（对于 Laplace 方程为零矩阵）
        bc: 边界条件字典 {'left': array, 'right': array, 'top': array, 'bottom': array}
        x_span: x 范围
        y_span: y 范围
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (x, y, u): 网格和解
    """
    ny, nx = f.shape
    x = np.linspace(x_span[0], x_span[1], nx)
    y = np.linspace(y_span[0], y_span[1], ny)
    dx = x[1] - x[0]
    dy = y[1] - y[0]

    # 初始化
    u = np.zeros((ny, nx))

    # 设置边界条件
    if 'left' in bc:
        u[:, 0] = bc['left']
    if 'right' in bc:
        u[:, -1] = bc['right']
    if 'bottom' in bc:
        u[0, :] = bc['bottom']
    if 'top' in bc:
        u[-1, :] = bc['top']

    # SOR 参数
    omega = 1.5  # 超松弛因子

    # Gauss-Seidel 迭代（带 SOR）
    for iteration in range(max_iter):
        u_old = u.copy()

        for j in range(1, ny - 1):
            for i in range(1, nx - 1):
                u_gs = 0.25 * (u[j, i + 1] + u[j, i - 1] +
                               u[j + 1, i] + u[j - 1, i] -
                               dx * dy * f[j, i])
                u[j, i] = (1 - omega) * u[j, i] + omega * u_gs

        # 检查收敛
        diff = np.max(np.abs(u - u_old))
        if diff < tol:
            break

    return x, y, u


# ==================== 第四部分：谱方法 ====================

def chebyshev_differentiation_matrix(N: int) -> Tuple[np.ndarray, np.ndarray]:
    """
    Chebyshev 微分矩阵

    在 Chebyshev 配点上构建微分矩阵。

    配点：x_j = cos(jπ/N), j = 0, 1, ..., N

    微分矩阵 D 满足：(Df)_i ≈ f'(x_i)

    参考：
    - Trefethen: "Spectral Methods in MATLAB"

    Args:
        N: 配点数 - 1

    Returns:
        (x, D): 配点和微分矩阵
    """
    # Chebyshev 配点
    x = np.cos(np.pi * np.arange(N + 1) / N)

    # 构建微分矩阵
    c = np.ones(N + 1)
    c[0] = 2
    c[N] = 2
    c = c * ((-1) ** np.arange(N + 1))

    X = np.tile(x, (N + 1, 1))
    dX = X - X.T

    D = np.outer(c, 1 / c) / (dX + np.eye(N + 1))
    D = D - np.diag(D.sum(axis=1))

    return x, D


def spectral_ode_solve(L: np.ndarray, f: np.ndarray,
                       bc: Tuple[Tuple[int, float], Tuple[int, float]]) -> np.ndarray:
    """
    使用谱方法求解常微分方程

    求解 Lu = f，其中 L 是通过 Chebyshev 微分矩阵构建的算子。

    Args:
        L: 微分算子矩阵
        f: 右端项
        bc: 边界条件 ((index1, value1), (index2, value2))

    Returns:
        解向量
    """
    N = len(f) - 1

    # 复制矩阵和右端项
    A = L.copy()
    b = f.copy()

    # 施加边界条件
    for idx, val in bc:
        A[idx, :] = 0
        A[idx, idx] = 1
        b[idx] = val

    # 求解
    u = np.linalg.solve(A, b)

    return u


def spectral_poisson_2d(f: Callable, bc: dict, N: int) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    使用 Chebyshev 谱方法求解二维 Poisson 方程

    ∇²u = f(x, y) on [-1, 1] × [-1, 1]

    参考：
    - Trefethen: "Spectral Methods in MATLAB", Chapter 16

    Args:
        f: 源函数 f(x, y)
        bc: 边界条件
        N: 每个方向的配点数 - 1

    Returns:
        (x, y, u): 网格和解
    """
    # Chebyshev 微分矩阵
    x, D = chebyshev_differentiation_matrix(N)
    y = x.copy()

    # 二阶微分
    D2 = D @ D

    # 二维 Laplacian（Kronecker 积形式）
    I = np.eye(N + 1)
    L = np.kron(I, D2) + np.kron(D2, I)

    # 右端项
    X, Y = np.meshgrid(x, y)
    F = np.array([[f(xi, yj) for xi in x] for yj in y])

    # 展平
    b = F.flatten()

    # 边界条件（简化处理）
    # 设置边界行
    for j in range(N + 1):
        # 底边 (y = -1)
        idx = j
        L[idx, :] = 0
        L[idx, idx] = 1
        b[idx] = bc.get('bottom', 0) if np.isscalar(bc.get('bottom', 0)) else bc['bottom'][j]

        # 顶边 (y = 1)
        idx = N * (N + 1) + j
        L[idx, :] = 0
        L[idx, idx] = 1
        b[idx] = bc.get('top', 0) if np.isscalar(bc.get('top', 0)) else bc['top'][j]

    for i in range(N + 1):
        # 左边 (x = -1)
        idx = i * (N + 1)
        L[idx, :] = 0
        L[idx, idx] = 1
        b[idx] = bc.get('left', 0) if np.isscalar(bc.get('left', 0)) else bc['left'][i]

        # 右边 (x = 1)
        idx = i * (N + 1) + N
        L[idx, :] = 0
        L[idx, idx] = 1
        b[idx] = bc.get('right', 0) if np.isscalar(bc.get('right', 0)) else bc['right'][i]

    # 求解
    u_flat = np.linalg.solve(L, b)
    u = u_flat.reshape(N + 1, N + 1)

    return x, y, u


# ==================== 第五部分：有限元法基础 ====================

def fem_1d_poisson(f: Callable, a: float, b: float, n_elements: int,
                   bc: Tuple[float, float]) -> Tuple[np.ndarray, np.ndarray]:
    """
    一维 Poisson 方程有限元求解

    -u'' = f(x), u(a) = bc[0], u(b) = bc[1]

    使用线性基函数（P1 有限元）。

    算法：
    1. 划分区间为 n 个单元
    2. 使用线性帽函数作为基函数
    3. 组装刚度矩阵和载荷向量
    4. 施加边界条件
    5. 求解线性系统

    参考：
    - Brenner & Scott: "The Mathematical Theory of Finite Element Methods"

    Args:
        f: 源函数
        a, b: 区间端点
        n_elements: 单元数
        bc: Dirichlet 边界条件

    Returns:
        (x, u): 节点和解
    """
    n_nodes = n_elements + 1
    x = np.linspace(a, b, n_nodes)
    h = (b - a) / n_elements

    # 刚度矩阵（三对角）
    K = np.zeros((n_nodes, n_nodes))
    for i in range(n_elements):
        # 局部刚度矩阵
        k_local = np.array([[1, -1], [-1, 1]]) / h

        # 组装到全局矩阵
        K[i:i+2, i:i+2] += k_local

    # 载荷向量（使用高斯积分）
    F = np.zeros(n_nodes)
    for i in range(n_elements):
        x_mid = (x[i] + x[i + 1]) / 2
        f_mid = f(x_mid)

        # 局部载荷（线性基函数）
        F[i] += f_mid * h / 2
        F[i + 1] += f_mid * h / 2

    # 施加 Dirichlet 边界条件
    K[0, :] = 0
    K[0, 0] = 1
    F[0] = bc[0]

    K[-1, :] = 0
    K[-1, -1] = 1
    F[-1] = bc[1]

    # 求解
    u = np.linalg.solve(K, F)

    return x, u


def fem_1d_elasticity(E: float, A: float, L: float, n_elements: int,
                      forces: List[Tuple[int, float]],
                      bc: List[int]) -> Tuple[np.ndarray, np.ndarray]:
    """
    一维弹性杆有限元分析

    EA·u'' = 0，带有节点力和位移边界条件

    Args:
        E: 弹性模量
        A: 截面积
        L: 总长度
        n_elements: 单元数
        forces: 节点力列表 [(node_index, force_value), ...]
        bc: 固定位移的节点索引

    Returns:
        (x, u): 节点位置和位移
    """
    n_nodes = n_elements + 1
    x = np.linspace(0, L, n_nodes)
    h = L / n_elements

    # 刚度矩阵
    k_element = E * A / h
    K = np.zeros((n_nodes, n_nodes))

    for i in range(n_elements):
        K[i, i] += k_element
        K[i, i + 1] -= k_element
        K[i + 1, i] -= k_element
        K[i + 1, i + 1] += k_element

    # 载荷向量
    F = np.zeros(n_nodes)
    for node_idx, force in forces:
        F[node_idx] += force

    # 施加边界条件（置大数法）
    penalty = 1e20
    for idx in bc:
        K[idx, idx] += penalty
        F[idx] = 0  # u = 0

    # 求解
    u = np.linalg.solve(K, F)

    return x, u


# ==================== 导出 ====================

__all__ = [
    # 边值问题
    'BVPResult', 'bvp_solve', 'shooting_method',

    # 延迟微分方程
    'DDEResult', 'dde_solve',

    # 偏微分方程
    'PDEResult', 'heat_equation_1d', 'wave_equation_1d', 'laplace_equation_2d',

    # 谱方法
    'chebyshev_differentiation_matrix', 'spectral_ode_solve', 'spectral_poisson_2d',

    # 有限元
    'fem_1d_poisson', 'fem_1d_elasticity',
]
