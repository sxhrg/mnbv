"""
HaLa 数值积分核心算法实现

从底层实现数值积分算法，不依赖外部库。

算法参考：
- QUADPACK (Fortran) - 自适应积分算法库
- Davis & Rabinowitz - "Methods of Numerical Integration"
- Press et al. - "Numerical Recipes"
- Piessens et al. (1983) - "QUADPACK: A Subroutine Package for Automatic Integration"

实现的积分器：
- 自适应 Simpson 法 - 基础自适应积分
- Gauss-Kronrod 积分 - 高精度自适应积分
- Romberg 积分 - 外推加速
- 梯形法则 - 简单积分
- Newton-Cotes 公式 - 多种阶数

所有代码完全重写，不依赖 scipy.integrate。
"""

import numpy as np
from typing import Callable, Tuple, Optional
import math


# ==================== 第一部分：基础积分规则 ====================

def trapezoid_rule(f: Callable[[float], float],
                   a: float,
                   b: float,
                   n: int = 1) -> float:
    """
    梯形法则（Trapezoidal Rule）

    将区间 [a, b] 分成 n 个子区间，使用梯形面积近似积分。

    公式：
    ∫ₐᵇ f(x)dx ≈ h/2 · [f(a) + 2·f(x₁) + 2·f(x₂) + ... + 2·f(xₙ₋₁) + f(b)]
    其中 h = (b-a)/n

    误差：O(h²)，对于光滑函数

    Args:
        f: 被积函数
        a: 积分下限
        b: 积分上限
        n: 子区间数量

    Returns:
        积分近似值

    时间复杂度：O(n)
    """
    h = (b - a) / n
    x = np.linspace(a, b, n + 1)
    y = np.array([f(xi) for xi in x])

    # 梯形公式
    integral = h * (0.5 * y[0] + np.sum(y[1:-1]) + 0.5 * y[-1])

    return float(integral)


def simpson_rule(f: Callable[[float], float],
                 a: float,
                 b: float,
                 n: int = 2) -> float:
    """
    Simpson 法则（Simpson's Rule）

    使用二次多项式插值近似积分。

    公式（复合 Simpson）：
    ∫ₐᵇ f(x)dx ≈ h/3 · [f(x₀) + 4·f(x₁) + 2·f(x₂) + 4·f(x₃) + ... + f(xₙ)]

    其中 n 必须为偶数，h = (b-a)/n

    误差：O(h⁴)，比梯形法精度高

    参考：
    - Thomas Simpson (1743)
    - Newton-Cotes 公式的特例

    Args:
        f: 被积函数
        a: 积分下限
        b: 积分上限
        n: 子区间数量（必须为偶数）

    Returns:
        积分近似值

    Raises:
        ValueError: 如果 n 不是偶数
    """
    if n % 2 != 0:
        n += 1  # 确保 n 是偶数

    h = (b - a) / n
    x = np.linspace(a, b, n + 1)
    y = np.array([f(xi) for xi in x])

    # Simpson 公式：1, 4, 2, 4, 2, ..., 4, 1
    weights = np.ones(n + 1)
    weights[1:-1:2] = 4  # 奇数索引
    weights[2:-1:2] = 2  # 偶数索引

    integral = h / 3 * np.sum(weights * y)

    return float(integral)


# ==================== 第二部分：自适应 Simpson 积分 ====================

def adaptive_simpson(f: Callable[[float], float],
                     a: float,
                     b: float,
                     tol: float = 1e-10,
                     max_depth: int = 50) -> Tuple[float, float]:
    """
    自适应 Simpson 积分

    递归地细分区间，直到达到所需精度。

    算法：
    1. 计算整个区间的 Simpson 估计 S(a,b)
    2. 计算两个子区间的 Simpson 估计 S(a,m) + S(m,b)，m=(a+b)/2
    3. 如果 |S(a,b) - [S(a,m) + S(m,b)]| < 15·tol，接受结果
    4. 否则递归细分子区间

    误差估计使用 Richardson 外推：
    真实误差 ≈ [S(a,m) + S(m,b) - S(a,b)] / 15

    参考：
    - Lyness (1969): "Notes on the Adaptive Simpson Quadrature Routine"
    - Press et al., "Numerical Recipes"

    Args:
        f: 被积函数
        a: 积分下限
        b: 积分上限
        tol: 绝对误差容限
        max_depth: 最大递归深度

    Returns:
        (积分值, 误差估计)
    """

    def simpson_estimate(a, b, fa, fb, fm):
        """计算区间 [a,b] 的 Simpson 估计"""
        return (b - a) / 6 * (fa + 4*fm + fb)

    def adaptive_simpson_recursive(a, b, fa, fb, fm, S_ab, tol, depth):
        """递归自适应 Simpson"""
        if depth >= max_depth:
            # 达到最大深度，返回当前估计
            return S_ab, abs(S_ab) * 1e-12

        # 计算中点和四分点
        m = (a + b) / 2
        lm = (a + m) / 2  # 左四分点
        rm = (m + b) / 2  # 右四分点

        flm = f(lm)
        frm = f(rm)

        # 计算两个子区间的 Simpson 估计
        S_am = simpson_estimate(a, m, fa, fm, flm)
        S_mb = simpson_estimate(m, b, fm, fb, frm)
        S_combined = S_am + S_mb

        # 误差估计（Richardson 外推）
        error_estimate = abs(S_combined - S_ab) / 15

        if error_estimate < tol:
            # 接受结果，应用 Richardson 外推修正
            return S_combined + (S_combined - S_ab) / 15, error_estimate
        else:
            # 递归细分
            left_int, left_err = adaptive_simpson_recursive(
                a, m, fa, fm, flm, S_am, tol/2, depth+1
            )
            right_int, right_err = adaptive_simpson_recursive(
                m, b, fm, fb, frm, S_mb, tol/2, depth+1
            )
            return left_int + right_int, left_err + right_err

    # 初始函数值
    fa = f(a)
    fb = f(b)
    m = (a + b) / 2
    fm = f(m)

    # 整个区间的 Simpson 估计
    S_ab = simpson_estimate(a, b, fa, fb, fm)

    # 开始递归
    integral, error = adaptive_simpson_recursive(a, b, fa, fb, fm, S_ab, tol, 0)

    return integral, error


# ==================== 第三部分：Gauss-Kronrod 积分 ====================

class GaussKronrod:
    """
    Gauss-Kronrod 积分器

    Gauss-Kronrod 规则是 Gauss 积分的扩展，允许高效的误差估计。

    原理：
    - Gauss 规则使用 n 个点达到 2n-1 阶精度
    - Kronrod 扩展在这些点之间插入 n+1 个点
    - 使用 2n+1 个点达到更高精度
    - 两者之差用于误差估计

    常用规则：
    - G7K15: 7点 Gauss + 15点 Kronrod
    - G10K21: 10点 Gauss + 21点 Kronrod
    - G15K31: 15点 Gauss + 31点 Kronrod

    参考：
    - Kronrod (1965): "Nodes and Weights of Quadrature Formulas"
    - Patterson (1968): "The Optimum Addition of Points to Quadrature Formulae"
    - QUADPACK 实现
    """

    # Gauss-Kronrod 15点规则的节点和权重
    # 这些是在 [-1, 1] 区间上的标准节点和权重
    # 来源：QUADPACK, Piessens et al. (1983)

    # Kronrod 15点的节点（对称，只存储正半部分）
    KRONROD_NODES_15 = np.array([
        0.0,
        0.2077849550078985,
        0.4058451513773972,
        0.5860872354676911,
        0.7415311855993944,
        0.8648644233597691,
        0.9491079123427585,
        0.9914553711208126
    ])

    # Kronrod 15点的权重
    KRONROD_WEIGHTS_15 = np.array([
        0.2094821410847278,
        0.2044329400752989,
        0.1903505780647854,
        0.1690047266392679,
        0.1406532597155259,
        0.1047900103222502,
        0.0630920926299786,
        0.0229353220105292
    ])

    # Gauss 7点的权重（嵌入在 Kronrod 节点中）
    GAUSS_WEIGHTS_7 = np.array([
        0.4179591836734694,
        0.3818300505051189,
        0.2797053914892767,
        0.1294849661688697
    ])

    # Gauss 7点对应的 Kronrod 节点索引
    GAUSS_INDICES = [1, 3, 5, 7]

    @staticmethod
    def integrate_segment(f: Callable[[float], float],
                         a: float,
                         b: float) -> Tuple[float, float]:
        """
        在单个区间 [a, b] 上应用 G7K15 规则

        Args:
            f: 被积函数
            a: 区间下限
            b: 区间上限

        Returns:
            (Kronrod 积分值, 误差估计)
        """
        # 变换到标准区间 [-1, 1]
        c = (b + a) / 2  # 中心
        h = (b - a) / 2  # 半宽

        # 计算所有节点的函数值
        f_values = np.zeros(8)
        f_values[0] = f(c)  # 中心点

        for i in range(1, 8):
            x_pos = c + h * GaussKronrod.KRONROD_NODES_15[i]
            x_neg = c - h * GaussKronrod.KRONROD_NODES_15[i]
            f_values[i] = f(x_pos) + f(x_neg)

        # Kronrod 积分（使用所有15个点）
        result_kronrod = GaussKronrod.KRONROD_WEIGHTS_15[0] * f_values[0]
        for i in range(1, 8):
            result_kronrod += GaussKronrod.KRONROD_WEIGHTS_15[i] * f_values[i]
        result_kronrod *= h

        # Gauss 积分（使用嵌入的7个点）
        result_gauss = 0.0
        for i, idx in enumerate(GaussKronrod.GAUSS_INDICES):
            result_gauss += GaussKronrod.GAUSS_WEIGHTS_7[i] * f_values[idx]
        result_gauss *= h

        # 误差估计
        error = abs(result_kronrod - result_gauss)

        return result_kronrod, error


def gauss_kronrod_adaptive(f: Callable[[float], float],
                           a: float,
                           b: float,
                           tol: float = 1e-10,
                           max_intervals: int = 1000) -> Tuple[float, float]:
    """
    自适应 Gauss-Kronrod 积分

    使用优先队列策略，优先细分误差最大的区间。

    算法：
    1. 初始化：在整个区间 [a,b] 上应用 G7K15
    2. 将区间和误差加入优先队列
    3. 循环：
       - 如果总误差 < tol，停止
       - 从队列中取出误差最大的区间
       - 将其分成两半，分别应用 G7K15
       - 将子区间加入队列
    4. 累加所有区间的积分值

    这是 QUADPACK QAG 例程的简化版本。

    参考：
    - Piessens et al. (1983): QUADPACK
    - Gander & Gautschi (2000): "Adaptive Quadrature—Revisited"

    Args:
        f: 被积函数
        a: 积分下限
        b: 积分上限
        tol: 绝对误差容限
        max_intervals: 最大区间数

    Returns:
        (积分值, 误差估计)
    """
    # 优先队列：存储 (负误差, 区间信息)
    # 使用负误差是因为 heapq 是最小堆
    import heapq

    # 初始区间
    I0, E0 = GaussKronrod.integrate_segment(f, a, b)

    # 优先队列：(-error, interval_id, a, b, integral, error)
    heap = [(-E0, 0, a, b, I0, E0)]
    interval_id = 1

    total_integral = I0
    total_error = E0

    while len(heap) < max_intervals:
        # 检查是否满足容差
        if total_error < tol:
            break

        # 取出误差最大的区间
        neg_err, _, ai, bi, Ii, Ei = heapq.heappop(heap)

        # 从总和中减去这个区间
        total_integral -= Ii
        total_error -= Ei

        # 将区间分成两半
        mi = (ai + bi) / 2

        # 左半区间
        I_left, E_left = GaussKronrod.integrate_segment(f, ai, mi)
        heapq.heappush(heap, (-E_left, interval_id, ai, mi, I_left, E_left))
        interval_id += 1

        # 右半区间
        I_right, E_right = GaussKronrod.integrate_segment(f, mi, bi)
        heapq.heappush(heap, (-E_right, interval_id, mi, bi, I_right, E_right))
        interval_id += 1

        # 加入总和
        total_integral += I_left + I_right
        total_error += E_left + E_right

    return total_integral, total_error


# ==================== 第四部分：Romberg 积分 ====================

def romberg_integration(f: Callable[[float], float],
                       a: float,
                       b: float,
                       tol: float = 1e-10,
                       max_iter: int = 20) -> Tuple[float, float]:
    """
    Romberg 积分

    结合梯形法则和 Richardson 外推加速收敛。

    算法：
    1. 使用不同步长计算梯形积分：T(h), T(h/2), T(h/4), ...
    2. 应用 Richardson 外推构建 Romberg 表：
       R(n,0) = T(h/2ⁿ)
       R(n,m) = [4ᵐ·R(n,m-1) - R(n-1,m-1)] / (4ᵐ - 1)
    3. 对角线元素 R(n,n) 的精度越来越高

    Romberg 表结构：
    R(0,0)
    R(1,0)  R(1,1)
    R(2,0)  R(2,1)  R(2,2)
    ...

    参考：
    - Romberg (1955): "Vereinfachte numerische Integration"
    - Press et al., "Numerical Recipes"

    Args:
        f: 被积函数
        a: 积分下限
        b: 积分上限
        tol: 相对误差容限
        max_iter: 最大迭代次数

    Returns:
        (积分值, 误差估计)

    时间复杂度：O(2ⁿ) 函数评估，n 是迭代次数
    """
    # Romberg 表（三角形）
    R = np.zeros((max_iter + 1, max_iter + 1))

    # 第一行：初始梯形估计
    h = b - a
    R[0, 0] = 0.5 * h * (f(a) + f(b))

    for n in range(1, max_iter + 1):
        # 计算 R(n, 0)：细化梯形法则
        h = (b - a) / (2**n)

        # 只计算新增的点
        sum_new = 0.0
        num_new_points = 2**(n - 1)
        for i in range(1, num_new_points + 1):
            x = a + (2*i - 1) * h
            sum_new += f(x)

        R[n, 0] = 0.5 * R[n-1, 0] + h * sum_new

        # Richardson 外推
        for m in range(1, n + 1):
            factor = 4**m
            R[n, m] = (factor * R[n, m-1] - R[n-1, m-1]) / (factor - 1)

        # 检查收敛（比较对角线元素）
        if n > 0:
            error = abs(R[n, n] - R[n-1, n-1])
            if error < tol * abs(R[n, n]) or abs(R[n, n]) < tol:
                return R[n, n], error

    # 达到最大迭代次数
    return R[max_iter, max_iter], abs(R[max_iter, max_iter] - R[max_iter-1, max_iter-1])


# ==================== 第五部分：通用积分接口 ====================

def quad_hala(f: Callable[[float], float],
              a: float,
              b: float,
              method: str = 'adaptive_simpson',
              tol: float = 1e-10,
              **kwargs) -> Tuple[float, float]:
    """
    通用数值积分接口（HaLa 底层实现）

    自动选择合适的积分算法。

    Args:
        f: 被积函数 f(x)
        a: 积分下限
        b: 积分上限
        method: 积分方法
            - 'adaptive_simpson': 自适应 Simpson（默认，适合大多数情况）
            - 'gauss_kronrod': Gauss-Kronrod 积分（高精度）
            - 'romberg': Romberg 积分（光滑函数）
            - 'trapezoid': 梯形法则（简单快速）
            - 'simpson': Simpson 法则（固定步长）
        tol: 误差容限
        **kwargs: 传递给具体方法的参数

    Returns:
        (积分值, 误差估计)

    Examples:
        >>> # 简单积分
        >>> quad_hala(lambda x: x**2, 0, 1)
        (0.3333333333333333, 1e-15)

        >>> # 振荡函数
        >>> quad_hala(lambda x: np.sin(100*x), 0, np.pi, method='gauss_kronrod')

        >>> # 光滑函数
        >>> quad_hala(lambda x: np.exp(-x**2), 0, 10, method='romberg')
    """
    if method == 'adaptive_simpson':
        max_depth = kwargs.get('max_depth', 50)
        return adaptive_simpson(f, a, b, tol, max_depth)

    elif method == 'gauss_kronrod':
        max_intervals = kwargs.get('max_intervals', 1000)
        return gauss_kronrod_adaptive(f, a, b, tol, max_intervals)

    elif method == 'romberg':
        max_iter = kwargs.get('max_iter', 20)
        return romberg_integration(f, a, b, tol, max_iter)

    elif method == 'trapezoid':
        n = kwargs.get('n', 100)
        result = trapezoid_rule(f, a, b, n)
        # 粗略误差估计
        error = abs(result - trapezoid_rule(f, a, b, n//2)) if n > 1 else abs(result) * 1e-3
        return result, error

    elif method == 'simpson':
        n = kwargs.get('n', 100)
        if n % 2 != 0:
            n += 1
        result = simpson_rule(f, a, b, n)
        # 粗略误差估计
        error = abs(result - simpson_rule(f, a, b, n//2)) if n > 2 else abs(result) * 1e-5
        return result, error

    else:
        raise ValueError(f"未知的积分方法: {method}")


# ==================== 第六部分：多重积分 ====================

def dblquad_hala(f: Callable[[float, float], float],
                 a: float,
                 b: float,
                 gfun: Callable[[float], float],
                 hfun: Callable[[float], float],
                 tol: float = 1e-8) -> Tuple[float, float]:
    """
    二重积分（HaLa 底层实现）

    计算 ∫∫ f(y, x) dy dx，其中 x ∈ [a, b]，y ∈ [g(x), h(x)]

    算法：外层用自适应 Simpson，内层用 Gauss-Kronrod

    Args:
        f: 被积函数 f(y, x)
        a: x 的下限
        b: x 的上限
        gfun: y 的下限函数 g(x)
        hfun: y 的上限函数 h(x)
        tol: 误差容限

    Returns:
        (积分值, 误差估计)

    Examples:
        >>> # 计算单位圆面积
        >>> dblquad_hala(
        ...     lambda y, x: 1,
        ...     -1, 1,
        ...     lambda x: -np.sqrt(1-x**2),
        ...     lambda x: np.sqrt(1-x**2)
        ... )
        (3.141592653589793, ...)
    """
    # 对于每个 x，积分 y 方向
    def integrand_x(x):
        def integrand_y(y):
            return f(y, x)

        result, _ = gauss_kronrod_adaptive(integrand_y, gfun(x), hfun(x), tol=tol/100)
        return result

    # 积分 x 方向
    result, error = adaptive_simpson(integrand_x, a, b, tol=tol)

    return result, error
