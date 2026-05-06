"""
HaLa 多项式与有理函数系统

完整的多项式运算库，对标 MATLAB 的 poly, roots, polyval, polyfit 等。

功能：
- 多项式表示与基本运算（加减乘除、求值、求导、积分）
- 多项式求根（Durand-Kerner, Jenkins-Traub, 伴随矩阵法）
- 多项式拟合（最小二乘、正交多项式）
- 有理函数逼近（Padé 逼近）
- 正交多项式（Legendre, Chebyshev, Hermite, Laguerre）

算法参考：
- Press et al.: "Numerical Recipes"
- Henrici (1974): "Applied and Computational Complex Analysis"
- Trefethen (2013): "Approximation Theory and Approximation Practice"
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable
import math


class Polynomial:
    """
    多项式类

    表示多项式 p(x) = c[0] + c[1]*x + c[2]*x² + ... + c[n]*x^n

    系数按升幂排列（与 NumPy 的 poly1d 相反）。

    属性：
        coeffs: 系数数组 [c_0, c_1, ..., c_n]
        degree: 多项式次数

    Examples:
        >>> p = Polynomial([1, 2, 3])  # 1 + 2x + 3x²
        >>> p(2)  # 1 + 4 + 12 = 17
        17.0
        >>> p.derivative()
        Polynomial([2, 6])  # 2 + 6x
    """

    def __init__(self, coeffs: Union[List, np.ndarray]):
        """
        创建多项式

        Args:
            coeffs: 系数列表，按升幂排列 [c_0, c_1, ..., c_n]
        """
        self.coeffs = np.array(coeffs, dtype=np.float64)
        self._trim()

    def _trim(self):
        """移除前导零系数"""
        while len(self.coeffs) > 1 and abs(self.coeffs[-1]) < 1e-14:
            self.coeffs = self.coeffs[:-1]

    @property
    def degree(self) -> int:
        """多项式次数"""
        return len(self.coeffs) - 1

    @classmethod
    def from_roots(cls, roots: Union[List, np.ndarray]) -> 'Polynomial':
        """
        从根创建多项式

        p(x) = (x - r_1)(x - r_2)...(x - r_n)

        Args:
            roots: 根列表

        Returns:
            多项式对象

        Examples:
            >>> p = Polynomial.from_roots([1, 2, 3])  # (x-1)(x-2)(x-3)
            >>> p.coeffs  # -6 + 11x - 6x² + x³
        """
        roots = np.array(roots)
        n = len(roots)

        # 从 (x - r_1) 开始迭代乘法
        coeffs = np.array([1.0])

        for r in roots:
            # 乘以 (x - r)
            new_coeffs = np.zeros(len(coeffs) + 1)
            new_coeffs[1:] = coeffs  # x 项
            new_coeffs[:-1] -= r * coeffs  # -r 项
            coeffs = new_coeffs

        return cls(coeffs)

    def __call__(self, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
        """
        多项式求值 p(x)

        使用 Horner 法则，计算复杂度 O(n)

        Horner 法则：
        p(x) = c_0 + x(c_1 + x(c_2 + ... + x·c_n))

        Args:
            x: 求值点

        Returns:
            p(x) 的值
        """
        return self.evaluate(x)

    def evaluate(self, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
        """使用 Horner 法则求值"""
        result = np.zeros_like(x, dtype=np.float64) if isinstance(x, np.ndarray) else 0.0
        for c in reversed(self.coeffs):
            result = result * x + c
        return result

    def __add__(self, other: 'Polynomial') -> 'Polynomial':
        """多项式加法"""
        if isinstance(other, (int, float)):
            new_coeffs = self.coeffs.copy()
            new_coeffs[0] += other
            return Polynomial(new_coeffs)

        # 对齐长度
        n = max(len(self.coeffs), len(other.coeffs))
        c1 = np.zeros(n)
        c2 = np.zeros(n)
        c1[:len(self.coeffs)] = self.coeffs
        c2[:len(other.coeffs)] = other.coeffs

        return Polynomial(c1 + c2)

    def __radd__(self, other):
        return self.__add__(other)

    def __sub__(self, other: 'Polynomial') -> 'Polynomial':
        """多项式减法"""
        if isinstance(other, (int, float)):
            new_coeffs = self.coeffs.copy()
            new_coeffs[0] -= other
            return Polynomial(new_coeffs)

        n = max(len(self.coeffs), len(other.coeffs))
        c1 = np.zeros(n)
        c2 = np.zeros(n)
        c1[:len(self.coeffs)] = self.coeffs
        c2[:len(other.coeffs)] = other.coeffs

        return Polynomial(c1 - c2)

    def __mul__(self, other: Union['Polynomial', float]) -> 'Polynomial':
        """多项式乘法"""
        if isinstance(other, (int, float)):
            return Polynomial(self.coeffs * other)

        # 卷积
        result = np.convolve(self.coeffs, other.coeffs)
        return Polynomial(result)

    def __rmul__(self, other):
        return self.__mul__(other)

    def __truediv__(self, other: 'Polynomial') -> Tuple['Polynomial', 'Polynomial']:
        """
        多项式除法

        返回 (商, 余数) 使得 self = other * 商 + 余数

        使用综合除法（synthetic division）
        """
        if isinstance(other, (int, float)):
            return Polynomial(self.coeffs / other)

        return self.divmod(other)

    def divmod(self, divisor: 'Polynomial') -> Tuple['Polynomial', 'Polynomial']:
        """
        多项式带余除法

        Args:
            divisor: 除数多项式

        Returns:
            (商, 余数)
        """
        if divisor.degree > self.degree:
            return Polynomial([0]), self

        # 按降幂排列进行除法
        dividend = self.coeffs[::-1].copy()
        divisor_coeffs = divisor.coeffs[::-1]

        n = len(dividend)
        d = len(divisor_coeffs)

        quotient = np.zeros(n - d + 1)

        for i in range(n - d + 1):
            quotient[i] = dividend[i] / divisor_coeffs[0]
            for j in range(d):
                dividend[i + j] -= quotient[i] * divisor_coeffs[j]

        remainder = dividend[n - d + 1:]

        return Polynomial(quotient[::-1]), Polynomial(remainder[::-1])

    def derivative(self, order: int = 1) -> 'Polynomial':
        """
        多项式求导

        d/dx (c_n x^n) = n·c_n x^(n-1)

        Args:
            order: 导数阶数

        Returns:
            导数多项式
        """
        coeffs = self.coeffs.copy()

        for _ in range(order):
            if len(coeffs) <= 1:
                return Polynomial([0])

            n = len(coeffs)
            new_coeffs = np.zeros(n - 1)
            for i in range(1, n):
                new_coeffs[i - 1] = i * coeffs[i]
            coeffs = new_coeffs

        return Polynomial(coeffs)

    def integral(self, C: float = 0) -> 'Polynomial':
        """
        多项式积分

        ∫(c_n x^n) dx = c_n/(n+1) x^(n+1)

        Args:
            C: 积分常数

        Returns:
            积分多项式
        """
        n = len(self.coeffs)
        new_coeffs = np.zeros(n + 1)
        new_coeffs[0] = C

        for i in range(n):
            new_coeffs[i + 1] = self.coeffs[i] / (i + 1)

        return Polynomial(new_coeffs)

    def definite_integral(self, a: float, b: float) -> float:
        """
        定积分 ∫_a^b p(x) dx

        Args:
            a: 下限
            b: 上限

        Returns:
            积分值
        """
        P = self.integral()
        return P(b) - P(a)

    def __repr__(self):
        terms = []
        for i, c in enumerate(self.coeffs):
            if abs(c) < 1e-14:
                continue
            if i == 0:
                terms.append(f"{c:.4g}")
            elif i == 1:
                terms.append(f"{c:.4g}x")
            else:
                terms.append(f"{c:.4g}x^{i}")

        return "Polynomial(" + " + ".join(terms) + ")" if terms else "Polynomial(0)"


# ==================== 多项式求根 ====================

def poly_roots_companion(coeffs: np.ndarray) -> np.ndarray:
    """
    使用伴随矩阵法求多项式根

    对于多项式 p(x) = c_0 + c_1 x + ... + c_{n-1} x^{n-1} + x^n

    伴随矩阵：
    C = [[0, 0, ..., 0, -c_0/c_n],
         [1, 0, ..., 0, -c_1/c_n],
         [0, 1, ..., 0, -c_2/c_n],
         ...
         [0, 0, ..., 1, -c_{n-1}/c_n]]

    p(x) = 0 的根是 C 的特征值。

    优点：
    - 稳定可靠
    - 可以利用高效的特征值算法

    缺点：
    - O(n³) 复杂度

    Args:
        coeffs: 系数数组（按升幂排列）

    Returns:
        根数组（可能是复数）
    """
    n = len(coeffs) - 1  # 多项式次数

    if n == 0:
        return np.array([])

    if n == 1:
        return np.array([-coeffs[0] / coeffs[1]])

    # 构建伴随矩阵
    C = np.zeros((n, n), dtype=np.complex128)

    # 主对角线下方的 1
    for i in range(n - 1):
        C[i + 1, i] = 1.0

    # 最后一列
    for i in range(n):
        C[i, n - 1] = -coeffs[i] / coeffs[n]

    # 求特征值
    roots = np.linalg.eigvals(C)

    return roots


def poly_roots_durand_kerner(coeffs: np.ndarray,
                              tol: float = 1e-12,
                              maxiter: int = 1000) -> np.ndarray:
    """
    Durand-Kerner 方法求多项式根

    也称为 Weierstrass 方法，是一种同时迭代法。

    对于 n 次多项式，同时迭代更新 n 个根的估计。

    迭代公式：
    z_i^(k+1) = z_i^(k) - p(z_i^(k)) / ∏_{j≠i} (z_i^(k) - z_j^(k))

    优点：
    - 同时找到所有根
    - 收敛速度快（二次收敛）

    缺点：
    - 对初值敏感
    - 可能收敛到相同的根

    参考：
    - Durand (1960), Kerner (1966)
    - Aberth (1973) 的改进方法

    Args:
        coeffs: 系数数组（按升幂排列）
        tol: 收敛容差
        maxiter: 最大迭代次数

    Returns:
        根数组
    """
    n = len(coeffs) - 1

    if n == 0:
        return np.array([])

    # 归一化
    coeffs = coeffs / coeffs[-1]

    # 初始猜测：在单位圆上均匀分布
    z = np.exp(2j * np.pi * np.arange(n) / n) * 0.5

    # 多项式求值函数
    def poly_eval(x):
        result = 0.0
        for c in reversed(coeffs):
            result = result * x + c
        return result

    for iteration in range(maxiter):
        z_new = z.copy()

        for i in range(n):
            # 计算分母
            denom = 1.0
            for j in range(n):
                if j != i:
                    denom *= (z[i] - z[j])

            if abs(denom) > 1e-14:
                z_new[i] = z[i] - poly_eval(z[i]) / denom

        # 检查收敛
        if np.max(np.abs(z_new - z)) < tol:
            return z_new

        z = z_new

    return z


def poly_roots(p: Union[Polynomial, np.ndarray, List],
               method: str = 'companion') -> np.ndarray:
    """
    求多项式的根

    Args:
        p: 多项式对象或系数数组
        method: 求根方法
            - 'companion': 伴随矩阵法（默认，稳定可靠）
            - 'durand_kerner': Durand-Kerner 迭代法

    Returns:
        根数组（可能包含复数）

    Examples:
        >>> p = Polynomial([6, -11, 6, -1])  # -x³ + 6x² - 11x + 6 = -(x-1)(x-2)(x-3)
        >>> roots = poly_roots(p)
        >>> roots  # [1, 2, 3] (可能有数值误差)
    """
    if isinstance(p, Polynomial):
        coeffs = p.coeffs
    else:
        coeffs = np.array(p, dtype=np.float64)

    if method == 'companion':
        return poly_roots_companion(coeffs)
    elif method == 'durand_kerner':
        return poly_roots_durand_kerner(coeffs)
    else:
        raise ValueError(f"未知方法: {method}")


# ==================== 多项式拟合 ====================

def polyfit(x: np.ndarray, y: np.ndarray, degree: int,
            rcond: Optional[float] = None) -> Polynomial:
    """
    最小二乘多项式拟合

    求 n 次多项式 p(x) 使 Σ|p(x_i) - y_i|² 最小。

    构建 Vandermonde 矩阵 V 并求解正规方程：
    V = [[1, x_0, x_0², ..., x_0^n],
         [1, x_1, x_1², ..., x_1^n],
         ...]

    正规方程：V^T V c = V^T y

    使用 QR 分解求解以提高数值稳定性。

    警告：高次多项式拟合可能导致 Runge 现象（边缘振荡）。
    对于高次逼近，建议使用 Chebyshev 多项式或样条。

    Args:
        x: 数据点 x 坐标
        y: 数据点 y 值
        degree: 多项式次数
        rcond: 奇异值截断阈值

    Returns:
        拟合多项式

    Examples:
        >>> x = np.linspace(0, 1, 10)
        >>> y = x**2 + 0.1 * np.random.randn(10)
        >>> p = polyfit(x, y, 2)
    """
    x = np.asarray(x)
    y = np.asarray(y)

    # 构建 Vandermonde 矩阵
    V = np.vander(x, degree + 1, increasing=True)

    # 使用 QR 分解求解
    Q, R = np.linalg.qr(V)
    c = np.linalg.solve(R, Q.T @ y)

    return Polynomial(c)


def polyfit_weighted(x: np.ndarray, y: np.ndarray, degree: int,
                     weights: np.ndarray) -> Polynomial:
    """
    加权最小二乘多项式拟合

    最小化 Σ w_i |p(x_i) - y_i|²

    Args:
        x: 数据点
        y: 数据值
        degree: 多项式次数
        weights: 权重

    Returns:
        拟合多项式
    """
    x = np.asarray(x)
    y = np.asarray(y)
    w = np.sqrt(np.asarray(weights))

    # 加权 Vandermonde 矩阵
    V = np.vander(x, degree + 1, increasing=True)
    Vw = V * w[:, np.newaxis]
    yw = y * w

    # 使用 QR 分解求解
    Q, R = np.linalg.qr(Vw)
    c = np.linalg.solve(R, Q.T @ yw)

    return Polynomial(c)


# ==================== 正交多项式 ====================

class LegendrePolynomial:
    """
    Legendre 多项式

    定义：在 [-1, 1] 上关于权函数 w(x) = 1 正交。

    递推关系：
    P_0(x) = 1
    P_1(x) = x
    (n+1) P_{n+1}(x) = (2n+1) x P_n(x) - n P_{n-1}(x)

    性质：
    - ∫_{-1}^{1} P_m(x) P_n(x) dx = 2/(2n+1) δ_{mn}
    - P_n(1) = 1, P_n(-1) = (-1)^n
    - n 个根都在 (-1, 1) 内

    应用：
    - Gauss-Legendre 求积
    - 球谐函数
    - 物理学中的展开
    """

    @staticmethod
    def evaluate(n: int, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
        """
        计算 P_n(x)

        使用三项递推关系。
        """
        if n == 0:
            return np.ones_like(x) if isinstance(x, np.ndarray) else 1.0
        if n == 1:
            return x

        P_prev2 = np.ones_like(x) if isinstance(x, np.ndarray) else 1.0
        P_prev1 = x

        for k in range(1, n):
            P_curr = ((2*k + 1) * x * P_prev1 - k * P_prev2) / (k + 1)
            P_prev2 = P_prev1
            P_prev1 = P_curr

        return P_prev1

    @staticmethod
    def roots(n: int) -> np.ndarray:
        """
        计算 P_n(x) 的根（Gauss-Legendre 求积节点）

        使用伴随矩阵法。
        """
        # 构建三对角伴随矩阵
        beta = np.array([k / np.sqrt((2*k-1) * (2*k+1)) for k in range(1, n)])
        J = np.diag(beta, 1) + np.diag(beta, -1)

        return np.linalg.eigvalsh(J)

    @staticmethod
    def weights(n: int) -> Tuple[np.ndarray, np.ndarray]:
        """
        计算 Gauss-Legendre 求积的节点和权重

        ∫_{-1}^{1} f(x) dx ≈ Σ w_i f(x_i)

        权重公式：w_i = 2 / ((1 - x_i²) [P_n'(x_i)]²)

        Returns:
            (节点, 权重)
        """
        # 构建三对角矩阵
        beta = np.array([k / np.sqrt((2*k-1) * (2*k+1)) for k in range(1, n)])
        J = np.diag(beta, 1) + np.diag(beta, -1)

        # 特征值是节点，特征向量用于计算权重
        eigenvalues, eigenvectors = np.linalg.eigh(J)

        # 权重 = 2 * v[0]² (v 是归一化特征向量)
        weights = 2 * eigenvectors[0, :]**2

        return eigenvalues, weights


class ChebyshevPolynomial:
    """
    Chebyshev 多项式（第一类）

    定义：T_n(cos θ) = cos(nθ)

    递推关系：
    T_0(x) = 1
    T_1(x) = x
    T_{n+1}(x) = 2x T_n(x) - T_{n-1}(x)

    性质：
    - 在 [-1, 1] 上关于权函数 w(x) = 1/√(1-x²) 正交
    - |T_n(x)| ≤ 1 对于 x ∈ [-1, 1]
    - 根：x_k = cos((2k-1)π/(2n))，k = 1, ..., n
    - 极值点：x_k = cos(kπ/n)，k = 0, ..., n

    应用：
    - 函数逼近（近似最佳一致逼近）
    - 谱方法
    - 滤波器设计
    """

    @staticmethod
    def evaluate(n: int, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
        """计算 T_n(x)"""
        if n == 0:
            return np.ones_like(x) if isinstance(x, np.ndarray) else 1.0
        if n == 1:
            return x

        T_prev2 = np.ones_like(x) if isinstance(x, np.ndarray) else 1.0
        T_prev1 = x

        for _ in range(1, n):
            T_curr = 2 * x * T_prev1 - T_prev2
            T_prev2 = T_prev1
            T_prev1 = T_curr

        return T_prev1

    @staticmethod
    def roots(n: int) -> np.ndarray:
        """T_n(x) 的根"""
        return np.cos((2 * np.arange(1, n + 1) - 1) * np.pi / (2 * n))

    @staticmethod
    def extrema(n: int) -> np.ndarray:
        """T_n(x) 的极值点（Chebyshev 节点）"""
        return np.cos(np.arange(n + 1) * np.pi / n)

    @staticmethod
    def fit(f: Callable, n: int) -> np.ndarray:
        """
        Chebyshev 展开系数

        f(x) ≈ Σ c_k T_k(x)

        使用离散正交性在 Chebyshev 节点上计算。

        Args:
            f: 要逼近的函数
            n: 展开阶数

        Returns:
            Chebyshev 系数
        """
        # Chebyshev 节点
        x = ChebyshevPolynomial.extrema(n)
        y = np.array([f(xi) for xi in x])

        # 使用 DCT 计算系数
        c = np.zeros(n + 1)
        for k in range(n + 1):
            c[k] = np.sum(y * ChebyshevPolynomial.evaluate(k, x))
            c[k] *= 2.0 / n
            if k == 0 or k == n:
                c[k] *= 0.5

        return c


class HermitePolynomial:
    """
    Hermite 多项式（概率论者版本）

    定义：H_n(x) = (-1)^n e^(x²/2) d^n/dx^n e^(-x²/2)

    递推关系：
    H_0(x) = 1
    H_1(x) = x
    H_{n+1}(x) = x H_n(x) - n H_{n-1}(x)

    应用：
    - 量子力学（谐振子）
    - 概率论（Hermite 展开）
    - Gauss-Hermite 求积
    """

    @staticmethod
    def evaluate(n: int, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
        """计算 H_n(x)（概率论者版本）"""
        if n == 0:
            return np.ones_like(x) if isinstance(x, np.ndarray) else 1.0
        if n == 1:
            return x

        H_prev2 = np.ones_like(x) if isinstance(x, np.ndarray) else 1.0
        H_prev1 = x

        for k in range(1, n):
            H_curr = x * H_prev1 - k * H_prev2
            H_prev2 = H_prev1
            H_prev1 = H_curr

        return H_prev1


class LaguerrePolynomial:
    """
    Laguerre 多项式

    定义：L_n(x) = e^x/n! d^n/dx^n (x^n e^(-x))

    递推关系：
    L_0(x) = 1
    L_1(x) = 1 - x
    (n+1) L_{n+1}(x) = (2n + 1 - x) L_n(x) - n L_{n-1}(x)

    应用：
    - 量子力学（氢原子径向波函数）
    - Gauss-Laguerre 求积
    """

    @staticmethod
    def evaluate(n: int, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
        """计算 L_n(x)"""
        if n == 0:
            return np.ones_like(x) if isinstance(x, np.ndarray) else 1.0
        if n == 1:
            return 1 - x

        L_prev2 = np.ones_like(x) if isinstance(x, np.ndarray) else 1.0
        L_prev1 = 1 - x

        for k in range(1, n):
            L_curr = ((2*k + 1 - x) * L_prev1 - k * L_prev2) / (k + 1)
            L_prev2 = L_prev1
            L_prev1 = L_curr

        return L_prev1
