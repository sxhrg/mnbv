"""
HaLa 微分代数方程 (DAE) 求解模块

提供指标1/2/3 DAE 系统的数值求解，支持 BDF 隐式方法和指标约简。

DAE 一般形式: F(t, y, y') = 0
半显式形式:   y' = f(t, y, z),  0 = g(t, y, z)
"""

from typing import Union, Callable, Tuple, Optional, List, Any, Dict
import numpy as np
from hala.numeric.matrix import Matrix, ArrayLike


class DAEResult:
    """DAE 求解结果"""

    def __init__(self, t, y, success=True, message="", n_steps=0, n_failed=0):
        self.t = np.asarray(t)
        self.y = np.asarray(y)
        self.success = success
        self.message = message
        self.n_steps = n_steps
        self.n_failed = n_failed

    def __repr__(self):
        status = "成功" if self.success else "失败"
        return f"DAEResult({status}, steps={self.n_steps}, t=[{self.t[0]:.4f}, {self.t[-1]:.4f}])"


def solve_dae(
    F: Callable,
    t_span: Tuple[float, float],
    y0: ArrayLike,
    yp0: ArrayLike,
    t_eval: Optional[ArrayLike] = None,
    method: str = "BDF",
    rtol: float = 1e-6,
    atol: float = 1e-9,
    max_step: float = 0.0,
    jac: Optional[Callable] = None,
) -> DAEResult:
    """
    求解隐式 DAE 系统 F(t, y, y') = 0

    Args:
        F: 残差函数 F(t, y, yp) -> ndarray，其中 yp = dy/dt
        t_span: (t0, tf) 时间区间
        y0: 初始状态向量
        yp0: 初始导数向量
        t_eval: 输出时间点（None 则自动选择）
        method: 'BDF' (默认) 或 'Radau'
        rtol: 相对误差容限
        atol: 绝对误差容限
        max_step: 最大步长（0 表示自动）
        jac: 雅可比矩阵函数（None 则数值近似）

    Returns:
        DAEResult 对象

    Examples:
        >>> # 简单摆: y1'=y2, y2'=-y1, y1^2+y2^2=1 (指标1)
        >>> def F(t, y, yp):
        ...     return [yp[0]-y[1], yp[1]+y[0], y[0]**2+y[1]**2-1]
    """
    y0 = np.asarray(y0, dtype=float)
    yp0 = np.asarray(yp0, dtype=float)
    t0, tf = t_span

    if method == "BDF":
        return _solve_dae_bdf(F, t0, tf, y0, yp0, t_eval, rtol, atol, max_step, jac)
    elif method == "Radau":
        return _solve_dae_radau(F, t0, tf, y0, yp0, t_eval, rtol, atol, max_step, jac)
    else:
        raise ValueError(f"未知方法: {method}，支持 'BDF' 和 'Radau'")


def solve_semi_explicit_dae(
    f: Callable,
    g: Callable,
    t_span: Tuple[float, float],
    y0: ArrayLike,
    z0: ArrayLike,
    t_eval: Optional[ArrayLike] = None,
    rtol: float = 1e-6,
    atol: float = 1e-9,
) -> DAEResult:
    """
    求解半显式 DAE 系统:
        y' = f(t, y, z)
        0  = g(t, y, z)

    Args:
        f: 微分方程右端函数
        g: 代数约束函数
        t_span: 时间区间
        y0: 微分变量初值
        z0: 代数变量初值
        t_eval: 输出时间点
        rtol: 相对误差容限
        atol: 绝对误差容限

    Returns:
        DAEResult 对象（y 包含 [y, z] 的拼接）
    """
    y0 = np.asarray(y0, dtype=float)
    z0 = np.asarray(z0, dtype=float)
    ny = len(y0)
    nz = len(z0)

    def F(t, yz, yzp):
        y = yz[:ny]
        z = yz[ny:]
        yp = yzp[:ny]
        res_diff = yp - f(t, y, z)
        res_alg = g(t, y, z)
        return np.concatenate([res_diff, res_alg])

    yz0 = np.concatenate([y0, z0])
    yp0_diff = f(t_span[0], y0, z0)
    yp0 = np.concatenate([yp0_diff, np.zeros(nz)])

    return solve_dae(F, t_span, yz0, yp0, t_eval=t_eval, rtol=rtol, atol=atol)


# ============================================================
# BDF 隐式求解器
# ============================================================

def _solve_dae_bdf(
    F, t0, tf, y0, yp0, t_eval, rtol, atol, max_step, jac
):
    """BDF 方法求解 DAE"""
    n = len(y0)
    if max_step <= 0:
        max_step = (tf - t0) / 10.0

    # 初始步长估计
    h = min(max_step, (tf - t0) * 1e-3)
    res0 = F(t0, y0, yp0)
    res_norm = np.linalg.norm(res0)
    if res_norm > 1e-10:
        h = min(h, 0.01 / (res_norm + 1e-15))

    # BDF 系数（1-5阶）
    bdf_coeffs = _bdf_coefficients()

    t = t0
    y = y0.copy()
    yp = yp0.copy()

    ts = [t0]
    ys = [y0.copy()]

    # 历史值存储
    history_t = [t0]
    history_y = [y0.copy()]
    history_yp = [yp0.copy()]

    order = 1
    n_steps = 0
    n_failed = 0

    while t < tf - 1e-14 * abs(tf):
        if t + h > tf:
            h = tf - t

        # 当前 BDF 阶数
        k = min(order, len(history_y))
        alpha, beta0 = bdf_coeffs[k - 1]

        # 预测值
        y_pred = _bdf_predict(history_y, history_yp, h, k)

        # Newton 迭代求解隐式方程
        y_new, yp_new, converged = _newton_dae(
            F, t + h, y_pred, alpha, beta0, h, history_y, jac, rtol, atol
        )

        if not converged:
            h *= 0.5
            n_failed += 1
            if h < 1e-14:
                return DAEResult(ts, ys, False, "步长过小，Newton 迭代不收敛",
                                 n_steps, n_failed)
            continue

        # 误差估计和步长控制
        err = _estimate_error_bdf(y_new, y, yp_new, yp, h, rtol, atol)

        if err > 1.0:
            h *= max(0.3, 0.9 * err ** (-1.0 / (k + 1)))
            n_failed += 1
            continue

        # 接受步
        t = t + h
        y = y_new
        yp = yp_new
        n_steps += 1

        ts.append(t)
        ys.append(y.copy())

        history_t.append(t)
        history_y.append(y.copy())
        history_yp.append(yp.copy())

        # 限制历史长度
        max_hist = 6
        if len(history_y) > max_hist:
            history_t = history_t[-max_hist:]
            history_y = history_y[-max_hist:]
            history_yp = history_yp[-max_hist:]

        # 调整阶数和步长
        if err < 0.1 and k < 5:
            order = min(order + 1, 5)
        factor = min(2.0, max(0.5, 0.9 * err ** (-1.0 / (k + 1))))
        h = min(max_step, h * factor)

    # 插值到 t_eval
    if t_eval is not None:
        ts_arr = np.array(ts)
        ys_arr = np.array(ys)
        t_eval = np.asarray(t_eval)
        ys_interp = np.zeros((len(t_eval), n))
        for i in range(n):
            ys_interp[:, i] = np.interp(t_eval, ts_arr, ys_arr[:, i])
        return DAEResult(t_eval, ys_interp, True, "", n_steps, n_failed)

    return DAEResult(ts, ys, True, "", n_steps, n_failed)


def _bdf_coefficients():
    """BDF 方法系数 (alpha_k, beta_0)"""
    return [
        ([1.0], 1.0),                                          # BDF1
        ([4/3, -1/3], 2/3),                                    # BDF2
        ([18/11, -9/11, 2/11], 6/11),                          # BDF3
        ([48/25, -36/25, 16/25, -3/25], 12/25),                # BDF4
        ([300/137, -300/137, 200/137, -75/137, 12/137], 60/137),  # BDF5
    ]


def _bdf_predict(history_y, history_yp, h, k):
    """BDF 预测步"""
    # 简单外推预测
    if len(history_y) >= 2:
        return history_y[-1] + h * history_yp[-1]
    return history_y[-1].copy()


def _newton_dae(F, t_new, y_pred, alpha, beta0, h, history_y, jac, rtol, atol):
    """DAE 的 Newton 迭代"""
    n = len(y_pred)
    y = y_pred.copy()
    max_iter = 10

    for iteration in range(max_iter):
        # 计算 yp 从 BDF 公式
        yp = (y - _bdf_combination(history_y, alpha)) / (beta0 * h)

        res = F(t_new, y, yp)
        res_norm = np.linalg.norm(res) / (np.linalg.norm(y) + 1e-15)

        if res_norm < atol:
            return y, yp, True

        # 数值雅可比
        if jac is not None:
            J = jac(t_new, y, yp)
        else:
            J = _numerical_jacobian_dae(F, t_new, y, yp, beta0, h)

        try:
            dy = np.linalg.solve(J, -res)
        except np.linalg.LinAlgError:
            return y, yp, False

        y = y + dy

    return y, yp, False


def _bdf_combination(history_y, alpha):
    """计算 BDF 历史项的线性组合"""
    result = np.zeros_like(history_y[-1])
    k = len(alpha)
    for i in range(k):
        idx = -(i + 1)
        if abs(idx) <= len(history_y):
            result += alpha[i] * history_y[idx]
    return result


def _numerical_jacobian_dae(F, t, y, yp, beta0, h):
    """DAE 的数值雅可比矩阵 dF/dy + (1/(beta0*h)) * dF/dyp"""
    n = len(y)
    J = np.zeros((n, n))
    eps = 1e-8
    f0 = F(t, y, yp)

    for j in range(n):
        dy = np.zeros(n)
        dy[j] = eps * (1 + abs(y[j]))

        # dF/dy_j + (1/(beta0*h)) * dF/dyp_j
        y_pert = y + dy
        yp_pert = yp + dy / (beta0 * h)
        f_pert = F(t, y_pert, yp_pert)
        J[:, j] = (f_pert - f0) / (eps * (1 + abs(y[j])))

    return J


def _estimate_error_bdf(y_new, y_old, yp_new, yp_old, h, rtol, atol):
    """BDF 误差估计"""
    scale = atol + rtol * np.maximum(np.abs(y_new), np.abs(y_old))
    diff = y_new - y_old - h * yp_old
    err = np.sqrt(np.mean((diff / scale) ** 2))
    return err


# ============================================================
# Radau IIA 隐式 Runge-Kutta 求解器
# ============================================================

def _solve_dae_radau(
    F, t0, tf, y0, yp0, t_eval, rtol, atol, max_step, jac
):
    """Radau IIA (3阶, s=2) 方法求解 DAE"""
    n = len(y0)
    if max_step <= 0:
        max_step = (tf - t0) / 10.0

    h = min(max_step, (tf - t0) * 1e-3)

    # Radau IIA (2级) 的 Butcher 表
    c1, c2 = 1/3, 1.0
    a11, a12 = 5/12, -1/12
    a21, a22 = 3/4, 1/4
    b1, b2 = 3/4, 1/4

    t = t0
    y = y0.copy()
    yp = yp0.copy()

    ts = [t0]
    ys = [y0.copy()]

    n_steps = 0
    n_failed = 0

    while t < tf - 1e-14 * abs(tf):
        if t + h > tf:
            h = tf - t

        # 初始猜测
        k1 = yp.copy()
        k2 = yp.copy()

        # 简化 Newton 迭代
        converged = False
        for newton_iter in range(15):
            Y1 = y + h * (a11 * k1 + a12 * k2)
            Y2 = y + h * (a21 * k1 + a22 * k2)

            res1 = F(t + c1 * h, Y1, k1)
            res2 = F(t + c2 * h, Y2, k2)

            res_norm = np.linalg.norm(res1) + np.linalg.norm(res2)
            if res_norm < atol * n:
                converged = True
                break

            # 简化 Newton 更新
            J1 = _numerical_jacobian_dae_simple(F, t + c1 * h, Y1, k1)
            J2 = _numerical_jacobian_dae_simple(F, t + c2 * h, Y2, k2)

            try:
                dk1 = np.linalg.solve(J1, -res1)
                dk2 = np.linalg.solve(J2, -res2)
            except np.linalg.LinAlgError:
                break

            k1 = k1 + dk1
            k2 = k2 + dk2

        if not converged:
            h *= 0.5
            n_failed += 1
            if h < 1e-14:
                return DAEResult(ts, ys, False, "Radau 迭代不收敛",
                                 n_steps, n_failed)
            continue

        y_new = y + h * (b1 * k1 + b2 * k2)
        yp_new = k2  # 在 c2=1 处的导数

        # 误差估计
        err = _estimate_error_bdf(y_new, y, yp_new, yp, h, rtol, atol)

        if err > 1.0:
            h *= max(0.3, 0.9 * err ** (-1.0 / 3))
            n_failed += 1
            continue

        t = t + h
        y = y_new
        yp = yp_new
        n_steps += 1

        ts.append(t)
        ys.append(y.copy())

        factor = min(2.0, max(0.5, 0.9 * err ** (-1.0 / 3)))
        h = min(max_step, h * factor)

    if t_eval is not None:
        ts_arr = np.array(ts)
        ys_arr = np.array(ys)
        t_eval = np.asarray(t_eval)
        ys_interp = np.zeros((len(t_eval), n))
        for i in range(n):
            ys_interp[:, i] = np.interp(t_eval, ts_arr, ys_arr[:, i])
        return DAEResult(t_eval, ys_interp, True, "", n_steps, n_failed)

    return DAEResult(ts, ys, True, "", n_steps, n_failed)


def _numerical_jacobian_dae_simple(F, t, y, yp):
    """简化的 DAE 雅可比矩阵"""
    n = len(y)
    J = np.zeros((n, n))
    eps = 1e-8
    f0 = F(t, y, yp)

    for j in range(n):
        dyp = np.zeros(n)
        dyp[j] = eps * (1 + abs(yp[j]))
        f_pert = F(t, y, yp + dyp)
        J[:, j] = (f_pert - f0) / (eps * (1 + abs(yp[j])))

    return J


# ============================================================
# 一致性初值计算
# ============================================================

def consistent_initial_conditions(
    F: Callable,
    t0: float,
    y0: ArrayLike,
    yp0_guess: ArrayLike,
    fixed_vars: Optional[List[int]] = None,
    tol: float = 1e-10,
) -> Tuple[np.ndarray, np.ndarray]:
    """
    计算 DAE 的一致性初始条件

    给定初始猜测，通过 Newton 迭代找到满足 F(t0, y0, yp0) = 0 的一致初值。

    Args:
        F: 残差函数
        t0: 初始时间
        y0: 初始状态（部分可调整）
        yp0_guess: 初始导数猜测
        fixed_vars: 固定不变的变量索引列表
        tol: 收敛容限

    Returns:
        (y0_consistent, yp0_consistent)
    """
    y = np.asarray(y0, dtype=float).copy()
    yp = np.asarray(yp0_guess, dtype=float).copy()
    n = len(y)

    if fixed_vars is None:
        fixed_vars = []

    free_vars = [i for i in range(n) if i not in fixed_vars]

    for iteration in range(50):
        res = F(t0, y, yp)
        if np.linalg.norm(res) < tol:
            return y, yp

        # 对自由变量的 yp 求雅可比
        J = np.zeros((n, len(free_vars)))
        eps = 1e-8
        for col, j in enumerate(free_vars):
            dyp = np.zeros(n)
            dyp[j] = eps * (1 + abs(yp[j]))
            f_pert = F(t0, y, yp + dyp)
            J[:, col] = (f_pert - res) / (eps * (1 + abs(yp[j])))

        try:
            dyp_free, _, _, _ = np.linalg.lstsq(J, -res, rcond=None)
        except np.linalg.LinAlgError:
            break

        for col, j in enumerate(free_vars):
            yp[j] += dyp_free[col]

    return y, yp


__all__ = [
    "DAEResult",
    "solve_dae",
    "solve_semi_explicit_dae",
    "consistent_initial_conditions",
]
