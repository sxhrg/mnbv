"""
HaLa Python Bindings Test Suite
================================

Comprehensive tests for Python bindings functionality.
"""

import pytest
import numpy as np
import hala as hl


class TestArrayCreation:
    """Test array creation functions"""

    def test_from_numpy(self):
        """Test creating HaLa array from NumPy array"""
        np_arr = np.array([1, 2, 3, 4, 5])
        hl_arr = hl.array(np_arr)

        assert hl_arr.shape == (5,)
        assert hl_arr.size == 5
        assert hl_arr.ndim == 1

    def test_zeros(self):
        """Test zeros creation"""
        arr = hl.zeros((3, 4))
        assert arr.shape == (3, 4)
        assert arr.size == 12
        np.testing.assert_array_equal(arr.numpy(), np.zeros((3, 4)))

    def test_ones(self):
        """Test ones creation"""
        arr = hl.ones((2, 3))
        assert arr.shape == (2, 3)
        np.testing.assert_array_equal(arr.numpy(), np.ones((2, 3)))

    def test_eye(self):
        """Test identity matrix creation"""
        arr = hl.eye(4)
        assert arr.shape == (4, 4)
        np.testing.assert_array_equal(arr.numpy(), np.eye(4))

    def test_arange(self):
        """Test arange"""
        arr = hl.arange(0, 10, 2)
        np.testing.assert_array_almost_equal(arr.numpy(), np.arange(0, 10, 2))

    def test_linspace(self):
        """Test linspace"""
        arr = hl.linspace(0, 1, 11)
        np.testing.assert_array_almost_equal(arr.numpy(), np.linspace(0, 1, 11))


class TestArrayOperations:
    """Test array operations"""

    def test_reshape(self):
        """Test reshape"""
        arr = hl.arange(0, 12)
        reshaped = arr.reshape((3, 4))
        assert reshaped.shape == (3, 4)

    def test_transpose(self):
        """Test transpose"""
        arr = hl.array([[1, 2], [3, 4]])
        transposed = arr.transpose()
        expected = np.array([[1, 3], [2, 4]])
        np.testing.assert_array_equal(transposed.numpy(), expected)

    def test_flatten(self):
        """Test flatten"""
        arr = hl.array([[1, 2], [3, 4]])
        flat = arr.flatten()
        assert flat.shape == (4,)
        np.testing.assert_array_equal(flat.numpy(), [1, 2, 3, 4])

    def test_copy(self):
        """Test copy"""
        arr = hl.array([1, 2, 3])
        copied = arr.copy()
        assert copied.shape == arr.shape
        np.testing.assert_array_equal(copied.numpy(), arr.numpy())


class TestArithmetic:
    """Test arithmetic operations"""

    def test_add(self):
        """Test addition"""
        a = hl.array([1, 2, 3])
        b = hl.array([4, 5, 6])
        c = a + b
        np.testing.assert_array_equal(c.numpy(), [5, 7, 9])

    def test_subtract(self):
        """Test subtraction"""
        a = hl.array([5, 7, 9])
        b = hl.array([1, 2, 3])
        c = a - b
        np.testing.assert_array_equal(c.numpy(), [4, 5, 6])

    def test_multiply(self):
        """Test element-wise multiplication"""
        a = hl.array([1, 2, 3])
        b = hl.array([2, 3, 4])
        c = a * b
        np.testing.assert_array_equal(c.numpy(), [2, 6, 12])

    def test_divide(self):
        """Test element-wise division"""
        a = hl.array([6, 8, 10])
        b = hl.array([2, 4, 5])
        c = a / b
        np.testing.assert_array_almost_equal(c.numpy(), [3, 2, 2])

    def test_matmul(self):
        """Test matrix multiplication"""
        a = hl.array([[1, 2], [3, 4]])
        b = hl.array([[5, 6], [7, 8]])
        c = a @ b
        expected = np.array([[19, 22], [43, 50]])
        np.testing.assert_array_equal(c.numpy(), expected)


class TestMathFunctions:
    """Test mathematical functions"""

    def test_sqrt(self):
        """Test square root"""
        arr = hl.array([1, 4, 9, 16])
        result = hl.sqrt(arr)
        np.testing.assert_array_almost_equal(result.numpy(), [1, 2, 3, 4])

    def test_exp(self):
        """Test exponential"""
        arr = hl.array([0, 1, 2])
        result = hl.exp(arr)
        np.testing.assert_array_almost_equal(result.numpy(), np.exp([0, 1, 2]))

    def test_log(self):
        """Test natural logarithm"""
        arr = hl.array([1, np.e, np.e**2])
        result = hl.log(arr)
        np.testing.assert_array_almost_equal(result.numpy(), [0, 1, 2])

    def test_sin(self):
        """Test sine"""
        arr = hl.array([0, np.pi/2, np.pi])
        result = hl.sin(arr)
        np.testing.assert_array_almost_equal(result.numpy(), [0, 1, 0], decimal=5)

    def test_cos(self):
        """Test cosine"""
        arr = hl.array([0, np.pi/2, np.pi])
        result = hl.cos(arr)
        np.testing.assert_array_almost_equal(result.numpy(), [1, 0, -1], decimal=5)


class TestReductions:
    """Test reduction operations"""

    def test_sum(self):
        """Test sum"""
        arr = hl.array([1, 2, 3, 4, 5])
        assert arr.sum() == 15

    def test_mean(self):
        """Test mean"""
        arr = hl.array([1, 2, 3, 4, 5])
        assert arr.mean() == 3.0

    def test_min(self):
        """Test minimum"""
        arr = hl.array([3, 1, 4, 1, 5])
        assert arr.min() == 1

    def test_max(self):
        """Test maximum"""
        arr = hl.array([3, 1, 4, 1, 5])
        assert arr.max() == 5


class TestLinearAlgebra:
    """Test linear algebra operations"""

    def test_solve(self):
        """Test linear system solve"""
        A = hl.array([[3, 1], [1, 2]])
        b = hl.array([9, 8])
        x = hl.linalg.solve(A, b)

        # Verify Ax = b
        result = A @ x
        np.testing.assert_array_almost_equal(result.numpy(), b.numpy())

    def test_inv(self):
        """Test matrix inverse"""
        A = hl.array([[4, 7], [2, 6]])
        A_inv = hl.linalg.inv(A)

        # Verify A * A_inv = I
        I = A @ A_inv
        np.testing.assert_array_almost_equal(I.numpy(), np.eye(2), decimal=5)

    def test_det(self):
        """Test determinant"""
        A = hl.array([[1, 2], [3, 4]])
        det = hl.linalg.det(A)
        np.testing.assert_almost_equal(det, -2.0)

    def test_cholesky(self):
        """Test Cholesky decomposition"""
        # Create positive definite matrix
        A = hl.array([[4, 2], [2, 3]])
        L = hl.linalg.cholesky(A)

        # Verify A = L * L^T
        reconstructed = L @ L.transpose()
        np.testing.assert_array_almost_equal(reconstructed.numpy(), A.numpy())


class TestDTypes:
    """Test different data types"""

    def test_float32(self):
        """Test float32 arrays"""
        arr = hl.zeros((3, 3), dtype='float32')
        assert arr.dtype == 'float32'

    def test_float64(self):
        """Test float64 arrays"""
        arr = hl.zeros((3, 3), dtype='float64')
        assert arr.dtype == 'float64'

    def test_int32(self):
        """Test int32 arrays"""
        arr = hl.zeros((3, 3), dtype='int32')
        assert arr.dtype == 'int32'

    def test_astype(self):
        """Test type conversion"""
        arr = hl.array([1.5, 2.7, 3.9])
        int_arr = arr.astype('int32')
        assert int_arr.dtype == 'int32'


class TestMemoryManagement:
    """Test memory management"""

    def test_memory_tracking(self):
        """Test memory usage tracking"""
        initial = hl.memory_usage()

        # Create large array
        arr = hl.zeros((1000, 1000))
        after_alloc = hl.memory_usage()

        assert after_alloc > initial

    def test_peak_memory(self):
        """Test peak memory tracking"""
        hl.reset_peak_memory()
        initial_peak = hl.peak_memory_usage()

        # Create and destroy large array
        arr = hl.zeros((1000, 1000))
        del arr

        peak = hl.peak_memory_usage()
        assert peak > initial_peak


class TestInteroperability:
    """Test NumPy interoperability"""

    def test_numpy_roundtrip(self):
        """Test conversion to/from NumPy"""
        np_arr = np.random.randn(10, 10)
        hl_arr = hl.array(np_arr)
        back_to_np = hl_arr.numpy()

        np.testing.assert_array_almost_equal(np_arr, back_to_np)

    def test_numpy_array_interface(self):
        """Test __array__ interface"""
        hl_arr = hl.array([1, 2, 3, 4, 5])
        np_arr = np.asarray(hl_arr)

        assert isinstance(np_arr, np.ndarray)
        np.testing.assert_array_equal(np_arr, [1, 2, 3, 4, 5])


class TestVersionInfo:
    """Test version information"""

    def test_version(self):
        """Test version string"""
        version = hl.version()
        assert isinstance(version, str)
        assert len(version) > 0

    def test_simd_name(self):
        """Test SIMD name"""
        simd = hl.simd_name()
        assert isinstance(simd, str)
        assert len(simd) > 0

    def test_show_config(self):
        """Test show_config"""
        # Should not raise
        hl.show_config()


@pytest.mark.benchmark
class TestPerformance:
    """Performance benchmarks"""

    def test_matmul_performance(self, benchmark):
        """Benchmark matrix multiplication"""
        n = 100
        a = hl.array(np.random.randn(n, n))
        b = hl.array(np.random.randn(n, n))

        result = benchmark(lambda: a @ b)
        assert result.shape == (n, n)

    def test_reduction_performance(self, benchmark):
        """Benchmark reduction operations"""
        arr = hl.array(np.random.randn(10000))
        result = benchmark(lambda: arr.sum())
        assert isinstance(result, float)


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
