"""
HaLa Performance Benchmark Suite

完整的性能基准测试系统，包括：
- 核心性能基准（BLAS、线性代数、稀疏矩阵、FFT、优化器）
- 工程仿真基准（CFD、电磁场、FEM）
- 并行性能基准（OpenMP、CUDA、分布式）
- 对比基准（NumPy/SciPy、MATLAB等）
- 自动化报告生成
"""

__version__ = "1.0.0"

from .utils.benchmark_runner import BenchmarkRunner
from .utils.system_info import get_system_info
from .utils.report_generator import ReportGenerator

__all__ = [
    'BenchmarkRunner',
    'get_system_info',
    'ReportGenerator',
]
