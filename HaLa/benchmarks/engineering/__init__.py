"""Engineering simulation benchmarks"""

from .cfd_benchmark import CFDBenchmark
from .em_benchmark import EMBenchmark
from .fem_benchmark import FEMBenchmark

__all__ = [
    'CFDBenchmark',
    'EMBenchmark',
    'FEMBenchmark',
]
