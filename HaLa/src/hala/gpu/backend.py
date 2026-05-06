"""
GPU 后端抽象层

提供统一的 GPU 计算后端接口，支持 CuPy 加速和 NumPy 回退。
当系统安装了 CuPy 时自动使用 GPU 加速，否则透明回退到 NumPy，
用户代码无需任何修改。

主要组件:
    - GPUBackend: 抽象基类，定义后端接口
    - CuPyBackend: CuPy GPU 后端实现
    - NumpyFallback: NumPy CPU 回退实现
    - DeviceManager: 设备管理器，处理多 GPU 选择
    - MemoryPool: 显存池化管理
    - get_backend: 获取当前活跃后端

使用示例:
    >>> from hala.gpu.backend import get_backend
    >>> backend = get_backend()
    >>> x = backend.array([1, 2, 3])
    >>> print(backend.device_name)
"""

from abc import ABC, abstractmethod
import warnings
import threading
from typing import Optional, Tuple, List, Dict, Any, Union
from contextlib import contextmanager

import numpy as np

# 尝试导入 CuPy
try:
    import cupy as cp
    from cupy import cuda
    CUPY_AVAILABLE = True
except ImportError:
    cp = None
    cuda = None
    CUPY_AVAILABLE = False


# ============================================================
# 抽象基类
# ============================================================

class GPUBackend(ABC):
    """
    GPU 后端抽象基类。

    定义了所有后端必须实现的接口，包括数组创建、内存管理、
    设备信息查询等。子类需要实现所有抽象方法。

    属性:
        name (str): 后端名称
        is_gpu (bool): 是否为 GPU 后端
    """

    @property
    @abstractmethod
    def name(self) -> str:
        """后端名称"""
        pass

    @property
    @abstractmethod
    def is_gpu(self) -> bool:
        """是否为 GPU 后端"""
        pass

    @property
    @abstractmethod
    def xp(self):
        """
        返回底层数组库模块。

        返回:
            CuPy 模块或 NumPy 模块
        """
        pass

    @property
    @abstractmethod
    def device_name(self) -> str:
        """
        当前设备名称。

        返回:
            str: 设备名称，如 'NVIDIA GeForce RTX 3090' 或 'CPU'
        """
        pass

    @abstractmethod
    def array(self, data, dtype=None) -> Any:
        """
        创建数组。

        参数:
            data: 输入数据（列表、元组或 numpy 数组）
            dtype: 数据类型

        返回:
            后端对应的数组对象
        """
        pass

    @abstractmethod
    def zeros(self, shape, dtype=np.float32) -> Any:
        """
        创建全零数组。

        参数:
            shape: 数组形状
            dtype: 数据类型，默认 float32

        返回:
            全零数组
        """
        pass

    @abstractmethod
    def ones(self, shape, dtype=np.float32) -> Any:
        """
        创建全一数组。

        参数:
            shape: 数组形状
            dtype: 数据类型，默认 float32

        返回:
            全一数组
        """
        pass

    @abstractmethod
    def empty(self, shape, dtype=np.float32) -> Any:
        """
        创建未初始化数组。

        参数:
            shape: 数组形状
            dtype: 数据类型，默认 float32

        返回:
            未初始化数组
        """
        pass

    @abstractmethod
    def eye(self, n: int, m: Optional[int] = None, dtype=np.float32) -> Any:
        """
        创建单位矩阵。

        参数:
            n: 行数
            m: 列数，默认等于 n
            dtype: 数据类型，默认 float32

        返回:
            单位矩阵
        """
        pass

    @abstractmethod
    def arange(self, *args, **kwargs) -> Any:
        """
        创建等差数组。

        参数:
            *args: 与 numpy.arange 相同
            **kwargs: 与 numpy.arange 相同

        返回:
            等差数组
        """
        pass

    @abstractmethod
    def linspace(self, start, stop, num=50, dtype=None) -> Any:
        """
        创建等间距数组。

        参数:
            start: 起始值
            stop: 终止值
            num: 元素个数，默认 50
            dtype: 数据类型

        返回:
            等间距数组
        """
        pass

    @abstractmethod
    def random_rand(self, *shape) -> Any:
        """
        创建 [0, 1) 均匀分布随机数组。

        参数:
            *shape: 数组形状

        返回:
            随机数组
        """
        pass

    @abstractmethod
    def random_randn(self, *shape) -> Any:
        """
        创建标准正态分布随机数组。

        参数:
            *shape: 数组形状

        返回:
            随机数组
        """
        pass

    @abstractmethod
    def to_cpu(self, array) -> np.ndarray:
        """
        将数组传输到 CPU（转为 numpy 数组）。

        参数:
            array: GPU 或 CPU 数组

        返回:
            numpy.ndarray
        """
        pass

    @abstractmethod
    def to_gpu(self, array) -> Any:
        """
        将数组传输到 GPU。

        参数:
            array: numpy 数组或 GPU 数组

        返回:
            GPU 数组（或在 CPU 模式下返回 numpy 数组）
        """
        pass

    @abstractmethod
    def synchronize(self):
        """
        同步设备，等待所有 GPU 操作完成。
        在 CPU 模式下为空操作。
        """
        pass

    @abstractmethod
    def get_memory_info(self) -> Dict[str, int]:
        """
        获取设备内存信息。

        返回:
            dict: 包含 'total', 'used', 'free' 键的字典（单位：字节）
        """
        pass


# ============================================================
# CuPy GPU 后端
# ============================================================

class CuPyBackend(GPUBackend):
    """
    CuPy GPU 后端实现。

    使用 CuPy 库在 NVIDIA GPU 上执行计算。支持多 GPU 设备选择、
    显存池化管理和设备信息查询。

    参数:
        device_id (int): GPU 设备 ID，默认为 0

    使用示例:
        >>> backend = CuPyBackend(device_id=0)
        >>> x = backend.array([1.0, 2.0, 3.0])
        >>> print(backend.device_name)
    """

    def __init__(self, device_id: int = 0):
        if not CUPY_AVAILABLE:
            raise RuntimeError(
                "CuPy 未安装，无法使用 GPU 后端。"
                "请安装 CuPy: pip install cupy-cuda12x"
            )
        self._device_id = device_id
        self._device = cp.cuda.Device(device_id)
        self._device.use()

    @property
    def name(self) -> str:
        return "cupy"

    @property
    def is_gpu(self) -> bool:
        return True

    @property
    def xp(self):
        """返回 CuPy 模块"""
        return cp

    @property
    def device_id(self) -> int:
        """当前 GPU 设备 ID"""
        return self._device_id

    @property
    def device_name(self) -> str:
        """GPU 设备名称"""
        props = cp.cuda.runtime.getDeviceProperties(self._device_id)
        return props["name"].decode() if isinstance(props["name"], bytes) else props["name"]

    @property
    def compute_capability(self) -> Tuple[int, int]:
        """
        GPU 计算能力。

        返回:
            tuple: (主版本号, 次版本号)
        """
        props = cp.cuda.runtime.getDeviceProperties(self._device_id)
        return (props["major"], props["minor"])

    @property
    def total_memory(self) -> int:
        """GPU 总显存（字节）"""
        props = cp.cuda.runtime.getDeviceProperties(self._device_id)
        return props["totalGlobalMem"]

    def array(self, data, dtype=None):
        """创建 GPU 数组"""
        with self._device:
            return cp.array(data, dtype=dtype)

    def zeros(self, shape, dtype=np.float32):
        """创建全零 GPU 数组"""
        with self._device:
            return cp.zeros(shape, dtype=dtype)

    def ones(self, shape, dtype=np.float32):
        """创建全一 GPU 数组"""
        with self._device:
            return cp.ones(shape, dtype=dtype)

    def empty(self, shape, dtype=np.float32):
        """创建未初始化 GPU 数组"""
        with self._device:
            return cp.empty(shape, dtype=dtype)

    def eye(self, n: int, m: Optional[int] = None, dtype=np.float32):
        """创建 GPU 单位矩阵"""
        with self._device:
            return cp.eye(n, M=m, dtype=dtype)

    def arange(self, *args, **kwargs):
        """创建 GPU 等差数组"""
        with self._device:
            return cp.arange(*args, **kwargs)

    def linspace(self, start, stop, num=50, dtype=None):
        """创建 GPU 等间距数组"""
        with self._device:
            return cp.linspace(start, stop, num=num, dtype=dtype)

    def random_rand(self, *shape):
        """创建 GPU 均匀分布随机数组"""
        with self._device:
            return cp.random.rand(*shape).astype(cp.float32)

    def random_randn(self, *shape):
        """创建 GPU 正态分布随机数组"""
        with self._device:
            return cp.random.randn(*shape).astype(cp.float32)

    def to_cpu(self, array) -> np.ndarray:
        """将 CuPy 数组传输到 CPU"""
        if isinstance(array, np.ndarray):
            return array
        return cp.asnumpy(array)

    def to_gpu(self, array):
        """将 NumPy 数组传输到 GPU"""
        if isinstance(array, cp.ndarray):
            if array.device.id == self._device_id:
                return array
            with self._device:
                return cp.array(array)
        with self._device:
            return cp.asarray(array)

    def synchronize(self):
        """同步 GPU 设备"""
        self._device.synchronize()

    def get_memory_info(self) -> Dict[str, int]:
        """
        获取 GPU 显存信息。

        返回:
            dict: {"total": 总显存, "used": 已用显存, "free": 可用显存}（字节）
        """
        with self._device:
            free, total = cp.cuda.runtime.memGetInfo()
            return {"total": total, "used": total - free, "free": free}

    def set_memory_pool(self, pool_size: Optional[int] = None):
        """
        设置显存池。

        参数:
            pool_size: 显存池大小（字节），None 表示使用默认池
        """
        mempool = cp.get_default_memory_pool()
        if pool_size is not None:
            mempool.set_limit(size=pool_size)

    def free_memory_pool(self):
        """释放显存池中所有未使用的内存块"""
        mempool = cp.get_default_memory_pool()
        mempool.free_all_blocks()

    def memory_pool_stats(self) -> Dict[str, int]:
        """
        获取显存池统计信息。

        返回:
            dict: {"used_bytes": 已用字节, "total_bytes": 总字节}
        """
        mempool = cp.get_default_memory_pool()
        return {
            "used_bytes": mempool.used_bytes(),
            "total_bytes": mempool.total_bytes(),
        }

    @contextmanager
    def device_context(self, device_id: int):
        """
        临时切换 GPU 设备的上下文管理器。

        参数:
            device_id: 目标设备 ID

        使用示例:
            >>> backend = CuPyBackend(0)
            >>> with backend.device_context(1):
            ...     x = backend.zeros((3, 3))  # 在 GPU 1 上创建
        """
        old_device = self._device_id
        try:
            self._device_id = device_id
            self._device = cp.cuda.Device(device_id)
            self._device.use()
            yield
        finally:
            self._device_id = old_device
            self._device = cp.cuda.Device(old_device)
            self._device.use()


# ============================================================
# NumPy CPU 回退后端
# ============================================================

class NumpyFallback(GPUBackend):
    """
    NumPy CPU 回退后端。

    当系统没有安装 CuPy 或没有可用的 GPU 时，自动使用此后端。
    提供与 CuPyBackend 完全相同的接口，使用户代码无需修改。

    使用示例:
        >>> backend = NumpyFallback()
        >>> x = backend.array([1.0, 2.0, 3.0])
        >>> print(backend.device_name)
        'CPU'
    """

    @property
    def name(self) -> str:
        return "numpy"

    @property
    def is_gpu(self) -> bool:
        return False

    @property
    def xp(self):
        """返回 NumPy 模块"""
        return np

    @property
    def device_name(self) -> str:
        return "CPU"

    def array(self, data, dtype=None) -> np.ndarray:
        return np.array(data, dtype=dtype)

    def zeros(self, shape, dtype=np.float32) -> np.ndarray:
        return np.zeros(shape, dtype=dtype)

    def ones(self, shape, dtype=np.float32) -> np.ndarray:
        return np.ones(shape, dtype=dtype)

    def empty(self, shape, dtype=np.float32) -> np.ndarray:
        return np.empty(shape, dtype=dtype)

    def eye(self, n: int, m: Optional[int] = None, dtype=np.float32) -> np.ndarray:
        return np.eye(n, M=m, dtype=dtype)

    def arange(self, *args, **kwargs) -> np.ndarray:
        return np.arange(*args, **kwargs)

    def linspace(self, start, stop, num=50, dtype=None) -> np.ndarray:
        return np.linspace(start, stop, num=num, dtype=dtype)

    def random_rand(self, *shape) -> np.ndarray:
        return np.random.rand(*shape).astype(np.float32)

    def random_randn(self, *shape) -> np.ndarray:
        return np.random.randn(*shape).astype(np.float32)

    def to_cpu(self, array) -> np.ndarray:
        return np.asarray(array)

    def to_gpu(self, array):
        """CPU 模式下直接返回 numpy 数组"""
        return np.asarray(array)

    def synchronize(self):
        """CPU 模式下无需同步"""
        pass

    def get_memory_info(self) -> Dict[str, int]:
        """
        获取系统内存信息（近似值）。

        返回:
            dict: {"total": 总内存, "used": 已用, "free": 可用}
        """
        try:
            import psutil
            mem = psutil.virtual_memory()
            return {"total": mem.total, "used": mem.used, "free": mem.available}
        except ImportError:
            return {"total": 0, "used": 0, "free": 0}


# ============================================================
# 设备管理器
# ============================================================

class DeviceManager:
    """
    GPU 设备管理器。

    负责检测可用 GPU 设备、选择最优设备、管理多 GPU 环境。
    使用单例模式，全局只有一个实例。

    使用示例:
        >>> dm = DeviceManager()
        >>> print(dm.device_count)
        >>> print(dm.get_device_info(0))
    """

    _instance = None
    _lock = threading.Lock()

    def __new__(cls):
        """单例模式"""
        with cls._lock:
            if cls._instance is None:
                cls._instance = super().__new__(cls)
                cls._instance._initialized = False
            return cls._instance

    def __init__(self):
        if self._initialized:
            return
        self._initialized = True
        self._detect_devices()

    def _detect_devices(self):
        """检测所有可用的 GPU 设备"""
        self._devices = []
        if CUPY_AVAILABLE:
            try:
                count = cp.cuda.runtime.getDeviceCount()
                for i in range(count):
                    props = cp.cuda.runtime.getDeviceProperties(i)
                    name = props["name"]
                    if isinstance(name, bytes):
                        name = name.decode()
                    self._devices.append({
                        "id": i,
                        "name": name,
                        "total_memory": props["totalGlobalMem"],
                        "compute_capability": (props["major"], props["minor"]),
                        "multi_processor_count": props["multiProcessorCount"],
                    })
            except Exception as e:
                warnings.warn(f"检测 GPU 设备时出错: {e}")

    @property
    def device_count(self) -> int:
        """可用 GPU 设备数量"""
        return len(self._devices)

    @property
    def has_gpu(self) -> bool:
        """是否有可用的 GPU"""
        return len(self._devices) > 0

    def get_device_info(self, device_id: int = 0) -> Dict[str, Any]:
        """
        获取指定 GPU 设备的详细信息。

        参数:
            device_id: 设备 ID

        返回:
            dict: 设备信息字典

        异常:
            IndexError: 设备 ID 超出范围
        """
        if device_id >= len(self._devices):
            raise IndexError(
                f"设备 ID {device_id} 超出范围，共 {len(self._devices)} 个设备"
            )
        return self._devices[device_id].copy()

    def get_all_devices(self) -> List[Dict[str, Any]]:
        """
        获取所有 GPU 设备信息。

        返回:
            list: 设备信息字典列表
        """
        return [d.copy() for d in self._devices]

    def select_best_device(self) -> int:
        """
        选择最优 GPU 设备（显存最大的设备）。

        返回:
            int: 最优设备 ID，无 GPU 时返回 -1
        """
        if not self._devices:
            return -1
        return max(self._devices, key=lambda d: d["total_memory"])["id"]

    def select_free_device(self) -> int:
        """
        选择可用显存最多的 GPU 设备。

        返回:
            int: 设备 ID，无 GPU 时返回 -1
        """
        if not self._devices or not CUPY_AVAILABLE:
            return -1
        max_free = -1
        best_id = 0
        for dev in self._devices:
            with cp.cuda.Device(dev["id"]):
                free, _ = cp.cuda.runtime.memGetInfo()
                if free > max_free:
                    max_free = free
                    best_id = dev["id"]
        return best_id


# ============================================================
# 显存池管理
# ============================================================

class MemoryPool:
    """
    GPU 显存池管理器。

    提供显存的分配、释放和池化管理功能，减少频繁的显存分配开销。

    参数:
        device_id (int): GPU 设备 ID
        pool_size (int, optional): 显存池大小限制（字节）

    使用示例:
        >>> pool = MemoryPool(device_id=0)
        >>> pool.set_limit(1 * 1024**3)  # 限制 1GB
        >>> print(pool.stats())
    """

    def __init__(self, device_id: int = 0, pool_size: Optional[int] = None):
        self._device_id = device_id
        if CUPY_AVAILABLE:
            self._mempool = cp.get_default_memory_pool()
            self._pinned_mempool = cp.get_default_pinned_memory_pool()
            if pool_size is not None:
                self._mempool.set_limit(size=pool_size)
        else:
            self._mempool = None
            self._pinned_mempool = None

    def set_limit(self, size: int):
        """
        设置显存池大小限制。

        参数:
            size: 最大显存大小（字节）
        """
        if self._mempool is not None:
            self._mempool.set_limit(size=size)

    def free_all(self):
        """释放显存池中所有未使用的内存块"""
        if self._mempool is not None:
            self._mempool.free_all_blocks()
        if self._pinned_mempool is not None:
            self._pinned_mempool.free_all_blocks()

    def stats(self) -> Dict[str, int]:
        """
        获取显存池统计信息。

        返回:
            dict: {"used_bytes": 已用, "total_bytes": 总量, "free_bytes": 可用}
        """
        if self._mempool is None:
            return {"used_bytes": 0, "total_bytes": 0, "free_bytes": 0}
        used = self._mempool.used_bytes()
        total = self._mempool.total_bytes()
        return {
            "used_bytes": used,
            "total_bytes": total,
            "free_bytes": total - used,
        }

    @contextmanager
    def limit_context(self, size: int):
        """
        临时设置显存池限制的上下文管理器。

        参数:
            size: 临时显存限制（字节）

        使用示例:
            >>> pool = MemoryPool()
            >>> with pool.limit_context(512 * 1024**2):
            ...     # 在此范围内显存限制为 512MB
            ...     pass
        """
        if self._mempool is None:
            yield
            return
        old_limit = self._mempool.get_limit()
        try:
            self._mempool.set_limit(size=size)
            yield
        finally:
            self._mempool.set_limit(size=old_limit)


# ============================================================
# 全局后端管理
# ============================================================

_global_backend: Optional[GPUBackend] = None
_backend_lock = threading.Lock()


def get_backend(device_id: int = 0, force_cpu: bool = False) -> GPUBackend:
    """
    获取当前活跃的 GPU 后端。

    自动检测系统环境，优先使用 CuPy GPU 后端，不可用时回退到 NumPy。

    参数:
        device_id: GPU 设备 ID，默认为 0
        force_cpu: 强制使用 CPU 后端

    返回:
        GPUBackend: 后端实例

    使用示例:
        >>> backend = get_backend()
        >>> x = backend.zeros((3, 3))
        >>> print(f"使用后端: {backend.name}")
    """
    global _global_backend
    with _backend_lock:
        if _global_backend is not None and not force_cpu:
            return _global_backend
        if not force_cpu and CUPY_AVAILABLE:
            try:
                _global_backend = CuPyBackend(device_id=device_id)
                return _global_backend
            except Exception as e:
                warnings.warn(f"无法初始化 CuPy 后端: {e}，回退到 NumPy")
        _global_backend = NumpyFallback()
        return _global_backend


def set_backend(backend: GPUBackend):
    """
    手动设置全局后端。

    参数:
        backend: GPUBackend 实例

    使用示例:
        >>> from hala.gpu.backend import set_backend, NumpyFallback
        >>> set_backend(NumpyFallback())  # 强制使用 CPU
    """
    global _global_backend
    with _backend_lock:
        _global_backend = backend


def reset_backend():
    """
    重置全局后端，下次调用 get_backend() 时重新检测。
    """
    global _global_backend
    with _backend_lock:
        _global_backend = None


def is_gpu_available() -> bool:
    """
    检查 GPU 是否可用。

    返回:
        bool: CuPy 已安装且有可用 GPU 时返回 True

    使用示例:
        >>> if is_gpu_available():
        ...     print("GPU 可用")
        ... else:
        ...     print("使用 CPU 模式")
    """
    if not CUPY_AVAILABLE:
        return False
    try:
        return cp.cuda.runtime.getDeviceCount() > 0
    except Exception:
        return False


def device_count() -> int:
    """
    获取可用 GPU 设备数量。

    返回:
        int: GPU 数量，无 GPU 时返回 0
    """
    if not CUPY_AVAILABLE:
        return 0
    try:
        return cp.cuda.runtime.getDeviceCount()
    except Exception:
        return 0


@contextmanager
def use_device(device_id: int):
    """
    临时切换 GPU 设备的上下文管理器。

    参数:
        device_id: 目标设备 ID

    使用示例:
        >>> with use_device(1):
        ...     x = get_backend().zeros((3, 3))  # 在 GPU 1 上创建
    """
    if not CUPY_AVAILABLE:
        yield
        return
    old_device = cp.cuda.Device().id
    try:
        cp.cuda.Device(device_id).use()
        yield
    finally:
        cp.cuda.Device(old_device).use()


def get_array_module(array):
    """
    根据数组类型返回对应的计算模块。

    参数:
        array: 输入数组

    返回:
        CuPy 或 NumPy 模块

    使用示例:
        >>> x = backend.array([1, 2, 3])
        >>> xp = get_array_module(x)
        >>> y = xp.sum(x)
    """
    if CUPY_AVAILABLE:
        return cp.get_array_module(array)
    return np
