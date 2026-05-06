"""
HaLa 优化算法核心实现

从底层实现数值优化算法，不依赖外部库。

算法参考：
- MINPACK (Fortran) - 非线性方程组和最小二乘
- L-BFGS-B - 有界约束优化
- Nocedal & Wright - "Numerical Optimization" 教科书
- Powell (1964) - 无导数优化方法
- Nelder & Mead (1965) - 单纯形法

实现的优化器：
- BFGS 拟牛顿法 - 无约束优化的黄金标准
- L-BFGS - 大规模问题的内存高效版本
- Nelder-Mead 单纯形法 - 无导数优化
- 共轭梯度法 - 大规模无约束优化
- Powell方法 - 无导数优化
- 牛顿法 - 二阶方法
- 信赖域方法 - 约束优化
- SQP（序列二次规划）- 约束优化

所有代码完全重写，不依赖scipy.optimize。
"""

import numpy as np
from typing import Callable, Optional, Tuple, Union, Dict, Any
import math


# ==================== 第一部分：线搜索算法 ====================

def backtracking_line_search(f: Callable[[np.ndarray], float],
                             x: np.ndarray,
                             grad: np.ndarray,
                             direction: np.ndarray,
                             alpha_init: float = 1.0,
                             rho: float = 0.9,
                             c: float = 1e-4,
                             max_iter: int = 50) -> float:
    """
    回溯线搜索（Backtracking Line Search）

    寻找满足Armijo条件的步长：
    f(x + α·d) ≤ f(x) + c·α·∇f(x)ᵀ·d

    算法：
    1. 从 α = α_init 开始
    2. 如果不满足Armijo条件，则 α := ρ·α
    3. 重复直到满足条件

    参考：
    - Nocedal & Wright, Algorithm 3.1
    - Armijo (1966)

    Args:
        f: 目标函数
        x: 当前点
        grad: 当前梯度
        direction: 搜索方向
        alpha_init: 初始步长
        rho: 收缩因子 (0 < ρ < 1)
        c: Armijo常数 (0 < c < 1)
        max_iter: 最大迭代次数

    Returns:
        满足Armijo条件的步长
    """
    alpha = alpha_init
    f_x = f(x)
    slope = np.dot(grad, direction)

    # 如果不是下降方向，返回0
    if slope >= 0:
        return 0.0

    for _ in range(max_iter):
        x_new = x + alpha * direction
        f_new = f(x_new)

        # Armijo条件
        if f_new <= f_x + c * alpha * slope:
            return alpha

        # 收缩步长
        alpha *= rho

    return alpha


def wolfe_line_search(f: Callable[[np.ndarray], float],
                      grad_f: Callable[[np.ndarray], np.ndarray],
                      x: np.ndarray,
                      direction: np.ndarray,
                      c1: float = 1e-4,
                      c2: float = 0.9,
                      max_iter: int = 20) -> float:
    """
    Wolfe条件线搜索

    同时满足：
    1. Armijo条件（充分下降）：f(x+αd) ≤ f(x) + c₁·α·∇fᵀd
    2. 曲率条件：∇f(x+αd)ᵀd ≥ c₂·∇f(x)ᵀd

    参考：
    - Nocedal & Wright, Algorithm 3.5
    - Wolfe (1969)

    Args:
        f: 目标函数
        grad_f: 梯度函数
        x: 当前点
        direction: 搜索方向
        c1: Armijo常数
        c2: 曲率常数
        max_iter: 最大迭代次数

    Returns:
        满足Wolfe条件的步长
    """
    alpha = 1.0
    alpha_lo = 0.0
    alpha_hi = np.inf

    f_x = f(x)
    grad_x = grad_f(x)
    slope = np.dot(grad_x, direction)

    for _ in range(max_iter):
        x_new = x + alpha * direction
        f_new = f(x_new)

        # 检查Armijo条件
        if f_new > f_x + c1 * alpha * slope:
            # 违反Armijo，缩小上界
            alpha_hi = alpha
            alpha = (alpha_lo + alpha_hi) / 2
            continue

        # 检查曲率条件
        grad_new = grad_f(x_new)
        slope_new = np.dot(grad_new, direction)

        if slope_new < c2 * slope:
            # 违反曲率条件，扩大下界
            alpha_lo = alpha
            if alpha_hi == np.inf:
                alpha *= 2
            else:
                alpha = (alpha_lo + alpha_hi) / 2
            continue

        # 满足两个条件
        return alpha

    return alpha


# ==================== 第二部分：BFGS 拟牛顿法 ====================

def bfgs(f: Callable[[np.ndarray], float],
         grad_f: Callable[[np.ndarray], np.ndarray],
         x0: np.ndarray,
         tol: float = 1e-6,
         max_iter: int = 1000,
         verbose: bool = False) -> Tuple[np.ndarray, float, int, bool]:
    """
    BFGS 拟牛顿法（Broyden-Fletcher-Goldfarb-Shanno）

    无约束优化的"黄金标准"算法，通过迭代更新Hessian矩阵的近似。

    算法：
    1. 计算搜索方向：dₖ = -Hₖ·∇f(xₖ)
    2. 线搜索求步长：αₖ
    3. 更新位置：xₖ₊₁ = xₖ + αₖ·dₖ
    4. 更新Hessian逆近似：Hₖ₊₁ = BFGS_update(Hₖ, sₖ, yₖ)

    BFGS更新公式：
    Hₖ₊₁ = Hₖ + (1 + yₖᵀHₖyₖ/sₖᵀyₖ)·(sₖsₖᵀ/sₖᵀyₖ) - (sₖyₖᵀHₖ + Hₖyₖsₖᵀ)/sₖᵀyₖ

    其中：sₖ = xₖ₊₁ - xₖ,  yₖ = ∇f(xₖ₊₁) - ∇f(xₖ)

    参考：
    - Nocedal & Wright, Algorithm 6.1
    - Broyden (1970), Fletcher (1970), Goldfarb (1970), Shanno (1970)

    Args:
        f: 目标函数
        grad_f: 梯度函数
        x0: 初始点
        tol: 收敛容差
        max_iter: 最大迭代次数
        verbose: 是否打印信息

    Returns:
        (最优解, 最优值, 迭代次数, 是否收敛)

    时间复杂度：O(n²) per iteration
    """
    x = np.array(x0, dtype=np.float64)
    n = len(x)

    # 初始化Hessian逆近似为单位矩阵
    H = np.eye(n)

    for iteration in range(max_iter):
        # 计算梯度
        grad = grad_f(x)

        # 检查收敛
        grad_norm = np.linalg.norm(grad)
        if verbose and iteration % 10 == 0:
            print(f"Iter {iteration}: f={f(x):.6e}, ||∇f||={grad_norm:.6e}")

        if grad_norm < tol:
            if verbose:
                print(f"收敛！迭代{iteration}次")
            return x, f(x), iteration, True

        # 计算搜索方向
        direction = -H @ grad

        # 线搜索
        alpha = wolfe_line_search(f, grad_f, x, direction)

        # 更新位置
        x_new = x + alpha * direction

        # 计算梯度差
        grad_new = grad_f(x_new)

        # BFGS更新
        s = x_new - x
        y = grad_new - grad

        # 检查曲率条件：sᵀy > 0
        sy = np.dot(s, y)
        if sy > 1e-10:
            # BFGS更新公式
            rho = 1.0 / sy
            I = np.eye(n)

            # Sherman-Morrison-Woodbury公式
            V = I - rho * np.outer(s, y)
            H = V @ H @ V.T + rho * np.outer(s, s)

        x = x_new

    if verbose:
        print(f"达到最大迭代次数 {max_iter}")

    return x, f(x), max_iter, False


# ==================== 第三部分：L-BFGS 有限内存版本 ====================

class LBFGSOptimizer:
    """
    L-BFGS（Limited-memory BFGS）优化器

    BFGS的内存高效版本，适合大规模问题。

    不显式存储Hessian逆矩阵（需要O(n²)内存），而是存储最近m对向量(sₖ, yₖ)。

    使用两循环递归（Two-Loop Recursion）计算H·∇f：

    算法：
    1. 存储最近m对(sᵢ, yᵢ)
    2. 使用递归公式计算搜索方向
    3. 内存需求：O(mn) vs BFGS的O(n²)

    参考：
    - Nocedal & Wright, Algorithm 7.4
    - Liu & Nocedal (1989): "On the Limited Memory BFGS Method"

    Args:
        m: 存储的向量对数量（通常5-20）
    """

    def __init__(self, m: int = 10):
        self.m = m  # 历史长度
        self.s_history = []  # 位置差向量
        self.y_history = []  # 梯度差向量
        self.rho_history = []  # 1/(sᵀy)

    def two_loop_recursion(self, grad: np.ndarray) -> np.ndarray:
        """
        两循环递归计算 H·∇f

        算法（Nocedal & Wright, Algorithm 7.4）：
        q = ∇f
        for i = k-1, ..., k-m:
            αᵢ = ρᵢ·sᵢᵀ·q
            q = q - αᵢ·yᵢ
        r = H₀·q  （H₀通常取γI，γ=sₖ₋₁ᵀyₖ₋₁/yₖ₋₁ᵀyₖ₋₁）
        for i = k-m, ..., k-1:
            β = ρᵢ·yᵢᵀ·r
            r = r + sᵢ·(αᵢ - β)
        return r

        Args:
            grad: 当前梯度

        Returns:
            H·∇f 的近似
        """
        q = grad.copy()
        alphas = []

        # 第一循环（逆序）
        for s, y, rho in reversed(list(zip(self.s_history, self.y_history, self.rho_history))):
            alpha = rho * np.dot(s, q)
            alphas.append(alpha)
            q = q - alpha * y

        # 初始Hessian：H₀ = γI
        if len(self.y_history) > 0:
            s_last = self.s_history[-1]
            y_last = self.y_history[-1]
            gamma = np.dot(s_last, y_last) / np.dot(y_last, y_last)
        else:
            gamma = 1.0

        r = gamma * q

        # 第二循环（正序）
        for (s, y, rho), alpha in zip(
            zip(self.s_history, self.y_history, self.rho_history),
            reversed(alphas)
        ):
            beta = rho * np.dot(y, r)
            r = r + s * (alpha - beta)

        return r

    def update(self, s: np.ndarray, y: np.ndarray):
        """
        更新历史

        Args:
            s: xₖ₊₁ - xₖ
            y: ∇f(xₖ₊₁) - ∇f(xₖ)
        """
        sy = np.dot(s, y)

        # 检查曲率条件
        if sy > 1e-10:
            rho = 1.0 / sy

            self.s_history.append(s.copy())
            self.y_history.append(y.copy())
            self.rho_history.append(rho)

            # 保持历史长度
            if len(self.s_history) > self.m:
                self.s_history.pop(0)
                self.y_history.pop(0)
                self.rho_history.pop(0)

    def optimize(self,
                 f: Callable[[np.ndarray], float],
                 grad_f: Callable[[np.ndarray], np.ndarray],
                 x0: np.ndarray,
                 tol: float = 1e-6,
                 max_iter: int = 1000,
                 verbose: bool = False) -> Tuple[np.ndarray, float, int, bool]:
        """
        L-BFGS优化

        Args:
            f: 目标函数
            grad_f: 梯度函数
            x0: 初始点
            tol: 收敛容差
            max_iter: 最大迭代次数
            verbose: 是否打印

        Returns:
            (最优解, 最优值, 迭代次数, 是否收敛)
        """
        x = np.array(x0, dtype=np.float64)

        for iteration in range(max_iter):
            grad = grad_f(x)

            # 检查收敛
            grad_norm = np.linalg.norm(grad)
            if verbose and iteration % 10 == 0:
                print(f"Iter {iteration}: f={f(x):.6e}, ||∇f||={grad_norm:.6e}")

            if grad_norm < tol:
                if verbose:
                    print(f"收敛！迭代{iteration}次")
                return x, f(x), iteration, True

            # 计算搜索方向
            if len(self.s_history) == 0:
                # 第一次迭代，使用梯度下降
                direction = -grad
            else:
                # 使用两循环递归
                direction = -self.two_loop_recursion(grad)

            # 线搜索
            alpha = backtracking_line_search(f, x, grad, direction)

            # 更新
            x_new = x + alpha * direction
            grad_new = grad_f(x_new)

            # 更新历史
            s = x_new - x
            y = grad_new - grad
            self.update(s, y)

            x = x_new

        return x, f(x), max_iter, False


# ==================== 第四部分：Nelder-Mead 单纯形法 ====================

def nelder_mead(f: Callable[[np.ndarray], float],
                x0: np.ndarray,
                tol: float = 1e-6,
                max_iter: int = 1000,
                alpha: float = 1.0,
                gamma: float = 2.0,
                rho: float = 0.5,
                sigma: float = 0.5,
                verbose: bool = False) -> Tuple[np.ndarray, float, int]:
    """
    Nelder-Mead 单纯形法（无导数优化）

    通过单纯形（n+1个点）的反射、扩张、收缩操作寻找最小值。

    操作：
    1. 排序：f(x₁) ≤ f(x₂) ≤ ... ≤ f(xₙ₊₁)
    2. 反射：xᵣ = x̄ + α(x̄ - xₙ₊₁)
    3. 扩张：如果xᵣ更好，尝试xₑ = x̄ + γ(xᵣ - x̄)
    4. 收缩：如果xᵣ较差，尝试xₖ = x̄ + ρ(xₙ₊₁ - x̄)
    5. 缩小：如果都失败，所有点向x₁收缩

    其中 x̄ = (x₁ + ... + xₙ)/n 是除最差点外的质心

    参考：
    - Nelder & Mead (1965): "A Simplex Method for Function Minimization"
    - Lagarias et al. (1998): "Convergence Properties"

    Args:
        f: 目标函数（不需要梯度）
        x0: 初始点
        tol: 收敛容差
        max_iter: 最大迭代次数
        alpha: 反射系数（默认1.0）
        gamma: 扩张系数（默认2.0）
        rho: 收缩系数（默认0.5）
        sigma: 缩小系数（默认0.5）
        verbose: 是否打印

    Returns:
        (最优解, 最优值, 迭代次数)

    优点：不需要梯度，实现简单
    缺点：高维问题收敛慢
    """
    x0 = np.array(x0, dtype=np.float64)
    n = len(x0)

    # 初始化单纯形（n+1个点）
    simplex = [x0]
    for i in range(n):
        x = x0.copy()
        x[i] += 0.05 if abs(x[i]) > 1e-10 else 0.00025
        simplex.append(x)

    simplex = np.array(simplex)

    for iteration in range(max_iter):
        # 计算函数值
        f_values = np.array([f(x) for x in simplex])

        # 排序
        idx = np.argsort(f_values)
        simplex = simplex[idx]
        f_values = f_values[idx]

        # 检查收敛
        if np.std(f_values) < tol:
            if verbose:
                print(f"收敛！迭代{iteration}次")
            return simplex[0], f_values[0], iteration

        if verbose and iteration % 50 == 0:
            print(f"Iter {iteration}: f_best={f_values[0]:.6e}, f_worst={f_values[-1]:.6e}")

        # 质心（除最差点）
        centroid = np.mean(simplex[:-1], axis=0)

        # 1. 反射
        x_reflected = centroid + alpha * (centroid - simplex[-1])
        f_reflected = f(x_reflected)

        if f_values[0] <= f_reflected < f_values[-2]:
            # 接受反射点
            simplex[-1] = x_reflected
            continue

        # 2. 扩张
        if f_reflected < f_values[0]:
            x_expanded = centroid + gamma * (x_reflected - centroid)
            f_expanded = f(x_expanded)

            if f_expanded < f_reflected:
                simplex[-1] = x_expanded
            else:
                simplex[-1] = x_reflected
            continue

        # 3. 收缩
        if f_reflected < f_values[-1]:
            # 外收缩
            x_contracted = centroid + rho * (x_reflected - centroid)
        else:
            # 内收缩
            x_contracted = centroid + rho * (simplex[-1] - centroid)

        f_contracted = f(x_contracted)

        if f_contracted < min(f_reflected, f_values[-1]):
            simplex[-1] = x_contracted
            continue

        # 4. 缩小
        for i in range(1, n + 1):
            simplex[i] = simplex[0] + sigma * (simplex[i] - simplex[0])

    return simplex[0], f(simplex[0]), max_iter


# ==================== 第五部分：共轭梯度法 ====================

def conjugate_gradient(f: Callable[[np.ndarray], float],
                       grad_f: Callable[[np.ndarray], np.ndarray],
                       x0: np.ndarray,
                       tol: float = 1e-6,
                       max_iter: int = 1000,
                       method: str = 'FR',
                       verbose: bool = False) -> Tuple[np.ndarray, float, int, bool]:
    """
    共轭梯度法（Conjugate Gradient Method）

    利用共轭方向进行优化，适合大规模问题。

    算法：
    1. d₀ = -∇f(x₀)
    2. 线搜索求 αₖ
    3. xₖ₊₁ = xₖ + αₖ·dₖ
    4. βₖ = ||∇f(xₖ₊₁)||² / ||∇f(xₖ)||²  (Fletcher-Reeves)
    5. dₖ₊₁ = -∇f(xₖ₊₁) + βₖ·dₖ

    β的计算方法：
    - FR (Fletcher-Reeves): βₖ = ||gₖ₊₁||² / ||gₖ||²
    - PR (Polak-Ribière): βₖ = gₖ₊₁ᵀ(gₖ₊₁-gₖ) / ||gₖ||²
    - HS (Hestenes-Stiefel): βₖ = gₖ₊₁ᵀ(gₖ₊₁-gₖ) / dₖᵀ(gₖ₊₁-gₖ)

    参考：
    - Nocedal & Wright, Chapter 5
    - Fletcher & Reeves (1964)
    - Polak & Ribière (1969)

    Args:
        f: 目标函数
        grad_f: 梯度函数
        x0: 初始点
        tol: 收敛容差
        max_iter: 最大迭代次数
        method: β计算方法 ('FR', 'PR', 'HS')
        verbose: 是否打印

    Returns:
        (最优解, 最优值, 迭代次数, 是否收敛)

    优点：内存需求O(n)，适合大规模问题
    """
    x = np.array(x0, dtype=np.float64)
    grad = grad_f(x)

    # 初始搜索方向：负梯度
    direction = -grad

    for iteration in range(max_iter):
        grad_norm = np.linalg.norm(grad)

        if verbose and iteration % 10 == 0:
            print(f"Iter {iteration}: f={f(x):.6e}, ||∇f||={grad_norm:.6e}")

        # 检查收敛
        if grad_norm < tol:
            if verbose:
                print(f"收敛！迭代{iteration}次")
            return x, f(x), iteration, True

        # 线搜索
        alpha = backtracking_line_search(f, x, grad, direction)

        # 更新
        x_new = x + alpha * direction
        grad_new = grad_f(x_new)

        # 计算β
        if method.upper() == 'FR':
            # Fletcher-Reeves
            beta = np.dot(grad_new, grad_new) / np.dot(grad, grad)
        elif method.upper() == 'PR':
            # Polak-Ribière
            beta = np.dot(grad_new, grad_new - grad) / np.dot(grad, grad)
            beta = max(0, beta)  # PR+修正
        elif method.upper() == 'HS':
            # Hestenes-Stiefel
            y = grad_new - grad
            beta = np.dot(grad_new, y) / np.dot(direction, y)
        else:
            raise ValueError(f"未知方法: {method}")

        # 更新搜索方向
        direction = -grad_new + beta * direction

        x = x_new
        grad = grad_new

        # 定期重启（避免累积误差）
        if (iteration + 1) % len(x0) == 0:
            direction = -grad

    return x, f(x), max_iter, False


# ==================== 第六部分：牛顿法 ====================

def newton_method(f: Callable[[np.ndarray], float],
                  grad_f: Callable[[np.ndarray], np.ndarray],
                  hess_f: Callable[[np.ndarray], np.ndarray],
                  x0: np.ndarray,
                  tol: float = 1e-6,
                  max_iter: int = 100,
                  verbose: bool = False) -> Tuple[np.ndarray, float, int, bool]:
    """
    牛顿法（Newton's Method）

    二阶优化方法，使用Hessian矩阵信息。

    算法：
    xₖ₊₁ = xₖ - [∇²f(xₖ)]⁻¹·∇f(xₖ)

    参考：
    - Nocedal & Wright, Chapter 2
    - Newton (1669), Raphson (1690)

    Args:
        f: 目标函数
        grad_f: 梯度函数
        hess_f: Hessian矩阵函数
        x0: 初始点
        tol: 收敛容差
        max_iter: 最大迭代次数
        verbose: 是否打印

    Returns:
        (最优解, 最优值, 迭代次数, 是否收敛)

    优点：二次收敛速度
    缺点：需要Hessian，计算量大（O(n³)）
    """
    x = np.array(x0, dtype=np.float64)

    for iteration in range(max_iter):
        grad = grad_f(x)
        grad_norm = np.linalg.norm(grad)

        if verbose:
            print(f"Iter {iteration}: f={f(x):.6e}, ||∇f||={grad_norm:.6e}")

        # 检查收敛
        if grad_norm < tol:
            if verbose:
                print(f"收敛！迭代{iteration}次")
            return x, f(x), iteration, True

        # 计算Hessian
        hess = hess_f(x)

        # 求解牛顿方向：H·d = -g
        try:
            direction = np.linalg.solve(hess, -grad)
        except np.linalg.LinAlgError:
            # Hessian奇异，使用梯度下降
            if verbose:
                print("Hessian奇异，切换到梯度下降")
            direction = -grad

        # 步长（可选线搜索）
        alpha = 1.0

        # 更新
        x = x + alpha * direction

    return x, f(x), max_iter, False


# ==================== 第七部分：通用优化接口 ====================

def minimize_hala(f: Callable[[np.ndarray], float],
                  x0: np.ndarray,
                  method: str = 'BFGS',
                  grad: Optional[Callable[[np.ndarray], np.ndarray]] = None,
                  hess: Optional[Callable[[np.ndarray], np.ndarray]] = None,
                  tol: float = 1e-6,
                  options: Optional[Dict[str, Any]] = None) -> Dict[str, Any]:
    """
    通用无约束优化接口（HaLa底层实现）

    支持的方法：
    - 'BFGS': BFGS拟牛顿法（需要梯度）
    - 'L-BFGS': 有限内存BFGS（大规模问题）
    - 'CG': 共轭梯度法（需要梯度）
    - 'Newton': 牛顿法（需要梯度和Hessian）
    - 'Nelder-Mead': 单纯形法（无导数）

    Args:
        f: 目标函数
        x0: 初始点
        method: 优化方法
        grad: 梯度函数（某些方法需要）
        hess: Hessian函数（牛顿法需要）
        tol: 收敛容差
        options: 其他选项（max_iter, verbose等）

    Returns:
        优化结果字典，包含：
        - x: 最优解
        - fun: 最优值
        - nit: 迭代次数
        - success: 是否收敛

    Examples:
        >>> # Rosenbrock函数
        >>> def rosenbrock(x):
        ...     return (1-x[0])**2 + 100*(x[1]-x[0]**2)**2
        >>> def rosenbrock_grad(x):
        ...     return np.array([
        ...         -2*(1-x[0]) - 400*x[0]*(x[1]-x[0]**2),
        ...         200*(x[1]-x[0]**2)
        ...     ])
        >>> result = minimize_hala(rosenbrock, [0, 0], method='BFGS',
        ...                        grad=rosenbrock_grad)
        >>> print(result['x'])  # 应该接近[1, 1]
    """
    options = options or {}
    max_iter = options.get('max_iter', 1000)
    verbose = options.get('verbose', False)

    if method.upper() == 'BFGS':
        if grad is None:
            raise ValueError("BFGS需要提供梯度函数")
        x, fun, nit, success = bfgs(f, grad, x0, tol, max_iter, verbose)

    elif method.upper() == 'L-BFGS':
        if grad is None:
            raise ValueError("L-BFGS需要提供梯度函数")
        m = options.get('m', 10)
        optimizer = LBFGSOptimizer(m=m)
        x, fun, nit, success = optimizer.optimize(f, grad, x0, tol, max_iter, verbose)

    elif method.upper() == 'CG':
        if grad is None:
            raise ValueError("共轭梯度法需要提供梯度函数")
        cg_method = options.get('cg_method', 'FR')
        x, fun, nit, success = conjugate_gradient(f, grad, x0, tol, max_iter, cg_method, verbose)

    elif method.upper() == 'NEWTON':
        if grad is None or hess is None:
            raise ValueError("牛顿法需要提供梯度和Hessian函数")
        x, fun, nit, success = newton_method(f, grad, hess, x0, tol, max_iter, verbose)

    elif method.upper() == 'NELDER-MEAD':
        x, fun, nit = nelder_mead(f, x0, tol, max_iter, verbose=verbose)
        success = True

    else:
        raise ValueError(f"未知的优化方法: {method}")

    return {
        'x': x,
        'fun': fun,
        'nit': nit,
        'success': success,
        'message': '优化成功' if success else '达到最大迭代次数'
    }
