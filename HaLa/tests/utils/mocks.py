"""
Mock Objects for Testing

Mock implementations of HaLa components for isolated testing.
"""
from typing import Any, Dict, List, Optional, Callable
import numpy as np


class MockSolver:
    """Mock solver for testing without actual computation."""

    def __init__(self, solution: Optional[np.ndarray] = None,
                 convergence_history: Optional[List[float]] = None):
        self.solution = solution
        self.convergence_history = convergence_history or [1.0, 0.1, 0.01, 0.001]
        self.solve_called = False
        self.solve_count = 0

    def solve(self, A: np.ndarray, b: np.ndarray, **kwargs) -> np.ndarray:
        """Mock solve method."""
        self.solve_called = True
        self.solve_count += 1

        if self.solution is not None:
            return self.solution
        else:
            # Return a fake solution
            return np.ones(b.shape)

    def get_convergence_history(self) -> List[float]:
        """Return mock convergence history."""
        return self.convergence_history


class MockOptimizer:
    """Mock optimizer for testing."""

    def __init__(self, optimal_point: Optional[np.ndarray] = None,
                 optimal_value: float = 0.0):
        self.optimal_point = optimal_point
        self.optimal_value = optimal_value
        self.optimize_called = False
        self.iterations = 0

    def optimize(self, objective: Callable, x0: np.ndarray, **kwargs) -> Dict[str, Any]:
        """Mock optimization."""
        self.optimize_called = True
        self.iterations = kwargs.get('max_iter', 100)

        if self.optimal_point is not None:
            x_opt = self.optimal_point
        else:
            x_opt = x0

        return {
            'x': x_opt,
            'fun': self.optimal_value,
            'success': True,
            'nit': self.iterations,
            'message': 'Mock optimization completed'
        }


class MockModel:
    """Mock machine learning model."""

    def __init__(self, predictions: Optional[np.ndarray] = None):
        self.predictions = predictions
        self.is_trained = False
        self.train_called = False
        self.predict_called = False

    def train(self, X: np.ndarray, y: np.ndarray, **kwargs):
        """Mock training."""
        self.train_called = True
        self.is_trained = True

    def predict(self, X: np.ndarray) -> np.ndarray:
        """Mock prediction."""
        self.predict_called = True

        if self.predictions is not None:
            return self.predictions
        else:
            # Return fake predictions
            return np.zeros(X.shape[0])

    def evaluate(self, X: np.ndarray, y: np.ndarray) -> Dict[str, float]:
        """Mock evaluation."""
        return {
            'accuracy': 0.95,
            'loss': 0.05
        }


class MockDataLoader:
    """Mock data loader for testing."""

    def __init__(self, data: List[Any], batch_size: int = 32):
        self.data = data
        self.batch_size = batch_size
        self.current_index = 0

    def __iter__(self):
        self.current_index = 0
        return self

    def __next__(self):
        if self.current_index >= len(self.data):
            raise StopIteration

        batch = self.data[self.current_index:self.current_index + self.batch_size]
        self.current_index += self.batch_size
        return batch

    def __len__(self):
        return (len(self.data) + self.batch_size - 1) // self.batch_size


class MockVisualizer:
    """Mock visualizer for testing."""

    def __init__(self):
        self.plots_created = []
        self.save_called = False

    def plot(self, data: np.ndarray, plot_type: str = 'line', **kwargs):
        """Mock plotting."""
        self.plots_created.append({
            'type': plot_type,
            'data_shape': data.shape,
            'kwargs': kwargs
        })

    def save(self, filename: str):
        """Mock save."""
        self.save_called = True
        self.saved_filename = filename


class MockDistributedContext:
    """Mock distributed computing context."""

    def __init__(self, rank: int = 0, world_size: int = 1):
        self.rank = rank
        self.world_size = world_size
        self.initialized = False

    def initialize(self):
        """Mock initialization."""
        self.initialized = True

    def barrier(self):
        """Mock barrier synchronization."""
        pass

    def all_reduce(self, tensor: np.ndarray, op: str = 'sum') -> np.ndarray:
        """Mock all-reduce operation."""
        return tensor

    def broadcast(self, tensor: np.ndarray, src: int = 0) -> np.ndarray:
        """Mock broadcast operation."""
        return tensor

    def gather(self, tensor: np.ndarray, dst: int = 0) -> Optional[List[np.ndarray]]:
        """Mock gather operation."""
        if self.rank == dst:
            return [tensor] * self.world_size
        return None


class MockFileSystem:
    """Mock file system for testing I/O operations."""

    def __init__(self):
        self.files: Dict[str, bytes] = {}
        self.read_count: Dict[str, int] = {}
        self.write_count: Dict[str, int] = {}

    def read(self, path: str) -> bytes:
        """Mock file read."""
        self.read_count[path] = self.read_count.get(path, 0) + 1
        if path not in self.files:
            raise FileNotFoundError(f"Mock file not found: {path}")
        return self.files[path]

    def write(self, path: str, data: bytes):
        """Mock file write."""
        self.write_count[path] = self.write_count.get(path, 0) + 1
        self.files[path] = data

    def exists(self, path: str) -> bool:
        """Check if mock file exists."""
        return path in self.files

    def delete(self, path: str):
        """Delete mock file."""
        if path in self.files:
            del self.files[path]


class MockTimer:
    """Mock timer for performance testing."""

    def __init__(self, elapsed_time: float = 1.0):
        self.elapsed_time = elapsed_time
        self.start_called = False
        self.stop_called = False

    def start(self):
        """Mock timer start."""
        self.start_called = True

    def stop(self) -> float:
        """Mock timer stop."""
        self.stop_called = True
        return self.elapsed_time

    def reset(self):
        """Mock timer reset."""
        self.start_called = False
        self.stop_called = False


class MockLogger:
    """Mock logger for testing logging."""

    def __init__(self):
        self.logs: List[Dict[str, Any]] = []

    def log(self, level: str, message: str, **kwargs):
        """Mock logging."""
        self.logs.append({
            'level': level,
            'message': message,
            'kwargs': kwargs
        })

    def info(self, message: str, **kwargs):
        """Log info message."""
        self.log('INFO', message, **kwargs)

    def warning(self, message: str, **kwargs):
        """Log warning message."""
        self.log('WARNING', message, **kwargs)

    def error(self, message: str, **kwargs):
        """Log error message."""
        self.log('ERROR', message, **kwargs)

    def get_logs(self, level: Optional[str] = None) -> List[Dict[str, Any]]:
        """Get logged messages."""
        if level is None:
            return self.logs
        return [log for log in self.logs if log['level'] == level]
