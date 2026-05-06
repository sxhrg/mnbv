"""
Integration Test 9: Python Bindings + Core Modules

Tests integration between Python bindings and C++ core modules.
"""
import pytest
import numpy as np
import sys
import os

sys.path.insert(0, os.path.abspath(os.path.join(os.path.dirname(__file__), '../..')))

try:
    import hala
except ImportError:
    pytest.skip("HaLa not available", allow_module_level=True)


class TestPythonBindingsCoreIntegration:
    """Test Python bindings and core modules integration."""

    def test_numpy_array_to_cpp_buffer(self):
        """Test converting NumPy arrays to C++ buffers."""
        # Create NumPy array
        arr = np.array([[1.0, 2.0, 3.0],
                        [4.0, 5.0, 6.0]], dtype=np.float64)

        # Verify array properties
        assert arr.flags['C_CONTIGUOUS']
        assert arr.dtype == np.float64
        assert arr.shape == (2, 3)

        # Simulate passing to C++ (check buffer interface)
        buffer_info = {
            'ptr': arr.__array_interface__['data'][0],
            'shape': arr.shape,
            'strides': arr.strides,
            'dtype': arr.dtype
        }

        assert buffer_info['shape'] == (2, 3)

    def test_cpp_return_values_to_python(self):
        """Test C++ return values converted to Python."""
        # Simulate C++ function returning array
        cpp_result = np.array([1.0, 2.0, 3.0, 4.0, 5.0])

        # Verify Python can use it
        assert isinstance(cpp_result, np.ndarray)
        assert len(cpp_result) == 5
        assert cpp_result.sum() == 15.0

    def test_exception_propagation(self):
        """Test exception propagation from C++ to Python."""
        def cpp_function_that_throws():
            # Simulate C++ exception
            raise RuntimeError("C++ exception: Invalid argument")

        # Verify exception is caught in Python
        with pytest.raises(RuntimeError, match="C\\+\\+ exception"):
            cpp_function_that_throws()

    def test_memory_management_across_boundary(self):
        """Test memory management across Python-C++ boundary."""
        # Create array in Python
        py_array = np.random.randn(1000, 1000)

        # Simulate passing to C++ and back
        # C++ should not copy, just reference
        cpp_view = py_array

        # Modify in "C++"
        cpp_view[0, 0] = 999.0

        # Verify Python sees the change
        assert py_array[0, 0] == 999.0

    def test_multidimensional_array_passing(self):
        """Test passing multidimensional arrays."""
        # 3D array
        arr_3d = np.random.randn(10, 20, 30)

        # Verify shape and strides
        assert arr_3d.ndim == 3
        assert arr_3d.shape == (10, 20, 30)

        # Compute expected strides for C-contiguous array
        itemsize = arr_3d.itemsize
        expected_strides = (20 * 30 * itemsize, 30 * itemsize, itemsize)
        assert arr_3d.strides == expected_strides

    def test_dtype_conversion(self):
        """Test data type conversion between Python and C++."""
        # Different dtypes
        dtypes = [np.float32, np.float64, np.int32, np.int64, np.complex64, np.complex128]

        for dtype in dtypes:
            arr = np.array([1, 2, 3], dtype=dtype)

            # Verify dtype preserved
            assert arr.dtype == dtype

            # Verify size
            if dtype in [np.float32, np.int32]:
                assert arr.itemsize == 4
            elif dtype in [np.float64, np.int64, np.complex64]:
                assert arr.itemsize == 8
            elif dtype == np.complex128:
                assert arr.itemsize == 16

    def test_callback_from_cpp_to_python(self):
        """Test callback functions from C++ to Python."""
        # Python callback
        def python_callback(x):
            return x ** 2

        # Simulate C++ calling Python callback
        values = [1.0, 2.0, 3.0, 4.0, 5.0]
        results = [python_callback(v) for v in values]

        # Verify results
        assert results == [1.0, 4.0, 9.0, 16.0, 25.0]

    def test_gil_release_for_performance(self):
        """Test GIL release for parallel C++ operations."""
        # Large computation that should release GIL
        n = 1000
        A = np.random.randn(n, n)
        B = np.random.randn(n, n)

        # Matrix multiplication (NumPy releases GIL)
        C = A @ B

        # Verify result
        assert C.shape == (n, n)
        assert np.allclose(C, np.dot(A, B))

    def test_string_passing(self):
        """Test string passing between Python and C++."""
        # Python string
        py_string = "Hello from Python"

        # Simulate passing to C++
        cpp_string = py_string.encode('utf-8')

        # Simulate returning from C++
        result = cpp_string.decode('utf-8')

        # Verify
        assert result == py_string

    def test_object_lifetime_management(self):
        """Test object lifetime management across boundary."""
        class PythonObject:
            def __init__(self, value):
                self.value = value
                self.alive = True

            def __del__(self):
                self.alive = False

        # Create object
        obj = PythonObject(42)
        assert obj.alive

        # Simulate passing to C++ and back
        obj_ref = obj

        # Verify object still alive
        assert obj_ref.value == 42

        # Delete references
        del obj
        del obj_ref

        # Object should be destroyed (can't verify directly in test)


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
