"""
HaLa 无约束优化库

完全对标 MATLAB fminunc 和 Mathematica FindMinimum。

线搜索方法：
- Armijo 回退
- Wolfe 条件
- 强 Wolfe 条件
- 精确线搜索（黄金分割）

一阶方法：
- 梯度下降
- 动量梯度下降
- Nesterov 加速
- AdaGrad
- RMSprop
- Adam / AdamW
- 共轭梯度 (FR, PR, HS, DY, HZ)

二阶方法：
- Newton 法
- 修正 Newton 法
- Gauss-Newton 法
- Levenberg-Marquardt 法

拟 Newton 方法：
- BFGS
- L-BFGS
- DFP
- SR1

信赖域方法：
- Cauchy 点
- Dogleg
- Steihaug-CG

参考：
- Nocedal & Wright: "Numerical Optimization"
- Boyd & Vandenberghe: "Convex Optimization"
- Bertsekas: "Nonlinear Programming"

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable, Dict
import math


# ==================== 第一部分：线搜索 ====================

def armijo_backtrack(f: Callable, x: np.ndarray, d: np.ndarray,
                     grad: np.ndarray = None, alpha0: float = 1.0,
                     c1: float = 1e-4, rho: float = 0.5,
                     max_iter: int = 100) -> Tuple[float, int]:
    """
    Armijo 回退线搜索

    找满足 Armijo 条件的步长：
    f(x + α d) ≤ f(x) + c1 α ∇f(x)^T d

    Args:
        f: 目标函数
        x: 当前点
        d: 搜索方向
        grad: 当前梯度（可选）
        alpha0: 初始步长
        c1: Armijo 参数 (0 < c1 < 1)
        rho: 回退因子 (0 < rho < 1)
        max_iter: 最大迭代次数

    Returns:
        (alpha, n_evals): 步长和函数评估次数

    Examples:
        >>> f = lambda x: x[0]**2 + x[1]**2
        >>> x = np.array([1.0, 1.0])
        >>> d = np.array([-1.0, -1.0])
        >>> alpha, _ = armijo_backtrack(f, x, d)
    """
    x = np.asarray(x, dtype=np.float64)
    d = np.asarray(d, dtype=np.float64)

    f0 = f(x)
    n_evals = 1

    if grad is None:
        grad = numerical_gradient(f, x)
        n_evals += len(x)

    slope = np.dot(grad, d)

    if slope >= 0:
        return 0.0, n_evals

    alpha = alpha0

    for _ in range(max_iter):
        f_new = f(x + alpha * d)
        n_evals += 1

        if f_new <= f0 + c1 * alpha * slope:
            return alpha, n_evals

        alpha *= rho

    return alpha, n_evals


def wolfe_line_search(f: Callable, grad_f: Callable, x: np.ndarray,
                      d: np.ndarray, alpha0: float = 1.0,
                      c1: float = 1e-4, c2: float = 0.9,
                      max_iter: int = 100) -> Tuple[float, int]:
    """
    Wolfe 条件线搜索

    找满足 Wolfe 条件的步长：
    1. f(x + α d) ≤ f(x) + c1 α ∇f(x)^T d  (Armijo)
    2. ∇f(x + α d)^T d ≥ c2 ∇f(x)^T d      (曲率条件)

    使用插值和放大搜索。

    Args:
        f: 目标函数
        grad_f: 梯度函数
        x: 当前点
        d: 搜索方向
        alpha0: 初始步长
        c1, c2: Wolfe 参数 (0 < c1 < c2 < 1)
        max_iter: 最大迭代次数

    Returns:
        (alpha, n_evals): 步长和函数评估次数
    """
    x = np.asarray(x, dtype=np.float64)
    d = np.asarray(d, dtype=np.float64)

    f0 = f(x)
    g0 = grad_f(x)
    slope0 = np.dot(g0, d)
    n_evals = 2

    if slope0 >= 0:
        return 0.0, n_evals

    alpha_lo, alpha_hi = 0.0, alpha0
    f_lo = f0

    for _ in range(max_iter):
        f_hi = f(x + alpha_hi * d)
        n_evals += 1

        if f_hi > f0 + c1 * alpha_hi * slope0 or (f_hi >= f_lo and _ > 0):
            return _zoom(f, grad_f, x, d, alpha_lo, alpha_hi, f0, slope0, c1, c2, n_evals)

        g_hi = grad_f(x + alpha_hi * d)
        n_evals += 1
        slope_hi = np.dot(g_hi, d)

        if abs(slope_hi) <= -c2 * slope0:
            return alpha_hi, n_evals

        if slope_hi >= 0:
            return _zoom(f, grad_f, x, d, alpha_hi, alpha_lo, f0, slope0, c1, c2, n_evals)

        alpha_lo = alpha_hi
        f_lo = f_hi
        alpha_hi = min(2 * alpha_hi, 100.0)

    return alpha_hi, n_evals


def _zoom(f: Callable, grad_f: Callable, x: np.ndarray, d: np.ndarray,
          alpha_lo: float, alpha_hi: float, f0: float, slope0: float,
          c1: float, c2: float, n_evals: int) -> Tuple[float, int]:
    """Wolfe 线搜索的 zoom 过程"""
    max_iter = 20

    for _ in range(max_iter):
        alpha = (alpha_lo + alpha_hi) / 2

        f_alpha = f(x + alpha * d)
        n_evals += 1

        f_lo = f(x + alpha_lo * d)
        n_evals += 1

        if f_alpha > f0 + c1 * alpha * slope0 or f_alpha >= f_lo:
            alpha_hi = alpha
        else:
            g_alpha = grad_f(x + alpha * d)
            n_evals += 1
            slope_alpha = np.dot(g_alpha, d)

            if abs(slope_alpha) <= -c2 * slope0:
                return alpha, n_evals

            if slope_alpha * (alpha_hi - alpha_lo) >= 0:
                alpha_hi = alpha_lo

            alpha_lo = alpha

    return alpha, n_evals


def strong_wolfe_line_search(f: Callable, grad_f: Callable, x: np.ndarray,
                              d: np.ndarray, alpha0: float = 1.0,
                              c1: float = 1e-4, c2: float = 0.9,
                              max_iter: int = 100) -> Tuple[float, int]:
    """
    强 Wolfe 条件线搜索

    找满足强 Wolfe 条件的步长：
    1. f(x + α d) ≤ f(x) + c1 α ∇f(x)^T d  (Armijo)
    2. |∇f(x + α d)^T d| ≤ c2 |∇f(x)^T d|  (强曲率条件)

    Args:
        f: 目标函数
        grad_f: 梯度函数
        x: 当前点
        d: 搜索方向
        alpha0: 初始步长
        c1, c2: Wolfe 参数
        max_iter: 最大迭代次数

    Returns:
        (alpha, n_evals): 步长和函数评估次数
    """
    x = np.asarray(x, dtype=np.float64)
    d = np.asarray(d, dtype=np.float64)

    f0 = f(x)
    g0 = grad_f(x)
    slope0 = np.dot(g0, d)
    n_evals = 2

    if slope0 >= 0:
        return 0.0, n_evals

    alpha_prev = 0.0
    alpha = alpha0
    f_prev = f0

    for i in range(1, max_iter + 1):
        f_alpha = f(x + alpha * d)
        n_evals += 1

        if f_alpha > f0 + c1 * alpha * slope0 or (f_alpha >= f_prev and i > 1):
            return _strong_zoom(f, grad_f, x, d, alpha_prev, alpha,
                               f0, f_prev, slope0, c1, c2, n_evals)

        g_alpha = grad_f(x + alpha * d)
        n_evals += 1
        slope_alpha = np.dot(g_alpha, d)

        if abs(slope_alpha) <= c2 * abs(slope0):
            return alpha, n_evals

        if slope_alpha >= 0:
            return _strong_zoom(f, grad_f, x, d, alpha, alpha_prev,
                               f0, f_alpha, slope0, c1, c2, n_evals)

        alpha_prev = alpha
        f_prev = f_alpha
        alpha = min(2 * alpha, 100.0)

    return alpha, n_evals


def _strong_zoom(f: Callable, grad_f: Callable, x: np.ndarray, d: np.ndarray,
                 alpha_lo: float, alpha_hi: float, f0: float, f_lo: float,
                 slope0: float, c1: float, c2: float, n_evals: int) -> Tuple[float, int]:
    """强 Wolfe 线搜索的 zoom 过程"""
    max_iter = 20

    for _ in range(max_iter):
        alpha = (alpha_lo + alpha_hi) / 2

        f_alpha = f(x + alpha * d)
        n_evals += 1

        if f_alpha > f0 + c1 * alpha * slope0 or f_alpha >= f_lo:
            alpha_hi = alpha
        else:
            g_alpha = grad_f(x + alpha * d)
            n_evals += 1
            slope_alpha = np.dot(g_alpha, d)

            if abs(slope_alpha) <= c2 * abs(slope0):
                return alpha, n_evals

            if slope_alpha * (alpha_hi - alpha_lo) >= 0:
                alpha_hi = alpha_lo

            alpha_lo = alpha
            f_lo = f_alpha

    return alpha, n_evals


def exact_line_search(f: Callable, x: np.ndarray, d: np.ndarray,
                      a: float = 0.0, b: float = 2.0,
                      tol: float = 1e-8, max_iter: int = 100) -> Tuple[float, int]:
    """
    精确线搜索（黄金分割法）

    找 min_{α≥0} f(x + α d)

    Args:
        f: 目标函数
        x: 当前点
        d: 搜索方向
        a, b: 搜索区间
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (alpha, n_evals): 最优步长和函数评估次数
    """
    x = np.asarray(x, dtype=np.float64)
    d = np.asarray(d, dtype=np.float64)

    phi = (1 + np.sqrt(5)) / 2
    rho = 1 / phi

    n_evals = 0

    c = b - rho * (b - a)
    d_pt = a + rho * (b - a)

    fc = f(x + c * d)
    fd = f(x + d_pt * d)
    n_evals += 2

    for _ in range(max_iter):
        if abs(b - a) < tol:
            break

        if fc < fd:
            b = d_pt
            d_pt = c
            fd = fc
            c = b - rho * (b - a)
            fc = f(x + c * d)
            n_evals += 1
        else:
            a = c
            c = d_pt
            fc = fd
            d_pt = a + rho * (b - a)
            fd = f(x + d_pt * d)
            n_evals += 1

    return (a + b) / 2, n_evals


def quadratic_interpolation(f: Callable, x: np.ndarray, d: np.ndarray,
                            alpha0: float = 1.0, max_iter: int = 20) -> Tuple[float, int]:
    """
    二次插值线搜索

    使用二次插值找最优步长。

    Args:
        f: 目标函数
        x: 当前点
        d: 搜索方向
        alpha0: 初始步长
        max_iter: 最大迭代次数

    Returns:
        (alpha, n_evals): 步长和函数评估次数
    """
    x = np.asarray(x, dtype=np.float64)
    d = np.asarray(d, dtype=np.float64)

    f0 = f(x)
    n_evals = 1

    # 数值梯度
    eps = 1e-8
    fp0 = (f(x + eps * d) - f0) / eps
    n_evals += 1

    alpha = alpha0
    f_alpha = f(x + alpha * d)
    n_evals += 1

    for _ in range(max_iter):
        # 二次插值
        denom = 2 * (f_alpha - f0 - fp0 * alpha)
        if abs(denom) < 1e-15:
            break

        alpha_new = -fp0 * alpha ** 2 / denom

        if alpha_new < 0.1 * alpha:
            alpha_new = 0.1 * alpha
        elif alpha_new > 0.9 * alpha:
            alpha_new = 0.9 * alpha

        f_new = f(x + alpha_new * d)
        n_evals += 1

        if f_new < f_alpha:
            alpha = alpha_new
            f_alpha = f_new
        else:
            break

    return alpha, n_evals


# ==================== 第二部分：一阶方法 ====================

def gradient_descent(f: Callable, grad_f: Callable, x0: np.ndarray,
                     lr: float = 0.01, tol: float = 1e-8,
                     max_iter: int = 10000, line_search: str = None) -> Tuple[np.ndarray, float, dict]:
    """
    梯度下降法

    x_{k+1} = x_k - α ∇f(x_k)

    Args:
        f: 目标函数
        grad_f: 梯度函数
        x0: 初始点
        lr: 学习率（固定步长）
        tol: 收敛容差
        max_iter: 最大迭代次数
        line_search: 线搜索方法 ('armijo', 'wolfe', 'exact', None)

    Returns:
        (x_opt, f_opt, info): 最优点、最优值、信息字典

    Examples:
        >>> f = lambda x: x[0]**2 + x[1]**2
        >>> grad_f = lambda x: 2 * x
        >>> x_opt, f_opt, info = gradient_descent(f, grad_f, np.array([1.0, 1.0]))
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    n = len(x)

    f_vals = [f(x)]
    grad_norms = []
    n_evals = 1
    n_grad_evals = 0

    for iteration in range(max_iter):
        g = grad_f(x)
        n_grad_evals += 1

        grad_norm = np.linalg.norm(g)
        grad_norms.append(grad_norm)

        if grad_norm < tol:
            return x, f(x), {
                'iterations': iteration,
                'converged': True,
                'f_vals': f_vals,
                'grad_norms': grad_norms,
                'n_evals': n_evals,
                'n_grad_evals': n_grad_evals
            }

        d = -g

        if line_search == 'armijo':
            alpha, evals = armijo_backtrack(f, x, d, g)
            n_evals += evals
        elif line_search == 'wolfe':
            alpha, evals = wolfe_line_search(f, grad_f, x, d)
            n_evals += evals
        elif line_search == 'exact':
            alpha, evals = exact_line_search(f, x, d)
            n_evals += evals
        else:
            alpha = lr

        x = x + alpha * d
        f_vals.append(f(x))
        n_evals += 1

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'f_vals': f_vals,
        'grad_norms': grad_norms,
        'n_evals': n_evals,
        'n_grad_evals': n_grad_evals
    }


def momentum_gd(f: Callable, grad_f: Callable, x0: np.ndarray,
                lr: float = 0.01, momentum: float = 0.9,
                tol: float = 1e-8, max_iter: int = 10000) -> Tuple[np.ndarray, float, dict]:
    """
    动量梯度下降

    v_{k+1} = β v_k + ∇f(x_k)
    x_{k+1} = x_k - α v_{k+1}

    Args:
        f: 目标函数
        grad_f: 梯度函数
        x0: 初始点
        lr: 学习率
        momentum: 动量系数 β
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    v = np.zeros_like(x)

    f_vals = [f(x)]

    for iteration in range(max_iter):
        g = grad_f(x)

        if np.linalg.norm(g) < tol:
            return x, f(x), {
                'iterations': iteration,
                'converged': True,
                'f_vals': f_vals
            }

        v = momentum * v + g
        x = x - lr * v
        f_vals.append(f(x))

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'f_vals': f_vals
    }


def nesterov_gd(f: Callable, grad_f: Callable, x0: np.ndarray,
                lr: float = 0.01, momentum: float = 0.9,
                tol: float = 1e-8, max_iter: int = 10000) -> Tuple[np.ndarray, float, dict]:
    """
    Nesterov 加速梯度下降

    v_{k+1} = β v_k + ∇f(x_k - α β v_k)
    x_{k+1} = x_k - α v_{k+1}

    Args:
        f: 目标函数
        grad_f: 梯度函数
        x0: 初始点
        lr: 学习率
        momentum: 动量系数
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    v = np.zeros_like(x)

    f_vals = [f(x)]

    for iteration in range(max_iter):
        # 超前点
        x_ahead = x - lr * momentum * v

        g = grad_f(x_ahead)

        if np.linalg.norm(g) < tol:
            return x, f(x), {
                'iterations': iteration,
                'converged': True,
                'f_vals': f_vals
            }

        v = momentum * v + g
        x = x - lr * v
        f_vals.append(f(x))

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'f_vals': f_vals
    }


def adagrad(f: Callable, grad_f: Callable, x0: np.ndarray,
            lr: float = 0.01, eps: float = 1e-8,
            tol: float = 1e-8, max_iter: int = 10000) -> Tuple[np.ndarray, float, dict]:
    """
    AdaGrad 自适应学习率

    G_{k+1} = G_k + g_k ⊙ g_k
    x_{k+1} = x_k - α g_k / √(G_{k+1} + ε)

    Args:
        f: 目标函数
        grad_f: 梯度函数
        x0: 初始点
        lr: 初始学习率
        eps: 数值稳定性参数
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    G = np.zeros_like(x)

    f_vals = [f(x)]

    for iteration in range(max_iter):
        g = grad_f(x)

        if np.linalg.norm(g) < tol:
            return x, f(x), {
                'iterations': iteration,
                'converged': True,
                'f_vals': f_vals
            }

        G = G + g ** 2
        x = x - lr * g / (np.sqrt(G) + eps)
        f_vals.append(f(x))

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'f_vals': f_vals
    }


def rmsprop(f: Callable, grad_f: Callable, x0: np.ndarray,
            lr: float = 0.001, beta: float = 0.9, eps: float = 1e-8,
            tol: float = 1e-8, max_iter: int = 10000) -> Tuple[np.ndarray, float, dict]:
    """
    RMSprop

    v_{k+1} = β v_k + (1-β) g_k ⊙ g_k
    x_{k+1} = x_k - α g_k / √(v_{k+1} + ε)

    Args:
        f: 目标函数
        grad_f: 梯度函数
        x0: 初始点
        lr: 学习率
        beta: 衰减率
        eps: 数值稳定性参数
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    v = np.zeros_like(x)

    f_vals = [f(x)]

    for iteration in range(max_iter):
        g = grad_f(x)

        if np.linalg.norm(g) < tol:
            return x, f(x), {
                'iterations': iteration,
                'converged': True,
                'f_vals': f_vals
            }

        v = beta * v + (1 - beta) * g ** 2
        x = x - lr * g / (np.sqrt(v) + eps)
        f_vals.append(f(x))

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'f_vals': f_vals
    }


def adam(f: Callable, grad_f: Callable, x0: np.ndarray,
         lr: float = 0.001, beta1: float = 0.9, beta2: float = 0.999,
         eps: float = 1e-8, tol: float = 1e-8,
         max_iter: int = 10000) -> Tuple[np.ndarray, float, dict]:
    """
    Adam (Adaptive Moment Estimation)

    m_{k+1} = β1 m_k + (1-β1) g_k
    v_{k+1} = β2 v_k + (1-β2) g_k^2
    m̂ = m / (1 - β1^k)
    v̂ = v / (1 - β2^k)
    x_{k+1} = x_k - α m̂ / (√v̂ + ε)

    Args:
        f: 目标函数
        grad_f: 梯度函数
        x0: 初始点
        lr: 学习率
        beta1, beta2: 衰减率
        eps: 数值稳定性参数
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    m = np.zeros_like(x)
    v = np.zeros_like(x)

    f_vals = [f(x)]

    for iteration in range(1, max_iter + 1):
        g = grad_f(x)

        if np.linalg.norm(g) < tol:
            return x, f(x), {
                'iterations': iteration,
                'converged': True,
                'f_vals': f_vals
            }

        m = beta1 * m + (1 - beta1) * g
        v = beta2 * v + (1 - beta2) * g ** 2

        # 偏差校正
        m_hat = m / (1 - beta1 ** iteration)
        v_hat = v / (1 - beta2 ** iteration)

        x = x - lr * m_hat / (np.sqrt(v_hat) + eps)
        f_vals.append(f(x))

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'f_vals': f_vals
    }


def adamw(f: Callable, grad_f: Callable, x0: np.ndarray,
          lr: float = 0.001, beta1: float = 0.9, beta2: float = 0.999,
          eps: float = 1e-8, weight_decay: float = 0.01,
          tol: float = 1e-8, max_iter: int = 10000) -> Tuple[np.ndarray, float, dict]:
    """
    AdamW (Adam with Weight Decay)

    与 Adam 相同，但使用解耦的权重衰减。

    Args:
        f: 目标函数
        grad_f: 梯度函数
        x0: 初始点
        lr: 学习率
        beta1, beta2: 衰减率
        eps: 数值稳定性参数
        weight_decay: 权重衰减系数
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    m = np.zeros_like(x)
    v = np.zeros_like(x)

    f_vals = [f(x)]

    for iteration in range(1, max_iter + 1):
        g = grad_f(x)

        if np.linalg.norm(g) < tol:
            return x, f(x), {
                'iterations': iteration,
                'converged': True,
                'f_vals': f_vals
            }

        m = beta1 * m + (1 - beta1) * g
        v = beta2 * v + (1 - beta2) * g ** 2

        m_hat = m / (1 - beta1 ** iteration)
        v_hat = v / (1 - beta2 ** iteration)

        # 解耦权重衰减
        x = x - lr * (m_hat / (np.sqrt(v_hat) + eps) + weight_decay * x)
        f_vals.append(f(x))

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'f_vals': f_vals
    }


def conjugate_gradient(f: Callable, grad_f: Callable, x0: np.ndarray,
                       method: str = 'FR', tol: float = 1e-8,
                       max_iter: int = 10000, restart: int = None) -> Tuple[np.ndarray, float, dict]:
    """
    非线性共轭梯度法

    d_{k+1} = -g_{k+1} + β_k d_k

    Args:
        f: 目标函数
        grad_f: 梯度函数
        x0: 初始点
        method: 公式选择
            - 'FR': Fletcher-Reeves
            - 'PR': Polak-Ribière
            - 'HS': Hestenes-Stiefel
            - 'DY': Dai-Yuan
            - 'HZ': Hager-Zhang
        tol: 收敛容差
        max_iter: 最大迭代次数
        restart: 重启周期（默认 n）

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    n = len(x)

    if restart is None:
        restart = n

    g = grad_f(x)
    d = -g.copy()

    f_vals = [f(x)]

    for iteration in range(max_iter):
        grad_norm = np.linalg.norm(g)

        if grad_norm < tol:
            return x, f(x), {
                'iterations': iteration,
                'converged': True,
                'f_vals': f_vals
            }

        # 线搜索
        alpha, _ = strong_wolfe_line_search(f, grad_f, x, d, c2=0.1)

        x_new = x + alpha * d
        g_new = grad_f(x_new)

        # 计算 β
        if method == 'FR':
            # Fletcher-Reeves
            beta = np.dot(g_new, g_new) / np.dot(g, g)
        elif method == 'PR':
            # Polak-Ribière
            y = g_new - g
            beta = np.dot(g_new, y) / np.dot(g, g)
            beta = max(beta, 0)  # PR+
        elif method == 'HS':
            # Hestenes-Stiefel
            y = g_new - g
            denom = np.dot(d, y)
            if abs(denom) > 1e-15:
                beta = np.dot(g_new, y) / denom
            else:
                beta = 0
        elif method == 'DY':
            # Dai-Yuan
            y = g_new - g
            denom = np.dot(d, y)
            if abs(denom) > 1e-15:
                beta = np.dot(g_new, g_new) / denom
            else:
                beta = 0
        elif method == 'HZ':
            # Hager-Zhang
            y = g_new - g
            dy = np.dot(d, y)
            if abs(dy) > 1e-15:
                y_norm_sq = np.dot(y, y)
                beta = np.dot(y - 2 * d * y_norm_sq / dy, g_new) / dy
                # 限制 β
                eta = -1 / (np.linalg.norm(d) * min(0.01, grad_norm))
                beta = max(beta, eta)
            else:
                beta = 0
        else:
            raise ValueError(f"未知方法: {method}")

        # 重启
        if (iteration + 1) % restart == 0:
            beta = 0

        d = -g_new + beta * d
        x = x_new
        g = g_new
        f_vals.append(f(x))

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'f_vals': f_vals
    }


# ==================== 第三部分：二阶方法 ====================

def newton(f: Callable, grad_f: Callable, hess_f: Callable,
           x0: np.ndarray, tol: float = 1e-8,
           max_iter: int = 100) -> Tuple[np.ndarray, float, dict]:
    """
    Newton 法

    x_{k+1} = x_k - H^{-1} g

    Args:
        f: 目标函数
        grad_f: 梯度函数
        hess_f: Hessian 函数
        x0: 初始点
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()

    f_vals = [f(x)]

    for iteration in range(max_iter):
        g = grad_f(x)

        if np.linalg.norm(g) < tol:
            return x, f(x), {
                'iterations': iteration,
                'converged': True,
                'f_vals': f_vals
            }

        H = hess_f(x)

        try:
            d = np.linalg.solve(H, -g)
        except np.linalg.LinAlgError:
            d = -g

        x = x + d
        f_vals.append(f(x))

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'f_vals': f_vals
    }


def modified_newton(f: Callable, grad_f: Callable, hess_f: Callable,
                    x0: np.ndarray, tol: float = 1e-8,
                    max_iter: int = 100, tau: float = 1e-6) -> Tuple[np.ndarray, float, dict]:
    """
    修正 Newton 法

    确保 Hessian 正定，使用线搜索。

    Args:
        f: 目标函数
        grad_f: 梯度函数
        hess_f: Hessian 函数
        x0: 初始点
        tol: 收敛容差
        max_iter: 最大迭代次数
        tau: 正则化参数

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    n = len(x)

    f_vals = [f(x)]

    for iteration in range(max_iter):
        g = grad_f(x)

        if np.linalg.norm(g) < tol:
            return x, f(x), {
                'iterations': iteration,
                'converged': True,
                'f_vals': f_vals
            }

        H = hess_f(x)

        # 修正 Hessian 确保正定
        eigvals = np.linalg.eigvalsh(H)
        min_eig = np.min(eigvals)

        if min_eig < tau:
            H = H + (tau - min_eig + 0.1) * np.eye(n)

        try:
            d = np.linalg.solve(H, -g)
        except np.linalg.LinAlgError:
            d = -g

        # 线搜索
        alpha, _ = armijo_backtrack(f, x, d, g)

        x = x + alpha * d
        f_vals.append(f(x))

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'f_vals': f_vals
    }


def gauss_newton(residual: Callable, jacobian: Callable,
                 x0: np.ndarray, tol: float = 1e-8,
                 max_iter: int = 100) -> Tuple[np.ndarray, float, dict]:
    """
    Gauss-Newton 法

    用于非线性最小二乘 min ||r(x)||^2

    Args:
        residual: 残差函数 r(x)
        jacobian: Jacobian 函数 J(x)
        x0: 初始点
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()

    r = residual(x)
    f_vals = [0.5 * np.dot(r, r)]

    for iteration in range(max_iter):
        r = residual(x)
        J = jacobian(x)

        # 梯度 = J^T r
        g = J.T @ r

        if np.linalg.norm(g) < tol:
            return x, 0.5 * np.dot(r, r), {
                'iterations': iteration,
                'converged': True,
                'f_vals': f_vals
            }

        # 正规方程 (J^T J) d = -J^T r
        JTJ = J.T @ J

        try:
            d = np.linalg.solve(JTJ, -g)
        except np.linalg.LinAlgError:
            d = -g

        x = x + d
        r_new = residual(x)
        f_vals.append(0.5 * np.dot(r_new, r_new))

    r = residual(x)
    return x, 0.5 * np.dot(r, r), {
        'iterations': max_iter,
        'converged': False,
        'f_vals': f_vals
    }


def levenberg_marquardt(residual: Callable, jacobian: Callable,
                        x0: np.ndarray, tol: float = 1e-8,
                        max_iter: int = 100, mu0: float = 1.0,
                        nu: float = 2.0) -> Tuple[np.ndarray, float, dict]:
    """
    Levenberg-Marquardt 法

    在 Gauss-Newton 和梯度下降之间插值。

    Args:
        residual: 残差函数
        jacobian: Jacobian 函数
        x0: 初始点
        tol: 收敛容差
        max_iter: 最大迭代次数
        mu0: 初始阻尼参数
        nu: 阻尼更新因子

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    n = len(x)

    r = residual(x)
    J = jacobian(x)
    f_val = 0.5 * np.dot(r, r)
    f_vals = [f_val]

    mu = mu0

    for iteration in range(max_iter):
        g = J.T @ r

        if np.linalg.norm(g) < tol:
            return x, f_val, {
                'iterations': iteration,
                'converged': True,
                'f_vals': f_vals,
                'final_mu': mu
            }

        # 阻尼正规方程
        JTJ = J.T @ J
        A = JTJ + mu * np.eye(n)

        try:
            d = np.linalg.solve(A, -g)
        except np.linalg.LinAlgError:
            d = -g

        # 试探步
        x_new = x + d
        r_new = residual(x_new)
        f_new = 0.5 * np.dot(r_new, r_new)

        # 计算实际减少与预测减少的比
        pred_reduction = -np.dot(g, d) - 0.5 * np.dot(d, JTJ @ d)
        actual_reduction = f_val - f_new

        if pred_reduction > 0:
            rho = actual_reduction / pred_reduction
        else:
            rho = 0

        if rho > 0.25:
            # 接受步
            x = x_new
            r = r_new
            J = jacobian(x)
            f_val = f_new
            f_vals.append(f_val)

            if rho > 0.75:
                mu = max(mu / 3, 1e-10)
        else:
            # 拒绝步，增加阻尼
            mu = mu * nu
            nu = nu * 2

    return x, f_val, {
        'iterations': max_iter,
        'converged': False,
        'f_vals': f_vals,
        'final_mu': mu
    }


# ==================== 第四部分：拟 Newton 方法 ====================

def bfgs(f: Callable, grad_f: Callable, x0: np.ndarray,
         tol: float = 1e-8, max_iter: int = 1000) -> Tuple[np.ndarray, float, dict]:
    """
    BFGS 拟 Newton 法

    使用 BFGS 公式更新 Hessian 逆的近似。

    Args:
        f: 目标函数
        grad_f: 梯度函数
        x0: 初始点
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    n = len(x)

    H = np.eye(n)  # Hessian 逆的近似
    g = grad_f(x)

    f_vals = [f(x)]

    for iteration in range(max_iter):
        if np.linalg.norm(g) < tol:
            return x, f(x), {
                'iterations': iteration,
                'converged': True,
                'f_vals': f_vals
            }

        # 搜索方向
        d = -H @ g

        # 线搜索
        alpha, _ = strong_wolfe_line_search(f, grad_f, x, d)

        # 更新
        s = alpha * d
        x_new = x + s
        g_new = grad_f(x_new)
        y = g_new - g

        # BFGS 更新
        sy = np.dot(s, y)

        if sy > 1e-10:
            rho = 1.0 / sy
            I = np.eye(n)
            V = I - rho * np.outer(s, y)
            H = V @ H @ V.T + rho * np.outer(s, s)

        x = x_new
        g = g_new
        f_vals.append(f(x))

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'f_vals': f_vals
    }


def lbfgs(f: Callable, grad_f: Callable, x0: np.ndarray,
          m: int = 10, tol: float = 1e-8,
          max_iter: int = 1000) -> Tuple[np.ndarray, float, dict]:
    """
    L-BFGS (Limited-memory BFGS)

    使用有限的历史信息近似 BFGS。

    Args:
        f: 目标函数
        grad_f: 梯度函数
        x0: 初始点
        m: 存储的历史步数
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    n = len(x)

    g = grad_f(x)

    # 存储历史
    s_history = []
    y_history = []
    rho_history = []

    f_vals = [f(x)]

    for iteration in range(max_iter):
        if np.linalg.norm(g) < tol:
            return x, f(x), {
                'iterations': iteration,
                'converged': True,
                'f_vals': f_vals
            }

        # L-BFGS 两循环递归
        q = g.copy()
        alpha_list = []

        # 第一循环
        for i in range(len(s_history) - 1, -1, -1):
            alpha_i = rho_history[i] * np.dot(s_history[i], q)
            alpha_list.append(alpha_i)
            q = q - alpha_i * y_history[i]

        alpha_list.reverse()

        # 初始 Hessian 近似
        if len(s_history) > 0:
            sy = np.dot(s_history[-1], y_history[-1])
            yy = np.dot(y_history[-1], y_history[-1])
            gamma = sy / yy if yy > 1e-15 else 1.0
        else:
            gamma = 1.0

        r = gamma * q

        # 第二循环
        for i in range(len(s_history)):
            beta = rho_history[i] * np.dot(y_history[i], r)
            r = r + (alpha_list[i] - beta) * s_history[i]

        d = -r

        # 线搜索
        alpha, _ = strong_wolfe_line_search(f, grad_f, x, d)

        # 更新
        s = alpha * d
        x_new = x + s
        g_new = grad_f(x_new)
        y = g_new - g

        # 存储历史
        sy = np.dot(s, y)
        if sy > 1e-10:
            if len(s_history) >= m:
                s_history.pop(0)
                y_history.pop(0)
                rho_history.pop(0)

            s_history.append(s)
            y_history.append(y)
            rho_history.append(1.0 / sy)

        x = x_new
        g = g_new
        f_vals.append(f(x))

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'f_vals': f_vals
    }


def dfp(f: Callable, grad_f: Callable, x0: np.ndarray,
        tol: float = 1e-8, max_iter: int = 1000) -> Tuple[np.ndarray, float, dict]:
    """
    DFP (Davidon-Fletcher-Powell) 拟 Newton 法

    Args:
        f: 目标函数
        grad_f: 梯度函数
        x0: 初始点
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    n = len(x)

    H = np.eye(n)
    g = grad_f(x)

    f_vals = [f(x)]

    for iteration in range(max_iter):
        if np.linalg.norm(g) < tol:
            return x, f(x), {
                'iterations': iteration,
                'converged': True,
                'f_vals': f_vals
            }

        d = -H @ g

        alpha, _ = strong_wolfe_line_search(f, grad_f, x, d)

        s = alpha * d
        x_new = x + s
        g_new = grad_f(x_new)
        y = g_new - g

        # DFP 更新
        sy = np.dot(s, y)
        Hy = H @ y

        if sy > 1e-10:
            H = H + np.outer(s, s) / sy - np.outer(Hy, Hy) / np.dot(y, Hy)

        x = x_new
        g = g_new
        f_vals.append(f(x))

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'f_vals': f_vals
    }


def sr1(f: Callable, grad_f: Callable, x0: np.ndarray,
        tol: float = 1e-8, max_iter: int = 1000,
        skip_tol: float = 1e-8) -> Tuple[np.ndarray, float, dict]:
    """
    SR1 (Symmetric Rank-1) 拟 Newton 法

    Args:
        f: 目标函数
        grad_f: 梯度函数
        x0: 初始点
        tol: 收敛容差
        max_iter: 最大迭代次数
        skip_tol: 跳过更新的容差

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    n = len(x)

    B = np.eye(n)  # Hessian 近似
    g = grad_f(x)

    f_vals = [f(x)]

    for iteration in range(max_iter):
        if np.linalg.norm(g) < tol:
            return x, f(x), {
                'iterations': iteration,
                'converged': True,
                'f_vals': f_vals
            }

        # 搜索方向
        try:
            d = -np.linalg.solve(B, g)
        except np.linalg.LinAlgError:
            d = -g

        # 确保下降方向
        if np.dot(g, d) > 0:
            d = -g

        alpha, _ = armijo_backtrack(f, x, d, g)

        s = alpha * d
        x_new = x + s
        g_new = grad_f(x_new)
        y = g_new - g

        # SR1 更新
        Bs = B @ s
        r = y - Bs
        rs = np.dot(r, s)

        if abs(rs) > skip_tol * np.linalg.norm(s) * np.linalg.norm(r):
            B = B + np.outer(r, r) / rs

        x = x_new
        g = g_new
        f_vals.append(f(x))

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'f_vals': f_vals
    }


# ==================== 第五部分：信赖域方法 ====================

def trust_region_cauchy(f: Callable, grad_f: Callable, hess_f: Callable,
                        x0: np.ndarray, tol: float = 1e-8,
                        max_iter: int = 100, delta0: float = 1.0,
                        delta_max: float = 10.0) -> Tuple[np.ndarray, float, dict]:
    """
    信赖域方法 - Cauchy 点

    使用 Cauchy 点作为试探步。

    Args:
        f: 目标函数
        grad_f: 梯度函数
        hess_f: Hessian 函数
        x0: 初始点
        tol: 收敛容差
        max_iter: 最大迭代次数
        delta0: 初始信赖域半径
        delta_max: 最大信赖域半径

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    delta = delta0

    f_val = f(x)
    f_vals = [f_val]

    for iteration in range(max_iter):
        g = grad_f(x)
        B = hess_f(x)

        if np.linalg.norm(g) < tol:
            return x, f_val, {
                'iterations': iteration,
                'converged': True,
                'f_vals': f_vals,
                'final_delta': delta
            }

        # Cauchy 点
        gBg = np.dot(g, B @ g)
        g_norm = np.linalg.norm(g)

        if gBg > 0:
            tau = min(g_norm ** 3 / (delta * gBg), 1.0)
        else:
            tau = 1.0

        p = -tau * delta * g / g_norm

        # 计算 rho
        pred = -np.dot(g, p) - 0.5 * np.dot(p, B @ p)
        f_new = f(x + p)
        actual = f_val - f_new

        if pred > 0:
            rho = actual / pred
        else:
            rho = 0

        # 更新信赖域半径
        if rho < 0.25:
            delta = 0.25 * delta
        elif rho > 0.75 and np.linalg.norm(p) >= 0.99 * delta:
            delta = min(2 * delta, delta_max)

        # 接受或拒绝步
        if rho > 0:
            x = x + p
            f_val = f_new
            f_vals.append(f_val)

    return x, f_val, {
        'iterations': max_iter,
        'converged': False,
        'f_vals': f_vals,
        'final_delta': delta
    }


def trust_region_dogleg(f: Callable, grad_f: Callable, hess_f: Callable,
                        x0: np.ndarray, tol: float = 1e-8,
                        max_iter: int = 100, delta0: float = 1.0,
                        delta_max: float = 10.0) -> Tuple[np.ndarray, float, dict]:
    """
    信赖域方法 - Dogleg

    使用 Dogleg 路径作为试探步。

    Args:
        f: 目标函数
        grad_f: 梯度函数
        hess_f: Hessian 函数
        x0: 初始点
        tol: 收敛容差
        max_iter: 最大迭代次数
        delta0: 初始信赖域半径
        delta_max: 最大信赖域半径

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    n = len(x)
    delta = delta0

    f_val = f(x)
    f_vals = [f_val]

    for iteration in range(max_iter):
        g = grad_f(x)
        B = hess_f(x)

        g_norm = np.linalg.norm(g)
        if g_norm < tol:
            return x, f_val, {
                'iterations': iteration,
                'converged': True,
                'f_vals': f_vals,
                'final_delta': delta
            }

        # 完全 Newton 步
        try:
            p_B = np.linalg.solve(B, -g)
        except np.linalg.LinAlgError:
            p_B = -g

        # Cauchy 点
        gBg = np.dot(g, B @ g)
        if gBg > 0:
            tau_u = g_norm ** 2 / gBg
        else:
            tau_u = 1.0

        p_U = -tau_u * g

        # Dogleg 路径
        p_B_norm = np.linalg.norm(p_B)
        p_U_norm = np.linalg.norm(p_U)

        if p_B_norm <= delta:
            p = p_B
        elif p_U_norm >= delta:
            p = delta * p_U / p_U_norm
        else:
            # 在 p_U 和 p_B 之间插值
            d = p_B - p_U
            a = np.dot(d, d)
            b = 2 * np.dot(p_U, d)
            c = np.dot(p_U, p_U) - delta ** 2

            disc = b ** 2 - 4 * a * c
            tau = (-b + np.sqrt(max(disc, 0))) / (2 * a)
            tau = max(0, min(1, tau))

            p = p_U + tau * d

        # 计算 rho
        pred = -np.dot(g, p) - 0.5 * np.dot(p, B @ p)
        f_new = f(x + p)
        actual = f_val - f_new

        if pred > 0:
            rho = actual / pred
        else:
            rho = 0

        # 更新信赖域半径
        if rho < 0.25:
            delta = 0.25 * delta
        elif rho > 0.75 and abs(np.linalg.norm(p) - delta) < 0.01 * delta:
            delta = min(2 * delta, delta_max)

        # 接受或拒绝步
        if rho > 0:
            x = x + p
            f_val = f_new
            f_vals.append(f_val)

    return x, f_val, {
        'iterations': max_iter,
        'converged': False,
        'f_vals': f_vals,
        'final_delta': delta
    }


def trust_region_steihaug_cg(f: Callable, grad_f: Callable, hess_f: Callable,
                              x0: np.ndarray, tol: float = 1e-8,
                              max_iter: int = 100, delta0: float = 1.0,
                              delta_max: float = 10.0) -> Tuple[np.ndarray, float, dict]:
    """
    信赖域方法 - Steihaug-CG

    使用截断共轭梯度求解子问题。

    Args:
        f: 目标函数
        grad_f: 梯度函数
        hess_f: Hessian 函数
        x0: 初始点
        tol: 收敛容差
        max_iter: 最大迭代次数
        delta0: 初始信赖域半径
        delta_max: 最大信赖域半径

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    n = len(x)
    delta = delta0

    f_val = f(x)
    f_vals = [f_val]

    for iteration in range(max_iter):
        g = grad_f(x)
        B = hess_f(x)

        g_norm = np.linalg.norm(g)
        if g_norm < tol:
            return x, f_val, {
                'iterations': iteration,
                'converged': True,
                'f_vals': f_vals,
                'final_delta': delta
            }

        # Steihaug-CG 子问题求解
        p = _steihaug_cg(g, B, delta, tol * 0.1, n)

        # 计算 rho
        pred = -np.dot(g, p) - 0.5 * np.dot(p, B @ p)
        f_new = f(x + p)
        actual = f_val - f_new

        if pred > 0:
            rho = actual / pred
        else:
            rho = 0

        # 更新信赖域半径
        if rho < 0.25:
            delta = 0.25 * delta
        elif rho > 0.75 and abs(np.linalg.norm(p) - delta) < 0.01 * delta:
            delta = min(2 * delta, delta_max)

        # 接受或拒绝步
        if rho > 0:
            x = x + p
            f_val = f_new
            f_vals.append(f_val)

    return x, f_val, {
        'iterations': max_iter,
        'converged': False,
        'f_vals': f_vals,
        'final_delta': delta
    }


def _steihaug_cg(g: np.ndarray, B: np.ndarray, delta: float,
                 tol: float, max_iter: int) -> np.ndarray:
    """Steihaug-CG 子问题求解"""
    n = len(g)
    z = np.zeros(n)
    r = g.copy()
    d = -r.copy()

    r_norm_sq = np.dot(r, r)

    if np.sqrt(r_norm_sq) < tol:
        return z

    for _ in range(max_iter):
        Bd = B @ d
        dBd = np.dot(d, Bd)

        # 负曲率或边界
        if dBd <= 0:
            a = np.dot(d, d)
            b = 2 * np.dot(z, d)
            c = np.dot(z, z) - delta ** 2
            tau = (-b + np.sqrt(b ** 2 - 4 * a * c)) / (2 * a)
            return z + tau * d

        alpha = r_norm_sq / dBd
        z_new = z + alpha * d

        # 越界
        if np.linalg.norm(z_new) >= delta:
            a = np.dot(d, d)
            b = 2 * np.dot(z, d)
            c = np.dot(z, z) - delta ** 2
            tau = (-b + np.sqrt(b ** 2 - 4 * a * c)) / (2 * a)
            return z + tau * d

        r = r + alpha * Bd
        r_norm_sq_new = np.dot(r, r)

        if np.sqrt(r_norm_sq_new) < tol:
            return z_new

        beta = r_norm_sq_new / r_norm_sq
        d = -r + beta * d
        z = z_new
        r_norm_sq = r_norm_sq_new

    return z


# ==================== 第六部分：数值工具 ====================

def numerical_gradient(f: Callable, x: np.ndarray,
                       eps: float = 1e-7, method: str = 'central') -> np.ndarray:
    """
    数值梯度

    Args:
        f: 函数
        x: 点
        eps: 差分步长
        method: 'forward', 'backward', 'central'

    Returns:
        梯度向量
    """
    x = np.asarray(x, dtype=np.float64)
    n = len(x)
    grad = np.zeros(n)

    if method == 'central':
        for i in range(n):
            x_plus = x.copy()
            x_minus = x.copy()
            x_plus[i] += eps
            x_minus[i] -= eps
            grad[i] = (f(x_plus) - f(x_minus)) / (2 * eps)
    elif method == 'forward':
        f0 = f(x)
        for i in range(n):
            x_plus = x.copy()
            x_plus[i] += eps
            grad[i] = (f(x_plus) - f0) / eps
    elif method == 'backward':
        f0 = f(x)
        for i in range(n):
            x_minus = x.copy()
            x_minus[i] -= eps
            grad[i] = (f0 - f(x_minus)) / eps

    return grad


def numerical_hessian(f: Callable, x: np.ndarray,
                      eps: float = 1e-5) -> np.ndarray:
    """
    数值 Hessian

    使用中心差分计算 Hessian 矩阵。

    Args:
        f: 函数
        x: 点
        eps: 差分步长

    Returns:
        Hessian 矩阵
    """
    x = np.asarray(x, dtype=np.float64)
    n = len(x)
    H = np.zeros((n, n))

    f0 = f(x)

    for i in range(n):
        for j in range(i, n):
            x_pp = x.copy()
            x_pm = x.copy()
            x_mp = x.copy()
            x_mm = x.copy()

            x_pp[i] += eps
            x_pp[j] += eps
            x_pm[i] += eps
            x_pm[j] -= eps
            x_mp[i] -= eps
            x_mp[j] += eps
            x_mm[i] -= eps
            x_mm[j] -= eps

            H[i, j] = (f(x_pp) - f(x_pm) - f(x_mp) + f(x_mm)) / (4 * eps ** 2)
            H[j, i] = H[i, j]

    return H


def numerical_jacobian(F: Callable, x: np.ndarray,
                       eps: float = 1e-7) -> np.ndarray:
    """
    数值 Jacobian

    Args:
        F: 向量函数 F: R^n -> R^m
        x: 点
        eps: 差分步长

    Returns:
        Jacobian 矩阵 (m x n)
    """
    x = np.asarray(x, dtype=np.float64)
    n = len(x)
    F0 = np.asarray(F(x))
    m = len(F0)

    J = np.zeros((m, n))

    for j in range(n):
        x_plus = x.copy()
        x_minus = x.copy()
        x_plus[j] += eps
        x_minus[j] -= eps
        J[:, j] = (np.asarray(F(x_plus)) - np.asarray(F(x_minus))) / (2 * eps)

    return J


def check_gradient(f: Callable, grad_f: Callable, x: np.ndarray,
                   eps: float = 1e-7, tol: float = 1e-5) -> Tuple[bool, float]:
    """
    梯度检验

    比较解析梯度和数值梯度。

    Args:
        f: 函数
        grad_f: 梯度函数
        x: 检验点
        eps: 差分步长
        tol: 容差

    Returns:
        (passed, relative_error): 是否通过、相对误差
    """
    x = np.asarray(x, dtype=np.float64)

    grad_analytical = grad_f(x)
    grad_numerical = numerical_gradient(f, x, eps)

    diff = np.linalg.norm(grad_analytical - grad_numerical)
    norm_sum = np.linalg.norm(grad_analytical) + np.linalg.norm(grad_numerical)

    if norm_sum < 1e-15:
        rel_error = diff
    else:
        rel_error = diff / norm_sum

    return rel_error < tol, rel_error


# ==================== 第七部分：高级接口 ====================

def minimize(f: Callable, x0: np.ndarray, method: str = 'bfgs',
             grad: Callable = None, hess: Callable = None,
             tol: float = 1e-8, max_iter: int = 1000,
             **options) -> Tuple[np.ndarray, float, dict]:
    """
    通用无约束优化接口（类似 MATLAB fminunc）

    Args:
        f: 目标函数
        x0: 初始点
        method: 优化方法
            - 'gd': 梯度下降
            - 'momentum': 动量梯度下降
            - 'nesterov': Nesterov 加速
            - 'adam': Adam
            - 'cg': 共轭梯度
            - 'newton': Newton 法
            - 'bfgs': BFGS
            - 'lbfgs': L-BFGS
            - 'trust-dogleg': 信赖域 Dogleg
            - 'trust-cg': 信赖域 Steihaug-CG
        grad: 梯度函数（可选，否则使用数值梯度）
        hess: Hessian 函数（二阶方法需要）
        tol: 收敛容差
        max_iter: 最大迭代次数
        **options: 方法特定选项

    Returns:
        (x_opt, f_opt, info): 最优点、最优值、信息字典

    Examples:
        >>> f = lambda x: (x[0] - 1)**2 + (x[1] - 2)**2
        >>> x_opt, f_opt, info = minimize(f, np.array([0.0, 0.0]))
    """
    x0 = np.asarray(x0, dtype=np.float64)

    # 如果没有提供梯度，使用数值梯度
    if grad is None:
        grad = lambda x: numerical_gradient(f, x)

    # 如果需要 Hessian 但没有提供，使用数值 Hessian
    if hess is None:
        hess = lambda x: numerical_hessian(f, x)

    method = method.lower()

    if method == 'gd':
        lr = options.get('lr', 0.01)
        line_search = options.get('line_search', 'armijo')
        return gradient_descent(f, grad, x0, lr, tol, max_iter, line_search)

    elif method == 'momentum':
        lr = options.get('lr', 0.01)
        mom = options.get('momentum', 0.9)
        return momentum_gd(f, grad, x0, lr, mom, tol, max_iter)

    elif method == 'nesterov':
        lr = options.get('lr', 0.01)
        mom = options.get('momentum', 0.9)
        return nesterov_gd(f, grad, x0, lr, mom, tol, max_iter)

    elif method == 'adam':
        lr = options.get('lr', 0.001)
        beta1 = options.get('beta1', 0.9)
        beta2 = options.get('beta2', 0.999)
        return adam(f, grad, x0, lr, beta1, beta2, tol=tol, max_iter=max_iter)

    elif method == 'cg':
        cg_method = options.get('cg_method', 'FR')
        return conjugate_gradient(f, grad, x0, cg_method, tol, max_iter)

    elif method == 'newton':
        return modified_newton(f, grad, hess, x0, tol, max_iter)

    elif method == 'bfgs':
        return bfgs(f, grad, x0, tol, max_iter)

    elif method == 'lbfgs':
        m = options.get('m', 10)
        return lbfgs(f, grad, x0, m, tol, max_iter)

    elif method == 'trust-dogleg':
        delta0 = options.get('delta0', 1.0)
        delta_max = options.get('delta_max', 10.0)
        return trust_region_dogleg(f, grad, hess, x0, tol, max_iter, delta0, delta_max)

    elif method == 'trust-cg':
        delta0 = options.get('delta0', 1.0)
        delta_max = options.get('delta_max', 10.0)
        return trust_region_steihaug_cg(f, grad, hess, x0, tol, max_iter, delta0, delta_max)

    else:
        raise ValueError(f"未知方法: {method}")


# ==================== 导出 ====================

__all__ = [
    # 线搜索
    'armijo_backtrack', 'wolfe_line_search', 'strong_wolfe_line_search',
    'exact_line_search', 'quadratic_interpolation',

    # 一阶方法
    'gradient_descent', 'momentum_gd', 'nesterov_gd',
    'adagrad', 'rmsprop', 'adam', 'adamw', 'conjugate_gradient',

    # 二阶方法
    'newton', 'modified_newton', 'gauss_newton', 'levenberg_marquardt',

    # 拟 Newton 方法
    'bfgs', 'lbfgs', 'dfp', 'sr1',

    # 信赖域方法
    'trust_region_cauchy', 'trust_region_dogleg', 'trust_region_steihaug_cg',

    # 数值工具
    'numerical_gradient', 'numerical_hessian', 'numerical_jacobian', 'check_gradient',

    # 高级接口
    'minimize',
]
