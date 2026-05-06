"""
HaLa GPU 加速计算模块

提供统一的 GPU 加速计算接口，支持 CuPy 加速和 NumPy 透明回退。
用户代码无需修改即可在 GPU 和 CPU 环境间切换。

模块结构:
    - backend: GPU 后端抽象层（CuPy/NumPy 自动切换）
    - array: GPU 加速数组（GPUArray）
    - linalg: GPU 加速线性代数
    - fft: GPU 加速快速傅里叶变换
    - neural: GPU 加速神经网络基础运算
    - parallel: 多 GPU 并行计算
    - kernels: 自定义 CUDA 核函数

快速开始:
    >>> from hala.gpu import get_backend, gpu_array
    >>> backend = get_backend()
    >>> print(f"当前后端: {backend.name}, 设备: {backend.device_name}")
    >>>
    >>> x = gpu_array([1.0, 2.0, 3.0])
    >>> y = x ** 2 + 1
    >>> print(y.to_cpu())

    >>> from hala.gpu import linalg, fft, neural
    >>> A = gpu_array(np.random.randn(3, 3).astype(np.float32))
    >>> U, S, Vh = linalg.svd(A)
    >>> spectrum = fft.fft(x)
    >>> activated = neural.relu(x)
"""

# 后端
from .backend import (
    GPUBackend,
    CuPyBackend,
    NumpyFallback,
    DeviceManager,
    MemoryPool,
    get_backend,
    set_backend,
    reset_backend,
    is_gpu_available,
    device_count,
    use_device,
    get_array_module,
    CUPY_AVAILABLE,
)

# 数组
from .array import (
    GPUArray,
    gpu_array,
    zeros,
    ones,
    empty,
    eye,
    arange,
    linspace,
    rand,
    randn,
    from_numpy,
    concatenate,
    stack,
)

# 子模块延迟导入
from . import linalg
from . import fft
from . import neural
from . import parallel
from . import kernels

__all__ = [
    # 后端
    "GPUBackend",
    "CuPyBackend",
    "NumpyFallback",
    "DeviceManager",
    "MemoryPool",
    "get_backend",
    "set_backend",
    "reset_backend",
    "is_gpu_available",
    "device_count",
    "use_device",
    "get_array_module",
    "CUPY_AVAILABLE",
    # 数组
    "GPUArray",
    "gpu_array",
    "zeros",
    "ones",
    "empty",
    "eye",
    "arange",
    "linspace",
    "rand",
    "randn",
    "from_numpy",
    "concatenate",
    "stack",
    # 子模块
    "linalg",
    "fft",
    "neural",
    "parallel",
    "kernels",
]
