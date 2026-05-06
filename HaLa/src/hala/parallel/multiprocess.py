"""
HaLa 并行计算 - 多进程

提供多进程并行计算功能。
"""

from typing import Union, Optional, List, Callable, Any, Iterable
import numpy as np
from multiprocessing import Pool, cpu_count, Process, Queue, Manager
from concurrent.futures import ProcessPoolExecutor, as_completed
import time


def parallel_map(func: Callable, iterable: Iterable,
                 n_workers: int = None, chunksize: int = 1) -> List:
    """
    并行 map 操作

    Args:
        func: 要应用的函数
        iterable: 可迭代对象
        n_workers: 工作进程数（默认为 CPU 核心数）
        chunksize: 每个任务的块大小

    Returns:
        结果列表

    Examples:
        >>> def square(x):
        ...     return x ** 2
        >>> results = parallel_map(square, range(100), n_workers=4)
    """
    if n_workers is None:
        n_workers = cpu_count()

    with Pool(n_workers) as pool:
        results = pool.map(func, iterable, chunksize=chunksize)

    return results


def parallel_starmap(func: Callable, iterable: Iterable,
                     n_workers: int = None, chunksize: int = 1) -> List:
    """
    并行 starmap 操作（支持多参数）

    Args:
        func: 要应用的函数
        iterable: 参数元组的可迭代对象
        n_workers: 工作进程数
        chunksize: 每个任务的块大小

    Returns:
        结果列表

    Examples:
        >>> def add(a, b):
        ...     return a + b
        >>> results = parallel_starmap(add, [(1, 2), (3, 4), (5, 6)])
    """
    if n_workers is None:
        n_workers = cpu_count()

    with Pool(n_workers) as pool:
        results = pool.starmap(func, iterable, chunksize=chunksize)

    return results


def parallel_apply_async(func: Callable, args_list: List[tuple],
                         n_workers: int = None,
                         callback: Callable = None) -> List:
    """
    异步并行执行

    Args:
        func: 要应用的函数
        args_list: 参数列表
        n_workers: 工作进程数
        callback: 完成回调函数

    Returns:
        结果列表
    """
    if n_workers is None:
        n_workers = cpu_count()

    results = []

    with Pool(n_workers) as pool:
        async_results = []
        for args in args_list:
            ar = pool.apply_async(func, args, callback=callback)
            async_results.append(ar)

        for ar in async_results:
            results.append(ar.get())

    return results


class ParallelExecutor:
    """
    并行执行器

    Examples:
        >>> executor = ParallelExecutor(n_workers=4)
        >>> futures = [executor.submit(func, arg) for arg in args]
        >>> results = executor.gather(futures)
        >>> executor.shutdown()
    """

    def __init__(self, n_workers: int = None):
        """
        Args:
            n_workers: 工作进程数
        """
        if n_workers is None:
            n_workers = cpu_count()
        self.n_workers = n_workers
        self.executor = ProcessPoolExecutor(max_workers=n_workers)

    def submit(self, func: Callable, *args, **kwargs):
        """提交任务"""
        return self.executor.submit(func, *args, **kwargs)

    def map(self, func: Callable, *iterables, timeout: float = None,
            chunksize: int = 1) -> List:
        """并行 map"""
        return list(self.executor.map(func, *iterables,
                                       timeout=timeout, chunksize=chunksize))

    def gather(self, futures: List, timeout: float = None) -> List:
        """收集结果"""
        results = []
        for future in as_completed(futures, timeout=timeout):
            results.append(future.result())
        return results

    def shutdown(self, wait: bool = True):
        """关闭执行器"""
        self.executor.shutdown(wait=wait)

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc_val, exc_tb):
        self.shutdown()


def parallel_for(func: Callable, n_iterations: int,
                 n_workers: int = None) -> List:
    """
    并行 for 循环

    Args:
        func: 接受索引的函数 func(i)
        n_iterations: 迭代次数
        n_workers: 工作进程数

    Returns:
        结果列表

    Examples:
        >>> def compute(i):
        ...     return i ** 2
        >>> results = parallel_for(compute, 100)
    """
    return parallel_map(func, range(n_iterations), n_workers)


def parallel_reduce(func: Callable, iterable: Iterable,
                    reduce_func: Callable, initial: Any = None,
                    n_workers: int = None) -> Any:
    """
    并行 map-reduce

    Args:
        func: map 函数
        iterable: 可迭代对象
        reduce_func: reduce 函数
        initial: 初始值
        n_workers: 工作进程数

    Returns:
        归约结果

    Examples:
        >>> # 并行求和
        >>> result = parallel_reduce(lambda x: x**2, range(100), lambda a, b: a + b, 0)
    """
    from functools import reduce

    mapped = parallel_map(func, iterable, n_workers)

    if initial is not None:
        return reduce(reduce_func, mapped, initial)
    else:
        return reduce(reduce_func, mapped)


def chunk_array(array: np.ndarray, n_chunks: int) -> List[np.ndarray]:
    """
    将数组分块

    Args:
        array: 输入数组
        n_chunks: 块数

    Returns:
        数组块列表
    """
    return np.array_split(array, n_chunks)


def parallel_array_operation(func: Callable, array: np.ndarray,
                             n_workers: int = None, axis: int = 0) -> np.ndarray:
    """
    并行数组操作

    Args:
        func: 对数组块的操作函数
        array: 输入数组
        n_workers: 工作进程数
        axis: 分割轴

    Returns:
        结果数组

    Examples:
        >>> # 并行计算每行的和
        >>> result = parallel_array_operation(np.sum, large_array, axis=0)
    """
    if n_workers is None:
        n_workers = cpu_count()

    chunks = np.array_split(array, n_workers, axis=axis)
    results = parallel_map(func, chunks, n_workers)

    return np.concatenate(results, axis=axis)


class SharedArray:
    """
    共享内存数组

    Examples:
        >>> shared = SharedArray((1000, 1000), dtype=np.float64)
        >>> # 在多个进程中访问 shared.array
    """

    def __init__(self, shape: tuple, dtype=np.float64):
        """
        Args:
            shape: 数组形状
            dtype: 数据类型
        """
        from multiprocessing import RawArray
        import ctypes

        self.shape = shape
        self.dtype = dtype

        # 映射 numpy dtype 到 ctypes
        dtype_map = {
            np.float64: ctypes.c_double,
            np.float32: ctypes.c_float,
            np.int64: ctypes.c_int64,
            np.int32: ctypes.c_int32,
        }

        c_type = dtype_map.get(dtype, ctypes.c_double)
        size = int(np.prod(shape))

        self._raw_array = RawArray(c_type, size)
        self.array = np.frombuffer(self._raw_array, dtype=dtype).reshape(shape)

    def __getitem__(self, key):
        return self.array[key]

    def __setitem__(self, key, value):
        self.array[key] = value


def get_cpu_count() -> int:
    """获取 CPU 核心数"""
    return cpu_count()


def benchmark_parallel(func: Callable, args: tuple,
                       n_workers_list: List[int] = None,
                       n_runs: int = 3) -> dict:
    """
    并行性能基准测试

    Args:
        func: 要测试的函数
        args: 函数参数
        n_workers_list: 工作进程数列表
        n_runs: 每个配置运行次数

    Returns:
        性能结果字典
    """
    if n_workers_list is None:
        n_workers_list = [1, 2, 4, cpu_count()]

    results = {}

    for n_workers in n_workers_list:
        times = []
        for _ in range(n_runs):
            start = time.time()
            with Pool(n_workers) as pool:
                pool.apply(func, args)
            times.append(time.time() - start)

        results[n_workers] = {
            'mean_time': np.mean(times),
            'std_time': np.std(times),
            'speedup': results.get(1, {}).get('mean_time', times[0]) / np.mean(times)
        }

    return results
