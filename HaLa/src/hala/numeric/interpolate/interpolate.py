"""
HaLa 插值与样条系统

完整的插值算法库，对标 MATLAB 的 interp1, spline, pchip 等。

功能：
- 多项式插值（Lagrange, Newton, Neville）
- 样条插值（三次样条、B样条、NURBS）
- 分段插值（线性、Hermite、PCHIP）
- 多维插值（双线性、双三次）
- 径向基函数插值（RBF）

算法参考：
- de Boor (2001): "A Practical Guide to Splines"
- Press et al.: "Numerical Recipes"
- Burden & Faires: "Numerical Analysis"
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable
import math


# ==================== 第一部分：多项式插值 ====================

def lagrange_interpolate(x_data: np.ndarray, y_data: np.ndarray,
                         x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
    """
    Lagrange 插值

    构造通过所有数据点的唯一多项式。

    Lagrange 插值公式：
    p(x) = Σ y_i · L_i(x)

    其中 L_i(x) = ∏_{j≠i} (x - x_j) / (x_i - x_j)

    复杂度：O(n²) 预处理，O(n) 每次求值

    警告：高次多项式插值可能导致 Runge 现象。

    Args:
        x_data: 插值节点
        y_data: 节点函数值
        x: 求值点

    Returns:
        插值结果

    Examples:
        >>> x_data = np.array([0, 1, 2])
        >>> y_data = np.array([1, 3, 2])
        >>> lagrange_interpolate(x_data, y_data, 1.5)
    """
    n = len(x_data)

    if isinstance(x, np.ndarray):
        result = np.zeros_like(x, dtype=np.float64)
        for xi_idx, xi in enumerate(x):
            for i in range(n):
                L_i = 1.0
                for j in range(n):
                    if i != j:
                        L_i *= (xi - x_data[j]) / (x_data[i] - x_data[j])
                result[xi_idx] += y_data[i] * L_i
        return result
    else:
        result = 0.0
        for i in range(n):
            L_i = 1.0
            for j in range(n):
                if i != j:
                    L_i *= (x - x_data[j]) / (x_data[i] - x_data[j])
            result += y_data[i] * L_i
        return result


def newton_divided_differences(x_data: np.ndarray,
                               y_data: np.ndarray) -> np.ndarray:
    """
    计算 Newton 差商表

    差商定义：
    f[x_i] = y_i
    f[x_i, x_{i+1}] = (f[x_{i+1}] - f[x_i]) / (x_{i+1} - x_i)
    f[x_i, ..., x_{i+k}] = (f[x_{i+1}, ..., x_{i+k}] - f[x_i, ..., x_{i+k-1}]) / (x_{i+k} - x_i)

    Returns:
        差商系数数组
    """
    n = len(x_data)
    coef = y_data.copy().astype(np.float64)

    for j in range(1, n):
        for i in range(n - 1, j - 1, -1):
            coef[i] = (coef[i] - coef[i - 1]) / (x_data[i] - x_data[i - j])

    return coef


def newton_interpolate(x_data: np.ndarray, y_data: np.ndarray,
                       x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
    """
    Newton 插值

    使用差商形式：
    p(x) = f[x_0] + f[x_0,x_1](x-x_0) + f[x_0,x_1,x_2](x-x_0)(x-x_1) + ...

    优点：
    - 添加新点时可以增量更新
    - 使用 Horner 类似的嵌套形式求值更快

    Args:
        x_data: 插值节点
        y_data: 节点函数值
        x: 求值点

    Returns:
        插值结果
    """
    coef = newton_divided_differences(x_data, y_data)
    n = len(x_data)

    # 使用嵌套形式求值（类似 Horner）
    if isinstance(x, np.ndarray):
        result = np.full_like(x, coef[-1], dtype=np.float64)
        for i in range(n - 2, -1, -1):
            result = result * (x - x_data[i]) + coef[i]
        return result
    else:
        result = coef[-1]
        for i in range(n - 2, -1, -1):
            result = result * (x - x_data[i]) + coef[i]
        return result


def neville_interpolate(x_data: np.ndarray, y_data: np.ndarray,
                        x: float) -> Tuple[float, float]:
    """
    Neville 算法

    递归计算插值多项式的值，同时提供误差估计。

    Neville 表：
    P_i = y_i
    P_{i,i+1,...,i+k} = ((x - x_{i+k}) P_{i,...,i+k-1} - (x - x_i) P_{i+1,...,i+k}) / (x_i - x_{i+k})

    优点：
    - 可以估计插值误差
    - 适合交互式计算

    Args:
        x_data: 插值节点
        y_data: 节点函数值
        x: 求值点

    Returns:
        (插值值, 误差估计)
    """
    n = len(x_data)
    P = y_data.copy().astype(np.float64)
    C = y_data.copy().astype(np.float64)
    D = y_data.copy().astype(np.float64)

    # 找最接近的点
    ns = 0
    dif = abs(x - x_data[0])
    for i in range(1, n):
        dift = abs(x - x_data[i])
        if dift < dif:
            ns = i
            dif = dift

    y = P[ns]
    ns -= 1

    for m in range(1, n):
        for i in range(n - m):
            ho = x_data[i] - x
            hp = x_data[i + m] - x
            w = C[i + 1] - D[i]
            den = ho - hp
            if den == 0:
                raise ValueError("两个节点相同")
            den = w / den
            D[i] = hp * den
            C[i] = ho * den

        if 2 * (ns + 1) < n - m:
            dy = C[ns + 1]
        else:
            dy = D[ns]
            ns -= 1
        y += dy

    return y, abs(dy)


# ==================== 第二部分：样条插值 ====================

def _prepare_xy(x: np.ndarray, y: np.ndarray, min_points: int = 2) -> Tuple[np.ndarray, np.ndarray]:
    x_arr = np.asarray(x, dtype=np.float64)
    y_arr = np.asarray(y, dtype=np.float64)

    if x_arr.ndim != 1 or y_arr.ndim != 1:
        raise ValueError("x and y must be 1D arrays")
    if x_arr.shape != y_arr.shape:
        raise ValueError("x and y must have the same length")
    if x_arr.size < min_points:
        raise ValueError(f"at least {min_points} points are required")
    if not np.all(np.diff(x_arr) > 0):
        raise ValueError("x must be strictly increasing")

    return x_arr, y_arr


def _normalize_bc_type(bc_type: str) -> str:
    key = str(bc_type).strip().lower().replace("_", "-")
    if key in {"natural", "clamped", "not-a-knot", "periodic"}:
        return key
    raise ValueError(f"unknown boundary condition: {bc_type}")


def _solve_cubic_second_derivatives(
    x: np.ndarray,
    y: np.ndarray,
    bc_type: str,
    bc_values: Optional[Tuple[float, float]],
) -> Tuple[np.ndarray, np.ndarray]:
    n = x.size
    h = np.diff(x)
    system = np.zeros((n, n), dtype=np.float64)
    rhs = np.zeros(n, dtype=np.float64)

    for i in range(1, n - 1):
        system[i, i - 1] = h[i - 1]
        system[i, i] = 2.0 * (h[i - 1] + h[i])
        system[i, i + 1] = h[i]
        rhs[i] = 6.0 * (
            (y[i + 1] - y[i]) / h[i]
            - (y[i] - y[i - 1]) / h[i - 1]
        )

    if bc_type == "natural":
        system[0, 0] = 1.0
        system[-1, -1] = 1.0
    elif bc_type == "clamped":
        if bc_values is None or len(bc_values) != 2:
            raise ValueError("clamped boundary requires two slope values")
        left_slope = float(bc_values[0])
        right_slope = float(bc_values[1])
        system[0, 0] = 2.0 * h[0]
        system[0, 1] = h[0]
        rhs[0] = 6.0 * (((y[1] - y[0]) / h[0]) - left_slope)
        system[-1, -2] = h[-1]
        system[-1, -1] = 2.0 * h[-1]
        rhs[-1] = 6.0 * (right_slope - ((y[-1] - y[-2]) / h[-1]))
    elif bc_type == "not-a-knot":
        if n < 4:
            raise ValueError("not-a-knot boundary requires at least 4 points")
        system[0, 0] = h[1]
        system[0, 1] = -(h[0] + h[1])
        system[0, 2] = h[0]
        system[-1, -3] = h[-1]
        system[-1, -2] = -(h[-2] + h[-1])
        system[-1, -1] = h[-2]
    elif bc_type == "periodic":
        if n < 3:
            raise ValueError("periodic boundary requires at least 3 points")
        scale = max(1.0, abs(float(y[0])), abs(float(y[-1])))
        if abs(float(y[0]) - float(y[-1])) > 1e-10 * scale:
            raise ValueError("periodic boundary requires y[0] == y[-1]")
        left_slope = (y[1] - y[0]) / h[0]
        right_slope = (y[-1] - y[-2]) / h[-1]
        system[0, 0] = 1.0
        system[0, -1] = -1.0
        system[-1, 0] = 2.0 * h[0]
        system[-1, 1] = h[0]
        system[-1, -2] = h[-1]
        system[-1, -1] = 2.0 * h[-1]
        rhs[-1] = 6.0 * (left_slope - right_slope)

    try:
        second_derivatives = np.linalg.solve(system, rhs)
    except np.linalg.LinAlgError as exc:
        raise ValueError("failed to solve cubic spline system") from exc

    return h, second_derivatives


def _akima_slopes(x: np.ndarray, y: np.ndarray) -> np.ndarray:
    n = x.size
    h = np.diff(x)
    delta = np.diff(y) / h

    if n == 2:
        return np.array([delta[0], delta[0]], dtype=np.float64)
    if n < 5:
        slopes = np.empty(n, dtype=np.float64)
        slopes[0] = delta[0]
        slopes[-1] = delta[-1]
        if n > 2:
            slopes[1:-1] = 0.5 * (delta[:-1] + delta[1:])
        return slopes

    extended = np.empty(delta.size + 4, dtype=np.float64)
    extended[2:-2] = delta
    extended[1] = 2.0 * extended[2] - extended[3]
    extended[0] = 2.0 * extended[1] - extended[2]
    extended[-2] = 2.0 * extended[-3] - extended[-4]
    extended[-1] = 2.0 * extended[-2] - extended[-3]

    slopes = np.empty(n, dtype=np.float64)
    for i in range(n):
        w1 = abs(extended[i + 3] - extended[i + 2])
        w2 = abs(extended[i + 1] - extended[i])
        if w1 + w2 <= 1e-300:
            slopes[i] = 0.5 * (extended[i + 1] + extended[i + 2])
        else:
            slopes[i] = (w1 * extended[i + 1] + w2 * extended[i + 2]) / (w1 + w2)
    return slopes


def _solve_quadratic_node_slopes(
    x: np.ndarray,
    y: np.ndarray,
    bc_type: str,
    bc_values: Optional[Tuple[float, float]],
) -> Tuple[np.ndarray, np.ndarray]:
    resolved_bc_type = _normalize_bc_type(bc_type)
    h = np.diff(x)
    delta = np.diff(y) / h
    n = x.size

    if n == 2:
        slopes = np.array([delta[0], delta[0]], dtype=np.float64)
        if resolved_bc_type == "clamped" and bc_values is not None:
            left_slope = float(bc_values[0])
            right_slope = float(bc_values[1])
            scale = max(1.0, abs(left_slope), abs(right_slope), abs(delta[0]))
            if abs(left_slope - delta[0]) > 1e-10 * scale or abs(right_slope - delta[0]) > 1e-10 * scale:
                raise ValueError("quadratic spline with two points reduces to a line and cannot honor distinct clamped slopes")
        return h, slopes

    system = np.zeros((n, n), dtype=np.float64)
    rhs = np.zeros(n, dtype=np.float64)

    for i in range(n - 1):
        system[i + 1, i] = 1.0
        system[i + 1, i + 1] = 1.0
        rhs[i + 1] = 2.0 * delta[i]

    if resolved_bc_type == "natural":
        # Natural quadratic splines use zero curvature on the first interval.
        system[0, 0] = 1.0
        rhs[0] = delta[0]
    elif resolved_bc_type == "clamped":
        if bc_values is None or len(bc_values) != 2:
            raise ValueError("quadratic clamped spline requires two endpoint slope values")
        system[0, 0] = 1.0
        rhs[0] = float(bc_values[0])
    elif resolved_bc_type == "not-a-knot":
        system[0, 0] = -h[1]
        system[0, 1] = h[0]
        rhs[0] = h[0] * delta[1] - h[1] * delta[0]
    elif resolved_bc_type == "periodic":
        scale = max(1.0, abs(float(y[0])), abs(float(y[-1])))
        if abs(float(y[0]) - float(y[-1])) > 1e-10 * scale:
            raise ValueError("periodic boundary requires y[0] == y[-1]")
        system[0, 0] = 1.0
        system[0, -1] = -1.0
    else:
        raise ValueError(f"unknown boundary condition: {bc_type}")

    try:
        slopes = np.linalg.solve(system, rhs)
    except np.linalg.LinAlgError as exc:
        if resolved_bc_type == "periodic":
            raise ValueError(
                "quadratic periodic spline cannot satisfy the supplied samples"
            ) from exc
        raise ValueError("failed to solve quadratic spline system") from exc

    if resolved_bc_type == "clamped" and bc_values is not None:
        right_slope = float(bc_values[1])
        scale = max(1.0, abs(right_slope), np.max(np.abs(slopes)))
        if abs(slopes[-1] - right_slope) > 1e-10 * scale:
            raise ValueError(
                "quadratic clamped spline cannot satisfy both endpoint slopes for this dataset"
            )

    return h, slopes


class _PiecewiseCubic1D:
    def __init__(
        self,
        x: np.ndarray,
        y: np.ndarray,
        a: np.ndarray,
        b: np.ndarray,
        c: np.ndarray,
        d: np.ndarray,
    ):
        self.x = x
        self.y = y
        self.n = x.size
        self.a = np.asarray(a, dtype=np.float64)
        self.b = np.asarray(b, dtype=np.float64)
        self.c = np.asarray(c, dtype=np.float64)
        self.d = np.asarray(d, dtype=np.float64)

    def _segment_index(self, value: float) -> int:
        index = int(np.searchsorted(self.x, float(value), side="right") - 1)
        return max(0, min(index, self.n - 2))

    def __call__(self, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
        return self.evaluate(x)

    def evaluate(self, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
        x_arr = np.asarray(x, dtype=np.float64)
        flat = np.atleast_1d(x_arr).reshape(-1)
        result = np.empty_like(flat)

        for idx, xi in enumerate(flat):
            seg = self._segment_index(float(xi))
            dx = float(xi) - self.x[seg]
            result[idx] = self.a[seg] + dx * (
                self.b[seg] + dx * (self.c[seg] + dx * self.d[seg])
            )

        reshaped = result.reshape(x_arr.shape if x_arr.shape else (1,))
        return float(reshaped[0]) if np.isscalar(x) else reshaped

    def derivative(
        self,
        x: Union[float, np.ndarray],
        order: int = 1,
    ) -> Union[float, np.ndarray]:
        if order not in (1, 2):
            raise ValueError("only first and second derivatives are supported")

        x_arr = np.asarray(x, dtype=np.float64)
        flat = np.atleast_1d(x_arr).reshape(-1)
        result = np.empty_like(flat)

        for idx, xi in enumerate(flat):
            seg = self._segment_index(float(xi))
            dx = float(xi) - self.x[seg]
            if order == 1:
                result[idx] = self.b[seg] + dx * (2.0 * self.c[seg] + 3.0 * dx * self.d[seg])
            else:
                result[idx] = 2.0 * self.c[seg] + 6.0 * dx * self.d[seg]

        reshaped = result.reshape(x_arr.shape if x_arr.shape else (1,))
        return float(reshaped[0]) if np.isscalar(x) else reshaped

    def integral(self, a: float, b: float) -> float:
        if a == b:
            return 0.0
        if a > b:
            return -self.integral(b, a)

        result = 0.0
        i_start = max(0, int(np.searchsorted(self.x, a, side="right") - 1))
        i_end = min(self.n - 2, int(np.searchsorted(self.x, b, side="left")))

        for i in range(i_start, i_end + 1):
            x_left = max(a, self.x[i])
            x_right = min(b, self.x[i + 1])
            if x_left >= x_right:
                continue

            dx_left = x_left - self.x[i]
            dx_right = x_right - self.x[i]
            result += (
                self.a[i] * (dx_right - dx_left)
                + self.b[i] * (dx_right**2 - dx_left**2) / 2.0
                + self.c[i] * (dx_right**3 - dx_left**3) / 3.0
                + self.d[i] * (dx_right**4 - dx_left**4) / 4.0
        )

        return float(result)


class LinearSpline(_PiecewiseCubic1D):
    """Piecewise-linear interpolation with derivative and integral helpers."""

    def __init__(self, x: np.ndarray, y: np.ndarray):
        x_arr, y_arr = _prepare_xy(x, y, min_points=2)
        h = np.diff(x_arr)
        slopes = np.diff(y_arr) / h
        zeros = np.zeros_like(slopes)

        self.h = h
        super().__init__(x_arr, y_arr, y_arr[:-1].copy(), slopes, zeros, zeros.copy())


class QuadraticSpline(_PiecewiseCubic1D):
    """C1 piecewise-quadratic spline."""

    def __init__(
        self,
        x: np.ndarray,
        y: np.ndarray,
        bc_type: str = "natural",
        bc_values: Optional[Tuple[float, float]] = None,
    ):
        x_arr, y_arr = _prepare_xy(x, y, min_points=2)
        h, node_slopes = _solve_quadratic_node_slopes(x_arr, y_arr, bc_type, bc_values)
        delta = np.diff(y_arr) / h
        quadratic_terms = (delta - node_slopes[:-1]) / h

        self.bc_type = _normalize_bc_type(bc_type)
        self.bc_values = None if bc_values is None else tuple(float(v) for v in bc_values)
        self.h = h
        self.node_slopes = node_slopes
        super().__init__(
            x_arr,
            y_arr,
            y_arr[:-1].copy(),
            node_slopes[:-1].copy(),
            quadratic_terms,
            np.zeros_like(quadratic_terms),
        )


class CubicSpline(_PiecewiseCubic1D):
    """
    三次样条插值

    在每个区间 [x_i, x_{i+1}] 上，样条是三次多项式：
    S_i(x) = a_i + b_i(x-x_i) + c_i(x-x_i)² + d_i(x-x_i)³

    满足条件：
    1. 插值条件：S_i(x_i) = y_i
    2. 连续性：S_i(x_{i+1}) = S_{i+1}(x_{i+1})
    3. 一阶导连续：S'_i(x_{i+1}) = S'_{i+1}(x_{i+1})
    4. 二阶导连续：S''_i(x_{i+1}) = S''_{i+1}(x_{i+1})
    5. 边界条件（见下）

    边界条件类型：
    - 'natural': S''(x_0) = S''(x_n) = 0 （自然边界）
    - 'clamped': S'(x_0) = f'_0, S'(x_n) = f'_n （固定边界）
    - 'not-a-knot': S'''在第二和倒数第二个节点连续
    - 'periodic': S(x_0) = S(x_n), S'(x_0) = S'(x_n), S''(x_0) = S''(x_n)

    算法：求解三对角线性系统

    参考：
    - de Boor (2001): "A Practical Guide to Splines"
    """

    def __init__(self, x: np.ndarray, y: np.ndarray,
                 bc_type: str = 'natural',
                 bc_values: Optional[Tuple[float, float]] = None):
        """
        创建三次样条

        Args:
            x: 节点 x 坐标（必须严格递增）
            y: 节点 y 值
            bc_type: 边界条件类型
            bc_values: 边界条件值（对于 'clamped'）
        """
        x_arr, y_arr = _prepare_xy(x, y, min_points=2)
        self.x = x_arr
        self.y = y_arr
        self.n = x_arr.size
        self._compute_coefficients(bc_type, bc_values)
        super().__init__(self.x, self.y, self.a, self.b, self.c, self.d)

    def _compute_coefficients(self, bc_type: str,
                              bc_values: Optional[Tuple[float, float]]):
        """计算样条系数"""
        resolved_bc_type = _normalize_bc_type(bc_type)
        h, second_derivatives = _solve_cubic_second_derivatives(
            self.x,
            self.y,
            resolved_bc_type,
            bc_values,
        )

        self.bc_type = resolved_bc_type
        self.bc_values = None if bc_values is None else tuple(float(v) for v in bc_values)
        self.h = h
        self.M = second_derivatives
        self.a = self.y[:-1].copy()
        self.b = (self.y[1:] - self.y[:-1]) / h - h * (
            2.0 * second_derivatives[:-1] + second_derivatives[1:]
        ) / 6.0
        self.c = 0.5 * second_derivatives[:-1]
        self.d = (second_derivatives[1:] - second_derivatives[:-1]) / (6.0 * h)

    def _solve_tridiagonal(self, lower: np.ndarray, main: np.ndarray,
                           upper: np.ndarray, rhs: np.ndarray) -> np.ndarray:
        """
        Thomas 算法求解三对角系统

        时间复杂度：O(n)
        """
        n = len(main)
        c_prime = np.zeros(n - 1)
        d_prime = np.zeros(n)

        # 前向消元
        c_prime[0] = upper[0] / main[0]
        d_prime[0] = rhs[0] / main[0]

        for i in range(1, n - 1):
            denom = main[i] - lower[i - 1] * c_prime[i - 1]
            c_prime[i] = upper[i] / denom
            d_prime[i] = (rhs[i] - lower[i - 1] * d_prime[i - 1]) / denom

        d_prime[-1] = (rhs[-1] - lower[-1] * d_prime[-2]) / (main[-1] - lower[-1] * c_prime[-2])

        # 回代
        x = np.zeros(n)
        x[-1] = d_prime[-1]
        for i in range(n - 2, -1, -1):
            x[i] = d_prime[i] - c_prime[i] * x[i + 1]

        return x

    def __call__(self, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
        """求值"""
        return self.evaluate(x)

    def evaluate(self, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
        """
        在给定点求值

        Args:
            x: 求值点

        Returns:
            样条值
        """
        x_arr = np.atleast_1d(x)
        result = np.zeros_like(x_arr, dtype=np.float64)

        for idx, xi in enumerate(x_arr):
            # 找到区间
            i = np.searchsorted(self.x, xi) - 1
            i = max(0, min(i, self.n - 2))

            # 计算样条值
            dx = xi - self.x[i]
            result[idx] = self.a[i] + self.b[i]*dx + self.c[i]*dx**2 + self.d[i]*dx**3

        return result[0] if np.isscalar(x) else result

    def derivative(self, x: Union[float, np.ndarray],
                   order: int = 1) -> Union[float, np.ndarray]:
        """
        计算导数

        Args:
            x: 求值点
            order: 导数阶数（1 或 2）

        Returns:
            导数值
        """
        x_arr = np.atleast_1d(x)
        result = np.zeros_like(x_arr, dtype=np.float64)

        for idx, xi in enumerate(x_arr):
            i = np.searchsorted(self.x, xi) - 1
            i = max(0, min(i, self.n - 2))
            dx = xi - self.x[i]

            if order == 1:
                result[idx] = self.b[i] + 2*self.c[i]*dx + 3*self.d[i]*dx**2
            elif order == 2:
                result[idx] = 2*self.c[i] + 6*self.d[i]*dx
            else:
                raise ValueError("只支持 1 阶和 2 阶导数")

        return result[0] if np.isscalar(x) else result

    def integral(self, a: float, b: float) -> float:
        """
        计算定积分

        Args:
            a: 下限
            b: 上限

        Returns:
            积分值
        """
        if a > b:
            return -self.integral(b, a)

        result = 0.0

        # 找到覆盖的区间
        i_start = np.searchsorted(self.x, a) - 1
        i_end = np.searchsorted(self.x, b) - 1
        i_start = max(0, i_start)
        i_end = min(i_end, self.n - 2)

        for i in range(i_start, i_end + 1):
            # 区间边界
            x_left = max(a, self.x[i])
            x_right = min(b, self.x[i + 1])

            # 积分 a + bx + cx² + dx³
            dx_left = x_left - self.x[i]
            dx_right = x_right - self.x[i]

            def antideriv(dx):
                return (self.a[i]*dx + self.b[i]*dx**2/2 +
                       self.c[i]*dx**3/3 + self.d[i]*dx**4/4)

            result += antideriv(dx_right) - antideriv(dx_left)

        return result


class AkimaSpline(_PiecewiseCubic1D):
    """
    Akima 一维分段三次插值。

    长数据集使用经典 Akima 权重斜率；不足 5 个点时退化为
    线性/中心差分斜率，保持行为稳定并确保线性数据精确重现。
    """

    def __init__(self, x: np.ndarray, y: np.ndarray):
        x_arr, y_arr = _prepare_xy(x, y, min_points=2)
        h = np.diff(x_arr)
        slopes = _akima_slopes(x_arr, y_arr)
        delta = np.diff(y_arr) / h

        a = y_arr[:-1].copy()
        b = slopes[:-1].copy()
        c = (3.0 * delta - 2.0 * slopes[:-1] - slopes[1:]) / h
        d = (slopes[:-1] + slopes[1:] - 2.0 * delta) / (h * h)

        self.h = h
        self.slopes = slopes
        super().__init__(x_arr, y_arr, a, b, c, d)


class PCHIP:
    """
    分段三次 Hermite 插值多项式 (Piecewise Cubic Hermite Interpolating Polynomial)

    与三次样条不同，PCHIP 保证单调性：
    如果数据在某区间单调，插值结果也单调。

    算法：
    1. 计算每个节点的导数（使用调和平均保证单调性）
    2. 在每个区间构建 Hermite 多项式

    优点：
    - 保形插值（无过冲/下冲）
    - 局部性（修改一个点只影响相邻区间）

    缺点：
    - 二阶导数不连续

    参考：
    - Fritsch & Carlson (1980): "Monotone Piecewise Cubic Interpolation"
    """

    def __init__(self, x: np.ndarray, y: np.ndarray):
        """
        创建 PCHIP 插值器

        Args:
            x: 节点 x 坐标
            y: 节点 y 值
        """
        self.x = np.asarray(x, dtype=np.float64)
        self.y = np.asarray(y, dtype=np.float64)
        self.n = len(x)

        # 计算斜率
        self._compute_derivatives()

    def _compute_derivatives(self):
        """计算保持单调性的导数"""
        x, y = self.x, self.y
        n = self.n

        # 区间斜率
        h = np.diff(x)
        delta = np.diff(y) / h

        # 初始化导数
        d = np.zeros(n)

        # 内部节点：使用调和平均
        for i in range(1, n - 1):
            if delta[i - 1] * delta[i] > 0:
                # 同号：使用调和平均
                w1 = 2 * h[i] + h[i - 1]
                w2 = h[i] + 2 * h[i - 1]
                d[i] = (w1 + w2) / (w1 / delta[i - 1] + w2 / delta[i])
            else:
                # 异号或有零：导数为 0
                d[i] = 0

        # 端点：使用单侧差分
        d[0] = self._end_derivative(h[0], h[1], delta[0], delta[1])
        d[-1] = self._end_derivative(h[-1], h[-2], delta[-1], delta[-2])

        self.d = d
        self.h = h
        self.delta = delta

    def _end_derivative(self, h1, h2, delta1, delta2):
        """端点导数"""
        d = ((2 * h1 + h2) * delta1 - h1 * delta2) / (h1 + h2)

        if np.sign(d) != np.sign(delta1):
            d = 0
        elif np.sign(delta1) != np.sign(delta2) and abs(d) > abs(3 * delta1):
            d = 3 * delta1

        return d

    def __call__(self, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
        """求值"""
        return self.evaluate(x)

    def evaluate(self, x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
        """在给定点求值"""
        x_arr = np.atleast_1d(x)
        result = np.zeros_like(x_arr, dtype=np.float64)

        for idx, xi in enumerate(x_arr):
            i = np.searchsorted(self.x, xi) - 1
            i = max(0, min(i, self.n - 2))

            h = self.h[i]
            t = (xi - self.x[i]) / h

            # Hermite 基函数
            h00 = 2*t**3 - 3*t**2 + 1
            h10 = t**3 - 2*t**2 + t
            h01 = -2*t**3 + 3*t**2
            h11 = t**3 - t**2

            result[idx] = (h00 * self.y[i] + h10 * h * self.d[i] +
                          h01 * self.y[i + 1] + h11 * h * self.d[i + 1])

        return result[0] if np.isscalar(x) else result


# ==================== 第三部分：多维插值 ====================

def interp2d_bilinear(x: np.ndarray, y: np.ndarray, z: np.ndarray,
                      xi: float, yi: float) -> float:
    """
    双线性插值

    在矩形网格上进行二维线性插值。

    公式：
    f(x, y) ≈ f(x1,y1)(x2-x)(y2-y) + f(x2,y1)(x-x1)(y2-y) +
              f(x1,y2)(x2-x)(y-y1) + f(x2,y2)(x-x1)(y-y1)
              / ((x2-x1)(y2-y1))

    Args:
        x: x 网格点（一维）
        y: y 网格点（一维）
        z: 函数值（二维数组，z[i,j] = f(x[i], y[j])）
        xi: 插值点 x 坐标
        yi: 插值点 y 坐标

    Returns:
        插值结果
    """
    # 找到包围的网格点
    ix = np.searchsorted(x, xi) - 1
    iy = np.searchsorted(y, yi) - 1

    ix = max(0, min(ix, len(x) - 2))
    iy = max(0, min(iy, len(y) - 2))

    x1, x2 = x[ix], x[ix + 1]
    y1, y2 = y[iy], y[iy + 1]

    z11 = z[ix, iy]
    z21 = z[ix + 1, iy]
    z12 = z[ix, iy + 1]
    z22 = z[ix + 1, iy + 1]

    # 双线性插值
    t = (xi - x1) / (x2 - x1)
    u = (yi - y1) / (y2 - y1)

    return (1 - t) * (1 - u) * z11 + t * (1 - u) * z21 + (1 - t) * u * z12 + t * u * z22


def interp2d_bicubic(x: np.ndarray, y: np.ndarray, z: np.ndarray,
                     xi: float, yi: float) -> float:
    """
    双三次插值

    使用 16 个相邻点进行三次插值。

    精度比双线性高，但需要更多点和计算。
    """
    # 找到包围的网格点
    ix = np.searchsorted(x, xi) - 1
    iy = np.searchsorted(y, yi) - 1

    # 确保有足够的点
    ix = max(1, min(ix, len(x) - 3))
    iy = max(1, min(iy, len(y) - 3))

    # 提取 4x4 局部网格
    x_local = x[ix - 1:ix + 3]
    y_local = y[iy - 1:iy + 3]
    z_local = z[ix - 1:ix + 3, iy - 1:iy + 3]

    # 归一化坐标
    t = (xi - x_local[1]) / (x_local[2] - x_local[1])
    u = (yi - y_local[1]) / (y_local[2] - y_local[1])

    # Catmull-Rom 基函数
    def cubic_kernel(s):
        return np.array([
            -0.5*s**3 + s**2 - 0.5*s,
            1.5*s**3 - 2.5*s**2 + 1,
            -1.5*s**3 + 2*s**2 + 0.5*s,
            0.5*s**3 - 0.5*s**2
        ])

    wx = cubic_kernel(t)
    wy = cubic_kernel(u)

    result = 0.0
    for i in range(4):
        for j in range(4):
            result += wx[i] * wy[j] * z_local[i, j]

    return result


# ==================== 第四部分：径向基函数插值 ====================

class RBFInterpolator:
    """
    径向基函数 (RBF) 插值器

    f(x) = Σ λ_i φ(||x - x_i||)

    其中 φ 是径向基函数，λ_i 是通过插值条件确定的权重。

    常用 RBF：
    - 高斯：φ(r) = exp(-r²/ε²)
    - 多二次：φ(r) = sqrt(r² + ε²)
    - 逆多二次：φ(r) = 1/sqrt(r² + ε²)
    - 薄板样条：φ(r) = r² log(r)

    优点：
    - 适用于散乱数据
    - 任意维度
    - 光滑

    缺点：
    - 需要求解 n×n 线性系统
    - 参数 ε 的选择很关键

    应用：
    - 地理信息系统
    - 计算机图形学
    - 机器学习
    """

    def __init__(self, x: np.ndarray, y: np.ndarray,
                 kernel: str = 'gaussian', epsilon: float = 1.0):
        """
        创建 RBF 插值器

        Args:
            x: 插值节点（n×d 数组，n 个 d 维点）
            y: 节点函数值（n 维数组）
            kernel: 核函数类型
            epsilon: 形状参数
        """
        self.x = np.atleast_2d(x)
        self.y = np.asarray(y)
        self.epsilon = epsilon
        self.kernel = kernel

        # 选择核函数
        if kernel == 'gaussian':
            self.phi = lambda r: np.exp(-(r / epsilon)**2)
        elif kernel == 'multiquadric':
            self.phi = lambda r: np.sqrt(r**2 + epsilon**2)
        elif kernel == 'inverse_multiquadric':
            self.phi = lambda r: 1.0 / np.sqrt(r**2 + epsilon**2)
        elif kernel == 'thin_plate':
            self.phi = lambda r: np.where(r > 0, r**2 * np.log(r + 1e-14), 0)
        else:
            raise ValueError(f"未知核函数: {kernel}")

        # 求解插值权重
        self._solve_weights()

    def _solve_weights(self):
        """求解 RBF 权重"""
        n = len(self.y)

        # 构建 RBF 矩阵
        A = np.zeros((n, n))
        for i in range(n):
            for j in range(n):
                r = np.linalg.norm(self.x[i] - self.x[j])
                A[i, j] = self.phi(r)

        # 求解
        self.weights = np.linalg.solve(A, self.y)

    def __call__(self, x: np.ndarray) -> np.ndarray:
        """求值"""
        return self.evaluate(x)

    def evaluate(self, x: np.ndarray) -> np.ndarray:
        """
        在给定点求值

        Args:
            x: 求值点（m×d 数组或 1×d 数组）

        Returns:
            插值结果
        """
        x = np.atleast_2d(x)
        m = x.shape[0]
        n = len(self.y)

        result = np.zeros(m)
        for i in range(m):
            for j in range(n):
                r = np.linalg.norm(x[i] - self.x[j])
                result[i] += self.weights[j] * self.phi(r)

        return result[0] if m == 1 else result
