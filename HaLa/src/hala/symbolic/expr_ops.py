"""
HaLa Symbolic Expression Operations Module

SymPy-powered expression analysis, manipulation, pattern matching,
and rewriting rules. This module complements the pure-Python expression
tree in ``expression.py`` by providing advanced operations backed by SymPy.

Provides:
  - Expression traversal and structural analysis
  - Substitution (single, simultaneous, conditional)
  - Pattern matching with wildcards
  - Rewriting rules and rule-based simplification
  - Expression comparison and ordering
  - Subexpression extraction and replacement
  - Common subexpression elimination (CSE)
  - Expression complexity metrics
"""

from __future__ import annotations

from typing import (
    Any, Callable, Dict, FrozenSet, Iterable, List, Optional,
    Sequence, Set, Tuple, Union,
)

import sympy as sp
from sympy import Wild, Symbol, Dummy, Basic, Expr

# ---------------------------------------------------------------------------
# Expression traversal
# ---------------------------------------------------------------------------

def preorder_traversal(expr: Any) -> Iterable[Any]:
    """Iterate over all sub-expressions in pre-order (parent before children).

    Examples:
        >>> from hala.symbolic.core import symbols, sin
        >>> x = symbols('x')
        >>> list(preorder_traversal(sin(x) + 1))  # doctest: +SKIP
        [sin(x) + 1, 1, sin(x), x]
    """
    return sp.preorder_traversal(expr)


def postorder_traversal(expr: Any) -> Iterable[Any]:
    """Iterate over all sub-expressions in post-order (children before parent).

    Examples:
        >>> from hala.symbolic.core import symbols, sin
        >>> x = symbols('x')
        >>> list(postorder_traversal(sin(x) + 1))  # doctest: +SKIP
        [x, sin(x), 1, sin(x) + 1]
    """
    return sp.postorder_traversal(expr)


def tree(expr: Any) -> str:
    """Return a string representation of the expression tree.

    Useful for debugging and understanding expression structure.

    Examples:
        >>> from hala.symbolic.core import symbols, sin
        >>> x = symbols('x')
        >>> print(tree(sin(x) + 1))  # doctest: +SKIP
        Add: sin(x) + 1
        +-Integer: 1
        +-sin: sin(x)
          +-Symbol: x
    """
    lines: List[str] = []

    def _walk(node: Any, prefix: str = '', is_last: bool = True):
        connector = '+-' if prefix else ''
        type_name = type(node).__name__
        lines.append(f"{prefix}{connector}{type_name}: {node}")
        if isinstance(node, Basic):
            children = list(node.args)
            for i, child in enumerate(children):
                ext = '  ' if is_last else '| '
                _walk(child, prefix + ext, i == len(children) - 1)

    _walk(expr)
    return '\n'.join(lines)


def depth(expr: Any) -> int:
    """Return the depth (nesting level) of an expression tree.

    Atoms have depth 0.

    Examples:
        >>> from hala.symbolic.core import symbols, sin
        >>> x = symbols('x')
        >>> depth(x)
        0
        >>> depth(sin(x) + 1)
        2
    """
    if not isinstance(expr, Basic) or not expr.args:
        return 0
    return 1 + max(depth(a) for a in expr.args)


def count_nodes(expr: Any) -> int:
    """Count the total number of nodes in the expression tree.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> count_nodes(x**2 + 1)
        5
    """
    if not isinstance(expr, Basic):
        return 1
    return 1 + sum(count_nodes(a) for a in expr.args)


def atoms(expr: Any, *types) -> Set[Any]:
    """Return the set of atomic sub-expressions (leaves of the tree).

    Args:
        expr: Expression.
        *types: If given, filter atoms by type.

    Examples:
        >>> from hala.symbolic.core import symbols, sin
        >>> x, y = symbols('x y')
        >>> atoms(x**2 + sin(y) + 3)
        {3, x, y}
        >>> atoms(x**2 + sin(y) + 3, Symbol)
        {x, y}
    """
    if isinstance(expr, Basic):
        return expr.atoms(*types) if types else expr.atoms()
    return set()


def free_symbols(expr: Any) -> Set[Symbol]:
    """Return the set of free symbols in an expression."""
    if isinstance(expr, Basic):
        return expr.free_symbols
    return set()


def has(expr: Any, *patterns) -> bool:
    """Check if an expression contains any of the given patterns.

    Args:
        expr: Expression to search.
        *patterns: Patterns to look for (symbols, functions, types, etc.).

    Examples:
        >>> from hala.symbolic.core import symbols, sin, cos
        >>> x = symbols('x')
        >>> has(sin(x) + cos(x), sin)
        True
        >>> has(x**2 + 1, sin)
        False
    """
    if isinstance(expr, Basic):
        return expr.has(*patterns)
    return False


def find(expr: Any, query: Any, group: bool = False) -> Any:
    """Find all sub-expressions matching a query.

    Args:
        expr: Expression to search.
        query: Type, function, or pattern to match.
        group: If ``True``, group results by type.

    Returns:
        Set of matching sub-expressions (or dict if ``group=True``).

    Examples:
        >>> from hala.symbolic.core import symbols, sin, cos
        >>> x = symbols('x')
        >>> find(sin(x) + cos(x) + sin(2*x), sin)
        {sin(x), sin(2*x)}
    """
    if isinstance(expr, Basic):
        return expr.find(query, group=group)
    return set()

# ---------------------------------------------------------------------------
# Substitution
# ---------------------------------------------------------------------------

def subs(expr: Any, *args, **kwargs) -> Any:
    """Substitute values into an expression.

    Supports multiple calling conventions:
      - ``subs(expr, old, new)`` -- single substitution.
      - ``subs(expr, {old1: new1, old2: new2})`` -- simultaneous substitution.
      - ``subs(expr, [(old1, new1), (old2, new2)])`` -- sequential substitution.

    Args:
        expr: Expression.
        *args: Substitution specification.

    Returns:
        Expression after substitution.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x, y = symbols('x y')
        >>> subs(x**2 + y, x, 3)
        y + 9
        >>> subs(x + y, {x: 1, y: 2})
        3
    """
    if isinstance(expr, Basic):
        return expr.subs(*args, **kwargs)
    return expr


def replace(
    expr: Any,
    query: Any,
    value: Any,
    *,
    map: bool = False,
    simultaneous: bool = False,
    exact: bool = False,
) -> Any:
    """Replace sub-expressions matching a query.

    More powerful than ``subs`` -- supports type-based and function-based
    matching.

    Args:
        expr: Expression.
        query: What to match (type, function, or Wild pattern).
        value: Replacement (expression or function).
        map: If ``True``, also return the replacement mapping.
        simultaneous: Replace all matches at once.
        exact: Require exact match (no partial).

    Returns:
        Replaced expression (or ``(expr, mapping)`` if ``map=True``).

    Examples:
        >>> from hala.symbolic.core import symbols, sin, cos
        >>> x = symbols('x')
        >>> replace(sin(x) + cos(x), sin, cos)
        2*cos(x)
    """
    if isinstance(expr, Basic):
        return expr.replace(query, value, map=map, simultaneous=simultaneous, exact=exact)
    return expr


def xreplace(expr: Any, rule: Dict[Any, Any]) -> Any:
    """Exact structural replacement (no mathematical equivalence checking).

    Faster than ``subs`` but only matches exact sub-expression objects.

    Args:
        expr: Expression.
        rule: Replacement dictionary.

    Returns:
        Expression after replacement.
    """
    if isinstance(expr, Basic):
        return expr.xreplace(rule)
    return expr


def conditional_subs(
    expr: Any,
    old: Any,
    new: Any,
    condition: Callable[[Any], bool],
) -> Any:
    """Substitute only where a condition is met.

    Args:
        expr: Expression.
        old: Pattern to match.
        new: Replacement.
        condition: Function that takes the matched sub-expression and returns
            ``True`` if the substitution should be applied.

    Returns:
        Expression after conditional substitution.
    """
    if not isinstance(expr, Basic):
        return expr

    def _replacer(node):
        if node == old and condition(node):
            return new
        if isinstance(node, Basic) and node.args:
            new_args = tuple(conditional_subs(a, old, new, condition) for a in node.args)
            if new_args != node.args:
                return node.func(*new_args)
        return node

    return _replacer(expr)

# ---------------------------------------------------------------------------
# Pattern matching
# ---------------------------------------------------------------------------

def match(expr: Any, pattern: Any) -> Optional[Dict[Any, Any]]:
    """Match an expression against a pattern with wildcards.

    Wildcards are created with ``Wild('name')``.

    Args:
        expr: Expression to match.
        pattern: Pattern containing ``Wild`` symbols.

    Returns:
        Dictionary of matched wildcards, or ``None`` if no match.

    Examples:
        >>> from hala.symbolic.core import symbols, Wild, sin
        >>> x = symbols('x')
        >>> a, b = Wild('a'), Wild('b')
        >>> match(3*x + 5, a*x + b)
        {a_: 3, b_: 5}
        >>> match(sin(x), sin(a))
        {a_: x}
    """
    if isinstance(expr, Basic):
        return expr.match(pattern)
    return None


def matches(expr: Any, pattern: Any, repl_dict: Optional[Dict] = None) -> Optional[Dict]:
    """Extended pattern matching with an initial replacement dictionary.

    Args:
        expr: Expression.
        pattern: Pattern.
        repl_dict: Initial bindings for wildcards.

    Returns:
        Updated replacement dictionary, or ``None``.
    """
    if isinstance(expr, Basic):
        if repl_dict is None:
            repl_dict = {}
        return pattern.matches(expr, repl_dict)
    return None


def wild(name: str, exclude: Optional[List] = None, properties: Optional[List] = None) -> Wild:
    """Create a Wild symbol for pattern matching.

    Args:
        name: Name of the wildcard.
        exclude: List of expressions that should not match.
        properties: List of predicates the match must satisfy.

    Returns:
        A ``Wild`` symbol.

    Examples:
        >>> a = wild('a', exclude=[0])
        >>> b = wild('b', properties=[lambda x: x.is_integer])
    """
    kw: Dict[str, Any] = {}
    if exclude is not None:
        kw['exclude'] = exclude
    if properties is not None:
        kw['properties'] = properties
    return Wild(name, **kw)


def match_all(expr: Any, pattern: Any) -> List[Dict[Any, Any]]:
    """Find all sub-expressions that match a pattern.

    Args:
        expr: Expression to search.
        pattern: Pattern with wildcards.

    Returns:
        List of match dictionaries.

    Examples:
        >>> from hala.symbolic.core import symbols, Wild, sin, cos
        >>> x = symbols('x')
        >>> a = Wild('a')
        >>> match_all(sin(x) + sin(2*x) + cos(x), sin(a))
        [{a_: x}, {a_: 2*x}]
    """
    results = []
    if not isinstance(expr, Basic):
        return results

    for node in preorder_traversal(expr):
        if isinstance(node, Basic):
            m = node.match(pattern)
            if m is not None:
                results.append(m)
    return results

# ---------------------------------------------------------------------------
# Rewriting rules
# ---------------------------------------------------------------------------

class RewriteRule:
    """A named rewriting rule: pattern -> replacement.

    Attributes:
        name: Human-readable name.
        pattern: Expression pattern with wildcards.
        replacement: Replacement expression (may reference wildcards).
        condition: Optional predicate on the match dictionary.
    """

    def __init__(
        self,
        name: str,
        pattern: Any,
        replacement: Any,
        condition: Optional[Callable[[Dict], bool]] = None,
    ):
        self.name = name
        self.pattern = pattern
        self.replacement = replacement
        self.condition = condition

    def __repr__(self) -> str:
        return f"RewriteRule({self.name!r}: {self.pattern} -> {self.replacement})"

    def apply(self, expr: Any) -> Tuple[Any, bool]:
        """Try to apply this rule to *expr*.

        Returns:
            ``(new_expr, changed)``
        """
        if not isinstance(expr, Basic):
            return expr, False

        m = expr.match(self.pattern)
        if m is not None:
            if self.condition is None or self.condition(m):
                new_expr = self.replacement.subs(m)
                return new_expr, True
        return expr, False

    def apply_recursive(self, expr: Any, max_depth: int = 100) -> Any:
        """Apply this rule recursively throughout the expression tree."""
        if not isinstance(expr, Basic):
            return expr

        # Bottom-up application
        if expr.args:
            new_args = tuple(self.apply_recursive(a, max_depth) for a in expr.args)
            if new_args != expr.args:
                expr = expr.func(*new_args)

        new_expr, changed = self.apply(expr)
        if changed and max_depth > 0:
            return self.apply_recursive(new_expr, max_depth - 1)
        return new_expr


class RuleSet:
    """A collection of rewriting rules applied in sequence.

    Examples:
        >>> from hala.symbolic.core import symbols, Wild, sin
        >>> import sympy as sp
        >>> x = symbols('x')
        >>> a = Wild('a')
        >>> rules = RuleSet([
        ...     RewriteRule('sin(0)', sin(a), sp.Integer(0),
        ...                 condition=lambda m: m[a] == 0),
        ... ])
    """

    def __init__(self, rules: Optional[List[RewriteRule]] = None):
        self.rules: List[RewriteRule] = list(rules) if rules else []

    def add(self, rule: RewriteRule) -> None:
        """Add a rule to the set."""
        self.rules.append(rule)

    def remove(self, name: str) -> None:
        """Remove a rule by name."""
        self.rules = [r for r in self.rules if r.name != name]

    def apply(self, expr: Any, *, max_iterations: int = 10) -> Any:
        """Apply all rules repeatedly until no more changes occur.

        Args:
            expr: Expression.
            max_iterations: Safety limit.

        Returns:
            Rewritten expression.
        """
        for _ in range(max_iterations):
            changed = False
            for rule in self.rules:
                new_expr = rule.apply_recursive(expr)
                if new_expr != expr:
                    expr = new_expr
                    changed = True
            if not changed:
                break
        return expr

    def __repr__(self) -> str:
        return f"RuleSet({len(self.rules)} rules)"

    def __len__(self) -> int:
        return len(self.rules)


def rewrite(expr: Any, *args, **kwargs) -> Any:
    """Rewrite an expression in terms of other functions.

    This delegates to SymPy's ``rewrite`` method.

    Args:
        expr: Expression.
        *args: Target function(s) to rewrite in terms of.

    Examples:
        >>> from hala.symbolic.core import symbols, tan, sin, cos
        >>> x = symbols('x')
        >>> rewrite(tan(x), sin, cos)  # doctest: +SKIP
        sin(x)/cos(x)
    """
    if isinstance(expr, Basic):
        return expr.rewrite(*args, **kwargs)
    return expr

# ---------------------------------------------------------------------------
# Common subexpression elimination
# ---------------------------------------------------------------------------

def cse(
    exprs: Union[Any, List[Any]],
    *,
    symbols_gen: Optional[Iterable] = None,
    optimizations: Optional[List] = None,
    order: str = 'canonical',
) -> Tuple[List[Tuple[Any, Any]], List[Any]]:
    """Perform common subexpression elimination.

    Identifies repeated sub-expressions and replaces them with temporary
    variables, reducing redundant computation.

    Args:
        exprs: Expression or list of expressions.
        symbols_gen: Generator for temporary variable names.
        optimizations: List of ``(pre, post)`` optimization functions.
        order: Ordering strategy (``'canonical'`` or ``'none'``).

    Returns:
        ``(replacements, reduced_exprs)`` where *replacements* is a list
        of ``(symbol, sub_expr)`` pairs.

    Examples:
        >>> from hala.symbolic.core import symbols, sin
        >>> x, y = symbols('x y')
        >>> cse(sin(x) + sin(x)*cos(x))  # doctest: +SKIP
        ([(x0, sin(x))], [x0*cos(x) + x0])
    """
    kw: Dict[str, Any] = {'order': order}
    if symbols_gen is not None:
        kw['symbols'] = symbols_gen
    if optimizations is not None:
        kw['optimizations'] = optimizations
    return sp.cse(exprs, **kw)

# ---------------------------------------------------------------------------
# Expression comparison and ordering
# ---------------------------------------------------------------------------

def equals(a: Any, b: Any, *, failing_expression: bool = False) -> Optional[bool]:
    """Check if two expressions are mathematically equal.

    This is more thorough than ``==`` (which checks structural equality).
    It tries simplification and numerical evaluation.

    Args:
        a: First expression.
        b: Second expression.
        failing_expression: If ``True``, return the failing expression
            instead of ``None`` on inconclusive result.

    Returns:
        ``True``, ``False``, or ``None`` (inconclusive).

    Examples:
        >>> from hala.symbolic.core import symbols, sin, cos
        >>> x = symbols('x')
        >>> equals(sin(x)**2 + cos(x)**2, 1)
        True
    """
    if isinstance(a, Basic) and isinstance(b, Basic):
        return a.equals(b, failing_expression=failing_expression)
    if isinstance(a, Basic):
        return a.equals(b)
    return a == b


def structural_eq(a: Any, b: Any) -> bool:
    """Check if two expressions are structurally identical.

    This is the same as Python ``==`` for SymPy objects.
    """
    return a == b


def is_simpler(a: Any, b: Any) -> bool:
    """Return ``True`` if *a* is simpler than *b* by operation count."""
    return sp.count_ops(a) < sp.count_ops(b)


def complexity(expr: Any) -> int:
    """Return a complexity score for an expression (operation count)."""
    return int(sp.count_ops(expr))

# ---------------------------------------------------------------------------
# Expression decomposition
# ---------------------------------------------------------------------------

def as_numer_denom(expr: Any) -> Tuple[Any, Any]:
    """Split an expression into numerator and denominator.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> as_numer_denom(1/x + 1)
        (x + 1, x)
    """
    if isinstance(expr, Basic):
        return expr.as_numer_denom()
    return (expr, 1)


def as_real_imag(expr: Any) -> Tuple[Any, Any]:
    """Split an expression into real and imaginary parts.

    Examples:
        >>> from hala.symbolic.core import symbols, I
        >>> x = symbols('x', real=True)
        >>> as_real_imag(x + 2*I)
        (x, 2)
    """
    if isinstance(expr, Basic):
        return expr.as_real_imag()
    if isinstance(expr, complex):
        return (expr.real, expr.imag)
    return (expr, 0)


def as_base_exp(expr: Any) -> Tuple[Any, Any]:
    """Split an expression into base and exponent.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> as_base_exp(x**3)
        (x, 3)
    """
    if isinstance(expr, Basic):
        return expr.as_base_exp()
    return (expr, sp.S.One)


def as_coeff_mul(expr: Any) -> Tuple[Any, Tuple]:
    """Split into coefficient and multiplicative factors.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> as_coeff_mul(3*x**2)
        (3, (x**2,))
    """
    if isinstance(expr, Basic):
        return expr.as_coeff_Mul()
    return (expr, ())


def as_coeff_add(expr: Any) -> Tuple[Any, Tuple]:
    """Split into constant term and additive terms.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> as_coeff_add(x**2 + 3)
        (3, (x**2,))
    """
    if isinstance(expr, Basic):
        return expr.as_coeff_Add()
    return (expr, ())


def as_ordered_terms(expr: Any, **kwargs) -> List[Any]:
    """Return the terms of an expression in canonical order.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> as_ordered_terms(x**2 + 3*x + 1)
        [x**2, 3*x, 1]
    """
    if isinstance(expr, Basic):
        return expr.as_ordered_terms(**kwargs)
    return [expr]


def as_ordered_factors(expr: Any, **kwargs) -> List[Any]:
    """Return the factors of an expression in canonical order."""
    if isinstance(expr, Basic):
        return expr.as_ordered_factors(**kwargs)
    return [expr]


def as_powers_dict(expr: Any) -> Dict[Any, Any]:
    """Return a dictionary of ``{base: exponent}`` for a product.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x, y = symbols('x y')
        >>> as_powers_dict(x**2 * y**3)
        {x: 2, y: 3}
    """
    if isinstance(expr, Basic):
        return expr.as_powers_dict()
    return {expr: 1}


def as_coefficients_dict(expr: Any) -> Dict[Any, Any]:
    """Return a dictionary of ``{term: coefficient}`` for a sum.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x, y = symbols('x y')
        >>> as_coefficients_dict(3*x + 2*y + 1)
        {1: 1, x: 3, y: 2}
    """
    if isinstance(expr, Basic):
        return expr.as_coefficients_dict()
    return {1: expr}

# ---------------------------------------------------------------------------
# Expression construction helpers
# ---------------------------------------------------------------------------

def SymAdd(*args) -> Any:
    """Construct a sum expression (SymPy Add)."""
    return sp.Add(*args)


def SymMul(*args) -> Any:
    """Construct a product expression (SymPy Mul)."""
    return sp.Mul(*args)


def SymPow(base: Any, exp: Any) -> Any:
    """Construct a power expression (SymPy Pow)."""
    return sp.Pow(base, exp)


def UnevaluatedExpr(expr: Any) -> Any:
    """Wrap an expression to prevent automatic evaluation.

    Useful when you want to preserve a specific form.

    Examples:
        >>> from hala.symbolic.core import symbols
        >>> x = symbols('x')
        >>> UnevaluatedExpr(1/3)  # stays as 1/3, not 0.333...
    """
    return sp.UnevaluatedExpr(expr)

# ---------------------------------------------------------------------------
# Expression manipulation utilities
# ---------------------------------------------------------------------------

def collect_const(expr: Any, *args) -> Any:
    """Collect numerical constants in an expression."""
    return sp.collect_const(expr, *args)


def rcollect(expr: Any, *syms) -> Any:
    """Recursively collect terms."""
    return sp.rcollect(expr, *syms)


def separatevars(expr: Any, symbols: Optional[List] = None, **kwargs) -> Any:
    """Separate variables in a multiplicative expression.

    Examples:
        >>> from hala.symbolic.core import symbols, sin, cos
        >>> x, y = symbols('x y')
        >>> separatevars(sin(x)*cos(y))
        sin(x)*cos(y)
    """
    kw = dict(**kwargs)
    if symbols is not None:
        kw['symbols'] = symbols
    return sp.separatevars(expr, **kw)


def nfloat(expr: Any, n: int = 15, exponent: bool = False) -> Any:
    """Convert all Rational numbers in an expression to Float."""
    return sp.nfloat(expr, n, exponent=exponent)


def posify(expr: Any) -> Tuple[Any, Dict]:
    """Replace symbols with positive Dummy symbols.

    Useful for simplification when positivity is assumed.

    Returns:
        ``(new_expr, replacement_dict)``
    """
    return sp.posify(expr)


def bottom_up(expr: Any, func: Callable, atoms: bool = False) -> Any:
    """Apply a function bottom-up through the expression tree.

    Args:
        expr: Expression.
        func: Function to apply to each node.
        atoms: If ``True``, also apply to atoms.

    Returns:
        Transformed expression.
    """
    return sp.bottom_up(expr, func, atoms=atoms)


def walk(expr: Any, func: Callable) -> Any:
    """Apply a function to each node in the expression tree (top-down).

    Args:
        expr: Expression.
        func: Function ``f(node) -> node``.

    Returns:
        Transformed expression.
    """
    if not isinstance(expr, Basic):
        return func(expr)

    new_expr = func(expr)
    if new_expr != expr:
        return new_expr

    if expr.args:
        new_args = tuple(walk(a, func) for a in expr.args)
        if new_args != expr.args:
            return expr.func(*new_args)
    return expr

# ---------------------------------------------------------------------------
# __all__
# ---------------------------------------------------------------------------

__all__ = [
    # Traversal
    "preorder_traversal", "postorder_traversal",
    "tree", "depth", "count_nodes",
    "atoms", "free_symbols",
    "has", "find",

    # Substitution
    "subs", "replace", "xreplace", "conditional_subs",

    # Pattern matching
    "match", "matches", "wild", "match_all",

    # Rewriting
    "RewriteRule", "RuleSet", "rewrite",

    # CSE
    "cse",

    # Comparison
    "equals", "structural_eq", "is_simpler", "complexity",

    # Decomposition
    "as_numer_denom", "as_real_imag", "as_base_exp",
    "as_coeff_mul", "as_coeff_add",
    "as_ordered_terms", "as_ordered_factors",
    "as_powers_dict", "as_coefficients_dict",

    # Construction
    "SymAdd", "SymMul", "SymPow", "UnevaluatedExpr",

    # Manipulation
    "collect_const", "rcollect", "separatevars",
    "nfloat", "posify",
    "bottom_up", "walk",
]
