"""Core benchmarks"""

from .blas_benchmark import BLASBenchmark
from .linalg_benchmark import LinalgBenchmark
from .sparse_benchmark import SparseBenchmark
from .fft_benchmark import FFTBenchmark
from .optim_benchmark import OptimBenchmark

__all__ = [
    'BLASBenchmark',
    'LinalgBenchmark',
    'SparseBenchmark',
    'FFTBenchmark',
    'OptimBenchmark',
]
