"""
HaLa Basic Example: Linear Algebra Operations
==============================================

Demonstrates basic linear algebra operations:
- Matrix creation and manipulation
- Matrix multiplication
- Solving linear systems
- Matrix decompositions

Author: HaLa Development Team
License: See LICENSE file
"""

import hala
import numpy as np


def matrix_basics():
    """Demonstrate basic matrix operations."""
    print("\n" + "=" * 60)
    print("Matrix Basics")
    print("=" * 60)

    # Create matrices
    A = hala.array([[1, 2, 3],
                    [4, 5, 6],
                    [7, 8, 9]])

    print(f"\nMatrix A:\n{A}")
    print(f"Shape: {A.shape}")
    print(f"Transpose:\n{A.T}")

    # Matrix operations
    B = hala.eye(3)
    print(f"\nIdentity matrix:\n{B}")

    C = A + B
    print(f"\nA + I:\n{C}")

    D = A @ B
    print(f"\nA @ I:\n{D}")


def solve_linear_system():
    """Solve a linear system Ax = b."""
    print("\n" + "=" * 60)
    print("Solving Linear System")
    print("=" * 60)

    # System: 3x + y = 9
    #         x + 2y = 8
    A = hala.array([[3.0, 1.0],
                    [1.0, 2.0]])
    b = hala.array([9.0, 8.0])

    print(f"\nMatrix A:\n{A}")
    print(f"Vector b: {b}")

    # Solve
    x = hala.linalg.solve(A, b)
    print(f"\nSolution x: {x}")

    # Verify
    b_check = A @ x
    print(f"Verification A @ x: {b_check}")
    print(f"Error: {hala.linalg.norm(b - b_check)}")


def matrix_decompositions():
    """Demonstrate matrix decompositions."""
    print("\n" + "=" * 60)
    print("Matrix Decompositions")
    print("=" * 60)

    # Create a random matrix
    hala.random.seed(42)
    A = hala.random.randn(4, 4)
    print(f"\nOriginal matrix A:\n{A}")

    # LU decomposition
    print("\n--- LU Decomposition ---")
    P, L, U = hala.linalg.lu(A)
    print(f"L (lower triangular):\n{L}")
    print(f"U (upper triangular):\n{U}")

    # Verify: P @ A = L @ U
    reconstruction = L @ U
    print(f"Reconstruction error: {hala.linalg.norm(A - reconstruction):.2e}")

    # QR decomposition
    print("\n--- QR Decomposition ---")
    Q, R = hala.linalg.qr(A)
    print(f"Q (orthogonal):\n{Q}")
    print(f"R (upper triangular):\n{R}")

    # Verify: A = Q @ R
    reconstruction = Q @ R
    print(f"Reconstruction error: {hala.linalg.norm(A - reconstruction):.2e}")

    # SVD
    print("\n--- Singular Value Decomposition ---")
    U, s, Vt = hala.linalg.svd(A)
    print(f"Singular values: {s}")

    # Verify: A = U @ diag(s) @ Vt
    S = hala.diag(s)
    reconstruction = U @ S @ Vt
    print(f"Reconstruction error: {hala.linalg.norm(A - reconstruction):.2e}")


def eigenvalue_problem():
    """Solve eigenvalue problems."""
    print("\n" + "=" * 60)
    print("Eigenvalue Problem")
    print("=" * 60)

    # Create a symmetric matrix
    A = hala.array([[4.0, 1.0, 0.0],
                    [1.0, 3.0, 1.0],
                    [0.0, 1.0, 2.0]])

    print(f"\nSymmetric matrix A:\n{A}")

    # Compute eigenvalues and eigenvectors
    eigenvals, eigenvecs = hala.linalg.eig(A)

    print(f"\nEigenvalues: {eigenvals}")
    print(f"\nEigenvectors:\n{eigenvecs}")

    # Verify: A @ v = lambda * v
    for i in range(len(eigenvals)):
        v = eigenvecs[:, i]
        lhs = A @ v
        rhs = eigenvals[i] * v
        error = hala.linalg.norm(lhs - rhs)
        print(f"\nEigenvalue {i+1}: {eigenvals[i]:.4f}")
        print(f"  Verification error: {error:.2e}")


def least_squares_example():
    """Demonstrate least squares solution."""
    print("\n" + "=" * 60)
    print("Least Squares Problem")
    print("=" * 60)

    # Overdetermined system (more equations than unknowns)
    # Fit a line y = mx + b to data points
    x_data = hala.array([0, 1, 2, 3, 4])
    y_data = hala.array([1.1, 2.9, 5.2, 7.1, 8.9])

    # Create design matrix [x, 1]
    A = hala.vstack([x_data, hala.ones(len(x_data))]).T

    print(f"\nData points:")
    for i in range(len(x_data)):
        print(f"  ({x_data[i]}, {y_data[i]})")

    # Solve least squares
    params, residuals, rank, s = hala.linalg.lstsq(A, y_data)
    m, b = params

    print(f"\nFitted line: y = {m:.4f}x + {b:.4f}")
    print(f"Residual sum of squares: {residuals[0]:.4f}")

    # Compute predictions
    y_pred = m * x_data + b
    print(f"\nPredictions: {y_pred}")
    print(f"Actual:      {y_data}")


def main():
    """Run all examples."""
    print("=" * 60)
    print("HaLa Linear Algebra Examples")
    print("=" * 60)

    matrix_basics()
    solve_linear_system()
    matrix_decompositions()
    eigenvalue_problem()
    least_squares_example()

    print("\n" + "=" * 60)
    print("All examples completed successfully!")
    print("=" * 60)


if __name__ == "__main__":
    main()
