"""
HaLa Symbolic Computation Module

Provides two layers of symbolic computation:

1. **Pure-Python engine** (no external dependencies):
   Imported from ``expression.py``, ``algebra_pure.py``, ``calculus_pure.py``,
   ``solvers_pure.py``. These provide a lightweight expression tree with
   basic differentiation, simplification, and equation solving.

2. **SymPy-powered engine** (requires ``sympy``):
   Imported from ``core.py``, ``algebra.py``, ``calculus.py``, ``solvers.py``,
   ``expr_ops.py``, ``matrix_integration.py``. These provide production-quality
   symbolic computation with full CAS capabilities.

The SymPy layer is preferred when ``sympy`` is available. The pure layer
serves as a fallback and educational reference.

Usage::

    # SymPy-powered (recommended)
    from hala.symbolic import core, algebra, calculus, solvers

    # Pure-Python (no dependencies)
    from hala.symbolic import expression, algebra_pure, calculus_pure, solvers_pure
"""

# ============================================================================
# Pure-Python expression engine (always available, no dependencies)
# ============================================================================

from hala.symbolic.expression import (
    # Base class
    Expr as PureExpr,

    # Symbols and constants
    Symbol as PureSymbol,
    symbols as pure_symbols,
    Integer as PureInteger,
    Rational as PureRational,
    Float as PureFloat,
    Constant as PureConstant,
    NamedConstant,

    # Named constants
    pi as pure_pi,
    e as pure_e,
    E as pure_E,
    oo as pure_oo,
    I as pure_I,

    # Binary operations
    Add as PureAdd,
    Sub as PureSub,
    Mul as PureMul,
    Div as PureDiv,
    Pow as PurePow,

    # Unary operations
    Neg as PureNeg,

    # Function classes
    Sin as PureSin,
    Cos as PureCos,
    Tan as PureTan,
    Exp as PureExp,
    Ln as PureLn,
    Log as PureLog,
    Digamma as PureDigamma,
    Sqrt as PureSqrt,
    Abs as PureAbs,
    Sinh as PureSinh,
    Cosh as PureCosh,
    Tanh as PureTanh,
    Asin as PureAsin,
    Acos as PureAcos,
    Atan as PureAtan,
)

# Pure-Python algebra
from hala.symbolic.algebra_pure import (
    simplify as pure_simplify,
    expand as pure_expand,
    factor as pure_factor,
    collect as pure_collect,
    cancel as pure_cancel,
    apart as pure_apart,
    together as pure_together,
    powsimp as pure_powsimp,
    trigsimp as pure_trigsimp,
    logcombine as pure_logcombine,
    expand_trig as pure_expand_trig,
    expand_log as pure_expand_log,
)

# Pure-Python calculus
from hala.symbolic.calculus_pure import (
    diff as pure_diff,
    gradient as pure_gradient,
    jacobian as pure_jacobian,
    hessian as pure_hessian,
    divergence as pure_divergence,
    curl as pure_curl,
    laplacian as pure_laplacian,
    taylor as pure_taylor,
    series as pure_series,
    BigO,
    Derivative as PureDerivative,
    limit as pure_limit,
    Limit as PureLimit,
    summation as pure_summation,
    product as pure_product,
    Sum as PureSum,
    Product as PureProduct,
    Factorial,
    integrate as pure_integrate,
    Integral as PureIntegral,
)

# Pure-Python solvers
from hala.symbolic.solvers_pure import (
    solve as pure_solve,
    roots as pure_roots,
    real_roots as pure_real_roots,
    Polynomial,
    expr_to_polynomial,
    ComplexNumber,
    Eq as PureEq,
)


# ============================================================================
# SymPy-powered engine (production quality)
# ============================================================================

_HALA_SYMBOLIC_SYMPY_IMPORT_ERROR = None
_HALA_SYMBOLIC_NUMPY_IMPORT_ERROR = None

try:
    # --- Core: symbols, constants, elementary functions ---
    from hala.symbolic.core import (
        Symbol, Function, Integer, Rational, Float,
        Dummy, Wild, Number, S,
        pi, E, I, oo, nan, zoo,
        GoldenRatio, EulerGamma, Catalan,
        symbols, var, numbered_symbols,
        sqrt, cbrt, root,
        exp, log, ln, LambertW,
        sin, cos, tan, cot, sec, csc,
        asin, acos, atan, atan2, acot, asec, acsc,
        sinh, cosh, tanh, coth, sech, csch,
        asinh, acosh, atanh, acoth,
        Abs, sign, floor, ceiling, frac,
        factorial, binomial, fibonacci, lucas, bell, catalan, stirling,
        gamma, beta, digamma, polygamma,
        erf, erfc, erfi, Ei, Si, Ci,
        besselj, bessely, besseli, besselk,
        hankel1, hankel2, airyai, airybi,
        legendre, hermite, laguerre, chebyshevt, chebyshevu,
        zeta, dirichlet_eta, polylog, lerchphi,
        Piecewise, Heaviside, DiracDelta,
        Min, Max,
        is_symbol, is_number, is_polynomial, is_rational_function,
        to_float, to_complex, to_int,
        to_latex, to_mathml, to_python, to_c, to_fortran,
        pprint, latex,
        N, evaluate, nfloat,
        lambdify, autowrap,
        free_symbols, count_ops, degree, coeff, as_coefficients_dict,
        ask, Q,
        Eq, Ne, Lt, Le, Gt, Ge,
        Matrix, eye, zeros, ones, diag,
        simplify, expand, factor, collect, cancel,
        apart, together, trigsimp, powsimp,
        radsimp, ratsimp, nsimplify,
    )

    from hala.symbolic.algebra import (
        fu,
        expand_trig, expand_log,
        expand_power_exp, expand_power_base,
        expand_func, expand_complex,
        factor_list, sqf, sqf_list,
        rcollect,
        fraction, numer, denom,
        powdenest, logcombine,
        rewrite,
        gcd, lcm, gcd_list, lcm_list,
        resultant, discriminant, cofactors,
        div, rem, quo, exquo,
        half_gcdex, gcdex, invert,
        subresultants,
        groebner, is_zero_dimensional,
        poly, poly_from_dict,
        degree_of, degree_list,
        LC, LM, LT,
        content, primitive,
        compose, decompose,
        sturm, intervals, refine_root, count_roots,
        symmetrize, horner, interpolate, viete,
        matrix_simplify, matrix_factor, matrix_expand, matrix_collect,
        char_poly, minimal_poly, jordan_form,
        smith_normal_form, hermite_normal_form,
        nops,
    )

    from hala.symbolic.calculus import (
        diff, Derivative, idiff,
        gradient, jacobian, hessian,
        divergence, curl, laplacian,
        directional_derivative,
        integrate, Integral,
        line_integrate, numerical_integrate,
        limit, Limit,
        series, taylor, fps,
        fourier_series, residue,
        summation, Sum,
        product, Product,
        euler_maclaurin,
        fourier_transform, inverse_fourier_transform,
        laplace_transform, inverse_laplace_transform,
        mellin_transform, inverse_mellin_transform,
        sine_transform, inverse_sine_transform,
        cosine_transform, inverse_cosine_transform,
        hankel_transform, inverse_hankel_transform,
        continued_fraction,
        continued_fraction_convergents,
        continued_fraction_reduce,
        arc_length, curvature,
        surface_area_revolution, volume_revolution,
        O,
    )

    from hala.symbolic.solvers import (
        solve, solveset, linsolve, nonlinsolve,
        roots, real_roots, nroots, nsolve,
        ground_roots, nth_power_roots_poly,
        reduce_inequalities,
        solve_univariate_inequality,
        solve_poly_inequality,
        solve_rational_inequalities,
        dsolve, dsolve_system,
        classify_ode, checkodesol, constantsimp,
        pdsolve, classify_pde, checkpdesol,
        rsolve, rsolve_poly, rsolve_ratio, rsolve_hyper,
        diophantine,
        checksol,
        is_consistent, count_solutions, solve_decomposition,
        solve_linear_system, solve_linear_system_LU,
        critical_points, classify_critical_point, lagrange_multipliers,
    )

    from hala.symbolic.expr_ops import (
        preorder_traversal, postorder_traversal,
        tree, depth, count_nodes,
        atoms,
        has, find,
        subs, replace, xreplace, conditional_subs,
        match, matches, wild, match_all,
        RewriteRule, RuleSet,
        cse,
        equals, structural_eq, is_simpler, complexity,
        as_numer_denom, as_real_imag, as_base_exp,
        as_coeff_mul, as_coeff_add,
        as_ordered_terms, as_ordered_factors,
        as_powers_dict,
        UnevaluatedExpr,
        collect_const, separatevars,
        posify,
        bottom_up, walk,
    )

    try:
        from hala.symbolic.matrix_integration import (
            SymbolicMatrix,
            to_hala_matrix, to_sympy_matrix,
            from_numpy, to_numpy,
            symbolic_eye, symbolic_zeros, symbolic_ones, symbolic_diag,
            vandermonde, hilbert,
            jacobian_matrix, hessian_matrix,
            wronskian_matrix, wronskian,
            symbolic_solve_linear_system, symbolic_least_squares,
            gram_schmidt_symbolic,
            symbolic_ode_system_to_numeric, matrix_exp_numeric,
        )
    except ModuleNotFoundError as _hala_symbolic_numpy_error:
        if getattr(_hala_symbolic_numpy_error, "name", None) != "numpy":
            raise
        _HALA_SYMBOLIC_NUMPY_IMPORT_ERROR = _hala_symbolic_numpy_error

    _HALA_SYMBOLIC_SYMPY_AVAILABLE = True
except (ModuleNotFoundError, MemoryError) as _hala_symbolic_sympy_error:
    if (
        isinstance(_hala_symbolic_sympy_error, ModuleNotFoundError)
        and getattr(_hala_symbolic_sympy_error, "name", None) != "sympy"
    ):
        raise
    _HALA_SYMBOLIC_SYMPY_IMPORT_ERROR = _hala_symbolic_sympy_error
    _HALA_SYMBOLIC_SYMPY_AVAILABLE = False

if not _HALA_SYMBOLIC_SYMPY_AVAILABLE:
    import builtins as _builtins
    from hala.symbolic import expression as _pure_expression_module

    _pure_expression_module.abs = _builtins.abs

    Symbol = PureSymbol
    Integer = PureInteger
    Rational = PureRational
    Float = PureFloat
    pi = pure_pi
    E = pure_E
    I = 1j
    oo = pure_oo
    symbols = pure_symbols
    sqrt = PureSqrt
    exp = PureExp
    log = PureLog
    ln = PureLn
    sin = PureSin
    cos = PureCos
    tan = PureTan
    asin = PureAsin
    acos = PureAcos
    atan = PureAtan
    sinh = PureSinh
    cosh = PureCosh
    tanh = PureTanh
    digamma = PureDigamma
    simplify = pure_simplify
    expand = pure_expand
    factor = pure_factor
    collect = pure_collect
    cancel = pure_cancel
    apart = pure_apart
    together = pure_together
    powsimp = pure_powsimp
    trigsimp = pure_trigsimp
    logcombine = pure_logcombine
    expand_trig = pure_expand_trig
    expand_log = pure_expand_log
    diff = pure_diff
    Derivative = PureDerivative
    integrate = pure_integrate
    limit = pure_limit
    series = pure_series
    solve = pure_solve
    roots = pure_roots
    real_roots = pure_real_roots
    factorial = Factorial
    Eq = PureEq

    from hala.symbolic.expr_ops_pure import (
        Wild,
        UnevaluatedExpr,
        preorder_traversal,
        postorder_traversal,
        tree,
        depth,
        count_nodes,
        atoms,
        free_symbols,
        has,
        find,
        subs,
        replace,
        xreplace,
        conditional_subs,
        match,
        matches,
        wild,
        match_all,
        RewriteRule,
        RuleSet,
        rewrite,
        cse,
        equals,
        structural_eq,
        is_simpler,
        complexity,
        as_numer_denom,
        as_real_imag,
        as_base_exp,
        as_coeff_mul,
        as_coeff_add,
        as_ordered_terms,
        as_ordered_factors,
        as_powers_dict,
        collect_const,
        separatevars,
        posify,
        bottom_up,
        walk,
    )

    def _pure_format(expr) -> str:
        if isinstance(expr, PureSymbol):
            return expr.name
        if isinstance(expr, PureInteger):
            return str(expr.value)
        if isinstance(expr, PureRational):
            if expr.denominator == 1:
                return str(expr.numerator)
            return f"{expr.numerator}/{expr.denominator}"
        if isinstance(expr, PureFloat):
            if float(expr.value).is_integer():
                return str(int(expr.value))
            return str(expr.value)
        if isinstance(expr, NamedConstant):
            return expr.name
        if isinstance(expr, PureNeg):
            inner = _pure_format(expr.arg)
            return f"-{inner}"
        if isinstance(expr, PureAdd):
            return f"{_pure_format(expr.left)} + {_pure_format(expr.right)}"
        if isinstance(expr, PureSub):
            if isinstance(expr.right, PureNeg):
                return f"{_pure_format(expr.left)} + {_pure_format(expr.right.arg)}"
            if isinstance(expr.right, (PureInteger, PureFloat)) and expr.right.eval() < 0:
                return f"{_pure_format(expr.left)} + {_pure_format(Float(-expr.right.eval()))}"
            return f"{_pure_format(expr.left)} - {_pure_format(expr.right)}"
        if isinstance(expr, PureMul):
            factors = [expr.left, expr.right]
            pieces = []
            for factor in factors:
                if isinstance(factor, (PureAdd, PureSub)):
                    pieces.append(f"({_pure_format(factor)})")
                else:
                    pieces.append(_pure_format(factor))
            if pieces[0] == "1":
                return pieces[1]
            if pieces[1] == "1":
                return pieces[0]
            return "*".join(pieces)
        if isinstance(expr, PureDiv):
            left = _pure_format(expr.left)
            right = _pure_format(expr.right)
            if isinstance(expr.left, (PureAdd, PureSub)):
                left = f"({left})"
            if isinstance(expr.right, (PureAdd, PureSub)):
                right = f"({right})"
            return f"{left}/{right}"
        if isinstance(expr, PurePow):
            left = _pure_format(expr.left)
            right = _pure_format(expr.right)
            if isinstance(expr.left, (PureAdd, PureSub, PureMul, PureDiv)):
                left = f"({left})"
            return f"{left}**{right}"
        return repr(expr)

    PureAdd.__repr__ = lambda self: _pure_format(self)
    PureSub.__repr__ = lambda self: _pure_format(self)
    PureMul.__repr__ = lambda self: _pure_format(self)
    PureDiv.__repr__ = lambda self: _pure_format(self)
    PurePow.__repr__ = lambda self: _pure_format(self)
    PureNeg.__repr__ = lambda self: _pure_format(self)
    PureFloat.__repr__ = lambda self: _pure_format(self)
    PureInteger.__repr__ = lambda self: _pure_format(self)
    PureRational.__repr__ = lambda self: _pure_format(self)
    PureFloat.__eq__ = lambda self, other: abs(
        self.value - (
            other.eval() if hasattr(other, "eval") and not getattr(other, "free_symbols", set())
            else float(other)
        )
    ) < 1e-15 if isinstance(other, (PureFloat, PureInteger, PureRational, int, float)) else False

    PureSymbol.is_real = property(lambda self: bool(self.assumptions.get("real")))
    PureSymbol.is_positive = property(lambda self: bool(self.assumptions.get("positive")))

    def _numeric_expr(value):
        if isinstance(value, int):
            return Integer(value)
        if isinstance(value, float) and value.is_integer():
            return Integer(int(value))
        return Float(float(value))

    def _literal_expr(value):
        if isinstance(value, (PureSymbol, PureInteger, PureRational, PureFloat, NamedConstant)):
            return value
        if isinstance(value, int):
            return Integer(value)
        if isinstance(value, float):
            return Float(value)
        return value

    def _canonicalize(expr):
        if isinstance(expr, (PureSymbol, PureInteger, PureRational, NamedConstant)):
            return expr
        if isinstance(expr, PureFloat):
            return _numeric_expr(expr.value)
        if isinstance(expr, PureNeg):
            arg = _canonicalize(expr.arg)
            if hasattr(arg, "eval") and not getattr(arg, "free_symbols", set()):
                return _numeric_expr(-arg.eval())
            return PureNeg(arg)
        if isinstance(expr, PurePow):
            left = _canonicalize(expr.left)
            right = _canonicalize(expr.right)
            if hasattr(left, "eval") and hasattr(right, "eval"):
                if not getattr(left, "free_symbols", set()) and not getattr(right, "free_symbols", set()):
                    return _numeric_expr(left.eval() ** right.eval())
            return PurePow(left, right)
        if isinstance(expr, PureMul):
            factors = []
            numeric = 1.0

            def _collect(node):
                if isinstance(node, PureMul):
                    _collect(node.left)
                    _collect(node.right)
                else:
                    factors.append(_canonicalize(node))

            _collect(expr)
            others = []
            for factor in factors:
                if hasattr(factor, "eval") and not getattr(factor, "free_symbols", set()):
                    numeric *= factor.eval()
                else:
                    others.append(factor)
            pieces = []
            if abs(numeric - 1.0) > 1e-15 or not others:
                pieces.append(_numeric_expr(numeric))
            pieces.extend(others)
            result = pieces[0]
            for piece in pieces[1:]:
                result = PureMul(result, piece)
            return result
        if isinstance(expr, (PureAdd, PureSub, PureDiv)):
            left = _canonicalize(expr.left)
            right = _canonicalize(expr.right)
            rebuilt = type(expr)(left, right)
            if hasattr(rebuilt, "simplify"):
                rebuilt = rebuilt.simplify()
            return rebuilt
        if hasattr(expr, "simplify"):
            return expr.simplify()
        return expr

    def _wrap_simplified(function):
        def _wrapped(*args, **kwargs):
            result = function(*args, **kwargs)
            if hasattr(result, "simplify"):
                return result.simplify()
            return result
        return _wrapped

    simplify = _wrap_simplified(pure_simplify)
    expand = _wrap_simplified(pure_expand)
    factor = _wrap_simplified(pure_factor)
    collect = _wrap_simplified(pure_collect)
    cancel = _wrap_simplified(pure_cancel)
    apart = _wrap_simplified(pure_apart)
    together = _wrap_simplified(pure_together)
    powsimp = _wrap_simplified(pure_powsimp)
    trigsimp = _wrap_simplified(pure_trigsimp)
    logcombine = _wrap_simplified(pure_logcombine)
    expand_trig = _wrap_simplified(pure_expand_trig)
    expand_log = _wrap_simplified(pure_expand_log)

    def diff(expr, *args):
        return _canonicalize(pure_diff(expr, *args))

    def integrate(expr, *args):
        if len(args) == 1 and isinstance(args[0], tuple) and len(args[0]) == 3:
            var, lower, upper = args[0]
            antiderivative = _canonicalize(pure_integrate(expr, var))
            upper_value = antiderivative.subs({var: _literal_expr(upper)})
            lower_value = antiderivative.subs({var: _literal_expr(lower)})
            return _canonicalize((upper_value - lower_value).simplify())
        return _canonicalize(pure_integrate(expr, *args))

    def limit(expr, var, x0, direction="+"):
        result = pure_limit(expr, var, x0, direction)
        if hasattr(result, "simplify"):
            result = result.simplify()
        if hasattr(result, "free_symbols") and not result.free_symbols and hasattr(result, "eval"):
            value = result.eval()
            if isinstance(value, float) and value.is_integer():
                return int(value)
            return value
        return result

    def series(expr, var, x0=0, n=6):
        return pure_series(expr, var, x0, n)

    def _normalize_numeric(value):
        if isinstance(value, list):
            return [_normalize_numeric(item) for item in value]
        if isinstance(value, tuple):
            return tuple(_normalize_numeric(item) for item in value)
        if isinstance(value, dict):
            return {_normalize_numeric(key): _normalize_numeric(item) for key, item in value.items()}
        if isinstance(value, PureInteger):
            return value.value
        if isinstance(value, PureRational):
            return value if value.denominator != 1 else value.numerator
        if isinstance(value, PureFloat):
            return int(value.value) if float(value.value).is_integer() else float(value.value)
        return value

    def solve(equation, *symbols_):
        return _normalize_numeric(pure_solve(equation, *symbols_))

    class _FallbackUndefinedFunctionCall:
        def __init__(self, name, arg):
            self.name = str(name)
            self.arg = arg

        def diff(self, var):
            return _FallbackDerivative(self, var)

        def __add__(self, other):
            return _FallbackCompositeExpr("+", self, other)

        def __radd__(self, other):
            return _FallbackCompositeExpr("+", other, self)

        def __repr__(self):
            return f"{self.name}({self.arg})"

    class _FallbackDerivative:
        def __init__(self, expression, var):
            self.expression = expression
            self.var = var

        def __add__(self, other):
            return _FallbackCompositeExpr("+", self, other)

        def __radd__(self, other):
            return _FallbackCompositeExpr("+", other, self)

        def __repr__(self):
            return f"d/d{self.var}({self.expression})"

    class _FallbackCompositeExpr:
        def __init__(self, op, left, right):
            self.op = op
            self.left = left
            self.right = right

        def __add__(self, other):
            return _FallbackCompositeExpr("+", self, other)

        def __radd__(self, other):
            return _FallbackCompositeExpr("+", other, self)

        def __repr__(self):
            return f"({self.left} {self.op} {self.right})"

    class Function:
        def __init__(self, name):
            self.name = str(name)

        def __call__(self, arg):
            return _FallbackUndefinedFunctionCall(self.name, arg)

        def __repr__(self):
            return self.name

    def N(expr, *args, **kwargs):
        if hasattr(expr, "eval"):
            return expr.eval()
        return float(expr)

    def dsolve(equation, func):
        return {"equation": equation, "function": func}


# ============================================================================
# __all__
# ============================================================================

__all__ = [
    # ---- SymPy-powered core ----
    "Symbol", "Function", "Integer", "Rational", "Float",
    "Dummy", "Wild", "Number", "S",
    "pi", "E", "I", "oo", "nan", "zoo",
    "GoldenRatio", "EulerGamma", "Catalan",
    "symbols", "var", "numbered_symbols",
    "sqrt", "cbrt", "root",
    "exp", "log", "ln", "LambertW",
    "sin", "cos", "tan", "cot", "sec", "csc",
    "asin", "acos", "atan", "atan2", "acot", "asec", "acsc",
    "sinh", "cosh", "tanh", "coth", "sech", "csch",
    "asinh", "acosh", "atanh", "acoth",
    "Abs", "sign", "floor", "ceiling", "frac",
    "factorial", "binomial", "fibonacci", "lucas", "bell", "catalan", "stirling",
    "gamma", "beta", "digamma", "polygamma",
    "erf", "erfc", "erfi", "Ei", "Si", "Ci",
    "besselj", "bessely", "besseli", "besselk",
    "hankel1", "hankel2", "airyai", "airybi",
    "legendre", "hermite", "laguerre", "chebyshevt", "chebyshevu",
    "zeta", "dirichlet_eta", "polylog", "lerchphi",
    "Piecewise", "Heaviside", "DiracDelta", "Min", "Max",
    "is_symbol", "is_number", "is_polynomial", "is_rational_function",
    "to_float", "to_complex", "to_int",
    "to_latex", "to_mathml", "to_python", "to_c", "to_fortran",
    "pprint", "latex",
    "N", "evaluate", "nfloat",
    "lambdify", "autowrap",
    "free_symbols", "count_ops", "degree", "coeff", "as_coefficients_dict",
    "ask", "Q",
    "Eq", "Ne", "Lt", "Le", "Gt", "Ge",
    "Matrix", "eye", "zeros", "ones", "diag",
    "simplify", "expand", "factor", "collect", "cancel",
    "apart", "together", "trigsimp", "powsimp",
    "radsimp", "ratsimp", "nsimplify",

    # ---- Algebra ----
    "fu",
    "expand_trig", "expand_log",
    "expand_power_exp", "expand_power_base",
    "expand_func", "expand_complex",
    "factor_list", "sqf", "sqf_list",
    "rcollect",
    "fraction", "numer", "denom",
    "powdenest", "logcombine",
    "rewrite",
    "gcd", "lcm", "gcd_list", "lcm_list",
    "resultant", "discriminant", "cofactors",
    "div", "rem", "quo", "exquo",
    "half_gcdex", "gcdex", "invert",
    "subresultants",
    "groebner", "is_zero_dimensional",
    "poly", "poly_from_dict",
    "degree_of", "degree_list",
    "LC", "LM", "LT",
    "content", "primitive",
    "compose", "decompose",
    "sturm", "intervals", "refine_root", "count_roots",
    "symmetrize", "horner", "interpolate", "viete",
    "matrix_simplify", "matrix_factor", "matrix_expand", "matrix_collect",
    "char_poly", "minimal_poly", "jordan_form",
    "smith_normal_form", "hermite_normal_form",
    "nops",

    # ---- Calculus ----
    "diff", "Derivative", "idiff",
    "gradient", "jacobian", "hessian",
    "divergence", "curl", "laplacian",
    "directional_derivative",
    "integrate", "Integral",
    "line_integrate", "numerical_integrate",
    "limit", "Limit",
    "series", "taylor", "fps",
    "fourier_series", "residue",
    "summation", "Sum",
    "product", "Product",
    "euler_maclaurin",
    "fourier_transform", "inverse_fourier_transform",
    "laplace_transform", "inverse_laplace_transform",
    "mellin_transform", "inverse_mellin_transform",
    "sine_transform", "inverse_sine_transform",
    "cosine_transform", "inverse_cosine_transform",
    "hankel_transform", "inverse_hankel_transform",
    "continued_fraction",
    "continued_fraction_convergents",
    "continued_fraction_reduce",
    "arc_length", "curvature",
    "surface_area_revolution", "volume_revolution",
    "O",

    # ---- Solvers ----
    "solve", "solveset", "linsolve", "nonlinsolve",
    "roots", "real_roots", "nroots", "nsolve",
    "ground_roots", "nth_power_roots_poly",
    "reduce_inequalities",
    "solve_univariate_inequality",
    "solve_poly_inequality",
    "solve_rational_inequalities",
    "dsolve", "dsolve_system",
    "classify_ode", "checkodesol", "constantsimp",
    "pdsolve", "classify_pde", "checkpdesol",
    "rsolve", "rsolve_poly", "rsolve_ratio", "rsolve_hyper",
    "diophantine",
    "checksol",
    "is_consistent", "count_solutions", "solve_decomposition",
    "solve_linear_system", "solve_linear_system_LU",
    "critical_points", "classify_critical_point", "lagrange_multipliers",

    # ---- Expression operations ----
    "preorder_traversal", "postorder_traversal",
    "tree", "depth", "count_nodes",
    "atoms",
    "has", "find",
    "subs", "replace", "xreplace", "conditional_subs",
    "match", "matches", "wild", "match_all",
    "RewriteRule", "RuleSet",
    "cse",
    "equals", "structural_eq", "is_simpler", "complexity",
    "as_numer_denom", "as_real_imag", "as_base_exp",
    "as_coeff_mul", "as_coeff_add",
    "as_ordered_terms", "as_ordered_factors",
    "as_powers_dict",
    "UnevaluatedExpr",
    "collect_const", "separatevars",
    "posify",
    "bottom_up", "walk",

    # ---- Matrix integration ----
    "SymbolicMatrix",
    "to_hala_matrix", "to_sympy_matrix",
    "from_numpy", "to_numpy",
    "symbolic_eye", "symbolic_zeros", "symbolic_ones", "symbolic_diag",
    "vandermonde", "hilbert",
    "jacobian_matrix", "hessian_matrix",
    "wronskian_matrix", "wronskian",
    "symbolic_solve_linear_system", "symbolic_least_squares",
    "gram_schmidt_symbolic",
    "symbolic_ode_system_to_numeric", "matrix_exp_numeric",

    # ---- Pure-Python engine (prefixed) ----
    "PureExpr", "PureSymbol", "pure_symbols",
    "PureInteger", "PureRational", "PureFloat",
    "PureConstant", "NamedConstant",
    "BigO", "Factorial", "Polynomial",
    "expr_to_polynomial", "ComplexNumber",

    # ---- Polynomial algebra (pure NumPy) ----
    "polynomial",

    # ---- ODE/PDE solvers (pure NumPy) ----
    "ode_solver",

    # ---- Physical units and dimensional analysis ----
    "units",

    # ---- Assumptions and constraints ----
    "assumptions",

    # ---- Code generation and AD ----
    "codegen",
]

# ============================================================================
# New NumPy-backed modules (optional)
# ============================================================================
try:
    from hala.symbolic import polynomial
    from hala.symbolic import ode_solver
    from hala.symbolic import units
    from hala.symbolic import assumptions
    from hala.symbolic import codegen
except ModuleNotFoundError as _hala_symbolic_numpy_error:
    if getattr(_hala_symbolic_numpy_error, "name", None) != "numpy":
        raise
    _HALA_SYMBOLIC_NUMPY_IMPORT_ERROR = _hala_symbolic_numpy_error


# ============================================================================
# C-accelerated symbolic engine (ctypes → libhala_c, Python fallback)
# ============================================================================
#
# The C library exposes a lightweight expression-tree engine that can build,
# differentiate, simplify, and evaluate symbolic expressions much faster than
# the pure-Python layer.  When the shared library is present we expose a
# ``CExpr`` wrapper that mirrors the pure-Python ``PureExpr`` API and can be
# used as a drop-in replacement for performance-critical paths.
#
# All existing Python symbols (PureExpr, SymPy wrappers, etc.) remain
# unchanged -- this is purely additive.
# ============================================================================

import ctypes as _ctypes
import atexit as _atexit

from hala.symbolic._native_bridge import (
    symbolic_native_available,
    symbolic_native_library,
    symbolic_native_probe,
)

# ── helpers ────────────────────────────────────────────────────────────────

def _get_c_lib():
    """Return the loaded hala_c CDLL handle, or None."""
    return symbolic_native_library(require="legacy_expr")


def _require_c_lib():
    lib = _get_c_lib()
    if lib is not None:
        return lib

    probe = symbolic_native_probe()
    if not probe.library_loaded:
        raise RuntimeError("C symbolic library is not available")

    missing = ", ".join(probe.missing_legacy_expr_exports[:6])
    if len(probe.missing_legacy_expr_exports) > 6:
        missing += ", ..."
    raise RuntimeError(
        "C symbolic library is loaded but missing the legacy symbolic exports "
        f"required by CExpr: {missing}"
    )

_c_double_p = _ctypes.POINTER(_ctypes.c_double)
_c_char_p = _ctypes.c_char_p


# ── CExpr: thin Python wrapper around C symbolic handles ──────────────────

class CExpr:
    """Lightweight symbolic expression backed by the C library.

    Instances hold an opaque ``c_void_p`` handle into the C expression pool.
    Arithmetic operators build new C-side nodes; ``diff``, ``simplify``,
    ``evaluate``, and ``__str__`` forward to the corresponding C functions.

    If the C library is not available, the constructor raises ``RuntimeError``.

    Examples::

        x = CExpr.variable('x')
        y = CExpr.variable('y')
        expr = x**2 + CExpr.sin(x * y)
        dexpr = expr.diff('x')
        val = dexpr.evaluate({'x': 1.0, 'y': 2.0})
    """

    __slots__ = ('_handle',)

    def __init__(self, handle):
        if handle is None or handle == 0:
            raise RuntimeError("CExpr: received NULL handle from C library")
        self._handle = _ctypes.c_void_p(handle) if not isinstance(handle, _ctypes.c_void_p) else handle

    # ── constructors ──────────────────────────────────────────────────

    @staticmethod
    def number(value):
        """Create a numeric constant node."""
        lib = _require_c_lib()
        h = lib.hala_sym_number(_ctypes.c_double(float(value)))
        return CExpr(h)

    @staticmethod
    def variable(name):
        """Create a named variable node."""
        lib = _require_c_lib()
        h = lib.hala_sym_variable(name.encode('utf-8'))
        return CExpr(h)

    # ── arithmetic ────────────────────────────────────────────────────

    def _binop(self, other, c_func_name):
        lib = _require_c_lib()
        if not isinstance(other, CExpr):
            other = CExpr.number(other)
        fn = getattr(lib, c_func_name)
        h = fn(self._handle, other._handle)
        return CExpr(h)

    def __add__(self, other):
        return self._binop(other, 'hala_sym_add')

    def __radd__(self, other):
        return CExpr.number(other).__add__(self)

    def __mul__(self, other):
        return self._binop(other, 'hala_sym_mul')

    def __rmul__(self, other):
        return CExpr.number(other).__mul__(self)

    def __pow__(self, other):
        return self._binop(other, 'hala_sym_pow')

    def __rpow__(self, other):
        return CExpr.number(other).__pow__(self)

    # ── unary functions ───────────────────────────────────────────────

    @staticmethod
    def _unary(expr, c_func_name):
        lib = _require_c_lib()
        if not isinstance(expr, CExpr):
            expr = CExpr.number(expr)
        fn = getattr(lib, c_func_name)
        h = fn(expr._handle)
        return CExpr(h)

    @staticmethod
    def sin(expr):
        return CExpr._unary(expr, 'hala_sym_sin')

    @staticmethod
    def cos(expr):
        return CExpr._unary(expr, 'hala_sym_cos')

    @staticmethod
    def exp(expr):
        return CExpr._unary(expr, 'hala_sym_exp')

    @staticmethod
    def log(expr):
        return CExpr._unary(expr, 'hala_sym_log')

    # ── calculus / algebra ────────────────────────────────────────────

    def diff(self, var_name):
        """Differentiate with respect to *var_name* (string)."""
        lib = _require_c_lib()
        h = lib.hala_sym_diff(self._handle, var_name.encode('utf-8'))
        return CExpr(h)

    def simplify(self):
        """Return a simplified copy of this expression."""
        lib = _require_c_lib()
        h = lib.hala_sym_simplify(self._handle)
        return CExpr(h)

    def evaluate(self, bindings):
        """Evaluate numerically given a dict ``{var_name: float_value}``."""
        lib = _require_c_lib()
        n = len(bindings)
        names = (_c_char_p * n)(*(k.encode('utf-8') for k in bindings))
        vals = (_ctypes.c_double * n)(*(float(v) for v in bindings.values()))
        names_ptr = _ctypes.cast(names, _ctypes.POINTER(_c_char_p))
        vals_ptr = _ctypes.cast(vals, _c_double_p)
        return lib.hala_sym_eval(self._handle, names_ptr, vals_ptr,
                                 _ctypes.c_int(n))

    # ── string representation ─────────────────────────────────────────

    def __str__(self):
        lib = _get_c_lib()
        if lib is None:
            probe = symbolic_native_probe()
            if probe.library_loaded:
                return "<CExpr: symbolic exports unavailable>"
            return "<CExpr: C library unavailable>"
        buf = _ctypes.create_string_buffer(4096)
        lib.hala_sym_to_string(self._handle, buf, _ctypes.c_int(4096))
        return buf.value.decode('utf-8', errors='replace')

    def __repr__(self):
        return f"CExpr({self.__str__()})"


# ── cleanup: free the C expression pool on interpreter exit ───────────────

def _cleanup_c_sym():
    lib = _get_c_lib()
    if lib is not None:
        try:
            lib.hala_sym_free_all()
        except Exception:
            pass

_atexit.register(_cleanup_c_sym)


# ── convenience: check if C symbolic engine is available ──────────────────

def c_symbolic_available():
    """Return True when the legacy CExpr symbolic exports are available."""
    return symbolic_native_available(require="legacy_expr")


# ── C-accelerated fast-paths for pure-Python functions ────────────────────
# These shadow the pure_* functions with versions that try the C engine first.

_py_pure_diff = pure_diff

def _c_pure_diff(expr, var, n=1):
    """Differentiate with C fast-path when *expr* is a CExpr."""
    if isinstance(expr, CExpr):
        result = expr
        var_name = var if isinstance(var, str) else str(var)
        for _ in range(n):
            result = result.diff(var_name)
        return result
    return _py_pure_diff(expr, var, n)

pure_diff = _c_pure_diff


_py_pure_simplify = pure_simplify

def _c_pure_simplify(expr):
    """Simplify with C fast-path when *expr* is a CExpr."""
    if isinstance(expr, CExpr):
        return expr.simplify()
    return _py_pure_simplify(expr)

pure_simplify = _c_pure_simplify


# ── update __all__ ────────────────────────────────────────────────────────

__all__ += [
    "CExpr",
    "c_symbolic_available",
    "symbolic_native_available",
    "symbolic_native_probe",
]


from hala.symbolic._foundation import (
    HALA_SYMBOLIC_CROSS_MODULE_PACKET,
    HALA_SYMBOLIC_CROSS_MODULE_PACKET_ASSET,
    HALA_SYMBOLIC_FIRST_USABLE_PACKET,
    HALA_SYMBOLIC_FIRST_USABLE_PACKET_ASSET,
    HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET,
    HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET_ASSET,
    HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_ASSET,
    HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_PACKET,
    HALA_SYMBOLIC_FOUNDATION_PACKET,
    HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET,
    HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET,
    HALA_SYMBOLIC_FORMAL_MODELING_DOMAIN_CAPABILITY_ASSET,
    HALA_SYMBOLIC_FORMAL_PARSER_ASSET_LOAD_CAPABILITY_ASSET,
    HALA_SYMBOLIC_FORMAL_RULE_STRATEGY_CAPABILITY_ASSET,
    HALA_SYMBOLIC_HARDWARE_EVALUATION_PACKET,
    HALA_SYMBOLIC_IR_ABI_REVISION,
    HALA_SYMBOLIC_IR_VERSION,
    HALA_SYMBOLIC_IR_VERSION_STRING,
    HALA_SYMBOLIC_HARDWARE_PROFILE_ASSET,
    HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET,
    HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION,
    HALA_SYMBOLIC_OBJECT_VERSION_TAG,
    HALA_SYMBOLIC_RESEARCH_SAMPLE_ASSET,
    HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET,
    HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET,
    HALA_SYMBOLIC_TEACHING_SAMPLE_ASSET,
    HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET,
    SymbolicAcceptanceGate,
    SymbolicAcceptanceEvaluation,
    SymbolicAcceptanceReport,
    SymbolicAcceptanceSample,
    SymbolicAssetPackageKind,
    SymbolicCapabilityCommitment,
    SymbolicCheckedInAssetDrift,
    SymbolicCommitmentLevel,
    SymbolicCrossModulePacket,
    SymbolicDeliveryAssetDigest,
    SymbolicDeliveryCategory,
    SymbolicExpressionObject,
    SymbolicExternalBridge,
    SymbolicFoundationDeliveryAudit,
    SymbolicFormalAssetPack,
    SymbolicFormalAssetPackLedgerEntry,
    SymbolicFormalFoundationAssetLedgerEntry,
    SymbolicFormalObject,
    SymbolicFormalObjectLedgerEntry,
    SymbolicFirstUsablePacket,
    SymbolicFirstUsableWorkflowCapability,
    SymbolicFirstUsableWorkflowProfile,
    SymbolicFoundationPacket,
    SymbolicFoundationFreezeSnapshot,
    SymbolicHardwarePath,
    SymbolicHardwarePathEvaluation,
    SymbolicHardwarePathKind,
    SymbolicHardwarePromotionEvaluation,
    SymbolicHybridSamplePackage,
    SymbolicIrVersionDescriptor,
    SymbolicNodeTagTableEntry,
    SymbolicPerformanceClosurePacket,
    SymbolicResearchSampleAsset,
    SymbolicResultObjectPackage,
    SymbolicRuleRewriteCachePackage,
    SymbolicSharedSubexpressionEntry,
    SymbolicSharedSubexpressionIndex,
    SymbolicStage,
    SymbolicStageMilestone,
    SymbolicStatusDescriptor,
    SymbolicTeachingSampleAsset,
    SymbolicTemplateAsset,
    SymbolicWorkflowContract,
    SymbolicWorkflowKind,
    SymbolicWorkspaceEntry,
    hala_symbolic_acceptance_gate,
    hala_symbolic_acceptance_report,
    hala_symbolic_acceptance_sample_find,
    hala_symbolic_acceptance_samples,
    hala_symbolic_asset_bundle,
    hala_symbolic_capability_commitment_find,
    hala_symbolic_capability_commitments,
    hala_symbolic_cross_module_packet,
    hala_symbolic_cross_module_review_commitments,
    hala_symbolic_expression_object,
    hala_symbolic_external_bridge_find,
    hala_symbolic_external_bridges,
    hala_symbolic_formal_asset_pack_find,
    hala_symbolic_formal_asset_packs,
    hala_symbolic_formal_object_find,
    hala_symbolic_formal_objects,
    hala_symbolic_first_usable_capabilities,
    hala_symbolic_first_usable_capability_find,
    hala_symbolic_first_usable_packet,
    hala_symbolic_first_usable_workflow_profile_find,
    hala_symbolic_first_usable_workflow_profiles,
    hala_symbolic_foundation_delivery_audit,
    hala_symbolic_foundation_freeze_ready,
    hala_symbolic_foundation_freeze_snapshot,
    hala_symbolic_foundation_packet,
    hala_symbolic_frozen_objects,
    hala_symbolic_hardware_path_find,
    hala_symbolic_hardware_paths,
    hala_symbolic_hardware_promotion_evaluation,
    hala_symbolic_hybrid_sample_package,
    hala_symbolic_ir_version_descriptor,
    hala_symbolic_internal_validation_capabilities,
    hala_symbolic_node_tag_table,
    hala_symbolic_node_tag_table_find,
    hala_symbolic_pack_to_json,
    hala_symbolic_performance_closure_packet,
    hala_symbolic_performance_closure_review_commitments,
    hala_symbolic_public_capabilities,
    hala_symbolic_refresh_assets,
    hala_symbolic_result_object_package,
    hala_symbolic_rule_rewrite_cache_package,
    hala_symbolic_shared_subexpression_index,
    hala_symbolic_surface_packet,
    hala_symbolic_status_catalog,
    hala_symbolic_status_descriptor,
    hala_symbolic_status_diagnostic_tag,
    hala_symbolic_status_message,
    hala_symbolic_status_name,
    hala_symbolic_stage_milestone_find,
    hala_symbolic_stage_milestones,
    hala_symbolic_template_asset_find,
    hala_symbolic_template_assets,
    hala_symbolic_workflow_contract_find,
    hala_symbolic_workflow_contracts,
    hala_symbolic_workspace_entry,
    hala_symbolic_write_asset,
)
from hala.symbolic.assets import (
    SYMBOLIC_CROSS_MODULE_PACKET,
    SYMBOLIC_EXPRESSION_TREE_IR_TEACHING_SAMPLE,
    SYMBOLIC_FIRST_USABLE_PACKET,
    SYMBOLIC_PERFORMANCE_CLOSURE_PACKET,
    SYMBOLIC_FORMAL_MODELING_DOMAIN_CAPABILITY,
    SYMBOLIC_FORMAL_PARSER_ASSET_LOAD_CAPABILITY,
    SYMBOLIC_FORMAL_RULE_STRATEGY_CAPABILITY,
    SYMBOLIC_FOUNDATION_DELIVERY_AUDIT,
    SYMBOLIC_FOUNDATION_PACKET,
    SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT,
    SYMBOLIC_HARDWARE_PROMOTION_EVALUATION,
    SYMBOLIC_HYBRID_SYMBOLIC_NUMERIC_SAMPLE,
    SYMBOLIC_LEXER_PARSER_REPRODUCTION_SAMPLE,
    SYMBOLIC_REWRITE_CACHE_TEMPLATE,
    SYMBOLIC_SHARED_BINOMIAL_RESULT_OBJECT,
    SYMBOLIC_WORKSPACE_ENTRY,
    hala_symbolic_archive_assets,
    hala_symbolic_asset,
    hala_symbolic_asset_digest,
    hala_symbolic_asset_from_path,
    hala_symbolic_asset_name_from_path,
    hala_symbolic_expression_tree_ir_teaching_sample,
    hala_symbolic_formal_asset,
    hala_symbolic_formal_asset_names,
    hala_symbolic_formal_asset_documents,
    hala_symbolic_formal_asset_document,
    hala_symbolic_formal_asset_document_read,
    hala_symbolic_formal_asset_from_path,
    hala_symbolic_formal_acceptance_evaluation_find,
    hala_symbolic_formal_acceptance_evaluations,
    hala_symbolic_formal_acceptance_gate,
    hala_symbolic_formal_acceptance_sample_find,
    hala_symbolic_formal_acceptance_samples,
    hala_symbolic_formal_object_carriers,
    hala_symbolic_formal_object_ledger,
    hala_symbolic_formal_object_ledger_find,
    hala_symbolic_formal_object_documents,
    hala_symbolic_formal_object_document,
    hala_symbolic_formal_object_document_read,
    hala_symbolic_formal_asset_pack_payload,
    hala_symbolic_formal_asset_pack_ledger,
    hala_symbolic_formal_asset_pack_ledger_find,
    hala_symbolic_formal_asset_pack_documents,
    hala_symbolic_formal_asset_pack_document,
    hala_symbolic_formal_asset_pack_document_read,
    hala_symbolic_formal_delivery_asset_digests,
    hala_symbolic_formal_delivery_asset_digest_find,
    hala_symbolic_formal_delivery_category_assets,
    hala_symbolic_formal_checked_in_asset_drifts,
    hala_symbolic_formal_checked_in_asset_drift_find,
    hala_symbolic_formal_external_bridge_find,
    hala_symbolic_formal_external_bridges,
    hala_symbolic_formal_external_bridge_documents,
    hala_symbolic_formal_external_bridge_document,
    hala_symbolic_formal_external_bridge_document_read,
    hala_symbolic_formal_hardware_path_find,
    hala_symbolic_formal_hardware_paths,
    hala_symbolic_formal_capability_commitments,
    hala_symbolic_formal_capability_commitment_find,
    hala_symbolic_formal_capability_commitment_documents,
    hala_symbolic_formal_capability_commitment_document,
    hala_symbolic_formal_capability_commitment_document_read,
    hala_symbolic_formal_cross_module_packet,
    hala_symbolic_formal_first_usable_packet,
    hala_symbolic_formal_foundation_delivery_audit,
    hala_symbolic_formal_object_payload,
    hala_symbolic_formal_foundation_freeze_snapshot,
    hala_symbolic_formal_foundation_packet,
    hala_symbolic_formal_hardware_promotion_evaluation,
    hala_symbolic_formal_hybrid_symbolic_numeric_sample,
    hala_symbolic_formal_modeling_domain_capability,
    hala_symbolic_formal_parser_asset_load_capability,
    hala_symbolic_formal_performance_closure_packet,
    hala_symbolic_formal_expression_tree_ir_teaching_sample,
    hala_symbolic_formal_lexer_parser_reproduction_sample,
    hala_symbolic_formal_foundation_asset_names,
    hala_symbolic_formal_foundation_asset_paths,
    hala_symbolic_formal_foundation_asset,
    hala_symbolic_formal_foundation_asset_path,
    hala_symbolic_formal_rewrite_cache_template,
    hala_symbolic_formal_rule_strategy_capability,
    hala_symbolic_formal_shared_binomial_result_object,
    hala_symbolic_formal_template_asset_find,
    hala_symbolic_formal_template_assets,
    hala_symbolic_formal_template_asset_documents,
    hala_symbolic_formal_template_asset_document,
    hala_symbolic_formal_template_asset_document_read,
    hala_symbolic_formal_stage_milestones,
    hala_symbolic_formal_stage_milestone_find,
    hala_symbolic_formal_stage_milestone_documents,
    hala_symbolic_formal_stage_milestone_document,
    hala_symbolic_formal_stage_milestone_document_read,
    hala_symbolic_formal_hardware_path_documents,
    hala_symbolic_formal_hardware_path_document,
    hala_symbolic_formal_hardware_path_document_read,
    hala_symbolic_formal_workflow_contract_find,
    hala_symbolic_formal_workflow_contracts,
    hala_symbolic_formal_workflow_contract_documents,
    hala_symbolic_formal_workflow_contract_document,
    hala_symbolic_formal_workflow_contract_document_read,
    hala_symbolic_formal_workspace_entry,
    hala_symbolic_formal_foundation_assets,
    hala_symbolic_formal_foundation_asset_name_from_path,
    hala_symbolic_formal_foundation_asset_from_path,
    hala_symbolic_formal_foundation_asset_ledger,
    hala_symbolic_formal_foundation_asset_ledger_find,
    hala_symbolic_formal_foundation_asset_documents,
    hala_symbolic_formal_foundation_asset_document,
    hala_symbolic_formal_foundation_asset_document_read,
    hala_symbolic_formal_foundation_manifest,
    hala_symbolic_validate_formal_foundation_assets,
    hala_symbolic_validate_formal_object_carriers,
    hala_symbolic_validate_formal_asset_packs,
    hala_symbolic_formal_assets,
    hala_symbolic_lexer_parser_reproduction_sample,
    hala_symbolic_asset_names,
    hala_symbolic_asset_path,
    hala_symbolic_reload_assets,
    hala_symbolic_asset_text,
    hala_symbolic_assets,
    hala_symbolic_compare_assets,
)

__all__ += [
    "HALA_SYMBOLIC_CROSS_MODULE_PACKET",
    "HALA_SYMBOLIC_CROSS_MODULE_PACKET_ASSET",
    "HALA_SYMBOLIC_FIRST_USABLE_PACKET",
    "HALA_SYMBOLIC_FIRST_USABLE_PACKET_ASSET",
    "HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET",
    "HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET_ASSET",
    "HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_ASSET",
    "HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_PACKET",
    "HALA_SYMBOLIC_FOUNDATION_PACKET",
    "HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET",
    "HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET",
    "HALA_SYMBOLIC_FORMAL_MODELING_DOMAIN_CAPABILITY_ASSET",
    "HALA_SYMBOLIC_FORMAL_PARSER_ASSET_LOAD_CAPABILITY_ASSET",
    "HALA_SYMBOLIC_FORMAL_RULE_STRATEGY_CAPABILITY_ASSET",
    "HALA_SYMBOLIC_HARDWARE_EVALUATION_PACKET",
    "HALA_SYMBOLIC_IR_ABI_REVISION",
    "HALA_SYMBOLIC_IR_VERSION",
    "HALA_SYMBOLIC_IR_VERSION_STRING",
    "HALA_SYMBOLIC_HARDWARE_PROFILE_ASSET",
    "HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET",
    "HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION",
    "HALA_SYMBOLIC_OBJECT_VERSION_TAG",
    "HALA_SYMBOLIC_RESEARCH_SAMPLE_ASSET",
    "HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET",
    "HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET",
    "HALA_SYMBOLIC_TEACHING_SAMPLE_ASSET",
    "HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET",
    "SYMBOLIC_CROSS_MODULE_PACKET",
    "SYMBOLIC_EXPRESSION_TREE_IR_TEACHING_SAMPLE",
    "SYMBOLIC_FIRST_USABLE_PACKET",
    "SYMBOLIC_PERFORMANCE_CLOSURE_PACKET",
    "SYMBOLIC_FORMAL_MODELING_DOMAIN_CAPABILITY",
    "SYMBOLIC_FORMAL_PARSER_ASSET_LOAD_CAPABILITY",
    "SYMBOLIC_FORMAL_RULE_STRATEGY_CAPABILITY",
    "SYMBOLIC_FOUNDATION_DELIVERY_AUDIT",
    "SYMBOLIC_FOUNDATION_PACKET",
    "SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT",
    "SYMBOLIC_HARDWARE_PROMOTION_EVALUATION",
    "SYMBOLIC_HYBRID_SYMBOLIC_NUMERIC_SAMPLE",
    "SYMBOLIC_LEXER_PARSER_REPRODUCTION_SAMPLE",
    "SYMBOLIC_REWRITE_CACHE_TEMPLATE",
    "SYMBOLIC_SHARED_BINOMIAL_RESULT_OBJECT",
    "SYMBOLIC_WORKSPACE_ENTRY",
    "SymbolicAcceptanceGate",
    "SymbolicAcceptanceEvaluation",
    "SymbolicAcceptanceReport",
    "SymbolicAcceptanceSample",
    "SymbolicAssetPackageKind",
    "SymbolicCapabilityCommitment",
    "SymbolicCheckedInAssetDrift",
    "SymbolicCommitmentLevel",
    "SymbolicCrossModulePacket",
    "SymbolicDeliveryAssetDigest",
    "SymbolicDeliveryCategory",
    "SymbolicExpressionObject",
    "SymbolicExternalBridge",
    "SymbolicFoundationDeliveryAudit",
    "SymbolicFormalAssetPack",
    "SymbolicFormalAssetPackLedgerEntry",
    "SymbolicFormalFoundationAssetLedgerEntry",
    "SymbolicFormalObject",
    "SymbolicFormalObjectLedgerEntry",
    "SymbolicFirstUsablePacket",
    "SymbolicFirstUsableWorkflowCapability",
    "SymbolicFirstUsableWorkflowProfile",
    "SymbolicFoundationPacket",
    "SymbolicFoundationFreezeSnapshot",
    "SymbolicHardwarePath",
    "SymbolicHardwarePathEvaluation",
    "SymbolicHardwarePathKind",
    "SymbolicHardwarePromotionEvaluation",
    "SymbolicHybridSamplePackage",
    "SymbolicIrVersionDescriptor",
    "SymbolicNodeTagTableEntry",
    "SymbolicPerformanceClosurePacket",
    "SymbolicResearchSampleAsset",
    "SymbolicResultObjectPackage",
    "SymbolicRuleRewriteCachePackage",
    "SymbolicSharedSubexpressionEntry",
    "SymbolicSharedSubexpressionIndex",
    "SymbolicStage",
    "SymbolicStageMilestone",
    "SymbolicStatusDescriptor",
    "SymbolicTeachingSampleAsset",
    "SymbolicTemplateAsset",
    "SymbolicWorkflowContract",
    "SymbolicWorkflowKind",
    "SymbolicWorkspaceEntry",
    "hala_symbolic_acceptance_gate",
    "hala_symbolic_acceptance_report",
    "hala_symbolic_acceptance_sample_find",
    "hala_symbolic_acceptance_samples",
    "hala_symbolic_asset_bundle",
    "hala_symbolic_capability_commitment_find",
    "hala_symbolic_capability_commitments",
    "hala_symbolic_cross_module_packet",
    "hala_symbolic_cross_module_review_commitments",
    "hala_symbolic_expression_object",
    "hala_symbolic_external_bridge_find",
    "hala_symbolic_external_bridges",
    "hala_symbolic_formal_asset_pack_find",
    "hala_symbolic_formal_asset_packs",
    "hala_symbolic_formal_object_find",
    "hala_symbolic_formal_objects",
    "hala_symbolic_first_usable_capabilities",
    "hala_symbolic_first_usable_capability_find",
    "hala_symbolic_first_usable_packet",
    "hala_symbolic_first_usable_workflow_profile_find",
    "hala_symbolic_first_usable_workflow_profiles",
    "hala_symbolic_foundation_delivery_audit",
    "hala_symbolic_foundation_freeze_ready",
    "hala_symbolic_foundation_freeze_snapshot",
    "hala_symbolic_foundation_packet",
    "hala_symbolic_frozen_objects",
    "hala_symbolic_hardware_path_find",
    "hala_symbolic_hardware_paths",
    "hala_symbolic_hardware_promotion_evaluation",
    "hala_symbolic_hybrid_sample_package",
    "hala_symbolic_ir_version_descriptor",
    "hala_symbolic_internal_validation_capabilities",
    "hala_symbolic_archive_assets",
    "hala_symbolic_asset",
    "hala_symbolic_asset_digest",
    "hala_symbolic_asset_from_path",
    "hala_symbolic_asset_name_from_path",
    "hala_symbolic_expression_tree_ir_teaching_sample",
    "hala_symbolic_formal_asset",
    "hala_symbolic_formal_asset_names",
    "hala_symbolic_formal_asset_documents",
    "hala_symbolic_formal_asset_document",
    "hala_symbolic_formal_asset_document_read",
    "hala_symbolic_formal_asset_from_path",
    "hala_symbolic_formal_acceptance_evaluation_find",
    "hala_symbolic_formal_acceptance_evaluations",
    "hala_symbolic_formal_acceptance_gate",
    "hala_symbolic_formal_acceptance_sample_find",
    "hala_symbolic_formal_acceptance_samples",
    "hala_symbolic_formal_object_carriers",
    "hala_symbolic_formal_object_ledger",
    "hala_symbolic_formal_object_ledger_find",
    "hala_symbolic_formal_object_documents",
    "hala_symbolic_formal_object_document",
    "hala_symbolic_formal_object_document_read",
    "hala_symbolic_formal_asset_pack_payload",
    "hala_symbolic_formal_asset_pack_ledger",
    "hala_symbolic_formal_asset_pack_ledger_find",
    "hala_symbolic_formal_asset_pack_documents",
    "hala_symbolic_formal_asset_pack_document",
    "hala_symbolic_formal_asset_pack_document_read",
    "hala_symbolic_formal_delivery_asset_digests",
    "hala_symbolic_formal_delivery_asset_digest_find",
    "hala_symbolic_formal_delivery_category_assets",
    "hala_symbolic_formal_checked_in_asset_drifts",
    "hala_symbolic_formal_checked_in_asset_drift_find",
    "hala_symbolic_formal_external_bridge_find",
    "hala_symbolic_formal_external_bridges",
    "hala_symbolic_formal_external_bridge_documents",
    "hala_symbolic_formal_external_bridge_document",
    "hala_symbolic_formal_external_bridge_document_read",
    "hala_symbolic_formal_hardware_path_find",
    "hala_symbolic_formal_hardware_paths",
    "hala_symbolic_formal_capability_commitments",
    "hala_symbolic_formal_capability_commitment_find",
    "hala_symbolic_formal_capability_commitment_documents",
    "hala_symbolic_formal_capability_commitment_document",
    "hala_symbolic_formal_capability_commitment_document_read",
    "hala_symbolic_formal_cross_module_packet",
    "hala_symbolic_formal_first_usable_packet",
    "hala_symbolic_formal_foundation_delivery_audit",
    "hala_symbolic_formal_object_payload",
    "hala_symbolic_formal_foundation_freeze_snapshot",
    "hala_symbolic_formal_foundation_packet",
    "hala_symbolic_formal_hardware_promotion_evaluation",
    "hala_symbolic_formal_hybrid_symbolic_numeric_sample",
    "hala_symbolic_formal_modeling_domain_capability",
    "hala_symbolic_formal_parser_asset_load_capability",
    "hala_symbolic_formal_performance_closure_packet",
    "hala_symbolic_formal_expression_tree_ir_teaching_sample",
    "hala_symbolic_formal_lexer_parser_reproduction_sample",
    "hala_symbolic_formal_foundation_asset_names",
    "hala_symbolic_formal_foundation_asset_paths",
    "hala_symbolic_formal_foundation_asset",
    "hala_symbolic_formal_foundation_asset_path",
    "hala_symbolic_formal_rewrite_cache_template",
    "hala_symbolic_formal_rule_strategy_capability",
    "hala_symbolic_formal_shared_binomial_result_object",
    "hala_symbolic_formal_template_asset_find",
    "hala_symbolic_formal_template_assets",
    "hala_symbolic_formal_template_asset_documents",
    "hala_symbolic_formal_template_asset_document",
    "hala_symbolic_formal_template_asset_document_read",
    "hala_symbolic_formal_stage_milestones",
    "hala_symbolic_formal_stage_milestone_find",
    "hala_symbolic_formal_stage_milestone_documents",
    "hala_symbolic_formal_stage_milestone_document",
    "hala_symbolic_formal_stage_milestone_document_read",
    "hala_symbolic_formal_hardware_path_documents",
    "hala_symbolic_formal_hardware_path_document",
    "hala_symbolic_formal_hardware_path_document_read",
    "hala_symbolic_formal_workflow_contract_find",
    "hala_symbolic_formal_workflow_contracts",
    "hala_symbolic_formal_workflow_contract_documents",
    "hala_symbolic_formal_workflow_contract_document",
    "hala_symbolic_formal_workflow_contract_document_read",
    "hala_symbolic_formal_workspace_entry",
    "hala_symbolic_formal_foundation_assets",
    "hala_symbolic_formal_foundation_asset_name_from_path",
    "hala_symbolic_formal_foundation_asset_from_path",
    "hala_symbolic_formal_foundation_asset_ledger",
    "hala_symbolic_formal_foundation_asset_ledger_find",
    "hala_symbolic_formal_foundation_asset_documents",
    "hala_symbolic_formal_foundation_asset_document",
    "hala_symbolic_formal_foundation_asset_document_read",
    "hala_symbolic_formal_foundation_manifest",
    "hala_symbolic_validate_formal_foundation_assets",
    "hala_symbolic_validate_formal_object_carriers",
    "hala_symbolic_validate_formal_asset_packs",
    "hala_symbolic_formal_assets",
    "hala_symbolic_lexer_parser_reproduction_sample",
    "hala_symbolic_asset_names",
    "hala_symbolic_asset_path",
    "hala_symbolic_reload_assets",
    "hala_symbolic_asset_text",
    "hala_symbolic_assets",
    "hala_symbolic_compare_assets",
    "hala_symbolic_node_tag_table",
    "hala_symbolic_node_tag_table_find",
    "hala_symbolic_pack_to_json",
    "hala_symbolic_performance_closure_packet",
    "hala_symbolic_performance_closure_review_commitments",
    "hala_symbolic_public_capabilities",
    "hala_symbolic_refresh_assets",
    "hala_symbolic_result_object_package",
    "hala_symbolic_rule_rewrite_cache_package",
    "hala_symbolic_shared_subexpression_index",
    "hala_symbolic_surface_packet",
    "hala_symbolic_status_catalog",
    "hala_symbolic_status_descriptor",
    "hala_symbolic_status_diagnostic_tag",
    "hala_symbolic_status_message",
    "hala_symbolic_status_name",
    "hala_symbolic_stage_milestone_find",
    "hala_symbolic_stage_milestones",
    "hala_symbolic_template_asset_find",
    "hala_symbolic_template_assets",
    "hala_symbolic_workflow_contract_find",
    "hala_symbolic_workflow_contracts",
    "hala_symbolic_workspace_entry",
    "hala_symbolic_write_asset",
]

__all__ = [name for name in __all__ if name in globals()]
