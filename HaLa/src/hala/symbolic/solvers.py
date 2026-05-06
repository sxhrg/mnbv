"""
HaLa Symbolic Solvers Module

Production-quality equation solving powered by SymPy.

Provides:
  - Algebraic equation solving (single, systems, polynomial)
  - Transcendental equation solving
  - Inequality solving
  - ODE solving (symbolic, with initial/boundary conditions)
  - PDE solving
  - Recurrence relation solving
  - Diophantine equation solving
  - Root finding and analysis
"""

from __future__ import annotations

from typing import Any, Dict, List, Optional, Sequence, Set, Tuple, Union

import sympy as sp

# ---------------------------------------------------------------------------
# Algebraic equation solving
# ---------------------------------------------------------------------------

def solve(
    equations: Any,
    symbols: Optional[Any] = None,
    *,
    dict: bool = False,
    set: bool = False,
    check: bool = True,
    rational: bool = True,
    manual: bool = False,
    minimal: bool = False,
    particular: bool = False,
    quick: bool = False,
    cubics: bool = True,
    quartics: bool = True,
    quintics: bool = False,
    **kwargs,
) -> Any:
    """Solve algebraic equations.

    This is the primary general-purpose solver. It handles single equations,
    systems of equations, polynomial and transcendental equations.

    Args:
        equations: An equation (expression equal to zero), ``Eq`` object,
            or a list of such.
        symbols: Variable(s) to solve for. Auto-detected if omitted.
        dict: Return solutions as a list of dictionaries.
        set: Return solutions as ``(symbols, set_of_tuples)``.
        check: Verify solutions by substitution.
        rational: Use rational arithmetic internally.
        manual: Prefer manual (step-by-step) solving strategies.
        minimal: Return a minimal set of solutions.
        particular: Return a particular solution (not all).
        quick: Use faster but less thorough methods.
        cubics: Use cubic formula for degree-3 polynomials.
        quartics: Use quartic formula for degree-4 polynomials.
        quintics: Attempt quintic formula (rarely useful).

    Returns:
        Solutions in various formats depending on the input and flags.

    Examples:
        >>> from hala.symbolic.core import symbols, Eq, I
        >>> x = symbols('x')
        >>> solve(x**2 - 1, x)
        [-1, 1]
        >>> solve(x**2 + 1, x)
        [-I, I]
        >>> x, y = symbols('x y')
        >>> solve([x + y - 2, x - y], [x, y])
        {x: 1, y: 1}
        >>> solve(x**3 - 1, x)
        [1, -1/2 - sqrt(3)*I/2, -1/2 + sqrt(3)*I/2]
    """
    # Build kwargs carefully to avoid name collision with builtin 'dict'.
    solve_kwargs = {
        'dict': dict,
        'set': set,
        'check': check,
        'rational': rational,
        'manual': manual,
        'minimal': minimal,
        'particular': particular,
        'cubics': cubics,
        'quartics': quartics,
        'quintics': quintics,
    }
    if quick:
        # Modern SymPy only accepts `quick` together with `particular=True`.
        solve_kwargs['quick'] = True
        solve_kwargs['particular'] = True
    solve_kwargs.update(kwargs)
    return sp.solve(equations, symbols, **solve_kwargs)


def solveset(
    equation: Any,
    symbol: Optional[Any] = None,
    domain: Optional[Any] = None,
) -> Any:
    """Solve an equation and return the solution set.

    This is the modern SymPy solver interface that always returns a set-like
    object, making it more predictable than :func:`solve`.

    Args:
        equation: Equation (expression equal to zero).
        symbol: Variable to solve for.
        domain: Domain -- ``S.Reals``, ``S.Complexes``, ``S.Integers``, etc.
            Defaults to ``S.Complexes``.

    Returns:
        A SymPy set (``FiniteSet``, ``Interval``, ``Union``, ``ImageSet``, etc.).

    Examples:
        >>> from hala.symbolic.core import symbols, S, sin
        >>> x = symbols('x')
        >>> solveset(x**2 - 1, x)
        {-1, 1}
        >>> solveset(x**2 - 1, x, domain=S.Reals)
        {-1, 1}
        >>> solveset(sin(x), x, domain=S.Reals)  # doctest: +SKIP
        Union(ImageSet(Lambda(_n, 2*_n*pi), Integers), ...)
    """
    if domain is None:
        domain = sp.S.Complexes
    return sp.solveset(equation, symbol, domain=domain)


def linsolve(system: Any, *symbols) -> Any:
    """Solve a system of linear equations.

    Accepts equations, augmented matrices, or ``(A, b)`` pairs.

    Args:
        system: Linear system specification.
        *symbols: Variables to solve for.

    Returns:
        Solution set (a ``FiniteSet`` of tuples).

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x, y, z = symbols('x y z')
        >>> linsolve([x + y + z - 1, x + y + 2*z - 3], x, y, z)
        {(-y - 1, y, 2)}
    """
    return sp.linsolve(system, *symbols)


def nonlinsolve(system: Any, *symbols) -> Any:
    """Solve a system of nonlinear equations.

    Args:
        system: List of equations (expressions equal to zero).
        *symbols: Variables to solve for.

    Returns:
        Solution set.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x, y = symbols('x y')
        >>> nonlinsolve([x**2 + y**2 - 1, x - y], x, y)  # doctest: +SKIP
        {(-sqrt(2)/2, -sqrt(2)/2), (sqrt(2)/2, sqrt(2)/2)}
    """
    return sp.nonlinsolve(system, *symbols)

# ---------------------------------------------------------------------------
# Polynomial root finding
# ---------------------------------------------------------------------------

def roots(poly: Any, *gens, **kwargs) -> Dict:
    """Find the roots of a polynomial with their multiplicities.

    Args:
        poly: Polynomial expression.
        *gens: Generator variables.
        **kwargs: Forwarded to ``sympy.roots``.

    Returns:
        Dictionary ``{root: multiplicity}``.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> roots(x**3 - 1, x)
        {1: 1, -1/2 - sqrt(3)*I/2: 1, -1/2 + sqrt(3)*I/2: 1}
        >>> roots((x - 1)**2 * (x + 1), x)
        {1: 2, -1: 1}
    """
    return sp.roots(poly, *gens, **kwargs)


def real_roots(poly: Any, *gens, **kwargs) -> List:
    """Find the real roots of a polynomial.

    Args:
        poly: Polynomial expression.
        *gens: Generator variables.

    Returns:
        Sorted list of real roots.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> real_roots(x**3 - x, x)
        [-1, 0, 1]
    """
    return sp.real_roots(poly, *gens, **kwargs)


def nroots(poly: Any, n: int = 15, **kwargs) -> List:
    """Numerically compute all roots of a polynomial.

    Args:
        poly: Polynomial expression.
        n: Number of significant digits.

    Returns:
        List of numerical roots (as SymPy ``Float`` or ``Complex``).

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> nroots(x**5 - x - 1, n=10)  # doctest: +SKIP
        [1.167303978, ...]
    """
    return sp.nroots(poly, n=n, **kwargs)


def nsolve(
    equations: Any,
    symbols: Any,
    x0: Any,
    *,
    modules: Optional[List[str]] = None,
    **kwargs,
) -> Any:
    """Numerically solve equations using Newton's method.

    Args:
        equations: Equation(s) to solve.
        symbols: Variable(s).
        x0: Initial guess (scalar or list).
        modules: Numerical modules for evaluation.

    Returns:
        Numerical solution.

    Examples:
        >>> from hala.symbolic.core import symbols, cos
        >>> x = symbols('x')
        >>> nsolve(cos(x) - x, x, 1)  # doctest: +SKIP
        0.739085133215161
    """
    kw = dict(**kwargs)
    if modules is not None:
        kw['modules'] = modules
    return sp.nsolve(equations, symbols, x0, **kw)


def ground_roots(poly: Any, *gens, **kwargs) -> Dict:
    """Find roots that lie in the ground domain of the polynomial."""
    return sp.ground_roots(poly, *gens, **kwargs)


def nth_power_roots_poly(poly: Any, n: int, *gens, **kwargs) -> Any:
    """Compute the polynomial whose roots are the n-th powers of the
    roots of *poly*."""
    return sp.nth_power_roots_poly(poly, n, *gens, **kwargs)

# ---------------------------------------------------------------------------
# Inequality solving
# ---------------------------------------------------------------------------

def reduce_inequalities(
    inequalities: Any,
    symbols: Optional[Any] = None,
) -> Any:
    """Solve a system of inequalities.

    Args:
        inequalities: Inequality or list of inequalities.
        symbols: Variable(s).

    Returns:
        Simplified boolean expression representing the solution set.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> reduce_inequalities(x**2 - 1 < 0, x)
        (-1 < x) & (x < 1)
        >>> reduce_inequalities([x > 0, x < 5], x)
        (0 < x) & (x < 5)
    """
    return sp.reduce_inequalities(inequalities, symbols)


def solve_univariate_inequality(
    inequality: Any,
    gen: Any,
    *,
    relational: bool = True,
    domain: Any = None,
) -> Any:
    """Solve a single-variable inequality.

    Args:
        inequality: The inequality.
        gen: The variable.
        relational: If ``True``, return a relational; otherwise a set.
        domain: Domain (default: reals).

    Returns:
        Solution set or relational expression.
    """
    kw: Dict[str, Any] = {'relational': relational}
    if domain is not None:
        kw['domain'] = domain
    return sp.solve_univariate_inequality(inequality, gen, **kw)


def solve_poly_inequality(poly: Any, rel: str) -> List:
    """Solve a polynomial inequality.

    Args:
        poly: A SymPy ``Poly`` object.
        rel: Relation string: ``'>'``, ``'>='``, ``'<'``, ``'<='``, ``'=='``, ``'!='``.

    Returns:
        List of interval solutions.
    """
    return sp.solve_poly_inequality(poly, rel)


def solve_rational_inequalities(eqs: Any) -> Any:
    """Solve a system of rational inequalities."""
    return sp.solve_rational_inequalities(eqs)

# ---------------------------------------------------------------------------
# ODE solving
# ---------------------------------------------------------------------------

def dsolve(
    eq: Any,
    func: Optional[Any] = None,
    *,
    hint: str = 'default',
    ics: Optional[Dict] = None,
    simplify: bool = True,
    **kwargs,
) -> Any:
    """Solve an ordinary differential equation (ODE).

    Args:
        eq: The ODE (as an ``Eq`` or expression equal to zero).
        func: The unknown function, e.g. ``f(x)``.
        hint: Solving method hint. Use ``'default'`` for automatic selection,
            or specify e.g. ``'separable'``, ``'1st_linear'``,
            ``'nth_linear_constant_coeff_undetermined_coefficients'``, etc.
        ics: Initial/boundary conditions as a dictionary, e.g.
            ``{f(0): 1, f(x).diff(x).subs(x, 0): 0}``.
        simplify: Simplify the result.

    Returns:
        Solution as an ``Eq`` object.

    Examples:
        >>> from hala.symbolic.core import symbols, Function, exp
        >>> x = symbols('x')
        >>> f = Function('f')
        >>> dsolve(f(x).diff(x) + f(x), f(x))
        Eq(f(x), C1*exp(-x))
        >>> dsolve(f(x).diff(x) + f(x), f(x), ics={f(0): 1})
        Eq(f(x), exp(-x))
        >>> dsolve(f(x).diff(x, 2) + f(x), f(x))
        Eq(f(x), C1*sin(x) + C2*cos(x))
    """
    kw: Dict[str, Any] = {'hint': hint, 'simplify': simplify}
    kw.update(kwargs)
    if ics is not None:
        kw['ics'] = ics
    return sp.dsolve(eq, func, **kw)


def dsolve_system(
    eqs: List[Any],
    funcs: Optional[List[Any]] = None,
    t: Optional[Any] = None,
    ics: Optional[Dict] = None,
    **kwargs,
) -> Any:
    """Solve a system of ODEs.

    Args:
        eqs: List of ODE equations.
        funcs: List of unknown functions.
        t: Independent variable.
        ics: Initial conditions.

    Returns:
        List of solution equations.

    Examples:
        >>> from hala.symbolic.core import symbols, Function
        >>> t = symbols('t')
        >>> x, y = Function('x'), Function('y')
        >>> eqs = [x(t).diff(t) - y(t), y(t).diff(t) + x(t)]
        >>> dsolve_system(eqs, [x(t), y(t)], t)  # doctest: +SKIP
    """
    kw = dict(**kwargs)
    if ics is not None:
        kw['ics'] = ics
    return sp.dsolve(eqs, funcs, **kw)


def classify_ode(eq: Any, func: Optional[Any] = None, **kwargs) -> Tuple:
    """Classify an ODE by its type and applicable solving methods.

    Args:
        eq: The ODE.
        func: The unknown function.

    Returns:
        Tuple of applicable hint strings.

    Examples:
        >>> from hala.symbolic.core import symbols, Function
        >>> x = symbols('x')
        >>> f = Function('f')
        >>> classify_ode(f(x).diff(x) + f(x))
        ('separable', '1st_exact', '1st_linear', ...)
    """
    return sp.classify_ode(eq, func, **kwargs)


def checkodesol(eq: Any, sol: Any, **kwargs) -> Tuple[bool, Any]:
    """Verify an ODE solution by substitution.

    Args:
        eq: The ODE.
        sol: The proposed solution (``Eq`` object).

    Returns:
        ``(is_correct, residual)``
    """
    return sp.checkodesol(eq, sol, **kwargs)


def constantsimp(expr: Any, constants: Any) -> Any:
    """Simplify arbitrary constants in an ODE solution."""
    return sp.constantsimp(expr, constants)

# ---------------------------------------------------------------------------
# PDE solving
# ---------------------------------------------------------------------------

def pdsolve(
    eq: Any,
    func: Optional[Any] = None,
    *,
    hint: str = 'default',
    **kwargs,
) -> Any:
    """Solve a partial differential equation (PDE).

    Args:
        eq: The PDE.
        func: The unknown function.
        hint: Solving method hint.

    Returns:
        Solution.

    Examples:
        >>> from hala.symbolic.core import symbols, Function
        >>> x, y = symbols('x y')
        >>> f = Function('f')
        >>> pdsolve(f(x, y).diff(x) - f(x, y).diff(y))  # doctest: +SKIP
    """
    return sp.pdsolve(eq, func, hint=hint, **kwargs)


def classify_pde(eq: Any, func: Optional[Any] = None, **kwargs) -> Tuple:
    """Classify a PDE by type."""
    return sp.classify_pde(eq, func, **kwargs)


def checkpdesol(eq: Any, sol: Any, **kwargs) -> Tuple[bool, Any]:
    """Verify a PDE solution."""
    return sp.checkpdesol(eq, sol, **kwargs)

# ---------------------------------------------------------------------------
# Recurrence relations
# ---------------------------------------------------------------------------

def rsolve(
    eq: Any,
    func: Any,
    init: Optional[Dict] = None,
) -> Any:
    """Solve a linear recurrence relation (difference equation).

    Args:
        eq: Recurrence equation.
        func: Unknown sequence function.
        init: Initial conditions, e.g. ``{f(0): 0, f(1): 1}``.

    Returns:
        Closed-form expression for the general term.

    Examples:
        >>> from hala.symbolic.core import symbols, Function
        >>> n = symbols('n', integer=True)
        >>> f = Function('f')
        >>> # Fibonacci: f(n) = f(n-1) + f(n-2)
        >>> rsolve(f(n) - f(n-1) - f(n-2), f(n), {f(0): 0, f(1): 1})  # doctest: +SKIP
        (sqrt(5)/5)*(1/2 + sqrt(5)/2)**n - (sqrt(5)/5)*(1/2 - sqrt(5)/2)**n
    """
    return sp.rsolve(eq, func, init)


def rsolve_poly(coeffs: List, f: Any, n: Any, **kwargs) -> Any:
    """Solve a recurrence with polynomial coefficients."""
    return sp.rsolve_poly(coeffs, f, n, **kwargs)


def rsolve_ratio(coeffs: List, f: Any, n: Any, **kwargs) -> Any:
    """Solve a recurrence with rational coefficients."""
    return sp.rsolve_ratio(coeffs, f, n, **kwargs)


def rsolve_hyper(coeffs: List, f: Any, n: Any, **kwargs) -> Any:
    """Solve a recurrence with hypergeometric solutions."""
    return sp.rsolve_hyper(coeffs, f, n, **kwargs)

# ---------------------------------------------------------------------------
# Diophantine equations
# ---------------------------------------------------------------------------

def diophantine(eq: Any, param: Optional[Any] = None, **kwargs) -> Any:
    """Solve a Diophantine equation (integer solutions).

    Args:
        eq: Polynomial equation with integer coefficients.
        param: Parameter symbol for parametric solutions.

    Returns:
        Set of integer solutions (possibly parametric).

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x, y = symbols('x y', integer=True)
        >>> diophantine(2*x + 3*y - 5)  # doctest: +SKIP
        {(3*t_0 - 5, -2*t_0 + 5)}
    """
    kw = dict(**kwargs)
    if param is not None:
        kw['param'] = param
    return sp.diophantine(eq, **kw)

# ---------------------------------------------------------------------------
# Solution verification
# ---------------------------------------------------------------------------

def checksol(eq: Any, sol: Dict, **kwargs) -> Optional[bool]:
    """Verify whether a solution satisfies an equation.

    Args:
        eq: Equation (expression equal to zero).
        sol: Solution dictionary ``{symbol: value}``.

    Returns:
        ``True``, ``False``, or ``None`` (indeterminate).

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> checksol(x**2 - 1, {x: 1})
        True
    """
    return sp.checksol(eq, sol, **kwargs)

# ---------------------------------------------------------------------------
# Equation / relation constructors
# ---------------------------------------------------------------------------

def Eq(lhs: Any, rhs: Any = 0) -> Any:
    """Create an equality relation.

    Args:
        lhs: Left-hand side.
        rhs: Right-hand side (default 0).

    Returns:
        SymPy ``Equality`` object.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> Eq(x**2, 1)
        Eq(x**2, 1)
    """
    return sp.Eq(lhs, rhs)


def Ne(lhs: Any, rhs: Any) -> Any:
    """Create a not-equal relation."""
    return sp.Ne(lhs, rhs)


def Lt(lhs: Any, rhs: Any) -> Any:
    """Create a less-than relation."""
    return sp.Lt(lhs, rhs)


def Le(lhs: Any, rhs: Any) -> Any:
    """Create a less-than-or-equal relation."""
    return sp.Le(lhs, rhs)


def Gt(lhs: Any, rhs: Any) -> Any:
    """Create a greater-than relation."""
    return sp.Gt(lhs, rhs)


def Ge(lhs: Any, rhs: Any) -> Any:
    """Create a greater-than-or-equal relation."""
    return sp.Ge(lhs, rhs)

# ---------------------------------------------------------------------------
# Convenience: system analysis
# ---------------------------------------------------------------------------

def is_consistent(system: List[Any], symbols: List[Any]) -> bool:
    """Check if a system of equations is consistent (has at least one solution).

    Args:
        system: List of equations.
        symbols: Variables.

    Returns:
        ``True`` if the system has at least one solution.
    """
    try:
        sol = sp.solve(system, symbols)
        return bool(sol)
    except Exception:
        return False


def count_solutions(eq: Any, symbol: Any, domain: Any = None) -> Any:
    """Count the number of solutions of an equation in a domain.

    Args:
        eq: Equation.
        symbol: Variable.
        domain: Domain (default: complexes).

    Returns:
        Number of solutions (may be ``oo`` for infinite).
    """
    sol_set = solveset(eq, symbol, domain)
    if hasattr(sol_set, '__len__'):
        return len(sol_set)
    if sol_set.is_FiniteSet:
        return len(sol_set)
    return sp.oo


def solve_decomposition(eq: Any, symbol: Any, domain: Any = None) -> Any:
    """Solve by decomposing the equation into simpler parts.

    Uses ``solveset`` with decomposition strategy.
    """
    if domain is None:
        domain = sp.S.Reals
    return sp.solveset(eq, symbol, domain=domain)

# ---------------------------------------------------------------------------
# Matrix equation solving
# ---------------------------------------------------------------------------

def solve_linear_system(matrix: Any, *symbols) -> Optional[Dict]:
    """Solve a linear system given as an augmented matrix.

    Args:
        matrix: Augmented matrix ``[A | b]``.
        *symbols: Variables.

    Returns:
        Solution dictionary, or ``None`` if inconsistent.
    """
    return sp.solve_linear_system(matrix, *symbols)


def solve_linear_system_LU(matrix: Any, symbols: List) -> Dict:
    """Solve a linear system using LU decomposition."""
    return sp.solve_linear_system_LU(matrix, symbols)

# ---------------------------------------------------------------------------
# Optimization helpers (symbolic)
# ---------------------------------------------------------------------------

def critical_points(expr: Any, variables: List[Any]) -> List[Dict]:
    """Find critical points of a function (where gradient = 0).

    Args:
        expr: Scalar function.
        variables: List of variables.

    Returns:
        List of solution dictionaries.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x, y = symbols('x y')
        >>> critical_points(x**2 + y**2 - 2*x - 4*y, [x, y])
        [{x: 1, y: 2}]
    """
    grad = [sp.diff(expr, v) for v in variables]
    return sp.solve(grad, variables, dict=True)


def classify_critical_point(expr: Any, variables: List[Any], point: Dict) -> str:
    """Classify a critical point using the second derivative test.

    Args:
        expr: Scalar function.
        variables: Variables.
        point: Critical point as a dictionary.

    Returns:
        One of ``'minimum'``, ``'maximum'``, ``'saddle'``, or ``'inconclusive'``.
    """
    H = sp.hessian(expr, variables)
    H_at_point = H.subs(point)

    n = len(variables)
    if n == 1:
        val = H_at_point[0, 0]
        if val > 0:
            return 'minimum'
        elif val < 0:
            return 'maximum'
        else:
            return 'inconclusive'

    # Multi-variable: check eigenvalues of the Hessian
    eigenvalues = H_at_point.eigenvals()
    signs = set()
    for ev, _ in eigenvalues.items():
        ev_val = sp.N(ev)
        if ev_val > 0:
            signs.add('pos')
        elif ev_val < 0:
            signs.add('neg')
        else:
            return 'inconclusive'

    if signs == {'pos'}:
        return 'minimum'
    elif signs == {'neg'}:
        return 'maximum'
    else:
        return 'saddle'


def lagrange_multipliers(
    objective: Any,
    constraints: List[Any],
    variables: List[Any],
) -> List[Dict]:
    """Solve a constrained optimization problem using Lagrange multipliers.

    Args:
        objective: Function to optimize.
        constraints: List of constraint expressions (each = 0).
        variables: Decision variables.

    Returns:
        List of solution dictionaries (including multiplier values).

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x, y = symbols('x y')
        >>> lagrange_multipliers(x*y, [x**2 + y**2 - 1], [x, y])  # doctest: +SKIP
    """
    lambdas = [sp.Dummy(f'lambda_{i}') for i in range(len(constraints))]
    L = objective - sum(lam * g for lam, g in zip(lambdas, constraints))

    all_vars = list(variables) + lambdas
    grad_L = [sp.diff(L, v) for v in all_vars]

    return sp.solve(grad_L, all_vars, dict=True)

# ---------------------------------------------------------------------------
# __all__
# ---------------------------------------------------------------------------

__all__ = [
    # General solving
    "solve", "solveset", "linsolve", "nonlinsolve",

    # Polynomial roots
    "roots", "real_roots", "nroots", "nsolve",
    "ground_roots", "nth_power_roots_poly",

    # Inequalities
    "reduce_inequalities",
    "solve_univariate_inequality",
    "solve_poly_inequality",
    "solve_rational_inequalities",

    # ODE
    "dsolve", "dsolve_system",
    "classify_ode", "checkodesol", "constantsimp",

    # PDE
    "pdsolve", "classify_pde", "checkpdesol",

    # Recurrence
    "rsolve", "rsolve_poly", "rsolve_ratio", "rsolve_hyper",

    # Diophantine
    "diophantine",

    # Verification
    "checksol",

    # Relations
    "Eq", "Ne", "Lt", "Le", "Gt", "Ge",

    # System analysis
    "is_consistent", "count_solutions", "solve_decomposition",

    # Matrix equations
    "solve_linear_system", "solve_linear_system_LU",

    # Optimization
    "critical_points", "classify_critical_point", "lagrange_multipliers",
]
