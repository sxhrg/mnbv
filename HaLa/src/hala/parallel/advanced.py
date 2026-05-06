"""
HaLa 高级并行计算

提供任务图、工作窃取调度、分布式计算、并行算法等高级功能。
"""

import numpy as np
from typing import Union, Optional, List, Callable, Any, Dict, Tuple, Set
from collections import deque
from dataclasses import dataclass, field
import threading
import time
import heapq
from concurrent.futures import ThreadPoolExecutor, ProcessPoolExecutor, Future
from multiprocessing import Process, Queue, Pipe, Manager, cpu_count, Value, Array
import ctypes


# ==================== 任务图调度 ====================

@dataclass
class Task:
    """
    任务节点

    表示计算图中的一个任务，可以有依赖关系。
    """
    id: str
    func: Callable
    args: tuple = field(default_factory=tuple)
    kwargs: dict = field(default_factory=dict)
    dependencies: Set[str] = field(default_factory=set)
    priority: int = 0
    result: Any = None
    status: str = 'pending'  # pending, running, completed, failed
    error: Exception = None

    def __lt__(self, other):
        return self.priority > other.priority  # 高优先级在前


class TaskGraph:
    """
    任务图调度器

    支持DAG任务依赖、优先级调度、并行执行。

    Examples:
        >>> graph = TaskGraph()
        >>> graph.add_task('load', load_data)
        >>> graph.add_task('process', process_data, dependencies={'load'})
        >>> graph.add_task('save', save_result, dependencies={'process'})
        >>> results = graph.execute(n_workers=4)
    """

    def __init__(self):
        self.tasks: Dict[str, Task] = {}
        self.results: Dict[str, Any] = {}
        self._lock = threading.Lock()

    def add_task(self, task_id: str, func: Callable,
                 args: tuple = (), kwargs: dict = None,
                 dependencies: Set[str] = None,
                 priority: int = 0) -> 'TaskGraph':
        """添加任务到图中"""
        if kwargs is None:
            kwargs = {}
        if dependencies is None:
            dependencies = set()

        task = Task(
            id=task_id,
            func=func,
            args=args,
            kwargs=kwargs,
            dependencies=dependencies,
            priority=priority
        )
        self.tasks[task_id] = task
        return self

    def _get_ready_tasks(self) -> List[Task]:
        """获取所有可执行的任务（依赖已满足）"""
        ready = []
        for task in self.tasks.values():
            if task.status == 'pending':
                deps_satisfied = all(
                    self.tasks[dep].status == 'completed'
                    for dep in task.dependencies
                )
                if deps_satisfied:
                    ready.append(task)
        return sorted(ready)  # 按优先级排序

    def _execute_task(self, task: Task) -> Any:
        """执行单个任务"""
        # 注入依赖结果到参数中
        resolved_args = []
        for arg in task.args:
            if isinstance(arg, str) and arg.startswith('$'):
                dep_id = arg[1:]
                if dep_id in self.results:
                    resolved_args.append(self.results[dep_id])
                else:
                    resolved_args.append(arg)
            else:
                resolved_args.append(arg)

        resolved_kwargs = {}
        for key, val in task.kwargs.items():
            if isinstance(val, str) and val.startswith('$'):
                dep_id = val[1:]
                if dep_id in self.results:
                    resolved_kwargs[key] = self.results[dep_id]
                else:
                    resolved_kwargs[key] = val
            else:
                resolved_kwargs[key] = val

        return task.func(*resolved_args, **resolved_kwargs)

    def execute(self, n_workers: int = None,
                use_processes: bool = False,
                timeout: float = None) -> Dict[str, Any]:
        """
        执行任务图

        Args:
            n_workers: 并行工作者数量
            use_processes: 使用进程而非线程
            timeout: 超时时间（秒）

        Returns:
            所有任务的结果字典
        """
        if n_workers is None:
            n_workers = cpu_count()

        # 检测循环依赖
        self._check_cycles()

        Executor = ProcessPoolExecutor if use_processes else ThreadPoolExecutor

        start_time = time.time()

        with Executor(max_workers=n_workers) as executor:
            futures: Dict[str, Future] = {}

            while True:
                # 检查超时
                if timeout and (time.time() - start_time) > timeout:
                    raise TimeoutError("Task graph execution timed out")

                # 检查完成的任务
                completed_ids = []
                for task_id, future in list(futures.items()):
                    if future.done():
                        task = self.tasks[task_id]
                        try:
                            result = future.result()
                            task.result = result
                            task.status = 'completed'
                            self.results[task_id] = result
                        except Exception as e:
                            task.status = 'failed'
                            task.error = e
                            raise RuntimeError(f"Task {task_id} failed: {e}")
                        completed_ids.append(task_id)

                for task_id in completed_ids:
                    del futures[task_id]

                # 提交新任务
                ready_tasks = self._get_ready_tasks()
                for task in ready_tasks:
                    if task.id not in futures:
                        task.status = 'running'
                        future = executor.submit(self._execute_task, task)
                        futures[task.id] = future

                # 检查是否全部完成
                all_completed = all(
                    t.status == 'completed' for t in self.tasks.values()
                )
                if all_completed:
                    break

                # 如果没有运行中的任务且有未完成的任务，说明有问题
                if not futures and not all_completed:
                    pending = [t.id for t in self.tasks.values()
                              if t.status == 'pending']
                    raise RuntimeError(
                        f"Deadlock detected. Pending tasks: {pending}"
                    )

                time.sleep(0.001)  # 避免忙等待

        return self.results

    def _check_cycles(self):
        """检测循环依赖"""
        visited = set()
        rec_stack = set()

        def dfs(task_id):
            visited.add(task_id)
            rec_stack.add(task_id)

            for dep in self.tasks[task_id].dependencies:
                if dep not in visited:
                    if dfs(dep):
                        return True
                elif dep in rec_stack:
                    return True

            rec_stack.remove(task_id)
            return False

        for task_id in self.tasks:
            if task_id not in visited:
                if dfs(task_id):
                    raise ValueError("Cycle detected in task graph")

    def visualize(self) -> str:
        """生成任务图的文本可视化"""
        lines = ["Task Graph:"]
        for task in self.tasks.values():
            deps = ", ".join(task.dependencies) if task.dependencies else "none"
            lines.append(f"  {task.id} <- [{deps}] ({task.status})")
        return "\n".join(lines)


# ==================== 工作窃取调度器 ====================

class WorkStealingScheduler:
    """
    工作窃取调度器

    每个工作者有自己的任务队列，空闲时从其他工作者窃取任务。
    适合负载不均衡的场景。

    Examples:
        >>> scheduler = WorkStealingScheduler(n_workers=4)
        >>> for i in range(1000):
        ...     scheduler.submit(compute, i)
        >>> results = scheduler.run()
    """

    def __init__(self, n_workers: int = None):
        if n_workers is None:
            n_workers = cpu_count()

        self.n_workers = n_workers
        self.queues: List[deque] = [deque() for _ in range(n_workers)]
        self.results: List[Any] = []
        self.results_lock = threading.Lock()
        self._task_count = 0
        self._completed = 0
        self._done = threading.Event()
        self._locks = [threading.Lock() for _ in range(n_workers)]

    def submit(self, func: Callable, *args, **kwargs):
        """提交任务"""
        worker_id = self._task_count % self.n_workers
        task = (func, args, kwargs, self._task_count)
        with self._locks[worker_id]:
            self.queues[worker_id].append(task)
        self._task_count += 1

    def _steal_task(self, worker_id: int) -> Optional[tuple]:
        """从其他工作者窃取任务"""
        for i in range(self.n_workers):
            victim = (worker_id + i + 1) % self.n_workers
            with self._locks[victim]:
                if self.queues[victim]:
                    # 从队列尾部窃取（LIFO）
                    return self.queues[victim].pop()
        return None

    def _get_task(self, worker_id: int) -> Optional[tuple]:
        """获取任务（先本地，后窃取）"""
        with self._locks[worker_id]:
            if self.queues[worker_id]:
                return self.queues[worker_id].popleft()

        return self._steal_task(worker_id)

    def _worker(self, worker_id: int):
        """工作者线程"""
        while not self._done.is_set():
            task = self._get_task(worker_id)

            if task is None:
                if self._completed >= self._task_count:
                    break
                time.sleep(0.0001)
                continue

            func, args, kwargs, task_id = task
            try:
                result = func(*args, **kwargs)
                with self.results_lock:
                    self.results.append((task_id, result))
            except Exception as e:
                with self.results_lock:
                    self.results.append((task_id, e))
            finally:
                with self.results_lock:
                    self._completed += 1

    def run(self) -> List[Any]:
        """运行所有任务并返回结果"""
        if self._task_count == 0:
            return []

        threads = []
        for i in range(self.n_workers):
            t = threading.Thread(target=self._worker, args=(i,))
            t.start()
            threads.append(t)

        for t in threads:
            t.join()

        # 按任务ID排序结果
        self.results.sort(key=lambda x: x[0])
        return [r[1] for r in self.results]


# ==================== 并行算法 ====================

def parallel_sort(arr: np.ndarray, n_workers: int = None) -> np.ndarray:
    """
    并行排序（归并排序）

    Args:
        arr: 输入数组
        n_workers: 工作者数量

    Returns:
        排序后的数组
    """
    if n_workers is None:
        n_workers = cpu_count()

    if len(arr) < 1000 or n_workers == 1:
        return np.sort(arr)

    # 分块排序
    chunks = np.array_split(arr, n_workers)

    with ThreadPoolExecutor(max_workers=n_workers) as executor:
        sorted_chunks = list(executor.map(np.sort, chunks))

    # 归并
    result = sorted_chunks[0]
    for chunk in sorted_chunks[1:]:
        result = _merge_sorted(result, chunk)

    return result


def _merge_sorted(a: np.ndarray, b: np.ndarray) -> np.ndarray:
    """合并两个已排序数组"""
    result = np.empty(len(a) + len(b), dtype=a.dtype)
    i = j = k = 0

    while i < len(a) and j < len(b):
        if a[i] <= b[j]:
            result[k] = a[i]
            i += 1
        else:
            result[k] = b[j]
            j += 1
        k += 1

    while i < len(a):
        result[k] = a[i]
        i += 1
        k += 1

    while j < len(b):
        result[k] = b[j]
        j += 1
        k += 1

    return result


def parallel_prefix_sum(arr: np.ndarray, n_workers: int = None) -> np.ndarray:
    """
    并行前缀和（扫描）

    实现 Blelloch 扫描算法的简化版本。

    Args:
        arr: 输入数组
        n_workers: 工作者数量

    Returns:
        前缀和数组
    """
    if n_workers is None:
        n_workers = cpu_count()

    n = len(arr)
    if n < 1000 or n_workers == 1:
        return np.cumsum(arr)

    # 分块计算局部前缀和
    chunk_size = (n + n_workers - 1) // n_workers
    chunks = [arr[i:i+chunk_size] for i in range(0, n, chunk_size)]

    with ThreadPoolExecutor(max_workers=n_workers) as executor:
        local_sums = list(executor.map(np.cumsum, chunks))

    # 计算块的前缀和
    block_sums = np.array([chunk[-1] for chunk in local_sums])
    block_prefix = np.cumsum(block_sums)

    # 调整每个块
    result_chunks = [local_sums[0]]
    for i in range(1, len(local_sums)):
        result_chunks.append(local_sums[i] + block_prefix[i-1])

    return np.concatenate(result_chunks)


def parallel_reduce(arr: np.ndarray, op: Callable[[Any, Any], Any],
                    initial: Any = None, n_workers: int = None) -> Any:
    """
    并行归约

    Args:
        arr: 输入数组
        op: 二元操作符（需满足结合律）
        initial: 初始值
        n_workers: 工作者数量

    Returns:
        归约结果

    Examples:
        >>> parallel_reduce(arr, lambda a, b: a + b)  # 并行求和
        >>> parallel_reduce(arr, lambda a, b: max(a, b))  # 并行求最大值
    """
    if n_workers is None:
        n_workers = cpu_count()

    from functools import reduce as seq_reduce

    if len(arr) < 100 or n_workers == 1:
        if initial is not None:
            return seq_reduce(op, arr, initial)
        return seq_reduce(op, arr)

    chunks = np.array_split(arr, n_workers)

    def reduce_chunk(chunk):
        return seq_reduce(op, chunk)

    with ThreadPoolExecutor(max_workers=n_workers) as executor:
        partial_results = list(executor.map(reduce_chunk, chunks))

    result = seq_reduce(op, partial_results)
    if initial is not None:
        result = op(initial, result)

    return result


def parallel_filter(arr: np.ndarray, predicate: Callable[[Any], bool],
                    n_workers: int = None) -> np.ndarray:
    """
    并行过滤

    Args:
        arr: 输入数组
        predicate: 过滤条件函数
        n_workers: 工作者数量

    Returns:
        满足条件的元素数组
    """
    if n_workers is None:
        n_workers = cpu_count()

    if len(arr) < 1000 or n_workers == 1:
        return arr[np.vectorize(predicate)(arr)]

    chunks = np.array_split(arr, n_workers)

    def filter_chunk(chunk):
        mask = np.vectorize(predicate)(chunk)
        return chunk[mask]

    with ThreadPoolExecutor(max_workers=n_workers) as executor:
        filtered_chunks = list(executor.map(filter_chunk, chunks))

    return np.concatenate([c for c in filtered_chunks if len(c) > 0])


def parallel_unique(arr: np.ndarray, n_workers: int = None) -> np.ndarray:
    """
    并行去重

    Args:
        arr: 输入数组
        n_workers: 工作者数量

    Returns:
        去重后的数组
    """
    if n_workers is None:
        n_workers = cpu_count()

    if len(arr) < 1000 or n_workers == 1:
        return np.unique(arr)

    chunks = np.array_split(arr, n_workers)

    with ThreadPoolExecutor(max_workers=n_workers) as executor:
        unique_chunks = list(executor.map(np.unique, chunks))

    # 合并去重
    combined = np.concatenate(unique_chunks)
    return np.unique(combined)


def parallel_histogram(arr: np.ndarray, bins: int = 10,
                       range: Tuple[float, float] = None,
                       n_workers: int = None) -> Tuple[np.ndarray, np.ndarray]:
    """
    并行直方图

    Args:
        arr: 输入数组
        bins: 箱数
        range: 值范围
        n_workers: 工作者数量

    Returns:
        (计数, 箱边界)
    """
    if n_workers is None:
        n_workers = cpu_count()

    if range is None:
        range = (arr.min(), arr.max())

    if len(arr) < 10000 or n_workers == 1:
        return np.histogram(arr, bins=bins, range=range)

    chunks = np.array_split(arr, n_workers)

    def compute_histogram(chunk):
        hist, _ = np.histogram(chunk, bins=bins, range=range)
        return hist

    with ThreadPoolExecutor(max_workers=n_workers) as executor:
        histograms = list(executor.map(compute_histogram, chunks))

    # 合并直方图
    total_hist = np.sum(histograms, axis=0)
    bin_edges = np.linspace(range[0], range[1], bins + 1)

    return total_hist, bin_edges


# ==================== 分布式计算原语 ====================

class DistributedArray:
    """
    分布式数组

    数据分布在多个进程中，支持并行操作。

    Examples:
        >>> darr = DistributedArray.from_array(large_array, n_partitions=4)
        >>> result = darr.map(lambda x: x ** 2).reduce(np.add)
    """

    def __init__(self, partitions: List[np.ndarray],
                 partition_info: List[Tuple[int, int]]):
        self.partitions = partitions
        self.partition_info = partition_info  # (start_idx, length)
        self.n_partitions = len(partitions)

    @classmethod
    def from_array(cls, arr: np.ndarray, n_partitions: int = None) -> 'DistributedArray':
        """从数组创建分布式数组"""
        if n_partitions is None:
            n_partitions = cpu_count()

        partitions = np.array_split(arr, n_partitions)

        info = []
        start = 0
        for p in partitions:
            info.append((start, len(p)))
            start += len(p)

        return cls(partitions, info)

    def map(self, func: Callable, n_workers: int = None) -> 'DistributedArray':
        """对每个分区应用函数"""
        if n_workers is None:
            n_workers = self.n_partitions

        with ThreadPoolExecutor(max_workers=n_workers) as executor:
            new_partitions = list(executor.map(func, self.partitions))

        new_info = [(info[0], len(p)) for info, p in
                    zip(self.partition_info, new_partitions)]

        return DistributedArray(new_partitions, new_info)

    def reduce(self, func: Callable[[Any, Any], Any]) -> Any:
        """归约所有分区"""
        from functools import reduce
        return reduce(func, self.partitions)

    def filter(self, predicate: Callable, n_workers: int = None) -> 'DistributedArray':
        """过滤元素"""
        def filter_partition(p):
            mask = np.vectorize(predicate)(p)
            return p[mask]

        return self.map(filter_partition, n_workers)

    def collect(self) -> np.ndarray:
        """收集所有数据到单个数组"""
        return np.concatenate(self.partitions)

    def __len__(self):
        return sum(info[1] for info in self.partition_info)

    @property
    def shape(self):
        total_len = sum(info[1] for info in self.partition_info)
        if self.partitions and len(self.partitions[0].shape) > 1:
            return (total_len,) + self.partitions[0].shape[1:]
        return (total_len,)


# ==================== 并行矩阵运算 ====================

def parallel_matmul(A: np.ndarray, B: np.ndarray,
                    n_workers: int = None,
                    block_size: int = None) -> np.ndarray:
    """
    并行分块矩阵乘法

    Args:
        A: 矩阵 A (m x k)
        B: 矩阵 B (k x n)
        n_workers: 工作者数量
        block_size: 块大小

    Returns:
        C = A @ B
    """
    if n_workers is None:
        n_workers = cpu_count()

    m, k = A.shape
    k2, n = B.shape
    assert k == k2, "Matrix dimensions don't match"

    # 小矩阵直接计算
    if m * n < 10000 or n_workers == 1:
        return A @ B

    if block_size is None:
        block_size = max(64, m // n_workers)

    # 按行分块 A
    n_blocks = (m + block_size - 1) // block_size

    def compute_block(i):
        start = i * block_size
        end = min(start + block_size, m)
        return A[start:end] @ B

    with ThreadPoolExecutor(max_workers=n_workers) as executor:
        blocks = list(executor.map(compute_block, range(n_blocks)))

    return np.vstack(blocks)


def parallel_elementwise(func: Callable, *arrays: np.ndarray,
                         n_workers: int = None) -> np.ndarray:
    """
    并行逐元素操作

    Args:
        func: 逐元素函数
        *arrays: 输入数组（形状相同）
        n_workers: 工作者数量

    Returns:
        结果数组
    """
    if n_workers is None:
        n_workers = cpu_count()

    if len(arrays) == 0:
        raise ValueError("At least one array required")

    shape = arrays[0].shape
    total_size = arrays[0].size

    if total_size < 10000 or n_workers == 1:
        return func(*arrays)

    # 展平并分块
    flat_arrays = [a.ravel() for a in arrays]
    chunk_size = (total_size + n_workers - 1) // n_workers

    def process_chunk(i):
        start = i * chunk_size
        end = min(start + chunk_size, total_size)
        chunk_inputs = [a[start:end] for a in flat_arrays]
        return func(*chunk_inputs)

    with ThreadPoolExecutor(max_workers=n_workers) as executor:
        chunks = list(executor.map(process_chunk, range(n_workers)))

    result = np.concatenate(chunks)
    return result.reshape(shape)


# ==================== 同步原语 ====================

class Barrier:
    """
    栅栏同步

    等待所有线程到达后再继续。
    """

    def __init__(self, n_parties: int):
        self.n_parties = n_parties
        self.count = 0
        self.generation = 0
        self.lock = threading.Lock()
        self.condition = threading.Condition(self.lock)

    def wait(self) -> int:
        """等待所有参与者"""
        with self.condition:
            gen = self.generation
            self.count += 1

            if self.count == self.n_parties:
                self.generation += 1
                self.count = 0
                self.condition.notify_all()
                return 0

            while gen == self.generation:
                self.condition.wait()

            return self.count


class Semaphore:
    """
    信号量

    限制同时访问资源的线程数。
    """

    def __init__(self, value: int = 1):
        self.value = value
        self.lock = threading.Lock()
        self.condition = threading.Condition(self.lock)

    def acquire(self, blocking: bool = True, timeout: float = None) -> bool:
        """获取信号量"""
        with self.condition:
            if not blocking:
                if self.value > 0:
                    self.value -= 1
                    return True
                return False

            end_time = None
            if timeout is not None:
                end_time = time.time() + timeout

            while self.value == 0:
                if end_time is not None:
                    remaining = end_time - time.time()
                    if remaining <= 0:
                        return False
                    self.condition.wait(remaining)
                else:
                    self.condition.wait()

            self.value -= 1
            return True

    def release(self):
        """释放信号量"""
        with self.condition:
            self.value += 1
            self.condition.notify()

    def __enter__(self):
        self.acquire()
        return self

    def __exit__(self, *args):
        self.release()


class ReadWriteLock:
    """
    读写锁

    允许多个读者或一个写者。
    """

    def __init__(self):
        self.readers = 0
        self.writer = False
        self.lock = threading.Lock()
        self.read_ok = threading.Condition(self.lock)
        self.write_ok = threading.Condition(self.lock)

    def acquire_read(self):
        """获取读锁"""
        with self.read_ok:
            while self.writer:
                self.read_ok.wait()
            self.readers += 1

    def release_read(self):
        """释放读锁"""
        with self.write_ok:
            self.readers -= 1
            if self.readers == 0:
                self.write_ok.notify()

    def acquire_write(self):
        """获取写锁"""
        with self.write_ok:
            while self.writer or self.readers > 0:
                self.write_ok.wait()
            self.writer = True

    def release_write(self):
        """释放写锁"""
        with self.lock:
            self.writer = False
            self.read_ok.notify_all()
            self.write_ok.notify()


class AtomicCounter:
    """
    原子计数器
    """

    def __init__(self, initial: int = 0):
        self._value = Value(ctypes.c_longlong, initial)
        self._lock = threading.Lock()

    def increment(self, delta: int = 1) -> int:
        """原子增加"""
        with self._lock:
            self._value.value += delta
            return self._value.value

    def decrement(self, delta: int = 1) -> int:
        """原子减少"""
        return self.increment(-delta)

    def get(self) -> int:
        """获取当前值"""
        return self._value.value

    def set(self, value: int):
        """设置值"""
        with self._lock:
            self._value.value = value

    def compare_and_swap(self, expected: int, new_value: int) -> bool:
        """比较并交换"""
        with self._lock:
            if self._value.value == expected:
                self._value.value = new_value
                return True
            return False


# ==================== 并行数据结构 ====================

class ConcurrentQueue:
    """
    线程安全队列
    """

    def __init__(self, maxsize: int = 0):
        self._queue = deque()
        self._lock = threading.Lock()
        self._not_empty = threading.Condition(self._lock)
        self._not_full = threading.Condition(self._lock)
        self._maxsize = maxsize

    def put(self, item, block: bool = True, timeout: float = None):
        """放入元素"""
        with self._not_full:
            if self._maxsize > 0:
                if not block:
                    if len(self._queue) >= self._maxsize:
                        raise Exception("Queue is full")
                else:
                    end_time = None
                    if timeout is not None:
                        end_time = time.time() + timeout

                    while len(self._queue) >= self._maxsize:
                        if end_time is not None:
                            remaining = end_time - time.time()
                            if remaining <= 0:
                                raise Exception("Queue put timed out")
                            self._not_full.wait(remaining)
                        else:
                            self._not_full.wait()

            self._queue.append(item)
            self._not_empty.notify()

    def get(self, block: bool = True, timeout: float = None):
        """获取元素"""
        with self._not_empty:
            if not block:
                if not self._queue:
                    raise Exception("Queue is empty")
            else:
                end_time = None
                if timeout is not None:
                    end_time = time.time() + timeout

                while not self._queue:
                    if end_time is not None:
                        remaining = end_time - time.time()
                        if remaining <= 0:
                            raise Exception("Queue get timed out")
                        self._not_empty.wait(remaining)
                    else:
                        self._not_empty.wait()

            item = self._queue.popleft()
            self._not_full.notify()
            return item

    def qsize(self) -> int:
        with self._lock:
            return len(self._queue)

    def empty(self) -> bool:
        with self._lock:
            return len(self._queue) == 0


class ConcurrentDict:
    """
    线程安全字典

    使用分段锁提高并发性能。
    """

    def __init__(self, n_segments: int = 16):
        self.n_segments = n_segments
        self._segments = [{} for _ in range(n_segments)]
        self._locks = [threading.Lock() for _ in range(n_segments)]

    def _get_segment(self, key) -> int:
        return hash(key) % self.n_segments

    def __setitem__(self, key, value):
        seg = self._get_segment(key)
        with self._locks[seg]:
            self._segments[seg][key] = value

    def __getitem__(self, key):
        seg = self._get_segment(key)
        with self._locks[seg]:
            return self._segments[seg][key]

    def get(self, key, default=None):
        seg = self._get_segment(key)
        with self._locks[seg]:
            return self._segments[seg].get(key, default)

    def __delitem__(self, key):
        seg = self._get_segment(key)
        with self._locks[seg]:
            del self._segments[seg][key]

    def __contains__(self, key):
        seg = self._get_segment(key)
        with self._locks[seg]:
            return key in self._segments[seg]

    def keys(self):
        result = []
        for i in range(self.n_segments):
            with self._locks[i]:
                result.extend(self._segments[i].keys())
        return result

    def values(self):
        result = []
        for i in range(self.n_segments):
            with self._locks[i]:
                result.extend(self._segments[i].values())
        return result

    def items(self):
        result = []
        for i in range(self.n_segments):
            with self._locks[i]:
                result.extend(self._segments[i].items())
        return result


# ==================== 导出 ====================

__all__ = [
    # 任务图
    'Task', 'TaskGraph',
    # 调度器
    'WorkStealingScheduler',
    # 并行算法
    'parallel_sort', 'parallel_prefix_sum', 'parallel_reduce',
    'parallel_filter', 'parallel_unique', 'parallel_histogram',
    # 分布式
    'DistributedArray',
    # 矩阵运算
    'parallel_matmul', 'parallel_elementwise',
    # 同步原语
    'Barrier', 'Semaphore', 'ReadWriteLock', 'AtomicCounter',
    # 并行数据结构
    'ConcurrentQueue', 'ConcurrentDict',
]
