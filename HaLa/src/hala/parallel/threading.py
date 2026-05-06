"""
HaLa 并行计算 - 多线程

提供多线程并行计算功能。
"""

from typing import Union, Optional, List, Callable, Any, Iterable
import numpy as np
from concurrent.futures import ThreadPoolExecutor, as_completed
from threading import Thread, Lock, Event, Semaphore, Barrier
from queue import Queue, Empty
import time


def threaded_map(func: Callable, iterable: Iterable,
                 n_workers: int = None) -> List:
    """
    多线程 map 操作

    Args:
        func: 要应用的函数
        iterable: 可迭代对象
        n_workers: 工作线程数

    Returns:
        结果列表

    Examples:
        >>> def fetch_url(url):
        ...     # I/O 密集型操作
        ...     return requests.get(url).text
        >>> results = threaded_map(fetch_url, urls, n_workers=10)
    """
    if n_workers is None:
        n_workers = 4

    with ThreadPoolExecutor(max_workers=n_workers) as executor:
        results = list(executor.map(func, iterable))

    return results


def threaded_apply(func: Callable, args_list: List[tuple],
                   n_workers: int = None) -> List:
    """
    多线程应用函数

    Args:
        func: 要应用的函数
        args_list: 参数列表
        n_workers: 工作线程数

    Returns:
        结果列表
    """
    if n_workers is None:
        n_workers = 4

    results = [None] * len(args_list)

    with ThreadPoolExecutor(max_workers=n_workers) as executor:
        futures = {executor.submit(func, *args): i
                   for i, args in enumerate(args_list)}

        for future in as_completed(futures):
            idx = futures[future]
            results[idx] = future.result()

    return results


class ThreadPool:
    """
    线程池

    Examples:
        >>> pool = ThreadPool(n_workers=4)
        >>> pool.submit(func, arg1, arg2)
        >>> pool.wait()
        >>> pool.shutdown()
    """

    def __init__(self, n_workers: int = 4):
        """
        Args:
            n_workers: 工作线程数
        """
        self.n_workers = n_workers
        self.executor = ThreadPoolExecutor(max_workers=n_workers)
        self.futures = []

    def submit(self, func: Callable, *args, **kwargs):
        """提交任务"""
        future = self.executor.submit(func, *args, **kwargs)
        self.futures.append(future)
        return future

    def map(self, func: Callable, iterable: Iterable) -> List:
        """并行 map"""
        return list(self.executor.map(func, iterable))

    def wait(self, timeout: float = None) -> List:
        """等待所有任务完成"""
        results = []
        for future in as_completed(self.futures, timeout=timeout):
            results.append(future.result())
        return results

    def shutdown(self, wait: bool = True):
        """关闭线程池"""
        self.executor.shutdown(wait=wait)

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc_val, exc_tb):
        self.shutdown()


class WorkerThread(Thread):
    """
    工作线程

    Examples:
        >>> def task(data):
        ...     return data * 2
        >>> worker = WorkerThread(task)
        >>> worker.start()
        >>> worker.put_task(10)
        >>> result = worker.get_result()
        >>> worker.stop()
    """

    def __init__(self, func: Callable):
        """
        Args:
            func: 工作函数
        """
        super().__init__(daemon=True)
        self.func = func
        self.task_queue = Queue()
        self.result_queue = Queue()
        self._stop_event = Event()

    def run(self):
        """线程主循环"""
        while not self._stop_event.is_set():
            try:
                task = self.task_queue.get(timeout=0.1)
                result = self.func(task)
                self.result_queue.put(result)
            except Empty:
                continue

    def put_task(self, task: Any):
        """提交任务"""
        self.task_queue.put(task)

    def get_result(self, timeout: float = None) -> Any:
        """获取结果"""
        return self.result_queue.get(timeout=timeout)

    def stop(self):
        """停止线程"""
        self._stop_event.set()


class ProducerConsumer:
    """
    生产者-消费者模式

    Examples:
        >>> pc = ProducerConsumer(consumer_func, n_consumers=4)
        >>> pc.start()
        >>> for item in data:
        ...     pc.produce(item)
        >>> pc.stop()
        >>> results = pc.get_results()
    """

    def __init__(self, consumer_func: Callable, n_consumers: int = 4,
                 queue_size: int = 0):
        """
        Args:
            consumer_func: 消费者函数
            n_consumers: 消费者数量
            queue_size: 队列大小（0 表示无限）
        """
        self.consumer_func = consumer_func
        self.n_consumers = n_consumers
        self.task_queue = Queue(maxsize=queue_size)
        self.result_queue = Queue()
        self._stop_event = Event()
        self.consumers = []

    def _consumer_loop(self):
        """消费者循环"""
        while not self._stop_event.is_set():
            try:
                task = self.task_queue.get(timeout=0.1)
                if task is None:  # 毒丸
                    break
                result = self.consumer_func(task)
                self.result_queue.put(result)
            except Empty:
                continue

    def start(self):
        """启动消费者"""
        for _ in range(self.n_consumers):
            t = Thread(target=self._consumer_loop, daemon=True)
            t.start()
            self.consumers.append(t)

    def produce(self, item: Any):
        """生产数据"""
        self.task_queue.put(item)

    def stop(self, wait: bool = True):
        """停止"""
        # 发送毒丸
        for _ in range(self.n_consumers):
            self.task_queue.put(None)

        self._stop_event.set()

        if wait:
            for t in self.consumers:
                t.join()

    def get_results(self) -> List:
        """获取所有结果"""
        results = []
        while not self.result_queue.empty():
            results.append(self.result_queue.get())
        return results


class ThreadSafeCounter:
    """线程安全计数器"""

    def __init__(self, initial: int = 0):
        self._value = initial
        self._lock = Lock()

    def increment(self, amount: int = 1) -> int:
        with self._lock:
            self._value += amount
            return self._value

    def decrement(self, amount: int = 1) -> int:
        with self._lock:
            self._value -= amount
            return self._value

    @property
    def value(self) -> int:
        with self._lock:
            return self._value


class ThreadSafeList:
    """线程安全列表"""

    def __init__(self):
        self._list = []
        self._lock = Lock()

    def append(self, item: Any):
        with self._lock:
            self._list.append(item)

    def extend(self, items: Iterable):
        with self._lock:
            self._list.extend(items)

    def pop(self, index: int = -1) -> Any:
        with self._lock:
            return self._list.pop(index)

    def __len__(self) -> int:
        with self._lock:
            return len(self._list)

    def __getitem__(self, key):
        with self._lock:
            return self._list[key]

    def to_list(self) -> List:
        with self._lock:
            return self._list.copy()


def run_in_thread(func: Callable) -> Callable:
    """
    装饰器：在新线程中运行函数

    Examples:
        >>> @run_in_thread
        ... def long_running_task():
        ...     time.sleep(10)
        >>> thread = long_running_task()  # 立即返回线程对象
    """
    def wrapper(*args, **kwargs):
        thread = Thread(target=func, args=args, kwargs=kwargs)
        thread.start()
        return thread
    return wrapper


def parallel_io(funcs: List[Callable], timeout: float = None) -> List:
    """
    并行执行 I/O 操作

    Args:
        funcs: 函数列表（无参数）
        timeout: 超时时间

    Returns:
        结果列表
    """
    with ThreadPoolExecutor(max_workers=len(funcs)) as executor:
        futures = [executor.submit(f) for f in funcs]
        results = []
        for future in as_completed(futures, timeout=timeout):
            results.append(future.result())
    return results
