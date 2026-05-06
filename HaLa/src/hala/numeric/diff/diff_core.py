"""
HaLa 数值微分核心算法库

完整的数值微分实现，对标 MATLAB 的数值微分功能。

功能模块：
- 有限差分法（前向、后向、中心差分）
- 高阶导数计算
- Richardson 外推加速
- 自动微分（前向模式）
- 梯度、Jacobian、Hessian 计算
- 边值问题的差分格式

算法参考：
- Burden & Faires: "Numerical Analysis"
- Press et al.: "Numerical Recipes"
- Griewank & Walther: "Evaluating Derivatives"

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable
import math


# ==================== 第一部分：有限差分 ====================

def diff_forward(f: Callable, x: float, h: float = 1e-8) -> float:
    """
    前向差分（一阶）

    f'(x) ≈ (f(x+h) - f(x)) / h

    误差：O(h)

    Args:
        f: 函数
        x: 求导点
        h: 步长

    Returns:
        导数近似值
    """
    return (f(x + h) - f(x)) / h


def diff_backward(f: Callable, x: float, h: float = 1e-8) -> float:
    """
    后向差分（一阶）

    f'(x) ≈ (f(x) - f(x-h)) / h

    误差：O(h)

    Args:
        f: 函数
        x: 求导点
        h: 步长

    Returns:
        导数近似值
    """
    return (f(x) - f(x - h)) / h


def diff_central(f: Callable, x: float, h: float = 1e-5) -> float:
    """
    中心差分（一阶）

    f'(x) ≈ (f(x+h) - f(x-h)) / (2h)

    误差：O(h²)，比前向/后向差分更精确

    Args:
        f: 函数
        x: 求导点
        h: 步长

    Returns:
        导数近似值
    """
    return (f(x + h) - f(x - h)) / (2 * h)


def diff_5point(f: Callable, x: float, h: float = 1e-4) -> float:
    """
    五点差分公式（一阶）

    f'(x) ≈ (-f(x+2h) + 8f(x+h) - 8f(x-h) + f(x-2h)) / (12h)

    误差：O(h⁴)

    Args:
        f: 函数
        x: 求导点
        h: 步长

    Returns:
        导数近似值
    """
    return (-f(x + 2*h) + 8*f(x + h) - 8*f(x - h) + f(x - 2*h)) / (12 * h)


def diff2_central(f: Callable, x: float, h: float = 1e-4) -> float:
    """
    二阶导数（中心差分）

    f''(x) ≈ (f(x+h) - 2f(x) + f(x-h)) / h²

    误差：O(h²)

    Args:
        f: 函数
        x: 求导点
        h: 步长

    Returns:
        二阶导数近似值
    """
    return (f(x + h) - 2*f(x) + f(x - h)) / (h * h)


def diff2_5point(f: Callable, x: float, h: float = 1e-3) -> float:
    """
    二阶导数（五点公式）

    f''(x) ≈ (-f(x+2h) + 16f(x+h) - 30f(x) + 16f(x-h) - f(x-2h)) / (12h²)

    误差：O(h⁴)

    Args:
        f: 函数
        x: 求导点
        h: 步长

    Returns:
        二阶导数近似值
    """
    return (-f(x + 2*h) + 16*f(x + h) - 30*f(x) + 16*f(x - h) - f(x - 2*h)) / (12 * h * h)


def diffn(f: Callable, x: float, n: int = 1, h: float = 1e-3) -> float:
    """
    n 阶导数（使用有限差分）

    使用递归中心差分计算。

    Args:
        f: 函数
        x: 求导点
        n: 导数阶数
        h: 步长

    Returns:
        n 阶导数近似值
    """
    if n == 0:
        return f(x)
    elif n == 1:
        return diff_central(f, x, h)
    elif n == 2:
        return diff2_central(f, x, h)
    else:
        # 递归：f^(n)(x) ≈ (f^(n-1)(x+h) - f^(n-1)(x-h)) / (2h)
        def f_n_minus_1(t):
            return diffn(f, t, n - 1, h)
        return diff_central(f_n_minus_1, x, h)


# ==================== 第二部分：Richardson 外推 ====================

def richardson_derivative(f: Callable, x: float, h: float = 0.1,
                          order: int = 1, n_extrapolations: int = 4) -> float:
    """
    Richardson 外推求导数

    通过组合不同步长的差分估计来消除低阶误差项。

    算法：
    D(h) = f'(x) + a₂h² + a₄h⁴ + ...
    D(h/2) = f'(x) + a₂(h/2)² + a₄(h/2)⁴ + ...

    改进估计：D_improved = (4·D(h/2) - D(h)) / 3

    这消除了 O(h²) 误差，得到 O(h⁴) 精度。

    参考：
    - Richardson (1911): "The Approximate Arithmetical Solution"
    - Press et al., "Numerical Recipes", Chapter 5.7

    Args:
        f: 函数
        x: 求导点
        h: 初始步长
        order: 导数阶数（1 或 2）
        n_extrapolations: 外推次数

    Returns:
        导数估计值

    Examples:
        >>> f = lambda x: np.sin(x)
        >>> richardson_derivative(f, 0)  # cos(0) = 1
        0.9999999999999998
    """
    # 构建 Romberg 表
    D = np.zeros((n_extrapolations, n_extrapolations))

    # 第一列：不同步长的差分估计
    for i in range(n_extrapolations):
        hi = h / (2 ** i)
        if order == 1:
            D[i, 0] = diff_central(f, x, hi)
        else:
            D[i, 0] = diff2_central(f, x, hi)

    # Richardson 外推
    for j in range(1, n_extrapolations):
        for i in range(j, n_extrapolations):
            # D[i,j] = (4^j · D[i,j-1] - D[i-1,j-1]) / (4^j - 1)
            factor = 4 ** j
            D[i, j] = (factor * D[i, j-1] - D[i-1, j-1]) / (factor - 1)

    return D[n_extrapolations - 1, n_extrapolations - 1]


def derivative(f: Callable, x: float, n: int = 1,
               method: str = 'richardson', **kwargs) -> float:
    """
    通用导数计算接口

    Args:
        f: 函数
        x: 求导点
        n: 导数阶数
        method: 方法
            'forward': 前向差分
            'central': 中心差分
            '5point': 五点公式
            'richardson': Richardson 外推（默认，最精确）
        **kwargs: 方法特定参数

    Returns:
        导数值
    """
    h = kwargs.get('h', None)

    if method == 'forward':
        if h is None:
            h = 1e-8
        if n == 1:
            return diff_forward(f, x, h)
        else:
            def f_deriv(t):
                return derivative(f, t, n - 1, method, h=h)
            return diff_forward(f_deriv, x, h)

    elif method == 'central':
        if h is None:
            h = 1e-5
        return diffn(f, x, n, h)

    elif method == '5point':
        if h is None:
            h = 1e-4
        if n == 1:
            return diff_5point(f, x, h)
        elif n == 2:
            return diff2_5point(f, x, h)
        else:
            def f_deriv(t):
                return derivative(f, t, n - 1, method, h=h)
            return diff_5point(f_deriv, x, h)

    elif method == 'richardson':
        if h is None:
            h = 0.1
        n_extrap = kwargs.get('n_extrapolations', 6)
        if n <= 2:
            return richardson_derivative(f, x, h, n, n_extrap)
        else:
            def f_deriv(t):
                return richardson_derivative(f, t, h, n - 1, n_extrap)
            return richardson_derivative(f_deriv, x, h, 1, n_extrap)

    else:
        raise ValueError(f"未知方法: {method}")


# ==================== 第三部分：多元函数导数 ====================

def gradient(f: Callable, x: np.ndarray, h: float = 1e-5) -> np.ndarray:
    """
    计算梯度（多元函数的一阶偏导数向量）

    ∇f = [∂f/∂x₁, ∂f/∂x₂, ..., ∂f/∂xₙ]

    使用中心差分。

    Args:
        f: 标量函数 f: R^n → R
        x: 求导点
        h: 步长

    Returns:
        梯度向量

    Examples:
        >>> f = lambda x: x[0]**2 + x[1]**2
        >>> gradient(f, np.array([1.0, 2.0]))
        array([2., 4.])
    """
    x = np.asarray(x, dtype=float)
    n = len(x)
    grad = np.zeros(n)

    for i in range(n):
        x_plus = x.copy()
        x_minus = x.copy()
        x_plus[i] += h
        x_minus[i] -= h
        grad[i] = (f(x_plus) - f(x_minus)) / (2 * h)

    return grad


def jacobian(f: Callable, x: np.ndarray, h: float = 1e-5) -> np.ndarray:
    """
    计算 Jacobian 矩阵

    对于 f: R^n → R^m，Jacobian 是 m×n 矩阵：
    J[i,j] = ∂fᵢ/∂xⱼ

    Args:
        f: 向量值函数 f: R^n → R^m
        x: 求导点
        h: 步长

    Returns:
        Jacobian 矩阵

    Examples:
        >>> f = lambda x: np.array([x[0]**2, x[0]*x[1]])
        >>> jacobian(f, np.array([1.0, 2.0]))
        array([[2., 0.],
               [2., 1.]])
    """
    x = np.asarray(x, dtype=float)
    n = len(x)

    # 先评估一次以确定输出维度
    f0 = np.atleast_1d(f(x))
    m = len(f0)

    J = np.zeros((m, n))

    for j in range(n):
        x_plus = x.copy()
        x_minus = x.copy()
        x_plus[j] += h
        x_minus[j] -= h

        f_plus = np.atleast_1d(f(x_plus))
        f_minus = np.atleast_1d(f(x_minus))

        J[:, j] = (f_plus - f_minus) / (2 * h)

    return J


def hessian(f: Callable, x: np.ndarray, h: float = 1e-4) -> np.ndarray:
    """
    计算 Hessian 矩阵（二阶偏导数矩阵）

    H[i,j] = ∂²f/(∂xᵢ∂xⱼ)

    对角元素：使用标准二阶差分
    非对角元素：使用混合偏导公式

    ∂²f/(∂xᵢ∂xⱼ) ≈ (f(x+hᵢ+hⱼ) - f(x+hᵢ-hⱼ) - f(x-hᵢ+hⱼ) + f(x-hᵢ-hⱼ)) / (4h²)

    Args:
        f: 标量函数 f: R^n → R
        x: 求导点
        h: 步长

    Returns:
        Hessian 矩阵

    Examples:
        >>> f = lambda x: x[0]**2 + x[0]*x[1] + x[1]**2
        >>> hessian(f, np.array([1.0, 1.0]))
        array([[2., 1.],
               [1., 2.]])
    """
    x = np.asarray(x, dtype=float)
    n = len(x)
    H = np.zeros((n, n))

    f0 = f(x)

    # 对角元素
    for i in range(n):
        x_plus = x.copy()
        x_minus = x.copy()
        x_plus[i] += h
        x_minus[i] -= h

        H[i, i] = (f(x_plus) - 2 * f0 + f(x_minus)) / (h * h)

    # 非对角元素
    for i in range(n):
        for j in range(i + 1, n):
            x_pp = x.copy()
            x_pm = x.copy()
            x_mp = x.copy()
            x_mm = x.copy()

            x_pp[i] += h
            x_pp[j] += h
            x_pm[i] += h
            x_pm[j] -= h
            x_mp[i] -= h
            x_mp[j] += h
            x_mm[i] -= h
            x_mm[j] -= h

            H[i, j] = (f(x_pp) - f(x_pm) - f(x_mp) + f(x_mm)) / (4 * h * h)
            H[j, i] = H[i, j]  # 对称

    return H


def directional_derivative(f: Callable, x: np.ndarray,
                           v: np.ndarray, h: float = 1e-5) -> float:
    """
    方向导数

    D_v f(x) = ∇f(x) · v/||v|| = lim_{t→0} (f(x + t·v) - f(x)) / t

    Args:
        f: 标量函数
        x: 求导点
        v: 方向向量
        h: 步长

    Returns:
        方向导数值
    """
    x = np.asarray(x, dtype=float)
    v = np.asarray(v, dtype=float)

    # 归一化方向向量
    v_norm = v / np.linalg.norm(v)

    return (f(x + h * v_norm) - f(x - h * v_norm)) / (2 * h)


def laplacian(f: Callable, x: np.ndarray, h: float = 1e-4) -> float:
    """
    Laplacian（Hessian 的迹）

    ∇²f = Σ ∂²f/∂xᵢ²

    Args:
        f: 标量函数
        x: 求导点
        h: 步长

    Returns:
        Laplacian 值
    """
    x = np.asarray(x, dtype=float)
    n = len(x)

    f0 = f(x)
    lap = 0.0

    for i in range(n):
        x_plus = x.copy()
        x_minus = x.copy()
        x_plus[i] += h
        x_minus[i] -= h

        lap += (f(x_plus) - 2 * f0 + f(x_minus)) / (h * h)

    return lap


# ==================== 第四部分：自动微分 ====================

class DualNumber:
    """
    对偶数（Dual Number）

    对偶数形式：a + b·ε，其中 ε² = 0

    用于实现前向模式自动微分。

    性质：
    - (a + b·ε) + (c + d·ε) = (a+c) + (b+d)·ε
    - (a + b·ε) · (c + d·ε) = ac + (ad + bc)·ε
    - f(a + b·ε) = f(a) + f'(a)·b·ε

    这允许在计算函数值的同时精确计算导数。

    参考：
    - Griewank & Walther: "Evaluating Derivatives"
    - Baydin et al.: "Automatic Differentiation in Machine Learning: a Survey"

    Examples:
        >>> x = DualNumber(2, 1)  # x = 2, dx/dx = 1
        >>> y = x ** 2  # y = 4, dy/dx = 4
        >>> y.real, y.dual
        (4.0, 4.0)
    """

    def __init__(self, real: float, dual: float = 0.0):
        """
        创建对偶数

        Args:
            real: 实部（函数值）
            dual: 对偶部（导数值）
        """
        self.real = float(real)
        self.dual = float(dual)

    def __repr__(self):
        return f"DualNumber({self.real}, {self.dual})"

    def __add__(self, other):
        if isinstance(other, DualNumber):
            return DualNumber(self.real + other.real, self.dual + other.dual)
        return DualNumber(self.real + other, self.dual)

    def __radd__(self, other):
        return self.__add__(other)

    def __sub__(self, other):
        if isinstance(other, DualNumber):
            return DualNumber(self.real - other.real, self.dual - other.dual)
        return DualNumber(self.real - other, self.dual)

    def __rsub__(self, other):
        return DualNumber(other - self.real, -self.dual)

    def __mul__(self, other):
        if isinstance(other, DualNumber):
            # (a + b·ε)(c + d·ε) = ac + (ad + bc)·ε
            return DualNumber(
                self.real * other.real,
                self.real * other.dual + self.dual * other.real
            )
        return DualNumber(self.real * other, self.dual * other)

    def __rmul__(self, other):
        return self.__mul__(other)

    def __truediv__(self, other):
        if isinstance(other, DualNumber):
            # (a + b·ε)/(c + d·ε) = a/c + (bc - ad)/c²·ε
            return DualNumber(
                self.real / other.real,
                (self.dual * other.real - self.real * other.dual) / (other.real ** 2)
            )
        return DualNumber(self.real / other, self.dual / other)

    def __rtruediv__(self, other):
        # other / self
        return DualNumber(other, 0).__truediv__(self)

    def __pow__(self, n):
        if isinstance(n, DualNumber):
            # a^b = exp(b·ln(a))
            if self.real <= 0:
                raise ValueError("负数的幂次需要复数支持")
            ln_self = DualNumber(math.log(self.real), self.dual / self.real)
            return (n * ln_self).exp()
        # a^n
        return DualNumber(
            self.real ** n,
            n * (self.real ** (n - 1)) * self.dual
        )

    def __neg__(self):
        return DualNumber(-self.real, -self.dual)

    def __abs__(self):
        if self.real >= 0:
            return DualNumber(self.real, self.dual)
        return DualNumber(-self.real, -self.dual)

    # 数学函数
    def sin(self):
        return DualNumber(math.sin(self.real), math.cos(self.real) * self.dual)

    def cos(self):
        return DualNumber(math.cos(self.real), -math.sin(self.real) * self.dual)

    def tan(self):
        c = math.cos(self.real)
        return DualNumber(math.tan(self.real), self.dual / (c * c))

    def exp(self):
        e = math.exp(self.real)
        return DualNumber(e, e * self.dual)

    def log(self):
        return DualNumber(math.log(self.real), self.dual / self.real)

    def sqrt(self):
        s = math.sqrt(self.real)
        return DualNumber(s, self.dual / (2 * s))

    def sinh(self):
        return DualNumber(math.sinh(self.real), math.cosh(self.real) * self.dual)

    def cosh(self):
        return DualNumber(math.cosh(self.real), math.sinh(self.real) * self.dual)

    def tanh(self):
        t = math.tanh(self.real)
        return DualNumber(t, (1 - t * t) * self.dual)


# 对偶数版本的数学函数
def dual_sin(x: DualNumber) -> DualNumber:
    return x.sin()

def dual_cos(x: DualNumber) -> DualNumber:
    return x.cos()

def dual_tan(x: DualNumber) -> DualNumber:
    return x.tan()

def dual_exp(x: DualNumber) -> DualNumber:
    return x.exp()

def dual_log(x: DualNumber) -> DualNumber:
    return x.log()

def dual_sqrt(x: DualNumber) -> DualNumber:
    return x.sqrt()


def autodiff(f: Callable, x: float) -> Tuple[float, float]:
    """
    使用自动微分计算函数值和导数

    前向模式自动微分，使用对偶数。

    Args:
        f: 函数（必须使用对偶数兼容的操作）
        x: 求导点

    Returns:
        (函数值, 导数值)

    Examples:
        >>> def f(x):
        ...     return x ** 2 + dual_sin(x)
        >>> autodiff(f, 0)
        (0.0, 1.0)  # f(0) = 0, f'(0) = 0 + cos(0) = 1
    """
    x_dual = DualNumber(x, 1.0)  # dx/dx = 1
    result = f(x_dual)
    return result.real, result.dual


def autodiff_gradient(f: Callable, x: np.ndarray) -> Tuple[float, np.ndarray]:
    """
    使用自动微分计算梯度

    对每个变量分别应用自动微分。

    Args:
        f: 多元函数
        x: 求导点

    Returns:
        (函数值, 梯度)
    """
    x = np.asarray(x)
    n = len(x)
    grad = np.zeros(n)

    # 计算函数值
    f_val = f(x)

    # 对每个变量求偏导
    for i in range(n):
        def f_i(xi):
            x_copy = x.copy()
            if isinstance(xi, DualNumber):
                x_copy[i] = xi.real
                # 创建对偶数版本
                x_dual = [DualNumber(xj, 0) for xj in x_copy]
                x_dual[i] = xi
                return f(x_dual)
            else:
                x_copy[i] = xi
                return f(x_copy)

        _, grad[i] = autodiff(lambda t: f_i(t), x[i])

    return f_val, grad


# ==================== 第五部分：差分格式（用于 PDE）====================

def diff_matrix_1d(n: int, dx: float, order: int = 1,
                   bc: str = 'dirichlet') -> np.ndarray:
    """
    一维差分矩阵

    构建用于求解 PDE 的差分矩阵。

    Args:
        n: 网格点数
        dx: 网格间距
        order: 导数阶数（1 或 2）
        bc: 边界条件类型
            'dirichlet': Dirichlet（固定值）
            'neumann': Neumann（固定导数）
            'periodic': 周期边界

    Returns:
        差分矩阵

    Examples:
        >>> D = diff_matrix_1d(5, 0.1, order=2)
        >>> # D @ u ≈ d²u/dx²
    """
    if order == 1:
        # 一阶中心差分
        D = np.zeros((n, n))
        for i in range(1, n - 1):
            D[i, i - 1] = -1 / (2 * dx)
            D[i, i + 1] = 1 / (2 * dx)

        if bc == 'periodic':
            D[0, -1] = -1 / (2 * dx)
            D[0, 1] = 1 / (2 * dx)
            D[-1, -2] = -1 / (2 * dx)
            D[-1, 0] = 1 / (2 * dx)
        elif bc == 'neumann':
            # 使用单边差分
            D[0, 0] = -1 / dx
            D[0, 1] = 1 / dx
            D[-1, -2] = -1 / dx
            D[-1, -1] = 1 / dx

    elif order == 2:
        # 二阶中心差分
        D = np.zeros((n, n))
        dx2 = dx * dx

        for i in range(1, n - 1):
            D[i, i - 1] = 1 / dx2
            D[i, i] = -2 / dx2
            D[i, i + 1] = 1 / dx2

        if bc == 'periodic':
            D[0, -1] = 1 / dx2
            D[0, 0] = -2 / dx2
            D[0, 1] = 1 / dx2
            D[-1, -2] = 1 / dx2
            D[-1, -1] = -2 / dx2
            D[-1, 0] = 1 / dx2
        elif bc == 'dirichlet':
            # 边界点设为零（或其他固定值）
            D[0, 0] = 1
            D[0, 1] = 0
            D[-1, -1] = 1
            D[-1, -2] = 0
        elif bc == 'neumann':
            # 使用虚拟点方法
            D[0, 0] = -2 / dx2
            D[0, 1] = 2 / dx2
            D[-1, -1] = -2 / dx2
            D[-1, -2] = 2 / dx2

    else:
        raise ValueError(f"不支持的导数阶数: {order}")

    return D


def laplacian_matrix_2d(nx: int, ny: int, dx: float, dy: float,
                        bc: str = 'dirichlet') -> np.ndarray:
    """
    二维 Laplacian 差分矩阵

    ∇²u = ∂²u/∂x² + ∂²u/∂y²

    使用五点差分格式。

    Args:
        nx: x 方向网格点数
        ny: y 方向网格点数
        dx: x 方向网格间距
        dy: y 方向网格间距
        bc: 边界条件

    Returns:
        Laplacian 矩阵（稀疏格式更好，这里用密集矩阵演示）
    """
    n = nx * ny
    L = np.zeros((n, n))

    dx2 = dx * dx
    dy2 = dy * dy

    for j in range(ny):
        for i in range(nx):
            idx = j * nx + i

            # 中心点
            L[idx, idx] = -2 / dx2 - 2 / dy2

            # x 方向邻居
            if i > 0:
                L[idx, idx - 1] = 1 / dx2
            if i < nx - 1:
                L[idx, idx + 1] = 1 / dx2

            # y 方向邻居
            if j > 0:
                L[idx, idx - nx] = 1 / dy2
            if j < ny - 1:
                L[idx, idx + nx] = 1 / dy2

    # 边界条件处理
    if bc == 'dirichlet':
        # 边界点设为单位行（值由右端向量指定）
        for j in range(ny):
            for i in range(nx):
                if i == 0 or i == nx - 1 or j == 0 or j == ny - 1:
                    idx = j * nx + i
                    L[idx, :] = 0
                    L[idx, idx] = 1

    return L


# ==================== 第六部分：数值积分（求导的逆运算）====================

def cumtrapz(y: np.ndarray, x: Optional[np.ndarray] = None,
             dx: float = 1.0, initial: float = 0.0) -> np.ndarray:
    """
    累积梯形积分

    计算 F(x) = ∫₀ˣ f(t) dt

    Args:
        y: 函数值
        x: 自变量值（可选）
        dx: 均匀间距（如果 x 未指定）
        initial: 初始值

    Returns:
        累积积分值
    """
    y = np.asarray(y)

    if x is None:
        d = dx
    else:
        x = np.asarray(x)
        d = np.diff(x)

    # 梯形规则
    integral = np.zeros(len(y))
    integral[0] = initial

    for i in range(1, len(y)):
        if isinstance(d, np.ndarray):
            integral[i] = integral[i - 1] + 0.5 * (y[i] + y[i - 1]) * d[i - 1]
        else:
            integral[i] = integral[i - 1] + 0.5 * (y[i] + y[i - 1]) * d

    return integral


# ==================== 导出 ====================

__all__ = [
    # 有限差分
    'diff_forward', 'diff_backward', 'diff_central',
    'diff_5point', 'diff2_central', 'diff2_5point', 'diffn',

    # Richardson 外推
    'richardson_derivative', 'derivative',

    # 多元函数导数
    'gradient', 'jacobian', 'hessian',
    'directional_derivative', 'laplacian',

    # 自动微分
    'DualNumber', 'autodiff', 'autodiff_gradient',
    'dual_sin', 'dual_cos', 'dual_tan', 'dual_exp', 'dual_log', 'dual_sqrt',

    # 差分格式
    'diff_matrix_1d', 'laplacian_matrix_2d',

    # 数值积分
    'cumtrapz',
]
