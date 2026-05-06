"""
HaLa Symbolic Polynomial Module

Pure-Python polynomial algebra with NumPy acceleration:
- Dense/sparse polynomial representation
- Arithmetic (add, sub, mul, divmod, pow)
- GCD / LCM via Euclidean algorithm
- Square-free factorisation
- Root finding (Durand-Kerner, companion matrix)
- Resultant, discriminant, Sylvester matrix
- Groebner bases (Buchberger algorithm)
- Multivariate polynomial support
- Rational function field
- Sturm sequences and real root isolation
- Polynomial interpolation (Lagrange, Newton)
"""

import numpy as np
from typing import List, Tuple, Optional, Dict, Union, Sequence
from copy import deepcopy


# ====================== Dense Univariate Polynomial ======================

class Poly:
    """
    Dense univariate polynomial over the reals (or complex).

    Coefficients are stored highest-degree-first:
        coeffs[0] * x^n + coeffs[1] * x^(n-1) + ... + coeffs[n]

    Examples
    --------
    >>> p = Poly([1, -3, 2])   # x^2 - 3x + 2
    >>> p(5)
    12.0
    """

    __slots__ = ('_c',)

    def __init__(self, coeffs: Union[List, np.ndarray]):
        c = np.asarray(coeffs, dtype=complex if any(
            isinstance(x, complex) for x in np.asarray(coeffs).flat
        ) else float)
        # Strip leading zeros
        idx = 0
        while idx < len(c) - 1 and abs(c[idx]) < 1e-15:
            idx += 1
        self._c = c[idx:]

    # ---- properties ----

    @property
    def coeffs(self) -> np.ndarray:
        """Coefficient array (highest degree first)."""
        return self._c.copy()

    @property
    def degree(self) -> int:
        """Degree of the polynomial (-1 for zero polynomial)."""
        if len(self._c) == 1 and abs(self._c[0]) < 1e-15:
            return -1
        return len(self._c) - 1

    @property
    def leading_coeff(self) -> float:
        """Leading coefficient."""
        return float(self._c[0].real) if self._c.dtype == float else complex(self._c[0])

    @property
    def is_zero(self) -> bool:
        return self.degree < 0

    @property
    def is_monic(self) -> bool:
        return abs(self._c[0] - 1.0) < 1e-15

    def monic(self) -> 'Poly':
        """Return monic version (leading coeff = 1)."""
        if self.is_zero:
            return Poly([0.0])
        return Poly(self._c / self._c[0])

    # ---- evaluation ----

    def __call__(self, x) -> Union[float, np.ndarray]:
        """Evaluate polynomial at x using Horner's method."""
        x = np.asarray(x)
        result = np.zeros_like(x, dtype=self._c.dtype)
        for c in self._c:
            result = result * x + c
        if result.ndim == 0:
            return float(result.real) if self._c.dtype == float else complex(result)
        return result

    def eval(self, x) -> Union[float, np.ndarray]:
        """Alias for __call__."""
        return self(x)

    # ---- string representation ----

    def __repr__(self) -> str:
        terms = []
        n = self.degree
        for i, c in enumerate(self._c):
            c = float(c.real) if self._c.dtype == float else complex(c)
            power = n - i
            if abs(c) < 1e-15 if isinstance(c, (int, float)) else abs(c) < 1e-15:
                continue
            if power == 0:
                terms.append(f"{c:g}")
            elif power == 1:
                if abs(c - 1.0) < 1e-15:
                    terms.append("x")
                elif abs(c + 1.0) < 1e-15:
                    terms.append("-x")
                else:
                    terms.append(f"{c:g}*x")
            else:
                if abs(c - 1.0) < 1e-15:
                    terms.append(f"x^{power}")
                elif abs(c + 1.0) < 1e-15:
                    terms.append(f"-x^{power}")
                else:
                    terms.append(f"{c:g}*x^{power}")
        if not terms:
            return "Poly(0)"
        return "Poly(" + " + ".join(terms).replace("+ -", "- ") + ")"

    def __str__(self) -> str:
        return self.__repr__()

    # ---- arithmetic ----

    def __add__(self, other: 'Poly') -> 'Poly':
        if not isinstance(other, Poly):
            other = Poly([other])
        n = max(len(self._c), len(other._c))
        a = np.zeros(n, dtype=self._c.dtype)
        b = np.zeros(n, dtype=other._c.dtype)
        a[n - len(self._c):] = self._c
        b[n - len(other._c):] = other._c
        return Poly(a + b)

    def __radd__(self, other) -> 'Poly':
        return self.__add__(Poly([other]) if not isinstance(other, Poly) else other)

    def __neg__(self) -> 'Poly':
        return Poly(-self._c)

    def __sub__(self, other: 'Poly') -> 'Poly':
        if not isinstance(other, Poly):
            other = Poly([other])
        return self.__add__(-other)

    def __rsub__(self, other) -> 'Poly':
        return Poly([other]).__sub__(self)

    def __mul__(self, other: 'Poly') -> 'Poly':
        if not isinstance(other, Poly):
            other = Poly([other])
        return Poly(np.convolve(self._c, other._c))

    def __rmul__(self, other) -> 'Poly':
        return self.__mul__(Poly([other]) if not isinstance(other, Poly) else other)

    def __pow__(self, n: int) -> 'Poly':
        if n < 0:
            raise ValueError("Negative exponent not supported for polynomials")
        if n == 0:
            return Poly([1.0])
        result = Poly([1.0])
        base = deepcopy(self)
        while n > 0:
            if n % 2 == 1:
                result = result * base
            base = base * base
            n //= 2
        return result

    def __eq__(self, other) -> bool:
        if not isinstance(other, Poly):
            other = Poly([other])
        if self.degree != other.degree:
            return False
        return np.allclose(self._c, other._c, atol=1e-12)

    # ---- division ----

    def divmod(self, other: 'Poly') -> Tuple['Poly', 'Poly']:
        """
        Polynomial long division.

        Returns (quotient, remainder) such that self = quotient * other + remainder.
        """
        if other.is_zero:
            raise ZeroDivisionError("Polynomial division by zero")
        if self.degree < other.degree:
            return Poly([0.0]), deepcopy(self)
        num = self._c.copy().astype(complex if np.iscomplexobj(self._c) or np.iscomplexobj(other._c) else float)
        den = other._c
        n = len(num) - len(den) + 1
        quot = np.zeros(n, dtype=num.dtype)
        for i in range(n):
            quot[i] = num[i] / den[0]
            for j in range(len(den)):
                num[i + j] -= quot[i] * den[j]
        rem = num[n:]
        return Poly(quot), Poly(rem)

    def __floordiv__(self, other: 'Poly') -> 'Poly':
        q, _ = self.divmod(other)
        return q

    def __mod__(self, other: 'Poly') -> 'Poly':
        _, r = self.divmod(other)
        return r

    # ---- calculus ----

    def derivative(self, order: int = 1) -> 'Poly':
        """Compute the k-th derivative."""
        c = self._c.copy()
        for _ in range(order):
            n = len(c) - 1
            if n <= 0:
                return Poly([0.0])
            c = c[:-1] * np.arange(n, 0, -1)
        return Poly(c)

    def integral(self, const: float = 0.0) -> 'Poly':
        """Compute the antiderivative with given constant of integration."""
        n = self.degree
        new_c = np.zeros(len(self._c) + 1, dtype=self._c.dtype)
        for i, c in enumerate(self._c):
            new_c[i] = c / (n - i + 1)
        new_c[-1] = const
        return Poly(new_c)

    # ---- companion matrix and roots ----

    def companion_matrix(self) -> np.ndarray:
        """
        Companion matrix of the monic polynomial.

        The eigenvalues of this matrix are the roots of the polynomial.
        """
        p = self.monic()
        n = p.degree
        if n < 1:
            return np.array([[]])
        C = np.zeros((n, n), dtype=p._c.dtype)
        if n > 1:
            C[1:, :-1] = np.eye(n - 1)
        C[:, -1] = -p._c[::-1][:-1]
        return C

    def roots(self) -> np.ndarray:
        """
        Find all roots using the companion matrix eigenvalue method.

        Returns
        -------
        roots : ndarray of complex
        """
        if self.degree <= 0:
            return np.array([])
        if self.degree == 1:
            return np.array([-self._c[1] / self._c[0]])
        if self.degree == 2:
            a, b, c = self._c[0], self._c[1], self._c[2]
            disc = b**2 - 4*a*c
            sq = np.sqrt(disc + 0j)
            return np.array([(-b + sq) / (2*a), (-b - sq) / (2*a)])
        C = self.companion_matrix()
        return np.linalg.eigvals(C)

    def real_roots(self, tol: float = 1e-10) -> np.ndarray:
        """Return only the real roots, sorted."""
        r = self.roots()
        real_mask = np.abs(r.imag) < tol
        return np.sort(r[real_mask].real)

    def durand_kerner(self, max_iter: int = 1000, tol: float = 1e-12) -> np.ndarray:
        """
        Durand-Kerner simultaneous root-finding method.

        All roots are refined simultaneously using the iteration:
            z_i <- z_i - p(z_i) / prod_{j!=i}(z_i - z_j)

        Returns
        -------
        roots : ndarray of complex
        """
        n = self.degree
        if n <= 0:
            return np.array([])
        p = self.monic()
        # Initial guesses on a circle
        z = np.array([0.4 + 0.9j ** k for k in range(n)], dtype=complex)
        for _ in range(max_iter):
            z_new = z.copy()
            for i in range(n):
                denom = np.prod([z[i] - z[j] for j in range(n) if j != i])
                if abs(denom) < 1e-30:
                    denom = 1e-30
                z_new[i] = z[i] - p(z[i]) / denom
            if np.max(np.abs(z_new - z)) < tol:
                return z_new
            z = z_new
        return z

    def sturm_sequence(self) -> List['Poly']:
        """
        Compute the Sturm sequence for real root counting/isolation.

        The Sturm sequence is: p0 = self, p1 = self', p_{k+1} = -rem(p_{k-1}, p_k)
        """
        seq = [deepcopy(self), self.derivative()]
        while not seq[-1].is_zero:
            _, r = seq[-2].divmod(seq[-1])
            seq.append(-r)
        return seq[:-1]  # drop the zero polynomial

    def count_real_roots(self, a: float = -1e15, b: float = 1e15) -> int:
        """
        Count real roots in (a, b] using Sturm's theorem.

        Returns the number of distinct real roots in the interval.
        """
        seq = self.sturm_sequence()
        def sign_changes(x):
            vals = [p(x) for p in seq]
            vals = [v for v in vals if abs(v) > 1e-15]
            changes = 0
            for i in range(1, len(vals)):
                if vals[i] * vals[i-1] < 0:
                    changes += 1
            return changes
        return sign_changes(a) - sign_changes(b)

    def isolate_real_roots(self, lo: float = -1000.0, hi: float = 1000.0,
                           tol: float = 1e-10) -> List[Tuple[float, float]]:
        """
        Isolate real roots into disjoint intervals using Sturm sequences
        and bisection.

        Returns list of (a, b) intervals each containing exactly one root.
        """
        n_roots = self.count_real_roots(lo, hi)
        if n_roots == 0:
            return []
        if n_roots == 1:
            return [(lo, hi)]
        mid = 0.5 * (lo + hi)
        left = self.isolate_real_roots(lo, mid, tol)
        right = self.isolate_real_roots(mid, hi, tol)
        return left + right

    def to_chebyshev(self, a: float = -1.0, b: float = 1.0) -> np.ndarray:
        """
        Convert to Chebyshev coefficients on [a, b] via discrete cosine sampling.

        Returns array of Chebyshev coefficients c_0, c_1, ..., c_n.
        """
        n = self.degree + 1
        if n <= 0:
            return np.array([0.0])
        k = np.arange(n)
        nodes = 0.5 * (a + b) + 0.5 * (b - a) * np.cos(np.pi * (k + 0.5) / n)
        vals = np.array([float(self(x)) for x in nodes])
        cheb = np.zeros(n)
        for j in range(n):
            cheb[j] = (2.0 / n) * np.sum(vals * np.cos(np.pi * j * (k + 0.5) / n))
        cheb[0] /= 2.0
        return cheb


# ====================== Polynomial GCD / LCM ======================

def poly_gcd(a: Poly, b: Poly) -> Poly:
    """
    Greatest common divisor of two polynomials via the Euclidean algorithm.

    Returns a monic GCD.
    """
    while not b.is_zero:
        _, r = a.divmod(b)
        a, b = b, r
    return a.monic() if not a.is_zero else Poly([0.0])


def poly_lcm(a: Poly, b: Poly) -> Poly:
    """Least common multiple: lcm(a,b) = a*b / gcd(a,b)."""
    g = poly_gcd(a, b)
    if g.is_zero:
        return Poly([0.0])
    q, _ = (a * b).divmod(g)
    return q.monic()


def poly_extended_gcd(a: Poly, b: Poly) -> Tuple[Poly, Poly, Poly]:
    """
    Extended Euclidean algorithm for polynomials.

    Returns (g, s, t) such that g = gcd(a, b) = s*a + t*b.
    """
    if b.is_zero:
        lc = a.leading_coeff
        return a.monic(), Poly([1.0 / lc]), Poly([0.0])
    old_r, r = a, b
    old_s, s = Poly([1.0]), Poly([0.0])
    old_t, t = Poly([0.0]), Poly([1.0])
    while not r.is_zero:
        q, rem = old_r.divmod(r)
        old_r, r = r, rem
        old_s, s = s, old_s - q * s
        old_t, t = t, old_t - q * t
    lc = old_r.leading_coeff
    return Poly(old_r._c / lc), Poly(old_s._c / lc), Poly(old_t._c / lc)


# ====================== Square-Free Factorisation ======================

def square_free_factorisation(p: Poly) -> List[Tuple[Poly, int]]:
    """
    Yun's square-free factorisation algorithm.

    Returns list of (factor, multiplicity) pairs such that
    p = c * prod(factor_i ^ mult_i) where each factor_i is square-free.
    """
    if p.degree <= 0:
        return [(p, 1)]
    dp = p.derivative()
    g = poly_gcd(p, dp)
    if g.degree == 0:
        return [(p.monic(), 1)]
    factors = []
    w, _ = p.divmod(g)
    y, _ = dp.divmod(g)
    z = y - w.derivative()
    i = 1
    while not w.is_zero and w.degree > 0:
        a = poly_gcd(w, z)
        if a.degree > 0:
            factors.append((a.monic(), i))
        w_new, _ = w.divmod(a)
        z_new = Poly([0.0])
        if not a.is_zero:
            y_new, _ = z.divmod(a)
            z_new = y_new - w_new.derivative()
        w = w_new
        z = z_new
        i += 1
    if w.degree > 0:
        factors.append((w.monic(), i))
    return factors if factors else [(p.monic(), 1)]


# ====================== Resultant and Discriminant ======================

def sylvester_matrix(p: Poly, q: Poly) -> np.ndarray:
    """
    Construct the Sylvester matrix of two polynomials.

    The Sylvester matrix is used to compute the resultant.
    Size: (deg(p) + deg(q)) x (deg(p) + deg(q))
    """
    m, n = p.degree, q.degree
    size = m + n
    if size <= 0:
        return np.array([[1.0]])
    S = np.zeros((size, size))
    # Fill rows for p (n rows)
    for i in range(n):
        for j, c in enumerate(p._c):
            S[i, i + j] = float(c.real) if np.iscomplexobj(c) else float(c)
    # Fill rows for q (m rows)
    for i in range(m):
        for j, c in enumerate(q._c):
            S[n + i, i + j] = float(c.real) if np.iscomplexobj(c) else float(c)
    return S


def resultant(p: Poly, q: Poly) -> float:
    """
    Resultant of two polynomials = det(Sylvester matrix).

    The resultant is zero iff p and q share a common root.
    """
    S = sylvester_matrix(p, q)
    return float(np.linalg.det(S))


def discriminant(p: Poly) -> float:
    """
    Discriminant of a polynomial.

    disc(p) = (-1)^(n(n-1)/2) * resultant(p, p') / leading_coeff
    """
    n = p.degree
    dp = p.derivative()
    res = resultant(p, dp)
    sign = (-1) ** (n * (n - 1) // 2)
    lc = p.leading_coeff
    if abs(lc) < 1e-15:
        return 0.0
    return float(sign * res / lc)


# ====================== Polynomial Interpolation ======================

def lagrange_interpolation(x_points: np.ndarray,
                           y_points: np.ndarray) -> Poly:
    """
    Lagrange polynomial interpolation.

    Given n points (x_i, y_i), returns the unique polynomial of degree <= n-1
    passing through all points.
    """
    x = np.asarray(x_points, dtype=float)
    y = np.asarray(y_points, dtype=float)
    n = len(x)
    result = Poly([0.0])
    for i in range(n):
        basis = Poly([1.0])
        for j in range(n):
            if i != j:
                denom = x[i] - x[j]
                basis = basis * Poly([1.0 / denom, -x[j] / denom])
        result = result + basis * Poly([y[i]])
    return result


def newton_interpolation(x_points: np.ndarray,
                         y_points: np.ndarray) -> Poly:
    """
    Newton's divided difference interpolation.

    More numerically stable than Lagrange for adding new points.
    Returns the interpolating polynomial.
    """
    x = np.asarray(x_points, dtype=float)
    y = np.asarray(y_points, dtype=float)
    n = len(x)
    # Divided differences table
    dd = y.copy()
    coeffs = [dd[0]]
    for j in range(1, n):
        dd_new = np.zeros(n - j)
        for i in range(n - j):
            dd_new[i] = (dd[i + 1] - dd[i]) / (x[i + j] - x[i])
        dd = dd_new
        coeffs.append(dd[0])
    # Build polynomial from Newton form
    result = Poly([coeffs[-1]])
    for k in range(n - 2, -1, -1):
        result = result * Poly([1.0, -x[k]]) + Poly([coeffs[k]])
    return result


def chebyshev_interpolation(f, n: int, a: float = -1.0,
                            b: float = 1.0) -> Poly:
    """
    Chebyshev interpolation at Chebyshev nodes.

    Minimises the Runge phenomenon by using Chebyshev-spaced nodes.

    Parameters
    ----------
    f : callable
    n : number of interpolation points
    a, b : interval
    """
    k = np.arange(n)
    nodes = 0.5 * (a + b) + 0.5 * (b - a) * np.cos(np.pi * (k + 0.5) / n)
    values = np.array([f(x) for x in nodes])
    return lagrange_interpolation(nodes, values)


# ====================== Sparse Multivariate Polynomial ======================

class MultiPoly:
    """
    Sparse multivariate polynomial.

    Stored as a dict mapping exponent tuples to coefficients.
    Example: x^2*y + 3*x*y^2 -> {(2,1): 1.0, (1,2): 3.0}
    """

    def __init__(self, terms: Dict[tuple, float] = None, n_vars: int = 2):
        self.n_vars = n_vars
        self.terms = {}
        if terms:
            for exp, coeff in terms.items():
                if abs(coeff) > 1e-15:
                    exp = tuple(exp) if len(exp) == n_vars else tuple(exp) + (0,) * (n_vars - len(exp))
                    self.terms[exp] = float(coeff)

    @property
    def total_degree(self) -> int:
        if not self.terms:
            return -1
        return max(sum(e) for e in self.terms)

    @property
    def is_zero(self) -> bool:
        return len(self.terms) == 0

    def __repr__(self) -> str:
        if not self.terms:
            return "MultiPoly(0)"
        var_names = ['x', 'y', 'z', 'w', 'u', 'v'][:self.n_vars]
        parts = []
        for exp in sorted(self.terms.keys(), key=lambda e: (-sum(e), e), reverse=False):
            c = self.terms[exp]
            term_parts = []
            for i, e in enumerate(exp):
                if e > 0:
                    name = var_names[i] if i < len(var_names) else f"x{i}"
                    if e == 1:
                        term_parts.append(name)
                    else:
                        term_parts.append(f"{name}^{e}")
            if not term_parts:
                parts.append(f"{c:g}")
            elif abs(c - 1.0) < 1e-15:
                parts.append("*".join(term_parts))
            elif abs(c + 1.0) < 1e-15:
                parts.append("-" + "*".join(term_parts))
            else:
                parts.append(f"{c:g}*" + "*".join(term_parts))
        return "MultiPoly(" + " + ".join(parts).replace("+ -", "- ") + ")"

    def __call__(self, *args) -> float:
        """Evaluate at a point."""
        result = 0.0
        for exp, coeff in self.terms.items():
            term = coeff
            for i, e in enumerate(exp):
                if e > 0:
                    term *= args[i] ** e
            result += term
        return result

    def __add__(self, other: 'MultiPoly') -> 'MultiPoly':
        if not isinstance(other, MultiPoly):
            other = MultiPoly({(0,) * self.n_vars: float(other)}, self.n_vars)
        result = MultiPoly(n_vars=max(self.n_vars, other.n_vars))
        result.terms = dict(self.terms)
        for exp, coeff in other.terms.items():
            result.terms[exp] = result.terms.get(exp, 0.0) + coeff
            if abs(result.terms[exp]) < 1e-15:
                del result.terms[exp]
        return result

    def __neg__(self) -> 'MultiPoly':
        return MultiPoly({e: -c for e, c in self.terms.items()}, self.n_vars)

    def __sub__(self, other: 'MultiPoly') -> 'MultiPoly':
        return self + (-other)

    def __mul__(self, other: 'MultiPoly') -> 'MultiPoly':
        if not isinstance(other, MultiPoly):
            other = MultiPoly({(0,) * self.n_vars: float(other)}, self.n_vars)
        n = max(self.n_vars, other.n_vars)
        result = MultiPoly(n_vars=n)
        for e1, c1 in self.terms.items():
            for e2, c2 in other.terms.items():
                exp = tuple(a + b for a, b in zip(e1, e2))
                result.terms[exp] = result.terms.get(exp, 0.0) + c1 * c2
        # Clean near-zero
        result.terms = {e: c for e, c in result.terms.items() if abs(c) > 1e-15}
        return result

    def partial_derivative(self, var_idx: int) -> 'MultiPoly':
        """Partial derivative with respect to variable var_idx."""
        result = MultiPoly(n_vars=self.n_vars)
        for exp, coeff in self.terms.items():
            if exp[var_idx] > 0:
                new_exp = list(exp)
                new_coeff = coeff * exp[var_idx]
                new_exp[var_idx] -= 1
                result.terms[tuple(new_exp)] = new_coeff
        return result

    def gradient(self) -> List['MultiPoly']:
        """Gradient vector (list of partial derivatives)."""
        return [self.partial_derivative(i) for i in range(self.n_vars)]

    def leading_monomial(self, order: str = 'grevlex') -> tuple:
        """
        Leading monomial under a given monomial ordering.

        Supported: 'lex', 'grlex', 'grevlex'
        """
        if not self.terms:
            return (0,) * self.n_vars
        if order == 'lex':
            return max(self.terms.keys())
        elif order == 'grlex':
            return max(self.terms.keys(), key=lambda e: (sum(e), e))
        else:  # grevlex
            return max(self.terms.keys(),
                       key=lambda e: (sum(e), tuple(-ei for ei in reversed(e))))


# ====================== Groebner Basis (Buchberger) ======================

def _s_polynomial(f: MultiPoly, g: MultiPoly, order: str = 'grevlex') -> MultiPoly:
    """Compute the S-polynomial of f and g."""
    lm_f = f.leading_monomial(order)
    lm_g = g.leading_monomial(order)
    lcm_exp = tuple(max(a, b) for a, b in zip(lm_f, lm_g))
    lc_f = f.terms[lm_f]
    lc_g = g.terms[lm_g]
    # x^(lcm - lm_f) * f / lc_f
    exp_f = tuple(a - b for a, b in zip(lcm_exp, lm_f))
    exp_g = tuple(a - b for a, b in zip(lcm_exp, lm_g))
    mono_f = MultiPoly({exp_f: 1.0 / lc_f}, f.n_vars)
    mono_g = MultiPoly({exp_g: 1.0 / lc_g}, g.n_vars)
    return mono_f * f - mono_g * g


def _reduce_poly(f: MultiPoly, basis: List[MultiPoly],
                 order: str = 'grevlex') -> MultiPoly:
    """Reduce polynomial f modulo a list of polynomials (multivariate division)."""
    r = MultiPoly(n_vars=f.n_vars)
    p = MultiPoly(dict(f.terms), f.n_vars)
    while not p.is_zero:
        divided = False
        lm_p = p.leading_monomial(order)
        lc_p = p.terms.get(lm_p, 0.0)
        for g in basis:
            lm_g = g.leading_monomial(order)
            lc_g = g.terms.get(lm_g, 0.0)
            if abs(lc_g) < 1e-15:
                continue
            # Check divisibility
            if all(a >= b for a, b in zip(lm_p, lm_g)):
                exp_diff = tuple(a - b for a, b in zip(lm_p, lm_g))
                mono = MultiPoly({exp_diff: lc_p / lc_g}, p.n_vars)
                p = p - mono * g
                divided = True
                break
        if not divided:
            r.terms[lm_p] = r.terms.get(lm_p, 0.0) + lc_p
            p.terms.pop(lm_p, None)
    return r


def groebner_basis(polys: List[MultiPoly], order: str = 'grevlex',
                   max_iter: int = 500) -> List[MultiPoly]:
    """
    Compute a Groebner basis using Buchberger's algorithm.

    Parameters
    ----------
    polys : list of MultiPoly
    order : monomial ordering ('lex', 'grlex', 'grevlex')
    max_iter : maximum iterations to prevent infinite loops

    Returns
    -------
    basis : list of MultiPoly forming a Groebner basis
    """
    basis = [MultiPoly(dict(p.terms), p.n_vars) for p in polys if not p.is_zero]
    if not basis:
        return []
    pairs = [(i, j) for i in range(len(basis)) for j in range(i+1, len(basis))]
    iteration = 0
    while pairs and iteration < max_iter:
        i, j = pairs.pop(0)
        if i >= len(basis) or j >= len(basis):
            continue
        s = _s_polynomial(basis[i], basis[j], order)
        r = _reduce_poly(s, basis, order)
        if not r.is_zero:
            new_idx = len(basis)
            basis.append(r)
            for k in range(new_idx):
                pairs.append((k, new_idx))
        iteration += 1
    # Minimal reduction
    reduced = []
    for i, g in enumerate(basis):
        others = basis[:i] + basis[i+1:]
        r = _reduce_poly(g, others, order) if others else g
        if not r.is_zero:
            reduced.append(r)
    return reduced if reduced else basis


# ====================== Rational Function ======================

class RationalFunc:
    """
    Rational function p(x)/q(x) with automatic simplification.
    """

    def __init__(self, numerator: Poly, denominator: Poly = None):
        if denominator is None:
            denominator = Poly([1.0])
        if denominator.is_zero:
            raise ZeroDivisionError("Denominator cannot be zero")
        # Simplify by GCD
        g = poly_gcd(numerator, denominator)
        if g.degree > 0:
            self.num, _ = numerator.divmod(g)
            self.den, _ = denominator.divmod(g)
        else:
            self.num = numerator
            self.den = denominator
        # Normalise sign
        if self.den.leading_coeff < 0:
            self.num = -self.num
            self.den = -self.den

    def __call__(self, x) -> float:
        n = self.num(x)
        d = self.den(x)
        if isinstance(d, np.ndarray):
            result = np.where(np.abs(d) > 1e-15, n / d, np.inf)
            return result
        if abs(d) < 1e-15:
            return float('inf')
        return n / d

    def __repr__(self) -> str:
        return f"RationalFunc({self.num} / {self.den})"

    def __add__(self, other: 'RationalFunc') -> 'RationalFunc':
        if not isinstance(other, RationalFunc):
            other = RationalFunc(Poly([other]))
        num = self.num * other.den + other.num * self.den
        den = self.den * other.den
        return RationalFunc(num, den)

    def __sub__(self, other: 'RationalFunc') -> 'RationalFunc':
        if not isinstance(other, RationalFunc):
            other = RationalFunc(Poly([other]))
        num = self.num * other.den - other.num * self.den
        den = self.den * other.den
        return RationalFunc(num, den)

    def __mul__(self, other: 'RationalFunc') -> 'RationalFunc':
        if not isinstance(other, RationalFunc):
            other = RationalFunc(Poly([other]))
        return RationalFunc(self.num * other.num, self.den * other.den)

    def __truediv__(self, other: 'RationalFunc') -> 'RationalFunc':
        if not isinstance(other, RationalFunc):
            other = RationalFunc(Poly([other]))
        return RationalFunc(self.num * other.den, self.den * other.num)

    def derivative(self) -> 'RationalFunc':
        """Quotient rule: (n'd - nd') / d^2."""
        nd = self.num.derivative()
        dd = self.den.derivative()
        num = nd * self.den - self.num * dd
        den = self.den * self.den
        return RationalFunc(num, den)

    def partial_fraction(self) -> List[Tuple['RationalFunc', int]]:
        """
        Partial fraction decomposition (simple poles only).

        Returns list of (RationalFunc, multiplicity) for each pole.
        """
        roots = self.den.roots()
        terms = []
        for root in roots:
            # Residue at this root
            num_val = self.num(root)
            den_deriv = self.den.derivative()(root)
            if abs(den_deriv) > 1e-15:
                residue = num_val / den_deriv
                terms.append((root, complex(residue)))
        return terms

    def poles(self) -> np.ndarray:
        """Find poles (roots of denominator)."""
        return self.den.roots()

    def zeros(self) -> np.ndarray:
        """Find zeros (roots of numerator)."""
        return self.num.roots()


# ====================== Utility Functions ======================

def poly_from_roots(roots: Sequence[complex]) -> Poly:
    """
    Construct a monic polynomial from its roots.

    p(x) = (x - r_0)(x - r_1)...(x - r_{n-1})
    """
    result = Poly([1.0])
    for r in roots:
        result = result * Poly([1.0, -r])
    return result


def poly_fit(x: np.ndarray, y: np.ndarray, degree: int) -> Poly:
    """
    Least-squares polynomial fit.

    Parameters
    ----------
    x, y : data points
    degree : polynomial degree

    Returns
    -------
    Poly : best-fit polynomial
    """
    coeffs = np.polyfit(np.asarray(x, dtype=float),
                        np.asarray(y, dtype=float), degree)
    return Poly(coeffs)


def poly_compose(p: Poly, q: Poly) -> Poly:
    """
    Polynomial composition: compute p(q(x)).

    Uses Horner's method on polynomials.
    """
    result = Poly([0.0])
    for c in p._c:
        result = result * q + Poly([c])
    return result


def poly_gcd_chain(*polys: Poly) -> Poly:
    """GCD of multiple polynomials."""
    from functools import reduce
    return reduce(poly_gcd, polys)


# ====================== Exports ======================

__all__ = [
    'Poly', 'MultiPoly', 'RationalFunc',
    'poly_gcd', 'poly_lcm', 'poly_extended_gcd',
    'square_free_factorisation',
    'sylvester_matrix', 'resultant', 'discriminant',
    'lagrange_interpolation', 'newton_interpolation',
    'chebyshev_interpolation',
    'groebner_basis',
    'poly_from_roots', 'poly_fit', 'poly_compose', 'poly_gcd_chain',
]
