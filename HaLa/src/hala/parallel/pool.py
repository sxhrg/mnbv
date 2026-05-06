"""
HaLa 并行计算 - 进程/线程池

提供统一的进程池和线程池接口，支持任务提交、批量映射、异步回调等。
"""

from typing import Callable, Any, Optional, List, Iterable, Tuple
import threading
import multiprocessing
from concurrent.futures import ThreadPoolExecutor, ProcessPoolExecutor, Future, as_completed
from collections import deque
import time
import os


class PoolResult:
    """异步结果包装器"""

    def __init__(self, future: Future):
        self._future = future

    def get(self, timeout: Optional[float] = None) -> Any:
        return self._future.result(timeout=timeout)

    def ready(self) -> bool:
        return self._future.done()

    def successful(self) -> bool:
        if not self._future.done():
            return False
        try:
            self._future.result()
            return True
        except Exception:
            return False

    def wait(self, timeout: Optional[float] = None):
        self._future.result(timeout=timeout)


class UnifiedPool:
    """
    统一进程/线程池

    提供一致的接口来管理进程池和线程池，支持任务提交、映射、
    异步回调、批量操作等。

    Args:
        n_workers: 工作者数量，None 表示 CPU 核心数
        backend: 'process' 或 'thread'

    Examples:
        >>> with UnifiedPool(4, backend='process') as pool:
        ...     results = pool.map(lambda x: x**2, range(100))
        >>> pool = UnifiedPool(8, backend='thread')
        >>> futures = [pool.submit(func, arg) for arg in args]
        >>> pool.shutdown()
    """

    def __init__(self, n_workers: Optional[int] = None,
                 backend: str = 'process'):
        if n_workers is None:
            n_workers = os.cpu_count() or 4
        self.n_workers = n_workers
        self.backend = backend
        self._closed = False

        if backend == 'process':
            self._executor = ProcessPoolExecutor(max_workers=n_workers)
        elif backend == 'thread':
            self._executor = ThreadPoolExecutor(max_workers=n_workers)
        else:
            raise ValueError(f"未知后端: {backend}，可选 'process' 或 'thread'")

    def submit(self, fn: Callable, *args, **kwargs) -> PoolResult:
        """提交单个任务"""
        if self._closed:
            raise RuntimeError("池已关闭")
        future = self._executor.submit(fn, *args, **kwargs)
        return PoolResult(future)

    def map(self, fn: Callable, iterable: Iterable,
            chunksize: int = 1, timeout: Optional[float] = None) -> List[Any]:
        """映射函数到可迭代对象，返回有序结果"""
        if self._closed:
            raise RuntimeError("池已关闭")
        return list(self._executor.map(fn, iterable,
                                       chunksize=chunksize, timeout=timeout))

    def starmap(self, fn: Callable, iterable: Iterable[Tuple],
                chunksize: int = 1) -> List[Any]:
        """星号映射 - 解包参数元组"""
        def _wrapper(args):
            return fn(*args)
        return self.map(_wrapper, iterable, chunksize=chunksize)

    def imap(self, fn: Callable, iterable: Iterable) -> 'PoolIterator':
        """惰性映射，返回迭代器"""
        futures = [self._executor.submit(fn, item) for item in iterable]
        return PoolIterator(futures, ordered=True)

    def imap_unordered(self, fn: Callable, iterable: Iterable) -> 'PoolIterator':
        """无序惰性映射，先完成先返回"""
        futures = [self._executor.submit(fn, item) for item in iterable]
        return PoolIterator(futures, ordered=False)

    def apply(self, fn: Callable, args: tuple = (), kwargs: dict = None) -> Any:
        """同步执行单个任务"""
        if kwargs is None:
            kwargs = {}
        return self._executor.submit(fn, *args, **kwargs).result()

    def apply_async(self, fn: Callable, args: tuple = (),
                    kwargs: dict = None,
                    callback: Optional[Callable] = None,
                    error_callback: Optional[Callable] = None) -> PoolResult:
        """异步执行单个任务，支持回调"""
        if kwargs is None:
            kwargs = {}
        future = self._executor.submit(fn, *args, **kwargs)
        if callback or error_callback:
            def _done(f):
                try:
                    result = f.result()
                    if callback:
                        callback(result)
                except Exception as e:
                    if error_callback:
                        error_callback(e)
            future.add_done_callback(_done)
        return PoolResult(future)

    def batch_submit(self, tasks: List[Tuple[Callable, tuple]]) -> List[PoolResult]:
        """批量提交任务"""
        return [self.submit(fn, *args) for fn, args in tasks]

    def map_reduce(self, map_fn: Callable, reduce_fn: Callable,
                   iterable: Iterable, initial: Any = None) -> Any:
        """MapReduce 模式"""
        mapped = self.map(map_fn, iterable)
        if initial is not None:
            result = initial
            for item in mapped:
                result = reduce_fn(result, item)
            return result
        else:
            from functools import reduce
            return reduce(reduce_fn, mapped)

    def shutdown(self, wait: bool = True):
        """关闭池"""
        self._closed = True
        self._executor.shutdown(wait=wait)

    def __enter__(self):
        return self

    def __exit__(self, *args):
        self.shutdown(wait=True)


class PoolIterator:
    """池结果迭代器"""

    def __init__(self, futures: List[Future], ordered: bool = True):
        self._futures = futures
        self._ordered = ordered

    def __iter__(self):
        if self._ordered:
            for f in self._futures:
                yield f.result()
        else:
            for f in as_completed(self._futures):
                yield f.result()

    def __len__(self):
        return len(self._futures)


class AdaptivePool:
    """
    自适应池 - 根据任务特性自动选择进程池或线程池

    CPU 密集型任务使用进程池，I/O 密集型任务使用线程池。
    如果函数不可序列化（如 lambda），自动回退到线程池。

    Examples:
        >>> pool = AdaptivePool()
        >>> results = pool.map(cpu_bound_func, data)
        >>> pool.shutdown()
    """

    def __init__(self, n_workers: Optional[int] = None):
        if n_workers is None:
            n_workers = os.cpu_count() or 4
        self.n_workers = n_workers
        self._process_pool = None
        self._thread_pool = None

    def _get_process_pool(self) -> UnifiedPool:
        if self._process_pool is None:
            self._process_pool = UnifiedPool(self.n_workers, backend='process')
        return self._process_pool

    def _get_thread_pool(self) -> UnifiedPool:
        if self._thread_pool is None:
            self._thread_pool = UnifiedPool(self.n_workers * 2, backend='thread')
        return self._thread_pool

    def map(self, fn: Callable, iterable: Iterable,
            backend: Optional[str] = None, **kwargs) -> List[Any]:
        """映射函数，可指定或自动选择后端"""
        if backend == 'thread':
            return self._get_thread_pool().map(fn, iterable, **kwargs)
        elif backend == 'process':
            return self._get_process_pool().map(fn, iterable, **kwargs)
        else:
            try:
                return self._get_process_pool().map(fn, iterable, **kwargs)
            except Exception:
                return self._get_thread_pool().map(fn, iterable, **kwargs)

    def submit(self, fn: Callable, *args,
               backend: Optional[str] = None, **kwargs) -> PoolResult:
        if backend == 'thread':
            return self._get_thread_pool().submit(fn, *args, **kwargs)
        else:
            try:
                return self._get_process_pool().submit(fn, *args, **kwargs)
            except Exception:
                return self._get_thread_pool().submit(fn, *args, **kwargs)

    def shutdown(self):
        if self._process_pool:
            self._process_pool.shutdown()
        if self._thread_pool:
            self._thread_pool.shutdown()

    def __enter__(self):
        return self

    def __exit__(self, *args):
        self.shutdown()


class WorkerPool:
    """
    持久工作者池 - 工作者保持活跃，通过队列接收任务

    适用于需要频繁提交小任务的场景。

    Args:
        n_workers: 工作者数量
        backend: 'thread' 或 'process'

    Examples:
        >>> with WorkerPool(4) as pool:
        ...     r = pool.submit(my_func, arg1)
        ...     print(r.get())
    """

    def __init__(self, n_workers: int = 4, backend: str = 'thread'):
        self.n_workers = n_workers
        self.backend = backend
        self._lock = threading.Lock()
        self._condition = threading.Condition(self._lock)
        self._task_queue = deque()
        self._result_map = {}
        self._workers = []
        self._running = False
        self._counter = 0

    def start(self):
        self._running = True
        for _ in range(self.n_workers):
            w = threading.Thread(target=self._loop, daemon=True)
            w.start()
            self._workers.append(w)

    def _loop(self):
        while self._running:
            task = None
            with self._condition:
                while self._running and not self._task_queue:
                    self._condition.wait(timeout=0.1)
                if self._task_queue:
                    task = self._task_queue.popleft()
            if task:
                tid, fn, args, kwargs = task
                try:
                    result = fn(*args, **kwargs)
                    with self._lock:
                        self._result_map[tid] = ('ok', result)
                except Exception as e:
                    with self._lock:
                        self._result_map[tid] = ('error', e)

    def submit(self, fn: Callable, *args, **kwargs) -> 'WorkerResult':
        with self._condition:
            self._counter += 1
            tid = self._counter
            self._task_queue.append((tid, fn, args, kwargs))
            self._condition.notify()
        return WorkerResult(self, tid)

    def _get_result(self, tid: int, timeout: Optional[float] = None) -> Any:
        start = time.time()
        while True:
            with self._lock:
                if tid in self._result_map:
                    status, val = self._result_map.pop(tid)
                    if status == 'ok':
                        return val
                    raise val
            if timeout and time.time() - start > timeout:
                raise TimeoutError(f"任务 {tid} 超时")
            time.sleep(0.001)

    def stop(self, wait: bool = True):
        self._running = False
        with self._condition:
            self._condition.notify_all()
        if wait:
            for w in self._workers:
                w.join(timeout=5)
        self._workers.clear()

    def __enter__(self):
        self.start()
        return self

    def __exit__(self, *args):
        self.stop()


class WorkerResult:
    """工作者池结果"""

    def __init__(self, pool: WorkerPool, tid: int):
        self._pool = pool
        self._tid = tid

    def get(self, timeout: Optional[float] = None) -> Any:
        return self._pool._get_result(self._tid, timeout=timeout)


def create_pool(n_workers: Optional[int] = None,
                backend: str = 'auto') -> UnifiedPool:
    """
    创建池的便捷函数

    Args:
        n_workers: 工作者数量
        backend: 'process', 'thread', 'auto'
    """
    if backend == 'auto':
        backend = 'process'
    return UnifiedPool(n_workers=n_workers, backend=backend)


def parallel_pipeline(stages: List[Tuple[Callable, int]],
                      data: Iterable) -> List[Any]:
    """
    并行流水线 - 多阶段并行处理

    Args:
        stages: [(处理函数, 并行度), ...] 列表
        data: 输入数据

    Examples:
        >>> stages = [(preprocess, 4), (transform, 8), (postprocess, 2)]
        >>> results = parallel_pipeline(stages, raw_data)
    """
    current = list(data)
    for fn, n_workers in stages:
        with UnifiedPool(n_workers, backend='thread') as pool:
            current = pool.map(fn, current)
    return current


def parallel_batch(fn: Callable, data: List[Any],
                   batch_size: int = 32,
                   n_workers: Optional[int] = None,
                   backend: str = 'process') -> List[Any]:
    """
    分批并行处理

    Args:
        fn: 处理函数（接收一个批次列表）
        data: 输入数据列表
        batch_size: 批次大小
        n_workers: 工作者数量
        backend: 后端类型
    """
    batches = [data[i:i + batch_size] for i in range(0, len(data), batch_size)]
    with UnifiedPool(n_workers, backend=backend) as pool:
        batch_results = pool.map(fn, batches)
    results = []
    for batch in batch_results:
        if isinstance(batch, (list, tuple)):
            results.extend(batch)
        else:
            results.append(batch)
    return results
