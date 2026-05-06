"""
Self-hosted expression operations for the pure symbolic engine.

This module provides a small but production-usable subset of the SymPy-backed
``expr_ops`` surface for the no-SymPy fallback path. It stays within the
foundation-freeze object model defined by ``expression.py``,
``calculus_pure.py``, and ``solvers_pure.py``.
"""

from __future__ import annotations

from copy import copy
from itertools import count
from typing import Any, Callable, Dict, FrozenSet, Iterable, Iterator, List, Optional, Sequence, Set, Tuple, Union

from hala.symbolic.expression import (
    Expr,
    Symbol,
    Integer,
    Rational,
    Float,
    NamedConstant,
    Constant,
    BinaryOp,
    UnaryOp,
    Add,
    Sub,
    Mul,
    Div,
    Pow,
    Neg,
    Sin,
    Cos,
    Tan,
    Exp,
    Ln,
    Log,
    Sqrt,
    Sinh,
    Cosh,
    Tanh,
    Asin,
    Acos,
    Atan,
    pi,
    e,
    E,
    I,
    _to_expr,
)
from hala.symbolic.calculus_pure import BigO, Limit, Sum, Product, Factorial, Integral
from hala.symbolic.solvers_pure import Eq


_NODE_TYPES = (Expr, Eq, BigO)
_ATOMIC_TYPES = (Symbol, Constant, NamedConstant)
_EPSILON = 1e-12
_MISSING = object()
_REWRITE_TARGET_ALIASES = {
    "sin": "sin",
    "sine": "sin",
    "cos": "cos",
    "cosine": "cos",
    "tan": "tan",
    "tangent": "tan",
    "exp": "exp",
    "exponential": "exp",
    "ln": "ln",
    "log": "log",
    "logarithm": "log",
    "sqrt": "sqrt",
    "root": "sqrt",
    "pow": "pow",
    "power": "pow",
    "sinh": "sinh",
    "cosh": "cosh",
    "tanh": "tanh",
}


class Wild(Symbol):
    """Self-hosted wildcard used for structural pattern matching."""

    def __init__(
        self,
        name: str,
        *,
        exclude: Optional[Sequence[Any]] = None,
        properties: Optional[Sequence[Callable[[Any], bool]]] = None,
    ):
        super().__init__(name)
        self.exclude = tuple(exclude or ())
        self.properties = tuple(properties or ())

    def __repr__(self) -> str:
        return f"{self.name}_"

    def __eq__(self, other: Any) -> bool:
        if not isinstance(other, Wild):
            return False
        return (
            self.name == other.name
            and self.exclude == other.exclude
            and self.properties == other.properties
        )

    def __hash__(self) -> int:
        return hash(
            (
                "Wild",
                self.name,
                self.exclude,
                tuple(id(prop) for prop in self.properties),
            )
        )


class UnevaluatedExpr(Expr):
    """Keep a subtree wrapped without triggering local simplification."""

    def __init__(self, expr: Any):
        self.expr = _coerce_expr(expr)

    def __repr__(self) -> str:
        return f"UnevaluatedExpr({self.expr!r})"

    def __eq__(self, other: Any) -> bool:
        return isinstance(other, UnevaluatedExpr) and self.expr == other.expr

    def __hash__(self) -> int:
        return hash(("UnevaluatedExpr", self.expr))

    @property
    def free_symbols(self) -> Set[Symbol]:
        return set(getattr(self.expr, "free_symbols", set()))

    def eval(self, env: Dict[Symbol, float] = None) -> float:
        return self.expr.eval(env)

    def diff(self, var: Symbol) -> "UnevaluatedExpr":
        return UnevaluatedExpr(self.expr.diff(var))

    def subs(self, substitutions: Dict[Symbol, Any]) -> "UnevaluatedExpr":
        return UnevaluatedExpr(subs(self.expr, substitutions))

    def simplify(self) -> "UnevaluatedExpr":
        return self


def _is_node(value: Any) -> bool:
    return isinstance(value, _NODE_TYPES)


def _coerce_expr(value: Any) -> Expr:
    if isinstance(value, Expr):
        return value
    return _to_expr(value)


def _coerce_like(value: Any, reference: Any) -> Any:
    if isinstance(reference, Expr):
        return _coerce_expr(value)
    return value


def _iter_child_items(node: Any) -> Iterator[Tuple[str, Any]]:
    if not _is_node(node):
        return
    for name, value in vars(node).items():
        if name.startswith("_"):
            continue
        if _is_node(value):
            yield name, value
        elif isinstance(value, (list, tuple)):
            for item in value:
                if _is_node(item):
                    yield name, item


def _iter_children(node: Any) -> Iterator[Any]:
    for _, child in _iter_child_items(node):
        yield child


def _has_children(node: Any) -> bool:
    return next(_iter_children(node), None) is not None


def _clone_with_updates(node: Any, updates: Dict[str, Any]) -> Any:
    if not updates:
        return node
    clone = copy(node)
    for name, value in updates.items():
        setattr(clone, name, value)
    if hasattr(clone, "_hash_cache"):
        clone._hash_cache = None
    return clone


def _map_children(node: Any, mapper: Callable[[Any], Any]) -> Any:
    if not _is_node(node):
        return node

    updates: Dict[str, Any] = {}
    changed = False

    for name, value in vars(node).items():
        if name.startswith("_"):
            continue

        if _is_node(value):
            new_value = mapper(value)
            if new_value != value:
                updates[name] = _coerce_like(new_value, value)
                changed = True
            continue

        if isinstance(value, (list, tuple)):
            rebuilt = []
            local_changed = False
            has_symbolic = False
            for item in value:
                if _is_node(item):
                    has_symbolic = True
                    new_item = mapper(item)
                    rebuilt.append(_coerce_like(new_item, item))
                    if new_item != item:
                        local_changed = True
                else:
                    rebuilt.append(item)
            if has_symbolic and local_changed:
                updates[name] = type(value)(rebuilt)
                changed = True

    if not changed:
        return node
    return _clone_with_updates(node, updates)


def preorder_traversal(expr: Any) -> Iterable[Any]:
    """Iterate over all sub-expressions in pre-order."""

    def _walk(node: Any) -> Iterator[Any]:
        yield node
        if _is_node(node):
            for child in _iter_children(node):
                yield from _walk(child)

    return _walk(expr)


def postorder_traversal(expr: Any) -> Iterable[Any]:
    """Iterate over all sub-expressions in post-order."""

    def _walk(node: Any) -> Iterator[Any]:
        if _is_node(node):
            for child in _iter_children(node):
                yield from _walk(child)
        yield node

    return _walk(expr)


def tree(expr: Any) -> str:
    """Return a string representation of the expression tree."""

    lines: List[str] = []

    def _walk(node: Any, prefix: str = "", is_last: bool = True) -> None:
        connector = "+-" if prefix else ""
        lines.append(f"{prefix}{connector}{type(node).__name__}: {node}")
        children = list(_iter_children(node)) if _is_node(node) else []
        for index, child in enumerate(children):
            extension = "  " if is_last else "| "
            _walk(child, prefix + extension, index == len(children) - 1)

    _walk(expr)
    return "\n".join(lines)


def depth(expr: Any) -> int:
    """Return the depth of an expression tree."""
    if not _is_node(expr) or not _has_children(expr):
        return 0
    return 1 + max(depth(child) for child in _iter_children(expr))


def count_nodes(expr: Any) -> int:
    """Count the total number of nodes in an expression tree."""
    if not _is_node(expr):
        return 1
    return 1 + sum(count_nodes(child) for child in _iter_children(expr))


def atoms(expr: Any, *types: Any) -> Set[Any]:
    """Return the set of leaf nodes."""
    results: Set[Any] = set()
    for node in preorder_traversal(expr):
        if _is_node(node) and _has_children(node):
            continue
        if types and not isinstance(node, types):
            continue
        results.add(node)
    return results


def free_symbols(expr: Any) -> Set[Symbol]:
    """Return the set of free symbols in an expression."""
    if hasattr(expr, "free_symbols"):
        return set(expr.free_symbols)
    return set()


def _matches_query(node: Any, query: Any, *, exact: bool = False) -> bool:
    if isinstance(query, type):
        return isinstance(node, query)
    if callable(query) and not _is_node(query):
        try:
            return bool(query(node))
        except Exception:
            return False
    if exact:
        return node == query
    if node == query:
        return True
    return match(node, query) is not None


def has(expr: Any, *patterns: Any) -> bool:
    """Check if an expression contains any of the given patterns."""
    for node in preorder_traversal(expr):
        for pattern in patterns:
            if _matches_query(node, pattern):
                return True
    return False


def find(expr: Any, query: Any, group: bool = False) -> Any:
    """Find all sub-expressions matching a query."""
    if not group:
        results: Set[Any] = set()
        for node in preorder_traversal(expr):
            if _matches_query(node, query):
                results.add(node)
        return results

    grouped: Dict[type, Set[Any]] = {}
    for node in preorder_traversal(expr):
        if _matches_query(node, query):
            grouped.setdefault(type(node), set()).add(node)
    return grouped


def _apply_substitution_rules(expr: Any, rules: Sequence[Tuple[Any, Any]]) -> Any:
    result = expr
    for old, new in rules:
        result = xreplace(result, {old: new})
    return result


def subs(expr: Any, *args: Any, **kwargs: Any) -> Any:
    """Substitute values into an expression."""
    if kwargs:
        raise TypeError("keyword substitutions are not supported by the pure fallback")

    if len(args) == 1:
        mapping = args[0]
        if isinstance(mapping, dict):
            rules = list(mapping.items())
        else:
            rules = list(mapping)
    elif len(args) == 2:
        rules = [(args[0], args[1])]
    else:
        raise TypeError("subs expects either (expr, old, new) or (expr, mapping)")

    return _apply_substitution_rules(expr, rules)


def xreplace(expr: Any, rule: Dict[Any, Any]) -> Any:
    """Exact structural replacement."""
    if expr in rule:
        return rule[expr]
    if not _is_node(expr):
        return expr
    return _map_children(expr, lambda child: xreplace(child, rule))


def conditional_subs(
    expr: Any,
    old: Any,
    new: Any,
    condition: Callable[[Any], bool],
) -> Any:
    """Substitute only when the condition accepts the matched node."""

    def _visitor(node: Any) -> Any:
        if node == old and condition(node):
            return _coerce_like(new, node)
        return node

    return bottom_up(expr, _visitor, atoms=True)


def _wild_accepts(pattern: Wild, value: Any) -> bool:
    for excluded in pattern.exclude:
        if value == excluded:
            return False
    for predicate in pattern.properties:
        try:
            if not predicate(value):
                return False
        except Exception:
            return False
    return True


def _match_value(value: Any, pattern: Any, bindings: Dict[Wild, Any]) -> Optional[Dict[Wild, Any]]:
    if isinstance(pattern, Wild):
        if not _wild_accepts(pattern, value):
            return None
        if pattern in bindings:
            return bindings if bindings[pattern] == value else None
        new_bindings = dict(bindings)
        new_bindings[pattern] = value
        return new_bindings

    if isinstance(pattern, (list, tuple)):
        if not isinstance(value, type(pattern)) or len(value) != len(pattern):
            return None
        current = dict(bindings)
        for candidate, child_pattern in zip(value, pattern):
            current = _match_value(candidate, child_pattern, current)
            if current is None:
                return None
        return current

    if _is_node(pattern):
        if not _is_node(value) or type(value) is not type(pattern):
            return None
        current = dict(bindings)
        for name, child_pattern in vars(pattern).items():
            if name.startswith("_"):
                continue
            child_value = getattr(value, name, _MISSING)
            if child_value is _MISSING:
                return None
            current = _match_value(child_value, child_pattern, current)
            if current is None:
                return None
        return current

    return dict(bindings) if value == pattern else None


def match(expr: Any, pattern: Any) -> Optional[Dict[Any, Any]]:
    """Match an expression against a pattern with wildcards."""
    bindings = _match_value(expr, pattern, {})
    if bindings is None:
        return None
    return bindings


def matches(expr: Any, pattern: Any, repl_dict: Optional[Dict[Any, Any]] = None) -> Optional[Dict]:
    """Extended pattern matching with an initial replacement dictionary."""
    bindings = dict(repl_dict or {})
    result = _match_value(expr, pattern, bindings)
    if result is None:
        return None
    return result


def wild(
    name: str,
    exclude: Optional[List[Any]] = None,
    properties: Optional[List[Callable[[Any], bool]]] = None,
) -> Wild:
    """Create a wildcard symbol for pure-engine matching."""
    return Wild(name, exclude=exclude, properties=properties)


def match_all(expr: Any, pattern: Any) -> List[Dict[Any, Any]]:
    """Find all sub-expressions that match a pattern."""
    results: List[Dict[Any, Any]] = []
    for node in preorder_traversal(expr):
        bindings = match(node, pattern)
        if bindings is not None:
            results.append(bindings)
    return results


def _instantiate_replacement(replacement: Any, bindings: Optional[Dict[Any, Any]], node: Any) -> Any:
    if callable(replacement):
        if bindings is not None:
            try:
                return replacement(bindings)
            except TypeError:
                pass
        return replacement(node)
    if bindings:
        return xreplace(replacement, bindings)
    return replacement


class RewriteRule:
    """A named rewriting rule: pattern -> replacement."""

    def __init__(
        self,
        name: str,
        pattern: Any,
        replacement: Any,
        condition: Optional[Callable[[Dict[Any, Any]], bool]] = None,
    ):
        self.name = name
        self.pattern = pattern
        self.replacement = replacement
        self.condition = condition

    def __repr__(self) -> str:
        return f"RewriteRule({self.name!r}: {self.pattern} -> {self.replacement})"

    def apply(self, expr: Any) -> Tuple[Any, bool]:
        if not _is_node(expr):
            return expr, False
        bindings = match(expr, self.pattern)
        if bindings is None:
            return expr, False
        if self.condition is not None and not self.condition(bindings):
            return expr, False
        new_expr = _instantiate_replacement(self.replacement, bindings, expr)
        return _coerce_like(new_expr, expr), True

    def apply_recursive(self, expr: Any, max_depth: int = 100) -> Any:
        if not _is_node(expr):
            return expr
        rewritten = _map_children(expr, lambda child: self.apply_recursive(child, max_depth))
        new_expr, changed = self.apply(rewritten)
        if changed and max_depth > 0:
            return self.apply_recursive(new_expr, max_depth - 1)
        return rewritten if not changed else new_expr


class RuleSet:
    """A collection of rewriting rules applied in sequence."""

    def __init__(self, rules: Optional[List[RewriteRule]] = None):
        self.rules: List[RewriteRule] = list(rules) if rules else []

    def add(self, rule: RewriteRule) -> None:
        self.rules.append(rule)

    def remove(self, name: str) -> None:
        self.rules = [rule for rule in self.rules if rule.name != name]

    def apply(self, expr: Any, *, max_iterations: int = 10) -> Any:
        result = expr
        for _ in range(max_iterations):
            changed = False
            for rule in self.rules:
                new_result = rule.apply_recursive(result)
                if new_result != result:
                    result = new_result
                    changed = True
            if not changed:
                break
        return result

    def __repr__(self) -> str:
        return f"RuleSet({len(self.rules)} rules)"

    def __len__(self) -> int:
        return len(self.rules)


def rewrite(expr: Any, *args: Any, **kwargs: Any) -> Any:
    """Rewrite an expression in terms of alternate primitive functions.

    The pure fallback does not try to mirror the full SymPy rewrite system.
    Instead it provides a deterministic subset for the function families that
    already exist in the self-hosted expression tree:

    - ``tan`` -> ``sin/cos``
    - ``sin``, ``cos``, ``tan``, ``sinh``, ``cosh``, ``tanh`` -> ``exp``
    - ``tanh`` -> ``sinh/cosh``
    - ``exp`` -> ``sinh + cosh``
    - ``sqrt`` -> power form
    - arbitrary-base ``log`` -> ``ln`` quotient
    - inverse trigonometric functions -> logarithmic form

    ``deep=True`` (default) rewrites bottom-up through the tree until a fixed
    point is reached or the iteration budget is exhausted.
    """

    deep = bool(kwargs.pop("deep", True))
    max_iterations = int(kwargs.pop("max_iterations", 8))
    targets = _rewrite_target_set(args)
    if not targets:
        return expr

    def _rewrite_once(node: Any) -> Any:
        rewritten = _rewrite_node(node, targets)
        return _coerce_like(rewritten, node)

    if not deep or not _is_node(expr):
        if not _is_node(expr):
            return expr
        return _rewrite_once(expr)

    result = expr
    for _ in range(max_iterations):
        rewritten = bottom_up(result, _rewrite_once)
        if rewritten == result:
            break
        result = rewritten
    return result


def _rewrite_target_set(targets: Sequence[Any]) -> FrozenSet[str]:
    normalized = []
    for target in targets:
        name = _rewrite_target_name(target)
        if name is None:
            continue
        alias = _REWRITE_TARGET_ALIASES.get(name)
        if alias is not None:
            normalized.append(alias)
    return frozenset(normalized)


def _rewrite_target_name(target: Any) -> Optional[str]:
    if isinstance(target, str):
        return target.strip().lower()
    if isinstance(target, type):
        return target.__name__.lower()
    name = getattr(target, "__name__", None)
    if isinstance(name, str):
        return name.lower()
    if isinstance(target, Expr):
        return type(target).__name__.lower()
    return None


def _rewrite_node(node: Any, targets: FrozenSet[str]) -> Any:
    if not isinstance(node, Expr):
        return node

    if "exp" in targets:
        rewritten = _rewrite_to_exp(node)
        if rewritten is not None:
            return rewritten

    if "ln" in targets or "log" in targets:
        rewritten = _rewrite_to_logarithms(node)
        if rewritten is not None:
            return rewritten

    if "sin" in targets or "cos" in targets:
        rewritten = _rewrite_to_trig_ratio(node)
        if rewritten is not None:
            return rewritten

    if "sinh" in targets or "cosh" in targets:
        rewritten = _rewrite_to_hyperbolic_ratio(node, targets)
        if rewritten is not None:
            return rewritten

    if "pow" in targets and isinstance(node, Sqrt):
        return Pow(node.arg, Rational(1, 2)).simplify()

    return node


def _rewrite_to_trig_ratio(node: Expr) -> Optional[Expr]:
    if not isinstance(node, Tan):
        return None
    return Div(Sin(node.arg), Cos(node.arg)).simplify()


def _rewrite_to_hyperbolic_ratio(
    node: Expr,
    targets: FrozenSet[str],
) -> Optional[Expr]:
    if isinstance(node, Tanh):
        return Div(Sinh(node.arg), Cosh(node.arg)).simplify()
    if isinstance(node, Exp) and "exp" not in targets:
        return Add(Sinh(node.arg), Cosh(node.arg)).simplify()
    return None


def _rewrite_to_exp(node: Expr) -> Optional[Expr]:
    if isinstance(node, Sin):
        i_arg = Mul(I, node.arg).simplify()
        return Div(
            Sub(Exp(i_arg), Exp(Neg(i_arg).simplify())),
            Mul(Integer(2), I),
        ).simplify()

    if isinstance(node, Cos):
        i_arg = Mul(I, node.arg).simplify()
        return Div(
            Add(Exp(i_arg), Exp(Neg(i_arg).simplify())),
            Integer(2),
        ).simplify()

    if isinstance(node, Tan):
        i_arg = Mul(I, node.arg).simplify()
        positive = Exp(i_arg)
        negative = Exp(Neg(i_arg).simplify())
        return Div(
            Sub(positive, negative),
            Mul(I, Add(positive, negative)),
        ).simplify()

    if isinstance(node, Sinh):
        return Div(
            Sub(Exp(node.arg), Exp(Neg(node.arg).simplify())),
            Integer(2),
        ).simplify()

    if isinstance(node, Cosh):
        return Div(
            Add(Exp(node.arg), Exp(Neg(node.arg).simplify())),
            Integer(2),
        ).simplify()

    if isinstance(node, Tanh):
        doubled = Mul(Integer(2), node.arg).simplify()
        return Div(
            Sub(Exp(doubled), Integer(1)),
            Add(Exp(doubled), Integer(1)),
        ).simplify()

    return None


def _rewrite_to_logarithms(node: Expr) -> Optional[Expr]:
    if isinstance(node, Log):
        if node.base == e or node.base == E:
            return Ln(node.arg).simplify()
        return Div(Ln(node.arg), Ln(node.base)).simplify()

    if isinstance(node, Asin):
        inside = Add(
            Mul(I, node.arg).simplify(),
            Sqrt(Sub(Integer(1), Pow(node.arg, Integer(2)))).simplify(),
        ).simplify()
        return Mul(Neg(I), Ln(inside)).simplify()

    if isinstance(node, Acos):
        inside = Add(
            Mul(I, node.arg).simplify(),
            Sqrt(Sub(Integer(1), Pow(node.arg, Integer(2)))).simplify(),
        ).simplify()
        return Add(
            Div(pi, Integer(2)),
            Mul(I, Ln(inside)),
        ).simplify()

    if isinstance(node, Atan):
        i_arg = Mul(I, node.arg).simplify()
        return Mul(
            Div(I, Integer(2)),
            Sub(
                Ln(Sub(Integer(1), i_arg).simplify()),
                Ln(Add(Integer(1), i_arg).simplify()),
            ),
        ).simplify()

    return None


def _default_symbol_generator() -> Iterator[Symbol]:
    for index in count():
        yield Symbol(f"x{index}")


def cse(
    exprs: Union[Any, List[Any]],
    *,
    symbols_gen: Optional[Iterable[Any]] = None,
    optimizations: Optional[List[Any]] = None,
    order: str = "canonical",
) -> Tuple[List[Tuple[Any, Any]], List[Any]]:
    """Perform a simple self-hosted common subexpression elimination pass."""
    del optimizations
    del order

    expr_list = list(exprs) if isinstance(exprs, list) else [exprs]
    counts: Dict[Any, int] = {}
    for expr in expr_list:
        for node in postorder_traversal(expr):
            if not _is_node(node) or not _has_children(node):
                continue
            counts[node] = counts.get(node, 0) + 1

    repeated = [node for node, frequency in counts.items() if frequency > 1]
    repeated.sort(key=lambda node: (complexity(node), repr(node)), reverse=True)

    symbol_iter = iter(symbols_gen) if symbols_gen is not None else _default_symbol_generator()
    replacements: List[Tuple[Any, Any]] = []
    replacement_rule: Dict[Any, Any] = {}

    for node in repeated:
        symbol = next(symbol_iter)
        replacement_expr = xreplace(node, replacement_rule)
        replacements.append((symbol, replacement_expr))
        replacement_rule[node] = symbol

    reduced_exprs = [xreplace(expr, replacement_rule) for expr in expr_list]
    return replacements, reduced_exprs


def equals(a: Any, b: Any, *, failing_expression: bool = False) -> Optional[bool]:
    """Check whether two expressions are mathematically equal."""
    if a == b:
        return True

    try:
        a_expr = _coerce_expr(a)
        b_expr = _coerce_expr(b)
    except Exception:
        return False

    try:
        difference = Sub(a_expr, b_expr).simplify()
        if getattr(difference, "is_zero", False):
            return True
    except Exception:
        difference = None

    if not free_symbols(a_expr) and not free_symbols(b_expr):
        try:
            a_value = a_expr.eval()
            b_value = b_expr.eval()
            if abs(complex(a_value) - complex(b_value)) < _EPSILON:
                return True
            return False
        except Exception:
            pass

    if failing_expression:
        return difference
    return None


def structural_eq(a: Any, b: Any) -> bool:
    """Check if two expressions are structurally identical."""
    return a == b


def complexity(expr: Any) -> int:
    """Return a simple structural complexity score."""
    return count_nodes(expr) + depth(expr)


def is_simpler(a: Any, b: Any) -> bool:
    """Return True if *a* is simpler than *b* by structural score."""
    return complexity(a) < complexity(b)


def as_numer_denom(expr: Any) -> Tuple[Any, Any]:
    """Split an expression into numerator and denominator."""
    if isinstance(expr, Div):
        return expr.left, expr.right
    return expr, Integer(1)


def as_real_imag(expr: Any) -> Tuple[Any, Any]:
    """Split an expression into real and imaginary parts."""
    if hasattr(expr, "real") and hasattr(expr, "imag"):
        return getattr(expr, "real"), getattr(expr, "imag")
    if not free_symbols(expr):
        try:
            value = complex(_coerce_expr(expr).eval())
            return Float(value.real), Float(value.imag)
        except Exception:
            pass
    return expr, Integer(0)


def as_base_exp(expr: Any) -> Tuple[Any, Any]:
    """Return ``(base, exponent)`` for powers."""
    if isinstance(expr, Pow):
        return expr.left, expr.right
    return expr, Integer(1)


def _flatten_add(expr: Any) -> List[Any]:
    if isinstance(expr, Add):
        return _flatten_add(expr.left) + _flatten_add(expr.right)
    if isinstance(expr, Sub):
        return _flatten_add(expr.left) + [Neg(term).simplify() for term in _flatten_add(expr.right)]
    return [expr]


def _flatten_mul(expr: Any) -> List[Any]:
    if isinstance(expr, Mul):
        return _flatten_mul(expr.left) + _flatten_mul(expr.right)
    return [expr]


def as_coeff_mul(expr: Any) -> Tuple[Any, Tuple[Any, ...]]:
    """Split a multiplicative expression into coefficient and factors."""
    coefficient: Any = Integer(1)
    factors: List[Any] = []
    for factor in _flatten_mul(expr):
        if not free_symbols(factor):
            coefficient = Mul(_coerce_expr(coefficient), _coerce_expr(factor)).simplify()
        else:
            factors.append(factor)
    return coefficient, tuple(factors)


def as_coeff_add(expr: Any) -> Tuple[Any, Tuple[Any, ...]]:
    """Split an additive expression into constant part and terms."""
    coefficient: Any = Integer(0)
    terms: List[Any] = []
    for term in _flatten_add(expr):
        if not free_symbols(term):
            coefficient = Add(_coerce_expr(coefficient), _coerce_expr(term)).simplify()
        else:
            terms.append(term)
    return coefficient, tuple(terms)


def as_ordered_terms(expr: Any) -> List[Any]:
    """Return additive terms in deterministic order."""
    terms = _flatten_add(expr)
    return sorted(terms, key=repr)


def as_ordered_factors(expr: Any) -> List[Any]:
    """Return multiplicative factors in deterministic order."""
    factors = _flatten_mul(expr)
    return sorted(factors, key=repr)


def as_powers_dict(expr: Any) -> Dict[Any, Any]:
    """Return multiplicative factors as a base -> exponent mapping."""
    mapping: Dict[Any, Any] = {}
    for factor in _flatten_mul(expr):
        base, exponent = as_base_exp(factor)
        if base in mapping:
            mapping[base] = Add(_coerce_expr(mapping[base]), _coerce_expr(exponent)).simplify()
        else:
            mapping[base] = exponent
    return mapping


def collect_const(expr: Any, *vars: Any, Numbers: bool = True) -> Any:
    """Collect literal constants inside the current expression tree."""
    del vars
    del Numbers
    if hasattr(expr, "simplify"):
        return expr.simplify()
    return expr


def separatevars(expr: Any, **kwargs: Any) -> Any:
    """Best-effort variable separation for the pure fallback path."""
    del kwargs
    return expr


def posify(expr: Any) -> Tuple[Any, Dict[Any, Any]]:
    """Replace symbols with positive variants when assumptions are absent."""
    replacements: Dict[Any, Any] = {}
    reverse: Dict[Any, Any] = {}
    for sym in sorted(free_symbols(expr), key=lambda item: item.name):
        assumptions = getattr(sym, "assumptions", {})
        if assumptions.get("positive"):
            continue
        positive_symbol = Symbol(f"{sym.name}_pos", positive=True)
        replacements[sym] = positive_symbol
        reverse[positive_symbol] = sym
    if not replacements:
        return expr, {}
    return xreplace(expr, replacements), reverse


def bottom_up(expr: Any, func: Callable[[Any], Any], atoms: bool = False) -> Any:
    """Apply a function bottom-up through the expression tree."""
    if not _is_node(expr):
        return func(expr) if atoms else expr

    transformed = _map_children(expr, lambda child: bottom_up(child, func, atoms=atoms))
    if atoms or _has_children(transformed):
        result = func(transformed)
        return _coerce_like(result, transformed)
    return transformed


def walk(expr: Any, func: Callable[[Any], Any]) -> Any:
    """Apply a function to each node in the expression tree (top-down)."""
    new_expr = func(expr)
    if new_expr != expr:
        return _coerce_like(new_expr, expr)
    if not _is_node(expr):
        return expr
    return _map_children(expr, lambda child: walk(child, func))


__all__ = [
    "Wild",
    "UnevaluatedExpr",
    "preorder_traversal",
    "postorder_traversal",
    "tree",
    "depth",
    "count_nodes",
    "atoms",
    "free_symbols",
    "has",
    "find",
    "subs",
    "replace",
    "xreplace",
    "conditional_subs",
    "match",
    "matches",
    "wild",
    "match_all",
    "RewriteRule",
    "RuleSet",
    "rewrite",
    "cse",
    "equals",
    "structural_eq",
    "is_simpler",
    "complexity",
    "as_numer_denom",
    "as_real_imag",
    "as_base_exp",
    "as_coeff_mul",
    "as_coeff_add",
    "as_ordered_terms",
    "as_ordered_factors",
    "as_powers_dict",
    "collect_const",
    "separatevars",
    "posify",
    "bottom_up",
    "walk",
]


def replace(
    expr: Any,
    query: Any,
    value: Any,
    *,
    map: bool = False,
    simultaneous: bool = False,
    exact: bool = False,
) -> Any:
    """Replace sub-expressions matching a query."""
    replacements: Dict[Any, Any] = {}

    def _visitor(node: Any) -> Any:
        bindings = None
        if isinstance(query, type):
            matched = isinstance(node, query)
        elif callable(query) and not _is_node(query):
            try:
                matched = bool(query(node))
            except Exception:
                matched = False
        else:
            matched = node == query if exact else False
            if not matched:
                bindings = match(node, query)
                matched = bindings is not None
            if exact:
                bindings = None
        if not matched:
            return node

        new_value = _instantiate_replacement(value, bindings, node)
        coerced = _coerce_like(new_value, node)
        replacements[node] = coerced
        return coerced

    if simultaneous:
        new_expr = bottom_up(expr, _visitor, atoms=True)
    else:
        new_expr = walk(expr, _visitor)

    if map:
        return new_expr, replacements
    return new_expr
