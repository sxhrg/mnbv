"""
MapReduce 并行计算框架。

纯 NumPy 实现的 MapReduce 编程模型，支持多进程执行、
链式作业、自定义分区策略以及多种内置 Reducer。

主要组件
--------
- Mapper / Reducer / Combiner : 基类，用户继承后实现自定义逻辑
- Partitioner : 分区策略（hash / range）
- MapReduceJob : 任务定义，封装 mapper、reducer、combiner
- MapReduceEngine : 多进程执行引擎
- ChainedMapReduce : 链式 MapReduce，将多个作业串联执行
- 内置 Reducer : SumReducer、CountReducer、MeanReducer、MaxReducer、MinReducer
"""

from __future__ import annotations

import multiprocessing as _mp
import inspect
import pickle
from abc import ABC, abstractmethod
from typing import Any, Callable, Dict, Iterable, List, Optional, Tuple

import numpy as np

# ---------------------------------------------------------------------------
# 基类
# ---------------------------------------------------------------------------


class Mapper(ABC):
    """Mapper 基类。

    子类需实现 :meth:`map` 方法，将单条输入记录映射为零或多条
    ``(key, value)`` 键值对。
    """

    @abstractmethod
    def map(self, key: Any, value: Any) -> List[Tuple[Any, Any]]:
        """将一条输入记录映射为键值对列表。

        Parameters
        ----------
        key : Any
            输入键。
        value : Any
            输入值。

        Returns
        -------
        list of (key, value)
            映射后的键值对列表。
        """
        ...


class Reducer(ABC):
    """Reducer 基类。

    子类需实现 :meth:`reduce` 方法，将同一键下的所有值聚合为单个结果。
    """

    @abstractmethod
    def reduce(self, key: Any, values: List[Any]) -> Tuple[Any, Any]:
        """对同一键下的值列表进行聚合。

        Parameters
        ----------
        key : Any
            分组键。
        values : list
            该键对应的所有值。

        Returns
        -------
        (key, aggregated_value)
            聚合后的键值对。
        """
        ...


class Combiner(ABC):
    """Combiner 基类。

    Combiner 在 Map 阶段本地执行，用于减少 Shuffle 数据量。
    接口与 Reducer 相同。
    """

    @abstractmethod
    def combine(self, key: Any, values: List[Any]) -> Tuple[Any, Any]:
        """本地合并同一键下的值。

        Parameters
        ----------
        key : Any
            分组键。
        values : list
            该键对应的本地值列表。

        Returns
        -------
        (key, combined_value)
            合并后的键值对。
        """
        ...


# ---------------------------------------------------------------------------
# 内置 Reducer
# ---------------------------------------------------------------------------


class SumReducer(Reducer):
    """求和 Reducer，将同一键下的数值求和。"""

    def reduce(self, key: Any, values: List[Any]) -> Tuple[Any, Any]:
        """对值列表求和。

        Parameters
        ----------
        key : Any
            分组键。
        values : list
            数值列表。

        Returns
        -------
        (key, float)
            求和结果。
        """
        return key, float(np.sum(np.asarray(values, dtype=np.float64)))


class CountReducer(Reducer):
    """计数 Reducer，统计同一键下的值个数。"""

    def reduce(self, key: Any, values: List[Any]) -> Tuple[Any, Any]:
        """统计值的个数。

        Parameters
        ----------
        key : Any
            分组键。
        values : list
            值列表。

        Returns
        -------
        (key, int)
            计数结果。
        """
        return key, len(values)


class MeanReducer(Reducer):
    """均值 Reducer，计算同一键下数值的算术平均。"""

    def reduce(self, key: Any, values: List[Any]) -> Tuple[Any, Any]:
        """计算算术平均值。

        Parameters
        ----------
        key : Any
            分组键。
        values : list
            数值列表。

        Returns
        -------
        (key, float)
            均值结果。
        """
        arr = np.asarray(values, dtype=np.float64)
        return key, float(np.mean(arr))


class MaxReducer(Reducer):
    """最大值 Reducer。"""

    def reduce(self, key: Any, values: List[Any]) -> Tuple[Any, Any]:
        """返回值列表中的最大值。

        Parameters
        ----------
        key : Any
            分组键。
        values : list
            数值列表。

        Returns
        -------
        (key, float)
            最大值。
        """
        return key, float(np.max(np.asarray(values, dtype=np.float64)))


class MinReducer(Reducer):
    """最小值 Reducer。"""

    def reduce(self, key: Any, values: List[Any]) -> Tuple[Any, Any]:
        """返回值列表中的最小值。

        Parameters
        ----------
        key : Any
            分组键。
        values : list
            数值列表。

        Returns
        -------
        (key, float)
            最小值。
        """
        return key, float(np.min(np.asarray(values, dtype=np.float64)))


# ---------------------------------------------------------------------------
# Partitioner
# ---------------------------------------------------------------------------


class Partitioner:
    """分区器，决定中间键值对分配到哪个 Reduce 分区。

    Parameters
    ----------
    num_partitions : int
        分区数量。
    strategy : str, optional
        分区策略，``'hash'``（默认）或 ``'range'``。
    boundaries : array_like or None
        当 ``strategy='range'`` 时，指定分区边界值列表。
        长度应为 ``num_partitions - 1``。
    """

    def __init__(
        self,
        num_partitions: int,
        strategy: str = "hash",
        boundaries: Optional[np.ndarray] = None,
    ):
        if num_partitions < 1:
            raise ValueError("num_partitions 必须 >= 1")
        self.num_partitions = num_partitions
        self.strategy = strategy
        if strategy == "range":
            if boundaries is None:
                raise ValueError("range 策略需要提供 boundaries")
            self.boundaries = np.sort(np.asarray(boundaries, dtype=np.float64))
        else:
            self.boundaries = None

    def partition(self, key: Any) -> int:
        """返回给定键所属的分区索引。

        Parameters
        ----------
        key : Any
            中间键。

        Returns
        -------
        int
            分区索引，范围 ``[0, num_partitions)``。
        """
        if self.strategy == "range":
            idx = int(np.searchsorted(self.boundaries, float(key)))
            return min(idx, self.num_partitions - 1)
        # hash 策略
        return hash(key) % self.num_partitions


# ---------------------------------------------------------------------------
# MapReduceJob
# ---------------------------------------------------------------------------


class MapReduceJob:
    """MapReduce 任务定义。

    将 Mapper、Reducer 以及可选的 Combiner 封装为一个完整的作业描述。

    Parameters
    ----------
    mapper : Mapper or callable
        映射器实例或可调用对象 ``(key, value) -> list[(key, value)]``。
    reducer : Reducer or callable
        归约器实例或可调用对象 ``(key, values) -> (key, value)``。
    combiner : Combiner or callable or None, optional
        本地合并器。
    partitioner : Partitioner or None, optional
        分区器，默认使用 hash 分区。
    num_partitions : int, optional
        分区数量，默认为 4。
    """

    def __init__(
        self,
        mapper: Any,
        reducer: Any,
        combiner: Any = None,
        partitioner: Optional[Partitioner] = None,
        num_partitions: int = 4,
    ):
        self.mapper = mapper
        self.reducer = reducer
        self.combiner = combiner
        self.num_partitions = num_partitions
        self.partitioner = partitioner or Partitioner(num_partitions, "hash")

    def _do_map(self, key: Any, value: Any) -> List[Tuple[Any, Any]]:
        """执行 map 操作。"""
        if isinstance(self.mapper, Mapper):
            return self.mapper.map(key, value)
        return self.mapper(key, value)

    def _do_combine(self, key: Any, values: List[Any]) -> Tuple[Any, Any]:
        """执行 combine 操作。"""
        if self.combiner is None:
            return key, values
        if isinstance(self.combiner, Combiner):
            return self.combiner.combine(key, values)
        return self.combiner(key, values)

    def _do_reduce(self, key: Any, values: List[Any]) -> Tuple[Any, Any]:
        """执行 reduce 操作。"""
        if isinstance(self.reducer, Reducer):
            return self.reducer.reduce(key, values)
        return self.reducer(key, values)


# ---------------------------------------------------------------------------
# 辅助：单分片 map 工作函数（用于多进程）
# ---------------------------------------------------------------------------


def _map_worker(args: Tuple) -> List[Tuple[Any, Any]]:
    """在子进程中执行 map 阶段。

    Parameters
    ----------
    args : tuple
        ``(mapper_func, records)``，其中 records 为 ``[(key, value), ...]``。

    Returns
    -------
    list of (key, value)
        映射结果。
    """
    mapper_func, records = args
    results: List[Tuple[Any, Any]] = []
    for k, v in records:
        results.extend(mapper_func(k, v))
    return results


# ---------------------------------------------------------------------------
# MapReduceEngine
# ---------------------------------------------------------------------------


class MapReduceEngine:
    """MapReduce 多进程执行引擎。

    Parameters
    ----------
    num_workers : int or None, optional
        工作进程数。默认为 ``None``，使用 CPU 核心数。
    use_multiprocessing : bool, optional
        是否使用多进程。设为 ``False`` 时在主进程串行执行（便于调试）。
    """

    def __init__(
        self,
        num_workers: Optional[int] = None,
        use_multiprocessing: bool = True,
    ):
        self.num_workers = num_workers or _mp.cpu_count()
        self.use_multiprocessing = use_multiprocessing

    # ----- 内部方法 -----

    @staticmethod
    def _shuffle(
        mapped: List[Tuple[Any, Any]],
    ) -> Dict[Any, List[Any]]:
        """Shuffle 阶段：按键分组。

        Parameters
        ----------
        mapped : list of (key, value)
            Map 阶段输出。

        Returns
        -------
        dict
            ``{key: [value, ...]}``。
        """
        groups: Dict[Any, List[Any]] = {}
        for k, v in mapped:
            groups.setdefault(k, []).append(v)
        return groups

    @staticmethod
    def _split_records(
        records: List[Tuple[Any, Any]], n: int
    ) -> List[List[Tuple[Any, Any]]]:
        """将记录列表均匀分成 n 份。

        Parameters
        ----------
        records : list
            输入记录。
        n : int
            分片数。

        Returns
        -------
        list of list
            分片后的记录列表。
        """
        if n <= 0:
            n = 1
        chunk_size = max(1, (len(records) + n - 1) // n)
        return [records[i : i + chunk_size] for i in range(0, len(records), chunk_size)]

    def run(
        self,
        job: MapReduceJob,
        data: List[Tuple[Any, Any]],
    ) -> List[Tuple[Any, Any]]:
        """执行 MapReduce 作业。

        Parameters
        ----------
        job : MapReduceJob
            作业定义。
        data : list of (key, value)
            输入数据，每条记录为 ``(key, value)``。

        Returns
        -------
        list of (key, value)
            Reduce 阶段输出。
        """
        # ---- Map 阶段 ----
        if self.use_multiprocessing and len(data) > 1:
            splits = self._split_records(data, self.num_workers)
            map_args = [(job._do_map, s) for s in splits]
            try:
                with _mp.Pool(processes=self.num_workers) as pool:
                    map_results = pool.map(_map_worker, map_args)
            except Exception:
                # 回退到串行
                map_results = [_map_worker(a) for a in map_args]
        else:
            map_results = [_map_worker((job._do_map, data))]

        # 合并所有 map 输出
        all_mapped: List[Tuple[Any, Any]] = []
        for mr in map_results:
            all_mapped.extend(mr)

        # ---- Combine 阶段（可选） ----
        if job.combiner is not None:
            groups = self._shuffle(all_mapped)
            all_mapped = []
            for k, vs in groups.items():
                ck, cv = job._do_combine(k, vs)
                if isinstance(cv, list):
                    for v in cv:
                        all_mapped.append((ck, v))
                else:
                    all_mapped.append((ck, cv))

        # ---- Shuffle 阶段 ----
        groups = self._shuffle(all_mapped)

        # ---- Reduce 阶段 ----
        results: List[Tuple[Any, Any]] = []
        for k, vs in groups.items():
            results.append(job._do_reduce(k, vs))

        return results


# ---------------------------------------------------------------------------
# ChainedMapReduce
# ---------------------------------------------------------------------------


class ChainedMapReduce:
    """链式 MapReduce，将多个 MapReduceJob 串联执行。

    前一个作业的输出作为后一个作业的输入。

    Parameters
    ----------
    jobs : list of MapReduceJob
        按执行顺序排列的作业列表。
    engine : MapReduceEngine or None, optional
        执行引擎，默认创建新引擎。
    """

    def __init__(
        self,
        jobs: List[MapReduceJob],
        engine: Optional[MapReduceEngine] = None,
    ):
        if not jobs:
            raise ValueError("至少需要一个 MapReduceJob")
        self.jobs = list(jobs)
        self.engine = engine or MapReduceEngine(use_multiprocessing=False)

    def add_job(self, job: MapReduceJob) -> "ChainedMapReduce":
        """追加一个作业到链尾。

        Parameters
        ----------
        job : MapReduceJob
            要追加的作业。

        Returns
        -------
        ChainedMapReduce
            自身引用，支持链式调用。
        """
        self.jobs.append(job)
        return self

    def run(self, data: List[Tuple[Any, Any]]) -> List[Tuple[Any, Any]]:
        """依次执行所有作业。

        Parameters
        ----------
        data : list of (key, value)
            初始输入数据。

        Returns
        -------
        list of (key, value)
            最终输出。
        """
        current = data
        for job in self.jobs:
            current = self.engine.run(job, current)
        return current


# ---------------------------------------------------------------------------
# 便捷函数式接口
# ---------------------------------------------------------------------------


def map_reduce(
    data: List[Tuple[Any, Any]],
    mapper: Callable,
    reducer: Callable,
    combiner: Callable = None,
    num_partitions: int = 4,
    num_workers: Optional[int] = None,
    use_multiprocessing: bool = False,
) -> List[Tuple[Any, Any]]:
    """函数式 MapReduce 接口。

    Parameters
    ----------
    data : list of (key, value)
        输入数据。
    mapper : callable
        映射函数 ``(key, value) -> list[(key, value)]``。
    reducer : callable
        归约函数 ``(key, values) -> (key, value)``。
    combiner : callable or None, optional
        本地合并函数。
    num_partitions : int, optional
        分区数量，默认 4。
    num_workers : int or None, optional
        工作进程数。
    use_multiprocessing : bool, optional
        是否使用多进程，默认 ``False``。

    Returns
    -------
    list of (key, value)
        MapReduce 结果。

    Examples
    --------
    >>> data = [(0, "hello world"), (1, "hello numpy")]
    >>> def my_mapper(k, v):
    ...     return [(w, 1) for w in v.split()]
    >>> def my_reducer(k, vs):
    ...     return (k, sum(vs))
    >>> result = map_reduce(data, my_mapper, my_reducer)
    >>> dict(result)  # doctest: +SKIP
    {'hello': 2, 'world': 1, 'numpy': 1}
    """
    job = MapReduceJob(
        mapper=mapper,
        reducer=reducer,
        combiner=combiner,
        num_partitions=num_partitions,
    )
    engine = MapReduceEngine(
        num_workers=num_workers,
        use_multiprocessing=use_multiprocessing,
    )
    return engine.run(job, data)


# ---------------------------------------------------------------------------
# Compatibility overrides
# ---------------------------------------------------------------------------


def _normalize_record(record: Any, index: int) -> Tuple[Any, Any]:
    if isinstance(record, tuple) and len(record) == 2:
        return record
    return index, record


def _normalize_records(data: List[Any]) -> List[Tuple[Any, Any]]:
    return [_normalize_record(record, index) for index, record in enumerate(data)]


def _normalize_key_value(key: Any, result: Any) -> Tuple[Any, Any]:
    if isinstance(result, tuple) and len(result) == 2:
        return result
    return key, result


def _call_mapper_callable(mapper: Callable, key: Any, value: Any) -> Any:
    try:
        signature = inspect.signature(mapper)
    except (TypeError, ValueError):
        return mapper(key, value)

    parameters = list(signature.parameters.values())
    positional = [
        param
        for param in parameters
        if param.kind in (
            inspect.Parameter.POSITIONAL_ONLY,
            inspect.Parameter.POSITIONAL_OR_KEYWORD,
        )
    ]

    if any(param.kind == inspect.Parameter.VAR_POSITIONAL for param in parameters):
        return mapper(key, value)
    if len(positional) >= 2:
        return mapper(key, value)
    if len(positional) == 1:
        return mapper(value)
    if "value" in signature.parameters and "key" in signature.parameters:
        return mapper(key=key, value=value)
    if "value" in signature.parameters:
        return mapper(value=value)
    if "key" in signature.parameters:
        return mapper(key=key)
    return mapper()


def _job_do_map(self: MapReduceJob, key: Any, value: Any) -> List[Tuple[Any, Any]]:
    if isinstance(self.mapper, Mapper):
        mapped = self.mapper.map(key, value)
    else:
        mapped = _call_mapper_callable(self.mapper, key, value)

    if mapped is None:
        return []
    if isinstance(mapped, tuple) and len(mapped) == 2:
        return [mapped]
    return list(mapped)


def _job_do_combine(self: MapReduceJob, key: Any, values: List[Any]) -> Tuple[Any, Any]:
    if self.combiner is None:
        return key, values
    if isinstance(self.combiner, Combiner):
        combined = self.combiner.combine(key, values)
    else:
        combined = self.combiner(key, values)
    return _normalize_key_value(key, combined)


def _job_do_reduce(self: MapReduceJob, key: Any, values: List[Any]) -> Tuple[Any, Any]:
    if isinstance(self.reducer, Reducer):
        reduced = self.reducer.reduce(key, values)
    else:
        reduced = self.reducer(key, values)
    return _normalize_key_value(key, reduced)


def _job_run(
    self: MapReduceJob,
    data: List[Any],
    engine: Optional["MapReduceEngine"] = None,
) -> Dict[Any, Any]:
    runner = engine or MapReduceEngine(use_multiprocessing=False)
    return dict(runner._run_job(self, data))


MapReduceJob._do_map = _job_do_map
MapReduceJob._do_combine = _job_do_combine
MapReduceJob._do_reduce = _job_do_reduce
MapReduceJob.run = _job_run


def _map_worker(args: Tuple[Any, List[Tuple[Any, Any]]]) -> List[Tuple[Any, Any]]:
    mapper_func, records = args
    results: List[Tuple[Any, Any]] = []
    for key, value in records:
        mapped = mapper_func(key, value)
        if mapped is None:
            continue
        if isinstance(mapped, tuple) and len(mapped) == 2:
            results.append(mapped)
        else:
            results.extend(list(mapped))
    return results


def _engine_init(
    self: MapReduceEngine,
    num_workers: Optional[int] = None,
    use_multiprocessing: bool = True,
    n_workers: Optional[int] = None,
) -> None:
    if num_workers is not None and n_workers is not None:
        raise ValueError("Use either num_workers or n_workers, not both")

    worker_count = num_workers if num_workers is not None else n_workers
    self.num_workers = worker_count or _mp.cpu_count()
    self.use_multiprocessing = use_multiprocessing


def _engine_is_picklable(obj: Any) -> bool:
    try:
        pickle.dumps(obj)
        return True
    except Exception:
        return False


def _engine_run_job(
    self: MapReduceEngine,
    job: MapReduceJob,
    data: List[Any],
) -> List[Tuple[Any, Any]]:
    records = self._normalize_records(list(data))
    if not records:
        return []

    can_multiprocess = (
        self.use_multiprocessing
        and self.num_workers > 1
        and len(records) > 1
        and _engine_is_picklable(job._do_map)
    )

    if can_multiprocess:
        splits = self._split_records(records, self.num_workers)
        map_args = [(job._do_map, split) for split in splits]
        try:
            with _mp.Pool(processes=self.num_workers) as pool:
                map_results = pool.map(_map_worker, map_args)
        except Exception:
            map_results = [_map_worker(arg) for arg in map_args]
    else:
        map_results = [_map_worker((job._do_map, records))]

    all_mapped: List[Tuple[Any, Any]] = []
    for mapped in map_results:
        all_mapped.extend(mapped)

    if job.combiner is not None:
        combined_groups = self._shuffle(all_mapped)
        all_mapped = []
        for key, values in combined_groups.items():
            combined_key, combined_value = job._do_combine(key, values)
            if isinstance(combined_value, list):
                for value in combined_value:
                    all_mapped.append((combined_key, value))
            else:
                all_mapped.append((combined_key, combined_value))

    groups = self._shuffle(all_mapped)
    return [job._do_reduce(key, values) for key, values in groups.items()]


def _engine_run(
    self: MapReduceEngine,
    job_or_data: Any,
    data_or_mapper: Any,
    reducer: Any = None,
    combiner: Any = None,
    num_partitions: int = 4,
) -> Any:
    if isinstance(job_or_data, MapReduceJob):
        return self._run_job(job_or_data, data_or_mapper)

    if reducer is None:
        raise TypeError("reducer is required when calling run(data, mapper, reducer)")

    job = MapReduceJob(
        mapper=data_or_mapper,
        reducer=reducer,
        combiner=combiner,
        num_partitions=num_partitions,
    )
    return dict(self._run_job(job, job_or_data))


MapReduceEngine.__init__ = _engine_init
MapReduceEngine._normalize_records = staticmethod(_normalize_records)
MapReduceEngine._run_job = _engine_run_job
MapReduceEngine.run = _engine_run


def map_reduce(
    data: List[Any],
    mapper: Callable,
    reducer: Callable,
    combiner: Callable = None,
    num_partitions: int = 4,
    num_workers: Optional[int] = None,
    use_multiprocessing: bool = False,
) -> Dict[Any, Any]:
    engine = MapReduceEngine(
        num_workers=num_workers,
        use_multiprocessing=use_multiprocessing,
    )
    return engine.run(
        data,
        mapper,
        reducer,
        combiner=combiner,
        num_partitions=num_partitions,
    )
