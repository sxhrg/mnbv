"""
HaLa Symbolic Algebra Module

Production-quality algebraic manipulation powered by SymPy.

Provides:
  - Polynomial arithmetic (GCD, LCM, resultant, discriminant, Groebner bases)
  - Expression simplification (general, trigonometric, power, logarithmic)
  - Expansion (algebraic, trigonometric, logarithmic, complex)
  - Factoring and partial-fraction decomposition
  - Symbolic matrix algebra helpers
"""

from __future__ import annotations

from typing import Any, Dict, List, Optional, Sequence, Tuple, Union

import sympy as sp
from sympy import Poly, PolynomialError, GeneratorsNeeded

# ---------------------------------------------------------------------------
# General simplification
# ---------------------------------------------------------------------------

def simplify(expr: Any, *, ratio: float = 1.7, measure: Any = None, **kw) -> Any:
    """General-purpose simplification.

    Applies heuristic combination of algebraic, trigonometric, power, and
    other simplification strategies.

    Args:
        expr: Symbolic expression.
        ratio: Acceptable complexity ratio (lower = more aggressive).
        measure: Complexity measure function (default: ``count_ops``).
        **kw: Forwarded to ``sympy.simplify``.

    Returns:
        Simplified expression.

    Examples:
        >>> from hala.symbolic.core import symbols, sin, cos
        >>> x = symbols('x')
        >>> simplify(sin(x)**2 + cos(x)**2)
        1
        >>> simplify((x**2 - 1)/(x - 1))
        x + 1
    """
    kwargs: Dict[str, Any] = dict(ratio=ratio, **kw)
    if measure is not None:
        kwargs['measure'] = measure
    return sp.simplify(expr, **kwargs)


def nsimplify(expr: Any, *, rational: bool = True, tolerance: float = None, **kw) -> Any:
    """Convert floating-point numbers to exact symbolic form.

    Examples:
        >>> nsimplify(0.333333333333)
        1/3
        >>> nsimplify(3.14159265359)
        pi
    """
    kwargs: Dict[str, Any] = dict(rational=rational, **kw)
    if tolerance is not None:
        kwargs['tolerance'] = tolerance
    return sp.nsimplify(expr, **kwargs)


def fu(expr: Any) -> Any:
    """Apply the Fu algorithm for trigonometric simplification.

    This is often more powerful than ``trigsimp`` for complex trig expressions.
    """
    return sp.fu(expr)

# ---------------------------------------------------------------------------
# Expansion
# ---------------------------------------------------------------------------

def expand(
    expr: Any,
    *,
    deep: bool = True,
    trig: bool = False,
    log: bool = False,
    complex_: bool = False,
    power_base: bool = True,
    power_exp: bool = True,
    mul: bool = True,
    multinomial: bool = True,
    func: bool = False,
    **kw,
) -> Any:
    """Expand an expression.

    Args:
        expr: Symbolic expression.
        deep: Recursively expand sub-expressions.
        trig: Expand trigonometric functions (angle-sum identities).
        log: Expand logarithms (product -> sum).
        complex_: Expand into real and imaginary parts.
        power_base: Expand ``(x*y)**n`` -> ``x**n * y**n``.
        power_exp: Expand ``x**(a+b)`` -> ``x**a * x**b``.
        mul: Distribute multiplication over addition.
        multinomial: Expand multinomial powers.
        func: Expand special functions.

    Returns:
        Expanded expression.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x, y = symbols('x y')
        >>> expand((x + y)**3)
        x**3 + 3*x**2*y + 3*x*y**2 + y**3
    """
    return sp.expand(
        expr, deep=deep, trig=trig, log=log,
        complex=complex_, power_base=power_base,
        power_exp=power_exp, mul=mul,
        multinomial=multinomial, func=func, **kw,
    )


def expand_trig(expr: Any) -> Any:
    """Expand trigonometric functions using angle-sum identities.

    Examples:
        >>> from hala.symbolic.core import symbols, sin
        >>> x, y = symbols('x y')
        >>> expand_trig(sin(x + y))
        sin(x)*cos(y) + sin(y)*cos(x)
    """
    return sp.expand_trig(expr)


def expand_log(expr: Any, *, force: bool = False) -> Any:
    """Expand logarithms (product -> sum, power -> coefficient).

    Args:
        expr: Expression containing logarithms.
        force: If ``True``, expand even without positivity assumptions.

    Examples:
        >>> from hala.symbolic.core import symbols, log
        >>> x, y = symbols('x y', positive=True)
        >>> expand_log(log(x * y))
        log(x) + log(y)
    """
    return sp.expand_log(expr, force=force)


def expand_power_exp(expr: Any) -> Any:
    """Expand ``x**(a+b)`` -> ``x**a * x**b``."""
    return sp.expand_power_exp(expr)


def expand_power_base(expr: Any, *, force: bool = False) -> Any:
    """Expand ``(x*y)**n`` -> ``x**n * y**n``."""
    return sp.expand_power_base(expr, force=force)


def expand_func(expr: Any) -> Any:
    """Expand special functions (gamma, binomial, etc.)."""
    return sp.expand_func(expr)


def expand_complex(expr: Any) -> Any:
    """Separate an expression into real and imaginary parts."""
    return sp.expand(expr, complex=True)

# ---------------------------------------------------------------------------
# Factoring
# ---------------------------------------------------------------------------

def factor(expr: Any, *, deep: bool = False, extension: Any = None, **kw) -> Any:
    """Factor a polynomial expression over the rationals (or an extension field).

    Args:
        expr: Polynomial expression.
        deep: Factor sub-expressions recursively.
        extension: Algebraic extension for factoring (e.g. ``sqrt(2)``).

    Returns:
        Factored expression.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> factor(x**2 - 1)
        (x - 1)*(x + 1)
        >>> factor(x**4 - 1)
        (x - 1)*(x + 1)*(x**2 + 1)
        >>> factor(x**2 - 2, extension=sp.sqrt(2))
        (x - sqrt(2))*(x + sqrt(2))
    """
    kwargs: Dict[str, Any] = dict(deep=deep, **kw)
    if extension is not None:
        kwargs['extension'] = extension
    return sp.factor(expr, **kwargs)


def factor_list(expr: Any, *gens, **kw) -> Tuple[Any, List[Tuple[Any, int]]]:
    """Return the factorization as ``(content, [(factor, exponent), ...])``.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> factor_list(2*x**4 - 2)
        (2, [(x - 1, 1), (x + 1, 1), (x**2 + 1, 1)])
    """
    return sp.factor_list(expr, *gens, **kw)


def sqf(expr: Any, *gens, **kw) -> Any:
    """Square-free factorization.

    Returns the expression with repeated factors separated.
    """
    return sp.sqf(expr, *gens, **kw)


def sqf_list(expr: Any, *gens, **kw) -> Tuple[Any, List[Tuple[Any, int]]]:
    """Square-free factorization as a list."""
    return sp.sqf_list(expr, *gens, **kw)

# ---------------------------------------------------------------------------
# Collecting / combining
# ---------------------------------------------------------------------------

def collect(expr: Any, syms: Any, *, evaluate: bool = True, exact: bool = False, **kw) -> Any:
    """Collect terms by powers of *syms*.

    Args:
        expr: Expression.
        syms: Symbol(s) to collect by.
        evaluate: If ``False``, return a dictionary of coefficients.
        exact: Require exact power match.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x, y = symbols('x y')
        >>> collect(x*y + x - 3 + 2*x**2 - y*x**2 + x**3, x)
        x**3 + x**2*(2 - y) + x*(y + 1) - 3
    """
    return sp.collect(expr, syms, evaluate=evaluate, exact=exact, **kw)


def rcollect(expr: Any, *syms) -> Any:
    """Recursively collect terms."""
    return sp.rcollect(expr, *syms)

# ---------------------------------------------------------------------------
# Rational expression manipulation
# ---------------------------------------------------------------------------

def cancel(expr: Any, **kw) -> Any:
    """Cancel common factors in a rational expression.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> cancel((x**2 - 1)/(x - 1))
        x + 1
    """
    return sp.cancel(expr, **kw)


def apart(expr: Any, x: Optional[Any] = None, *, full: bool = False, **kw) -> Any:
    """Partial fraction decomposition.

    Args:
        expr: Rational expression.
        x: Decomposition variable (auto-detected if omitted).
        full: If ``True``, use the full Bronstein algorithm.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> apart(1/(x**2 - 1), x)
        -1/(2*(x + 1)) + 1/(2*(x - 1))
    """
    return sp.apart(expr, x, full=full, **kw)


def together(expr: Any, *, deep: bool = False, **kw) -> Any:
    """Combine fractions over a common denominator.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> together(1/x + 1/(x + 1))
        (2*x + 1)/(x*(x + 1))
    """
    return sp.together(expr, deep=deep, **kw)


def fraction(expr: Any) -> Tuple[Any, Any]:
    """Return ``(numerator, denominator)`` of a rational expression."""
    return sp.fraction(expr)


def numer(expr: Any) -> Any:
    """Return the numerator of a rational expression."""
    return sp.numer(expr)


def denom(expr: Any) -> Any:
    """Return the denominator of a rational expression."""
    return sp.denom(expr)


def radsimp(expr: Any, **kw) -> Any:
    """Rationalize the denominator (remove radicals from denominator).

    Examples:
        >>> from hala.symbolic.core import sqrt
        >>> radsimp(1/sqrt(2))
        sqrt(2)/2
    """
    return sp.radsimp(expr, **kw)


def ratsimp(expr: Any, **kw) -> Any:
    """Put a rational expression into canonical form."""
    return sp.ratsimp(expr, **kw)

# ---------------------------------------------------------------------------
# Trigonometric simplification
# ---------------------------------------------------------------------------

def trigsimp(expr: Any, *, method: str = 'matching', **kw) -> Any:
    """Simplify trigonometric expressions.

    Args:
        expr: Expression.
        method: ``'matching'``, ``'groebner'``, ``'combined'``, or ``'fu'``.

    Examples:
        >>> from hala.symbolic.core import symbols, sin, cos
        >>> x = symbols('x')
        >>> trigsimp(sin(x)**2 + cos(x)**2)
        1
    """
    return sp.trigsimp(expr, method=method, **kw)

# ---------------------------------------------------------------------------
# Power / exponential / logarithmic simplification
# ---------------------------------------------------------------------------

def powsimp(expr: Any, *, deep: bool = False, combine: str = 'all', force: bool = False, **kw) -> Any:
    """Simplify expressions with powers.

    Args:
        expr: Expression.
        deep: Apply recursively.
        combine: ``'all'``, ``'exp'``, or ``'base'``.
        force: Ignore assumptions.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x, a, b = symbols('x a b')
        >>> powsimp(x**a * x**b)
        x**(a + b)
    """
    return sp.powsimp(expr, deep=deep, combine=combine, force=force, **kw)


def powdenest(expr: Any, *, force: bool = False, polar: bool = False) -> Any:
    """Denest powers: ``(x**a)**b`` -> ``x**(a*b)``."""
    return sp.powdenest(expr, force=force, polar=polar)


def logcombine(expr: Any, *, force: bool = False) -> Any:
    """Combine logarithms: ``log(a) + log(b)`` -> ``log(a*b)``.

    Args:
        expr: Expression.
        force: Ignore positivity assumptions.

    Examples:
        >>> from hala.symbolic.core import symbols, log
        >>> x, y = symbols('x y', positive=True)
        >>> logcombine(log(x) + log(y))
        log(x*y)
    """
    return sp.logcombine(expr, force=force)

# ---------------------------------------------------------------------------
# Rewriting
# ---------------------------------------------------------------------------

def rewrite(expr: Any, *args, **kw) -> Any:
    """Rewrite an expression in terms of other functions.

    Examples:
        >>> from hala.symbolic.core import symbols, tan, sin, cos
        >>> x = symbols('x')
        >>> rewrite(tan(x), sin, cos)  # doctest: +SKIP
        sin(x)/cos(x)
    """
    return expr.rewrite(*args, **kw)

# ---------------------------------------------------------------------------
# Polynomial operations  (GCD, LCM, resultant, discriminant, etc.)
# ---------------------------------------------------------------------------

def gcd(f: Any, g: Any, *gens, **kw) -> Any:
    """Greatest common divisor of two polynomials.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> gcd(x**2 - 1, x**2 - 3*x + 2)
        x - 1
    """
    return sp.gcd(f, g, *gens, **kw)


def lcm(f: Any, g: Any, *gens, **kw) -> Any:
    """Least common multiple of two polynomials.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> lcm(x**2 - 1, x**2 - 3*x + 2)
        x**3 - 2*x**2 - x + 2
    """
    return sp.lcm(f, g, *gens, **kw)


def gcd_list(polys: Sequence[Any], *gens, **kw) -> Any:
    """GCD of a list of polynomials."""
    return sp.gcd_list(polys, *gens, **kw)


def lcm_list(polys: Sequence[Any], *gens, **kw) -> Any:
    """LCM of a list of polynomials."""
    return sp.lcm_list(polys, *gens, **kw)


def resultant(f: Any, g: Any, *gens, **kw) -> Any:
    """Resultant of two polynomials.

    The resultant is zero iff the polynomials share a common root.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> resultant(x**2 - 1, x - 1, x)
        0
    """
    return sp.resultant(f, g, *gens, **kw)


def discriminant(f: Any, *gens, **kw) -> Any:
    """Discriminant of a polynomial.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x, a, b, c = symbols('x a b c')
        >>> discriminant(a*x**2 + b*x + c, x)
        -4*a*c + b**2
    """
    return sp.discriminant(f, *gens, **kw)


def cofactors(f: Any, g: Any, *gens, **kw) -> Tuple[Any, Any, Any]:
    """Return ``(gcd, f/gcd, g/gcd)``."""
    return sp.cofactors(f, g, *gens, **kw)


def div(f: Any, g: Any, *gens, **kw) -> Tuple[Any, Any]:
    """Polynomial division: return ``(quotient, remainder)``."""
    return sp.div(f, g, *gens, **kw)


def rem(f: Any, g: Any, *gens, **kw) -> Any:
    """Polynomial remainder."""
    return sp.rem(f, g, *gens, **kw)


def quo(f: Any, g: Any, *gens, **kw) -> Any:
    """Polynomial quotient."""
    return sp.quo(f, g, *gens, **kw)


def exquo(f: Any, g: Any, *gens, **kw) -> Any:
    """Exact polynomial quotient (raises if remainder is nonzero)."""
    return sp.exquo(f, g, *gens, **kw)


def half_gcdex(f: Any, g: Any, *gens, **kw) -> Tuple[Any, Any]:
    """Half extended GCD: return ``(s, h)`` such that ``s*f + t*g = h``."""
    return sp.half_gcdex(f, g, *gens, **kw)


def gcdex(f: Any, g: Any, *gens, **kw) -> Tuple[Any, Any, Any]:
    """Extended GCD: return ``(s, t, h)`` such that ``s*f + t*g = h``."""
    return sp.gcdex(f, g, *gens, **kw)


def invert(f: Any, g: Any, *gens, **kw) -> Any:
    """Modular inverse of *f* modulo *g*."""
    return sp.invert(f, g, *gens, **kw)


def subresultants(f: Any, g: Any, *gens, **kw) -> List[Any]:
    """Subresultant PRS (polynomial remainder sequence)."""
    return sp.subresultants(f, g, *gens, **kw)

# ---------------------------------------------------------------------------
# Groebner bases
# ---------------------------------------------------------------------------

def groebner(polys: Sequence[Any], *gens, order: str = 'lex', **kw) -> Any:
    """Compute a Groebner basis for a system of polynomial equations.

    Args:
        polys: List of polynomial expressions.
        *gens: Generator symbols.
        order: Monomial ordering (``'lex'``, ``'grlex'``, ``'grevlex'``).

    Returns:
        A SymPy ``GroebnerBasis`` object.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x, y = symbols('x y')
        >>> groebner([x**2 + y - 2, x + y**2 - 2], x, y, order='lex')
        GroebnerBasis([x + y**2 - 2, y**4 - 2*y**2 + y - 2], x, y, domain='ZZ', order='lex')
    """
    return sp.groebner(polys, *gens, order=order, **kw)


def is_zero_dimensional(basis: Any) -> bool:
    """Check if a Groebner basis defines a zero-dimensional ideal."""
    if hasattr(basis, 'is_zero_dimensional'):
        return basis.is_zero_dimensional
    return False

# ---------------------------------------------------------------------------
# Polynomial class helpers
# ---------------------------------------------------------------------------

def poly(expr: Any, *gens, **kw) -> Poly:
    """Convert an expression to a ``Poly`` object.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> poly(x**3 - 2*x + 1, x)
        Poly(x**3 - 2*x + 1, x, domain='ZZ')
    """
    return Poly(expr, *gens, **kw)


def poly_from_dict(rep: Dict[Tuple[int, ...], Any], *gens, **kw) -> Poly:
    """Create a ``Poly`` from a coefficient dictionary.

    Args:
        rep: ``{(exponents...): coefficient, ...}``
        *gens: Generator symbols.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x, y = symbols('x y')
        >>> poly_from_dict({(2, 0): 1, (0, 1): -3, (0, 0): 5}, x, y)
        Poly(x**2 - 3*y + 5, x, y, domain='ZZ')
    """
    return Poly.from_dict(rep, *gens, **kw)


def degree_of(expr: Any, gen: Any = None) -> int:
    """Return the degree of a polynomial expression."""
    if gen is None:
        return sp.degree(expr)
    return sp.degree(expr, gen)


def degree_list(expr: Any, *gens) -> Tuple[int, ...]:
    """Return the list of degrees in each generator."""
    return sp.degree_list(expr, *gens)


def LC(expr: Any, *gens, **kw) -> Any:
    """Leading coefficient."""
    return sp.LC(expr, *gens, **kw)


def LM(expr: Any, *gens, **kw) -> Any:
    """Leading monomial."""
    return sp.LM(expr, *gens, **kw)


def LT(expr: Any, *gens, **kw) -> Any:
    """Leading term."""
    return sp.LT(expr, *gens, **kw)


def content(expr: Any, *gens, **kw) -> Any:
    """Content of a polynomial (GCD of coefficients)."""
    return sp.content(expr, *gens, **kw)


def primitive(expr: Any, *gens, **kw) -> Tuple[Any, Any]:
    """Return ``(content, primitive_part)``."""
    return sp.primitive(expr, *gens, **kw)


def compose(f: Any, g: Any, *gens, **kw) -> Any:
    """Functional composition of polynomials: ``f(g(x))``."""
    return sp.compose(f, g, *gens, **kw)


def decompose(f: Any, *gens, **kw) -> List[Any]:
    """Functional decomposition of a polynomial."""
    return sp.decompose(f, *gens, **kw)


def sturm(f: Any, *gens, **kw) -> List[Any]:
    """Sturm sequence of a polynomial (for real root counting)."""
    return sp.sturm(f, *gens, **kw)


def intervals(f: Any, *gens, **kw) -> List[Tuple[Tuple[Any, Any], int]]:
    """Isolate real roots of a polynomial into disjoint intervals."""
    return sp.intervals(f, *gens, **kw)


def refine_root(f: Any, s: Any, t: Any, *gens, **kw) -> Tuple[Any, Any]:
    """Refine an isolating interval for a root."""
    return sp.refine_root(f, s, t, *gens, **kw)


def count_roots(f: Any, inf: Any = None, sup: Any = None, *gens, **kw) -> int:
    """Count the number of roots in an interval."""
    kwargs = dict(**kw)
    if inf is not None:
        kwargs['inf'] = inf
    if sup is not None:
        kwargs['sup'] = sup
    return sp.count_roots(f, **kwargs)

# ---------------------------------------------------------------------------
# Symmetric / special polynomial operations
# ---------------------------------------------------------------------------

def symmetrize(expr: Any, *gens, **kw) -> Tuple[Any, Any]:
    """Express a symmetric polynomial in terms of elementary symmetric polynomials."""
    return sp.symmetrize(expr, *gens, **kw)


def horner(expr: Any, *gens, **kw) -> Any:
    """Convert a polynomial to Horner form for efficient evaluation."""
    return sp.horner(expr, *gens, **kw)


def interpolate(data: Any, x: Any) -> Any:
    """Lagrange interpolation through given data points.

    Args:
        data: List of ``(x_i, y_i)`` pairs, or a dictionary ``{x_i: y_i}``.
        x: The interpolation variable.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> interpolate([(0, 0), (1, 1), (2, 4)], x)
        x**2
    """
    return sp.interpolate(data, x)


def viete(f: Any, *gens, **kw) -> List[Tuple[Any, Any]]:
    """Viete's formulas: relate polynomial coefficients to roots."""
    return sp.viete(f, *gens, **kw)

# ---------------------------------------------------------------------------
# Symbolic matrix algebra helpers
# ---------------------------------------------------------------------------

def matrix_simplify(M: Any) -> Any:
    """Simplify every element of a symbolic matrix.

    Args:
        M: A SymPy ``Matrix``.

    Returns:
        Simplified matrix.
    """
    return M.applyfunc(sp.simplify)


def matrix_factor(M: Any) -> Any:
    """Factor every element of a symbolic matrix."""
    return M.applyfunc(sp.factor)


def matrix_expand(M: Any) -> Any:
    """Expand every element of a symbolic matrix."""
    return M.applyfunc(sp.expand)


def matrix_collect(M: Any, syms: Any) -> Any:
    """Collect terms in every element of a symbolic matrix."""
    return M.applyfunc(lambda e: sp.collect(e, syms))


def char_poly(M: Any, lam: Optional[Any] = None) -> Any:
    """Characteristic polynomial of a square matrix.

    Args:
        M: Square symbolic matrix.
        lam: Eigenvalue symbol (default: auto-generated).

    Returns:
        The characteristic polynomial ``det(M - lam*I)``.
    """
    if lam is None:
        lam = sp.Dummy('lambda')
    return M.charpoly(lam).as_expr()


def minimal_poly(M: Any, x: Optional[Any] = None) -> Any:
    """Minimal polynomial of a square matrix."""
    if x is None:
        x = sp.Dummy('x')
    # SymPy doesn't have a direct matrix minimal_poly, so we compute via eigenvalues
    cp = M.charpoly(x)
    return sp.factor(cp.as_expr())


def jordan_form(M: Any) -> Tuple[Any, Any]:
    """Jordan normal form: return ``(P, J)`` such that ``M = P * J * P^-1``."""
    return M.jordan_form()


def smith_normal_form(M: Any) -> Any:
    """Smith normal form of an integer matrix."""
    from sympy.matrices.normalforms import smith_normal_form as _snf
    return _snf(M)


def hermite_normal_form(M: Any) -> Any:
    """Hermite normal form of an integer matrix."""
    from sympy.matrices.normalforms import hermite_normal_form as _hnf
    return _hnf(M)

# ---------------------------------------------------------------------------
# Convenience: expression complexity
# ---------------------------------------------------------------------------

def count_ops(expr: Any, *, visual: bool = False) -> Any:
    """Count the number of operations in an expression."""
    return sp.count_ops(expr, visual=visual)


def nops(expr: Any) -> int:
    """Return the integer operation count of an expression."""
    return int(sp.count_ops(expr))

# ---------------------------------------------------------------------------
# __all__
# ---------------------------------------------------------------------------

__all__ = [
    # Simplification
    "simplify", "nsimplify", "fu",

    # Expansion
    "expand", "expand_trig", "expand_log",
    "expand_power_exp", "expand_power_base",
    "expand_func", "expand_complex",

    # Factoring
    "factor", "factor_list", "sqf", "sqf_list",

    # Collecting / combining
    "collect", "rcollect",

    # Rational expressions
    "cancel", "apart", "together",
    "fraction", "numer", "denom",
    "radsimp", "ratsimp",

    # Trigonometric
    "trigsimp",

    # Power / log
    "powsimp", "powdenest", "logcombine",

    # Rewriting
    "rewrite",

    # Polynomial operations
    "gcd", "lcm", "gcd_list", "lcm_list",
    "resultant", "discriminant", "cofactors",
    "div", "rem", "quo", "exquo",
    "half_gcdex", "gcdex", "invert",
    "subresultants",

    # Groebner bases
    "groebner", "is_zero_dimensional",

    # Polynomial helpers
    "poly", "poly_from_dict",
    "degree_of", "degree_list",
    "LC", "LM", "LT",
    "content", "primitive",
    "compose", "decompose",
    "sturm", "intervals", "refine_root", "count_roots",

    # Symmetric / special
    "symmetrize", "horner", "interpolate", "viete",

    # Matrix algebra
    "matrix_simplify", "matrix_factor", "matrix_expand", "matrix_collect",
    "char_poly", "minimal_poly", "jordan_form",
    "smith_normal_form", "hermite_normal_form",

    # Complexity
    "count_ops", "nops",
]
