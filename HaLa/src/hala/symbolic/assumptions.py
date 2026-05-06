"""
HaLa Symbolic Assumptions and Constraint System

A lightweight system for tracking mathematical properties of symbols:
- Symbol properties: positive, negative, real, complex, integer, etc.
- Assumption propagation through expressions
- Constraint satisfaction and simplification rules
- Domain inference for functions
- Interval arithmetic for bound propagation
"""

import numpy as np
from typing import Set, Optional, Dict, Tuple, List, Union, FrozenSet
from dataclasses import dataclass, field
from enum import Enum, auto


# ====================== Property Definitions ======================

class Property(Enum):
    """Mathematical properties that can be assigned to symbols."""
    REAL = auto()
    COMPLEX = auto()
    INTEGER = auto()
    RATIONAL = auto()
    IRRATIONAL = auto()
    POSITIVE = auto()
    NEGATIVE = auto()
    NONNEGATIVE = auto()
    NONPOSITIVE = auto()
    NONZERO = auto()
    ZERO = auto()
    EVEN = auto()
    ODD = auto()
    PRIME = auto()
    FINITE = auto()
    INFINITE = auto()
    BOUNDED = auto()
    HERMITIAN = auto()
    SYMMETRIC = auto()
    ORTHOGONAL = auto()
    UNITARY = auto()
    INVERTIBLE = auto()
    POSITIVE_DEFINITE = auto()
    NEGATIVE_DEFINITE = auto()
    IDEMPOTENT = auto()
    NILPOTENT = auto()


# Implication rules: if property A holds, then property B also holds
IMPLICATIONS: Dict[Property, Set[Property]] = {
    Property.POSITIVE: {Property.REAL, Property.NONNEGATIVE, Property.NONZERO, Property.FINITE},
    Property.NEGATIVE: {Property.REAL, Property.NONPOSITIVE, Property.NONZERO, Property.FINITE},
    Property.ZERO: {Property.REAL, Property.INTEGER, Property.RATIONAL,
                    Property.NONNEGATIVE, Property.NONPOSITIVE, Property.EVEN, Property.FINITE},
    Property.INTEGER: {Property.RATIONAL, Property.REAL, Property.FINITE},
    Property.RATIONAL: {Property.REAL, Property.FINITE},
    Property.IRRATIONAL: {Property.REAL, Property.NONZERO, Property.FINITE},
    Property.REAL: {Property.COMPLEX, Property.FINITE},
    Property.PRIME: {Property.INTEGER, Property.POSITIVE, Property.NONZERO},
    Property.EVEN: {Property.INTEGER},
    Property.ODD: {Property.INTEGER, Property.NONZERO},
    Property.POSITIVE_DEFINITE: {Property.HERMITIAN, Property.INVERTIBLE},
    Property.ORTHOGONAL: {Property.INVERTIBLE},
    Property.UNITARY: {Property.INVERTIBLE},
}

# Contradiction rules: properties that cannot coexist
CONTRADICTIONS: List[Tuple[Property, Property]] = [
    (Property.POSITIVE, Property.NEGATIVE),
    (Property.POSITIVE, Property.ZERO),
    (Property.POSITIVE, Property.NONPOSITIVE),
    (Property.NEGATIVE, Property.ZERO),
    (Property.NEGATIVE, Property.NONNEGATIVE),
    (Property.ZERO, Property.NONZERO),
    (Property.EVEN, Property.ODD),
    (Property.FINITE, Property.INFINITE),
    (Property.INTEGER, Property.IRRATIONAL),
    (Property.POSITIVE_DEFINITE, Property.NEGATIVE_DEFINITE),
]


# ====================== Assumption Set ======================

class AssumptionSet:
    """
    A set of mathematical properties with automatic implication propagation
    and contradiction detection.
    """

    def __init__(self, properties: Set[Property] = None):
        self._props: Set[Property] = set()
        if properties:
            for p in properties:
                self.add(p)

    def add(self, prop: Property) -> bool:
        """
        Add a property and propagate implications.

        Returns False if adding this property creates a contradiction.
        """
        if prop in self._props:
            return True

        # Check contradictions
        for a, b in CONTRADICTIONS:
            if (prop == a and b in self._props) or (prop == b and a in self._props):
                return False

        self._props.add(prop)

        # Propagate implications
        if prop in IMPLICATIONS:
            for implied in IMPLICATIONS[prop]:
                if implied not in self._props:
                    if not self.add(implied):
                        return False
        return True

    def remove(self, prop: Property):
        """Remove a property (does not remove implied properties)."""
        self._props.discard(prop)

    def has(self, prop: Property) -> bool:
        """Check if a property is in the set."""
        return prop in self._props

    def query(self, prop: Property) -> Optional[bool]:
        """
        Query a property: True if known true, False if contradicted, None if unknown.
        """
        if prop in self._props:
            return True
        for a, b in CONTRADICTIONS:
            if (prop == a and b in self._props) or (prop == b and a in self._props):
                return False
        return None

    @property
    def properties(self) -> FrozenSet[Property]:
        return frozenset(self._props)

    def is_compatible(self, other: 'AssumptionSet') -> bool:
        """Check if two assumption sets are compatible (no contradictions)."""
        combined = set(self._props) | set(other._props)
        for a, b in CONTRADICTIONS:
            if a in combined and b in combined:
                return False
        return True

    def merge(self, other: 'AssumptionSet') -> Optional['AssumptionSet']:
        """Merge two assumption sets. Returns None if contradictory."""
        result = AssumptionSet()
        for p in self._props:
            if not result.add(p):
                return None
        for p in other._props:
            if not result.add(p):
                return None
        return result

    def __repr__(self) -> str:
        if not self._props:
            return "AssumptionSet({})"
        names = sorted(p.name.lower() for p in self._props)
        return f"AssumptionSet({{{', '.join(names)}}})"

    def __contains__(self, prop: Property) -> bool:
        return prop in self._props

    def __len__(self) -> int:
        return len(self._props)

    def __eq__(self, other) -> bool:
        if not isinstance(other, AssumptionSet):
            return False
        return self._props == other._props

    def __hash__(self) -> int:
        return hash(frozenset(self._props))


# ====================== Symbol with Assumptions ======================

class Symbol:
    """
    A named mathematical symbol with associated assumptions.

    Examples
    --------
    >>> x = Symbol('x', positive=True)
    >>> x.is_positive  # True
    >>> x.is_negative  # False
    >>> x.is_real      # True (implied by positive)
    """

    def __init__(self, name: str, **kwargs):
        self.name = name
        self.assumptions = AssumptionSet()

        # Map keyword arguments to properties
        kwarg_map = {
            'positive': Property.POSITIVE,
            'negative': Property.NEGATIVE,
            'nonnegative': Property.NONNEGATIVE,
            'nonpositive': Property.NONPOSITIVE,
            'nonzero': Property.NONZERO,
            'zero': Property.ZERO,
            'real': Property.REAL,
            'complex': Property.COMPLEX,
            'integer': Property.INTEGER,
            'rational': Property.RATIONAL,
            'irrational': Property.IRRATIONAL,
            'even': Property.EVEN,
            'odd': Property.ODD,
            'prime': Property.PRIME,
            'finite': Property.FINITE,
            'infinite': Property.INFINITE,
            'hermitian': Property.HERMITIAN,
            'symmetric': Property.SYMMETRIC,
            'orthogonal': Property.ORTHOGONAL,
            'unitary': Property.UNITARY,
            'invertible': Property.INVERTIBLE,
            'positive_definite': Property.POSITIVE_DEFINITE,
            'negative_definite': Property.NEGATIVE_DEFINITE,
            'idempotent': Property.IDEMPOTENT,
            'nilpotent': Property.NILPOTENT,
        }

        for key, value in kwargs.items():
            if key in kwarg_map and value:
                ok = self.assumptions.add(kwarg_map[key])
                if not ok:
                    raise ValueError(
                        f"Contradictory assumptions for symbol '{name}': "
                        f"cannot add {key}")

    def __getattr__(self, name: str):
        if name.startswith('is_'):
            prop_name = name[3:].upper()
            try:
                prop = Property[prop_name]
                return self.assumptions.query(prop)
            except KeyError:
                pass
        raise AttributeError(f"'{type(self).__name__}' has no attribute '{name}'")

    def __repr__(self) -> str:
        return self.name

    def __hash__(self) -> int:
        return hash(self.name)

    def __eq__(self, other) -> bool:
        if isinstance(other, Symbol):
            return self.name == other.name
        return False


# ====================== Interval Arithmetic ======================

class Interval:
    """
    A closed interval [lo, hi] for bound propagation.

    Supports arithmetic operations that propagate bounds correctly.
    """

    def __init__(self, lo: float = -np.inf, hi: float = np.inf):
        if lo > hi:
            raise ValueError(f"Invalid interval: [{lo}, {hi}]")
        self.lo = float(lo)
        self.hi = float(hi)

    @property
    def is_empty(self) -> bool:
        return self.lo > self.hi

    @property
    def is_bounded(self) -> bool:
        return np.isfinite(self.lo) and np.isfinite(self.hi)

    @property
    def width(self) -> float:
        return self.hi - self.lo

    @property
    def midpoint(self) -> float:
        if not self.is_bounded:
            return 0.0
        return 0.5 * (self.lo + self.hi)

    def contains(self, x: float) -> bool:
        return self.lo <= x <= self.hi

    def overlaps(self, other: 'Interval') -> bool:
        return self.lo <= other.hi and other.lo <= self.hi

    def __repr__(self) -> str:
        return f"[{self.lo:g}, {self.hi:g}]"

    def __add__(self, other: 'Interval') -> 'Interval':
        if not isinstance(other, Interval):
            other = Interval(other, other)
        return Interval(self.lo + other.lo, self.hi + other.hi)

    def __radd__(self, other) -> 'Interval':
        return Interval(other, other).__add__(self)

    def __neg__(self) -> 'Interval':
        return Interval(-self.hi, -self.lo)

    def __sub__(self, other: 'Interval') -> 'Interval':
        if not isinstance(other, Interval):
            other = Interval(other, other)
        return Interval(self.lo - other.hi, self.hi - other.lo)

    def __mul__(self, other: 'Interval') -> 'Interval':
        if not isinstance(other, Interval):
            other = Interval(other, other)
        products = [self.lo * other.lo, self.lo * other.hi,
                    self.hi * other.lo, self.hi * other.hi]
        # Handle inf * 0 = 0 convention
        products = [0.0 if np.isnan(p) else p for p in products]
        return Interval(min(products), max(products))

    def __truediv__(self, other: 'Interval') -> 'Interval':
        if not isinstance(other, Interval):
            other = Interval(other, other)
        if other.contains(0.0):
            # Division by interval containing zero
            if other.lo == 0.0 and other.hi == 0.0:
                raise ZeroDivisionError("Division by zero interval")
            if other.lo == 0.0:
                return self * Interval(1.0 / other.hi, np.inf)
            if other.hi == 0.0:
                return self * Interval(-np.inf, 1.0 / other.lo)
            return Interval(-np.inf, np.inf)
        return self * Interval(1.0 / other.hi, 1.0 / other.lo)

    def __pow__(self, n: int) -> 'Interval':
        if n == 0:
            return Interval(1.0, 1.0)
        if n % 2 == 0:
            # Even power: result is nonnegative
            if self.lo >= 0:
                return Interval(self.lo**n, self.hi**n)
            if self.hi <= 0:
                return Interval(self.hi**n, self.lo**n)
            return Interval(0.0, max(self.lo**n, self.hi**n))
        else:
            return Interval(self.lo**n, self.hi**n)

    def intersect(self, other: 'Interval') -> Optional['Interval']:
        """Intersection of two intervals. Returns None if empty."""
        lo = max(self.lo, other.lo)
        hi = min(self.hi, other.hi)
        if lo > hi:
            return None
        return Interval(lo, hi)

    def union_hull(self, other: 'Interval') -> 'Interval':
        """Smallest interval containing both intervals."""
        return Interval(min(self.lo, other.lo), max(self.hi, other.hi))

    # Interval versions of standard functions
    def sqrt(self) -> 'Interval':
        if self.hi < 0:
            raise ValueError("sqrt of negative interval")
        lo = np.sqrt(max(0.0, self.lo))
        hi = np.sqrt(self.hi)
        return Interval(lo, hi)

    def exp(self) -> 'Interval':
        return Interval(np.exp(self.lo), np.exp(self.hi))

    def log(self) -> 'Interval':
        if self.lo <= 0:
            raise ValueError("log of non-positive interval")
        return Interval(np.log(self.lo), np.log(self.hi))

    def sin(self) -> 'Interval':
        """Conservative sine bound."""
        if self.width >= 2 * np.pi:
            return Interval(-1.0, 1.0)
        # Sample and add margin
        samples = np.sin(np.linspace(self.lo, self.hi, max(100, int(self.width * 50))))
        return Interval(float(np.min(samples)) - 1e-10,
                        float(np.max(samples)) + 1e-10)

    def cos(self) -> 'Interval':
        """Conservative cosine bound."""
        if self.width >= 2 * np.pi:
            return Interval(-1.0, 1.0)
        samples = np.cos(np.linspace(self.lo, self.hi, max(100, int(self.width * 50))))
        return Interval(float(np.min(samples)) - 1e-10,
                        float(np.max(samples)) + 1e-10)

    def abs(self) -> 'Interval':
        if self.lo >= 0:
            return Interval(self.lo, self.hi)
        if self.hi <= 0:
            return Interval(-self.hi, -self.lo)
        return Interval(0.0, max(-self.lo, self.hi))


# ====================== Constraint System ======================

class Constraint:
    """A mathematical constraint on symbols."""

    def __init__(self, expr_str: str, symbols: List[Symbol] = None):
        self.expr_str = expr_str
        self.symbols = symbols or []

    def __repr__(self) -> str:
        return f"Constraint({self.expr_str})"


class ConstraintSet:
    """
    A collection of constraints with basic satisfaction checking.
    """

    def __init__(self):
        self.constraints: List[Constraint] = []
        self.symbol_bounds: Dict[str, Interval] = {}

    def add_constraint(self, constraint: Constraint):
        """Add a constraint to the set."""
        self.constraints.append(constraint)

    def set_bounds(self, symbol_name: str, lo: float = -np.inf, hi: float = np.inf):
        """Set bounds for a symbol."""
        self.symbol_bounds[symbol_name] = Interval(lo, hi)

    def get_bounds(self, symbol_name: str) -> Interval:
        """Get bounds for a symbol."""
        return self.symbol_bounds.get(symbol_name, Interval(-np.inf, np.inf))

    def tighten_bounds(self, symbol_name: str, new_bounds: Interval):
        """Tighten existing bounds by intersection."""
        current = self.get_bounds(symbol_name)
        result = current.intersect(new_bounds)
        if result is None:
            raise ValueError(f"Infeasible: bounds for {symbol_name} are empty")
        self.symbol_bounds[symbol_name] = result

    def is_feasible(self) -> bool:
        """Quick feasibility check based on bounds."""
        for name, bounds in self.symbol_bounds.items():
            if bounds.lo > bounds.hi:
                return False
        return True

    def __repr__(self) -> str:
        parts = [str(c) for c in self.constraints]
        for name, bounds in self.symbol_bounds.items():
            parts.append(f"{name} in {bounds}")
        return "ConstraintSet(\n  " + "\n  ".join(parts) + "\n)"


# ====================== Domain Inference ======================

def infer_domain(func_name: str, input_interval: Interval) -> Interval:
    """
    Infer the output domain of a function given input bounds.

    Parameters
    ----------
    func_name : name of the function ('sqrt', 'log', 'exp', 'sin', etc.)
    input_interval : bounds on the input

    Returns
    -------
    output_interval : bounds on the output
    """
    func_map = {
        'sqrt': lambda iv: iv.sqrt(),
        'exp': lambda iv: iv.exp(),
        'log': lambda iv: iv.log(),
        'sin': lambda iv: iv.sin(),
        'cos': lambda iv: iv.cos(),
        'abs': lambda iv: iv.abs(),
        'square': lambda iv: iv ** 2,
        'cube': lambda iv: iv ** 3,
    }

    if func_name in func_map:
        return func_map[func_name](input_interval)

    # Unknown function: return unbounded
    return Interval(-np.inf, np.inf)


def propagate_assumptions_binary(op: str,
                                 left: AssumptionSet,
                                 right: AssumptionSet) -> AssumptionSet:
    """
    Propagate assumptions through a binary operation.

    Parameters
    ----------
    op : '+', '-', '*', '/', '**'
    left, right : assumptions on operands

    Returns
    -------
    result : assumptions on the result
    """
    result = AssumptionSet()

    # Real + Real = Real
    if left.has(Property.REAL) and right.has(Property.REAL):
        result.add(Property.REAL)

    # Integer + Integer = Integer (for +, -, *)
    if op in ('+', '-', '*'):
        if left.has(Property.INTEGER) and right.has(Property.INTEGER):
            result.add(Property.INTEGER)

    # Positive * Positive = Positive
    if op == '*':
        if left.has(Property.POSITIVE) and right.has(Property.POSITIVE):
            result.add(Property.POSITIVE)
        elif left.has(Property.NEGATIVE) and right.has(Property.NEGATIVE):
            result.add(Property.POSITIVE)
        elif left.has(Property.POSITIVE) and right.has(Property.NEGATIVE):
            result.add(Property.NEGATIVE)
        elif left.has(Property.NEGATIVE) and right.has(Property.POSITIVE):
            result.add(Property.NEGATIVE)

    # Positive + Positive = Positive
    if op == '+':
        if left.has(Property.POSITIVE) and right.has(Property.POSITIVE):
            result.add(Property.POSITIVE)
        elif left.has(Property.NEGATIVE) and right.has(Property.NEGATIVE):
            result.add(Property.NEGATIVE)
        if left.has(Property.NONNEGATIVE) and right.has(Property.NONNEGATIVE):
            result.add(Property.NONNEGATIVE)

    # Nonzero * Nonzero = Nonzero
    if op == '*':
        if left.has(Property.NONZERO) and right.has(Property.NONZERO):
            result.add(Property.NONZERO)

    # Finite op Finite = Finite (for basic ops)
    if op in ('+', '-', '*'):
        if left.has(Property.FINITE) and right.has(Property.FINITE):
            result.add(Property.FINITE)

    return result


def propagate_assumptions_unary(func: str,
                                arg: AssumptionSet) -> AssumptionSet:
    """
    Propagate assumptions through a unary function.

    Parameters
    ----------
    func : 'sqrt', 'exp', 'log', 'abs', 'sin', 'cos', etc.
    arg : assumptions on the argument
    """
    result = AssumptionSet()

    if func == 'abs':
        result.add(Property.NONNEGATIVE)
        if arg.has(Property.REAL):
            result.add(Property.REAL)
        if arg.has(Property.NONZERO):
            result.add(Property.POSITIVE)

    elif func == 'exp':
        result.add(Property.POSITIVE)
        if arg.has(Property.REAL):
            result.add(Property.REAL)

    elif func == 'sqrt':
        result.add(Property.NONNEGATIVE)
        if arg.has(Property.REAL) and arg.has(Property.NONNEGATIVE):
            result.add(Property.REAL)

    elif func == 'log':
        if arg.has(Property.POSITIVE):
            result.add(Property.REAL)

    elif func in ('sin', 'cos'):
        if arg.has(Property.REAL):
            result.add(Property.REAL)
            result.add(Property.FINITE)

    elif func == 'square':
        result.add(Property.NONNEGATIVE)
        if arg.has(Property.REAL):
            result.add(Property.REAL)
        if arg.has(Property.INTEGER):
            result.add(Property.INTEGER)

    return result


# ====================== Convenience Constructors ======================

def positive_symbol(name: str) -> Symbol:
    """Create a positive real symbol."""
    return Symbol(name, positive=True)


def integer_symbol(name: str) -> Symbol:
    """Create an integer symbol."""
    return Symbol(name, integer=True)


def real_symbol(name: str) -> Symbol:
    """Create a real symbol."""
    return Symbol(name, real=True)


def complex_symbol(name: str) -> Symbol:
    """Create a complex symbol."""
    return Symbol(name, complex=True)


def bounded_symbol(name: str, lo: float, hi: float, **kwargs) -> Tuple[Symbol, Interval]:
    """Create a symbol with known bounds."""
    sym = Symbol(name, **kwargs)
    if lo >= 0:
        sym.assumptions.add(Property.NONNEGATIVE)
    if lo > 0:
        sym.assumptions.add(Property.POSITIVE)
    if hi <= 0:
        sym.assumptions.add(Property.NONPOSITIVE)
    if hi < 0:
        sym.assumptions.add(Property.NEGATIVE)
    return sym, Interval(lo, hi)


# ====================== Exports ======================

__all__ = [
    'Property', 'AssumptionSet', 'Symbol', 'Interval',
    'Constraint', 'ConstraintSet',
    'IMPLICATIONS', 'CONTRADICTIONS',
    'infer_domain',
    'propagate_assumptions_binary', 'propagate_assumptions_unary',
    'positive_symbol', 'integer_symbol', 'real_symbol', 'complex_symbol',
    'bounded_symbol',
]
