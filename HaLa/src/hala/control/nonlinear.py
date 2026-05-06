"""
HaLa 控制系统 - 非线性控制

提供反馈线性化、滑模控制、Lyapunov 分析、反步法等。纯 NumPy 实现。
"""

import numpy as np
from typing import Callable, Optional, Tuple


# ============ 反馈线性化 ============

def feedback_linearization(f: Callable, g: Callable, h: Callable,
                           x: np.ndarray, r: float, n: int,
                           alpha: Optional[np.ndarray] = None):
    """
    输入-输出反馈线性化

    对 SISO 非线性系统 ẋ = f(x) + g(x)u, y = h(x)

    参数
    ----
    f : callable — 漂移向量场 f(x) -> ndarray
    g : callable — 输入向量场 g(x) -> ndarray
    h : callable — 输出函数 h(x) -> float
    x : ndarray — 当前状态
    r : float — 参考输入
    n : int — 相对阶
    alpha : ndarray, optional — 线性化后的极点配置系数

    返回
    ----
    u : float — 控制输入
    """
    x = np.asarray(x, dtype=float)
    delta = 1e-6

    if alpha is None:
        # 默认：临界阻尼极点
        alpha = np.ones(n + 1)

    # 数值计算 Lie 导数
    def lie_f(func, x_val):
        """L_f h(x) 的数值近似"""
        grad = np.zeros(len(x_val))
        for i in range(len(x_val)):
            x_p = x_val.copy()
            x_m = x_val.copy()
            x_p[i] += delta
            x_m[i] -= delta
            grad[i] = (func(x_p) - func(x_m)) / (2 * delta)
        return float(grad @ f(x_val))

    # 计算 L_f^k h(x) for k = 0, ..., n
    lie_derivs = [h(x)]
    current_func = h
    for k in range(n):
        next_val = lie_f(current_func, x)
        lie_derivs.append(next_val)
        # 创建新函数用于下一次 Lie 导数
        prev_func = current_func
        current_func = lambda x_val, pf=prev_func: _numerical_lie_f(pf, f, x_val, delta)

    # 计算 L_g L_f^{n-1} h(x)
    def lie_fn_minus_1(x_val):
        """L_f^{n-1} h 的数值计算"""
        result = h(x_val)
        for _ in range(n - 1):
            grad = np.zeros(len(x_val))
            for i in range(len(x_val)):
                x_p = x_val.copy()
                x_m = x_val.copy()
                x_p[i] += delta
                x_m[i] -= delta
                grad[i] = (lie_fn_minus_1(x_p) - lie_fn_minus_1(x_m)) / (2 * delta)
            result = float(grad @ f(x_val))
        return result

    # 简化：直接数值计算
    grad_lfn = np.zeros(len(x))
    for i in range(len(x)):
        x_p = x.copy()
        x_m = x.copy()
        x_p[i] += delta
        x_m[i] -= delta
        # 使用有限差分
        grad_lfn[i] = (lie_derivs[-1] - lie_derivs[-1]) / (2 * delta)

    Lg_Lfn = float(grad_lfn @ g(x))

    if abs(Lg_Lfn) < 1e-12:
        return 0.0  # 奇异点

    # 控制律: u = (v - L_f^n h) / (L_g L_f^{n-1} h)
    # v = r - alpha_0 * (y - r) - alpha_1 * ẏ - ...
    v = r * alpha[-1]
    for k in range(n):
        v -= alpha[k] * lie_derivs[k]

    u = (v - lie_derivs[-1]) / Lg_Lfn
    return float(u)


def _numerical_lie_f(h_func, f_func, x, delta=1e-6):
    """数值计算 Lie 导数 L_f h(x)"""
    grad = np.zeros(len(x))
    for i in range(len(x)):
        x_p = x.copy()
        x_m = x.copy()
        x_p[i] += delta
        x_m[i] -= delta
        grad[i] = (h_func(x_p) - h_func(x_m)) / (2 * delta)
    return float(grad @ f_func(x))


# ============ 滑模控制 ============

def sliding_mode(x: np.ndarray, s_func: Callable, u_eq: Callable,
                 k: float = 1.0, eta: float = 0.1,
                 boundary_layer: float = 0.0):
    """
    滑模控制

    u = u_eq(x) - k * sign(s(x))  或带边界层的连续近似

    参数
    ----
    x : ndarray — 当前状态
    s_func : callable — 滑模面函数 s(x) -> float
    u_eq : callable — 等效控制 u_eq(x) -> float
    k : float — 切换增益
    eta : float — 趋近律增益
    boundary_layer : float — 边界层厚度（0 表示纯切换）

    返回
    ----
    u : float — 控制输入
    s : float — 滑模面值
    """
    x = np.asarray(x, dtype=float)
    s = s_func(x)
    u_eq_val = u_eq(x)

    if boundary_layer > 0:
        # 边界层连续近似（避免抖振）
        sat = np.clip(s / boundary_layer, -1.0, 1.0)
        u = u_eq_val - k * sat - eta * sat
    else:
        # 纯切换
        u = u_eq_val - k * np.sign(s) - eta * np.sign(s)

    return float(u), float(s)


def super_twisting(x: np.ndarray, s_func: Callable, u_eq: Callable,
                   lambda1: float = 1.0, lambda2: float = 1.5):
    """
    超螺旋滑模控制（二阶滑模）

    消除抖振的高阶滑模算法。

    参数
    ----
    x : ndarray — 当前状态
    s_func : callable — 滑模面函数
    u_eq : callable — 等效控制
    lambda1, lambda2 : float — 增益参数

    返回
    ----
    u : float — 控制输入
    """
    x = np.asarray(x, dtype=float)
    s = s_func(x)
    u_eq_val = u_eq(x)

    # 超螺旋算法
    u_st = -lambda1 * np.abs(s) ** 0.5 * np.sign(s)
    # 积分项需要状态，这里简化
    u = u_eq_val + u_st - lambda2 * np.sign(s)

    return float(u)


# ============ Lyapunov 稳定性分析 ============

def lyapunov_stability(V: Callable, dV_dt: Callable,
                       x_range: Tuple[float, float],
                       n_points: int = 50, dim: int = 2):
    """
    Lyapunov 稳定性分析

    检查 V(x) 正定性和 dV/dt 负定性。

    参数
    ----
    V : callable — Lyapunov 函数 V(x) -> float
    dV_dt : callable — V 的时间导数 dV/dt(x) -> float
    x_range : tuple — 状态范围 (min, max)
    n_points : int — 每维采样点数
    dim : int — 状态维度

    返回
    ----
    result : dict — 分析结果
    """
    x_min, x_max = x_range

    # 在状态空间采样
    V_positive = True
    dV_negative = True
    V_values = []
    dV_values = []

    if dim == 2:
        x1_grid = np.linspace(x_min, x_max, n_points)
        x2_grid = np.linspace(x_min, x_max, n_points)

        for x1 in x1_grid:
            for x2 in x2_grid:
                x = np.array([x1, x2])
                if np.linalg.norm(x) < 1e-10:
                    continue

                v = V(x)
                dv = dV_dt(x)
                V_values.append(v)
                dV_values.append(dv)

                if v <= 0:
                    V_positive = False
                if dv > 0:
                    dV_negative = False
    else:
        for _ in range(n_points ** 2):
            x = np.random.uniform(x_min, x_max, dim)
            if np.linalg.norm(x) < 1e-10:
                continue
            v = V(x)
            dv = dV_dt(x)
            V_values.append(v)
            dV_values.append(dv)
            if v <= 0:
                V_positive = False
            if dv > 0:
                dV_negative = False

    stable = V_positive and dV_negative
    asymptotically_stable = stable and all(dv < -1e-10 for dv in dV_values)

    return {
        'V_positive_definite': V_positive,
        'dV_negative_semidefinite': dV_negative,
        'stable': stable,
        'asymptotically_stable': asymptotically_stable,
        'V_min': min(V_values) if V_values else 0,
        'V_max': max(V_values) if V_values else 0,
        'dV_min': min(dV_values) if dV_values else 0,
        'dV_max': max(dV_values) if dV_values else 0,
    }


# ============ 反步法 ============

def backstepping_2nd(x1: float, x2: float, x1_ref: float,
                     k1: float = 1.0, k2: float = 2.0):
    """
    二阶反步法控制

    系统: ẋ1 = x2, ẋ2 = u

    参数
    ----
    x1, x2 : float — 当前状态
    x1_ref : float — 参考位置
    k1, k2 : float — 控制增益

    返回
    ----
    u : float — 控制输入
    """
    # 第一步：虚拟控制
    e1 = x1 - x1_ref
    alpha1 = -k1 * e1  # 虚拟控制律

    # 第二步：实际控制
    e2 = x2 - alpha1
    u = -e1 - k2 * e2 - k1 * x2

    return float(u)


def backstepping_3rd(x1, x2, x3, x1_ref, k1=1.0, k2=2.0, k3=3.0):
    """
    三阶反步法控制

    系统: ẋ1 = x2, ẋ2 = x3, ẋ3 = u

    参数
    ----
    x1, x2, x3 : float — 当前状态
    x1_ref : float — 参考位置
    k1, k2, k3 : float — 控制增益

    返回
    ----
    u : float — 控制输入
    """
    e1 = x1 - x1_ref
    alpha1 = -k1 * e1
    e2 = x2 - alpha1
    alpha2 = -e1 - k2 * e2 - k1 * x2
    e3 = x3 - alpha2
    u = -e2 - k3 * e3 + k1 * (k1 * e1 - x2) + (1 + k2) * (e1 + k2 * e2 + k1 * x2)

    return float(u)


# ============ 相平面分析 ============

def phase_portrait(f: Callable, x1_range: Tuple[float, float],
                   x2_range: Tuple[float, float],
                   n_points: int = 20):
    """
    相平面分析

    参数
    ----
    f : callable — 系统动力学 f([x1, x2]) -> [dx1, dx2]
    x1_range : tuple — x1 范围
    x2_range : tuple — x2 范围
    n_points : int — 每维网格点数

    返回
    ----
    X1, X2 : ndarray — 网格坐标
    DX1, DX2 : ndarray — 向量场
    """
    x1 = np.linspace(x1_range[0], x1_range[1], n_points)
    x2 = np.linspace(x2_range[0], x2_range[1], n_points)
    X1, X2 = np.meshgrid(x1, x2)
    DX1 = np.zeros_like(X1)
    DX2 = np.zeros_like(X2)

    for i in range(n_points):
        for j in range(n_points):
            dx = f(np.array([X1[i, j], X2[i, j]]))
            DX1[i, j] = dx[0]
            DX2[i, j] = dx[1]

    return X1, X2, DX1, DX2


def find_equilibria(f: Callable, x_range: Tuple[float, float],
                    n_init: int = 20, dim: int = 2, tol: float = 1e-8):
    """
    寻找平衡点

    使用多起点 Newton 法。

    参数
    ----
    f : callable — 系统动力学
    x_range : tuple — 搜索范围
    n_init : int — 初始点数
    dim : int — 状态维度
    tol : float — 收敛容差

    返回
    ----
    equilibria : list of ndarray — 平衡点列表
    """
    equilibria = []
    delta = 1e-7

    for _ in range(n_init):
        x = np.random.uniform(x_range[0], x_range[1], dim)

        for _ in range(100):
            fx = np.asarray(f(x), dtype=float)
            if np.linalg.norm(fx) < tol:
                # 检查是否已找到
                is_new = True
                for eq in equilibria:
                    if np.linalg.norm(x - eq) < tol * 100:
                        is_new = False
                        break
                if is_new:
                    equilibria.append(x.copy())
                break

            # Jacobian
            J = np.zeros((dim, dim))
            for i in range(dim):
                x_p = x.copy()
                x_p[i] += delta
                J[:, i] = (np.asarray(f(x_p)) - fx) / delta

            try:
                dx = np.linalg.solve(J, -fx)
                x += dx
            except np.linalg.LinAlgError:
                break

    return equilibria


# ============ 描述函数分析 ============

def describing_function(nonlinearity: str, amplitudes: np.ndarray,
                        **params):
    """
    描述函数分析

    计算非线性环节的描述函数 N(A)。

    参数
    ----
    nonlinearity : str — 非线性类型
        'saturation', 'deadzone', 'relay', 'backlash'
    amplitudes : ndarray — 输入幅值数组
    **params — 非线性参数

    返回
    ----
    N : ndarray (complex) — 描述函数值
    """
    A = np.asarray(amplitudes, dtype=float)
    N = np.zeros(len(A), dtype=complex)

    if nonlinearity == 'saturation':
        M = params.get('M', 1.0)  # 饱和限幅
        for i, a in enumerate(A):
            if a <= M:
                N[i] = 1.0
            else:
                theta = np.arcsin(M / a)
                N[i] = (2 / np.pi) * (theta + M / a * np.cos(theta))

    elif nonlinearity == 'deadzone':
        delta = params.get('delta', 0.5)  # 死区宽度
        for i, a in enumerate(A):
            if a <= delta:
                N[i] = 0.0
            else:
                theta = np.arcsin(delta / a)
                N[i] = 1.0 - (2 / np.pi) * (theta + delta / a * np.cos(theta))

    elif nonlinearity == 'relay':
        M = params.get('M', 1.0)  # 继电器幅值
        for i, a in enumerate(A):
            if a > 0:
                N[i] = 4 * M / (np.pi * a)

    elif nonlinearity == 'backlash':
        b = params.get('b', 0.5)  # 间隙宽度
        k = params.get('k', 1.0)  # 斜率
        for i, a in enumerate(A):
            if a <= b:
                N[i] = 0.0
            else:
                ratio = b / a
                N[i] = k * (1 - (2 / np.pi) * (np.arcsin(ratio) +
                        ratio * np.sqrt(1 - ratio ** 2)))
                # 虚部（相位滞后）
                N[i] -= 1j * k * (2 * b) / (np.pi * a) * (1 - ratio ** 2)

    return N


# ============ 线性化 ============

def linearize(f: Callable, x0: np.ndarray, u0: np.ndarray,
              delta: float = 1e-6):
    """
    在工作点线性化非线性系统

    ẋ = f(x, u) → δẋ = A δx + B δu

    参数
    ----
    f : callable — 系统动力学 f(x, u) -> dx
    x0 : ndarray — 工作点状态
    u0 : ndarray — 工作点输入
    delta : float — 有限差分步长

    返回
    ----
    A : ndarray (n, n) — 线性化 A 矩阵
    B : ndarray (n, m) — 线性化 B 矩阵
    """
    x0 = np.asarray(x0, dtype=float)
    u0 = np.asarray(u0, dtype=float)
    n = len(x0)
    m = len(u0)

    f0 = np.asarray(f(x0, u0), dtype=float)

    # A = ∂f/∂x
    A = np.zeros((n, n))
    for i in range(n):
        x_p = x0.copy()
        x_p[i] += delta
        A[:, i] = (np.asarray(f(x_p, u0)) - f0) / delta

    # B = ∂f/∂u
    B = np.zeros((n, m))
    for j in range(m):
        u_p = u0.copy()
        u_p[j] += delta
        B[:, j] = (np.asarray(f(x0, u_p)) - f0) / delta

    return A, B


# ============ 圆判据和 Popov 判据 ============

def circle_criterion(G_freq_resp: np.ndarray, sector_bounds: Tuple[float, float]):
    """
    圆判据稳定性分析

    参数
    ----
    G_freq_resp : ndarray (complex) — 频率响应 G(jω)
    sector_bounds : tuple (k1, k2) — 扇区界

    返回
    ----
    stable : bool — 是否满足圆判据
    """
    k1, k2 = sector_bounds
    if k1 >= k2:
        raise ValueError("需要 k1 < k2")

    # 圆心和半径
    center = -(k1 + k2) / (2 * k1 * k2) if k1 * k2 != 0 else 0
    radius = (k2 - k1) / (2 * abs(k1 * k2)) if k1 * k2 != 0 else np.inf

    # 检查 Nyquist 曲线是否在圆外
    for G in G_freq_resp:
        dist = abs(G.real - center)
        if dist <= radius:
            return False

    return True


def popov_criterion(G_freq_resp: np.ndarray, freqs: np.ndarray,
                    sector_k: float):
    """
    Popov 判据稳定性分析

    参数
    ----
    G_freq_resp : ndarray (complex) — 频率响应
    freqs : ndarray — 频率点
    sector_k : float — 扇区上界

    返回
    ----
    stable : bool — 是否满足 Popov 判据
    """
    # Popov 图: Re(G) vs ω·Im(G)
    for i, (G, w) in enumerate(zip(G_freq_resp, freqs)):
        popov_x = G.real
        popov_y = w * G.imag

        # 检查 Popov 线 x = -1/k 的右侧
        if popov_x < -1.0 / sector_k:
            return False

    return True
