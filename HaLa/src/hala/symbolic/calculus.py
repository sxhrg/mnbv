"""
HaLa Symbolic Calculus Module

Production-quality calculus operations powered by SymPy.

Provides:
  - Differentiation (partial, higher-order, implicit)
  - Integration (definite, indefinite, improper, multivariable)
  - Limits (one-sided, at infinity)
  - Series expansion (Taylor, Laurent, Fourier, formal power series)
  - Summation and products (finite, infinite, symbolic)
  - Vector calculus (gradient, divergence, curl, Laplacian)
  - Integral transforms (Fourier, Laplace, Mellin, Z-transform)
"""

from __future__ import annotations

from typing import Any, Dict, List, Optional, Sequence, Tuple, Union

import sympy as sp

# ---------------------------------------------------------------------------
# Differentiation
# ---------------------------------------------------------------------------

def diff(expr: Any, *symbols_and_orders, **kwargs) -> Any:
    """Compute the derivative of an expression.

    Supports partial derivatives, higher-order derivatives, and mixed
    partial derivatives.

    Args:
        expr: Symbolic expression to differentiate.
        *symbols_and_orders: Variable(s) and optional order(s).
            - ``diff(f, x)`` -- first derivative w.r.t. *x*.
            - ``diff(f, x, 2)`` -- second derivative w.r.t. *x*.
            - ``diff(f, x, y)`` -- mixed partial d^2f/dxdy.
            - ``diff(f, x, 2, y, 3)`` -- d^5f / dx^2 dy^3.

    Returns:
        The derivative expression.

    Examples:
        >>> from hala.symbolic.core import symbols, sin, cos
        >>> x, y = symbols('x y')
        >>> diff(x**3, x)
        3*x**2
        >>> diff(x**3, x, 2)
        6*x
        >>> diff(sin(x)*cos(y), x, y)
        -sin(x)*sin(y)
    """
    return sp.diff(expr, *symbols_and_orders, **kwargs)


def Derivative(expr: Any, *symbols_and_orders) -> Any:
    """Create an unevaluated derivative object.

    Useful for representing derivatives symbolically without computing them.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> d = Derivative(x**3, x)
        >>> d.doit()
        3*x**2
    """
    return sp.Derivative(expr, *symbols_and_orders)


def idiff(eq: Any, y: Any, x: Any, n: int = 1) -> Any:
    """Implicit differentiation.

    Given an implicit equation ``eq(x, y) = 0``, compute ``dy/dx``
    (or higher-order derivatives).

    Args:
        eq: Implicit equation (expression equal to zero).
        y: Dependent variable.
        x: Independent variable.
        n: Order of the derivative.

    Returns:
        The implicit derivative ``d^n y / dx^n``.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x, y = symbols('x y')
        >>> idiff(x**2 + y**2 - 1, y, x)
        -x/y
    """
    return sp.idiff(eq, y, x, n)

# ---------------------------------------------------------------------------
# Vector calculus
# ---------------------------------------------------------------------------

def gradient(expr: Any, variables: List[Any]) -> List[Any]:
    """Compute the gradient of a scalar field.

    Args:
        expr: Scalar function.
        variables: List of coordinate variables.

    Returns:
        Gradient vector as a list.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x, y, z = symbols('x y z')
        >>> gradient(x**2 + y**2 + z**2, [x, y, z])
        [2*x, 2*y, 2*z]
    """
    return [sp.diff(expr, var) for var in variables]


def jacobian(exprs: List[Any], variables: List[Any]) -> Any:
    """Compute the Jacobian matrix.

    Args:
        exprs: List of functions (vector field components).
        variables: List of variables.

    Returns:
        SymPy ``Matrix`` -- the Jacobian.

    Examples:
        >>> from hala.symbolic.core import symbols, sin
        >>> x, y = symbols('x y')
        >>> jacobian([x**2*y, 5*x + sin(y)], [x, y])
        Matrix([[2*x*y, x**2], [5, cos(y)]])
    """
    return sp.Matrix(exprs).jacobian(variables)


def hessian(expr: Any, variables: List[Any]) -> Any:
    """Compute the Hessian matrix of a scalar function.

    Args:
        expr: Scalar function.
        variables: List of variables.

    Returns:
        SymPy ``Matrix`` -- the Hessian.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x, y = symbols('x y')
        >>> hessian(x**3 + y**3 - 3*x*y, [x, y])
        Matrix([[6*x, -3], [-3, 6*y]])
    """
    return sp.hessian(expr, variables)


def divergence(field: List[Any], variables: List[Any]) -> Any:
    """Compute the divergence of a vector field.

    Args:
        field: Vector field components ``[F_1, F_2, ...]``.
        variables: Coordinate variables ``[x_1, x_2, ...]``.

    Returns:
        Scalar divergence expression.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x, y, z = symbols('x y z')
        >>> divergence([x**2, y**2, z**2], [x, y, z])
        2*x + 2*y + 2*z
    """
    if len(field) != len(variables):
        raise ValueError("field and variables must have the same length")
    return sum(sp.diff(f, var) for f, var in zip(field, variables))


def curl(field: List[Any], variables: List[Any]) -> List[Any]:
    """Compute the curl of a 3D vector field.

    Args:
        field: ``[F_x, F_y, F_z]``
        variables: ``[x, y, z]``

    Returns:
        Curl vector ``[dFz/dy - dFy/dz, dFx/dz - dFz/dx, dFy/dx - dFx/dy]``.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x, y, z = symbols('x y z')
        >>> curl([y*z, x*z, x*y], [x, y, z])
        [0, 0, 0]
    """
    if len(field) != 3 or len(variables) != 3:
        raise ValueError("curl requires exactly 3 components and 3 variables")
    Fx, Fy, Fz = field
    x, y, z = variables
    return [
        sp.diff(Fz, y) - sp.diff(Fy, z),
        sp.diff(Fx, z) - sp.diff(Fz, x),
        sp.diff(Fy, x) - sp.diff(Fx, y),
    ]


def laplacian(expr: Any, variables: List[Any]) -> Any:
    """Compute the Laplacian of a scalar field.

    Args:
        expr: Scalar function.
        variables: Coordinate variables.

    Returns:
        Laplacian expression (sum of second partial derivatives).

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x, y, z = symbols('x y z')
        >>> laplacian(x**2 + y**2 + z**2, [x, y, z])
        6
    """
    return sum(sp.diff(expr, var, 2) for var in variables)


def directional_derivative(expr: Any, direction: List[Any], variables: List[Any]) -> Any:
    """Compute the directional derivative of a scalar field.

    Args:
        expr: Scalar function.
        direction: Direction vector (not necessarily unit).
        variables: Coordinate variables.

    Returns:
        The directional derivative (dot product of gradient and direction).
    """
    grad = gradient(expr, variables)
    return sum(g * d for g, d in zip(grad, direction))

# ---------------------------------------------------------------------------
# Integration
# ---------------------------------------------------------------------------

def integrate(expr: Any, *args, **kwargs) -> Any:
    """Compute an integral (definite or indefinite).

    Args:
        expr: Integrand expression.
        *args: Integration variable(s) and optional limits.
            - ``integrate(f, x)`` -- indefinite integral w.r.t. *x*.
            - ``integrate(f, (x, a, b))`` -- definite integral from *a* to *b*.
            - ``integrate(f, (x, a, b), (y, c, d))`` -- iterated integral.

    Returns:
        The integral result.

    Examples:
        >>> from hala.symbolic.core import symbols, exp, oo, pi
        >>> x = symbols('x')
        >>> integrate(x**2, x)
        x**3/3
        >>> integrate(x**2, (x, 0, 1))
        1/3
        >>> integrate(exp(-x**2), (x, -oo, oo))
        sqrt(pi)
    """
    return sp.integrate(expr, *args, **kwargs)


def Integral(expr: Any, *args) -> Any:
    """Create an unevaluated integral object.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> I = Integral(x**2, x)
        >>> I.doit()
        x**3/3
    """
    return sp.Integral(expr, *args)


def line_integrate(field: Any, curve: Any, parameter: Any, limits: Tuple) -> Any:
    """Compute a line integral of a scalar field along a curve.

    Args:
        field: Scalar field expression.
        curve: Parametric curve (SymPy ``Curve`` object).
        parameter: Curve parameter.
        limits: ``(t, a, b)`` parameter range.

    Returns:
        The line integral value.
    """
    return sp.line_integrate(field, curve, parameter, limits)


def numerical_integrate(expr: Any, var: Any, a: Any, b: Any, *, method: str = 'quad') -> float:
    """Numerically evaluate a definite integral.

    Uses adaptive quadrature via ``mpmath``.

    Args:
        expr: Integrand.
        var: Integration variable.
        a: Lower limit.
        b: Upper limit.
        method: Quadrature method (``'quad'``, ``'gauss_legendre'``).

    Returns:
        Numerical value as a float.

    Examples:
        >>> from hala.symbolic.core import symbols, exp
        >>> x = symbols('x')
        >>> numerical_integrate(exp(-x**2), x, -10, 10)  # doctest: +SKIP
        1.7724538509055159
    """
    from sympy import lambdify as _lambdify
    import mpmath
    f = _lambdify(var, expr, modules=['mpmath'])
    result = mpmath.quad(f, [float(a), float(b)])
    return float(result)

# ---------------------------------------------------------------------------
# Limits
# ---------------------------------------------------------------------------

def limit(expr: Any, x: Any, x0: Any, dir: str = '+') -> Any:
    """Compute the limit of an expression.

    Args:
        expr: Expression.
        x: Variable.
        x0: Point to approach (can be ``oo``, ``-oo``).
        dir: Direction -- ``'+'`` (right), ``'-'`` (left), ``'+-'`` (two-sided).

    Returns:
        The limit value.

    Examples:
        >>> from hala.symbolic.core import symbols, sin, oo, E
        >>> x = symbols('x')
        >>> limit(sin(x)/x, x, 0)
        1
        >>> limit(1/x, x, 0, '+')
        oo
        >>> limit(1/x, x, 0, '-')
        -oo
        >>> limit((1 + 1/x)**x, x, oo)
        E
    """
    return sp.limit(expr, x, x0, dir=dir)


def Limit(expr: Any, x: Any, x0: Any, dir: str = '+') -> Any:
    """Create an unevaluated limit object.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> L = Limit(1/x, x, 0, '+')
        >>> L.doit()
        oo
    """
    return sp.Limit(expr, x, x0, dir=dir)

# ---------------------------------------------------------------------------
# Series expansion
# ---------------------------------------------------------------------------

def series(
    expr: Any,
    x: Optional[Any] = None,
    x0: Any = 0,
    n: int = 6,
    dir: str = '+',
) -> Any:
    """Taylor/Laurent series expansion.

    Args:
        expr: Expression to expand.
        x: Expansion variable.
        x0: Expansion point.
        n: Number of terms (order of the remainder ``O(...)``).
        dir: Expansion direction.

    Returns:
        Series expansion with ``O(...)`` remainder term.

    Examples:
        >>> from hala.symbolic.core import symbols, exp, sin
        >>> x = symbols('x')
        >>> series(exp(x), x, 0, 5)
        1 + x + x**2/2 + x**3/6 + x**4/24 + O(x**5)
        >>> series(sin(x), x, 0, 7)
        x - x**3/6 + x**5/120 + O(x**7)
    """
    return sp.series(expr, x, x0, n, dir=dir)


def taylor(expr: Any, x: Any, x0: Any = 0, n: int = 6) -> Any:
    """Taylor polynomial (series expansion without the ``O(...)`` term).

    Args:
        expr: Expression.
        x: Expansion variable.
        x0: Expansion point.
        n: Number of terms.

    Returns:
        Taylor polynomial.

    Examples:
        >>> from hala.symbolic.core import symbols, exp
        >>> x = symbols('x')
        >>> taylor(exp(x), x, 0, 5)
        1 + x + x**2/2 + x**3/6 + x**4/24
    """
    return sp.series(expr, x, x0, n).removeO()


def fps(expr: Any, x: Optional[Any] = None) -> Any:
    """Compute a formal power series representation.

    Args:
        expr: Expression.
        x: Series variable.

    Returns:
        A SymPy ``FormalPowerSeries`` object.

    Examples:
        >>> from hala.symbolic.core import symbols, sin
        >>> x = symbols('x')
        >>> fps(sin(x), x)  # doctest: +SKIP
        FormalPowerSeries(sin(x), x, ...)
    """
    return sp.fps(expr, x)


def fourier_series(expr: Any, limits: Tuple, n: int = 3) -> Any:
    """Compute a truncated Fourier series.

    Args:
        expr: Periodic function.
        limits: ``(x, start, end)`` -- one period.
        n: Number of terms to keep.

    Returns:
        Truncated Fourier series.

    Examples:
        >>> from hala.symbolic.core import symbols, pi
        >>> x = symbols('x')
        >>> fourier_series(x, (x, -pi, pi), 3)  # doctest: +SKIP
        2*sin(x) - sin(2*x) + 2*sin(3*x)/3
    """
    return sp.fourier_series(expr, limits).truncate(n)


def residue(expr: Any, x: Any, x0: Any) -> Any:
    """Compute the residue of an expression at a pole.

    Args:
        expr: Meromorphic function.
        x: Variable.
        x0: Location of the pole.

    Returns:
        The residue.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> residue(1/x, x, 0)
        1
        >>> residue(1/x**2, x, 0)
        0
    """
    return sp.residue(expr, x, x0)

# ---------------------------------------------------------------------------
# Summation and products
# ---------------------------------------------------------------------------

def summation(expr: Any, *args, **kwargs) -> Any:
    """Compute a symbolic sum.

    Args:
        expr: General term.
        *args: Summation variable and limits ``(i, a, b)``.

    Returns:
        The sum (closed form if possible, otherwise unevaluated).

    Examples:
        >>> from hala.symbolic.core import symbols, oo, pi
        >>> i, n = symbols('i n')
        >>> summation(i, (i, 1, n))
        n*(n + 1)/2
        >>> summation(i**2, (i, 1, n))
        n*(n + 1)*(2*n + 1)/6
        >>> summation(1/i**2, (i, 1, oo))
        pi**2/6
    """
    return sp.summation(expr, *args, **kwargs)


def Sum(expr: Any, *args) -> Any:
    """Create an unevaluated sum object.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> i, n = symbols('i n')
        >>> s = Sum(i**2, (i, 1, n))
        >>> s.doit()
        n*(n + 1)*(2*n + 1)/6
    """
    return sp.Sum(expr, *args)


def product(expr: Any, *args, **kwargs) -> Any:
    """Compute a symbolic product.

    Args:
        expr: General factor.
        *args: Product variable and limits ``(i, a, b)``.

    Returns:
        The product.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> i, n = symbols('i n')
        >>> product(i, (i, 1, n))
        factorial(n)
    """
    return sp.product(expr, *args, **kwargs)


def Product(expr: Any, *args) -> Any:
    """Create an unevaluated product object."""
    return sp.Product(expr, *args)


def euler_maclaurin(expr: Any, limits: Tuple, n: int = 0, m: int = 0) -> Any:
    """Euler-Maclaurin summation formula approximation.

    Approximates a sum by an integral plus correction terms.

    Args:
        expr: General term.
        limits: ``(i, a, b)`` summation range.
        n: Number of Euler-Maclaurin correction terms.
        m: Number of extra terms for the remainder.

    Returns:
        Tuple of ``(integral_approximation, remainder_bound)``.
    """
    s = sp.Sum(expr, limits)
    return s.euler_maclaurin(n=n, m=m)

# ---------------------------------------------------------------------------
# Integral transforms
# ---------------------------------------------------------------------------

def fourier_transform(expr: Any, x: Any, k: Any, **kwargs) -> Any:
    """Compute the Fourier transform.

    Uses the convention: F(k) = integral f(x) * exp(-2*pi*I*k*x) dx.

    Args:
        expr: Time/space-domain expression.
        x: Original variable.
        k: Transform variable.

    Returns:
        The Fourier transform.
    """
    return sp.fourier_transform(expr, x, k, **kwargs)


def inverse_fourier_transform(expr: Any, k: Any, x: Any, **kwargs) -> Any:
    """Compute the inverse Fourier transform."""
    return sp.inverse_fourier_transform(expr, k, x, **kwargs)


def laplace_transform(expr: Any, t: Any, s: Any, **kwargs) -> Any:
    """Compute the Laplace transform.

    Args:
        expr: Time-domain expression.
        t: Time variable.
        s: Complex frequency variable.

    Returns:
        Tuple ``(F(s), convergence_plane, condition)`` or just ``F(s)``
        depending on kwargs.

    Examples:
        >>> from hala.symbolic.core import symbols, exp
        >>> t, s = symbols('t s')
        >>> laplace_transform(exp(-t), t, s)  # doctest: +SKIP
        (1/(s + 1), 0, True)
    """
    return sp.laplace_transform(expr, t, s, **kwargs)


def inverse_laplace_transform(expr: Any, s: Any, t: Any, **kwargs) -> Any:
    """Compute the inverse Laplace transform.

    Args:
        expr: Frequency-domain expression.
        s: Complex frequency variable.
        t: Time variable.

    Returns:
        Time-domain expression.
    """
    return sp.inverse_laplace_transform(expr, s, t, **kwargs)


def mellin_transform(expr: Any, x: Any, s: Any, **kwargs) -> Any:
    """Compute the Mellin transform."""
    return sp.mellin_transform(expr, x, s, **kwargs)


def inverse_mellin_transform(expr: Any, s: Any, x: Any, strip: Tuple, **kwargs) -> Any:
    """Compute the inverse Mellin transform."""
    return sp.inverse_mellin_transform(expr, s, x, strip, **kwargs)


def sine_transform(expr: Any, x: Any, k: Any, **kwargs) -> Any:
    """Compute the sine transform."""
    return sp.sine_transform(expr, x, k, **kwargs)


def inverse_sine_transform(expr: Any, k: Any, x: Any, **kwargs) -> Any:
    """Compute the inverse sine transform."""
    return sp.inverse_sine_transform(expr, k, x, **kwargs)


def cosine_transform(expr: Any, x: Any, k: Any, **kwargs) -> Any:
    """Compute the cosine transform."""
    return sp.cosine_transform(expr, x, k, **kwargs)


def inverse_cosine_transform(expr: Any, k: Any, x: Any, **kwargs) -> Any:
    """Compute the inverse cosine transform."""
    return sp.inverse_cosine_transform(expr, k, x, **kwargs)


def hankel_transform(expr: Any, r: Any, k: Any, nu: Any, **kwargs) -> Any:
    """Compute the Hankel transform."""
    return sp.hankel_transform(expr, r, k, nu, **kwargs)


def inverse_hankel_transform(expr: Any, k: Any, r: Any, nu: Any, **kwargs) -> Any:
    """Compute the inverse Hankel transform."""
    return sp.inverse_hankel_transform(expr, k, r, nu, **kwargs)

# ---------------------------------------------------------------------------
# Continuous fractions
# ---------------------------------------------------------------------------

def continued_fraction(expr: Any) -> List[Any]:
    """Compute the continued fraction representation of a rational number.

    Examples:
        >>> from hala.symbolic.core import Rational
        >>> continued_fraction(Rational(355, 113))
        [3, 7, 16, 11]
    """
    return sp.continued_fraction(expr)


def continued_fraction_convergents(cf: List[Any]) -> List[Any]:
    """Compute the convergents of a continued fraction."""
    return list(sp.continued_fraction_convergents(cf))


def continued_fraction_reduce(cf: List[Any]) -> Any:
    """Reduce a continued fraction to a rational number."""
    return sp.continued_fraction_reduce(cf)

# ---------------------------------------------------------------------------
# Differential geometry helpers
# ---------------------------------------------------------------------------

def arc_length(expr: Any, x: Any, a: Any, b: Any) -> Any:
    """Compute the arc length of a curve y = f(x) from a to b.

    Uses the formula: L = integral sqrt(1 + (dy/dx)^2) dx.

    Args:
        expr: Function y = f(x).
        x: Variable.
        a: Start point.
        b: End point.

    Returns:
        Arc length (symbolic or unevaluated integral).

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> arc_length(x**2, x, 0, 1)  # doctest: +SKIP
    """
    dydx = sp.diff(expr, x)
    integrand = sp.sqrt(1 + dydx**2)
    return sp.integrate(integrand, (x, a, b))


def curvature(expr: Any, x: Any) -> Any:
    """Compute the curvature of a plane curve y = f(x).

    Uses the formula: kappa = |y''| / (1 + y'^2)^(3/2).

    Args:
        expr: Function y = f(x).
        x: Variable.

    Returns:
        Curvature expression.
    """
    yp = sp.diff(expr, x)
    ypp = sp.diff(expr, x, 2)
    return sp.Abs(ypp) / (1 + yp**2)**sp.Rational(3, 2)


def surface_area_revolution(expr: Any, x: Any, a: Any, b: Any, axis: str = 'x') -> Any:
    """Surface area of revolution of y = f(x) around an axis.

    Args:
        expr: Function y = f(x).
        x: Variable.
        a: Start.
        b: End.
        axis: ``'x'`` or ``'y'``.

    Returns:
        Surface area expression.
    """
    dydx = sp.diff(expr, x)
    ds = sp.sqrt(1 + dydx**2)
    if axis == 'x':
        integrand = 2 * sp.pi * expr * ds
    else:
        integrand = 2 * sp.pi * x * ds
    return sp.integrate(integrand, (x, a, b))


def volume_revolution(expr: Any, x: Any, a: Any, b: Any, axis: str = 'x') -> Any:
    """Volume of revolution of y = f(x) around an axis (disk method).

    Args:
        expr: Function y = f(x).
        x: Variable.
        a: Start.
        b: End.
        axis: ``'x'`` or ``'y'``.

    Returns:
        Volume expression.
    """
    if axis == 'x':
        integrand = sp.pi * expr**2
    else:
        integrand = 2 * sp.pi * x * expr
    return sp.integrate(integrand, (x, a, b))

# ---------------------------------------------------------------------------
# Convenience: O notation
# ---------------------------------------------------------------------------

def O(expr: Any, *args) -> Any:
    """Create a big-O order term.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> O(x**3)
        O(x**3)
    """
    return sp.O(expr, *args)

# ---------------------------------------------------------------------------
# __all__
# ---------------------------------------------------------------------------

__all__ = [
    # Differentiation
    "diff", "Derivative", "idiff",

    # Vector calculus
    "gradient", "jacobian", "hessian",
    "divergence", "curl", "laplacian",
    "directional_derivative",

    # Integration
    "integrate", "Integral",
    "line_integrate", "numerical_integrate",

    # Limits
    "limit", "Limit",

    # Series
    "series", "taylor", "fps",
    "fourier_series", "residue",

    # Summation / products
    "summation", "Sum",
    "product", "Product",
    "euler_maclaurin",

    # Integral transforms
    "fourier_transform", "inverse_fourier_transform",
    "laplace_transform", "inverse_laplace_transform",
    "mellin_transform", "inverse_mellin_transform",
    "sine_transform", "inverse_sine_transform",
    "cosine_transform", "inverse_cosine_transform",
    "hankel_transform", "inverse_hankel_transform",

    # Continued fractions
    "continued_fraction",
    "continued_fraction_convergents",
    "continued_fraction_reduce",

    # Differential geometry
    "arc_length", "curvature",
    "surface_area_revolution", "volume_revolution",

    # O notation
    "O",
]
