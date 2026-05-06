"""
HaLa 符号表达式核心

纯Python实现的符号表达式树。

表达式类型：
- Symbol: 符号变量
- Constant: 常量（数值、π、e等）
- BinaryOp: 二元运算
- UnaryOp: 一元运算
- Function: 函数调用

所有代码从底层实现。
"""

import math
from typing import Union, Tuple, List, Dict, Set, Optional, Callable, Any
from abc import ABC, abstractmethod
from functools import reduce
import operator


# ==================== 基类 ====================

class Expr(ABC):
    """
    符号表达式基类

    所有符号表达式的抽象基类。
    """

    _hash_cache = None

    @abstractmethod
    def __repr__(self) -> str:
        pass

    @abstractmethod
    def __eq__(self, other) -> bool:
        pass

    def __hash__(self) -> int:
        if self._hash_cache is None:
            self._hash_cache = hash(repr(self))
        return self._hash_cache

    # 算术运算
    def __add__(self, other: 'Expr') -> 'Expr':
        other = _to_expr(other)
        return Add(self, other)

    def __radd__(self, other) -> 'Expr':
        return _to_expr(other).__add__(self)

    def __sub__(self, other: 'Expr') -> 'Expr':
        other = _to_expr(other)
        return Sub(self, other)

    def __rsub__(self, other) -> 'Expr':
        return _to_expr(other).__sub__(self)

    def __mul__(self, other: 'Expr') -> 'Expr':
        other = _to_expr(other)
        return Mul(self, other)

    def __rmul__(self, other) -> 'Expr':
        return _to_expr(other).__mul__(self)

    def __truediv__(self, other: 'Expr') -> 'Expr':
        other = _to_expr(other)
        return Div(self, other)

    def __rtruediv__(self, other) -> 'Expr':
        return _to_expr(other).__truediv__(self)

    def __pow__(self, other: 'Expr') -> 'Expr':
        other = _to_expr(other)
        return Pow(self, other)

    def __rpow__(self, other) -> 'Expr':
        return _to_expr(other).__pow__(self)

    def __neg__(self) -> 'Expr':
        return Neg(self)

    def __pos__(self) -> 'Expr':
        return self

    # 符号属性
    @property
    def free_symbols(self) -> Set['Symbol']:
        """返回表达式中的自由符号"""
        return set()

    @property
    def is_constant(self) -> bool:
        """是否为常量"""
        return len(self.free_symbols) == 0

    @property
    def is_zero(self) -> bool:
        """是否为零"""
        return False

    @property
    def is_one(self) -> bool:
        """是否为一"""
        return False

    # 核心操作
    @abstractmethod
    def eval(self, env: Dict['Symbol', float] = None) -> float:
        """数值求值"""
        pass

    @abstractmethod
    def diff(self, var: 'Symbol') -> 'Expr':
        """对变量求导"""
        pass

    def subs(self, substitutions: Dict['Symbol', 'Expr']) -> 'Expr':
        """代入替换"""
        return self

    def simplify(self) -> 'Expr':
        """简化表达式"""
        return self

    def expand(self) -> 'Expr':
        """展开表达式"""
        return self

    def collect(self, var: 'Symbol') -> 'Expr':
        """按变量合并同类项"""
        return self


# ==================== 基本类型 ====================

class Symbol(Expr):
    """
    符号变量

    Args:
        name: 变量名
        assumptions: 假设（real, positive, integer等）

    Examples:
        >>> x = Symbol('x')
        >>> y = Symbol('y', positive=True)
    """

    def __init__(self, name: str, **assumptions):
        self.name = name
        self.assumptions = assumptions

    def __repr__(self) -> str:
        return self.name

    def __eq__(self, other) -> bool:
        if isinstance(other, Symbol):
            return self.name == other.name
        return False

    def __hash__(self) -> int:
        return hash(('Symbol', self.name))

    @property
    def free_symbols(self) -> Set['Symbol']:
        return {self}

    def eval(self, env: Dict['Symbol', float] = None) -> float:
        if env is None:
            raise ValueError(f"未提供变量 {self.name} 的值")
        if self not in env and self.name not in env:
            raise ValueError(f"未提供变量 {self.name} 的值")
        return env.get(self, env.get(self.name))

    def diff(self, var: 'Symbol') -> 'Expr':
        if self == var:
            return Integer(1)
        return Integer(0)

    def subs(self, substitutions: Dict['Symbol', 'Expr']) -> 'Expr':
        if self in substitutions:
            return _to_expr(substitutions[self])
        if self.name in substitutions:
            return _to_expr(substitutions[self.name])
        return self


class Constant(Expr):
    """
    常量基类
    """
    pass


class Integer(Constant):
    """整数常量"""

    def __init__(self, value: int):
        self.value = int(value)

    def __repr__(self) -> str:
        return str(self.value)

    def __eq__(self, other) -> bool:
        if isinstance(other, Integer):
            return self.value == other.value
        if isinstance(other, (int, float)):
            return self.value == other
        return False

    def __hash__(self) -> int:
        return hash(('Integer', self.value))

    @property
    def is_zero(self) -> bool:
        return self.value == 0

    @property
    def is_one(self) -> bool:
        return self.value == 1

    def eval(self, env: Dict = None) -> float:
        return float(self.value)

    def diff(self, var: 'Symbol') -> 'Expr':
        return Integer(0)


class Rational(Constant):
    """有理数常量"""

    def __init__(self, numerator: int, denominator: int):
        g = math.gcd(numerator, denominator)
        self.numerator = numerator // g
        self.denominator = denominator // g
        if self.denominator < 0:
            self.numerator = -self.numerator
            self.denominator = -self.denominator

    def __repr__(self) -> str:
        if self.denominator == 1:
            return str(self.numerator)
        return f"{self.numerator}/{self.denominator}"

    def __eq__(self, other) -> bool:
        if isinstance(other, Rational):
            return self.numerator == other.numerator and self.denominator == other.denominator
        if isinstance(other, Integer):
            return self.denominator == 1 and self.numerator == other.value
        return False

    def __hash__(self) -> int:
        return hash(('Rational', self.numerator, self.denominator))

    @property
    def is_zero(self) -> bool:
        return self.numerator == 0

    @property
    def is_one(self) -> bool:
        return self.numerator == 1 and self.denominator == 1

    def eval(self, env: Dict = None) -> float:
        return self.numerator / self.denominator

    def diff(self, var: 'Symbol') -> 'Expr':
        return Integer(0)


class Float(Constant):
    """浮点数常量"""

    def __init__(self, value: float):
        self.value = float(value)

    def __repr__(self) -> str:
        return str(self.value)

    def __eq__(self, other) -> bool:
        if isinstance(other, Float):
            return abs(self.value - other.value) < 1e-15
        if isinstance(other, (int, float)):
            return abs(self.value - other) < 1e-15
        return False

    def __hash__(self) -> int:
        return hash(('Float', self.value))

    @property
    def is_zero(self) -> bool:
        return abs(self.value) < 1e-15

    @property
    def is_one(self) -> bool:
        return abs(self.value - 1.0) < 1e-15

    def eval(self, env: Dict = None) -> float:
        return self.value

    def diff(self, var: 'Symbol') -> 'Expr':
        return Integer(0)


class NamedConstant(Constant):
    """命名常量（π, e等）"""

    _constants = {
        'pi': math.pi,
        'e': math.e,
        'E': math.e,
        'inf': float('inf'),
        'oo': float('inf'),
    }

    def __init__(self, name: str):
        self.name = name
        if name not in self._constants:
            raise ValueError(f"未知常量: {name}")

    def __repr__(self) -> str:
        return self.name

    def __eq__(self, other) -> bool:
        if isinstance(other, NamedConstant):
            return self.name == other.name
        return False

    def __hash__(self) -> int:
        return hash(('NamedConstant', self.name))

    def eval(self, env: Dict = None) -> float:
        return self._constants[self.name]

    def diff(self, var: 'Symbol') -> 'Expr':
        return Integer(0)


# 预定义常量
pi = NamedConstant('pi')
e = NamedConstant('e')
E = NamedConstant('E')
oo = NamedConstant('oo')
I = Symbol('I')  # 虚数单位


# ==================== 二元运算 ====================

class BinaryOp(Expr):
    """二元运算基类"""

    op_symbol = '?'
    op_name = 'binary'

    def __init__(self, left: Expr, right: Expr):
        self.left = _to_expr(left)
        self.right = _to_expr(right)

    def __repr__(self) -> str:
        return f"({self.left} {self.op_symbol} {self.right})"

    def __eq__(self, other) -> bool:
        if type(self) == type(other):
            return self.left == other.left and self.right == other.right
        return False

    def __hash__(self) -> int:
        return hash((self.op_name, hash(self.left), hash(self.right)))

    @property
    def free_symbols(self) -> Set[Symbol]:
        return self.left.free_symbols | self.right.free_symbols

    def subs(self, substitutions: Dict[Symbol, Expr]) -> Expr:
        new_left = self.left.subs(substitutions)
        new_right = self.right.subs(substitutions)
        return type(self)(new_left, new_right)


class Add(BinaryOp):
    """加法"""

    op_symbol = '+'
    op_name = 'add'

    def eval(self, env: Dict = None) -> float:
        return self.left.eval(env) + self.right.eval(env)

    def diff(self, var: Symbol) -> Expr:
        return Add(self.left.diff(var), self.right.diff(var))

    def simplify(self) -> Expr:
        left = self.left.simplify()
        right = self.right.simplify()

        # 0 + x = x
        if left.is_zero:
            return right
        if right.is_zero:
            return left

        # 常量合并
        if isinstance(left, (Integer, Float)) and isinstance(right, (Integer, Float)):
            return Float(left.eval() + right.eval())

        # x + x = 2x
        if left == right:
            return Mul(Integer(2), left)

        return Add(left, right)


class Sub(BinaryOp):
    """减法"""

    op_symbol = '-'
    op_name = 'sub'

    def eval(self, env: Dict = None) -> float:
        return self.left.eval(env) - self.right.eval(env)

    def diff(self, var: Symbol) -> Expr:
        return Sub(self.left.diff(var), self.right.diff(var))

    def simplify(self) -> Expr:
        left = self.left.simplify()
        right = self.right.simplify()

        # x - 0 = x
        if right.is_zero:
            return left

        # 0 - x = -x
        if left.is_zero:
            return Neg(right)

        # x - x = 0
        if left == right:
            return Integer(0)

        # 常量合并
        if isinstance(left, (Integer, Float)) and isinstance(right, (Integer, Float)):
            return Float(left.eval() - right.eval())

        return Sub(left, right)


class Mul(BinaryOp):
    """乘法"""

    op_symbol = '*'
    op_name = 'mul'

    def __repr__(self) -> str:
        # 特殊处理系数乘法
        if isinstance(self.left, (Integer, Float)):
            if isinstance(self.right, Symbol):
                if self.left.is_one:
                    return repr(self.right)
                return f"{self.left}*{self.right}"
        return f"({self.left} * {self.right})"

    def eval(self, env: Dict = None) -> float:
        return self.left.eval(env) * self.right.eval(env)

    def diff(self, var: Symbol) -> Expr:
        # 乘法法则: (fg)' = f'g + fg'
        return Add(
            Mul(self.left.diff(var), self.right),
            Mul(self.left, self.right.diff(var))
        )

    def simplify(self) -> Expr:
        left = self.left.simplify()
        right = self.right.simplify()

        # 0 * x = 0
        if left.is_zero or right.is_zero:
            return Integer(0)

        # 1 * x = x
        if left.is_one:
            return right
        if right.is_one:
            return left

        # 常量合并
        if isinstance(left, (Integer, Float)) and isinstance(right, (Integer, Float)):
            return Float(left.eval() * right.eval())

        # x * x = x^2
        if left == right:
            return Pow(left, Integer(2))

        return Mul(left, right)


class Div(BinaryOp):
    """除法"""

    op_symbol = '/'
    op_name = 'div'

    def eval(self, env: Dict = None) -> float:
        return self.left.eval(env) / self.right.eval(env)

    def diff(self, var: Symbol) -> Expr:
        # 除法法则: (f/g)' = (f'g - fg') / g^2
        return Div(
            Sub(
                Mul(self.left.diff(var), self.right),
                Mul(self.left, self.right.diff(var))
            ),
            Pow(self.right, Integer(2))
        )

    def simplify(self) -> Expr:
        left = self.left.simplify()
        right = self.right.simplify()

        # 0 / x = 0
        if left.is_zero:
            return Integer(0)

        # x / 1 = x
        if right.is_one:
            return left

        # x / x = 1
        if left == right:
            return Integer(1)

        # 常量合并
        if isinstance(left, (Integer, Float)) and isinstance(right, (Integer, Float)):
            if right.eval() != 0:
                return Float(left.eval() / right.eval())

        return Div(left, right)


class Pow(BinaryOp):
    """幂运算"""

    op_symbol = '**'
    op_name = 'pow'

    def __repr__(self) -> str:
        return f"({self.left}**{self.right})"

    def eval(self, env: Dict = None) -> float:
        base = self.left.eval(env)
        exp = self.right.eval(env)
        return base ** exp

    def diff(self, var: Symbol) -> Expr:
        # 通用幂法则: (f^g)' = f^g * (g' * ln(f) + g * f'/f)
        f, g = self.left, self.right

        if g.is_constant:
            # 简单情况: f^n -> n * f^(n-1) * f'
            return Mul(
                Mul(g, Pow(f, Sub(g, Integer(1)))),
                f.diff(var)
            )
        elif f.is_constant:
            # a^g -> a^g * ln(a) * g'
            return Mul(
                Mul(self, Ln(f)),
                g.diff(var)
            )
        else:
            # 一般情况
            return Mul(
                self,
                Add(
                    Mul(g.diff(var), Ln(f)),
                    Mul(g, Div(f.diff(var), f))
                )
            )

    def simplify(self) -> Expr:
        base = self.left.simplify()
        exp = self.right.simplify()

        # x^0 = 1
        if exp.is_zero:
            return Integer(1)

        # x^1 = x
        if exp.is_one:
            return base

        # 0^x = 0 (x > 0)
        if base.is_zero:
            return Integer(0)

        # 1^x = 1
        if base.is_one:
            return Integer(1)

        # 常量计算
        if isinstance(base, (Integer, Float)) and isinstance(exp, (Integer, Float)):
            return Float(base.eval() ** exp.eval())

        # (x^a)^b = x^(a*b)
        if isinstance(base, Pow):
            return Pow(base.left, Mul(base.right, exp)).simplify()

        return Pow(base, exp)


# ==================== 一元运算 ====================

class UnaryOp(Expr):
    """一元运算基类"""

    op_name = 'unary'

    def __init__(self, arg: Expr):
        self.arg = _to_expr(arg)

    def __eq__(self, other) -> bool:
        if type(self) == type(other):
            return self.arg == other.arg
        return False

    def __hash__(self) -> int:
        return hash((self.op_name, hash(self.arg)))

    @property
    def free_symbols(self) -> Set[Symbol]:
        return self.arg.free_symbols

    def subs(self, substitutions: Dict[Symbol, Expr]) -> Expr:
        return type(self)(self.arg.subs(substitutions))


class Neg(UnaryOp):
    """取负"""

    op_name = 'neg'

    def __repr__(self) -> str:
        return f"(-{self.arg})"

    def eval(self, env: Dict = None) -> float:
        return -self.arg.eval(env)

    def diff(self, var: Symbol) -> Expr:
        return Neg(self.arg.diff(var))

    def simplify(self) -> Expr:
        arg = self.arg.simplify()

        # --x = x
        if isinstance(arg, Neg):
            return arg.arg

        # -0 = 0
        if arg.is_zero:
            return Integer(0)

        # 常量
        if isinstance(arg, (Integer, Float)):
            return Float(-arg.eval())

        return Neg(arg)


# ==================== 数学函数 ====================

class Function(UnaryOp):
    """数学函数基类"""

    func_name = 'func'

    def __repr__(self) -> str:
        return f"{self.func_name}({self.arg})"

    def __hash__(self) -> int:
        return hash((self.func_name, hash(self.arg)))


class Sin(Function):
    """正弦函数"""

    func_name = 'sin'

    def eval(self, env: Dict = None) -> float:
        return math.sin(self.arg.eval(env))

    def diff(self, var: Symbol) -> Expr:
        return Mul(Cos(self.arg), self.arg.diff(var))

    def simplify(self) -> Expr:
        arg = self.arg.simplify()

        # sin(0) = 0
        if arg.is_zero:
            return Integer(0)

        # sin(π) = 0
        if arg == pi:
            return Integer(0)

        return Sin(arg)


class Cos(Function):
    """余弦函数"""

    func_name = 'cos'

    def eval(self, env: Dict = None) -> float:
        return math.cos(self.arg.eval(env))

    def diff(self, var: Symbol) -> Expr:
        return Mul(Neg(Sin(self.arg)), self.arg.diff(var))

    def simplify(self) -> Expr:
        arg = self.arg.simplify()

        # cos(0) = 1
        if arg.is_zero:
            return Integer(1)

        return Cos(arg)


class Tan(Function):
    """正切函数"""

    func_name = 'tan'

    def eval(self, env: Dict = None) -> float:
        return math.tan(self.arg.eval(env))

    def diff(self, var: Symbol) -> Expr:
        # tan'(x) = sec^2(x) = 1/cos^2(x)
        return Mul(
            Div(Integer(1), Pow(Cos(self.arg), Integer(2))),
            self.arg.diff(var)
        )


class Exp(Function):
    """指数函数 e^x"""

    func_name = 'exp'

    def eval(self, env: Dict = None) -> float:
        return math.exp(self.arg.eval(env))

    def diff(self, var: Symbol) -> Expr:
        return Mul(Exp(self.arg), self.arg.diff(var))

    def simplify(self) -> Expr:
        arg = self.arg.simplify()

        # exp(0) = 1
        if arg.is_zero:
            return Integer(1)

        # exp(ln(x)) = x
        if isinstance(arg, Ln):
            return arg.arg

        return Exp(arg)


class Ln(Function):
    """自然对数"""

    func_name = 'ln'

    def eval(self, env: Dict = None) -> float:
        return math.log(self.arg.eval(env))

    def diff(self, var: Symbol) -> Expr:
        return Mul(Div(Integer(1), self.arg), self.arg.diff(var))

    def simplify(self) -> Expr:
        arg = self.arg.simplify()

        # ln(1) = 0
        if arg.is_one:
            return Integer(0)

        # ln(e) = 1
        if arg == e or arg == E:
            return Integer(1)

        # ln(exp(x)) = x
        if isinstance(arg, Exp):
            return arg.arg

        return Ln(arg)


class Log(Expr):
    """对数函数 log_base(x)"""

    def __init__(self, arg: Expr, base: Expr = None):
        self.arg = _to_expr(arg)
        self.base = _to_expr(base) if base is not None else e

    def __repr__(self) -> str:
        if self.base == e or self.base == E:
            return f"ln({self.arg})"
        return f"log({self.arg}, {self.base})"

    def __eq__(self, other) -> bool:
        if isinstance(other, Log):
            return self.arg == other.arg and self.base == other.base
        return False

    def __hash__(self) -> int:
        return hash(('log', hash(self.arg), hash(self.base)))

    @property
    def free_symbols(self) -> Set[Symbol]:
        return self.arg.free_symbols | self.base.free_symbols

    def eval(self, env: Dict = None) -> float:
        return math.log(self.arg.eval(env), self.base.eval(env))

    def diff(self, var: Symbol) -> Expr:
        # d/dx log_b(f) = f'/(f * ln(b))
        return Div(
            self.arg.diff(var),
            Mul(self.arg, Ln(self.base))
        )

    def subs(self, substitutions: Dict[Symbol, Expr]) -> Expr:
        return Log(self.arg.subs(substitutions), self.base.subs(substitutions))


class Derivative(Expr):
    """Unevaluated symbolic derivative for fallback paths."""

    def __init__(self, expr: Expr, var: Symbol):
        self.expr = _to_expr(expr)
        self.var = _to_expr(var)
        if not isinstance(self.var, Symbol):
            raise TypeError("derivative variable must be a Symbol")

    def __repr__(self) -> str:
        return f"Derivative({self.expr}, {self.var})"

    def __eq__(self, other) -> bool:
        if isinstance(other, Derivative):
            return self.expr == other.expr and self.var == other.var
        return False

    def __hash__(self) -> int:
        return hash(('derivative', hash(self.expr), hash(self.var)))

    @property
    def free_symbols(self) -> Set[Symbol]:
        return set(self.expr.free_symbols) | {self.var}

    def eval(self, env: Dict = None) -> float:
        if env is None:
            env = {}
        if self.var not in env and self.var.name not in env:
            raise ValueError(f"missing value for derivative variable {self.var.name}")

        x0 = float(env.get(self.var, env.get(self.var.name)))
        h = 1e-6 * max(1.0, abs(x0))
        env_plus = dict(env)
        env_minus = dict(env)
        env_plus[self.var] = x0 + h
        env_plus[self.var.name] = x0 + h
        env_minus[self.var] = x0 - h
        env_minus[self.var.name] = x0 - h
        return (self.expr.eval(env_plus) - self.expr.eval(env_minus)) / (2.0 * h)

    def diff(self, var: Symbol) -> Expr:
        return Derivative(self, var)

    def subs(self, substitutions: Dict[Symbol, Expr]) -> Expr:
        expr = self.expr.subs(substitutions)
        replacement = None
        if self.var in substitutions:
            replacement = substitutions[self.var]
        elif self.var.name in substitutions:
            replacement = substitutions[self.var.name]
        if replacement is None:
            return Derivative(expr, self.var)
        replacement_expr = _to_expr(replacement)
        if isinstance(replacement_expr, Symbol):
            return Derivative(expr, replacement_expr)
        return Derivative(expr, self.var)

    def simplify(self) -> Expr:
        simplified_expr = self.expr.simplify() if hasattr(self.expr, 'simplify') else self.expr
        if self.var not in simplified_expr.free_symbols:
            return Integer(0)
        if simplified_expr != self.expr:
            return Derivative(simplified_expr, self.var)
        return self


class Digamma(Function):
    """Digamma function psi(x), used by factorial derivatives."""

    func_name = 'digamma'

    @staticmethod
    def _digamma_numeric(value: float) -> float:
        result = 0.0
        while value < 8.0:
            result -= 1.0 / value
            value += 1.0
        inv = 1.0 / value
        inv2 = inv * inv
        result += math.log(value) - 0.5 * inv
        result -= inv2 * (
            1.0 / 12.0
            - inv2 * (
                1.0 / 120.0
                - inv2 * (
                    1.0 / 252.0
                    - inv2 * (
                        1.0 / 240.0
                        - inv2 * (5.0 / 660.0)
                    )
                )
            )
        )
        return result

    def eval(self, env: Dict = None) -> float:
        value = self.arg.eval(env)
        nearest = round(value)
        if abs(value - nearest) < 1e-12 and value <= 0.0:
            raise ValueError("digamma has poles at non-positive integers")
        if value < 0.0:
            return self._digamma_numeric(1.0 - value) - math.pi / math.tan(math.pi * value)
        return self._digamma_numeric(value)

    def diff(self, var: Symbol) -> Expr:
        if var not in self.free_symbols:
            return Integer(0)
        return Derivative(self, var)

    def simplify(self) -> Expr:
        arg = self.arg.simplify()
        if len(arg.free_symbols) == 0:
            try:
                return Float(Digamma(arg).eval())
            except (ValueError, OverflowError):
                return Digamma(arg)
        return Digamma(arg)


class Sqrt(Function):
    """平方根"""

    func_name = 'sqrt'

    def eval(self, env: Dict = None) -> float:
        return math.sqrt(self.arg.eval(env))

    def diff(self, var: Symbol) -> Expr:
        # sqrt(x)' = 1/(2*sqrt(x))
        return Mul(
            Div(Integer(1), Mul(Integer(2), Sqrt(self.arg))),
            self.arg.diff(var)
        )

    def simplify(self) -> Expr:
        arg = self.arg.simplify()

        # sqrt(0) = 0
        if arg.is_zero:
            return Integer(0)

        # sqrt(1) = 1
        if arg.is_one:
            return Integer(1)

        # sqrt(x^2) = |x|
        if isinstance(arg, Pow) and arg.right == Integer(2):
            return Abs(arg.left)

        return Sqrt(arg)


class Abs(Function):
    """绝对值"""

    func_name = 'abs'

    def eval(self, env: Dict = None) -> float:
        return abs(self.arg.eval(env))

    def diff(self, var: Symbol) -> Expr:
        # |x|' = x/|x| * x'
        return Mul(
            Div(self.arg, Abs(self.arg)),
            self.arg.diff(var)
        )


class Sinh(Function):
    """双曲正弦"""

    func_name = 'sinh'

    def eval(self, env: Dict = None) -> float:
        return math.sinh(self.arg.eval(env))

    def diff(self, var: Symbol) -> Expr:
        return Mul(Cosh(self.arg), self.arg.diff(var))


class Cosh(Function):
    """双曲余弦"""

    func_name = 'cosh'

    def eval(self, env: Dict = None) -> float:
        return math.cosh(self.arg.eval(env))

    def diff(self, var: Symbol) -> Expr:
        return Mul(Sinh(self.arg), self.arg.diff(var))


class Tanh(Function):
    """双曲正切"""

    func_name = 'tanh'

    def eval(self, env: Dict = None) -> float:
        return math.tanh(self.arg.eval(env))

    def diff(self, var: Symbol) -> Expr:
        # tanh'(x) = sech^2(x) = 1 - tanh^2(x)
        return Mul(
            Sub(Integer(1), Pow(Tanh(self.arg), Integer(2))),
            self.arg.diff(var)
        )


class Asin(Function):
    """反正弦"""

    func_name = 'asin'

    def eval(self, env: Dict = None) -> float:
        return math.asin(self.arg.eval(env))

    def diff(self, var: Symbol) -> Expr:
        # asin'(x) = 1/sqrt(1-x^2)
        return Mul(
            Div(Integer(1), Sqrt(Sub(Integer(1), Pow(self.arg, Integer(2))))),
            self.arg.diff(var)
        )


class Acos(Function):
    """反余弦"""

    func_name = 'acos'

    def eval(self, env: Dict = None) -> float:
        return math.acos(self.arg.eval(env))

    def diff(self, var: Symbol) -> Expr:
        # acos'(x) = -1/sqrt(1-x^2)
        return Mul(
            Neg(Div(Integer(1), Sqrt(Sub(Integer(1), Pow(self.arg, Integer(2)))))),
            self.arg.diff(var)
        )


class Atan(Function):
    """反正切"""

    func_name = 'atan'

    def eval(self, env: Dict = None) -> float:
        return math.atan(self.arg.eval(env))

    def diff(self, var: Symbol) -> Expr:
        # atan'(x) = 1/(1+x^2)
        return Mul(
            Div(Integer(1), Add(Integer(1), Pow(self.arg, Integer(2)))),
            self.arg.diff(var)
        )


# ==================== 辅助函数 ====================

def _to_expr(obj) -> Expr:
    """将对象转换为表达式"""
    if isinstance(obj, Expr):
        return obj
    if isinstance(obj, bool):
        return Integer(1 if obj else 0)
    if isinstance(obj, int):
        return Integer(obj)
    if isinstance(obj, float):
        return Float(obj)
    raise TypeError(f"无法将 {type(obj)} 转换为表达式")


def symbols(names: str, **assumptions) -> Union[Symbol, Tuple[Symbol, ...]]:
    """
    创建符号变量

    Args:
        names: 变量名，用空格或逗号分隔

    Examples:
        >>> x = symbols('x')
        >>> x, y, z = symbols('x y z')
    """
    names = names.replace(',', ' ').split()
    if len(names) == 1:
        return Symbol(names[0], **assumptions)
    return tuple(Symbol(name, **assumptions) for name in names)


# 便捷函数
def sin(x) -> Expr:
    return Sin(_to_expr(x))


def cos(x) -> Expr:
    return Cos(_to_expr(x))


def tan(x) -> Expr:
    return Tan(_to_expr(x))


def exp(x) -> Expr:
    return Exp(_to_expr(x))


def ln(x) -> Expr:
    return Ln(_to_expr(x))


def log(x, base=None) -> Expr:
    if base is None:
        return Ln(_to_expr(x))
    return Log(_to_expr(x), _to_expr(base))


def derivative(expr, var) -> Expr:
    return Derivative(_to_expr(expr), _to_expr(var))


def digamma(x) -> Expr:
    return Digamma(_to_expr(x))


def sqrt(x) -> Expr:
    return Sqrt(_to_expr(x))


def abs(x) -> Expr:
    return Abs(_to_expr(x))


def sinh(x) -> Expr:
    return Sinh(_to_expr(x))


def cosh(x) -> Expr:
    return Cosh(_to_expr(x))


def tanh(x) -> Expr:
    return Tanh(_to_expr(x))


def asin(x) -> Expr:
    return Asin(_to_expr(x))


def acos(x) -> Expr:
    return Acos(_to_expr(x))


def atan(x) -> Expr:
    return Atan(_to_expr(x))


# ==================== 导出 ====================

__all__ = [
    # 基类
    'Expr',

    # 基本类型
    'Symbol', 'symbols',
    'Integer', 'Rational', 'Float',
    'Constant', 'NamedConstant', 'Derivative',

    # 常量
    'pi', 'e', 'E', 'oo', 'I',

    # 二元运算
    'Add', 'Sub', 'Mul', 'Div', 'Pow',

    # 一元运算
    'Neg',

    # 数学函数类
    'Sin', 'Cos', 'Tan', 'Exp', 'Ln', 'Log', 'Digamma', 'Sqrt', 'Abs',
    'Sinh', 'Cosh', 'Tanh', 'Asin', 'Acos', 'Atan',

    # 便捷函数
    'sin', 'cos', 'tan', 'exp', 'ln', 'log', 'digamma', 'derivative', 'sqrt', 'abs',
    'sinh', 'cosh', 'tanh', 'asin', 'acos', 'atan',
]
