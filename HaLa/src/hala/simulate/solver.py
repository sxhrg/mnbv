"""
HaLa 仿真求解器模块

提供 ODE 求解和仿真结果处理功能。
"""

import numpy as np
from typing import Union, Optional, Dict, List, Callable
from dataclasses import dataclass


def _rk45_solve(func, t_span, y0, t_eval=None, rtol=1e-6, atol=1e-9, max_step=np.inf):
    """Native RK45 (Dormand-Prince) adaptive ODE solver."""
    t0, tf = t_span
    y = np.asarray(y0, dtype=float).copy()
    n = len(y)
    t = t0

    # Dormand-Prince coefficients
    a2, a3, a4, a5, a6 = 1/5, 3/10, 4/5, 8/9, 1.0
    b21 = 1/5
    b31, b32 = 3/40, 9/40
    b41, b42, b43 = 44/45, -56/15, 32/9
    b51, b52, b53, b54 = 19372/6561, -25360/2187, 64448/6561, -212/729
    b61, b62, b63, b64, b65 = 9017/3168, -355/33, 46732/5247, 49/176, -5103/18656

    # 5th order weights
    c1, c3, c4, c5, c6 = 35/384, 500/1113, 125/192, -2187/6784, 11/84
    # 4th order weights (for error estimate)
    d1, d3, d4, d5, d6 = 5179/57600, 7571/16695, 393/640, -92097/339200, 187/2100
    d7 = 1/40

    # Initial step size
    f0 = np.asarray(func(t, y), dtype=float)
    h = min(0.01 * (tf - t0), max_step)
    if np.linalg.norm(f0) > 0:
        h = min(h, 0.01 / np.linalg.norm(f0))

    ts = [t]
    ys = [y.copy()]

    while t < tf - 1e-12 * abs(tf):
        h = min(h, tf - t, max_step)

        k1 = np.asarray(func(t, y), dtype=float)
        k2 = np.asarray(func(t + a2*h, y + h*b21*k1), dtype=float)
        k3 = np.asarray(func(t + a3*h, y + h*(b31*k1 + b32*k2)), dtype=float)
        k4 = np.asarray(func(t + a4*h, y + h*(b41*k1 + b42*k2 + b43*k3)), dtype=float)
        k5 = np.asarray(func(t + a5*h, y + h*(b51*k1 + b52*k2 + b53*k3 + b54*k4)), dtype=float)
        k6 = np.asarray(func(t + h, y + h*(b61*k1 + b62*k2 + b63*k3 + b64*k4 + b65*k5)), dtype=float)

        # 5th order solution
        y5 = y + h * (c1*k1 + c3*k3 + c4*k4 + c5*k5 + c6*k6)
        # 4th order solution
        k7 = np.asarray(func(t + h, y5), dtype=float)
        y4 = y + h * (d1*k1 + d3*k3 + d4*k4 + d5*k5 + d6*k6 + d7*k7)

        # Error estimate
        err = np.abs(y5 - y4)
        scale = atol + rtol * np.maximum(np.abs(y), np.abs(y5))
        err_norm = np.sqrt(np.mean((err / scale) ** 2))

        if err_norm <= 1.0 or h < 1e-15:
            t += h
            y = y5
            ts.append(t)
            ys.append(y.copy())

        # Adjust step size
        if err_norm > 0:
            h *= min(5.0, max(0.2, 0.9 * err_norm ** (-0.2)))
        else:
            h *= 2.0

    ts = np.array(ts)
    ys = np.array(ys)

    # Interpolate to t_eval if provided
    if t_eval is not None:
        t_eval = np.asarray(t_eval)
        ys_interp = np.empty((len(t_eval), n))
        for j in range(n):
            ys_interp[:, j] = np.interp(t_eval, ts, ys[:, j])
        return t_eval, ys_interp

    return ts, ys


# 默认求解器设置
_SOLVER_CONFIG = {
    'method': 'RK45',
    'rtol': 1e-6,
    'atol': 1e-9,
}


def set_solver(method: str = None, rtol: float = None, atol: float = None):
    """
    设置默认求解器参数

    参数
    ----
    method : str
        求解方法: 'RK45', 'RK23', 'DOP853', 'Radau', 'BDF', 'LSODA'
    rtol : float
        相对容差
    atol : float
        绝对容差
    """
    if method is not None:
        _SOLVER_CONFIG['method'] = method
    if rtol is not None:
        _SOLVER_CONFIG['rtol'] = rtol
    if atol is not None:
        _SOLVER_CONFIG['atol'] = atol


def get_available_solvers() -> List[str]:
    """获取可用的求解器列表"""
    return ['RK45', 'RK23', 'DOP853', 'Radau', 'BDF', 'LSODA']


@dataclass
class SimulationResult:
    """
    仿真结果类

    属性
    ----
    time : ndarray
        时间向量
    states : ndarray
        状态轨迹 (n_times x n_states)
    state_names : list
        状态变量名称
    outputs : dict
        输出变量字典
    """
    time: np.ndarray
    states: np.ndarray
    state_names: List[str]
    outputs: Dict[str, np.ndarray] = None

    def __getitem__(self, key: str) -> np.ndarray:
        """通过变量名获取数据"""
        if key == 't' or key == 'time':
            return self.time
        if key in self.state_names:
            idx = self.state_names.index(key)
            return self.states[:, idx]
        if self.outputs and key in self.outputs:
            return self.outputs[key]
        raise KeyError(f"未找到变量: {key}")

    def plot(self, variables: List[str] = None, title: str = "仿真结果",
             xlabel: str = "时间", **kwargs):
        """
        绘制仿真结果

        参数
        ----
        variables : list, optional
            要绘制的变量名列表。如果为 None，绘制所有状态
        title : str
            图标题
        xlabel : str
            x 轴标签
        """
        import matplotlib.pyplot as plt

        if variables is None:
            variables = self.state_names

        n_vars = len(variables)
        fig, axes = plt.subplots(n_vars, 1, figsize=(10, 3*n_vars), sharex=True)

        if n_vars == 1:
            axes = [axes]

        for ax, var in zip(axes, variables):
            ax.plot(self.time, self[var], **kwargs)
            ax.set_ylabel(var)
            ax.grid(True, alpha=0.3)

        axes[-1].set_xlabel(xlabel)
        axes[0].set_title(title)

        plt.tight_layout()
        return fig, axes

    def to_dataframe(self):
        """转换为 pandas DataFrame"""
        try:
            import pandas as pd
            data = {'time': self.time}
            for i, name in enumerate(self.state_names):
                data[name] = self.states[:, i]
            if self.outputs:
                data.update(self.outputs)
            return pd.DataFrame(data)
        except ImportError:
            raise ImportError("需要 pandas 库来创建 DataFrame")


def simulate(model, t_span: tuple = None, t_eval: np.ndarray = None,
             stop_time: float = 10.0, dt: float = 0.01,
             method: str = None, **kwargs) -> SimulationResult:
    """
    仿真模型

    参数
    ----
    model : Model
        要仿真的模型
    t_span : tuple, optional
        时间范围 (t_start, t_end)
    t_eval : ndarray, optional
        输出时间点
    stop_time : float
        仿真结束时间（当 t_span 未指定时使用）
    dt : float
        输出时间步长（当 t_eval 未指定时使用）
    method : str, optional
        求解方法

    返回
    ----
    SimulationResult
        仿真结果

    示例
    ----
    >>> model = Model("test")
    >>> x = model.variable("x", 1.0)
    >>> model.equation(der(x) == -x)
    >>> result = simulate(model, stop_time=5)
    >>> result.plot()
    """
    # 编译模型
    model.compile()

    # 设置时间
    if t_span is None:
        t_span = (0, stop_time)

    if t_eval is None:
        t_eval = np.arange(t_span[0], t_span[1] + dt, dt)

    # 获取初始状态
    y0 = model.get_initial_state()

    # 求解器参数
    rtol = kwargs.pop('rtol', _SOLVER_CONFIG['rtol'])
    atol = kwargs.pop('atol', _SOLVER_CONFIG['atol'])

    # 求解 ODE
    t_out, y_out = _rk45_solve(
        model._ode_func,
        t_span,
        y0,
        t_eval=t_eval,
        rtol=rtol,
        atol=atol,
    )

    # 构建结果
    state_names = [v.name for v in model.state_variables]

    return SimulationResult(
        time=t_out,
        states=y_out,
        state_names=state_names
    )


def simulate_ode(func: Callable, y0: np.ndarray, t: np.ndarray,
                 args: tuple = (), **kwargs) -> SimulationResult:
    """
    直接仿真 ODE 函数

    参数
    ----
    func : callable
        ODE 函数 f(t, y) 或 f(y, t)
    y0 : array_like
        初始状态
    t : array_like
        时间向量
    args : tuple
        传递给 func 的额外参数

    返回
    ----
    SimulationResult
        仿真结果
    """
    t = np.asarray(t)
    y0 = np.asarray(y0, dtype=float)

    def wrapped_func(t_val, y):
        return func(t_val, y, *args)

    t_out, y_out = _rk45_solve(
        wrapped_func,
        (t[0], t[-1]),
        y0,
        t_eval=t,
        rtol=_SOLVER_CONFIG['rtol'],
        atol=_SOLVER_CONFIG['atol'],
    )

    state_names = [f"x{i}" for i in range(len(y0))]

    return SimulationResult(
        time=t_out,
        states=y_out,
        state_names=state_names
    )
