"""
HaLa 并行计算 - GPU 计算

提供 GPU 加速计算功能（基于 CuPy/NumPy 兼容接口）。
"""

from typing import Union, Optional, List, Callable, Any
import numpy as np


# 尝试导入 CuPy
try:
    import cupy as cp
    HAS_CUPY = True
except ImportError:
    cp = None
    HAS_CUPY = False


def get_array_module(x):
    """
    获取数组对应的模块（NumPy 或 CuPy）

    Args:
        x: 输入数组

    Returns:
        numpy 或 cupy 模块
    """
    if HAS_CUPY and isinstance(x, cp.ndarray):
        return cp
    return np


def to_gpu(array: np.ndarray) -> Any:
    """
    将数组传输到 GPU

    Args:
        array: NumPy 数组

    Returns:
        GPU 数组（CuPy）或原数组

    Examples:
        >>> x_gpu = to_gpu(x)
        >>> y_gpu = x_gpu @ x_gpu.T  # GPU 上计算
    """
    if HAS_CUPY:
        return cp.asarray(array)
    return array


def to_cpu(array: Any) -> np.ndarray:
    """
    将数组传输到 CPU

    Args:
        array: GPU 数组或 NumPy 数组

    Returns:
        NumPy 数组
    """
    if HAS_CUPY and isinstance(array, cp.ndarray):
        return cp.asnumpy(array)
    return np.asarray(array)


def gpu_available() -> bool:
    """检查 GPU 是否可用"""
    if not HAS_CUPY:
        return False
    try:
        cp.cuda.Device(0).compute_capability
        return True
    except:
        return False


def get_gpu_info() -> dict:
    """
    获取 GPU 信息

    Returns:
        GPU 信息字典
    """
    if not gpu_available():
        return {'available': False}

    device = cp.cuda.Device(0)
    mem_info = device.mem_info

    return {
        'available': True,
        'name': cp.cuda.runtime.getDeviceProperties(0)['name'].decode(),
        'compute_capability': device.compute_capability,
        'total_memory': mem_info[1],
        'free_memory': mem_info[0],
        'used_memory': mem_info[1] - mem_info[0]
    }


class GPUArray:
    """
    GPU 数组封装类

    Examples:
        >>> arr = GPUArray.zeros((1000, 1000))
        >>> arr2 = arr @ arr.T
        >>> result = arr2.to_cpu()
    """

    def __init__(self, data: Union[np.ndarray, Any]):
        """
        Args:
            data: 输入数据
        """
        self._data = to_gpu(data)
        self._xp = get_array_module(self._data)

    @classmethod
    def zeros(cls, shape: tuple, dtype=np.float64) -> 'GPUArray':
        """创建零数组"""
        if HAS_CUPY:
            return cls(cp.zeros(shape, dtype=dtype))
        return cls(np.zeros(shape, dtype=dtype))

    @classmethod
    def ones(cls, shape: tuple, dtype=np.float64) -> 'GPUArray':
        """创建全 1 数组"""
        if HAS_CUPY:
            return cls(cp.ones(shape, dtype=dtype))
        return cls(np.ones(shape, dtype=dtype))

    @classmethod
    def random(cls, shape: tuple) -> 'GPUArray':
        """创建随机数组"""
        if HAS_CUPY:
            return cls(cp.random.rand(*shape))
        return cls(np.random.rand(*shape))

    def to_cpu(self) -> np.ndarray:
        """传输到 CPU"""
        return to_cpu(self._data)

    def __add__(self, other):
        if isinstance(other, GPUArray):
            return GPUArray(self._data + other._data)
        return GPUArray(self._data + other)

    def __sub__(self, other):
        if isinstance(other, GPUArray):
            return GPUArray(self._data - other._data)
        return GPUArray(self._data - other)

    def __mul__(self, other):
        if isinstance(other, GPUArray):
            return GPUArray(self._data * other._data)
        return GPUArray(self._data * other)

    def __matmul__(self, other):
        if isinstance(other, GPUArray):
            return GPUArray(self._data @ other._data)
        return GPUArray(self._data @ other)

    def __truediv__(self, other):
        if isinstance(other, GPUArray):
            return GPUArray(self._data / other._data)
        return GPUArray(self._data / other)

    @property
    def T(self):
        return GPUArray(self._data.T)

    @property
    def shape(self):
        return self._data.shape

    @property
    def dtype(self):
        return self._data.dtype

    def sum(self, axis=None):
        return GPUArray(self._xp.sum(self._data, axis=axis))

    def mean(self, axis=None):
        return GPUArray(self._xp.mean(self._data, axis=axis))

    def max(self, axis=None):
        return GPUArray(self._xp.max(self._data, axis=axis))

    def min(self, axis=None):
        return GPUArray(self._xp.min(self._data, axis=axis))


def gpu_matmul(A: np.ndarray, B: np.ndarray) -> np.ndarray:
    """
    GPU 矩阵乘法

    Args:
        A: 矩阵 A
        B: 矩阵 B

    Returns:
        A @ B
    """
    A_gpu = to_gpu(A)
    B_gpu = to_gpu(B)
    C_gpu = A_gpu @ B_gpu
    return to_cpu(C_gpu)


def gpu_svd(A: np.ndarray) -> tuple:
    """
    GPU SVD 分解

    Args:
        A: 输入矩阵

    Returns:
        (U, S, Vh)
    """
    A_gpu = to_gpu(A)
    xp = get_array_module(A_gpu)
    U, S, Vh = xp.linalg.svd(A_gpu)
    return to_cpu(U), to_cpu(S), to_cpu(Vh)


def gpu_fft(x: np.ndarray) -> np.ndarray:
    """
    GPU FFT

    Args:
        x: 输入数组

    Returns:
        FFT 结果
    """
    x_gpu = to_gpu(x)
    xp = get_array_module(x_gpu)
    result = xp.fft.fft(x_gpu)
    return to_cpu(result)


def gpu_fft2(x: np.ndarray) -> np.ndarray:
    """
    GPU 2D FFT

    Args:
        x: 输入数组

    Returns:
        2D FFT 结果
    """
    x_gpu = to_gpu(x)
    xp = get_array_module(x_gpu)
    result = xp.fft.fft2(x_gpu)
    return to_cpu(result)


def gpu_convolve(a: np.ndarray, v: np.ndarray, mode: str = 'full') -> np.ndarray:
    """
    GPU 卷积

    Args:
        a: 输入数组
        v: 卷积核
        mode: 'full', 'same', 'valid'

    Returns:
        卷积结果
    """
    a_gpu = to_gpu(a)
    v_gpu = to_gpu(v)
    xp = get_array_module(a_gpu)
    result = xp.convolve(a_gpu, v_gpu, mode=mode)
    return to_cpu(result)


def benchmark_gpu_vs_cpu(func_cpu: Callable, func_gpu: Callable,
                         *args, n_runs: int = 5) -> dict:
    """
    GPU vs CPU 性能对比

    Args:
        func_cpu: CPU 函数
        func_gpu: GPU 函数
        *args: 函数参数
        n_runs: 运行次数

    Returns:
        性能对比结果
    """
    import time

    # CPU 计时
    cpu_times = []
    for _ in range(n_runs):
        start = time.time()
        func_cpu(*args)
        cpu_times.append(time.time() - start)

    # GPU 计时
    gpu_times = []
    if gpu_available():
        for _ in range(n_runs):
            start = time.time()
            func_gpu(*args)
            if HAS_CUPY:
                cp.cuda.Stream.null.synchronize()
            gpu_times.append(time.time() - start)

    return {
        'cpu_mean': np.mean(cpu_times),
        'cpu_std': np.std(cpu_times),
        'gpu_mean': np.mean(gpu_times) if gpu_times else None,
        'gpu_std': np.std(gpu_times) if gpu_times else None,
        'speedup': np.mean(cpu_times) / np.mean(gpu_times) if gpu_times else None
    }
