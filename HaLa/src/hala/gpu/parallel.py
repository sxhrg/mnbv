"""
多 GPU 并行计算

提供多 GPU 环境下的数据并行和任务并行支持，包括数据分片、
跨设备通信、并行 map/reduce 等功能。

主要功能:
    - DataParallel: 数据并行管理器
    - scatter / gather: 数据分发与收集
    - parallel_map: 并行映射
    - all_reduce: 跨设备归约

使用示例:
    >>> from hala.gpu.parallel import DataParallel, scatter, gather
    >>> dp = DataParallel(device_ids=[0, 1])
    >>> chunks = dp.scatter(large_array)
    >>> results = dp.parallel_map(my_func, chunks)
    >>> output = dp.gather(results)
"""

from typing import Optional, List, Callable, Any, Tuple
from concurrent.futures import ThreadPoolExecutor
import threading
import numpy as np

from .backend import get_backend, GPUBackend, CUPY_AVAILABLE, CuPyBackend, NumpyFallback
from .array import GPUArray

try:
    import cupy as cp
    from cupy import cuda
except ImportError:
    cp = None
    cuda = None


class DataParallel:
    """
    数据并行管理器。

    将数据分片到多个 GPU 上并行处理，然后收集结果。

    参数:
        device_ids: GPU 设备 ID 列表，默认使用所有可用 GPU
        primary_device: 主设备 ID，默认为列表中第一个

    使用示例:
        >>> dp = DataParallel(device_ids=[0, 1])
        >>> chunks = dp.scatter(data, dim=0)
        >>> results = dp.parallel_map(process_fn, chunks)
        >>> output = dp.gather(results, dim=0)
    """

    def __init__(self, device_ids: Optional[List[int]] = None, primary_device: int = 0):
        if not CUPY_AVAILABLE:
            self._device_ids = [0]
            self._backends = [NumpyFallback()]
            self._primary = 0
            return

        if device_ids is None:
            try:
                n_devices = cp.cuda.runtime.getDeviceCount()
                device_ids = list(range(n_devices))
            except Exception:
                device_ids = [0]

        self._device_ids = device_ids
        self._primary = primary_device if primary_device in device_ids else device_ids[0]
        self._backends = []
        for did in device_ids:
            try:
                self._backends.append(CuPyBackend(device_id=did))
            except Exception:
                self._backends.append(NumpyFallback())

    @property
    def device_ids(self) -> List[int]:
        """设备 ID 列表"""
        return self._device_ids.copy()

    @property
    def num_devices(self) -> int:
        """设备数量"""
        return len(self._device_ids)

    @property
    def primary_backend(self) -> GPUBackend:
        """主设备后端"""
        idx = self._device_ids.index(self._primary)
        return self._backends[idx]

    def scatter(self, data: GPUArray, dim: int = 0) -> List[GPUArray]:
        """
        将数据沿指定维度分片到各设备。

        参数:
            data: 输入数据
            dim: 分片维度

        返回:
            list: 各设备上的数据分片
        """
        if isinstance(data, GPUArray):
            np_data = data.to_cpu()
        else:
            np_data = np.asarray(data)

        n = len(self._device_ids)
        chunks = np.array_split(np_data, n, axis=dim)
        result = []
        for chunk, backend in zip(chunks, self._backends):
            result.append(GPUArray(chunk, backend=backend))
        return result

    def gather(self, chunks: List[GPUArray], dim: int = 0) -> GPUArray:
        """
        从各设备收集数据并拼接。

        参数:
            chunks: 各设备上的数据分片
            dim: 拼接维度

        返回:
            GPUArray: 拼接后的数据（在主设备上）
        """
        np_chunks = [c.to_cpu() for c in chunks]
        combined = np.concatenate(np_chunks, axis=dim)
        return GPUArray(combined, backend=self.primary_backend)

    def parallel_map(self, func: Callable, chunks: List[GPUArray]) -> List[GPUArray]:
        """
        在各设备上并行执行函数。

        参数:
            func: 处理函数，接受 GPUArray 返回 GPUArray
            chunks: 各设备上的数据分片

        返回:
            list: 各设备上的处理结果
        """
        if len(chunks) == 1:
            return [func(chunks[0])]

        results = [None] * len(chunks)
        errors = []

        def _worker(idx, chunk):
            try:
                results[idx] = func(chunk)
            except Exception as e:
                errors.append((idx, e))

        threads = []
        for i, chunk in enumerate(chunks):
            t = threading.Thread(target=_worker, args=(i, chunk))
            threads.append(t)
            t.start()

        for t in threads:
            t.join()

        if errors:
            idx, err = errors[0]
            raise RuntimeError(f"设备 {self._device_ids[idx]} 上执行失败: {err}")

        return results

    def parallel_apply(self, func: Callable, data: GPUArray, dim: int = 0) -> GPUArray:
        """
        分片 -> 并行处理 -> 收集 的一站式接口。

        参数:
            func: 处理函数
            data: 输入数据
            dim: 分片/拼接维度

        返回:
            GPUArray: 处理后的完整数据
        """
        chunks = self.scatter(data, dim=dim)
        results = self.parallel_map(func, chunks)
        return self.gather(results, dim=dim)


# ============================================================
# 便捷函数
# ============================================================

def scatter(data: GPUArray, device_ids: Optional[List[int]] = None, dim: int = 0) -> List[GPUArray]:
    """
    将数据分发到多个设备。

    参数:
        data: 输入数据
        device_ids: 目标设备列表
        dim: 分片维度

    返回:
        list: 各设备上的数据分片
    """
    dp = DataParallel(device_ids=device_ids)
    return dp.scatter(data, dim=dim)


def gather(chunks: List[GPUArray], dim: int = 0, target_device: int = 0) -> GPUArray:
    """
    从多个设备收集数据。

    参数:
        chunks: 各设备上的数据分片
        dim: 拼接维度
        target_device: 目标设备

    返回:
        GPUArray: 拼接后的数据
    """
    dp = DataParallel(device_ids=[target_device])
    return dp.gather(chunks, dim=dim)


def parallel_map(func: Callable, data: GPUArray,
                 device_ids: Optional[List[int]] = None, dim: int = 0) -> GPUArray:
    """
    数据并行映射的快捷函数。

    参数:
        func: 处理函数
        data: 输入数据
        device_ids: 设备列表
        dim: 分片维度

    返回:
        GPUArray: 处理后的完整数据
    """
    dp = DataParallel(device_ids=device_ids)
    return dp.parallel_apply(func, data, dim=dim)


def all_reduce(chunks: List[GPUArray], op: str = "sum") -> GPUArray:
    """
    跨设备归约操作。

    参数:
        chunks: 各设备上的数据
        op: 归约操作 ("sum", "mean", "max", "min")

    返回:
        GPUArray: 归约结果
    """
    if not chunks:
        raise ValueError("chunks 不能为空")

    np_chunks = [c.to_cpu() for c in chunks]
    stacked = np.stack(np_chunks, axis=0)

    if op == "sum":
        result = np.sum(stacked, axis=0)
    elif op == "mean":
        result = np.mean(stacked, axis=0)
    elif op == "max":
        result = np.max(stacked, axis=0)
    elif op == "min":
        result = np.min(stacked, axis=0)
    else:
        raise ValueError(f"不支持的归约操作: {op}")

    backend = chunks[0].backend
    return GPUArray(result, backend=backend)


def broadcast(data: GPUArray, device_ids: Optional[List[int]] = None) -> List[GPUArray]:
    """
    将数据广播到多个设备（每个设备获得完整副本）。

    参数:
        data: 输入数据
        device_ids: 目标设备列表

    返回:
        list: 各设备上的数据副本
    """
    if not CUPY_AVAILABLE:
        return [GPUArray(data.to_cpu().copy())]

    if device_ids is None:
        try:
            n = cp.cuda.runtime.getDeviceCount()
            device_ids = list(range(n))
        except Exception:
            device_ids = [0]

    np_data = data.to_cpu()
    result = []
    for did in device_ids:
        try:
            backend = CuPyBackend(device_id=did)
        except Exception:
            backend = NumpyFallback()
        result.append(GPUArray(np_data.copy(), backend=backend))
    return result
