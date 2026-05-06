"""
极小极大优化与博弈论求解器。

纯 NumPy 实现的极小极大优化、目标达到法、鞍点问题求解
以及 Nash 均衡计算。

主要组件
--------
- fminimax : 极小极大优化
- fgoalattain : 目标达到法
- saddle_point : 鞍点问题求解
- nash_equilibrium : Nash 均衡（支持矩阵博弈）
"""

from __future__ import annotations

from typing import Callable, Dict, List, Optional, Tuple, Union

import numpy as np

# ---------------------------------------------------------------------------
# 辅助函数
# ---------------------------------------------------------------------------


def _coerce_scalar_output(value: Union[float, np.ndarray]) -> float:
    """Normalize scalar-like objective outputs to a Python float."""
    array = np.asarray(value, dtype=np.float64)
    if array.ndim == 0:
        return float(array)
    if array.size == 1:
        return float(array.reshape(-1)[0])
    raise ValueError("objective function must return a scalar value")


def _numerical_gradient(
    fn: Callable[[np.ndarray], float],
    x: np.ndarray,
    eps: float = 1e-7,
) -> np.ndarray:
    """中心差分法计算数值梯度。

    Parameters
    ----------
    fn : callable
        标量函数 ``f(x) -> float``。
    x : ndarray, shape (d,)
        求梯度的点。
    eps : float, optional
        差分步长，默认 1e-7。

    Returns
    -------
    ndarray, shape (d,)
        梯度向量。
    """
    grad = np.zeros_like(x, dtype=np.float64)
    for i in range(len(x)):
        x_plus = x.copy()
        x_minus = x.copy()
        x_plus[i] += eps
        x_minus[i] -= eps
        grad[i] = (
            _coerce_scalar_output(fn(x_plus)) - _coerce_scalar_output(fn(x_minus))
        ) / (2.0 * eps)
    return grad


def _normalize_bounds(
    bounds: Optional[Union[np.ndarray, List[Tuple[float, float]], Tuple[float, float]]],
) -> Optional[np.ndarray]:
    """Normalize scalar or vector box bounds into a ``(d, 2)`` array."""
    if bounds is None:
        return None
    arr = np.asarray(bounds, dtype=np.float64)
    if arr.ndim == 1:
        if arr.shape[0] != 2:
            raise ValueError("Bounds must be a pair or an array of [low, high] rows.")
        arr = arr.reshape(1, 2)
    if arr.ndim != 2 or arr.shape[1] != 2:
        raise ValueError("Bounds must have shape (d, 2).")
    return arr


def _project_box(
    x: np.ndarray,
    bounds: Optional[np.ndarray],
) -> np.ndarray:
    """将向量投影到箱约束内。

    Parameters
    ----------
    x : ndarray
        输入向量。
    bounds : ndarray, shape (d, 2) or None
        每维的 ``[low, high]``。

    Returns
    -------
    ndarray
        投影后的向量。
    """
    bounds = _normalize_bounds(bounds)
    if bounds is None:
        return x
    low = bounds[:, 0]
    high = bounds[:, 1]
    return np.clip(x, low, high)


# ---------------------------------------------------------------------------
# fminimax
# ---------------------------------------------------------------------------


def fminimax(
    functions: List[Callable[[np.ndarray], float]],
    x0: np.ndarray,
    bounds: Optional[np.ndarray] = None,
    max_iter: int = 500,
    tol: float = 1e-8,
    lr: float = 0.01,
) -> Dict[str, Union[np.ndarray, float, int]]:
    """极小极大优化：最小化多个函数中的最大值。

    求解 ``min_x max_i f_i(x)``。

    使用平滑化逼近将 max 替换为 log-sum-exp，然后用梯度下降求解。

    Parameters
    ----------
    functions : list of callable
        函数列表，每个 ``f_i(x) -> float``。
    x0 : ndarray, shape (d,)
        初始点。
    bounds : ndarray, shape (d, 2) or None, optional
        箱约束。
    max_iter : int, optional
        最大迭代次数，默认 500。
    tol : float, optional
        收敛容差，默认 1e-8。
    lr : float, optional
        学习率，默认 0.01。

    Returns
    -------
    dict
        ``{'x': 最优解, 'fun': 最优值, 'niter': 迭代次数,
        'fun_values': 各函数在最优解处的值}``。
    """
    bounds = _normalize_bounds(bounds)
    x = np.asarray(x0, dtype=np.float64).copy()
    d = len(x)
    n_funcs = len(functions)

    # 平滑化参数，逐步增大以逼近真实 max
    alpha = 10.0

    def smooth_max(x_: np.ndarray) -> float:
        vals = np.array([_coerce_scalar_output(f(x_)) for f in functions], dtype=np.float64)
        # log-sum-exp 技巧
        m = np.max(vals)
        return m + np.log(np.sum(np.exp(alpha * (vals - m)))) / alpha

    best_x = x.copy()
    best_val = smooth_max(x)

    for it in range(max_iter):
        grad = _numerical_gradient(smooth_max, x)
        x_new = x - lr * grad
        x_new = _project_box(x_new, bounds)

        val = smooth_max(x_new)
        if val < best_val:
            best_val = val
            best_x = x_new.copy()

        if np.linalg.norm(x_new - x) < tol:
            x = x_new
            break
        x = x_new

        # 逐步增大 alpha
        if (it + 1) % 100 == 0 and alpha < 1000:
            alpha *= 2.0

    fun_values = np.array([f(best_x) for f in functions])
    minimax_val = float(np.max(fun_values))
    return {
        "x": best_x,
        "fun": minimax_val,
        "minimax_val": minimax_val,
        "niter": it + 1,
        "fun_values": fun_values,
    }


# ---------------------------------------------------------------------------
# fgoalattain
# ---------------------------------------------------------------------------


def fgoalattain(
    functions: List[Callable[[np.ndarray], float]],
    goals: np.ndarray,
    weights: np.ndarray,
    x0: np.ndarray,
    bounds: Optional[np.ndarray] = None,
    max_iter: int = 500,
    tol: float = 1e-8,
    lr: float = 0.01,
) -> Dict[str, Union[np.ndarray, float, int]]:
    """目标达到法：使各函数值尽可能接近目标值。

    求解 ``min_x max_i (f_i(x) - goal_i) / weight_i``。

    Parameters
    ----------
    functions : list of callable
        函数列表。
    goals : ndarray, shape (k,)
        各函数的目标值。
    weights : ndarray, shape (k,)
        各函数的权重（正值）。
    x0 : ndarray, shape (d,)
        初始点。
    bounds : ndarray, shape (d, 2) or None, optional
        箱约束。
    max_iter : int, optional
        最大迭代次数，默认 500。
    tol : float, optional
        收敛容差，默认 1e-8。
    lr : float, optional
        学习率，默认 0.01。

    Returns
    -------
    dict
        ``{'x': 最优解, 'attainment': 达到因子, 'niter': 迭代次数,
        'fun_values': 各函数值}``。
    """
    goals = np.asarray(goals, dtype=np.float64)
    weights = np.asarray(weights, dtype=np.float64)
    weights = np.maximum(weights, 1e-12)

    # 将目标达到问题转化为 minimax 问题
    def make_scaled(i: int) -> Callable:
        def scaled_f(x: np.ndarray) -> float:
            return (functions[i](x) - goals[i]) / weights[i]
        return scaled_f

    scaled_funcs = [make_scaled(i) for i in range(len(functions))]
    result = fminimax(scaled_funcs, x0, bounds, max_iter, tol, lr)

    fun_values = np.array([f(result["x"]) for f in functions])
    return {
        "x": result["x"],
        "attainment": result["fun"],
        "niter": result["niter"],
        "fun_values": fun_values,
    }


# ---------------------------------------------------------------------------
# saddle_point
# ---------------------------------------------------------------------------


def saddle_point(
    f: Callable[[np.ndarray, np.ndarray], float],
    x0: Optional[Union[float, np.ndarray]] = None,
    y0: Optional[Union[float, np.ndarray]] = None,
    bounds_x: Optional[Union[np.ndarray, List[Tuple[float, float]], Tuple[float, float]]] = None,
    bounds_y: Optional[Union[np.ndarray, List[Tuple[float, float]], Tuple[float, float]]] = None,
    *,
    x_bounds: Optional[Union[np.ndarray, List[Tuple[float, float]], Tuple[float, float]]] = None,
    y_bounds: Optional[Union[np.ndarray, List[Tuple[float, float]], Tuple[float, float]]] = None,
    max_iter: int = 1000,
    lr_x: float = 0.01,
    lr_y: float = 0.01,
    tol: float = 1e-8,
) -> Dict[str, Union[np.ndarray, float, int]]:
    """鞍点问题求解：``min_x max_y f(x, y)``。

    使用梯度下降-上升（Gradient Descent Ascent）算法。

    Parameters
    ----------
    f : callable
        二元函数 ``f(x, y) -> float``。
    x0 : ndarray
        x 的初始值。
    y0 : ndarray
        y 的初始值。
    bounds_x : ndarray or None, optional
        x 的箱约束。
    bounds_y : ndarray or None, optional
        y 的箱约束。
    max_iter : int, optional
        最大迭代次数，默认 1000。
    lr_x : float, optional
        x 的学习率，默认 0.01。
    lr_y : float, optional
        y 的学习率，默认 0.01。
    tol : float, optional
        收敛容差，默认 1e-8。

    Returns
    -------
    dict
        ``{'x': 最优 x, 'y': 最优 y, 'fun': 鞍点值, 'niter': 迭代次数}``。
    """
    if bounds_x is None and x_bounds is not None:
        bounds_x = x_bounds
    if bounds_y is None and y_bounds is not None:
        bounds_y = y_bounds

    bounds_x = _normalize_bounds(bounds_x)
    bounds_y = _normalize_bounds(bounds_y)

    if x0 is None:
        x = np.zeros(1, dtype=np.float64) if bounds_x is None else np.mean(bounds_x, axis=1)
    else:
        x = np.atleast_1d(np.asarray(x0, dtype=np.float64)).copy()

    if y0 is None:
        y = np.zeros(1, dtype=np.float64) if bounds_y is None else np.mean(bounds_y, axis=1)
    else:
        y = np.atleast_1d(np.asarray(y0, dtype=np.float64)).copy()

    def _unwrap(vec: np.ndarray):
        return float(vec[0]) if vec.size == 1 else vec

    def _evaluate(x_vec: np.ndarray, y_vec: np.ndarray) -> float:
        return _coerce_scalar_output(f(_unwrap(x_vec), _unwrap(y_vec)))

    for it in range(max_iter):
        # 对 x 求梯度（下降）
        grad_x = _numerical_gradient(lambda x_: _evaluate(x_, y), x)
        # 对 y 求梯度（上升）
        grad_y = _numerical_gradient(lambda y_: _evaluate(x, y_), y)

        x_new = x - lr_x * grad_x
        y_new = y + lr_y * grad_y

        x_new = _project_box(x_new, bounds_x)
        y_new = _project_box(y_new, bounds_y)

        if np.linalg.norm(x_new - x) + np.linalg.norm(y_new - y) < tol:
            x, y = x_new, y_new
            break
        x, y = x_new, y_new

    return {
        "x": _unwrap(x),
        "y": _unwrap(y),
        "fun": _evaluate(x, y),
        "niter": it + 1,
    }


# ---------------------------------------------------------------------------
# Nash 均衡
# ---------------------------------------------------------------------------


def _simplex_projection(v: np.ndarray) -> np.ndarray:
    """将向量投影到概率单纯形上。

    Parameters
    ----------
    v : ndarray, shape (n,)
        输入向量。

    Returns
    -------
    ndarray, shape (n,)
        单纯形上的投影。
    """
    n = len(v)
    u = np.sort(v)[::-1]
    cssv = np.cumsum(u) - 1.0
    rho = np.max(np.where(u > cssv / np.arange(1, n + 1))[0])
    theta = cssv[rho] / (rho + 1.0)
    return np.maximum(v - theta, 0.0)


def nash_equilibrium(
    payoff_matrix: np.ndarray,
    method: str = "support_enumeration",
    max_iter: int = 10000,
    lr: float = 0.01,
    tol: float = 1e-8,
) -> Dict[str, Union[np.ndarray, float]]:
    """计算二人零和矩阵博弈的 Nash 均衡。

    Parameters
    ----------
    payoff_matrix : ndarray, shape (m, n)
        行玩家的收益矩阵。列玩家的收益为其负值（零和博弈）。
    method : str, optional
        求解方法：

        - ``'support_enumeration'`` : 支撑枚举法（适用于小规模博弈）
        - ``'fictitious_play'`` : 虚拟博弈法
        - ``'gradient'`` : 梯度投影法

        默认 ``'support_enumeration'``。
    max_iter : int, optional
        最大迭代次数（迭代方法使用），默认 10000。
    lr : float, optional
        学习率（梯度法使用），默认 0.01。
    tol : float, optional
        收敛容差，默认 1e-8。

    Returns
    -------
    dict
        ``{'row_strategy': 行玩家混合策略,
        'col_strategy': 列玩家混合策略,
        'value': 博弈值}``。
    """
    A = np.asarray(payoff_matrix, dtype=np.float64)
    m, n = A.shape

    if method == "support_enumeration":
        result = _nash_support_enum(A)
    elif method == "fictitious_play":
        result = _nash_fictitious_play(A, max_iter, tol)
    elif method == "gradient":
        result = _nash_gradient(A, max_iter, lr, tol)
    else:
        raise ValueError(f"未知方法: {method}")

    return {
        **result,
        "p1_strategy": result["row_strategy"],
        "p2_strategy": result["col_strategy"],
    }


def _nash_support_enum(A: np.ndarray) -> Dict[str, Union[np.ndarray, float]]:
    """支撑枚举法求 Nash 均衡。

    遍历所有可能的支撑集组合，求解线性方程组。
    仅适用于小规模博弈（m, n <= 10）。

    Parameters
    ----------
    A : ndarray, shape (m, n)
        收益矩阵。

    Returns
    -------
    dict
    """
    m, n = A.shape

    best_p = np.ones(m) / m
    best_q = np.ones(n) / n
    best_val = best_p @ A @ best_q

    # 尝试所有支撑集大小
    for k in range(1, min(m, n) + 1):
        # 行玩家支撑集
        from itertools import combinations

        for row_support in combinations(range(m), k):
            for col_support in combinations(range(n), k):
                rs = list(row_support)
                cs = list(col_support)

                # 求解列玩家策略 q：A[rs, :][:, cs] @ q_sub = v * 1
                A_sub = A[np.ix_(rs, cs)]
                try:
                    # A_sub @ q_sub = v * ones(k)
                    # 加上约束 sum(q_sub) = 1
                    # 构造增广系统
                    aug = np.vstack([A_sub, np.ones((1, k))])
                    rhs = np.zeros(k + 1)
                    rhs[-1] = 1.0

                    # 最小二乘求解
                    q_sub, _, _, _ = np.linalg.lstsq(aug, rhs, rcond=None)

                    if np.any(q_sub < -1e-10):
                        continue
                    q_sub = np.maximum(q_sub, 0.0)
                    s = np.sum(q_sub)
                    if s < 1e-12:
                        continue
                    q_sub /= s

                    # 求行玩家策略
                    B_sub = A[np.ix_(rs, cs)].T
                    aug2 = np.vstack([B_sub, np.ones((1, k))])
                    rhs2 = np.zeros(k + 1)
                    rhs2[-1] = 1.0
                    p_sub, _, _, _ = np.linalg.lstsq(aug2, rhs2, rcond=None)

                    if np.any(p_sub < -1e-10):
                        continue
                    p_sub = np.maximum(p_sub, 0.0)
                    s2 = np.sum(p_sub)
                    if s2 < 1e-12:
                        continue
                    p_sub /= s2

                    # 构造完整策略
                    p = np.zeros(m)
                    q = np.zeros(n)
                    p[rs] = p_sub
                    q[cs] = q_sub

                    val = p @ A @ q
                    # 检查是否为均衡（无偏离激励）
                    row_payoffs = A @ q
                    col_payoffs = A.T @ p
                    max_row = np.max(row_payoffs)
                    min_col = np.min(col_payoffs)

                    if max_row - val < 1e-6 and val - min_col < 1e-6:
                        return {
                            "row_strategy": p,
                            "col_strategy": q,
                            "p1_strategy": p,
                            "p2_strategy": q,
                            "value": float(val),
                        }

                except np.linalg.LinAlgError:
                    continue

    # 回退：均匀策略
    return {
        "row_strategy": best_p,
        "col_strategy": best_q,
        "p1_strategy": best_p,
        "p2_strategy": best_q,
        "value": float(best_val),
    }


def _nash_fictitious_play(
    A: np.ndarray, max_iter: int, tol: float
) -> Dict[str, Union[np.ndarray, float]]:
    """虚拟博弈法求 Nash 均衡。

    Parameters
    ----------
    A : ndarray, shape (m, n)
    max_iter : int
    tol : float

    Returns
    -------
    dict
    """
    m, n = A.shape
    row_counts = np.zeros(m)
    col_counts = np.zeros(n)

    # 初始行动
    row_action = 0
    col_action = 0
    row_counts[row_action] = 1
    col_counts[col_action] = 1

    for t in range(1, max_iter + 1):
        # 行玩家最佳响应
        col_freq = col_counts / np.sum(col_counts)
        row_payoffs = A @ col_freq
        row_action = int(np.argmax(row_payoffs))
        row_counts[row_action] += 1

        # 列玩家最佳响应（最小化行玩家收益）
        row_freq = row_counts / np.sum(row_counts)
        col_payoffs = A.T @ row_freq
        col_action = int(np.argmin(col_payoffs))
        col_counts[col_action] += 1

        # 检查收敛
        if t > 100:
            p = row_counts / np.sum(row_counts)
            q = col_counts / np.sum(col_counts)
            val = p @ A @ q
            max_row = np.max(A @ q)
            min_col = np.min(A.T @ p)
            if max_row - min_col < tol:
                return {
                    "row_strategy": p,
                    "col_strategy": q,
                    "p1_strategy": p,
                    "p2_strategy": q,
                    "value": float(val),
                }

    p = row_counts / np.sum(row_counts)
    q = col_counts / np.sum(col_counts)
    return {
        "row_strategy": p,
        "col_strategy": q,
        "p1_strategy": p,
        "p2_strategy": q,
        "value": float(p @ A @ q),
    }


def _nash_gradient(
    A: np.ndarray, max_iter: int, lr: float, tol: float
) -> Dict[str, Union[np.ndarray, float]]:
    """梯度投影法求 Nash 均衡。

    Parameters
    ----------
    A : ndarray, shape (m, n)
    max_iter : int
    lr : float
    tol : float

    Returns
    -------
    dict
    """
    m, n = A.shape
    p = np.ones(m) / m
    q = np.ones(n) / n

    for _ in range(max_iter):
        # 行玩家梯度上升（最大化 p^T A q）
        grad_p = A @ q
        p_new = _simplex_projection(p + lr * grad_p)

        # 列玩家梯度下降（最小化 p^T A q）
        grad_q = A.T @ p
        q_new = _simplex_projection(q - lr * grad_q)

        if np.linalg.norm(p_new - p) + np.linalg.norm(q_new - q) < tol:
            p, q = p_new, q_new
            break
        p, q = p_new, q_new

    return {
        "row_strategy": p,
        "col_strategy": q,
        "p1_strategy": p,
        "p2_strategy": q,
        "value": float(p @ A @ q),
    }
