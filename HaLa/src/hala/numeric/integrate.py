"""
HaLa 数值积分模块

提供数值积分、微分方程求解等功能。

现在使用 HaLa 自主实现的底层算法，不再依赖 SciPy。
"""

from typing import Union, Callable, Tuple, Optional, List, Any
import numpy as np
from hala.numeric.matrix import Matrix, ArrayLike
from hala.numeric.algorithms.ode_core import (
    solve_ivp_hala,
    odeint_hala,
    rk4_solve,
    DormandPrince45,
    BDFSolver,
    AdamsBashforthMoulton,
)
from hala.numeric.algorithms.integrate_core import (
    quad_hala,
    dblquad_hala,
    adaptive_simpson,
    gauss_kronrod_adaptive,
    romberg_integration,
)


_UNIT_INTERVAL_EPS = float(np.sqrt(np.finfo(float).eps))


def _quad_native(
    func: Callable[[float], float],
    a: float,
    b: float,
    method: str,
    tol: float,
) -> Tuple[float, float]:
    result, error = quad_hala(func, a, b, method=method, tol=tol)
    return float(result), float(error)


def quad(
    func: Callable,
    a: float,
    b: float,
    args: tuple = (),
    **kwargs
) -> Tuple[float, float]:
    """
    一维数值积分（HaLa 底层实现）

    使用自适应 Gauss-Kronrod 积分或自适应 Simpson 积分。

    Args:
        func: 被积函数 f(x)
        a: 积分下限
        b: 积分上限
        args: 传递给 func 的额外参数
        **kwargs: 可选参数
            - method: 'gauss_kronrod' (默认) 或 'adaptive_simpson'
            - tol: 误差容限 (默认 1e-10)

    Returns:
        (积分值, 误差估计)

    Examples:
        >>> quad(lambda x: x**2, 0, 1)
        (0.33333333333333337, 3.700743415417189e-15)

        >>> quad(np.sin, 0, np.pi)
        (2.0, 2.220446049250313e-14)
    """
    # 包装函数以支持 args
    if args:
        func_wrapped = lambda x: func(x, *args)
    else:
        func_wrapped = func

    # 提取参数
    method = kwargs.get('method', 'gauss_kronrod')
    tol = kwargs.get('epsabs', kwargs.get('tol', 1e-10))

    # 使用 HaLa 底层实现
    if np.isfinite(a) and np.isfinite(b):
        return _quad_native(func_wrapped, a, b, method, tol)

    upper = 1.0 - _UNIT_INTERVAL_EPS
    lower = _UNIT_INTERVAL_EPS

    if np.isfinite(a) and np.isposinf(b):
        def transformed(t: float) -> float:
            tau = min(max(float(t), 0.0), upper)
            one_minus_tau = 1.0 - tau
            x = a + tau / one_minus_tau
            return float(func_wrapped(x)) / (one_minus_tau * one_minus_tau)

        return _quad_native(transformed, 0.0, upper, method, tol)

    if np.isneginf(a) and np.isfinite(b):
        def transformed(t: float) -> float:
            tau = min(max(float(t), 0.0), upper)
            one_minus_tau = 1.0 - tau
            x = b - tau / one_minus_tau
            return float(func_wrapped(x)) / (one_minus_tau * one_minus_tau)

        return _quad_native(transformed, 0.0, upper, method, tol)

    def transformed(t: float) -> float:
        tau = min(max(float(t), lower), upper)
        angle = np.pi * (tau - 0.5)
        x = np.tan(angle)
        return float(func_wrapped(x)) * (np.pi / (np.cos(angle) ** 2))

    return _quad_native(transformed, lower, upper, method, tol)


def dblquad(
    func: Callable,
    a: float,
    b: float,
    gfun: Union[float, Callable],
    hfun: Union[float, Callable],
    args: tuple = (),
    **kwargs
) -> Tuple[float, float]:
    """
    二重积分（HaLa 底层实现）

    计算 ∫∫ f(y, x) dy dx，其中 x 从 a 到 b，y 从 gfun(x) 到 hfun(x)

    使用自适应 Simpson（外层）+ Gauss-Kronrod（内层）。

    Args:
        func: 被积函数 f(y, x)（注意参数顺序）
        a: x 的下限
        b: x 的上限
        gfun: y 的下限（常数或函数）
        hfun: y 的上限（常数或函数）
        args: 额外参数
        **kwargs: 可选参数
            - tol: 误差容限 (默认 1e-8)

    Returns:
        (积分值, 误差估计)

    Examples:
        >>> # 计算单位圆面积
        >>> dblquad(lambda y, x: 1, -1, 1,
        ...         lambda x: -np.sqrt(1-x**2),
        ...         lambda x: np.sqrt(1-x**2))
        (3.141592653589793, ...)
    """
    # 转换常数为函数
    if isinstance(gfun, (int, float)):
        gfun_val = gfun
        gfun = lambda x: gfun_val
    if isinstance(hfun, (int, float)):
        hfun_val = hfun
        hfun = lambda x: hfun_val

    # 包装函数以支持 args
    if args:
        func_wrapped = lambda y, x: func(y, x, *args)
    else:
        func_wrapped = func

    # 提取参数
    tol = kwargs.get('epsabs', kwargs.get('tol', 1e-8))

    # 使用 HaLa 底层实现
    result, error = dblquad_hala(func_wrapped, a, b, gfun, hfun, tol=tol)
    return result, error


def tplquad(
    func: Callable,
    a: float,
    b: float,
    gfun: Union[float, Callable],
    hfun: Union[float, Callable],
    qfun: Union[float, Callable],
    rfun: Union[float, Callable],
    args: tuple = (),
    **kwargs
) -> Tuple[float, float]:
    """
    三重积分

    Args:
        func: 被积函数 f(z, y, x)
        a, b: x 的范围
        gfun, hfun: y 的范围（可以是 x 的函数）
        qfun, rfun: z 的范围（可以是 x, y 的函数）
        args: 额外参数

    Returns:
        (积分值, 误差估计)
    """
    # 转换常数为函数
    if isinstance(gfun, (int, float)):
        gfun_val = gfun
        gfun = lambda x: gfun_val
    if isinstance(hfun, (int, float)):
        hfun_val = hfun
        hfun = lambda x: hfun_val
    if isinstance(qfun, (int, float)):
        qfun_val = qfun
        qfun = lambda x, y: qfun_val
    if isinstance(rfun, (int, float)):
        rfun_val = rfun
        rfun = lambda x, y: rfun_val

    if args:
        func_wrapped = lambda z, y, x: func(z, y, x, *args)
    else:
        func_wrapped = func

    tol = kwargs.get('epsabs', kwargs.get('tol', 1e-8))
    inner_errors = []

    def _inner_integral(y, x):
        value, error = quad(
            lambda z: func_wrapped(z, y, x),
            qfun(x, y),
            rfun(x, y),
            epsabs=tol,
        )
        inner_errors.append(error)
        return value

    result, outer_error = dblquad(
        _inner_integral,
        a,
        b,
        gfun,
        hfun,
        epsabs=tol,
    )
    total_error = outer_error + (max(inner_errors) if inner_errors else 0.0)
    return result, total_error


def trapz(
    y: ArrayLike,
    x: Optional[ArrayLike] = None,
    dx: float = 1.0,
    axis: int = -1
) -> Union[float, Matrix]:
    """
    梯形法则数值积分

    Args:
        y: 函数值数组
        x: x 坐标数组（可选）
        dx: x 间距（当 x 未指定时使用）
        axis: 积分轴

    Returns:
        积分值

    Examples:
        >>> y = [1, 2, 3, 4]
        >>> trapz(y)  # dx=1
        7.5
        >>> trapz(y, dx=0.5)
        3.75
    """
    if isinstance(y, Matrix):
        y = y.data
    if x is not None and isinstance(x, Matrix):
        x = x.data

    trapezoid = getattr(np, "trapezoid", None)
    if trapezoid is None:
        trapezoid = np.trapz
    result = trapezoid(y, x=x, dx=dx, axis=axis)
    if isinstance(result, np.ndarray):
        return Matrix(result, copy=False)
    return float(result)


def simps(
    y: ArrayLike,
    x: Optional[ArrayLike] = None,
    dx: float = 1.0,
    axis: int = -1,
    even: str = 'avg'
) -> Union[float, Matrix]:
    """
    Simpson 法则数值积分

    Args:
        y: 函数值数组
        x: x 坐标数组（可选）
        dx: x 间距
        axis: 积分轴
        even: 偶数点处理方式 ('avg', 'first', 'last')

    Returns:
        积分值

    Examples:
        >>> y = [1, 4, 2, 5, 3]
        >>> simps(y, dx=0.5)
    """
    if isinstance(y, Matrix):
        y = y.data
    y = np.asarray(y, dtype=float)
    if x is not None:
        if isinstance(x, Matrix):
            x = x.data
        x = np.asarray(x, dtype=float)

    n = y.shape[axis]
    if x is not None:
        dx_arr = np.diff(x)
    else:
        dx_arr = np.full(n - 1, dx)

    # Simpson's rule for odd number of points
    def _simps_1d(y_1d, h):
        m = len(y_1d)
        if m < 3:
            # Fall back to trapezoidal
            return np.sum(0.5 * h[:len(y_1d)-1] * (y_1d[:-1] + y_1d[1:]))
        result = 0.0
        i = 0
        while i + 2 < m:
            if x is not None:
                h0 = h[i]
                h1 = h[i + 1]
                result += (h0 + h1) / 6.0 * (
                    (2 - h1 / h0) * y_1d[i] +
                    (h0 + h1) ** 2 / (h0 * h1) * y_1d[i + 1] +
                    (2 - h0 / h1) * y_1d[i + 2]
                )
            else:
                result += h[0] / 3.0 * (y_1d[i] + 4 * y_1d[i + 1] + y_1d[i + 2])
            i += 2
        if i < m - 1:
            # Leftover point — trapezoidal
            result += 0.5 * h[i] * (y_1d[i] + y_1d[i + 1])
        return result

    result = _simps_1d(y.ravel(), dx_arr) if y.ndim <= 1 else np.apply_along_axis(
        lambda sl: _simps_1d(sl, dx_arr), axis, y
    )
    if isinstance(result, np.ndarray):
        return Matrix(result, copy=False)
    return float(result)


def cumtrapz(
    y: ArrayLike,
    x: Optional[ArrayLike] = None,
    dx: float = 1.0,
    axis: int = -1,
    initial: Optional[float] = None
) -> Matrix:
    """
    累积梯形积分

    Args:
        y: 函数值数组
        x: x 坐标数组
        dx: x 间距
        axis: 积分轴
        initial: 初始值

    Returns:
        累积积分数组
    """
    if isinstance(y, Matrix):
        y = y.data
    y = np.asarray(y, dtype=float)
    if x is not None:
        if isinstance(x, Matrix):
            x = x.data
        x = np.asarray(x, dtype=float)
        d = np.diff(x)
    else:
        d = dx

    slc1 = [slice(None)] * y.ndim
    slc2 = [slice(None)] * y.ndim
    slc1[axis] = slice(1, None)
    slc2[axis] = slice(None, -1)

    result = np.cumsum(d * (y[tuple(slc1)] + y[tuple(slc2)]) / 2.0, axis=axis)

    if initial is not None:
        shape = list(result.shape)
        shape[axis] = 1
        init_arr = np.full(shape, initial)
        result = np.concatenate([init_arr, result], axis=axis)

    return Matrix(result, copy=False)


def odeint(
    func: Callable,
    y0: ArrayLike,
    t: ArrayLike,
    args: tuple = (),
    **kwargs
) -> Matrix:
    """
    求解常微分方程组（初值问题）（HaLa 底层实现）

    求解 dy/dt = func(y, t, ...)

    使用 HaLa 的 Dormand-Prince 5(4) 自适应求解器。

    Args:
        func: 导数函数 func(y, t, ...)
        y0: 初始条件
        t: 时间点数组
        args: 传递给 func 的额外参数
        **kwargs: 传递给求解器的参数

    Returns:
        解数组，形状为 (len(t), len(y0))

    Examples:
        >>> # 求解 dy/dt = -y, y(0) = 1
        >>> def f(y, t):
        ...     return -y
        >>> t = np.linspace(0, 5, 100)
        >>> y = odeint(f, 1, t)

        >>> # 求解 Lorenz 系统
        >>> def lorenz(state, t, sigma, rho, beta):
        ...     x, y, z = state
        ...     return [sigma*(y-x), x*(rho-z)-y, x*y-beta*z]
        >>> t = np.linspace(0, 50, 5000)
        >>> y = odeint(lorenz, [1, 1, 1], t, args=(10, 28, 8/3))
    """
    if isinstance(y0, Matrix):
        y0 = y0.data
    if isinstance(t, Matrix):
        t = t.data

    y0 = np.atleast_1d(np.asarray(y0, dtype=np.float64))
    t = np.asarray(t, dtype=np.float64)

    if args:
        def func_wrapped(y_val, t_val):
            return np.atleast_1d(np.asarray(func(y_val, t_val, *args), dtype=np.float64))
    else:
        def func_wrapped(y_val, t_val):
            return np.atleast_1d(np.asarray(func(y_val, t_val), dtype=np.float64))

    # 使用 HaLa 的 odeint_hala（兼容 scipy 接口）
    result = odeint_hala(func_wrapped, y0, t, **kwargs)
    return Matrix(result, copy=False)


def solve_ivp(
    func: Callable,
    t_span: Tuple[float, float],
    y0: ArrayLike,
    method: str = 'RK45',
    t_eval: Optional[ArrayLike] = None,
    dense_output: bool = False,
    events: Optional[Callable] = None,
    **kwargs
) -> Any:
    """
    求解常微分方程初值问题（现代接口）（HaLa 底层实现）

    求解 dy/dt = func(t, y)

    使用 HaLa 自主实现的 ODE 求解器。

    Args:
        func: 导数函数 func(t, y)（注意参数顺序与 odeint 不同）
        t_span: 时间范围 (t0, tf)
        y0: 初始条件
        method: 求解方法
            - 'RK4': 经典4阶Runge-Kutta（固定步长）
            - 'RK45' / 'DOP853': Dormand-Prince自适应（非刚性）
            - 'BDF': 后向差分（刚性方程）
            - 'Adams': Adams-Bashforth-Moulton（光滑问题）
        t_eval: 输出时间点
        dense_output: 是否返回连续解
        events: 事件函数
        **kwargs: 其他参数

    Returns:
        包含 t, y 等属性的结果对象

    Examples:
        >>> def f(t, y):
        ...     return -0.5 * y
        >>> sol = solve_ivp(f, (0, 10), [2])
        >>> sol.t  # 时间点
        >>> sol.y  # 解
    """
    if isinstance(y0, Matrix):
        y0 = y0.data
    if t_eval is not None and isinstance(t_eval, Matrix):
        t_eval = t_eval.data

    # 使用 HaLa 的 solve_ivp_hala
    t_values, y_values = solve_ivp_hala(
        func, t_span, y0, method=method,
        rtol=kwargs.get('rtol', 1e-6),
        atol=kwargs.get('atol', 1e-9),
        **kwargs
    )

    # 创建兼容 scipy 的结果对象
    class OdeResult:
        def __init__(self, t, y):
            self.t = t
            self.y = y.T if y.ndim > 1 else y
            self.success = True
            self.message = "Integration successful"

    result = OdeResult(t_values, y_values)

    # 如果指定了 t_eval，插值到这些点
    if t_eval is not None:
        y_interp = np.zeros((len(np.atleast_1d(y0)), len(t_eval)))
        for i in range(len(np.atleast_1d(y0))):
            if y_values.ndim > 1:
                y_interp[i, :] = np.interp(t_eval, t_values, y_values[:, i])
            else:
                y_interp[i, :] = np.interp(t_eval, t_values, y_values)
        result.t = t_eval
        result.y = y_interp

    return result


def solve_bvp(
    func: Callable,
    bc: Callable,
    x: ArrayLike,
    y: ArrayLike,
    **kwargs
) -> Any:
    """
    求解常微分方程边值问题

    Args:
        func: 导数函数 func(x, y)
        bc: 边界条件函数 bc(ya, yb)
        x: 初始网格点
        y: 初始解猜测
        **kwargs: 其他参数

    Returns:
        BVPResult 对象
    """
    if isinstance(x, Matrix):
        x = x.data
    if isinstance(y, Matrix):
        y = y.data

    from .bvp import solve_bvp as _solve_bvp_impl

    return _solve_bvp_impl(func, bc, x, y, **kwargs)


# 数值微分

def gradient(
    f: ArrayLike,
    *varargs,
    axis: Optional[int] = None,
    edge_order: int = 1
) -> Union[Matrix, List[Matrix]]:
    """
    计算数值梯度

    Args:
        f: 函数值数组
        *varargs: 各维度的间距或坐标
        axis: 计算轴
        edge_order: 边界精度阶数

    Returns:
        梯度数组（多维时返回列表）

    Examples:
        >>> f = [[1, 2, 4], [3, 5, 9]]
        >>> gradient(f)
    """
    if isinstance(f, Matrix):
        f = f.data

    varargs = tuple(v.data if isinstance(v, Matrix) else v for v in varargs)

    result = np.gradient(f, *varargs, axis=axis, edge_order=edge_order)

    if isinstance(result, list):
        return [Matrix(r, copy=False) for r in result]
    return Matrix(result, copy=False)


def diff_numerical(
    y: ArrayLike,
    x: Optional[ArrayLike] = None,
    n: int = 1,
    axis: int = -1
) -> Matrix:
    """
    数值差分

    Args:
        y: 函数值数组
        x: x 坐标数组（用于计算导数）
        n: 差分阶数
        axis: 差分轴

    Returns:
        差分数组
    """
    if isinstance(y, Matrix):
        y = y.data

    result = np.diff(y, n=n, axis=axis)

    if x is not None:
        if isinstance(x, Matrix):
            x = x.data
        dx = np.diff(x, n=n, axis=axis)
        result = result / dx

    return Matrix(result, copy=False)
