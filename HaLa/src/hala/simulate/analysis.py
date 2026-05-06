"""
HaLa 仿真分析模块

提供线性化、平衡点计算、参数扫描等分析功能。
"""

import numpy as np
from typing import Dict, List, Tuple, Optional, Callable
from dataclasses import dataclass


def _fsolve(func, x0, tol=1e-10, max_iter=500):
    """Newton's method for solving nonlinear systems."""
    x = np.asarray(x0, dtype=float).copy()
    n = len(x)
    eps = 1e-8

    for _ in range(max_iter):
        f = np.asarray(func(x), dtype=float)
        if np.max(np.abs(f)) < tol:
            return x, True

        # Finite difference Jacobian
        J = np.empty((n, n))
        for j in range(n):
            x_p = x.copy()
            x_p[j] += eps
            J[:, j] = (np.asarray(func(x_p), dtype=float) - f) / eps

        try:
            dx = np.linalg.solve(J, -f)
        except np.linalg.LinAlgError:
            return x, False

        x += dx

    return x, np.max(np.abs(np.asarray(func(x), dtype=float))) < tol * 100


def linearize(model, x0: np.ndarray = None, u0: np.ndarray = None,
              t0: float = 0, delta: float = 1e-6) -> Tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray]:
    """
    在工作点处线性化模型

    计算状态空间矩阵 A, B, C, D。

    参数
    ----
    model : Model
        要线性化的模型
    x0 : ndarray, optional
        工作点状态（默认使用初始状态）
    u0 : ndarray, optional
        工作点输入（默认为 0）
    t0 : float
        工作点时间
    delta : float
        数值微分步长

    返回
    ----
    A : ndarray
        状态矩阵
    B : ndarray
        输入矩阵
    C : ndarray
        输出矩阵
    D : ndarray
        直通矩阵

    示例
    ----
    >>> model = create_pendulum_model()
    >>> A, B, C, D = linearize(model, x0=[0, 0])
    """
    model.compile()

    n = model.n_states
    if x0 is None:
        x0 = model.get_initial_state()
    x0 = np.asarray(x0, dtype=float)

    # 计算 A 矩阵（df/dx）
    A = np.zeros((n, n))
    f0 = np.array(model._ode_func(t0, x0))

    for j in range(n):
        x_plus = x0.copy()
        x_plus[j] += delta
        f_plus = np.array(model._ode_func(t0, x_plus))
        A[:, j] = (f_plus - f0) / delta

    # B, C, D 矩阵（简化版本，假设无显式输入和输出）
    B = np.zeros((n, 1))
    C = np.eye(n)
    D = np.zeros((n, 1))

    return A, B, C, D


def trim(model, target: Dict[str, float] = None,
         fixed: Dict[str, float] = None,
         max_iter: int = 100, tol: float = 1e-8) -> Dict[str, float]:
    """
    计算平衡点（配平）

    找到使 dx/dt = 0 的状态值。

    参数
    ----
    model : Model
        模型对象
    target : dict, optional
        目标导数值（默认全为 0）
    fixed : dict, optional
        固定的状态变量
    max_iter : int
        最大迭代次数
    tol : float
        收敛容差

    返回
    ----
    dict
        平衡点状态值

    示例
    ----
    >>> model = create_model()
    >>> eq_point = trim(model)
    """
    model.compile()
    states = model.state_variables
    state_names = [v.name for v in states]
    n = len(states)

    # 初始猜测
    x0 = model.get_initial_state()

    # 固定变量的索引
    fixed = fixed or {}
    fixed_indices = [state_names.index(name) for name in fixed.keys() if name in state_names]
    fixed_values = [fixed[state_names[i]] for i in fixed_indices]

    # 自由变量的索引
    free_indices = [i for i in range(n) if i not in fixed_indices]

    def residual(x_free):
        # 构建完整状态向量
        x = np.zeros(n)
        for i, idx in enumerate(free_indices):
            x[idx] = x_free[i]
        for i, idx in enumerate(fixed_indices):
            x[idx] = fixed_values[i]

        # 计算导数
        dxdt = model._ode_func(0, x)
        return [dxdt[i] for i in free_indices]

    # 求解 (Newton's method)
    x0_free = np.array([x0[i] for i in free_indices], dtype=float)
    x_sol, converged = _fsolve(residual, x0_free)

    if not converged:
        print("警告: 配平可能未收敛")

    # 构建结果
    result = {}
    for i, idx in enumerate(free_indices):
        result[state_names[idx]] = x_sol[i]
    for i, idx in enumerate(fixed_indices):
        result[state_names[idx]] = fixed_values[i]

    return result


@dataclass
class SweepResult:
    """参数扫描结果"""
    parameter_name: str
    parameter_values: np.ndarray
    results: List
    metrics: Dict[str, np.ndarray] = None

    def plot(self, metric: str = None, ylabel: str = None):
        """绘制扫描结果"""
        import matplotlib.pyplot as plt

        fig, ax = plt.subplots(figsize=(10, 6))

        if metric and self.metrics and metric in self.metrics:
            ax.plot(self.parameter_values, self.metrics[metric], 'o-')
            ylabel = ylabel or metric
        else:
            # 绘制最终状态
            final_states = [r.states[-1, 0] for r in self.results]
            ax.plot(self.parameter_values, final_states, 'o-')
            ylabel = ylabel or "最终状态"

        ax.set_xlabel(self.parameter_name)
        ax.set_ylabel(ylabel)
        ax.set_title(f"参数扫描: {self.parameter_name}")
        ax.grid(True, alpha=0.3)

        return fig, ax


def parameter_sweep(model, param_name: str, param_values: np.ndarray,
                    stop_time: float = 10.0,
                    metric_func: Callable = None) -> SweepResult:
    """
    参数扫描

    对指定参数进行扫描，分析系统响应。

    参数
    ----
    model : Model
        模型对象
    param_name : str
        要扫描的参数名称
    param_values : array_like
        参数值列表
    stop_time : float
        仿真时间
    metric_func : callable, optional
        指标计算函数 f(result) -> dict

    返回
    ----
    SweepResult
        扫描结果

    示例
    ----
    >>> model = create_model()
    >>> result = parameter_sweep(model, "k", np.linspace(1, 10, 10))
    >>> result.plot()
    """
    from hala.simulate.solver import simulate

    results = []
    metrics = {} if metric_func else None

    # 保存原始参数值
    original_value = model.parameters[param_name].value

    for value in param_values:
        # 设置参数
        model.parameters[param_name].value = value
        model._compiled = False

        # 仿真
        result = simulate(model, stop_time=stop_time)
        results.append(result)

        # 计算指标
        if metric_func:
            m = metric_func(result)
            for key, val in m.items():
                if key not in metrics:
                    metrics[key] = []
                metrics[key].append(val)

    # 恢复原始参数值
    model.parameters[param_name].value = original_value
    model._compiled = False

    # 转换指标为数组
    if metrics:
        metrics = {k: np.array(v) for k, v in metrics.items()}

    return SweepResult(
        parameter_name=param_name,
        parameter_values=np.array(param_values),
        results=results,
        metrics=metrics
    )


def sensitivity_analysis(model, param_names: List[str],
                         delta: float = 0.01,
                         stop_time: float = 10.0) -> Dict[str, np.ndarray]:
    """
    灵敏度分析

    计算输出对参数的灵敏度。

    参数
    ----
    model : Model
        模型对象
    param_names : list
        要分析的参数名称列表
    delta : float
        参数扰动比例
    stop_time : float
        仿真时间

    返回
    ----
    dict
        灵敏度字典 {param_name: sensitivity_array}
    """
    from hala.simulate.solver import simulate

    # 基准仿真
    result_base = simulate(model, stop_time=stop_time)
    y_base = result_base.states[:, 0]

    sensitivities = {}

    for param_name in param_names:
        param = model.parameters[param_name]
        original_value = param.value

        # 正向扰动
        param.value = original_value * (1 + delta)
        model._compiled = False
        result_plus = simulate(model, stop_time=stop_time)
        y_plus = result_plus.states[:, 0]

        # 计算灵敏度
        sensitivity = (y_plus - y_base) / (original_value * delta)
        sensitivities[param_name] = sensitivity

        # 恢复参数
        param.value = original_value
        model._compiled = False

    return sensitivities
