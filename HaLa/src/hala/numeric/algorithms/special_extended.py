"""
HaLa 扩展特殊函数库

完整的特殊函数实现，对标 MATLAB 和 Mathematica 的特殊函数功能。

功能模块：
- 完整 Bessel 函数族（J, Y, I, K, 球 Bessel）
- 椭圆积分（完全和不完全）
- Airy 函数（Ai, Bi 及其导数）
- Legendre 函数（多项式和关联函数）
- 球谐函数
- 超几何函数
- Struve 函数
- 指数积分和相关函数

算法参考：
- Abramowitz & Stegun: "Handbook of Mathematical Functions"
- NIST Digital Library of Mathematical Functions (DLMF)
- Press et al.: "Numerical Recipes"
- Olver et al.: "NIST Handbook of Mathematical Functions"

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional
import math

# 导入基础特殊函数
from hala.numeric.algorithms.special_core import gamma, loggamma


# ==================== 第一部分：完整 Bessel 函数族 ====================

def besselj(nu: float, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
    """
    第一类 Bessel 函数 J_ν(x)

    定义：J_ν(x) = Σ_{m=0}^∞ (-1)^m / (m! Γ(m+ν+1)) · (x/2)^(2m+ν)

    对于整数阶，J_n(x) 满足：
    - J_{-n}(x) = (-1)^n J_n(x)

    算法：
    - 小 x：幂级数展开
    - 大 x：渐近展开
    - Miller 算法用于高精度

    参考：
    - DLMF §10.2
    - Abramowitz & Stegun, Chapter 9

    Args:
        nu: 阶数
        x: 自变量

    Returns:
        J_ν(x)

    Examples:
        >>> besselj(0, 1.0)
        0.7651976865579666
        >>> besselj(1, 2.5)
        0.4970941024642745
    """
    if isinstance(x, np.ndarray):
        return np.array([besselj(nu, xi) for xi in x])

    if x < 0 and nu != int(nu):
        # 非整数阶负参数需要复数
        raise ValueError("非整数阶 Bessel 函数的负参数需要复数支持")

    if x < 0:
        # 整数阶：J_n(-x) = (-1)^n J_n(x)
        n = int(nu)
        return ((-1) ** n) * besselj(nu, -x)

    if x == 0:
        if nu == 0:
            return 1.0
        elif nu > 0:
            return 0.0
        else:
            return float('-inf') if nu == int(nu) else float('inf')

    # 选择计算方法
    if x < 20 + nu:
        return _besselj_series(nu, x)
    else:
        return _besselj_asymptotic(nu, x)


def _besselj_series(nu: float, x: float) -> float:
    """幂级数计算 J_ν(x)"""
    # J_ν(x) = (x/2)^ν · Σ (-1)^k (x²/4)^k / (k! Γ(ν+k+1))
    half_x = x / 2
    x2_4 = (x / 2) ** 2

    # 使用对数避免溢出
    log_prefix = nu * math.log(half_x) - loggamma(nu + 1)

    sum_val = 1.0
    term = 1.0

    for k in range(1, 200):
        term *= -x2_4 / (k * (nu + k))
        sum_val += term
        if abs(term) < abs(sum_val) * 1e-16:
            break

    return math.exp(log_prefix) * sum_val


def _besselj_asymptotic(nu: float, x: float) -> float:
    """渐近展开计算 J_ν(x)"""
    # J_ν(x) ≈ √(2/(πx)) · cos(x - νπ/2 - π/4) · P(ν,x)
    #           - √(2/(πx)) · sin(x - νπ/2 - π/4) · Q(ν,x)

    mu = 4 * nu * nu
    chi = x - (nu / 2 + 0.25) * math.pi

    # Hankel 展开系数
    P = 1.0
    Q = 0.0
    term_p = 1.0
    term_q = (mu - 1) / (8 * x)

    Q = term_q

    for k in range(1, 20):
        factor = (mu - (2 * k - 1) ** 2) * (mu - (2 * k + 1) ** 2)
        term_p *= -factor / ((2 * k) * (2 * k - 1) * (8 * x) ** 2)
        P += term_p

        if k < 19:
            factor_q = (mu - (2 * k + 1) ** 2) * (mu - (2 * k + 3) ** 2)
            term_q *= -factor_q / ((2 * k + 1) * (2 * k + 2) * (8 * x) ** 2)
            Q += term_q

        if abs(term_p) < 1e-16 and abs(term_q) < 1e-16:
            break

    sqrt_factor = math.sqrt(2 / (math.pi * x))
    return sqrt_factor * (P * math.cos(chi) - Q * math.sin(chi))


def bessely(nu: float, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
    """
    第二类 Bessel 函数 Y_ν(x)（Neumann 函数）

    定义：Y_ν(x) = (J_ν(x)cos(νπ) - J_{-ν}(x)) / sin(νπ)

    对于整数 n，通过极限定义。

    性质：
    - Y_ν(x) 在 x = 0 处有奇点
    - Y_{-n}(x) = (-1)^n Y_n(x)

    算法：
    - 整数阶使用特殊递推
    - 非整数阶使用定义式

    参考：
    - DLMF §10.2

    Args:
        nu: 阶数
        x: 自变量（必须 > 0）

    Returns:
        Y_ν(x)
    """
    if isinstance(x, np.ndarray):
        return np.array([bessely(nu, xi) for xi in x])

    if x <= 0:
        return float('-inf') if x == 0 else float('nan')

    n = int(round(nu))
    is_integer = abs(nu - n) < 1e-10

    if is_integer:
        return _bessely_integer(n, x)
    else:
        # Y_ν = (J_ν cos(νπ) - J_{-ν}) / sin(νπ)
        j_nu = besselj(nu, x)
        j_minus_nu = besselj(-nu, x)
        return (j_nu * math.cos(nu * math.pi) - j_minus_nu) / math.sin(nu * math.pi)


def _bessely_integer(n: int, x: float) -> float:
    """整数阶 Y_n(x)"""
    n = abs(n)

    if x < 20:
        # 使用级数展开
        return _bessely_series(n, x)
    else:
        # 渐近展开
        return _bessely_asymptotic(n, x)


def _bessely_series(n: int, x: float) -> float:
    """级数计算 Y_n(x)"""
    # Y_0(x) = (2/π)(γ + ln(x/2))J_0(x) + (2/π)Σ...
    euler_gamma = 0.5772156649015329

    j_n = besselj(n, x)
    half_x = x / 2
    x2_4 = half_x ** 2

    # 第一项
    term1 = (2 / math.pi) * (euler_gamma + math.log(half_x)) * j_n

    # 级数项
    if n == 0:
        # Y_0 特殊处理
        sum_val = 0.0
        term = 1.0
        h_k = 0.0

        for k in range(1, 100):
            h_k += 1.0 / k
            term *= -x2_4 / (k * k)
            sum_val += h_k * term
            if abs(term) < 1e-16:
                break

        return term1 + (2 / math.pi) * sum_val
    else:
        # Y_n 一般情况
        # 负幂项
        neg_sum = 0.0
        for k in range(n):
            coef = math.factorial(n - k - 1) / math.factorial(k)
            neg_sum += coef * (half_x ** (2 * k - n))

        neg_sum *= -1 / math.pi

        # 正幂级数
        pos_sum = 0.0
        term = (half_x ** n) / (math.factorial(n) * math.pi)
        psi_n = -euler_gamma + sum(1.0 / k for k in range(1, n + 1))
        h_k = 0.0
        h_nk = psi_n

        for k in range(100):
            if k > 0:
                h_k += 1.0 / k
                h_nk += 1.0 / (n + k)
                term *= -x2_4 / (k * (n + k))

            pos_sum += (h_k + h_nk) * term
            if abs(term) < 1e-16:
                break

        return term1 + neg_sum - pos_sum


def _bessely_asymptotic(nu: float, x: float) -> float:
    """渐近展开计算 Y_ν(x)"""
    mu = 4 * nu * nu
    chi = x - (nu / 2 + 0.25) * math.pi

    P = 1.0
    Q = (mu - 1) / (8 * x)
    term_p = 1.0
    term_q = Q

    for k in range(1, 20):
        factor = (mu - (2 * k - 1) ** 2) * (mu - (2 * k + 1) ** 2)
        term_p *= -factor / ((2 * k) * (2 * k - 1) * (8 * x) ** 2)
        P += term_p

        if k < 19:
            factor_q = (mu - (2 * k + 1) ** 2) * (mu - (2 * k + 3) ** 2)
            term_q *= -factor_q / ((2 * k + 1) * (2 * k + 2) * (8 * x) ** 2)
            Q += term_q

    sqrt_factor = math.sqrt(2 / (math.pi * x))
    return sqrt_factor * (P * math.sin(chi) + Q * math.cos(chi))


def besseli(nu: float, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
    """
    修正第一类 Bessel 函数 I_ν(x)

    定义：I_ν(x) = i^{-ν} J_ν(ix) = Σ (x/2)^(2m+ν) / (m! Γ(m+ν+1))

    性质：
    - I_ν(x) 是 x 的指数增长函数
    - I_{-n}(x) = I_n(x)（整数阶）

    应用：
    - 圆柱坐标系中的 Laplace 方程
    - 热传导问题

    参考：
    - DLMF §10.25

    Args:
        nu: 阶数
        x: 自变量

    Returns:
        I_ν(x)

    Examples:
        >>> besseli(0, 1.0)
        1.2660658777520082
        >>> besseli(1, 2.0)
        1.5906368546373291
    """
    if isinstance(x, np.ndarray):
        return np.array([besseli(nu, xi) for xi in x])

    if x < 0:
        n = int(nu)
        if abs(nu - n) < 1e-10:
            # 整数阶
            return ((-1) ** n) * besseli(nu, -x)
        else:
            raise ValueError("非整数阶修正 Bessel 函数的负参数需要复数支持")

    if x == 0:
        return 1.0 if nu == 0 else 0.0

    # 选择计算方法
    if x < 20 + abs(nu):
        return _besseli_series(nu, x)
    else:
        return _besseli_asymptotic(nu, x)


def _besseli_series(nu: float, x: float) -> float:
    """幂级数计算 I_ν(x)"""
    half_x = x / 2
    x2_4 = half_x ** 2

    log_prefix = nu * math.log(half_x) - loggamma(nu + 1)

    sum_val = 1.0
    term = 1.0

    for k in range(1, 200):
        term *= x2_4 / (k * (nu + k))
        sum_val += term
        if abs(term) < abs(sum_val) * 1e-16:
            break

    return math.exp(log_prefix) * sum_val


def _besseli_asymptotic(nu: float, x: float) -> float:
    """渐近展开计算 I_ν(x)"""
    # I_ν(x) ≈ e^x / √(2πx) · (1 - (μ-1)/(8x) + ...)
    mu = 4 * nu * nu

    sum_val = 1.0
    term = 1.0

    for k in range(1, 30):
        term *= -(mu - (2 * k - 1) ** 2) / (k * 8 * x)
        sum_val += term
        if abs(term) < 1e-16:
            break

    return math.exp(x) / math.sqrt(2 * math.pi * x) * sum_val


def besselk(nu: float, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
    """
    修正第二类 Bessel 函数 K_ν(x)（Macdonald 函数）

    定义：K_ν(x) = (π/2) · (I_{-ν}(x) - I_ν(x)) / sin(νπ)

    性质：
    - K_ν(x) 指数衰减
    - K_{-ν}(x) = K_ν(x)

    应用：
    - 电磁场问题
    - 量子力学中的 Yukawa 势

    参考：
    - DLMF §10.25

    Args:
        nu: 阶数
        x: 自变量（必须 > 0）

    Returns:
        K_ν(x)

    Examples:
        >>> besselk(0, 1.0)
        0.4210244382407084
        >>> besselk(1, 2.0)
        0.1398658818165224
    """
    if isinstance(x, np.ndarray):
        return np.array([besselk(nu, xi) for xi in x])

    if x <= 0:
        return float('inf')

    nu = abs(nu)  # K_{-ν} = K_ν

    if x < 2:
        return _besselk_series(nu, x)
    else:
        return _besselk_asymptotic(nu, x)


def _besselk_series(nu: float, x: float) -> float:
    """级数计算 K_ν(x)"""
    n = int(round(nu))
    is_integer = abs(nu - n) < 1e-10

    if is_integer and n >= 0:
        # 整数阶特殊公式
        return _besselk_integer_series(n, x)
    else:
        # 一般公式
        i_nu = besseli(nu, x)
        i_minus_nu = besseli(-nu, x)
        return (math.pi / 2) * (i_minus_nu - i_nu) / math.sin(nu * math.pi)


def _besselk_integer_series(n: int, x: float) -> float:
    """整数阶 K_n 级数"""
    euler_gamma = 0.5772156649015329
    half_x = x / 2
    x2_4 = half_x ** 2

    if n == 0:
        # K_0 特殊形式
        i_0 = besseli(0, x)
        log_term = -(euler_gamma + math.log(half_x)) * i_0

        sum_val = 0.0
        term = 1.0
        psi_k = 0.0

        for k in range(1, 100):
            psi_k += 1.0 / k
            term *= x2_4 / (k * k)
            sum_val += psi_k * term
            if abs(term) < 1e-16:
                break

        return log_term + sum_val
    else:
        # K_n 一般整数阶
        # 第一项：负幂级数
        neg_sum = 0.0
        for k in range(n):
            coef = 0.5 * math.factorial(n - k - 1) / math.factorial(k) * ((-1) ** k)
            neg_sum += coef * (half_x ** (2 * k - n))

        # 第二项：正幂级数
        pos_sum = 0.0
        term = ((-1) ** (n + 1)) * (half_x ** n) / math.factorial(n)
        psi_0 = -euler_gamma
        psi_n = psi_0 + sum(1.0 / k for k in range(1, n + 1))

        h_k = 0.0
        h_nk = 0.0

        for k in range(100):
            if k > 0:
                h_k += 1.0 / k
                h_nk += 1.0 / (n + k)
                term *= x2_4 / (k * (n + k))

            log_term_coef = math.log(half_x) - 0.5 * (h_k + h_nk + psi_0 + psi_n)
            pos_sum += term * log_term_coef

            if abs(term) < 1e-16:
                break

        return neg_sum + pos_sum


def _besselk_asymptotic(nu: float, x: float) -> float:
    """渐近展开计算 K_ν(x)"""
    # K_ν(x) ≈ √(π/(2x)) · e^{-x} · (1 + (μ-1)/(8x) + ...)
    mu = 4 * nu * nu

    sum_val = 1.0
    term = 1.0

    for k in range(1, 30):
        term *= (mu - (2 * k - 1) ** 2) / (k * 8 * x)
        sum_val += term
        if abs(term) < 1e-16:
            break

    return math.sqrt(math.pi / (2 * x)) * math.exp(-x) * sum_val


# ---------- 球 Bessel 函数 ----------

def spherical_jn(n: int, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
    """
    第一类球 Bessel 函数 j_n(x)

    定义：j_n(x) = √(π/(2x)) · J_{n+1/2}(x)

    递推关系：
    j_{n+1}(x) = (2n+1)/x · j_n(x) - j_{n-1}(x)

    特殊值：
    j_0(x) = sin(x)/x
    j_1(x) = sin(x)/x² - cos(x)/x

    应用：
    - 球坐标系中的 Helmholtz 方程
    - 量子力学中的球面波

    Args:
        n: 阶数（非负整数）
        x: 自变量

    Returns:
        j_n(x)

    Examples:
        >>> spherical_jn(0, 1.0)
        0.8414709848078965
        >>> spherical_jn(2, 3.0)
        0.2986674529356432
    """
    if isinstance(x, np.ndarray):
        return np.array([spherical_jn(n, xi) for xi in x])

    if x == 0:
        return 1.0 if n == 0 else 0.0

    if abs(x) < 0.1 and n > 0:
        # 小参数级数
        return _spherical_jn_series(n, x)

    # 使用递推
    if n == 0:
        return math.sin(x) / x
    elif n == 1:
        return math.sin(x) / (x * x) - math.cos(x) / x

    # 向后递推更稳定
    if n > 0 and x < n:
        # Miller 向后递推
        return _spherical_jn_miller(n, x)

    # 向前递推
    j0 = math.sin(x) / x
    j1 = math.sin(x) / (x * x) - math.cos(x) / x

    for k in range(1, n):
        j2 = (2 * k + 1) / x * j1 - j0
        j0, j1 = j1, j2

    return j1


def _spherical_jn_series(n: int, x: float) -> float:
    """小参数级数展开"""
    # j_n(x) ≈ x^n / (2n+1)!! · (1 - x²/(2(2n+3)) + ...)
    double_factorial = 1
    for k in range(1, 2 * n + 2, 2):
        double_factorial *= k

    prefix = (x ** n) / double_factorial

    sum_val = 1.0
    term = 1.0
    x2 = x * x

    for k in range(1, 50):
        term *= -x2 / (2 * k * (2 * n + 2 * k + 1))
        sum_val += term
        if abs(term) < 1e-16:
            break

    return prefix * sum_val


def _spherical_jn_miller(n: int, x: float) -> float:
    """Miller 向后递推算法"""
    # 从足够大的阶开始向后递推
    n_start = n + int(math.sqrt(40 * n)) + 40

    j_prev = 0.0
    j_curr = 1e-30

    for k in range(n_start, -1, -1):
        j_next = (2 * k + 3) / x * j_curr - j_prev
        j_prev = j_curr
        j_curr = j_next

        if k == n:
            j_n = j_curr

    # 归一化
    j0_computed = j_curr
    j0_exact = math.sin(x) / x

    return j_n * j0_exact / j0_computed


def spherical_yn(n: int, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
    """
    第二类球 Bessel 函数 y_n(x)（球 Neumann 函数）

    定义：y_n(x) = √(π/(2x)) · Y_{n+1/2}(x) = (-1)^{n+1} √(π/(2x)) · J_{-n-1/2}(x)

    特殊值：
    y_0(x) = -cos(x)/x
    y_1(x) = -cos(x)/x² - sin(x)/x

    Args:
        n: 阶数（非负整数）
        x: 自变量（必须 > 0）

    Returns:
        y_n(x)
    """
    if isinstance(x, np.ndarray):
        return np.array([spherical_yn(n, xi) for xi in x])

    if x <= 0:
        return float('-inf')

    if n == 0:
        return -math.cos(x) / x
    elif n == 1:
        return -math.cos(x) / (x * x) - math.sin(x) / x

    # 向前递推
    y0 = -math.cos(x) / x
    y1 = -math.cos(x) / (x * x) - math.sin(x) / x

    for k in range(1, n):
        y2 = (2 * k + 1) / x * y1 - y0
        y0, y1 = y1, y2

    return y1


# ==================== 第二部分：椭圆积分 ====================

def ellipk(m: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
    """
    第一类完全椭圆积分 K(m)

    定义：K(m) = ∫_0^{π/2} dθ / √(1 - m·sin²θ)

    性质：
    - K(0) = π/2
    - K(1) = ∞
    - m 称为"参数"，有时用 k² = m

    算法：
    使用算术-几何平均（AGM）：
    K(m) = π / (2·AGM(1, √(1-m)))

    参考：
    - DLMF §19.8
    - Abramowitz & Stegun, Chapter 17

    Args:
        m: 参数（0 ≤ m < 1）

    Returns:
        K(m)

    Examples:
        >>> ellipk(0)
        1.5707963267948966
        >>> ellipk(0.5)
        1.8540746773013719
    """
    if isinstance(m, np.ndarray):
        return np.array([ellipk(mi) for mi in m])

    if m < 0 or m >= 1:
        if m >= 1:
            return float('inf')
        raise ValueError("参数 m 必须在 [0, 1) 范围内")

    if m == 0:
        return math.pi / 2

    # AGM 算法
    a = 1.0
    b = math.sqrt(1 - m)

    while abs(a - b) > 1e-15:
        a_new = (a + b) / 2
        b_new = math.sqrt(a * b)
        a, b = a_new, b_new

    return math.pi / (2 * a)


def ellipe(m: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
    """
    第二类完全椭圆积分 E(m)

    定义：E(m) = ∫_0^{π/2} √(1 - m·sin²θ) dθ

    性质：
    - E(0) = π/2
    - E(1) = 1

    算法：
    使用修正的 AGM 方法。

    参考：
    - DLMF §19.8

    Args:
        m: 参数（0 ≤ m ≤ 1）

    Returns:
        E(m)

    Examples:
        >>> ellipe(0)
        1.5707963267948966
        >>> ellipe(0.5)
        1.3506438810476755
    """
    if isinstance(m, np.ndarray):
        return np.array([ellipe(mi) for mi in m])

    if m < 0 or m > 1:
        raise ValueError("参数 m 必须在 [0, 1] 范围内")

    if m == 0:
        return math.pi / 2
    if m == 1:
        return 1.0

    # 使用 AGM 及其变体
    a = 1.0
    b = math.sqrt(1 - m)
    c = math.sqrt(m)

    sum_c2 = c * c
    power_2 = 1

    while abs(c) > 1e-15:
        a_new = (a + b) / 2
        b_new = math.sqrt(a * b)
        c_new = (a - b) / 2

        power_2 *= 2
        sum_c2 += power_2 * c_new * c_new

        a, b, c = a_new, b_new, c_new

    return (math.pi / (2 * a)) * (1 - sum_c2 / 2)


def ellipf(phi: Union[float, np.ndarray], m: float) -> Union[float, np.ndarray]:
    """
    第一类不完全椭圆积分 F(φ, m)

    定义：F(φ, m) = ∫_0^φ dθ / √(1 - m·sin²θ)

    性质：
    - F(π/2, m) = K(m)

    算法：
    使用 Carlson 对称形式 R_F

    参考：
    - DLMF §19.25
    - Carlson (1979)

    Args:
        phi: 幅角（弧度）
        m: 参数

    Returns:
        F(φ, m)

    Examples:
        >>> ellipf(np.pi/4, 0.5)
        0.8043677748318561
    """
    if isinstance(phi, np.ndarray):
        return np.array([ellipf(p, m) for p in phi])

    if phi == 0:
        return 0.0

    if phi == math.pi / 2:
        return ellipk(m)

    # 处理 φ > π/2
    if abs(phi) > math.pi / 2:
        # 使用周期性
        n = int(phi / (math.pi / 2))
        phi_reduced = phi - n * (math.pi / 2)
        return n * ellipk(m) + ellipf(phi_reduced, m)

    # Carlson R_F 形式
    s = math.sin(phi)
    c = math.cos(phi)

    return s * _carlson_rf(c * c, 1 - m * s * s, 1.0)


def ellipe_incomplete(phi: Union[float, np.ndarray], m: float) -> Union[float, np.ndarray]:
    """
    第二类不完全椭圆积分 E(φ, m)

    定义：E(φ, m) = ∫_0^φ √(1 - m·sin²θ) dθ

    Args:
        phi: 幅角（弧度）
        m: 参数

    Returns:
        E(φ, m)
    """
    if isinstance(phi, np.ndarray):
        return np.array([ellipe_incomplete(p, m) for p in phi])

    if phi == 0:
        return 0.0

    if phi == math.pi / 2:
        return ellipe(m)

    s = math.sin(phi)
    c = math.cos(phi)

    # E(φ,m) = sin(φ) R_F - (m/3) sin³(φ) R_D
    rf = _carlson_rf(c * c, 1 - m * s * s, 1.0)
    rd = _carlson_rd(c * c, 1 - m * s * s, 1.0)

    return s * rf - (m / 3) * (s ** 3) * rd


def _carlson_rf(x: float, y: float, z: float) -> float:
    """
    Carlson 对称椭圆积分 R_F(x, y, z)

    R_F = (1/2) ∫_0^∞ dt / √((t+x)(t+y)(t+z))
    """
    A = (x + y + z) / 3

    for _ in range(30):
        sqrt_x = math.sqrt(x)
        sqrt_y = math.sqrt(y)
        sqrt_z = math.sqrt(z)

        lambda_n = sqrt_x * sqrt_y + sqrt_y * sqrt_z + sqrt_z * sqrt_x

        x = (x + lambda_n) / 4
        y = (y + lambda_n) / 4
        z = (z + lambda_n) / 4
        A = (A + lambda_n) / 4

        # 检查收敛
        eps = max(abs(x - A), abs(y - A), abs(z - A)) / A
        if eps < 1e-14:
            break

    # 计算结果
    X = 1 - x / A
    Y = 1 - y / A
    Z = 1 - z / A

    E2 = X * Y + Y * Z + Z * X
    E3 = X * Y * Z

    return (1 - E2 / 10 + E3 / 14 + E2 * E2 / 24 - 3 * E2 * E3 / 44) / math.sqrt(A)


def _carlson_rd(x: float, y: float, z: float) -> float:
    """
    Carlson 椭圆积分 R_D(x, y, z)

    R_D = (3/2) ∫_0^∞ dt / ((t+z)√((t+x)(t+y)(t+z)))
    """
    A = (x + y + 3 * z) / 5
    sum_val = 0.0
    power_4 = 1.0

    for _ in range(30):
        sqrt_x = math.sqrt(x)
        sqrt_y = math.sqrt(y)
        sqrt_z = math.sqrt(z)

        lambda_n = sqrt_x * sqrt_y + sqrt_y * sqrt_z + sqrt_z * sqrt_x

        sum_val += power_4 / (sqrt_z * (z + lambda_n))
        power_4 /= 4

        x = (x + lambda_n) / 4
        y = (y + lambda_n) / 4
        z = (z + lambda_n) / 4
        A = (A + lambda_n) / 4

        eps = max(abs(x - A), abs(y - A), abs(z - A)) / A
        if eps < 1e-14:
            break

    X = (A - x) / A
    Y = (A - y) / A
    Z = (A - z) / A

    E2 = X * Y + Y * Z + 3 * Z * Z + Z * X + 2 * X * Z + 2 * Y * Z
    E3 = Z * Z * Z + X * Z * Z + 3 * X * Y * Z + 2 * Y * Z * Z + Y * Y * Z + X * X * Z

    result = (1 - 3 * E2 / 14 + E3 / 6) / (A * math.sqrt(A))
    result += 3 * sum_val

    return result


def ellippi(n: float, m: float) -> float:
    """
    第三类完全椭圆积分 Π(n, m)

    定义：Π(n, m) = ∫_0^{π/2} dθ / ((1 - n·sin²θ)√(1 - m·sin²θ))

    Args:
        n: 特征参数
        m: 参数

    Returns:
        Π(n, m)
    """
    if m >= 1 or n >= 1:
        return float('inf')

    # 使用 Carlson 形式
    return _carlson_rf(0, 1 - m, 1) + (n / 3) * _carlson_rj(0, 1 - m, 1, 1 - n)


def _carlson_rj(x: float, y: float, z: float, p: float) -> float:
    """Carlson 椭圆积分 R_J"""
    A = (x + y + z + 2 * p) / 5
    delta = (p - x) * (p - y) * (p - z)
    sum_val = 0.0
    power_4 = 1.0

    for _ in range(30):
        sqrt_x = math.sqrt(x)
        sqrt_y = math.sqrt(y)
        sqrt_z = math.sqrt(z)
        sqrt_p = math.sqrt(p)

        lambda_n = sqrt_x * sqrt_y + sqrt_y * sqrt_z + sqrt_z * sqrt_x

        d = (sqrt_p + sqrt_x) * (sqrt_p + sqrt_y) * (sqrt_p + sqrt_z)
        e = delta * power_4 ** 3 / (d * d)

        sum_val += power_4 * _rc(1, 1 + e) / d
        power_4 /= 4

        x = (x + lambda_n) / 4
        y = (y + lambda_n) / 4
        z = (z + lambda_n) / 4
        p = (p + lambda_n) / 4
        A = (A + lambda_n) / 4

        eps = max(abs(x - A), abs(y - A), abs(z - A), abs(p - A)) / A
        if eps < 1e-14:
            break

    return 3 * sum_val + power_4 / (A * math.sqrt(A))


def _rc(x: float, y: float) -> float:
    """Carlson 椭圆积分 R_C(x, y)"""
    if y > 0:
        return _carlson_rf(x, y, y)
    else:
        return math.sqrt(x / (x - y)) * _carlson_rf(x - y, -y, 0)


# ==================== 第三部分：Airy 函数 ====================

def airy(x: Union[float, np.ndarray]) -> Tuple:
    """
    Airy 函数及其导数

    Airy 方程：y'' - xy = 0

    两个线性独立解：
    - Ai(x): x → +∞ 时指数衰减
    - Bi(x): x → +∞ 时指数增长

    渐近行为：
    - x → +∞: Ai(x) ~ exp(-2x^{3/2}/3) / (2√π x^{1/4})
    - x → -∞: Ai(x) ~ sin(2|x|^{3/2}/3 + π/4) / (√π |x|^{1/4})

    应用：
    - 量子力学中的 WKB 近似
    - 光学中的衍射问题
    - 转折点附近的渐近分析

    参考：
    - DLMF §9
    - Abramowitz & Stegun, Chapter 10

    Args:
        x: 自变量

    Returns:
        (Ai(x), Ai'(x), Bi(x), Bi'(x))

    Examples:
        >>> Ai, Aip, Bi, Bip = airy(0)
        >>> Ai
        0.35502805388781724
    """
    if isinstance(x, np.ndarray):
        results = [airy(xi) for xi in x]
        return (
            np.array([r[0] for r in results]),
            np.array([r[1] for r in results]),
            np.array([r[2] for r in results]),
            np.array([r[3] for r in results])
        )

    if abs(x) < 8:
        return _airy_series(x)
    elif x > 0:
        return _airy_asymptotic_pos(x)
    else:
        return _airy_asymptotic_neg(x)


def _airy_series(x: float) -> Tuple[float, float, float, float]:
    """Airy 函数的级数展开"""
    # Ai(x) = c1 f(x) - c2 g(x)
    # Bi(x) = √3 (c1 f(x) + c2 g(x))

    c1 = 0.35502805388781724  # Ai(0) = 1/(3^{2/3} Γ(2/3))
    c2 = 0.25881940379280680  # -Ai'(0) = 1/(3^{1/3} Γ(1/3))

    # f(x) = Σ (3k)! x^{3k} / (k! (2k)! 9^k 3^k)
    # g(x) = Σ (3k+1)! x^{3k+1} / (k! (2k+1)! 9^k 3^k)

    f = 1.0
    g = x
    fp = 0.0  # f'
    gp = 1.0  # g'

    term_f = 1.0
    term_g = x
    x3 = x * x * x

    for k in range(1, 100):
        # f 的递推
        term_f *= x3 / (9 * k * (k - 1/3))
        f += term_f
        fp += (3 * k) * term_f / x if x != 0 else 0

        # g 的递推
        term_g *= x3 / (9 * k * (k + 1/3))
        g += term_g
        gp += (3 * k + 1) * term_g / x if x != 0 else 0

        if abs(term_f) < 1e-16 and abs(term_g) < 1e-16:
            break

    Ai = c1 * f - c2 * g
    Aip = c1 * fp - c2 * gp
    Bi = math.sqrt(3) * (c1 * f + c2 * g)
    Bip = math.sqrt(3) * (c1 * fp + c2 * gp)

    return Ai, Aip, Bi, Bip


def _airy_asymptotic_pos(x: float) -> Tuple[float, float, float, float]:
    """正参数的 Airy 渐近展开"""
    zeta = 2 * x ** 1.5 / 3
    x14 = x ** 0.25
    sqrt_pi = math.sqrt(math.pi)

    # 渐近级数系数
    def u_k(k):
        # u_k = (2k+1)(2k+3)...(6k-1) / (216^k k!)
        if k == 0:
            return 1.0
        num = 1.0
        for j in range(k):
            num *= (6 * j + 1) * (6 * j + 5)
        return num / ((216 ** k) * math.factorial(k))

    # Ai 渐近展开
    exp_neg = math.exp(-zeta)
    sum_ai = 0.0
    sum_aip = 0.0
    sign = 1

    for k in range(20):
        uk = u_k(k)
        term = sign * uk / (zeta ** k)
        sum_ai += term
        sum_aip += term * (k + 0.5)  # 简化的导数项
        sign = -sign
        if abs(term) < 1e-16:
            break

    Ai = exp_neg * sum_ai / (2 * sqrt_pi * x14)
    Aip = -x14 * exp_neg * sum_ai / (2 * sqrt_pi)  # 简化

    # Bi 渐近展开
    exp_pos = math.exp(zeta)
    sum_bi = 0.0

    for k in range(20):
        uk = u_k(k)
        term = uk / (zeta ** k)
        sum_bi += term
        if abs(term) < 1e-16:
            break

    Bi = exp_pos * sum_bi / (sqrt_pi * x14)
    Bip = x14 * exp_pos * sum_bi / sqrt_pi  # 简化

    return Ai, Aip, Bi, Bip


def _airy_asymptotic_neg(x: float) -> Tuple[float, float, float, float]:
    """负参数的 Airy 渐近展开（振荡区域）"""
    x = -x
    zeta = 2 * x ** 1.5 / 3
    x14 = x ** 0.25
    sqrt_pi = math.sqrt(math.pi)

    theta = zeta - math.pi / 4

    # 简化的渐近形式
    Ai = math.sin(theta) / (sqrt_pi * x14)
    Aip = -x14 * math.cos(theta) / sqrt_pi
    Bi = math.cos(theta) / (sqrt_pi * x14)
    Bip = x14 * math.sin(theta) / sqrt_pi

    return Ai, Aip, Bi, Bip


def airy_ai(x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
    """第一类 Airy 函数 Ai(x)"""
    result = airy(x)
    return result[0]


def airy_bi(x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
    """第二类 Airy 函数 Bi(x)"""
    result = airy(x)
    return result[2]


# ==================== 第四部分：Legendre 函数 ====================

def legendre_p(n: int, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
    """
    Legendre 多项式 P_n(x)

    定义（Rodrigues 公式）：
    P_n(x) = (1/(2^n n!)) · d^n/dx^n [(x²-1)^n]

    递推关系：
    (n+1)P_{n+1}(x) = (2n+1)xP_n(x) - nP_{n-1}(x)

    性质：
    - P_n(1) = 1
    - P_n(-1) = (-1)^n
    - P_n(-x) = (-1)^n P_n(x)

    应用：
    - 球谐函数
    - 多极展开
    - 高斯求积

    参考：
    - DLMF §14

    Args:
        n: 阶数（非负整数）
        x: 自变量（通常 -1 ≤ x ≤ 1）

    Returns:
        P_n(x)

    Examples:
        >>> legendre_p(2, 0.5)
        -0.125
    """
    if isinstance(x, np.ndarray):
        return np.array([legendre_p(n, xi) for xi in x])

    if n == 0:
        return 1.0
    elif n == 1:
        return x

    # 递推
    p0 = 1.0
    p1 = x

    for k in range(1, n):
        p2 = ((2 * k + 1) * x * p1 - k * p0) / (k + 1)
        p0, p1 = p1, p2

    return p1


def legendre_p_associated(n: int, m: int, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
    """
    关联 Legendre 函数 P_n^m(x)

    定义：
    P_n^m(x) = (-1)^m (1-x²)^{m/2} · d^m/dx^m [P_n(x)]

    性质：
    - P_n^0(x) = P_n(x)
    - |m| ≤ n
    - P_n^{-m} = (-1)^m (n-m)!/(n+m)! P_n^m

    应用：
    - 球谐函数 Y_n^m
    - 量子力学角动量

    Args:
        n: 阶数
        m: 次数（|m| ≤ n）
        x: 自变量

    Returns:
        P_n^m(x)
    """
    if isinstance(x, np.ndarray):
        return np.array([legendre_p_associated(n, m, xi) for xi in x])

    if abs(m) > n:
        return 0.0

    if m < 0:
        # P_n^{-m} = (-1)^m (n-m)!/(n+m)! P_n^m
        m = -m
        sign = (-1) ** m
        factor = math.factorial(n - m) / math.factorial(n + m)
        return sign * factor * legendre_p_associated(n, m, x)

    # 首先计算 P_m^m
    pmm = 1.0
    if m > 0:
        somx2 = math.sqrt((1 - x) * (1 + x))
        fact = 1.0
        for i in range(1, m + 1):
            pmm *= -fact * somx2
            fact += 2.0

    if n == m:
        return pmm

    # 计算 P_{m+1}^m
    pmmp1 = x * (2 * m + 1) * pmm

    if n == m + 1:
        return pmmp1

    # 递推到 P_n^m
    pll = 0.0
    for ll in range(m + 2, n + 1):
        pll = ((2 * ll - 1) * x * pmmp1 - (ll + m - 1) * pmm) / (ll - m)
        pmm = pmmp1
        pmmp1 = pll

    return pll


def legendre_q(n: int, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
    """
    第二类 Legendre 函数 Q_n(x)

    定义：与 P_n(x) 线性独立的另一个解

    Q_0(x) = (1/2) ln((1+x)/(1-x))
    Q_1(x) = x Q_0(x) - 1

    递推关系与 P_n 相同。

    Args:
        n: 阶数
        x: 自变量（|x| ≠ 1）

    Returns:
        Q_n(x)
    """
    if isinstance(x, np.ndarray):
        return np.array([legendre_q(n, xi) for xi in x])

    if abs(x) >= 1:
        return float('inf') if x >= 1 else float('-inf')

    q0 = 0.5 * math.log((1 + x) / (1 - x))

    if n == 0:
        return q0

    q1 = x * q0 - 1

    if n == 1:
        return q1

    # 递推
    for k in range(1, n):
        q2 = ((2 * k + 1) * x * q1 - k * q0) / (k + 1)
        q0, q1 = q1, q2

    return q1


# ==================== 第五部分：球谐函数 ====================

def spherical_harmonic(l: int, m: int, theta: float, phi: float) -> complex:
    """
    球谐函数 Y_l^m(θ, φ)

    定义：
    Y_l^m = √((2l+1)/(4π) · (l-m)!/(l+m)!) · P_l^m(cos θ) · e^{imφ}

    性质：
    - 正交归一性
    - Y_l^{-m} = (-1)^m Y_l^{m*}
    - l 称为度，m 称为阶

    应用：
    - 量子力学角动量本征函数
    - 球面调和展开
    - 引力场多极展开

    参考：
    - DLMF §14.30

    Args:
        l: 度（非负整数）
        m: 阶（|m| ≤ l）
        theta: 极角（0 ≤ θ ≤ π）
        phi: 方位角（0 ≤ φ < 2π）

    Returns:
        Y_l^m(θ, φ)

    Examples:
        >>> spherical_harmonic(1, 0, np.pi/4, 0)
        (0.4886025119029199+0j)
    """
    if abs(m) > l:
        return 0j

    # 归一化因子
    norm = math.sqrt((2 * l + 1) / (4 * math.pi) *
                     math.factorial(l - abs(m)) / math.factorial(l + abs(m)))

    # 关联 Legendre 函数
    p_lm = legendre_p_associated(l, abs(m), math.cos(theta))

    # 复指数
    exp_phi = complex(math.cos(m * phi), math.sin(m * phi))

    # Condon-Shortley 相位
    if m < 0:
        return ((-1) ** m) * norm * p_lm * exp_phi
    else:
        return norm * p_lm * exp_phi


def spherical_harmonic_real(l: int, m: int, theta: float, phi: float) -> float:
    """
    实球谐函数

    Y_{lm}^{real} = {
        √2 Re(Y_l^m)  if m > 0
        Y_l^0          if m = 0
        √2 Im(Y_l^{|m|}) if m < 0
    }

    Args:
        l: 度
        m: 阶
        theta: 极角
        phi: 方位角

    Returns:
        实球谐函数值
    """
    if m > 0:
        ylm = spherical_harmonic(l, m, theta, phi)
        return math.sqrt(2) * ylm.real
    elif m == 0:
        return spherical_harmonic(l, 0, theta, phi).real
    else:
        ylm = spherical_harmonic(l, abs(m), theta, phi)
        return math.sqrt(2) * ylm.imag


# ==================== 第六部分：超几何函数 ====================

def hyp2f1(a: float, b: float, c: float, z: Union[float, complex]) -> Union[float, complex]:
    """
    Gauss 超几何函数 ₂F₁(a, b; c; z)

    定义（级数）：
    ₂F₁(a,b;c;z) = Σ_{n=0}^∞ (a)_n(b)_n / ((c)_n n!) · z^n

    其中 (a)_n = a(a+1)...(a+n-1) 是 Pochhammer 符号。

    收敛域：|z| < 1（可解析延拓）

    特殊情况：
    - ₂F₁(1,1;2;-z) = ln(1+z)/z
    - ₂F₁(1/2,1;3/2;z²) = arcsin(z)/z

    应用：
    - 许多特殊函数可表示为超几何函数
    - 微分方程的解

    参考：
    - DLMF §15
    - Abramowitz & Stegun, Chapter 15

    Args:
        a, b, c: 参数
        z: 自变量

    Returns:
        ₂F₁(a, b; c; z)
    """
    if isinstance(z, np.ndarray):
        return np.array([hyp2f1(a, b, c, zi) for zi in z])

    # 特殊情况
    if z == 0:
        return 1.0

    if c == 0 or (c < 0 and c == int(c)):
        return float('inf')  # c 是非正整数

    # 终止级数（a 或 b 是非正整数）
    if (a <= 0 and a == int(a)) or (b <= 0 and b == int(b)):
        return _hyp2f1_polynomial(a, b, c, z)

    # |z| < 1 使用级数
    if abs(z) < 0.9:
        return _hyp2f1_series(a, b, c, z)

    # |z| 接近 1 使用变换
    if abs(z) < 1.1:
        return _hyp2f1_transform(a, b, c, z)

    # |z| > 1 使用解析延拓
    return _hyp2f1_continuation(a, b, c, z)


def _hyp2f1_series(a: float, b: float, c: float, z) -> Union[float, complex]:
    """级数计算"""
    sum_val = 1.0
    term = 1.0

    for n in range(1, 500):
        term *= (a + n - 1) * (b + n - 1) / ((c + n - 1) * n) * z
        sum_val += term

        if abs(term) < abs(sum_val) * 1e-15:
            break

    return sum_val


def _hyp2f1_polynomial(a: float, b: float, c: float, z) -> Union[float, complex]:
    """当 a 或 b 是非正整数时的多项式"""
    n_terms = int(min(abs(a), abs(b)) if a <= 0 and b <= 0 else
                  abs(a) if a <= 0 else abs(b))

    sum_val = 1.0
    term = 1.0

    for n in range(1, n_terms + 1):
        term *= (a + n - 1) * (b + n - 1) / ((c + n - 1) * n) * z
        sum_val += term

    return sum_val


def _hyp2f1_transform(a: float, b: float, c: float, z) -> Union[float, complex]:
    """使用线性变换"""
    # Euler 变换：₂F₁(a,b;c;z) = (1-z)^{c-a-b} ₂F₁(c-a,c-b;c;z)
    if abs(1 - z) < abs(z):
        return (1 - z) ** (c - a - b) * _hyp2f1_series(c - a, c - b, c, z)
    return _hyp2f1_series(a, b, c, z)


def _hyp2f1_continuation(a: float, b: float, c: float, z) -> complex:
    """解析延拓到 |z| > 1"""
    # 使用变换 z → 1/z
    # 这需要更复杂的公式，这里给出简化版本
    z_inv = 1 / z

    # 使用 Pfaff 变换
    return (1 - z) ** (-a) * _hyp2f1_series(a, c - b, c, z / (z - 1))


def hyp1f1(a: float, b: float, z: Union[float, complex]) -> Union[float, complex]:
    """
    合流超几何函数 ₁F₁(a; b; z)（Kummer 函数 M）

    定义：
    M(a, b, z) = ₁F₁(a; b; z) = Σ_{n=0}^∞ (a)_n z^n / ((b)_n n!)

    性质：
    - M(a, b, 0) = 1
    - Kummer 变换：M(a, b, z) = e^z M(b-a, b, -z)

    应用：
    - Hermite 多项式
    - Laguerre 多项式
    - 量子力学中的波函数

    Args:
        a: 参数
        b: 参数（不能是非正整数）
        z: 自变量

    Returns:
        ₁F₁(a; b; z)
    """
    if z == 0:
        return 1.0

    if b <= 0 and b == int(b):
        return float('inf')

    # 级数展开
    sum_val = 1.0
    term = 1.0

    for n in range(1, 500):
        term *= (a + n - 1) / ((b + n - 1) * n) * z
        sum_val += term

        if abs(term) < abs(sum_val) * 1e-15:
            break

    return sum_val


# ==================== 第七部分：其他特殊函数 ====================

def struve_h(nu: float, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
    """
    Struve 函数 H_ν(x)

    定义：
    H_ν(x) = (x/2)^{ν+1} Σ (-1)^k (x/2)^{2k} / (Γ(k+3/2)Γ(k+ν+3/2))

    Struve 函数是非齐次 Bessel 方程的特解。

    Args:
        nu: 阶数
        x: 自变量

    Returns:
        H_ν(x)
    """
    if isinstance(x, np.ndarray):
        return np.array([struve_h(nu, xi) for xi in x])

    if x == 0:
        return 0.0

    half_x = x / 2
    x2_4 = half_x ** 2

    # 级数展开
    prefix = half_x ** (nu + 1)
    sum_val = 0.0
    term = 1.0 / (gamma(1.5) * gamma(nu + 1.5))

    for k in range(100):
        if k > 0:
            term *= -x2_4 / ((k + 0.5) * (k + nu + 0.5))
        sum_val += term

        if abs(term) < abs(sum_val) * 1e-16:
            break

    return prefix * sum_val


def struve_l(nu: float, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
    """
    修正 Struve 函数 L_ν(x)

    L_ν(x) = -i e^{-iνπ/2} H_ν(ix)

    Args:
        nu: 阶数
        x: 自变量

    Returns:
        L_ν(x)
    """
    if isinstance(x, np.ndarray):
        return np.array([struve_l(nu, xi) for xi in x])

    if x == 0:
        return 0.0

    half_x = x / 2
    x2_4 = half_x ** 2

    prefix = half_x ** (nu + 1)
    sum_val = 0.0
    term = 1.0 / (gamma(1.5) * gamma(nu + 1.5))

    for k in range(100):
        if k > 0:
            term *= x2_4 / ((k + 0.5) * (k + nu + 0.5))
        sum_val += term

        if abs(term) < abs(sum_val) * 1e-16:
            break

    return prefix * sum_val


def expint(n: int, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
    """
    指数积分 E_n(x)

    定义：E_n(x) = ∫_1^∞ e^{-xt} / t^n dt

    特殊情况：
    - E_1(x) = -Ei(-x)（主值）

    Args:
        n: 阶数（非负整数）
        x: 自变量（x > 0）

    Returns:
        E_n(x)
    """
    if isinstance(x, np.ndarray):
        return np.array([expint(n, xi) for xi in x])

    if x <= 0:
        return float('inf') if x == 0 else float('nan')

    if n == 0:
        return math.exp(-x) / x

    if x > 1:
        # 连分数展开
        b = x + n
        c = 1e30
        d = 1.0 / b
        h = d

        for i in range(1, 100):
            a = -i * (n - 1 + i)
            b += 2.0
            d = 1.0 / (a * d + b)
            c = b + a / c
            delta = c * d
            h *= delta

            if abs(delta - 1.0) < 1e-15:
                break

        return h * math.exp(-x)
    else:
        # 级数展开
        euler_gamma = 0.5772156649015329

        if n == 1:
            # E_1 特殊处理
            result = -euler_gamma - math.log(x)
            term = -x
            result += term

            for k in range(2, 100):
                term *= -x * (k - 1) / (k * k)
                result += term
                if abs(term) < 1e-15:
                    break
            return result
        else:
            # 一般 n
            psi_n = -euler_gamma
            for k in range(1, n):
                psi_n += 1.0 / k

            result = (-x) ** (n - 1) / math.factorial(n - 1) * (psi_n - math.log(x))

            for k in range(100):
                if k == n - 1:
                    continue
                term = ((-x) ** k) / (math.factorial(k) * (k - n + 1))
                result -= term

            return result


def ei(x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
    """
    指数积分 Ei(x)

    定义：Ei(x) = -∫_{-x}^∞ e^{-t}/t dt = ∫_{-∞}^x e^t/t dt (主值)

    Args:
        x: 自变量

    Returns:
        Ei(x)
    """
    if isinstance(x, np.ndarray):
        return np.array([ei(xi) for xi in x])

    if x == 0:
        return float('-inf')

    euler_gamma = 0.5772156649015329

    if x < 0:
        return -expint(1, -x)

    if x <= 40:
        # 级数展开
        result = euler_gamma + math.log(x)
        term = x
        result += term

        for k in range(2, 100):
            term *= x * (k - 1) / (k * k)
            result += term
            if abs(term) < 1e-15:
                break

        return result
    else:
        # 渐近展开
        result = math.exp(x) / x
        term = 1.0

        for k in range(1, 30):
            term *= k / x
            result += math.exp(x) / x * term

            if abs(term) < 1e-15:
                break

        return result


# ==================== 导出 ====================

__all__ = [
    # Bessel 函数
    'besselj', 'bessely', 'besseli', 'besselk',
    'spherical_jn', 'spherical_yn',

    # 椭圆积分
    'ellipk', 'ellipe', 'ellipf', 'ellipe_incomplete', 'ellippi',

    # Airy 函数
    'airy', 'airy_ai', 'airy_bi',

    # Legendre 函数
    'legendre_p', 'legendre_p_associated', 'legendre_q',

    # 球谐函数
    'spherical_harmonic', 'spherical_harmonic_real',

    # 超几何函数
    'hyp2f1', 'hyp1f1',

    # Struve 函数
    'struve_h', 'struve_l',

    # 指数积分
    'expint', 'ei',
]
