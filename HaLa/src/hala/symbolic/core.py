"""
HaLa Symbolic Computation Core Module

Provides symbolic variables, constants, basic functions, and a bridge to SymPy.
This module serves as the primary entry point for users who want SymPy-powered
symbolic computation with a clean HaLa-native API.

The design philosophy:
  - Use SymPy as the computational backend for correctness and completeness.
  - Wrap SymPy objects in thin HaLa-native helpers where ergonomics matter.
  - Re-export SymPy primitives directly when wrapping adds no value.

All public names are available from ``hala.symbolic.core``.
"""

from __future__ import annotations

import math
from typing import (
    Any, Callable, Dict, Iterable, List, Optional, Sequence,
    Set, Tuple, Union, overload,
)

import sympy as sp
from sympy import (
    Symbol as SpSymbol,
    symbols as sp_symbols,
    Function as SpFunction,
    Integer as SpInteger,
    Rational as SpRational,
    Float as SpFloat,
    Dummy as SpDummy,
    Wild as SpWild,
    Number as SpNumber,
    S as SpS,
)

# ---------------------------------------------------------------------------
# Core symbolic types  (re-exported from SymPy)
# ---------------------------------------------------------------------------

Symbol = SpSymbol
Function = SpFunction
Integer = SpInteger
Rational = SpRational
Float = SpFloat
Dummy = SpDummy
Wild = SpWild
Number = SpNumber
S = SpS

# ---------------------------------------------------------------------------
# Mathematical constants
# ---------------------------------------------------------------------------

pi = sp.pi
E = sp.E
I = sp.I
oo = sp.oo
nan = sp.nan
zoo = sp.zoo          # complex infinity
GoldenRatio = sp.GoldenRatio
EulerGamma = sp.EulerGamma
Catalan = sp.Catalan

# ---------------------------------------------------------------------------
# Symbol creation helpers
# ---------------------------------------------------------------------------

def symbols(
    names: str,
    *,
    cls: type = Symbol,
    real: bool = False,
    positive: bool = False,
    negative: bool = False,
    nonzero: bool = False,
    integer: bool = False,
    even: bool = False,
    odd: bool = False,
    prime: bool = False,
    composite: bool = False,
    finite: bool = False,
    commutative: bool = True,
    complex: bool = False,
    **kwargs,
) -> Union[Symbol, Tuple[Symbol, ...]]:
    """
    Create one or more symbolic variables.

    This is a thin wrapper around ``sympy.symbols`` that exposes the most
    commonly used assumptions as explicit keyword arguments for discoverability.

    Args:
        names: Variable name(s), separated by spaces or commas.
            Supports SymPy range syntax, e.g. ``'x:3'`` -> ``x0, x1, x2``.
        cls: Symbol class to use (default ``Symbol``).
        real: Assume real-valued.
        positive: Assume positive.
        negative: Assume negative.
        nonzero: Assume nonzero.
        integer: Assume integer.
        even: Assume even integer.
        odd: Assume odd integer.
        prime: Assume prime.
        composite: Assume composite.
        finite: Assume finite.
        commutative: Assume commutative (default True).
        complex: Assume complex.
        **kwargs: Forwarded to ``sympy.symbols``.

    Returns:
        A single ``Symbol`` when *names* contains one name, otherwise a tuple.

    Examples:
        >>> x = symbols('x')
        >>> x, y, z = symbols('x y z')
        >>> a, b = symbols('a b', positive=True)
        >>> n = symbols('n', integer=True)
    """
    assumptions: Dict[str, bool] = {}
    if real:
        assumptions['real'] = True
    if positive:
        assumptions['positive'] = True
    if negative:
        assumptions['negative'] = True
    if nonzero:
        assumptions['nonzero'] = True
    if integer:
        assumptions['integer'] = True
    if even:
        assumptions['even'] = True
    if odd:
        assumptions['odd'] = True
    if prime:
        assumptions['prime'] = True
    if composite:
        assumptions['composite'] = True
    if finite:
        assumptions['finite'] = True
    if not commutative:
        assumptions['commutative'] = False
    if complex:
        assumptions['complex'] = True
    assumptions.update(kwargs)
    return sp_symbols(names, cls=cls, **assumptions)


def var(names: str, **kwargs) -> Union[Symbol, Tuple[Symbol, ...]]:
    """Convenience alias for :func:`symbols` that also injects into the caller's
    global namespace (like ``sympy.var``).

    >>> var('x y z')
    (x, y, z)
    """
    import inspect
    result = symbols(names, **kwargs)
    frame = inspect.currentframe().f_back
    if isinstance(result, tuple):
        name_list = names.replace(',', ' ').split()
        for name, sym in zip(name_list, result):
            frame.f_globals[name] = sym
    else:
        frame.f_globals[names.strip()] = result
    return result


def numbered_symbols(
    prefix: str = 'x',
    start: int = 0,
    **assumptions,
) -> Iterable[Symbol]:
    """Yield an infinite sequence of numbered symbols: x0, x1, x2, ...

    Useful for code-generation and algorithmic contexts.
    """
    return sp.numbered_symbols(prefix, start=start, **assumptions)

# ---------------------------------------------------------------------------
# Elementary mathematical functions  (re-exported from SymPy)
# ---------------------------------------------------------------------------

# Powers / roots
sqrt = sp.sqrt
cbrt = sp.cbrt
root = sp.root

# Exponential / logarithmic
exp = sp.exp
log = sp.log
ln = sp.ln
LambertW = sp.LambertW

# Trigonometric
sin = sp.sin
cos = sp.cos
tan = sp.tan
cot = sp.cot
sec = sp.sec
csc = sp.csc

# Inverse trigonometric
asin = sp.asin
acos = sp.acos
atan = sp.atan
atan2 = sp.atan2
acot = sp.acot
asec = sp.asec
acsc = sp.acsc

# Hyperbolic
sinh = sp.sinh
cosh = sp.cosh
tanh = sp.tanh
coth = sp.coth
sech = sp.sech
csch = sp.csch

# Inverse hyperbolic
asinh = sp.asinh
acosh = sp.acosh
atanh = sp.atanh
acoth = sp.acoth

# Absolute value / sign / rounding
Abs = sp.Abs
sign = sp.sign
floor = sp.floor
ceiling = sp.ceiling
frac = sp.frac

# Combinatorial
factorial = sp.factorial
binomial = sp.binomial
fibonacci = sp.fibonacci
lucas = sp.lucas
bell = sp.bell
catalan = sp.catalan
stirling = sp.functions.combinatorial.numbers.stirling

# Special functions
gamma = sp.gamma
beta = sp.beta
digamma = sp.digamma
polygamma = sp.polygamma
erf = sp.erf
erfc = sp.erfc
erfi = sp.erfi
Ei = sp.Ei
Si = sp.Si
Ci = sp.Ci
besselj = sp.besselj
bessely = sp.bessely
besseli = sp.besseli
besselk = sp.besselk
hankel1 = sp.hankel1
hankel2 = sp.hankel2
airyai = sp.airyai
airybi = sp.airybi
legendre = sp.legendre
hermite = sp.hermite
laguerre = sp.laguerre
chebyshevt = sp.chebyshevt
chebyshevu = sp.chebyshevu
zeta = sp.zeta
dirichlet_eta = sp.dirichlet_eta
polylog = sp.polylog
lerchphi = sp.lerchphi

# Piecewise
Piecewise = sp.Piecewise
Heaviside = sp.Heaviside
DiracDelta = sp.DiracDelta

# Min / Max
Min = sp.Min
Max = sp.Max

# ---------------------------------------------------------------------------
# Type predicates
# ---------------------------------------------------------------------------

def is_symbol(expr: Any) -> bool:
    """Return ``True`` if *expr* is a SymPy ``Basic`` (symbolic) object."""
    return isinstance(expr, sp.Basic)


def is_number(expr: Any) -> bool:
    """Return ``True`` if *expr* is a numeric value (symbolic or Python)."""
    if isinstance(expr, sp.Basic):
        return expr.is_number is True
    return isinstance(expr, (int, float, complex))


def is_polynomial(expr: Any, *gens) -> bool:
    """Return ``True`` if *expr* is a polynomial in the given generators."""
    try:
        sp.Poly(expr, *gens)
        return True
    except (sp.PolynomialError, sp.GeneratorsNeeded):
        return False


def is_rational_function(expr: Any, *gens) -> bool:
    """Return ``True`` if *expr* is a rational function in the given generators."""
    try:
        p, q = sp.fraction(sp.cancel(expr))
        sp.Poly(p, *gens)
        sp.Poly(q, *gens)
        return True
    except Exception:
        return False

# ---------------------------------------------------------------------------
# Conversion helpers
# ---------------------------------------------------------------------------

def to_float(expr: Any, precision: int = 15) -> float:
    """Convert a symbolic expression to a Python ``float``.

    Args:
        expr: Symbolic or numeric value.
        precision: Number of significant digits used during evaluation.

    Returns:
        A Python float.
    """
    if isinstance(expr, sp.Basic):
        return float(sp.N(expr, precision))
    return float(expr)


def to_complex(expr: Any, precision: int = 15) -> complex:
    """Convert a symbolic expression to a Python ``complex``."""
    if isinstance(expr, sp.Basic):
        val = sp.N(expr, precision)
        return complex(val)
    return complex(expr)


def to_int(expr: Any) -> int:
    """Convert a symbolic integer expression to a Python ``int``.

    Raises ``ValueError`` if the expression is not an integer.
    """
    if isinstance(expr, sp.Basic):
        if expr.is_integer:
            return int(expr)
        raise ValueError(f"Expression {expr} is not an integer")
    return int(expr)


def to_latex(expr: Any, **kwargs) -> str:
    """Convert a symbolic expression to a LaTeX string."""
    return sp.latex(expr, **kwargs)


def to_mathml(expr: Any, **kwargs) -> str:
    """Convert a symbolic expression to a MathML string."""
    return sp.mathml(expr, **kwargs)


def to_python(expr: Any) -> str:
    """Convert a symbolic expression to a Python code string."""
    return sp.pycode(expr)


def to_c(expr: Any) -> str:
    """Convert a symbolic expression to C code string."""
    return sp.ccode(expr)


def to_fortran(expr: Any) -> str:
    """Convert a symbolic expression to Fortran code string."""
    return sp.fcode(expr)

# ---------------------------------------------------------------------------
# Pretty printing
# ---------------------------------------------------------------------------

def pprint(expr: Any, **kwargs) -> None:
    """Pretty-print a symbolic expression to stdout."""
    sp.pprint(expr, **kwargs)


def latex(expr: Any, **kwargs) -> str:
    """Alias for :func:`to_latex`."""
    return to_latex(expr, **kwargs)

# ---------------------------------------------------------------------------
# Numerical evaluation
# ---------------------------------------------------------------------------

def N(expr: Any, n: int = 15, **kwargs) -> Any:
    """Numerically evaluate a symbolic expression to *n* significant digits.

    Args:
        expr: Symbolic expression.
        n: Number of significant digits.

    Returns:
        A SymPy ``Float`` (or ``Matrix`` of floats, etc.).
    """
    if isinstance(expr, sp.Basic):
        return sp.N(expr, n, **kwargs)
    return sp.Float(expr, n)


def evaluate(expr: Any, substitutions: Dict[Any, Any]) -> Any:
    """Substitute values into a symbolic expression.

    Args:
        expr: Symbolic expression.
        substitutions: Mapping from symbols to values.

    Returns:
        The expression after substitution.

    Examples:
        >>> x = symbols('x')
        >>> evaluate(x**2 + 1, {x: 2})
        5
    """
    if isinstance(expr, sp.Basic):
        return expr.subs(substitutions)
    return expr


def nfloat(expr: Any, n: int = 15, exponent: bool = False) -> Any:
    """Convert all ``Rational`` numbers in *expr* to ``Float`` with *n* digits."""
    return sp.nsimplify(expr) if n == 0 else sp.nfloat(expr, n, exponent=exponent)

# ---------------------------------------------------------------------------
# Lambdify  (symbolic -> callable numeric function)
# ---------------------------------------------------------------------------

def lambdify(
    args: Union[Symbol, List[Symbol], Tuple[Symbol, ...]],
    expr: Any,
    modules: Optional[Union[str, List[str]]] = None,
    *,
    cse: bool = False,
    docstring_limit: int = 1000,
) -> Callable:
    """Convert a symbolic expression into a fast callable numeric function.

    This wraps ``sympy.lambdify`` with sensible defaults for HaLa.

    Args:
        args: The independent variable(s).
        expr: The symbolic expression (or list/matrix of expressions).
        modules: Numerical backend(s).  Defaults to ``['numpy', 'math']``.
        cse: If ``True``, apply common-subexpression elimination before
            code generation for better performance on large expressions.
        docstring_limit: Max length of the generated docstring.

    Returns:
        A Python callable.

    Examples:
        >>> x = symbols('x')
        >>> f = lambdify(x, x**2 + sin(x))
        >>> f(1.0)
        1.8414709848078965
    """
    if modules is None:
        modules = ['numpy', 'math']
    return sp.lambdify(
        args, expr, modules=modules,
        cse=cse, docstring_limit=docstring_limit,
    )


def autowrap(
    expr: Any,
    args: Optional[List[Symbol]] = None,
    backend: str = 'cython',
    **kwargs,
) -> Callable:
    """Compile a symbolic expression into a binary callable (via Cython/f2py).

    This is a thin wrapper around ``sympy.utilities.autowrap.autowrap``.
    Requires a C compiler or Fortran compiler to be available.

    Args:
        expr: Symbolic expression.
        args: Ordered list of input symbols.
        backend: ``'cython'``, ``'f2py'``, or ``'numpy'``.

    Returns:
        A compiled callable.
    """
    from sympy.utilities.autowrap import autowrap as _autowrap
    return _autowrap(expr, args=args, backend=backend, **kwargs)

# ---------------------------------------------------------------------------
# Expression analysis utilities
# ---------------------------------------------------------------------------

def free_symbols(expr: Any) -> Set[Symbol]:
    """Return the set of free symbols in *expr*."""
    if isinstance(expr, sp.Basic):
        return expr.free_symbols
    return set()


def count_ops(expr: Any, visual: bool = False) -> Any:
    """Count the number of operations in *expr*."""
    return sp.count_ops(expr, visual=visual)


def degree(expr: Any, gen: Optional[Symbol] = None) -> int:
    """Return the degree of a polynomial expression."""
    if gen is None:
        return sp.degree(expr)
    return sp.degree(expr, gen)


def coeff(expr: Any, x: Any, n: int = 1) -> Any:
    """Return the coefficient of ``x**n`` in *expr*."""
    if isinstance(expr, sp.Basic):
        return expr.coeff(x, n)
    return 0


def as_coefficients_dict(expr: Any) -> Dict[Any, Any]:
    """Return a dictionary mapping terms to their coefficients."""
    if isinstance(expr, sp.Basic):
        return expr.as_coefficients_dict()
    return {1: expr}

# ---------------------------------------------------------------------------
# Assumptions query
# ---------------------------------------------------------------------------

def ask(proposition: Any) -> Optional[bool]:
    """Query the assumptions system.

    Args:
        proposition: A SymPy ``Predicate`` applied to a symbol.

    Returns:
        ``True``, ``False``, or ``None`` (unknown).

    Examples:
        >>> x = symbols('x', positive=True)
        >>> ask(sp.Q.positive(x))
        True
    """
    return sp.ask(proposition)


Q = sp.Q  # Expose the predicate namespace

# ---------------------------------------------------------------------------
# Relational constructors
# ---------------------------------------------------------------------------

Eq = sp.Eq
Ne = sp.Ne
Lt = sp.Lt
Le = sp.Le
Gt = sp.Gt
Ge = sp.Ge

# ---------------------------------------------------------------------------
# Matrix support  (lightweight re-export)
# ---------------------------------------------------------------------------

Matrix = sp.Matrix
eye = sp.eye
zeros = sp.zeros
ones = sp.ones
diag = sp.diag

# ---------------------------------------------------------------------------
# Miscellaneous
# ---------------------------------------------------------------------------

def nsimplify(expr: Any, rational: bool = True, **kwargs) -> Any:
    """Convert floating-point numbers in *expr* to exact symbolic form.

    Examples:
        >>> nsimplify(0.333333333333)
        1/3
        >>> nsimplify(3.14159265359)
        pi
    """
    return sp.nsimplify(expr, rational=rational, **kwargs)


def simplify(expr: Any, **kwargs) -> Any:
    """General-purpose simplification (convenience re-export)."""
    return sp.simplify(expr, **kwargs)


def expand(expr: Any, **kwargs) -> Any:
    """Expand an expression (convenience re-export)."""
    return sp.expand(expr, **kwargs)


def factor(expr: Any, **kwargs) -> Any:
    """Factor a polynomial expression (convenience re-export)."""
    return sp.factor(expr, **kwargs)


def collect(expr: Any, syms: Any, **kwargs) -> Any:
    """Collect terms by powers of *syms* (convenience re-export)."""
    return sp.collect(expr, syms, **kwargs)


def cancel(expr: Any, **kwargs) -> Any:
    """Cancel common factors in a rational expression."""
    return sp.cancel(expr, **kwargs)


def apart(expr: Any, x: Optional[Any] = None, **kwargs) -> Any:
    """Partial fraction decomposition."""
    return sp.apart(expr, x, **kwargs)


def together(expr: Any, **kwargs) -> Any:
    """Combine fractions over a common denominator."""
    return sp.together(expr, **kwargs)


def trigsimp(expr: Any, **kwargs) -> Any:
    """Simplify trigonometric expressions."""
    return sp.trigsimp(expr, **kwargs)


def powsimp(expr: Any, **kwargs) -> Any:
    """Simplify expressions with powers."""
    return sp.powsimp(expr, **kwargs)


def radsimp(expr: Any, **kwargs) -> Any:
    """Rationalize the denominator."""
    return sp.radsimp(expr, **kwargs)


def ratsimp(expr: Any, **kwargs) -> Any:
    """Simplify rational expressions."""
    return sp.ratsimp(expr, **kwargs)

# ---------------------------------------------------------------------------
# __all__
# ---------------------------------------------------------------------------

__all__ = [
    # Core types
    "Symbol", "Function", "Integer", "Rational", "Float",
    "Dummy", "Wild", "Number", "S",

    # Constants
    "pi", "E", "I", "oo", "nan", "zoo",
    "GoldenRatio", "EulerGamma", "Catalan",

    # Symbol creation
    "symbols", "var", "numbered_symbols",

    # Elementary functions
    "sqrt", "cbrt", "root",
    "exp", "log", "ln", "LambertW",
    "sin", "cos", "tan", "cot", "sec", "csc",
    "asin", "acos", "atan", "atan2", "acot", "asec", "acsc",
    "sinh", "cosh", "tanh", "coth", "sech", "csch",
    "asinh", "acosh", "atanh", "acoth",
    "Abs", "sign", "floor", "ceiling", "frac",

    # Combinatorial
    "factorial", "binomial", "fibonacci", "lucas", "bell", "catalan", "stirling",

    # Special functions
    "gamma", "beta", "digamma", "polygamma",
    "erf", "erfc", "erfi", "Ei", "Si", "Ci",
    "besselj", "bessely", "besseli", "besselk",
    "hankel1", "hankel2", "airyai", "airybi",
    "legendre", "hermite", "laguerre", "chebyshevt", "chebyshevu",
    "zeta", "dirichlet_eta", "polylog", "lerchphi",

    # Piecewise / distributions
    "Piecewise", "Heaviside", "DiracDelta",
    "Min", "Max",

    # Predicates
    "is_symbol", "is_number", "is_polynomial", "is_rational_function",

    # Conversion
    "to_float", "to_complex", "to_int",
    "to_latex", "to_mathml", "to_python", "to_c", "to_fortran",

    # Pretty printing
    "pprint", "latex",

    # Evaluation
    "N", "evaluate", "nfloat",

    # Lambdify / codegen
    "lambdify", "autowrap",

    # Analysis
    "free_symbols", "count_ops", "degree", "coeff", "as_coefficients_dict",

    # Assumptions
    "ask", "Q",

    # Relations
    "Eq", "Ne", "Lt", "Le", "Gt", "Ge",

    # Matrix
    "Matrix", "eye", "zeros", "ones", "diag",

    # Simplification (convenience)
    "simplify", "expand", "factor", "collect", "cancel",
    "apart", "together", "trigsimp", "powsimp",
    "radsimp", "ratsimp", "nsimplify",
]
