"""
hala.backends._array — numpy ↔ ctypes helpers.

Provides zero-copy conversion between numpy arrays and ctypes pointers
for calling into the C library.
"""
import ctypes
from ctypes import c_double, c_int, c_uint8, POINTER

_dp = POINTER(c_double)
_ip = POINTER(c_int)
_u8p = POINTER(c_uint8)


def as_double_p(arr):
    """numpy float64 array → ctypes double*"""
    import numpy as np
    arr = np.ascontiguousarray(arr, dtype=np.float64)
    return arr.ctypes.data_as(_dp), arr

def as_int_p(arr):
    """numpy int32 array → ctypes int*"""
    import numpy as np
    arr = np.ascontiguousarray(arr, dtype=np.int32)
    return arr.ctypes.data_as(_ip), arr

def as_uint8_p(arr):
    """numpy uint8 array → ctypes uint8*"""
    import numpy as np
    arr = np.ascontiguousarray(arr, dtype=np.uint8)
    return arr.ctypes.data_as(_u8p), arr

def out_double(shape):
    """Allocate output double array, return (ptr, arr)."""
    import numpy as np
    arr = np.zeros(shape, dtype=np.float64)
    return arr.ctypes.data_as(_dp), arr

def out_int(shape):
    """Allocate output int32 array, return (ptr, arr)."""
    import numpy as np
    arr = np.zeros(shape, dtype=np.int32)
    return arr.ctypes.data_as(_ip), arr

def out_uint8(shape):
    """Allocate output uint8 array, return (ptr, arr)."""
    import numpy as np
    arr = np.zeros(shape, dtype=np.uint8)
    return arr.ctypes.data_as(_u8p), arr
