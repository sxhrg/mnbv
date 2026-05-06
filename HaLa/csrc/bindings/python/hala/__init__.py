"""
HaLa Python Package
===================

High-performance scientific computing library with NumPy-compatible interface.

Modules:
    core: Core array operations
    linalg: Linear algebra
    sparse: Sparse matrices
    ode: ODE solvers
    optim: Optimization
    special: Special functions
    stats: Statistics
    signal: Signal processing
    image: Image processing
    fft: Fast Fourier transforms
    ml: Machine learning
"""

__version__ = "0.2.0"
__author__ = "HaLa Contributors"

# Import core functionality
from . import _hala_core as _core

# Core array type
Array = _core.Array

# Array creation functions
def array(data, dtype=None):
    """
    Create array from array-like data.

    Parameters
    ----------
    data : array_like
        Input data
    dtype : str, optional
        Data type

    Returns
    -------
    Array
        HaLa array
    """
    import numpy as np
    arr = np.asarray(data)
    if dtype is not None:
        arr = arr.astype(dtype)
    return Array(arr)


def zeros(shape, dtype='float64'):
    """Create array filled with zeros."""
    return _core.zeros(shape, dtype)


def ones(shape, dtype='float64'):
    """Create array filled with ones."""
    return _core.ones(shape, dtype)


def eye(n, dtype='float64'):
    """Create identity matrix."""
    return _core.eye(n, dtype)


def arange(start, stop=None, step=1, dtype='float64'):
    """Create array with evenly spaced values."""
    if stop is None:
        stop = start
        start = 0
    return _core.arange(start, stop, step, dtype)


def linspace(start, stop, num=50, dtype='float64'):
    """Create array with linearly spaced values."""
    return _core.linspace(start, stop, num, dtype)


# Math functions
def sqrt(x):
    """Element-wise square root."""
    return _core.sqrt(x)


def exp(x):
    """Element-wise exponential."""
    return _core.exp(x)


def log(x):
    """Element-wise natural logarithm."""
    return _core.log(x)


def sin(x):
    """Element-wise sine."""
    return _core.sin(x)


def cos(x):
    """Element-wise cosine."""
    return _core.cos(x)


def abs(x):
    """Element-wise absolute value."""
    return _core.abs(x)


# Arithmetic
def add(a, b):
    """Element-wise addition."""
    return _core.add(a, b)


def subtract(a, b):
    """Element-wise subtraction."""
    return _core.sub(a, b)


def multiply(a, b):
    """Element-wise multiplication."""
    return _core.mul(a, b)


def divide(a, b):
    """Element-wise division."""
    return _core.div(a, b)


def matmul(a, b):
    """Matrix multiplication."""
    return _core.matmul(a, b)


def dot(a, b):
    """Dot product."""
    return _core.dot(a, b)


# Reductions
def sum(a, axis=None, keepdims=False):
    """Sum of array elements."""
    if axis is None:
        return a.sum()
    return _core.sum(a, axis, keepdims)


def mean(a, axis=None, keepdims=False):
    """Mean of array elements."""
    if axis is None:
        return a.mean()
    return _core.mean(a, axis, keepdims)


# Submodules
from . import linalg
from . import fft
from . import special
from . import stats

# Try to import optional modules
try:
    from . import _hala_numeric as numeric
    from .numeric import ode, optim, sparse
except ImportError:
    pass

try:
    from . import _hala_signal as signal_module
    signal = signal_module
    from .signal_module import image
except ImportError:
    pass

try:
    from . import _hala_ml as ml
except ImportError:
    pass

# Version info
def version():
    """Get HaLa version string."""
    return _core.version()


def simd_name():
    """Get SIMD instruction set name."""
    return _core.simd_name()


def show_config():
    """Show build configuration."""
    print(f"HaLa version: {version()}")
    print(f"SIMD: {simd_name()}")
    print(f"Python bindings: pybind11")


# Dtype constants
float32 = _core.float32
float64 = _core.float64
int32 = _core.int32
int64 = _core.int64
uint8 = _core.uint8
bool_ = _core.bool_
complex64 = _core.complex64
complex128 = _core.complex128

# Public API
__all__ = [
    # Version
    '__version__',
    'version',
    'simd_name',
    'show_config',

    # Core types
    'Array',

    # Array creation
    'array',
    'zeros',
    'ones',
    'eye',
    'arange',
    'linspace',

    # Math functions
    'sqrt',
    'exp',
    'log',
    'sin',
    'cos',
    'abs',

    # Arithmetic
    'add',
    'subtract',
    'multiply',
    'divide',
    'matmul',
    'dot',

    # Reductions
    'sum',
    'mean',

    # Submodules
    'linalg',
    'fft',
    'special',
    'stats',

    # Dtypes
    'float32',
    'float64',
    'int32',
    'int64',
    'uint8',
    'bool_',
    'complex64',
    'complex128',
]
