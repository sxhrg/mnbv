"""
Test Assertion Helpers

Utility functions for common test assertions in HaLa tests.
"""
import numpy as np
from typing import Any, Optional, Union


def assert_array_shape(arr: np.ndarray, expected_shape: tuple, msg: str = ""):
    """Assert array has expected shape."""
    if arr.shape != expected_shape:
        raise AssertionError(
            f"Array shape mismatch: expected {expected_shape}, got {arr.shape}. {msg}"
        )


def assert_array_dtype(arr: np.ndarray, expected_dtype: np.dtype, msg: str = ""):
    """Assert array has expected dtype."""
    if arr.dtype != expected_dtype:
        raise AssertionError(
            f"Array dtype mismatch: expected {expected_dtype}, got {arr.dtype}. {msg}"
        )


def assert_array_close(arr1: np.ndarray, arr2: np.ndarray,
                       rtol: float = 1e-7, atol: float = 1e-10, msg: str = ""):
    """Assert two arrays are element-wise close."""
    if not np.allclose(arr1, arr2, rtol=rtol, atol=atol):
        max_diff = np.max(np.abs(arr1 - arr2))
        raise AssertionError(
            f"Arrays not close: max difference {max_diff}, rtol={rtol}, atol={atol}. {msg}"
        )


def assert_array_equal(arr1: np.ndarray, arr2: np.ndarray, msg: str = ""):
    """Assert two arrays are exactly equal."""
    if not np.array_equal(arr1, arr2):
        raise AssertionError(f"Arrays not equal. {msg}")


def assert_symmetric(matrix: np.ndarray, rtol: float = 1e-10, msg: str = ""):
    """Assert matrix is symmetric."""
    if matrix.ndim != 2 or matrix.shape[0] != matrix.shape[1]:
        raise AssertionError(f"Matrix must be square. {msg}")

    if not np.allclose(matrix, matrix.T, rtol=rtol):
        raise AssertionError(f"Matrix is not symmetric. {msg}")


def assert_positive_definite(matrix: np.ndarray, msg: str = ""):
    """Assert matrix is positive definite."""
    if matrix.ndim != 2 or matrix.shape[0] != matrix.shape[1]:
        raise AssertionError(f"Matrix must be square. {msg}")

    try:
        eigenvalues = np.linalg.eigvalsh(matrix)
        if not np.all(eigenvalues > 0):
            raise AssertionError(f"Matrix is not positive definite. {msg}")
    except np.linalg.LinAlgError:
        raise AssertionError(f"Failed to compute eigenvalues. {msg}")


def assert_orthogonal(matrix: np.ndarray, rtol: float = 1e-10, msg: str = ""):
    """Assert matrix is orthogonal (Q^T @ Q = I)."""
    if matrix.ndim != 2:
        raise AssertionError(f"Matrix must be 2D. {msg}")

    product = matrix.T @ matrix
    identity = np.eye(matrix.shape[1])

    if not np.allclose(product, identity, rtol=rtol):
        raise AssertionError(f"Matrix is not orthogonal. {msg}")


def assert_normalized(vector: np.ndarray, rtol: float = 1e-10, msg: str = ""):
    """Assert vector is normalized (norm = 1)."""
    norm = np.linalg.norm(vector)
    if not np.isclose(norm, 1.0, rtol=rtol):
        raise AssertionError(f"Vector not normalized: norm = {norm}. {msg}")


def assert_convergence(values: np.ndarray, threshold: float = 1e-6,
                       window: int = 10, msg: str = ""):
    """Assert sequence of values has converged."""
    if len(values) < window:
        raise AssertionError(f"Not enough values to check convergence. {msg}")

    recent_values = values[-window:]
    variation = np.std(recent_values)

    if variation > threshold:
        raise AssertionError(
            f"Sequence has not converged: variation = {variation}. {msg}"
        )


def assert_monotonic_increasing(values: np.ndarray, strict: bool = False, msg: str = ""):
    """Assert sequence is monotonically increasing."""
    diffs = np.diff(values)

    if strict:
        if not np.all(diffs > 0):
            raise AssertionError(f"Sequence is not strictly increasing. {msg}")
    else:
        if not np.all(diffs >= 0):
            raise AssertionError(f"Sequence is not monotonically increasing. {msg}")


def assert_monotonic_decreasing(values: np.ndarray, strict: bool = False, msg: str = ""):
    """Assert sequence is monotonically decreasing."""
    diffs = np.diff(values)

    if strict:
        if not np.all(diffs < 0):
            raise AssertionError(f"Sequence is not strictly decreasing. {msg}")
    else:
        if not np.all(diffs <= 0):
            raise AssertionError(f"Sequence is not monotonically decreasing. {msg}")


def assert_in_range(value: Union[float, np.ndarray],
                    min_val: float, max_val: float, msg: str = ""):
    """Assert value(s) are in specified range."""
    if isinstance(value, np.ndarray):
        if not np.all((value >= min_val) & (value <= max_val)):
            raise AssertionError(
                f"Values not in range [{min_val}, {max_val}]. {msg}"
            )
    else:
        if not (min_val <= value <= max_val):
            raise AssertionError(
                f"Value {value} not in range [{min_val}, {max_val}]. {msg}"
            )


def assert_sparse_structure(matrix: np.ndarray, max_density: float = 0.1, msg: str = ""):
    """Assert matrix has sparse structure."""
    nonzero_count = np.count_nonzero(matrix)
    total_elements = matrix.size
    density = nonzero_count / total_elements

    if density > max_density:
        raise AssertionError(
            f"Matrix not sparse enough: density = {density:.4f}. {msg}"
        )


def assert_diagonal_dominant(matrix: np.ndarray, msg: str = ""):
    """Assert matrix is diagonally dominant."""
    if matrix.ndim != 2 or matrix.shape[0] != matrix.shape[1]:
        raise AssertionError(f"Matrix must be square. {msg}")

    n = matrix.shape[0]
    for i in range(n):
        diag_val = abs(matrix[i, i])
        off_diag_sum = np.sum(np.abs(matrix[i, :])) - diag_val

        if diag_val <= off_diag_sum:
            raise AssertionError(
                f"Matrix not diagonally dominant at row {i}. {msg}"
            )


def assert_conservation(initial_value: float, final_value: float,
                       rtol: float = 1e-6, msg: str = ""):
    """Assert conservation law is satisfied."""
    if not np.isclose(initial_value, final_value, rtol=rtol):
        change = abs(final_value - initial_value)
        raise AssertionError(
            f"Conservation violated: change = {change}. {msg}"
        )


def assert_performance_bound(elapsed_time: float, max_time: float, msg: str = ""):
    """Assert operation completed within time bound."""
    if elapsed_time > max_time:
        raise AssertionError(
            f"Performance bound exceeded: {elapsed_time:.4f}s > {max_time:.4f}s. {msg}"
        )


def assert_memory_bound(memory_bytes: int, max_bytes: int, msg: str = ""):
    """Assert memory usage within bound."""
    if memory_bytes > max_bytes:
        mb_used = memory_bytes / (1024 ** 2)
        mb_max = max_bytes / (1024 ** 2)
        raise AssertionError(
            f"Memory bound exceeded: {mb_used:.2f}MB > {mb_max:.2f}MB. {msg}"
        )


def assert_eigenvalue_equation(matrix: np.ndarray, eigenvalue: float,
                               eigenvector: np.ndarray, rtol: float = 1e-8, msg: str = ""):
    """Assert eigenvalue equation A @ v = lambda * v."""
    lhs = matrix @ eigenvector
    rhs = eigenvalue * eigenvector

    if not np.allclose(lhs, rhs, rtol=rtol):
        max_diff = np.max(np.abs(lhs - rhs))
        raise AssertionError(
            f"Eigenvalue equation not satisfied: max diff = {max_diff}. {msg}"
        )


def assert_linear_system_solution(A: np.ndarray, x: np.ndarray, b: np.ndarray,
                                  rtol: float = 1e-8, msg: str = ""):
    """Assert x solves linear system A @ x = b."""
    residual = A @ x - b
    residual_norm = np.linalg.norm(residual)

    if residual_norm > rtol * np.linalg.norm(b):
        raise AssertionError(
            f"Linear system not solved: residual norm = {residual_norm}. {msg}"
        )


def assert_gradient_correct(func, grad_func, x: np.ndarray,
                           epsilon: float = 1e-7, rtol: float = 1e-5, msg: str = ""):
    """Assert gradient is correct using finite differences."""
    analytical_grad = grad_func(x)
    numerical_grad = np.zeros_like(x)

    for i in range(len(x)):
        x_plus = x.copy()
        x_plus[i] += epsilon
        x_minus = x.copy()
        x_minus[i] -= epsilon

        numerical_grad[i] = (func(x_plus) - func(x_minus)) / (2 * epsilon)

    if not np.allclose(analytical_grad, numerical_grad, rtol=rtol):
        max_diff = np.max(np.abs(analytical_grad - numerical_grad))
        raise AssertionError(
            f"Gradient incorrect: max diff = {max_diff}. {msg}"
        )


def assert_probability_distribution(probs: np.ndarray, rtol: float = 1e-10, msg: str = ""):
    """Assert array represents valid probability distribution."""
    if not np.all(probs >= 0):
        raise AssertionError(f"Probabilities must be non-negative. {msg}")

    if not np.isclose(np.sum(probs), 1.0, rtol=rtol):
        raise AssertionError(
            f"Probabilities must sum to 1: sum = {np.sum(probs)}. {msg}"
        )


def assert_unitary(matrix: np.ndarray, rtol: float = 1e-10, msg: str = ""):
    """Assert matrix is unitary (U^† @ U = I)."""
    if matrix.ndim != 2 or matrix.shape[0] != matrix.shape[1]:
        raise AssertionError(f"Matrix must be square. {msg}")

    product = matrix.conj().T @ matrix
    identity = np.eye(matrix.shape[0])

    if not np.allclose(product, identity, rtol=rtol):
        raise AssertionError(f"Matrix is not unitary. {msg}")
