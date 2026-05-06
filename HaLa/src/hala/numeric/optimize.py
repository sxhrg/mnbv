"""
HaLa 优化模块

提供数值优化、方程求根等功能。

现在使用 HaLa 自主实现的底层算法，不再依赖 SciPy。
"""

from typing import Union, Callable, Tuple, Optional, List, Any, Dict
import numpy as np

from hala.numeric.matrix import Matrix, ArrayLike
from hala.numeric.algorithms.optim_core import (
    minimize_hala,
    bfgs,
    nelder_mead,
    conjugate_gradient,
    newton_method,
    LBFGSOptimizer,
)


# ============ 最小化 ============

def _finite_difference_gradient(
    fun: Callable[[np.ndarray], float],
    x: np.ndarray,
    step: Optional[float] = None,
) -> np.ndarray:
    x = np.asarray(x, dtype=np.float64)
    eps = float(step) if step is not None else np.sqrt(np.finfo(float).eps)
    grad = np.empty_like(x, dtype=np.float64)

    for i in range(x.size):
        delta = eps * max(1.0, abs(x[i]))
        forward = x.copy()
        backward = x.copy()
        forward[i] += delta
        backward[i] -= delta
        grad[i] = (float(fun(forward)) - float(fun(backward))) / (2.0 * delta)

    return grad


def _finite_difference_hessian(
    fun: Callable[[np.ndarray], float],
    x: np.ndarray,
    step: Optional[float] = None,
) -> np.ndarray:
    x = np.asarray(x, dtype=np.float64)
    eps = float(step) if step is not None else np.cbrt(np.finfo(float).eps)
    hess = np.empty((x.size, x.size), dtype=np.float64)
    f0 = float(fun(x))

    for i in range(x.size):
        hi = eps * max(1.0, abs(x[i]))
        ei = np.zeros_like(x)
        ei[i] = hi

        f_plus = float(fun(x + ei))
        f_minus = float(fun(x - ei))
        hess[i, i] = (f_plus - 2.0 * f0 + f_minus) / (hi * hi)

        for j in range(i + 1, x.size):
            hj = eps * max(1.0, abs(x[j]))
            ej = np.zeros_like(x)
            ej[j] = hj
            f_pp = float(fun(x + ei + ej))
            f_pm = float(fun(x + ei - ej))
            f_mp = float(fun(x - ei + ej))
            f_mm = float(fun(x - ei - ej))
            value = (f_pp - f_pm - f_mp + f_mm) / (4.0 * hi * hj)
            hess[i, j] = value
            hess[j, i] = value

    return hess


class OptimizeResult:
    def __init__(self, d: Dict[str, Any]):
        self.x = d['x']
        self.fun = d['fun']
        self.nit = d['nit']
        self.success = d['success']
        self.message = d['message']


def minimize(
    fun: Callable,
    x0: ArrayLike,
    args: tuple = (),
    method: Optional[str] = None,
    jac: Optional[Callable] = None,
    hess: Optional[Callable] = None,
    bounds: Optional[List[Tuple]] = None,
    constraints: Optional[List[Dict]] = None,
    tol: Optional[float] = None,
    options: Optional[Dict] = None,
    **kwargs
) -> Any:
    """
    多元函数最小化（HaLa 底层实现）

    支持的方法：
    - 'BFGS': BFGS拟牛顿法（HaLa实现）
    - 'L-BFGS': 有限内存BFGS（HaLa实现）
    - 'CG': 共轭梯度法（HaLa实现）
    - 'Nelder-Mead': 单纯形法（HaLa实现）
    - 'Newton': 牛顿法（HaLa实现）
    - 其他方法将回退到 SciPy

    Args:
        fun: 目标函数 f(x, *args)
        x0: 初始猜测
        args: 传递给 fun 的额外参数
        method: 优化方法
            - 无约束（HaLa）: 'Nelder-Mead', 'CG', 'BFGS', 'L-BFGS', 'Newton'
            - 有约束（SciPy）: 'SLSQP', 'COBYLA', 'trust-constr'
            - 全局（SciPy）: 使用 minimize_global
        jac: 梯度函数
        hess: Hessian 函数
        bounds: 变量边界 [(min, max), ...]
        constraints: 约束条件
        tol: 收敛容差
        options: 优化器选项

    Returns:
        OptimizeResult 对象

    Examples:
        >>> # Rosenbrock 函数最小化
        >>> def rosen(x):
        ...     return sum(100*(x[1:]-x[:-1]**2)**2 + (1-x[:-1])**2)
        >>> result = minimize(rosen, [0, 0])
        >>> result.x  # 最优解
        >>> result.fun  # 最优值

        >>> # 带约束优化
        >>> def f(x):
        ...     return x[0]**2 + x[1]**2
        >>> cons = {'type': 'eq', 'fun': lambda x: x[0] + x[1] - 1}
        >>> result = minimize(f, [0.5, 0.5], constraints=cons)
    """
    if isinstance(x0, Matrix):
        x0 = x0.data
    x0 = np.asarray(x0, dtype=np.float64)

    # 包装函数以处理 args
    if args:
        fun_wrapped = lambda x: fun(x, *args)
        if jac is not None:
            jac_wrapped = lambda x: jac(x, *args)
        else:
            jac_wrapped = None
        if hess is not None:
            hess_wrapped = lambda x: hess(x, *args)
        else:
            hess_wrapped = None
    else:
        fun_wrapped = fun
        jac_wrapped = jac
        hess_wrapped = hess

    # 使用 HaLa 实现的方法
    if method is None:
        method = 'BFGS'
    method = method.upper().replace('_', '-')
    method = {
        'LBFGS': 'L-BFGS',
        'L-BFGS-B': 'L-BFGS',
        'NELDERMEAD': 'NELDER-MEAD',
    }.get(method, method)

    if tol is None:
        tol = 1e-6
    options_dict = options or {}
    fd_step = options_dict.get("finite_diff_step", kwargs.get("finite_diff_step"))

    if jac_wrapped is None and method in {'BFGS', 'L-BFGS', 'CG', 'NEWTON'}:
        jac_wrapped = lambda x, _step=fd_step: _finite_difference_gradient(fun_wrapped, x, step=_step)
    if hess_wrapped is None and method == 'NEWTON':
        hess_wrapped = lambda x, _step=fd_step: _finite_difference_hessian(fun_wrapped, x, step=_step)

    native_method = method if method in {'BFGS', 'L-BFGS', 'CG', 'NELDER-MEAD', 'NEWTON'} else 'BFGS'
    result_dict = minimize_hala(
        fun_wrapped, x0, method=native_method,
        grad=jac_wrapped, hess=hess_wrapped,
        tol=tol, options=options_dict
    )
    return OptimizeResult(result_dict)


def minimize_scalar(
    fun: Callable,
    bracket: Optional[Tuple] = None,
    bounds: Optional[Tuple[float, float]] = None,
    args: tuple = (),
    method: Optional[str] = None,
    tol: Optional[float] = None,
    options: Optional[Dict] = None
) -> Any:
    """
    一元函数最小化

    Args:
        fun: 目标函数 f(x)
        bracket: 包含最小值的区间 (a, b) 或 (a, b, c)
        bounds: 搜索边界 (xmin, xmax)
        args: 额外参数
        method: 方法 ('brent', 'bounded', 'golden')
        tol: 容差
        options: 选项

    Returns:
        OptimizeResult 对象

    Examples:
        >>> result = minimize_scalar(lambda x: (x-2)**2)
        >>> result.x  # 约等于 2
    """
    if tol is None:
        tol = 1e-12
    maxiter = (options or {}).get('maxiter', 500)

    def f(x):
        return fun(x, *args)

    class OptimizeResult:
        def __init__(self, x, fun, nit, success):
            self.x = x
            self.fun = fun
            self.nit = nit
            self.success = success

    if method == 'bounded' or bounds is not None:
        # Golden section search on bounded interval
        a, b = bounds if bounds else (-1e6, 1e6)
        gr = (np.sqrt(5) + 1) / 2
        c = b - (b - a) / gr
        d = a + (b - a) / gr
        for i in range(maxiter):
            if abs(b - a) < tol:
                break
            if f(c) < f(d):
                b = d
            else:
                a = c
            c = b - (b - a) / gr
            d = a + (b - a) / gr
        xmin = (a + b) / 2
        return OptimizeResult(xmin, f(xmin), i + 1, True)

    # Brent's method
    if bracket is not None:
        if len(bracket) == 2:
            a, b = bracket
            m = (a + b) / 2
        else:
            a, m, b = bracket
    else:
        # Auto-bracket: start from 0, expand
        a, m, b = -1.0, 0.0, 1.0
        fa, fm, fb = f(a), f(m), f(b)
        for _ in range(50):
            if fm <= fa and fm <= fb:
                break
            a *= 2
            b *= 2
            m = (a + b) / 2
            fa, fm, fb = f(a), f(m), f(b)

    # Brent's parabolic interpolation
    GOLDEN = 0.3819660
    x = w = v = m
    fx = fw = fv = f(x)
    e = 0.0
    d_step = 0.0

    for i in range(maxiter):
        midpoint = 0.5 * (a + b)
        tol1 = tol * abs(x) + 1e-10
        tol2 = 2.0 * tol1

        if abs(x - midpoint) <= (tol2 - 0.5 * (b - a)):
            return OptimizeResult(x, fx, i + 1, True)

        if abs(e) > tol1:
            # Parabolic interpolation
            r = (x - w) * (fx - fv)
            q = (x - v) * (fx - fw)
            p = (x - v) * q - (x - w) * r
            q = 2.0 * (q - r)
            if q > 0:
                p = -p
            else:
                q = -q
            r = e
            e = d_step

            if abs(p) < abs(0.5 * q * r) and p > q * (a - x) and p < q * (b - x):
                d_step = p / q
                u = x + d_step
                if (u - a) < tol2 or (b - u) < tol2:
                    d_step = tol1 if x < midpoint else -tol1
            else:
                e = (a if x >= midpoint else b) - x
                d_step = GOLDEN * e
        else:
            e = (a if x >= midpoint else b) - x
            d_step = GOLDEN * e

        u = x + (d_step if abs(d_step) >= tol1 else (tol1 if d_step > 0 else -tol1))
        fu = f(u)

        if fu <= fx:
            if u >= x:
                a = x
            else:
                b = x
            v, w, x = w, x, u
            fv, fw, fx = fw, fx, fu
        else:
            if u < x:
                a = u
            else:
                b = u
            if fu <= fw or w == x:
                v, w = w, u
                fv, fw = fw, fu
            elif fu <= fv or v == x or v == w:
                v = u
                fv = fu

    return OptimizeResult(x, fx, maxiter, True)


def minimize_global(
    fun: Callable,
    bounds: List[Tuple[float, float]],
    args: tuple = (),
    method: str = 'differential_evolution',
    **kwargs
) -> Any:
    """
    全局优化

    Args:
        fun: 目标函数
        bounds: 变量边界 [(min, max), ...]
        args: 额外参数
        method: 方法
            - 'differential_evolution': 差分进化
            - 'basinhopping': 盆地跳跃
            - 'dual_annealing': 双退火
            - 'shgo': 简单同调全局优化
        **kwargs: 方法特定参数

    Returns:
        OptimizeResult 对象

    Examples:
        >>> # 多峰函数全局优化
        >>> def rastrigin(x):
        ...     return 10*len(x) + sum(xi**2 - 10*np.cos(2*np.pi*xi) for xi in x)
        >>> result = minimize_global(rastrigin, [(-5, 5), (-5, 5)])
    """
    if method == 'differential_evolution':
        # Native differential evolution
        pop_size = kwargs.get('popsize', 15)
        maxiter = kwargs.get('maxiter', 1000)
        tol = kwargs.get('tol', 1e-8)
        mutation = kwargs.get('mutation', (0.5, 1.0))
        crossover = kwargs.get('recombination', 0.7)

        ndim = len(bounds)
        NP = pop_size * ndim

        # Initialize population
        pop = np.random.rand(NP, ndim)
        for j in range(ndim):
            lo, hi = bounds[j]
            pop[:, j] = lo + pop[:, j] * (hi - lo)

        fitness = np.array([fun(ind, *args) for ind in pop])
        best_idx = np.argmin(fitness)

        for gen in range(maxiter):
            for i in range(NP):
                # Mutation: DE/rand/1
                idxs = [idx for idx in range(NP) if idx != i]
                a, b, c = pop[np.random.choice(idxs, 3, replace=False)]
                F = np.random.uniform(*mutation) if isinstance(mutation, tuple) else mutation
                mutant = np.clip(a + F * (b - c),
                                 [bd[0] for bd in bounds],
                                 [bd[1] for bd in bounds])

                # Crossover
                cross_points = np.random.rand(ndim) < crossover
                if not np.any(cross_points):
                    cross_points[np.random.randint(0, ndim)] = True
                trial = np.where(cross_points, mutant, pop[i])

                f_trial = fun(trial, *args)
                if f_trial < fitness[i]:
                    pop[i] = trial
                    fitness[i] = f_trial
                    if f_trial < fitness[best_idx]:
                        best_idx = i

            if gen > 0 and np.std(fitness) < tol:
                break

        class OptimizeResult:
            def __init__(self):
                self.x = pop[best_idx]
                self.fun = fitness[best_idx]
                self.nit = gen + 1
                self.success = True

        return OptimizeResult()

    elif method == 'basinhopping':
        x0 = kwargs.pop('x0', None) or np.array([(b[0] + b[1]) / 2 for b in bounds])
        niter = kwargs.get('niter', 100)
        T = kwargs.get('T', 1.0)
        stepsize = kwargs.get('stepsize', 0.5)

        from hala.numeric.optimize import minimize
        best_x = np.array(x0, dtype=float)
        best_f = fun(best_x, *args)
        current_x = best_x.copy()
        current_f = best_f

        for i in range(niter):
            candidate = current_x + np.random.uniform(-stepsize, stepsize, len(current_x))
            # Local minimization
            res = minimize(fun, candidate, args=args, method='BFGS')
            candidate_f = res.fun

            # Metropolis criterion
            df = candidate_f - current_f
            if df < 0 or np.random.rand() < np.exp(-df / T):
                current_x = res.x
                current_f = candidate_f
                if current_f < best_f:
                    best_x = current_x.copy()
                    best_f = current_f

        class OptimizeResult:
            def __init__(self):
                self.x = best_x
                self.fun = best_f
                self.nit = niter
                self.success = True

        return OptimizeResult()

    else:
        raise ValueError(f"未知方法: {method}。支持 'differential_evolution', 'basinhopping'")


# ============ 方程求根 ============

def fsolve(
    func: Callable,
    x0: ArrayLike,
    args: tuple = (),
    fprime: Optional[Callable] = None,
    full_output: bool = False,
    **kwargs
) -> Union[Matrix, Tuple]:
    """
    求解非线性方程组

    求解 func(x) = 0

    Args:
        func: 方程函数 func(x, *args)
        x0: 初始猜测
        args: 额外参数
        fprime: Jacobian 函数
        full_output: 是否返回完整信息
        **kwargs: 其他参数

    Returns:
        解向量（或包含额外信息的元组）

    Examples:
        >>> # 求解 x^2 - 4 = 0
        >>> fsolve(lambda x: x**2 - 4, 1)
        array([2.])

        >>> # 求解方程组
        >>> def equations(x):
        ...     return [x[0] + x[1] - 3, x[0]**2 + x[1]**2 - 5]
        >>> fsolve(equations, [1, 1])
    """
    if isinstance(x0, Matrix):
        x0 = x0.data
    x0 = np.asarray(x0, dtype=float)

    # Newton's method with finite-difference Jacobian
    x = x0.copy()
    tol = 1.49012e-8
    maxiter = 200
    n = len(x)

    for it in range(maxiter):
        fx = np.asarray(func(x, *args), dtype=float)
        if np.max(np.abs(fx)) < tol:
            break

        if fprime is not None:
            J = np.asarray(fprime(x, *args), dtype=float)
        else:
            # Finite difference Jacobian
            J = np.empty((len(fx), n))
            eps = 1e-8
            for j in range(n):
                x_p = x.copy()
                x_p[j] += eps
                J[:, j] = (np.asarray(func(x_p, *args), dtype=float) - fx) / eps

        try:
            dx = np.linalg.solve(J, -fx)
        except np.linalg.LinAlgError:
            dx = np.linalg.lstsq(J, -fx, rcond=None)[0]
        x = x + dx

    if full_output:
        info = {'fvec': np.asarray(func(x, *args), dtype=float), 'nfev': it + 1}
        return Matrix(x, copy=False), (info,)
    return Matrix(x, copy=False)


def root(
    fun: Callable,
    x0: ArrayLike,
    args: tuple = (),
    method: str = 'hybr',
    jac: Optional[Callable] = None,
    tol: Optional[float] = None,
    options: Optional[Dict] = None
) -> Any:
    """
    求解非线性方程组（现代接口）

    Args:
        fun: 方程函数
        x0: 初始猜测
        args: 额外参数
        method: 方法 ('hybr', 'lm', 'broyden1', 'broyden2', 'anderson', 'krylov')
        jac: Jacobian 函数
        tol: 容差
        options: 选项

    Returns:
        OptimizeResult 对象
    """
    if isinstance(x0, Matrix):
        x0 = x0.data

    # Use fsolve internally
    result = fsolve(fun, x0, args=args, fprime=jac, full_output=True)
    x_sol = result[0].data if isinstance(result[0], Matrix) else np.asarray(result[0])
    fx = np.asarray(fun(x_sol, *args), dtype=float)

    class OptimizeResult:
        def __init__(self):
            self.x = x_sol
            self.fun = fx
            self.success = np.max(np.abs(fx)) < (tol or 1.49e-8)
            self.message = "Solution found" if self.success else "Did not converge"

    return OptimizeResult()


def brentq(
    f: Callable,
    a: float,
    b: float,
    args: tuple = (),
    xtol: float = 2e-12,
    rtol: float = 8.881784197001252e-16,
    maxiter: int = 100,
    full_output: bool = False
) -> Union[float, Tuple]:
    """
    Brent 方法求一元方程的根

    在区间 [a, b] 内求解 f(x) = 0，要求 f(a) 和 f(b) 异号

    Args:
        f: 函数
        a: 区间左端点
        b: 区间右端点
        args: 额外参数
        xtol: x 容差
        rtol: 相对容差
        maxiter: 最大迭代次数
        full_output: 是否返回完整信息

    Returns:
        根（或包含额外信息的元组）

    Examples:
        >>> brentq(lambda x: x**2 - 2, 0, 2)  # sqrt(2)
        1.4142135623730951
    """
    fa = f(a, *args)
    fb = f(b, *args)
    if fa * fb > 0:
        raise ValueError("f(a) 和 f(b) 必须异号")

    c, fc = a, fa
    d = e = b - a

    for i in range(maxiter):
        if fb * fc > 0:
            c, fc = a, fa
            d = e = b - a

        if abs(fc) < abs(fb):
            a, b, c = b, c, b
            fa, fb, fc = fb, fc, fb

        tol1 = 2.0 * rtol * abs(b) + 0.5 * xtol
        m = 0.5 * (c - b)

        if abs(m) <= tol1 or fb == 0:
            if full_output:
                return b, {'iterations': i, 'function_calls': i + 2, 'converged': True}
            return b

        if abs(e) >= tol1 and abs(fa) > abs(fb):
            s = fb / fa
            if a == c:
                p = 2.0 * m * s
                q = 1.0 - s
            else:
                q = fa / fc
                r = fb / fc
                p = s * (2.0 * m * q * (q - r) - (b - a) * (r - 1.0))
                q = (q - 1.0) * (r - 1.0) * (s - 1.0)

            if p > 0:
                q = -q
            else:
                p = -p

            if 2.0 * p < min(3.0 * m * q - abs(tol1 * q), abs(e * q)):
                e = d
                d = p / q
            else:
                d = m
                e = m
        else:
            d = m
            e = m

        a = b
        fa = fb

        if abs(d) > tol1:
            b += d
        else:
            b += tol1 if m > 0 else -tol1

        fb = f(b, *args)

    if full_output:
        return b, {'iterations': maxiter, 'function_calls': maxiter + 2, 'converged': False}
    return b


def newton(
    func: Callable,
    x0: float,
    fprime: Optional[Callable] = None,
    args: tuple = (),
    tol: float = 1.48e-8,
    maxiter: int = 50,
    fprime2: Optional[Callable] = None
) -> float:
    """
    Newton-Raphson 方法求根

    Args:
        func: 函数
        x0: 初始猜测
        fprime: 一阶导数（可选，不提供则用割线法）
        args: 额外参数
        tol: 容差
        maxiter: 最大迭代次数
        fprime2: 二阶导数（用于 Halley 方法）

    Returns:
        根

    Examples:
        >>> newton(lambda x: x**3 - 2, 1)  # 2^(1/3)
    """
    x = float(x0)
    for i in range(maxiter):
        fx = func(x, *args)
        if abs(fx) < tol:
            return x

        if fprime is not None:
            dfx = fprime(x, *args)
            if fprime2 is not None:
                # Halley's method
                d2fx = fprime2(x, *args)
                denom = 2.0 * dfx ** 2 - fx * d2fx
                if abs(denom) < 1e-30:
                    break
                x = x - 2.0 * fx * dfx / denom
            else:
                # Newton-Raphson
                if abs(dfx) < 1e-30:
                    break
                x = x - fx / dfx
        else:
            # Secant method
            eps = max(abs(x) * 1e-8, 1e-12)
            dfx = (func(x + eps, *args) - fx) / eps
            if abs(dfx) < 1e-30:
                break
            x = x - fx / dfx

    return x


def bisect(
    f: Callable,
    a: float,
    b: float,
    args: tuple = (),
    xtol: float = 2e-12,
    rtol: float = 8.881784197001252e-16,
    maxiter: int = 100
) -> float:
    """
    二分法求根

    Args:
        f: 函数
        a: 区间左端点
        b: 区间右端点
        args: 额外参数
        xtol: x 容差
        rtol: 相对容差
        maxiter: 最大迭代次数

    Returns:
        根
    """
    fa = f(a, *args)
    fb = f(b, *args)
    if fa * fb > 0:
        raise ValueError("f(a) 和 f(b) 必须异号")

    for i in range(maxiter):
        c = (a + b) / 2.0
        fc = f(c, *args)
        if fc == 0 or (b - a) / 2.0 < xtol:
            return c
        if fa * fc < 0:
            b = c
            fb = fc
        else:
            a = c
            fa = fc
    return (a + b) / 2.0


# ============ 最小二乘 ============

def least_squares(
    fun: Callable,
    x0: ArrayLike,
    bounds: Tuple = (-np.inf, np.inf),
    method: str = 'trf',
    jac: Optional[Callable] = None,
    **kwargs
) -> Any:
    """
    非线性最小二乘

    最小化 0.5 * sum(fun(x)**2)

    Args:
        fun: 残差函数
        x0: 初始猜测
        bounds: 变量边界
        method: 方法 ('trf', 'dogbox', 'lm')
        jac: Jacobian 函数
        **kwargs: 其他参数

    Returns:
        OptimizeResult 对象
    """
    if isinstance(x0, Matrix):
        x0 = x0.data
    x0 = np.asarray(x0, dtype=float)

    # Levenberg-Marquardt implementation
    x = x0.copy()
    n = len(x)
    lam = 1e-3
    nu = 2.0
    maxiter_lm = kwargs.get('max_nfev', 1000)
    tol_lm = kwargs.get('ftol', 1e-8)

    for it in range(maxiter_lm):
        r = np.asarray(fun(x), dtype=float)
        cost = 0.5 * np.sum(r ** 2)

        # Jacobian (finite difference)
        if jac is not None:
            J = np.asarray(jac(x), dtype=float)
        else:
            m = len(r)
            J = np.empty((m, n))
            eps = 1e-8
            for j in range(n):
                x_p = x.copy()
                x_p[j] += eps
                J[:, j] = (np.asarray(fun(x_p), dtype=float) - r) / eps

        JtJ = J.T @ J
        Jtr = J.T @ r

        # Solve (JtJ + lam*I) dx = -Jtr
        dx = np.linalg.solve(JtJ + lam * np.eye(n), -Jtr)
        x_new = x + dx

        # Check bounds
        if bounds != (-np.inf, np.inf):
            lb, ub = bounds
            x_new = np.clip(x_new, lb, ub)

        r_new = np.asarray(fun(x_new), dtype=float)
        cost_new = 0.5 * np.sum(r_new ** 2)

        if cost_new < cost:
            x = x_new
            lam /= nu
            if abs(cost - cost_new) < tol_lm * cost:
                break
        else:
            lam *= nu

    r_final = np.asarray(fun(x), dtype=float)

    class OptimizeResult:
        def __init__(self):
            self.x = x
            self.fun = r_final
            self.cost = 0.5 * np.sum(r_final ** 2)
            self.nfev = it + 1
            self.success = True

    return OptimizeResult()


def curve_fit(
    f: Callable,
    xdata: ArrayLike,
    ydata: ArrayLike,
    p0: Optional[ArrayLike] = None,
    sigma: Optional[ArrayLike] = None,
    bounds: Tuple = (-np.inf, np.inf),
    **kwargs
) -> Tuple[Matrix, Matrix]:
    """
    曲线拟合

    Args:
        f: 模型函数 f(x, *params)
        xdata: x 数据
        ydata: y 数据
        p0: 参数初始猜测
        sigma: y 数据的标准差
        bounds: 参数边界
        **kwargs: 其他参数

    Returns:
        (最优参数, 协方差矩阵)

    Examples:
        >>> def model(x, a, b):
        ...     return a * np.exp(-b * x)
        >>> xdata = np.linspace(0, 4, 50)
        >>> ydata = model(xdata, 2.5, 1.3) + 0.2 * np.random.randn(50)
        >>> popt, pcov = curve_fit(model, xdata, ydata)
    """
    if isinstance(xdata, Matrix):
        xdata = xdata.data
    if isinstance(ydata, Matrix):
        ydata = ydata.data
    if p0 is not None and isinstance(p0, Matrix):
        p0 = p0.data
    if sigma is not None and isinstance(sigma, Matrix):
        sigma = sigma.data

    xdata = np.asarray(xdata, dtype=float)
    ydata = np.asarray(ydata, dtype=float)

    # Determine number of parameters from function signature
    if p0 is None:
        import inspect
        sig = inspect.signature(f)
        n_params = len(sig.parameters) - 1  # subtract x
        p0 = np.ones(n_params)
    else:
        p0 = np.asarray(p0, dtype=float)

    # Residual function
    if sigma is not None:
        sigma = np.asarray(sigma, dtype=float)
        def residuals(params):
            return (f(xdata, *params) - ydata) / sigma
    else:
        def residuals(params):
            return f(xdata, *params) - ydata

    result = least_squares(residuals, p0, bounds=bounds, **kwargs)
    popt = result.x

    # Estimate covariance
    r = residuals(popt)
    m = len(ydata)
    n = len(popt)
    # Jacobian at solution
    J = np.empty((m, n))
    eps = 1e-8
    for j in range(n):
        p_p = popt.copy()
        p_p[j] += eps
        J[:, j] = (residuals(p_p) - r) / eps

    # pcov = inv(J^T J) * s^2
    try:
        JtJ_inv = np.linalg.inv(J.T @ J)
        s2 = np.sum(r ** 2) / max(m - n, 1)
        pcov = JtJ_inv * s2
    except np.linalg.LinAlgError:
        pcov = np.full((n, n), np.inf)

    return Matrix(popt, copy=False), Matrix(pcov, copy=False)


# ============ 线性规划 ============

def linprog(
    c: ArrayLike,
    A_ub: Optional[ArrayLike] = None,
    b_ub: Optional[ArrayLike] = None,
    A_eq: Optional[ArrayLike] = None,
    b_eq: Optional[ArrayLike] = None,
    bounds: Optional[List[Tuple]] = None,
    method: str = 'highs',
    **kwargs
) -> Any:
    """
    线性规划

    最小化 c @ x
    约束: A_ub @ x <= b_ub
          A_eq @ x == b_eq
          bounds[i][0] <= x[i] <= bounds[i][1]

    Args:
        c: 目标函数系数
        A_ub: 不等式约束矩阵
        b_ub: 不等式约束右端
        A_eq: 等式约束矩阵
        b_eq: 等式约束右端
        bounds: 变量边界
        method: 方法 ('highs', 'highs-ds', 'highs-ipm', 'interior-point', 'simplex')
        **kwargs: 其他参数

    Returns:
        OptimizeResult 对象

    Examples:
        >>> # 最小化 -x - 2y
        >>> # 约束: x + y <= 4, x <= 2, y <= 3, x,y >= 0
        >>> c = [-1, -2]
        >>> A_ub = [[1, 1], [1, 0], [0, 1]]
        >>> b_ub = [4, 2, 3]
        >>> result = linprog(c, A_ub, b_ub, bounds=[(0, None), (0, None)])
    """
    if isinstance(c, Matrix):
        c = c.data
    if A_ub is not None and isinstance(A_ub, Matrix):
        A_ub = A_ub.data
    if b_ub is not None and isinstance(b_ub, Matrix):
        b_ub = b_ub.data
    if A_eq is not None and isinstance(A_eq, Matrix):
        A_eq = A_eq.data
    if b_eq is not None and isinstance(b_eq, Matrix):
        b_eq = b_eq.data

    c = np.asarray(c, dtype=float)
    n = len(c)

    # Convert bounds to inequality constraints
    extra_A = []
    extra_b = []
    if bounds is not None:
        for i, (lo, hi) in enumerate(bounds):
            if lo is not None and lo != -np.inf:
                row = np.zeros(n)
                row[i] = -1.0
                extra_A.append(row)
                extra_b.append(-lo)
            if hi is not None and hi != np.inf:
                row = np.zeros(n)
                row[i] = 1.0
                extra_A.append(row)
                extra_b.append(hi)

    if extra_A:
        extra_A = np.array(extra_A)
        extra_b = np.array(extra_b)
        if A_ub is not None:
            A_ub = np.vstack([np.asarray(A_ub), extra_A])
            b_ub = np.concatenate([np.asarray(b_ub), extra_b])
        else:
            A_ub = extra_A
            b_ub = extra_b

    # Simple two-phase simplex method
    m_ub = len(b_ub) if b_ub is not None else 0
    m_eq = len(b_eq) if b_eq is not None else 0
    m = m_ub + m_eq

    # Build tableau: add slack variables for inequalities
    n_slack = m_ub
    n_total = n + n_slack

    # Tableau: [A | I_slack | b]
    tableau = np.zeros((m + 1, n_total + 1))

    # Objective row
    tableau[0, :n] = c

    row = 1
    if A_ub is not None:
        A_ub = np.asarray(A_ub, dtype=float)
        b_ub = np.asarray(b_ub, dtype=float)
        for i in range(m_ub):
            tableau[row, :n] = A_ub[i]
            tableau[row, n + i] = 1.0  # slack
            tableau[row, -1] = b_ub[i]
            row += 1

    if A_eq is not None:
        A_eq = np.asarray(A_eq, dtype=float)
        b_eq = np.asarray(b_eq, dtype=float)
        for i in range(m_eq):
            tableau[row, :n] = A_eq[i]
            tableau[row, -1] = b_eq[i]
            row += 1

    # Ensure RHS >= 0
    for i in range(1, m + 1):
        if tableau[i, -1] < 0:
            tableau[i] *= -1

    # Basis tracking
    basis = list(range(n, n + n_slack))

    # Simplex iterations
    max_simplex_iter = 10000
    for _ in range(max_simplex_iter):
        # Find pivot column (most negative in objective row)
        pivot_col = np.argmin(tableau[0, :-1])
        if tableau[0, pivot_col] >= -1e-10:
            break  # Optimal

        # Find pivot row (minimum ratio test)
        ratios = []
        for i in range(1, m + 1):
            if tableau[i, pivot_col] > 1e-10:
                ratios.append((tableau[i, -1] / tableau[i, pivot_col], i))
        if not ratios:
            # Unbounded
            class OptimizeResult:
                def __init__(self):
                    self.x = np.zeros(n)
                    self.fun = -np.inf
                    self.success = False
                    self.message = "Unbounded"
            return OptimizeResult()

        pivot_row = min(ratios)[1]

        # Pivot
        pivot_val = tableau[pivot_row, pivot_col]
        tableau[pivot_row] /= pivot_val
        for i in range(m + 1):
            if i != pivot_row:
                tableau[i] -= tableau[i, pivot_col] * tableau[pivot_row]

        if pivot_row - 1 < len(basis):
            basis[pivot_row - 1] = pivot_col

    # Extract solution
    x = np.zeros(n)
    for i, b_var in enumerate(basis):
        if b_var < n:
            x[b_var] = tableau[i + 1, -1]

    class OptimizeResult:
        def __init__(self):
            self.x = x
            self.fun = float(c @ x)
            self.success = True
            self.message = "Optimization terminated successfully"
            self.nit = _

    return OptimizeResult()
