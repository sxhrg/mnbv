"""
Integration Test 2: Sparse Matrix + Solver Integration

Tests integration between sparse matrix operations and iterative solvers.
"""
import pytest
import numpy as np
import scipy.sparse as sp
from scipy.sparse.linalg import spsolve, cg, gmres, bicgstab
import sys
import os

sys.path.insert(0, os.path.abspath(os.path.join(os.path.dirname(__file__), '../..')))


class TestSparseMatrixSolverIntegration:
    """Test sparse matrix and solver integration."""

    def test_sparse_direct_solver(self):
        """Test direct solver for sparse systems."""
        # Create sparse matrix (tridiagonal)
        n = 100
        diagonals = [np.ones(n-1), -2*np.ones(n), np.ones(n-1)]
        A = sp.diags(diagonals, [-1, 0, 1], format='csr')

        # Right-hand side
        b = np.ones(n)

        # Solve using direct method
        x = spsolve(A, b)

        # Verify solution
        assert x.shape == (n,)
        residual = np.linalg.norm(A @ x - b)
        assert residual < 1e-10

    def test_conjugate_gradient_solver(self):
        """Test conjugate gradient for symmetric positive definite sparse systems."""
        # Create SPD sparse matrix
        n = 200
        A_dense = np.random.randn(n, n)
        A_dense = A_dense @ A_dense.T + np.eye(n) * 10
        A = sp.csr_matrix(A_dense)

        b = np.random.randn(n)

        # Solve using CG
        x, info = cg(A, b, rtol=1e-8, maxiter=1000)

        assert info == 0, f"CG did not converge: info={info}"
        residual = np.linalg.norm(A @ x - b)
        assert residual < 1e-6

    def test_gmres_solver_nonsymmetric(self):
        """Test GMRES for nonsymmetric sparse systems."""
        # Create nonsymmetric sparse matrix
        n = 150
        A = sp.random(n, n, density=0.1, format='csr')
        A = A + sp.eye(n) * 5  # Make diagonally dominant

        b = np.random.randn(n)

        # Solve using GMRES
        x, info = gmres(A, b, rtol=1e-8, maxiter=500)

        assert info == 0, f"GMRES did not converge: info={info}"
        residual = np.linalg.norm(A @ x - b)
        assert residual < 1e-6

    def test_bicgstab_solver(self):
        """Test BiCGSTAB solver for sparse systems."""
        # Create sparse matrix
        n = 100
        A = sp.random(n, n, density=0.05, format='csr')
        A = A + sp.eye(n) * 10

        b = np.random.randn(n)

        # Solve using BiCGSTAB
        x, info = bicgstab(A, b, rtol=1e-8, maxiter=500)

        assert info == 0, f"BiCGSTAB did not converge: info={info}"
        residual = np.linalg.norm(A @ x - b)
        assert residual < 1e-6

    def test_sparse_matrix_formats_conversion(self):
        """Test conversion between sparse matrix formats."""
        # Create sparse matrix in COO format
        row = np.array([0, 1, 2, 0, 1, 2])
        col = np.array([0, 1, 2, 1, 2, 0])
        data = np.array([1, 2, 3, 4, 5, 6])
        A_coo = sp.coo_matrix((data, (row, col)), shape=(3, 3))

        # Convert to CSR
        A_csr = A_coo.tocsr()
        assert A_csr.format == 'csr'

        # Convert to CSC
        A_csc = A_coo.tocsc()
        assert A_csc.format == 'csc'

        # Verify all formats give same result
        x = np.array([1, 2, 3])
        result_coo = A_coo @ x
        result_csr = A_csr @ x
        result_csc = A_csc @ x

        assert np.allclose(result_coo, result_csr)
        assert np.allclose(result_coo, result_csc)

    def test_sparse_preconditioner(self):
        """Test preconditioned iterative solver."""
        # Create ill-conditioned sparse matrix
        n = 100
        diagonals = [np.ones(n-1), np.linspace(1, 100, n), np.ones(n-1)]
        A = sp.diags(diagonals, [-1, 0, 1], format='csr')

        b = np.random.randn(n)

        # Solve without preconditioner
        x1, info1 = cg(A, b, rtol=1e-8, maxiter=1000)

        # Create diagonal preconditioner
        M = sp.diags(1.0 / A.diagonal(), format='csr')

        # Solve with preconditioner
        x2, info2 = cg(A, b, M=M, rtol=1e-8, maxiter=1000)

        # Both should converge, but preconditioned should be faster
        assert info1 == 0 or info2 == 0
        assert np.allclose(x1, x2, rtol=1e-6)

    def test_sparse_matrix_operations(self):
        """Test various sparse matrix operations."""
        n = 50
        A = sp.random(n, n, density=0.1, format='csr')
        B = sp.random(n, n, density=0.1, format='csr')

        # Addition
        C = A + B
        assert C.shape == (n, n)

        # Multiplication
        D = A @ B
        assert D.shape == (n, n)

        # Transpose
        At = A.T
        assert At.shape == (n, n)

        # Scalar multiplication
        E = 2.0 * A
        assert np.allclose(E.data, 2.0 * A.data)

    def test_sparse_eigenvalue_problem(self):
        """Test sparse eigenvalue computation."""
        from scipy.sparse.linalg import eigsh

        # Create symmetric sparse matrix
        n = 100
        A = sp.random(n, n, density=0.05, format='csr')
        A = A + A.T  # Make symmetric

        # Compute largest eigenvalues
        k = 5
        eigenvalues, eigenvectors = eigsh(A, k=k, which='LM')

        assert len(eigenvalues) == k
        assert eigenvectors.shape == (n, k)

        # Verify eigenvalue equation for largest eigenvalue
        i = np.argmax(np.abs(eigenvalues))
        lhs = A @ eigenvectors[:, i]
        rhs = eigenvalues[i] * eigenvectors[:, i]
        assert np.allclose(lhs, rhs, rtol=1e-6)

    def test_sparse_lu_decomposition(self):
        """Test LU decomposition for sparse matrices."""
        from scipy.sparse.linalg import splu

        # Create sparse matrix
        n = 50
        A = sp.random(n, n, density=0.1, format='csc')
        A = A + sp.eye(n) * 5

        # LU decomposition
        lu = splu(A)

        # Solve system
        b = np.random.randn(n)
        x = lu.solve(b)

        # Verify solution
        residual = np.linalg.norm(A @ x - b)
        assert residual < 1e-10

    def test_sparse_matrix_market_io(self):
        """Test Matrix Market I/O for sparse matrices."""
        import tempfile

        # Create sparse matrix
        A = sp.random(20, 20, density=0.2, format='coo')

        # Save to file
        with tempfile.NamedTemporaryFile(mode='w', suffix='.mtx', delete=False) as f:
            from scipy.io import mmwrite, mmread
            mmwrite(f.name, A)

            # Read back
            A_loaded = mmread(f.name)

            # Verify
            assert np.allclose(A.toarray(), A_loaded.toarray())

            # Cleanup
            os.unlink(f.name)

    def test_large_sparse_system_performance(self):
        """Test performance on large sparse systems."""
        import time

        # Create large sparse system
        n = 10000
        A = sp.random(n, n, density=0.001, format='csr')
        A = A + sp.eye(n) * 2
        b = np.random.randn(n)

        # Time the solve
        start = time.time()
        x, info = cg(A, b, rtol=1e-6, maxiter=1000)
        elapsed = time.time() - start

        assert info == 0, "Solver did not converge"
        assert elapsed < 10.0, f"Solver too slow: {elapsed:.2f}s"

        # Verify solution
        residual = np.linalg.norm(A @ x - b) / np.linalg.norm(b)
        assert residual < 1e-5


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
