"""
HaLa 约束优化库

完全对标 MATLAB fmincon 和 Mathematica NMinimize。

罚函数方法：
- 外点法（Exterior Penalty）
- 内点法/障碍法（Interior Point / Barrier）
- 精确罚函数（Exact Penalty）
- 增广拉格朗日（Augmented Lagrangian / ALM）

序列二次规划（SQP）：
- 基本 SQP
- 线搜索 SQP
- 信赖域 SQP

内点法：
- 原始-对偶内点法
- 预测-校正内点法
- Mehrotra 内点法

活跃集方法：
- 原始活跃集
- 梯度投影法
- 谱投影梯度法 (SPG)

边界约束：
- L-BFGS-B

线性/二次规划：
- 单纯形法
- 活跃集 QP

参考：
- Nocedal & Wright: "Numerical Optimization"
- Boyd & Vandenberghe: "Convex Optimization"
- Conn, Gould, Toint: "Trust Region Methods"

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable, Dict
import math

from .unconstrained import (
    numerical_gradient, numerical_hessian, numerical_jacobian,
    armijo_backtrack, strong_wolfe_line_search, bfgs, lbfgs
)


# ==================== 第一部分：罚函数方法 ====================

def exterior_penalty(f: Callable, x0: np.ndarray,
                     eq_constraints: List[Callable] = None,
                     ineq_constraints: List[Callable] = None,
                     tol: float = 1e-8, max_iter: int = 100,
                     mu0: float = 1.0, mu_factor: float = 10.0,
                     max_mu: float = 1e10) -> Tuple[np.ndarray, float, dict]:
    """
    外点罚函数法

    将约束问题转化为无约束问题：
    min f(x) + μ * P(x)
    P(x) = Σ h_i(x)^2 + Σ max(0, g_j(x))^2

    Args:
        f: 目标函数
        x0: 初始点
        eq_constraints: 等式约束列表 h_i(x) = 0
        ineq_constraints: 不等式约束列表 g_j(x) ≤ 0
        tol: 收敛容差
        max_iter: 最大迭代次数
        mu0: 初始罚参数
        mu_factor: 罚参数增长因子
        max_mu: 最大罚参数

    Returns:
        (x_opt, f_opt, info)

    Examples:
        >>> f = lambda x: (x[0] - 1)**2 + (x[1] - 2)**2
        >>> g = [lambda x: x[0] + x[1] - 1]  # x[0] + x[1] <= 1
        >>> x_opt, _, _ = exterior_penalty(f, np.array([0.0, 0.0]), ineq_constraints=g)
    """
    x = np.asarray(x0, dtype=np.float64).copy()

    if eq_constraints is None:
        eq_constraints = []
    if ineq_constraints is None:
        ineq_constraints = []

    mu = mu0
    history = []

    def penalty_func(x, mu):
        """罚函数"""
        p = 0.0

        # 等式约束罚项
        for h in eq_constraints:
            p += h(x) ** 2

        # 不等式约束罚项
        for g in ineq_constraints:
            p += max(0, g(x)) ** 2

        return f(x) + mu * p

    for iteration in range(max_iter):
        # 定义当前罚函数
        phi = lambda x: penalty_func(x, mu)

        # 使用无约束优化求解
        x_new, f_val, info = lbfgs(phi, lambda x: numerical_gradient(phi, x), x, tol=tol * 0.1)

        history.append({
            'iteration': iteration,
            'x': x_new.copy(),
            'f': f(x_new),
            'mu': mu,
            'constraint_violation': _constraint_violation(x_new, eq_constraints, ineq_constraints)
        })

        # 检查约束违反
        violation = _constraint_violation(x_new, eq_constraints, ineq_constraints)

        if violation < tol:
            return x_new, f(x_new), {
                'iterations': iteration + 1,
                'converged': True,
                'history': history,
                'final_mu': mu
            }

        # 更新
        x = x_new
        mu = min(mu * mu_factor, max_mu)

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'history': history,
        'final_mu': mu
    }


def barrier_method(f: Callable, x0: np.ndarray,
                   ineq_constraints: List[Callable] = None,
                   tol: float = 1e-8, max_iter: int = 100,
                   mu0: float = 1.0, mu_factor: float = 0.1,
                   min_mu: float = 1e-10) -> Tuple[np.ndarray, float, dict]:
    """
    障碍函数法（内点法）

    使用对数障碍函数：
    min f(x) - μ Σ log(-g_j(x))

    要求初始点严格可行。

    Args:
        f: 目标函数
        x0: 严格可行的初始点
        ineq_constraints: 不等式约束列表 g_j(x) < 0
        tol: 收敛容差
        max_iter: 最大迭代次数
        mu0: 初始障碍参数
        mu_factor: 障碍参数缩减因子
        min_mu: 最小障碍参数

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()

    if ineq_constraints is None:
        ineq_constraints = []

    # 检查初始点可行性
    for g in ineq_constraints:
        if g(x) >= 0:
            raise ValueError("初始点必须严格可行（所有不等式约束 < 0）")

    mu = mu0
    history = []

    def barrier_func(x, mu):
        """障碍函数"""
        barrier = 0.0

        for g in ineq_constraints:
            gx = g(x)
            if gx >= 0:
                return np.inf
            barrier -= np.log(-gx)

        return f(x) + mu * barrier

    for iteration in range(max_iter):
        # 定义当前障碍函数
        phi = lambda x: barrier_func(x, mu)

        # 使用无约束优化求解（需要处理可行性）
        x_new, f_val, info = _barrier_newton(phi, x, ineq_constraints, tol * 0.1)

        history.append({
            'iteration': iteration,
            'x': x_new.copy(),
            'f': f(x_new),
            'mu': mu
        })

        # 检查收敛
        if mu < tol:
            return x_new, f(x_new), {
                'iterations': iteration + 1,
                'converged': True,
                'history': history,
                'final_mu': mu
            }

        x = x_new
        mu = max(mu * mu_factor, min_mu)

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'history': history,
        'final_mu': mu
    }


def _barrier_newton(phi: Callable, x0: np.ndarray,
                    ineq_constraints: List[Callable],
                    tol: float, max_iter: int = 50) -> Tuple[np.ndarray, float, dict]:
    """障碍法内的 Newton 求解器"""
    x = x0.copy()

    for iteration in range(max_iter):
        g = numerical_gradient(phi, x)

        if np.linalg.norm(g) < tol:
            break

        H = numerical_hessian(phi, x)

        # 修正 Hessian 确保正定
        eigvals = np.linalg.eigvalsh(H)
        min_eig = np.min(eigvals)
        if min_eig < 1e-6:
            H = H + (1e-6 - min_eig + 0.1) * np.eye(len(x))

        try:
            d = np.linalg.solve(H, -g)
        except np.linalg.LinAlgError:
            d = -g

        # 回退线搜索，保持可行性
        alpha = 1.0
        for _ in range(50):
            x_new = x + alpha * d

            # 检查可行性
            feasible = True
            for c in ineq_constraints:
                if c(x_new) >= 0:
                    feasible = False
                    break

            if feasible and phi(x_new) < phi(x):
                break

            alpha *= 0.5

        x = x + alpha * d

    return x, phi(x), {'iterations': iteration}


def exact_penalty(f: Callable, x0: np.ndarray,
                  eq_constraints: List[Callable] = None,
                  ineq_constraints: List[Callable] = None,
                  tol: float = 1e-8, max_iter: int = 100,
                  mu: float = 10.0) -> Tuple[np.ndarray, float, dict]:
    """
    精确罚函数法

    使用 L1 罚函数：
    min f(x) + μ * Σ |h_i(x)| + μ * Σ max(0, g_j(x))

    当 μ 足够大时，一次求解即可获得精确解。

    Args:
        f: 目标函数
        x0: 初始点
        eq_constraints: 等式约束列表
        ineq_constraints: 不等式约束列表
        tol: 收敛容差
        max_iter: 最大迭代次数
        mu: 罚参数

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()

    if eq_constraints is None:
        eq_constraints = []
    if ineq_constraints is None:
        ineq_constraints = []

    def l1_penalty_func(x):
        """L1 罚函数（不可微，使用光滑近似）"""
        eps = 1e-6
        p = 0.0

        for h in eq_constraints:
            p += np.sqrt(h(x) ** 2 + eps)

        for g in ineq_constraints:
            gx = g(x)
            p += np.sqrt(max(0, gx) ** 2 + eps)

        return f(x) + mu * p

    # 使用无约束优化求解
    x_opt, f_val, info = lbfgs(
        l1_penalty_func,
        lambda x: numerical_gradient(l1_penalty_func, x),
        x,
        tol=tol,
        max_iter=max_iter
    )

    return x_opt, f(x_opt), {
        'iterations': info['iterations'],
        'converged': info['converged'],
        'constraint_violation': _constraint_violation(x_opt, eq_constraints, ineq_constraints)
    }


def augmented_lagrangian(f: Callable, x0: np.ndarray,
                         eq_constraints: List[Callable] = None,
                         ineq_constraints: List[Callable] = None,
                         tol: float = 1e-8, max_iter: int = 100,
                         mu0: float = 1.0, mu_factor: float = 2.0) -> Tuple[np.ndarray, float, dict]:
    """
    增广拉格朗日法（ALM / 乘子法）

    L_A(x, λ, μ) = f(x) + Σ λ_i h_i(x) + (μ/2) Σ h_i(x)^2
                 + (1/2μ) Σ (max(0, λ_j + μ g_j(x))^2 - λ_j^2)

    Args:
        f: 目标函数
        x0: 初始点
        eq_constraints: 等式约束列表
        ineq_constraints: 不等式约束列表
        tol: 收敛容差
        max_iter: 最大迭代次数
        mu0: 初始罚参数
        mu_factor: 罚参数增长因子

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()

    if eq_constraints is None:
        eq_constraints = []
    if ineq_constraints is None:
        ineq_constraints = []

    n_eq = len(eq_constraints)
    n_ineq = len(ineq_constraints)

    # 初始化乘子
    lambda_eq = np.zeros(n_eq)
    lambda_ineq = np.zeros(n_ineq)
    mu = mu0

    history = []

    def augmented_lagrangian_func(x, lambda_eq, lambda_ineq, mu):
        """增广拉格朗日函数"""
        L = f(x)

        # 等式约束项
        for i, h in enumerate(eq_constraints):
            hx = h(x)
            L += lambda_eq[i] * hx + (mu / 2) * hx ** 2

        # 不等式约束项
        for j, g in enumerate(ineq_constraints):
            gx = g(x)
            combined = lambda_ineq[j] + mu * gx
            if combined > 0:
                L += (combined ** 2 - lambda_ineq[j] ** 2) / (2 * mu)

        return L

    for iteration in range(max_iter):
        # 定义当前增广拉格朗日函数
        L = lambda x: augmented_lagrangian_func(x, lambda_eq, lambda_ineq, mu)

        # 使用无约束优化求解
        x_new, _, info = lbfgs(L, lambda x: numerical_gradient(L, x), x, tol=tol * 0.1)

        # 更新乘子
        for i, h in enumerate(eq_constraints):
            lambda_eq[i] = lambda_eq[i] + mu * h(x_new)

        for j, g in enumerate(ineq_constraints):
            lambda_ineq[j] = max(0, lambda_ineq[j] + mu * g(x_new))

        history.append({
            'iteration': iteration,
            'x': x_new.copy(),
            'f': f(x_new),
            'mu': mu,
            'lambda_eq': lambda_eq.copy(),
            'lambda_ineq': lambda_ineq.copy()
        })

        # 检查收敛
        violation = _constraint_violation(x_new, eq_constraints, ineq_constraints)

        if violation < tol and np.linalg.norm(x_new - x) < tol:
            return x_new, f(x_new), {
                'iterations': iteration + 1,
                'converged': True,
                'history': history,
                'lambda_eq': lambda_eq,
                'lambda_ineq': lambda_ineq
            }

        x = x_new
        mu = mu * mu_factor

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'history': history,
        'lambda_eq': lambda_eq,
        'lambda_ineq': lambda_ineq
    }


def _constraint_violation(x: np.ndarray,
                          eq_constraints: List[Callable],
                          ineq_constraints: List[Callable]) -> float:
    """计算约束违反程度"""
    violation = 0.0

    for h in eq_constraints:
        violation += abs(h(x))

    for g in ineq_constraints:
        violation += max(0, g(x))

    return violation


# ==================== 第二部分：SQP 方法 ====================

def sqp_basic(f: Callable, x0: np.ndarray,
              eq_constraints: List[Callable] = None,
              ineq_constraints: List[Callable] = None,
              grad_f: Callable = None,
              tol: float = 1e-8, max_iter: int = 100) -> Tuple[np.ndarray, float, dict]:
    """
    基本序列二次规划（SQP）

    每次迭代求解 QP 子问题：
    min  ∇f(x)^T d + (1/2) d^T B d
    s.t. ∇h_i(x)^T d + h_i(x) = 0
         ∇g_j(x)^T d + g_j(x) ≤ 0

    Args:
        f: 目标函数
        x0: 初始点
        eq_constraints: 等式约束列表
        ineq_constraints: 不等式约束列表
        grad_f: 目标函数梯度
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    n = len(x)

    if eq_constraints is None:
        eq_constraints = []
    if ineq_constraints is None:
        ineq_constraints = []

    if grad_f is None:
        grad_f = lambda x: numerical_gradient(f, x)

    n_eq = len(eq_constraints)
    n_ineq = len(ineq_constraints)

    # 初始化 Hessian 近似
    B = np.eye(n)

    # 初始化乘子
    lambda_eq = np.zeros(n_eq)
    lambda_ineq = np.zeros(n_ineq)

    history = []

    for iteration in range(max_iter):
        g = grad_f(x)

        # 计算约束值和梯度
        h_vals = np.array([h(x) for h in eq_constraints]) if n_eq > 0 else np.array([])
        g_vals = np.array([c(x) for c in ineq_constraints]) if n_ineq > 0 else np.array([])

        # 约束梯度
        A_eq = np.zeros((n_eq, n)) if n_eq > 0 else np.zeros((0, n))
        A_ineq = np.zeros((n_ineq, n)) if n_ineq > 0 else np.zeros((0, n))

        for i, h in enumerate(eq_constraints):
            A_eq[i] = numerical_gradient(h, x)

        for j, c in enumerate(ineq_constraints):
            A_ineq[j] = numerical_gradient(c, x)

        # 检查 KKT 条件
        if n_eq > 0:
            kkt_eq = np.linalg.norm(h_vals)
        else:
            kkt_eq = 0

        if n_ineq > 0:
            kkt_ineq = np.sum(np.maximum(0, g_vals))
        else:
            kkt_ineq = 0

        kkt_grad = np.linalg.norm(g)

        if kkt_grad < tol and kkt_eq < tol and kkt_ineq < tol:
            return x, f(x), {
                'iterations': iteration,
                'converged': True,
                'history': history,
                'lambda_eq': lambda_eq,
                'lambda_ineq': lambda_ineq
            }

        # 求解 QP 子问题
        d, lambda_eq_new, lambda_ineq_new = _solve_qp_subproblem(
            B, g, A_eq, h_vals, A_ineq, g_vals
        )

        # 线搜索
        alpha = _merit_line_search(f, x, d, eq_constraints, ineq_constraints)

        # BFGS 更新
        x_new = x + alpha * d
        g_new = grad_f(x_new)

        s = x_new - x
        y = g_new - g

        # 修正 y 以考虑拉格朗日函数
        if n_eq > 0:
            for i, h in enumerate(eq_constraints):
                grad_h_new = numerical_gradient(h, x_new)
                grad_h_old = numerical_gradient(h, x)
                y += lambda_eq_new[i] * (grad_h_new - grad_h_old)

        if n_ineq > 0:
            for j, c in enumerate(ineq_constraints):
                if lambda_ineq_new[j] > 0:
                    grad_g_new = numerical_gradient(c, x_new)
                    grad_g_old = numerical_gradient(c, x)
                    y += lambda_ineq_new[j] * (grad_g_new - grad_g_old)

        # BFGS 更新
        sy = np.dot(s, y)
        if sy > 1e-10:
            # 阻尼 BFGS
            Bs = B @ s
            sBs = np.dot(s, Bs)

            if sy >= 0.2 * sBs:
                theta = 1.0
            else:
                theta = 0.8 * sBs / (sBs - sy)

            r = theta * y + (1 - theta) * Bs
            sr = np.dot(s, r)

            if sr > 1e-10:
                B = B - np.outer(Bs, Bs) / sBs + np.outer(r, r) / sr

        history.append({
            'iteration': iteration,
            'x': x_new.copy(),
            'f': f(x_new),
            'alpha': alpha,
            'constraint_violation': _constraint_violation(x_new, eq_constraints, ineq_constraints)
        })

        x = x_new
        lambda_eq = lambda_eq_new
        lambda_ineq = lambda_ineq_new

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'history': history,
        'lambda_eq': lambda_eq,
        'lambda_ineq': lambda_ineq
    }


def _solve_qp_subproblem(H: np.ndarray, c: np.ndarray,
                          A_eq: np.ndarray, b_eq: np.ndarray,
                          A_ineq: np.ndarray, b_ineq: np.ndarray) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    求解 QP 子问题

    min  c^T d + (1/2) d^T H d
    s.t. A_eq d + b_eq = 0
         A_ineq d + b_ineq ≤ 0

    使用活跃集方法。
    """
    n = len(c)
    n_eq = len(b_eq) if len(b_eq) > 0 else 0
    n_ineq = len(b_ineq) if len(b_ineq) > 0 else 0

    # 初始化
    d = np.zeros(n)
    active_set = []

    # 确保 H 正定
    eigvals = np.linalg.eigvalsh(H)
    if np.min(eigvals) < 1e-6:
        H = H + (1e-6 - np.min(eigvals) + 0.1) * np.eye(n)

    max_iter = 100

    for _ in range(max_iter):
        # 构建当前活跃约束的 KKT 系统
        n_active = len(active_set)
        n_constraints = n_eq + n_active

        if n_constraints == 0:
            # 无约束 QP
            try:
                d = np.linalg.solve(H, -c)
            except np.linalg.LinAlgError:
                d = -c
            break
        else:
            # 构建 KKT 矩阵
            A_active = np.zeros((n_constraints, n))
            b_active = np.zeros(n_constraints)

            if n_eq > 0:
                A_active[:n_eq] = A_eq
                b_active[:n_eq] = b_eq

            for i, idx in enumerate(active_set):
                A_active[n_eq + i] = A_ineq[idx]
                b_active[n_eq + i] = b_ineq[idx]

            # KKT 系统
            KKT = np.zeros((n + n_constraints, n + n_constraints))
            KKT[:n, :n] = H
            KKT[:n, n:] = A_active.T
            KKT[n:, :n] = A_active

            rhs = np.zeros(n + n_constraints)
            rhs[:n] = -c
            rhs[n:] = -b_active

            try:
                sol = np.linalg.solve(KKT, rhs)
            except np.linalg.LinAlgError:
                sol = np.linalg.lstsq(KKT, rhs, rcond=None)[0]

            d = sol[:n]
            lambdas = sol[n:]

        # 检查不等式约束
        if n_ineq > 0:
            violations = A_ineq @ d + b_ineq
            max_violation_idx = -1
            max_violation = 0

            for j in range(n_ineq):
                if j not in active_set and violations[j] > max_violation:
                    max_violation = violations[j]
                    max_violation_idx = j

            if max_violation > 1e-8:
                active_set.append(max_violation_idx)
                continue

        # 检查乘子符号
        if n_constraints > n_eq:
            ineq_lambdas = lambdas[n_eq:]
            min_lambda_idx = -1
            min_lambda = 0

            for i, lam in enumerate(ineq_lambdas):
                if lam < min_lambda:
                    min_lambda = lam
                    min_lambda_idx = i

            if min_lambda < -1e-8:
                active_set.pop(min_lambda_idx)
                continue

        break

    # 返回乘子
    lambda_eq = lambdas[:n_eq] if n_eq > 0 else np.array([])
    lambda_ineq = np.zeros(n_ineq)
    for i, idx in enumerate(active_set):
        lambda_ineq[idx] = lambdas[n_eq + i]

    return d, lambda_eq, lambda_ineq


def _merit_line_search(f: Callable, x: np.ndarray, d: np.ndarray,
                        eq_constraints: List[Callable],
                        ineq_constraints: List[Callable],
                        mu: float = 1.0) -> float:
    """使用 L1 精确罚函数的线搜索"""

    def merit(x, mu):
        val = f(x)
        for h in eq_constraints:
            val += mu * abs(h(x))
        for g in ineq_constraints:
            val += mu * max(0, g(x))
        return val

    # 自适应选择 mu
    grad_f = numerical_gradient(f, x)
    D_f = np.dot(grad_f, d)

    D_constraint = 0
    for h in eq_constraints:
        D_constraint -= abs(h(x))
    for g in ineq_constraints:
        if g(x) > 0:
            D_constraint -= g(x)

    if D_constraint < 0:
        mu_min = -D_f / (0.5 * D_constraint)
        mu = max(mu, mu_min + 0.1)

    # Armijo 回退
    alpha = 1.0
    c1 = 1e-4
    rho = 0.5

    merit_0 = merit(x, mu)
    grad_merit = D_f + mu * D_constraint

    for _ in range(50):
        if merit(x + alpha * d, mu) <= merit_0 + c1 * alpha * grad_merit:
            return alpha
        alpha *= rho

    return alpha


def sqp_trust_region(f: Callable, x0: np.ndarray,
                     eq_constraints: List[Callable] = None,
                     ineq_constraints: List[Callable] = None,
                     tol: float = 1e-8, max_iter: int = 100,
                     delta0: float = 1.0) -> Tuple[np.ndarray, float, dict]:
    """
    信赖域 SQP

    使用信赖域约束求解 QP 子问题。

    Args:
        f: 目标函数
        x0: 初始点
        eq_constraints: 等式约束列表
        ineq_constraints: 不等式约束列表
        tol: 收敛容差
        max_iter: 最大迭代次数
        delta0: 初始信赖域半径

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    n = len(x)
    delta = delta0

    if eq_constraints is None:
        eq_constraints = []
    if ineq_constraints is None:
        ineq_constraints = []

    n_eq = len(eq_constraints)
    n_ineq = len(ineq_constraints)

    B = np.eye(n)
    history = []

    for iteration in range(max_iter):
        g = numerical_gradient(f, x)

        # 约束值和梯度
        h_vals = np.array([h(x) for h in eq_constraints]) if n_eq > 0 else np.array([])
        g_vals = np.array([c(x) for c in ineq_constraints]) if n_ineq > 0 else np.array([])

        A_eq = np.zeros((n_eq, n)) if n_eq > 0 else np.zeros((0, n))
        A_ineq = np.zeros((n_ineq, n)) if n_ineq > 0 else np.zeros((0, n))

        for i, h in enumerate(eq_constraints):
            A_eq[i] = numerical_gradient(h, x)

        for j, c in enumerate(ineq_constraints):
            A_ineq[j] = numerical_gradient(c, x)

        # 检查收敛
        violation = _constraint_violation(x, eq_constraints, ineq_constraints)
        if np.linalg.norm(g) < tol and violation < tol:
            return x, f(x), {
                'iterations': iteration,
                'converged': True,
                'history': history
            }

        # 求解信赖域 QP
        d = _solve_trust_region_qp(B, g, A_eq, h_vals, A_ineq, g_vals, delta)

        # 计算实际减少和预测减少
        f_curr = f(x)
        f_new = f(x + d)

        pred = -np.dot(g, d) - 0.5 * np.dot(d, B @ d)
        actual = f_curr - f_new

        # 计算约束变化
        viol_curr = violation
        viol_new = _constraint_violation(x + d, eq_constraints, ineq_constraints)

        # 综合评价
        mu = 1.0
        merit_pred = pred + mu * (viol_curr - viol_new)
        merit_actual = (f_curr + mu * viol_curr) - (f_new + mu * viol_new)

        if merit_pred > 0:
            rho = merit_actual / merit_pred
        else:
            rho = 0

        # 更新信赖域
        if rho < 0.25:
            delta = 0.25 * delta
        elif rho > 0.75 and np.linalg.norm(d) >= 0.99 * delta:
            delta = min(2 * delta, 10.0)

        # 接受或拒绝步
        if rho > 0:
            # BFGS 更新
            x_new = x + d
            g_new = numerical_gradient(f, x_new)
            s = d
            y = g_new - g

            sy = np.dot(s, y)
            if sy > 1e-10:
                Bs = B @ s
                B = B - np.outer(Bs, Bs) / np.dot(s, Bs) + np.outer(y, y) / sy

            x = x_new

        history.append({
            'iteration': iteration,
            'x': x.copy(),
            'f': f(x),
            'delta': delta,
            'rho': rho
        })

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'history': history
    }


def _solve_trust_region_qp(H: np.ndarray, c: np.ndarray,
                            A_eq: np.ndarray, b_eq: np.ndarray,
                            A_ineq: np.ndarray, b_ineq: np.ndarray,
                            delta: float) -> np.ndarray:
    """求解带信赖域约束的 QP"""
    n = len(c)

    # 简化求解：使用 Cauchy 点加 Newton 点的组合
    # Cauchy 点
    g_norm = np.linalg.norm(c)
    if g_norm < 1e-15:
        return np.zeros(n)

    gHg = np.dot(c, H @ c)
    if gHg > 0:
        tau = min(g_norm ** 3 / (delta * gHg), 1.0)
    else:
        tau = 1.0

    d_cauchy = -tau * delta * c / g_norm

    # Newton 点
    try:
        d_newton = np.linalg.solve(H, -c)
    except np.linalg.LinAlgError:
        d_newton = d_cauchy

    # 如果 Newton 点在信赖域内且可行，使用它
    if np.linalg.norm(d_newton) <= delta:
        return d_newton
    else:
        # 在 Cauchy 和 Newton 之间找信赖域边界上的点
        return delta * d_newton / np.linalg.norm(d_newton)


# ==================== 第三部分：内点法 ====================

def primal_dual_interior_point(f: Callable, x0: np.ndarray,
                                ineq_constraints: List[Callable] = None,
                                eq_constraints: List[Callable] = None,
                                tol: float = 1e-8, max_iter: int = 100) -> Tuple[np.ndarray, float, dict]:
    """
    原始-对偶内点法

    求解：
    min f(x)
    s.t. g(x) ≤ 0
         h(x) = 0

    引入松弛变量 s：
    min f(x)
    s.t. g(x) + s = 0, s ≥ 0
         h(x) = 0

    Args:
        f: 目标函数
        x0: 初始点
        ineq_constraints: 不等式约束
        eq_constraints: 等式约束
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    n = len(x)

    if ineq_constraints is None:
        ineq_constraints = []
    if eq_constraints is None:
        eq_constraints = []

    n_ineq = len(ineq_constraints)
    n_eq = len(eq_constraints)

    # 初始化松弛变量和对偶变量
    s = np.ones(n_ineq)
    z = np.ones(n_ineq)  # 对应 s ≥ 0 的对偶变量
    y = np.zeros(n_eq)   # 等式约束对偶变量

    # 调整初始松弛变量
    for j in range(n_ineq):
        gj = ineq_constraints[j](x)
        s[j] = max(1.0, -gj + 1.0)

    mu = 0.1  # 障碍参数
    history = []

    for iteration in range(max_iter):
        # 计算函数值和梯度
        grad_f = numerical_gradient(f, x)

        # 约束值
        g_vals = np.array([g(x) for g in ineq_constraints]) if n_ineq > 0 else np.array([])
        h_vals = np.array([h(x) for h in eq_constraints]) if n_eq > 0 else np.array([])

        # 约束 Jacobian
        J_g = np.zeros((n_ineq, n))
        J_h = np.zeros((n_eq, n))

        for j, g in enumerate(ineq_constraints):
            J_g[j] = numerical_gradient(g, x)

        for i, h in enumerate(eq_constraints):
            J_h[i] = numerical_gradient(h, x)

        # KKT 残差
        r_L = grad_f + J_g.T @ z + J_h.T @ y if n_ineq > 0 else grad_f + J_h.T @ y
        r_g = g_vals + s if n_ineq > 0 else np.array([])
        r_h = h_vals if n_eq > 0 else np.array([])
        r_sz = s * z - mu if n_ineq > 0 else np.array([])

        # 检查收敛
        primal_feas = np.linalg.norm(np.concatenate([r_g, r_h])) if len(r_g) + len(r_h) > 0 else 0
        dual_feas = np.linalg.norm(r_L)
        comp_slack = np.sum(s * z) / n_ineq if n_ineq > 0 else 0

        if primal_feas < tol and dual_feas < tol and comp_slack < tol:
            return x, f(x), {
                'iterations': iteration,
                'converged': True,
                'history': history,
                'dual_variables': {'z': z, 'y': y}
            }

        # 构建 KKT 系统
        H = numerical_hessian(f, x)

        # 简化求解：使用正规方程
        if n_ineq > 0:
            Sigma = np.diag(z / s)
            H_bar = H + J_g.T @ Sigma @ J_g
        else:
            H_bar = H

        # KKT 矩阵
        n_vars = n + n_eq
        KKT = np.zeros((n_vars, n_vars))
        KKT[:n, :n] = H_bar
        if n_eq > 0:
            KKT[:n, n:] = J_h.T
            KKT[n:, :n] = J_h

        rhs = np.zeros(n_vars)
        if n_ineq > 0:
            r_L_bar = r_L + J_g.T @ (z / s * r_g - r_sz / s)
        else:
            r_L_bar = r_L
        rhs[:n] = -r_L_bar
        if n_eq > 0:
            rhs[n:] = -r_h

        try:
            sol = np.linalg.solve(KKT, rhs)
        except np.linalg.LinAlgError:
            sol = np.linalg.lstsq(KKT, rhs, rcond=None)[0]

        dx = sol[:n]
        dy = sol[n:] if n_eq > 0 else np.array([])

        if n_ineq > 0:
            ds = -r_g - J_g @ dx
            dz = -(r_sz + z * ds) / s
        else:
            ds = np.array([])
            dz = np.array([])

        # 步长选择（保持 s, z > 0）
        alpha_p = 1.0
        alpha_d = 1.0

        if n_ineq > 0:
            for j in range(n_ineq):
                if ds[j] < 0:
                    alpha_p = min(alpha_p, -0.995 * s[j] / ds[j])
                if dz[j] < 0:
                    alpha_d = min(alpha_d, -0.995 * z[j] / dz[j])

        # 更新变量
        x = x + alpha_p * dx
        if n_ineq > 0:
            s = s + alpha_p * ds
            z = z + alpha_d * dz
        if n_eq > 0:
            y = y + alpha_d * dy

        # 更新障碍参数
        if n_ineq > 0:
            mu = 0.1 * np.dot(s, z) / n_ineq

        history.append({
            'iteration': iteration,
            'x': x.copy(),
            'f': f(x),
            'mu': mu,
            'primal_feas': primal_feas,
            'dual_feas': dual_feas
        })

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'history': history
    }


def mehrotra_predictor_corrector(c: np.ndarray, A: np.ndarray, b: np.ndarray,
                                   tol: float = 1e-8, max_iter: int = 100) -> Tuple[np.ndarray, float, dict]:
    """
    Mehrotra 预测-校正内点法（用于线性规划）

    求解标准形式 LP：
    min c^T x
    s.t. Ax = b
         x ≥ 0

    Args:
        c: 目标函数系数
        A: 等式约束矩阵
        b: 等式约束右端
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (x_opt, obj_opt, info)
    """
    m, n = A.shape
    c = np.asarray(c, dtype=np.float64)
    b = np.asarray(b, dtype=np.float64)
    A = np.asarray(A, dtype=np.float64)

    # 初始化
    x = np.ones(n)
    s = np.ones(n)
    y = np.zeros(m)

    history = []

    for iteration in range(max_iter):
        # 残差
        r_b = A @ x - b
        r_c = A.T @ y + s - c
        r_xs = x * s

        mu = np.dot(x, s) / n

        # 检查收敛
        primal_feas = np.linalg.norm(r_b)
        dual_feas = np.linalg.norm(r_c)
        gap = mu

        if primal_feas < tol and dual_feas < tol and gap < tol:
            return x, np.dot(c, x), {
                'iterations': iteration,
                'converged': True,
                'history': history,
                'dual': {'y': y, 's': s}
            }

        # 预测步（仿射方向）
        X = np.diag(x)
        S = np.diag(s)
        X_inv = np.diag(1.0 / x)

        # 构建正规方程
        D = X @ np.linalg.inv(S)
        M = A @ D @ A.T

        try:
            L = np.linalg.cholesky(M)
        except np.linalg.LinAlgError:
            M = M + 1e-8 * np.eye(m)
            L = np.linalg.cholesky(M)

        # 预测方向
        r = -r_b + A @ D @ r_c - A @ X_inv @ r_xs

        dy_aff = np.linalg.solve(L, r)
        dy_aff = np.linalg.solve(L.T, dy_aff)
        ds_aff = -r_c - A.T @ dy_aff
        dx_aff = -X_inv @ (r_xs + X @ ds_aff)

        # 步长
        alpha_p_aff = 1.0
        alpha_d_aff = 1.0

        for i in range(n):
            if dx_aff[i] < 0:
                alpha_p_aff = min(alpha_p_aff, -x[i] / dx_aff[i])
            if ds_aff[i] < 0:
                alpha_d_aff = min(alpha_d_aff, -s[i] / ds_aff[i])

        alpha_p_aff = min(1.0, 0.9999 * alpha_p_aff)
        alpha_d_aff = min(1.0, 0.9999 * alpha_d_aff)

        # 仿射对偶间隙
        x_aff = x + alpha_p_aff * dx_aff
        s_aff = s + alpha_d_aff * ds_aff
        mu_aff = np.dot(x_aff, s_aff) / n

        # 中心化参数
        sigma = (mu_aff / mu) ** 3

        # 校正步
        r_xs_cc = r_xs + dx_aff * ds_aff - sigma * mu * np.ones(n)
        r = -r_b + A @ D @ r_c - A @ X_inv @ r_xs_cc

        dy = np.linalg.solve(L, r)
        dy = np.linalg.solve(L.T, dy)
        ds = -r_c - A.T @ dy
        dx = -X_inv @ (r_xs_cc + X @ ds)

        # 步长
        alpha_p = 1.0
        alpha_d = 1.0

        for i in range(n):
            if dx[i] < 0:
                alpha_p = min(alpha_p, -x[i] / dx[i])
            if ds[i] < 0:
                alpha_d = min(alpha_d, -s[i] / ds[i])

        alpha_p = min(1.0, 0.9999 * alpha_p)
        alpha_d = min(1.0, 0.9999 * alpha_d)

        # 更新
        x = x + alpha_p * dx
        y = y + alpha_d * dy
        s = s + alpha_d * ds

        history.append({
            'iteration': iteration,
            'obj': np.dot(c, x),
            'gap': mu,
            'primal_feas': primal_feas,
            'dual_feas': dual_feas
        })

    return x, np.dot(c, x), {
        'iterations': max_iter,
        'converged': False,
        'history': history
    }


# ==================== 第四部分：活跃集方法 ====================

def active_set_qp(H: np.ndarray, c: np.ndarray,
                   A_eq: np.ndarray = None, b_eq: np.ndarray = None,
                   A_ineq: np.ndarray = None, b_ineq: np.ndarray = None,
                   tol: float = 1e-8, max_iter: int = 1000) -> Tuple[np.ndarray, float, dict]:
    """
    活跃集法求解二次规划

    min  (1/2) x^T H x + c^T x
    s.t. A_eq x = b_eq
         A_ineq x ≤ b_ineq

    Args:
        H: Hessian 矩阵
        c: 线性项
        A_eq: 等式约束矩阵
        b_eq: 等式约束右端
        A_ineq: 不等式约束矩阵
        b_ineq: 不等式约束右端
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (x_opt, obj_opt, info)
    """
    n = len(c)
    H = np.asarray(H, dtype=np.float64)
    c = np.asarray(c, dtype=np.float64)

    if A_eq is None:
        A_eq = np.zeros((0, n))
        b_eq = np.zeros(0)
    else:
        A_eq = np.asarray(A_eq, dtype=np.float64)
        b_eq = np.asarray(b_eq, dtype=np.float64)

    if A_ineq is None:
        A_ineq = np.zeros((0, n))
        b_ineq = np.zeros(0)
    else:
        A_ineq = np.asarray(A_ineq, dtype=np.float64)
        b_ineq = np.asarray(b_ineq, dtype=np.float64)

    n_eq = len(b_eq)
    n_ineq = len(b_ineq)

    # 找可行初始点
    x = _find_feasible_point(A_eq, b_eq, A_ineq, b_ineq, n)

    # 确定初始活跃集（在边界上的约束）
    active_set = []
    for j in range(n_ineq):
        if abs(A_ineq[j] @ x - b_ineq[j]) < tol:
            active_set.append(j)

    for iteration in range(max_iter):
        # 构建工作约束
        n_active = len(active_set)
        A_work = np.zeros((n_eq + n_active, n))
        A_work[:n_eq] = A_eq

        for i, j in enumerate(active_set):
            A_work[n_eq + i] = A_ineq[j]

        # 求解等式约束 QP
        g = H @ x + c

        if n_eq + n_active == 0:
            # 无约束
            try:
                d = np.linalg.solve(H, -g)
            except np.linalg.LinAlgError:
                d = -g
            lambdas = np.array([])
        else:
            # KKT 系统
            KKT = np.zeros((n + n_eq + n_active, n + n_eq + n_active))
            KKT[:n, :n] = H
            KKT[:n, n:] = A_work.T
            KKT[n:, :n] = A_work

            rhs = np.zeros(n + n_eq + n_active)
            rhs[:n] = -g

            try:
                sol = np.linalg.solve(KKT, rhs)
            except np.linalg.LinAlgError:
                sol = np.linalg.lstsq(KKT, rhs, rcond=None)[0]

            d = sol[:n]
            lambdas = sol[n:]

        # 检查收敛
        if np.linalg.norm(d) < tol:
            # 检查乘子
            if n_active == 0:
                obj = 0.5 * np.dot(x, H @ x) + np.dot(c, x)
                return x, obj, {
                    'iterations': iteration,
                    'converged': True,
                    'active_set': active_set
                }

            # 检查不等式约束的乘子
            ineq_lambdas = lambdas[n_eq:]
            min_idx = np.argmin(ineq_lambdas)

            if ineq_lambdas[min_idx] >= -tol:
                obj = 0.5 * np.dot(x, H @ x) + np.dot(c, x)
                return x, obj, {
                    'iterations': iteration,
                    'converged': True,
                    'active_set': active_set,
                    'lambdas': lambdas
                }
            else:
                # 移除约束
                active_set.pop(min_idx)
                continue

        # 计算最大步长
        alpha = 1.0
        blocking_idx = -1

        for j in range(n_ineq):
            if j not in active_set:
                ad = A_ineq[j] @ d
                if ad > tol:
                    slack = b_ineq[j] - A_ineq[j] @ x
                    alpha_j = slack / ad
                    if alpha_j < alpha:
                        alpha = alpha_j
                        blocking_idx = j

        # 更新
        x = x + alpha * d

        if alpha < 1.0 and blocking_idx >= 0:
            active_set.append(blocking_idx)

    obj = 0.5 * np.dot(x, H @ x) + np.dot(c, x)
    return x, obj, {
        'iterations': max_iter,
        'converged': False,
        'active_set': active_set
    }


def _find_feasible_point(A_eq: np.ndarray, b_eq: np.ndarray,
                          A_ineq: np.ndarray, b_ineq: np.ndarray,
                          n: int) -> np.ndarray:
    """找一个可行点"""
    n_eq = len(b_eq)
    n_ineq = len(b_ineq)

    if n_eq == 0 and n_ineq == 0:
        return np.zeros(n)

    # 首先满足等式约束
    if n_eq > 0:
        x, _, _, _ = np.linalg.lstsq(A_eq, b_eq, rcond=None)
    else:
        x = np.zeros(n)

    # 调整以满足不等式约束
    max_iter = 100
    for _ in range(max_iter):
        violations = A_ineq @ x - b_ineq
        max_viol = np.max(violations)

        if max_viol <= 0:
            break

        # 找最大违反的约束
        j = np.argmax(violations)
        a_j = A_ineq[j]

        # 投影
        x = x - (violations[j] / (np.dot(a_j, a_j) + 1e-10)) * a_j

    return x


def gradient_projection(f: Callable, x0: np.ndarray,
                        lb: np.ndarray = None, ub: np.ndarray = None,
                        tol: float = 1e-8, max_iter: int = 1000,
                        lr: float = 0.01) -> Tuple[np.ndarray, float, dict]:
    """
    投影梯度法（边界约束）

    min f(x)
    s.t. lb ≤ x ≤ ub

    Args:
        f: 目标函数
        x0: 初始点
        lb: 下界
        ub: 上界
        tol: 收敛容差
        max_iter: 最大迭代次数
        lr: 学习率

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    n = len(x)

    if lb is None:
        lb = np.full(n, -np.inf)
    if ub is None:
        ub = np.full(n, np.inf)

    lb = np.asarray(lb, dtype=np.float64)
    ub = np.asarray(ub, dtype=np.float64)

    # 投影到可行域
    x = np.clip(x, lb, ub)

    history = []

    for iteration in range(max_iter):
        g = numerical_gradient(f, x)

        # 投影梯度
        x_trial = x - lr * g
        x_new = np.clip(x_trial, lb, ub)

        # 检查收敛（投影梯度范数）
        proj_grad = (x - x_new) / lr
        if np.linalg.norm(proj_grad) < tol:
            return x, f(x), {
                'iterations': iteration,
                'converged': True,
                'history': history
            }

        # Armijo 线搜索
        alpha = 1.0
        f_curr = f(x)

        for _ in range(50):
            x_new = np.clip(x - alpha * lr * g, lb, ub)
            if f(x_new) <= f_curr - 0.0001 * alpha * np.dot(g, x - x_new):
                break
            alpha *= 0.5

        x = x_new
        history.append({'iteration': iteration, 'f': f(x)})

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'history': history
    }


def spectral_projected_gradient(f: Callable, x0: np.ndarray,
                                 lb: np.ndarray = None, ub: np.ndarray = None,
                                 tol: float = 1e-8, max_iter: int = 1000) -> Tuple[np.ndarray, float, dict]:
    """
    谱投影梯度法（SPG）

    使用 Barzilai-Borwein 步长的投影梯度法。

    Args:
        f: 目标函数
        x0: 初始点
        lb: 下界
        ub: 上界
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    n = len(x)

    if lb is None:
        lb = np.full(n, -np.inf)
    if ub is None:
        ub = np.full(n, np.inf)

    lb = np.asarray(lb, dtype=np.float64)
    ub = np.asarray(ub, dtype=np.float64)

    x = np.clip(x, lb, ub)

    g = numerical_gradient(f, x)
    alpha = 1.0 / np.linalg.norm(g) if np.linalg.norm(g) > 1e-15 else 1.0

    history = []
    M = 10  # 非单调线搜索的历史长度
    f_history = [f(x)]

    for iteration in range(max_iter):
        # 计算投影梯度方向
        d = np.clip(x - alpha * g, lb, ub) - x

        # 检查收敛
        if np.linalg.norm(d) < tol:
            return x, f(x), {
                'iterations': iteration,
                'converged': True,
                'history': history
            }

        # 非单调线搜索
        f_max = max(f_history[-M:])
        sigma = 0.0001
        beta = 0.5

        t = 1.0
        for _ in range(50):
            x_new = x + t * d
            if f(x_new) <= f_max + sigma * t * np.dot(g, d):
                break
            t *= beta

        # Barzilai-Borwein 步长更新
        x_old = x.copy()
        g_old = g.copy()

        x = x + t * d
        g = numerical_gradient(f, x)

        s = x - x_old
        y = g - g_old

        sy = np.dot(s, y)
        ss = np.dot(s, s)

        if sy > 1e-10:
            alpha = ss / sy  # BB1 步长
        else:
            alpha = 1.0

        alpha = max(1e-10, min(1e10, alpha))

        f_history.append(f(x))
        history.append({'iteration': iteration, 'f': f(x), 'alpha': alpha})

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'history': history
    }


# ==================== 第五部分：边界约束优化 ====================

def lbfgsb(f: Callable, x0: np.ndarray,
           lb: np.ndarray = None, ub: np.ndarray = None,
           m: int = 10, tol: float = 1e-8,
           max_iter: int = 1000) -> Tuple[np.ndarray, float, dict]:
    """
    L-BFGS-B 算法（带边界约束的 L-BFGS）

    min f(x)
    s.t. lb ≤ x ≤ ub

    Args:
        f: 目标函数
        x0: 初始点
        lb: 下界
        ub: 上界
        m: L-BFGS 历史长度
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (x_opt, f_opt, info)
    """
    x = np.asarray(x0, dtype=np.float64).copy()
    n = len(x)

    if lb is None:
        lb = np.full(n, -np.inf)
    if ub is None:
        ub = np.full(n, np.inf)

    lb = np.asarray(lb, dtype=np.float64)
    ub = np.asarray(ub, dtype=np.float64)

    # 投影到可行域
    x = np.clip(x, lb, ub)

    # L-BFGS 历史
    s_list = []
    y_list = []
    rho_list = []

    g = numerical_gradient(f, x)
    history = []

    for iteration in range(max_iter):
        # 计算投影梯度并检查收敛
        proj_grad = _projected_gradient(x, g, lb, ub)
        if np.linalg.norm(proj_grad) < tol:
            return x, f(x), {
                'iterations': iteration,
                'converged': True,
                'history': history
            }

        # 确定自由变量和活跃变量
        free_vars = (x > lb + 1e-10) & (x < ub - 1e-10)
        active_lower = x <= lb + 1e-10
        active_upper = x >= ub - 1e-10

        # 对于边界上的变量，检查梯度方向
        for i in range(n):
            if active_lower[i] and g[i] < 0:
                free_vars[i] = True
                active_lower[i] = False
            if active_upper[i] and g[i] > 0:
                free_vars[i] = True
                active_upper[i] = False

        # L-BFGS 方向（只对自由变量）
        q = g.copy()

        # 两循环递归
        alpha_list = []
        for i in range(len(s_list) - 1, -1, -1):
            alpha_i = rho_list[i] * np.dot(s_list[i], q)
            alpha_list.append(alpha_i)
            q = q - alpha_i * y_list[i]

        alpha_list.reverse()

        # 初始 Hessian
        if len(s_list) > 0:
            sy = np.dot(s_list[-1], y_list[-1])
            yy = np.dot(y_list[-1], y_list[-1])
            gamma = sy / yy if yy > 1e-15 else 1.0
        else:
            gamma = 1.0

        r = gamma * q

        for i in range(len(s_list)):
            beta = rho_list[i] * np.dot(y_list[i], r)
            r = r + (alpha_list[i] - beta) * s_list[i]

        d = -r

        # 对活跃变量，限制方向
        for i in range(n):
            if active_lower[i] and d[i] < 0:
                d[i] = 0
            if active_upper[i] and d[i] > 0:
                d[i] = 0

        # 线搜索（保持在边界内）
        alpha = _bounded_line_search(f, x, d, g, lb, ub)

        # 更新
        x_new = np.clip(x + alpha * d, lb, ub)
        g_new = numerical_gradient(f, x_new)

        s = x_new - x
        y = g_new - g

        # L-BFGS 更新
        sy = np.dot(s, y)
        if sy > 1e-10:
            if len(s_list) >= m:
                s_list.pop(0)
                y_list.pop(0)
                rho_list.pop(0)

            s_list.append(s)
            y_list.append(y)
            rho_list.append(1.0 / sy)

        x = x_new
        g = g_new

        history.append({'iteration': iteration, 'f': f(x)})

    return x, f(x), {
        'iterations': max_iter,
        'converged': False,
        'history': history
    }


def _projected_gradient(x: np.ndarray, g: np.ndarray,
                         lb: np.ndarray, ub: np.ndarray) -> np.ndarray:
    """计算投影梯度"""
    proj_grad = np.zeros_like(g)

    for i in range(len(x)):
        if x[i] <= lb[i] + 1e-10:
            proj_grad[i] = min(0, g[i])
        elif x[i] >= ub[i] - 1e-10:
            proj_grad[i] = max(0, g[i])
        else:
            proj_grad[i] = g[i]

    return proj_grad


def _bounded_line_search(f: Callable, x: np.ndarray, d: np.ndarray,
                          g: np.ndarray, lb: np.ndarray, ub: np.ndarray) -> float:
    """边界约束下的线搜索"""
    # 计算最大步长
    alpha_max = np.inf

    for i in range(len(x)):
        if d[i] > 1e-10:
            alpha_max = min(alpha_max, (ub[i] - x[i]) / d[i])
        elif d[i] < -1e-10:
            alpha_max = min(alpha_max, (lb[i] - x[i]) / d[i])

    alpha_max = min(alpha_max, 1e10)

    # Armijo 回退
    alpha = min(1.0, 0.99 * alpha_max)
    c1 = 1e-4
    rho = 0.5

    f0 = f(x)
    slope = np.dot(g, d)

    for _ in range(50):
        x_new = np.clip(x + alpha * d, lb, ub)
        if f(x_new) <= f0 + c1 * alpha * slope:
            return alpha
        alpha *= rho

    return alpha


# ==================== 第六部分：线性/二次规划 ====================

def simplex_method(c: np.ndarray, A_ub: np.ndarray = None, b_ub: np.ndarray = None,
                    A_eq: np.ndarray = None, b_eq: np.ndarray = None,
                    bounds: List[Tuple[float, float]] = None,
                    max_iter: int = 1000) -> Tuple[np.ndarray, float, dict]:
    """
    单纯形法求解线性规划

    min c^T x
    s.t. A_ub x ≤ b_ub
         A_eq x = b_eq
         bounds

    Args:
        c: 目标函数系数
        A_ub: 不等式约束矩阵
        b_ub: 不等式约束右端
        A_eq: 等式约束矩阵
        b_eq: 等式约束右端
        bounds: 变量边界
        max_iter: 最大迭代次数

    Returns:
        (x_opt, obj_opt, info)
    """
    c = np.asarray(c, dtype=np.float64)
    n = len(c)

    # 转换为标准形式
    n_slack = 0
    if A_ub is not None:
        A_ub = np.asarray(A_ub, dtype=np.float64)
        b_ub = np.asarray(b_ub, dtype=np.float64)
        n_slack = len(b_ub)

    if A_eq is not None:
        A_eq = np.asarray(A_eq, dtype=np.float64)
        b_eq = np.asarray(b_eq, dtype=np.float64)

    # 构建标准形式矩阵
    n_total = n + n_slack

    A_std = np.zeros((0, n_total))
    b_std = np.array([])

    if A_ub is not None:
        slack = np.eye(n_slack)
        A_row = np.hstack([A_ub, slack])
        A_std = np.vstack([A_std, A_row]) if len(A_std) > 0 else A_row
        b_std = np.concatenate([b_std, b_ub])

    if A_eq is not None:
        A_row = np.hstack([A_eq, np.zeros((len(b_eq), n_slack))])
        A_std = np.vstack([A_std, A_row]) if len(A_std) > 0 else A_row
        b_std = np.concatenate([b_std, b_eq])

    if len(A_std) == 0:
        # 无约束
        if bounds is not None:
            x = np.array([b[0] if c[i] > 0 else b[1] for i, b in enumerate(bounds)])
        else:
            x = np.zeros(n)
        return x, np.dot(c, x), {'status': 'unbounded'}

    m = len(b_std)
    c_std = np.concatenate([c, np.zeros(n_slack)])

    # 两阶段单纯形法
    # 第一阶段：找可行基
    # 添加人工变量
    A_phase1 = np.hstack([A_std, np.eye(m)])
    c_phase1 = np.concatenate([np.zeros(n_total), np.ones(m)])

    # 初始基
    basic = list(range(n_total, n_total + m))
    x_phase1, obj_phase1, info = _simplex_tableau(A_phase1, b_std, c_phase1, basic, max_iter)

    if obj_phase1 > 1e-8:
        return np.zeros(n), np.inf, {'status': 'infeasible'}

    # 第二阶段
    basic = info['basic']
    # 移除人工变量
    basic = [b for b in basic if b < n_total]

    # 如果基变量不够，补充
    while len(basic) < m:
        for j in range(n_total):
            if j not in basic:
                basic.append(j)
                break

    x_opt, obj_opt, info = _simplex_tableau(A_std, b_std, c_std, basic[:m], max_iter)

    return x_opt[:n], obj_opt, info


def _simplex_tableau(A: np.ndarray, b: np.ndarray, c: np.ndarray,
                      basic: List[int], max_iter: int) -> Tuple[np.ndarray, float, dict]:
    """单纯形表"""
    m, n = A.shape
    x = np.zeros(n)
    reduced_costs = np.zeros(n)
    y = np.zeros(m)

    for iteration in range(max_iter):
        # 计算基矩阵
        B = A[:, basic]
        try:
            B_inv = np.linalg.inv(B)
        except np.linalg.LinAlgError:
            return np.zeros(n), np.inf, {
                'status': 'singular',
                'iterations': iteration,
                'basic': tuple(basic),
                'reduced_costs': reduced_costs.copy(),
            }

        # 基本解
        x_B = B_inv @ b
        x = np.zeros(n)
        for i, j in enumerate(basic):
            x[j] = x_B[i]

        # 对偶变量
        c_B = c[basic]
        y = c_B @ B_inv

        # 降低成本
        reduced_costs = c - y @ A

        # 检查最优性
        if np.all(reduced_costs >= -1e-10):
            obj = np.dot(c, x)
            return x, obj, {
                'status': 'optimal',
                'iterations': iteration,
                'basic': tuple(basic),
                'reduced_costs': reduced_costs.copy(),
                'dual_vars': np.asarray(y, dtype=np.float64).copy(),
            }

        # 选择入基变量
        entering = np.argmin(reduced_costs)

        # 计算方向
        d = B_inv @ A[:, entering]

        if np.all(d <= 1e-10):
            return x, -np.inf, {
                'status': 'unbounded',
                'iterations': iteration,
                'basic': tuple(basic),
                'reduced_costs': reduced_costs.copy(),
                'dual_vars': np.asarray(y, dtype=np.float64).copy(),
            }

        # 选择出基变量（最小比率检验）
        ratios = np.full(m, np.inf)
        for i in range(m):
            if d[i] > 1e-10:
                ratios[i] = x_B[i] / d[i]

        leaving_idx = np.argmin(ratios)

        # 更新基
        basic[leaving_idx] = entering

    return x, np.dot(c, x), {
        'status': 'max_iter',
        'iterations': max_iter,
        'basic': tuple(basic),
        'reduced_costs': reduced_costs.copy(),
        'dual_vars': np.asarray(y, dtype=np.float64).copy(),
    }


def quadratic_programming(H: np.ndarray, c: np.ndarray,
                           A_eq: np.ndarray = None, b_eq: np.ndarray = None,
                           A_ineq: np.ndarray = None, b_ineq: np.ndarray = None,
                           method: str = 'active_set',
                           tol: float = 1e-8) -> Tuple[np.ndarray, float, dict]:
    """
    二次规划统一接口

    min  (1/2) x^T H x + c^T x
    s.t. A_eq x = b_eq
         A_ineq x ≤ b_ineq

    Args:
        H: Hessian 矩阵
        c: 线性项
        A_eq: 等式约束矩阵
        b_eq: 等式约束右端
        A_ineq: 不等式约束矩阵
        b_ineq: 不等式约束右端
        method: 求解方法 ('active_set', 'interior_point')
        tol: 收敛容差

    Returns:
        (x_opt, obj_opt, info)
    """
    if method == 'active_set':
        return active_set_qp(H, c, A_eq, b_eq, A_ineq, b_ineq, tol)
    elif method == 'interior_point':
        # 转换为标准形式使用内点法
        n = len(c)

        def f(x):
            return 0.5 * np.dot(x, H @ x) + np.dot(c, x)

        eq_cons = []
        ineq_cons = []

        if A_eq is not None:
            for i in range(len(b_eq)):
                eq_cons.append(lambda x, i=i: A_eq[i] @ x - b_eq[i])

        if A_ineq is not None:
            for j in range(len(b_ineq)):
                ineq_cons.append(lambda x, j=j: A_ineq[j] @ x - b_ineq[j])

        x0 = np.zeros(n)
        return primal_dual_interior_point(f, x0, ineq_cons if ineq_cons else None,
                                          eq_cons if eq_cons else None, tol)
    else:
        raise ValueError(f"未知方法: {method}")


# ==================== 第七部分：高级接口 ====================

def fmincon(f: Callable, x0: np.ndarray,
            A_ineq: np.ndarray = None, b_ineq: np.ndarray = None,
            A_eq: np.ndarray = None, b_eq: np.ndarray = None,
            lb: np.ndarray = None, ub: np.ndarray = None,
            nonlinear_ineq: List[Callable] = None,
            nonlinear_eq: List[Callable] = None,
            method: str = 'sqp',
            tol: float = 1e-8, max_iter: int = 1000,
            **options) -> Tuple[np.ndarray, float, dict]:
    """
    通用约束优化接口（类似 MATLAB fmincon）

    min f(x)
    s.t. A_ineq x ≤ b_ineq
         A_eq x = b_eq
         lb ≤ x ≤ ub
         c(x) ≤ 0  (非线性不等式)
         ceq(x) = 0  (非线性等式)

    Args:
        f: 目标函数
        x0: 初始点
        A_ineq, b_ineq: 线性不等式约束
        A_eq, b_eq: 线性等式约束
        lb, ub: 变量边界
        nonlinear_ineq: 非线性不等式约束函数列表
        nonlinear_eq: 非线性等式约束函数列表
        method: 优化方法
            - 'sqp': 序列二次规划
            - 'interior-point': 内点法
            - 'penalty': 罚函数法
            - 'alm': 增广拉格朗日法
        tol: 收敛容差
        max_iter: 最大迭代次数
        **options: 方法特定选项

    Returns:
        (x_opt, f_opt, info)

    Examples:
        >>> f = lambda x: x[0]**2 + x[1]**2
        >>> A = np.array([[1, 1]])
        >>> b = np.array([1])
        >>> x_opt, f_opt, _ = fmincon(f, np.array([0.5, 0.5]), A_ineq=A, b_ineq=b)
    """
    x0 = np.asarray(x0, dtype=np.float64)
    n = len(x0)

    # 构建约束列表
    eq_constraints = []
    ineq_constraints = []

    # 线性等式约束
    if A_eq is not None:
        A_eq = np.asarray(A_eq, dtype=np.float64)
        b_eq = np.asarray(b_eq, dtype=np.float64)
        for i in range(len(b_eq)):
            eq_constraints.append(lambda x, i=i: A_eq[i] @ x - b_eq[i])

    # 线性不等式约束
    if A_ineq is not None:
        A_ineq = np.asarray(A_ineq, dtype=np.float64)
        b_ineq = np.asarray(b_ineq, dtype=np.float64)
        for j in range(len(b_ineq)):
            ineq_constraints.append(lambda x, j=j: A_ineq[j] @ x - b_ineq[j])

    # 边界约束
    if lb is not None:
        lb = np.asarray(lb, dtype=np.float64)
        for i in range(n):
            if np.isfinite(lb[i]):
                ineq_constraints.append(lambda x, i=i, lb=lb: lb[i] - x[i])

    if ub is not None:
        ub = np.asarray(ub, dtype=np.float64)
        for i in range(n):
            if np.isfinite(ub[i]):
                ineq_constraints.append(lambda x, i=i, ub=ub: x[i] - ub[i])

    # 非线性约束
    if nonlinear_eq is not None:
        eq_constraints.extend(nonlinear_eq)

    if nonlinear_ineq is not None:
        ineq_constraints.extend(nonlinear_ineq)

    # 选择方法
    method = method.lower()

    if method == 'sqp':
        return sqp_basic(f, x0, eq_constraints if eq_constraints else None,
                        ineq_constraints if ineq_constraints else None,
                        tol=tol, max_iter=max_iter)

    elif method == 'sqp-trust':
        return sqp_trust_region(f, x0, eq_constraints if eq_constraints else None,
                               ineq_constraints if ineq_constraints else None,
                               tol=tol, max_iter=max_iter)

    elif method == 'interior-point':
        return primal_dual_interior_point(f, x0,
                                          ineq_constraints if ineq_constraints else None,
                                          eq_constraints if eq_constraints else None,
                                          tol=tol, max_iter=max_iter)

    elif method == 'penalty':
        return exterior_penalty(f, x0, eq_constraints if eq_constraints else None,
                               ineq_constraints if ineq_constraints else None,
                               tol=tol, max_iter=max_iter)

    elif method == 'barrier':
        # 需要严格可行初始点
        return barrier_method(f, x0, ineq_constraints if ineq_constraints else None,
                             tol=tol, max_iter=max_iter)

    elif method == 'alm':
        return augmented_lagrangian(f, x0, eq_constraints if eq_constraints else None,
                                   ineq_constraints if ineq_constraints else None,
                                   tol=tol, max_iter=max_iter)

    else:
        raise ValueError(f"未知方法: {method}")


# ==================== 导出 ====================

__all__ = [
    # 罚函数方法
    'exterior_penalty', 'barrier_method', 'exact_penalty', 'augmented_lagrangian',

    # SQP 方法
    'sqp_basic', 'sqp_trust_region',

    # 内点法
    'primal_dual_interior_point', 'mehrotra_predictor_corrector',

    # 活跃集方法
    'active_set_qp', 'gradient_projection', 'spectral_projected_gradient',

    # 边界约束优化
    'lbfgsb',

    # 线性/二次规划
    'simplex_method', 'quadratic_programming',

    # 高级接口
    'fmincon',
]
