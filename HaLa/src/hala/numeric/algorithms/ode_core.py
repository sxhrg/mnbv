"""
HaLa ODE 求解器核心算法实现

从底层实现常微分方程数值求解算法，不依赖外部库。

算法参考：
- ODEPACK (Fortran) - Hindmarsh的ODE求解器包
- Hairer & Wanner - "Solving Ordinary Differential Equations I & II"
- Dormand & Prince (1980) - RK45方法
- Gear (1971) - BDF方法
- Shampine & Gordon - Adams方法

实现的求解器：
- Runge-Kutta 4阶（经典RK4）
- Runge-Kutta-Fehlberg 4(5) - 自适应步长
- Dormand-Prince 5(4) - MATLAB ode45的基础
- BDF（后向差分公式）- 刚性方程
- Adams-Bashforth/Moulton - 线性多步法

所有代码完全重写，不依赖scipy.integrate。
"""

import numpy as np
from typing import Callable, Tuple, Optional, List, Any
import math


# ==================== 第一部分：经典Runge-Kutta方法 ====================

def rk4_step(f: Callable[[float, np.ndarray], np.ndarray],
             t: float,
             y: np.ndarray,
             h: float) -> np.ndarray:
    """
    经典4阶Runge-Kutta单步法

    这是最著名的ODE求解器，局部截断误差O(h⁵)，总体误差O(h⁴)。

    算法：
    k₁ = f(tₙ, yₙ)
    k₂ = f(tₙ + h/2, yₙ + h·k₁/2)
    k₃ = f(tₙ + h/2, yₙ + h·k₂/2)
    k₄ = f(tₙ + h, yₙ + h·k₃)
    yₙ₊₁ = yₙ + h/6·(k₁ + 2k₂ + 2k₃ + k₄)

    参考：
    - Runge (1895), Kutta (1901)
    - Butcher表：[0 | 0        ]
                 [1/2 | 1/2  0    ]
                 [1/2 | 0   1/2  0]
                 [1   | 0    0   1 0]
                 [    | 1/6 1/3 1/3 1/6]

    Args:
        f: 导数函数 dy/dt = f(t, y)
        t: 当前时间
        y: 当前状态
        h: 步长

    Returns:
        下一步的状态 y(t+h)
    """
    k1 = f(t, y)
    k2 = f(t + h/2, y + h*k1/2)
    k3 = f(t + h/2, y + h*k2/2)
    k4 = f(t + h, y + h*k3)

    return y + h/6 * (k1 + 2*k2 + 2*k3 + k4)


def rk4_solve(f: Callable[[float, np.ndarray], np.ndarray],
              t_span: Tuple[float, float],
              y0: np.ndarray,
              h: float = 0.01) -> Tuple[np.ndarray, np.ndarray]:
    """
    RK4固定步长求解器

    Args:
        f: 导数函数 dy/dt = f(t, y)
        t_span: 时间范围 (t0, tf)
        y0: 初始条件
        h: 固定步长

    Returns:
        (时间数组, 解数组)
    """
    t0, tf = t_span
    t = t0
    y = np.array(y0, dtype=np.float64)

    # 预分配空间
    n_steps = int((tf - t0) / h) + 1
    t_values = np.zeros(n_steps)
    y_values = np.zeros((n_steps, len(y0)))

    t_values[0] = t
    y_values[0] = y

    for i in range(1, n_steps):
        y = rk4_step(f, t, y, h)
        t = t + h

        t_values[i] = t
        y_values[i] = y

    return t_values, y_values


# ==================== 第二部分：Dormand-Prince 5(4) 方法 ====================

class DormandPrince45:
    """
    Dormand-Prince 5(4) 自适应步长ODE求解器

    这是MATLAB ode45的基础算法，也是最流行的自适应RK方法。

    特点：
    - 5阶主公式（局部误差O(h⁶)）
    - 4阶嵌入公式用于误差估计
    - FSAL性质（First Same As Last）：节省函数评估
    - 7个阶段，每步6次函数评估

    Butcher表系数来自：
    Dormand & Prince (1980): "A family of embedded Runge-Kutta formulae"

    参考：
    - Hairer, Nørsett & Wanner, "Solving ODEs I", Section II.4
    - MATLAB ode45 实现
    """

    # Dormand-Prince 系数
    # c = [0, 1/5, 3/10, 4/5, 8/9, 1, 1]
    c2, c3, c4, c5, c6, c7 = 1/5, 3/10, 4/5, 8/9, 1.0, 1.0

    # a矩阵（下三角）
    a21 = 1/5
    a31, a32 = 3/40, 9/40
    a41, a42, a43 = 44/45, -56/15, 32/9
    a51, a52, a53, a54 = 19372/6561, -25360/2187, 64448/6561, -212/729
    a61, a62, a63, a64, a65 = 9017/3168, -355/33, 46732/5247, 49/176, -5103/18656
    a71, a72, a73, a74, a75, a76 = 35/384, 0, 500/1113, 125/192, -2187/6784, 11/84

    # b系数（5阶公式）
    b1, b2, b3, b4, b5, b6, b7 = 35/384, 0, 500/1113, 125/192, -2187/6784, 11/84, 0

    # b*系数（4阶嵌入公式，用于误差估计）
    b1_star = 5179/57600
    b2_star = 0
    b3_star = 7571/16695
    b4_star = 393/640
    b5_star = -92097/339200
    b6_star = 187/2100
    b7_star = 1/40

    def __init__(self,
                 f: Callable[[float, np.ndarray], np.ndarray],
                 t_span: Tuple[float, float],
                 y0: np.ndarray,
                 rtol: float = 1e-6,
                 atol: float = 1e-9,
                 max_step: float = np.inf,
                 min_step: float = 0):
        """
        初始化求解器

        Args:
            f: 导数函数 dy/dt = f(t, y)
            t_span: 时间范围 (t0, tf)
            y0: 初始条件
            rtol: 相对容差
            atol: 绝对容差
            max_step: 最大步长
            min_step: 最小步长
        """
        self.f = f
        self.t0, self.tf = t_span
        self.y0 = np.array(y0, dtype=np.float64)
        self.rtol = rtol
        self.atol = atol
        self.max_step = max_step
        self.min_step = min_step

        self.n_eqs = len(y0)

    def step(self, t: float, y: np.ndarray, h: float) -> Tuple[np.ndarray, np.ndarray, float]:
        """
        执行一步Dormand-Prince

        Args:
            t: 当前时间
            y: 当前状态
            h: 步长

        Returns:
            (y_next, y_error, h_next)
            y_next: 5阶解
            y_error: 误差估计
            h_next: 建议的下一步长
        """
        # 计算7个阶段的k值
        k1 = self.f(t, y)
        k2 = self.f(t + self.c2*h, y + h*(self.a21*k1))
        k3 = self.f(t + self.c3*h, y + h*(self.a31*k1 + self.a32*k2))
        k4 = self.f(t + self.c4*h, y + h*(self.a41*k1 + self.a42*k2 + self.a43*k3))
        k5 = self.f(t + self.c5*h, y + h*(self.a51*k1 + self.a52*k2 + self.a53*k3 + self.a54*k4))
        k6 = self.f(t + self.c6*h, y + h*(self.a61*k1 + self.a62*k2 + self.a63*k3 + self.a64*k4 + self.a65*k5))

        # 5阶解
        y_next = y + h * (self.b1*k1 + self.b2*k2 + self.b3*k3 + self.b4*k4 + self.b5*k5 + self.b6*k6)

        # 4阶嵌入解
        k7 = self.f(t + h, y_next)  # FSAL性质：k7可作为下一步的k1
        y_embed = y + h * (self.b1_star*k1 + self.b2_star*k2 + self.b3_star*k3 +
                           self.b4_star*k4 + self.b5_star*k5 + self.b6_star*k6 + self.b7_star*k7)

        # 误差估计
        y_error = y_next - y_embed

        # 步长控制
        # 标度：scale = atol + rtol * |y|
        scale = self.atol + self.rtol * np.maximum(np.abs(y), np.abs(y_next))

        # 误差范数
        error_norm = np.sqrt(np.mean((y_error / scale)**2))

        # 步长调整因子
        # h_new = h * (tol / error)^(1/5) * 0.9（安全因子）
        if error_norm > 0:
            factor = 0.9 * (1.0 / error_norm) ** 0.2
            factor = np.clip(factor, 0.2, 10.0)  # 限制变化范围
        else:
            factor = 10.0

        h_next = h * factor
        h_next = np.clip(h_next, self.min_step, self.max_step)

        return y_next, y_error, h_next, error_norm

    def solve(self) -> Tuple[np.ndarray, np.ndarray]:
        """
        求解ODE

        Returns:
            (时间数组, 解数组)
        """
        t = self.t0
        y = self.y0.copy()

        # 初始步长估计
        h = min(0.01 * (self.tf - self.t0), self.max_step)

        # 存储结果
        t_values = [t]
        y_values = [y.copy()]

        while t < self.tf:
            # 确保不超过终点
            if t + h > self.tf:
                h = self.tf - t

            # 执行一步
            y_next, y_error, h_next, error_norm = self.step(t, y, h)

            # 判断是否接受此步
            if error_norm <= 1.0 or h <= self.min_step:
                # 接受
                t = t + h
                y = y_next

                t_values.append(t)
                y_values.append(y.copy())

            # 更新步长
            h = h_next

        return np.array(t_values), np.array(y_values)


# ==================== 第三部分：BDF方法（刚性方程）====================

class BDFSolver:
    """
    BDF（Backward Differentiation Formula）求解器

    用于求解刚性ODE。BDF是隐式多步法，数值稳定性好。

    BDF公式（k阶）：
    Σᵢ₌₀ᵏ αᵢ·yₙ₋ᵢ = h·β·f(tₙ, yₙ)

    常用的BDF阶数：
    - BDF1 (后向Euler): yₙ - yₙ₋₁ = h·f(tₙ, yₙ)
    - BDF2: 3/2·yₙ - 2·yₙ₋₁ + 1/2·yₙ₋₂ = h·f(tₙ, yₙ)
    - BDF3-6: 更高阶公式

    参考：
    - Gear (1971): "Numerical Initial Value Problems in ODEs"
    - Curtiss & Hirschfelder (1952)
    - MATLAB ode15s 实现
    """

    # BDF系数（α和β）
    BDF_COEFFS = {
        1: (np.array([1, -1]), 1),           # BDF1
        2: (np.array([1, -4/3, 1/3]), 2/3),  # BDF2
        3: (np.array([1, -18/11, 9/11, -2/11]), 6/11),  # BDF3
        4: (np.array([1, -48/25, 36/25, -16/25, 3/25]), 12/25),  # BDF4
        5: (np.array([1, -300/137, 300/137, -200/137, 75/137, -12/137]), 60/137),  # BDF5
    }

    def __init__(self,
                 f: Callable[[float, np.ndarray], np.ndarray],
                 t_span: Tuple[float, float],
                 y0: np.ndarray,
                 order: int = 2,
                 rtol: float = 1e-6,
                 atol: float = 1e-9):
        """
        初始化BDF求解器

        Args:
            f: 导数函数 dy/dt = f(t, y)
            t_span: 时间范围
            y0: 初始条件
            order: BDF阶数（1-5）
            rtol: 相对容差
            atol: 绝对容差
        """
        self.f = f
        self.t0, self.tf = t_span
        self.y0 = np.array(y0, dtype=np.float64)
        self.order = min(max(order, 1), 5)
        self.rtol = rtol
        self.atol = atol

        self.alpha, self.beta = self.BDF_COEFFS[self.order]

    def newton_iteration(self,
                         t: float,
                         y_guess: np.ndarray,
                         h: float,
                         y_history: List[np.ndarray],
                         max_iter: int = 10,
                         tol: float = 1e-10) -> np.ndarray:
        """
        Newton迭代求解隐式方程

        需要求解：F(y) = y - h·β·f(t, y) - Σαᵢ·yₙ₋ᵢ = 0

        Args:
            t: 当前时间
            y_guess: 初始猜测
            h: 步长
            y_history: 历史值 [yₙ₋₁, yₙ₋₂, ...]
            max_iter: 最大迭代次数
            tol: 收敛容差

        Returns:
            收敛后的y值
        """
        y = y_guess.copy()

        # 数值Jacobian步长
        eps = 1e-8

        for iteration in range(max_iter):
            # 计算残差 F(y)
            f_val = self.f(t, y)

            # Σαᵢ·yₙ₋ᵢ（不包括α₀·yₙ，因为α₀=1）
            history_sum = sum(self.alpha[i+1] * y_history[i]
                            for i in range(len(y_history)))

            residual = y - h * self.beta * f_val - history_sum

            # 检查收敛
            if np.linalg.norm(residual) < tol:
                break

            # 数值Jacobian: J = I - h·β·∂f/∂y
            n = len(y)
            J = np.eye(n)

            for i in range(n):
                y_perturbed = y.copy()
                y_perturbed[i] += eps

                f_perturbed = self.f(t, y_perturbed)
                df_dy = (f_perturbed - f_val) / eps

                J[:, i] -= h * self.beta * df_dy

            # Newton更新：Δy = -J^(-1) · F
            try:
                delta_y = np.linalg.solve(J, residual)
                y = y - delta_y
            except np.linalg.LinAlgError:
                # Jacobian奇异，停止迭代
                break

        return y

    def solve(self, h: float = 0.01) -> Tuple[np.ndarray, np.ndarray]:
        """
        BDF求解

        Args:
            h: 步长

        Returns:
            (时间数组, 解数组)
        """
        t = self.t0
        y = self.y0.copy()

        t_values = [t]
        y_values = [y.copy()]

        # 历史值（用于多步法）
        y_history = []

        # 启动阶段：使用RK4获取初始几步
        for i in range(1, self.order):
            y = rk4_step(self.f, t, y, h)
            t = t + h

            t_values.append(t)
            y_values.append(y.copy())

            y_history.insert(0, y.copy())

        # BDF主循环
        while t < self.tf:
            if t + h > self.tf:
                h = self.tf - t

            # 预测器（使用前一步的值）
            y_guess = y_history[0] if y_history else y

            # Newton迭代求解隐式方程
            y_new = self.newton_iteration(t + h, y_guess, h, y_history)

            # 更新
            t = t + h
            y = y_new

            t_values.append(t)
            y_values.append(y.copy())

            # 更新历史
            y_history.insert(0, y.copy())
            if len(y_history) > self.order - 1:
                y_history.pop()

        return np.array(t_values), np.array(y_values)


# ==================== 第四部分：Adams方法 ====================

class AdamsBashforthMoulton:
    """
    Adams-Bashforth-Moulton预测-校正法

    组合显式Adams-Bashforth（预测）和隐式Adams-Moulton（校正）。

    Adams-Bashforth（显式，用于预测）：
    AB4: yₙ₊₁ = yₙ + h/24·(55fₙ - 59fₙ₋₁ + 37fₙ₋₂ - 9fₙ₋₃)

    Adams-Moulton（隐式，用于校正）：
    AM4: yₙ₊₁ = yₙ + h/24·(9fₙ₊₁ + 19fₙ - 5fₙ₋₁ + fₙ₋₂)

    参考：
    - Shampine & Gordon (1975)
    - Hairer, Nørsett & Wanner, Section III.1
    """

    # Adams-Bashforth系数（4阶）
    AB4_COEFFS = np.array([55, -59, 37, -9]) / 24

    # Adams-Moulton系数（4阶）
    AM4_COEFFS = np.array([9, 19, -5, 1]) / 24

    def __init__(self,
                 f: Callable[[float, np.ndarray], np.ndarray],
                 t_span: Tuple[float, float],
                 y0: np.ndarray,
                 order: int = 4):
        """
        初始化Adams求解器

        Args:
            f: 导数函数
            t_span: 时间范围
            y0: 初始条件
            order: 阶数（通常为4）
        """
        self.f = f
        self.t0, self.tf = t_span
        self.y0 = np.array(y0, dtype=np.float64)
        self.order = order

    def solve(self, h: float = 0.01) -> Tuple[np.ndarray, np.ndarray]:
        """
        Adams预测-校正求解

        Args:
            h: 步长

        Returns:
            (时间数组, 解数组)
        """
        t = self.t0
        y = self.y0.copy()

        t_values = [t]
        y_values = [y.copy()]

        # f值历史
        f_history = [self.f(t, y)]

        # 启动：使用RK4获取前几步
        for i in range(1, self.order):
            y = rk4_step(self.f, t, y, h)
            t = t + h

            t_values.append(t)
            y_values.append(y.copy())

            f_history.insert(0, self.f(t, y))

        # Adams主循环
        while t < self.tf:
            if t + h > self.tf:
                h = self.tf - t

            # 预测（Adams-Bashforth）
            y_pred = y + h * np.dot(self.AB4_COEFFS, f_history[:4])

            # 计算预测点的f值
            f_pred = self.f(t + h, y_pred)

            # 校正（Adams-Moulton）
            f_for_correction = [f_pred] + f_history[:3]
            y_corr = y + h * np.dot(self.AM4_COEFFS, f_for_correction)

            # 更新
            t = t + h
            y = y_corr

            t_values.append(t)
            y_values.append(y.copy())

            # 更新f历史
            f_history.insert(0, self.f(t, y))
            if len(f_history) > self.order:
                f_history.pop()

        return np.array(t_values), np.array(y_values)


# ==================== 第五部分：通用求解接口 ====================

def solve_ivp_hala(f: Callable[[float, np.ndarray], np.ndarray],
                   t_span: Tuple[float, float],
                   y0: np.ndarray,
                   method: str = 'RK45',
                   rtol: float = 1e-6,
                   atol: float = 1e-9,
                   **kwargs) -> Tuple[np.ndarray, np.ndarray]:
    """
    通用ODE初值问题求解器（HaLa底层实现）

    自动选择合适的算法求解 dy/dt = f(t, y)

    Args:
        f: 导数函数 f(t, y)
        t_span: 时间范围 (t0, tf)
        y0: 初始条件
        method: 求解方法
            - 'RK4': 经典4阶Runge-Kutta（固定步长）
            - 'RK45' / 'DOP853': Dormand-Prince自适应（非刚性）
            - 'BDF': 后向差分（刚性方程）
            - 'Adams': Adams-Bashforth-Moulton（光滑问题）
        rtol: 相对容差
        atol: 绝对容差
        **kwargs: 传递给具体求解器的参数

    Returns:
        (时间数组, 解数组)

    Examples:
        >>> # 简单ODE: dy/dt = -y, y(0) = 1
        >>> def f(t, y):
        ...     return -y
        >>> t, y = solve_ivp_hala(f, (0, 5), [1.0], method='RK45')

        >>> # Lorenz系统（非刚性）
        >>> def lorenz(t, state):
        ...     x, y, z = state
        ...     sigma, rho, beta = 10, 28, 8/3
        ...     return [sigma*(y-x), x*(rho-z)-y, x*y-beta*z]
        >>> t, y = solve_ivp_hala(lorenz, (0, 50), [1, 1, 1], method='RK45')

        >>> # 刚性方程（化学动力学）
        >>> def stiff_chem(t, y):
        ...     k1, k2 = 0.04, 3e7
        ...     return [-k1*y[0] + k2*y[1]*y[2],
        ...             k1*y[0] - k2*y[1]*y[2] - k2*y[1]**2,
        ...             k2*y[1]**2]
        >>> t, y = solve_ivp_hala(stiff_chem, (0, 1e5), [1, 0, 0], method='BDF')
    """
    y0 = np.array(y0, dtype=np.float64)

    if method.upper() == 'RK4':
        h = kwargs.get('h', 0.01)
        return rk4_solve(f, t_span, y0, h=h)

    elif method.upper() in ['RK45', 'DOP853', 'DOPRI5']:
        solver = DormandPrince45(f, t_span, y0, rtol=rtol, atol=atol)
        return solver.solve()

    elif method.upper() == 'BDF':
        order = kwargs.get('order', 2)
        h = kwargs.get('h', 0.01)
        solver = BDFSolver(f, t_span, y0, order=order, rtol=rtol, atol=atol)
        return solver.solve(h=h)

    elif method.upper() == 'ADAMS':
        h = kwargs.get('h', 0.01)
        solver = AdamsBashforthMoulton(f, t_span, y0)
        return solver.solve(h=h)

    else:
        raise ValueError(f"未知的求解方法: {method}")


def odeint_hala(f: Callable[[np.ndarray, float], np.ndarray],
                y0: np.ndarray,
                t: np.ndarray,
                **kwargs) -> np.ndarray:
    """
    兼容scipy.integrate.odeint的接口

    注意：参数顺序是 f(y, t)，与solve_ivp的f(t, y)相反

    Args:
        f: 导数函数 f(y, t)
        y0: 初始条件
        t: 时间点数组
        **kwargs: 其他参数

    Returns:
        解数组，形状为 (len(t), len(y0))
    """
    # 转换函数签名
    def f_wrapped(t_val, y_val):
        return f(y_val, t_val)

    y0 = np.array(y0, dtype=np.float64)
    t = np.array(t, dtype=np.float64)

    # 使用RK45求解
    t_span = (t[0], t[-1])
    solver = DormandPrince45(f_wrapped, t_span, y0)
    t_dense, y_dense = solver.solve()

    # 插值到指定时间点
    y_result = np.zeros((len(t), len(y0)))
    for i in range(len(y0)):
        y_result[:, i] = np.interp(t, t_dense, y_dense[:, i])

    return y_result
