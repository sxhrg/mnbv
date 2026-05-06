"""
HaLa 符号求解模块（纯Python实现）

提供方程求解、多项式求根等功能。

所有代码从底层实现，不依赖SymPy。
"""

from typing import Union, List, Optional, Dict, Set, Tuple, Any
from hala.symbolic.expression import (
    Expr, Symbol, Integer, Rational, Float, NamedConstant,
    Add, Sub, Mul, Div, Pow, Neg,
    Sin, Cos, Tan, Exp, Ln, Log, Sqrt, Abs,
    pi, e, oo, symbols, _to_expr
)
import math
import cmath


# ==================== 多项式操作 ====================

class Polynomial:
    """
    多项式类

    用系数列表表示多项式：[a0, a1, a2, ...] 表示 a0 + a1*x + a2*x^2 + ...
    """

    def __init__(self, coeffs: List[Union[int, float, complex]], var: Symbol = None):
        # 移除前导零
        while len(coeffs) > 1 and abs(coeffs[-1]) < 1e-15:
            coeffs.pop()
        self.coeffs = coeffs
        self.var = var or Symbol('x')

    @property
    def degree(self) -> int:
        return len(self.coeffs) - 1

    def __repr__(self) -> str:
        terms = []
        for i, c in enumerate(self.coeffs):
            if abs(c) < 1e-15:
                continue
            if i == 0:
                terms.append(str(c))
            elif i == 1:
                terms.append(f"{c}*{self.var}")
            else:
                terms.append(f"{c}*{self.var}**{i}")
        return " + ".join(terms) if terms else "0"

    def eval(self, x: Union[float, complex]) -> Union[float, complex]:
        """Horner 法求值"""
        result = 0
        for c in reversed(self.coeffs):
            result = result * x + c
        return result

    def derivative(self) -> 'Polynomial':
        """求导"""
        if self.degree == 0:
            return Polynomial([0], self.var)
        new_coeffs = [i * c for i, c in enumerate(self.coeffs)][1:]
        return Polynomial(new_coeffs, self.var)

    def __add__(self, other: 'Polynomial') -> 'Polynomial':
        n = max(len(self.coeffs), len(other.coeffs))
        result = [0] * n
        for i, c in enumerate(self.coeffs):
            result[i] += c
        for i, c in enumerate(other.coeffs):
            result[i] += c
        return Polynomial(result, self.var)

    def __mul__(self, other: 'Polynomial') -> 'Polynomial':
        n = len(self.coeffs) + len(other.coeffs) - 1
        result = [0] * n
        for i, a in enumerate(self.coeffs):
            for j, b in enumerate(other.coeffs):
                result[i + j] += a * b
        return Polynomial(result, self.var)


def expr_to_polynomial(expr: Expr, var: Symbol) -> Polynomial:
    """
    将表达式转换为多项式

    仅支持关于 var 的多项式表达式。
    """
    coeffs = {}

    def collect_terms(e: Expr, coeff: float = 1.0):
        if var not in e.free_symbols:
            # 常数项
            val = e.eval() if hasattr(e, 'eval') else float(e)
            coeffs[0] = coeffs.get(0, 0) + coeff * val
        elif e == var:
            coeffs[1] = coeffs.get(1, 0) + coeff
        elif isinstance(e, Pow):
            if e.left == var and isinstance(e.right, Integer):
                n = e.right.value
                coeffs[n] = coeffs.get(n, 0) + coeff
            else:
                raise ValueError(f"不支持的幂次形式: {e}")
        elif isinstance(e, Mul):
            # 处理 c * x^n 形式
            const = 1.0
            power = 0
            for factor in [e.left, e.right]:
                if var not in factor.free_symbols:
                    const *= factor.eval()
                elif factor == var:
                    power = 1
                elif isinstance(factor, Pow) and factor.left == var:
                    if isinstance(factor.right, Integer):
                        power = factor.right.value
                    else:
                        raise ValueError(f"不支持的幂次: {factor}")
                else:
                    raise ValueError(f"不支持的乘法项: {factor}")
            coeffs[power] = coeffs.get(power, 0) + coeff * const
        elif isinstance(e, Add):
            collect_terms(e.left, coeff)
            collect_terms(e.right, coeff)
        elif isinstance(e, Sub):
            collect_terms(e.left, coeff)
            collect_terms(e.right, -coeff)
        elif isinstance(e, Neg):
            collect_terms(e.arg, -coeff)
        elif isinstance(e, Integer):
            coeffs[0] = coeffs.get(0, 0) + coeff * e.value
        elif isinstance(e, Float):
            coeffs[0] = coeffs.get(0, 0) + coeff * e.value
        else:
            raise ValueError(f"不支持的表达式类型: {type(e)}")

    collect_terms(expr)

    if not coeffs:
        return Polynomial([0], var)

    max_deg = max(coeffs.keys())
    coeff_list = [coeffs.get(i, 0) for i in range(max_deg + 1)]
    return Polynomial(coeff_list, var)


# ==================== 方程求解 ====================

def solve(equations: Union[Expr, List[Expr]],
          variables: Union[Symbol, List[Symbol]] = None,
          **kwargs) -> Union[List, Dict]:
    """
    求解代数方程

    Args:
        equations: 方程或方程列表（等于零的表达式）
        variables: 求解变量
        **kwargs: 额外参数

    Returns:
        解列表或解字典

    Examples:
        >>> x = Symbol('x')
        >>> solve(x**2 - 1, x)
        [-1, 1]
    """
    # 单个方程
    if isinstance(equations, Expr):
        if variables is None:
            # 自动检测变量
            free_syms = equations.free_symbols
            if len(free_syms) == 1:
                variables = list(free_syms)[0]
            else:
                raise ValueError("请指定求解变量")

        if isinstance(variables, Symbol):
            return _solve_single(equations, variables)

    # 方程组
    if isinstance(equations, list):
        if variables is None:
            all_syms = set()
            for eq in equations:
                all_syms |= eq.free_symbols
            variables = list(all_syms)

        if isinstance(variables, list):
            return _solve_system(equations, variables)

    raise ValueError("无法求解")


def _solve_single(equation: Expr, var: Symbol) -> List[Expr]:
    """求解单变量方程"""

    # 尝试转换为多项式
    try:
        poly = expr_to_polynomial(equation, var)
        return _solve_polynomial(poly)
    except ValueError:
        pass

    # 线性方程: ax + b = 0 => x = -b/a
    if _is_linear(equation, var):
        a, b = _extract_linear_coeffs(equation, var)
        if abs(a) < 1e-15:
            if abs(b) < 1e-15:
                return [Symbol('any')]  # 恒等式
            return []  # 矛盾
        return [Div(Neg(b), a).simplify()]

    # 二次方程
    if _is_quadratic(equation, var):
        a, b, c = _extract_quadratic_coeffs(equation, var)
        return _solve_quadratic(a, b, c)

    # 指数方程: e^f(x) = g => f(x) = ln(g)
    if isinstance(equation, Sub):
        if isinstance(equation.left, Exp):
            # e^f - g = 0 => f = ln(g)
            f = equation.left.arg
            g = equation.right
            new_eq = Sub(f, Ln(g))
            return _solve_single(new_eq, var)

    # 对数方程: ln(f(x)) = g => f(x) = e^g
    if isinstance(equation, Sub):
        if isinstance(equation.left, Ln):
            f = equation.left.arg
            g = equation.right
            new_eq = Sub(f, Exp(g))
            return _solve_single(new_eq, var)

    # 三角方程（简单情况）
    if isinstance(equation, Sub):
        if isinstance(equation.left, Sin):
            # sin(f) = c
            f = equation.left.arg
            c = equation.right
            if isinstance(c, (Integer, Float)):
                c_val = c.eval()
                if abs(c_val) <= 1:
                    # f = arcsin(c) + 2πk 或 f = π - arcsin(c) + 2πk
                    base_sol = Float(math.asin(c_val))
                    return [Sub(base_sol, f).simplify()]

    # 无法求解，返回数值解
    numerical_sols = _numerical_solve(equation, var)
    return [Float(s) for s in numerical_sols]


def _solve_polynomial(poly: Polynomial) -> List[Expr]:
    """求解多项式方程"""
    deg = poly.degree

    if deg == 0:
        # 常数
        if abs(poly.coeffs[0]) < 1e-15:
            return [Symbol('any')]
        return []

    if deg == 1:
        # ax + b = 0
        a, b = poly.coeffs[1], poly.coeffs[0]
        return [Float(-b / a)]

    if deg == 2:
        # ax^2 + bx + c = 0
        c, b, a = poly.coeffs
        return _solve_quadratic(Float(a), Float(b), Float(c))

    if deg == 3:
        # 三次方程 - Cardano 公式
        return _solve_cubic(poly)

    if deg == 4:
        # 四次方程 - Ferrari 公式
        return _solve_quartic(poly)

    # 高次多项式 - 数值方法
    return [Float(r) for r in _find_polynomial_roots(poly)]


def _solve_quadratic(a: Expr, b: Expr, c: Expr) -> List[Expr]:
    """求解二次方程 ax^2 + bx + c = 0"""
    try:
        a_val = a.eval() if hasattr(a, 'eval') else float(a)
        b_val = b.eval() if hasattr(b, 'eval') else float(b)
        c_val = c.eval() if hasattr(c, 'eval') else float(c)

        discriminant = b_val ** 2 - 4 * a_val * c_val

        if discriminant >= 0:
            sqrt_d = math.sqrt(discriminant)
            x1 = (-b_val + sqrt_d) / (2 * a_val)
            x2 = (-b_val - sqrt_d) / (2 * a_val)
            if abs(x1 - x2) < 1e-15:
                return [Float(x1)]
            return [Float(x1), Float(x2)]
        else:
            # 复数根
            sqrt_d = cmath.sqrt(discriminant)
            x1 = (-b_val + sqrt_d) / (2 * a_val)
            x2 = (-b_val - sqrt_d) / (2 * a_val)
            return [ComplexNumber(x1.real, x1.imag),
                    ComplexNumber(x2.real, x2.imag)]
    except:
        # 符号求解
        discriminant = Sub(Pow(b, Integer(2)), Mul(Integer(4), Mul(a, c)))
        sqrt_d = Sqrt(discriminant)
        x1 = Div(Add(Neg(b), sqrt_d), Mul(Integer(2), a))
        x2 = Div(Sub(Neg(b), sqrt_d), Mul(Integer(2), a))
        return [x1.simplify(), x2.simplify()]


def _solve_cubic(poly: Polynomial) -> List[Expr]:
    """求解三次方程 - Cardano 公式"""
    coeffs = poly.coeffs
    d, c, b, a = coeffs[0], coeffs[1], coeffs[2], coeffs[3]

    # 归一化
    a, b, c, d = 1, b/a, c/a, d/a

    # Cardano 替换: x = t - b/3
    p = c - b**2 / 3
    q = 2*b**3/27 - b*c/3 + d

    discriminant = q**2/4 + p**3/27

    roots = []

    if discriminant > 0:
        # 一个实根，两个复数根
        u = (-q/2 + cmath.sqrt(discriminant)) ** (1/3)
        v = (-q/2 - cmath.sqrt(discriminant)) ** (1/3)
        t1 = u + v
        roots.append(t1.real - b/3)
        # 复数根
        omega = cmath.exp(2j * cmath.pi / 3)
        t2 = omega * u + omega**2 * v
        t3 = omega**2 * u + omega * v
        roots.append(t2 - b/3)
        roots.append(t3 - b/3)
    elif discriminant == 0:
        if q == 0:
            roots = [-b/3, -b/3, -b/3]
        else:
            u = (-q/2) ** (1/3)
            roots = [2*u - b/3, -u - b/3, -u - b/3]
    else:
        # 三个实根
        phi = math.acos(-q/2 * math.sqrt(-27/p**3))
        t = 2 * math.sqrt(-p/3)
        for k in range(3):
            roots.append(t * math.cos((phi + 2*k*math.pi)/3) - b/3)

    result = []
    for r in roots:
        if isinstance(r, complex):
            if abs(r.imag) < 1e-10:
                result.append(Float(r.real))
            else:
                result.append(ComplexNumber(r.real, r.imag))
        else:
            result.append(Float(r))

    return result


def _solve_quartic(poly: Polynomial) -> List[Expr]:
    """求解四次方程 - Ferrari 方法"""
    # 简化实现：使用数值方法
    return [Float(r) for r in _find_polynomial_roots(poly)]


def _find_polynomial_roots(poly: Polynomial, max_iter: int = 100) -> List[complex]:
    """
    使用 Durand-Kerner 方法数值求多项式根
    """
    n = poly.degree
    if n == 0:
        return []

    # 初始猜测
    roots = [cmath.exp(2j * cmath.pi * k / n) * 0.4 for k in range(n)]

    for _ in range(max_iter):
        new_roots = []
        for i in range(n):
            denom = 1.0
            for j in range(n):
                if i != j:
                    denom *= (roots[i] - roots[j])
            if abs(denom) > 1e-15:
                new_roots.append(roots[i] - poly.eval(roots[i]) / denom)
            else:
                new_roots.append(roots[i])
        roots = new_roots

        # 检查收敛
        if all(abs(poly.eval(r)) < 1e-10 for r in roots):
            break

    return roots


class ComplexNumber(Expr):
    """复数"""

    def __init__(self, real: float, imag: float):
        self.real = real
        self.imag = imag

    def __repr__(self) -> str:
        if abs(self.imag) < 1e-15:
            return str(self.real)
        if abs(self.real) < 1e-15:
            return f"{self.imag}*I"
        if self.imag >= 0:
            return f"{self.real} + {self.imag}*I"
        return f"{self.real} - {-self.imag}*I"

    def __eq__(self, other) -> bool:
        if isinstance(other, ComplexNumber):
            return (abs(self.real - other.real) < 1e-15 and
                    abs(self.imag - other.imag) < 1e-15)
        return False

    def eval(self, env: Dict = None) -> complex:
        return complex(self.real, self.imag)

    def diff(self, var: Symbol) -> Expr:
        return Integer(0)


def _solve_system(equations: List[Expr], variables: List[Symbol]) -> Dict:
    """求解方程组"""
    n = len(equations)
    m = len(variables)

    if n != m:
        # 欠定或超定系统
        pass

    # 尝试线性系统
    try:
        A, b = _extract_linear_system(equations, variables)
        solution = _solve_linear_system(A, b)
        return {var: Float(sol) for var, sol in zip(variables, solution)}
    except:
        pass

    # 非线性系统 - 数值方法
    initial_guess = [0.0] * len(variables)
    solution = _newton_system(equations, variables, initial_guess)
    return {var: Float(sol) for var, sol in zip(variables, solution)}


def _extract_linear_system(equations: List[Expr],
                           variables: List[Symbol]) -> Tuple[List[List[float]], List[float]]:
    """提取线性系统的系数矩阵"""
    n = len(equations)
    m = len(variables)
    A = [[0.0] * m for _ in range(n)]
    b = [0.0] * n

    for i, eq in enumerate(equations):
        for j, var in enumerate(variables):
            # 提取 var 的系数
            A[i][j] = _get_coefficient(eq, var)

        # 常数项
        const_part = eq
        for j, var in enumerate(variables):
            const_part = const_part.subs({var: Integer(0)})
        b[i] = -const_part.eval()

    return A, b


def _get_coefficient(expr: Expr, var: Symbol) -> float:
    """获取表达式中变量的系数"""
    # 简化实现
    h = 1e-8
    env1 = {var: 1.0}
    env2 = {var: 0.0}

    try:
        # 用其他变量设为0
        for sym in expr.free_symbols:
            if sym != var:
                env1[sym] = 0.0
                env2[sym] = 0.0

        val1 = expr.eval(env1)
        val2 = expr.eval(env2)
        return val1 - val2
    except:
        return 0.0


def _solve_linear_system(A: List[List[float]], b: List[float]) -> List[float]:
    """高斯消元法求解线性系统"""
    n = len(b)
    # 增广矩阵
    aug = [row + [bi] for row, bi in zip(A, b)]

    # 前向消元
    for i in range(n):
        # 选主元
        max_row = i
        for k in range(i + 1, n):
            if abs(aug[k][i]) > abs(aug[max_row][i]):
                max_row = k
        aug[i], aug[max_row] = aug[max_row], aug[i]

        if abs(aug[i][i]) < 1e-15:
            raise ValueError("矩阵奇异，无唯一解")

        # 消元
        for k in range(i + 1, n):
            factor = aug[k][i] / aug[i][i]
            for j in range(i, n + 1):
                aug[k][j] -= factor * aug[i][j]

    # 回代
    x = [0.0] * n
    for i in range(n - 1, -1, -1):
        x[i] = aug[i][n]
        for j in range(i + 1, n):
            x[i] -= aug[i][j] * x[j]
        x[i] /= aug[i][i]

    return x


def _newton_system(equations: List[Expr], variables: List[Symbol],
                   x0: List[float], max_iter: int = 50, tol: float = 1e-10) -> List[float]:
    """多元牛顿法求解非线性方程组"""
    from hala.symbolic.calculus_pure import diff

    n = len(variables)
    x = list(x0)

    for _ in range(max_iter):
        # 计算函数值
        env = {var: val for var, val in zip(variables, x)}
        F = [eq.eval(env) for eq in equations]

        # 检查收敛
        if max(abs(f) for f in F) < tol:
            break

        # 计算 Jacobian
        J = [[0.0] * n for _ in range(n)]
        for i, eq in enumerate(equations):
            for j, var in enumerate(variables):
                deriv = diff(eq, var)
                J[i][j] = deriv.eval(env)

        # 解线性系统 J * dx = -F
        try:
            dx = _solve_linear_system(J, [-f for f in F])
            x = [xi + dxi for xi, dxi in zip(x, dx)]
        except:
            break

    return x


def _numerical_solve(equation: Expr, var: Symbol,
                     x0: float = 0.0, max_iter: int = 100) -> List[float]:
    """牛顿法数值求解"""
    from hala.symbolic.calculus_pure import diff

    solutions = []
    deriv = diff(equation, var)

    # 尝试多个初始点
    initial_points = [0.0, 1.0, -1.0, 10.0, -10.0, 0.5, -0.5]

    for x0 in initial_points:
        x = x0
        for _ in range(max_iter):
            try:
                fx = equation.eval({var: x})
                if abs(fx) < 1e-12:
                    # 检查是否是新解
                    is_new = True
                    for sol in solutions:
                        if abs(x - sol) < 1e-8:
                            is_new = False
                            break
                    if is_new:
                        solutions.append(x)
                    break

                dfx = deriv.eval({var: x})
                if abs(dfx) < 1e-15:
                    break
                x = x - fx / dfx
            except:
                break

    return solutions


# ==================== 辅助函数 ====================

def _is_linear(expr: Expr, var: Symbol) -> bool:
    """检查是否是关于 var 的线性表达式"""
    if var not in expr.free_symbols:
        return True
    if expr == var:
        return True
    if isinstance(expr, (Add, Sub)):
        return _is_linear(expr.left, var) and _is_linear(expr.right, var)
    if isinstance(expr, Mul):
        left_has_var = var in expr.left.free_symbols
        right_has_var = var in expr.right.free_symbols
        if left_has_var and right_has_var:
            return False
        if left_has_var:
            return _is_linear(expr.left, var)
        if right_has_var:
            return _is_linear(expr.right, var)
        return True
    if isinstance(expr, Neg):
        return _is_linear(expr.arg, var)
    if isinstance(expr, Pow):
        if var in expr.left.free_symbols:
            return False
    return True


def _is_quadratic(expr: Expr, var: Symbol) -> bool:
    """检查是否是关于 var 的二次表达式"""
    try:
        poly = expr_to_polynomial(expr, var)
        return poly.degree == 2
    except:
        return False


def _extract_linear_coeffs(expr: Expr, var: Symbol) -> Tuple[Expr, Expr]:
    """提取线性系数 ax + b 中的 a 和 b"""
    # 简化实现
    a = Float(_get_coefficient(expr, var))

    # b = expr(var=0)
    b = expr.subs({var: Integer(0)})

    return a, b


def _extract_quadratic_coeffs(expr: Expr, var: Symbol) -> Tuple[Expr, Expr, Expr]:
    """提取二次系数 ax^2 + bx + c 中的 a, b, c"""
    try:
        poly = expr_to_polynomial(expr, var)
        c = Float(poly.coeffs[0]) if len(poly.coeffs) > 0 else Float(0)
        b = Float(poly.coeffs[1]) if len(poly.coeffs) > 1 else Float(0)
        a = Float(poly.coeffs[2]) if len(poly.coeffs) > 2 else Float(0)
        return a, b, c
    except:
        raise ValueError("无法提取二次系数")


# ==================== 多项式操作 ====================

def roots(expr: Expr, var: Symbol) -> Dict[Expr, int]:
    """
    求多项式的根（带重数）

    Args:
        expr: 多项式表达式
        var: 变量

    Returns:
        {根: 重数} 字典
    """
    solutions = solve(expr, var)
    root_counts = {}

    for sol in solutions:
        found = False
        for existing in root_counts:
            if isinstance(sol, Float) and isinstance(existing, Float):
                if abs(sol.value - existing.value) < 1e-10:
                    root_counts[existing] += 1
                    found = True
                    break
        if not found:
            root_counts[sol] = 1

    return root_counts


def real_roots(expr: Expr, var: Symbol) -> List[Expr]:
    """求多项式的实根"""
    all_roots = solve(expr, var)
    return [r for r in all_roots
            if not isinstance(r, ComplexNumber) or abs(r.imag) < 1e-10]


# ==================== 方程类 ====================

class Eq:
    """等式对象"""

    def __init__(self, lhs: Expr, rhs: Expr = None):
        self.lhs = _to_expr(lhs)
        self.rhs = _to_expr(rhs) if rhs is not None else Integer(0)

    def __repr__(self) -> str:
        return f"Eq({self.lhs}, {self.rhs})"

    def to_expr(self) -> Expr:
        """转换为 lhs - rhs = 0 形式"""
        return Sub(self.lhs, self.rhs)


# ==================== 导出 ====================

__all__ = [
    # 求解
    'solve', 'roots', 'real_roots',

    # 多项式
    'Polynomial', 'expr_to_polynomial',

    # 复数
    'ComplexNumber',

    # 方程类
    'Eq',
]
