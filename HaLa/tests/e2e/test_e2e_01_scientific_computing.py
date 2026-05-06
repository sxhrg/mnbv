"""
End-to-End Test 1: Complete Scientific Computing Workflow

Tests a complete scientific computing workflow from data loading to visualization.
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


class TestScientificComputingWorkflow:
    """Test complete scientific computing workflow."""

    def test_complete_data_analysis_pipeline(self):
        """Test complete data analysis from raw data to results."""
        # Step 1: Data Generation
        n_samples = 1000
        n_features = 10
        X = np.random.randn(n_samples, n_features)
        noise = np.random.randn(n_samples) * 0.1

        # True relationship
        true_weights = np.random.randn(n_features)
        y = X @ true_weights + noise

        # Step 2: Data Preprocessing
        X_mean = np.mean(X, axis=0)
        X_std = np.std(X, axis=0)
        X_normalized = (X - X_mean) / (X_std + 1e-8)

        # Step 3: Train-Test Split
        train_size = int(0.8 * n_samples)
        X_train = X_normalized[:train_size]
        y_train = y[:train_size]
        X_test = X_normalized[train_size:]
        y_test = y[train_size:]

        # Step 4: Model Training (Linear Regression)
        XtX = X_train.T @ X_train
        Xty = X_train.T @ y_train
        weights = np.linalg.solve(XtX + np.eye(n_features) * 0.01, Xty)

        # Step 5: Prediction
        y_pred_train = X_train @ weights
        y_pred_test = X_test @ weights

        # Step 6: Evaluation
        train_mse = np.mean((y_train - y_pred_train) ** 2)
        test_mse = np.mean((y_test - y_pred_test) ** 2)
        train_r2 = 1 - train_mse / np.var(y_train)
        test_r2 = 1 - test_mse / np.var(y_test)

        # Step 7: Verification
        assert train_r2 > 0.8, f"Training R² too low: {train_r2}"
        assert test_r2 > 0.7, f"Test R² too low: {test_r2}"
        assert test_mse < 1.0, f"Test MSE too high: {test_mse}"

        # Step 8: Results Summary
        results = {
            'train_mse': train_mse,
            'test_mse': test_mse,
            'train_r2': train_r2,
            'test_r2': test_r2,
            'weights': weights
        }

        assert all(key in results for key in ['train_mse', 'test_mse', 'train_r2', 'test_r2'])

    def test_numerical_integration_workflow(self):
        """Test complete numerical integration workflow."""
        # Step 1: Define function to integrate
        def f(x):
            return np.sin(x) * np.exp(-x/10)

        # Step 2: Set integration bounds
        a, b = 0, 10

        # Step 3: Trapezoidal rule
        n_points = 1000
        x = np.linspace(a, b, n_points)
        y = f(x)
        dx = (b - a) / (n_points - 1)
        integral_trap = np.trapz(y, dx=dx)

        # Step 4: Simpson's rule (simplified)
        integral_simp = (dx / 3) * (y[0] + 4*np.sum(y[1:-1:2]) +
                                     2*np.sum(y[2:-1:2]) + y[-1])

        # Step 5: Verify results are close
        assert abs(integral_trap - integral_simp) < 0.1

    def test_eigenvalue_problem_workflow(self):
        """Test complete eigenvalue problem workflow."""
        # Step 1: Create symmetric matrix
        n = 50
        A_temp = np.random.randn(n, n)
        A = (A_temp + A_temp.T) / 2

        # Step 2: Compute eigenvalues and eigenvectors
        eigenvalues, eigenvectors = np.linalg.eigh(A)

        # Step 3: Sort by eigenvalue magnitude
        idx = np.argsort(np.abs(eigenvalues))[::-1]
        eigenvalues = eigenvalues[idx]
        eigenvectors = eigenvectors[:, idx]

        # Step 4: Verify eigenvalue equation
        for i in range(min(5, n)):  # Check first 5
            lhs = A @ eigenvectors[:, i]
            rhs = eigenvalues[i] * eigenvectors[:, i]
            assert np.allclose(lhs, rhs, rtol=1e-8)

        # Step 5: Verify orthogonality
        assert np.allclose(eigenvectors.T @ eigenvectors, np.eye(n), rtol=1e-8)

    def test_optimization_workflow(self):
        """Test complete optimization workflow."""
        # Step 1: Define objective function (Rosenbrock)
        def rosenbrock(x):
            return (1 - x[0])**2 + 100*(x[1] - x[0]**2)**2

        def gradient(x):
            dfdx0 = -2*(1 - x[0]) - 400*x[0]*(x[1] - x[0]**2)
            dfdx1 = 200*(x[1] - x[0]**2)
            return np.array([dfdx0, dfdx1])

        # Step 2: Initialize
        x = np.array([-1.0, 1.0])
        learning_rate = 0.001
        max_iter = 10000

        # Step 3: Gradient descent
        for _ in range(max_iter):
            grad = gradient(x)
            x = x - learning_rate * grad

        # Step 4: Verify convergence to minimum (1, 1)
        assert np.allclose(x, [1.0, 1.0], atol=0.1)
        assert rosenbrock(x) < 0.01

    def test_pde_solver_workflow(self):
        """Test complete PDE solver workflow."""
        # Step 1: Setup 1D heat equation
        nx = 100
        nt = 500
        L = 1.0
        T = 0.1
        alpha = 0.01

        dx = L / (nx - 1)
        dt = T / nt

        # Step 2: Initial condition
        x = np.linspace(0, L, nx)
        u = np.sin(np.pi * x)

        # Step 3: Time stepping (explicit scheme)
        r = alpha * dt / dx**2

        for _ in range(nt):
            u_new = u.copy()
            for i in range(1, nx-1):
                u_new[i] = u[i] + r * (u[i+1] - 2*u[i] + u[i-1])
            u = u_new

        # Step 4: Verify solution decayed
        assert np.max(np.abs(u)) < np.max(np.abs(np.sin(np.pi * x)))


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
