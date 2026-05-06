"""
Test Data Generator

Utilities for generating test data for various HaLa modules.
"""
import numpy as np
from typing import Tuple, List, Optional, Dict, Any
import scipy.sparse as sp


class TestDataGenerator:
    """Generate test data for HaLa tests."""

    def __init__(self, seed: int = 42):
        """Initialize with random seed for reproducibility."""
        self.rng = np.random.RandomState(seed)

    def generate_matrix(self, shape: Tuple[int, int],
                       matrix_type: str = 'dense',
                       condition_number: Optional[float] = None,
                       sparsity: float = 0.1) -> np.ndarray:
        """
        Generate test matrices.

        Args:
            shape: Matrix dimensions (m, n)
            matrix_type: 'dense', 'sparse', 'symmetric', 'positive_definite', 'diagonal'
            condition_number: Desired condition number (for dense matrices)
            sparsity: Fraction of non-zero elements (for sparse matrices)
        """
        m, n = shape

        if matrix_type == 'dense':
            A = self.rng.randn(m, n)
            if condition_number is not None and m == n:
                U, _, Vt = np.linalg.svd(A)
                s = np.linspace(1, 1/condition_number, n)
                A = U @ np.diag(s) @ Vt
            return A

        elif matrix_type == 'sparse':
            nnz = int(m * n * sparsity)
            rows = self.rng.randint(0, m, nnz)
            cols = self.rng.randint(0, n, nnz)
            data = self.rng.randn(nnz)
            return sp.csr_matrix((data, (rows, cols)), shape=(m, n))

        elif matrix_type == 'symmetric':
            assert m == n, "Symmetric matrix must be square"
            A = self.rng.randn(n, n)
            return (A + A.T) / 2

        elif matrix_type == 'positive_definite':
            assert m == n, "Positive definite matrix must be square"
            A = self.rng.randn(n, n)
            return A @ A.T + np.eye(n) * 0.1

        elif matrix_type == 'diagonal':
            assert m == n, "Diagonal matrix must be square"
            return np.diag(self.rng.randn(n) + 1.0)

        else:
            raise ValueError(f"Unknown matrix type: {matrix_type}")

    def generate_vector(self, size: int,
                       vector_type: str = 'random') -> np.ndarray:
        """
        Generate test vectors.

        Args:
            size: Vector length
            vector_type: 'random', 'ones', 'zeros', 'unit'
        """
        if vector_type == 'random':
            return self.rng.randn(size)
        elif vector_type == 'ones':
            return np.ones(size)
        elif vector_type == 'zeros':
            return np.zeros(size)
        elif vector_type == 'unit':
            v = self.rng.randn(size)
            return v / np.linalg.norm(v)
        else:
            raise ValueError(f"Unknown vector type: {vector_type}")

    def generate_mesh(self, mesh_type: str = 'uniform_2d',
                     nx: int = 10, ny: int = 10, nz: int = 10) -> Dict[str, Any]:
        """
        Generate test meshes for FEM/CFD.

        Args:
            mesh_type: 'uniform_2d', 'uniform_3d', 'structured', 'unstructured'
            nx, ny, nz: Grid dimensions
        """
        if mesh_type == 'uniform_2d':
            x = np.linspace(0, 1, nx)
            y = np.linspace(0, 1, ny)
            X, Y = np.meshgrid(x, y)
            nodes = np.column_stack([X.ravel(), Y.ravel()])

            # Generate triangular elements
            elements = []
            for i in range(ny - 1):
                for j in range(nx - 1):
                    n0 = i * nx + j
                    n1 = n0 + 1
                    n2 = n0 + nx
                    n3 = n2 + 1
                    elements.append([n0, n1, n2])
                    elements.append([n1, n3, n2])

            return {
                'nodes': nodes,
                'elements': np.array(elements),
                'dimension': 2
            }

        elif mesh_type == 'uniform_3d':
            x = np.linspace(0, 1, nx)
            y = np.linspace(0, 1, ny)
            z = np.linspace(0, 1, nz)
            X, Y, Z = np.meshgrid(x, y, z, indexing='ij')
            nodes = np.column_stack([X.ravel(), Y.ravel(), Z.ravel()])

            return {
                'nodes': nodes,
                'elements': None,  # Simplified for testing
                'dimension': 3
            }

        else:
            raise ValueError(f"Unknown mesh type: {mesh_type}")

    def generate_time_series(self, length: int,
                            series_type: str = 'random',
                            frequency: Optional[float] = None,
                            noise_level: float = 0.1) -> np.ndarray:
        """
        Generate time series data.

        Args:
            length: Number of time points
            series_type: 'random', 'sinusoidal', 'trend', 'seasonal'
            frequency: Frequency for sinusoidal data
            noise_level: Standard deviation of additive noise
        """
        t = np.linspace(0, 1, length)

        if series_type == 'random':
            signal = self.rng.randn(length)

        elif series_type == 'sinusoidal':
            freq = frequency if frequency is not None else 5.0
            signal = np.sin(2 * np.pi * freq * t)

        elif series_type == 'trend':
            signal = 2 * t + 1

        elif series_type == 'seasonal':
            signal = np.sin(2 * np.pi * 4 * t) + 0.5 * np.sin(2 * np.pi * 12 * t)

        else:
            raise ValueError(f"Unknown series type: {series_type}")

        # Add noise
        if noise_level > 0:
            signal += self.rng.randn(length) * noise_level

        return signal

    def generate_ml_dataset(self, n_samples: int, n_features: int,
                           task: str = 'classification',
                           n_classes: int = 2,
                           noise: float = 0.1) -> Tuple[np.ndarray, np.ndarray]:
        """
        Generate machine learning datasets.

        Args:
            n_samples: Number of samples
            n_features: Number of features
            task: 'classification' or 'regression'
            n_classes: Number of classes (for classification)
            noise: Noise level
        """
        X = self.rng.randn(n_samples, n_features)

        if task == 'classification':
            # Generate linearly separable data
            w = self.rng.randn(n_features)
            scores = X @ w
            y = (scores > np.median(scores)).astype(int)

            if n_classes > 2:
                # Multi-class
                y = self.rng.randint(0, n_classes, n_samples)

        elif task == 'regression':
            # Generate regression target
            w = self.rng.randn(n_features)
            y = X @ w + self.rng.randn(n_samples) * noise

        else:
            raise ValueError(f"Unknown task: {task}")

        return X, y

    def generate_graph(self, n_nodes: int,
                      graph_type: str = 'random',
                      edge_probability: float = 0.1) -> Tuple[np.ndarray, np.ndarray]:
        """
        Generate graph data.

        Args:
            n_nodes: Number of nodes
            graph_type: 'random', 'complete', 'chain', 'star'
            edge_probability: Probability of edge (for random graphs)
        """
        if graph_type == 'random':
            adj = self.rng.rand(n_nodes, n_nodes) < edge_probability
            adj = np.triu(adj, 1)  # Upper triangular
            adj = adj + adj.T  # Make symmetric

        elif graph_type == 'complete':
            adj = np.ones((n_nodes, n_nodes)) - np.eye(n_nodes)

        elif graph_type == 'chain':
            adj = np.zeros((n_nodes, n_nodes))
            for i in range(n_nodes - 1):
                adj[i, i+1] = 1
                adj[i+1, i] = 1

        elif graph_type == 'star':
            adj = np.zeros((n_nodes, n_nodes))
            adj[0, 1:] = 1
            adj[1:, 0] = 1

        else:
            raise ValueError(f"Unknown graph type: {graph_type}")

        # Generate edge list
        edges = np.array(np.where(np.triu(adj, 1))).T

        return adj, edges

    def generate_field_data(self, shape: Tuple[int, ...],
                           field_type: str = 'scalar') -> np.ndarray:
        """
        Generate field data for physics simulations.

        Args:
            shape: Field dimensions
            field_type: 'scalar', 'vector', 'tensor'
        """
        if field_type == 'scalar':
            return self.rng.randn(*shape)

        elif field_type == 'vector':
            # Add vector dimension
            return self.rng.randn(*shape, len(shape))

        elif field_type == 'tensor':
            # Add tensor dimensions
            dim = len(shape)
            return self.rng.randn(*shape, dim, dim)

        else:
            raise ValueError(f"Unknown field type: {field_type}")
