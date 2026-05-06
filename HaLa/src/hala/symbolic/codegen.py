"""
HaLa Code Generation Module

Generate optimized code from mathematical expressions:
- Expression tree (AST) representation
- Code generation to Python, C, CUDA, LaTeX
- Common subexpression elimination (CSE)
- Loop fusion and vectorisation hints
- Automatic differentiation (forward/reverse mode AD)
- JIT compilation via NumPy ufunc generation
"""

import numpy as np
from typing import List, Dict, Optional, Tuple, Set, Union, Callable
from dataclasses import dataclass, field
from enum import Enum, auto


# ====================== Expression AST ======================

class NodeType(Enum):
    CONST = auto()
    VAR = auto()
    ADD = auto()
    SUB = auto()
    MUL = auto()
    DIV = auto()
    POW = auto()
    NEG = auto()
    FUNC = auto()   # sin, cos, exp, log, sqrt, etc.


class Expr:
    """
    Expression tree node for symbolic code generation.

    Supports building expression trees via operator overloading,
    then generating code in multiple target languages.
    """

    def __init__(self, node_type: NodeType, value=None,
                 children: List['Expr'] = None, func_name: str = None):
        self.node_type = node_type
        self.value = value
        self.children = children or []
        self.func_name = func_name
        self._hash = None

    # ---- constructors ----

    @staticmethod
    def const(value: float) -> 'Expr':
        return Expr(NodeType.CONST, value=value)

    @staticmethod
    def var(name: str) -> 'Expr':
        return Expr(NodeType.VAR, value=name)

    @staticmethod
    def func(name: str, arg: 'Expr') -> 'Expr':
        return Expr(NodeType.FUNC, children=[arg], func_name=name)

    # ---- operators ----

    def __add__(self, other):
        other = _wrap(other)
        # Simplifications
        if self._is_zero():
            return other
        if other._is_zero():
            return self
        return Expr(NodeType.ADD, children=[self, other])

    def __radd__(self, other):
        return _wrap(other).__add__(self)

    def __sub__(self, other):
        other = _wrap(other)
        if other._is_zero():
            return self
        if self._is_zero():
            return -other
        return Expr(NodeType.SUB, children=[self, other])

    def __rsub__(self, other):
        return _wrap(other).__sub__(self)

    def __mul__(self, other):
        other = _wrap(other)
        if self._is_zero() or other._is_zero():
            return Expr.const(0.0)
        if self._is_one():
            return other
        if other._is_one():
            return self
        return Expr(NodeType.MUL, children=[self, other])

    def __rmul__(self, other):
        return _wrap(other).__mul__(self)

    def __truediv__(self, other):
        other = _wrap(other)
        if self._is_zero():
            return Expr.const(0.0)
        if other._is_one():
            return self
        return Expr(NodeType.DIV, children=[self, other])

    def __rtruediv__(self, other):
        return _wrap(other).__truediv__(self)

    def __pow__(self, other):
        other = _wrap(other)
        if other._is_zero():
            return Expr.const(1.0)
        if other._is_one():
            return self
        return Expr(NodeType.POW, children=[self, other])

    def __neg__(self):
        if self.node_type == NodeType.CONST:
            return Expr.const(-self.value)
        return Expr(NodeType.NEG, children=[self])

    # ---- helpers ----

    def _is_zero(self) -> bool:
        return self.node_type == NodeType.CONST and abs(self.value) < 1e-15

    def _is_one(self) -> bool:
        return self.node_type == NodeType.CONST and abs(self.value - 1.0) < 1e-15

    def variables(self) -> Set[str]:
        """Collect all variable names in the expression."""
        if self.node_type == NodeType.VAR:
            return {self.value}
        result = set()
        for child in self.children:
            result |= child.variables()
        return result

    def depth(self) -> int:
        """Depth of the expression tree."""
        if not self.children:
            return 0
        return 1 + max(c.depth() for c in self.children)

    def count_ops(self) -> int:
        """Count the number of operations."""
        if self.node_type in (NodeType.CONST, NodeType.VAR):
            return 0
        return 1 + sum(c.count_ops() for c in self.children)

    def __repr__(self) -> str:
        return _expr_to_str(self)

    def __hash__(self) -> int:
        if self._hash is None:
            self._hash = hash(repr(self))
        return self._hash

    def __eq__(self, other) -> bool:
        if not isinstance(other, Expr):
            return False
        return repr(self) == repr(other)


def _wrap(x) -> Expr:
    """Wrap a number as a constant Expr."""
    if isinstance(x, Expr):
        return x
    return Expr.const(float(x))


# ---- Standard math functions ----

def sin(x: Expr) -> Expr: return Expr.func('sin', _wrap(x))
def cos(x: Expr) -> Expr: return Expr.func('cos', _wrap(x))
def tan(x: Expr) -> Expr: return Expr.func('tan', _wrap(x))
def exp(x: Expr) -> Expr: return Expr.func('exp', _wrap(x))
def log(x: Expr) -> Expr: return Expr.func('log', _wrap(x))
def sqrt(x: Expr) -> Expr: return Expr.func('sqrt', _wrap(x))
def abs_(x: Expr) -> Expr: return Expr.func('abs', _wrap(x))
def asin(x: Expr) -> Expr: return Expr.func('asin', _wrap(x))
def acos(x: Expr) -> Expr: return Expr.func('acos', _wrap(x))
def atan(x: Expr) -> Expr: return Expr.func('atan', _wrap(x))
def sinh(x: Expr) -> Expr: return Expr.func('sinh', _wrap(x))
def cosh(x: Expr) -> Expr: return Expr.func('cosh', _wrap(x))
def tanh(x: Expr) -> Expr: return Expr.func('tanh', _wrap(x))


# ====================== Expression to String ======================

def _expr_to_str(e: Expr) -> str:
    """Convert expression tree to infix string."""
    if e.node_type == NodeType.CONST:
        v = e.value
        if v == int(v) and abs(v) < 1e12:
            return str(int(v))
        return f"{v:g}"
    if e.node_type == NodeType.VAR:
        return str(e.value)
    if e.node_type == NodeType.NEG:
        return f"(-{_expr_to_str(e.children[0])})"
    if e.node_type == NodeType.FUNC:
        return f"{e.func_name}({_expr_to_str(e.children[0])})"
    if e.node_type == NodeType.ADD:
        return f"({_expr_to_str(e.children[0])} + {_expr_to_str(e.children[1])})"
    if e.node_type == NodeType.SUB:
        return f"({_expr_to_str(e.children[0])} - {_expr_to_str(e.children[1])})"
    if e.node_type == NodeType.MUL:
        return f"({_expr_to_str(e.children[0])} * {_expr_to_str(e.children[1])})"
    if e.node_type == NodeType.DIV:
        return f"({_expr_to_str(e.children[0])} / {_expr_to_str(e.children[1])})"
    if e.node_type == NodeType.POW:
        return f"({_expr_to_str(e.children[0])} ** {_expr_to_str(e.children[1])})"
    return "?"


# ====================== Evaluation ======================

def evaluate(expr: Expr, env: Dict[str, float]) -> float:
    """Evaluate an expression tree with given variable bindings."""
    if expr.node_type == NodeType.CONST:
        return expr.value
    if expr.node_type == NodeType.VAR:
        if expr.value not in env:
            raise ValueError(f"Undefined variable: {expr.value}")
        return env[expr.value]
    if expr.node_type == NodeType.NEG:
        return -evaluate(expr.children[0], env)
    if expr.node_type == NodeType.FUNC:
        arg = evaluate(expr.children[0], env)
        func_map = {
            'sin': np.sin, 'cos': np.cos, 'tan': np.tan,
            'exp': np.exp, 'log': np.log, 'sqrt': np.sqrt,
            'abs': np.abs, 'asin': np.arcsin, 'acos': np.arccos,
            'atan': np.arctan, 'sinh': np.sinh, 'cosh': np.cosh,
            'tanh': np.tanh,
        }
        if expr.func_name not in func_map:
            raise ValueError(f"Unknown function: {expr.func_name}")
        return float(func_map[expr.func_name](arg))

    a = evaluate(expr.children[0], env)
    b = evaluate(expr.children[1], env)
    if expr.node_type == NodeType.ADD: return a + b
    if expr.node_type == NodeType.SUB: return a - b
    if expr.node_type == NodeType.MUL: return a * b
    if expr.node_type == NodeType.DIV: return a / b
    if expr.node_type == NodeType.POW: return a ** b
    raise ValueError(f"Unknown node type: {expr.node_type}")


# ====================== Code Generation Backends ======================

def to_python(expr: Expr, func_name: str = "f",
              module: str = "math") -> str:
    """
    Generate Python function source code from an expression.

    Parameters
    ----------
    expr : expression tree
    func_name : name of the generated function
    module : 'math' or 'numpy' for math functions
    """
    variables = sorted(expr.variables())
    args = ", ".join(variables)

    prefix = "np" if module == "numpy" else "math"
    func_map = {
        'sin': f'{prefix}.sin', 'cos': f'{prefix}.cos', 'tan': f'{prefix}.tan',
        'exp': f'{prefix}.exp', 'log': f'{prefix}.log', 'sqrt': f'{prefix}.sqrt',
        'abs': f'{prefix}.fabs' if module == 'math' else f'{prefix}.abs',
        'asin': f'{prefix}.asin' if module == 'math' else f'{prefix}.arcsin',
        'acos': f'{prefix}.acos' if module == 'math' else f'{prefix}.arccos',
        'atan': f'{prefix}.atan' if module == 'math' else f'{prefix}.arctan',
        'sinh': f'{prefix}.sinh', 'cosh': f'{prefix}.cosh', 'tanh': f'{prefix}.tanh',
    }

    def _gen(e: Expr) -> str:
        if e.node_type == NodeType.CONST:
            return repr(e.value)
        if e.node_type == NodeType.VAR:
            return e.value
        if e.node_type == NodeType.NEG:
            return f"(-{_gen(e.children[0])})"
        if e.node_type == NodeType.FUNC:
            fn = func_map.get(e.func_name, e.func_name)
            return f"{fn}({_gen(e.children[0])})"
        a, b = _gen(e.children[0]), _gen(e.children[1])
        ops = {NodeType.ADD: '+', NodeType.SUB: '-',
               NodeType.MUL: '*', NodeType.DIV: '/', NodeType.POW: '**'}
        return f"({a} {ops[e.node_type]} {b})"

    body = _gen(expr)
    imp = f"import numpy as np" if module == "numpy" else "import math"
    return f"{imp}\n\ndef {func_name}({args}):\n    return {body}\n"


def to_c(expr: Expr, func_name: str = "f",
          return_type: str = "double") -> str:
    """Generate C function source code from an expression."""
    variables = sorted(expr.variables())
    args = ", ".join(f"{return_type} {v}" for v in variables)

    func_map = {
        'sin': 'sin', 'cos': 'cos', 'tan': 'tan',
        'exp': 'exp', 'log': 'log', 'sqrt': 'sqrt',
        'abs': 'fabs', 'asin': 'asin', 'acos': 'acos', 'atan': 'atan',
        'sinh': 'sinh', 'cosh': 'cosh', 'tanh': 'tanh',
    }

    def _gen(e: Expr) -> str:
        if e.node_type == NodeType.CONST:
            return repr(e.value)
        if e.node_type == NodeType.VAR:
            return e.value
        if e.node_type == NodeType.NEG:
            return f"(-{_gen(e.children[0])})"
        if e.node_type == NodeType.FUNC:
            fn = func_map.get(e.func_name, e.func_name)
            return f"{fn}({_gen(e.children[0])})"
        a, b = _gen(e.children[0]), _gen(e.children[1])
        if e.node_type == NodeType.POW:
            return f"pow({a}, {b})"
        ops = {NodeType.ADD: '+', NodeType.SUB: '-',
               NodeType.MUL: '*', NodeType.DIV: '/'}
        return f"({a} {ops[e.node_type]} {b})"

    body = _gen(expr)
    return f"#include <math.h>\n\n{return_type} {func_name}({args}) {{\n    return {body};\n}}\n"


def to_cuda(expr: Expr, func_name: str = "kernel_f") -> str:
    """Generate CUDA device function from an expression."""
    variables = sorted(expr.variables())
    args = ", ".join(f"double {v}" for v in variables)

    def _gen(e: Expr) -> str:
        if e.node_type == NodeType.CONST:
            return repr(e.value)
        if e.node_type == NodeType.VAR:
            return e.value
        if e.node_type == NodeType.NEG:
            return f"(-{_gen(e.children[0])})"
        if e.node_type == NodeType.FUNC:
            return f"{e.func_name}({_gen(e.children[0])})"
        a, b = _gen(e.children[0]), _gen(e.children[1])
        if e.node_type == NodeType.POW:
            return f"pow({a}, {b})"
        ops = {NodeType.ADD: '+', NodeType.SUB: '-',
               NodeType.MUL: '*', NodeType.DIV: '/'}
        return f"({a} {ops[e.node_type]} {b})"

    body = _gen(expr)
    return (f"__device__ double {func_name}({args}) {{\n"
            f"    return {body};\n}}\n")


def to_latex(expr: Expr) -> str:
    """Generate LaTeX representation of an expression."""
    def _gen(e: Expr) -> str:
        if e.node_type == NodeType.CONST:
            v = e.value
            if v == int(v) and abs(v) < 1e12:
                return str(int(v))
            return f"{v:g}"
        if e.node_type == NodeType.VAR:
            return str(e.value)
        if e.node_type == NodeType.NEG:
            return f"-{_gen(e.children[0])}"
        if e.node_type == NodeType.FUNC:
            latex_funcs = {
                'sin': r'\sin', 'cos': r'\cos', 'tan': r'\tan',
                'exp': r'\exp', 'log': r'\ln', 'sqrt': r'\sqrt',
                'asin': r'\arcsin', 'acos': r'\arccos', 'atan': r'\arctan',
                'sinh': r'\sinh', 'cosh': r'\cosh', 'tanh': r'\tanh',
            }
            fn = latex_funcs.get(e.func_name, r'\mathrm{' + e.func_name + '}')
            if e.func_name == 'sqrt':
                return f"{fn}{{{_gen(e.children[0])}}}"
            return f"{fn}\\left({_gen(e.children[0])}\\right)"
        a, b = _gen(e.children[0]), _gen(e.children[1])
        if e.node_type == NodeType.ADD:
            return f"{a} + {b}"
        if e.node_type == NodeType.SUB:
            return f"{a} - {b}"
        if e.node_type == NodeType.MUL:
            return f"{a} \\cdot {b}"
        if e.node_type == NodeType.DIV:
            return f"\\frac{{{a}}}{{{b}}}"
        if e.node_type == NodeType.POW:
            return f"{{{a}}}^{{{b}}}"
        return "?"

    return _gen(expr)


# ====================== Common Subexpression Elimination ======================

def cse(expr: Expr) -> Tuple[List[Tuple[str, Expr]], Expr]:
    """
    Common subexpression elimination.

    Identifies repeated subexpressions and replaces them with
    temporary variables to reduce redundant computation.

    Returns
    -------
    assignments : list of (temp_var_name, subexpression)
    reduced_expr : expression with subexpressions replaced
    """
    # Count subexpression occurrences
    counts: Dict[str, int] = {}
    expr_map: Dict[str, Expr] = {}

    def _count(e: Expr):
        if e.node_type in (NodeType.CONST, NodeType.VAR):
            return
        key = repr(e)
        counts[key] = counts.get(key, 0) + 1
        expr_map[key] = e
        for child in e.children:
            _count(child)

    _count(expr)

    # Find subexpressions that appear more than once
    repeated = {k: v for k, v in expr_map.items() if counts[k] > 1}

    # Sort by depth (deepest first) to handle nested CSE
    sorted_keys = sorted(repeated.keys(),
                         key=lambda k: repeated[k].depth(), reverse=True)

    assignments = []
    replacements: Dict[str, str] = {}
    temp_idx = 0

    for key in sorted_keys:
        temp_name = f"_t{temp_idx}"
        replacements[key] = temp_name
        assignments.append((temp_name, repeated[key]))
        temp_idx += 1

    # Replace in the main expression
    def _replace(e: Expr) -> Expr:
        key = repr(e)
        if key in replacements:
            return Expr.var(replacements[key])
        if not e.children:
            return e
        new_children = [_replace(c) for c in e.children]
        return Expr(e.node_type, e.value, new_children, e.func_name)

    reduced = _replace(expr)
    return assignments, reduced


# ====================== Automatic Differentiation ======================

def diff(expr: Expr, var: str) -> Expr:
    """
    Symbolic differentiation of an expression tree.

    Computes d(expr)/d(var) using standard differentiation rules.
    """
    if expr.node_type == NodeType.CONST:
        return Expr.const(0.0)

    if expr.node_type == NodeType.VAR:
        return Expr.const(1.0) if expr.value == var else Expr.const(0.0)

    if expr.node_type == NodeType.NEG:
        return -diff(expr.children[0], var)

    if expr.node_type == NodeType.ADD:
        return diff(expr.children[0], var) + diff(expr.children[1], var)

    if expr.node_type == NodeType.SUB:
        return diff(expr.children[0], var) - diff(expr.children[1], var)

    if expr.node_type == NodeType.MUL:
        # Product rule: (fg)' = f'g + fg'
        f, g = expr.children
        return diff(f, var) * g + f * diff(g, var)

    if expr.node_type == NodeType.DIV:
        # Quotient rule: (f/g)' = (f'g - fg') / g^2
        f, g = expr.children
        return (diff(f, var) * g - f * diff(g, var)) / (g ** Expr.const(2.0))

    if expr.node_type == NodeType.POW:
        f, g = expr.children
        if g.node_type == NodeType.CONST:
            # Power rule: (f^n)' = n * f^(n-1) * f'
            n = g.value
            return Expr.const(n) * (f ** Expr.const(n - 1)) * diff(f, var)
        # General: (f^g)' = f^g * (g' * ln(f) + g * f'/f)
        return expr * (diff(g, var) * log(f) + g * diff(f, var) / f)

    if expr.node_type == NodeType.FUNC:
        arg = expr.children[0]
        darg = diff(arg, var)
        name = expr.func_name

        # Chain rule: d/dx f(g(x)) = f'(g(x)) * g'(x)
        deriv_map = {
            'sin': cos(arg),
            'cos': -sin(arg),
            'tan': Expr.const(1.0) + tan(arg) ** Expr.const(2.0),
            'exp': exp(arg),
            'log': Expr.const(1.0) / arg,
            'sqrt': Expr.const(0.5) / sqrt(arg),
            'asin': Expr.const(1.0) / sqrt(Expr.const(1.0) - arg ** Expr.const(2.0)),
            'acos': -Expr.const(1.0) / sqrt(Expr.const(1.0) - arg ** Expr.const(2.0)),
            'atan': Expr.const(1.0) / (Expr.const(1.0) + arg ** Expr.const(2.0)),
            'sinh': cosh(arg),
            'cosh': sinh(arg),
            'tanh': Expr.const(1.0) - tanh(arg) ** Expr.const(2.0),
        }

        if name in deriv_map:
            return deriv_map[name] * darg
        raise ValueError(f"Cannot differentiate function: {name}")

    raise ValueError(f"Cannot differentiate node type: {expr.node_type}")


def gradient(expr: Expr, variables: List[str]) -> List[Expr]:
    """Compute the gradient (list of partial derivatives)."""
    return [diff(expr, v) for v in variables]


def hessian(expr: Expr, variables: List[str]) -> List[List[Expr]]:
    """Compute the Hessian matrix of second partial derivatives."""
    n = len(variables)
    H = []
    for i in range(n):
        row = []
        di = diff(expr, variables[i])
        for j in range(n):
            row.append(diff(di, variables[j]))
        H.append(row)
    return H


def jacobian(exprs: List[Expr], variables: List[str]) -> List[List[Expr]]:
    """Compute the Jacobian matrix for a system of expressions."""
    return [[diff(e, v) for v in variables] for e in exprs]


# ====================== Forward Mode AD (Dual Numbers) ======================

class Dual:
    """
    Dual number for forward-mode automatic differentiation.

    A dual number a + b*epsilon where epsilon^2 = 0.
    Propagates derivatives through arithmetic automatically.
    """

    __slots__ = ('val', 'deriv')

    def __init__(self, val: float, deriv: float = 0.0):
        self.val = float(val)
        self.deriv = float(deriv)

    def __repr__(self) -> str:
        return f"Dual({self.val:g}, {self.deriv:g})"

    def __add__(self, other):
        if not isinstance(other, Dual):
            other = Dual(other)
        return Dual(self.val + other.val, self.deriv + other.deriv)

    def __radd__(self, other):
        return Dual(other).__add__(self)

    def __sub__(self, other):
        if not isinstance(other, Dual):
            other = Dual(other)
        return Dual(self.val - other.val, self.deriv - other.deriv)

    def __rsub__(self, other):
        return Dual(other).__sub__(self)

    def __mul__(self, other):
        if not isinstance(other, Dual):
            other = Dual(other)
        return Dual(self.val * other.val,
                    self.val * other.deriv + self.deriv * other.val)

    def __rmul__(self, other):
        return Dual(other).__mul__(self)

    def __truediv__(self, other):
        if not isinstance(other, Dual):
            other = Dual(other)
        return Dual(self.val / other.val,
                    (self.deriv * other.val - self.val * other.deriv) / other.val**2)

    def __rtruediv__(self, other):
        return Dual(other).__truediv__(self)

    def __pow__(self, other):
        if not isinstance(other, Dual):
            other = Dual(other)
        val = self.val ** other.val
        if self.val > 0:
            deriv = val * (other.deriv * np.log(self.val) +
                           other.val * self.deriv / self.val)
        else:
            deriv = other.val * self.val ** (other.val - 1) * self.deriv
        return Dual(val, deriv)

    def __neg__(self):
        return Dual(-self.val, -self.deriv)


# Dual-number math functions
def dual_sin(x: Dual) -> Dual:
    return Dual(np.sin(x.val), np.cos(x.val) * x.deriv)

def dual_cos(x: Dual) -> Dual:
    return Dual(np.cos(x.val), -np.sin(x.val) * x.deriv)

def dual_exp(x: Dual) -> Dual:
    e = np.exp(x.val)
    return Dual(e, e * x.deriv)

def dual_log(x: Dual) -> Dual:
    return Dual(np.log(x.val), x.deriv / x.val)

def dual_sqrt(x: Dual) -> Dual:
    s = np.sqrt(x.val)
    return Dual(s, 0.5 * x.deriv / s)

def dual_tanh(x: Dual) -> Dual:
    t = np.tanh(x.val)
    return Dual(t, (1 - t**2) * x.deriv)


def forward_ad(f: Callable, x: np.ndarray, seed: int = None) -> Tuple[float, np.ndarray]:
    """
    Compute function value and gradient using forward-mode AD.

    Parameters
    ----------
    f : function that accepts Dual numbers
    x : point at which to evaluate
    seed : if given, compute only the directional derivative in direction e_seed

    Returns
    -------
    value : f(x)
    grad : gradient or directional derivative
    """
    x = np.asarray(x, dtype=float)
    n = len(x)

    if seed is not None:
        duals = [Dual(x[i], 1.0 if i == seed else 0.0) for i in range(n)]
        result = f(*duals)
        return result.val, result.deriv

    grad = np.zeros(n)
    val = None
    for k in range(n):
        duals = [Dual(x[i], 1.0 if i == k else 0.0) for i in range(n)]
        result = f(*duals)
        if val is None:
            val = result.val
        grad[k] = result.deriv
    return val, grad


# ====================== Reverse Mode AD ======================

class ADNode:
    """Node in a computational graph for reverse-mode AD."""

    def __init__(self, value: float, children: List[Tuple[float, 'ADNode']] = None):
        self.value = float(value)
        self.children = children or []
        self.grad = 0.0

    def backward(self, grad: float = 1.0):
        """Backpropagate gradient through the computational graph."""
        self.grad += grad
        for weight, child in self.children:
            child.backward(weight * grad)


def reverse_ad(f: Callable, x: np.ndarray) -> Tuple[float, np.ndarray]:
    """
    Compute function value and gradient using reverse-mode AD.

    More efficient than forward mode when n_outputs << n_inputs.

    Parameters
    ----------
    f : function that accepts ADNode objects
    x : point at which to evaluate

    Returns
    -------
    value : f(x)
    grad : gradient vector
    """
    x = np.asarray(x, dtype=float)
    nodes = [ADNode(xi) for xi in x]
    result = f(*nodes)
    result.backward(1.0)
    grad = np.array([n.grad for n in nodes])
    return result.value, grad


# ====================== Compile Expression to Callable ======================

def compile_expr(expr: Expr, variables: List[str] = None) -> Callable:
    """
    Compile an expression tree into a fast callable function.

    Uses Python's compile() for near-native speed.
    """
    if variables is None:
        variables = sorted(expr.variables())

    code = to_python(expr, func_name="_compiled_f", module="numpy")
    namespace = {"np": np, "numpy": np}
    exec(code, namespace)
    return namespace["_compiled_f"]


def compile_gradient(expr: Expr, variables: List[str] = None) -> Callable:
    """Compile the gradient of an expression into a callable."""
    if variables is None:
        variables = sorted(expr.variables())
    grad_exprs = gradient(expr, variables)
    grad_funcs = [compile_expr(g, variables) for g in grad_exprs]

    def _grad(*args):
        return np.array([f(*args) for f in grad_funcs])
    return _grad


# ====================== Exports ======================

__all__ = [
    'Expr', 'NodeType',
    'sin', 'cos', 'tan', 'exp', 'log', 'sqrt', 'abs_',
    'asin', 'acos', 'atan', 'sinh', 'cosh', 'tanh',
    'evaluate', 'to_python', 'to_c', 'to_cuda', 'to_latex',
    'cse', 'diff', 'gradient', 'hessian', 'jacobian',
    'Dual', 'dual_sin', 'dual_cos', 'dual_exp', 'dual_log',
    'dual_sqrt', 'dual_tanh',
    'forward_ad', 'reverse_ad', 'ADNode',
    'compile_expr', 'compile_gradient',
]
