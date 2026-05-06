"""
HaLa 控制系统 - 自适应控制

提供模型参考自适应控制 (MRAC)、自校正调节器 (STR)、增益调度等。纯 NumPy 实现。
"""

import numpy as np
from typing import Optional, Tuple, List, Callable


# ============ 递推最小二乘 ============

class RLSEstimator:
    """
    递推最小二乘 (RLS) 参数估计器

    参数
    ----
    n_params : int — 参数个数
    lam : float — 遗忘因子 (0 < lam ≤ 1)
    delta : float — 初始协方差缩放
    """

    def __init__(self, n_params: int, lam: float = 0.99, delta: float = 1000.0):
        self.n_params = n_params
        self.lam = lam
        self.theta = np.zeros(n_params)
        self.P = delta * np.eye(n_params)

    def update(self, phi: np.ndarray, y: float) -> np.ndarray:
        """
        更新参数估计

        参数
        ----
        phi : ndarray (n_params,) — 回归向量
        y : float — 观测值

        返回
        ----
        theta : ndarray — 更新后的参数
        """
        phi = np.asarray(phi, dtype=float)
        e = y - phi @ self.theta

        # Kalman 增益
        Pphi = self.P @ phi
        denom = self.lam + phi @ Pphi
        K = Pphi / denom

        # 更新参数和协方差
        self.theta = self.theta + K * e
        self.P = (self.P - np.outer(K, phi @ self.P)) / self.lam

        return self.theta.copy()

    def reset(self, delta: float = 1000.0):
        """重置估计器"""
        self.theta = np.zeros(self.n_params)
        self.P = delta * np.eye(self.n_params)


def rls_estimator(y, u, na: int, nb: int, d: int = 1, lam: float = 0.99):
    """
    递推最小二乘系统辨识

    模型: y(t) = -a1*y(t-1) - ... - ana*y(t-na) + b1*u(t-d) + ... + bnb*u(t-d-nb+1)

    参数
    ----
    y : array — 输出序列
    u : array — 输入序列
    na : int — 输出阶数
    nb : int — 输入阶数
    d : int — 纯延迟
    lam : float — 遗忘因子

    返回
    ----
    theta_history : ndarray — 参数估计历史
    """
    y = np.asarray(y, dtype=float)
    u = np.asarray(u, dtype=float)
    N = len(y)
    n_params = na + nb

    estimator = RLSEstimator(n_params, lam)
    theta_history = np.zeros((N, n_params))

    for t in range(max(na, nb + d), N):
        # 构造回归向量
        phi = np.zeros(n_params)
        for i in range(na):
            phi[i] = -y[t - 1 - i]
        for i in range(nb):
            phi[na + i] = u[t - d - i]

        theta_history[t] = estimator.update(phi, y[t])

    return theta_history


# ============ 模型参考自适应控制 (MRAC) ============

class MRAC:
    """
    模型参考自适应控制 (Model Reference Adaptive Control)

    基于 MIT 规则的 MRAC 实现。

    参数
    ----
    Am : ndarray (n, n) — 参考模型 A 矩阵
    Bm : ndarray (n, 1) — 参考模型 B 矩阵
    gamma_x : float — 状态自适应增益
    gamma_r : float — 参考输入自适应增益
    """

    def __init__(self, Am: np.ndarray, Bm: np.ndarray,
                 gamma_x: float = 1.0, gamma_r: float = 1.0):
        self.Am = np.asarray(Am, dtype=float)
        self.Bm = np.asarray(Bm, dtype=float)
        self.n = Am.shape[0]
        self.gamma_x = gamma_x
        self.gamma_r = gamma_r

        # 自适应参数
        self.Kx = np.zeros((1, self.n))
        self.Kr = np.zeros((1, 1))
        self.Kr[0, 0] = 1.0

        # 参考模型状态
        self.xm = np.zeros(self.n)

    def update(self, x: np.ndarray, xm: np.ndarray, r: float, dt: float):
        """
        更新自适应参数

        参数
        ----
        x : ndarray — 实际系统状态
        xm : ndarray — 参考模型状态
        r : float — 参考输入
        dt : float — 时间步长
        """
        e = x - xm  # 跟踪误差

        # MIT 规则更新
        self.Kx -= self.gamma_x * np.outer(e, x) * dt
        self.Kr -= self.gamma_r * e.reshape(-1, 1) * r * dt

    def compute_control(self, x: np.ndarray, r: float) -> float:
        """
        计算控制输入

        参数
        ----
        x : ndarray — 当前状态
        r : float — 参考输入

        返回
        ----
        u : float — 控制输入
        """
        state_feedback = float(np.asarray(self.Kx @ x, dtype=float).reshape(-1)[0])
        reference_gain = float(np.asarray(self.Kr, dtype=float).reshape(-1)[0])
        return state_feedback + reference_gain * float(r)

    def update_reference_model(self, r: float, dt: float):
        """更新参考模型状态"""
        dxm = self.Am @ self.xm + self.Bm.flatten() * r
        self.xm += dxm * dt
        return self.xm.copy()

    def simulate(self, A, B, r_func, dt, n_steps):
        """
        闭环仿真

        参数
        ----
        A, B : ndarray — 实际系统矩阵
        r_func : callable — 参考输入函数 r(t)
        dt : float — 时间步长
        n_steps : int — 仿真步数

        返回
        ----
        t, x, xm, u : ndarray — 时间、状态、参考状态、控制输入
        """
        A = np.asarray(A, dtype=float)
        B = np.asarray(B, dtype=float).flatten()
        n = A.shape[0]

        x = np.zeros(n)
        self.xm = np.zeros(n)

        t_hist = np.zeros(n_steps)
        x_hist = np.zeros((n_steps, n))
        xm_hist = np.zeros((n_steps, n))
        u_hist = np.zeros(n_steps)

        for k in range(n_steps):
            t = k * dt
            r = r_func(t)

            u = self.compute_control(x, r)
            self.update(x, self.xm, r, dt)
            self.update_reference_model(r, dt)

            # 更新实际系统
            dx = A @ x + B * u
            x = x + dx * dt

            t_hist[k] = t
            x_hist[k] = x
            xm_hist[k] = self.xm
            u_hist[k] = u

        return t_hist, x_hist, xm_hist, u_hist


# ============ 自校正调节器 (STR) ============

class STR:
    """
    自校正调节器 (Self-Tuning Regulator)

    在线辨识 + 最小方差控制。

    参数
    ----
    na : int — 输出模型阶数
    nb : int — 输入模型阶数
    d : int — 纯延迟
    lam : float — RLS 遗忘因子
    """

    def __init__(self, na: int = 2, nb: int = 2, d: int = 1, lam: float = 0.99):
        self.na = na
        self.nb = nb
        self.d = d
        self.n_params = na + nb
        self.estimator = RLSEstimator(self.n_params, lam)

        # 历史数据
        self.y_hist = np.zeros(na + 1)
        self.u_hist = np.zeros(nb + d)

    def rls_update(self, y: float, u: float) -> np.ndarray:
        """
        更新参数估计

        参数
        ----
        y : float — 当前输出
        u : float — 当前输入

        返回
        ----
        theta : ndarray — 当前参数估计
        """
        # 移位历史
        self.y_hist = np.roll(self.y_hist, 1)
        self.y_hist[0] = y
        self.u_hist = np.roll(self.u_hist, 1)
        self.u_hist[0] = u

        # 构造回归向量
        phi = np.zeros(self.n_params)
        for i in range(self.na):
            phi[i] = -self.y_hist[i + 1]
        for i in range(self.nb):
            phi[self.na + i] = self.u_hist[self.d + i]

        return self.estimator.update(phi, y)

    def compute_control(self, y_ref: float) -> float:
        """
        最小方差控制律

        参数
        ----
        y_ref : float — 参考输出

        返回
        ----
        u : float — 控制输入
        """
        theta = self.estimator.theta
        a = theta[:self.na]
        b = theta[self.na:]

        if abs(b[0]) < 1e-10:
            return 0.0

        # 最小方差: u = (y_ref + a1*y(t) + ... + ana*y(t-na+1)) / b1
        predicted = 0.0
        for i in range(self.na):
            predicted += a[i] * self.y_hist[i]

        u = (y_ref + predicted) / b[0]
        return float(u)


# ============ 增益调度 ============

class GainScheduling:
    """
    增益调度控制

    根据工作点参数插值控制器增益。

    参数
    ----
    operating_points : list of float — 工作点参数值
    gains : list of ndarray — 对应的控制器增益
    """

    def __init__(self, operating_points: List[float], gains: List[np.ndarray]):
        self.points = np.asarray(operating_points, dtype=float)
        self.gains = [np.asarray(g, dtype=float) for g in gains]

        # 排序
        idx = np.argsort(self.points)
        self.points = self.points[idx]
        self.gains = [self.gains[i] for i in idx]

    def interpolate(self, param: float) -> np.ndarray:
        """
        插值获取当前控制器增益

        参数
        ----
        param : float — 当前工作点参数

        返回
        ----
        K : ndarray — 插值后的控制器增益
        """
        if param <= self.points[0]:
            return self.gains[0].copy()
        if param >= self.points[-1]:
            return self.gains[-1].copy()

        # 线性插值
        idx = np.searchsorted(self.points, param) - 1
        alpha = (param - self.points[idx]) / (self.points[idx + 1] - self.points[idx])
        return (1 - alpha) * self.gains[idx] + alpha * self.gains[idx + 1]

    def compute_control(self, param: float, x: np.ndarray) -> np.ndarray:
        """
        计算控制输入

        参数
        ----
        param : float — 当前工作点参数
        x : ndarray — 当前状态

        返回
        ----
        u : ndarray — 控制输入
        """
        K = self.interpolate(param)
        return K @ x


# ============ 极值搜索控制 ============

def extremum_seeking(f: Callable, x0: float, a: float = 0.1,
                     omega: float = 10.0, k: float = 1.0,
                     dt: float = 0.01, n_steps: int = 1000):
    """
    极值搜索控制

    实时寻找未知函数的极值。

    参数
    ----
    f : callable — 目标函数 f(x)
    x0 : float — 初始估计
    a : float — 扰动幅度
    omega : float — 扰动频率
    k : float — 积分增益
    dt : float — 时间步长
    n_steps : int — 步数

    返回
    ----
    t_hist : ndarray — 时间
    x_hist : ndarray — 参数估计历史
    y_hist : ndarray — 函数值历史
    """
    x_hat = x0
    xi = 0.0  # 积分器状态

    t_hist = np.zeros(n_steps)
    x_hist = np.zeros(n_steps)
    y_hist = np.zeros(n_steps)

    for i in range(n_steps):
        t = i * dt
        # 扰动信号
        dither = a * np.sin(omega * t)
        x = x_hat + dither

        # 测量
        y = f(x)

        # 解调
        demod = y * np.sin(omega * t)

        # 积分器
        xi += k * demod * dt
        x_hat = x0 + xi

        t_hist[i] = t
        x_hist[i] = x_hat
        y_hist[i] = y

    return t_hist, x_hist, y_hist


# ============ 迭代学习控制 ============

def iterative_learning(plant_func: Callable, y_ref: np.ndarray,
                       n_trials: int = 20, L: float = 0.5,
                       Q: float = 0.95):
    """
    迭代学习控制 (ILC)

    通过重复试验逐步改善跟踪性能。

    参数
    ----
    plant_func : callable — 被控对象 y = plant_func(u)
    y_ref : ndarray — 参考轨迹
    n_trials : int — 试验次数
    L : float — 学习增益
    Q : float — Q 滤波器系数 (鲁棒性)

    返回
    ----
    u_final : ndarray — 最终控制输入
    errors : list of float — 每次试验的跟踪误差范数
    """
    N = len(y_ref)
    u = np.zeros(N)
    errors = []

    for trial in range(n_trials):
        y = plant_func(u)
        e = y_ref - y
        errors.append(np.linalg.norm(e))

        # ILC 更新律: u_{k+1} = Q * (u_k + L * e_k)
        u_new = Q * (u + L * e)
        u = u_new

    return u, errors


# ============ 自适应 PID ============

class AdaptivePID:
    """
    自适应 PID 控制器

    基于 MIT 规则在线调整 PID 参数。

    参数
    ----
    Kp0, Ki0, Kd0 : float — 初始 PID 参数
    gamma : float — 自适应增益
    """

    def __init__(self, Kp0: float = 1.0, Ki0: float = 0.1,
                 Kd0: float = 0.01, gamma: float = 0.01):
        self.Kp = Kp0
        self.Ki = Ki0
        self.Kd = Kd0
        self.gamma = gamma

        self.integral = 0.0
        self.prev_error = 0.0

    def compute(self, error: float, dt: float) -> float:
        """
        计算控制输入并更新参数

        参数
        ----
        error : float — 跟踪误差
        dt : float — 时间步长

        返回
        ----
        u : float — 控制输入
        """
        self.integral += error * dt
        derivative = (error - self.prev_error) / dt if dt > 0 else 0.0

        u = self.Kp * error + self.Ki * self.integral + self.Kd * derivative

        # MIT 规则自适应
        self.Kp -= self.gamma * error * error * dt
        self.Ki -= self.gamma * error * self.integral * dt
        self.Kd -= self.gamma * error * derivative * dt

        # 参数约束
        self.Kp = max(0.01, self.Kp)
        self.Ki = max(0.0, self.Ki)
        self.Kd = max(0.0, self.Kd)

        self.prev_error = error
        return u

    def reset(self):
        """重置控制器状态"""
        self.integral = 0.0
        self.prev_error = 0.0
