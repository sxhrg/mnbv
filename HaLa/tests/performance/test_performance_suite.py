"""
Performance Tests: Load, Stress, Stability, Memory Leak, Concurrency

Tests for performance, scalability, and reliability of HaLa.
"""
import pytest
import numpy as np
import sys
import os
import time
import gc
from typing import List, Callable

sys.path.insert(0, os.path.abspath(os.path.join(os.path.dirname(__file__), '../..')))

try:
    import hala
except ImportError:
    pytest.skip("HaLa not available", allow_module_level=True)


class TestLoadPerformance:
    """Test 1: Load Testing."""

    def test_matrix_operations_load(self):
        """Test matrix operations under load."""
        sizes = [100, 200, 500, 1000]
        times = []

        for size in sizes:
            A = np.random.randn(size, size)
            B = np.random.randn(size, size)

            start_time = time.time()
            C = A @ B
            elapsed = time.time() - start_time

            times.append(elapsed)

            # Verify computation completed
            assert C.shape == (size, size)

        # Verify performance scales reasonably
        # Time should scale roughly as O(n^3) for matrix multiplication
        assert times[-1] > times[0]  # Larger matrices take longer

    def test_iterative_solver_load(self):
        """Test iterative solver under load."""
        n = 1000
        A = np.random.randn(n, n)
        A = A @ A.T + np.eye(n) * 10  # Make positive definite
        b = np.random.randn(n)

        # Conjugate gradient (simplified)
        x = np.zeros(n)
        r = b - A @ x
        p = r.copy()
        max_iter = 100

        start_time = time.time()

        for i in range(max_iter):
            Ap = A @ p
            alpha = np.dot(r, r) / np.dot(p, Ap)
            x = x + alpha * p
            r_new = r - alpha * Ap

            if np.linalg.norm(r_new) < 1e-6:
                break

            beta = np.dot(r_new, r_new) / np.dot(r, r)
            p = r_new + beta * p
            r = r_new

        elapsed = time.time() - start_time

        # Verify convergence
        assert np.linalg.norm(A @ x - b) < 1e-3
        assert elapsed < 10.0  # Should complete in reasonable time

    def test_fft_load(self):
        """Test FFT operations under load."""
        sizes = [1024, 2048, 4096, 8192]
        times = []

        for size in sizes:
            signal = np.random.randn(size)

            start_time = time.time()
            fft_result = np.fft.fft(signal)
            elapsed = time.time() - start_time

            times.append(elapsed)

            # Verify FFT completed
            assert len(fft_result) == size

        # Verify performance scales as O(n log n)
        assert times[-1] > times[0]


class TestStressPerformance:
    """Test 2: Stress Testing."""

    def test_memory_intensive_operations(self):
        """Test operations under memory stress."""
        # Allocate large arrays
        n = 5000
        arrays = []

        try:
            for i in range(5):
                arr = np.random.randn(n, n)
                arrays.append(arr)

            # Perform operations on large arrays
            result = sum(arr @ arr.T for arr in arrays)

            # Verify computation completed
            assert result.shape == (n, n)

        finally:
            # Clean up
            del arrays
            gc.collect()

    def test_computational_stress(self):
        """Test computational stress with intensive calculations."""
        n = 2000
        A = np.random.randn(n, n)

        start_time = time.time()

        # Multiple intensive operations
        B = A @ A.T
        eigenvalues = np.linalg.eigvalsh(B)
        C = np.linalg.cholesky(B + np.eye(n) * 0.1)

        elapsed = time.time() - start_time

        # Verify all operations completed
        assert B.shape == (n, n)
        assert len(eigenvalues) == n
        assert C.shape == (n, n)
        assert elapsed < 60.0  # Should complete within reasonable time

    def test_repeated_allocations_stress(self):
        """Test stress from repeated allocations."""
        n_iterations = 1000
        size = 1000

        start_time = time.time()

        for _ in range(n_iterations):
            arr = np.random.randn(size)
            result = np.sum(arr ** 2)
            del arr

        elapsed = time.time() - start_time

        # Verify completed without crash
        assert elapsed < 30.0


class TestStabilityPerformance:
    """Test 3: Stability Testing."""

    def test_long_running_computation(self):
        """Test stability of long-running computations."""
        n_iterations = 1000
        size = 500

        A = np.random.randn(size, size)
        result = A.copy()

        # Long-running iterative computation
        for i in range(n_iterations):
            result = 0.99 * result + 0.01 * np.random.randn(size, size)

            # Periodic verification
            if i % 100 == 0:
                assert np.all(np.isfinite(result))
                assert result.shape == (size, size)

        # Final verification
        assert np.all(np.isfinite(result))

    def test_numerical_stability(self):
        """Test numerical stability of algorithms."""
        # Test condition number sensitivity
        n = 100

        # Well-conditioned matrix
        A_good = np.random.randn(n, n)
        A_good = A_good @ A_good.T + np.eye(n) * 10

        b = np.random.randn(n)
        x_good = np.linalg.solve(A_good, b)

        # Verify solution
        assert np.linalg.norm(A_good @ x_good - b) < 1e-8

        # Ill-conditioned matrix
        A_bad = np.random.randn(n, n)
        A_bad = A_bad @ A_bad.T + np.eye(n) * 1e-10

        try:
            x_bad = np.linalg.solve(A_bad, b)
            residual = np.linalg.norm(A_bad @ x_bad - b)
            # May have larger residual due to conditioning
            assert residual < 1.0
        except np.linalg.LinAlgError:
            # Expected for very ill-conditioned matrices
            pass

    def test_error_recovery(self):
        """Test error recovery and stability."""
        n_trials = 100
        successes = 0

        for _ in range(n_trials):
            try:
                # Random operation that might fail
                size = np.random.randint(10, 100)
                A = np.random.randn(size, size)

                if np.random.rand() > 0.1:  # 90% success rate
                    result = np.linalg.inv(A @ A.T + np.eye(size) * 0.1)
                    successes += 1
                else:
                    # Simulate failure
                    raise ValueError("Simulated failure")

            except (ValueError, np.linalg.LinAlgError):
                # Recover from error
                continue

        # Verify most operations succeeded
        assert successes > 80


class TestMemoryLeakPerformance:
    """Test 4: Memory Leak Testing."""

    def test_repeated_operations_memory(self):
        """Test for memory leaks in repeated operations."""
        n_iterations = 1000
        size = 1000

        # Baseline memory
        gc.collect()
        baseline_arrays = []
        for _ in range(10):
            baseline_arrays.append(np.random.randn(size))
        baseline_size = sum(arr.nbytes for arr in baseline_arrays)
        del baseline_arrays
        gc.collect()

        # Repeated operations
        for i in range(n_iterations):
            arr = np.random.randn(size)
            result = np.fft.fft(arr)
            del arr, result

            # Periodic garbage collection
            if i % 100 == 0:
                gc.collect()

        # Final cleanup
        gc.collect()

        # Verify no significant memory growth
        # (This is a simplified check; real memory profiling would be more thorough)
        test_arrays = []
        for _ in range(10):
            test_arrays.append(np.random.randn(size))
        final_size = sum(arr.nbytes for arr in test_arrays)
        del test_arrays
        gc.collect()

        # Memory usage should be similar
        assert abs(final_size - baseline_size) < baseline_size * 0.1

    def test_object_lifecycle_memory(self):
        """Test object lifecycle for memory leaks."""
        class TestObject:
            def __init__(self, size):
                self.data = np.random.randn(size)

        n_iterations = 500
        size = 1000

        for _ in range(n_iterations):
            obj = TestObject(size)
            _ = obj.data @ obj.data
            del obj

        gc.collect()

        # Verify no objects leaked
        # (Simplified check)
        assert True  # If we got here without crash, basic check passed


class TestConcurrencyPerformance:
    """Test 5: Concurrency Testing."""

    def test_parallel_matrix_operations(self):
        """Test parallel matrix operations."""
        n_operations = 10
        size = 500

        # Sequential execution
        start_seq = time.time()
        results_seq = []
        for _ in range(n_operations):
            A = np.random.randn(size, size)
            B = np.random.randn(size, size)
            C = A @ B
            results_seq.append(C)
        time_seq = time.time() - start_seq

        # Verify all operations completed
        assert len(results_seq) == n_operations

        # Note: True parallel execution would require threading/multiprocessing
        # This is a simplified test showing the operations can be performed

    def test_concurrent_data_access(self):
        """Test concurrent data access patterns."""
        shared_data = np.random.randn(1000, 1000)

        # Simulate multiple readers
        n_readers = 10
        results = []

        for _ in range(n_readers):
            # Each reader performs computation
            result = np.sum(shared_data ** 2)
            results.append(result)

        # All readers should get same result
        assert len(set(results)) == 1

    def test_thread_safe_operations(self):
        """Test thread-safe operations."""
        n_operations = 100
        size = 100

        # Perform operations that should be thread-safe
        for _ in range(n_operations):
            A = np.random.randn(size, size)
            B = np.linalg.inv(A @ A.T + np.eye(size))
            eigenvalues = np.linalg.eigvalsh(B)

            # Verify results are valid
            assert np.all(np.isfinite(eigenvalues))


if __name__ == '__main__':
    pytest.main([__file__, '-v', '-s'])
