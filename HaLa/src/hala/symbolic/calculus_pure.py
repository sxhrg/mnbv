"""
HaLa 符号微积分模块（纯Python实现）

提供求导、积分、极限、级数等功能。

所有代码从底层实现，不依赖SymPy。
"""

from typing import Union, List, Optional, Dict, Tuple, Any
from hala.symbolic.expression import (
    Expr, Symbol, Integer, Rational, Float, NamedConstant,
    Add, Sub, Mul, Div, Pow, Neg,
    Sin, Cos, Tan, Exp, Ln, Log, Digamma, Derivative, Sqrt, Abs,
    Sinh, Cosh, Tanh, Asin, Acos, Atan,
    pi, e, oo, symbols, _to_expr
)
import math


def _bound_substitutions(var: Symbol, substitutions: Dict[Any, Any]) -> Dict[Any, Any]:
    return {
        key: value
        for key, value in substitutions.items()
        if key != var and key != getattr(var, "name", None)
    }


# ==================== 求导 ====================

def diff(expr: Expr, *args) -> Expr:
    """
    求导数

    Args:
        expr: 符号表达式
        *args: 求导变量和阶数
            - diff(f, x): 对 x 求一阶导
            - diff(f, x, 2): 对 x 求二阶导
            - diff(f, x, y): 对 x 和 y 各求一阶导

    Returns:
        导数表达式

    Examples:
        >>> x = Symbol('x')
        >>> diff(x**3, x)
        (3 * (x**2))
    """
    if len(args) == 0:
        raise ValueError("必须指定求导变量")

    result = expr
    i = 0
    while i < len(args):
        var = args[i]
        if not isinstance(var, Symbol):
            raise TypeError(f"求导变量必须是Symbol，得到 {type(var)}")

        # 检查下一个参数是否是阶数
        order = 1
        if i + 1 < len(args) and isinstance(args[i + 1], int):
            order = args[i + 1]
            i += 1

        # 执行求导
        for _ in range(order):
            result = result.diff(var)

        i += 1

    return result.simplify()


def gradient(expr: Expr, variables: List[Symbol]) -> List[Expr]:
    """
    计算梯度

    Args:
        expr: 标量函数
        variables: 变量列表

    Returns:
        梯度向量

    Examples:
        >>> x, y, z = symbols('x y z')
        >>> gradient(x**2 + y**2 + z**2, [x, y, z])
        [2*x, 2*y, 2*z]
    """
    return [diff(expr, var).simplify() for var in variables]


def jacobian(exprs: List[Expr], variables: List[Symbol]) -> List[List[Expr]]:
    """
    计算 Jacobian 矩阵

    Args:
        exprs: 函数列表
        variables: 变量列表

    Returns:
        Jacobian 矩阵（列表的列表）

    Examples:
        >>> x, y = symbols('x y')
        >>> jacobian([x**2*y, 5*x + sin(y)], [x, y])
    """
    return [[diff(f, var).simplify() for var in variables] for f in exprs]


def hessian(expr: Expr, variables: List[Symbol]) -> List[List[Expr]]:
    """
    计算 Hessian 矩阵

    Args:
        expr: 标量函数
        variables: 变量列表

    Returns:
        Hessian 矩阵
    """
    n = len(variables)
    result = [[None] * n for _ in range(n)]

    for i in range(n):
        for j in range(n):
            result[i][j] = diff(expr, variables[i], variables[j]).simplify()

    return result


def divergence(field: List[Expr], variables: List[Symbol]) -> Expr:
    """
    计算散度

    Args:
        field: 向量场
        variables: 变量列表

    Returns:
        散度

    Examples:
        >>> x, y, z = symbols('x y z')
        >>> divergence([x**2, y**2, z**2], [x, y, z])
        2*x + 2*y + 2*z
    """
    if len(field) != len(variables):
        raise ValueError("向量场和变量数必须相等")

    result = Integer(0)
    for f, var in zip(field, variables):
        result = Add(result, diff(f, var))

    return result.simplify()


def curl(field: List[Expr], variables: List[Symbol]) -> List[Expr]:
    """
    计算旋度（三维）

    Args:
        field: 三维向量场 [Fx, Fy, Fz]
        variables: 变量列表 [x, y, z]

    Returns:
        旋度向量
    """
    if len(field) != 3 or len(variables) != 3:
        raise ValueError("旋度仅适用于三维向量场")

    Fx, Fy, Fz = field
    x, y, z = variables

    return [
        Sub(diff(Fz, y), diff(Fy, z)).simplify(),
        Sub(diff(Fx, z), diff(Fz, x)).simplify(),
        Sub(diff(Fy, x), diff(Fx, y)).simplify()
    ]


def laplacian(expr: Expr, variables: List[Symbol]) -> Expr:
    """
    计算 Laplacian（标量场）

    Args:
        expr: 标量函数
        variables: 变量列表

    Returns:
        Laplacian
    """
    result = Integer(0)
    for var in variables:
        result = Add(result, diff(expr, var, 2))

    return result.simplify()


# ==================== 级数展开 ====================

def taylor(expr: Expr, var: Symbol, x0: Union[int, float, Expr] = 0,
           n: int = 6) -> Expr:
    """
    Taylor 级数展开

    Args:
        expr: 表达式
        var: 展开变量
        x0: 展开点
        n: 展开阶数

    Returns:
        Taylor 多项式

    Examples:
        >>> x = Symbol('x')
        >>> taylor(exp(x), x, 0, 5)
        1 + x + x**2/2 + x**3/6 + x**4/24
    """
    x0 = _to_expr(x0)
    result = Integer(0)
    factorial = 1

    for k in range(n):
        if k > 0:
            factorial *= k

        # 计算 k 阶导数在 x0 处的值
        if k == 0:
            deriv = expr
        else:
            deriv = expr
            for _ in range(k):
                deriv = deriv.diff(var)

        # 在 x0 处求值（如果x0是数值）
        if isinstance(x0, (Integer, Float)) and x0.is_zero:
            coeff = deriv.subs({var: Integer(0)})
        else:
            coeff = deriv.subs({var: x0})

        # 构造 (x - x0)^k / k! 项
        if isinstance(x0, (Integer, Float)) and x0.is_zero:
            term = Div(Mul(coeff, Pow(var, Integer(k))), Integer(factorial))
        else:
            term = Div(Mul(coeff, Pow(Sub(var, x0), Integer(k))), Integer(factorial))

        result = Add(result, term)

    return result.simplify()


def series(expr: Expr, var: Symbol, x0: Union[int, float, Expr] = 0,
           n: int = 6) -> Tuple[Expr, 'BigO']:
    """
    Taylor/Laurent 级数展开（带余项）

    Args:
        expr: 表达式
        var: 展开变量
        x0: 展开点
        n: 展开阶数

    Returns:
        (级数展开, O(x^n))
    """
    poly = taylor(expr, var, x0, n)
    remainder = BigO(var, n, x0)
    return poly, remainder


class BigO:
    """大O符号表示余项"""

    def __init__(self, var: Symbol, order: int, x0: Expr = None):
        self.var = var
        self.order = order
        self.x0 = x0 if x0 is not None else Integer(0)

    def __repr__(self) -> str:
        if isinstance(self.x0, Integer) and self.x0.is_zero:
            return f"O({self.var}**{self.order})"
        return f"O(({self.var} - {self.x0})**{self.order})"


# ==================== 极限 ====================

def limit(expr: Expr, var: Symbol, x0: Union[int, float, Expr],
          direction: str = '+') -> Expr:
    """
    求极限

    使用数值逼近和启发式规则求解。

    Args:
        expr: 表达式
        var: 变量
        x0: 趋近点
        direction: 方向，'+' 右极限，'-' 左极限

    Returns:
        极限值

    Examples:
        >>> x = Symbol('x')
        >>> limit(sin(x)/x, x, 0)
        1
    """
    x0 = _to_expr(x0)

    # 尝试直接代入
    try:
        result = expr.subs({var: x0})
        val = result.eval()
        if not (math.isnan(val) or math.isinf(val)):
            return result.simplify()
    except:
        pass

    # 使用洛必达法则处理 0/0 型
    if isinstance(expr, Div):
        try:
            num_val = expr.left.subs({var: x0}).eval()
            den_val = expr.right.subs({var: x0}).eval()

            if abs(num_val) < 1e-10 and abs(den_val) < 1e-10:
                # 0/0 型，使用洛必达法则
                new_expr = Div(expr.left.diff(var), expr.right.diff(var))
                return limit(new_expr, var, x0, direction)
        except:
            pass

    # 处理特殊情况：sin(x)/x -> 1
    if isinstance(expr, Div):
        if isinstance(expr.left, Sin) and expr.left.arg == var:
            if expr.right == var:
                if isinstance(x0, Integer) and x0.is_zero:
                    return Integer(1)

    # 处理 (1 + 1/x)^x -> e 类型
    if isinstance(expr, Pow):
        if isinstance(expr.left, Add):
            # 检查是否是 (1 + f(x))^g(x) 型，且 f(x) -> 0, g(x) -> inf
            pass

    # 数值逼近
    try:
        if direction == '+':
            h_values = [0.1, 0.01, 0.001, 0.0001, 0.00001]
        else:
            h_values = [-0.1, -0.01, -0.001, -0.0001, -0.00001]

        if isinstance(x0, NamedConstant) and x0.name == 'oo':
            # x -> +∞
            test_points = [100, 1000, 10000, 100000]
        elif isinstance(x0, Neg) and isinstance(x0.arg, NamedConstant) and x0.arg.name == 'oo':
            # x -> -∞
            test_points = [-100, -1000, -10000, -100000]
        else:
            x0_val = x0.eval() if hasattr(x0, 'eval') else float(x0)
            test_points = [x0_val + h for h in h_values]

        values = []
        for pt in test_points:
            try:
                val = expr.subs({var: Float(pt)}).eval()
                if not (math.isnan(val) or math.isinf(val)):
                    values.append(val)
            except:
                pass

        if values:
            # 检查收敛
            if len(values) >= 3:
                if all(abs(values[i] - values[i+1]) < abs(values[i-1] - values[i]) * 0.5
                       for i in range(1, len(values)-1)):
                    # 收敛
                    result = values[-1]
                    # 尝试识别特殊值
                    if abs(result - 1) < 1e-8:
                        return Integer(1)
                    if abs(result) < 1e-8:
                        return Integer(0)
                    if abs(result - math.pi) < 1e-6:
                        return pi
                    if abs(result - math.e) < 1e-6:
                        return e
                    return Float(result)

    except:
        pass

    # 无法求解，返回原表达式
    return Limit(expr, var, x0, direction)


class Limit(Expr):
    """极限表达式（未求值）"""

    def __init__(self, expr: Expr, var: Symbol, x0: Expr, direction: str = '+'):
        self.expr = _to_expr(expr)
        self.var = _to_expr(var)
        self.x0 = _to_expr(x0)
        self.direction = direction

    def __repr__(self) -> str:
        return f"lim({self.expr}, {self.var} -> {self.x0}{self.direction})"

    def __eq__(self, other) -> bool:
        if isinstance(other, Limit):
            return (self.expr == other.expr and self.var == other.var and
                    self.x0 == other.x0 and self.direction == other.direction)
        return False

    def eval(self, env: Dict = None) -> float:
        raise ValueError("无法数值求值未解析的极限")

    def diff(self, var: Symbol) -> Expr:
        raise NotImplementedError("极限的导数未实现")


# ==================== 求和与求积 ====================

def _limit_diff(self: Limit, var: Symbol) -> Expr:
    if var not in self.free_symbols:
        return Integer(0)

    if var == self.var and var not in self.x0.free_symbols:
        return Integer(0)

    if var not in self.x0.free_symbols:
        return limit(self.expr.diff(var), self.var, self.x0, self.direction).simplify()

    resolved = limit(self.expr, self.var, self.x0, self.direction)
    if not isinstance(resolved, Limit):
        return resolved.diff(var).simplify()
    return Derivative(self, var)


def _limit_subs(self: Limit, substitutions: Dict[Symbol, Expr]) -> Expr:
    filtered = _bound_substitutions(self.var, substitutions)
    return Limit(
        self.expr.subs(filtered),
        self.var,
        self.x0.subs(filtered),
        self.direction,
    )


def _limit_simplify(self: Limit) -> Expr:
    return limit(self.expr.simplify(), self.var, self.x0.simplify(), self.direction)


def _limit_free_symbols(self: Limit):
    return (self.expr.free_symbols - {self.var}) | self.x0.free_symbols


# Override the placeholder Limit methods with the working fallback implementation.
Limit.diff = _limit_diff
Limit.subs = _limit_subs
Limit.simplify = _limit_simplify
Limit.free_symbols = property(_limit_free_symbols)


def summation(expr: Expr, var: Symbol, a: Union[int, Expr],
              b: Union[int, Expr]) -> Expr:
    """
    求和

    Args:
        expr: 通项表达式
        var: 求和变量
        a: 下界
        b: 上界

    Returns:
        求和结果

    Examples:
        >>> i = Symbol('i')
        >>> summation(i, i, 1, 10)
        55
    """
    a = _to_expr(a)
    b = _to_expr(b)

    # 如果是具体数值范围，直接计算
    if isinstance(a, Integer) and isinstance(b, Integer):
        result = Integer(0)
        for k in range(a.value, b.value + 1):
            term = expr.subs({var: Integer(k)})
            result = Add(result, term)
        return result.simplify()

    # 识别常见求和公式
    # sum(i, i=1 to n) = n(n+1)/2
    count = Add(Sub(b, a), Integer(1)).simplify()

    if var not in expr.free_symbols:
        return Mul(expr, count).simplify()

    if expr == var:
        return Div(Mul(Add(a, b), count), Integer(2)).simplify()

    if isinstance(expr, Pow) and expr.left == var and expr.right == Integer(2):
        upper = Div(
            Mul(Mul(b, Add(b, Integer(1))), Add(Mul(Integer(2), b), Integer(1))),
            Integer(6),
        )
        lower_index = Sub(a, Integer(1)).simplify()
        lower = Div(
            Mul(
                Mul(lower_index, Add(lower_index, Integer(1))),
                Add(Mul(Integer(2), lower_index), Integer(1)),
            ),
            Integer(6),
        )
        return Sub(upper, lower).simplify()

    if isinstance(expr, Pow) and expr.left == var and expr.right == Integer(3):
        upper = Pow(Div(Mul(b, Add(b, Integer(1))), Integer(2)), Integer(2))
        lower_index = Sub(a, Integer(1)).simplify()
        lower = Pow(
            Div(Mul(lower_index, Add(lower_index, Integer(1))), Integer(2)),
            Integer(2),
        )
        return Sub(upper, lower).simplify()

    if expr == var:
        if isinstance(a, Integer) and a.value == 1:
            n = b
            return Div(Mul(n, Add(n, Integer(1))), Integer(2))

    # sum(i^2, i=1 to n) = n(n+1)(2n+1)/6
    if isinstance(expr, Pow) and expr.left == var and expr.right == Integer(2):
        if isinstance(a, Integer) and a.value == 1:
            n = b
            return Div(
                Mul(Mul(n, Add(n, Integer(1))), Add(Mul(Integer(2), n), Integer(1))),
                Integer(6)
            )

    # sum(i^3, i=1 to n) = [n(n+1)/2]^2
    if isinstance(expr, Pow) and expr.left == var and expr.right == Integer(3):
        if isinstance(a, Integer) and a.value == 1:
            n = b
            return Pow(Div(Mul(n, Add(n, Integer(1))), Integer(2)), Integer(2))

    # 无法化简，返回符号形式
    return Sum(expr, var, a, b)


class Sum(Expr):
    """求和表达式（未求值）"""

    def __init__(self, expr: Expr, var: Symbol, a: Expr, b: Expr):
        self.expr = _to_expr(expr)
        self.var = _to_expr(var)
        self.a = _to_expr(a)
        self.b = _to_expr(b)

    def __repr__(self) -> str:
        return f"Sum({self.expr}, {self.var}={self.a}..{self.b})"

    def __eq__(self, other) -> bool:
        if isinstance(other, Sum):
            return (self.expr == other.expr and self.var == other.var and
                    self.a == other.a and self.b == other.b)
        return False

    def eval(self, env: Dict = None) -> float:
        # 尝试数值求值
        if env is None:
            env = {}
        a_val = int(self.a.eval(env))
        b_val = int(self.b.eval(env))

        total = 0.0
        for k in range(a_val, b_val + 1):
            env_copy = env.copy()
            env_copy[self.var] = k
            total += self.expr.eval(env_copy)
        return total

    def diff(self, var: Symbol) -> Expr:
        # Leibniz 积分规则的离散版本
        return Sum(self.expr.diff(var), self.var, self.a, self.b)

    @property
    def free_symbols(self):
        syms = self.expr.free_symbols - {self.var}
        syms |= self.a.free_symbols | self.b.free_symbols
        return syms


    def subs(self, substitutions: Dict[Symbol, Expr]) -> Expr:
        filtered = _bound_substitutions(self.var, substitutions)
        return Sum(
            self.expr.subs(filtered),
            self.var,
            self.a.subs(filtered),
            self.b.subs(filtered),
        )

    def simplify(self) -> Expr:
        return summation(self.expr.simplify(), self.var, self.a.simplify(), self.b.simplify())


def product(expr: Expr, var: Symbol, a: Union[int, Expr],
            b: Union[int, Expr]) -> Expr:
    """
    求积

    Args:
        expr: 通项表达式
        var: 求积变量
        a: 下界
        b: 上界

    Returns:
        求积结果
    """
    a = _to_expr(a)
    b = _to_expr(b)

    # 如果是具体数值范围，直接计算
    if isinstance(a, Integer) and isinstance(b, Integer):
        result = Integer(1)
        for k in range(a.value, b.value + 1):
            term = expr.subs({var: Integer(k)})
            result = Mul(result, term)
        return result.simplify()

    # product(i, i=1 to n) = n!
    count = Add(Sub(b, a), Integer(1)).simplify()

    if var not in expr.free_symbols:
        return Pow(expr, count).simplify()

    if expr == var:
        if isinstance(a, Integer):
            if a.value == 1:
                return Factorial(b).simplify()
            if a.value > 1:
                return Div(Factorial(b), Factorial(Integer(a.value - 1))).simplify()
        if var not in a.free_symbols:
            return Div(Factorial(b), Factorial(Sub(a, Integer(1)))).simplify()

    if expr == var:
        if isinstance(a, Integer) and a.value == 1:
            return Factorial(b)

    return Product(expr, var, a, b)


class Product(Expr):
    """求积表达式（未求值）"""

    def __init__(self, expr: Expr, var: Symbol, a: Expr, b: Expr):
        self.expr = _to_expr(expr)
        self.var = _to_expr(var)
        self.a = _to_expr(a)
        self.b = _to_expr(b)

    def __repr__(self) -> str:
        return f"Product({self.expr}, {self.var}={self.a}..{self.b})"

    def __eq__(self, other) -> bool:
        if isinstance(other, Product):
            return (self.expr == other.expr and self.var == other.var and
                    self.a == other.a and self.b == other.b)
        return False

    def eval(self, env: Dict = None) -> float:
        if env is None:
            env = {}
        a_val = int(self.a.eval(env))
        b_val = int(self.b.eval(env))

        total = 1.0
        for k in range(a_val, b_val + 1):
            env_copy = env.copy()
            env_copy[self.var] = k
            total *= self.expr.eval(env_copy)
        return total

    def diff(self, var: Symbol) -> Expr:
        raise NotImplementedError("求积的导数未实现")

    @property
    def free_symbols(self):
        syms = self.expr.free_symbols - {self.var}
        syms |= self.a.free_symbols | self.b.free_symbols
        return syms


    def diff(self, var: Symbol) -> Expr:
        resolved = product(self.expr, self.var, self.a, self.b)
        if not isinstance(resolved, Product):
            return resolved.diff(var).simplify()

        if var not in self.free_symbols:
            return Integer(0)

        if var in self.a.free_symbols or var in self.b.free_symbols:
            return Derivative(self, var)

        term_diff = self.expr.diff(var).simplify()
        if term_diff.is_zero:
            return Integer(0)

        return Mul(
            resolved,
            summation(Div(term_diff, self.expr), self.var, self.a, self.b),
        ).simplify()

    def subs(self, substitutions: Dict[Symbol, Expr]) -> Expr:
        filtered = _bound_substitutions(self.var, substitutions)
        return Product(
            self.expr.subs(filtered),
            self.var,
            self.a.subs(filtered),
            self.b.subs(filtered),
        )

    def simplify(self) -> Expr:
        return product(self.expr.simplify(), self.var, self.a.simplify(), self.b.simplify())


class Factorial(Expr):
    """阶乘"""

    def __init__(self, n: Expr):
        self.n = _to_expr(n)

    def __repr__(self) -> str:
        return f"{self.n}!"

    def __eq__(self, other) -> bool:
        if isinstance(other, Factorial):
            return self.n == other.n
        return False

    def eval(self, env: Dict = None) -> float:
        n_val = int(self.n.eval(env))
        result = 1
        for i in range(2, n_val + 1):
            result *= i
        return float(result)

    def diff(self, var: Symbol) -> Expr:
        # n! 的导数涉及 digamma 函数
        raise NotImplementedError("阶乘的导数未实现")

    @property
    def free_symbols(self):
        return self.n.free_symbols


# ==================== 积分 ====================

def _factorial_eval(self: Factorial, env: Dict = None) -> float:
    value = self.n.eval(env)
    nearest = round(value)
    if abs(value - nearest) < 1e-12:
        n_int = int(nearest)
        if n_int < 0:
            raise ValueError("factorial is undefined for negative integers")
        if n_int <= 170:
            return float(math.factorial(n_int))
    return float(math.gamma(value + 1.0))


def _factorial_diff(self: Factorial, var: Symbol) -> Expr:
    if var not in self.free_symbols:
        return Integer(0)
    inner = self.n.diff(var).simplify()
    if inner.is_zero:
        return Integer(0)
    return Mul(Mul(self, Digamma(Add(self.n, Integer(1)))), inner).simplify()


def _factorial_subs(self: Factorial, substitutions: Dict[Symbol, Expr]) -> Expr:
    return Factorial(self.n.subs(substitutions))


def _factorial_simplify(self: Factorial) -> Expr:
    n = self.n.simplify()
    if isinstance(n, Integer):
        if n.value < 0:
            return Factorial(n)
        return Integer(math.factorial(n.value))
    if len(n.free_symbols) == 0:
        try:
            return Float(Factorial(n).eval())
        except (ValueError, OverflowError):
            return Factorial(n)
    return Factorial(n)


# Override the placeholder Factorial methods with the analytic continuation path.
Factorial.eval = _factorial_eval
Factorial.diff = _factorial_diff
Factorial.subs = _factorial_subs
Factorial.simplify = _factorial_simplify


def integrate(expr: Expr, var: Symbol,
              a: Union[int, float, Expr] = None,
              b: Union[int, float, Expr] = None) -> Expr:
    """
    求积分

    Args:
        expr: 被积表达式
        var: 积分变量
        a: 定积分下限（可选）
        b: 定积分上限（可选）

    Returns:
        积分结果

    Examples:
        >>> x = Symbol('x')
        >>> integrate(x**2, x)
        x**3/3
        >>> integrate(x**2, x, 0, 1)
        1/3
    """
    # 求不定积分
    antideriv = _find_antiderivative(expr, var)

    if a is None and b is None:
        # 不定积分
        return antideriv

    # 定积分
    a = _to_expr(a)
    b = _to_expr(b)

    upper = antideriv.subs({var: b})
    lower = antideriv.subs({var: a})

    return Sub(upper, lower).simplify()


def _find_antiderivative(expr: Expr, var: Symbol) -> Expr:
    """
    寻找原函数

    使用规则匹配和启发式方法。
    """
    # 常数
    if var not in expr.free_symbols:
        return Mul(expr, var)

    # x^n -> x^(n+1)/(n+1)
    if expr == var:
        return Div(Pow(var, Integer(2)), Integer(2))

    if isinstance(expr, Pow):
        if expr.left == var and var not in expr.right.free_symbols:
            n = expr.right
            if isinstance(n, Integer) and n.value == -1:
                # 1/x -> ln|x|
                return Ln(Abs(var))
            # x^n -> x^(n+1)/(n+1)
            new_exp = Add(n, Integer(1))
            return Div(Pow(var, new_exp), new_exp)

    # e^x -> e^x
    if isinstance(expr, Exp):
        if expr.arg == var:
            return Exp(var)
        # e^(ax) -> e^(ax)/a
        if isinstance(expr.arg, Mul):
            if var in expr.arg.free_symbols:
                # 简单情况：a*x
                if expr.arg.left == var and var not in expr.arg.right.free_symbols:
                    return Div(expr, expr.arg.right)
                if expr.arg.right == var and var not in expr.arg.left.free_symbols:
                    return Div(expr, expr.arg.left)

    # sin(x) -> -cos(x)
    if isinstance(expr, Sin):
        if expr.arg == var:
            return Neg(Cos(var))
        # sin(ax) -> -cos(ax)/a
        if isinstance(expr.arg, Mul):
            if expr.arg.left == var and var not in expr.arg.right.free_symbols:
                return Div(Neg(Cos(expr.arg)), expr.arg.right)
            if expr.arg.right == var and var not in expr.arg.left.free_symbols:
                return Div(Neg(Cos(expr.arg)), expr.arg.left)

    # cos(x) -> sin(x)
    if isinstance(expr, Cos):
        if expr.arg == var:
            return Sin(var)
        if isinstance(expr.arg, Mul):
            if expr.arg.left == var and var not in expr.arg.right.free_symbols:
                return Div(Sin(expr.arg), expr.arg.right)
            if expr.arg.right == var and var not in expr.arg.left.free_symbols:
                return Div(Sin(expr.arg), expr.arg.left)

    # 1/x -> ln|x|
    if isinstance(expr, Div):
        if isinstance(expr.left, Integer) and expr.left.value == 1:
            if expr.right == var:
                return Ln(Abs(var))

    # 线性性：积分(a+b) = 积分(a) + 积分(b)
    if isinstance(expr, Add):
        return Add(
            _find_antiderivative(expr.left, var),
            _find_antiderivative(expr.right, var)
        )

    if isinstance(expr, Sub):
        return Sub(
            _find_antiderivative(expr.left, var),
            _find_antiderivative(expr.right, var)
        )

    # 常数因子：积分(c*f) = c*积分(f)
    if isinstance(expr, Mul):
        if var not in expr.left.free_symbols:
            return Mul(expr.left, _find_antiderivative(expr.right, var))
        if var not in expr.right.free_symbols:
            return Mul(expr.right, _find_antiderivative(expr.left, var))

    # 无法求解，返回积分符号
    return Integral(expr, var)


class Integral(Expr):
    """积分表达式（未求值）"""

    def __init__(self, expr: Expr, var: Symbol, a: Expr = None, b: Expr = None):
        self.expr = _to_expr(expr)
        self.var = _to_expr(var)
        self.a = _to_expr(a) if a is not None else None
        self.b = _to_expr(b) if b is not None else None

    def __repr__(self) -> str:
        if self.a is not None and self.b is not None:
            return f"Integral({self.expr}, {self.var}={self.a}..{self.b})"
        return f"Integral({self.expr}, {self.var})"

    def __eq__(self, other) -> bool:
        if isinstance(other, Integral):
            return (self.expr == other.expr and self.var == other.var and
                    self.a == other.a and self.b == other.b)
        return False

    def eval(self, env: Dict = None) -> float:
        # 数值积分
        if self.a is not None and self.b is not None:
            return _numerical_integrate(self.expr, self.var, self.a, self.b, env)
        raise ValueError("不定积分无法数值求值")

    def diff(self, var: Symbol) -> Expr:
        if var == self.var:
            return self.expr
        return Integral(self.expr.diff(var), self.var, self.a, self.b)

    @property
    def free_symbols(self):
        syms = self.expr.free_symbols - {self.var}
        if self.a is not None:
            syms |= self.a.free_symbols
        if self.b is not None:
            syms |= self.b.free_symbols
        return syms


    def subs(self, substitutions: Dict[Symbol, Expr]) -> Expr:
        filtered = _bound_substitutions(self.var, substitutions)
        a = self.a.subs(filtered) if self.a is not None else None
        b = self.b.subs(filtered) if self.b is not None else None
        return Integral(self.expr.subs(filtered), self.var, a, b)

    def simplify(self) -> Expr:
        expr = self.expr.simplify()
        a = self.a.simplify() if self.a is not None else None
        b = self.b.simplify() if self.b is not None else None
        return integrate(expr, self.var, a, b)


def _numerical_integrate(expr: Expr, var: Symbol, a: Expr, b: Expr,
                         env: Dict = None, n: int = 1000) -> float:
    """
    数值积分（Simpson法则）
    """
    if env is None:
        env = {}

    a_val = a.eval(env) if hasattr(a, 'eval') else float(a)
    b_val = b.eval(env) if hasattr(b, 'eval') else float(b)

    h = (b_val - a_val) / n
    total = 0.0

    for i in range(n + 1):
        x = a_val + i * h
        env_copy = env.copy()
        env_copy[var] = x

        fx = expr.eval(env_copy)

        if i == 0 or i == n:
            total += fx
        elif i % 2 == 1:
            total += 4 * fx
        else:
            total += 2 * fx

    return total * h / 3


# ==================== 导出 ====================

__all__ = [
    # 求导
    'diff', 'gradient', 'jacobian', 'hessian',
    'divergence', 'curl', 'laplacian',

    # 级数
    'taylor', 'series', 'BigO', 'Derivative',

    # 极限
    'limit', 'Limit',

    # 求和求积
    'summation', 'product', 'Sum', 'Product', 'Factorial',

    # 积分
    'integrate', 'Integral',
]
