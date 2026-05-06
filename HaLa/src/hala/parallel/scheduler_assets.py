from __future__ import annotations

import copy
import hashlib
import json
from functools import lru_cache
from pathlib import Path
from typing import Any, Dict, Mapping, Union


_ASSET_DIR = Path(__file__).with_name("assets")
_ASSET_FILES = {
    "task_graph_definition_spec": "task_graph_definition_spec.json",
    "thread_pool_config_templates": "thread_pool_config_templates.json",
    "device_capability_catalog_template": "device_capability_catalog_template.json",
    "device_topology_snapshot_template": "device_topology_snapshot_template.json",
    "gpu_job_ticket_template": "gpu_job_ticket_template.json",
    "operator_promotion_list": "operator_promotion_list.json",
    "scheduler_workspace_entry": "scheduler_workspace_entry.json",
    "scheduler_acceptance_gates": "scheduler_acceptance_gates.json",
    "scheduler_acceptance_samples": "scheduler_acceptance_samples.json",
    "scheduler_foundation_freeze_manifest": "scheduler_foundation_freeze_manifest.json",
    "scheduler_foundation_packet": "scheduler_foundation_packet.json",
}
_RUNTIME_ARCHIVE_OBJECTS = (
    "task_graph_snapshot",
    "schedule_log",
    "scheduler_topology_chain",
    "device_capability_catalog",
    "device_topology_snapshot",
    "gpu_job_ticket",
    "scheduler_acceptance_profile",
    "scheduler_acceptance_evidence",
)
_TASK_KIND_RANK = {
    "cpu": 0,
    "gpu": 1,
    "io": 2,
    "background": 3,
}
_TASK_FLAG_BITS = {
    "optional": 0x00000001,
    "barrier": 0x00000002,
    "long_running": 0x00000004,
    "deterministic": 0x00000008,
    "realtime": 0x00000010,
    "allow_degrade": 0x00000020,
    "internal_only": 0x00000040,
}
_HALA_ERR_DEVICE = -23
_DIAGNOSTIC_FLAG_BITS = {
    "mixed_execution": 0x00000001,
    "has_realtime": 0x00000002,
    "has_degrade": 0x00000004,
    "has_internal_only": 0x00000008,
    "has_gpu_bridge": 0x00000010,
    "has_cross_device": 0x00000020,
}
_NUMA_POLICY_NAMES = {
    "none",
    "prefer_local",
    "interleave",
    "strict",
}
_SCHEDULER_REQUIRED_DELIVERY_CATEGORIES = (
    "function",
    "performance",
    "diagnostic",
    "document",
    "template",
    "public_sample",
    "integration",
)
_SCHEDULER_FIRST_USABLE_STAGE = "first_usable_capabilities"
_SCHEDULER_ACCEPTANCE_GATE_AXES = (
    "correctness",
    "performance_ceiling",
    "degradation_stability",
)
_SCHEDULER_ACCEPTANCE_THRESHOLD_TYPES = {"minimum"}


def _hala_parallel_scheduler_asset_path(name: str) -> Path:
    try:
        filename = _ASSET_FILES[name]
    except KeyError as exc:
        raise KeyError(f"unknown scheduler asset: {name}") from exc
    return _ASSET_DIR / filename


@lru_cache(maxsize=None)
def _hala_parallel_scheduler_asset_text(name: str) -> str:
    return _hala_parallel_scheduler_asset_path(name).read_text(encoding="utf-8")


@lru_cache(maxsize=None)
def _hala_parallel_scheduler_asset_json(name: str) -> Any:
    return json.loads(_hala_parallel_scheduler_asset_text(name))


def _hala_parallel_scheduler_canonical(value: Any) -> str:
    return json.dumps(value, indent=2, sort_keys=True, ensure_ascii=True)


def _hala_parallel_scheduler_task_flags(task: Mapping[str, Any]) -> int:
    flags = 0
    for name in task.get("flags", ()):
        flags |= _TASK_FLAG_BITS.get(str(name), 0)
    return flags


def _hala_parallel_scheduler_executor_matches(kind: str, executor: str) -> bool:
    if kind == "cpu":
        return executor in {"inline", "thread_pool"}
    if kind == "gpu":
        return executor == "gpu_queue"
    if kind == "io":
        return executor in {"io_queue", "thread_pool"}
    if kind == "background":
        return executor in {"background", "thread_pool"}
    return False


def _hala_parallel_scheduler_default_lane_count(kind: str, executor: str) -> int:
    if executor == "gpu_queue":
        return 2
    if executor == "io_queue":
        return 2
    if executor == "background":
        return 1
    if executor == "inline":
        return 1
    if kind == "background":
        return 2
    return 4


def _hala_parallel_scheduler_compute_lane(
    task: Mapping[str, Any],
    lane_cursor: list[int],
) -> int:
    queue_hint = task.get("queue_hint")
    if queue_hint is not None:
        return int(queue_hint)

    rank = _TASK_KIND_RANK.get(str(task.get("kind")), 4)
    lanes = _hala_parallel_scheduler_default_lane_count(
        str(task.get("kind")),
        str(task.get("executor")),
    )
    slot = lane_cursor[rank] % max(lanes, 1)
    lane_cursor[rank] += 1
    return int(slot)


def _hala_parallel_scheduler_compute_steal_domain(
    task: Mapping[str, Any],
    suggested_lane: int,
) -> int:
    if str(task.get("executor")) != "thread_pool":
        return -1

    flags = _hala_parallel_scheduler_task_flags(task)
    if flags & (_TASK_FLAG_BITS["realtime"] | _TASK_FLAG_BITS["deterministic"]):
        return -1

    affinity_group = task.get("affinity_group")
    if affinity_group is not None:
        return int(affinity_group)

    if str(task.get("kind")) in {"cpu", "background"}:
        return suggested_lane % 2 if suggested_lane >= 0 else 0
    return -1


def _hala_parallel_scheduler_preferred_numa_node(task: Mapping[str, Any]) -> int:
    preferred_numa_node = task.get("preferred_numa_node")
    if preferred_numa_node is None:
        return -1
    preferred_numa_node = int(preferred_numa_node)
    if preferred_numa_node < -1:
        raise ValueError(f"invalid preferred_numa_node in scheduler sample: {task}")
    return preferred_numa_node


def _hala_parallel_scheduler_memory_affinity_policy(task: Mapping[str, Any]) -> str:
    policy = str(task.get("memory_affinity_policy", "none"))
    if policy not in _NUMA_POLICY_NAMES:
        raise ValueError(f"invalid memory_affinity_policy in scheduler sample: {task}")
    if policy == "strict" and _hala_parallel_scheduler_preferred_numa_node(task) < 0:
        raise ValueError(f"strict memory affinity requires preferred_numa_node: {task}")
    return policy


def _hala_parallel_scheduler_task_allows_degrade(task: Mapping[str, Any]) -> bool:
    return bool(_hala_parallel_scheduler_task_flags(task) & _TASK_FLAG_BITS["allow_degrade"])


def _hala_parallel_scheduler_task_has_retry_gate(
    runtime: Mapping[str, Any], task_id: int
) -> bool:
    graph = runtime.get("graph", {})
    dependencies = graph.get("dependencies", ())
    return any(
        int(item.get("from_task_id", -1)) == task_id
        and str(item.get("kind", "")) == "retry_gate"
        for item in dependencies
    )


def _hala_parallel_scheduler_graph_topology(sample_name: str) -> Dict[str, Any]:
    sample = hala_parallel_scheduler_acceptance_sample(sample_name)
    graph = sample["graph"]
    tasks = [copy.deepcopy(task) for task in graph.get("tasks", ())]
    dependencies = [copy.deepcopy(item) for item in graph.get("dependencies", ())]
    task_index_by_id: Dict[int, int] = {}
    dependency_records: list[Dict[str, Any]] = []
    task_count = len(tasks)
    dependency_count = len(dependencies)
    indegree = [0] * task_count
    original_indegree = [0] * task_count
    fanout = [0] * task_count
    depth = [0] * task_count
    critical_cost = [float(task.get("estimated_cost_us", 0.0)) for task in tasks]
    scheduled = [False] * task_count
    lane_cursor = [0, 0, 0, 0]
    layer_widths = [0] * max(task_count, 1)
    entries: list[Dict[str, Any]] = []

    snapshot = {
        "schema_version": 1,
        "freeze_stage": 1,
        "graph_id": int(graph.get("graph_id", 0)),
        "task_count": 0,
        "dependency_count": dependency_count,
        "cpu_task_count": 0,
        "gpu_task_count": 0,
        "io_task_count": 0,
        "background_task_count": 0,
        "max_layer_width": 0,
        "max_dependency_depth": 0,
        "diagnostic_flags": 0,
        "total_estimated_cost_us": 0.0,
        "critical_path_cost_us": 0.0,
        "object_type": "hala.task_graph_snapshot",
        "graph_name": sample_name,
        "trace_object_type": "hala.schedule_log",
        "version_trace": "freeze.1",
        "runtime_contract": "hala.runtime.v1",
        "error_contract": "hala.error.v1",
    }

    for index, task in enumerate(tasks):
        task_id = int(task.get("task_id", 0))
        if task_id in task_index_by_id:
            raise ValueError(f"duplicate task id in scheduler sample: {task_id}")
        if not _hala_parallel_scheduler_executor_matches(
            str(task.get("kind")),
            str(task.get("executor")),
        ):
            raise ValueError(f"invalid executor assignment for scheduler sample: {task}")
        task["preferred_numa_node"] = _hala_parallel_scheduler_preferred_numa_node(task)
        task["memory_affinity_policy"] = _hala_parallel_scheduler_memory_affinity_policy(
            task
        )

        task_index_by_id[task_id] = index
        snapshot["task_count"] += 1
        snapshot["total_estimated_cost_us"] += float(task.get("estimated_cost_us", 0.0))

        kind = str(task.get("kind"))
        if kind == "cpu":
            snapshot["cpu_task_count"] += 1
        elif kind == "gpu":
            snapshot["gpu_task_count"] += 1
            snapshot["diagnostic_flags"] |= _DIAGNOSTIC_FLAG_BITS["has_gpu_bridge"]
        elif kind == "io":
            snapshot["io_task_count"] += 1
        elif kind == "background":
            snapshot["background_task_count"] += 1

        flags = _hala_parallel_scheduler_task_flags(task)
        if flags & _TASK_FLAG_BITS["realtime"]:
            snapshot["diagnostic_flags"] |= _DIAGNOSTIC_FLAG_BITS["has_realtime"]
        if flags & _TASK_FLAG_BITS["allow_degrade"]:
            snapshot["diagnostic_flags"] |= _DIAGNOSTIC_FLAG_BITS["has_degrade"]
        if flags & _TASK_FLAG_BITS["internal_only"]:
            snapshot["diagnostic_flags"] |= _DIAGNOSTIC_FLAG_BITS["has_internal_only"]

    for dependency in dependencies:
        parent_index = task_index_by_id[int(dependency["from_task_id"])]
        child_index = task_index_by_id[int(dependency["to_task_id"])]
        indegree[child_index] += 1
        original_indegree[child_index] += 1
        fanout[parent_index] += 1
        dependency_records.append(
            {
                "dependency_id": len(dependency_records) + 1,
                "parent_index": parent_index,
                "child_index": child_index,
                "kind": str(dependency.get("kind", "")),
                "label": str(dependency.get("label", "")),
            }
        )

    if (
        (snapshot["cpu_task_count"] > 0 and snapshot["gpu_task_count"] > 0)
        or (snapshot["cpu_task_count"] > 0 and snapshot["io_task_count"] > 0)
        or (snapshot["gpu_task_count"] > 0 and snapshot["io_task_count"] > 0)
        or (snapshot["background_task_count"] > 0 and snapshot["cpu_task_count"] > 0)
    ):
        snapshot["diagnostic_flags"] |= _DIAGNOSTIC_FLAG_BITS["mixed_execution"]
    if snapshot["gpu_task_count"] > 0 and (
        snapshot["cpu_task_count"] > 0
        or snapshot["io_task_count"] > 0
        or snapshot["background_task_count"] > 0
    ):
        snapshot["diagnostic_flags"] |= _DIAGNOSTIC_FLAG_BITS["has_cross_device"]

    for order_index in range(task_count):
        ready = [
            task_index
            for task_index in range(task_count)
            if not scheduled[task_index] and indegree[task_index] == 0
        ]
        if not ready:
            raise ValueError(f"cycle detected in scheduler sample: {sample_name}")

        best_index = min(
            ready,
            key=lambda task_index: (
                -int(tasks[task_index].get("priority", 0)),
                depth[task_index],
                _TASK_KIND_RANK.get(str(tasks[task_index].get("kind")), 4),
                int(tasks[task_index].get("task_id", 0)),
                task_index,
            ),
        )
        best_task = tasks[best_index]
        scheduled[best_index] = True
        layer_widths[depth[best_index]] += 1
        snapshot["max_layer_width"] = max(
            snapshot["max_layer_width"],
            layer_widths[depth[best_index]],
        )
        snapshot["max_dependency_depth"] = max(
            snapshot["max_dependency_depth"],
            depth[best_index],
        )
        snapshot["critical_path_cost_us"] = max(
            snapshot["critical_path_cost_us"],
            critical_cost[best_index],
        )

        suggested_lane = _hala_parallel_scheduler_compute_lane(best_task, lane_cursor)
        entries.append(
            {
                "task_id": int(best_task["task_id"]),
                "task_index": best_index,
                "order_index": order_index,
                "layer_index": depth[best_index],
                "dependency_count": original_indegree[best_index],
                "fanout_count": fanout[best_index],
                "suggested_lane": suggested_lane,
                "steal_domain": _hala_parallel_scheduler_compute_steal_domain(
                    best_task,
                    suggested_lane,
                ),
                "preferred_numa_node": int(best_task.get("preferred_numa_node", -1)),
                "kind": str(best_task["kind"]),
                "executor": str(best_task["executor"]),
                "memory_affinity_policy": str(
                    best_task.get("memory_affinity_policy", "none")
                ),
                "priority": int(best_task.get("priority", 0)),
                "estimated_cost_us": float(best_task.get("estimated_cost_us", 0.0)),
                "critical_chain_cost_us": critical_cost[best_index],
                "task_name": str(best_task.get("name", "")),
            }
        )

        for dependency in dependency_records:
            if dependency["parent_index"] != best_index:
                continue
            child_index = int(dependency["child_index"])
            next_critical = critical_cost[best_index] + float(
                tasks[child_index].get("estimated_cost_us", 0.0)
            )
            depth[child_index] = max(depth[child_index], depth[best_index] + 1)
            critical_cost[child_index] = max(critical_cost[child_index], next_critical)
            if indegree[child_index] > 0:
                indegree[child_index] -= 1

    return {
        "workflow_id": sample_name,
        "graph": copy.deepcopy(graph),
        "tasks": tasks,
        "dependencies": dependency_records,
        "entries": entries,
        "snapshot": snapshot,
    }


def _hala_parallel_scheduler_device_catalog(sample_name: str) -> Dict[str, Any]:
    template = _hala_parallel_scheduler_asset_json("device_capability_catalog_template")
    metadata = dict(template.get("metadata", {}))
    devices = [copy.deepcopy(item) for item in template.get("sample_entries", ())]
    catalog_revision = 2 + len(devices)
    return {
        "schema_version": 1,
        "catalog_revision": catalog_revision,
        "device_count": len(devices),
        "object_type": "hala.device_capability_catalog",
        "catalog_name": str(metadata.get("catalog_name", "foundation_freeze_device_catalog")),
        "metadata_version": str(metadata.get("metadata_version", "1.0.0")),
        "diagnostic_session": str(metadata.get("diagnostic_session", "foundation-freeze")),
        "version_trace": str(metadata.get("version_trace", "freeze.1")),
        "catalog_trace_id": str(
            metadata.get("catalog_trace_id", "sched.device.catalog.freeze.1")
        ),
        "provenance": str(
            metadata.get("provenance", "hala.parallel.scheduler.foundation")
        ),
        "runtime_contract": str(metadata.get("runtime_contract", "hala.runtime.v1")),
        "error_contract": str(metadata.get("error_contract", "hala.error.v1")),
        "workflow_id": sample_name,
        "devices": devices,
    }


def _hala_parallel_scheduler_device_topology_snapshot(
    sample_name: str,
    device_capability_catalog: Mapping[str, Any],
) -> Dict[str, Any]:
    template = _hala_parallel_scheduler_asset_json("device_topology_snapshot_template")
    metadata = dict(template.get("metadata", {}))
    links = [copy.deepcopy(item) for item in template.get("sample_links", ())]
    nodes = [
        copy.deepcopy(item)
        for item in device_capability_catalog.get("devices", ())
    ]
    return {
        "schema_version": 1,
        "snapshot_revision": int(device_capability_catalog.get("catalog_revision", 0)) + 1,
        "node_count": len(nodes),
        "link_count": len(links),
        "object_type": "hala.device_topology_snapshot",
        "snapshot_name": str(
            metadata.get("snapshot_name", "foundation_freeze_device_topology")
        ),
        "metadata_version": str(metadata.get("metadata_version", "1.0.0")),
        "diagnostic_session": str(
            metadata.get("diagnostic_session", "foundation-freeze")
        ),
        "version_trace": str(metadata.get("version_trace", "freeze.1")),
        "encoding": str(metadata.get("encoding", "utf-8")),
        "node_index_unit": str(metadata.get("node_index_unit", "numa_node_index")),
        "bandwidth_unit": str(metadata.get("bandwidth_unit", "gbps")),
        "latency_unit": str(metadata.get("latency_unit", "ns")),
        "numeric_precision": str(metadata.get("numeric_precision", "float64")),
        "runtime_contract": str(metadata.get("runtime_contract", "hala.runtime.v1")),
        "error_contract": str(metadata.get("error_contract", "hala.error.v1")),
        "workflow_id": sample_name,
        "nodes": nodes,
        "links": links,
    }


def _hala_parallel_scheduler_gpu_job_ticket(runtime: Mapping[str, Any]) -> Dict[str, Any] | None:
    runtime_contract = str(runtime["snapshot"].get("runtime_contract", "hala.runtime.v1"))
    error_contract = str(runtime["snapshot"].get("error_contract", "hala.error.v1"))
    for entry in runtime["entries"]:
        if entry["kind"] != "gpu":
            continue

        task = runtime["tasks"][entry["task_index"]]
        graph_id = int(runtime["snapshot"]["graph_id"])
        task_id = int(entry["task_id"])
        memory_bytes = int(max(float(task.get("memory_bytes_hint", 0.0) or 0.0), 0.0))
        lane = int(entry["suggested_lane"]) if int(entry["suggested_lane"]) >= 0 else 0
        return {
            "schema_version": 1,
            "ticket_id": (graph_id * 1000) + task_id,
            "graph_id": graph_id,
            "task_id": task_id,
            "correlation_id": ((graph_id + 100) * 1000) + task_id,
            "capability_revision": 1,
            "submission_ordinal": int(entry["order_index"]) + 1,
            "input_bytes": memory_bytes,
            "output_bytes": memory_bytes,
            "scratch_bytes": memory_bytes // 8,
            "dependency_count": int(entry["dependency_count"]),
            "retry_budget": int(task.get("retry_budget", 1)),
            "state": "ready",
            "object_type": "hala.gpu_job_ticket",
            "queue_name": f"gpu-main-{lane}",
            "kernel_name": str(task.get("name", "")),
            "diagnostic_tag": str(task.get("diagnostic_tag", "foundation-freeze")),
            "version_trace": "freeze.1",
            "runtime_contract": runtime_contract,
            "error_contract": error_contract,
        }
    return None


def _hala_parallel_scheduler_schedule_log(
    sample_name: str,
    runtime: Mapping[str, Any],
    gpu_job_ticket: Mapping[str, Any] | None,
) -> Dict[str, Any]:
    sequence_id = 1
    records: list[Dict[str, Any]] = []

    def append_record(
        task_id: int,
        related_ticket_id: int,
        event: str,
        status: int,
        worker_lane: int,
        device_slot: int,
        value: float,
        phase: str,
        task_name: str,
    ) -> None:
        nonlocal sequence_id
        message = phase if not task_name else f"{phase}:{task_name}"
        records.append(
            {
                "sequence_id": sequence_id,
                "task_id": task_id,
                "related_ticket_id": related_ticket_id,
                "event": event,
                "status": status,
                "worker_lane": worker_lane,
                "device_slot": device_slot,
                "value": value,
                "message": message,
            }
        )
        sequence_id += 1

    gpu_ticket_id = int(gpu_job_ticket["ticket_id"]) if gpu_job_ticket is not None else 0
    for entry in runtime["entries"]:
        task_id = int(entry["task_id"])
        task = runtime["tasks"][int(entry["task_index"])]
        worker_lane = int(entry["suggested_lane"])
        related_ticket_id = gpu_ticket_id if entry["kind"] == "gpu" else 0
        device_slot = worker_lane if entry["kind"] == "gpu" else -1

        append_record(
            task_id,
            related_ticket_id,
            "submitted",
            0,
            worker_lane,
            device_slot,
            float(entry["estimated_cost_us"]),
            "submitted",
            str(entry["task_name"]),
        )
        append_record(
            task_id,
            related_ticket_id,
            "ready",
            0,
            worker_lane,
            device_slot,
            float(entry["critical_chain_cost_us"]),
            "ready",
            str(entry["task_name"]),
        )
        if int(entry["steal_domain"]) >= 0:
            append_record(
                task_id,
                related_ticket_id,
                "steal_attempt",
                0,
                worker_lane,
                -1,
                float(entry["steal_domain"]),
                "steal_attempt",
                str(entry["task_name"]),
            )
            append_record(
                task_id,
                related_ticket_id,
                "steal_success",
                0,
                worker_lane,
                -1,
                float(entry["steal_domain"]),
                "steal_success",
                str(entry["task_name"]),
            )
        append_record(
            task_id,
            related_ticket_id,
            "dispatched",
            0,
            worker_lane,
            device_slot,
            float(entry["priority"]),
            "dispatched",
            str(entry["task_name"]),
        )
        if entry["kind"] == "gpu":
            append_record(
                task_id,
                related_ticket_id,
                "gpu_enqueued",
                0,
                worker_lane,
                device_slot,
                float(int(entry["order_index"]) + 1),
                "gpu_enqueued",
                str(entry["task_name"]),
            )
        append_record(
            task_id,
            related_ticket_id,
            "started",
            0,
            worker_lane,
            device_slot,
            float(entry["estimated_cost_us"]),
            "started",
            str(entry["task_name"]),
        )
        if _hala_parallel_scheduler_task_has_retry_gate(runtime, task_id):
            append_record(
                task_id,
                related_ticket_id,
                "failed",
                _HALA_ERR_DEVICE,
                worker_lane,
                device_slot,
                float(int(task.get("retry_budget", 1))),
                "failed",
                str(entry["task_name"]),
            )
        if _hala_parallel_scheduler_task_allows_degrade(task):
            append_record(
                task_id,
                related_ticket_id,
                "degraded",
                0,
                worker_lane,
                device_slot,
                float(int(task.get("retry_budget", 1))),
                "degraded",
                str(entry["task_name"]),
            )
        append_record(
            task_id,
            related_ticket_id,
            "completed",
            0,
            worker_lane,
            device_slot,
            float(entry["critical_chain_cost_us"]),
            "completed",
            str(entry["task_name"]),
        )

    return {
        "schema_version": 1,
        "graph_id": int(runtime["snapshot"]["graph_id"]),
        "next_sequence_id": sequence_id,
        "record_count": len(records),
        "object_type": "hala.schedule_log",
        "stream_name": sample_name,
        "diagnostic_tag": "foundation-freeze",
        "version_trace": "freeze.1",
        "runtime_contract": str(runtime["snapshot"]["runtime_contract"]),
        "error_contract": str(runtime["snapshot"]["error_contract"]),
        "records": records,
    }


def _hala_parallel_scheduler_acceptance_profile(
    sample: Mapping[str, Any],
    runtime: Mapping[str, Any],
    schedule_log: Mapping[str, Any],
) -> Dict[str, Any]:
    expected_snapshot = dict(sample.get("expected_snapshot", {}))
    expected_order = [int(item) for item in sample.get("expected_topology_order", ())]
    actual_order = [int(entry["task_id"]) for entry in runtime["entries"]]
    order_match_count = sum(
        1
        for actual_task_id, expected_task_id in zip(actual_order, expected_order)
        if actual_task_id == expected_task_id
    )
    correctness = 1.0 if not expected_order else order_match_count / len(expected_order)
    total_estimated = float(runtime["snapshot"]["total_estimated_cost_us"])
    performance = (
        float(runtime["snapshot"]["critical_path_cost_us"]) / total_estimated
        if total_estimated > 0.0
        else 0.0
    )
    expected_trace_count = int(expected_snapshot.get("expected_trace_record_count", 0))
    degradation = 1.0 if len(schedule_log["records"]) == expected_trace_count else 0.0
    observed_values = {
        "correctness": correctness,
        "performance_ceiling": performance,
        "degradation_stability": degradation,
    }
    gates = []
    for gate in hala_parallel_scheduler_acceptance_gates().get("gates", ()):
        axis = str(gate.get("axis", ""))
        threshold_type = str(gate.get("threshold_type", ""))
        if axis not in observed_values:
            raise ValueError(f"unsupported scheduler acceptance gate axis: {axis}")
        if threshold_type not in _SCHEDULER_ACCEPTANCE_THRESHOLD_TYPES:
            raise ValueError(
                f"unsupported scheduler acceptance threshold type: {threshold_type}"
            )
        gates.append(
            {
                "axis": axis,
                "label": str(gate.get("metric", "")),
                "minimum_pass": float(gate.get("pass_value", 0.0)),
                "stretch_goal": float(
                    gate.get("stretch_goal", gate.get("pass_value", 0.0))
                ),
                "observed_value": observed_values[axis],
                "unit": str(gate.get("unit", "")),
            }
        )

    return {
        "schema_version": 1,
        "gate_count": len(gates),
        "object_type": "hala.scheduler_acceptance_profile",
        "stage_name": "foundation_freeze",
        "diagnostic_tag": "foundation-freeze",
        "version_trace": "freeze.1",
        "runtime_contract": str(runtime["snapshot"]["runtime_contract"]),
        "error_contract": str(runtime["snapshot"]["error_contract"]),
        "passes": all(
            float(gate["observed_value"]) >= float(gate["minimum_pass"]) for gate in gates
        ),
        "gates": gates,
    }


def _hala_parallel_scheduler_acceptance_evidence(
    sample: Mapping[str, Any],
    runtime: Mapping[str, Any],
    schedule_log: Mapping[str, Any],
) -> Dict[str, Any]:
    expected_snapshot = dict(sample.get("expected_snapshot", {}))
    actual_snapshot = runtime["snapshot"]
    snapshot_fields = (
        "task_count",
        "dependency_count",
        "max_dependency_depth",
        "critical_path_cost_us",
    )
    snapshot_matches = {
        field: actual_snapshot.get(field) == expected_snapshot.get(field)
        for field in snapshot_fields
        if field in expected_snapshot
    }
    expected_order = [int(item) for item in sample.get("expected_topology_order", ())]
    actual_order = [int(entry["task_id"]) for entry in runtime["entries"]]
    return {
        "schema_version": 1,
        "graph_id": int(actual_snapshot.get("graph_id", 0)),
        "object_type": "hala.scheduler_acceptance_evidence",
        "workflow_id": str(sample.get("sample_name", "")),
        "version_trace": str(actual_snapshot.get("version_trace", "freeze.1")),
        "runtime_contract": str(
            actual_snapshot.get("runtime_contract", "hala.runtime.v1")
        ),
        "error_contract": str(actual_snapshot.get("error_contract", "hala.error.v1")),
        "snapshot_matches": snapshot_matches,
        "snapshot_passes": all(snapshot_matches.values()) if snapshot_matches else True,
        "expected_topology_order": expected_order,
        "actual_topology_order": actual_order,
        "topology_passes": actual_order == expected_order,
        "expected_trace_record_count": int(expected_snapshot.get("expected_trace_record_count", 0)),
        "actual_trace_record_count": len(schedule_log["records"]),
        "trace_passes": len(schedule_log["records"])
        == int(expected_snapshot.get("expected_trace_record_count", 0)),
    }


def _hala_parallel_scheduler_workflow_runtime_summary(
    sample: Mapping[str, Any],
    runtime: Mapping[str, Any],
    scheduler_topology_chain: Mapping[str, Any],
    schedule_log: Mapping[str, Any],
    gpu_job_ticket: Mapping[str, Any] | None,
    acceptance_profile: Mapping[str, Any],
    acceptance_evidence: Mapping[str, Any],
) -> Dict[str, Any]:
    records = list(schedule_log.get("records", ()))
    task_order = [
        int(entry.get("task_id", 0))
        for entry in scheduler_topology_chain.get("entries", ())
    ]
    expected_order = [
        int(item) for item in sample.get("expected_topology_order", ())
    ]
    gate_summaries = []
    for gate in acceptance_profile.get("gates", ()):
        observed_value = float(gate.get("observed_value", 0.0))
        minimum_pass = float(gate.get("minimum_pass", 0.0))
        gate_summaries.append(
            {
                "axis": str(gate.get("axis", "")),
                "label": str(gate.get("label", "")),
                "observed_value": observed_value,
                "minimum_pass": minimum_pass,
                "passes": observed_value >= minimum_pass,
                "unit": str(gate.get("unit", "")),
            }
        )

    return {
        "schema_version": 1,
        "freeze_stage": 1,
        "object_type": "hala.scheduler_workflow_runtime_summary",
        "workflow_id": str(sample.get("sample_name", "")),
        "mainline_flow": str(sample.get("mainline_flow", "")),
        "thread_pool_template": str(sample.get("thread_pool_template", "")),
        "graph_id": int(runtime["snapshot"].get("graph_id", 0)),
        "task_count": int(runtime["snapshot"].get("task_count", 0)),
        "dependency_count": int(runtime["snapshot"].get("dependency_count", 0)),
        "topology_entry_count": len(task_order),
        "task_order": task_order,
        "expected_task_order": expected_order,
        "topology_order_matches": task_order == expected_order,
        "max_dependency_depth": int(
            runtime["snapshot"].get("max_dependency_depth", 0)
        ),
        "critical_path_cost_us": float(
            runtime["snapshot"].get("critical_path_cost_us", 0.0)
        ),
        "total_estimated_cost_us": float(
            runtime["snapshot"].get("total_estimated_cost_us", 0.0)
        ),
        "trace_record_count": int(schedule_log.get("record_count", 0)),
        "expected_trace_record_count": int(
            acceptance_evidence.get("expected_trace_record_count", 0)
        ),
        "degradation_event_count": sum(
            1 for record in records if str(record.get("event", "")) == "degraded"
        ),
        "retry_failure_event_count": sum(
            1 for record in records if str(record.get("event", "")) == "failed"
        ),
        "steal_attempt_count": sum(
            1 for record in records if str(record.get("event", "")) == "steal_attempt"
        ),
        "steal_success_count": sum(
            1 for record in records if str(record.get("event", "")) == "steal_success"
        ),
        "gpu_ticket_present": gpu_job_ticket is not None,
        "gpu_ticket_id": int(gpu_job_ticket.get("ticket_id", 0))
        if gpu_job_ticket is not None
        else 0,
        "gpu_ticket_task_id": int(gpu_job_ticket.get("task_id", 0))
        if gpu_job_ticket is not None
        else 0,
        "gpu_queue_name": str(gpu_job_ticket.get("queue_name", ""))
        if gpu_job_ticket is not None
        else "",
        "acceptance_passes": bool(acceptance_profile.get("passes", False)),
        "snapshot_passes": bool(acceptance_evidence.get("snapshot_passes", False)),
        "topology_passes": bool(acceptance_evidence.get("topology_passes", False)),
        "trace_passes": bool(acceptance_evidence.get("trace_passes", False)),
        "acceptance_gates": gate_summaries,
        "runtime_objects": {
            "task_graph_snapshot": "hala.task_graph_snapshot",
            "schedule_log": "hala.schedule_log",
            "scheduler_topology_chain": "hala.scheduler_topology_chain",
            "device_capability_catalog": "hala.device_capability_catalog",
            "device_topology_snapshot": "hala.device_topology_snapshot",
            "gpu_job_ticket": "hala.gpu_job_ticket",
            "scheduler_acceptance_profile": "hala.scheduler_acceptance_profile",
            "scheduler_acceptance_evidence": "hala.scheduler_acceptance_evidence",
        },
        "integration_targets": list(hala_parallel_scheduler_integration_targets()),
        "workspace_route_ids": [
            str(route.get("route_id", ""))
            for route in hala_parallel_scheduler_workspace_routes()
        ],
        "diagnostic_tag": "foundation-freeze",
        "version_trace": str(runtime["snapshot"].get("version_trace", "freeze.1")),
        "runtime_contract": str(
            runtime["snapshot"].get("runtime_contract", "hala.runtime.v1")
        ),
        "error_contract": str(
            runtime["snapshot"].get("error_contract", "hala.error.v1")
        ),
    }


@lru_cache(maxsize=None)
def _hala_parallel_scheduler_workflow_runtime_cached(name: str) -> Dict[str, Any]:
    sample = hala_parallel_scheduler_acceptance_sample(name)
    runtime = _hala_parallel_scheduler_graph_topology(name)
    scheduler_topology_chain = {
        "schema_version": 1,
        "freeze_stage": 1,
        "object_type": "hala.scheduler_topology_chain",
        "workflow_id": name,
        "graph_id": int(runtime["snapshot"]["graph_id"]),
        "graph_name": str(runtime["snapshot"]["graph_name"]),
        "entry_count": len(runtime["entries"]),
        "version_trace": "freeze.1",
        "runtime_contract": str(runtime["snapshot"]["runtime_contract"]),
        "error_contract": str(runtime["snapshot"]["error_contract"]),
        "entries": copy.deepcopy(runtime["entries"]),
    }
    device_capability_catalog = _hala_parallel_scheduler_device_catalog(name)
    device_topology_snapshot = _hala_parallel_scheduler_device_topology_snapshot(
        name,
        device_capability_catalog,
    )
    gpu_job_ticket = _hala_parallel_scheduler_gpu_job_ticket(runtime)
    schedule_log = _hala_parallel_scheduler_schedule_log(name, runtime, gpu_job_ticket)
    acceptance_profile = _hala_parallel_scheduler_acceptance_profile(
        sample,
        runtime,
        schedule_log,
    )
    acceptance_evidence = _hala_parallel_scheduler_acceptance_evidence(
        sample,
        runtime,
        schedule_log,
    )
    workflow_runtime_summary = _hala_parallel_scheduler_workflow_runtime_summary(
        sample,
        runtime,
        scheduler_topology_chain,
        schedule_log,
        gpu_job_ticket,
        acceptance_profile,
        acceptance_evidence,
    )
    return {
        "workflow_id": name,
        "task_graph_snapshot": copy.deepcopy(runtime["snapshot"]),
        "schedule_log": schedule_log,
        "scheduler_topology_chain": scheduler_topology_chain,
        "device_capability_catalog": device_capability_catalog,
        "device_topology_snapshot": device_topology_snapshot,
        "gpu_job_ticket": copy.deepcopy(gpu_job_ticket),
        "topology": copy.deepcopy(scheduler_topology_chain),
        "scheduler_acceptance_profile": acceptance_profile,
        "scheduler_acceptance_evidence": acceptance_evidence,
        "acceptance_profile": copy.deepcopy(acceptance_profile),
        "acceptance_evidence": copy.deepcopy(acceptance_evidence),
        "workflow_runtime_summary": workflow_runtime_summary,
    }


@lru_cache(maxsize=None)
def _hala_parallel_scheduler_runtime_archives_cached() -> Dict[str, Dict[str, Any]]:
    packet = _hala_parallel_scheduler_asset_json("scheduler_foundation_packet")
    version = str(packet.get("version", ""))
    archives = {
        "task_graph_snapshot": {
            "schema_version": 1,
            "freeze_stage": 1,
            "object_type": "hala.task_graph_snapshot_archive",
            "version": version,
            "diagnostic_tag": "foundation-freeze",
            "version_trace": "freeze.1",
            "runtime_contract": "hala.runtime.v1",
            "error_contract": "hala.error.v1",
            "workflow_count": 0,
            "entries": [],
        },
        "schedule_log": {
            "schema_version": 1,
            "freeze_stage": 1,
            "object_type": "hala.schedule_log_archive",
            "version": version,
            "diagnostic_tag": "foundation-freeze",
            "version_trace": "freeze.1",
            "runtime_contract": "hala.runtime.v1",
            "error_contract": "hala.error.v1",
            "workflow_count": 0,
            "entries": [],
        },
        "scheduler_topology_chain": {
            "schema_version": 1,
            "freeze_stage": 1,
            "object_type": "hala.scheduler_topology_chain_archive",
            "version": version,
            "diagnostic_tag": "foundation-freeze",
            "version_trace": "freeze.1",
            "runtime_contract": "hala.runtime.v1",
            "error_contract": "hala.error.v1",
            "workflow_count": 0,
            "entries": [],
        },
        "device_capability_catalog": {
            "schema_version": 1,
            "freeze_stage": 1,
            "object_type": "hala.device_capability_catalog_archive",
            "version": version,
            "diagnostic_tag": "foundation-freeze",
            "version_trace": "freeze.1",
            "runtime_contract": "hala.runtime.v1",
            "error_contract": "hala.error.v1",
            "workflow_count": 0,
            "entries": [],
        },
        "device_topology_snapshot": {
            "schema_version": 1,
            "freeze_stage": 1,
            "object_type": "hala.device_topology_snapshot_archive",
            "version": version,
            "diagnostic_tag": "foundation-freeze",
            "version_trace": "freeze.1",
            "runtime_contract": "hala.runtime.v1",
            "error_contract": "hala.error.v1",
            "workflow_count": 0,
            "entries": [],
        },
        "gpu_job_ticket": {
            "schema_version": 1,
            "freeze_stage": 1,
            "object_type": "hala.gpu_job_ticket_archive",
            "version": version,
            "diagnostic_tag": "foundation-freeze",
            "version_trace": "freeze.1",
            "runtime_contract": "hala.runtime.v1",
            "error_contract": "hala.error.v1",
            "workflow_count": 0,
            "entries": [],
        },
        "scheduler_acceptance_profile": {
            "schema_version": 1,
            "freeze_stage": 1,
            "object_type": "hala.scheduler_acceptance_profile_archive",
            "version": version,
            "diagnostic_tag": "foundation-freeze",
            "version_trace": "freeze.1",
            "runtime_contract": "hala.runtime.v1",
            "error_contract": "hala.error.v1",
            "workflow_count": 0,
            "entries": [],
        },
        "scheduler_acceptance_evidence": {
            "schema_version": 1,
            "freeze_stage": 1,
            "object_type": "hala.scheduler_acceptance_evidence_archive",
            "version": version,
            "diagnostic_tag": "foundation-freeze",
            "version_trace": "freeze.1",
            "runtime_contract": "hala.runtime.v1",
            "error_contract": "hala.error.v1",
            "workflow_count": 0,
            "entries": [],
        },
    }

    for workflow_name in hala_parallel_scheduler_acceptance_sample_names():
        runtime = _hala_parallel_scheduler_workflow_runtime_cached(workflow_name)
        archives["task_graph_snapshot"]["entries"].append(
            {
                "workflow_id": workflow_name,
                "payload": copy.deepcopy(runtime["task_graph_snapshot"]),
            }
        )
        archives["schedule_log"]["entries"].append(
            {
                "workflow_id": workflow_name,
                "payload": copy.deepcopy(runtime["schedule_log"]),
            }
        )
        archives["scheduler_topology_chain"]["entries"].append(
            {
                "workflow_id": workflow_name,
                "payload": copy.deepcopy(runtime["scheduler_topology_chain"]),
            }
        )
        archives["device_capability_catalog"]["entries"].append(
            {
                "workflow_id": workflow_name,
                "payload": copy.deepcopy(runtime["device_capability_catalog"]),
            }
        )
        archives["device_topology_snapshot"]["entries"].append(
            {
                "workflow_id": workflow_name,
                "payload": copy.deepcopy(runtime["device_topology_snapshot"]),
            }
        )
        archives["gpu_job_ticket"]["entries"].append(
            {
                "workflow_id": workflow_name,
                "payload": copy.deepcopy(runtime["gpu_job_ticket"]),
            }
        )
        archives["scheduler_acceptance_profile"]["entries"].append(
            {
                "workflow_id": workflow_name,
                "payload": copy.deepcopy(runtime["scheduler_acceptance_profile"]),
            }
        )
        archives["scheduler_acceptance_evidence"]["entries"].append(
            {
                "workflow_id": workflow_name,
                "payload": copy.deepcopy(runtime["scheduler_acceptance_evidence"]),
            }
        )

    for archive in archives.values():
        archive["entry_count"] = len(archive["entries"])
        archive["workflow_count"] = len(archive["entries"])
    return archives


def hala_parallel_scheduler_asset_version(name: str) -> str:
    asset = _hala_parallel_scheduler_asset_json(name)
    if isinstance(asset, Mapping):
        return str(asset.get("version", ""))
    return ""


def hala_parallel_scheduler_asset_names() -> tuple[str, ...]:
    return tuple(_ASSET_FILES.keys())


def hala_parallel_scheduler_asset(name: str) -> Any:
    return copy.deepcopy(_hala_parallel_scheduler_asset_json(name))


def hala_parallel_scheduler_asset_text(name: str) -> str:
    return _hala_parallel_scheduler_asset_text(name)


def hala_parallel_scheduler_asset_path(name: str) -> str:
    return str(_hala_parallel_scheduler_asset_path(name))


def hala_parallel_scheduler_asset_digest(name: str) -> str:
    payload = _hala_parallel_scheduler_asset_text(name).encode("utf-8")
    return hashlib.sha256(payload).hexdigest()


def hala_parallel_scheduler_assets() -> Dict[str, Any]:
    return {
        name: hala_parallel_scheduler_asset(name)
        for name in hala_parallel_scheduler_asset_names()
    }


def hala_parallel_compare_scheduler_assets(
    left: Mapping[str, Any],
    right: Mapping[str, Any],
) -> Dict[str, Any]:
    left_names = set(left.keys())
    right_names = set(right.keys())
    changed = []

    for name in sorted(left_names & right_names):
        left_blob = _hala_parallel_scheduler_canonical(left[name])
        right_blob = _hala_parallel_scheduler_canonical(right[name])
        if left_blob != right_blob:
            changed.append(
                {
                    "asset": name,
                    "left_digest": hashlib.sha256(left_blob.encode("utf-8")).hexdigest(),
                    "right_digest": hashlib.sha256(right_blob.encode("utf-8")).hexdigest(),
                }
            )

    return {
        "added": sorted(right_names - left_names),
        "removed": sorted(left_names - right_names),
        "changed": changed,
    }


def hala_parallel_archive_scheduler_assets(root: Union[str, Path]) -> Dict[str, str]:
    root_path = Path(root)
    root_path.mkdir(parents=True, exist_ok=True)

    written: Dict[str, str] = {}
    for name, filename in _ASSET_FILES.items():
        target = root_path / filename
        target.write_text(_hala_parallel_scheduler_asset_text(name), encoding="utf-8")
        written[name] = str(target)
    return written


def hala_parallel_thread_pool_template_names() -> tuple[str, ...]:
    asset = _hala_parallel_scheduler_asset_json("thread_pool_config_templates")
    return tuple(str(item["template_name"]) for item in asset.get("templates", ()))


def hala_parallel_thread_pool_template(name: str) -> Dict[str, Any]:
    asset = _hala_parallel_scheduler_asset_json("thread_pool_config_templates")
    for item in asset.get("templates", ()):
        if str(item.get("template_name")) == name or str(item.get("workflow")) == name:
            return copy.deepcopy(item)
    raise KeyError(f"unknown scheduler thread pool template: {name}")


def hala_parallel_scheduler_thread_pool_config_templates() -> Dict[str, Any]:
    return hala_parallel_scheduler_asset("thread_pool_config_templates")


def hala_parallel_scheduler_acceptance_samples() -> Dict[str, Any]:
    return hala_parallel_scheduler_asset("scheduler_acceptance_samples")


def hala_parallel_scheduler_acceptance_sample_names() -> tuple[str, ...]:
    asset = _hala_parallel_scheduler_asset_json("scheduler_acceptance_samples")
    return tuple(str(item["sample_name"]) for item in asset.get("samples", ()))


def hala_parallel_scheduler_acceptance_sample(name: str) -> Dict[str, Any]:
    asset = _hala_parallel_scheduler_asset_json("scheduler_acceptance_samples")
    for item in asset.get("samples", ()):
        if str(item.get("sample_name")) == name:
            return copy.deepcopy(item)
    raise KeyError(f"unknown scheduler acceptance sample: {name}")


def hala_parallel_scheduler_task_graph_definition_spec() -> Dict[str, Any]:
    return hala_parallel_scheduler_asset("task_graph_definition_spec")


def hala_parallel_scheduler_device_capability_catalog_template() -> Dict[str, Any]:
    return hala_parallel_scheduler_asset("device_capability_catalog_template")


def hala_parallel_scheduler_device_topology_snapshot_template() -> Dict[str, Any]:
    return hala_parallel_scheduler_asset("device_topology_snapshot_template")


def hala_parallel_scheduler_gpu_job_ticket_template() -> Dict[str, Any]:
    return hala_parallel_scheduler_asset("gpu_job_ticket_template")


def hala_parallel_scheduler_operator_promotion_list() -> Dict[str, Any]:
    return hala_parallel_scheduler_asset("operator_promotion_list")


def hala_parallel_scheduler_acceptance_gates() -> Dict[str, Any]:
    return hala_parallel_scheduler_asset("scheduler_acceptance_gates")


def hala_parallel_scheduler_asset_manifest() -> list[Dict[str, str]]:
    return [
        {
            "asset_name": name,
            "version": hala_parallel_scheduler_asset_version(name),
            "sha256": hala_parallel_scheduler_asset_digest(name),
        }
        for name in hala_parallel_scheduler_asset_names()
    ]


def hala_parallel_scheduler_foundation_manifest() -> Dict[str, Any]:
    return hala_parallel_scheduler_asset("scheduler_foundation_freeze_manifest")


def hala_parallel_scheduler_foundation_packet() -> Dict[str, Any]:
    return hala_parallel_scheduler_asset("scheduler_foundation_packet")


def hala_parallel_scheduler_public_foundation_packet() -> Dict[str, Any]:
    packet = hala_parallel_scheduler_foundation_packet()
    packet.pop("internal_validation_capabilities", None)
    packet.pop("runtime_alignment", None)
    packet.pop("shared_foundation_alignment", None)
    packet["capability_commitments"] = [
        copy.deepcopy(item)
        for item in packet.get("capability_commitments", ())
        if str(item.get("commitment", "internal_validation")) == "public_mainline"
    ]
    packet["formal_objects"] = [
        copy.deepcopy(item)
        for item in packet.get("formal_objects", ())
        if str(item.get("commitment", "internal_validation")) == "public_mainline"
    ]
    return packet


def hala_parallel_scheduler_workspace_entry() -> Dict[str, Any]:
    return hala_parallel_scheduler_asset("scheduler_workspace_entry")


def hala_parallel_scheduler_workspace_routes() -> list[Dict[str, Any]]:
    entry = _hala_parallel_scheduler_asset_json("scheduler_workspace_entry")
    return [
        {
            "route_id": str(item.get("route_id", "")),
            "target": str(item.get("target", "")),
            "source": str(item.get("source", "")),
            "object_types": tuple(
                str(object_type) for object_type in item.get("object_types", ())
            ),
        }
        for item in entry.get("routes", ())
    ]


def hala_parallel_scheduler_workspace_route(
    route_id: str,
) -> Dict[str, Any] | None:
    route_id = str(route_id)
    for route in hala_parallel_scheduler_workspace_routes():
        if str(route.get("route_id", "")) == route_id:
            return route
    return None


def hala_parallel_scheduler_acceptance_profile(name: str) -> Dict[str, Any]:
    runtime = _hala_parallel_scheduler_workflow_runtime_cached(name)
    return copy.deepcopy(runtime["scheduler_acceptance_profile"])


def hala_parallel_scheduler_acceptance_evidence(name: str) -> Dict[str, Any]:
    runtime = _hala_parallel_scheduler_workflow_runtime_cached(name)
    return copy.deepcopy(runtime["scheduler_acceptance_evidence"])


def hala_parallel_scheduler_task_graph_snapshot(name: str) -> Dict[str, Any]:
    runtime = _hala_parallel_scheduler_workflow_runtime_cached(name)
    return copy.deepcopy(runtime["task_graph_snapshot"])


def hala_parallel_scheduler_schedule_log(name: str) -> Dict[str, Any]:
    runtime = _hala_parallel_scheduler_workflow_runtime_cached(name)
    return copy.deepcopy(runtime["schedule_log"])


def hala_parallel_scheduler_topology_chain(name: str) -> Dict[str, Any]:
    runtime = _hala_parallel_scheduler_workflow_runtime_cached(name)
    return copy.deepcopy(runtime["scheduler_topology_chain"])


def hala_parallel_scheduler_device_capability_catalog(name: str) -> Dict[str, Any]:
    runtime = _hala_parallel_scheduler_workflow_runtime_cached(name)
    return copy.deepcopy(runtime["device_capability_catalog"])


def hala_parallel_scheduler_device_topology_snapshot(name: str) -> Dict[str, Any]:
    runtime = _hala_parallel_scheduler_workflow_runtime_cached(name)
    return copy.deepcopy(runtime["device_topology_snapshot"])


def hala_parallel_scheduler_gpu_job_ticket(name: str) -> Dict[str, Any] | None:
    runtime = _hala_parallel_scheduler_workflow_runtime_cached(name)
    gpu_job_ticket = runtime["gpu_job_ticket"]
    return copy.deepcopy(gpu_job_ticket) if gpu_job_ticket is not None else None


def hala_parallel_scheduler_runtime_archive_names() -> tuple[str, ...]:
    return _RUNTIME_ARCHIVE_OBJECTS


def hala_parallel_scheduler_workflow_runtime(name: str) -> Dict[str, Any]:
    return copy.deepcopy(_hala_parallel_scheduler_workflow_runtime_cached(name))


def hala_parallel_scheduler_workflow_runtime_summary(name: str) -> Dict[str, Any]:
    runtime = _hala_parallel_scheduler_workflow_runtime_cached(name)
    return copy.deepcopy(runtime["workflow_runtime_summary"])


def hala_parallel_scheduler_workflow_runtime_summaries() -> Dict[str, Dict[str, Any]]:
    return {
        workflow_name: hala_parallel_scheduler_workflow_runtime_summary(workflow_name)
        for workflow_name in hala_parallel_scheduler_workflow_bundle_names()
    }


def hala_parallel_scheduler_runtime_archive(name: str) -> Dict[str, Any]:
    if name not in _RUNTIME_ARCHIVE_OBJECTS:
        raise KeyError(f"unknown scheduler runtime archive: {name}")
    return copy.deepcopy(_hala_parallel_scheduler_runtime_archives_cached()[name])


def hala_parallel_scheduler_task_graph_snapshot_archive() -> Dict[str, Any]:
    return hala_parallel_scheduler_runtime_archive("task_graph_snapshot")


def hala_parallel_scheduler_schedule_log_archive() -> Dict[str, Any]:
    return hala_parallel_scheduler_runtime_archive("schedule_log")


def hala_parallel_scheduler_topology_chain_archive() -> Dict[str, Any]:
    return hala_parallel_scheduler_runtime_archive("scheduler_topology_chain")


def hala_parallel_scheduler_device_capability_catalog_archive() -> Dict[str, Any]:
    return hala_parallel_scheduler_runtime_archive("device_capability_catalog")


def hala_parallel_scheduler_device_topology_snapshot_archive() -> Dict[str, Any]:
    return hala_parallel_scheduler_runtime_archive("device_topology_snapshot")


def hala_parallel_scheduler_gpu_job_ticket_archive() -> Dict[str, Any]:
    return hala_parallel_scheduler_runtime_archive("gpu_job_ticket")


def hala_parallel_scheduler_acceptance_profile_archive() -> Dict[str, Any]:
    return hala_parallel_scheduler_runtime_archive("scheduler_acceptance_profile")


def hala_parallel_scheduler_acceptance_evidence_archive() -> Dict[str, Any]:
    return hala_parallel_scheduler_runtime_archive("scheduler_acceptance_evidence")


def hala_parallel_scheduler_runtime_archives() -> Dict[str, Dict[str, Any]]:
    return {
        name: hala_parallel_scheduler_runtime_archive(name)
        for name in hala_parallel_scheduler_runtime_archive_names()
    }


@lru_cache(maxsize=None)
def _hala_parallel_scheduler_formal_objects_cached() -> tuple[Dict[str, Any], ...]:
    packet = _hala_parallel_scheduler_asset_json("scheduler_foundation_packet")
    runtime_archives = _hala_parallel_scheduler_runtime_archives_cached()
    version = str(packet.get("version", ""))
    objects = []

    for item in packet.get("formal_objects", ()):
        asset_name = str(item.get("asset_name", ""))
        object_name = str(item.get("object_name", ""))
        if asset_name in _ASSET_FILES:
            object_version = hala_parallel_scheduler_asset_version(asset_name)
            object_digest = hala_parallel_scheduler_asset_digest(asset_name)
        else:
            runtime_payload = runtime_archives.get(object_name, item)
            object_version = version
            object_digest = hashlib.sha256(
                _hala_parallel_scheduler_canonical(runtime_payload).encode("utf-8")
            ).hexdigest()

        objects.append(
            {
                "object_name": object_name,
                "object_type": str(item.get("object_type", object_name)),
                "asset_name": asset_name,
                "asset_path": str(item.get("asset_path", "")),
                "commitment": str(item.get("commitment", "internal_validation")),
                "required_by_workflows": [
                    str(workflow_name)
                    for workflow_name in item.get("required_by_workflows", ())
                ],
                "integration_targets": [
                    str(target_name)
                    for target_name in item.get("integration_targets", ())
                ],
                "version": object_version,
                "digest": object_digest,
            }
        )
    return tuple(objects)


def _hala_parallel_scheduler_formal_object_cached(
    object_name: str,
) -> Dict[str, Any] | None:
    object_name = str(object_name)
    for formal_object in _hala_parallel_scheduler_formal_objects_cached():
        if str(formal_object.get("object_name", "")) == object_name:
            return formal_object
    return None


@lru_cache(maxsize=None)
def _hala_parallel_scheduler_formal_object_payload_cached(
    object_name: str,
) -> Dict[str, Any]:
    formal_object = _hala_parallel_scheduler_formal_object_cached(object_name)
    if formal_object is None:
        raise KeyError(f"unknown scheduler formal object: {object_name}")

    asset_name = str(formal_object.get("asset_name", ""))
    if object_name in _RUNTIME_ARCHIVE_OBJECTS:
        return _hala_parallel_scheduler_runtime_archives_cached()[object_name]
    if object_name.startswith("thread_pool_template."):
        template_name = object_name.removeprefix("thread_pool_template.")
        return hala_parallel_thread_pool_template(template_name)
    if asset_name in _ASSET_FILES:
        return _hala_parallel_scheduler_asset_json(asset_name)

    raise KeyError(f"no payload resolver for scheduler formal object: {object_name}")


def hala_parallel_scheduler_formal_objects() -> list[Dict[str, Any]]:
    return [
        copy.deepcopy(formal_object)
        for formal_object in _hala_parallel_scheduler_formal_objects_cached()
    ]


def hala_parallel_scheduler_formal_object(
    object_name: str,
) -> Dict[str, Any] | None:
    formal_object = _hala_parallel_scheduler_formal_object_cached(str(object_name))
    if formal_object is None:
        return None
    return copy.deepcopy(formal_object)


def hala_parallel_scheduler_formal_object_payload(
    object_name: str,
) -> Dict[str, Any] | None:
    try:
        payload = _hala_parallel_scheduler_formal_object_payload_cached(str(object_name))
    except KeyError:
        return None
    return copy.deepcopy(payload)


def hala_parallel_scheduler_public_capabilities() -> tuple[str, ...]:
    packet = _hala_parallel_scheduler_asset_json("scheduler_foundation_packet")
    return tuple(str(item) for item in packet.get("public_capabilities", ()))


def hala_parallel_scheduler_internal_validation_capabilities() -> tuple[str, ...]:
    packet = _hala_parallel_scheduler_asset_json("scheduler_foundation_packet")
    return tuple(
        str(item) for item in packet.get("internal_validation_capabilities", ())
    )


def hala_parallel_scheduler_capability_commitments() -> list[Dict[str, Any]]:
    packet = _hala_parallel_scheduler_asset_json("scheduler_foundation_packet")
    return [
        {
            "capability_id": str(item.get("capability_id", "")),
            "commitment": str(item.get("commitment", "")),
            "stage": str(item.get("stage", "")),
            "promotion_stage": str(item.get("promotion_stage", "")),
            "related_objects": tuple(
                str(object_name) for object_name in item.get("related_objects", ())
            ),
            "related_workflows": tuple(
                str(workflow_name)
                for workflow_name in item.get("related_workflows", ())
            ),
            "entry_criteria": tuple(
                str(criteria) for criteria in item.get("entry_criteria", ())
            ),
        }
        for item in packet.get("capability_commitments", ())
    ]


def hala_parallel_scheduler_capability_commitment(
    capability_id: str,
) -> Dict[str, Any] | None:
    capability_id = str(capability_id)
    for commitment in hala_parallel_scheduler_capability_commitments():
        if str(commitment.get("capability_id", "")) == capability_id:
            return commitment
    return None


def hala_parallel_scheduler_pending_promotion_capability_ids(
    promotion_stage: str = _SCHEDULER_FIRST_USABLE_STAGE,
) -> tuple[str, ...]:
    promotion_stage = str(promotion_stage)
    return tuple(
        sorted(
            str(item.get("capability_id", ""))
            for item in hala_parallel_scheduler_capability_commitments()
            if str(item.get("commitment", "")) == "internal_validation"
            and str(item.get("promotion_stage", "")) == promotion_stage
            and str(item.get("capability_id", ""))
        )
    )


def hala_parallel_scheduler_stage_deliverables() -> list[Dict[str, Any]]:
    packet = _hala_parallel_scheduler_asset_json("scheduler_foundation_packet")
    return [
        {
            "deliverable_id": str(item.get("deliverable_id", "")),
            "category": str(item.get("category", "")),
            "asset_path": str(item.get("asset_path", "")),
            "stage": str(item.get("stage", "")),
            "commitment": str(item.get("commitment", "")),
            "audience": tuple(str(target) for target in item.get("audience", ())),
        }
        for item in packet.get("stage_deliverables", ())
    ]


def hala_parallel_scheduler_stage_deliverable(
    deliverable_id: str,
) -> Dict[str, Any] | None:
    deliverable_id = str(deliverable_id)
    for deliverable in hala_parallel_scheduler_stage_deliverables():
        if str(deliverable.get("deliverable_id", "")) == deliverable_id:
            return deliverable
    return None


def hala_parallel_scheduler_coordination_contracts() -> list[Dict[str, Any]]:
    packet = _hala_parallel_scheduler_asset_json("scheduler_foundation_packet")
    return [
        {
            "contract_id": str(item.get("contract_id", "")),
            "counterpart": str(item.get("counterpart", "")),
            "relationship": str(item.get("relationship", "")),
            "frozen_assets": tuple(
                str(asset_name) for asset_name in item.get("frozen_assets", ())
            ),
            "exit_condition": str(item.get("exit_condition", "")),
        }
        for item in packet.get("coordination_contracts", ())
    ]


def hala_parallel_scheduler_coordination_contract(
    contract_id: str,
) -> Dict[str, Any] | None:
    contract_id = str(contract_id)
    for contract in hala_parallel_scheduler_coordination_contracts():
        if str(contract.get("contract_id", "")) == contract_id:
            return contract
    return None


def hala_parallel_scheduler_shared_foundation_recovery_points() -> list[Dict[str, Any]]:
    packet = _hala_parallel_scheduler_asset_json("scheduler_foundation_packet")
    return [
        {
            "scheduler_surface": str(item.get("scheduler_surface", "")),
            "shared_foundation": str(item.get("shared_foundation", "")),
            "freeze_rule": str(item.get("freeze_rule", "")),
            "exit_condition": str(item.get("exit_condition", "")),
        }
        for item in packet.get("shared_foundation_recovery_points", ())
    ]


def hala_parallel_scheduler_shared_foundation_recovery_point(
    scheduler_surface: str,
) -> Dict[str, Any] | None:
    scheduler_surface = str(scheduler_surface)
    for recovery_point in hala_parallel_scheduler_shared_foundation_recovery_points():
        if str(recovery_point.get("scheduler_surface", "")) == scheduler_surface:
            return recovery_point
    return None


def hala_parallel_scheduler_external_bridges() -> list[Dict[str, Any]]:
    packet = _hala_parallel_scheduler_asset_json("scheduler_foundation_packet")
    return [
        {
            "bridge_id": str(item.get("bridge_id", "")),
            "upstream": str(item.get("upstream", "")),
            "scope": str(item.get("scope", "")),
            "commitment": str(item.get("commitment", "")),
            "replacement_plan": str(item.get("replacement_plan", "")),
            "exit_condition": str(item.get("exit_condition", "")),
        }
        for item in packet.get("external_bridges", ())
    ]


def hala_parallel_scheduler_external_bridge(bridge_id: str) -> Dict[str, Any] | None:
    bridge_id = str(bridge_id)
    for bridge in hala_parallel_scheduler_external_bridges():
        if str(bridge.get("bridge_id", "")) == bridge_id:
            return bridge
    return None


def hala_parallel_scheduler_integration_targets() -> tuple[str, ...]:
    packet = _hala_parallel_scheduler_asset_json("scheduler_foundation_packet")
    return tuple(str(item) for item in packet.get("integration_targets", ()))


def hala_parallel_scheduler_role_targets() -> tuple[str, ...]:
    packet = _hala_parallel_scheduler_asset_json("scheduler_foundation_packet")
    return tuple(str(item) for item in packet.get("role_targets", ()))


def hala_parallel_scheduler_reference_profiles() -> tuple[str, ...]:
    packet = _hala_parallel_scheduler_asset_json("scheduler_foundation_packet")
    return tuple(str(item) for item in packet.get("reference_profiles", ()))


def hala_parallel_scheduler_hardware_evaluation_lanes() -> tuple[str, ...]:
    packet = _hala_parallel_scheduler_asset_json("scheduler_foundation_packet")
    return tuple(str(item) for item in packet.get("hardware_evaluation_lanes", ()))


def hala_parallel_scheduler_phase_progression() -> list[Dict[str, str]]:
    packet = _hala_parallel_scheduler_asset_json("scheduler_foundation_packet")
    return [
        {
            "stage": str(item.get("stage", "")),
            "focus": str(item.get("focus", "")),
        }
        for item in packet.get("phase_progression", ())
    ]


def hala_parallel_scheduler_delivery_coverage() -> Dict[str, tuple[str, ...]]:
    coverage: Dict[str, list[str]] = {
        category: [] for category in _SCHEDULER_REQUIRED_DELIVERY_CATEGORIES
    }

    for item in hala_parallel_scheduler_stage_deliverables():
        category = str(item.get("category", ""))
        deliverable_id = str(item.get("deliverable_id", ""))
        if not category or not deliverable_id:
            continue
        coverage.setdefault(category, []).append(deliverable_id)

    return {
        category: tuple(deliverables)
        for category, deliverables in coverage.items()
    }


def hala_parallel_scheduler_first_usable_readiness_report() -> Dict[str, Any]:
    packet = _hala_parallel_scheduler_asset_json("scheduler_foundation_packet")
    integrity = hala_parallel_scheduler_foundation_integrity_report()
    delivery_coverage = hala_parallel_scheduler_delivery_coverage()
    external_bridges = hala_parallel_scheduler_external_bridges()
    phase_progression = hala_parallel_scheduler_phase_progression()

    pending_promotion_capability_ids = (
        hala_parallel_scheduler_pending_promotion_capability_ids()
    )
    blocking_bridge_ids = tuple(
        sorted(
            str(item.get("bridge_id", ""))
            for item in external_bridges
            if str(item.get("bridge_id", ""))
        )
    )
    missing_delivery_categories = tuple(
        category
        for category in _SCHEDULER_REQUIRED_DELIVERY_CATEGORIES
        if len(delivery_coverage.get(category, ())) == 0
    )
    target_stage_focus = ""
    for item in phase_progression:
        if item["stage"] == _SCHEDULER_FIRST_USABLE_STAGE:
            target_stage_focus = item["focus"]
            break

    blocking_reasons = []
    if not bool(integrity.get("passes")):
        blocking_reasons.append("foundation_integrity")
    if missing_delivery_categories:
        blocking_reasons.append("delivery_coverage")
    if not pending_promotion_capability_ids:
        blocking_reasons.append("promotion_candidates")
    if blocking_bridge_ids:
        blocking_reasons.append("external_bridges")

    return {
        "object_type": "hala.scheduler_first_usable_readiness_report",
        "packet_id": str(packet.get("packet_id", "")),
        "current_stage": str(packet.get("stage", "")),
        "target_stage": _SCHEDULER_FIRST_USABLE_STAGE,
        "target_stage_focus": target_stage_focus,
        "status": "ready" if not blocking_reasons else "blocked",
        "foundation_integrity_passes": bool(integrity.get("passes")),
        "acceptance_all_passed": bool(integrity.get("passes")),
        "public_capability_count": len(hala_parallel_scheduler_public_capabilities()),
        "internal_validation_capability_count": len(
            hala_parallel_scheduler_internal_validation_capabilities()
        ),
        "deliverable_count": len(hala_parallel_scheduler_stage_deliverables()),
        "external_bridge_count": len(external_bridges),
        "integration_target_count": len(hala_parallel_scheduler_integration_targets()),
        "reference_profile_count": len(hala_parallel_scheduler_reference_profiles()),
        "hardware_evaluation_lane_count": len(
            hala_parallel_scheduler_hardware_evaluation_lanes()
        ),
        "pending_promotion_capability_ids": pending_promotion_capability_ids,
        "blocking_bridge_ids": blocking_bridge_ids,
        "missing_delivery_categories": missing_delivery_categories,
        "blocking_reasons": tuple(blocking_reasons),
    }


def hala_parallel_scheduler_foundation_integrity_report() -> Dict[str, Any]:
    manifest = _hala_parallel_scheduler_asset_json(
        "scheduler_foundation_freeze_manifest"
    )
    packet = _hala_parallel_scheduler_asset_json("scheduler_foundation_packet")
    asset_manifest = hala_parallel_scheduler_asset_manifest()
    spec = _hala_parallel_scheduler_asset_json("task_graph_definition_spec")
    acceptance_samples = _hala_parallel_scheduler_asset_json(
        "scheduler_acceptance_samples"
    )
    thread_pool_templates = _hala_parallel_scheduler_asset_json(
        "thread_pool_config_templates"
    )
    operator_promotion_list = _hala_parallel_scheduler_asset_json(
        "operator_promotion_list"
    )
    device_catalog_template = _hala_parallel_scheduler_asset_json(
        "device_capability_catalog_template"
    )
    device_topology_template = _hala_parallel_scheduler_asset_json(
        "device_topology_snapshot_template"
    )
    workspace_entry = _hala_parallel_scheduler_asset_json("scheduler_workspace_entry")
    runtime_archives = _hala_parallel_scheduler_runtime_archives_cached()
    asset_manifest_names = {
        str(entry.get("asset_name", ""))
        for entry in asset_manifest
    }
    scheduler_asset_names = set(hala_parallel_scheduler_asset_names())
    required_static_objects = (
        "operator_promotion_list",
        "scheduler_workspace_entry",
        "scheduler_foundation_freeze_manifest",
        "scheduler_foundation_packet",
    )
    required_runtime_objects = tuple(_RUNTIME_ARCHIVE_OBJECTS)
    required_mainline_flows = {
        "task_graph_modeling_and_execution",
        "thread_pool_and_work_stealing_tuning",
        "gpu_job_submission_and_reclamation",
    }
    required_coordination_counterparts = {
        "task graph modeling and execution",
        "thread pool and work stealing tuning",
        "self owned scheduler baseline packs",
        "uniform runtime and error model",
    }
    required_recovery_surfaces = {
        "runtime_and_error_model",
        "allocator_and_intermediate_buffers",
        "array_and_tensor_interop",
        "hardware_promotion_and_degradation",
    }
    required_workspace_view_assets = {
        "assets/task_graph_definition_spec.json",
        "assets/thread_pool_config_templates.json",
        "assets/device_capability_catalog_template.json",
        "assets/device_topology_snapshot_template.json",
        "assets/gpu_job_ticket_template.json",
        "assets/operator_promotion_list.json",
        "assets/scheduler_acceptance_gates.json",
        "assets/scheduler_acceptance_samples.json",
        "assets/scheduler_foundation_freeze_manifest.json",
        "assets/scheduler_foundation_packet.json",
        "assets/scheduler_workspace_entry.json",
        "workflow_runtime/task_graph_snapshot.json",
        "workflow_runtime/schedule_log.json",
        "workflow_runtime/scheduler_topology_chain.json",
        "workflow_runtime/device_capability_catalog.json",
        "workflow_runtime/device_topology_snapshot.json",
        "workflow_runtime/gpu_job_ticket.json",
        "workflow_runtime/scheduler_acceptance_profile.json",
        "workflow_runtime/scheduler_acceptance_evidence.json",
    }
    required_workspace_compare_assets = {
        "assets/task_graph_definition_spec.json",
        "assets/thread_pool_config_templates.json",
        "assets/device_capability_catalog_template.json",
        "assets/device_topology_snapshot_template.json",
        "assets/gpu_job_ticket_template.json",
        "assets/operator_promotion_list.json",
        "assets/scheduler_acceptance_gates.json",
        "assets/scheduler_acceptance_samples.json",
        "assets/scheduler_foundation_freeze_manifest.json",
        "assets/scheduler_foundation_packet.json",
        "assets/scheduler_workspace_entry.json",
        "workflow_runtime/task_graph_snapshot.json",
        "workflow_runtime/schedule_log.json",
        "workflow_runtime/scheduler_topology_chain.json",
        "workflow_runtime/device_capability_catalog.json",
        "workflow_runtime/device_topology_snapshot.json",
        "workflow_runtime/gpu_job_ticket.json",
        "workflow_runtime/scheduler_acceptance_profile.json",
        "workflow_runtime/scheduler_acceptance_evidence.json",
    }
    required_workspace_routes = {
        "hala.scheduler.foundation.desktop_workspace": {
            "target": "desktop_shell.workspace",
            "source": "workflow_bundles",
            "object_types": {
                "hala.scheduler_workspace_entry",
                "hala.task_graph_definition_spec",
                "hala.thread_pool_config_template_set",
                "hala.thread_pool_config_template",
                "hala.operator_promotion_list",
                "hala.scheduler_acceptance_gates",
                "hala.scheduler_acceptance_sample_set",
                "hala.scheduler_foundation_freeze_manifest",
                "hala.scheduler_foundation_packet",
                "hala.task_graph_snapshot",
                "hala.schedule_log",
                "hala.scheduler_topology_chain",
                "hala.device_capability_catalog",
                "hala.device_topology_snapshot",
                "hala.gpu_job_ticket",
                "hala.scheduler_acceptance_profile",
                "hala.scheduler_acceptance_evidence",
            },
        },
        "hala.scheduler.foundation.unified_scheduler": {
            "target": "unified_task_scheduler",
            "source": "workflow_runtime",
            "object_types": {
                "hala.task_graph_snapshot",
                "hala.schedule_log",
                "hala.scheduler_topology_chain",
                "hala.device_capability_catalog",
                "hala.device_topology_snapshot",
                "hala.gpu_job_ticket",
                "hala.scheduler_acceptance_profile",
                "hala.scheduler_acceptance_evidence",
            },
        },
        "hala.scheduler.foundation.project_space": {
            "target": "project_space",
            "source": "workflow_bundles",
            "object_types": {
                "hala.scheduler_workspace_entry",
                "hala.task_graph_definition_spec",
                "hala.thread_pool_config_template_set",
                "hala.thread_pool_config_template",
                "hala.operator_promotion_list",
                "hala.scheduler_acceptance_gates",
                "hala.scheduler_acceptance_sample_set",
                "hala.scheduler_foundation_freeze_manifest",
                "hala.scheduler_foundation_packet",
                "hala.task_graph_snapshot",
                "hala.schedule_log",
                "hala.scheduler_topology_chain",
                "hala.device_capability_catalog",
                "hala.device_topology_snapshot",
                "hala.gpu_job_ticket",
                "hala.scheduler_acceptance_profile",
                "hala.scheduler_acceptance_evidence",
            },
        },
    }
    required_workspace_archive_assets = {
        "assets",
        "asset_manifest.json",
        "formal_objects.json",
        "workspace_entry.json",
        "foundation_integrity_report.json",
        "first_usable_readiness_report.json",
        "workflow_runtime",
        "workflow_bundles",
    }
    public_assets = {
        str(item)
        for item in manifest.get("public_assets", ())
    }
    manifest_formal_types = {
        str(item)
        for item in manifest.get("formal_object_types", ())
    }
    formal_object_names = {
        str(item.get("object_name", ""))
        for item in packet.get("formal_objects", ())
    }
    formal_object_types = {
        str(item.get("object_type", ""))
        for item in packet.get("formal_objects", ())
    }
    spec_outputs = {
        str(item)
        for item in spec.get("formal_outputs", ())
    }
    workflow_names = hala_parallel_scheduler_acceptance_sample_names()
    sample_names = {
        str(item.get("sample_name", ""))
        for item in acceptance_samples.get("samples", ())
    }
    acceptance_gate_asset = hala_parallel_scheduler_acceptance_gates()
    acceptance_gate_entries = list(acceptance_gate_asset.get("gates", ()))
    acceptance_gate_axes = {
        str(item.get("axis", ""))
        for item in acceptance_gate_entries
    }
    covered_scenarios = {
        str(item)
        for item in acceptance_gate_asset.get("covered_scenarios", ())
    }
    workflow_name_set = set(sample_names)
    declared_mainline_flows = {
        str(item)
        for item in acceptance_samples.get("mainline_flows_covered", ())
    }
    sample_mainline_flows = {
        str(item.get("mainline_flow", ""))
        for item in acceptance_samples.get("samples", ())
    }
    template_names = {
        str(item.get("template_name", ""))
        for item in thread_pool_templates.get("templates", ())
    }
    required_operator_fields = {
        "operator_id",
        "workflow",
        "kernel_name",
        "current_executor",
        "target_executor",
        "promotion_stage",
        "status",
        "ticket_template_ref",
        "thread_pool_template_ref",
        "benchmark_hook",
        "diagnostic_record",
        "version_trace",
        "blocking_reasons",
        "exit_criteria",
    }
    required_operator_classes = {
        "cpu_microkernel",
        "gpu_kernel",
        "io_assist_operator",
    }
    spec_task_fields = {
        str(item.get("name", ""))
        for item in spec.get("task_fields", ())
    }
    topology_chain_fields = {
        str(item)
        for item in spec.get("topology_chain_fields", ())
    }
    workspace_targets = {
        str(item)
        for item in workspace_entry.get("integration_targets", ())
    }
    workspace_routes = list(workspace_entry.get("routes", ()))
    workspace_view_assets = {
        str(item)
        for item in workspace_entry.get("view_assets", ())
    }
    workspace_compare_assets = {
        str(item)
        for item in workspace_entry.get("compare_assets", ())
    }
    workspace_archive_assets = {
        str(item)
        for item in workspace_entry.get("archive_assets", ())
    }
    coordination_counterparts = {
        str(item.get("counterpart", ""))
        for item in packet.get("coordination_contracts", ())
    }
    recovery_surfaces = {
        str(item.get("scheduler_surface", ""))
        for item in packet.get("shared_foundation_recovery_points", ())
    }
    issues: list[str] = []

    if public_assets != scheduler_asset_names:
        issues.append("foundation manifest public asset set drifted from scheduler asset registry")
    if asset_manifest_names != scheduler_asset_names:
        issues.append("scheduler asset manifest drifted from scheduler asset registry")
    for required_asset in sorted(scheduler_asset_names):
        if required_asset not in public_assets:
            issues.append(f"foundation manifest missing public asset: {required_asset}")
        if required_asset not in asset_manifest_names:
            issues.append(f"asset manifest missing digest entry: {required_asset}")
    for entry in asset_manifest:
        asset_name = str(entry.get("asset_name", ""))
        if not asset_name:
            issues.append("asset manifest entry missing asset_name")
            continue
        if str(entry.get("version", "")) != hala_parallel_scheduler_asset_version(asset_name):
            issues.append(f"asset manifest version drift: {asset_name}")
        if str(entry.get("sha256", "")) != hala_parallel_scheduler_asset_digest(asset_name):
            issues.append(f"asset manifest digest drift: {asset_name}")

    for object_name in required_static_objects:
        if object_name not in formal_object_names:
            issues.append(f"missing formal object: {object_name}")

    for object_type in formal_object_types:
        if object_type and object_type not in manifest_formal_types:
            issues.append(f"foundation manifest missing formal object type: {object_type}")

    for required_task_field in ("preferred_numa_node", "memory_affinity_policy"):
        if required_task_field not in spec_task_fields:
            issues.append(f"task graph spec missing task field: {required_task_field}")
        if required_task_field not in topology_chain_fields:
            issues.append(
                f"topology chain fields missing scheduler diagnostic: {required_task_field}"
            )

    for object_name in required_runtime_objects:
        if object_name not in formal_object_names:
            issues.append(f"missing formal object: {object_name}")
        if object_name not in spec_outputs:
            issues.append(f"task graph spec missing formal output: {object_name}")
        archive = runtime_archives.get(object_name)
        if archive is None:
            issues.append(f"missing runtime archive: {object_name}")
            continue
        if int(archive.get("entry_count", 0)) != len(workflow_names):
            issues.append(
                f"runtime archive entry count mismatch: {object_name}"
            )
        if int(archive.get("workflow_count", 0)) != len(workflow_names):
            issues.append(
                f"runtime archive workflow count mismatch: {object_name}"
            )
        for field_name in (
            "schema_version",
            "freeze_stage",
            "diagnostic_tag",
            "version_trace",
            "runtime_contract",
            "error_contract",
        ):
            if not archive.get(field_name):
                issues.append(
                    f"runtime archive missing metadata field: {object_name}:{field_name}"
                )

    runtime_objects_requiring_shared_contract = {
        "schedule_log": ("diagnostic_tag", "version_trace", "runtime_contract", "error_contract"),
        "gpu_job_ticket": ("diagnostic_tag", "version_trace", "runtime_contract", "error_contract"),
        "scheduler_acceptance_profile": (
            "diagnostic_tag",
            "version_trace",
            "runtime_contract",
            "error_contract",
        ),
    }
    for object_name, required_fields in runtime_objects_requiring_shared_contract.items():
        archive = runtime_archives.get(object_name)
        if archive is None:
            continue
        for entry in archive.get("entries", ()):
            payload = entry.get("payload")
            if not isinstance(payload, Mapping):
                issues.append(f"runtime archive entry missing payload: {object_name}")
                continue
            for field_name in required_fields:
                if not str(payload.get(field_name, "")):
                    workflow_id = str(entry.get("workflow_id", ""))
                    issues.append(
                        f"runtime object missing {field_name}: {object_name}:{workflow_id}"
                    )
    if set(runtime_archives) != set(required_runtime_objects):
        issues.append("runtime archive set drifted from frozen formal output set")

    for required_target in ("desktop_shell.workspace", "unified_task_scheduler", "project_space"):
        if required_target not in workspace_targets:
            issues.append(
                f"scheduler workspace entry missing integration target: {required_target}"
            )
    if len(workspace_routes) < 3:
        issues.append("scheduler workspace entry missing formal route coverage")
    seen_route_ids: set[str] = set()
    for route in workspace_routes:
        route_id = str(route.get("route_id", ""))
        seen_route_ids.add(route_id)
        if not route_id:
            issues.append("scheduler workspace route missing route_id")
        if not str(route.get("target", "")):
            issues.append("scheduler workspace route missing target")
        expected_route = required_workspace_routes.get(route_id)
        if expected_route is not None:
            if str(route.get("target", "")) != expected_route["target"]:
                issues.append(f"scheduler workspace route target drift: {route_id}")
            if str(route.get("source", "")) != expected_route["source"]:
                issues.append(f"scheduler workspace route source drift: {route_id}")
        route_object_types = {
            str(item)
            for item in route.get("object_types", ())
        }
        if not route_object_types:
            issues.append(
                f"scheduler workspace route missing object_types: {route_id}"
            )
        if expected_route is not None:
            expected_route_object_types = expected_route["object_types"]
            for object_type in sorted(expected_route_object_types - route_object_types):
                issues.append(
                    f"scheduler workspace route missing object_type: {route_id}: {object_type}"
                )
            for object_type in sorted(route_object_types - expected_route_object_types):
                issues.append(
                    f"scheduler workspace route has unexpected object_type: {route_id}: {object_type}"
                )
    for route_id in sorted(
        set(required_workspace_routes) - seen_route_ids
    ):
        issues.append(f"scheduler workspace route missing frozen coverage: {route_id}")

    for required_asset in required_workspace_view_assets:
        if required_asset not in workspace_view_assets:
            issues.append(
                f"scheduler workspace entry missing view asset: {required_asset}"
            )
    for required_asset in required_workspace_compare_assets:
        if required_asset not in workspace_compare_assets:
            issues.append(
                f"scheduler workspace entry missing compare asset: {required_asset}"
            )
    for required_asset in required_workspace_archive_assets:
        if required_asset not in workspace_archive_assets:
            issues.append(
                f"scheduler workspace entry missing archive asset: {required_asset}"
            )

    for counterpart in required_coordination_counterparts:
        if counterpart not in coordination_counterparts:
            issues.append(
                f"scheduler foundation packet missing coordination contract: {counterpart}"
            )
    for surface in required_recovery_surfaces:
        if surface not in recovery_surfaces:
            issues.append(
                f"scheduler foundation packet missing recovery point: {surface}"
            )

    if declared_mainline_flows != required_mainline_flows:
        issues.append("scheduler acceptance samples missing mainline flow coverage")
    if sample_mainline_flows != required_mainline_flows:
        issues.append("scheduler acceptance sample entries do not cover all mainline flows")
    if covered_scenarios != sample_names:
        issues.append("scheduler acceptance gates covered scenarios drifted from sample set")
    if acceptance_gate_axes != set(_SCHEDULER_ACCEPTANCE_GATE_AXES):
        issues.append("scheduler acceptance gates do not cover required axes")
    seen_gate_axes: set[str] = set()
    seen_gate_metrics: set[str] = set()
    for gate in acceptance_gate_entries:
        axis = str(gate.get("axis", ""))
        metric = str(gate.get("metric", ""))
        threshold_type = str(gate.get("threshold_type", ""))
        if not axis:
            issues.append("scheduler acceptance gate missing axis")
        elif axis in seen_gate_axes:
            issues.append(f"scheduler acceptance gate axis duplicated: {axis}")
        else:
            seen_gate_axes.add(axis)
        if not metric:
            issues.append("scheduler acceptance gate missing metric")
        elif metric in seen_gate_metrics:
            issues.append(f"scheduler acceptance gate metric duplicated: {metric}")
        else:
            seen_gate_metrics.add(metric)
        if threshold_type not in _SCHEDULER_ACCEPTANCE_THRESHOLD_TYPES:
            issues.append(
                f"scheduler acceptance gate uses unsupported threshold type: {axis}"
            )
        if not str(gate.get("unit", "")):
            issues.append(f"scheduler acceptance gate missing unit: {axis}")
        pass_value = gate.get("pass_value")
        stretch_goal = gate.get("stretch_goal")
        try:
            pass_value_number = float(pass_value)
            stretch_goal_number = float(stretch_goal)
        except (TypeError, ValueError):
            issues.append(
                f"scheduler acceptance gate missing numeric threshold: {axis}"
            )
            continue
        if stretch_goal_number < pass_value_number:
            issues.append(
                f"scheduler acceptance gate stretch goal below pass value: {axis}"
            )

    operator_count = int(operator_promotion_list.get("operator_count", 0))
    operator_entries = list(operator_promotion_list.get("operators", ()))
    if operator_count != len(operator_entries):
        issues.append("operator promotion list operator_count does not match operators")
    if str(operator_promotion_list.get("ticket_template_asset_ref", "")) != (
        "assets/gpu_job_ticket_template.json"
    ):
        issues.append("operator promotion list missing gpu job ticket template binding")
    if str(operator_promotion_list.get("thread_pool_template_asset_ref", "")) != (
        "assets/thread_pool_config_templates.json"
    ):
        issues.append("operator promotion list missing thread pool template binding")

    operator_field_names = {
        str(item) for item in operator_promotion_list.get("required_fields", ())
    }
    if operator_field_names != required_operator_fields:
        issues.append("operator promotion list required_fields mismatch")

    operator_classes = {
        str(item)
        for item in operator_promotion_list.get("candidate_class_coverage", ())
    }
    if not required_operator_classes.issubset(operator_classes):
        issues.append("operator promotion list missing candidate class coverage")

    operator_workflows = {
        str(item) for item in operator_promotion_list.get("workflow_scope", ())
    }
    if operator_workflows != workflow_name_set:
        issues.append("operator promotion list missing workflow scope coverage")

    bound_operator_classes: set[str] = set()
    bound_operator_workflows: set[str] = set()
    thread_pool_ref_prefix = "assets/thread_pool_config_templates.json#/templates/"
    for operator in operator_entries:
        operator_id = str(operator.get("operator_id", ""))
        missing_fields = [
            field_name
            for field_name in sorted(required_operator_fields)
            if field_name not in operator
        ]
        if missing_fields:
            issues.append(
                f"operator promotion candidate missing fields: {operator_id or '<unknown>'}"
            )
            continue

        candidate_class = str(operator.get("candidate_class", ""))
        if candidate_class:
            bound_operator_classes.add(candidate_class)
        workflow = str(operator.get("workflow", ""))
        if workflow:
            bound_operator_workflows.add(workflow)
        if workflow not in workflow_name_set:
            issues.append(f"operator promotion candidate references unknown workflow: {operator_id}")

        ticket_template_ref = str(operator.get("ticket_template_ref", ""))
        if ticket_template_ref != "assets/gpu_job_ticket_template.json":
            issues.append(
                f"operator promotion candidate missing gpu ticket template ref: {operator_id}"
            )

        thread_pool_template_ref = str(operator.get("thread_pool_template_ref", ""))
        if not thread_pool_template_ref.startswith(thread_pool_ref_prefix):
            issues.append(
                f"operator promotion candidate missing thread pool template ref: {operator_id}"
            )
        else:
            template_name = thread_pool_template_ref.removeprefix(thread_pool_ref_prefix)
            if template_name not in template_names:
                issues.append(
                    f"operator promotion candidate references unknown thread pool template: {operator_id}"
                )
            if workflow and template_name != workflow:
                issues.append(
                    f"operator promotion candidate workflow/template mismatch: {operator_id}"
                )

        if not str(operator.get("benchmark_hook", "")):
            issues.append(f"operator promotion candidate missing benchmark hook: {operator_id}")
        if len(list(operator.get("blocking_reasons", ()))) == 0:
            issues.append(
                f"operator promotion candidate missing blocking reasons: {operator_id}"
            )
        if len(list(operator.get("exit_criteria", ()))) == 0:
            issues.append(
                f"operator promotion candidate missing exit criteria: {operator_id}"
            )

        diagnostic_record = operator.get("diagnostic_record", {})
        if not isinstance(diagnostic_record, Mapping):
            issues.append(
                f"operator promotion candidate missing diagnostic record: {operator_id}"
            )
        else:
            for field_name in (
                "record_id",
                "diagnostic_tag",
                "acceptance_profile_ref",
                "acceptance_evidence_ref",
                "last_validated_status",
                "version_trace",
            ):
                if not str(diagnostic_record.get(field_name, "")):
                    issues.append(
                        f"operator promotion candidate diagnostic missing {field_name}: {operator_id}"
                    )

        version_trace = operator.get("version_trace", {})
        if not isinstance(version_trace, Mapping):
            issues.append(f"operator promotion candidate missing version trace: {operator_id}")
        else:
            for field_name in (
                "asset_version",
                "source_workflow",
                "source_thread_pool_template",
                "source_ticket_template",
                "change_scope",
            ):
                if not str(version_trace.get(field_name, "")):
                    issues.append(
                        f"operator promotion candidate version trace missing {field_name}: {operator_id}"
                    )
            if (
                workflow
                and str(version_trace.get("source_workflow", "")) != workflow
            ):
                issues.append(
                    f"operator promotion candidate version trace workflow mismatch: {operator_id}"
                )
            if str(version_trace.get("source_ticket_template", "")) != (
                "gpu_job_ticket_template"
            ):
                issues.append(
                    f"operator promotion candidate version trace missing ticket template source: {operator_id}"
                )

    if not required_operator_classes.issubset(bound_operator_classes):
        issues.append("operator promotion candidates do not cover required classes")
    if bound_operator_workflows != workflow_name_set:
        issues.append("operator promotion candidates do not cover all scheduler workflows")

    for workflow in packet.get("workflows", ()):
        workflow_id = str(workflow.get("workflow_id", ""))
        if str(workflow.get("thread_pool_template", "")) not in template_names:
            issues.append(f"workflow references unknown thread pool template: {workflow_id}")
        outputs = {
            str(item)
            for item in workflow.get("outputs", ())
        }
        for object_name in required_runtime_objects:
            if object_name not in outputs:
                issues.append(
                    f"workflow output missing {object_name}: {workflow_id}"
                )
        if "scheduler_workspace_entry" not in outputs:
            issues.append(
                f"workflow output missing scheduler_workspace_entry: {workflow_id}"
            )

        runtime = _hala_parallel_scheduler_workflow_runtime_cached(workflow_id)
        profile = runtime["scheduler_acceptance_profile"]
        evidence = runtime["scheduler_acceptance_evidence"]
        device_catalog = runtime["device_capability_catalog"]
        if not bool(profile.get("passes")):
            issues.append(f"acceptance profile failed: {workflow_id}")
        if str(evidence.get("object_type", "")) != "hala.scheduler_acceptance_evidence":
            issues.append(
                f"acceptance evidence missing formal object type: {workflow_id}"
            )
        if not bool(evidence.get("snapshot_passes")):
            issues.append(f"snapshot evidence failed: {workflow_id}")
        if not bool(evidence.get("topology_passes")):
            issues.append(f"topology evidence failed: {workflow_id}")
        if not bool(evidence.get("trace_passes")):
            issues.append(f"trace evidence failed: {workflow_id}")

        for gate in profile.get("gates", ()):
            observed_value = float(gate.get("observed_value", 0.0))
            minimum_pass = float(gate.get("minimum_pass", 0.0))
            if observed_value < minimum_pass:
                issues.append(
                    f"acceptance gate below minimum for {workflow_id}: {gate.get('label', '')}"
                )

        if not str(device_catalog.get("catalog_trace_id", "")):
            issues.append(f"device catalog missing catalog_trace_id: {workflow_id}")
        if not str(device_catalog.get("provenance", "")):
            issues.append(f"device catalog missing provenance: {workflow_id}")

    for template in thread_pool_templates.get("templates", ()):
        template_name = str(template.get("template_name", ""))
        if not template_name:
            issues.append("thread pool template missing template_name")
            continue
        if not str(template.get("workflow", "")):
            issues.append(f"thread pool template missing workflow: {template_name}")
        mainline_flow = str(template.get("mainline_flow", ""))
        if mainline_flow not in required_mainline_flows:
            issues.append(f"thread pool template missing mainline flow: {template_name}")
        acceptance_sample = str(template.get("acceptance_sample", ""))
        if acceptance_sample not in sample_names:
            issues.append(
                f"thread pool template references unknown acceptance sample: {template_name}"
            )
        if not str(template.get("gpu_submission", {}).get("fallback", "")):
            issues.append(f"thread pool template missing gpu fallback: {template_name}")
        if "allow_cross_node_steal" not in dict(template.get("numa", {})):
            issues.append(
                f"thread pool template missing numa cross-node steal flag: {template_name}"
            )
        degradation_path = list(template.get("degradation_path", ()))
        if len(degradation_path) == 0:
            issues.append(f"thread pool template missing degradation path: {template_name}")

    for sample_name in workflow_names:
        sample = hala_parallel_scheduler_acceptance_sample(sample_name)
        if str(sample.get("thread_pool_template", "")) not in template_names:
            issues.append(
                f"acceptance sample references unknown thread pool template: {sample_name}"
            )
        if str(sample.get("mainline_flow", "")) not in required_mainline_flows:
            issues.append(
                f"acceptance sample missing mainline flow: {sample_name}"
            )
        for task in sample.get("graph", {}).get("tasks", ()):
            try:
                _hala_parallel_scheduler_preferred_numa_node(task)
                _hala_parallel_scheduler_memory_affinity_policy(task)
            except ValueError as exc:
                issues.append(str(exc))

    catalog_metadata = dict(device_catalog_template.get("metadata", {}))
    if not str(catalog_metadata.get("catalog_trace_id", "")):
        issues.append("device capability catalog metadata missing catalog_trace_id")
    if not str(catalog_metadata.get("provenance", "")):
        issues.append("device capability catalog metadata missing provenance")

    diagnostic_record_schema = dict(
        dict(device_catalog_template.get("entry_schema", {})).get(
            "diagnostic_record_schema",
            {},
        )
    )
    required_diagnostic_record_fields = {
        str(item)
        for item in diagnostic_record_schema.get("required_fields", ())
    }
    for field_name in (
        "record_id",
        "diagnostic_tag",
        "captured_at_unix_us",
        "probe_status",
        "summary",
        "version_trace",
    ):
        if field_name not in required_diagnostic_record_fields:
            issues.append(
                f"device capability diagnostic record schema missing field: {field_name}"
            )

    for entry in device_catalog_template.get("sample_entries", ()):
        capability_id = int(entry.get("capability_id", 0))
        if not str(entry.get("version_trace", "")):
            issues.append(
                f"device capability entry missing version_trace: {capability_id}"
            )
        if not str(entry.get("probe_source", "")):
            issues.append(f"device capability entry missing probe_source: {capability_id}")
        diagnostic_record = entry.get("diagnostic_record", {})
        if not isinstance(diagnostic_record, Mapping):
            issues.append(
                f"device capability entry missing diagnostic record: {capability_id}"
            )
            continue
        for field_name in sorted(required_diagnostic_record_fields):
            if field_name not in diagnostic_record:
                issues.append(
                    f"device capability diagnostic missing {field_name}: {capability_id}"
                )
        if str(diagnostic_record.get("version_trace", "")) != str(
            entry.get("version_trace", "")
        ):
            issues.append(
                f"device capability diagnostic version trace mismatch: {capability_id}"
            )
        if diagnostic_record.get("captured_at_unix_us") != entry.get("last_probe_unix_us"):
            issues.append(
                f"device capability diagnostic capture timestamp mismatch: {capability_id}"
            )
        if str(diagnostic_record.get("probe_status", "")) != str(
            entry.get("last_status", "")
        ):
            issues.append(
                f"device capability diagnostic probe status mismatch: {capability_id}"
            )

    node_schema = dict(device_topology_template.get("node_schema", {}))
    required_node_fields = {
        str(item)
        for item in node_schema.get("required_fields", ())
    }
    for field_name in ("version_trace", "probe_source"):
        if field_name not in required_node_fields:
            issues.append(f"device topology node schema missing field: {field_name}")

    return {
        "object_type": "hala.scheduler_foundation_integrity_report",
        "passes": len(issues) == 0,
        "issue_count": len(issues),
        "issues": issues,
        "checked_workflows": list(workflow_names),
        "checked_template_count": len(template_names),
        "checked_device_capability_count": len(
            list(device_catalog_template.get("sample_entries", ()))
        ),
        "required_static_objects": list(required_static_objects),
        "required_runtime_objects": list(required_runtime_objects),
        "formal_object_count": len(formal_object_names),
        "runtime_archive_count": len(runtime_archives),
    }


def hala_parallel_scheduler_foundation_is_consistent() -> bool:
    return bool(hala_parallel_scheduler_foundation_integrity_report()["passes"])


def hala_parallel_scheduler_workflow_bundle_names() -> tuple[str, ...]:
    return hala_parallel_scheduler_acceptance_sample_names()


@lru_cache(maxsize=None)
def _hala_parallel_scheduler_workflow_bundle_cached(name: str) -> Dict[str, Any]:
    return {
        "workflow_id": name,
        "task_graph_definition_spec": (
            hala_parallel_scheduler_task_graph_definition_spec()
        ),
        "thread_pool_template": hala_parallel_thread_pool_template(name),
        "device_capability_catalog_template": (
            hala_parallel_scheduler_device_capability_catalog_template()
        ),
        "device_topology_snapshot_template": (
            hala_parallel_scheduler_device_topology_snapshot_template()
        ),
        "gpu_job_ticket_template": hala_parallel_scheduler_gpu_job_ticket_template(),
        "operator_promotion_list": hala_parallel_scheduler_operator_promotion_list(),
        "workspace_entry": hala_parallel_scheduler_workspace_entry(),
        "acceptance_gates": hala_parallel_scheduler_acceptance_gates(),
        "acceptance_sample": hala_parallel_scheduler_acceptance_sample(name),
        "foundation_manifest": hala_parallel_scheduler_foundation_manifest(),
        "foundation_packet": hala_parallel_scheduler_foundation_packet(),
        "foundation_integrity_report": hala_parallel_scheduler_foundation_integrity_report(),
        "first_usable_readiness_report": (
            hala_parallel_scheduler_first_usable_readiness_report()
        ),
        "workflow_runtime_summary": (
            hala_parallel_scheduler_workflow_runtime_summary(name)
        ),
        "asset_manifest": hala_parallel_scheduler_asset_manifest(),
        "formal_objects": hala_parallel_scheduler_formal_objects(),
        "workflow_runtime": hala_parallel_scheduler_workflow_runtime(name),
    }


def hala_parallel_scheduler_workflow_bundle(name: str) -> Dict[str, Any]:
    return copy.deepcopy(_hala_parallel_scheduler_workflow_bundle_cached(name))


def hala_parallel_scheduler_workflow_bundles() -> Dict[str, Dict[str, Any]]:
    return {
        workflow_name: hala_parallel_scheduler_workflow_bundle(workflow_name)
        for workflow_name in hala_parallel_scheduler_workflow_bundle_names()
    }


def hala_parallel_archive_scheduler_workspace(root: Union[str, Path]) -> Dict[str, str]:
    root_path = Path(root)
    formal_object_payload_root = root_path / "formal_object_payloads"
    workflow_runtime_root = root_path / "workflow_runtime"
    bundle_root = root_path / "workflow_bundles"

    root_path.mkdir(parents=True, exist_ok=True)
    formal_object_payload_root.mkdir(parents=True, exist_ok=True)
    workflow_runtime_root.mkdir(parents=True, exist_ok=True)
    bundle_root.mkdir(parents=True, exist_ok=True)

    written = {
        f"asset:{name}": path
        for name, path in hala_parallel_archive_scheduler_assets(root_path / "assets").items()
    }

    asset_manifest_path = root_path / "asset_manifest.json"
    asset_manifest_path.write_text(
        _hala_parallel_scheduler_canonical(hala_parallel_scheduler_asset_manifest()),
        encoding="utf-8",
    )
    written["asset_manifest"] = str(asset_manifest_path)

    formal_objects_path = root_path / "formal_objects.json"
    formal_objects_path.write_text(
        _hala_parallel_scheduler_canonical(hala_parallel_scheduler_formal_objects()),
        encoding="utf-8",
    )
    written["formal_objects"] = str(formal_objects_path)

    for formal_object in hala_parallel_scheduler_formal_objects():
        object_name = str(formal_object.get("object_name", ""))
        payload = hala_parallel_scheduler_formal_object_payload(object_name)
        if payload is None:
            continue
        payload_path = formal_object_payload_root / (
            object_name.replace("\\", "__").replace("/", "__") + ".json"
        )
        payload_path.write_text(
            _hala_parallel_scheduler_canonical(payload),
            encoding="utf-8",
        )
        written[f"formal_object_payload:{object_name}"] = str(payload_path)

    workspace_entry_path = root_path / "workspace_entry.json"
    workspace_entry_path.write_text(
        _hala_parallel_scheduler_canonical(hala_parallel_scheduler_workspace_entry()),
        encoding="utf-8",
    )
    written["workspace_entry"] = str(workspace_entry_path)

    integrity_report_path = root_path / "foundation_integrity_report.json"
    integrity_report_path.write_text(
        _hala_parallel_scheduler_canonical(
            hala_parallel_scheduler_foundation_integrity_report()
        ),
        encoding="utf-8",
    )
    written["foundation_integrity_report"] = str(integrity_report_path)

    first_usable_report_path = root_path / "first_usable_readiness_report.json"
    first_usable_report_path.write_text(
        _hala_parallel_scheduler_canonical(
            hala_parallel_scheduler_first_usable_readiness_report()
        ),
        encoding="utf-8",
    )
    written["first_usable_readiness_report"] = str(first_usable_report_path)

    runtime_summary_path = root_path / "workflow_runtime_summary.json"
    runtime_summary_path.write_text(
        _hala_parallel_scheduler_canonical(
            hala_parallel_scheduler_workflow_runtime_summaries()
        ),
        encoding="utf-8",
    )
    written["workflow_runtime_summary"] = str(runtime_summary_path)

    for archive_name in hala_parallel_scheduler_runtime_archive_names():
        archive_path = workflow_runtime_root / f"{archive_name}.json"
        archive_path.write_text(
            _hala_parallel_scheduler_canonical(
                hala_parallel_scheduler_runtime_archive(archive_name)
            ),
            encoding="utf-8",
        )
        written[f"runtime_archive:{archive_name}"] = str(archive_path)

    for workflow_name, bundle in hala_parallel_scheduler_workflow_bundles().items():
        bundle_path = bundle_root / f"{workflow_name}.json"
        bundle_path.write_text(
            _hala_parallel_scheduler_canonical(bundle),
            encoding="utf-8",
        )
        written[f"workflow_bundle:{workflow_name}"] = str(bundle_path)

    return written


TASK_GRAPH_DEFINITION_SPEC = hala_parallel_scheduler_task_graph_definition_spec()
THREAD_POOL_CONFIG_TEMPLATES = hala_parallel_scheduler_asset(
    "thread_pool_config_templates"
)
DEVICE_CAPABILITY_CATALOG_TEMPLATE = (
    hala_parallel_scheduler_device_capability_catalog_template()
)
DEVICE_TOPOLOGY_SNAPSHOT_TEMPLATE = (
    hala_parallel_scheduler_device_topology_snapshot_template()
)
GPU_JOB_TICKET_TEMPLATE = hala_parallel_scheduler_gpu_job_ticket_template()
OPERATOR_PROMOTION_LIST = hala_parallel_scheduler_operator_promotion_list()
SCHEDULER_WORKSPACE_ENTRY = hala_parallel_scheduler_workspace_entry()
SCHEDULER_WORKSPACE_ROUTES = hala_parallel_scheduler_workspace_routes()
SCHEDULER_ACCEPTANCE_GATES = hala_parallel_scheduler_acceptance_gates()
SCHEDULER_ACCEPTANCE_SAMPLES = hala_parallel_scheduler_acceptance_samples()
SCHEDULER_FOUNDATION_FREEZE_MANIFEST = hala_parallel_scheduler_foundation_manifest()
SCHEDULER_FOUNDATION_PACKET = hala_parallel_scheduler_foundation_packet()
SCHEDULER_ASSET_MANIFEST = hala_parallel_scheduler_asset_manifest()
SCHEDULER_RUNTIME_ARCHIVES = hala_parallel_scheduler_runtime_archives()
SCHEDULER_FORMAL_OBJECTS = hala_parallel_scheduler_formal_objects()
SCHEDULER_PUBLIC_CAPABILITIES = hala_parallel_scheduler_public_capabilities()
SCHEDULER_INTERNAL_VALIDATION_CAPABILITIES = (
    hala_parallel_scheduler_internal_validation_capabilities()
)
SCHEDULER_CAPABILITY_COMMITMENTS = hala_parallel_scheduler_capability_commitments()
SCHEDULER_COORDINATION_CONTRACTS = hala_parallel_scheduler_coordination_contracts()
SCHEDULER_PENDING_PROMOTION_CAPABILITY_IDS = (
    hala_parallel_scheduler_pending_promotion_capability_ids()
)
SCHEDULER_STAGE_DELIVERABLES = hala_parallel_scheduler_stage_deliverables()
SCHEDULER_SHARED_FOUNDATION_RECOVERY_POINTS = (
    hala_parallel_scheduler_shared_foundation_recovery_points()
)
SCHEDULER_EXTERNAL_BRIDGES = hala_parallel_scheduler_external_bridges()
SCHEDULER_INTEGRATION_TARGETS = hala_parallel_scheduler_integration_targets()
SCHEDULER_ROLE_TARGETS = hala_parallel_scheduler_role_targets()
SCHEDULER_REFERENCE_PROFILES = hala_parallel_scheduler_reference_profiles()
SCHEDULER_HARDWARE_EVALUATION_LANES = (
    hala_parallel_scheduler_hardware_evaluation_lanes()
)
SCHEDULER_PHASE_PROGRESSION = hala_parallel_scheduler_phase_progression()
SCHEDULER_DELIVERY_COVERAGE = hala_parallel_scheduler_delivery_coverage()
SCHEDULER_FOUNDATION_INTEGRITY_REPORT = hala_parallel_scheduler_foundation_integrity_report()
SCHEDULER_FIRST_USABLE_READINESS_REPORT = (
    hala_parallel_scheduler_first_usable_readiness_report()
)
SCHEDULER_WORKFLOW_RUNTIME_SUMMARIES = (
    hala_parallel_scheduler_workflow_runtime_summaries()
)
SCHEDULER_WORKFLOW_BUNDLES = hala_parallel_scheduler_workflow_bundles()
