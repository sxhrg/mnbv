"""
HaLa MATLAB Compatibility Layer
提供与MATLAB API兼容的接口

MATLAB Compatibility Layer for HaLa
Provides MATLAB-compatible API interface
"""

import hala as hl
import numpy as np
from typing import Optional, Union, Tuple


# Matrix creation functions
def zeros(*args):
    """Create matrix of zeros - MATLAB zeros() equivalent"""
    if len(args) == 1:
        if isinstance(args[0], (list, tuple)):
            shape = args[0]
        else:
            shape = (args[0], args[0])
    else:
        shape = args
    return hl.zeros(shape)


def ones(*args):
    """Create matrix of ones - MATLAB ones() equivalent"""
    if len(args) == 1:
        if isinstance(args[0], (list, tuple)):
            shape = args[0]
        else:
            shape = (args[0], args[0])
    else:
        shape = args
    return hl.ones(shape)


def eye(n, m=None):
    """Create identity matrix - MATLAB eye() equivalent"""
    if m is None:
        m = n
    return hl.eye(n, m)


def rand(*args):
    """Uniformly distributed random numbers - MATLAB rand() equivalent"""
    if len(args) == 1:
        if isinstance(args[0], (list, tuple)):
            shape = args[0]
        else:
            shape = (args[0], args[0])
    else:
        shape = args
    return hl.random.uniform(0, 1, shape)


def randn(*args):
    """Normally distributed random numbers - MATLAB randn() equivalent"""
    if len(args) == 1:
        if isinstance(args[0], (list, tuple)):
            shape = args[0]
        else:
            shape = (args[0], args[0])
    else:
        shape = args
    return hl.random.normal(0, 1, shape)


def linspace(start, stop, n=100):
    """Linearly spaced vector - MATLAB linspace() equivalent"""
    return hl.linspace(start, stop, n, endpoint=True)


def logspace(start, stop, n=50, base=10.0):
    """Logarithmically spaced vector - MATLAB logspace() equivalent"""
    return hl.logspace(start, stop, n, base=base, endpoint=True)


def meshgrid(x, y, indexing='xy'):
    """Create 2D grid - MATLAB meshgrid() equivalent"""
    return hl.meshgrid(x, y, indexing=indexing)


# Matrix operations
def transpose(A):
    """Matrix transpose - MATLAB A' equivalent"""
    return hl.transpose(A)


def inv(A):
    """Matrix inverse - MATLAB inv() equivalent"""
    return hl.linalg.inv(A)


def det(A):
    """Matrix determinant - MATLAB det() equivalent"""
    return hl.linalg.det(A)


def trace(A):
    """Matrix trace - MATLAB trace() equivalent"""
    return hl.trace(A)


def rank(A, tol=None):
    """Matrix rank - MATLAB rank() equivalent"""
    return hl.linalg.matrix_rank(A, tol=tol)


def norm(x, ord=None):
    """Vector/matrix norm - MATLAB norm() equivalent"""
    return hl.linalg.norm(x, ord=ord)


def eig(A):
    """Eigenvalues and eigenvectors - MATLAB eig() equivalent"""
    eigenvalues, eigenvectors = hl.linalg.eig(A)
    return eigenvectors, eigenvalues  # MATLAB returns [V, D]


def svd(A, full_matrices=True):
    """Singular value decomposition - MATLAB svd() equivalent"""
    U, S, Vh = hl.linalg.svd(A, full_matrices=full_matrices)
    return U, S, Vh.T  # MATLAB returns V not V^H


def qr(A, mode='full'):
    """QR decomposition - MATLAB qr() equivalent"""
    return hl.linalg.qr(A, mode=mode)


def chol(A):
    """Cholesky decomposition - MATLAB chol() equivalent"""
    return hl.linalg.cholesky(A, lower=False)  # MATLAB returns upper triangular


def lu(A):
    """LU decomposition - MATLAB lu() equivalent"""
    P, L, U = hl.linalg.lu(A)
    return P, L, U


# Linear systems
def mldivide(A, b):
    """Left matrix division - MATLAB A\\b equivalent"""
    return hl.linalg.solve(A, b)


def mrdivide(b, A):
    """Right matrix division - MATLAB b/A equivalent"""
    return hl.linalg.solve(A.T, b.T).T


def pinv(A, tol=None):
    """Moore-Penrose pseudoinverse - MATLAB pinv() equivalent"""
    return hl.linalg.pinv(A, rcond=tol)


# Element-wise operations
def times(A, B):
    """Element-wise multiplication - MATLAB .* equivalent"""
    return hl.multiply(A, B)


def rdivide(A, B):
    """Element-wise right division - MATLAB ./ equivalent"""
    return hl.divide(A, B)


def ldivide(A, B):
    """Element-wise left division - MATLAB .\\ equivalent"""
    return hl.divide(B, A)


def power(A, p):
    """Element-wise power - MATLAB .^ equivalent"""
    return hl.power(A, p)


# Mathematical functions
def sqrt(x):
    """Square root - MATLAB sqrt() equivalent"""
    return hl.sqrt(x)


def exp(x):
    """Exponential - MATLAB exp() equivalent"""
    return hl.exp(x)


def log(x):
    """Natural logarithm - MATLAB log() equivalent"""
    return hl.log(x)


def log10(x):
    """Base-10 logarithm - MATLAB log10() equivalent"""
    return hl.log10(x)


def sin(x):
    """Sine - MATLAB sin() equivalent"""
    return hl.sin(x)


def cos(x):
    """Cosine - MATLAB cos() equivalent"""
    return hl.cos(x)


def tan(x):
    """Tangent - MATLAB tan() equivalent"""
    return hl.tan(x)


def asin(x):
    """Arcsine - MATLAB asin() equivalent"""
    return hl.arcsin(x)


def acos(x):
    """Arccosine - MATLAB acos() equivalent"""
    return hl.arccos(x)


def atan(x):
    """Arctangent - MATLAB atan() equivalent"""
    return hl.arctan(x)


def atan2(y, x):
    """Four-quadrant arctangent - MATLAB atan2() equivalent"""
    return hl.arctan2(y, x)


def abs(x):
    """Absolute value - MATLAB abs() equivalent"""
    return hl.abs(x)


def sign(x):
    """Sign function - MATLAB sign() equivalent"""
    return hl.sign(x)


def round(x):
    """Round to nearest integer - MATLAB round() equivalent"""
    return hl.round(x)


def floor(x):
    """Round toward negative infinity - MATLAB floor() equivalent"""
    return hl.floor(x)


def ceil(x):
    """Round toward positive infinity - MATLAB ceil() equivalent"""
    return hl.ceil(x)


def mod(x, y):
    """Modulus after division - MATLAB mod() equivalent"""
    return hl.mod(x, y)


def rem(x, y):
    """Remainder after division - MATLAB rem() equivalent"""
    return hl.remainder(x, y)


# Statistical functions
def sum(x, dim=None):
    """Sum of array elements - MATLAB sum() equivalent"""
    if dim is not None:
        dim = dim - 1  # MATLAB uses 1-based indexing
    return hl.sum(x, axis=dim)


def mean(x, dim=None):
    """Mean of array elements - MATLAB mean() equivalent"""
    if dim is not None:
        dim = dim - 1  # MATLAB uses 1-based indexing
    return hl.mean(x, axis=dim)


def std(x, flag=0, dim=None):
    """Standard deviation - MATLAB std() equivalent"""
    if dim is not None:
        dim = dim - 1  # MATLAB uses 1-based indexing
    ddof = 1 if flag == 0 else 0
    return hl.std(x, axis=dim, ddof=ddof)


def var(x, flag=0, dim=None):
    """Variance - MATLAB var() equivalent"""
    if dim is not None:
        dim = dim - 1  # MATLAB uses 1-based indexing
    ddof = 1 if flag == 0 else 0
    return hl.var(x, axis=dim, ddof=ddof)


def max(x, dim=None):
    """Maximum elements - MATLAB max() equivalent"""
    if dim is not None:
        dim = dim - 1  # MATLAB uses 1-based indexing
    return hl.max(x, axis=dim)


def min(x, dim=None):
    """Minimum elements - MATLAB min() equivalent"""
    if dim is not None:
        dim = dim - 1  # MATLAB uses 1-based indexing
    return hl.min(x, axis=dim)


def median(x, dim=None):
    """Median value - MATLAB median() equivalent"""
    if dim is not None:
        dim = dim - 1  # MATLAB uses 1-based indexing
    return hl.median(x, axis=dim)


def cumsum(x, dim=None):
    """Cumulative sum - MATLAB cumsum() equivalent"""
    if dim is not None:
        dim = dim - 1  # MATLAB uses 1-based indexing
    return hl.cumsum(x, axis=dim)


def cumprod(x, dim=None):
    """Cumulative product - MATLAB cumprod() equivalent"""
    if dim is not None:
        dim = dim - 1  # MATLAB uses 1-based indexing
    return hl.cumprod(x, axis=dim)


def diff(x, n=1, dim=None):
    """Differences - MATLAB diff() equivalent"""
    if dim is not None:
        dim = dim - 1  # MATLAB uses 1-based indexing
    return hl.diff(x, n=n, axis=dim)


# Array manipulation
def reshape(A, *shape):
    """Reshape array - MATLAB reshape() equivalent"""
    if len(shape) == 1 and isinstance(shape[0], (list, tuple)):
        shape = shape[0]
    return hl.reshape(A, shape)


def size(A, dim=None):
    """Array dimensions - MATLAB size() equivalent"""
    if dim is None:
        return A.shape
    else:
        return A.shape[dim - 1]  # MATLAB uses 1-based indexing


def length(x):
    """Length of vector - MATLAB length() equivalent"""
    return max(x.shape) if hasattr(x, 'shape') else len(x)


def numel(A):
    """Number of elements - MATLAB numel() equivalent"""
    return A.size if hasattr(A, 'size') else len(A)


def repmat(A, m, n=None):
    """Replicate matrix - MATLAB repmat() equivalent"""
    if n is None:
        n = m
    return hl.tile(A, (m, n))


def cat(dim, *arrays):
    """Concatenate arrays - MATLAB cat() equivalent"""
    dim = dim - 1  # MATLAB uses 1-based indexing
    return hl.concatenate(arrays, axis=dim)


def horzcat(*arrays):
    """Horizontal concatenation - MATLAB [A, B] equivalent"""
    return hl.concatenate(arrays, axis=1)


def vertcat(*arrays):
    """Vertical concatenation - MATLAB [A; B] equivalent"""
    return hl.concatenate(arrays, axis=0)


def diag(v, k=0):
    """Diagonal matrix or diagonal of matrix - MATLAB diag() equivalent"""
    return hl.diag(v, k=k)


def tril(A, k=0):
    """Lower triangular part - MATLAB tril() equivalent"""
    return hl.tril(A, k=k)


def triu(A, k=0):
    """Upper triangular part - MATLAB triu() equivalent"""
    return hl.triu(A, k=k)


def fliplr(A):
    """Flip array left to right - MATLAB fliplr() equivalent"""
    return hl.fliplr(A)


def flipud(A):
    """Flip array up to down - MATLAB flipud() equivalent"""
    return hl.flipud(A)


def rot90(A, k=1):
    """Rotate array 90 degrees - MATLAB rot90() equivalent"""
    return hl.rot90(A, k=k)


# Logical operations
def find(condition):
    """Find indices of nonzero elements - MATLAB find() equivalent"""
    indices = hl.where(condition)
    # MATLAB returns 1-based linear indices
    return hl.ravel_multi_index(indices, condition.shape) + 1


def any(x, dim=None):
    """Test if any element is true - MATLAB any() equivalent"""
    if dim is not None:
        dim = dim - 1  # MATLAB uses 1-based indexing
    return hl.any(x, axis=dim)


def all(x, dim=None):
    """Test if all elements are true - MATLAB all() equivalent"""
    if dim is not None:
        dim = dim - 1  # MATLAB uses 1-based indexing
    return hl.all(x, axis=dim)


# FFT functions
def fft(x, n=None, dim=None):
    """Fast Fourier Transform - MATLAB fft() equivalent"""
    if dim is not None:
        dim = dim - 1  # MATLAB uses 1-based indexing
    return hl.fft.fft(x, n=n, axis=dim)


def ifft(x, n=None, dim=None):
    """Inverse FFT - MATLAB ifft() equivalent"""
    if dim is not None:
        dim = dim - 1  # MATLAB uses 1-based indexing
    return hl.fft.ifft(x, n=n, axis=dim)


def fft2(x, m=None, n=None):
    """2-D FFT - MATLAB fft2() equivalent"""
    s = None
    if m is not None or n is not None:
        s = (m, n)
    return hl.fft.fft2(x, s=s)


def ifft2(x, m=None, n=None):
    """2-D inverse FFT - MATLAB ifft2() equivalent"""
    s = None
    if m is not None or n is not None:
        s = (m, n)
    return hl.fft.ifft2(x, s=s)


def fftshift(x, dim=None):
    """Shift zero-frequency component - MATLAB fftshift() equivalent"""
    if dim is not None:
        dim = dim - 1  # MATLAB uses 1-based indexing
    return hl.fft.fftshift(x, axes=dim)


def ifftshift(x, dim=None):
    """Inverse FFT shift - MATLAB ifftshift() equivalent"""
    if dim is not None:
        dim = dim - 1  # MATLAB uses 1-based indexing
    return hl.fft.ifftshift(x, axes=dim)


# Interpolation
def interp1(x, v, xq, method='linear'):
    """1-D interpolation - MATLAB interp1() equivalent"""
    return hl.interpolate.interp1d(x, v, kind=method)(xq)


def interp2(x, y, v, xq, yq, method='linear'):
    """2-D interpolation - MATLAB interp2() equivalent"""
    return hl.interpolate.interp2d(x, y, v, kind=method)(xq, yq)


# Polynomial functions
def polyval(p, x):
    """Evaluate polynomial - MATLAB polyval() equivalent"""
    return hl.polyval(p, x)


def polyfit(x, y, n):
    """Polynomial curve fitting - MATLAB polyfit() equivalent"""
    return hl.polyfit(x, y, n)


def roots(p):
    """Polynomial roots - MATLAB roots() equivalent"""
    return hl.roots(p)


def poly(r):
    """Polynomial with specified roots - MATLAB poly() equivalent"""
    return hl.poly(r)


def conv(a, b):
    """Convolution - MATLAB conv() equivalent"""
    return hl.convolve(a, b, mode='full')


def deconv(b, a):
    """Deconvolution - MATLAB deconv() equivalent"""
    return hl.deconvolve(b, a)


# ODE solvers
def ode45(odefun, tspan, y0, options=None):
    """Solve ODE with Runge-Kutta (4,5) - MATLAB ode45() equivalent"""
    result = hl.integrate.solve_ivp(
        odefun, tspan, y0, method='RK45',
        t_eval=None if options is None else options.get('t_eval')
    )
    return result.t, result.y.T  # MATLAB returns [t, y] with y transposed


def ode15s(odefun, tspan, y0, options=None):
    """Solve stiff ODE - MATLAB ode15s() equivalent"""
    result = hl.integrate.solve_ivp(
        odefun, tspan, y0, method='BDF',
        t_eval=None if options is None else options.get('t_eval')
    )
    return result.t, result.y.T


# Optimization
def fminunc(fun, x0, options=None):
    """Unconstrained minimization - MATLAB fminunc() equivalent"""
    result = hl.optimize.minimize(fun, x0, method='BFGS', options=options)
    return result.x, result.fun


def fmincon(fun, x0, A=None, b=None, Aeq=None, beq=None, lb=None, ub=None, options=None):
    """Constrained minimization - MATLAB fmincon() equivalent"""
    bounds = None
    if lb is not None or ub is not None:
        bounds = list(zip(lb if lb is not None else [-float('inf')] * len(x0),
                         ub if ub is not None else [float('inf')] * len(x0)))

    constraints = []
    if A is not None and b is not None:
        constraints.append({'type': 'ineq', 'fun': lambda x: b - A @ x})
    if Aeq is not None and beq is not None:
        constraints.append({'type': 'eq', 'fun': lambda x: beq - Aeq @ x})

    result = hl.optimize.minimize(fun, x0, method='SLSQP', bounds=bounds,
                                  constraints=constraints, options=options)
    return result.x, result.fun


def fzero(fun, x0, options=None):
    """Find root of continuous function - MATLAB fzero() equivalent"""
    result = hl.optimize.root_scalar(fun, x0=x0, method='brentq', options=options)
    return result.root


# Version info
__version__ = "R2023b"  # Mimics MATLAB version for compatibility


# Export all public APIs
__all__ = [
    'zeros', 'ones', 'eye', 'rand', 'randn', 'linspace', 'logspace', 'meshgrid',
    'transpose', 'inv', 'det', 'trace', 'rank', 'norm', 'eig', 'svd', 'qr', 'chol', 'lu',
    'mldivide', 'mrdivide', 'pinv',
    'times', 'rdivide', 'ldivide', 'power',
    'sqrt', 'exp', 'log', 'log10', 'sin', 'cos', 'tan', 'asin', 'acos', 'atan', 'atan2',
    'abs', 'sign', 'round', 'floor', 'ceil', 'mod', 'rem',
    'sum', 'mean', 'std', 'var', 'max', 'min', 'median', 'cumsum', 'cumprod', 'diff',
    'reshape', 'size', 'length', 'numel', 'repmat', 'cat', 'horzcat', 'vertcat',
    'diag', 'tril', 'triu', 'fliplr', 'flipud', 'rot90',
    'find', 'any', 'all',
    'fft', 'ifft', 'fft2', 'ifft2', 'fftshift', 'ifftshift',
    'interp1', 'interp2',
    'polyval', 'polyfit', 'roots', 'poly', 'conv', 'deconv',
    'ode45', 'ode15s',
    'fminunc', 'fmincon', 'fzero'
]
