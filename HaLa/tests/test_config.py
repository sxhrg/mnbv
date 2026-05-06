"""
Test Configuration

Configuration settings for HaLa test suite.
"""
import os
import numpy as np


class TestConfig:
    """Global test configuration."""

    # Random seed for reproducibility
    RANDOM_SEED = 42

    # Numerical tolerances
    RTOL = 1e-7
    ATOL = 1e-10

    # Performance thresholds
    MAX_EXECUTION_TIME = 60.0  # seconds
    MAX_MEMORY_MB = 1024  # MB

    # Test data sizes
    SMALL_SIZE = 100
    MEDIUM_SIZE = 1000
    LARGE_SIZE = 10000

    # Matrix sizes for performance tests
    MATRIX_SIZES = [100, 200, 500, 1000, 2000]

    # Integration test settings
    INTEGRATION_TEST_TIMEOUT = 300  # seconds
    E2E_TEST_TIMEOUT = 600  # seconds

    # Performance test settings
    LOAD_TEST_ITERATIONS = 1000
    STRESS_TEST_DURATION = 60  # seconds
    STABILITY_TEST_DURATION = 300  # seconds

    # Parallel test settings
    N_WORKERS = 4
    BATCH_SIZE = 32

    # Visualization test settings
    PLOT_WIDTH = 800
    PLOT_HEIGHT = 600
    DPI = 100

    # File paths
    TEST_DATA_DIR = os.path.join(os.path.dirname(__file__), 'test_data')
    TEST_OUTPUT_DIR = os.path.join(os.path.dirname(__file__), 'test_output')

    @classmethod
    def set_random_seed(cls):
        """Set random seed for reproducibility."""
        np.random.seed(cls.RANDOM_SEED)

    @classmethod
    def create_directories(cls):
        """Create necessary test directories."""
        os.makedirs(cls.TEST_DATA_DIR, exist_ok=True)
        os.makedirs(cls.TEST_OUTPUT_DIR, exist_ok=True)


# Initialize configuration
TestConfig.set_random_seed()
TestConfig.create_directories()


# Pytest configuration
def pytest_configure(config):
    """Pytest configuration hook."""
    config.addinivalue_line(
        "markers", "slow: marks tests as slow (deselect with '-m \"not slow\"')"
    )
    config.addinivalue_line(
        "markers", "integration: marks tests as integration tests"
    )
    config.addinivalue_line(
        "markers", "e2e: marks tests as end-to-end tests"
    )
    config.addinivalue_line(
        "markers", "performance: marks tests as performance tests"
    )
    config.addinivalue_line(
        "markers", "gpu: marks tests that require GPU"
    )
    config.addinivalue_line(
        "markers", "distributed: marks tests that require distributed setup"
    )
