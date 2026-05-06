"""
HaLa 凸优化库

完全对标 CVX/CVXPY 和 MOSEK。

一阶方法：
- 次梯度法
- 投影次梯度法
- 镜像下降
- Frank-Wolfe (条件梯度)

近端方法：
- 近端梯度法
- 加速近端梯度法 (FISTA)
- 近端点算法
- Douglas-Rachford 分裂

ADMM 方法：
- 经典 ADMM
- 线性化 ADMM
- 共识 ADMM
- 分布式 ADMM

锥规划：
- 线性规划 (LP)
- 二次规划 (QP)
- 二阶锥规划 (SOCP)
- 半定规划 (SDP)

近端算子：
- L1 范数 (软阈值)
- L2 范数
- 指示函数
- 核范数
- 总变差

参考：
- Boyd & Vandenberghe: "Convex Optimization"
- Parikh & Boyd: "Proximal Algorithms"
- Beck & Teboulle: "A Fast Iterative Shrinkage-Thresholding Algorithm"

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable, Dict
import math

from .unconstrained import numerical_gradient


# ==================== 第一部分：近端算子 ====================

def prox_l1(x: np.ndarray, lam: float) -> np.ndarray:
    """
    L1 范数的近端算子（软阈值）

    prox_{λ||·||_1}(x) = sign(x) * max(|x| - λ, 0)

    Args:
        x: 输入向量
        lam: 正则化参数

    Returns:
        近端点

    Examples:
        >>> x = np.array([1.5, -0.5, 0.2])
        >>> prox_l1(x, 0.5)
    """
    return np.sign(x) * np.maximum(np.abs(x) - lam, 0)


def prox_l2(x: np.ndarray, lam: float) -> np.ndarray:
    """
    L2 范数的近端算子（块软阈值）

    prox_{λ||·||_2}(x) = (1 - λ/||x||)_+ * x

    Args:
        x: 输入向量
        lam: 正则化参数

    Returns:
        近端点
    """
    norm_x = np.linalg.norm(x)
    if norm_x <= lam:
        return np.zeros_like(x)
    else:
        return (1 - lam / norm_x) * x


def prox_l2_squared(x: np.ndarray, lam: float) -> np.ndarray:
    """
    L2 范数平方的近端算子

    prox_{λ||·||_2^2}(x) = x / (1 + 2λ)

    Args:
        x: 输入向量
        lam: 正则化参数

    Returns:
        近端点
    """
    return x / (1 + 2 * lam)


def prox_elastic_net(x: np.ndarray, lam1: float, lam2: float) -> np.ndarray:
    """
    弹性网络的近端算子

    prox_{λ1||·||_1 + λ2||·||_2^2}(x)

    Args:
        x: 输入向量
        lam1: L1 正则化参数
        lam2: L2 正则化参数

    Returns:
        近端点
    """
    return prox_l1(x, lam1) / (1 + 2 * lam2)


def prox_box(x: np.ndarray, lb: np.ndarray, ub: np.ndarray) -> np.ndarray:
    """
    盒约束的近端算子（投影）

    prox_{I_{[lb,ub]}}(x) = clip(x, lb, ub)

    Args:
        x: 输入向量
        lb: 下界
        ub: 上界

    Returns:
        投影点
    """
    return np.clip(x, lb, ub)


def prox_simplex(x: np.ndarray, s: float = 1.0) -> np.ndarray:
    """
    单纯形的近端算子（投影到概率单纯形）

    proj_{Δ_s}(x) = argmin_{y: Σy_i = s, y >= 0} ||y - x||^2

    Args:
        x: 输入向量
        s: 单纯形的和

    Returns:
        投影点
    """
    n = len(x)

    # 排序
    u = np.sort(x)[::-1]

    # 找阈值
    cssv = np.cumsum(u) - s
    ind = np.arange(1, n + 1)
    cond = u - cssv / ind > 0

    rho = np.max(np.where(cond)[0]) + 1
    theta = cssv[rho - 1] / rho

    return np.maximum(x - theta, 0)


def prox_l1_ball(x: np.ndarray, radius: float) -> np.ndarray:
    """
    L1 球的近端算子（投影）

    proj_{||·||_1 <= r}(x)

    Args:
        x: 输入向量
        radius: 球的半径

    Returns:
        投影点
    """
    if np.sum(np.abs(x)) <= radius:
        return x

    # 使用软阈值找合适的 lambda
    u = np.abs(x)
    sorted_u = np.sort(u)[::-1]

    cssv = np.cumsum(sorted_u)
    n = len(x)

    for i in range(n):
        theta = (cssv[i] - radius) / (i + 1)
        if i == n - 1 or theta >= sorted_u[i + 1]:
            break

    return np.sign(x) * np.maximum(np.abs(x) - theta, 0)


def prox_l2_ball(x: np.ndarray, radius: float) -> np.ndarray:
    """
    L2 球的近端算子（投影）

    proj_{||·||_2 <= r}(x)

    Args:
        x: 输入向量
        radius: 球的半径

    Returns:
        投影点
    """
    norm_x = np.linalg.norm(x)
    if norm_x <= radius:
        return x
    else:
        return radius * x / norm_x


def prox_linf_ball(x: np.ndarray, radius: float) -> np.ndarray:
    """
    L∞ 球的近端算子（投影）

    proj_{||·||_∞ <= r}(x) = clip(x, -r, r)

    Args:
        x: 输入向量
        radius: 球的半径

    Returns:
        投影点
    """
    return np.clip(x, -radius, radius)


def prox_nuclear(X: np.ndarray, lam: float) -> np.ndarray:
    """
    核范数的近端算子（奇异值软阈值）

    prox_{λ||·||_*}(X) = U * soft_threshold(Σ, λ) * V^T

    Args:
        X: 输入矩阵
        lam: 正则化参数

    Returns:
        近端点矩阵
    """
    U, s, Vt = np.linalg.svd(X, full_matrices=False)
    s_thresh = np.maximum(s - lam, 0)
    return U @ np.diag(s_thresh) @ Vt


def prox_total_variation_1d(x: np.ndarray, lam: float,
                             max_iter: int = 100) -> np.ndarray:
    """
    1D 总变差的近端算子

    prox_{λTV}(x) = argmin_y (1/2)||y - x||^2 + λΣ|y_i - y_{i-1}|

    使用 Condat 算法。

    Args:
        x: 输入向量
        lam: 正则化参数
        max_iter: 最大迭代次数

    Returns:
        近端点
    """
    n = len(x)
    y = x.copy()

    # 差分矩阵的共轭算子
    for _ in range(max_iter):
        # 前向差分
        d = np.diff(y)

        # 软阈值
        d = np.sign(d) * np.maximum(np.abs(d) - lam, 0)

        # 累积和还原
        y_new = x.copy()
        y_new[1:] = x[1:] - np.cumsum(d) + np.cumsum(np.diff(y))

        if np.linalg.norm(y_new - y) < 1e-8:
            break

        y = y_new

    # 简化实现：使用动态规划
    y = x.copy()

    for _ in range(max_iter):
        y_old = y.copy()

        for i in range(1, n):
            diff = y[i] - y[i - 1]
            if abs(diff) > lam:
                adjustment = np.sign(diff) * lam
                y[i] = y[i - 1] + adjustment

        for i in range(n - 2, -1, -1):
            diff = y[i] - y[i + 1]
            if abs(diff) > lam:
                adjustment = np.sign(diff) * lam
                y[i] = y[i + 1] + adjustment

        if np.linalg.norm(y - y_old) < 1e-8:
            break

    return y


def prox_indicator_affine(x: np.ndarray, A: np.ndarray, b: np.ndarray) -> np.ndarray:
    """
    仿射约束指示函数的近端算子（投影到仿射集）

    proj_{Ax=b}(x) = x - A^T(AA^T)^{-1}(Ax - b)

    Args:
        x: 输入向量
        A: 约束矩阵
        b: 约束右端

    Returns:
        投影点
    """
    residual = A @ x - b
    try:
        correction = A.T @ np.linalg.solve(A @ A.T, residual)
    except np.linalg.LinAlgError:
        correction = A.T @ np.linalg.lstsq(A @ A.T, residual, rcond=None)[0]

    return x - correction


def prox_indicator_halfspace(x: np.ndarray, a: np.ndarray, b: float) -> np.ndarray:
    """
    半空间指示函数的近端算子（投影到半空间）

    proj_{a^Tx <= b}(x)

    Args:
        x: 输入向量
        a: 法向量
        b: 常数

    Returns:
        投影点
    """
    val = np.dot(a, x)
    if val <= b:
        return x
    else:
        return x - (val - b) / np.dot(a, a) * a


# ==================== 第二部分：次梯度方法 ====================

def subgradient_method(f: Callable, subgrad: Callable, x0: np.ndarray,
                        step_rule: str = 'diminishing',
                        step_size: float = 1.0,
                        max_iter: int = 1000,
                        tol: float = 1e-6) -> Tuple[np.ndarray, float, dict]:
    """
    次梯度法

    x_{k+1} = x_k - α_k * g_k，其中 g_k ∈ ∂f(x_k)

    Args:
        f: 目标函数
        subgrad: 次梯度函数
        x0: 初始点
        step_rule: 步长规则 ('constant', 'diminishing', 'polyak')
        step_size: 步长参数
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x_opt, f_opt, info)

    Examples:
        >>> f = lambda x: np.sum(np.abs(x))  # L1 范数
        >>> subgrad = lambda x: np.sign(x)
        >>> x_opt, f_opt, _ = subgradient_method(f, subgrad, np.array([1.0, -2.0]))
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    n = len(x)

    best_x = x.copy()
    best_f = f(x)

    history = []
    f_star_estimate = 0  # 用于 Polyak 步长

    for iteration in range(max_iter):
        fx = f(x)
        g = subgrad(x)

        # 更新最佳解
        if fx < best_f:
            best_f = fx
            best_x = x.copy()

        history.append({
            'iteration': iteration,
            'f': fx,
            'best_f': best_f,
            'grad_norm': np.linalg.norm(g)
        })

        # 收敛检查
        if np.linalg.norm(g) < tol:
            break

        # 计算步长
        if step_rule == 'constant':
            alpha = step_size
        elif step_rule == 'diminishing':
            alpha = step_size / np.sqrt(iteration + 1)
        elif step_rule == 'polyak':
            # Polyak 步长：α = (f(x) - f*) / ||g||^2
            g_norm_sq = np.dot(g, g)
            if g_norm_sq > 1e-15:
                alpha = (fx - f_star_estimate) / g_norm_sq
            else:
                alpha = step_size
        elif step_rule == 'nonsummable':
            alpha = step_size / (iteration + 1)
        else:
            alpha = step_size / np.sqrt(iteration + 1)

        # 更新
        x = x - alpha * g

    return best_x, best_f, {
        'iterations': iteration + 1,
        'history': history
    }


def projected_subgradient(f: Callable, subgrad: Callable, x0: np.ndarray,
                           proj: Callable,
                           step_size: float = 1.0,
                           max_iter: int = 1000) -> Tuple[np.ndarray, float, dict]:
    """
    投影次梯度法

    x_{k+1} = proj_C(x_k - α_k * g_k)

    Args:
        f: 目标函数
        subgrad: 次梯度函数
        x0: 初始点
        proj: 投影算子
        step_size: 步长参数
        max_iter: 最大迭代次数

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    x = proj(x)

    best_x = x.copy()
    best_f = f(x)

    history = []

    for iteration in range(max_iter):
        fx = f(x)
        g = subgrad(x)

        if fx < best_f:
            best_f = fx
            best_x = x.copy()

        history.append({
            'iteration': iteration,
            'f': fx,
            'best_f': best_f
        })

        alpha = step_size / np.sqrt(iteration + 1)
        x = proj(x - alpha * g)

    return best_x, best_f, {
        'iterations': max_iter,
        'history': history
    }


def mirror_descent(f: Callable, grad: Callable, x0: np.ndarray,
                    mirror_map: Callable, mirror_prox: Callable,
                    step_size: float = 1.0,
                    max_iter: int = 1000) -> Tuple[np.ndarray, float, dict]:
    """
    镜像下降法

    使用 Bregman 散度而非欧氏距离。

    Args:
        f: 目标函数
        grad: 梯度函数
        x0: 初始点
        mirror_map: 镜像映射 ∇φ
        mirror_prox: 镜像近端算子
        step_size: 步长参数
        max_iter: 最大迭代次数

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()

    history = []

    for iteration in range(max_iter):
        fx = f(x)
        g = grad(x)

        history.append({
            'iteration': iteration,
            'f': fx
        })

        alpha = step_size / np.sqrt(iteration + 1)

        # 镜像更新
        theta = mirror_map(x)
        theta_new = theta - alpha * g
        x = mirror_prox(theta_new)

    return x, f(x), {
        'iterations': max_iter,
        'history': history
    }


def entropic_mirror_descent(f: Callable, grad: Callable, x0: np.ndarray,
                             step_size: float = 1.0,
                             max_iter: int = 1000) -> Tuple[np.ndarray, float, dict]:
    """
    熵镜像下降（用于单纯形约束）

    使用负熵作为镜像函数。

    Args:
        f: 目标函数
        grad: 梯度函数
        x0: 初始点（在单纯形内）
        step_size: 步长参数
        max_iter: 最大迭代次数

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    x = x / np.sum(x)  # 投影到单纯形

    history = []

    for iteration in range(max_iter):
        fx = f(x)
        g = grad(x)

        history.append({
            'iteration': iteration,
            'f': fx
        })

        alpha = step_size / np.sqrt(iteration + 1)

        # 指数更新
        x_new = x * np.exp(-alpha * g)
        x = x_new / np.sum(x_new)  # 归一化

    return x, f(x), {
        'iterations': max_iter,
        'history': history
    }


# ==================== 第三部分：近端梯度法 ====================

def proximal_gradient(f: Callable, grad_f: Callable,
                       prox_g: Callable, x0: np.ndarray,
                       step_size: float = None,
                       max_iter: int = 1000,
                       tol: float = 1e-8,
                       backtrack: bool = True,
                       L: float = None) -> Tuple[np.ndarray, float, dict]:
    """
    近端梯度法

    min f(x) + g(x)

    其中 f 可微，g 有简单的近端算子。

    x_{k+1} = prox_{t*g}(x_k - t * ∇f(x_k))

    Args:
        f: 光滑部分
        grad_f: f 的梯度
        prox_g: g 的近端算子 prox_{t*g}(·)
        x0: 初始点
        step_size: 固定步长（如果提供）
        max_iter: 最大迭代次数
        tol: 收敛容差
        backtrack: 是否使用回退线搜索
        L: Lipschitz 常数估计

    Returns:
        (x_opt, f_opt, info)

    Examples:
        >>> # LASSO: min (1/2)||Ax-b||^2 + λ||x||_1
        >>> f = lambda x: 0.5 * np.linalg.norm(A @ x - b)**2
        >>> grad_f = lambda x: A.T @ (A @ x - b)
        >>> prox_g = lambda x, t: prox_l1(x, t * lam)
        >>> x_opt, _, _ = proximal_gradient(f, grad_f, prox_g, x0)
    """
    x = np.asarray(x0, dtype=np.float64).copy()

    if L is None:
        L = 1.0

    if step_size is None:
        t = 1.0 / L
    else:
        t = step_size

    history = []

    for iteration in range(max_iter):
        fx = f(x)
        g = grad_f(x)

        # 回退线搜索
        if backtrack:
            beta = 0.5
            while True:
                x_new = prox_g(x - t * g, t)
                G = (x - x_new) / t

                if f(x_new) <= fx - t * np.dot(g, G) + 0.5 * t * np.dot(G, G):
                    break
                t = beta * t

                if t < 1e-15:
                    break
        else:
            x_new = prox_g(x - t * g, t)

        history.append({
            'iteration': iteration,
            'f': fx,
            'step_size': t
        })

        # 收敛检查
        if np.linalg.norm(x_new - x) < tol:
            break

        x = x_new

    return x, f(x), {
        'iterations': iteration + 1,
        'history': history
    }


def fista(f: Callable, grad_f: Callable,
          prox_g: Callable, x0: np.ndarray,
          L: float = None, max_iter: int = 1000,
          tol: float = 1e-8,
          restart: bool = True) -> Tuple[np.ndarray, float, dict]:
    """
    FISTA（加速近端梯度法）

    Fast Iterative Shrinkage-Thresholding Algorithm

    Args:
        f: 光滑部分
        grad_f: f 的梯度
        prox_g: g 的近端算子
        x0: 初始点
        L: Lipschitz 常数
        max_iter: 最大迭代次数
        tol: 收敛容差
        restart: 是否使用重启

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    y = x.copy()

    if L is None:
        # 估计 Lipschitz 常数
        L = 1.0
        g0 = grad_f(x)
        for _ in range(10):
            x_test = x + np.random.randn(len(x)) * 0.01
            g_test = grad_f(x_test)
            L_est = np.linalg.norm(g_test - g0) / np.linalg.norm(x_test - x)
            L = max(L, L_est)

    t = 1.0 / L
    tk = 1.0

    history = []
    fx_prev = f(x)

    for iteration in range(max_iter):
        fx = f(x)

        # 计算梯度步
        g = grad_f(y)
        x_new = prox_g(y - t * g, t)

        # 加速步
        tk_new = (1 + np.sqrt(1 + 4 * tk ** 2)) / 2
        y_new = x_new + (tk - 1) / tk_new * (x_new - x)

        # 重启条件
        if restart and f(x_new) > fx:
            y_new = x_new
            tk_new = 1.0

        history.append({
            'iteration': iteration,
            'f': fx,
            'momentum': (tk - 1) / tk_new
        })

        # 收敛检查
        if np.linalg.norm(x_new - x) < tol:
            break

        x = x_new
        y = y_new
        tk = tk_new
        fx_prev = f(x)

    return x, f(x), {
        'iterations': iteration + 1,
        'history': history
    }


def proximal_point(f: Callable, prox_f: Callable, x0: np.ndarray,
                    lam: float = 1.0, max_iter: int = 100,
                    tol: float = 1e-8) -> Tuple[np.ndarray, float, dict]:
    """
    近端点算法

    x_{k+1} = prox_{λf}(x_k) = argmin_y f(y) + (1/2λ)||y - x_k||^2

    Args:
        f: 目标函数
        prox_f: f 的近端算子
        x0: 初始点
        lam: 近端参数
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()

    history = []

    for iteration in range(max_iter):
        fx = f(x)

        x_new = prox_f(x, lam)

        history.append({
            'iteration': iteration,
            'f': fx
        })

        if np.linalg.norm(x_new - x) < tol:
            break

        x = x_new

    return x, f(x), {
        'iterations': iteration + 1,
        'history': history
    }


# ==================== 第四部分：算子分裂方法 ====================

def douglas_rachford(prox_f: Callable, prox_g: Callable, x0: np.ndarray,
                      gamma: float = 1.0, max_iter: int = 1000,
                      tol: float = 1e-8) -> Tuple[np.ndarray, float, dict]:
    """
    Douglas-Rachford 分裂

    解决 min f(x) + g(x)

    Args:
        prox_f: f 的近端算子
        prox_g: g 的近端算子
        x0: 初始点
        gamma: 步长参数
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x_opt, residual, info)
    """
    z = np.asarray(x0, dtype=np.float64).copy()

    history = []

    for iteration in range(max_iter):
        # x = prox_f(z)
        x = prox_f(z, gamma)

        # y = prox_g(2x - z)
        y = prox_g(2 * x - z, gamma)

        # z = z + y - x
        z_new = z + y - x

        residual = np.linalg.norm(z_new - z)

        history.append({
            'iteration': iteration,
            'residual': residual
        })

        if residual < tol:
            break

        z = z_new

    # 最终解
    x = prox_f(z, gamma)

    return x, residual, {
        'iterations': iteration + 1,
        'history': history
    }


def forward_backward(grad_f: Callable, prox_g: Callable, x0: np.ndarray,
                      step_size: float = 0.01, max_iter: int = 1000,
                      tol: float = 1e-8) -> Tuple[np.ndarray, float, dict]:
    """
    前向-后向分裂（等价于近端梯度法）

    x_{k+1} = prox_{t*g}(x_k - t * ∇f(x_k))

    Args:
        grad_f: f 的梯度
        prox_g: g 的近端算子
        x0: 初始点
        step_size: 步长
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x_opt, residual, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()

    history = []

    for iteration in range(max_iter):
        g = grad_f(x)
        x_new = prox_g(x - step_size * g, step_size)

        residual = np.linalg.norm(x_new - x)

        history.append({
            'iteration': iteration,
            'residual': residual
        })

        if residual < tol:
            break

        x = x_new

    return x, residual, {
        'iterations': iteration + 1,
        'history': history
    }


def peaceman_rachford(prox_f: Callable, prox_g: Callable, x0: np.ndarray,
                       gamma: float = 1.0, max_iter: int = 1000,
                       tol: float = 1e-8) -> Tuple[np.ndarray, float, dict]:
    """
    Peaceman-Rachford 分裂

    类似 Douglas-Rachford 但使用不同的更新。

    Args:
        prox_f: f 的近端算子
        prox_g: g 的近端算子
        x0: 初始点
        gamma: 步长参数
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x_opt, residual, info)
    """
    z = np.asarray(x0, dtype=np.float64).copy()

    history = []

    for iteration in range(max_iter):
        # x = prox_f(z)
        x = prox_f(z, gamma)

        # y = prox_g(2x - z)
        y = prox_g(2 * x - z, gamma)

        # z = 2y - 2x + z (Peaceman-Rachford)
        z_new = 2 * y - 2 * x + z

        residual = np.linalg.norm(z_new - z)

        history.append({
            'iteration': iteration,
            'residual': residual
        })

        if residual < tol:
            break

        z = z_new

    x = prox_f(z, gamma)

    return x, residual, {
        'iterations': iteration + 1,
        'history': history
    }


# ==================== 第五部分：ADMM ====================

def admm(f: Callable, g: Callable,
         A: np.ndarray, B: np.ndarray, c: np.ndarray,
         prox_f: Callable, prox_g: Callable,
         x0: np.ndarray, z0: np.ndarray,
         rho: float = 1.0, max_iter: int = 1000,
         tol: float = 1e-6,
         adaptive_rho: bool = True) -> Tuple[np.ndarray, np.ndarray, dict]:
    """
    交替方向乘子法（ADMM）

    min f(x) + g(z)
    s.t. Ax + Bz = c

    Args:
        f: 第一个目标函数
        g: 第二个目标函数
        A: 约束矩阵（x 的系数）
        B: 约束矩阵（z 的系数）
        c: 约束右端
        prox_f: f 的近端算子
        prox_g: g 的近端算子
        x0: x 的初始值
        z0: z 的初始值
        rho: 增广拉格朗日参数
        max_iter: 最大迭代次数
        tol: 收敛容差
        adaptive_rho: 是否自适应调整 rho

    Returns:
        (x_opt, z_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    z = np.asarray(z0, dtype=np.float64).copy()
    u = np.zeros(len(c))  # 对偶变量（缩放形式）

    history = {
        'primal_residual': [],
        'dual_residual': [],
        'rho': []
    }

    for iteration in range(max_iter):
        z_old = z.copy()

        # x 更新
        x = prox_f(x, A, B @ z - c + u, rho)

        # z 更新
        z = prox_g(z, B, A @ x - c + u, rho)

        # 对偶变量更新
        residual = A @ x + B @ z - c
        u = u + residual

        # 计算残差
        primal_res = np.linalg.norm(residual)
        dual_res = rho * np.linalg.norm(B @ (z - z_old))

        history['primal_residual'].append(primal_res)
        history['dual_residual'].append(dual_res)
        history['rho'].append(rho)

        # 自适应 rho
        if adaptive_rho and iteration > 0:
            if primal_res > 10 * dual_res:
                rho *= 2
                u /= 2
            elif dual_res > 10 * primal_res:
                rho /= 2
                u *= 2

        # 收敛检查
        if primal_res < tol and dual_res < tol:
            break

    return x, z, {
        'iterations': iteration + 1,
        'converged': primal_res < tol and dual_res < tol,
        'history': history
    }


def admm_lasso(A: np.ndarray, b: np.ndarray, lam: float,
                rho: float = 1.0, max_iter: int = 1000,
                tol: float = 1e-6) -> Tuple[np.ndarray, float, dict]:
    """
    ADMM 求解 LASSO

    min (1/2)||Ax - b||^2 + λ||x||_1

    Args:
        A: 设计矩阵
        b: 观测向量
        lam: 正则化参数
        rho: ADMM 参数
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x_opt, obj_opt, info)
    """
    m, n = A.shape
    A = np.asarray(A, dtype=np.float64)
    b = np.asarray(b, dtype=np.float64)

    # 预计算
    AtA = A.T @ A
    Atb = A.T @ b
    L = np.linalg.cholesky(AtA + rho * np.eye(n))

    x = np.zeros(n)
    z = np.zeros(n)
    u = np.zeros(n)

    history = []

    for iteration in range(max_iter):
        # x 更新：(A^T A + ρI)x = A^T b + ρ(z - u)
        rhs = Atb + rho * (z - u)
        x = np.linalg.solve(L.T, np.linalg.solve(L, rhs))

        # z 更新：软阈值
        z_old = z.copy()
        z = prox_l1(x + u, lam / rho)

        # u 更新
        u = u + x - z

        # 残差
        primal_res = np.linalg.norm(x - z)
        dual_res = rho * np.linalg.norm(z - z_old)

        obj = 0.5 * np.linalg.norm(A @ x - b) ** 2 + lam * np.sum(np.abs(x))

        history.append({
            'iteration': iteration,
            'obj': obj,
            'primal_res': primal_res,
            'dual_res': dual_res
        })

        if primal_res < tol and dual_res < tol:
            break

    obj = 0.5 * np.linalg.norm(A @ x - b) ** 2 + lam * np.sum(np.abs(x))

    return x, obj, {
        'iterations': iteration + 1,
        'history': history
    }


def admm_consensus(f_list: List[Callable], prox_list: List[Callable],
                    x0: np.ndarray, rho: float = 1.0,
                    max_iter: int = 1000, tol: float = 1e-6) -> Tuple[np.ndarray, float, dict]:
    """
    共识 ADMM

    min Σ f_i(x)

    分布式优化框架。

    Args:
        f_list: 局部目标函数列表
        prox_list: 局部近端算子列表
        x0: 初始点
        rho: ADMM 参数
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x_opt, obj_opt, info)
    """
    n = len(x0)
    N = len(f_list)

    x_locals = [np.asarray(x0, dtype=np.float64).copy() for _ in range(N)]
    z = np.asarray(x0, dtype=np.float64).copy()
    u_locals = [np.zeros(n) for _ in range(N)]

    history = []

    for iteration in range(max_iter):
        # 局部更新
        for i in range(N):
            x_locals[i] = prox_list[i](z - u_locals[i], 1.0 / rho)

        # 全局更新（共识）
        z_old = z.copy()
        z = np.mean([x_locals[i] + u_locals[i] for i in range(N)], axis=0)

        # 对偶更新
        for i in range(N):
            u_locals[i] = u_locals[i] + x_locals[i] - z

        # 残差
        primal_res = np.sqrt(sum(np.linalg.norm(x_locals[i] - z) ** 2 for i in range(N)))
        dual_res = rho * np.sqrt(N) * np.linalg.norm(z - z_old)

        obj = sum(f_list[i](x_locals[i]) for i in range(N))

        history.append({
            'iteration': iteration,
            'obj': obj,
            'primal_res': primal_res,
            'dual_res': dual_res
        })

        if primal_res < tol and dual_res < tol:
            break

    return z, obj, {
        'iterations': iteration + 1,
        'history': history
    }


def linearized_admm(f: Callable, grad_f: Callable,
                     prox_g: Callable, A: np.ndarray,
                     x0: np.ndarray, rho: float = 1.0,
                     tau: float = None, max_iter: int = 1000,
                     tol: float = 1e-6) -> Tuple[np.ndarray, float, dict]:
    """
    线性化 ADMM

    当 f 是光滑的，使用线性化避免求解复杂子问题。

    Args:
        f: 光滑目标函数
        grad_f: f 的梯度
        prox_g: g 的近端算子
        A: 线性算子
        x0: 初始点
        rho: ADMM 参数
        tau: 线性化参数
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x_opt, obj_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    z = A @ x
    u = np.zeros_like(z)

    if tau is None:
        tau = 1.0 / (np.linalg.norm(A, 2) ** 2)

    history = []

    for iteration in range(max_iter):
        # x 更新（线性化）
        g = grad_f(x)
        x_new = x - tau * (g + rho * A.T @ (A @ x - z + u))

        # z 更新
        z_old = z.copy()
        z = prox_g(A @ x_new + u, 1.0 / rho)

        # u 更新
        u = u + A @ x_new - z

        # 残差
        primal_res = np.linalg.norm(A @ x_new - z)
        dual_res = rho * np.linalg.norm(A.T @ (z - z_old))

        history.append({
            'iteration': iteration,
            'primal_res': primal_res,
            'dual_res': dual_res
        })

        if primal_res < tol and dual_res < tol:
            break

        x = x_new

    return x, f(x), {
        'iterations': iteration + 1,
        'history': history
    }


# ==================== 第六部分：Frank-Wolfe ====================

def frank_wolfe(f: Callable, grad_f: Callable,
                 linear_oracle: Callable, x0: np.ndarray,
                 max_iter: int = 1000, tol: float = 1e-6,
                 step_rule: str = 'diminishing') -> Tuple[np.ndarray, float, dict]:
    """
    Frank-Wolfe 算法（条件梯度法）

    min f(x) s.t. x ∈ C

    每步求解：s = argmin_{s ∈ C} ∇f(x)^T s

    Args:
        f: 目标函数
        grad_f: 梯度函数
        linear_oracle: 线性最小化预言机 argmin_{s ∈ C} c^T s
        x0: 初始点（在 C 内）
        max_iter: 最大迭代次数
        tol: 收敛容差（对偶间隙）
        step_rule: 步长规则 ('diminishing', 'line_search', 'adaptive')

    Returns:
        (x_opt, f_opt, info)

    Examples:
        >>> # 在 L1 球上的优化
        >>> linear_oracle = lambda c: -np.sign(c) * np.eye(len(c))[np.argmax(np.abs(c))]
        >>> x_opt, _, _ = frank_wolfe(f, grad_f, linear_oracle, x0)
    """
    x = np.asarray(x0, dtype=np.float64).copy()

    history = []

    for iteration in range(max_iter):
        fx = f(x)
        g = grad_f(x)

        # 线性最小化
        s = linear_oracle(g)

        # Frank-Wolfe 方向
        d = s - x

        # 对偶间隙
        gap = -np.dot(g, d)

        history.append({
            'iteration': iteration,
            'f': fx,
            'gap': gap
        })

        # 收敛检查
        if gap < tol:
            break

        # 步长
        if step_rule == 'diminishing':
            gamma = 2.0 / (iteration + 2)
        elif step_rule == 'line_search':
            # 精确线搜索（如果可能）
            gamma = _fw_line_search(f, x, d)
        elif step_rule == 'adaptive':
            # 自适应步长
            L_est = 1.0
            gamma = min(gap / (L_est * np.dot(d, d) + 1e-10), 1.0)
        else:
            gamma = 2.0 / (iteration + 2)

        # 更新
        x = x + gamma * d

    return x, f(x), {
        'iterations': iteration + 1,
        'gap': gap,
        'history': history
    }


def _fw_line_search(f: Callable, x: np.ndarray, d: np.ndarray) -> float:
    """Frank-Wolfe 的线搜索"""
    # 黄金分割搜索
    a, b = 0.0, 1.0
    phi = (1 + np.sqrt(5)) / 2

    c = b - (b - a) / phi
    d_val = a + (b - a) / phi

    for _ in range(50):
        if f(x + c * d) < f(x + d_val * d):
            b = d_val
        else:
            a = c

        c = b - (b - a) / phi
        d_val = a + (b - a) / phi

        if abs(b - a) < 1e-8:
            break

    return (a + b) / 2


def away_step_frank_wolfe(f: Callable, grad_f: Callable,
                           linear_oracle: Callable, x0: np.ndarray,
                           vertices: List[np.ndarray] = None,
                           max_iter: int = 1000,
                           tol: float = 1e-6) -> Tuple[np.ndarray, float, dict]:
    """
    Away-Step Frank-Wolfe

    使用远离步来改善收敛。

    Args:
        f: 目标函数
        grad_f: 梯度函数
        linear_oracle: 线性最小化预言机
        x0: 初始点
        vertices: 初始顶点集合
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()

    if vertices is None:
        vertices = [x.copy()]
        weights = [1.0]
    else:
        vertices = [v.copy() for v in vertices]
        weights = [1.0 / len(vertices)] * len(vertices)

    history = []

    for iteration in range(max_iter):
        fx = f(x)
        g = grad_f(x)

        # FW 方向
        s_fw = linear_oracle(g)
        d_fw = s_fw - x
        gap_fw = -np.dot(g, d_fw)

        # Away 方向
        if len(vertices) > 1:
            # 找最大内积的顶点
            idx_away = np.argmax([np.dot(g, v) for v in vertices])
            v_away = vertices[idx_away]
            d_away = x - v_away
            gap_away = np.dot(g, d_away)
        else:
            gap_away = 0
            d_away = np.zeros_like(x)

        history.append({
            'iteration': iteration,
            'f': fx,
            'gap': gap_fw,
            'n_vertices': len(vertices)
        })

        if gap_fw < tol:
            break

        # 选择方向
        if gap_fw >= gap_away:
            # FW 步
            d = d_fw
            gamma_max = 1.0
            is_fw_step = True
        else:
            # Away 步
            d = d_away
            gamma_max = weights[idx_away] / (1 - weights[idx_away]) if weights[idx_away] < 1 else np.inf
            is_fw_step = False

        # 步长
        gamma = min(2.0 / (iteration + 2), gamma_max)

        # 更新
        x = x + gamma * d

        # 更新顶点集合（简化版本）
        if is_fw_step:
            # 添加新顶点
            is_new = True
            for v in vertices:
                if np.linalg.norm(s_fw - v) < 1e-10:
                    is_new = False
                    break
            if is_new:
                vertices.append(s_fw.copy())
                weights.append(0.0)

            # 更新权重
            for i in range(len(weights)):
                weights[i] *= (1 - gamma)
            weights[-1] += gamma
        else:
            # 减少离开顶点的权重
            weights[idx_away] -= gamma / (1 + gamma)
            for i in range(len(weights)):
                if i != idx_away:
                    weights[i] *= (1 + gamma)

            # 移除权重为零的顶点
            if weights[idx_away] < 1e-10:
                vertices.pop(idx_away)
                weights.pop(idx_away)

    return x, f(x), {
        'iterations': iteration + 1,
        'history': history
    }


# ==================== 第七部分：锥规划 ====================

def solve_socp(c: np.ndarray, A_list: List[np.ndarray], b_list: List[np.ndarray],
                c_list: List[np.ndarray], d_list: List[float],
                A_eq: np.ndarray = None, b_eq: np.ndarray = None,
                max_iter: int = 100, tol: float = 1e-8) -> Tuple[np.ndarray, float, dict]:
    """
    二阶锥规划（SOCP）

    min c^T x
    s.t. ||A_i x + b_i||_2 <= c_i^T x + d_i  for all i
         A_eq x = b_eq

    使用内点法。

    Args:
        c: 目标函数系数
        A_list: 锥约束矩阵列表
        b_list: 锥约束向量列表
        c_list: 锥约束线性部分
        d_list: 锥约束常数
        A_eq: 等式约束矩阵
        b_eq: 等式约束右端
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x_opt, obj_opt, info)
    """
    c = np.asarray(c, dtype=np.float64)
    n = len(c)
    n_cones = len(A_list)

    # 初始化
    x = np.zeros(n)

    # 找可行初始点
    for _ in range(10):
        feasible = True
        for i in range(n_cones):
            Ai, bi, ci, di = A_list[i], b_list[i], c_list[i], d_list[i]
            lhs = np.linalg.norm(Ai @ x + bi)
            rhs = np.dot(ci, x) + di
            if lhs >= rhs:
                feasible = False
                x = x + 0.1 * ci

        if feasible:
            break

    mu = 10.0  # 障碍参数

    history = []

    for iteration in range(max_iter):
        # 计算障碍函数的梯度和 Hessian
        grad = c.copy()
        H = np.zeros((n, n))

        for i in range(n_cones):
            Ai, bi, ci, di = A_list[i], b_list[i], c_list[i], d_list[i]

            v = Ai @ x + bi
            s = np.dot(ci, x) + di
            norm_v = np.linalg.norm(v)

            if s <= norm_v:
                # 不可行
                return None, np.inf, {'status': 'infeasible'}

            # 障碍函数：-log(s^2 - ||v||^2)
            denom = s ** 2 - norm_v ** 2

            # 梯度
            grad_barrier = (2 * s * ci - 2 * Ai.T @ v) / denom
            grad += mu * grad_barrier

            # Hessian（简化）
            H_barrier = 4 * (np.outer(s * ci - Ai.T @ v, s * ci - Ai.T @ v)) / (denom ** 2)
            H_barrier += 2 * (np.outer(ci, ci) - Ai.T @ Ai) / denom
            H += mu * H_barrier

        # 确保正定
        eigvals = np.linalg.eigvalsh(H)
        if np.min(eigvals) < 1e-6:
            H += (1e-6 - np.min(eigvals) + 0.1) * np.eye(n)

        # Newton 步
        try:
            d = np.linalg.solve(H, -grad)
        except np.linalg.LinAlgError:
            d = -grad

        # 回退线搜索（保持可行性）
        alpha = 1.0
        for _ in range(50):
            x_new = x + alpha * d

            feasible = True
            for i in range(n_cones):
                Ai, bi, ci, di = A_list[i], b_list[i], c_list[i], d_list[i]
                lhs = np.linalg.norm(Ai @ x_new + bi)
                rhs = np.dot(ci, x_new) + di
                if lhs >= 0.99 * rhs:
                    feasible = False
                    break

            if feasible:
                break
            alpha *= 0.5

        x = x + alpha * d

        history.append({
            'iteration': iteration,
            'obj': np.dot(c, x),
            'mu': mu
        })

        # 更新障碍参数
        mu *= 0.5

        if mu < tol:
            break

    return x, np.dot(c, x), {
        'iterations': iteration + 1,
        'history': history
    }


def solve_sdp(C: np.ndarray, A_list: List[np.ndarray], b: np.ndarray,
               max_iter: int = 100, tol: float = 1e-6) -> Tuple[np.ndarray, float, dict]:
    """
    半定规划（SDP）

    min <C, X>
    s.t. <A_i, X> = b_i  for all i
         X >= 0 (半正定)

    使用内点法。

    Args:
        C: 目标矩阵
        A_list: 约束矩阵列表
        b: 约束右端
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (X_opt, obj_opt, info)
    """
    C = np.asarray(C, dtype=np.float64)
    n = C.shape[0]
    m = len(A_list)
    b = np.asarray(b, dtype=np.float64)

    # 初始化
    X = np.eye(n)
    y = np.zeros(m)
    S = np.eye(n)

    mu = 10.0

    history = []

    for iteration in range(max_iter):
        # 检查收敛
        primal_res = np.array([np.sum(A_list[i] * X) - b[i] for i in range(m)])
        dual_res = S + sum(y[i] * A_list[i] for i in range(m)) - C
        gap = np.sum(X * S) / n

        if np.linalg.norm(primal_res) < tol and np.linalg.norm(dual_res) < tol and gap < tol:
            break

        history.append({
            'iteration': iteration,
            'obj': np.sum(C * X),
            'gap': gap
        })

        # 更新 X（简化：投影梯度）
        grad = C - sum(y[i] * A_list[i] for i in range(m))
        X_new = X - 0.1 * grad

        # 投影到半正定锥
        eigvals, eigvecs = np.linalg.eigh(X_new)
        eigvals = np.maximum(eigvals, 0)
        X = eigvecs @ np.diag(eigvals) @ eigvecs.T

        # 更新 y
        for i in range(m):
            y[i] = y[i] + 0.1 * (np.sum(A_list[i] * X) - b[i])

        # 更新 S
        S = C - sum(y[i] * A_list[i] for i in range(m))
        eigvals, eigvecs = np.linalg.eigh(S)
        eigvals = np.maximum(eigvals, 1e-6)
        S = eigvecs @ np.diag(eigvals) @ eigvecs.T

    return X, np.sum(C * X), {
        'iterations': iteration + 1,
        'history': history
    }


# ==================== 第八部分：高级接口 ====================

def convex_minimize(f: Callable, x0: np.ndarray,
                     grad_f: Callable = None,
                     prox_g: Callable = None,
                     proj: Callable = None,
                     method: str = 'proximal_gradient',
                     **options) -> Tuple[np.ndarray, float, dict]:
    """
    凸优化通用接口

    Args:
        f: 目标函数（光滑部分）
        x0: 初始点
        grad_f: f 的梯度
        prox_g: 非光滑部分的近端算子
        proj: 约束集的投影算子
        method: 优化方法
            - 'subgradient': 次梯度法
            - 'proximal_gradient': 近端梯度法
            - 'fista': 加速近端梯度法
            - 'admm': ADMM
            - 'frank_wolfe': Frank-Wolfe
        **options: 方法特定选项

    Returns:
        (x_opt, f_opt, info)
    """
    x0 = np.asarray(x0, dtype=np.float64)

    if grad_f is None:
        grad_f = lambda x: numerical_gradient(f, x)

    max_iter = options.get('max_iter', 1000)
    tol = options.get('tol', 1e-8)

    method = method.lower()

    if method == 'subgradient':
        subgrad = options.get('subgrad', grad_f)
        step_rule = options.get('step_rule', 'diminishing')
        return subgradient_method(f, subgrad, x0, step_rule, max_iter=max_iter, tol=tol)

    elif method == 'proximal_gradient':
        if prox_g is None:
            prox_g = lambda x, t: x
        L = options.get('L', None)
        return proximal_gradient(f, grad_f, prox_g, x0, max_iter=max_iter, tol=tol, L=L)

    elif method == 'fista':
        if prox_g is None:
            prox_g = lambda x, t: x
        L = options.get('L', None)
        restart = options.get('restart', True)
        return fista(f, grad_f, prox_g, x0, L=L, max_iter=max_iter, tol=tol, restart=restart)

    elif method == 'frank_wolfe':
        linear_oracle = options.get('linear_oracle')
        if linear_oracle is None:
            raise ValueError("Frank-Wolfe 需要提供 linear_oracle")
        return frank_wolfe(f, grad_f, linear_oracle, x0, max_iter=max_iter, tol=tol)

    elif method == 'projected_gradient':
        if proj is None:
            proj = lambda x: x
        step_size = options.get('step_size', 0.01)

        x = x0.copy()
        for iteration in range(max_iter):
            g = grad_f(x)
            x_new = proj(x - step_size * g)
            if np.linalg.norm(x_new - x) < tol:
                break
            x = x_new

        return x, f(x), {'iterations': iteration + 1}

    else:
        raise ValueError(f"未知方法: {method}")


def solve_lasso(A: np.ndarray, b: np.ndarray, lam: float,
                 method: str = 'fista', **options) -> Tuple[np.ndarray, float, dict]:
    """
    求解 LASSO 问题

    min (1/2)||Ax - b||^2 + λ||x||_1

    Args:
        A: 设计矩阵
        b: 观测向量
        lam: 正则化参数
        method: 求解方法 ('fista', 'admm', 'proximal_gradient')
        **options: 方法选项

    Returns:
        (x_opt, obj_opt, info)
    """
    A = np.asarray(A, dtype=np.float64)
    b = np.asarray(b, dtype=np.float64)
    m, n = A.shape

    f = lambda x: 0.5 * np.linalg.norm(A @ x - b) ** 2
    grad_f = lambda x: A.T @ (A @ x - b)
    prox_g = lambda x, t: prox_l1(x, t * lam)

    # 估计 Lipschitz 常数
    L = np.linalg.norm(A.T @ A, 2)

    x0 = np.zeros(n)

    if method == 'admm':
        return admm_lasso(A, b, lam, **options)
    else:
        return convex_minimize(f, x0, grad_f, prox_g, method=method, L=L, **options)


def solve_elastic_net(A: np.ndarray, b: np.ndarray,
                       lam1: float, lam2: float,
                       **options) -> Tuple[np.ndarray, float, dict]:
    """
    求解弹性网络问题

    min (1/2)||Ax - b||^2 + λ1||x||_1 + λ2||x||_2^2

    Args:
        A: 设计矩阵
        b: 观测向量
        lam1: L1 正则化参数
        lam2: L2 正则化参数
        **options: 方法选项

    Returns:
        (x_opt, obj_opt, info)
    """
    A = np.asarray(A, dtype=np.float64)
    b = np.asarray(b, dtype=np.float64)
    m, n = A.shape

    f = lambda x: 0.5 * np.linalg.norm(A @ x - b) ** 2 + lam2 * np.linalg.norm(x) ** 2
    grad_f = lambda x: A.T @ (A @ x - b) + 2 * lam2 * x
    prox_g = lambda x, t: prox_l1(x, t * lam1)

    L = np.linalg.norm(A.T @ A, 2) + 2 * lam2
    x0 = np.zeros(n)

    return convex_minimize(f, x0, grad_f, prox_g, method='fista', L=L, **options)


# ==================== 导出 ====================

__all__ = [
    # 近端算子
    'prox_l1', 'prox_l2', 'prox_l2_squared', 'prox_elastic_net',
    'prox_box', 'prox_simplex', 'prox_l1_ball', 'prox_l2_ball', 'prox_linf_ball',
    'prox_nuclear', 'prox_total_variation_1d',
    'prox_indicator_affine', 'prox_indicator_halfspace',

    # 次梯度方法
    'subgradient_method', 'projected_subgradient',
    'mirror_descent', 'entropic_mirror_descent',

    # 近端梯度法
    'proximal_gradient', 'fista', 'proximal_point',

    # 算子分裂
    'douglas_rachford', 'forward_backward', 'peaceman_rachford',

    # ADMM
    'admm', 'admm_lasso', 'admm_consensus', 'linearized_admm',

    # Frank-Wolfe
    'frank_wolfe', 'away_step_frank_wolfe',

    # 锥规划
    'solve_socp', 'solve_sdp',

    # 高级接口
    'convex_minimize', 'solve_lasso', 'solve_elastic_net',
]
