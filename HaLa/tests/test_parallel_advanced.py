"""
HaLa 并行计算新模块测试（MapReduce、异步计算）
"""

import pytest
import numpy as np


class TestMapReduce:
    """MapReduce 测试"""

    def test_map_reduce_basic(self):
        from hala.parallel.mapreduce import map_reduce
        data = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10]
        mapper = lambda x: [(x % 2, x)]
        reducer = lambda key, values: sum(values)
        result = map_reduce(data, mapper, reducer)
        assert isinstance(result, dict)
        assert 0 in result  # 偶数
        assert 1 in result  # 奇数
        assert result[0] == 2 + 4 + 6 + 8 + 10
        assert result[1] == 1 + 3 + 5 + 7 + 9

    def test_mapreduce_job(self):
        from hala.parallel.mapreduce import MapReduceJob, Mapper, Reducer

        class SquareMapper(Mapper):
            def map(self, key, value):
                return [("squared", value ** 2)]

        class SumReducer(Reducer):
            def reduce(self, key, values):
                return sum(values)

        job = MapReduceJob(SquareMapper(), SumReducer())
        data = [(i, i) for i in range(1, 6)]
        result = job.run(data)
        assert result["squared"] == 1 + 4 + 9 + 16 + 25


class TestMapReduceEngine:
    """MapReduce 引擎测试"""

    def test_engine(self):
        from hala.parallel.mapreduce import MapReduceEngine
        engine = MapReduceEngine(n_workers=2)
        data = list(range(20))
        mapper = lambda x: [("sum", x)]
        reducer = lambda key, values: sum(values)
        result = engine.run(data, mapper, reducer)
        assert result["sum"] == sum(range(20))


class TestFuture:
    """Future 测试"""

    def test_future_basic(self):
        from hala.parallel.async_compute import Future
        f = Future()
        assert not f.done()
        f.set_result(42)
        assert f.done()
        assert f.result() == 42

    def test_future_callback(self):
        from hala.parallel.async_compute import Future
        results = []
        f = Future()
        f.add_callback(lambda val: results.append(val * 2))
        f.set_result(21)
        assert results == [42]

    def test_future_exception(self):
        from hala.parallel.async_compute import Future
        f = Future()
        f.set_exception(ValueError("test"))
        with pytest.raises(ValueError):
            f.result()


class TestPromise:
    """Promise 测试"""

    def test_promise_then(self):
        from hala.parallel.async_compute import Promise
        p = Promise()
        p2 = p.then(lambda x: x * 2)
        p.set_result(21)
        assert p2.result() == 42


class TestAsyncMap:
    """异步 Map 测试"""

    def test_async_map(self):
        from hala.parallel.async_compute import async_map
        results = async_map(lambda x: x ** 2, [1, 2, 3, 4, 5])
        assert results == [1, 4, 9, 16, 25]


class TestGather:
    """Gather 测试"""

    def test_gather(self):
        from hala.parallel.async_compute import Future, gather
        f1 = Future()
        f2 = Future()
        f1.set_result(1)
        f2.set_result(2)
        results = gather(f1, f2)
        assert results == [1, 2]


class TestAsyncPipeline:
    """异步管道测试"""

    def test_pipeline(self):
        from hala.parallel.async_compute import AsyncPipeline
        pipeline = AsyncPipeline()
        pipeline.add_stage(lambda x: x + 1)
        pipeline.add_stage(lambda x: x * 2)
        result = pipeline.execute(5)
        assert result == 12  # (5+1)*2


class TestDAGScheduler:
    """DAG 调度器测试"""

    def test_dag_basic(self):
        from hala.parallel.async_compute import DAGScheduler
        dag = DAGScheduler()
        dag.add_task("a", lambda: 1)
        dag.add_task("b", lambda: 2)
        dag.add_task("c", lambda: 3, dependencies=["a", "b"])
        results = dag.execute()
        assert "a" in results
        assert "b" in results
        assert "c" in results


class TestSchedulerFoundationAssets:
    """Scheduler foundation asset tests."""

    def test_scheduler_foundation_bundle_and_runtime(self):
        from hala.parallel import (
            hala_parallel_scheduler_foundation_manifest,
            hala_parallel_scheduler_foundation_packet,
            hala_parallel_scheduler_runtime_archives,
            hala_parallel_scheduler_workflow_bundle,
        )

        packet = hala_parallel_scheduler_foundation_packet()
        freeze_manifest = hala_parallel_scheduler_foundation_manifest()
        bundle = hala_parallel_scheduler_workflow_bundle("desktop_research_batch")
        archives = hala_parallel_scheduler_runtime_archives()

        assert packet["packet_id"] == "P1-SCHED-FOUNDATION-001"
        assert packet["stage"] == "foundation_freeze"
        assert freeze_manifest["object_type"] == "hala.scheduler_foundation_freeze_manifest"
        assert bundle["workflow_runtime"]["acceptance_profile"]["passes"] is True
        assert bundle["workflow_runtime"]["acceptance_evidence"]["trace_passes"] is True
        assert bundle["workflow_runtime"]["device_capability_catalog"]["catalog_revision"] == 6
        assert archives["gpu_job_ticket"]["entry_count"] == 3
        assert (
            archives["device_capability_catalog"]["entries"][0]["payload"]["catalog_revision"]
            == 6
        )
