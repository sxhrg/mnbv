"""
HaLa 控制系统时域响应模块

提供阶跃响应、脉冲响应、初始条件响应、强迫响应等功能。
纯 numpy 实现，不依赖 python-control。
"""

import numpy as np
from typing import Optional, Tuple
from dataclasses import dataclass

from hala.control.core import TransferFunction, StateSpace


# ---------------------------------------------------------------------------
# 内部工具：TF -> SS 转换（可控标准型）
# ---------------------------------------------------------------------------

def _tf_to_ss(sys: TransferFunction) -> StateSpace:
    """将 TransferFunction 转换为 StateSpace（可控标准型）。"""
    num = np.atleast_1d(np.array(sys.num, dtype=float))
    den = np.atleast_1d(np.array(sys.den, dtype=float))

    # 归一化使首项系数为 1
    if den[0] != 0:
        num = num / den[0]
        den = den / den[0]

    n = len(den) - 1  # 系统阶数
    if n == 0:
        # 纯增益
        A = np.zeros((0, 0))
        B = np.zeros((0, 1))
        C = np.zeros((1, 0))
        D = np.array([[num[0] if len(num) > 0 else 0.0]])
        return StateSpace(A, B, C, D, dt=sys.dt)

    # 补齐 num 使其与 den 同长
    num_padded = np.zeros(n + 1)
    num_padded[n + 1 - len(num):] = num

    # 可控标准型（伴随矩阵形式）
    A = np.zeros((n, n))
    if n > 1:
        A[:n - 1, 1:] = np.eye(n - 1)
    for i in range(n):
        A[n - 1, i] = -den[n - i]

    B = np.zeros((n, 1))
    B[n - 1, 0] = 1.0

    # D = b_0, C = [b_n - a_n*b_0, ..., b_1 - a_1*b_0]
    d = num_padded[0]
    C = np.zeros((1, n))
    for i in range(n):
        C[0, i] = num_padded[n - i] - den[n - i] * d

    D = np.array([[d]])

    return StateSpace(A, B, C, D, dt=sys.dt)


def _ensure_ss(sys) -> StateSpace:
    """确保系统为 StateSpace 形式。"""
    if isinstance(sys, StateSpace):
        return sys
    if isinstance(sys, TransferFunction):
        return _tf_to_ss(sys)
    raise TypeError("sys 必须是 TransferFunction 或 StateSpace")


def _get_ABCD(sys):
    """从 StateSpace 中提取 A, B, C, D 为 2D numpy 数组。"""
    ss = _ensure_ss(sys)
    A = np.atleast_2d(np.array(ss.A, dtype=float))
    B = np.atleast_2d(np.array(ss.B, dtype=float))
    C = np.atleast_2d(np.array(ss.C, dtype=float))
    D = np.atleast_2d(np.array(ss.D, dtype=float))
    return A, B, C, D


# ---------------------------------------------------------------------------
# 矩阵指数：缩放-平方 + Padé 近似
# ---------------------------------------------------------------------------

def _matrix_exponential(A: np.ndarray, t: float) -> np.ndarray:
    """
    计算矩阵指数 expm(A * t)

    使用缩放-平方法（scaling and squaring）配合 [6/6] Padé 近似。

    参数
    ----
    A : ndarray
        方阵 (n x n)
    t : float
        时间标量

    返回
    ----
    ndarray
        expm(A * t)，形状 (n x n)
    """
    n = A.shape[0]
    if n == 0:
        return np.zeros((0, 0))

    At = A * t

    # 缩放：找到 j 使得 ||At / 2^j|| < 1
    norm_At = np.linalg.norm(At, ord=np.inf)
    if norm_At == 0:
        return np.eye(n)

    j = max(0, int(np.ceil(np.log2(norm_At + 1))))
    As = At / (2 ** j)

    # [6/6] Padé 近似: expm(As) ≈ N(As) / D(As)
    # 系数 c_k = (2p - k)! p! / ((2p)! k! (p-k)!)  其中 p = 6
    p = 6
    I = np.eye(n)
    As2 = As @ As
    As4 = As2 @ As2
    As6 = As4 @ As2

    # [6/6] Padé 系数: c_k = (12-k)! * 6! / (12! * k! * (6-k)!)
    c = np.zeros(7)
    from math import factorial
    for k in range(7):
        c[k] = factorial(12 - k) * factorial(6) / (factorial(12) * factorial(k) * factorial(6 - k))

    # U = c1*As + c3*As^3 + c5*As^5
    # V = c0*I + c2*As^2 + c4*As^4 + c6*As^6
    U = c[1] * As + c[3] * (As2 @ As) + c[5] * (As4 @ As)
    V = c[0] * I + c[2] * As2 + c[4] * As4 + c[6] * As6

    # N = V + U, D = V - U
    # expm(As) = D^{-1} N
    N = V + U
    Dm = V - U
    expAs = np.linalg.solve(Dm, N)

    # 反缩放：平方 j 次
    for _ in range(j):
        expAs = expAs @ expAs

    return expAs


# ---------------------------------------------------------------------------
# 自动时间向量
# ---------------------------------------------------------------------------

def _auto_time_vector(sys, n_points: int = 1000) -> np.ndarray:
    """
    根据系统极点自动确定合适的时间向量。

    参数
    ----
    sys : TransferFunction 或 StateSpace
        系统对象
    n_points : int
        时间点数量

    返回
    ----
    ndarray
        时间向量
    """
    A, _, _, _ = _get_ABCD(sys)
    n = A.shape[0]

    if n == 0:
        return np.linspace(0, 10, n_points)

    p = np.linalg.eigvals(A)
    if len(p) == 0:
        return np.linspace(0, 10, n_points)

    # 根据最慢极点确定仿真时长
    # 对于稳定极点，时间常数 tau = 1/|Re(p)|
    real_parts = np.real(p)
    stable_mask = real_parts < -1e-10
    if np.any(stable_mask):
        slowest_tau = 1.0 / np.min(np.abs(real_parts[stable_mask]))
        t_final = max(7 * slowest_tau, 1.0)
    else:
        # 不稳定或边界极点
        abs_p = np.abs(p[np.abs(p) > 1e-10])
        if len(abs_p) > 0:
            t_final = 10.0 / np.min(abs_p)
        else:
            t_final = 10.0

    # 根据最快极点确定采样密度（确保不会太长）
    t_final = min(t_final, 1000.0)

    return np.linspace(0, t_final, n_points)


# ---------------------------------------------------------------------------
# 响应数据类
# ---------------------------------------------------------------------------

@dataclass
class TimeResponse:
    """时域响应结果"""
    time: np.ndarray       # 时间向量
    output: np.ndarray     # 输出响应
    state: np.ndarray = None  # 状态轨迹（可选）

    def __iter__(self):
        yield self.time
        yield self.output

    def plot(self, title: str = "时域响应", xlabel: str = "时间 (s)",
             ylabel: str = "幅度", **kwargs):
        """绘制响应曲线"""
        import matplotlib.pyplot as plt

        fig, ax = plt.subplots(figsize=(10, 6))
        ax.plot(self.time, self.output, **kwargs)
        ax.set_xlabel(xlabel)
        ax.set_ylabel(ylabel)
        ax.set_title(title)
        ax.grid(True, alpha=0.3)
        plt.tight_layout()
        return fig, ax


# ---------------------------------------------------------------------------
# RK4 积分器
# ---------------------------------------------------------------------------

def _rk4_step(f, t, x, h):
    """单步 4 阶 Runge-Kutta。"""
    k1 = f(t, x)
    k2 = f(t + h / 2, x + h / 2 * k1)
    k3 = f(t + h / 2, x + h / 2 * k2)
    k4 = f(t + h, x + h * k3)
    return x + (h / 6) * (k1 + 2 * k2 + 2 * k3 + k4)


# ---------------------------------------------------------------------------
# 阶跃响应
# ---------------------------------------------------------------------------

def step_response(sys, T=None, n_points: int = 1000) -> TimeResponse:
    """
    计算阶跃响应

    对于状态空间模型，使用矩阵指数求解 dx/dt = Ax + Bu（u=1）。
    对于传递函数，先转换为状态空间再求解。

    参数
    ----
    sys : TransferFunction 或 StateSpace
        系统对象
    T : array_like, optional
        时间向量。如果为 None，自动选择
    n_points : int
        自动生成时间向量时的点数

    返回
    ----
    tuple of ndarray
        (t, y) — 时间向量和输出响应

    示例
    ----
    >>> from hala.control.core import TransferFunction
    >>> G = TransferFunction([1], [1, 2, 1])
    >>> t, y = step_response(G)
    """
    A, B, C, D = _get_ABCD(sys)
    n = A.shape[0]

    if T is None:
        t = _auto_time_vector(sys, n_points)
    else:
        t = np.asarray(T, dtype=float)

    if n == 0:
        # 纯增益系统
        y = np.ones_like(t) * D.item()
        return TimeResponse(t, y)

    m = B.shape[1]
    u = np.ones((m, 1))  # 单位阶跃输入

    y = np.zeros(len(t))

    # 对于阶跃输入 u=const，解析解为：
    # x(t) = expm(A*t) * x0 + A^{-1}(expm(A*t) - I) * B * u
    # 当 A 可逆时。否则逐点计算。
    try:
        A_inv = np.linalg.inv(A)
        use_analytic = True
    except np.linalg.LinAlgError:
        use_analytic = False

    I_n = np.eye(n)

    for i, ti in enumerate(t):
        eAt = _matrix_exponential(A, ti)
        if use_analytic:
            x = A_inv @ (eAt - I_n) @ B @ u
        else:
            # 数值积分回退：使用 expm 逐步
            # x(t) = integral_0^t expm(A*(t-tau)) B u dtau
            # 用梯形法近似
            if i == 0:
                x = np.zeros((n, 1))
            else:
                dt_step = t[i] - t[i - 1] if i > 0 else t[1] - t[0]
                n_sub = max(int(ti / dt_step), 1) if ti > 0 else 1
                tau_vals = np.linspace(0, ti, n_sub + 1)
                dtau = tau_vals[1] - tau_vals[0] if len(tau_vals) > 1 else 0
                x = np.zeros((n, 1))
                for k in range(len(tau_vals)):
                    eA_ttau = _matrix_exponential(A, ti - tau_vals[k])
                    weight = dtau if (0 < k < len(tau_vals) - 1) else dtau / 2
                    x += weight * eA_ttau @ B @ u
        yi = C @ x + D @ u
        y[i] = yi.item()

    return TimeResponse(t, y)


# ---------------------------------------------------------------------------
# 脉冲响应
# ---------------------------------------------------------------------------

def impulse_response(sys, T=None, n_points: int = 1000) -> TimeResponse:
    """
    计算脉冲响应

    对于状态空间模型：y(t) = C @ expm(A*t) @ B  （D*delta(t) 项在 t>0 时为零）
    t=0 时输出包含 D 项的贡献。

    参数
    ----
    sys : TransferFunction 或 StateSpace
        系统对象
    T : array_like, optional
        时间向量
    n_points : int
        自动生成时间向量时的点数

    返回
    ----
    tuple of ndarray
        (t, y) — 时间向量和输出响应

    示例
    ----
    >>> from hala.control.core import TransferFunction
    >>> G = TransferFunction([1], [1, 1])
    >>> t, y = impulse_response(G)
    """
    A, B, C, D = _get_ABCD(sys)
    n = A.shape[0]

    if T is None:
        t = _auto_time_vector(sys, n_points)
    else:
        t = np.asarray(T, dtype=float)

    if n == 0:
        # 纯增益系统：脉冲响应为 D*delta(t)
        y = np.zeros_like(t)
        if len(t) > 0 and t[0] == 0:
            dt = t[1] - t[0] if len(t) > 1 else 1.0
            y[0] = D.item() / dt  # 近似 delta
        return TimeResponse(t, y)

    y = np.zeros(len(t))
    for i, ti in enumerate(t):
        eAt = _matrix_exponential(A, ti)
        yi = C @ eAt @ B
        y[i] = yi.item()

    return TimeResponse(t, y)


# ---------------------------------------------------------------------------
# 初始条件响应
# ---------------------------------------------------------------------------

def initial_response(sys, T=None, X0=None, n_points: int = 1000) -> Tuple[np.ndarray, np.ndarray]:
    """
    计算初始条件响应（零输入响应）

    y(t) = C @ expm(A*t) @ X0

    参数
    ----
    sys : StateSpace 或 TransferFunction
        系统对象
    T : array_like, optional
        时间向量
    X0 : array_like, optional
        初始状态向量。如果为 None，默认全 1
    n_points : int
        自动生成时间向量时的点数

    返回
    ----
    tuple of ndarray
        (t, y) — 时间向量和输出响应
    """
    A, _, C, _ = _get_ABCD(sys)
    n = A.shape[0]

    if T is None:
        t = _auto_time_vector(sys, n_points)
    else:
        t = np.asarray(T, dtype=float)

    if n == 0:
        y = np.zeros_like(t)
        return t, y

    if X0 is None:
        X0 = np.ones((n, 1))
    else:
        X0 = np.asarray(X0, dtype=float).reshape(n, 1)

    y = np.zeros(len(t))
    for i, ti in enumerate(t):
        eAt = _matrix_exponential(A, ti)
        yi = C @ eAt @ X0
        y[i] = yi.item()

    return t, y


# ---------------------------------------------------------------------------
# 强迫响应（任意输入，RK4 积分）
# ---------------------------------------------------------------------------

def forced_response(sys, T: np.ndarray, U: np.ndarray,
                    X0=None) -> Tuple[np.ndarray, np.ndarray]:
    """
    计算强迫响应（任意输入）

    使用 4 阶 Runge-Kutta 积分状态方程：
        dx/dt = A x + B u(t)
        y = C x + D u(t)

    参数
    ----
    sys : TransferFunction 或 StateSpace
        系统对象
    T : array_like
        时间向量（等间距或非等间距）
    U : array_like
        输入信号，长度与 T 相同
    X0 : array_like, optional
        初始状态

    返回
    ----
    tuple of ndarray
        (t, y) — 时间向量和输出响应

    示例
    ----
    >>> from hala.control.core import TransferFunction
    >>> import numpy as np
    >>> G = TransferFunction([1], [1, 1])
    >>> t = np.linspace(0, 10, 1000)
    >>> u = np.sin(t)
    >>> t_out, y = forced_response(G, t, u)
    """
    A, B, C, D = _get_ABCD(sys)
    n = A.shape[0]

    t = np.asarray(T, dtype=float)
    U_arr = np.asarray(U, dtype=float)

    # 确保 U 是 1D
    if U_arr.ndim > 1:
        U_arr = U_arr.flatten()

    m = B.shape[1]  # 输入数

    if n == 0:
        # 纯增益
        y = D.item() * U_arr
        return t, y

    # 初始状态
    if X0 is None:
        x = np.zeros((n, 1))
    else:
        x = np.asarray(X0, dtype=float).reshape(n, 1)

    y = np.zeros(len(t))

    # 输入插值函数（线性插值）
    def u_interp(ti):
        idx = np.searchsorted(t, ti, side='right') - 1
        idx = max(0, min(idx, len(t) - 2))
        if t[idx + 1] == t[idx]:
            return U_arr[idx]
        alpha = (ti - t[idx]) / (t[idx + 1] - t[idx])
        return U_arr[idx] * (1 - alpha) + U_arr[idx + 1] * alpha

    # 状态方程右端函数
    def f(ti, xi):
        ui = np.array([[u_interp(ti)]]) if m == 1 else np.array([[u_interp(ti)]])
        return A @ xi + B @ ui

    # 初始输出
    u0 = np.array([[U_arr[0]]])
    y[0] = (C @ x + D @ u0).item()

    # RK4 积分
    for i in range(1, len(t)):
        h = t[i] - t[i - 1]
        if h <= 0:
            y[i] = y[i - 1]
            continue
        x = _rk4_step(f, t[i - 1], x, h)
        ui = np.array([[U_arr[i]]])
        y[i] = (C @ x + D @ ui).item()

    return t, y


# ---------------------------------------------------------------------------
# lsim（forced_response 别名）
# ---------------------------------------------------------------------------

def lsim(sys, U: np.ndarray, T: np.ndarray,
         X0=None) -> Tuple[np.ndarray, np.ndarray]:
    """
    线性系统仿真（forced_response 的别名）

    参数
    ----
    sys : TransferFunction 或 StateSpace
        系统对象
    U : array_like
        输入信号
    T : array_like
        时间向量
    X0 : array_like, optional
        初始状态

    返回
    ----
    tuple of ndarray
        (t, y) — 时间向量和输出响应
    """
    return forced_response(sys, T, U, X0)


# ---------------------------------------------------------------------------
# 阶跃响应指标
# ---------------------------------------------------------------------------

def step_info(sys) -> dict:
    """
    计算阶跃响应指标

    返回
    ----
    dict
        包含以下键：
        - 'rise_time': 上升时间（10% -> 90%）
        - 'settling_time': 调节时间（±2% 带内）
        - 'overshoot': 超调量（百分比）
        - 'peak_time': 峰值时间
        - 'peak_value': 峰值
        - 'steady_state': 稳态值

    示例
    ----
    >>> from hala.control.core import TransferFunction
    >>> G = TransferFunction([1], [1, 1.4, 1])
    >>> info = step_info(G)
    >>> print(f"超调量: {info['overshoot']:.1f}%")
    """
    # 使用较多点数以提高精度
    t, y = step_response(sys, n_points=5000)

    if len(y) == 0:
        return {
            'rise_time': np.nan,
            'settling_time': np.nan,
            'overshoot': 0.0,
            'peak_time': np.nan,
            'peak_value': np.nan,
            'steady_state': np.nan,
        }

    # 稳态值：取最后 10% 的平均值
    n_tail = max(len(y) // 10, 1)
    y_ss = np.mean(y[-n_tail:])

    if np.abs(y_ss) < 1e-15:
        y_ss_ref = 1.0  # 避免除零
    else:
        y_ss_ref = y_ss

    # 峰值
    peak_idx = np.argmax(np.abs(y))
    peak_value = y[peak_idx]
    peak_time = t[peak_idx]

    # 超调量
    if np.abs(y_ss) > 1e-15:
        overshoot = max(0.0, (peak_value - y_ss) / np.abs(y_ss) * 100)
    else:
        overshoot = 0.0

    # 上升时间（10% -> 90% 稳态值）
    y_10 = 0.1 * y_ss
    y_90 = 0.9 * y_ss
    rise_time = np.nan
    t_10 = None
    t_90 = None

    if y_ss > 0:
        for i in range(len(y)):
            if t_10 is None and y[i] >= y_10:
                t_10 = t[i]
            if t_90 is None and y[i] >= y_90:
                t_90 = t[i]
                break
    else:
        for i in range(len(y)):
            if t_10 is None and y[i] <= y_10:
                t_10 = t[i]
            if t_90 is None and y[i] <= y_90:
                t_90 = t[i]
                break

    if t_10 is not None and t_90 is not None:
        rise_time = t_90 - t_10

    # 调节时间（±2% 带）
    settling_time = np.nan
    tol_band = 0.02 * np.abs(y_ss_ref)
    # 从后往前找最后一次超出 ±2% 带的时刻
    for i in range(len(y) - 1, -1, -1):
        if np.abs(y[i] - y_ss) > tol_band:
            if i < len(y) - 1:
                settling_time = t[i + 1]
            else:
                settling_time = t[i]
            break

    return {
        'rise_time': float(rise_time),
        'settling_time': float(settling_time),
        'overshoot': float(overshoot),
        'peak_time': float(peak_time),
        'peak_value': float(peak_value),
        'steady_state': float(y_ss),
    }
