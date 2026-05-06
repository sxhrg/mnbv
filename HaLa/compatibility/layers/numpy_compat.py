"""
HaLa NumPy Compatibility Layer
提供与NumPy API兼容的接口

NumPy Compatibility Layer for HaLa
Provides NumPy-compatible API interface
"""

import hala as hl
from typing import Optional, Union, Tuple, List, Any
import warnings


class NDArray:
    """NumPy ndarray compatible wrapper for HaLa arrays"""

    def __init__(self, hala_array):
        self._array = hala_array

    @property
    def shape(self):
        return self._array.shape

    @property
    def dtype(self):
        return self._array.dtype

    @property
    def ndim(self):
        return len(self._array.shape)

    @property
    def size(self):
        return self._array.size

    @property
    def T(self):
        return NDArray(self._array.transpose())

    def __getitem__(self, key):
        return NDArray(self._array[key])

    def __setitem__(self, key, value):
        self._array[key] = value

    def __array__(self):
        """Support numpy array protocol"""
        return self._array.to_numpy()

    def reshape(self, *shape):
        return NDArray(self._array.reshape(shape))

    def transpose(self, *axes):
        return NDArray(self._array.transpose(axes))

    def astype(self, dtype):
        return NDArray(self._array.astype(dtype))

    def copy(self):
        return NDArray(self._array.copy())

    def sum(self, axis=None, keepdims=False):
        return self._array.sum(axis=axis, keepdims=keepdims)

    def mean(self, axis=None, keepdims=False):
        return self._array.mean(axis=axis, keepdims=keepdims)

    def std(self, axis=None, keepdims=False):
        return self._array.std(axis=axis, keepdims=keepdims)

    def max(self, axis=None, keepdims=False):
        return self._array.max(axis=axis, keepdims=keepdims)

    def min(self, axis=None, keepdims=False):
        return self._array.min(axis=axis, keepdims=keepdims)


# Array creation functions
def array(object, dtype=None, copy=True, order='K', subok=False, ndmin=0):
    """Create HaLa array from array-like object"""
    return NDArray(hl.array(object, dtype=dtype))


def zeros(shape, dtype=float, order='C'):
    """Return array of zeros"""
    return NDArray(hl.zeros(shape, dtype=dtype))


def ones(shape, dtype=float, order='C'):
    """Return array of ones"""
    return NDArray(hl.ones(shape, dtype=dtype))


def empty(shape, dtype=float, order='C'):
    """Return uninitialized array"""
    return NDArray(hl.empty(shape, dtype=dtype))


def full(shape, fill_value, dtype=None, order='C'):
    """Return array filled with fill_value"""
    return NDArray(hl.full(shape, fill_value, dtype=dtype))


def arange(start, stop=None, step=1, dtype=None):
    """Return evenly spaced values within interval"""
    return NDArray(hl.arange(start, stop, step, dtype=dtype))


def linspace(start, stop, num=50, endpoint=True, retstep=False, dtype=None):
    """Return evenly spaced numbers over interval"""
    result = hl.linspace(start, stop, num, endpoint=endpoint, dtype=dtype)
    if retstep:
        step = (stop - start) / (num - 1 if endpoint else num)
        return NDArray(result), step
    return NDArray(result)


def eye(N, M=None, k=0, dtype=float, order='C'):
    """Return 2-D array with ones on diagonal"""
    return NDArray(hl.eye(N, M, k=k, dtype=dtype))


def identity(n, dtype=float):
    """Return identity matrix"""
    return NDArray(hl.identity(n, dtype=dtype))


# Mathematical functions
def add(x1, x2, out=None):
    """Element-wise addition"""
    return NDArray(hl.add(x1._array if isinstance(x1, NDArray) else x1,
                          x2._array if isinstance(x2, NDArray) else x2))


def subtract(x1, x2, out=None):
    """Element-wise subtraction"""
    return NDArray(hl.subtract(x1._array if isinstance(x1, NDArray) else x1,
                               x2._array if isinstance(x2, NDArray) else x2))


def multiply(x1, x2, out=None):
    """Element-wise multiplication"""
    return NDArray(hl.multiply(x1._array if isinstance(x1, NDArray) else x1,
                               x2._array if isinstance(x2, NDArray) else x2))


def divide(x1, x2, out=None):
    """Element-wise division"""
    return NDArray(hl.divide(x1._array if isinstance(x1, NDArray) else x1,
                             x2._array if isinstance(x2, NDArray) else x2))


def power(x1, x2, out=None):
    """Element-wise power"""
    return NDArray(hl.power(x1._array if isinstance(x1, NDArray) else x1,
                            x2._array if isinstance(x2, NDArray) else x2))


def sqrt(x, out=None):
    """Element-wise square root"""
    return NDArray(hl.sqrt(x._array if isinstance(x, NDArray) else x))


def exp(x, out=None):
    """Element-wise exponential"""
    return NDArray(hl.exp(x._array if isinstance(x, NDArray) else x))


def log(x, out=None):
    """Element-wise natural logarithm"""
    return NDArray(hl.log(x._array if isinstance(x, NDArray) else x))


def sin(x, out=None):
    """Element-wise sine"""
    return NDArray(hl.sin(x._array if isinstance(x, NDArray) else x))


def cos(x, out=None):
    """Element-wise cosine"""
    return NDArray(hl.cos(x._array if isinstance(x, NDArray) else x))


def tan(x, out=None):
    """Element-wise tangent"""
    return NDArray(hl.tan(x._array if isinstance(x, NDArray) else x))


# Linear algebra
def dot(a, b, out=None):
    """Dot product of two arrays"""
    return NDArray(hl.dot(a._array if isinstance(a, NDArray) else a,
                          b._array if isinstance(b, NDArray) else b))


def matmul(x1, x2, out=None):
    """Matrix product of two arrays"""
    return NDArray(hl.matmul(x1._array if isinstance(x1, NDArray) else x1,
                             x2._array if isinstance(x2, NDArray) else x2))


def transpose(a, axes=None):
    """Permute dimensions of array"""
    return NDArray(hl.transpose(a._array if isinstance(a, NDArray) else a, axes=axes))


def reshape(a, newshape, order='C'):
    """Give new shape to array"""
    return NDArray(hl.reshape(a._array if isinstance(a, NDArray) else a, newshape))


# Statistical functions
def sum(a, axis=None, dtype=None, out=None, keepdims=False):
    """Sum of array elements"""
    arr = a._array if isinstance(a, NDArray) else a
    return hl.sum(arr, axis=axis, keepdims=keepdims)


def mean(a, axis=None, dtype=None, out=None, keepdims=False):
    """Mean of array elements"""
    arr = a._array if isinstance(a, NDArray) else a
    return hl.mean(arr, axis=axis, keepdims=keepdims)


def std(a, axis=None, dtype=None, out=None, ddof=0, keepdims=False):
    """Standard deviation of array elements"""
    arr = a._array if isinstance(a, NDArray) else a
    return hl.std(arr, axis=axis, keepdims=keepdims, ddof=ddof)


def var(a, axis=None, dtype=None, out=None, ddof=0, keepdims=False):
    """Variance of array elements"""
    arr = a._array if isinstance(a, NDArray) else a
    return hl.var(arr, axis=axis, keepdims=keepdims, ddof=ddof)


def max(a, axis=None, out=None, keepdims=False):
    """Maximum of array elements"""
    arr = a._array if isinstance(a, NDArray) else a
    return hl.max(arr, axis=axis, keepdims=keepdims)


def min(a, axis=None, out=None, keepdims=False):
    """Minimum of array elements"""
    arr = a._array if isinstance(a, NDArray) else a
    return hl.min(arr, axis=axis, keepdims=keepdims)


# Random number generation
class random:
    """NumPy random module compatibility"""

    @staticmethod
    def rand(*shape):
        """Random values in [0, 1)"""
        return NDArray(hl.random.uniform(0, 1, shape))

    @staticmethod
    def randn(*shape):
        """Random values from standard normal distribution"""
        return NDArray(hl.random.normal(0, 1, shape))

    @staticmethod
    def randint(low, high=None, size=None, dtype=int):
        """Random integers"""
        return NDArray(hl.random.randint(low, high, size, dtype=dtype))

    @staticmethod
    def uniform(low=0.0, high=1.0, size=None):
        """Random values from uniform distribution"""
        return NDArray(hl.random.uniform(low, high, size))

    @staticmethod
    def normal(loc=0.0, scale=1.0, size=None):
        """Random values from normal distribution"""
        return NDArray(hl.random.normal(loc, scale, size))

    @staticmethod
    def seed(seed=None):
        """Seed random number generator"""
        hl.random.seed(seed)


# Compatibility warnings
def _warn_unsupported(feature):
    warnings.warn(f"NumPy feature '{feature}' has limited support in HaLa",
                  UserWarning, stacklevel=2)


# Version info
__version__ = "1.26.0"  # Mimics NumPy version for compatibility


# Export all public APIs
__all__ = [
    'NDArray', 'array', 'zeros', 'ones', 'empty', 'full',
    'arange', 'linspace', 'eye', 'identity',
    'add', 'subtract', 'multiply', 'divide', 'power',
    'sqrt', 'exp', 'log', 'sin', 'cos', 'tan',
    'dot', 'matmul', 'transpose', 'reshape',
    'sum', 'mean', 'std', 'var', 'max', 'min',
    'random'
]
