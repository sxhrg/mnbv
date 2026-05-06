"""
HaLa Symbolic-Numeric Matrix Integration Module

Provides a bridge between symbolic computation (SymPy) and numeric
computation (NumPy / HaLa Matrix). This module enables:

  - Symbolic matrix construction and manipulation
  - Conversion between SymPy matrices and HaLa/NumPy arrays
  - Symbolic linear algebra (determinant, inverse, eigenvalues, decompositions)
  - Lambdification of symbolic matrices to fast numeric callables
  - Jacobian, Hessian, Wronskian computation
  - Gram-Schmidt orthogonalization (symbolic)
  - Matrix calculus (differentiation, integration of matrix elements)
  - Matrix functions (exp, log, sqrt, sin, cos)
  - Symbolic-numeric ODE system integration
"""

from __future__ import annotations

from typing import Any, Callable, Dict, List, Optional, Sequence, Tuple, Union

import numpy as np
import sympy as sp
from sympy import Matrix as SpMatrix


# ---------------------------------------------------------------------------
# Conversion helpers
# ---------------------------------------------------------------------------

def to_hala_matrix(sympy_matrix: SpMatrix) -> Any:
    """Convert a SymPy matrix to a HaLa Matrix.

    If the matrix contains free symbols, it is wrapped in a
    :class:`SymbolicMatrix`. Otherwise it is converted to a numeric
    HaLa ``Matrix``.

    Args:
        sympy_matrix: SymPy ``Matrix`` object.

    Returns:
        ``SymbolicMatrix`` or HaLa ``Matrix``.
    """
    from hala.numeric.matrix import Matrix

    if sympy_matrix.free_symbols:
        return SymbolicMatrix(sympy_matrix)
    else:
        arr = np.array(sympy_matrix.tolist(), dtype=float)
        return Matrix(arr)


def to_sympy_matrix(hala_matrix: Any) -> SpMatrix:
    """Convert a HaLa Matrix (or SymbolicMatrix) to a SymPy matrix.

    Args:
        hala_matrix: HaLa ``Matrix`` or ``SymbolicMatrix``.

    Returns:
        SymPy ``Matrix``.
    """
    if isinstance(hala_matrix, SymbolicMatrix):
        return hala_matrix._sp
    if hasattr(hala_matrix, 'data'):
        return SpMatrix(hala_matrix.data.tolist())
    return SpMatrix(hala_matrix)


def from_numpy(arr: np.ndarray) -> SpMatrix:
    """Convert a NumPy array to a SymPy matrix.

    Args:
        arr: 2-D NumPy array.

    Returns:
        SymPy ``Matrix``.
    """
    return SpMatrix(arr.tolist())


def to_numpy(sympy_matrix: SpMatrix, dtype: type = float) -> np.ndarray:
    """Convert a SymPy matrix (numeric) to a NumPy array.

    Args:
        sympy_matrix: SymPy ``Matrix`` (must not contain free symbols).
        dtype: NumPy dtype.

    Returns:
        NumPy ``ndarray``.

    Raises:
        ValueError: If the matrix contains free symbols.
    """
    if sympy_matrix.free_symbols:
        raise ValueError(
            "Cannot convert a symbolic matrix to NumPy. "
            "Use .subs() or .evalf() first."
        )
    return np.array(sympy_matrix.tolist(), dtype=dtype)


# ---------------------------------------------------------------------------
# SymbolicMatrix class
# ---------------------------------------------------------------------------

class SymbolicMatrix:
    """Unified symbolic matrix class bridging SymPy and HaLa.

    Wraps a SymPy ``Matrix`` and provides a rich API for symbolic linear
    algebra, calculus on matrix elements, and conversion to fast numeric
    callables.

    Args:
        data: SymPy ``Matrix``, nested list, or NumPy array.

    Examples:
        >>> import sympy as sp
        >>> x, y = sp.symbols('x y')
        >>> M = SymbolicMatrix([[x, y], [y, x**2]])
        >>> M.det()
        x**3 - y**2
    """

    def __init__(self, data: Union[SpMatrix, List, np.ndarray]):
        if isinstance(data, SpMatrix):
            self._sp = data
        elif isinstance(data, np.ndarray):
            self._sp = SpMatrix(data.tolist())
        else:
            self._sp = SpMatrix(data)

    # -- Properties ----------------------------------------------------------

    @property
    def shape(self) -> Tuple[int, int]:
        """Matrix dimensions ``(rows, cols)``."""
        return self._sp.shape

    @property
    def rows(self) -> int:
        return self._sp.rows

    @property
    def cols(self) -> int:
        return self._sp.cols

    @property
    def T(self) -> SymbolicMatrix:
        """Transpose."""
        return SymbolicMatrix(self._sp.T)

    @property
    def H(self) -> SymbolicMatrix:
        """Conjugate transpose (Hermitian adjoint)."""
        return SymbolicMatrix(self._sp.H)

    @property
    def free_symbols(self):
        """Free symbols in the matrix."""
        return self._sp.free_symbols

    @property
    def is_square(self) -> bool:
        return self._sp.is_square

    @property
    def is_symmetric(self) -> bool:
        return self._sp.is_symmetric()

    # -- Representation ------------------------------------------------------

    def __repr__(self) -> str:
        return f"SymbolicMatrix({self._sp})"

    def __str__(self) -> str:
        return str(self._sp)

    def __getitem__(self, key):
        result = self._sp.__getitem__(key)
        if isinstance(result, SpMatrix):
            return SymbolicMatrix(result)
        return result

    def __setitem__(self, key, value):
        self._sp.__setitem__(key, value)

    # -- Arithmetic ----------------------------------------------------------

    def __add__(self, other):
        if isinstance(other, SymbolicMatrix):
            return SymbolicMatrix(self._sp + other._sp)
        return SymbolicMatrix(self._sp + other)

    def __radd__(self, other):
        return SymbolicMatrix(other + self._sp)

    def __sub__(self, other):
        if isinstance(other, SymbolicMatrix):
            return SymbolicMatrix(self._sp - other._sp)
        return SymbolicMatrix(self._sp - other)

    def __rsub__(self, other):
        return SymbolicMatrix(other - self._sp)

    def __mul__(self, other):
        """Element-wise multiplication (scalar or Hadamard)."""
        if isinstance(other, SymbolicMatrix):
            return SymbolicMatrix(
                self._sp.multiply_elementwise(other._sp)
            )
        return SymbolicMatrix(self._sp * other)

    def __rmul__(self, other):
        return SymbolicMatrix(other * self._sp)

    def __matmul__(self, other):
        """Matrix multiplication."""
        if isinstance(other, SymbolicMatrix):
            return SymbolicMatrix(self._sp * other._sp)
        return SymbolicMatrix(self._sp * other)

    def __rmatmul__(self, other):
        if isinstance(other, SymbolicMatrix):
            return SymbolicMatrix(other._sp * self._sp)
        return SymbolicMatrix(other * self._sp)

    def __truediv__(self, other):
        return SymbolicMatrix(self._sp / other)

    def __pow__(self, n):
        return SymbolicMatrix(self._sp ** n)

    def __neg__(self):
        return SymbolicMatrix(-self._sp)

    def __eq__(self, other):
        if isinstance(other, SymbolicMatrix):
            return self._sp == other._sp
        return self._sp == other

    # -- Core linear algebra -------------------------------------------------

    def det(self) -> Any:
        """Determinant."""
        return self._sp.det()

    def trace(self) -> Any:
        """Trace (sum of diagonal elements)."""
        return self._sp.trace()

    def inv(self, method: str = 'GE') -> SymbolicMatrix:
        """Matrix inverse.

        Args:
            method: ``'GE'`` (Gauss elimination), ``'LU'``, ``'ADJ'``
                (adjugate), ``'CH'`` (Cholesky), ``'LDL'``.
        """
        return SymbolicMatrix(self._sp.inv(method=method))

    def pinv(self) -> SymbolicMatrix:
        """Moore-Penrose pseudoinverse."""
        return SymbolicMatrix(self._sp.pinv())

    def adjugate(self) -> SymbolicMatrix:
        """Classical adjugate (adjoint) matrix."""
        return SymbolicMatrix(self._sp.adjugate())

    def cofactor_matrix(self) -> SymbolicMatrix:
        """Cofactor matrix."""
        return SymbolicMatrix(self._sp.cofactor_matrix())

    def minor(self, i: int, j: int) -> Any:
        """Minor M_{ij} (determinant of submatrix with row i, col j removed)."""
        return self._sp.minor(i, j)

    def rank(self) -> int:
        """Matrix rank."""
        return self._sp.rank()

    def condition_number(self) -> Any:
        """Condition number (ratio of largest to smallest singular value)."""
        return self._sp.condition_number()

    # -- Eigenvalue problems -------------------------------------------------

    def eigenvals(self, **kwargs) -> Dict:
        """Eigenvalues with multiplicities.

        Returns:
            ``{eigenvalue: multiplicity}``
        """
        return self._sp.eigenvals(**kwargs)

    def eigenvects(self, **kwargs) -> List:
        """Eigenvectors.

        Returns:
            List of ``(eigenvalue, multiplicity, [eigenvectors])``
        """
        return self._sp.eigenvects(**kwargs)

    def singular_values(self) -> List:
        """Singular values."""
        return self._sp.singular_values()

    def diagonalize(self, **kwargs) -> Tuple[SymbolicMatrix, SymbolicMatrix]:
        """Diagonalize: return ``(P, D)`` such that ``M = P * D * P^-1``.

        Raises:
            ``MatrixError`` if the matrix is not diagonalizable.
        """
        P, D = self._sp.diagonalize(**kwargs)
        return SymbolicMatrix(P), SymbolicMatrix(D)

    def jordan_form(self) -> Tuple[SymbolicMatrix, SymbolicMatrix]:
        """Jordan normal form: return ``(P, J)``."""
        P, J = self._sp.jordan_form()
        return SymbolicMatrix(P), SymbolicMatrix(J)

    def charpoly(self, lam: Optional[Any] = None) -> Any:
        """Characteristic polynomial."""
        if lam is None:
            lam = sp.Dummy('lambda')
        return self._sp.charpoly(lam)

    # -- Subspaces -----------------------------------------------------------

    def nullspace(self, **kwargs) -> List[SymbolicMatrix]:
        """Null space (kernel) basis vectors."""
        return [SymbolicMatrix(v) for v in self._sp.nullspace(**kwargs)]

    def columnspace(self, **kwargs) -> List[SymbolicMatrix]:
        """Column space (image) basis vectors."""
        return [SymbolicMatrix(v) for v in self._sp.columnspace(**kwargs)]

    def rowspace(self, **kwargs) -> List[SymbolicMatrix]:
        """Row space basis vectors."""
        return [SymbolicMatrix(v) for v in self._sp.rowspace(**kwargs)]

    # -- Decompositions ------------------------------------------------------

    def rref(self) -> Tuple[SymbolicMatrix, Tuple]:
        """Reduced row echelon form.

        Returns:
            ``(reduced_matrix, pivot_columns)``
        """
        reduced, pivots = self._sp.rref()
        return SymbolicMatrix(reduced), pivots

    def LUdecomposition(self) -> Tuple[SymbolicMatrix, SymbolicMatrix, List]:
        """LU decomposition: return ``(L, U, row_swaps)``."""
        L, U, swaps = self._sp.LUdecomposition()
        return SymbolicMatrix(L), SymbolicMatrix(U), swaps

    def QRdecomposition(self) -> Tuple[SymbolicMatrix, SymbolicMatrix]:
        """QR decomposition: return ``(Q, R)``."""
        Q, R = self._sp.QRdecomposition()
        return SymbolicMatrix(Q), SymbolicMatrix(R)

    def cholesky(self, hermitian: bool = True) -> SymbolicMatrix:
        """Cholesky decomposition (for positive-definite matrices)."""
        return SymbolicMatrix(self._sp.cholesky(hermitian=hermitian))

    def LDLdecomposition(self, hermitian: bool = True) -> Tuple[SymbolicMatrix, SymbolicMatrix]:
        """LDL decomposition: return ``(L, D)``."""
        L, D = self._sp.LDLdecomposition(hermitian=hermitian)
        return SymbolicMatrix(L), SymbolicMatrix(D)

    def singular_value_decomposition(self) -> Tuple[SymbolicMatrix, SymbolicMatrix, SymbolicMatrix]:
        """Singular value decomposition: return ``(U, S, V)``."""
        U, S, V = self._sp.singular_value_decomposition()
        return SymbolicMatrix(U), SymbolicMatrix(S), SymbolicMatrix(V)

    # -- Symbolic operations on elements -------------------------------------

    def simplify(self) -> SymbolicMatrix:
        """Simplify every element."""
        return SymbolicMatrix(self._sp.applyfunc(sp.simplify))

    def expand(self) -> SymbolicMatrix:
        """Expand every element."""
        return SymbolicMatrix(self._sp.applyfunc(sp.expand))

    def factor(self) -> SymbolicMatrix:
        """Factor every element."""
        return SymbolicMatrix(self._sp.applyfunc(sp.factor))

    def trigsimp(self) -> SymbolicMatrix:
        """Trigonometric simplification of every element."""
        return SymbolicMatrix(self._sp.applyfunc(sp.trigsimp))

    def applyfunc(self, func: Callable) -> SymbolicMatrix:
        """Apply a function to every element.

        Args:
            func: Callable that takes a SymPy expression and returns one.
        """
        return SymbolicMatrix(self._sp.applyfunc(func))

    def subs(self, *args, **kwargs) -> SymbolicMatrix:
        """Substitute symbols in every element."""
        return SymbolicMatrix(self._sp.subs(*args, **kwargs))

    def diff(self, *symbols) -> SymbolicMatrix:
        """Differentiate every element w.r.t. the given symbol(s)."""
        return SymbolicMatrix(self._sp.diff(*symbols))

    def integrate(self, *symbols) -> SymbolicMatrix:
        """Integrate every element w.r.t. the given symbol(s)."""
        return SymbolicMatrix(self._sp.applyfunc(
            lambda e: sp.integrate(e, *symbols)
        ))

    def limit(self, x: Any, x0: Any, dir: str = '+') -> SymbolicMatrix:
        """Compute the limit of every element."""
        return SymbolicMatrix(self._sp.applyfunc(
            lambda e: sp.limit(e, x, x0, dir=dir)
        ))

    # -- Matrix functions ----------------------------------------------------

    def exp(self) -> SymbolicMatrix:
        """Matrix exponential."""
        return SymbolicMatrix(self._sp.exp())

    def matrix_function(self, func: Callable) -> SymbolicMatrix:
        """Apply a scalar function to the matrix via diagonalization.

        For a diagonalizable matrix ``M = P D P^-1``, computes
        ``P f(D) P^-1`` where ``f(D)`` applies *func* to each diagonal entry.

        Args:
            func: Scalar function (SymPy expression -> SymPy expression).
        """
        P, D = self._sp.diagonalize()
        n = D.rows
        fD = sp.zeros(n)
        for i in range(n):
            fD[i, i] = func(D[i, i])
        return SymbolicMatrix(P * fD * P.inv())

    def norm(self, ord: Any = 'fro') -> Any:
        """Matrix norm.

        Args:
            ord: ``'fro'`` (Frobenius), ``2`` (spectral), ``1``, ``sp.oo``, etc.
        """
        return self._sp.norm(ord)

    # -- Numeric conversion --------------------------------------------------

    def lambdify(
        self,
        symbols: List,
        modules: Union[str, List[str]] = 'numpy',
    ) -> Callable:
        """Convert to a fast callable numeric function.

        Args:
            symbols: Ordered list of input symbols.
            modules: Numerical backend(s).

        Returns:
            Callable that accepts numeric arguments and returns a NumPy array.

        Examples:
            >>> import sympy as sp
            >>> x, y = sp.symbols('x y')
            >>> M = SymbolicMatrix([[x, y], [y, x**2]])
            >>> f = M.lambdify([x, y])
            >>> f(1.0, 2.0)
            array([[1., 2.],
                   [2., 1.]])
        """
        funcs = []
        for i in range(self._sp.rows):
            row_funcs = []
            for j in range(self._sp.cols):
                row_funcs.append(
                    sp.lambdify(symbols, self._sp[i, j], modules=modules)
                )
            funcs.append(row_funcs)

        def matrix_func(*args):
            return np.array(
                [[f(*args) for f in row] for row in funcs],
                dtype=float,
            )

        return matrix_func

    def lambdify_hala(self, symbols: List, modules: str = 'numpy') -> Callable:
        """Like :meth:`lambdify` but returns a HaLa ``Matrix``.

        Args:
            symbols: Input symbols.
            modules: Backend.

        Returns:
            Callable returning a HaLa ``Matrix``.
        """
        from hala.numeric.matrix import Matrix
        np_func = self.lambdify(symbols, modules)

        def hala_func(*args):
            return Matrix(np_func(*args))

        return hala_func

    def evalf(self, n: int = 15, subs: Optional[Dict] = None) -> np.ndarray:
        """Numerically evaluate the matrix.

        Args:
            n: Significant digits.
            subs: Substitution dictionary for remaining symbols.

        Returns:
            NumPy array.
        """
        m = self._sp
        if subs:
            m = m.subs(subs)
        return np.array(m.evalf(n).tolist(), dtype=float)

    def to_numpy(self, subs: Optional[Dict] = None, dtype: type = float) -> np.ndarray:
        """Convert to NumPy array (must be fully numeric after substitution).

        Args:
            subs: Substitution dictionary.
            dtype: NumPy dtype.
        """
        m = self._sp
        if subs:
            m = m.subs(subs)
        if m.free_symbols:
            raise ValueError(
                f"Matrix still contains symbols: {m.free_symbols}. "
                "Provide substitutions for all symbols."
            )
        return np.array(m.tolist(), dtype=dtype)

    def to_sympy(self) -> SpMatrix:
        """Return the underlying SymPy matrix."""
        return self._sp

    def to_latex(self) -> str:
        """Return a LaTeX representation."""
        return sp.latex(self._sp)


# ---------------------------------------------------------------------------
# Special matrix constructors
# ---------------------------------------------------------------------------

def symbolic_eye(n: int) -> SymbolicMatrix:
    """Symbolic identity matrix."""
    return SymbolicMatrix(sp.eye(n))


def symbolic_zeros(rows: int, cols: Optional[int] = None) -> SymbolicMatrix:
    """Symbolic zero matrix."""
    if cols is None:
        cols = rows
    return SymbolicMatrix(sp.zeros(rows, cols))


def symbolic_ones(rows: int, cols: Optional[int] = None) -> SymbolicMatrix:
    """Symbolic matrix of ones."""
    if cols is None:
        cols = rows
    return SymbolicMatrix(sp.ones(rows, cols))


def symbolic_diag(*args) -> SymbolicMatrix:
    """Symbolic diagonal matrix."""
    return SymbolicMatrix(sp.diag(*args))


def vandermonde(symbols: List, n: Optional[int] = None) -> SymbolicMatrix:
    """Construct a Vandermonde matrix.

    Args:
        symbols: List of symbolic variables.
        n: Number of columns (default: ``len(symbols)``).

    Returns:
        Vandermonde matrix where ``V[i, j] = symbols[i]**j``.
    """
    m = len(symbols)
    if n is None:
        n = m
    return SymbolicMatrix(
        SpMatrix(m, n, lambda i, j: symbols[i] ** j)
    )


def hilbert(n: int) -> SymbolicMatrix:
    """Construct the n x n Hilbert matrix (symbolic, exact rational entries).

    ``H[i, j] = 1 / (i + j + 1)``
    """
    return SymbolicMatrix(
        SpMatrix(n, n, lambda i, j: sp.Rational(1, i + j + 1))
    )


# ---------------------------------------------------------------------------
# Matrix calculus helpers
# ---------------------------------------------------------------------------

def jacobian_matrix(funcs: List[Any], variables: List[Any]) -> SymbolicMatrix:
    """Compute the Jacobian matrix.

    Args:
        funcs: List of scalar functions.
        variables: List of variables.

    Returns:
        Jacobian as a ``SymbolicMatrix``.
    """
    return SymbolicMatrix(SpMatrix(funcs).jacobian(variables))


def hessian_matrix(func: Any, variables: List[Any]) -> SymbolicMatrix:
    """Compute the Hessian matrix of a scalar function.

    Args:
        func: Scalar function.
        variables: List of variables.

    Returns:
        Hessian as a ``SymbolicMatrix``.
    """
    return SymbolicMatrix(sp.hessian(func, variables))


def wronskian_matrix(funcs: List[Any], var: Any) -> SymbolicMatrix:
    """Compute the Wronskian matrix.

    Used to test linear independence of functions.

    Args:
        funcs: List of functions.
        var: Independent variable.

    Returns:
        Wronskian as a ``SymbolicMatrix``.
    """
    n = len(funcs)
    W = SpMatrix(n, n, lambda i, j: sp.diff(funcs[j], var, i))
    return SymbolicMatrix(W)


def wronskian(funcs: List[Any], var: Any) -> Any:
    """Compute the Wronskian determinant.

    Args:
        funcs: List of functions.
        var: Independent variable.

    Returns:
        Wronskian determinant (scalar).
    """
    return wronskian_matrix(funcs, var).det()


# ---------------------------------------------------------------------------
# Symbolic linear system solving
# ---------------------------------------------------------------------------

def symbolic_solve_linear_system(
    A: Union[SymbolicMatrix, SpMatrix],
    b: Union[SymbolicMatrix, SpMatrix],
) -> SymbolicMatrix:
    """Solve the symbolic linear system ``A x = b``.

    Args:
        A: Coefficient matrix.
        b: Right-hand side vector/matrix.

    Returns:
        Solution as a ``SymbolicMatrix``.
    """
    A_sp = A._sp if isinstance(A, SymbolicMatrix) else A
    b_sp = b._sp if isinstance(b, SymbolicMatrix) else b
    return SymbolicMatrix(A_sp.solve(b_sp))


def symbolic_least_squares(
    A: Union[SymbolicMatrix, SpMatrix],
    b: Union[SymbolicMatrix, SpMatrix],
) -> SymbolicMatrix:
    """Solve the least-squares problem ``min ||Ax - b||^2``.

    Uses the normal equations: ``x = (A^T A)^-1 A^T b``.

    Args:
        A: Coefficient matrix.
        b: Right-hand side.

    Returns:
        Least-squares solution.
    """
    A_sp = A._sp if isinstance(A, SymbolicMatrix) else A
    b_sp = b._sp if isinstance(b, SymbolicMatrix) else b
    AtA = A_sp.T * A_sp
    Atb = A_sp.T * b_sp
    return SymbolicMatrix(AtA.solve(Atb))


# ---------------------------------------------------------------------------
# Gram-Schmidt
# ---------------------------------------------------------------------------

def gram_schmidt_symbolic(
    vectors: List[Union[SymbolicMatrix, SpMatrix]],
    orthonormal: bool = True,
) -> List[SymbolicMatrix]:
    """Symbolic Gram-Schmidt orthogonalization.

    Args:
        vectors: List of column vectors.
        orthonormal: If ``True``, normalize the result.

    Returns:
        List of orthogonal (or orthonormal) vectors.
    """
    sp_vecs = [
        v._sp if isinstance(v, SymbolicMatrix) else v
        for v in vectors
    ]
    result = sp.GramSchmidt(sp_vecs, orthonormal=orthonormal)
    return [SymbolicMatrix(v) for v in result]


# ---------------------------------------------------------------------------
# Symbolic ODE system integration bridge
# ---------------------------------------------------------------------------

def symbolic_ode_system_to_numeric(
    A: Union[SymbolicMatrix, SpMatrix],
    t_sym: Any,
    params: Optional[Dict] = None,
) -> Callable:
    """Convert a symbolic linear ODE system ``x' = A(t) x`` to a numeric RHS.

    Args:
        A: Symbolic matrix (may depend on *t_sym* and parameters).
        t_sym: Time symbol.
        params: Parameter substitutions ``{symbol: value}``.

    Returns:
        Callable ``f(t, x)`` suitable for ``scipy.integrate.solve_ivp``.
    """
    A_sp = A._sp if isinstance(A, SymbolicMatrix) else A
    if params:
        A_sp = A_sp.subs(params)

    # Lambdify each element
    n = A_sp.rows
    funcs = []
    for i in range(n):
        row = []
        for j in range(n):
            row.append(sp.lambdify(t_sym, A_sp[i, j], modules='numpy'))
        funcs.append(row)

    def rhs(t: float, x: np.ndarray) -> np.ndarray:
        A_num = np.array([[f(t) for f in row] for row in funcs], dtype=float)
        return A_num @ x

    return rhs


def matrix_exp_numeric(
    A: Union[SymbolicMatrix, SpMatrix],
    subs: Optional[Dict] = None,
) -> np.ndarray:
    """Compute the matrix exponential numerically.

    Args:
        A: Symbolic or numeric matrix.
        subs: Substitutions for any remaining symbols.

    Returns:
        NumPy array ``exp(A)``.
    """
    from hala.numeric.linalg import expm as hala_expm

    A_sp = A._sp if isinstance(A, SymbolicMatrix) else A
    if subs:
        A_sp = A_sp.subs(subs)
    A_np = np.array(A_sp.evalf().tolist(), dtype=float)
    return hala_expm(A_np).data


# ---------------------------------------------------------------------------
# __all__
# ---------------------------------------------------------------------------

__all__ = [
    # Core class
    "SymbolicMatrix",

    # Conversion
    "to_hala_matrix", "to_sympy_matrix",
    "from_numpy", "to_numpy",

    # Constructors
    "symbolic_eye", "symbolic_zeros", "symbolic_ones", "symbolic_diag",
    "vandermonde", "hilbert",

    # Matrix calculus
    "jacobian_matrix", "hessian_matrix",
    "wronskian_matrix", "wronskian",

    # Linear systems
    "symbolic_solve_linear_system", "symbolic_least_squares",

    # Gram-Schmidt
    "gram_schmidt_symbolic",

    # ODE bridge
    "symbolic_ode_system_to_numeric", "matrix_exp_numeric",
]
