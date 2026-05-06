"""
HaLa 并行计算 - 分布式计算

提供分布式任务调度、数据分片、节点通信、容错等功能。
基于 socket 和 multiprocessing 实现，不依赖外部分布式框架。
"""

from typing import Callable, Any, Optional, List, Dict, Tuple, Union
import numpy as np
import threading
import socket
import pickle
import struct
import time
import os
import hashlib
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor, Future
from dataclasses import dataclass, field


# ==================== 消息协议 ====================

def _send_msg(sock: socket.socket, data: bytes):
    """发送带长度前缀的消息"""
    length = struct.pack('>I', len(data))
    sock.sendall(length + data)


def _recv_msg(sock: socket.socket) -> bytes:
    """接收带长度前缀的消息"""
    raw_len = _recv_exact(sock, 4)
    if not raw_len:
        return b''
    length = struct.unpack('>I', raw_len)[0]
    return _recv_exact(sock, length)


def _recv_exact(sock: socket.socket, n: int) -> bytes:
    """精确接收 n 字节"""
    data = b''
    while len(data) < n:
        chunk = sock.recv(n - len(data))
        if not chunk:
            return b''
        data += chunk
    return data


def _serialize(obj: Any) -> bytes:
    return pickle.dumps(obj, protocol=pickle.HIGHEST_PROTOCOL)


def _deserialize(data: bytes) -> Any:
    return pickle.loads(data)


# ==================== 节点信息 ====================

@dataclass
class NodeInfo:
    """分布式节点信息"""
    node_id: str
    host: str
    port: int
    n_workers: int = 1
    status: str = 'idle'  # idle, busy, offline
    capabilities: Dict[str, Any] = field(default_factory=dict)
    last_heartbeat: float = 0.0


# ==================== 分布式数据分片 ====================

class DataShard:
    """
    数据分片 - 将大数组分割到多个节点

    Args:
        data: 原始数据
        n_shards: 分片数量
        axis: 分割轴

    Examples:
        >>> shard = DataShard(large_array, n_shards=4)
        >>> for i, chunk in enumerate(shard):
        ...     send_to_node(i, chunk)
    """

    def __init__(self, data: np.ndarray, n_shards: int, axis: int = 0):
        self.shape = data.shape
        self.dtype = data.dtype
        self.n_shards = n_shards
        self.axis = axis
        self.shards = np.array_split(data, n_shards, axis=axis)
        self.shard_shapes = [s.shape for s in self.shards]

    def get_shard(self, index: int) -> np.ndarray:
        return self.shards[index]

    def reassemble(self, shard_results: List[np.ndarray]) -> np.ndarray:
        """重新组装分片结果"""
        return np.concatenate(shard_results, axis=self.axis)

    def __iter__(self):
        return iter(self.shards)

    def __len__(self):
        return self.n_shards

    def __getitem__(self, idx):
        return self.shards[idx]


class HashRing:
    """
    一致性哈希环 - 用于分布式数据路由

    Args:
        nodes: 节点列表
        replicas: 每个节点的虚拟节点数

    Examples:
        >>> ring = HashRing(['node1', 'node2', 'node3'])
        >>> target = ring.get_node('my_key')
    """

    def __init__(self, nodes: List[str] = None, replicas: int = 100):
        self.replicas = replicas
        self._ring = {}
        self._sorted_keys = []
        self._nodes = set()
        if nodes:
            for node in nodes:
                self.add_node(node)

    def _hash(self, key: str) -> int:
        return int(hashlib.md5(key.encode()).hexdigest(), 16)

    def add_node(self, node: str):
        """添加节点"""
        self._nodes.add(node)
        for i in range(self.replicas):
            h = self._hash(f"{node}:{i}")
            self._ring[h] = node
        self._sorted_keys = sorted(self._ring.keys())

    def remove_node(self, node: str):
        """移除节点"""
        self._nodes.discard(node)
        for i in range(self.replicas):
            h = self._hash(f"{node}:{i}")
            self._ring.pop(h, None)
        self._sorted_keys = sorted(self._ring.keys())

    def get_node(self, key: str) -> Optional[str]:
        """根据 key 获取目标节点"""
        if not self._ring:
            return None
        h = self._hash(key)
        for k in self._sorted_keys:
            if k >= h:
                return self._ring[k]
        return self._ring[self._sorted_keys[0]]

    @property
    def nodes(self) -> set:
        return self._nodes.copy()


# ==================== 分布式任务 ====================

@dataclass
class DistributedTask:
    """分布式任务"""
    task_id: str
    func: Callable
    args: tuple = ()
    kwargs: dict = field(default_factory=dict)
    priority: int = 0
    retry_count: int = 0
    max_retries: int = 3
    timeout: Optional[float] = None
    status: str = 'pending'
    result: Any = None
    error: Optional[str] = None
    assigned_node: Optional[str] = None
    created_at: float = field(default_factory=time.time)


class TaskQueue:
    """
    分布式任务队列

    线程安全的优先级任务队列，支持任务提交、获取、完成确认。

    Examples:
        >>> queue = TaskQueue()
        >>> queue.put(DistributedTask('t1', my_func, args=(1,)))
        >>> task = queue.get()
        >>> queue.complete(task.task_id, result=42)
    """

    def __init__(self):
        self._pending = []
        self._running = {}
        self._completed = {}
        self._failed = {}
        self._lock = threading.Lock()
        self._not_empty = threading.Condition(self._lock)

    def put(self, task: DistributedTask):
        with self._not_empty:
            self._pending.append(task)
            self._pending.sort(key=lambda t: -t.priority)
            self._not_empty.notify()

    def get(self, timeout: Optional[float] = None) -> Optional[DistributedTask]:
        with self._not_empty:
            while not self._pending:
                if not self._not_empty.wait(timeout=timeout):
                    return None
            task = self._pending.pop(0)
            task.status = 'running'
            self._running[task.task_id] = task
            return task

    def complete(self, task_id: str, result: Any = None):
        with self._lock:
            task = self._running.pop(task_id, None)
            if task:
                task.status = 'completed'
                task.result = result
                self._completed[task_id] = task

    def fail(self, task_id: str, error: str):
        with self._lock:
            task = self._running.pop(task_id, None)
            if task:
                task.retry_count += 1
                if task.retry_count < task.max_retries:
                    task.status = 'pending'
                    task.error = error
                    self._pending.append(task)
                    self._pending.sort(key=lambda t: -t.priority)
                else:
                    task.status = 'failed'
                    task.error = error
                    self._failed[task_id] = task

    def pending_count(self) -> int:
        with self._lock:
            return len(self._pending)

    def running_count(self) -> int:
        with self._lock:
            return len(self._running)

    def stats(self) -> Dict[str, int]:
        with self._lock:
            return {
                'pending': len(self._pending),
                'running': len(self._running),
                'completed': len(self._completed),
                'failed': len(self._failed),
            }


# ==================== Worker 节点 ====================

class Worker:
    """
    分布式 Worker 节点

    连接到 Coordinator，接收并执行任务，返回结果。

    Args:
        coordinator_host: 协调器地址
        coordinator_port: 协调器端口
        n_threads: 本地线程数

    Examples:
        >>> worker = Worker('localhost', 5000, n_threads=4)
        >>> worker.start()  # 阻塞运行
    """

    def __init__(self, coordinator_host: str = 'localhost',
                 coordinator_port: int = 5000,
                 n_threads: int = 4):
        self.coordinator_host = coordinator_host
        self.coordinator_port = coordinator_port
        self.n_threads = n_threads
        self.node_id = f"worker-{os.getpid()}-{int(time.time())}"
        self._running = False
        self._executor = ThreadPoolExecutor(max_workers=n_threads)

    def start(self):
        """启动 Worker（阻塞）"""
        self._running = True
        while self._running:
            try:
                self._connect_and_work()
            except (ConnectionRefusedError, ConnectionResetError):
                time.sleep(2)
            except Exception as e:
                time.sleep(1)

    def _connect_and_work(self):
        sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        sock.connect((self.coordinator_host, self.coordinator_port))
        try:
            # 注册
            _send_msg(sock, _serialize({
                'type': 'register',
                'node_id': self.node_id,
                'n_workers': self.n_threads,
            }))

            while self._running:
                # 请求任务
                _send_msg(sock, _serialize({'type': 'get_task', 'node_id': self.node_id}))
                data = _recv_msg(sock)
                if not data:
                    break
                msg = _deserialize(data)
                if msg.get('type') == 'task':
                    task_id = msg['task_id']
                    func = msg['func']
                    args = msg.get('args', ())
                    kwargs = msg.get('kwargs', {})
                    try:
                        result = func(*args, **kwargs)
                        _send_msg(sock, _serialize({
                            'type': 'result',
                            'task_id': task_id,
                            'result': result,
                        }))
                    except Exception as e:
                        _send_msg(sock, _serialize({
                            'type': 'error',
                            'task_id': task_id,
                            'error': str(e),
                        }))
                elif msg.get('type') == 'no_task':
                    time.sleep(0.5)
                elif msg.get('type') == 'shutdown':
                    break
        finally:
            sock.close()

    def stop(self):
        self._running = False
        self._executor.shutdown(wait=False)


# ==================== Coordinator 协调器 ====================

class Coordinator:
    """
    分布式协调器

    管理 Worker 节点，分配任务，收集结果。

    Args:
        host: 监听地址
        port: 监听端口

    Examples:
        >>> coord = Coordinator('0.0.0.0', 5000)
        >>> coord.start()
        >>> coord.submit(my_func, args=(data,))
        >>> result = coord.get_result('task_id')
        >>> coord.stop()
    """

    def __init__(self, host: str = '0.0.0.0', port: int = 5000):
        self.host = host
        self.port = port
        self.task_queue = TaskQueue()
        self.nodes: Dict[str, NodeInfo] = {}
        self.results: Dict[str, Any] = {}
        self._lock = threading.Lock()
        self._running = False
        self._server_thread = None
        self._task_counter = 0

    def start(self):
        """启动协调器（非阻塞）"""
        self._running = True
        self._server_thread = threading.Thread(target=self._serve, daemon=True)
        self._server_thread.start()

    def _serve(self):
        server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        server.bind((self.host, self.port))
        server.listen(32)
        server.settimeout(1.0)

        while self._running:
            try:
                conn, addr = server.accept()
                t = threading.Thread(target=self._handle_client, args=(conn,), daemon=True)
                t.start()
            except socket.timeout:
                continue
        server.close()

    def _handle_client(self, conn: socket.socket):
        try:
            while self._running:
                data = _recv_msg(conn)
                if not data:
                    break
                msg = _deserialize(data)
                msg_type = msg.get('type')

                if msg_type == 'register':
                    node_id = msg['node_id']
                    with self._lock:
                        self.nodes[node_id] = NodeInfo(
                            node_id=node_id,
                            host=conn.getpeername()[0],
                            port=0,
                            n_workers=msg.get('n_workers', 1),
                            last_heartbeat=time.time(),
                        )

                elif msg_type == 'get_task':
                    task = self.task_queue.get(timeout=0.5)
                    if task:
                        _send_msg(conn, _serialize({
                            'type': 'task',
                            'task_id': task.task_id,
                            'func': task.func,
                            'args': task.args,
                            'kwargs': task.kwargs,
                        }))
                    else:
                        _send_msg(conn, _serialize({'type': 'no_task'}))

                elif msg_type == 'result':
                    task_id = msg['task_id']
                    self.task_queue.complete(task_id, msg['result'])
                    with self._lock:
                        self.results[task_id] = msg['result']

                elif msg_type == 'error':
                    task_id = msg['task_id']
                    self.task_queue.fail(task_id, msg['error'])

        except Exception:
            pass
        finally:
            conn.close()

    def submit(self, func: Callable, args: tuple = (),
               kwargs: dict = None, priority: int = 0,
               task_id: Optional[str] = None) -> str:
        """提交任务"""
        if kwargs is None:
            kwargs = {}
        if task_id is None:
            with self._lock:
                self._task_counter += 1
                task_id = f"task-{self._task_counter}"
        task = DistributedTask(
            task_id=task_id, func=func, args=args,
            kwargs=kwargs, priority=priority,
        )
        self.task_queue.put(task)
        return task_id

    def get_result(self, task_id: str, timeout: Optional[float] = None) -> Any:
        """获取任务结果"""
        start = time.time()
        while True:
            with self._lock:
                if task_id in self.results:
                    return self.results.pop(task_id)
            if timeout and time.time() - start > timeout:
                raise TimeoutError(f"任务 {task_id} 超时")
            time.sleep(0.05)

    def map(self, func: Callable, iterable, timeout: Optional[float] = None) -> List[Any]:
        """分布式 map"""
        task_ids = []
        for item in iterable:
            tid = self.submit(func, args=(item,))
            task_ids.append(tid)
        return [self.get_result(tid, timeout=timeout) for tid in task_ids]

    def stop(self):
        self._running = False
        if self._server_thread:
            self._server_thread.join(timeout=5)

    def status(self) -> Dict:
        with self._lock:
            return {
                'nodes': {nid: {'status': n.status, 'workers': n.n_workers}
                          for nid, n in self.nodes.items()},
                'queue': self.task_queue.stats(),
            }


# ==================== 本地模拟分布式 ====================

class LocalCluster:
    """
    本地模拟分布式集群

    在单机上模拟多节点分布式计算，用于开发和测试。

    Args:
        n_workers: Worker 数量
        threads_per_worker: 每个 Worker 的线程数

    Examples:
        >>> with LocalCluster(4) as cluster:
        ...     results = cluster.map(my_func, data_list)
    """

    def __init__(self, n_workers: int = 4, threads_per_worker: int = 2):
        self.n_workers = n_workers
        self.threads_per_worker = threads_per_worker
        self._executor = ThreadPoolExecutor(
            max_workers=n_workers * threads_per_worker)

    def submit(self, func: Callable, *args, **kwargs) -> Future:
        return self._executor.submit(func, *args, **kwargs)

    def map(self, func: Callable, iterable, timeout: Optional[float] = None) -> List[Any]:
        futures = [self._executor.submit(func, item) for item in iterable]
        return [f.result(timeout=timeout) for f in futures]

    def starmap(self, func: Callable, iterable) -> List[Any]:
        futures = [self._executor.submit(func, *args) for args in iterable]
        return [f.result() for f in futures]

    def scatter(self, data: np.ndarray, n_parts: Optional[int] = None) -> DataShard:
        """分散数据到各节点"""
        if n_parts is None:
            n_parts = self.n_workers
        return DataShard(data, n_parts)

    def gather(self, shard: DataShard, results: List[np.ndarray]) -> np.ndarray:
        """收集分片结果"""
        return shard.reassemble(results)

    def map_partitions(self, func: Callable, data: np.ndarray,
                       n_parts: Optional[int] = None) -> np.ndarray:
        """对数据分片并行处理后重组"""
        shard = self.scatter(data, n_parts)
        results = self.map(func, list(shard))
        return self.gather(shard, results)

    def shutdown(self):
        self._executor.shutdown(wait=True)

    def __enter__(self):
        return self

    def __exit__(self, *args):
        self.shutdown()


# ==================== 分布式数组 ====================

class DistributedArray:
    """
    分布式数组 - 跨节点的大规模数组

    将大数组分片存储，支持分布式运算。

    Args:
        data: 原始数据（或 None 用于延迟初始化）
        n_partitions: 分区数
        axis: 分割轴

    Examples:
        >>> darr = DistributedArray(large_matrix, n_partitions=8)
        >>> result = darr.map(lambda x: x * 2)
        >>> local = result.collect()
    """

    def __init__(self, data: Optional[np.ndarray] = None,
                 n_partitions: int = 4, axis: int = 0):
        self.axis = axis
        self.n_partitions = n_partitions
        self._partitions = []
        self._shape = None
        self._dtype = None

        if data is not None:
            self._shape = data.shape
            self._dtype = data.dtype
            self._partitions = list(np.array_split(data, n_partitions, axis=axis))

    @classmethod
    def from_partitions(cls, partitions: List[np.ndarray], axis: int = 0):
        """从分区列表创建"""
        obj = cls(n_partitions=len(partitions), axis=axis)
        obj._partitions = partitions
        if partitions:
            shapes = [p.shape for p in partitions]
            obj._dtype = partitions[0].dtype
            total = sum(s[axis] for s in shapes)
            shape = list(shapes[0])
            shape[axis] = total
            obj._shape = tuple(shape)
        return obj

    @property
    def shape(self) -> Optional[tuple]:
        return self._shape

    @property
    def dtype(self):
        return self._dtype

    def map(self, func: Callable) -> 'DistributedArray':
        """对每个分区应用函数"""
        new_parts = [func(p) for p in self._partitions]
        return DistributedArray.from_partitions(new_parts, self.axis)

    def map_parallel(self, func: Callable, n_workers: Optional[int] = None) -> 'DistributedArray':
        """并行对每个分区应用函数"""
        with ThreadPoolExecutor(max_workers=n_workers or self.n_partitions) as ex:
            new_parts = list(ex.map(func, self._partitions))
        return DistributedArray.from_partitions(new_parts, self.axis)

    def reduce(self, func: Callable) -> np.ndarray:
        """归约所有分区"""
        from functools import reduce as functools_reduce
        return functools_reduce(func, self._partitions)

    def collect(self) -> np.ndarray:
        """收集所有分区到本地数组"""
        if not self._partitions:
            return np.array([])
        return np.concatenate(self._partitions, axis=self.axis)

    def sum(self, axis=None):
        if axis is None:
            return sum(p.sum() for p in self._partitions)
        partial = [p.sum(axis=axis) for p in self._partitions]
        if axis == self.axis:
            return sum(partial)
        return np.stack(partial).sum(axis=0)

    def mean(self, axis=None):
        total = self.sum(axis=axis)
        if axis is None:
            n = sum(p.size for p in self._partitions)
        else:
            n = self._shape[axis] if self._shape else 1
        return total / n

    def __len__(self):
        return self._shape[0] if self._shape else 0

    def __repr__(self):
        return (f"DistributedArray(shape={self._shape}, dtype={self._dtype}, "
                f"partitions={self.n_partitions})")


# ==================== 便捷函数 ====================

def distributed_map(func: Callable, data: List[Any],
                    n_workers: int = 4) -> List[Any]:
    """
    便捷分布式 map（本地模拟）

    Args:
        func: 处理函数
        data: 数据列表
        n_workers: 工作者数量
    """
    with LocalCluster(n_workers) as cluster:
        return cluster.map(func, data)


def distributed_array_op(func: Callable, array: np.ndarray,
                         n_partitions: int = 4) -> np.ndarray:
    """
    便捷分布式数组操作

    Args:
        func: 对每个分区的操作函数
        array: 输入数组
        n_partitions: 分区数
    """
    darr = DistributedArray(array, n_partitions=n_partitions)
    result = darr.map_parallel(func)
    return result.collect()
