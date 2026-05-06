"""
HaLa 符号代数模块（纯Python实现）

提供表达式化简、展开、因式分解等功能。

所有代码从底层实现，不依赖SymPy。
"""

from typing import Union, List, Optional, Dict, Any, Tuple
from hala.symbolic.expression import (
    Expr, Symbol, Integer, Rational, Float, NamedConstant,
    Add, Sub, Mul, Div, Pow, Neg,
    Sin, Cos, Tan, Exp, Ln, Log, Sqrt, Abs,
    Sinh, Cosh, Tanh, Asin, Acos, Atan,
    pi, e, oo, symbols, _to_expr
)
import math


# ==================== 表达式简化 ====================

def simplify(expr: Expr, **kwargs) -> Expr:
    """
    化简表达式

    自动应用各种化简规则。

    Args:
        expr: 符号表达式

    Returns:
        化简后的表达式

    Examples:
        >>> x = Symbol('x')
        >>> simplify(sin(x)**2 + cos(x)**2)
        1
    """
    # 多轮简化直到不再变化
    prev = None
    current = expr
    max_iterations = 10

    for _ in range(max_iterations):
        prev = current

        # 基本简化
        current = current.simplify()

        # 三角恒等式
        current = _simplify_trig(current)

        # 幂简化
        current = _simplify_powers(current)

        # 对数简化
        current = _simplify_log(current)

        # 有理表达式简化
        current = _simplify_rational(current)

        if _expr_equals(prev, current):
            break

    return current


def _expr_equals(a: Expr, b: Expr) -> bool:
    """比较两个表达式是否相等"""
    return repr(a) == repr(b)


def _simplify_trig(expr: Expr) -> Expr:
    """三角函数简化"""
    # sin^2(x) + cos^2(x) = 1
    if isinstance(expr, Add):
        left = expr.left
        right = expr.right

        # 检查 sin^2 + cos^2 模式
        if (isinstance(left, Pow) and isinstance(right, Pow) and
            left.right == Integer(2) and right.right == Integer(2)):
            if isinstance(left.left, Sin) and isinstance(right.left, Cos):
                if left.left.arg == right.left.arg:
                    return Integer(1)
            if isinstance(left.left, Cos) and isinstance(right.left, Sin):
                if left.left.arg == right.left.arg:
                    return Integer(1)

        # 递归简化
        return Add(_simplify_trig(left), _simplify_trig(right))

    if isinstance(expr, Sub):
        return Sub(_simplify_trig(expr.left), _simplify_trig(expr.right))

    if isinstance(expr, Mul):
        return Mul(_simplify_trig(expr.left), _simplify_trig(expr.right))

    if isinstance(expr, Div):
        return Div(_simplify_trig(expr.left), _simplify_trig(expr.right))

    if isinstance(expr, Pow):
        return Pow(_simplify_trig(expr.left), _simplify_trig(expr.right))

    if isinstance(expr, Neg):
        return Neg(_simplify_trig(expr.arg))

    return expr


def _simplify_powers(expr: Expr) -> Expr:
    """幂运算简化"""
    if isinstance(expr, Pow):
        base = _simplify_powers(expr.left)
        exp = _simplify_powers(expr.right)

        # x^0 = 1
        if isinstance(exp, Integer) and exp.value == 0:
            return Integer(1)

        # x^1 = x
        if isinstance(exp, Integer) and exp.value == 1:
            return base

        # 0^x = 0 (x > 0)
        if isinstance(base, Integer) and base.value == 0:
            return Integer(0)

        # 1^x = 1
        if isinstance(base, Integer) and base.value == 1:
            return Integer(1)

        # (x^a)^b = x^(a*b)
        if isinstance(base, Pow):
            new_exp = Mul(base.right, exp).simplify()
            return Pow(base.left, new_exp)

        # x^a * x^b = x^(a+b) 需要在 Mul 简化中处理

        return Pow(base, exp)

    if isinstance(expr, Mul):
        left = _simplify_powers(expr.left)
        right = _simplify_powers(expr.right)

        # x^a * x^b = x^(a+b)
        if isinstance(left, Pow) and isinstance(right, Pow):
            if left.left == right.left:
                new_exp = Add(left.right, right.right).simplify()
                return Pow(left.left, new_exp)

        # x * x^n = x^(n+1)
        if isinstance(right, Pow) and left == right.left:
            new_exp = Add(right.right, Integer(1)).simplify()
            return Pow(left, new_exp)

        if isinstance(left, Pow) and right == left.left:
            new_exp = Add(left.right, Integer(1)).simplify()
            return Pow(right, new_exp)

        return Mul(left, right)

    if isinstance(expr, Add):
        return Add(_simplify_powers(expr.left), _simplify_powers(expr.right))

    if isinstance(expr, Sub):
        return Sub(_simplify_powers(expr.left), _simplify_powers(expr.right))

    if isinstance(expr, Div):
        return Div(_simplify_powers(expr.left), _simplify_powers(expr.right))

    if isinstance(expr, Neg):
        return Neg(_simplify_powers(expr.arg))

    return expr


def _simplify_log(expr: Expr) -> Expr:
    """对数简化"""
    # ln(1) = 0
    if isinstance(expr, Ln):
        arg = _simplify_log(expr.arg)
        if isinstance(arg, Integer) and arg.value == 1:
            return Integer(0)
        if arg == e:
            return Integer(1)
        # ln(e^x) = x
        if isinstance(arg, Exp):
            return arg.arg
        return Ln(arg)

    # exp(ln(x)) = x
    if isinstance(expr, Exp):
        arg = _simplify_log(expr.arg)
        if isinstance(arg, Ln):
            return arg.arg
        return Exp(arg)

    if isinstance(expr, Add):
        return Add(_simplify_log(expr.left), _simplify_log(expr.right))

    if isinstance(expr, Sub):
        return Sub(_simplify_log(expr.left), _simplify_log(expr.right))

    if isinstance(expr, Mul):
        return Mul(_simplify_log(expr.left), _simplify_log(expr.right))

    if isinstance(expr, Div):
        return Div(_simplify_log(expr.left), _simplify_log(expr.right))

    if isinstance(expr, Pow):
        return Pow(_simplify_log(expr.left), _simplify_log(expr.right))

    return expr


def _simplify_rational(expr: Expr) -> Expr:
    """有理表达式简化"""
    if isinstance(expr, Div):
        num = _simplify_rational(expr.left)
        den = _simplify_rational(expr.right)

        # 0/x = 0
        if isinstance(num, Integer) and num.value == 0:
            return Integer(0)

        # x/1 = x
        if isinstance(den, Integer) and den.value == 1:
            return num

        # x/x = 1
        if _expr_equals(num, den):
            return Integer(1)

        # 约分
        if isinstance(num, Integer) and isinstance(den, Integer):
            g = math.gcd(abs(num.value), abs(den.value))
            if g > 1:
                return Div(Integer(num.value // g), Integer(den.value // g))

        return Div(num, den)

    if isinstance(expr, Add):
        return Add(_simplify_rational(expr.left), _simplify_rational(expr.right))

    if isinstance(expr, Sub):
        return Sub(_simplify_rational(expr.left), _simplify_rational(expr.right))

    if isinstance(expr, Mul):
        return Mul(_simplify_rational(expr.left), _simplify_rational(expr.right))

    if isinstance(expr, Pow):
        return Pow(_simplify_rational(expr.left), _simplify_rational(expr.right))

    if isinstance(expr, Neg):
        return Neg(_simplify_rational(expr.arg))

    return expr


# ==================== 展开 ====================

def expand(expr: Expr, **kwargs) -> Expr:
    """
    展开表达式

    Args:
        expr: 符号表达式

    Returns:
        展开后的表达式

    Examples:
        >>> x, y = symbols('x y')
        >>> expand((x + y)**2)
        x**2 + 2*x*y + y**2
    """
    return _expand_expr(expr)


def _expand_expr(expr: Expr) -> Expr:
    """递归展开表达式"""
    # 处理幂次展开
    if isinstance(expr, Pow):
        base = _expand_expr(expr.left)
        exp = expr.right

        # (a + b)^n 二项式展开
        if isinstance(exp, Integer) and exp.value > 0 and isinstance(base, Add):
            return _binomial_expand(base, exp.value)

        return Pow(base, exp)

    # 处理乘法分配律
    if isinstance(expr, Mul):
        left = _expand_expr(expr.left)
        right = _expand_expr(expr.right)

        # (a + b) * c = a*c + b*c
        if isinstance(left, Add):
            return Add(
                _expand_expr(Mul(left.left, right)),
                _expand_expr(Mul(left.right, right))
            )

        # a * (b + c) = a*b + a*c
        if isinstance(right, Add):
            return Add(
                _expand_expr(Mul(left, right.left)),
                _expand_expr(Mul(left, right.right))
            )

        # (a - b) * c = a*c - b*c
        if isinstance(left, Sub):
            return Sub(
                _expand_expr(Mul(left.left, right)),
                _expand_expr(Mul(left.right, right))
            )

        if isinstance(right, Sub):
            return Sub(
                _expand_expr(Mul(left, right.left)),
                _expand_expr(Mul(left, right.right))
            )

        return Mul(left, right)

    # 递归处理其他类型
    if isinstance(expr, Add):
        return Add(_expand_expr(expr.left), _expand_expr(expr.right))

    if isinstance(expr, Sub):
        return Sub(_expand_expr(expr.left), _expand_expr(expr.right))

    if isinstance(expr, Div):
        return Div(_expand_expr(expr.left), _expand_expr(expr.right))

    if isinstance(expr, Neg):
        return Neg(_expand_expr(expr.arg))

    return expr


def _binomial_expand(base: Add, n: int) -> Expr:
    """二项式展开 (a + b)^n"""
    a = base.left
    b = base.right

    result = Integer(0)

    for k in range(n + 1):
        coeff = _binomial_coeff(n, k)
        term = Mul(
            Integer(coeff),
            Mul(Pow(a, Integer(n - k)), Pow(b, Integer(k)))
        )
        result = Add(result, term)

    return result.simplify()


def _binomial_coeff(n: int, k: int) -> int:
    """计算二项式系数 C(n, k)"""
    if k > n - k:
        k = n - k
    result = 1
    for i in range(k):
        result = result * (n - i) // (i + 1)
    return result


# ==================== 因式分解 ====================

def factor(expr: Expr, **kwargs) -> Expr:
    """
    因式分解

    Args:
        expr: 多项式表达式

    Returns:
        因式分解后的表达式

    Examples:
        >>> x = Symbol('x')
        >>> factor(x**2 - 1)
        (x - 1)*(x + 1)
    """
    # 检测变量
    free_syms = expr.free_symbols
    if len(free_syms) != 1:
        return expr  # 暂不支持多变量

    var = list(free_syms)[0]

    # 尝试转换为多项式
    try:
        from hala.symbolic.solvers_pure import expr_to_polynomial, Polynomial
        poly = expr_to_polynomial(expr, var)
    except:
        return expr

    # 求根
    from hala.symbolic.solvers_pure import solve
    roots_list = solve(expr, var)

    if not roots_list:
        return expr

    # 构造因式形式
    result = Integer(1)
    leading_coeff = poly.coeffs[-1] if poly.coeffs else 1

    if abs(leading_coeff - 1) > 1e-10:
        result = Float(leading_coeff)

    for root in roots_list:
        if isinstance(root, Float):
            # 尝试识别整数根
            if abs(root.value - round(root.value)) < 1e-10:
                root = Integer(int(round(root.value)))

        factor_term = Sub(var, root)
        result = Mul(result, factor_term)

    return result


# ==================== 合并同类项 ====================

def collect(expr: Expr, var: Symbol) -> Expr:
    """
    按指定符号合并同类项

    Args:
        expr: 符号表达式
        var: 要合并的符号

    Returns:
        合并后的表达式
    """
    # 收集各次幂的系数
    coeffs = {}

    def _collect_terms(e: Expr, multiplier: Expr = Integer(1)):
        if var not in e.free_symbols:
            # 常数项
            coeffs[0] = Add(coeffs.get(0, Integer(0)), multiplier).simplify() \
                if 0 in coeffs else multiplier
        elif e == var:
            coeffs[1] = Add(coeffs.get(1, Integer(0)), multiplier).simplify() \
                if 1 in coeffs else multiplier
        elif isinstance(e, Pow) and e.left == var:
            if isinstance(e.right, Integer):
                n = e.right.value
                coeffs[n] = Add(coeffs.get(n, Integer(0)), multiplier).simplify() \
                    if n in coeffs else multiplier
        elif isinstance(e, Mul):
            # 分离系数和幂次
            coeff = Integer(1)
            power = 0
            rest = Integer(1)

            for factor in [e.left, e.right]:
                if var not in factor.free_symbols:
                    coeff = Mul(coeff, factor)
                elif factor == var:
                    power = 1
                elif isinstance(factor, Pow) and factor.left == var:
                    if isinstance(factor.right, Integer):
                        power = factor.right.value
                else:
                    rest = Mul(rest, factor)

            new_mult = Mul(multiplier, Mul(coeff, rest)).simplify()
            coeffs[power] = Add(coeffs.get(power, Integer(0)), new_mult).simplify() \
                if power in coeffs else new_mult
        elif isinstance(e, Add):
            _collect_terms(e.left, multiplier)
            _collect_terms(e.right, multiplier)
        elif isinstance(e, Sub):
            _collect_terms(e.left, multiplier)
            _collect_terms(e.right, Neg(multiplier).simplify())
        elif isinstance(e, Neg):
            _collect_terms(e.arg, Neg(multiplier).simplify())
        else:
            # 无法处理的项
            coeffs[0] = Add(coeffs.get(0, Integer(0)), Mul(multiplier, e)).simplify() \
                if 0 in coeffs else Mul(multiplier, e)

    _collect_terms(expr)

    # 重构表达式
    result = Integer(0)
    for power in sorted(coeffs.keys(), reverse=True):
        coeff = coeffs[power]
        if isinstance(coeff, (Integer, Float)) and coeff.is_zero:
            continue

        if power == 0:
            term = coeff
        elif power == 1:
            term = Mul(coeff, var)
        else:
            term = Mul(coeff, Pow(var, Integer(power)))

        result = Add(result, term)

    return result.simplify()


# ==================== 有理表达式操作 ====================

def cancel(expr: Expr) -> Expr:
    """
    约分有理表达式

    Args:
        expr: 有理表达式

    Returns:
        约分后的表达式
    """
    if isinstance(expr, Div):
        num = simplify(expr.left)
        den = simplify(expr.right)

        # 尝试找公因子
        # 简化实现：如果分子分母相同，返回1
        if _expr_equals(num, den):
            return Integer(1)

        return Div(num, den)

    return simplify(expr)


def apart(expr: Expr, var: Symbol) -> Expr:
    """
    部分分式分解

    Args:
        expr: 有理表达式
        var: 分解变量

    Returns:
        部分分式形式
    """
    # 简化实现：暂时返回原表达式
    # 完整实现需要多项式除法和根分解
    return simplify(expr)


def together(expr: Expr) -> Expr:
    """
    通分（合并为单一分式）

    Args:
        expr: 表达式

    Returns:
        通分后的表达式
    """
    return _together_expr(expr)


def _together_expr(expr: Expr) -> Expr:
    """递归通分"""
    if isinstance(expr, Add):
        left = _together_expr(expr.left)
        right = _together_expr(expr.right)

        # a/b + c/d = (a*d + b*c)/(b*d)
        if isinstance(left, Div) and isinstance(right, Div):
            new_num = Add(
                Mul(left.left, right.right),
                Mul(left.right, right.left)
            )
            new_den = Mul(left.right, right.right)
            return Div(new_num.simplify(), new_den.simplify())

        # a/b + c = (a + b*c)/b
        if isinstance(left, Div):
            new_num = Add(left.left, Mul(left.right, right))
            return Div(new_num.simplify(), left.right)

        if isinstance(right, Div):
            new_num = Add(Mul(left, right.right), right.left)
            return Div(new_num.simplify(), right.right)

        return Add(left, right)

    if isinstance(expr, Sub):
        left = _together_expr(expr.left)
        right = _together_expr(expr.right)

        if isinstance(left, Div) and isinstance(right, Div):
            new_num = Sub(
                Mul(left.left, right.right),
                Mul(left.right, right.left)
            )
            new_den = Mul(left.right, right.right)
            return Div(new_num.simplify(), new_den.simplify())

        return Sub(left, right)

    if isinstance(expr, Mul):
        return Mul(_together_expr(expr.left), _together_expr(expr.right))

    if isinstance(expr, Div):
        return Div(_together_expr(expr.left), _together_expr(expr.right))

    if isinstance(expr, Neg):
        return Neg(_together_expr(expr.arg))

    return expr


# ==================== 三角函数操作 ====================

def trigsimp(expr: Expr) -> Expr:
    """
    化简三角表达式

    Examples:
        >>> x = Symbol('x')
        >>> trigsimp(sin(x)**2 + cos(x)**2)
        1
    """
    return _simplify_trig(expr)


def expand_trig(expr: Expr) -> Expr:
    """
    展开三角函数

    Examples:
        >>> x, y = symbols('x y')
        >>> expand_trig(sin(x + y))
        sin(x)*cos(y) + sin(y)*cos(x)
    """
    if isinstance(expr, Sin):
        arg = expr.arg
        # sin(a + b) = sin(a)*cos(b) + cos(a)*sin(b)
        if isinstance(arg, Add):
            a, b = arg.left, arg.right
            return Add(
                Mul(Sin(a), Cos(b)),
                Mul(Cos(a), Sin(b))
            )
        # sin(a - b) = sin(a)*cos(b) - cos(a)*sin(b)
        if isinstance(arg, Sub):
            a, b = arg.left, arg.right
            return Sub(
                Mul(Sin(a), Cos(b)),
                Mul(Cos(a), Sin(b))
            )

    if isinstance(expr, Cos):
        arg = expr.arg
        # cos(a + b) = cos(a)*cos(b) - sin(a)*sin(b)
        if isinstance(arg, Add):
            a, b = arg.left, arg.right
            return Sub(
                Mul(Cos(a), Cos(b)),
                Mul(Sin(a), Sin(b))
            )
        # cos(a - b) = cos(a)*cos(b) + sin(a)*sin(b)
        if isinstance(arg, Sub):
            a, b = arg.left, arg.right
            return Add(
                Mul(Cos(a), Cos(b)),
                Mul(Sin(a), Sin(b))
            )

    # 递归处理
    if isinstance(expr, Add):
        return Add(expand_trig(expr.left), expand_trig(expr.right))

    if isinstance(expr, Sub):
        return Sub(expand_trig(expr.left), expand_trig(expr.right))

    if isinstance(expr, Mul):
        return Mul(expand_trig(expr.left), expand_trig(expr.right))

    if isinstance(expr, Div):
        return Div(expand_trig(expr.left), expand_trig(expr.right))

    if isinstance(expr, Pow):
        return Pow(expand_trig(expr.left), expand_trig(expr.right))

    if isinstance(expr, Neg):
        return Neg(expand_trig(expr.arg))

    return expr


# ==================== 幂和对数操作 ====================

def powsimp(expr: Expr) -> Expr:
    """
    化简幂表达式

    Examples:
        >>> x, a, b = symbols('x a b')
        >>> powsimp(x**a * x**b)
        x**(a + b)
    """
    return _simplify_powers(expr)


def expand_log(expr: Expr) -> Expr:
    """
    展开对数

    Examples:
        >>> x, y = symbols('x y')
        >>> expand_log(ln(x*y))
        ln(x) + ln(y)
    """
    if isinstance(expr, Ln):
        arg = expr.arg

        # ln(a * b) = ln(a) + ln(b)
        if isinstance(arg, Mul):
            return Add(Ln(arg.left), Ln(arg.right))

        # ln(a / b) = ln(a) - ln(b)
        if isinstance(arg, Div):
            return Sub(Ln(arg.left), Ln(arg.right))

        # ln(a^n) = n * ln(a)
        if isinstance(arg, Pow):
            return Mul(arg.right, Ln(arg.left))

    # 递归处理
    if isinstance(expr, Add):
        return Add(expand_log(expr.left), expand_log(expr.right))

    if isinstance(expr, Sub):
        return Sub(expand_log(expr.left), expand_log(expr.right))

    if isinstance(expr, Mul):
        return Mul(expand_log(expr.left), expand_log(expr.right))

    if isinstance(expr, Div):
        return Div(expand_log(expr.left), expand_log(expr.right))

    return expr


def logcombine(expr: Expr) -> Expr:
    """
    合并对数表达式

    Examples:
        >>> x, y = symbols('x y')
        >>> logcombine(ln(x) + ln(y))
        ln(x*y)
    """
    if isinstance(expr, Add):
        left = logcombine(expr.left)
        right = logcombine(expr.right)

        # ln(a) + ln(b) = ln(a*b)
        if isinstance(left, Ln) and isinstance(right, Ln):
            return Ln(Mul(left.arg, right.arg))

        return Add(left, right)

    if isinstance(expr, Sub):
        left = logcombine(expr.left)
        right = logcombine(expr.right)

        # ln(a) - ln(b) = ln(a/b)
        if isinstance(left, Ln) and isinstance(right, Ln):
            return Ln(Div(left.arg, right.arg))

        return Sub(left, right)

    if isinstance(expr, Mul):
        left = logcombine(expr.left)
        right = logcombine(expr.right)

        # n * ln(a) = ln(a^n)
        if isinstance(right, Ln) and isinstance(left, (Integer, Float)):
            return Ln(Pow(right.arg, left))

        if isinstance(left, Ln) and isinstance(right, (Integer, Float)):
            return Ln(Pow(left.arg, right))

        return Mul(left, right)

    return expr


# ==================== 导出 ====================

__all__ = [
    # 简化
    'simplify',

    # 展开
    'expand',

    # 因式分解
    'factor',

    # 合并
    'collect', 'cancel', 'apart', 'together',

    # 三角
    'trigsimp', 'expand_trig',

    # 幂和对数
    'powsimp', 'expand_log', 'logcombine',
]
