"""
Integration Test 1: Numerical Computation + Linear Algebra

Tests integration between numerical computation modules and linear algebra operations.
"""
import pytest
import numpy as np
import sys
import os

# Add parent directory to path
sys.path.insert(0, os.path.abspath(os.path.join(os.path.dirname(__file__), '../..')))

try:
    import hala
except ImportError:
    pytest.skip("HaLa not available", allow_module_level=True)


class TestNumericalLinearAlgebraIntegration:
    """Test numerical computation and linear algebra integration."""

    def test_matrix_operations_with_numerical_functions(self):
        """Test matrix operations combined with numerical functions."""
        # Create test matrices
        A = np.array([[4.0, 1.0], [1.0, 3.0]])
        B = np.array([[2.0, 0.0], [0.0, 2.0]])

        # Matrix multiplication
        C = A @ B
        assert C.shape == (2, 2)
        assert np.allclose(C, [[8.0, 2.0], [2.0, 6.0]])

        # Eigenvalue computation
        eigenvalues, eigenvectors = np.linalg.eig(A)
        assert len(eigenvalues) == 2
        assert np.all(eigenvalues > 0)  # Positive definite

        # Verify eigenvalue equation: A @ v = lambda * v
        for i in range(len(eigenvalues)):
            lhs = A @ eigenvectors[:, i]
            rhs = eigenvalues[i] * eigenvectors[:, i]
            assert np.allclose(lhs, rhs, rtol=1e-10)

    def test_svd_with_matrix_reconstruction(self):
        """Test SVD decomposition and matrix reconstruction."""
        # Create test matrix
        A = np.random.randn(10, 5)

        # Compute SVD
        U, s, Vt = np.linalg.svd(A, full_matrices=False)

        # Verify dimensions
        assert U.shape == (10, 5)
        assert s.shape == (5,)
        assert Vt.shape == (5, 5)

        # Reconstruct matrix
        A_reconstructed = U @ np.diag(s) @ Vt
        assert np.allclose(A, A_reconstructed, rtol=1e-10)

        # Verify orthogonality
        assert np.allclose(U.T @ U, np.eye(5), rtol=1e-10)
        assert np.allclose(Vt @ Vt.T, np.eye(5), rtol=1e-10)

    def test_qr_decomposition_with_least_squares(self):
        """Test QR decomposition for solving least squares problems."""
        # Overdetermined system
        m, n = 20, 5
        A = np.random.randn(m, n)
        b = np.random.randn(m)

        # QR decomposition
        Q, R = np.linalg.qr(A)

        # Solve least squares using QR
        x_qr = np.linalg.solve(R[:n, :], Q.T @ b)[:n]

        # Compare with direct least squares
        x_lstsq = np.linalg.lstsq(A, b, rcond=None)[0]

        assert np.allclose(x_qr, x_lstsq, rtol=1e-10)

        # Verify residual
        residual = np.linalg.norm(A @ x_qr - b)
        assert residual < 1.0

    def test_cholesky_with_positive_definite_systems(self):
        """Test Cholesky decomposition for positive definite systems."""
        # Create positive definite matrix
        n = 10
        A_temp = np.random.randn(n, n)
        A = A_temp @ A_temp.T + np.eye(n) * 0.1

        # Cholesky decomposition
        L = np.linalg.cholesky(A)

        # Verify decomposition
        assert np.allclose(L @ L.T, A, rtol=1e-10)

        # Solve system using Cholesky
        b = np.random.randn(n)
        y = np.linalg.solve(L, b)
        x = np.linalg.solve(L.T, y)

        # Verify solution
        assert np.allclose(A @ x, b, rtol=1e-10)

    def test_matrix_norms_and_condition_numbers(self):
        """Test various matrix norms and condition number computation."""
        A = np.random.randn(10, 10)

        # Frobenius norm
        norm_fro = np.linalg.norm(A, 'fro')
        assert norm_fro > 0

        # 2-norm (spectral norm)
        norm_2 = np.linalg.norm(A, 2)
        assert norm_2 > 0

        # Infinity norm
        norm_inf = np.linalg.norm(A, np.inf)
        assert norm_inf > 0

        # Condition number
        cond = np.linalg.cond(A)
        assert cond >= 1.0

        # Well-conditioned matrix should have low condition number
        I = np.eye(10)
        cond_I = np.linalg.cond(I)
        assert np.isclose(cond_I, 1.0, rtol=1e-10)

    def test_matrix_exponential_and_logarithm(self):
        """Test matrix exponential and logarithm operations."""
        # Create symmetric matrix
        A = np.array([[1.0, 0.5], [0.5, 1.0]])

        # Matrix exponential
        from scipy.linalg import expm, logm

        exp_A = expm(A)
        assert exp_A.shape == A.shape
        assert np.all(np.isfinite(exp_A))

        # Matrix logarithm
        log_exp_A = logm(exp_A)
        assert np.allclose(log_exp_A, A, rtol=1e-10)

    def test_generalized_eigenvalue_problem(self):
        """Test generalized eigenvalue problem: A @ v = lambda * B @ v."""
        n = 5
        A = np.random.randn(n, n)
        A = A @ A.T  # Make symmetric

        B = np.random.randn(n, n)
        B = B @ B.T + np.eye(n) * 0.1  # Make positive definite

        # Solve generalized eigenvalue problem
        from scipy.linalg import eigh
        eigenvalues, eigenvectors = eigh(A, B)

        # Verify generalized eigenvalue equation
        for i in range(n):
            lhs = A @ eigenvectors[:, i]
            rhs = eigenvalues[i] * (B @ eigenvectors[:, i])
            assert np.allclose(lhs, rhs, rtol=1e-8)

    def test_pseudoinverse_and_rank_deficient_systems(self):
        """Test pseudoinverse for rank-deficient systems."""
        # Create rank-deficient matrix
        A = np.array([[1.0, 2.0, 3.0],
                      [2.0, 4.0, 6.0],
                      [3.0, 6.0, 9.0]])

        # Compute pseudoinverse
        A_pinv = np.linalg.pinv(A)

        # Verify Moore-Penrose conditions
        assert np.allclose(A @ A_pinv @ A, A, rtol=1e-10)
        assert np.allclose(A_pinv @ A @ A_pinv, A_pinv, rtol=1e-10)

    def test_tensor_operations_with_linear_algebra(self):
        """Test tensor operations combined with linear algebra."""
        # Create 3D tensor
        T = np.random.randn(5, 4, 3)

        # Matrix multiplication along last axis
        M = np.random.randn(3, 2)
        result = T @ M

        assert result.shape == (5, 4, 2)

        # Verify computation
        for i in range(5):
            for j in range(4):
                expected = T[i, j, :] @ M
                assert np.allclose(result[i, j, :], expected)

    def test_iterative_refinement_for_linear_systems(self):
        """Test iterative refinement for improving solution accuracy."""
        n = 20
        A = np.random.randn(n, n)
        x_true = np.random.randn(n)
        b = A @ x_true

        # Initial solution
        x = np.linalg.solve(A, b)

        # Iterative refinement
        for _ in range(3):
            r = b - A @ x  # Residual
            dx = np.linalg.solve(A, r)  # Correction
            x = x + dx

        # Verify improved accuracy
        assert np.allclose(x, x_true, rtol=1e-12)
        assert np.linalg.norm(A @ x - b) < 1e-12


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
