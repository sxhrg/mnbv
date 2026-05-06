"""
Test Fixtures

Common test fixtures and setup utilities for HaLa tests.
"""
import pytest
import numpy as np
from typing import Dict, Any
from .test_data_generator import TestDataGenerator
from .mocks import *


@pytest.fixture
def data_generator():
    """Provide a test data generator."""
    return TestDataGenerator(seed=42)


@pytest.fixture
def small_matrix(data_generator):
    """Provide a small test matrix."""
    return data_generator.generate_matrix((10, 10), matrix_type='dense')


@pytest.fixture
def large_matrix(data_generator):
    """Provide a large test matrix."""
    return data_generator.generate_matrix((1000, 1000), matrix_type='dense')


@pytest.fixture
def sparse_matrix(data_generator):
    """Provide a sparse test matrix."""
    return data_generator.generate_matrix((100, 100), matrix_type='sparse', sparsity=0.05)


@pytest.fixture
def positive_definite_matrix(data_generator):
    """Provide a positive definite matrix."""
    return data_generator.generate_matrix((50, 50), matrix_type='positive_definite')


@pytest.fixture
def test_vector(data_generator):
    """Provide a test vector."""
    return data_generator.generate_vector(10, vector_type='random')


@pytest.fixture
def ml_classification_data(data_generator):
    """Provide classification dataset."""
    return data_generator.generate_ml_dataset(
        n_samples=100,
        n_features=10,
        task='classification',
        n_classes=2
    )


@pytest.fixture
def ml_regression_data(data_generator):
    """Provide regression dataset."""
    return data_generator.generate_ml_dataset(
        n_samples=100,
        n_features=10,
        task='regression'
    )


@pytest.fixture
def time_series_data(data_generator):
    """Provide time series data."""
    return data_generator.generate_time_series(
        length=100,
        series_type='sinusoidal',
        frequency=5.0
    )


@pytest.fixture
def mesh_2d(data_generator):
    """Provide 2D mesh."""
    return data_generator.generate_mesh(mesh_type='uniform_2d', nx=10, ny=10)


@pytest.fixture
def mesh_3d(data_generator):
    """Provide 3D mesh."""
    return data_generator.generate_mesh(mesh_type='uniform_3d', nx=5, ny=5, nz=5)


@pytest.fixture
def mock_solver():
    """Provide a mock solver."""
    return MockSolver()


@pytest.fixture
def mock_optimizer():
    """Provide a mock optimizer."""
    return MockOptimizer()


@pytest.fixture
def mock_model():
    """Provide a mock ML model."""
    return MockModel()


@pytest.fixture
def mock_distributed_context():
    """Provide a mock distributed context."""
    return MockDistributedContext()


@pytest.fixture
def mock_file_system():
    """Provide a mock file system."""
    return MockFileSystem()


@pytest.fixture
def mock_logger():
    """Provide a mock logger."""
    return MockLogger()


@pytest.fixture
def performance_threshold():
    """Provide performance thresholds for testing."""
    return {
        'small_matrix_solve_time': 0.1,  # seconds
        'large_matrix_solve_time': 5.0,
        'optimization_time': 1.0,
        'ml_training_time': 10.0,
        'memory_limit_mb': 1000,
        'throughput_ops_per_sec': 1000
    }


@pytest.fixture
def numerical_tolerance():
    """Provide numerical tolerances."""
    return {
        'rtol': 1e-5,
        'atol': 1e-8,
        'loose_rtol': 1e-3,
        'loose_atol': 1e-6
    }


@pytest.fixture(scope='session')
def temp_workspace(tmp_path_factory):
    """Create a temporary workspace for tests."""
    workspace = tmp_path_factory.mktemp('hala_test_workspace')
    return workspace


@pytest.fixture
def sample_config():
    """Provide a sample configuration."""
    return {
        'solver': {
            'type': 'iterative',
            'max_iterations': 1000,
            'tolerance': 1e-6
        },
        'optimizer': {
            'algorithm': 'gradient_descent',
            'learning_rate': 0.01,
            'max_iterations': 100
        },
        'ml': {
            'batch_size': 32,
            'epochs': 10,
            'learning_rate': 0.001
        },
        'parallel': {
            'num_threads': 4,
            'backend': 'openmp'
        }
    }


class AssertionHelpers:
    """Helper methods for common assertions."""

    @staticmethod
    def assert_array_properties(arr: np.ndarray,
                                expected_shape: tuple,
                                expected_dtype: np.dtype = None,
                                finite: bool = True):
        """Assert array has expected properties."""
        assert arr.shape == expected_shape, f"Shape mismatch: {arr.shape} != {expected_shape}"

        if expected_dtype is not None:
            assert arr.dtype == expected_dtype, f"Dtype mismatch: {arr.dtype} != {expected_dtype}"

        if finite:
            assert np.all(np.isfinite(arr)), "Array contains non-finite values"

    @staticmethod
    def assert_convergence(history: list,
                          tolerance: float = 1e-6,
                          monotonic: bool = True):
        """Assert convergence behavior."""
        assert len(history) > 0, "Empty convergence history"
        assert history[-1] < tolerance, f"Did not converge: final residual {history[-1]}"

        if monotonic:
            for i in range(1, len(history)):
                assert history[i] <= history[i-1], f"Non-monotonic convergence at iteration {i}"

    @staticmethod
    def assert_performance(elapsed_time: float,
                          max_time: float,
                          operation: str = "Operation"):
        """Assert performance meets threshold."""
        assert elapsed_time <= max_time, \
            f"{operation} took {elapsed_time:.3f}s, exceeds limit {max_time:.3f}s"

    @staticmethod
    def assert_memory_usage(memory_mb: float,
                           max_memory_mb: float):
        """Assert memory usage is within limits."""
        assert memory_mb <= max_memory_mb, \
            f"Memory usage {memory_mb:.1f}MB exceeds limit {max_memory_mb:.1f}MB"


@pytest.fixture
def assertion_helpers():
    """Provide assertion helper methods."""
    return AssertionHelpers()
