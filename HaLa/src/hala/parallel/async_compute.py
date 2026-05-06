"""
异步计算框架。

纯 Python / NumPy 实现的异步计算原语，包括 Future / Promise、
异步映射、聚合操作、异步流水线以及 DAG 任务调度器。

主要组件
--------
- Future : 异步结果的只读句柄
- Promise : 可设置结果的 Future
- async_map : 异步映射（基于线程池）
- gather / when_all / when_any : Future 聚合
- AsyncPipeline : 异步流水线
- DAGScheduler : DAG 任务调度器
- Barrier / Semaphore / Event : 同步原语
"""

from __future__ import annotations

import threading
import time
from collections import defaultdict, deque
from concurrent.futures import ThreadPoolExecutor
import inspect
from typing import Any, Callable, Dict, List, Optional, Set, Tuple

import numpy as np

# ---------------------------------------------------------------------------
# Future / Promise
# ---------------------------------------------------------------------------


class Future:
    """异步计算结果的只读句柄。

    通过 :meth:`result` 阻塞等待结果，或通过 :meth:`done` 检查是否完成。

    Parameters
    ----------
    name : str, optional
        可选的名称标识，用于调试。
    """

    def __init__(self, name: str = ""):
        self._name = name
        self._event = threading.Event()
        self._result: Any = None
        self._exception: Optional[BaseException] = None
        self._callbacks: List[Callable] = []
        self._done_callbacks: List[Callable] = []
        self._lock = threading.Lock()

    @property
    def name(self) -> str:
        """返回 Future 名称。"""
        return self._name

    def done(self) -> bool:
        """检查计算是否已完成。

        Returns
        -------
        bool
            若已完成（成功或异常）返回 ``True``。
        """
        return self._event.is_set()

    def result(self, timeout: Optional[float] = None) -> Any:
        """阻塞等待并返回计算结果。

        Parameters
        ----------
        timeout : float or None, optional
            最大等待秒数。``None`` 表示无限等待。

        Returns
        -------
        Any
            计算结果。

        Raises
        ------
        TimeoutError
            超时未完成。
        Exception
            计算过程中抛出的异常。
        """
        if not self._event.wait(timeout):
            raise TimeoutError(f"Future '{self._name}' 等待超时")
        if self._exception is not None:
            raise self._exception
        return self._result

    def exception(self, timeout: Optional[float] = None) -> Optional[BaseException]:
        """阻塞等待并返回异常（若有）。

        Parameters
        ----------
        timeout : float or None, optional
            最大等待秒数。

        Returns
        -------
        BaseException or None
            异常对象，若无异常则为 ``None``。
        """
        if not self._event.wait(timeout):
            raise TimeoutError(f"Future '{self._name}' 等待超时")
        return self._exception

    def add_callback(self, fn: Callable[[Any], None]) -> None:
        """注册完成回调。

        若 Future 已完成，回调将立即执行。

        Parameters
        ----------
        fn : callable
            回调函数，签名 ``fn(future)``。
        """
        run_now = self.done()
        if run_now:
            self._invoke_callback(fn)
            return
        with self._lock:
            if self.done():
                run_now = True
            else:
                self._callbacks.append(fn)
        if run_now:
            self._invoke_callback(fn)

    def add_done_callback(self, fn: Callable[["Future"], None]) -> None:
        """娉ㄥ唽瀹屾垚鍥炶皟锛屽洖璋冨弬鏁颁负 ``Future`` 鏈韩銆?"""
        run_now = self.done()
        if run_now:
            self._invoke_done_callback(fn)
            return
        with self._lock:
            if self.done():
                run_now = True
            else:
                self._done_callbacks.append(fn)
        if run_now:
            self._invoke_done_callback(fn)

    def set_result(self, value: Any) -> None:
        """璁剧疆鎴愬姛缁撴灉銆?"""
        if self.done():
            raise RuntimeError(f"Future '{self._name}' 宸插畬鎴愶紝涓嶅彲閲嶅璁剧疆")
        self._set_result(value)

    def set_exception(self, exc: BaseException) -> None:
        """璁剧疆寮傚父銆?"""
        if self.done():
            raise RuntimeError(f"Future '{self._name}' 宸插畬鎴愶紝涓嶅彲閲嶅璁剧疆")
        self._set_exception(exc)

    def then(self, fn: Callable[[Any], Any]) -> "Promise":
        """鍦?Future 瀹屾垚鍚庡皢缁撴灉鎶曞叆涓嬩竴涓绠椼€?"""
        promise = Promise(name=f"{self._name}.then" if self._name else "then")

        def _forward(future: "Future") -> None:
            try:
                promise.set_result(fn(future.result(timeout=0)))
            except Exception as exc:
                promise.set_exception(exc)

        self.add_done_callback(_forward)
        return promise

    def _invoke_callback(self, fn: Callable[[Any], None]) -> None:
        try:
            fn(self.result(timeout=0))
        except Exception:
            pass

    def _invoke_done_callback(self, fn: Callable[["Future"], None]) -> None:
        try:
            fn(self)
        except Exception:
            pass

    def _set_result(self, value: Any) -> None:
        """设置结果（内部使用）。"""
        with self._lock:
            self._result = value
            self._event.set()
            for cb in self._callbacks:
                try:
                    cb(self)
                except Exception:
                    pass
            self._callbacks.clear()

    def _set_exception(self, exc: BaseException) -> None:
        """设置异常（内部使用）。"""
        with self._lock:
            self._exception = exc
            self._event.set()
            for cb in self._callbacks:
                try:
                    cb(self)
                except Exception:
                    pass
            self._callbacks.clear()


class Promise(Future):
    """可设置结果的 Future。

    继承自 :class:`Future`，额外暴露 :meth:`set_result` 和
    :meth:`set_exception` 方法。

    Parameters
    ----------
    name : str, optional
        可选名称标识。
    """

    def __init__(self, name: str = ""):
        super().__init__(name=name)

    def set_result(self, value: Any) -> None:
        """设置成功结果。

        Parameters
        ----------
        value : Any
            计算结果。

        Raises
        ------
        RuntimeError
            若已设置过结果或异常。
        """
        if self.done():
            raise RuntimeError(f"Promise '{self._name}' 已完成，不可重复设置")
        self._set_result(value)

    def set_exception(self, exc: BaseException) -> None:
        """设置异常。

        Parameters
        ----------
        exc : BaseException
            异常对象。

        Raises
        ------
        RuntimeError
            若已设置过结果或异常。
        """
        if self.done():
            raise RuntimeError(f"Promise '{self._name}' 已完成，不可重复设置")
        self._set_exception(exc)


# ---------------------------------------------------------------------------
# async_map
# ---------------------------------------------------------------------------


def async_map(
    fn: Callable,
    items: List[Any],
    max_workers: int = 4,
) -> List[Future]:
    """异步映射：对列表中每个元素并行执行函数。

    Parameters
    ----------
    fn : callable
        要执行的函数。
    items : list
        输入元素列表。
    max_workers : int, optional
        最大并行线程数，默认 4。

    Returns
    -------
    list of Future
        与 ``items`` 等长的 Future 列表。
    """
    futures: List[Future] = []
    pool = ThreadPoolExecutor(max_workers=max_workers)

    def _run(promise: Promise, item: Any) -> None:
        try:
            result = fn(item)
            promise.set_result(result)
        except Exception as e:
            promise.set_exception(e)

    for item in items:
        p = Promise()
        futures.append(p)
        pool.submit(_run, p, item)

    # 不关闭 pool，让线程自然结束
    pool.shutdown(wait=False)
    return futures


# ---------------------------------------------------------------------------
# 聚合操作
# ---------------------------------------------------------------------------


def gather(*futures: Future, timeout: Optional[float] = None) -> List[Any]:
    """收集所有 Future 的结果。

    Parameters
    ----------
    *futures : Future
        要收集的 Future。
    timeout : float or None, optional
        每个 Future 的最大等待秒数。

    Returns
    -------
    list
        结果列表，顺序与输入一致。
    """
    return [f.result(timeout=timeout) for f in futures]


def when_all(
    futures: List[Future], timeout: Optional[float] = None
) -> Future:
    """等待所有 Future 完成，返回包含所有结果的 Future。

    Parameters
    ----------
    futures : list of Future
        Future 列表。
    timeout : float or None, optional
        总超时秒数。

    Returns
    -------
    Future
        完成后包含结果列表的 Future。
    """
    promise = Promise(name="when_all")

    def _wait():
        try:
            results = []
            deadline = None if timeout is None else time.monotonic() + timeout
            for f in futures:
                remaining = None
                if deadline is not None:
                    remaining = max(0, deadline - time.monotonic())
                results.append(f.result(timeout=remaining))
            promise.set_result(results)
        except Exception as e:
            promise.set_exception(e)

    t = threading.Thread(target=_wait, daemon=True)
    t.start()
    return promise


def when_any(
    futures: List[Future], timeout: Optional[float] = None
) -> Future:
    """等待任意一个 Future 完成，返回第一个完成的结果。

    Parameters
    ----------
    futures : list of Future
        Future 列表。
    timeout : float or None, optional
        总超时秒数。

    Returns
    -------
    Future
        完成后包含 ``(index, result)`` 的 Future。
    """
    promise = Promise(name="when_any")
    done_flag = threading.Event()

    def _on_done(idx: int, f: Future):
        if done_flag.is_set():
            return
        done_flag.set()
        try:
            promise.set_result((idx, f.result(timeout=0)))
        except Exception as e:
            try:
                promise.set_exception(e)
            except RuntimeError:
                pass

    for i, f in enumerate(futures):
        f.add_callback(lambda fut, idx=i: _on_done(idx, fut))

    # 超时守护
    if timeout is not None:
        def _timeout_guard():
            if not done_flag.wait(timeout):
                try:
                    promise.set_exception(TimeoutError("when_any 超时"))
                except RuntimeError:
                    pass

        threading.Thread(target=_timeout_guard, daemon=True).start()

    return promise


# ---------------------------------------------------------------------------
# AsyncPipeline
# ---------------------------------------------------------------------------


class AsyncPipeline:
    """异步流水线，将多个处理阶段串联。

    每个阶段是一个可调用对象，前一阶段的输出作为后一阶段的输入。
    各阶段可在不同线程中并行执行（流水线并行）。

    Parameters
    ----------
    stages : list of callable, optional
        处理阶段列表。
    max_workers : int, optional
        线程池大小，默认 4。
    """

    def __init__(
        self,
        stages: Optional[List[Callable]] = None,
        max_workers: int = 4,
    ):
        self.stages: List[Callable] = list(stages) if stages else []
        self.max_workers = max_workers

    def add_stage(self, fn: Callable) -> "AsyncPipeline":
        """添加一个处理阶段。

        Parameters
        ----------
        fn : callable
            处理函数。

        Returns
        -------
        AsyncPipeline
            自身引用，支持链式调用。
        """
        self.stages.append(fn)
        return self

    def run(self, data: Any) -> Future:
        """异步执行流水线。

        Parameters
        ----------
        data : Any
            初始输入数据。

        Returns
        -------
        Future
            最终结果的 Future。
        """
        promise = Promise(name="pipeline")

        def _execute():
            try:
                current = data
                for stage in self.stages:
                    current = stage(current)
                promise.set_result(current)
            except Exception as e:
                promise.set_exception(e)

        threading.Thread(target=_execute, daemon=True).start()
        return promise

    def run_batch(self, items: List[Any]) -> List[Future]:
        """对多个输入并行执行流水线。

        Parameters
        ----------
        items : list
            输入列表。

        Returns
        -------
        list of Future
            结果 Future 列表。
        """
        return [self.run(item) for item in items]


# ---------------------------------------------------------------------------
# DAGScheduler
# ---------------------------------------------------------------------------


class DAGScheduler:
    """DAG（有向无环图）任务调度器。

    根据任务间的依赖关系，以拓扑序并行执行任务。

    Parameters
    ----------
    max_workers : int, optional
        最大并行线程数，默认 4。
    """

    def __init__(self, max_workers: int = 4):
        self.max_workers = max_workers
        self._tasks: Dict[str, Callable] = {}
        self._deps: Dict[str, Set[str]] = defaultdict(set)
        self._results: Dict[str, Any] = {}

    def add_task(
        self,
        name: str,
        fn: Callable,
        depends_on: Optional[List[str]] = None,
    ) -> "DAGScheduler":
        """注册一个任务。

        Parameters
        ----------
        name : str
            任务名称（唯一标识）。
        fn : callable
            任务函数，签名 ``fn(**deps_results) -> result``。
            参数名为依赖任务的名称。
        depends_on : list of str or None, optional
            依赖的任务名称列表。

        Returns
        -------
        DAGScheduler
            自身引用。
        """
        self._tasks[name] = fn
        if depends_on:
            self._deps[name] = set(depends_on)
        else:
            self._deps[name] = set()
        return self

    def _topological_sort(self) -> List[List[str]]:
        """拓扑排序，返回分层的任务名称列表。

        Returns
        -------
        list of list of str
            每层可并行执行的任务名称。

        Raises
        ------
        ValueError
            存在循环依赖。
        """
        in_degree: Dict[str, int] = {name: 0 for name in self._tasks}
        for name, deps in self._deps.items():
            in_degree[name] = len(deps)

        # 反向邻接表
        reverse: Dict[str, List[str]] = defaultdict(list)
        for name, deps in self._deps.items():
            for d in deps:
                reverse[d].append(name)

        queue = deque([n for n, d in in_degree.items() if d == 0])
        layers: List[List[str]] = []
        visited = 0

        while queue:
            layer = list(queue)
            layers.append(layer)
            next_queue: deque = deque()
            for n in layer:
                visited += 1
                for child in reverse[n]:
                    in_degree[child] -= 1
                    if in_degree[child] == 0:
                        next_queue.append(child)
            queue = next_queue

        if visited != len(self._tasks):
            raise ValueError("DAG 中存在循环依赖")
        return layers

    def run(self) -> Dict[str, Any]:
        """执行所有任务。

        按拓扑序分层执行，同层任务并行。

        Returns
        -------
        dict
            ``{task_name: result}`` 映射。

        Raises
        ------
        ValueError
            存在循环依赖。
        RuntimeError
            任务执行失败。
        """
        layers = self._topological_sort()
        results: Dict[str, Any] = {}
        errors: Dict[str, BaseException] = {}

        pool = ThreadPoolExecutor(max_workers=self.max_workers)

        for layer in layers:
            futures_map: Dict[str, Any] = {}
            for name in layer:
                deps_results = {d: results[d] for d in self._deps[name]}
                fn = self._tasks[name]
                futures_map[name] = pool.submit(fn, **deps_results)

            for name, fut in futures_map.items():
                try:
                    results[name] = fut.result()
                except Exception as e:
                    errors[name] = e

        pool.shutdown(wait=True)

        if errors:
            msg = "; ".join(f"{k}: {v}" for k, v in errors.items())
            raise RuntimeError(f"DAG 任务执行失败: {msg}")

        self._results = results
        return results


# ---------------------------------------------------------------------------
# 同步原语
# ---------------------------------------------------------------------------


class Barrier:
    """屏障同步原语。

    当指定数量的线程都到达屏障时，所有线程同时释放。

    Parameters
    ----------
    parties : int
        需要等待的线程数。
    """

    def __init__(self, parties: int):
        if parties < 1:
            raise ValueError("parties 必须 >= 1")
        self.parties = parties
        self._count = 0
        self._lock = threading.Lock()
        self._event = threading.Event()
        self._generation = 0

    def wait(self, timeout: Optional[float] = None) -> int:
        """等待所有参与者到达。

        Parameters
        ----------
        timeout : float or None, optional
            最大等待秒数。

        Returns
        -------
        int
            当前线程的到达序号（0-based）。

        Raises
        ------
        TimeoutError
            超时。
        """
        with self._lock:
            gen = self._generation
            idx = self._count
            self._count += 1
            if self._count >= self.parties:
                self._count = 0
                self._generation += 1
                self._event.set()
                self._event = threading.Event()
                return idx

        event = self._event
        if not event.wait(timeout):
            raise TimeoutError("Barrier 等待超时")
        return idx


class Semaphore:
    """计数信号量。

    Parameters
    ----------
    value : int, optional
        初始许可数，默认 1。
    """

    def __init__(self, value: int = 1):
        if value < 0:
            raise ValueError("信号量初始值不能为负")
        self._sem = threading.Semaphore(value)
        self._value = value

    def acquire(self, timeout: Optional[float] = None) -> bool:
        """获取一个许可。

        Parameters
        ----------
        timeout : float or None, optional
            最大等待秒数。

        Returns
        -------
        bool
            是否成功获取。
        """
        return self._sem.acquire(timeout=timeout)

    def release(self) -> None:
        """释放一个许可。"""
        self._sem.release()

    def __enter__(self):
        self.acquire()
        return self

    def __exit__(self, *args):
        self.release()


class Event:
    """事件同步原语。

    线程可等待事件被设置，其他线程可设置或清除事件。
    """

    def __init__(self):
        self._event = threading.Event()

    def is_set(self) -> bool:
        """检查事件是否已设置。

        Returns
        -------
        bool
        """
        return self._event.is_set()

    def set(self) -> None:
        """设置事件，唤醒所有等待线程。"""
        self._event.set()

    def clear(self) -> None:
        """清除事件。"""
        self._event.clear()

    def wait(self, timeout: Optional[float] = None) -> bool:
        """等待事件被设置。

        Parameters
        ----------
        timeout : float or None, optional
            最大等待秒数。

        Returns
        -------
        bool
            事件是否在超时前被设置。
        """
        return self._event.wait(timeout=timeout)


# ---------------------------------------------------------------------------
# Compatibility overrides
# ---------------------------------------------------------------------------


def _future_set_result(self: Future, value: Any) -> None:
    if self.done():
        raise RuntimeError(f"Future '{self._name}' is already completed")
    self._set_result(value)


def _future_set_exception(self: Future, exc: BaseException) -> None:
    if self.done():
        raise RuntimeError(f"Future '{self._name}' is already completed")
    self._set_exception(exc)


def _future_then(self: Future, fn: Callable[[Any], Any]) -> Promise:
    promise = Promise(name=f"{self._name}.then" if self._name else "then")

    def _forward(future: Future) -> None:
        try:
            promise.set_result(fn(future.result(timeout=0)))
        except Exception as exc:
            promise.set_exception(exc)

    self.add_done_callback(_forward)
    return promise


def _future_invoke_callback(self: Future, fn: Callable[[Any], None]) -> None:
    try:
        fn(self.result(timeout=0))
    except Exception:
        pass


def _future_invoke_done_callback(
    self: Future,
    fn: Callable[[Future], None],
) -> None:
    try:
        fn(self)
    except Exception:
        pass


def _future_complete(
    self: Future,
    *,
    value: Any = None,
    exc: Optional[BaseException] = None,
) -> None:
    with self._lock:
        if exc is None:
            self._result = value
        else:
            self._exception = exc
        self._event.set()
        callbacks = list(self._callbacks)
        done_callbacks = list(self._done_callbacks)
        self._callbacks.clear()
        self._done_callbacks.clear()

    for callback in callbacks:
        self._invoke_callback(callback)
    for callback in done_callbacks:
        self._invoke_done_callback(callback)


def _future__set_result(self: Future, value: Any) -> None:
    _future_complete(self, value=value)


def _future__set_exception(self: Future, exc: BaseException) -> None:
    _future_complete(self, exc=exc)


Future.set_result = _future_set_result
Future.set_exception = _future_set_exception
Future.then = _future_then
Future._invoke_callback = _future_invoke_callback
Future._invoke_done_callback = _future_invoke_done_callback
Future._set_result = _future__set_result
Future._set_exception = _future__set_exception


def async_map(
    fn: Callable,
    items: List[Any],
    max_workers: int = 4,
) -> List[Any]:
    with ThreadPoolExecutor(max_workers=max_workers) as pool:
        return list(pool.map(fn, items))


def when_any(
    futures: List[Future], timeout: Optional[float] = None
) -> Future:
    promise = Promise(name="when_any")
    done_flag = threading.Event()

    def _on_done(idx: int, future: Future) -> None:
        if done_flag.is_set():
            return
        done_flag.set()
        try:
            promise.set_result((idx, future.result(timeout=0)))
        except Exception as exc:
            try:
                promise.set_exception(exc)
            except RuntimeError:
                pass

    for index, future in enumerate(futures):
        future.add_done_callback(
            lambda done_future, idx=index: _on_done(idx, done_future)
        )

    if timeout is not None:
        def _timeout_guard() -> None:
            if not done_flag.wait(timeout):
                try:
                    promise.set_exception(TimeoutError("when_any timeout"))
                except RuntimeError:
                    pass

        threading.Thread(target=_timeout_guard, daemon=True).start()

    return promise


def _async_pipeline_execute(
    self: AsyncPipeline,
    data: Any,
    timeout: Optional[float] = None,
) -> Any:
    return self.run(data).result(timeout=timeout)


AsyncPipeline.execute = _async_pipeline_execute


def _dag_add_task(
    self: DAGScheduler,
    name: str,
    fn: Callable,
    depends_on: Optional[List[str]] = None,
    dependencies: Optional[List[str]] = None,
) -> DAGScheduler:
    if depends_on is not None and dependencies is not None:
        raise ValueError("Use either depends_on or dependencies, not both")

    task_deps = depends_on if depends_on is not None else dependencies
    self._tasks[name] = fn
    self._deps[name] = set(task_deps or [])
    return self


def _dag_invoke_task(fn: Callable, deps_results: Dict[str, Any]) -> Any:
    try:
        signature = inspect.signature(fn)
    except (TypeError, ValueError):
        if deps_results:
            return fn(**deps_results)
        return fn()

    parameters = list(signature.parameters.values())
    if not parameters:
        return fn()

    if any(param.kind == inspect.Parameter.VAR_KEYWORD for param in parameters):
        return fn(**deps_results)

    keyword_names = {
        param.name
        for param in parameters
        if param.kind in (
            inspect.Parameter.POSITIONAL_OR_KEYWORD,
            inspect.Parameter.KEYWORD_ONLY,
        )
    }
    matched_kwargs = {
        name: value for name, value in deps_results.items() if name in keyword_names
    }
    required_names = [
        param.name
        for param in parameters
        if param.kind in (
            inspect.Parameter.POSITIONAL_OR_KEYWORD,
            inspect.Parameter.KEYWORD_ONLY,
        )
        and param.default is inspect.Signature.empty
    ]

    if all(name in matched_kwargs for name in required_names):
        return fn(**matched_kwargs)

    if not deps_results:
        return fn()

    if len(required_names) == 1 and len(deps_results) == 1:
        return fn(next(iter(deps_results.values())))

    return fn(**deps_results)


def _dag_run(self: DAGScheduler) -> Dict[str, Any]:
    layers = self._topological_sort()
    results: Dict[str, Any] = {}
    errors: Dict[str, BaseException] = {}

    with ThreadPoolExecutor(max_workers=self.max_workers) as pool:
        for layer in layers:
            future_map: Dict[str, Any] = {}
            for name in layer:
                deps_results = {dep: results[dep] for dep in self._deps[name]}
                future_map[name] = pool.submit(
                    self._invoke_task,
                    self._tasks[name],
                    deps_results,
                )

            for name, future in future_map.items():
                try:
                    results[name] = future.result()
                except Exception as exc:
                    errors[name] = exc

    if errors:
        message = "; ".join(f"{name}: {error}" for name, error in errors.items())
        raise RuntimeError(f"DAG task execution failed: {message}")

    self._results = results
    return results


def _dag_execute(self: DAGScheduler) -> Dict[str, Any]:
    return self.run()


DAGScheduler.add_task = _dag_add_task
DAGScheduler._invoke_task = staticmethod(_dag_invoke_task)
DAGScheduler.run = _dag_run
DAGScheduler.execute = _dag_execute
