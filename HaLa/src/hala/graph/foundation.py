"""Foundation-freeze objects for HaLa graph storage and compression."""

from __future__ import annotations

from collections.abc import Iterator, Mapping as MappingABC
import io
import json
import hashlib
import struct
import tempfile
from dataclasses import dataclass, fields
from functools import lru_cache
from pathlib import Path
from types import MappingProxyType
from typing import TYPE_CHECKING, Any, Dict, List, Mapping, Optional, Sequence, Tuple
import xml.etree.ElementTree as ET

from hala._paths import hala_resource_root
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity

if TYPE_CHECKING:
    from hala.graph.core import Graph


GRAPH_FOUNDATION_PACKET = "P1-GRAPH-FOUNDATION-001"
GRAPH_FOUNDATION_STAGE = "base_freeze"
GRAPH_FOUNDATION_VERSION = "graph.foundation.v1"
GRAPH_FROZEN_ASSET_NAMES = (
    "foundation_packet",
    "acceptance_manifest",
    "template_bundle",
    "public_samples",
    "table_contracts",
    "hardware_plans",
    "knowledge_graph_template",
    "transport_replay_template",
    "community_report_template",
    "knowledge_graph_warehouse",
    "transport_graph_warehouse",
    "transport_dynamic_replay",
    "transport_replayed_graph_warehouse",
    "transport_path_task",
    "transport_flow_benchmark",
    "community_network_warehouse",
    "community_report",
)
GRAPH_FROZEN_ASSET_PATHS = MappingProxyType(
    {
        "foundation_packet": "rsrc/hala-graph/assets/graph_foundation_freeze.json",
        "acceptance_manifest": "rsrc/hala-graph/assets/graph_acceptance_manifest.json",
        "template_bundle": "rsrc/hala-graph/assets/graph_template_bundle.json",
        "public_samples": "rsrc/hala-graph/assets/graph_public_samples.json",
        "table_contracts": "rsrc/hala-graph/assets/graph_table_contracts.json",
        "hardware_plans": "rsrc/hala-graph/assets/graph_hardware_plans.json",
        "knowledge_graph_template": "rsrc/hala-graph/assets/knowledge_graph_template.json",
        "transport_replay_template": "rsrc/hala-graph/assets/transport_replay_template.json",
        "community_report_template": "rsrc/hala-graph/assets/community_report_template.json",
        "knowledge_graph_warehouse": "rsrc/hala-graph/assets/knowledge_graph_warehouse.json",
        "transport_graph_warehouse": "rsrc/hala-graph/assets/transport_graph_warehouse.json",
        "transport_dynamic_replay": "rsrc/hala-graph/assets/transport_dynamic_replay.json",
        "transport_replayed_graph_warehouse": (
            "rsrc/hala-graph/assets/transport_replayed_graph_warehouse.json"
        ),
        "transport_path_task": "rsrc/hala-graph/assets/transport_path_task.json",
        "transport_flow_benchmark": "rsrc/hala-graph/assets/transport_flow_benchmark.json",
        "community_network_warehouse": "rsrc/hala-graph/assets/community_network_warehouse.json",
        "community_report": "rsrc/hala-graph/assets/community_report.json",
    }
)

_GRAPH_BINARY_MAGIC = b"HLAGBIN1"
_GRAPH_BINARY_VERSION = 1
_GRAPH_BINARY_ID_BYTES = 64
_GRAPH_BINARY_NAME_BYTES = 64
_GRAPH_BINARY_TAG_BYTES = 32
_GRAPH_BINARY_TEXT_BYTES = 96
_GRAPH_BINARY_LONG_TEXT_BYTES = 192
_GRAPH_BINARY_FIELD_NAME_BYTES = 32
_GRAPH_BINARY_FIELD_META_BYTES = 16
_GRAPH_BINARY_OBJECT_KIND_IDS = {"graph_object_warehouse": 1}
_GRAPH_BINARY_OBJECT_KIND_NAMES = {
    value: key for key, value in _GRAPH_BINARY_OBJECT_KIND_IDS.items()
}
_GRAPH_BINARY_SOURCE_FORMAT_IDS = {
    "none": 0,
    "graphml": 1,
    "gexf": 2,
    "csr_binary": 3,
    "csc_binary": 4,
    "node_table": 5,
    "edge_table": 6,
}
_GRAPH_TABLE_CONTROL_COLUMNS = {
    "node_table": ("node_id", "active"),
    "edge_table": ("src", "dst", "weight", "active", "time_begin", "time_end"),
}
_GRAPH_BINARY_SOURCE_FORMAT_NAMES = {
    value: key for key, value in _GRAPH_BINARY_SOURCE_FORMAT_IDS.items()
}
_GRAPH_BINARY_ATTR_TYPE_IDS = {
    "empty": 0,
    "float64": 1,
    "int64": 2,
    "text_utf8": 3,
    "bool": 4,
}
_GRAPH_BINARY_ATTR_TYPE_NAMES = {
    value: key for key, value in _GRAPH_BINARY_ATTR_TYPE_IDS.items()
}


def _plain_value(value: Any) -> Any:
    if hasattr(value, "to_dict"):
        return value.to_dict()
    if isinstance(value, tuple):
        return [_plain_value(item) for item in value]
    if isinstance(value, list):
        return [_plain_value(item) for item in value]
    if isinstance(value, dict):
        return {key: _plain_value(item) for key, item in value.items()}
    return value


def _dataclass_to_dict(value: Any) -> Dict[str, Any]:
    return {field.name: _plain_value(getattr(value, field.name)) for field in fields(value)}


def _workspace_record(kind: str, version_tag: str, payload: Any) -> Dict[str, Any]:
    return {
        "artifact_family": "graph",
        "artifact_kind": kind,
        "version_tag": version_tag,
        "payload": payload.to_dict(),
    }


def _project_root() -> Path:
    return hala_resource_root(__file__).parent


def _asset_dir() -> Path:
    return hala_resource_root(__file__, "hala-graph", "assets")


def _load_json(path: str | Path) -> Dict[str, Any]:
    return json.loads(Path(path).read_text(encoding="utf-8"))


def _canonical_json(payload: Any) -> str:
    return json.dumps(_plain_value(payload), ensure_ascii=False, sort_keys=True, separators=(",", ":"))


def _diagnostic_tuple(items: Sequence[Mapping[str, Any]]) -> Tuple[DiagnosticRecord, ...]:
    diagnostics = []
    for item in items:
        severity = DiagnosticSeverity(str(item.get("severity", "info")))
        diagnostics.append(
            DiagnosticRecord(
                code=str(item.get("code", "HALA_GRAPH_INFO")),
                severity=severity,
                message=str(item.get("message", "")),
                context=dict(item.get("context", {})),
            )
        )
    return tuple(diagnostics)


def _xml_escape(text: str) -> str:
    return (
        text.replace("&", "&amp;")
        .replace("<", "&lt;")
        .replace(">", "&gt;")
        .replace('"', "&quot;")
        .replace("'", "&apos;")
    )


def _xml_local_name(tag: str) -> str:
    if "}" in tag:
        return tag.rsplit("}", 1)[-1]
    return tag


def _parse_typed_value(kind: str, value: str) -> Any:
    text = value.strip()
    if kind == "float64":
        return float(text)
    if kind == "int64":
        return int(text)
    if kind == "bool":
        normalized = text.lower()
        if normalized in {"true", "1"}:
            return True
        if normalized in {"false", "0"}:
            return False
        raise ValueError(f"unsupported boolean value {value!r}")
    return text


def _coerce_bool_flag(value: Any, *, field_name: str, default: Optional[bool] = None) -> bool:
    if value is None:
        if default is None:
            raise ValueError(f"missing boolean field {field_name!r}")
        return default
    if isinstance(value, bool):
        return value
    if isinstance(value, (int, float)) and value in {0, 0.0, 1, 1.0}:
        return bool(value)
    if isinstance(value, str):
        normalized = value.strip().lower()
        if normalized in {"true", "1", "yes", "y"}:
            return True
        if normalized in {"false", "0", "no", "n"}:
            return False
    raise ValueError(f"invalid boolean value for field {field_name!r}: {value!r}")


def _coerce_int_field(value: Any, *, field_name: str, default: Optional[int] = None) -> int:
    if value is None:
        if default is None:
            raise ValueError(f"missing integer field {field_name!r}")
        return default
    try:
        return int(value)
    except (TypeError, ValueError) as exc:
        raise ValueError(f"invalid integer value for field {field_name!r}: {value!r}") from exc


def _coerce_float_field(
    value: Any,
    *,
    field_name: str,
    default: Optional[float] = None,
) -> float:
    if value is None:
        if default is None:
            raise ValueError(f"missing float field {field_name!r}")
        return default
    try:
        return float(value)
    except (TypeError, ValueError) as exc:
        raise ValueError(f"invalid float value for field {field_name!r}: {value!r}") from exc


def _coerce_table_field_value(field: "GraphTableField", value: Any) -> Any:
    if value is None:
        return None
    if field.kind == "float64":
        return _coerce_float_field(value, field_name=field.name)
    if field.kind == "int64":
        return _coerce_int_field(value, field_name=field.name)
    if field.kind == "bool":
        return _coerce_bool_flag(value, field_name=field.name)
    if field.kind == "text_utf8":
        return str(value)
    if isinstance(value, str):
        return _parse_typed_value(field.kind, value)
    return value


def _edge_key(directed: bool, src: int, dst: int) -> Tuple[int, int]:
    if directed or src <= dst:
        return src, dst
    return dst, src


def _fnv1a64() -> int:
    return 1469598103934665603


def _fnv1a_bytes(hash_value: int, data: bytes) -> int:
    for byte in data:
        hash_value ^= byte
        hash_value = (hash_value * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return hash_value


def _graph_binary_pack_text(text: str, size: int) -> bytes:
    raw = str(text).encode("utf-8")
    if len(raw) >= size:
        raw = raw[: size - 1]
        while raw:
            try:
                raw.decode("utf-8")
                break
            except UnicodeDecodeError:
                raw = raw[:-1]
    return raw.ljust(size, b"\0")


def _graph_binary_ensure_bytes(view: memoryview, offset: int, size: int) -> None:
    if offset < 0 or size < 0 or offset + size > len(view):
        raise ValueError("graph binary payload is truncated")


def _graph_binary_unpack(view: memoryview, offset: int, fmt: str) -> Tuple[Any, int]:
    size = struct.calcsize(fmt)
    _graph_binary_ensure_bytes(view, offset, size)
    values = struct.unpack_from(fmt, view, offset)
    return (values[0] if len(values) == 1 else values), offset + size


def _graph_binary_unpack_text(view: memoryview, offset: int, size: int) -> Tuple[str, int]:
    _graph_binary_ensure_bytes(view, offset, size)
    raw = bytes(view[offset : offset + size]).split(b"\0", 1)[0]
    return raw.decode("utf-8"), offset + size


def _graph_binary_context_int(context: Mapping[str, Any], key: str, default: int) -> int:
    try:
        return int(context.get(key, default))
    except (TypeError, ValueError):
        return default


def _graph_binary_diagnostic_status(record: DiagnosticRecord) -> int:
    context = record.context if isinstance(record.context, MappingABC) else {}
    if "status" in context:
        return _graph_binary_context_int(context, "status", 0)
    if record.severity == DiagnosticSeverity.INFO:
        return 0
    if record.severity == DiagnosticSeverity.WARNING:
        return 1
    return -1


def _graph_binary_status_severity(status: int) -> DiagnosticSeverity:
    if status < 0:
        return getattr(DiagnosticSeverity, "ERROR", DiagnosticSeverity.WARNING)
    if status > 0:
        return DiagnosticSeverity.WARNING
    return DiagnosticSeverity.INFO


@dataclass(frozen=True)
class GraphMetadata:
    schema_version: int
    revision: int
    lineage_revision: int
    object_kind: str
    source_format: str
    directed: bool
    dynamic_graph: bool
    multi_attribute: bool
    object_id: str
    project_id: str
    workspace_id: str
    object_name: str
    stage: str
    scenario: str
    created_at: str
    updated_at: str
    producer: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class GraphVersionTraceStep:
    step_index: int
    stage: str
    input_object_id: str
    output_object_id: str
    note: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class GraphTableField:
    name: str
    kind: str
    unit: str
    encoding: str
    precision: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class GraphTableContract:
    contract_id: str
    display_name: str
    scenario: str
    table_role: str
    storage_format: str
    schema_version: int
    metadata_version: int
    object_ids: Tuple[str, ...]
    key_columns: Tuple[str, ...]
    required_consumers: Tuple[str, ...]
    fields: Tuple[GraphTableField, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_table_contract", GRAPH_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class GraphTableContractBundle:
    version_tag: str
    stage: str
    bundle_id: str
    contracts: Tuple[GraphTableContract, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_table_contract_bundle", self.version_tag, self)


@dataclass(frozen=True)
class GraphHardwarePlan:
    lane_id: str
    display_name: str
    target_capability: str
    target_stage: str
    scheduler_lane: str
    acceleration_path: str
    stable_fallback: str
    promotion_gate: str
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_hardware_plan", GRAPH_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class GraphHardwarePlanBundle:
    version_tag: str
    stage: str
    bundle_id: str
    plans: Tuple[GraphHardwarePlan, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_hardware_plan_bundle", self.version_tag, self)


@dataclass(frozen=True)
class GraphNodeRecord:
    node_id: int
    active: bool
    attributes: Mapping[str, Any]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class GraphEdgeRecord:
    src: int
    dst: int
    weight: float
    active: bool
    time_begin: int
    time_end: int
    attributes: Mapping[str, Any]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class GraphWarehouseCompression:
    version_tag: str
    object_id: str
    node_order: Tuple[int, ...]
    active_edge_count: int
    slot_count: int
    csr_indptr: Tuple[int, ...]
    csr_indices: Tuple[int, ...]
    csr_weights: Tuple[float, ...]
    csc_indptr: Tuple[int, ...]
    csc_indices: Tuple[int, ...]
    csc_weights: Tuple[float, ...]
    compression_ratio: float
    bytes_per_active_edge: float
    storage_bytes: int
    exportable_formats: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_warehouse_compression", self.version_tag, self)


@dataclass(frozen=True)
class GraphWarehouseComparison:
    same_direction: bool
    same_node_count: bool
    same_edge_count: bool
    weight_l1_delta: float
    compression_ratio_delta: float
    fingerprint_lhs: str
    fingerprint_rhs: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class GraphReplayEvent:
    event_id: str
    kind: str
    timestamp_us: int
    node: Optional[int]
    src: Optional[int]
    dst: Optional[int]
    weight: Optional[float]
    field_name: Optional[str]
    value: Any
    attributes: Mapping[str, Any]
    note: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


def _graph_binary_write_metadata(
    out: io.BytesIO,
    metadata: GraphMetadata,
    *,
    source_format: str,
    multi_attribute: bool,
) -> None:
    object_kind = _GRAPH_BINARY_OBJECT_KIND_IDS.get(metadata.object_kind)
    format_id = _GRAPH_BINARY_SOURCE_FORMAT_IDS.get(source_format)
    if object_kind is None or format_id is None:
        raise ValueError("graph warehouse binary export encountered an unsupported metadata enum")
    out.write(struct.pack("<I", metadata.schema_version))
    out.write(struct.pack("<I", metadata.revision))
    out.write(struct.pack("<I", metadata.lineage_revision))
    out.write(struct.pack("<I", object_kind))
    out.write(struct.pack("<I", format_id))
    out.write(struct.pack("<i", int(metadata.directed)))
    out.write(struct.pack("<i", int(metadata.dynamic_graph)))
    out.write(struct.pack("<i", int(multi_attribute)))
    out.write(_graph_binary_pack_text(metadata.object_id, _GRAPH_BINARY_ID_BYTES))
    out.write(_graph_binary_pack_text(metadata.project_id, _GRAPH_BINARY_ID_BYTES))
    out.write(_graph_binary_pack_text(metadata.workspace_id, _GRAPH_BINARY_ID_BYTES))
    out.write(_graph_binary_pack_text(metadata.object_name, _GRAPH_BINARY_NAME_BYTES))
    out.write(_graph_binary_pack_text(metadata.stage, _GRAPH_BINARY_TAG_BYTES))
    out.write(_graph_binary_pack_text(metadata.scenario, _GRAPH_BINARY_NAME_BYTES))
    out.write(_graph_binary_pack_text(metadata.created_at, _GRAPH_BINARY_TAG_BYTES))
    out.write(_graph_binary_pack_text(metadata.updated_at, _GRAPH_BINARY_TAG_BYTES))
    out.write(_graph_binary_pack_text(metadata.producer, _GRAPH_BINARY_TAG_BYTES))


def _graph_binary_read_metadata(view: memoryview, offset: int) -> Tuple[GraphMetadata, int]:
    schema_version, offset = _graph_binary_unpack(view, offset, "<I")
    revision, offset = _graph_binary_unpack(view, offset, "<I")
    lineage_revision, offset = _graph_binary_unpack(view, offset, "<I")
    object_kind_id, offset = _graph_binary_unpack(view, offset, "<I")
    source_format_id, offset = _graph_binary_unpack(view, offset, "<I")
    directed, offset = _graph_binary_unpack(view, offset, "<i")
    dynamic_graph, offset = _graph_binary_unpack(view, offset, "<i")
    multi_attribute, offset = _graph_binary_unpack(view, offset, "<i")
    object_id, offset = _graph_binary_unpack_text(view, offset, _GRAPH_BINARY_ID_BYTES)
    project_id, offset = _graph_binary_unpack_text(view, offset, _GRAPH_BINARY_ID_BYTES)
    workspace_id, offset = _graph_binary_unpack_text(view, offset, _GRAPH_BINARY_ID_BYTES)
    object_name, offset = _graph_binary_unpack_text(view, offset, _GRAPH_BINARY_NAME_BYTES)
    stage, offset = _graph_binary_unpack_text(view, offset, _GRAPH_BINARY_TAG_BYTES)
    scenario, offset = _graph_binary_unpack_text(view, offset, _GRAPH_BINARY_NAME_BYTES)
    created_at, offset = _graph_binary_unpack_text(view, offset, _GRAPH_BINARY_TAG_BYTES)
    updated_at, offset = _graph_binary_unpack_text(view, offset, _GRAPH_BINARY_TAG_BYTES)
    producer, offset = _graph_binary_unpack_text(view, offset, _GRAPH_BINARY_TAG_BYTES)
    object_kind = _GRAPH_BINARY_OBJECT_KIND_NAMES.get(int(object_kind_id))
    source_format = _GRAPH_BINARY_SOURCE_FORMAT_NAMES.get(int(source_format_id))
    if object_kind is None or source_format is None:
        raise ValueError("graph binary payload uses an unknown metadata enum")
    return (
        GraphMetadata(
            schema_version=int(schema_version),
            revision=int(revision),
            lineage_revision=int(lineage_revision),
            object_kind=object_kind,
            source_format=source_format,
            directed=bool(directed),
            dynamic_graph=bool(dynamic_graph),
            multi_attribute=bool(multi_attribute),
            object_id=object_id,
            project_id=project_id,
            workspace_id=workspace_id,
            object_name=object_name,
            stage=stage,
            scenario=scenario,
            created_at=created_at,
            updated_at=updated_at,
            producer=producer,
        ),
        offset,
    )


def _graph_binary_write_trace(
    out: io.BytesIO,
    trace: Sequence[GraphVersionTraceStep],
) -> None:
    out.write(struct.pack("<i", len(trace)))
    for step in trace:
        out.write(struct.pack("<I", int(step.step_index)))
        out.write(_graph_binary_pack_text(step.stage, _GRAPH_BINARY_TAG_BYTES))
        out.write(_graph_binary_pack_text(step.input_object_id, _GRAPH_BINARY_ID_BYTES))
        out.write(_graph_binary_pack_text(step.output_object_id, _GRAPH_BINARY_ID_BYTES))
        out.write(_graph_binary_pack_text(step.note, _GRAPH_BINARY_TEXT_BYTES))


def _graph_binary_read_trace(
    view: memoryview,
    offset: int,
) -> Tuple[Tuple[GraphVersionTraceStep, ...], int]:
    count, offset = _graph_binary_unpack(view, offset, "<i")
    if count < 0:
        raise ValueError("graph binary payload declared a negative trace count")
    steps: List[GraphVersionTraceStep] = []
    for _ in range(int(count)):
        step_index, offset = _graph_binary_unpack(view, offset, "<I")
        stage, offset = _graph_binary_unpack_text(view, offset, _GRAPH_BINARY_TAG_BYTES)
        input_object_id, offset = _graph_binary_unpack_text(view, offset, _GRAPH_BINARY_ID_BYTES)
        output_object_id, offset = _graph_binary_unpack_text(view, offset, _GRAPH_BINARY_ID_BYTES)
        note, offset = _graph_binary_unpack_text(view, offset, _GRAPH_BINARY_TEXT_BYTES)
        steps.append(
            GraphVersionTraceStep(
                step_index=int(step_index),
                stage=stage,
                input_object_id=input_object_id,
                output_object_id=output_object_id,
                note=note,
            )
        )
    return tuple(steps), offset


def _graph_binary_write_diagnostics(
    out: io.BytesIO,
    diagnostics: Sequence[DiagnosticRecord],
) -> None:
    out.write(struct.pack("<i", len(diagnostics)))
    for record in diagnostics:
        context = record.context if isinstance(record.context, MappingABC) else {}
        phase = str(context.get("phase", getattr(record.severity, "value", record.severity)))
        tag = str(record.code)
        message = str(record.message)
        timestamp_us = _graph_binary_context_int(context, "timestamp_us", 0)
        node = _graph_binary_context_int(context, "node", -1)
        edge = _graph_binary_context_int(context, "edge", -1)
        out.write(struct.pack("<i", _graph_binary_diagnostic_status(record)))
        out.write(_graph_binary_pack_text(phase, _GRAPH_BINARY_TAG_BYTES))
        out.write(_graph_binary_pack_text(tag, _GRAPH_BINARY_TAG_BYTES))
        out.write(_graph_binary_pack_text(message, _GRAPH_BINARY_TEXT_BYTES))
        out.write(struct.pack("<q", timestamp_us))
        out.write(struct.pack("<i", node))
        out.write(struct.pack("<i", edge))


def _graph_binary_read_diagnostics(
    view: memoryview,
    offset: int,
) -> Tuple[Tuple[DiagnosticRecord, ...], int]:
    count, offset = _graph_binary_unpack(view, offset, "<i")
    if count < 0:
        raise ValueError("graph binary payload declared a negative diagnostic count")
    diagnostics: List[DiagnosticRecord] = []
    for _ in range(int(count)):
        status, offset = _graph_binary_unpack(view, offset, "<i")
        phase, offset = _graph_binary_unpack_text(view, offset, _GRAPH_BINARY_TAG_BYTES)
        tag, offset = _graph_binary_unpack_text(view, offset, _GRAPH_BINARY_TAG_BYTES)
        message, offset = _graph_binary_unpack_text(view, offset, _GRAPH_BINARY_TEXT_BYTES)
        timestamp_us, offset = _graph_binary_unpack(view, offset, "<q")
        node, offset = _graph_binary_unpack(view, offset, "<i")
        edge, offset = _graph_binary_unpack(view, offset, "<i")
        diagnostics.append(
            DiagnosticRecord(
                code=tag or "HALA_GRAPH_BINARY_DIAGNOSTIC",
                severity=_graph_binary_status_severity(int(status)),
                message=message,
                context={
                    "phase": phase,
                    "status": int(status),
                    "timestamp_us": int(timestamp_us),
                    "node": int(node),
                    "edge": int(edge),
                },
            )
        )
    return tuple(diagnostics), offset


def _graph_binary_encode_attr_value(field: GraphTableField, value: Any) -> Tuple[int, Any]:
    if value is None:
        return _GRAPH_BINARY_ATTR_TYPE_IDS["empty"], None
    if field.kind == "float64":
        return _GRAPH_BINARY_ATTR_TYPE_IDS[field.kind], float(value)
    if field.kind == "int64":
        return _GRAPH_BINARY_ATTR_TYPE_IDS[field.kind], int(value)
    if field.kind == "bool":
        return _GRAPH_BINARY_ATTR_TYPE_IDS[field.kind], bool(value)
    return _GRAPH_BINARY_ATTR_TYPE_IDS["text_utf8"], str(value)


def _graph_binary_write_attr_table(
    out: io.BytesIO,
    fields: Sequence[GraphTableField],
    rows: Sequence[Mapping[str, Any]],
) -> None:
    out.write(struct.pack("<q", len(rows)))
    out.write(struct.pack("<i", len(fields)))
    for field in fields:
        field_type = _GRAPH_BINARY_ATTR_TYPE_IDS.get(field.kind)
        if field_type is None or field_type == _GRAPH_BINARY_ATTR_TYPE_IDS["empty"]:
            raise ValueError("graph warehouse binary export encountered an unsupported field kind")
        out.write(struct.pack("<I", field_type))
        out.write(_graph_binary_pack_text(field.name, _GRAPH_BINARY_FIELD_NAME_BYTES))
        out.write(_graph_binary_pack_text(field.unit, _GRAPH_BINARY_FIELD_META_BYTES))
        out.write(_graph_binary_pack_text(field.encoding, _GRAPH_BINARY_FIELD_META_BYTES))
        out.write(_graph_binary_pack_text(field.precision, _GRAPH_BINARY_FIELD_META_BYTES))
    for row in rows:
        for field in fields:
            attr_type, coerced = _graph_binary_encode_attr_value(field, row.get(field.name))
            out.write(struct.pack("<I", attr_type))
            if attr_type == _GRAPH_BINARY_ATTR_TYPE_IDS["empty"]:
                continue
            if attr_type == _GRAPH_BINARY_ATTR_TYPE_IDS["float64"]:
                out.write(struct.pack("<d", float(coerced)))
            elif attr_type == _GRAPH_BINARY_ATTR_TYPE_IDS["int64"]:
                out.write(struct.pack("<q", int(coerced)))
            elif attr_type == _GRAPH_BINARY_ATTR_TYPE_IDS["bool"]:
                out.write(struct.pack("<i", int(bool(coerced))))
            else:
                out.write(_graph_binary_pack_text(str(coerced), _GRAPH_BINARY_TEXT_BYTES))


def _graph_binary_read_attr_table(
    view: memoryview,
    offset: int,
    *,
    expected_row_count: int,
) -> Tuple[Tuple[GraphTableField, ...], Tuple[Dict[str, Any], ...], int]:
    row_count, offset = _graph_binary_unpack(view, offset, "<q")
    field_count, offset = _graph_binary_unpack(view, offset, "<i")
    if row_count != expected_row_count or field_count < 0:
        raise ValueError("graph binary payload declared an invalid attribute table shape")
    fields: List[GraphTableField] = []
    for _ in range(int(field_count)):
        field_type, offset = _graph_binary_unpack(view, offset, "<I")
        name, offset = _graph_binary_unpack_text(view, offset, _GRAPH_BINARY_FIELD_NAME_BYTES)
        unit, offset = _graph_binary_unpack_text(view, offset, _GRAPH_BINARY_FIELD_META_BYTES)
        encoding, offset = _graph_binary_unpack_text(view, offset, _GRAPH_BINARY_FIELD_META_BYTES)
        precision, offset = _graph_binary_unpack_text(view, offset, _GRAPH_BINARY_FIELD_META_BYTES)
        kind = _GRAPH_BINARY_ATTR_TYPE_NAMES.get(int(field_type))
        if kind is None or kind == "empty":
            raise ValueError("graph binary payload declared an invalid field kind")
        fields.append(
            GraphTableField(
                name=name,
                kind=kind,
                unit=unit,
                encoding=encoding,
                precision=precision,
            )
        )
    rows: List[Dict[str, Any]] = []
    for _ in range(expected_row_count):
        row: Dict[str, Any] = {}
        for field in fields:
            attr_type, offset = _graph_binary_unpack(view, offset, "<I")
            attr_kind = _GRAPH_BINARY_ATTR_TYPE_NAMES.get(int(attr_type))
            if attr_kind is None:
                raise ValueError("graph binary payload declared an invalid attribute value kind")
            if attr_kind == "empty":
                continue
            if attr_kind != field.kind:
                raise ValueError("graph binary payload attribute value does not match the field kind")
            if attr_kind == "float64":
                value, offset = _graph_binary_unpack(view, offset, "<d")
            elif attr_kind == "int64":
                value, offset = _graph_binary_unpack(view, offset, "<q")
            elif attr_kind == "bool":
                value, offset = _graph_binary_unpack(view, offset, "<i")
                value = bool(value)
            else:
                value, offset = _graph_binary_unpack_text(view, offset, _GRAPH_BINARY_TEXT_BYTES)
            row[field.name] = value
        rows.append(row)
    return tuple(fields), tuple(rows), offset


@dataclass(frozen=True)
class GraphObjectWarehouse:
    version_tag: str
    metadata: GraphMetadata
    workspace_object_kind: str
    formal_asset_path: str
    compare_group: str
    integration_targets: Tuple[str, ...]
    acceptance_case_ids: Tuple[str, ...]
    exportable_formats: Tuple[str, ...]
    node_fields: Tuple[GraphTableField, ...]
    edge_fields: Tuple[GraphTableField, ...]
    nodes: Tuple[GraphNodeRecord, ...]
    edges: Tuple[GraphEdgeRecord, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_trace: Tuple[GraphVersionTraceStep, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_object_warehouse", self.version_tag, self)

    @property
    def node_count(self) -> int:
        return len(self.nodes)

    @property
    def edge_count(self) -> int:
        return len(self.edges)

    @property
    def active_edge_count(self) -> int:
        return sum(1 for edge in self.edges if edge.active)

    def active_edges(self) -> Tuple[GraphEdgeRecord, ...]:
        return tuple(edge for edge in self.edges if edge.active)

    def to_node_table_rows(self, *, include_inactive: bool = True) -> Tuple[Dict[str, Any], ...]:
        rows = []
        for node in self.nodes:
            if not include_inactive and not node.active:
                continue
            row: Dict[str, Any] = {
                "node_id": node.node_id,
                "active": node.active,
            }
            for field in self.node_fields:
                row[field.name] = node.attributes.get(field.name)
            rows.append(row)
        return tuple(rows)

    def to_edge_table_rows(self, *, include_inactive: bool = True) -> Tuple[Dict[str, Any], ...]:
        rows = []
        for edge in self.edges:
            if not include_inactive and not edge.active:
                continue
            row: Dict[str, Any] = {
                "src": edge.src,
                "dst": edge.dst,
                "weight": edge.weight,
                "active": edge.active,
                "time_begin": edge.time_begin,
                "time_end": edge.time_end,
            }
            for field in self.edge_fields:
                if field.name == "weight":
                    row["weight"] = edge.attributes.get(field.name, edge.weight)
                else:
                    row[field.name] = edge.attributes.get(field.name)
            rows.append(row)
        return tuple(rows)

    @classmethod
    def from_table_rows(
        cls,
        node_rows: Sequence[Mapping[str, Any]],
        edge_rows: Sequence[Mapping[str, Any]],
        *,
        template: "GraphObjectWarehouse",
    ) -> "GraphObjectWarehouse":
        nodes: List[GraphNodeRecord] = []
        node_ids = set()
        for index, row in enumerate(node_rows):
            node_id = _coerce_int_field(row.get("node_id"), field_name="node_id")
            if node_id in node_ids:
                raise ValueError(f"duplicate node_id {node_id} at node table row {index}")
            node_ids.add(node_id)
            attributes = {
                field.name: coerced
                for field in template.node_fields
                if (coerced := _coerce_table_field_value(field, row.get(field.name))) is not None
            }
            nodes.append(
                GraphNodeRecord(
                    node_id=node_id,
                    active=_coerce_bool_flag(row.get("active"), field_name="active", default=True),
                    attributes=attributes,
                )
            )

        edges: List[GraphEdgeRecord] = []
        for index, row in enumerate(edge_rows):
            src = _coerce_int_field(row.get("src"), field_name="src")
            dst = _coerce_int_field(row.get("dst"), field_name="dst")
            if src not in node_ids or dst not in node_ids:
                raise ValueError(
                    f"edge table row {index} references unknown nodes ({src}, {dst})"
                )
            weight = _coerce_float_field(row.get("weight"), field_name="weight", default=1.0)
            attributes = {}
            for field in template.edge_fields:
                raw_value = row.get(field.name)
                if field.name == "weight" and raw_value is None:
                    raw_value = weight
                coerced = _coerce_table_field_value(field, raw_value)
                if coerced is not None:
                    attributes[field.name] = coerced
                    if field.name == "weight":
                        weight = float(coerced)
            edges.append(
                GraphEdgeRecord(
                    src=src,
                    dst=dst,
                    weight=weight,
                    active=_coerce_bool_flag(row.get("active"), field_name="active", default=True),
                    time_begin=_coerce_int_field(
                        row.get("time_begin"),
                        field_name="time_begin",
                        default=0,
                    ),
                    time_end=_coerce_int_field(
                        row.get("time_end"),
                        field_name="time_end",
                        default=0,
                    ),
                    attributes=attributes,
                )
            )

        table_source_format = (
            template.metadata.source_format
            if template.metadata.source_format in {"node_table", "edge_table"}
            else "edge_table"
        )
        return cls._from_interop_records(
            template=template,
            source_format=table_source_format,
            directed=template.metadata.directed,
            nodes=nodes,
            edges=edges,
        )

    def to_graph(self) -> "Graph":
        from hala.graph.core import Graph

        graph = Graph(directed=self.metadata.directed)
        for node in self.nodes:
            if node.active:
                graph.add_node(node.node_id, **dict(node.attributes))
        for edge in self.edges:
            if edge.active:
                edge_attr = dict(edge.attributes)
                edge_attr.setdefault("weight", edge.weight)
                graph.add_edge(edge.src, edge.dst, **edge_attr)
        return graph

    def compression_descriptor(self) -> GraphWarehouseCompression:
        node_order = tuple(node.node_id for node in self.nodes if node.active)
        node_to_index = {node_id: index for index, node_id in enumerate(node_order)}
        row_counts = [0] * len(node_order)
        col_counts = [0] * len(node_order)

        for edge in self.active_edges():
            src_index = node_to_index[edge.src]
            dst_index = node_to_index[edge.dst]
            row_counts[src_index] += 1
            col_counts[dst_index] += 1
            if not self.metadata.directed:
                row_counts[dst_index] += 1
                col_counts[src_index] += 1

        csr_indptr = [0]
        csc_indptr = [0]
        for count in row_counts:
            csr_indptr.append(csr_indptr[-1] + count)
        for count in col_counts:
            csc_indptr.append(csc_indptr[-1] + count)

        slot_count = csr_indptr[-1]
        csr_indices = [0] * slot_count
        csr_weights = [0.0] * slot_count
        csc_indices = [0] * slot_count
        csc_weights = [0.0] * slot_count
        row_cursor = list(csr_indptr[:-1])
        col_cursor = list(csc_indptr[:-1])

        for edge in self.active_edges():
            src_index = node_to_index[edge.src]
            dst_index = node_to_index[edge.dst]

            position = row_cursor[src_index]
            row_cursor[src_index] += 1
            csr_indices[position] = dst_index
            csr_weights[position] = edge.weight

            position = col_cursor[dst_index]
            col_cursor[dst_index] += 1
            csc_indices[position] = src_index
            csc_weights[position] = edge.weight

            if not self.metadata.directed:
                position = row_cursor[dst_index]
                row_cursor[dst_index] += 1
                csr_indices[position] = src_index
                csr_weights[position] = edge.weight

                position = col_cursor[src_index]
                col_cursor[src_index] += 1
                csc_indices[position] = dst_index
                csc_weights[position] = edge.weight

        storage_bytes = (len(node_order) + 1) * 16 + slot_count * 32
        dense_bytes = len(node_order) * len(node_order) * 8
        compression_ratio = float(dense_bytes) / float(storage_bytes) if storage_bytes else 0.0
        bytes_per_active_edge = (
            float(storage_bytes) / float(self.active_edge_count) if self.active_edge_count else 0.0
        )
        diagnostics = (
            DiagnosticRecord(
                code="HALA_GRAPH_CSR_CSC_READY",
                severity=DiagnosticSeverity.INFO,
                message="warehouse compression descriptor was materialized",
                context={
                    "object_id": self.metadata.object_id,
                    "active_edge_count": self.active_edge_count,
                    "slot_count": slot_count,
                },
            ),
        )
        return GraphWarehouseCompression(
            version_tag=self.version_tag,
            object_id=self.metadata.object_id,
            node_order=node_order,
            active_edge_count=self.active_edge_count,
            slot_count=slot_count,
            csr_indptr=tuple(csr_indptr),
            csr_indices=tuple(csr_indices),
            csr_weights=tuple(csr_weights),
            csc_indptr=tuple(csc_indptr),
            csc_indices=tuple(csc_indices),
            csc_weights=tuple(csc_weights),
            compression_ratio=compression_ratio,
            bytes_per_active_edge=bytes_per_active_edge,
            storage_bytes=storage_bytes,
            exportable_formats=self.exportable_formats,
            diagnostics=diagnostics,
        )

    def fingerprint(self) -> str:
        hash_value = _fnv1a64()
        hash_value = _fnv1a_bytes(hash_value, struct.pack("<i", self.node_count))
        hash_value = _fnv1a_bytes(hash_value, struct.pack("<i", int(self.metadata.directed)))
        normalized_edges = []
        for edge in self.active_edges():
            src, dst = _edge_key(self.metadata.directed, edge.src, edge.dst)
            normalized_edges.append((src, dst, edge.weight))
        normalized_edges.sort()
        for src, dst, weight in normalized_edges:
            hash_value = _fnv1a_bytes(hash_value, struct.pack("<i", src))
            hash_value = _fnv1a_bytes(hash_value, struct.pack("<i", dst))
            hash_value = _fnv1a_bytes(hash_value, struct.pack("<d", weight))
        return f"{hash_value:016x}"

    def compare(self, other: "GraphObjectWarehouse") -> GraphWarehouseComparison:
        lhs_edges = sorted(
            (_edge_key(self.metadata.directed, edge.src, edge.dst), edge.weight)
            for edge in self.active_edges()
        )
        rhs_edges = sorted(
            (_edge_key(other.metadata.directed, edge.src, edge.dst), edge.weight)
            for edge in other.active_edges()
        )
        lhs_index = 0
        rhs_index = 0
        weight_l1_delta = 0.0
        while lhs_index < len(lhs_edges) and rhs_index < len(rhs_edges):
            lhs_key, lhs_weight = lhs_edges[lhs_index]
            rhs_key, rhs_weight = rhs_edges[rhs_index]
            if lhs_key == rhs_key:
                weight_l1_delta += abs(lhs_weight - rhs_weight)
                lhs_index += 1
                rhs_index += 1
            elif lhs_key < rhs_key:
                weight_l1_delta += abs(lhs_weight)
                lhs_index += 1
            else:
                weight_l1_delta += abs(rhs_weight)
                rhs_index += 1
        while lhs_index < len(lhs_edges):
            _, lhs_weight = lhs_edges[lhs_index]
            weight_l1_delta += abs(lhs_weight)
            lhs_index += 1
        while rhs_index < len(rhs_edges):
            _, rhs_weight = rhs_edges[rhs_index]
            weight_l1_delta += abs(rhs_weight)
            rhs_index += 1

        lhs_compression = self.compression_descriptor()
        rhs_compression = other.compression_descriptor()
        fingerprint_lhs = self.fingerprint()
        fingerprint_rhs = other.fingerprint()
        return GraphWarehouseComparison(
            same_direction=self.metadata.directed == other.metadata.directed,
            same_node_count=self.node_count == other.node_count,
            same_edge_count=(
                len(lhs_edges) == len(rhs_edges)
                and abs(weight_l1_delta) <= 1.0e-12
                and fingerprint_lhs == fingerprint_rhs
            ),
            weight_l1_delta=weight_l1_delta,
            compression_ratio_delta=lhs_compression.compression_ratio - rhs_compression.compression_ratio,
            fingerprint_lhs=fingerprint_lhs,
            fingerprint_rhs=fingerprint_rhs,
        )

    def _graphml_type(self, kind: str) -> str:
        return {
            "float64": "double",
            "int64": "long",
            "bool": "boolean",
            "text_utf8": "string",
        }.get(kind, "string")

    def _gexf_type(self, kind: str) -> str:
        return self._graphml_type(kind)

    def _format_value(self, value: Any) -> str:
        if isinstance(value, bool):
            return "true" if value else "false"
        if isinstance(value, float):
            return format(value, ".17g")
        return str(value)

    @staticmethod
    def _binary_import_metadata(
        metadata: GraphMetadata,
        *,
        source_format: str,
        multi_attribute: bool,
        producer: str,
    ) -> GraphMetadata:
        return GraphMetadata(
            schema_version=metadata.schema_version,
            revision=metadata.revision,
            lineage_revision=metadata.lineage_revision,
            object_kind=metadata.object_kind,
            source_format=source_format,
            directed=metadata.directed,
            dynamic_graph=metadata.dynamic_graph,
            multi_attribute=multi_attribute,
            object_id=metadata.object_id,
            project_id=metadata.project_id,
            workspace_id=metadata.workspace_id,
            object_name=metadata.object_name or metadata.object_id,
            stage="imported",
            scenario=metadata.scenario or "graph_import",
            created_at=metadata.created_at,
            updated_at="imported",
            producer=producer,
        )

    @staticmethod
    def _binary_default_exportable_formats(source_format: str) -> Tuple[str, ...]:
        return tuple(
            dict.fromkeys(
                ("graphml", "gexf", source_format, "csr_binary", "csc_binary", "node_table", "edge_table")
            )
        )

    def _to_binary(self, source_format: str) -> bytes:
        if source_format not in {"csr_binary", "csc_binary"}:
            raise ValueError(f"unsupported graph warehouse binary format {source_format!r}")
        if self.metadata.object_kind != "graph_object_warehouse":
            raise ValueError("only graph object warehouses can be exported as CSR/CSC binary stores")
        if tuple(node.node_id for node in self.nodes) != tuple(range(self.node_count)):
            raise ValueError("graph warehouse binary export requires dense node ids from 0 to node_count-1")

        compression = self.compression_descriptor()
        out = io.BytesIO()
        multi_attribute = bool(self.node_fields or self.edge_fields)
        out.write(_GRAPH_BINARY_MAGIC)
        out.write(struct.pack("<I", _GRAPH_BINARY_VERSION))
        out.write(struct.pack("<I", _GRAPH_BINARY_SOURCE_FORMAT_IDS[source_format]))
        _graph_binary_write_metadata(
            out,
            self.metadata,
            source_format=source_format,
            multi_attribute=multi_attribute,
        )
        out.write(struct.pack("<i", self.node_count))
        out.write(struct.pack("<q", self.edge_count))
        out.write(struct.pack("<q", self.active_edge_count))
        out.write(struct.pack("<d", compression.compression_ratio))
        _graph_binary_write_trace(out, self.version_trace)
        _graph_binary_write_diagnostics(out, self.diagnostics)
        for node in self.nodes:
            out.write(struct.pack("<i", int(node.node_id)))
            out.write(struct.pack("<i", int(node.active)))
        for edge in self.edges:
            out.write(struct.pack("<i", int(edge.src)))
            out.write(struct.pack("<i", int(edge.dst)))
            out.write(struct.pack("<d", float(edge.weight)))
            out.write(struct.pack("<i", int(edge.active)))
            out.write(struct.pack("<q", int(edge.time_begin)))
            out.write(struct.pack("<q", int(edge.time_end)))

        node_rows = [dict(node.attributes) for node in self.nodes]
        edge_rows: List[Dict[str, Any]] = []
        edge_field_names = {field.name for field in self.edge_fields}
        for edge in self.edges:
            row = dict(edge.attributes)
            if "weight" in edge_field_names and "weight" not in row:
                row["weight"] = edge.weight
            edge_rows.append(row)
        _graph_binary_write_attr_table(out, self.node_fields, node_rows)
        _graph_binary_write_attr_table(out, self.edge_fields, edge_rows)

        if source_format == "csr_binary":
            indptr = compression.csr_indptr
            indices = compression.csr_indices
            weights = compression.csr_weights
        else:
            indptr = compression.csc_indptr
            indices = compression.csc_indices
            weights = compression.csc_weights
        out.write(struct.pack("<q", compression.slot_count))
        out.write(struct.pack(f"<{len(indptr)}q", *indptr))
        if compression.slot_count:
            out.write(struct.pack(f"<{len(indices)}q", *indices))
            out.write(struct.pack(f"<{len(weights)}d", *weights))
        return out.getvalue()

    @classmethod
    def _from_binary(
        cls,
        payload: bytes | bytearray | memoryview,
        *,
        expected_format: str,
        producer: str,
        trace_stage: str,
        note: str,
        template: Optional["GraphObjectWarehouse"] = None,
    ) -> "GraphObjectWarehouse":
        view = memoryview(bytes(payload))
        offset = 0
        _graph_binary_ensure_bytes(view, offset, len(_GRAPH_BINARY_MAGIC))
        magic = bytes(view[: len(_GRAPH_BINARY_MAGIC)])
        offset += len(_GRAPH_BINARY_MAGIC)
        if magic != _GRAPH_BINARY_MAGIC:
            raise ValueError("graph binary payload has an invalid magic header")
        version, offset = _graph_binary_unpack(view, offset, "<I")
        format_id, offset = _graph_binary_unpack(view, offset, "<I")
        source_format = _GRAPH_BINARY_SOURCE_FORMAT_NAMES.get(int(format_id))
        if version != _GRAPH_BINARY_VERSION or source_format != expected_format:
            raise ValueError("graph binary payload has an incompatible version or format")

        metadata, offset = _graph_binary_read_metadata(view, offset)
        node_count, offset = _graph_binary_unpack(view, offset, "<i")
        edge_count, offset = _graph_binary_unpack(view, offset, "<q")
        active_edge_count, offset = _graph_binary_unpack(view, offset, "<q")
        stored_compression_ratio, offset = _graph_binary_unpack(view, offset, "<d")
        if (
            metadata.object_kind != "graph_object_warehouse"
            or node_count < 0
            or edge_count < 0
            or active_edge_count < 0
            or active_edge_count > edge_count
        ):
            raise ValueError("graph binary payload declared an invalid warehouse shape")

        version_trace, offset = _graph_binary_read_trace(view, offset)
        diagnostics, offset = _graph_binary_read_diagnostics(view, offset)

        raw_nodes: List[Tuple[int, bool]] = []
        for index in range(int(node_count)):
            node_id, offset = _graph_binary_unpack(view, offset, "<i")
            active, offset = _graph_binary_unpack(view, offset, "<i")
            if int(node_id) != index or int(active) not in {0, 1}:
                raise ValueError("graph binary payload contains an invalid node record")
            raw_nodes.append((int(node_id), bool(active)))

        raw_edges: List[Tuple[int, int, float, bool, int, int]] = []
        for _ in range(int(edge_count)):
            src, offset = _graph_binary_unpack(view, offset, "<i")
            dst, offset = _graph_binary_unpack(view, offset, "<i")
            weight, offset = _graph_binary_unpack(view, offset, "<d")
            active, offset = _graph_binary_unpack(view, offset, "<i")
            time_begin, offset = _graph_binary_unpack(view, offset, "<q")
            time_end, offset = _graph_binary_unpack(view, offset, "<q")
            if (
                src < 0
                or src >= node_count
                or dst < 0
                or dst >= node_count
                or int(active) not in {0, 1}
            ):
                raise ValueError("graph binary payload contains an invalid edge record")
            raw_edges.append((int(src), int(dst), float(weight), bool(active), int(time_begin), int(time_end)))

        node_fields, node_rows, offset = _graph_binary_read_attr_table(
            view,
            offset,
            expected_row_count=int(node_count),
        )
        edge_fields, edge_rows, offset = _graph_binary_read_attr_table(
            view,
            offset,
            expected_row_count=int(edge_count),
        )
        slot_count, offset = _graph_binary_unpack(view, offset, "<q")
        if slot_count < 0:
            raise ValueError("graph binary payload declared a negative sparse slot count")
        indptr_count = int(node_count) + 1
        indptr, offset = _graph_binary_unpack(view, offset, f"<{indptr_count}q")
        if int(slot_count):
            indices, offset = _graph_binary_unpack(view, offset, f"<{int(slot_count)}q")
            weights, offset = _graph_binary_unpack(view, offset, f"<{int(slot_count)}d")
        else:
            indices = ()
            weights = ()
        if offset != len(view):
            raise ValueError("graph binary payload has trailing bytes")

        imported_metadata = cls._binary_import_metadata(
            metadata,
            source_format=expected_format,
            multi_attribute=bool(node_fields or edge_fields),
            producer=producer,
        )
        import_trace = version_trace + (
            GraphVersionTraceStep(
                step_index=len(version_trace),
                stage=trace_stage,
                input_object_id=metadata.object_id,
                output_object_id=metadata.object_id,
                note=note,
            ),
        )
        import_diagnostics = diagnostics + (
            DiagnosticRecord(
                code="HALA_GRAPH_BINARY_IMPORT_READY",
                severity=DiagnosticSeverity.INFO,
                message=note,
                context={
                    "phase": "import",
                    "status": 0,
                    "source_format": expected_format,
                    "object_id": metadata.object_id,
                    "node_count": int(node_count),
                    "edge_count": int(edge_count),
                },
            ),
        )
        nodes = tuple(
            GraphNodeRecord(
                node_id=node_id,
                active=active,
                attributes=node_rows[index],
            )
            for index, (node_id, active) in enumerate(raw_nodes)
        )
        edges = tuple(
            GraphEdgeRecord(
                src=src,
                dst=dst,
                weight=weight,
                active=active,
                time_begin=time_begin,
                time_end=time_end,
                attributes=edge_rows[index],
            )
            for index, (src, dst, weight, active, time_begin, time_end) in enumerate(raw_edges)
        )
        warehouse = cls(
            version_tag=template.version_tag if template is not None else GRAPH_FOUNDATION_VERSION,
            metadata=imported_metadata,
            workspace_object_kind=(
                template.workspace_object_kind if template is not None else metadata.object_kind
            ),
            formal_asset_path="",
            compare_group=template.compare_group if template is not None else metadata.scenario,
            integration_targets=template.integration_targets if template is not None else tuple(),
            acceptance_case_ids=template.acceptance_case_ids if template is not None else tuple(),
            exportable_formats=(
                template.exportable_formats
                if template is not None
                else cls._binary_default_exportable_formats(expected_format)
            ),
            node_fields=node_fields,
            edge_fields=edge_fields,
            nodes=nodes,
            edges=edges,
            diagnostics=import_diagnostics,
            version_trace=import_trace,
        )
        descriptor = warehouse.compression_descriptor()
        if warehouse.active_edge_count != int(active_edge_count):
            raise ValueError("graph binary payload active edge count does not match the warehouse state")
        if abs(descriptor.compression_ratio - float(stored_compression_ratio)) > 1.0e-12:
            raise ValueError("graph binary payload compression ratio does not match the warehouse state")
        expected_indptr = descriptor.csr_indptr if expected_format == "csr_binary" else descriptor.csc_indptr
        expected_indices = descriptor.csr_indices if expected_format == "csr_binary" else descriptor.csc_indices
        expected_weights = descriptor.csr_weights if expected_format == "csr_binary" else descriptor.csc_weights
        if tuple(indptr) != tuple(expected_indptr):
            raise ValueError("graph binary payload sparse offsets do not match the warehouse state")
        if tuple(indices) != tuple(expected_indices):
            raise ValueError("graph binary payload sparse indices do not match the warehouse state")
        if any(abs(float(lhs) - float(rhs)) > 1.0e-12 for lhs, rhs in zip(weights, expected_weights)):
            raise ValueError("graph binary payload sparse weights do not match the warehouse state")
        return warehouse

    def to_csr_binary(self) -> bytes:
        return self._to_binary("csr_binary")

    def to_csc_binary(self) -> bytes:
        return self._to_binary("csc_binary")

    @classmethod
    def from_csr_binary(
        cls,
        payload: bytes | bytearray | memoryview,
        *,
        template: Optional["GraphObjectWarehouse"] = None,
    ) -> "GraphObjectWarehouse":
        return cls._from_binary(
            payload,
            expected_format="csr_binary",
            producer="hala_graph.csr_binary_import",
            trace_stage="csr_binary_imported",
            note="csr binary asset imported into a graph store",
            template=template,
        )

    @classmethod
    def from_csc_binary(
        cls,
        payload: bytes | bytearray | memoryview,
        *,
        template: Optional["GraphObjectWarehouse"] = None,
    ) -> "GraphObjectWarehouse":
        return cls._from_binary(
            payload,
            expected_format="csc_binary",
            producer="hala_graph.csc_binary_import",
            trace_stage="csc_binary_imported",
            note="csc binary asset imported into a graph store",
            template=template,
        )

    @staticmethod
    def _interop_metadata(
        template: "GraphObjectWarehouse",
        *,
        source_format: str,
        directed: bool,
    ) -> GraphMetadata:
        base = template.metadata
        interop_suffix = source_format.replace("_", "-")
        return GraphMetadata(
            schema_version=base.schema_version,
            revision=base.revision,
            lineage_revision=base.lineage_revision,
            object_kind=base.object_kind,
            source_format=source_format,
            directed=directed,
            dynamic_graph=base.dynamic_graph,
            multi_attribute=base.multi_attribute,
            object_id=f"{base.object_id}-{interop_suffix}-interop",
            project_id=base.project_id,
            workspace_id=base.workspace_id,
            object_name=f"{base.object_name}_{interop_suffix}_interop",
            stage=base.stage,
            scenario=base.scenario,
            created_at=base.created_at,
            updated_at=base.updated_at,
            producer=f"{base.producer}.interop",
        )

    @classmethod
    def _from_interop_records(
        cls,
        *,
        template: "GraphObjectWarehouse",
        source_format: str,
        directed: bool,
        nodes: Sequence[GraphNodeRecord],
        edges: Sequence[GraphEdgeRecord],
    ) -> "GraphObjectWarehouse":
        metadata = cls._interop_metadata(template, source_format=source_format, directed=directed)
        diagnostics = (
            DiagnosticRecord(
                code="HALA_GRAPH_INTEROP_IMPORT_READY",
                severity=DiagnosticSeverity.INFO,
                message=f"warehouse was reconstructed from {source_format} interop payload",
                context={
                    "template_object_id": template.metadata.object_id,
                    "object_id": metadata.object_id,
                    "node_count": len(nodes),
                    "edge_count": len(edges),
                },
            ),
        )
        version_trace = (
            GraphVersionTraceStep(
                step_index=0,
                stage=f"{source_format}_imported",
                input_object_id=template.metadata.object_id,
                output_object_id=metadata.object_id,
                note=f"{source_format} payload reconstructed with frozen warehouse field semantics",
            ),
        )
        return cls(
            version_tag=template.version_tag,
            metadata=metadata,
            workspace_object_kind=template.workspace_object_kind,
            formal_asset_path="",
            compare_group=template.compare_group,
            integration_targets=template.integration_targets,
            acceptance_case_ids=template.acceptance_case_ids,
            exportable_formats=template.exportable_formats,
            node_fields=template.node_fields,
            edge_fields=template.edge_fields,
            nodes=tuple(sorted(nodes, key=lambda item: item.node_id)),
            edges=tuple(
                sorted(
                    edges,
                    key=lambda item: (
                        item.src,
                        item.dst,
                        item.weight,
                        item.time_begin,
                        item.time_end,
                        _canonical_json(item.attributes),
                    ),
                )
            ),
            diagnostics=diagnostics,
            version_trace=version_trace,
        )

    @classmethod
    def from_graphml(
        cls,
        payload: str,
        *,
        template: "GraphObjectWarehouse",
    ) -> "GraphObjectWarehouse":
        root = ET.fromstring(payload)
        graph = next((item for item in root.iter() if _xml_local_name(item.tag) == "graph"), None)
        if graph is None:
            raise ValueError("graphml payload is missing a graph element")

        node_field_kinds = {field.name: field.kind for field in template.node_fields}
        edge_field_kinds = {field.name: field.kind for field in template.edge_fields}
        key_names: Dict[Tuple[str, str], str] = {}
        for item in root.iter():
            if _xml_local_name(item.tag) != "key":
                continue
            target = str(item.get("for", ""))
            key_id = str(item.get("id", ""))
            name = str(item.get("attr.name", ""))
            if target and key_id and name:
                key_names[(target, key_id)] = name

        nodes: List[GraphNodeRecord] = []
        edges: List[GraphEdgeRecord] = []
        directed = str(graph.get("edgedefault", "undirected")).lower() == "directed"
        for item in graph:
            if _xml_local_name(item.tag) == "node":
                node_attributes: Dict[str, Any] = {}
                for child in item:
                    if _xml_local_name(child.tag) != "data":
                        continue
                    field_name = key_names.get(("node", str(child.get("key", ""))))
                    if field_name in node_field_kinds:
                        node_attributes[field_name] = _parse_typed_value(
                            node_field_kinds[field_name],
                            child.text or "",
                        )
                nodes.append(
                    GraphNodeRecord(
                        node_id=int(item.get("id", 0)),
                        active=True,
                        attributes=node_attributes,
                    )
                )
            elif _xml_local_name(item.tag) == "edge":
                edge_attributes: Dict[str, Any] = {}
                weight = 1.0
                for child in item:
                    if _xml_local_name(child.tag) != "data":
                        continue
                    field_name = key_names.get(("edge", str(child.get("key", ""))))
                    if not field_name:
                        continue
                    raw_value = child.text or ""
                    field_kind = edge_field_kinds.get(field_name, "float64")
                    value = _parse_typed_value(field_kind, raw_value)
                    if field_name == "weight":
                        weight = float(value)
                    if field_name in edge_field_kinds:
                        edge_attributes[field_name] = value
                edges.append(
                    GraphEdgeRecord(
                        src=int(item.get("source", 0)),
                        dst=int(item.get("target", 0)),
                        weight=weight,
                        active=True,
                        time_begin=0,
                        time_end=0,
                        attributes=edge_attributes,
                    )
                )

        return cls._from_interop_records(
            template=template,
            source_format="graphml",
            directed=directed,
            nodes=nodes,
            edges=edges,
        )

    @classmethod
    def from_gexf(
        cls,
        payload: str,
        *,
        template: "GraphObjectWarehouse",
    ) -> "GraphObjectWarehouse":
        root = ET.fromstring(payload)
        graph = next((item for item in root.iter() if _xml_local_name(item.tag) == "graph"), None)
        if graph is None:
            raise ValueError("gexf payload is missing a graph element")

        node_field_kinds = {field.name: field.kind for field in template.node_fields}
        edge_field_kinds = {field.name: field.kind for field in template.edge_fields}
        attribute_names: Dict[Tuple[str, str], str] = {}
        for attributes in graph.iter():
            if _xml_local_name(attributes.tag) != "attributes":
                continue
            attribute_class = str(attributes.get("class", ""))
            for item in attributes:
                if _xml_local_name(item.tag) != "attribute":
                    continue
                attribute_id = str(item.get("id", ""))
                title = str(item.get("title", ""))
                if attribute_class and attribute_id and title:
                    attribute_names[(attribute_class, attribute_id)] = title

        nodes: List[GraphNodeRecord] = []
        edges: List[GraphEdgeRecord] = []
        directed = str(graph.get("defaultedgetype", "undirected")).lower() == "directed"
        for item in graph.iter():
            tag = _xml_local_name(item.tag)
            if tag == "node":
                node_attributes: Dict[str, Any] = {}
                label = item.get("label")
                if label is not None and "label" in node_field_kinds:
                    node_attributes["label"] = _parse_typed_value(node_field_kinds["label"], label)
                for child in item:
                    if _xml_local_name(child.tag) != "attvalues":
                        continue
                    for attvalue in child:
                        if _xml_local_name(attvalue.tag) != "attvalue":
                            continue
                        field_name = attribute_names.get(("node", str(attvalue.get("for", ""))))
                        if field_name in node_field_kinds:
                            node_attributes[field_name] = _parse_typed_value(
                                node_field_kinds[field_name],
                                str(attvalue.get("value", "")),
                            )
                nodes.append(
                    GraphNodeRecord(
                        node_id=int(item.get("id", 0)),
                        active=True,
                        attributes=node_attributes,
                    )
                )
            elif tag == "edge":
                edge_attributes: Dict[str, Any] = {}
                weight = float(item.get("weight", 1.0))
                if "weight" in edge_field_kinds:
                    edge_attributes["weight"] = weight
                for child in item:
                    if _xml_local_name(child.tag) != "attvalues":
                        continue
                    for attvalue in child:
                        if _xml_local_name(attvalue.tag) != "attvalue":
                            continue
                        field_name = attribute_names.get(("edge", str(attvalue.get("for", ""))))
                        if not field_name:
                            continue
                        value = _parse_typed_value(
                            edge_field_kinds.get(field_name, "text_utf8"),
                            str(attvalue.get("value", "")),
                        )
                        if field_name == "weight":
                            weight = float(value)
                        if field_name in edge_field_kinds:
                            edge_attributes[field_name] = value
                edges.append(
                    GraphEdgeRecord(
                        src=int(item.get("source", 0)),
                        dst=int(item.get("target", 0)),
                        weight=weight,
                        active=True,
                        time_begin=0,
                        time_end=0,
                        attributes=edge_attributes,
                    )
                )

        return cls._from_interop_records(
            template=template,
            source_format="gexf",
            directed=directed,
            nodes=nodes,
            edges=edges,
        )

    def to_graphml(self) -> str:
        include_weight_field = all(field.name != "weight" for field in self.edge_fields)
        lines = [
            '<?xml version="1.0" encoding="UTF-8"?>',
            '<graphml xmlns="http://graphml.graphdrawing.org/xmlns">',
        ]
        for index, field in enumerate(self.node_fields):
            lines.append(
                f'  <key id="n{index}" for="node" attr.name="{_xml_escape(field.name)}" '
                f'attr.type="{self._graphml_type(field.kind)}"/>'
            )
        for index, field in enumerate(self.edge_fields):
            lines.append(
                f'  <key id="e{index}" for="edge" attr.name="{_xml_escape(field.name)}" '
                f'attr.type="{self._graphml_type(field.kind)}"/>'
            )
        if include_weight_field:
            lines.append('  <key id="e_weight" for="edge" attr.name="weight" attr.type="double"/>')
        lines.append(
            f'  <graph id="{_xml_escape(self.metadata.object_id)}" '
            f'edgedefault="{"directed" if self.metadata.directed else "undirected"}">'
        )
        for node in self.nodes:
            if not node.active:
                continue
            lines.append(f'    <node id="{node.node_id}">')
            for index, field in enumerate(self.node_fields):
                if field.name in node.attributes:
                    value = self._format_value(node.attributes[field.name])
                    lines.append(f'      <data key="n{index}">{_xml_escape(value)}</data>')
            lines.append("    </node>")
        for index, edge in enumerate(self.edges):
            if not edge.active:
                continue
            lines.append(
                f'    <edge id="edge-{index}" source="{edge.src}" target="{edge.dst}">'
            )
            if include_weight_field:
                lines.append(
                    f'      <data key="e_weight">{_xml_escape(self._format_value(edge.weight))}</data>'
                )
            for field_index, field in enumerate(self.edge_fields):
                if field.name in edge.attributes:
                    value = self._format_value(edge.attributes[field.name])
                    lines.append(f'      <data key="e{field_index}">{_xml_escape(value)}</data>')
            lines.append("    </edge>")
        lines.append("  </graph>")
        lines.append("</graphml>")
        return "\n".join(lines)

    def to_gexf(self) -> str:
        lines = [
            '<?xml version="1.0" encoding="UTF-8"?>',
            '<gexf xmlns="http://www.gexf.net/1.3" version="1.3">',
            f'  <graph defaultedgetype="{"directed" if self.metadata.directed else "undirected"}" mode="static">',
        ]
        if self.node_fields:
            lines.append('    <attributes class="node">')
            for index, field in enumerate(self.node_fields):
                lines.append(
                    f'      <attribute id="n{index}" title="{_xml_escape(field.name)}" '
                    f'type="{self._gexf_type(field.kind)}"/>'
                )
            lines.append("    </attributes>")
        if self.edge_fields:
            lines.append('    <attributes class="edge">')
            for index, field in enumerate(self.edge_fields):
                lines.append(
                    f'      <attribute id="e{index}" title="{_xml_escape(field.name)}" '
                    f'type="{self._gexf_type(field.kind)}"/>'
                )
            lines.append("    </attributes>")
        lines.append("    <nodes>")
        for node in self.nodes:
            if not node.active:
                continue
            node_label = self._format_value(node.attributes.get("label", node.node_id))
            lines.append(
                f'      <node id="{node.node_id}" label="{_xml_escape(node_label)}">'
            )
            if self.node_fields:
                lines.append("        <attvalues>")
                for index, field in enumerate(self.node_fields):
                    if field.name in node.attributes:
                        value = self._format_value(node.attributes[field.name])
                        lines.append(
                            f'          <attvalue for="n{index}" value="{_xml_escape(value)}"/>'
                        )
                lines.append("        </attvalues>")
            lines.append("      </node>")
        lines.append("    </nodes>")
        lines.append("    <edges>")
        for index, edge in enumerate(self.edges):
            if not edge.active:
                continue
            lines.append(
                f'      <edge id="edge-{index}" source="{edge.src}" target="{edge.dst}" '
                f'weight="{self._format_value(edge.weight)}">'
            )
            if self.edge_fields:
                lines.append("        <attvalues>")
                for field_index, field in enumerate(self.edge_fields):
                    if field.name in edge.attributes:
                        value = self._format_value(edge.attributes[field.name])
                        lines.append(
                            f'          <attvalue for="e{field_index}" value="{_xml_escape(value)}"/>'
                        )
                lines.append("        </attvalues>")
            lines.append("      </edge>")
        lines.append("    </edges>")
        lines.append("  </graph>")
        lines.append("</gexf>")
        return "\n".join(lines)


@dataclass(frozen=True)
class GraphDynamicReplaySet:
    version_tag: str
    metadata: GraphMetadata
    formal_asset_path: str
    base_object_id: str
    result_metadata: GraphMetadata
    result_compare_group: str
    result_acceptance_case_ids: Tuple[str, ...]
    workflow_lanes: Tuple[str, ...]
    events: Tuple[GraphReplayEvent, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_trace: Tuple[GraphVersionTraceStep, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("dynamic_replay_set", self.version_tag, self)

    def apply(self, warehouse: GraphObjectWarehouse) -> GraphObjectWarehouse:
        if warehouse.metadata.object_id != self.base_object_id:
            raise ValueError(
                f"replay {self.metadata.object_id} expects base object {self.base_object_id}, "
                f"got {warehouse.metadata.object_id}"
            )

        node_lookup = {
            node.node_id: {"active": node.active, "attributes": dict(node.attributes)}
            for node in warehouse.nodes
        }
        edge_items = [
            {
                "src": edge.src,
                "dst": edge.dst,
                "weight": edge.weight,
                "active": edge.active,
                "time_begin": edge.time_begin,
                "time_end": edge.time_end,
                "attributes": dict(edge.attributes),
            }
            for edge in warehouse.edges
        ]

        def _find_edge_index(src: int, dst: int) -> int:
            desired = _edge_key(warehouse.metadata.directed, src, dst)
            for index in range(len(edge_items) - 1, -1, -1):
                item = edge_items[index]
                if not item["active"]:
                    continue
                key = _edge_key(warehouse.metadata.directed, int(item["src"]), int(item["dst"]))
                if key == desired:
                    return index
            return -1

        for event in sorted(self.events, key=lambda item: item.timestamp_us):
            if event.kind == "add_edge":
                if event.src is None or event.dst is None or event.weight is None:
                    raise ValueError(f"replay event {event.event_id} is missing edge coordinates")
                edge_items.append(
                    {
                        "src": event.src,
                        "dst": event.dst,
                        "weight": event.weight,
                        "active": True,
                        "time_begin": event.timestamp_us,
                        "time_end": event.timestamp_us,
                        "attributes": dict(event.attributes),
                    }
                )
            elif event.kind == "remove_edge":
                if event.src is None or event.dst is None:
                    raise ValueError(f"replay event {event.event_id} is missing edge coordinates")
                edge_index = _find_edge_index(event.src, event.dst)
                if edge_index < 0:
                    raise ValueError(f"replay event {event.event_id} cannot find edge to remove")
                edge_items[edge_index]["active"] = False
                edge_items[edge_index]["time_end"] = event.timestamp_us
            elif event.kind == "update_edge_weight":
                if event.src is None or event.dst is None or event.weight is None:
                    raise ValueError(f"replay event {event.event_id} is missing edge coordinates")
                edge_index = _find_edge_index(event.src, event.dst)
                if edge_index < 0:
                    raise ValueError(f"replay event {event.event_id} cannot find edge to update")
                edge_items[edge_index]["weight"] = event.weight
                edge_items[edge_index]["time_end"] = event.timestamp_us
            elif event.kind == "set_node_attr":
                if event.node is None or event.field_name is None:
                    raise ValueError(f"replay event {event.event_id} is missing node attribute target")
                if event.node not in node_lookup:
                    raise ValueError(f"replay event {event.event_id} cannot find node {event.node}")
                node_lookup[event.node]["attributes"][event.field_name] = event.value
            elif event.kind == "set_edge_attr":
                if event.src is None or event.dst is None or event.field_name is None:
                    raise ValueError(f"replay event {event.event_id} is missing edge attribute target")
                edge_index = _find_edge_index(event.src, event.dst)
                if edge_index < 0:
                    raise ValueError(f"replay event {event.event_id} cannot find edge attribute target")
                edge_items[edge_index]["attributes"][event.field_name] = event.value
                edge_items[edge_index]["time_end"] = event.timestamp_us
            else:
                raise ValueError(f"unsupported replay event kind {event.kind}")

        applied_diagnostics = tuple(warehouse.diagnostics) + tuple(self.diagnostics) + (
            DiagnosticRecord(
                code="HALA_GRAPH_REPLAY_APPLIED",
                severity=DiagnosticSeverity.INFO,
                message="dynamic replay was applied to a frozen warehouse",
                context={
                    "replay_object_id": self.metadata.object_id,
                    "base_object_id": warehouse.metadata.object_id,
                    "result_object_id": self.result_metadata.object_id,
                },
            ),
        )
        version_trace = tuple(warehouse.version_trace) + tuple(self.version_trace) + (
            GraphVersionTraceStep(
                step_index=len(warehouse.version_trace) + len(self.version_trace),
                stage="replay_applied",
                input_object_id=warehouse.metadata.object_id,
                output_object_id=self.result_metadata.object_id,
                note="dynamic replay events were applied to the base warehouse",
            ),
        )
        nodes = tuple(
            GraphNodeRecord(
                node_id=node_id,
                active=bool(value["active"]),
                attributes=dict(value["attributes"]),
            )
            for node_id, value in sorted(node_lookup.items())
        )
        edges = tuple(
            GraphEdgeRecord(
                src=int(item["src"]),
                dst=int(item["dst"]),
                weight=float(item["weight"]),
                active=bool(item["active"]),
                time_begin=int(item["time_begin"]),
                time_end=int(item["time_end"]),
                attributes=dict(item["attributes"]),
            )
            for item in edge_items
        )
        return GraphObjectWarehouse(
            version_tag=self.version_tag,
            metadata=self.result_metadata,
            workspace_object_kind=warehouse.workspace_object_kind,
            formal_asset_path=f"generated://{self.result_metadata.object_id}",
            compare_group=self.result_compare_group,
            integration_targets=warehouse.integration_targets,
            acceptance_case_ids=self.result_acceptance_case_ids,
            exportable_formats=warehouse.exportable_formats,
            node_fields=warehouse.node_fields,
            edge_fields=warehouse.edge_fields,
            nodes=nodes,
            edges=edges,
            diagnostics=applied_diagnostics,
            version_trace=version_trace,
        )


@dataclass(frozen=True)
class GraphPathAnalysisTask:
    version_tag: str
    metadata: GraphMetadata
    source_object_id: str
    formal_asset_path: str
    workflow_lanes: Tuple[str, ...]
    algorithm: str
    source_nodes: Tuple[int, ...]
    target_node: int
    distance_by_node: Mapping[int, float]
    parent_by_node: Mapping[int, Optional[int]]
    push_count: int
    pop_count: int
    relax_count: int
    benchmark_group: str
    execution_chain: Tuple[str, ...]
    status: str
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_trace: Tuple[GraphVersionTraceStep, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("path_analysis_task_sheet", self.version_tag, self)

    def path_nodes(self) -> Tuple[int, ...]:
        if self.target_node not in self.parent_by_node and self.target_node not in self.distance_by_node:
            return ()
        path = [self.target_node]
        current = self.target_node
        seen = {current}
        while True:
            parent = self.parent_by_node.get(current)
            if parent is None:
                break
            if parent in seen:
                raise ValueError("path task parent chain contains a cycle")
            path.append(parent)
            seen.add(parent)
            current = parent
        path.reverse()
        return tuple(path)


@dataclass(frozen=True)
class GraphFlowBenchmark:
    version_tag: str
    metadata: GraphMetadata
    source_object_id: str
    formal_asset_path: str
    workflow_lanes: Tuple[str, ...]
    algorithm: str
    source_node: int
    sink_node: int
    max_flow_value: float
    min_cut_value: float
    source_partition_nodes: Tuple[int, ...]
    sink_partition_nodes: Tuple[int, ...]
    push_count: int
    pop_count: int
    relax_count: int
    augment_count: int
    benchmark_group: str
    execution_chain: Tuple[str, ...]
    status: str
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_trace: Tuple[GraphVersionTraceStep, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("flow_benchmark_hook", self.version_tag, self)

    def cut_partition(self) -> Tuple[Tuple[int, ...], Tuple[int, ...]]:
        return self.source_partition_nodes, self.sink_partition_nodes


@dataclass(frozen=True)
class GraphCommunityDiscoveryReport:
    version_tag: str
    metadata: GraphMetadata
    source_object_id: str
    formal_asset_path: str
    workflow_lanes: Tuple[str, ...]
    algorithm: str
    membership_by_node: Mapping[int, int]
    community_count: int
    scc_count: int
    bridge_edges: Tuple[Tuple[int, int], ...]
    modularity: float
    iteration_count: int
    status: str
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_trace: Tuple[GraphVersionTraceStep, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("community_discovery_report", self.version_tag, self)

    def communities(self) -> Dict[int, Tuple[int, ...]]:
        grouped: Dict[int, List[int]] = {}
        for node_id, community_id in sorted(self.membership_by_node.items()):
            grouped.setdefault(community_id, []).append(node_id)
        return {community_id: tuple(nodes) for community_id, nodes in grouped.items()}


@dataclass(frozen=True)
class GraphAssetIndexEntry:
    object_id: str
    artifact_kind: str
    asset_path: str
    scenario: str
    public: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class GraphFormalObjectDescriptor:
    object_id: str
    display_name: str
    artifact_kind: str
    asset_path: str
    scenario: str
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    public: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_formal_object", GRAPH_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class GraphCapabilityContract:
    capability: str
    state: str
    object_type: str
    dependency: str
    note: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class GraphCapabilityCommitment:
    capability_id: str
    display_name: str
    covered_capabilities: Tuple[str, ...]
    commitment: str
    current_stage: str
    mainline_decision_stage: str
    disposition: str
    served_workflows: Tuple[str, ...]
    evidence_assets: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_capability_commitment", GRAPH_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class GraphUserRoleProfile:
    role_id: str
    display_name: str
    working_mode: str
    served_workflows: Tuple[str, ...]
    required_capabilities: Tuple[str, ...]
    evidence_assets: Tuple[str, ...]
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_user_role_profile", GRAPH_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class GraphTemplateAsset:
    template_id: str
    display_name: str
    scenario: str
    workflow_lane: str
    asset_path: str
    primary_object_id: str
    required_objects: Tuple[str, ...]
    public: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_template_asset", GRAPH_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class GraphTemplateBundle:
    version_tag: str
    stage: str
    bundle_id: str
    deliverable_id: str
    integration_targets: Tuple[str, ...]
    templates: Tuple[GraphTemplateAsset, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_template_bundle", self.version_tag, self)


@dataclass(frozen=True)
class GraphStageDeliverable:
    deliverable_id: str
    category: str
    asset_path: str
    stage: str
    summary: str
    public: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_stage_deliverable", GRAPH_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class GraphStageChecklistItem:
    checklist_id: str
    area: str
    objective: str
    deliverables: Tuple[str, ...]
    completion_signal: str
    status: str
    owner_workflows: Tuple[str, ...]
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_stage_checklist_item", GRAPH_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class GraphPublicSamplePackage:
    sample_id: str
    display_name: str
    scenario: str
    workflow_lanes: Tuple[str, ...]
    asset_path: str
    object_ids: Tuple[str, ...]
    package_kinds: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    public: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_public_sample_package", GRAPH_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class GraphPublicSampleBundle:
    version_tag: str
    stage: str
    bundle_id: str
    deliverable_id: str
    integration_targets: Tuple[str, ...]
    samples: Tuple[GraphPublicSamplePackage, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_public_sample_bundle", self.version_tag, self)


@dataclass(frozen=True)
class GraphPromotionRule:
    capability_id: str
    current_state: str
    target_state: str
    target_stage: str
    condition: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_promotion_rule", GRAPH_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class GraphWorkspaceRoute:
    route_id: str
    display_name: str
    target: str
    package_kinds: Tuple[str, ...]
    required_objects: Tuple[str, ...]
    workflow_lanes: Tuple[str, ...]
    scheduler_lane: str
    project_space_family: str
    public: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_workspace_route", GRAPH_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class GraphFormalAssetReturnPath:
    return_id: str
    source_object_id: str
    target_object_id: str
    target_asset_path: str
    artifact_kind: str
    workflow_lane: str
    require_lineage: bool
    require_diagnostics: bool
    integration_targets: Tuple[str, ...]
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_formal_asset_return_path", GRAPH_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class GraphAcceptanceCase:
    case_id: str
    stage: str
    scenario: str
    required_objects: Tuple[str, ...]
    workflow_lanes: Tuple[str, ...]
    thresholds: Mapping[str, float]
    asset_path: str
    evidence: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    public: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_acceptance_case", GRAPH_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class GraphAcceptanceManifest:
    version_tag: str
    stage: str
    manifest_id: str
    deliverable_id: str
    dimensions: Tuple[str, ...]
    thresholds: Mapping[str, float]
    cases: Tuple[GraphAcceptanceCase, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_acceptance_manifest", self.version_tag, self)


@dataclass(frozen=True)
class GraphFoundationAcceptanceResult:
    case_id: str
    passed: bool
    metrics: Mapping[str, Any]
    required_objects: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_foundation_acceptance_result", GRAPH_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class GraphFoundationAcceptanceEvaluation:
    case_results: Tuple[GraphFoundationAcceptanceResult, ...]
    passed: bool
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_foundation_acceptance_evaluation", GRAPH_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class GraphPhaseProgressionStep:
    stage: str
    focus: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_phase_progression_step", GRAPH_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class GraphFreezeReadinessReport:
    packet_id: str
    stage: str
    ready: bool
    acceptance_all_passed: bool
    bundle_assets_ready: bool
    table_contract_coverage_ready: bool
    stage_checklist_ready: bool
    formal_asset_return_paths_ready: bool
    warehouse_compare_ready: bool
    archive_assets_ready: bool
    template_bundle_ready: bool
    public_sample_bundle_ready: bool
    hardware_fallback_ready: bool
    capability_commitment_ready: bool
    user_role_profile_ready: bool
    workspace_internal_record_ready: bool
    workspace_public_record_ready: bool
    missing_delivery_categories: Tuple[str, ...]
    pending_first_usable_promotion_ids: Tuple[str, ...]
    public_capability_count: int
    internal_validation_capability_count: int
    formal_object_count: int
    acceptance_case_count: int
    bridge_plan_count: int
    stage_deliverable_count: int
    stage_checklist_count: int
    template_asset_count: int
    public_sample_count: int
    route_contract_count: int
    formal_asset_return_path_count: int
    hardware_plan_count: int

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_freeze_readiness_report", GRAPH_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class GraphFirstUsableReadinessReport:
    packet_id: str
    current_stage: str
    target_stage: str
    target_stage_focus: str
    status: str
    ready: bool
    foundation_ready: bool
    acceptance_all_passed: bool
    public_capability_count: int
    internal_validation_capability_count: int
    deliverable_count: int
    integration_target_count: int
    hardware_lane_count: int
    pending_promotion_ids: Tuple[str, ...]
    blocking_bridge_ids: Tuple[str, ...]
    missing_delivery_categories: Tuple[str, ...]
    blocking_reasons: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_first_usable_readiness_report", GRAPH_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class GraphFirstUsablePromotionGate:
    capability_id: str
    current_state: str
    target_state: str
    target_stage: str
    status: str
    ready: bool
    metrics: Mapping[str, float]
    condition: str
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_first_usable_promotion_gate", GRAPH_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class GraphBridgePlan:
    bridge_id: str
    scope: str
    allowed_stage: str
    replacement_plan: str
    exit_condition: str
    validation_reference: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_bridge_plan", GRAPH_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class GraphExternalBridgePolicy(MappingABC[str, str]):
    entries: Mapping[str, str]

    def __getitem__(self, key: str) -> str:
        return self.entries[key]

    def __iter__(self) -> Iterator[str]:
        return iter(self.entries)

    def __len__(self) -> int:
        return len(self.entries)

    def to_dict(self) -> Dict[str, Any]:
        return {str(key): str(value) for key, value in self.entries.items()}

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_external_bridge_policy", GRAPH_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class GraphFoundationPacket:
    packet: str
    stage: str
    version_semantics: str
    frozen_objects: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_only_capabilities: Tuple[str, ...]
    workflows_served: Tuple[Mapping[str, Any], ...]
    shared_foundation_alignment: Mapping[str, str]
    acceptance_thresholds: Mapping[str, Any]
    formal_objects: Tuple[GraphFormalObjectDescriptor, ...]
    capability_contracts: Tuple[GraphCapabilityContract, ...]
    capability_commitments: Tuple[GraphCapabilityCommitment, ...]
    acceptance_cases: Tuple[GraphAcceptanceCase, ...]
    bridge_plans: Tuple[GraphBridgePlan, ...]
    module_relationships: Mapping[str, Mapping[str, str]]
    template_bundle_asset_path: str
    template_bundle: GraphTemplateBundle
    template_assets: Tuple[GraphTemplateAsset, ...]
    stage_deliverables: Tuple[GraphStageDeliverable, ...]
    stage_checklist: Tuple[GraphStageChecklistItem, ...]
    acceptance_manifest_asset_path: str
    acceptance_manifest: GraphAcceptanceManifest
    table_contract_asset_path: str
    table_contract_bundle: GraphTableContractBundle
    public_sample_bundle_asset_path: str
    public_sample_bundle: GraphPublicSampleBundle
    public_sample_packages: Tuple[GraphPublicSamplePackage, ...]
    promotion_rules: Tuple[GraphPromotionRule, ...]
    user_role_profiles: Tuple[GraphUserRoleProfile, ...]
    asset_index: Tuple[GraphAssetIndexEntry, ...]
    asset_paths: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    workspace_entry_id: str
    route_contracts: Tuple[GraphWorkspaceRoute, ...]
    formal_asset_return_paths: Tuple[GraphFormalAssetReturnPath, ...]
    hardware_plan_asset_path: str
    hardware_evaluation_lanes: Tuple[str, ...]
    hardware_plan_bundle: GraphHardwarePlanBundle
    external_bridge_policy: Mapping[str, str]
    acceptance_evaluation: GraphFoundationAcceptanceEvaluation
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_foundation_packet", self.version_semantics, self)


@dataclass(frozen=True)
class GraphFoundationWorkspaceEntry:
    entry_id: str
    foundation_packet: "GraphFoundationPacket"
    route_contracts: Tuple[GraphWorkspaceRoute, ...]
    template_bundle: GraphTemplateBundle
    public_sample_bundle: GraphPublicSampleBundle
    acceptance_manifest: GraphAcceptanceManifest
    public_sample_packages: Tuple[GraphPublicSamplePackage, ...]
    template_assets: Tuple[GraphTemplateAsset, ...]
    stage_checklist: Tuple[GraphStageChecklistItem, ...]
    formal_asset_return_paths: Tuple[GraphFormalAssetReturnPath, ...]
    table_contract_bundle: GraphTableContractBundle
    hardware_plan_bundle: GraphHardwarePlanBundle
    acceptance_evaluation: GraphFoundationAcceptanceEvaluation
    asset_inventory: Mapping[str, bool]
    integration_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("graph_foundation_workspace_entry", GRAPH_FOUNDATION_VERSION, self)


def _metadata_from_payload(payload: Mapping[str, Any]) -> GraphMetadata:
    return GraphMetadata(
        schema_version=int(payload.get("schema_version", 1)),
        revision=int(payload.get("revision", 1)),
        lineage_revision=int(payload.get("lineage_revision", 0)),
        object_kind=str(payload.get("object_kind", "")),
        source_format=str(payload.get("source_format", "none")),
        directed=bool(payload.get("directed", False)),
        dynamic_graph=bool(payload.get("dynamic_graph", False)),
        multi_attribute=bool(payload.get("multi_attribute", False)),
        object_id=str(payload.get("object_id", "")),
        project_id=str(payload.get("project_id", "")),
        workspace_id=str(payload.get("workspace_id", "")),
        object_name=str(payload.get("object_name", "")),
        stage=str(payload.get("stage", GRAPH_FOUNDATION_STAGE)),
        scenario=str(payload.get("scenario", "")),
        created_at=str(payload.get("created_at", "")),
        updated_at=str(payload.get("updated_at", "")),
        producer=str(payload.get("producer", "")),
    )


def _version_trace_from_payload(items: Sequence[Mapping[str, Any]]) -> Tuple[GraphVersionTraceStep, ...]:
    return tuple(
        GraphVersionTraceStep(
            step_index=int(item.get("step_index", index)),
            stage=str(item.get("stage", "")),
            input_object_id=str(item.get("input_object_id", "")),
            output_object_id=str(item.get("output_object_id", "")),
            note=str(item.get("note", "")),
        )
        for index, item in enumerate(items)
    )


def _field_tuple(items: Sequence[Mapping[str, Any]]) -> Tuple[GraphTableField, ...]:
    return tuple(
        GraphTableField(
            name=str(item.get("name", "")),
            kind=str(item.get("kind", "text_utf8")),
            unit=str(item.get("unit", "")),
            encoding=str(item.get("encoding", "")),
            precision=str(item.get("precision", "")),
        )
        for item in items
    )


def _node_tuple(items: Sequence[Mapping[str, Any]]) -> Tuple[GraphNodeRecord, ...]:
    return tuple(
        GraphNodeRecord(
            node_id=int(item.get("node_id", 0)),
            active=bool(item.get("active", True)),
            attributes=dict(item.get("attributes", {})),
        )
        for item in items
    )


def _edge_tuple(items: Sequence[Mapping[str, Any]]) -> Tuple[GraphEdgeRecord, ...]:
    return tuple(
        GraphEdgeRecord(
            src=int(item.get("src", 0)),
            dst=int(item.get("dst", 0)),
            weight=float(item.get("weight", 1.0)),
            active=bool(item.get("active", True)),
            time_begin=int(item.get("time_begin", 0)),
            time_end=int(item.get("time_end", 0)),
            attributes=dict(item.get("attributes", {})),
        )
        for item in items
    )


def _replay_events(items: Sequence[Mapping[str, Any]]) -> Tuple[GraphReplayEvent, ...]:
    return tuple(
        GraphReplayEvent(
            event_id=str(item.get("event_id", f"event-{index}")),
            kind=str(item.get("kind", "")),
            timestamp_us=int(item.get("timestamp_us", 0)),
            node=None if item.get("node") is None else int(item["node"]),
            src=None if item.get("src") is None else int(item["src"]),
            dst=None if item.get("dst") is None else int(item["dst"]),
            weight=None if item.get("weight") is None else float(item["weight"]),
            field_name=None if item.get("field_name") is None else str(item["field_name"]),
            value=item.get("value"),
            attributes=dict(item.get("attributes", {})),
            note=str(item.get("note", "")),
        )
        for index, item in enumerate(items)
    )


@lru_cache(maxsize=1)
def _foundation_asset() -> Dict[str, Any]:
    return _load_json(_asset_dir() / "graph_foundation_freeze.json")


@lru_cache(maxsize=1)
def hala_graph_external_bridge_policy() -> GraphExternalBridgePolicy:
    payload = _load_json(_asset_dir() / "graph_foundation_freeze.json")
    return GraphExternalBridgePolicy(
        entries=MappingProxyType(
            {
                str(key): str(value)
                for key, value in payload.get("external_bridge_policy", {}).items()
            }
        )
    )


def _asset_index_by_kind(kind: str) -> Tuple[GraphAssetIndexEntry, ...]:
    entries = []
    for item in _foundation_asset().get("asset_index", ()):
        if str(item.get("artifact_kind", "")) != kind:
            continue
        entries.append(
            GraphAssetIndexEntry(
                object_id=str(item["object_id"]),
                artifact_kind=str(item["artifact_kind"]),
                asset_path=str(item["asset_path"]),
                scenario=str(item.get("scenario", "")),
                public=bool(item.get("public", True)),
            )
        )
    return tuple(entries)


def _asset_index_entry_by_object_id(object_id: str) -> GraphAssetIndexEntry:
    for item in _foundation_asset().get("asset_index", ()):
        if str(item.get("object_id", "")) != object_id:
            continue
        return GraphAssetIndexEntry(
            object_id=str(item["object_id"]),
            artifact_kind=str(item["artifact_kind"]),
            asset_path=str(item["asset_path"]),
            scenario=str(item.get("scenario", "")),
            public=bool(item.get("public", True)),
        )
    raise KeyError(f"unknown graph asset object id {object_id!r}")


def _asset_path_for(kind: str, object_id: str) -> Path:
    for entry in _asset_index_by_kind(kind):
        if entry.object_id == object_id:
            return _project_root() / Path(entry.asset_path)
    raise KeyError(f"unknown {kind} object id {object_id}")


def _resolve_asset_path(asset_path: str) -> Optional[Path]:
    normalized = str(asset_path)
    if normalized.startswith("generated://"):
        return None
    return _project_root() / Path(normalized)


def _frozen_asset_path_by_name(name: str) -> str:
    asset_path = GRAPH_FROZEN_ASSET_PATHS.get(name)
    if asset_path is None:
        raise KeyError(f"unknown frozen graph asset {name!r}")
    return asset_path


def _bundle_asset(asset_key: str, default_filename: str) -> Dict[str, Any]:
    asset_path = str(
        _foundation_asset().get(asset_key, f"rsrc/hala-graph/assets/{default_filename}")
    )
    resolved = _resolve_asset_path(asset_path)
    if resolved is None:
        raise ValueError(f"bundle asset {asset_key} resolves to a generated path")
    return _load_json(resolved)


def _warehouse_field_signature(fields_: Sequence[GraphTableField]) -> Tuple[Tuple[str, str, str, str, str], ...]:
    return tuple(
        (field.name, field.kind, field.unit, field.encoding, field.precision)
        for field in fields_
    )


def _warehouse_object_ids() -> Tuple[str, ...]:
    return tuple(entry.object_id for entry in _asset_index_by_kind("graph_object_warehouse"))


def _asset_inventory() -> Dict[str, bool]:
    return {
        str(path): (_resolve_asset_path(str(path)) is None or _resolve_asset_path(str(path)).exists())
        for path in _foundation_asset().get("asset_paths", ())
    }


def _metadata_field_completion(metadata: GraphMetadata) -> float:
    required_fields = (
        metadata.schema_version > 0,
        bool(metadata.object_kind),
        bool(metadata.source_format),
        bool(metadata.object_id),
        bool(metadata.project_id),
        bool(metadata.workspace_id),
        bool(metadata.object_name),
        bool(metadata.stage),
        bool(metadata.scenario),
        bool(metadata.created_at),
        bool(metadata.updated_at),
        bool(metadata.producer),
    )
    return float(sum(1 for item in required_fields if item)) / float(len(required_fields))


def _thresholds_met(metrics: Mapping[str, Any], thresholds: Mapping[str, float]) -> bool:
    for key, threshold in thresholds.items():
        if float(metrics.get(key, float("-inf"))) < float(threshold):
            return False
    return True


def _acceptance_diagnostics(
    case_id: str,
    passed: bool,
    metrics: Mapping[str, Any],
) -> Tuple[DiagnosticRecord, ...]:
    severity = DiagnosticSeverity.INFO if passed else DiagnosticSeverity.WARNING
    code = "HALA_GRAPH_ACCEPTANCE_PASS" if passed else "HALA_GRAPH_ACCEPTANCE_FAIL"
    message = (
        "foundation acceptance case is satisfied"
        if passed
        else "foundation acceptance case does not satisfy frozen thresholds"
    )
    return (
        DiagnosticRecord(
            code=code,
            severity=severity,
            message=message,
            context={"case_id": case_id, "metrics": dict(metrics)},
        ),
    )


def _workspace_record_for_entry(entry: GraphAssetIndexEntry) -> Dict[str, Any]:
    if entry.artifact_kind == "graph_object_warehouse":
        return hala_graph_load_builtin_warehouse(entry.object_id).to_workspace_record()
    if entry.artifact_kind == "dynamic_replay_set":
        return hala_graph_load_builtin_replay_set(entry.object_id).to_workspace_record()
    if entry.artifact_kind == "path_analysis_task_sheet":
        return hala_graph_load_builtin_path_task(entry.object_id).to_workspace_record()
    if entry.artifact_kind == "flow_benchmark_hook":
        return hala_graph_load_builtin_flow_benchmark(entry.object_id).to_workspace_record()
    if entry.artifact_kind == "community_discovery_report":
        return hala_graph_load_builtin_community_report(entry.object_id).to_workspace_record()
    raise KeyError(f"unsupported asset kind {entry.artifact_kind}")


def _template_asset_from_payload(item: Mapping[str, Any]) -> GraphTemplateAsset:
    return GraphTemplateAsset(
        template_id=str(item["template_id"]),
        display_name=str(item["display_name"]),
        scenario=str(item["scenario"]),
        workflow_lane=str(item["workflow_lane"]),
        asset_path=str(item["asset_path"]),
        primary_object_id=str(item["primary_object_id"]),
        required_objects=tuple(str(name) for name in item.get("required_objects", ())),
        public=bool(item.get("public", True)),
    )


def _public_sample_package_from_payload(item: Mapping[str, Any]) -> GraphPublicSamplePackage:
    return GraphPublicSamplePackage(
        sample_id=str(item["sample_id"]),
        display_name=str(item["display_name"]),
        scenario=str(item["scenario"]),
        workflow_lanes=tuple(str(name) for name in item.get("workflow_lanes", ())),
        asset_path=str(item["asset_path"]),
        object_ids=tuple(str(name) for name in item.get("object_ids", ())),
        package_kinds=tuple(str(name) for name in item.get("package_kinds", ())),
        integration_targets=tuple(str(name) for name in item.get("integration_targets", ())),
        diagnostics=_diagnostic_tuple(item.get("diagnostics", ())),
        public=bool(item.get("public", True)),
    )


def _acceptance_case_from_payload(item: Mapping[str, Any]) -> GraphAcceptanceCase:
    return GraphAcceptanceCase(
        case_id=str(item["case_id"]),
        stage=str(item.get("stage", GRAPH_FOUNDATION_STAGE)),
        scenario=str(item.get("scenario", "")),
        required_objects=tuple(str(name) for name in item.get("required_objects", ())),
        workflow_lanes=tuple(str(name) for name in item.get("workflow_lanes", ())),
        thresholds={str(key): float(value) for key, value in item.get("thresholds", {}).items()},
        asset_path=str(item["asset_path"]),
        evidence=tuple(str(name) for name in item.get("evidence", ())),
        diagnostics=_diagnostic_tuple(item.get("diagnostics", ())),
        public=bool(item.get("public", True)),
    )


@lru_cache(maxsize=1)
def hala_graph_capability_contracts() -> Tuple[GraphCapabilityContract, ...]:
    return tuple(
        GraphCapabilityContract(
            capability=str(item["capability"]),
            state=str(item["state"]),
            object_type=str(item["object_type"]),
            dependency=str(item.get("dependency", "")),
            note=str(item.get("note", "")),
        )
        for item in _foundation_asset().get("capability_contracts", ())
    )


@lru_cache(maxsize=1)
def hala_graph_capability_commitments() -> Tuple[GraphCapabilityCommitment, ...]:
    return tuple(
        GraphCapabilityCommitment(
            capability_id=str(item["capability_id"]),
            display_name=str(item["display_name"]),
            covered_capabilities=tuple(
                str(name) for name in item.get("covered_capabilities", ())
            ),
            commitment=str(item.get("commitment", "public_freeze")),
            current_stage=str(item.get("current_stage", GRAPH_FOUNDATION_STAGE)),
            mainline_decision_stage=str(
                item.get("mainline_decision_stage", "first_usable_capability")
            ),
            disposition=str(item.get("disposition", "public_commitment")),
            served_workflows=tuple(str(name) for name in item.get("served_workflows", ())),
            evidence_assets=tuple(str(path) for path in item.get("evidence_assets", ())),
            integration_targets=tuple(str(name) for name in item.get("integration_targets", ())),
            summary=str(item.get("summary", "")),
        )
        for item in _foundation_asset().get("capability_commitments", ())
    )


@lru_cache(maxsize=8)
def hala_graph_capability_commitment(
    capability_id: str,
) -> GraphCapabilityCommitment:
    for item in hala_graph_capability_commitments():
        if item.capability_id == capability_id:
            return item
    raise KeyError(f"unknown graph capability commitment {capability_id!r}")


@lru_cache(maxsize=1)
def hala_graph_capability_commitment_workspace_records() -> Tuple[Dict[str, Any], ...]:
    return tuple(item.to_workspace_record() for item in hala_graph_capability_commitments())


@lru_cache(maxsize=8)
def hala_graph_capability_commitment_workspace_record(capability_id: str) -> Dict[str, Any]:
    return hala_graph_capability_commitment(capability_id).to_workspace_record()


@lru_cache(maxsize=1)
def hala_graph_user_role_profiles() -> Tuple[GraphUserRoleProfile, ...]:
    return tuple(
        GraphUserRoleProfile(
            role_id=str(item["role_id"]),
            display_name=str(item["display_name"]),
            working_mode=str(item.get("working_mode", "")),
            served_workflows=tuple(str(name) for name in item.get("served_workflows", ())),
            required_capabilities=tuple(
                str(name) for name in item.get("required_capabilities", ())
            ),
            evidence_assets=tuple(str(path) for path in item.get("evidence_assets", ())),
            summary=str(item.get("summary", "")),
        )
        for item in _foundation_asset().get("user_role_profiles", ())
    )


@lru_cache(maxsize=8)
def hala_graph_user_role_profile(role_id: str) -> GraphUserRoleProfile:
    for item in hala_graph_user_role_profiles():
        if item.role_id == role_id:
            return item
    raise KeyError(f"unknown graph user role profile {role_id!r}")


@lru_cache(maxsize=1)
def hala_graph_user_role_profile_workspace_records() -> Tuple[Dict[str, Any], ...]:
    return tuple(item.to_workspace_record() for item in hala_graph_user_role_profiles())


@lru_cache(maxsize=8)
def hala_graph_user_role_profile_workspace_record(role_id: str) -> Dict[str, Any]:
    return hala_graph_user_role_profile(role_id).to_workspace_record()


@lru_cache(maxsize=1)
def hala_graph_template_bundle() -> GraphTemplateBundle:
    payload = _bundle_asset("template_bundle_asset_path", "graph_template_bundle.json")
    templates = tuple(_template_asset_from_payload(item) for item in payload.get("templates", ()))
    bundle_targets = tuple(str(name) for name in payload.get("integration_targets", ()))
    diagnostics = list(_diagnostic_tuple(payload.get("diagnostics", ())))
    missing_required = [item.template_id for item in templates if not item.required_objects]
    if missing_required:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_TEMPLATE_BUNDLE_OBJECT_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="one or more graph templates are missing required object bindings",
                context={"template_ids": missing_required},
            )
        )
    foundation_targets = tuple(str(item) for item in _foundation_asset().get("integration_targets", ()))
    if bundle_targets and set(bundle_targets) != set(foundation_targets):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_TEMPLATE_BUNDLE_TARGET_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="graph template bundle integration targets differ from the frozen foundation packet",
                context={
                    "bundle_targets": bundle_targets,
                    "foundation_targets": foundation_targets,
                },
            )
        )
    return GraphTemplateBundle(
        version_tag=str(payload.get("version_tag", GRAPH_FOUNDATION_VERSION)),
        stage=str(payload.get("stage", GRAPH_FOUNDATION_STAGE)),
        bundle_id=str(payload.get("bundle_id", "graph_template_bundle_v1")),
        deliverable_id=str(payload.get("deliverable_id", "graph_template_bundle")),
        integration_targets=bundle_targets,
        templates=templates,
        diagnostics=tuple(diagnostics),
    )


def hala_graph_template_assets() -> Tuple[GraphTemplateAsset, ...]:
    return hala_graph_template_bundle().templates


@lru_cache(maxsize=8)
def hala_graph_template_asset(
    template_id: str,
    *,
    public_only: bool = True,
) -> GraphTemplateAsset:
    for template in hala_graph_template_assets():
        if template.template_id != template_id:
            continue
        if public_only and not template.public:
            break
        return template
    visibility = "public" if public_only else "public or internal"
    raise KeyError(f"unknown {visibility} graph template asset {template_id!r}")


@lru_cache(maxsize=2)
def hala_graph_template_assets_for_workflow(
    workflow_lane: str,
    *,
    public_only: bool = True,
) -> Tuple[GraphTemplateAsset, ...]:
    return tuple(
        template
        for template in hala_graph_template_assets()
        if template.workflow_lane == workflow_lane and (template.public or not public_only)
    )


@lru_cache(maxsize=8)
def hala_graph_template_assets_for_object(
    object_id: str,
    *,
    public_only: bool = True,
) -> Tuple[GraphTemplateAsset, ...]:
    return tuple(
        template
        for template in hala_graph_template_assets()
        if object_id in template.required_objects and (template.public or not public_only)
    )


@lru_cache(maxsize=2)
def hala_graph_template_asset_workspace_records(
    *,
    public_only: bool = True,
) -> Tuple[Dict[str, Any], ...]:
    return tuple(
        template.to_workspace_record()
        for template in hala_graph_template_assets()
        if template.public or not public_only
    )


@lru_cache(maxsize=8)
def hala_graph_template_asset_workspace_record(
    template_id: str,
    *,
    public_only: bool = True,
) -> Dict[str, Any]:
    return hala_graph_template_asset(
        template_id,
        public_only=public_only,
    ).to_workspace_record()


@lru_cache(maxsize=1)
def hala_graph_stage_deliverables() -> Tuple[GraphStageDeliverable, ...]:
    return tuple(
        GraphStageDeliverable(
            deliverable_id=str(item["deliverable_id"]),
            category=str(item["category"]),
            asset_path=str(item["asset_path"]),
            stage=str(item.get("stage", GRAPH_FOUNDATION_STAGE)),
            summary=str(item.get("summary", "")),
            public=bool(item.get("public", True)),
        )
        for item in _foundation_asset().get("stage_deliverables", ())
    )


@lru_cache(maxsize=8)
def hala_graph_stage_deliverable(
    deliverable_id: str,
    *,
    public_only: bool = True,
) -> GraphStageDeliverable:
    for deliverable in hala_graph_stage_deliverables():
        if deliverable.deliverable_id != deliverable_id:
            continue
        if public_only and not deliverable.public:
            break
        return deliverable
    visibility = "public" if public_only else "public or internal"
    raise KeyError(f"unknown {visibility} graph stage deliverable {deliverable_id!r}")


@lru_cache(maxsize=2)
def hala_graph_stage_deliverable_workspace_records(
    *,
    public_only: bool = True,
) -> Tuple[Dict[str, Any], ...]:
    return tuple(
        deliverable.to_workspace_record()
        for deliverable in hala_graph_stage_deliverables()
        if deliverable.public or not public_only
    )


@lru_cache(maxsize=8)
def hala_graph_stage_deliverable_workspace_record(
    deliverable_id: str,
    *,
    public_only: bool = True,
) -> Dict[str, Any]:
    return hala_graph_stage_deliverable(
        deliverable_id,
        public_only=public_only,
    ).to_workspace_record()


@lru_cache(maxsize=1)
def hala_graph_stage_checklist() -> Tuple[GraphStageChecklistItem, ...]:
    return tuple(
        GraphStageChecklistItem(
            checklist_id=str(item["checklist_id"]),
            area=str(item["area"]),
            objective=str(item.get("objective", "")),
            deliverables=tuple(str(name) for name in item.get("deliverables", ())),
            completion_signal=str(item.get("completion_signal", "")),
            status=str(item.get("status", "")),
            owner_workflows=tuple(str(name) for name in item.get("owner_workflows", ())),
            evidence_assets=tuple(str(path) for path in item.get("evidence_assets", ())),
        )
        for item in _foundation_asset().get("stage_checklist", ())
    )


@lru_cache(maxsize=8)
def hala_graph_stage_checklist_item(checklist_id: str) -> GraphStageChecklistItem:
    for item in hala_graph_stage_checklist():
        if item.checklist_id == checklist_id:
            return item
    raise KeyError(f"unknown graph stage checklist item {checklist_id!r}")


@lru_cache(maxsize=1)
def hala_graph_stage_checklist_workspace_records() -> Tuple[Dict[str, Any], ...]:
    return tuple(item.to_workspace_record() for item in hala_graph_stage_checklist())


@lru_cache(maxsize=8)
def hala_graph_stage_checklist_workspace_record(checklist_id: str) -> Dict[str, Any]:
    return hala_graph_stage_checklist_item(checklist_id).to_workspace_record()


@lru_cache(maxsize=1)
def hala_graph_promotion_rules() -> Tuple[GraphPromotionRule, ...]:
    return tuple(
        GraphPromotionRule(
            capability_id=str(item["capability_id"]),
            current_state=str(item["current_state"]),
            target_state=str(item["target_state"]),
            target_stage=str(item["target_stage"]),
            condition=str(item["condition"]),
        )
        for item in _foundation_asset().get("promotion_rules", ())
    )


@lru_cache(maxsize=8)
def hala_graph_promotion_rule(capability_id: str) -> GraphPromotionRule:
    for rule in hala_graph_promotion_rules():
        if rule.capability_id == capability_id:
            return rule
    raise KeyError(f"unknown graph promotion rule {capability_id!r}")


@lru_cache(maxsize=4)
def hala_graph_promotion_rules_for_stage(target_stage: str) -> Tuple[GraphPromotionRule, ...]:
    return tuple(rule for rule in hala_graph_promotion_rules() if rule.target_stage == target_stage)


@lru_cache(maxsize=1)
def hala_graph_promotion_rule_workspace_records() -> Tuple[Dict[str, Any], ...]:
    return tuple(rule.to_workspace_record() for rule in hala_graph_promotion_rules())


@lru_cache(maxsize=8)
def hala_graph_promotion_rule_workspace_record(capability_id: str) -> Dict[str, Any]:
    return hala_graph_promotion_rule(capability_id).to_workspace_record()


@lru_cache(maxsize=1)
def hala_graph_bridge_plans() -> Tuple[GraphBridgePlan, ...]:
    return hala_graph_foundation_packet().bridge_plans


@lru_cache(maxsize=8)
def hala_graph_bridge_plan(bridge_id: str) -> GraphBridgePlan:
    for plan in hala_graph_bridge_plans():
        if plan.bridge_id == bridge_id:
            return plan
    raise KeyError(f"unknown graph bridge plan {bridge_id!r}")


@lru_cache(maxsize=1)
def hala_graph_bridge_plan_workspace_records() -> Tuple[Dict[str, Any], ...]:
    return tuple(plan.to_workspace_record() for plan in hala_graph_bridge_plans())


@lru_cache(maxsize=8)
def hala_graph_bridge_plan_workspace_record(bridge_id: str) -> Dict[str, Any]:
    return hala_graph_bridge_plan(bridge_id).to_workspace_record()


@lru_cache(maxsize=1)
def hala_graph_external_bridge_policy_workspace_record() -> Dict[str, Any]:
    return hala_graph_external_bridge_policy().to_workspace_record()


_GRAPH_PHASE_PROGRESSION: Tuple[Tuple[str, str], ...] = (
    (
        "base_freeze",
        "Freeze graph warehouses, replay chains, task sheets, diagnostics, routes, and return paths before mainline promotion work.",
    ),
    (
        "first_usable_capability",
        "Promote self-developed graph storage, replay, path, and benchmark capabilities only after the frozen foundation stays green.",
    ),
    (
        "cross_module_coordination",
        "Keep community diagnostics, workspace routes, and external-reference exit plans aligned across graph integrations.",
    ),
    (
        "performance_convergence",
        "Evaluate AVX2, AVX-512, and GPU graph lanes behind stable fallbacks without changing frozen semantics.",
    ),
)

_GRAPH_REQUIRED_DELIVERY_CATEGORIES: Tuple[str, ...] = (
    "documentation",
    "template",
    "public_sample",
    "performance",
    "format",
    "hardware",
    "functional",
    "diagnostic",
)


@lru_cache(maxsize=1)
def hala_graph_workspace_entry_routes() -> Tuple[GraphWorkspaceRoute, ...]:
    return tuple(
        GraphWorkspaceRoute(
            route_id=str(item["route_id"]),
            display_name=str(item["display_name"]),
            target=str(item["target"]),
            package_kinds=tuple(str(name) for name in item.get("package_kinds", ())),
            required_objects=tuple(str(name) for name in item.get("required_objects", ())),
            workflow_lanes=tuple(str(name) for name in item.get("workflow_lanes", ())),
            scheduler_lane=str(item.get("scheduler_lane", "")),
            project_space_family=str(item.get("project_space_family", "graph")),
            public=bool(item.get("public", True)),
        )
        for item in _foundation_asset().get("route_contracts", ())
    )


@lru_cache(maxsize=8)
def hala_graph_workspace_route(
    route_id: str,
    *,
    public_only: bool = True,
) -> GraphWorkspaceRoute:
    for route in hala_graph_workspace_entry_routes():
        if route.route_id != route_id:
            continue
        if public_only and not route.public:
            break
        return route
    visibility = "public" if public_only else "public or internal"
    raise KeyError(f"unknown {visibility} graph workspace route {route_id!r}")


@lru_cache(maxsize=8)
def hala_graph_workspace_routes_for_target(
    target: str,
    *,
    public_only: bool = True,
) -> Tuple[GraphWorkspaceRoute, ...]:
    return tuple(
        route
        for route in hala_graph_workspace_entry_routes()
        if route.target == target and (route.public or not public_only)
    )


@lru_cache(maxsize=8)
def hala_graph_workspace_routes_for_object(
    object_id: str,
    *,
    public_only: bool = True,
) -> Tuple[GraphWorkspaceRoute, ...]:
    return tuple(
        route
        for route in hala_graph_workspace_entry_routes()
        if object_id in route.required_objects and (route.public or not public_only)
    )


@lru_cache(maxsize=8)
def hala_graph_workspace_routes_for_workflow(
    workflow_lane: str,
    *,
    public_only: bool = True,
) -> Tuple[GraphWorkspaceRoute, ...]:
    return tuple(
        route
        for route in hala_graph_workspace_entry_routes()
        if workflow_lane in route.workflow_lanes and (route.public or not public_only)
    )


@lru_cache(maxsize=2)
def hala_graph_workspace_route_workspace_records(
    *,
    public_only: bool = True,
) -> Tuple[Dict[str, Any], ...]:
    return tuple(
        route.to_workspace_record()
        for route in hala_graph_workspace_entry_routes()
        if route.public or not public_only
    )


@lru_cache(maxsize=8)
def hala_graph_workspace_route_workspace_record(
    route_id: str,
    *,
    public_only: bool = True,
) -> Dict[str, Any]:
    return hala_graph_workspace_route(
        route_id,
        public_only=public_only,
    ).to_workspace_record()


@lru_cache(maxsize=1)
def hala_graph_formal_asset_return_paths() -> Tuple[GraphFormalAssetReturnPath, ...]:
    return tuple(
        GraphFormalAssetReturnPath(
            return_id=str(item["return_id"]),
            source_object_id=str(item["source_object_id"]),
            target_object_id=str(item["target_object_id"]),
            target_asset_path=str(item["target_asset_path"]),
            artifact_kind=str(item["artifact_kind"]),
            workflow_lane=str(item.get("workflow_lane", "")),
            require_lineage=bool(item.get("require_lineage", True)),
            require_diagnostics=bool(item.get("require_diagnostics", True)),
            integration_targets=tuple(str(name) for name in item.get("integration_targets", ())),
            summary=str(item.get("summary", "")),
        )
        for item in _foundation_asset().get("formal_asset_return_paths", ())
    )


@lru_cache(maxsize=8)
def hala_graph_formal_asset_return_path(
    return_id: str,
) -> GraphFormalAssetReturnPath:
    for item in hala_graph_formal_asset_return_paths():
        if item.return_id == return_id:
            return item
    raise KeyError(f"unknown graph formal asset return path {return_id!r}")


@lru_cache(maxsize=8)
def hala_graph_formal_asset_return_path_for_target_object(
    target_object_id: str,
) -> GraphFormalAssetReturnPath:
    matches = tuple(
        item
        for item in hala_graph_formal_asset_return_paths()
        if item.target_object_id == target_object_id
    )
    if len(matches) == 1:
        return matches[0]
    if not matches:
        raise KeyError(f"unknown graph formal asset return target object {target_object_id!r}")
    raise ValueError(
        f"graph formal asset return target object {target_object_id!r} is not unique"
    )


@lru_cache(maxsize=8)
def hala_graph_formal_asset_return_paths_for_source_object(
    source_object_id: str,
) -> Tuple[GraphFormalAssetReturnPath, ...]:
    return tuple(
        item
        for item in hala_graph_formal_asset_return_paths()
        if item.source_object_id == source_object_id
    )


@lru_cache(maxsize=8)
def hala_graph_formal_asset_return_paths_for_workflow(
    workflow_lane: str,
) -> Tuple[GraphFormalAssetReturnPath, ...]:
    return tuple(
        item
        for item in hala_graph_formal_asset_return_paths()
        if item.workflow_lane == workflow_lane
    )


@lru_cache(maxsize=1)
def hala_graph_formal_asset_return_path_workspace_records() -> Tuple[Dict[str, Any], ...]:
    return tuple(item.to_workspace_record() for item in hala_graph_formal_asset_return_paths())


@lru_cache(maxsize=8)
def hala_graph_formal_asset_return_path_workspace_record(return_id: str) -> Dict[str, Any]:
    return hala_graph_formal_asset_return_path(return_id).to_workspace_record()


@lru_cache(maxsize=2)
def hala_graph_public_sample_bundle(
    public_only: bool = True,
) -> GraphPublicSampleBundle:
    payload = _bundle_asset("public_sample_bundle_asset_path", "graph_public_samples.json")
    bundle_targets = tuple(str(name) for name in payload.get("integration_targets", ()))
    samples = []
    for item in payload.get("samples", ()):
        sample = _public_sample_package_from_payload(item)
        if public_only and not sample.public:
            continue
        samples.append(sample)
    diagnostics = list(_diagnostic_tuple(payload.get("diagnostics", ())))
    missing_targets = [sample.sample_id for sample in samples if not sample.integration_targets]
    if missing_targets:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_PUBLIC_SAMPLE_TARGET_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="one or more public graph samples are missing integration targets",
                context={"sample_ids": missing_targets},
            )
        )
    foundation_targets = tuple(str(item) for item in _foundation_asset().get("integration_targets", ()))
    if bundle_targets and set(bundle_targets) != set(foundation_targets):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_PUBLIC_SAMPLE_BUNDLE_TARGET_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="graph public sample bundle integration targets differ from the frozen foundation packet",
                context={
                    "bundle_targets": bundle_targets,
                    "foundation_targets": foundation_targets,
                },
            )
        )
    return GraphPublicSampleBundle(
        version_tag=str(payload.get("version_tag", GRAPH_FOUNDATION_VERSION)),
        stage=str(payload.get("stage", GRAPH_FOUNDATION_STAGE)),
        bundle_id=str(payload.get("bundle_id", "graph_public_samples_v1")),
        deliverable_id=str(payload.get("deliverable_id", "graph_public_sample_bundle")),
        integration_targets=bundle_targets,
        samples=tuple(samples),
        diagnostics=tuple(diagnostics),
    )


@lru_cache(maxsize=1)
def hala_graph_acceptance_manifest() -> GraphAcceptanceManifest:
    payload = _bundle_asset("acceptance_manifest_asset_path", "graph_acceptance_manifest.json")
    cases = tuple(_acceptance_case_from_payload(item) for item in payload.get("cases", ()))
    diagnostics = list(_diagnostic_tuple(payload.get("diagnostics", ())))
    missing_evidence = [case.case_id for case in cases if not case.evidence]
    if missing_evidence:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_ACCEPTANCE_EVIDENCE_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="one or more graph acceptance cases are missing evidence requirements",
                context={"case_ids": missing_evidence},
            )
        )
    return GraphAcceptanceManifest(
        version_tag=str(payload.get("version_tag", GRAPH_FOUNDATION_VERSION)),
        stage=str(payload.get("stage", GRAPH_FOUNDATION_STAGE)),
        manifest_id=str(payload.get("manifest_id", "graph_acceptance_manifest_v1")),
        deliverable_id=str(payload.get("deliverable_id", "graph_acceptance_manifest")),
        dimensions=tuple(str(item) for item in payload.get("dimensions", ())),
        thresholds={str(key): float(value) for key, value in payload.get("thresholds", {}).items()},
        cases=cases,
        diagnostics=tuple(diagnostics),
    )


@lru_cache(maxsize=2)
def hala_graph_acceptance_cases(
    public_only: bool = True,
) -> Tuple[GraphAcceptanceCase, ...]:
    return tuple(
        case
        for case in hala_graph_acceptance_manifest().cases
        if case.public or not public_only
    )


@lru_cache(maxsize=8)
def hala_graph_acceptance_case(
    case_id: str,
    *,
    public_only: bool = True,
) -> GraphAcceptanceCase:
    for case in hala_graph_acceptance_cases(public_only=public_only):
        if case.case_id == case_id:
            return case
    visibility = "public" if public_only else "public or internal"
    raise KeyError(f"unknown {visibility} graph acceptance case {case_id!r}")


@lru_cache(maxsize=2)
def hala_graph_acceptance_case_workspace_records(
    *,
    public_only: bool = True,
) -> Tuple[Dict[str, Any], ...]:
    return tuple(
        case.to_workspace_record() for case in hala_graph_acceptance_cases(public_only=public_only)
    )


@lru_cache(maxsize=8)
def hala_graph_acceptance_case_workspace_record(
    case_id: str,
    *,
    public_only: bool = True,
) -> Dict[str, Any]:
    return hala_graph_acceptance_case(
        case_id,
        public_only=public_only,
    ).to_workspace_record()


@lru_cache(maxsize=2)
def hala_graph_public_sample_packages(
    public_only: bool = True,
) -> Tuple[GraphPublicSamplePackage, ...]:
    return hala_graph_public_sample_bundle(public_only=public_only).samples


@lru_cache(maxsize=8)
def hala_graph_public_sample_package(
    sample_id: str,
    *,
    public_only: bool = True,
) -> GraphPublicSamplePackage:
    for sample in hala_graph_public_sample_packages(public_only=public_only):
        if sample.sample_id == sample_id:
            return sample
    visibility = "public" if public_only else "public or internal"
    raise KeyError(f"unknown {visibility} graph sample package {sample_id!r}")


@lru_cache(maxsize=2)
def hala_graph_public_sample_packages_for_workflow(
    workflow_lane: str,
    *,
    public_only: bool = True,
) -> Tuple[GraphPublicSamplePackage, ...]:
    return tuple(
        sample
        for sample in hala_graph_public_sample_packages(public_only=public_only)
        if workflow_lane in sample.workflow_lanes
    )


@lru_cache(maxsize=8)
def hala_graph_public_sample_packages_for_object(
    object_id: str,
    *,
    public_only: bool = True,
) -> Tuple[GraphPublicSamplePackage, ...]:
    return tuple(
        sample
        for sample in hala_graph_public_sample_packages(public_only=public_only)
        if object_id in sample.object_ids
    )


@lru_cache(maxsize=2)
def hala_graph_public_sample_package_workspace_records(
    *,
    public_only: bool = True,
) -> Tuple[Dict[str, Any], ...]:
    return tuple(
        sample.to_workspace_record()
        for sample in hala_graph_public_sample_packages(public_only=public_only)
    )


@lru_cache(maxsize=8)
def hala_graph_public_sample_package_workspace_record(
    sample_id: str,
    *,
    public_only: bool = True,
) -> Dict[str, Any]:
    return hala_graph_public_sample_package(
        sample_id,
        public_only=public_only,
    ).to_workspace_record()


@lru_cache(maxsize=8)
def hala_graph_public_sample_workspace_records(
    sample_id: str,
    *,
    public_only: bool = True,
) -> Tuple[Dict[str, Any], ...]:
    sample = hala_graph_public_sample_package(sample_id, public_only=public_only)
    allowed_kinds = set(sample.package_kinds)
    records = [hala_graph_public_sample_package_workspace_record(sample_id, public_only=public_only)]
    loaded_asset_paths = set()
    for object_id in sample.object_ids:
        entry = _asset_index_entry_by_object_id(object_id)
        if entry.artifact_kind not in allowed_kinds:
            raise ValueError(
                f"sample {sample_id!r} does not declare asset kind {entry.artifact_kind!r} "
                f"for object {object_id!r}"
            )
        loaded_asset_paths.add(entry.asset_path)
        records.append(_workspace_record_for_entry(entry))
    if sample.asset_path not in loaded_asset_paths:
        raise ValueError(
            f"sample {sample_id!r} primary asset path {sample.asset_path!r} does not map to "
            "its declared object chain"
        )
    return tuple(records)


def _table_contract_ready_for_warehouse(
    object_id: str,
    contracts: Optional[Sequence[GraphTableContract]] = None,
) -> bool:
    warehouse = hala_graph_load_builtin_warehouse(object_id)
    contract_items = tuple(contracts) if contracts is not None else hala_graph_table_contracts()
    contract_by_role: Dict[str, GraphTableContract] = {}
    for contract in contract_items:
        if object_id in contract.object_ids and contract.table_role not in contract_by_role:
            contract_by_role[contract.table_role] = contract

    required_consumers = {"unified_visualization", "unified_report", "unified_database"}
    required_roles = {
        "node_table": warehouse.node_fields,
        "edge_table": warehouse.edge_fields,
    }
    for role, fields_ in required_roles.items():
        contract = contract_by_role.get(role)
        if contract is None:
            return False
        if contract.storage_format != "parquet":
            return False
        if contract.schema_version <= 0 or contract.metadata_version <= 0:
            return False
        if not required_consumers.issubset(set(contract.required_consumers)):
            return False
        if _warehouse_field_signature(fields_) != _warehouse_field_signature(contract.fields):
            return False
    return True


def _case_table_contract_ready(object_ids: Sequence[str]) -> float:
    warehouse_ids = set(_warehouse_object_ids())
    relevant_ids = [object_id for object_id in object_ids if object_id in warehouse_ids]
    if not relevant_ids:
        return 0.0
    return 1.0 if all(_table_contract_ready_for_warehouse(object_id) for object_id in relevant_ids) else 0.0


@lru_cache(maxsize=1)
def hala_graph_table_contract_bundle() -> GraphTableContractBundle:
    payload = _bundle_asset("table_contract_asset_path", "graph_table_contracts.json")
    contracts = tuple(
        GraphTableContract(
            contract_id=str(item["contract_id"]),
            display_name=str(item["display_name"]),
            scenario=str(item["scenario"]),
            table_role=str(item["table_role"]),
            storage_format=str(item.get("storage_format", "parquet")),
            schema_version=int(item.get("schema_version", 1)),
            metadata_version=int(item.get("metadata_version", 1)),
            object_ids=tuple(str(name) for name in item.get("object_ids", ())),
            key_columns=tuple(str(name) for name in item.get("key_columns", ())),
            required_consumers=tuple(str(name) for name in item.get("required_consumers", ())),
            fields=_field_tuple(item.get("fields", ())),
            diagnostics=_diagnostic_tuple(item.get("diagnostics", ())),
        )
        for item in payload.get("contracts", ())
    )
    diagnostics = [diagnostic for contract in contracts for diagnostic in contract.diagnostics]
    uncovered = [
        object_id
        for object_id in _warehouse_object_ids()
        if not _table_contract_ready_for_warehouse(object_id, contracts)
    ]
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_GRAPH_TABLE_CONTRACT_COVERAGE_READY"
            if not uncovered
            else "HALA_GRAPH_TABLE_CONTRACT_COVERAGE_GAP",
            severity=DiagnosticSeverity.INFO if not uncovered else DiagnosticSeverity.WARNING,
            message="graph Parquet table contracts cover every frozen warehouse"
            if not uncovered
            else "one or more frozen warehouses are missing complete Parquet table contracts",
            context={"missing_or_mismatched_objects": uncovered},
        )
    )
    return GraphTableContractBundle(
        version_tag=str(payload.get("version_tag", GRAPH_FOUNDATION_VERSION)),
        stage=str(payload.get("stage", GRAPH_FOUNDATION_STAGE)),
        bundle_id=str(payload.get("bundle_id", "graph_table_contracts_v1")),
        contracts=contracts,
        diagnostics=tuple(diagnostics),
    )


def hala_graph_table_contracts() -> Tuple[GraphTableContract, ...]:
    return hala_graph_table_contract_bundle().contracts


@lru_cache(maxsize=8)
def hala_graph_table_contract(contract_id: str) -> GraphTableContract:
    for contract in hala_graph_table_contracts():
        if contract.contract_id == contract_id:
            return contract
    raise KeyError(f"unknown graph table contract {contract_id!r}")


@lru_cache(maxsize=16)
def hala_graph_table_contract_for_warehouse(
    object_id: str,
    table_role: str,
) -> GraphTableContract:
    matches = tuple(
        contract
        for contract in hala_graph_table_contracts_for_warehouse(object_id)
        if contract.table_role == table_role
    )
    if len(matches) == 1:
        return matches[0]
    if not matches:
        raise KeyError(
            f"unknown graph table contract for warehouse {object_id!r} and role {table_role!r}"
        )
    raise ValueError(
        f"graph table contract for warehouse {object_id!r} and role {table_role!r} is not unique"
    )


@lru_cache(maxsize=1)
def hala_graph_table_contract_workspace_records() -> Tuple[Dict[str, Any], ...]:
    return tuple(contract.to_workspace_record() for contract in hala_graph_table_contracts())


@lru_cache(maxsize=8)
def hala_graph_table_contract_workspace_record(contract_id: str) -> Dict[str, Any]:
    return hala_graph_table_contract(contract_id).to_workspace_record()


@lru_cache(maxsize=8)
def hala_graph_table_contracts_for_warehouse(object_id: str) -> Tuple[GraphTableContract, ...]:
    return tuple(
        contract for contract in hala_graph_table_contracts() if object_id in contract.object_ids
    )


@lru_cache(maxsize=8)
def hala_graph_table_contracts_ready_for_warehouse(object_id: str) -> bool:
    try:
        return _table_contract_ready_for_warehouse(object_id)
    except KeyError:
        return False


def _table_contract_columns(contract: GraphTableContract) -> Tuple[str, ...]:
    try:
        control_columns = _GRAPH_TABLE_CONTROL_COLUMNS[contract.table_role]
    except KeyError as exc:
        raise ValueError(f"unsupported graph table role {contract.table_role!r}") from exc
    field_columns = tuple(
        field.name for field in contract.fields if field.name not in control_columns
    )
    return control_columns + field_columns


def _table_rows_as_dicts(
    rows: Sequence[Mapping[str, Any]],
) -> Tuple[Dict[str, Any], ...]:
    return tuple(dict(row) for row in rows)


def _validate_table_rows_against_contract(
    contract: GraphTableContract,
    rows: Sequence[Mapping[str, Any]],
) -> None:
    expected_columns = set(_table_contract_columns(contract))
    required_columns = set(contract.key_columns)
    required_columns.update(field.name for field in contract.fields)
    for index, row in enumerate(rows):
        row_columns = set(row)
        missing_required = sorted(required_columns.difference(row_columns))
        if missing_required:
            raise ValueError(
                f"{contract.table_role} row {index} is missing contract columns "
                f"{tuple(missing_required)!r}"
            )
        unknown_columns = sorted(row_columns.difference(expected_columns))
        if unknown_columns:
            raise ValueError(
                f"{contract.table_role} row {index} has columns outside contract "
                f"{tuple(unknown_columns)!r}"
            )


@lru_cache(maxsize=16)
def hala_graph_table_contract_columns(contract_id: str) -> Tuple[str, ...]:
    return _table_contract_columns(hala_graph_table_contract(contract_id))


def hala_graph_warehouse_table_rows(
    object_id: str,
    table_role: str,
    *,
    include_inactive: bool = True,
) -> Tuple[Dict[str, Any], ...]:
    warehouse = hala_graph_load_builtin_warehouse(object_id)
    contract = hala_graph_table_contract_for_warehouse(object_id, table_role)
    if contract.table_role == "node_table":
        rows = warehouse.to_node_table_rows(include_inactive=include_inactive)
    elif contract.table_role == "edge_table":
        rows = warehouse.to_edge_table_rows(include_inactive=include_inactive)
    else:
        raise ValueError(f"unsupported graph table role {contract.table_role!r}")
    _validate_table_rows_against_contract(contract, rows)
    return rows


def hala_graph_warehouse_table_row_bundle(
    object_id: str,
    *,
    include_inactive: bool = True,
) -> Dict[str, Tuple[Dict[str, Any], ...]]:
    return {
        "node_table": hala_graph_warehouse_table_rows(
            object_id,
            "node_table",
            include_inactive=include_inactive,
        ),
        "edge_table": hala_graph_warehouse_table_rows(
            object_id,
            "edge_table",
            include_inactive=include_inactive,
        ),
    }


def hala_graph_warehouse_from_table_rows(
    object_id: str,
    node_rows: Sequence[Mapping[str, Any]],
    edge_rows: Sequence[Mapping[str, Any]],
) -> GraphObjectWarehouse:
    template = hala_graph_load_builtin_warehouse(object_id)
    node_contract = hala_graph_table_contract_for_warehouse(object_id, "node_table")
    edge_contract = hala_graph_table_contract_for_warehouse(object_id, "edge_table")
    node_row_items = _table_rows_as_dicts(node_rows)
    edge_row_items = _table_rows_as_dicts(edge_rows)
    _validate_table_rows_against_contract(node_contract, node_row_items)
    _validate_table_rows_against_contract(edge_contract, edge_row_items)
    return GraphObjectWarehouse.from_table_rows(
        node_row_items,
        edge_row_items,
        template=template,
    )


@lru_cache(maxsize=1)
def hala_graph_hardware_plan_bundle() -> GraphHardwarePlanBundle:
    payload = _bundle_asset("hardware_plan_asset_path", "graph_hardware_plans.json")
    plans = tuple(
        GraphHardwarePlan(
            lane_id=str(item["lane_id"]),
            display_name=str(item["display_name"]),
            target_capability=str(item["target_capability"]),
            target_stage=str(item["target_stage"]),
            scheduler_lane=str(item.get("scheduler_lane", "")),
            acceleration_path=str(item.get("acceleration_path", "")),
            stable_fallback=str(item.get("stable_fallback", "")),
            promotion_gate=str(item.get("promotion_gate", "")),
            diagnostics=_diagnostic_tuple(item.get("diagnostics", ())),
        )
        for item in payload.get("plans", ())
    )
    diagnostics = [diagnostic for plan in plans for diagnostic in plan.diagnostics]
    incomplete = [
        plan.lane_id
        for plan in plans
        if not plan.scheduler_lane
        or not plan.acceleration_path
        or not plan.stable_fallback
        or not plan.promotion_gate
    ]
    expected_lanes = tuple(str(item) for item in _foundation_asset().get("hardware_evaluation_lanes", ()))
    bundle_lanes = tuple(plan.lane_id for plan in plans)
    if set(expected_lanes) != set(bundle_lanes):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_HARDWARE_LANE_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="hardware plan bundle does not match the frozen hardware evaluation lane list",
                context={"expected_lanes": expected_lanes, "bundle_lanes": bundle_lanes},
            )
        )
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_GRAPH_HARDWARE_FALLBACK_READY"
            if not incomplete
            else "HALA_GRAPH_HARDWARE_FALLBACK_GAP",
            severity=DiagnosticSeverity.INFO if not incomplete else DiagnosticSeverity.WARNING,
            message="hardware plan bundle declares stable low-end fallback paths for every acceleration lane"
            if not incomplete
            else "one or more hardware lanes are missing fallback or promotion metadata",
            context={"incomplete_lanes": incomplete},
        )
    )
    return GraphHardwarePlanBundle(
        version_tag=str(payload.get("version_tag", GRAPH_FOUNDATION_VERSION)),
        stage=str(payload.get("stage", GRAPH_FOUNDATION_STAGE)),
        bundle_id=str(payload.get("bundle_id", "graph_hardware_plans_v1")),
        plans=plans,
        diagnostics=tuple(diagnostics),
    )


def hala_graph_hardware_plans() -> Tuple[GraphHardwarePlan, ...]:
    return hala_graph_hardware_plan_bundle().plans


@lru_cache(maxsize=8)
def hala_graph_hardware_plan(lane_id: str) -> GraphHardwarePlan:
    for plan in hala_graph_hardware_plans():
        if plan.lane_id == lane_id:
            return plan
    raise KeyError(f"unknown graph hardware evaluation lane {lane_id!r}")


@lru_cache(maxsize=1)
def hala_graph_hardware_plan_workspace_records() -> Tuple[Dict[str, Any], ...]:
    return tuple(plan.to_workspace_record() for plan in hala_graph_hardware_plans())


@lru_cache(maxsize=8)
def hala_graph_hardware_plan_workspace_record(lane_id: str) -> Dict[str, Any]:
    return hala_graph_hardware_plan(lane_id).to_workspace_record()


def hala_graph_foundation_packet() -> GraphFoundationPacket:
    payload = _foundation_asset()
    acceptance_evaluation = hala_graph_foundation_acceptance_evaluation()
    template_bundle = hala_graph_template_bundle()
    acceptance_manifest = hala_graph_acceptance_manifest()
    public_sample_bundle = hala_graph_public_sample_bundle(public_only=True)
    public_sample_packages = public_sample_bundle.samples
    route_contracts = hala_graph_workspace_entry_routes()
    stage_checklist = hala_graph_stage_checklist()
    formal_asset_return_paths = hala_graph_formal_asset_return_paths()
    table_contract_bundle = hala_graph_table_contract_bundle()
    hardware_plan_bundle = hala_graph_hardware_plan_bundle()
    capability_commitments = hala_graph_capability_commitments()
    user_role_profiles = hala_graph_user_role_profiles()
    diagnostics = list(_diagnostic_tuple(payload.get("diagnostics", ())))
    missing_assets = [
        path for path, present in _asset_inventory().items() if not present
    ]
    formal_objects = tuple(
        GraphFormalObjectDescriptor(
            object_id=str(item["object_id"]),
            display_name=str(item["display_name"]),
            artifact_kind=str(item["artifact_kind"]),
            asset_path=str(item["asset_path"]),
            scenario=str(item.get("scenario", "")),
            required_by_workflows=tuple(str(name) for name in item.get("required_by_workflows", ())),
            integration_targets=tuple(str(name) for name in item.get("integration_targets", ())),
            public=bool(item.get("public", True)),
        )
        for item in payload.get("formal_objects", ())
    )
    acceptance_cases = acceptance_manifest.cases
    bridge_plans = tuple(
        GraphBridgePlan(
            bridge_id=str(item["bridge_id"]),
            scope=str(item["scope"]),
            allowed_stage=str(item["allowed_stage"]),
            replacement_plan=str(item["replacement_plan"]),
            exit_condition=str(item["exit_condition"]),
            validation_reference=str(item["validation_reference"]),
        )
        for item in payload.get("bridge_plans", ())
    )
    asset_index = tuple(
        GraphAssetIndexEntry(
            object_id=str(item["object_id"]),
            artifact_kind=str(item["artifact_kind"]),
            asset_path=str(item["asset_path"]),
            scenario=str(item.get("scenario", "")),
            public=bool(item.get("public", True)),
        )
        for item in payload.get("asset_index", ())
    )
    foundation_template_ids = {
        str(item["template_id"]) for item in payload.get("template_assets", ())
    }
    bundle_template_ids = {item.template_id for item in template_bundle.templates}
    if foundation_template_ids != bundle_template_ids:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_TEMPLATE_BUNDLE_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="graph foundation packet template list does not match the template bundle",
                context={
                    "foundation_template_ids": sorted(foundation_template_ids),
                    "bundle_template_ids": sorted(bundle_template_ids),
                },
            )
        )
    foundation_sample_ids = {
        str(item["sample_id"]) for item in payload.get("public_sample_packages", ())
    }
    bundle_sample_ids = {item.sample_id for item in public_sample_packages}
    if foundation_sample_ids != bundle_sample_ids:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_PUBLIC_SAMPLE_BUNDLE_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="graph foundation packet public sample list does not match the public sample bundle",
                context={
                    "foundation_sample_ids": sorted(foundation_sample_ids),
                    "bundle_sample_ids": sorted(bundle_sample_ids),
                },
            )
        )
    foundation_case_ids = {
        str(item["case_id"]) for item in payload.get("acceptance_cases", ())
    }
    manifest_case_ids = {item.case_id for item in acceptance_cases}
    if foundation_case_ids != manifest_case_ids:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_ACCEPTANCE_MANIFEST_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="graph foundation packet acceptance case list does not match the acceptance manifest",
                context={
                    "foundation_case_ids": sorted(foundation_case_ids),
                    "manifest_case_ids": sorted(manifest_case_ids),
                },
            )
        )
    required_capabilities = set(payload.get("public_capabilities", ())) | set(
        payload.get("internal_validation_only_capabilities", ())
    )
    commitment_coverage = {item.capability_id for item in capability_commitments}
    for item in capability_commitments:
        commitment_coverage.update(item.covered_capabilities)
    uncovered_capabilities = sorted(required_capabilities - commitment_coverage)
    if uncovered_capabilities:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_COMMITMENT_COVERAGE_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="one or more frozen graph capabilities are missing capability commitment coverage",
                context={"missing_capabilities": uncovered_capabilities},
            )
        )
    if not capability_commitments:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_COMMITMENTS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="graph foundation packet is missing capability commitments",
                context={"required_capabilities": sorted(required_capabilities)},
            )
        )
    workflow_ids = {str(item.get("id", "")) for item in payload.get("workflows_served", ())}
    role_workflows = set()
    for role in user_role_profiles:
        role_workflows.update(role.served_workflows)
    uncovered_workflows = sorted(workflow_ids - role_workflows)
    required_role_ids = {"graph_algorithm_engineer", "complex_network_researcher"}
    present_role_ids = {role.role_id for role in user_role_profiles}
    missing_role_ids = sorted(required_role_ids - present_role_ids)
    if uncovered_workflows:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_ROLE_WORKFLOW_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="graph role profiles do not cover every frozen workflow lane",
                context={"missing_workflows": uncovered_workflows},
            )
        )
    if missing_role_ids:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_REQUIRED_ROLE_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="graph foundation packet is missing one or more required user role profiles",
                context={"missing_roles": missing_role_ids},
            )
        )
    unknown_role_capabilities = sorted(
        {
            capability
            for role in user_role_profiles
            for capability in role.required_capabilities
            if capability not in required_capabilities
        }
    )
    if unknown_role_capabilities:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_ROLE_CAPABILITY_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="graph role profiles reference capabilities outside the frozen capability set",
                context={"unknown_capabilities": unknown_role_capabilities},
            )
        )
    if not user_role_profiles:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_ROLE_PROFILES_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="graph foundation packet is missing user role profiles",
                context={"required_role_ids": sorted(required_role_ids)},
            )
        )
    required_stage_areas = {
        "object_semantics",
        "shared_foundation",
        "acceptance_samples",
        "integration_interfaces",
    }
    checklist_areas = {item.area for item in stage_checklist}
    missing_stage_areas = sorted(required_stage_areas - checklist_areas)
    if missing_stage_areas:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_STAGE_CHECKLIST_AREA_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="graph stage checklist does not cover every required base-freeze area",
                context={"missing_areas": missing_stage_areas},
            )
        )
    non_frozen_checklist = sorted(
        item.checklist_id for item in stage_checklist if item.status != "frozen"
    )
    if non_frozen_checklist:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_STAGE_CHECKLIST_STATUS_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="one or more graph stage checklist items are not frozen",
                context={"pending_checklists": non_frozen_checklist},
            )
        )
    checklist_missing_evidence = []
    checklist_workflow_mismatch = []
    for item in stage_checklist:
        for path in item.evidence_assets:
            resolved = _resolve_asset_path(path)
            if resolved is not None and not resolved.exists():
                checklist_missing_evidence.append(path)
        for workflow in item.owner_workflows:
            if workflow not in workflow_ids:
                checklist_workflow_mismatch.append((item.checklist_id, workflow))
    if checklist_missing_evidence:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_STAGE_CHECKLIST_EVIDENCE_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="graph stage checklist references missing evidence assets",
                context={"missing_assets": sorted(set(checklist_missing_evidence))},
            )
        )
    if checklist_workflow_mismatch:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_STAGE_CHECKLIST_WORKFLOW_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="graph stage checklist references workflows outside the frozen workflow set",
                context={
                    "mismatches": [
                        {"checklist_id": checklist_id, "workflow": workflow}
                        for checklist_id, workflow in checklist_workflow_mismatch
                    ]
                },
            )
        )
    if not stage_checklist:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_STAGE_CHECKLIST_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="graph foundation packet is missing the base-freeze stage checklist",
                context={"required_areas": sorted(required_stage_areas)},
            )
        )
    foundation_targets = tuple(str(item) for item in payload.get("integration_targets", ()))
    commitment_target_mismatch = sorted(
        {
            target
            for item in capability_commitments
            for target in item.integration_targets
            if target not in foundation_targets
        }
    )
    if commitment_target_mismatch:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_COMMITMENT_TARGET_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="graph capability commitments reference integration targets outside the frozen packet",
                context={"unknown_targets": commitment_target_mismatch},
            )
        )
    if missing_assets:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_FOUNDATION_ASSET_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="one or more graph foundation assets are missing from the project bundle",
                context={"missing_assets": missing_assets},
            )
        )
    if not route_contracts:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_ROUTE_CONTRACTS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="graph foundation packet is missing whole-machine route contracts",
                context={"integration_targets": list(payload.get("integration_targets", ()))},
            )
        )
    formal_object_ids = {item.object_id for item in formal_objects}
    formal_object_kinds = {item.artifact_kind for item in formal_objects}
    asset_index_by_id = {item.object_id: item for item in asset_index}
    unknown_return_sources = sorted(
        {
            item.source_object_id
            for item in formal_asset_return_paths
            if item.source_object_id not in formal_object_ids
        }
    )
    unknown_return_targets = sorted(
        {
            item.target_object_id
            for item in formal_asset_return_paths
            if item.target_object_id not in formal_object_ids
        }
    )
    missing_return_kinds = sorted(
        formal_object_kinds - {item.artifact_kind for item in formal_asset_return_paths}
    )
    return_target_mismatch = sorted(
        {
            target
            for item in formal_asset_return_paths
            for target in item.integration_targets
            if target not in foundation_targets
        }
    )
    return_path_workflow_mismatch = sorted(
        {
            item.workflow_lane
            for item in formal_asset_return_paths
            if item.workflow_lane and item.workflow_lane not in workflow_ids
        }
    )
    return_path_asset_mismatch = []
    return_contract_gaps = []
    for item in formal_asset_return_paths:
        target_entry = asset_index_by_id.get(item.target_object_id)
        if target_entry and target_entry.asset_path != item.target_asset_path:
            return_path_asset_mismatch.append(
                {
                    "return_id": item.return_id,
                    "target_object_id": item.target_object_id,
                    "declared_asset_path": item.target_asset_path,
                    "asset_index_path": target_entry.asset_path,
                }
            )
        if not item.require_lineage or not item.require_diagnostics:
            return_contract_gaps.append(
                {
                    "return_id": item.return_id,
                    "require_lineage": item.require_lineage,
                    "require_diagnostics": item.require_diagnostics,
                }
            )
    if unknown_return_sources:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_RETURN_PATH_SOURCE_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="formal asset return paths reference source objects outside the frozen formal object set",
                context={"unknown_source_object_ids": unknown_return_sources},
            )
        )
    if unknown_return_targets:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_RETURN_PATH_TARGET_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="formal asset return paths reference target objects outside the frozen formal object set",
                context={"unknown_target_object_ids": unknown_return_targets},
            )
        )
    if missing_return_kinds:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_RETURN_PATH_KIND_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="formal asset return paths do not cover every frozen formal object kind",
                context={"missing_artifact_kinds": missing_return_kinds},
            )
        )
    if return_target_mismatch:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_RETURN_PATH_TARGET_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="formal asset return paths reference integration targets outside the frozen packet",
                context={"unknown_targets": return_target_mismatch},
            )
        )
    if return_path_workflow_mismatch:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_RETURN_PATH_WORKFLOW_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="formal asset return paths reference workflows outside the frozen workflow set",
                context={"unknown_workflows": return_path_workflow_mismatch},
            )
        )
    if return_path_asset_mismatch:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_RETURN_PATH_ASSET_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="formal asset return paths disagree with the asset index target paths",
                context={"mismatches": return_path_asset_mismatch},
            )
        )
    if return_contract_gaps:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_RETURN_PATH_CONTRACT_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="formal asset return paths must require both lineage and diagnostics",
                context={"gaps": return_contract_gaps},
            )
        )
    if not formal_asset_return_paths:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_RETURN_PATHS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="graph foundation packet is missing formal asset return paths",
                context={"required_artifact_kinds": sorted(formal_object_kinds)},
            )
        )
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_GRAPH_FOUNDATION_PACKET_READY",
            severity=DiagnosticSeverity.INFO if acceptance_evaluation.passed else DiagnosticSeverity.WARNING,
            message="graph foundation packet freezes formal objects, stage checklist, return paths, templates, public samples, and promotion rules"
            if acceptance_evaluation.passed
            else "graph foundation packet is present but one or more acceptance checks are still failing",
            context={
                "route_count": len(route_contracts),
                "stage_checklist_count": len(stage_checklist),
                "formal_asset_return_path_count": len(formal_asset_return_paths),
                "public_sample_count": len(public_sample_packages),
                "template_count": len(template_bundle.templates),
                "capability_commitment_count": len(capability_commitments),
                "user_role_profile_count": len(user_role_profiles),
            },
        )
    )
    diagnostics.extend(acceptance_evaluation.diagnostics)
    diagnostics.extend(acceptance_manifest.diagnostics)
    diagnostics.extend(template_bundle.diagnostics)
    diagnostics.extend(public_sample_bundle.diagnostics)
    diagnostics.extend(table_contract_bundle.diagnostics)
    diagnostics.extend(hardware_plan_bundle.diagnostics)
    return GraphFoundationPacket(
        packet=str(payload.get("packet", GRAPH_FOUNDATION_PACKET)),
        stage=str(payload.get("stage", GRAPH_FOUNDATION_STAGE)),
        version_semantics=str(payload.get("version_semantics", GRAPH_FOUNDATION_VERSION)),
        frozen_objects=tuple(str(item) for item in payload.get("frozen_objects", ())),
        public_capabilities=tuple(str(item) for item in payload.get("public_capabilities", ())),
        internal_validation_only_capabilities=tuple(
            str(item) for item in payload.get("internal_validation_only_capabilities", ())
        ),
        workflows_served=tuple(dict(item) for item in payload.get("workflows_served", ())),
        shared_foundation_alignment=dict(payload.get("shared_foundation_alignment", {})),
        acceptance_thresholds=dict(payload.get("acceptance_thresholds", {})),
        formal_objects=formal_objects,
        capability_contracts=hala_graph_capability_contracts(),
        capability_commitments=capability_commitments,
        acceptance_cases=acceptance_cases,
        bridge_plans=bridge_plans,
        module_relationships={
            str(key): {str(inner_key): str(inner_value) for inner_key, inner_value in value.items()}
            for key, value in payload.get("module_relationships", {}).items()
        },
        template_bundle_asset_path=str(
            payload.get(
                "template_bundle_asset_path",
                "rsrc/hala-graph/assets/graph_template_bundle.json",
            )
        ),
        template_bundle=template_bundle,
        template_assets=template_bundle.templates,
        stage_deliverables=hala_graph_stage_deliverables(),
        stage_checklist=stage_checklist,
        acceptance_manifest_asset_path=str(
            payload.get(
                "acceptance_manifest_asset_path",
                "rsrc/hala-graph/assets/graph_acceptance_manifest.json",
            )
        ),
        acceptance_manifest=acceptance_manifest,
        table_contract_asset_path=str(
            payload.get(
                "table_contract_asset_path",
                "rsrc/hala-graph/assets/graph_table_contracts.json",
            )
        ),
        table_contract_bundle=table_contract_bundle,
        public_sample_bundle_asset_path=str(
            payload.get(
                "public_sample_bundle_asset_path",
                "rsrc/hala-graph/assets/graph_public_samples.json",
            )
        ),
        public_sample_bundle=public_sample_bundle,
        public_sample_packages=public_sample_packages,
        promotion_rules=hala_graph_promotion_rules(),
        user_role_profiles=user_role_profiles,
        asset_index=asset_index,
        asset_paths=tuple(str(item) for item in payload.get("asset_paths", ())),
        integration_targets=foundation_targets,
        workspace_entry_id=str(
            payload.get("workspace_entry_id", "workspace_entry.graph.foundation")
        ),
        route_contracts=route_contracts,
        formal_asset_return_paths=formal_asset_return_paths,
        hardware_plan_asset_path=str(
            payload.get(
                "hardware_plan_asset_path",
                "rsrc/hala-graph/assets/graph_hardware_plans.json",
            )
        ),
        hardware_evaluation_lanes=tuple(
            str(item) for item in payload.get("hardware_evaluation_lanes", ())
        ),
        hardware_plan_bundle=hardware_plan_bundle,
        external_bridge_policy=hala_graph_external_bridge_policy().to_dict(),
        acceptance_evaluation=acceptance_evaluation,
        diagnostics=tuple(diagnostics),
    )


@lru_cache(maxsize=2)
def hala_graph_formal_objects(
    *,
    public_only: bool = True,
) -> Tuple[GraphFormalObjectDescriptor, ...]:
    objects = hala_graph_foundation_packet().formal_objects
    if not public_only:
        return objects
    return tuple(item for item in objects if item.public)


@lru_cache(maxsize=8)
def hala_graph_formal_object(
    object_id: str,
    *,
    public_only: bool = True,
) -> GraphFormalObjectDescriptor:
    for item in hala_graph_formal_objects(public_only=public_only):
        if item.object_id == object_id:
            return item
    visibility = "public" if public_only else "public or internal"
    raise KeyError(f"unknown {visibility} graph formal object {object_id!r}")


@lru_cache(maxsize=2)
def hala_graph_formal_object_workspace_records(
    *,
    public_only: bool = True,
) -> Tuple[Dict[str, Any], ...]:
    return tuple(
        item.to_workspace_record() for item in hala_graph_formal_objects(public_only=public_only)
    )


@lru_cache(maxsize=8)
def hala_graph_formal_object_workspace_record(
    object_id: str,
    *,
    public_only: bool = True,
) -> Dict[str, Any]:
    return hala_graph_formal_object(
        object_id,
        public_only=public_only,
    ).to_workspace_record()


def hala_graph_list_builtin_warehouses() -> Tuple[str, ...]:
    return tuple(entry.object_id for entry in _asset_index_by_kind("graph_object_warehouse"))


def hala_graph_list_builtin_replay_sets() -> Tuple[str, ...]:
    return tuple(entry.object_id for entry in _asset_index_by_kind("dynamic_replay_set"))


def hala_graph_list_builtin_path_tasks() -> Tuple[str, ...]:
    return tuple(entry.object_id for entry in _asset_index_by_kind("path_analysis_task_sheet"))


def hala_graph_list_builtin_community_reports() -> Tuple[str, ...]:
    return tuple(entry.object_id for entry in _asset_index_by_kind("community_discovery_report"))


def hala_graph_list_builtin_flow_benchmarks() -> Tuple[str, ...]:
    return tuple(entry.object_id for entry in _asset_index_by_kind("flow_benchmark_hook"))


def hala_graph_load_builtin_warehouse(object_id: str) -> GraphObjectWarehouse:
    payload = _load_json(_asset_path_for("graph_object_warehouse", object_id))
    return GraphObjectWarehouse(
        version_tag=str(payload.get("version_tag", GRAPH_FOUNDATION_VERSION)),
        metadata=_metadata_from_payload(payload["metadata"]),
        workspace_object_kind=str(payload.get("workspace_object_kind", "graph_object_warehouse")),
        formal_asset_path=str(payload.get("formal_asset_path", "")),
        compare_group=str(payload.get("compare_group", "")),
        integration_targets=tuple(str(item) for item in payload.get("integration_targets", ())),
        acceptance_case_ids=tuple(str(item) for item in payload.get("acceptance_case_ids", ())),
        exportable_formats=tuple(str(item) for item in payload.get("exportable_formats", ())),
        node_fields=_field_tuple(payload.get("node_fields", ())),
        edge_fields=_field_tuple(payload.get("edge_fields", ())),
        nodes=_node_tuple(payload.get("nodes", ())),
        edges=_edge_tuple(payload.get("edges", ())),
        diagnostics=_diagnostic_tuple(payload.get("diagnostics", ())),
        version_trace=_version_trace_from_payload(payload.get("version_trace", ())),
    )


def hala_graph_load_builtin_replay_set(object_id: str) -> GraphDynamicReplaySet:
    payload = _load_json(_asset_path_for("dynamic_replay_set", object_id))
    return GraphDynamicReplaySet(
        version_tag=str(payload.get("version_tag", GRAPH_FOUNDATION_VERSION)),
        metadata=_metadata_from_payload(payload["metadata"]),
        formal_asset_path=str(payload.get("formal_asset_path", "")),
        base_object_id=str(payload["base_object_id"]),
        result_metadata=_metadata_from_payload(payload["result_metadata"]),
        result_compare_group=str(payload.get("result_compare_group", "")),
        result_acceptance_case_ids=tuple(
            str(item) for item in payload.get("result_acceptance_case_ids", ())
        ),
        workflow_lanes=tuple(str(item) for item in payload.get("workflow_lanes", ())),
        events=_replay_events(payload.get("events", ())),
        diagnostics=_diagnostic_tuple(payload.get("diagnostics", ())),
        version_trace=_version_trace_from_payload(payload.get("version_trace", ())),
    )


def hala_graph_load_builtin_path_task(object_id: str) -> GraphPathAnalysisTask:
    payload = _load_json(_asset_path_for("path_analysis_task_sheet", object_id))
    return GraphPathAnalysisTask(
        version_tag=str(payload.get("version_tag", GRAPH_FOUNDATION_VERSION)),
        metadata=_metadata_from_payload(payload["metadata"]),
        source_object_id=str(payload["source_object_id"]),
        formal_asset_path=str(payload.get("formal_asset_path", "")),
        workflow_lanes=tuple(str(item) for item in payload.get("workflow_lanes", ())),
        algorithm=str(payload.get("algorithm", "")),
        source_nodes=tuple(int(item) for item in payload.get("source_nodes", ())),
        target_node=int(payload.get("target_node", -1)),
        distance_by_node={
            int(key): float(value) for key, value in payload.get("distance_by_node", {}).items()
        },
        parent_by_node={
            int(key): (None if value is None else int(value))
            for key, value in payload.get("parent_by_node", {}).items()
        },
        push_count=int(payload.get("push_count", 0)),
        pop_count=int(payload.get("pop_count", 0)),
        relax_count=int(payload.get("relax_count", 0)),
        benchmark_group=str(payload.get("benchmark_group", "")),
        execution_chain=tuple(str(item) for item in payload.get("execution_chain", ())),
        status=str(payload.get("status", "ok")),
        diagnostics=_diagnostic_tuple(payload.get("diagnostics", ())),
        version_trace=_version_trace_from_payload(payload.get("version_trace", ())),
    )


def hala_graph_load_builtin_flow_benchmark(object_id: str) -> GraphFlowBenchmark:
    payload = _load_json(_asset_path_for("flow_benchmark_hook", object_id))
    return GraphFlowBenchmark(
        version_tag=str(payload.get("version_tag", GRAPH_FOUNDATION_VERSION)),
        metadata=_metadata_from_payload(payload["metadata"]),
        source_object_id=str(payload["source_object_id"]),
        formal_asset_path=str(payload.get("formal_asset_path", "")),
        workflow_lanes=tuple(str(item) for item in payload.get("workflow_lanes", ())),
        algorithm=str(payload.get("algorithm", "")),
        source_node=int(payload.get("source_node", -1)),
        sink_node=int(payload.get("sink_node", -1)),
        max_flow_value=float(payload.get("max_flow_value", 0.0)),
        min_cut_value=float(payload.get("min_cut_value", 0.0)),
        source_partition_nodes=tuple(
            int(item) for item in payload.get("source_partition_nodes", ())
        ),
        sink_partition_nodes=tuple(int(item) for item in payload.get("sink_partition_nodes", ())),
        push_count=int(payload.get("push_count", 0)),
        pop_count=int(payload.get("pop_count", 0)),
        relax_count=int(payload.get("relax_count", 0)),
        augment_count=int(payload.get("augment_count", 0)),
        benchmark_group=str(payload.get("benchmark_group", "")),
        execution_chain=tuple(str(item) for item in payload.get("execution_chain", ())),
        status=str(payload.get("status", "ok")),
        diagnostics=_diagnostic_tuple(payload.get("diagnostics", ())),
        version_trace=_version_trace_from_payload(payload.get("version_trace", ())),
    )


def hala_graph_load_builtin_community_report(object_id: str) -> GraphCommunityDiscoveryReport:
    payload = _load_json(_asset_path_for("community_discovery_report", object_id))
    return GraphCommunityDiscoveryReport(
        version_tag=str(payload.get("version_tag", GRAPH_FOUNDATION_VERSION)),
        metadata=_metadata_from_payload(payload["metadata"]),
        source_object_id=str(payload["source_object_id"]),
        formal_asset_path=str(payload.get("formal_asset_path", "")),
        workflow_lanes=tuple(str(item) for item in payload.get("workflow_lanes", ())),
        algorithm=str(payload.get("algorithm", "")),
        membership_by_node={
            int(key): int(value) for key, value in payload.get("membership_by_node", {}).items()
        },
        community_count=int(payload.get("community_count", 0)),
        scc_count=int(payload.get("scc_count", 0)),
        bridge_edges=tuple(
            (int(item[0]), int(item[1])) for item in payload.get("bridge_edges", ())
        ),
        modularity=float(payload.get("modularity", 0.0)),
        iteration_count=int(payload.get("iteration_count", 0)),
        status=str(payload.get("status", "ok")),
        diagnostics=_diagnostic_tuple(payload.get("diagnostics", ())),
        version_trace=_version_trace_from_payload(payload.get("version_trace", ())),
    )


def hala_graph_public_sample_assets() -> Tuple[GraphAssetIndexEntry, ...]:
    return tuple(entry for entry in hala_graph_foundation_packet().asset_index if entry.public)


def hala_graph_internal_validation_assets() -> Tuple[GraphAssetIndexEntry, ...]:
    return tuple(entry for entry in hala_graph_foundation_packet().asset_index if not entry.public)


def hala_graph_public_capabilities() -> Tuple[str, ...]:
    return hala_graph_foundation_packet().public_capabilities


def hala_graph_internal_validation_capabilities() -> Tuple[str, ...]:
    return hala_graph_foundation_packet().internal_validation_only_capabilities


def hala_graph_frozen_asset_names() -> Tuple[str, ...]:
    return GRAPH_FROZEN_ASSET_NAMES


def hala_graph_frozen_asset_path(name: str) -> str:
    return _frozen_asset_path_by_name(name)


def hala_graph_frozen_asset(name: str) -> Dict[str, Any]:
    asset_path = _frozen_asset_path_by_name(name)
    resolved = _resolve_asset_path(asset_path)
    if resolved is None:
        raise ValueError(f"frozen graph asset path {asset_path!r} resolves to a generated payload")
    return _load_json(resolved)


def hala_graph_load_frozen_asset_text(name: str) -> str:
    asset_path = _frozen_asset_path_by_name(name)
    resolved = _resolve_asset_path(asset_path)
    if resolved is None:
        raise ValueError(f"frozen graph asset path {asset_path!r} resolves to a generated payload")
    return resolved.read_text(encoding="utf-8")


def hala_graph_frozen_assets() -> Dict[str, Dict[str, Any]]:
    packet = hala_graph_foundation_packet()
    archived_assets: Dict[str, Dict[str, Any]] = {}
    for asset_path in packet.asset_paths:
        resolved = _resolve_asset_path(asset_path)
        if resolved is None:
            raise ValueError(f"frozen graph asset path {asset_path!r} resolves to a generated payload")
        archived_assets[str(asset_path)] = _load_json(resolved)
    return archived_assets


def hala_graph_compare_assets(
    left: Mapping[str, Any],
    right: Mapping[str, Any],
) -> Dict[str, Any]:
    left_names = set(left.keys())
    right_names = set(right.keys())
    changed = []

    for name in sorted(left_names & right_names):
        left_blob = _canonical_json(left[name])
        right_blob = _canonical_json(right[name])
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


def hala_graph_archive_assets(root: str | Path) -> Dict[str, str]:
    root_path = Path(root)
    root_path.mkdir(parents=True, exist_ok=True)

    written: Dict[str, str] = {}
    for asset_path in hala_graph_foundation_packet().asset_paths:
        resolved = _resolve_asset_path(asset_path)
        if resolved is None:
            raise ValueError(f"frozen graph asset path {asset_path!r} resolves to a generated payload")
        target = root_path / Path(asset_path)
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(resolved.read_text(encoding="utf-8"), encoding="utf-8")
        written[str(asset_path)] = str(target)
    return written


def hala_graph_compare_builtin_warehouses(
    lhs_object_id: str,
    rhs_object_id: str,
) -> GraphWarehouseComparison:
    return hala_graph_load_builtin_warehouse(lhs_object_id).compare(
        hala_graph_load_builtin_warehouse(rhs_object_id)
    )


def hala_graph_freeze_readiness_workspace_record() -> Dict[str, Any]:
    return hala_graph_freeze_readiness_report().to_workspace_record()


def hala_graph_first_usable_readiness_workspace_record() -> Dict[str, Any]:
    return hala_graph_first_usable_readiness_report().to_workspace_record()


def hala_graph_first_usable_promotion_gate(
    capability_id: str,
) -> GraphFirstUsablePromotionGate:
    for gate in hala_graph_first_usable_promotion_gates():
        if gate.capability_id == capability_id:
            return gate
    raise KeyError(f"unknown graph first usable promotion gate {capability_id!r}")


def hala_graph_first_usable_promotion_gate_workspace_record(
    capability_id: str,
) -> Dict[str, Any]:
    return hala_graph_first_usable_promotion_gate(capability_id).to_workspace_record()


def hala_graph_first_usable_workspace_records() -> Tuple[Dict[str, Any], ...]:
    records = [
        hala_graph_freeze_readiness_workspace_record(),
        hala_graph_first_usable_readiness_workspace_record(),
    ]
    records.extend(item.to_workspace_record() for item in hala_graph_first_usable_promotion_gates())
    return tuple(records)


def hala_graph_builtin_workspace_records(
    *,
    include_internal_validation: bool = True,
    include_first_usable: bool = False,
) -> Tuple[Dict[str, Any], ...]:
    packet = hala_graph_foundation_packet()
    external_bridge_policy = hala_graph_external_bridge_policy()
    workspace_entry = _build_graph_foundation_workspace_entry(packet)
    records = [
        packet.to_workspace_record(),
        packet.acceptance_evaluation.to_workspace_record(),
        packet.acceptance_manifest.to_workspace_record(),
        packet.template_bundle.to_workspace_record(),
        packet.public_sample_bundle.to_workspace_record(),
        packet.table_contract_bundle.to_workspace_record(),
        packet.hardware_plan_bundle.to_workspace_record(),
        workspace_entry.to_workspace_record(),
    ]
    records.extend(hala_graph_stage_deliverable_workspace_records(public_only=True))
    records.extend(hala_graph_stage_checklist_workspace_records())
    records.extend(hala_graph_promotion_rule_workspace_records())
    records.extend(item.to_workspace_record() for item in packet.bridge_plans)
    records.extend(hala_graph_template_asset_workspace_records(public_only=True))
    records.extend(hala_graph_public_sample_package_workspace_records(public_only=True))
    records.extend(hala_graph_table_contract_workspace_records())
    records.extend(hala_graph_hardware_plan_workspace_records())
    records.extend(hala_graph_workspace_route_workspace_records(public_only=True))
    records.extend(hala_graph_formal_object_workspace_records(public_only=True))
    records.extend(hala_graph_formal_asset_return_path_workspace_records())
    records.extend(hala_graph_acceptance_case_workspace_records(public_only=True))
    records.extend(hala_graph_foundation_acceptance_result_workspace_records())
    records.extend(hala_graph_capability_commitment_workspace_records())
    records.extend(hala_graph_user_role_profile_workspace_records())
    for entry in packet.asset_index:
        if not entry.public and not include_internal_validation:
            continue
        records.append(_workspace_record_for_entry(entry))
    records.append(external_bridge_policy.to_workspace_record())
    if include_first_usable:
        records.extend(hala_graph_first_usable_workspace_records())
    return tuple(records)


def hala_graph_validate_builtin_acceptance() -> Tuple[GraphFoundationAcceptanceResult, ...]:
    payload = _foundation_asset()
    acceptance_manifest = hala_graph_acceptance_manifest()
    scale_thresholds = dict(payload.get("acceptance_thresholds", {}).get("scale_and_storage", {}))
    acceptance_cases = acceptance_manifest.cases
    knowledge = hala_graph_load_builtin_warehouse("graph-warehouse-knowledge-v1")
    transport_base = hala_graph_load_builtin_warehouse("graph-warehouse-transport-base-v1")
    transport_replay = hala_graph_load_builtin_replay_set("dynamic-replay-transport-v1")
    transport_expected = hala_graph_load_builtin_warehouse("graph-warehouse-transport-replayed-v1")
    transport_path = hala_graph_load_builtin_path_task("path-task-transport-replayed-v1")
    transport_flow = hala_graph_load_builtin_flow_benchmark("flow-benchmark-transport-replayed-v1")
    community = hala_graph_load_builtin_warehouse("graph-warehouse-community-v1")
    community_report = hala_graph_load_builtin_community_report("community-report-network-v1")
    transport_materialized = transport_replay.apply(transport_base)
    transport_compare = transport_materialized.compare(transport_expected)
    transport_descriptor = transport_expected.compression_descriptor()
    projected_storage_bytes = (
        float(scale_thresholds.get("min_edges", 0.0)) * transport_descriptor.bytes_per_active_edge
    )
    projected_dense_bytes = (
        float(scale_thresholds.get("min_nodes", 0.0))
        * float(scale_thresholds.get("min_nodes", 0.0))
        * 8.0
    )
    projected_compression_ratio = (
        projected_dense_bytes / projected_storage_bytes if projected_storage_bytes else 0.0
    )
    transport_path_nodes = transport_path.path_nodes()
    community_groups = community_report.communities()

    metrics_by_case: Dict[str, Dict[str, Any]] = {
        "knowledge_graph_warehouse_freeze_sample": {
            "correctness_floor": 1.0
            if (
                bool(knowledge.fingerprint())
                and bool(knowledge.version_trace)
                and knowledge.active_edge_count == 7
                and knowledge.compression_descriptor().compression_ratio > 0.0
            )
            else 0.0,
            "metadata_field_completion": _metadata_field_completion(knowledge.metadata),
            "diagnostic_trace_completeness": 1.0 if knowledge.diagnostics else 0.0,
            "version_trace_required": 1.0 if knowledge.version_trace else 0.0,
            "table_contract_ready": _case_table_contract_ready((knowledge.metadata.object_id,)),
        },
        "transport_replay_path_chain": {
            "correctness_floor": 1.0
            if (
                transport_compare.same_edge_count
                and abs(transport_compare.weight_l1_delta) <= 1.0e-12
                and transport_path.source_object_id == transport_expected.metadata.object_id
                and transport_path_nodes == (0, 4)
                and abs(transport_path.distance_by_node[4] - 6.0) <= 1.0e-12
            )
            else 0.0,
            "min_compression_ratio": projected_compression_ratio,
            "sample_compression_ratio": transport_descriptor.compression_ratio,
            "flow_benchmark_ready": 1.0
            if (
                transport_flow.source_object_id == transport_expected.metadata.object_id
                and transport_flow.algorithm == "edmonds_karp"
                and transport_flow.source_node == 0
                and transport_flow.sink_node == 4
                and abs(transport_flow.max_flow_value - 8.0) <= 1.0e-12
                and abs(transport_flow.min_cut_value - 8.0) <= 1.0e-12
                and transport_flow.source_partition_nodes == (0, 1, 2)
                and transport_flow.sink_partition_nodes == (3, 4)
                and transport_flow.augment_count == 2
                and transport_flow.benchmark_group == transport_path.benchmark_group
                and transport_flow.execution_chain
                == (
                    "warehouse_loaded",
                    "replay_applied",
                    "csr_csc_ready",
                    "max_flow_completed",
                    "min_cut_completed",
                )
            )
            else 0.0,
            "diagnostic_trace_completeness": 1.0
            if transport_materialized.diagnostics
            and transport_replay.diagnostics
            and transport_path.diagnostics
            and transport_flow.diagnostics
            else 0.0,
            "version_trace_required": 1.0
            if transport_materialized.version_trace
            and transport_replay.version_trace
            and transport_path.version_trace
            and transport_flow.version_trace
            else 0.0,
            "table_contract_ready": _case_table_contract_ready(
                (
                    transport_base.metadata.object_id,
                    transport_expected.metadata.object_id,
                )
            ),
        },
        "community_report_bridge_baseline": {
            "correctness_floor": 1.0
            if (
                community_report.source_object_id == community.metadata.object_id
                and len(community_report.membership_by_node) == community.node_count
                and community_report.community_count == len(community_groups)
                and community_report.status == "ok"
            )
            else 0.0,
            "bridge_count_min": float(len(community_report.bridge_edges)),
            "diagnostic_trace_completeness": 1.0
            if community.diagnostics and community_report.diagnostics
            else 0.0,
            "version_trace_required": 1.0
            if community.version_trace and community_report.version_trace
            else 0.0,
            "table_contract_ready": _case_table_contract_ready((community.metadata.object_id,)),
        },
    }

    results = []
    for case in acceptance_cases:
        metrics = metrics_by_case.get(case.case_id, {})
        passed = _thresholds_met(metrics, case.thresholds)
        results.append(
            GraphFoundationAcceptanceResult(
                case_id=case.case_id,
                passed=passed,
                metrics=metrics,
                required_objects=case.required_objects,
                diagnostics=_acceptance_diagnostics(case.case_id, passed, metrics),
            )
        )
    return tuple(results)


@lru_cache(maxsize=1)
def hala_graph_foundation_acceptance_evaluation() -> GraphFoundationAcceptanceEvaluation:
    results = hala_graph_validate_builtin_acceptance()
    passed = bool(results) and all(item.passed for item in results)
    diagnostics = [diagnostic for item in results for diagnostic in item.diagnostics]
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_GRAPH_FOUNDATION_ACCEPTANCE_READY"
            if passed
            else "HALA_GRAPH_FOUNDATION_ACCEPTANCE_PENDING",
            severity=DiagnosticSeverity.INFO if passed else DiagnosticSeverity.WARNING,
            message="graph foundation acceptance evaluation passed all frozen cases"
            if passed
            else "graph foundation acceptance evaluation still has failing cases",
            context={
                "case_count": len(results),
                "passed_case_count": sum(1 for item in results if item.passed),
            },
        )
    )
    return GraphFoundationAcceptanceEvaluation(
        case_results=results,
        passed=passed,
        diagnostics=tuple(diagnostics),
    )


@lru_cache(maxsize=1)
def hala_graph_foundation_acceptance_results() -> Tuple[GraphFoundationAcceptanceResult, ...]:
    return hala_graph_foundation_acceptance_evaluation().case_results


@lru_cache(maxsize=8)
def hala_graph_foundation_acceptance_result(case_id: str) -> GraphFoundationAcceptanceResult:
    for item in hala_graph_foundation_acceptance_results():
        if item.case_id == case_id:
            return item
    raise KeyError(f"unknown graph foundation acceptance result {case_id!r}")


@lru_cache(maxsize=1)
def hala_graph_foundation_acceptance_result_workspace_records() -> Tuple[Dict[str, Any], ...]:
    return tuple(item.to_workspace_record() for item in hala_graph_foundation_acceptance_results())


@lru_cache(maxsize=8)
def hala_graph_foundation_acceptance_result_workspace_record(case_id: str) -> Dict[str, Any]:
    return hala_graph_foundation_acceptance_result(case_id).to_workspace_record()


@lru_cache(maxsize=1)
def hala_graph_phase_progression() -> Tuple[GraphPhaseProgressionStep, ...]:
    return tuple(
        GraphPhaseProgressionStep(stage=stage, focus=focus)
        for stage, focus in _GRAPH_PHASE_PROGRESSION
    )


def _graph_missing_delivery_categories(
    packet: GraphFoundationPacket,
) -> Tuple[str, ...]:
    present = {item.category for item in packet.stage_deliverables}
    return tuple(category for category in _GRAPH_REQUIRED_DELIVERY_CATEGORIES if category not in present)


def _graph_pending_promotion_ids(
    packet: GraphFoundationPacket,
    target_stage: str,
) -> Tuple[str, ...]:
    return tuple(
        item.capability_id
        for item in packet.promotion_rules
        if item.current_state == "frozen_semantics" and item.target_stage == target_stage
    )


def _graph_blocking_bridge_ids(
    packet: GraphFoundationPacket,
) -> Tuple[str, ...]:
    return tuple(
        item.bridge_id
        for item in packet.bridge_plans
        if not item.replacement_plan or not item.exit_condition
    )


def _build_graph_freeze_readiness_report(
    packet: GraphFoundationPacket,
    selfcheck: Mapping[str, Any],
) -> GraphFreezeReadinessReport:
    missing_delivery_categories = _graph_missing_delivery_categories(packet)
    pending_promotion_ids = _graph_pending_promotion_ids(packet, "first_usable_capability")
    return GraphFreezeReadinessReport(
        packet_id=packet.packet,
        stage=packet.stage,
        ready=bool(selfcheck["passed"]) and not missing_delivery_categories,
        acceptance_all_passed=bool(selfcheck["acceptance_passed"]),
        bundle_assets_ready=bool(selfcheck["bundle_assets_ready"]),
        table_contract_coverage_ready=bool(selfcheck["table_contract_coverage_ready"]),
        stage_checklist_ready=bool(selfcheck["stage_checklist_ready"]),
        formal_asset_return_paths_ready=bool(selfcheck["formal_asset_return_paths_ready"]),
        warehouse_compare_ready=bool(selfcheck["warehouse_compare_ready"]),
        archive_assets_ready=bool(selfcheck["archive_assets_ready"]),
        template_bundle_ready=bool(selfcheck["template_bundle_ready"]),
        public_sample_bundle_ready=bool(selfcheck["public_sample_bundle_ready"]),
        hardware_fallback_ready=bool(selfcheck["hardware_fallback_ready"]),
        capability_commitment_ready=bool(selfcheck["capability_commitment_ready"]),
        user_role_profile_ready=bool(selfcheck["user_role_profile_ready"]),
        workspace_internal_record_ready=bool(selfcheck["workspace_internal_record_ready"]),
        workspace_public_record_ready=bool(selfcheck["workspace_public_record_ready"]),
        missing_delivery_categories=missing_delivery_categories,
        pending_first_usable_promotion_ids=pending_promotion_ids,
        public_capability_count=len(packet.public_capabilities),
        internal_validation_capability_count=len(packet.internal_validation_only_capabilities),
        formal_object_count=len(packet.formal_objects),
        acceptance_case_count=len(packet.acceptance_cases),
        bridge_plan_count=len(packet.bridge_plans),
        stage_deliverable_count=len(packet.stage_deliverables),
        stage_checklist_count=len(packet.stage_checklist),
        template_asset_count=len(packet.template_assets),
        public_sample_count=len(packet.public_sample_packages),
        route_contract_count=len(packet.route_contracts),
        formal_asset_return_path_count=len(packet.formal_asset_return_paths),
        hardware_plan_count=len(packet.hardware_plan_bundle.plans),
    )


@lru_cache(maxsize=1)
def hala_graph_freeze_readiness_report() -> GraphFreezeReadinessReport:
    packet = hala_graph_foundation_packet()
    selfcheck = hala_graph_run_builtin_selfcheck()
    return _build_graph_freeze_readiness_report(packet, selfcheck)


def _build_graph_first_usable_readiness_report(
    packet: GraphFoundationPacket,
    freeze_report: GraphFreezeReadinessReport,
) -> GraphFirstUsableReadinessReport:
    target_stage = "first_usable_capability"
    target_stage_focus = next(
        (item.focus for item in hala_graph_phase_progression() if item.stage == target_stage),
        "",
    )
    pending_promotion_ids = freeze_report.pending_first_usable_promotion_ids
    blocking_bridge_ids = _graph_blocking_bridge_ids(packet)
    blocking_reasons = []
    if not freeze_report.ready:
        blocking_reasons.append("graph foundation freeze is not yet green")
    if not freeze_report.acceptance_all_passed:
        blocking_reasons.append("graph acceptance cases are still failing")
    if not pending_promotion_ids:
        blocking_reasons.append("first usable graph promotion queue is empty")
    if blocking_bridge_ids:
        blocking_reasons.append(
            "one or more graph bridge references are missing first usable exit plans"
        )
    if freeze_report.missing_delivery_categories:
        blocking_reasons.append(
            "graph stage deliverables are missing required delivery categories"
        )
    ready = not blocking_reasons
    return GraphFirstUsableReadinessReport(
        packet_id=packet.packet,
        current_stage=packet.stage,
        target_stage=target_stage,
        target_stage_focus=target_stage_focus,
        status="ready" if ready else "blocked",
        ready=ready,
        foundation_ready=freeze_report.ready,
        acceptance_all_passed=freeze_report.acceptance_all_passed,
        public_capability_count=len(packet.public_capabilities),
        internal_validation_capability_count=len(packet.internal_validation_only_capabilities),
        deliverable_count=len(packet.stage_deliverables),
        integration_target_count=len(packet.integration_targets),
        hardware_lane_count=len(packet.hardware_evaluation_lanes),
        pending_promotion_ids=pending_promotion_ids,
        blocking_bridge_ids=blocking_bridge_ids,
        missing_delivery_categories=freeze_report.missing_delivery_categories,
        blocking_reasons=tuple(blocking_reasons),
    )


@lru_cache(maxsize=1)
def hala_graph_first_usable_readiness_report() -> GraphFirstUsableReadinessReport:
    packet = hala_graph_foundation_packet()
    freeze_report = hala_graph_freeze_readiness_report()
    return _build_graph_first_usable_readiness_report(packet, freeze_report)


@lru_cache(maxsize=1)
def hala_graph_first_usable_promotion_gates() -> Tuple[GraphFirstUsablePromotionGate, ...]:
    packet = hala_graph_foundation_packet()
    acceptance_by_case = {
        item.case_id: item for item in hala_graph_foundation_acceptance_evaluation().case_results
    }
    transport_gate = acceptance_by_case["transport_replay_path_chain"]
    transport_metrics = transport_gate.metrics
    knowledge = hala_graph_load_builtin_warehouse("graph-warehouse-knowledge-v1")
    transport_replayed = hala_graph_load_builtin_warehouse("graph-warehouse-transport-replayed-v1")
    path_task = hala_graph_load_builtin_path_task("path-task-transport-replayed-v1")
    graphml = transport_replayed.to_graphml()
    gexf = knowledge.to_gexf()
    graphml_roundtrip = GraphObjectWarehouse.from_graphml(graphml, template=transport_replayed)
    gexf_roundtrip = GraphObjectWarehouse.from_gexf(gexf, template=knowledge)
    csr_binary_roundtrip = GraphObjectWarehouse.from_csr_binary(
        transport_replayed.to_csr_binary(),
        template=transport_replayed,
    )
    csc_binary_roundtrip = GraphObjectWarehouse.from_csc_binary(
        knowledge.to_csc_binary(),
        template=knowledge,
    )
    graphml_compare = graphml_roundtrip.compare(transport_replayed)
    gexf_compare = gexf_roundtrip.compare(knowledge)
    csr_binary_compare = csr_binary_roundtrip.compare(transport_replayed)
    csc_binary_compare = csc_binary_roundtrip.compare(knowledge)
    graphml_ready = (
        graphml_compare.same_direction
        and graphml_compare.same_node_count
        and graphml_compare.same_edge_count
        and abs(graphml_compare.weight_l1_delta) <= 1.0e-12
    )
    gexf_ready = (
        gexf_compare.same_direction
        and gexf_compare.same_node_count
        and gexf_compare.same_edge_count
        and abs(gexf_compare.weight_l1_delta) <= 1.0e-12
    )
    csr_binary_ready = (
        csr_binary_compare.same_direction
        and csr_binary_compare.same_node_count
        and csr_binary_compare.same_edge_count
        and abs(csr_binary_compare.weight_l1_delta) <= 1.0e-12
    )
    csc_binary_ready = (
        csc_binary_compare.same_direction
        and csc_binary_compare.same_node_count
        and csc_binary_compare.same_edge_count
        and abs(csc_binary_compare.weight_l1_delta) <= 1.0e-12
    )
    gates: List[GraphFirstUsablePromotionGate] = []

    for rule in packet.promotion_rules:
        if rule.target_stage != "first_usable_capability":
            continue
        if rule.capability_id == "csr_csc_compression":
            metrics = {
                "correctness_floor": float(transport_metrics.get("correctness_floor", 0.0)),
                "interop_graphml_ready": 1.0 if graphml_ready else 0.0,
                "interop_gexf_ready": 1.0 if gexf_ready else 0.0,
                "interop_csr_binary_ready": 1.0 if csr_binary_ready else 0.0,
                "interop_csc_binary_ready": 1.0 if csc_binary_ready else 0.0,
                "projected_compression_ratio": float(
                    transport_metrics.get("min_compression_ratio", 0.0)
                ),
                "sample_compression_ratio": float(
                    transport_metrics.get("sample_compression_ratio", 0.0)
                ),
                "flow_benchmark_ready": float(transport_metrics.get("flow_benchmark_ready", 0.0)),
                "diagnostic_trace_completeness": float(
                    transport_metrics.get("diagnostic_trace_completeness", 0.0)
                ),
                "version_trace_required": float(
                    transport_metrics.get("version_trace_required", 0.0)
                ),
            }
            ready = (
                metrics["correctness_floor"] >= 0.999
                and metrics["interop_graphml_ready"] >= 1.0
                and metrics["interop_gexf_ready"] >= 1.0
                and metrics["interop_csr_binary_ready"] >= 1.0
                and metrics["interop_csc_binary_ready"] >= 1.0
                and metrics["projected_compression_ratio"] >= 2.5
                and metrics["flow_benchmark_ready"] >= 1.0
                and metrics["diagnostic_trace_completeness"] >= 1.0
                and metrics["version_trace_required"] >= 1.0
            )
            summary = (
                "GraphML, GEXF, CSR, and CSC interop stay green and the projected CSR/CSC compression ratio clears the first usable gate."
                if ready
                else "CSR/CSC promotion is blocked because one or more GraphML/GEXF/CSR/CSC interop or compression gate metrics are below the first usable target."
            )
        elif rule.capability_id == "path_analysis_task_sheet":
            stable_counter_ready = (
                path_task.algorithm == "multi_source_dijkstra"
                and path_task.push_count == 6
                and path_task.pop_count == 6
                and path_task.relax_count == 4
                and path_task.benchmark_group == "graph_path_stable_chain"
            )
            execution_chain_ready = path_task.execution_chain == (
                "warehouse_loaded",
                "replay_applied",
                "csr_csc_ready",
                "multi_source_dijkstra_completed",
            )
            target_distance_ready = (
                path_task.source_nodes == (0, 1)
                and path_task.target_node == 4
                and abs(path_task.distance_by_node.get(4, -1.0) - 6.0) <= 1.0e-12
                and path_task.parent_by_node.get(4) == 0
            )
            metrics = {
                "correctness_floor": float(transport_metrics.get("correctness_floor", 0.0)),
                "stable_counter_ready": 1.0 if stable_counter_ready else 0.0,
                "execution_chain_ready": 1.0 if execution_chain_ready else 0.0,
                "target_distance_ready": 1.0 if target_distance_ready else 0.0,
                "diagnostic_trace_completeness": float(
                    transport_metrics.get("diagnostic_trace_completeness", 0.0)
                ),
                "version_trace_required": float(
                    transport_metrics.get("version_trace_required", 0.0)
                ),
                "table_contract_ready": float(transport_metrics.get("table_contract_ready", 0.0)),
            }
            ready = (
                metrics["correctness_floor"] >= 0.999
                and metrics["stable_counter_ready"] >= 1.0
                and metrics["execution_chain_ready"] >= 1.0
                and metrics["target_distance_ready"] >= 1.0
                and metrics["diagnostic_trace_completeness"] >= 1.0
                and metrics["version_trace_required"] >= 1.0
                and metrics["table_contract_ready"] >= 1.0
            )
            summary = (
                "Path-task diagnostics, lineage, counters, and execution-chain checkpoints remain stable across the replayed transport sample."
                if ready
                else "Path-task promotion is blocked because the replayed transport gate did not keep stable counters, lineage, or diagnostics."
            )
        else:
            continue

        gates.append(
            GraphFirstUsablePromotionGate(
                capability_id=rule.capability_id,
                current_state=rule.current_state,
                target_state=rule.target_state,
                target_stage=rule.target_stage,
                status="ready" if ready else "blocked",
                ready=ready,
                metrics=metrics,
                condition=rule.condition,
                summary=summary,
            )
        )

    return tuple(gates)


def hala_graph_run_builtin_selfcheck() -> Mapping[str, Any]:
    knowledge = hala_graph_load_builtin_warehouse("graph-warehouse-knowledge-v1")
    transport_base = hala_graph_load_builtin_warehouse("graph-warehouse-transport-base-v1")
    transport_replay = hala_graph_load_builtin_replay_set("dynamic-replay-transport-v1")
    transport_expected = hala_graph_load_builtin_warehouse("graph-warehouse-transport-replayed-v1")
    flow_benchmark = hala_graph_load_builtin_flow_benchmark("flow-benchmark-transport-replayed-v1")
    internal_assets = hala_graph_internal_validation_assets()
    internal_workspace_records = tuple(_workspace_record_for_entry(entry) for entry in internal_assets)
    builtin_workspace_records = hala_graph_builtin_workspace_records(include_first_usable=False)
    replayed_transport = transport_replay.apply(transport_base)
    graphml = transport_base.to_graphml()
    gexf = knowledge.to_gexf()
    transport_csr_binary = transport_base.to_csr_binary()
    knowledge_csc_binary = knowledge.to_csc_binary()
    graphml_roundtrip = GraphObjectWarehouse.from_graphml(graphml, template=transport_base)
    gexf_roundtrip = GraphObjectWarehouse.from_gexf(gexf, template=knowledge)
    csr_binary_roundtrip = GraphObjectWarehouse.from_csr_binary(
        transport_csr_binary,
        template=transport_base,
    )
    csc_binary_roundtrip = GraphObjectWarehouse.from_csc_binary(
        knowledge_csc_binary,
        template=knowledge,
    )
    foundation_packet = hala_graph_foundation_packet()
    acceptance = hala_graph_foundation_acceptance_evaluation()
    acceptance_manifest = hala_graph_acceptance_manifest()
    template_bundle = hala_graph_template_bundle()
    public_sample_bundle = hala_graph_public_sample_bundle(public_only=True)
    table_contract_bundle = hala_graph_table_contract_bundle()
    hardware_plan_bundle = hala_graph_hardware_plan_bundle()
    asset_inventory = _asset_inventory()
    frozen_assets = hala_graph_frozen_assets()
    named_asset_registry_ready = (
        hala_graph_frozen_asset_names() == GRAPH_FROZEN_ASSET_NAMES
        and len(hala_graph_frozen_asset_names()) == len(foundation_packet.asset_paths)
        and {
            hala_graph_frozen_asset_path(name) for name in hala_graph_frozen_asset_names()
        }
        == set(foundation_packet.asset_paths)
        and '"bundle_id": "graph_hardware_plans_v1"'
        in hala_graph_load_frozen_asset_text("hardware_plans")
        and hala_graph_frozen_asset("community_report").get("metadata", {}).get("object_id")
        == "community-report-network-v1"
    )
    replay_compare = replayed_transport.compare(transport_expected)
    graphml_roundtrip_compare = graphml_roundtrip.compare(transport_base)
    gexf_roundtrip_compare = gexf_roundtrip.compare(knowledge)
    csr_binary_roundtrip_compare = csr_binary_roundtrip.compare(transport_base)
    csc_binary_roundtrip_compare = csc_binary_roundtrip.compare(knowledge)
    graphml_roundtrip_ready = (
        graphml_roundtrip_compare.same_direction
        and graphml_roundtrip_compare.same_node_count
        and graphml_roundtrip_compare.same_edge_count
        and abs(graphml_roundtrip_compare.weight_l1_delta) <= 1.0e-12
    )
    gexf_roundtrip_ready = (
        gexf_roundtrip_compare.same_direction
        and gexf_roundtrip_compare.same_node_count
        and gexf_roundtrip_compare.same_edge_count
        and abs(gexf_roundtrip_compare.weight_l1_delta) <= 1.0e-12
    )
    csr_binary_roundtrip_ready = (
        csr_binary_roundtrip_compare.same_direction
        and csr_binary_roundtrip_compare.same_node_count
        and csr_binary_roundtrip_compare.same_edge_count
        and abs(csr_binary_roundtrip_compare.weight_l1_delta) <= 1.0e-12
    )
    csc_binary_roundtrip_ready = (
        csc_binary_roundtrip_compare.same_direction
        and csc_binary_roundtrip_compare.same_node_count
        and csc_binary_roundtrip_compare.same_edge_count
        and abs(csc_binary_roundtrip_compare.weight_l1_delta) <= 1.0e-12
    )
    public_capability_ready = {
        "graph_object_warehouse",
        "warehouse_compare_and_archive",
        "dynamic_replay_set",
        "path_analysis_task_sheet",
        "max_flow_min_cut_benchmark_hook",
        "community_discovery_report",
        "csr_csc_compression",
        "graphml_gexf_interop",
    }.issubset(set(foundation_packet.public_capabilities))
    template_bundle_ready = bool(template_bundle.templates) and all(
        bool(item.required_objects) for item in template_bundle.templates
    )
    public_sample_bundle_ready = bool(public_sample_bundle.samples) and all(
        bool(item.integration_targets) and bool(item.package_kinds)
        for item in public_sample_bundle.samples
    ) and any(
        sample.sample_id == "transport_replay_chain_public_sample"
        and sample.asset_path == "rsrc/hala-graph/assets/transport_flow_benchmark.json"
        and flow_benchmark.metadata.object_id in sample.object_ids
        and "flow_benchmark_hook" in sample.package_kinds
        for sample in public_sample_bundle.samples
    )
    acceptance_manifest_ready = bool(acceptance_manifest.cases) and all(
        bool(item.evidence) for item in acceptance_manifest.cases
    ) and {item.case_id for item in acceptance_manifest.cases} == {
        item.case_id for item in acceptance.case_results
    } and any(
        item.case_id == "transport_replay_path_chain"
        and flow_benchmark.metadata.object_id in item.required_objects
        and item.thresholds.get("flow_benchmark_ready") == 1.0
        and "flow_benchmark_metrics" in item.evidence
        for item in acceptance_manifest.cases
    )
    bundle_assets_ready = all(
        asset_inventory.get(path, False)
        for path in (
            "rsrc/hala-graph/assets/graph_template_bundle.json",
            "rsrc/hala-graph/assets/graph_public_samples.json",
            "rsrc/hala-graph/assets/graph_acceptance_manifest.json",
        )
    )
    table_contract_coverage_ready = all(
        _table_contract_ready_for_warehouse(object_id) for object_id in _warehouse_object_ids()
    )
    hardware_fallback_ready = all(
        bool(plan.scheduler_lane)
        and bool(plan.acceleration_path)
        and bool(plan.stable_fallback)
        and bool(plan.promotion_gate)
        for plan in hardware_plan_bundle.plans
    )
    flow_benchmark_ready = (
        flow_benchmark.source_object_id == transport_expected.metadata.object_id
        and flow_benchmark.algorithm == "edmonds_karp"
        and flow_benchmark.source_node == 0
        and flow_benchmark.sink_node == 4
        and abs(flow_benchmark.max_flow_value - 8.0) <= 1.0e-12
        and abs(flow_benchmark.min_cut_value - 8.0) <= 1.0e-12
        and flow_benchmark.source_partition_nodes == (0, 1, 2)
        and flow_benchmark.sink_partition_nodes == (3, 4)
        and flow_benchmark.push_count == 11
        and flow_benchmark.pop_count == 8
        and flow_benchmark.relax_count == 8
        and flow_benchmark.augment_count == 2
        and flow_benchmark.benchmark_group == "graph_path_stable_chain"
        and flow_benchmark.execution_chain
        == (
            "warehouse_loaded",
            "replay_applied",
            "csr_csc_ready",
            "max_flow_completed",
            "min_cut_completed",
        )
    )
    public_flow_asset_ready = (
        any(
            entry.object_id == flow_benchmark.metadata.object_id
            and entry.artifact_kind == "flow_benchmark_hook"
            and entry.public
            for entry in foundation_packet.asset_index
        )
        and any(
            item.object_id == flow_benchmark.metadata.object_id
            and item.artifact_kind == "flow_benchmark_hook"
            and item.public
            for item in foundation_packet.formal_objects
        )
    )
    internal_validation_asset_ready = not any(
        entry.object_id == flow_benchmark.metadata.object_id for entry in internal_assets
    )
    workspace_internal_record_ready = not any(
        record.get("artifact_kind") == "flow_benchmark_hook"
        and record.get("payload", {}).get("metadata", {}).get("object_id")
        == flow_benchmark.metadata.object_id
        for record in internal_workspace_records
    )
    public_flow_entry = next(
        (
            entry
            for entry in foundation_packet.asset_index
            if entry.object_id == flow_benchmark.metadata.object_id
            and entry.artifact_kind == "flow_benchmark_hook"
            and entry.public
        ),
        None,
    )
    public_flow_record = (
        _workspace_record_for_entry(public_flow_entry) if public_flow_entry is not None else None
    )
    workspace_public_record_ready = bool(public_flow_record) and (
        public_flow_record.get("artifact_kind") == "flow_benchmark_hook"
        and public_flow_record.get("payload", {}).get("metadata", {}).get("object_id")
        == flow_benchmark.metadata.object_id
    )
    external_bridge_policy_records = tuple(
        record
        for record in builtin_workspace_records
        if record.get("artifact_kind") == "graph_external_bridge_policy"
    )
    external_bridge_policy_record_ready = len(external_bridge_policy_records) == 1 and set(
        external_bridge_policy_records[0].get("payload", {}).keys()
    ) == {
        "temporary_bridges_must_declare_scope",
        "replacement_plan_required",
        "core_storage_and_path_chain_stays_in_house",
    }
    capability_commitment_ready = bool(foundation_packet.capability_commitments) and {
        "graph_object_warehouse",
        "warehouse_compare_and_archive",
        "dynamic_replay_set",
        "replayed_warehouse_materialization",
        "path_analysis_task_sheet",
        "single_source_shortest_path",
        "multi_source_shortest_path",
        "community_discovery_report",
        "strongly_connected_component_analysis",
        "bridge_edge_analysis",
        "csr_csc_compression",
        "graphml_gexf_interop",
        "max_flow_min_cut_benchmark_hook",
        "neo4j_gds_acceptance_reference",
        "graphblas_template_reference",
        "avx2_traversal_lane_eval",
        "avx512_sparse_batch_lane_eval",
        "gpu_rank_lane_eval",
    }.issubset(
        {
            capability
            for commitment in foundation_packet.capability_commitments
            for capability in commitment.covered_capabilities
        }
    )
    user_role_profile_ready = {
        "graph_algorithm_engineer",
        "complex_network_researcher",
    }.issubset({profile.role_id for profile in foundation_packet.user_role_profiles})
    stage_checklist_ready = (
        bool(foundation_packet.stage_checklist)
        and {
            "object_semantics",
            "shared_foundation",
            "acceptance_samples",
            "integration_interfaces",
        }.issubset({item.area for item in foundation_packet.stage_checklist})
        and all(item.status == "frozen" for item in foundation_packet.stage_checklist)
        and all(
            all(
                (_resolve_asset_path(path) is None or _resolve_asset_path(path).exists())
                for path in item.evidence_assets
            )
            for item in foundation_packet.stage_checklist
        )
    )
    formal_object_ids = {item.object_id for item in foundation_packet.formal_objects}
    formal_asset_return_paths_ready = (
        bool(foundation_packet.formal_asset_return_paths)
        and {item.artifact_kind for item in foundation_packet.formal_objects}.issubset(
            {item.artifact_kind for item in foundation_packet.formal_asset_return_paths}
        )
        and all(
            item.source_object_id in formal_object_ids
            and item.target_object_id in formal_object_ids
            and item.require_lineage
            and item.require_diagnostics
            and set(item.integration_targets).issubset(set(foundation_packet.integration_targets))
            for item in foundation_packet.formal_asset_return_paths
        )
    )
    workspace_route_lookup_ready = (
        hala_graph_workspace_route("graph_desktop_workspace_route").target
        == "desktop_shell.workspace"
        and tuple(
            route.route_id
            for route in hala_graph_workspace_routes_for_target("task_scheduler")
        )
        == ("graph_task_scheduler_route",)
        and {
            "graph_desktop_workspace_route",
            "graph_task_scheduler_route",
            "graph_project_space_route",
        }.issubset(
            {
                route.route_id
                for route in hala_graph_workspace_routes_for_object(
                    "path-task-transport-replayed-v1"
                )
            }
        )
        and {
            "graph_desktop_workspace_route",
            "graph_task_scheduler_route",
            "graph_project_space_route",
        }.issubset(
            {
                route.route_id
                for route in hala_graph_workspace_routes_for_workflow(
                    "path_and_flow_problem_solving"
                )
            }
        )
    )
    formal_asset_return_lookup_ready = (
        hala_graph_formal_asset_return_path("transport_path_task_return").target_object_id
        == "path-task-transport-replayed-v1"
        and hala_graph_formal_asset_return_path_for_target_object(
            "flow-benchmark-transport-replayed-v1"
        ).return_id
        == "transport_flow_benchmark_return"
        and {"transport_path_task_return", "transport_flow_benchmark_return"}.issubset(
            {
                item.return_id
                for item in hala_graph_formal_asset_return_paths_for_source_object(
                    "graph-warehouse-transport-replayed-v1"
                )
            }
        )
        and {"transport_path_task_return", "transport_flow_benchmark_return"}.issubset(
            {
                item.return_id
                for item in hala_graph_formal_asset_return_paths_for_workflow(
                    "path_and_flow_problem_solving"
                )
            }
        )
    )
    warehouse_compare_ready = (
        replay_compare.same_direction
        and replay_compare.same_node_count
        and replay_compare.same_edge_count
        and abs(replay_compare.weight_l1_delta) <= 1.0e-12
        and replay_compare.fingerprint_lhs == replay_compare.fingerprint_rhs
    )
    with tempfile.TemporaryDirectory(prefix="hala_graph_archive_") as archive_root:
        archived_asset_paths = hala_graph_archive_assets(archive_root)
        archived_assets = {
            asset_path: _load_json(target_path)
            for asset_path, target_path in archived_asset_paths.items()
        }
        archive_delta = hala_graph_compare_assets(frozen_assets, archived_assets)
    archive_assets_ready = (
        len(archived_asset_paths) == len(foundation_packet.asset_paths)
        and not archive_delta["added"]
        and not archive_delta["removed"]
        and not archive_delta["changed"]
    )
    base_passed = (
        graphml_roundtrip_ready
        and gexf_roundtrip_ready
        and csr_binary_roundtrip_ready
        and csc_binary_roundtrip_ready
        and public_capability_ready
        and template_bundle_ready
        and public_sample_bundle_ready
        and acceptance_manifest_ready
        and bundle_assets_ready
        and named_asset_registry_ready
        and table_contract_coverage_ready
        and hardware_fallback_ready
        and flow_benchmark_ready
        and public_flow_asset_ready
        and internal_validation_asset_ready
        and workspace_internal_record_ready
        and workspace_public_record_ready
        and external_bridge_policy_record_ready
        and capability_commitment_ready
        and user_role_profile_ready
        and stage_checklist_ready
        and formal_asset_return_paths_ready
        and workspace_route_lookup_ready
        and formal_asset_return_lookup_ready
        and warehouse_compare_ready
        and archive_assets_ready
        and acceptance.passed
    )
    freeze_readiness_report = _build_graph_freeze_readiness_report(
        foundation_packet,
        {
            "passed": base_passed,
            "acceptance_passed": acceptance.passed,
            "bundle_assets_ready": bundle_assets_ready,
            "table_contract_coverage_ready": table_contract_coverage_ready,
            "stage_checklist_ready": stage_checklist_ready,
            "formal_asset_return_paths_ready": formal_asset_return_paths_ready,
            "warehouse_compare_ready": warehouse_compare_ready,
            "archive_assets_ready": archive_assets_ready,
            "template_bundle_ready": template_bundle_ready,
            "public_sample_bundle_ready": public_sample_bundle_ready,
            "hardware_fallback_ready": hardware_fallback_ready,
            "capability_commitment_ready": capability_commitment_ready,
            "user_role_profile_ready": user_role_profile_ready,
            "workspace_internal_record_ready": workspace_internal_record_ready,
            "workspace_public_record_ready": workspace_public_record_ready,
        },
    )
    first_usable_readiness_report = _build_graph_first_usable_readiness_report(
        foundation_packet,
        freeze_readiness_report,
    )
    promotion_gate_records = tuple(
        item.to_workspace_record() for item in hala_graph_first_usable_promotion_gates()
    )
    freeze_readiness_record = freeze_readiness_report.to_workspace_record()
    first_usable_readiness_record = first_usable_readiness_report.to_workspace_record()
    freeze_readiness_record_ready = (
        freeze_readiness_record.get("artifact_kind") == "graph_freeze_readiness_report"
        and freeze_readiness_record.get("payload", {}).get("packet_id") == foundation_packet.packet
        and freeze_readiness_record.get("payload", {}).get("pending_first_usable_promotion_ids")
        == list(freeze_readiness_report.pending_first_usable_promotion_ids)
    )
    first_usable_readiness_record_ready = (
        first_usable_readiness_record.get("artifact_kind") == "graph_first_usable_readiness_report"
        and first_usable_readiness_record.get("payload", {}).get("packet_id") == foundation_packet.packet
        and first_usable_readiness_record.get("payload", {}).get("status")
        == first_usable_readiness_report.status
        and first_usable_readiness_record.get("payload", {}).get("pending_promotion_ids")
        == list(first_usable_readiness_report.pending_promotion_ids)
    )
    expected_first_usable_gate_ids = {
        item.capability_id for item in hala_graph_first_usable_promotion_gates()
    }
    first_usable_promotion_gate_records_ready = (
        len(promotion_gate_records) == len(expected_first_usable_gate_ids)
        and {
            record.get("payload", {}).get("capability_id") for record in promotion_gate_records
        }
        == expected_first_usable_gate_ids
        and all(
            record.get("artifact_kind") == "graph_first_usable_promotion_gate"
            and record.get("payload", {}).get("status") == "ready"
            for record in promotion_gate_records
        )
    )
    return {
        "graphml_roundtrip_ready": graphml_roundtrip_ready,
        "gexf_roundtrip_ready": gexf_roundtrip_ready,
        "csr_binary_roundtrip_ready": csr_binary_roundtrip_ready,
        "csc_binary_roundtrip_ready": csc_binary_roundtrip_ready,
        "public_capability_ready": public_capability_ready,
        "template_bundle_id": template_bundle.bundle_id,
        "template_bundle_ready": template_bundle_ready,
        "public_sample_bundle_id": public_sample_bundle.bundle_id,
        "public_sample_bundle_ready": public_sample_bundle_ready,
        "acceptance_manifest_id": acceptance_manifest.manifest_id,
        "acceptance_manifest_ready": acceptance_manifest_ready,
        "bundle_assets_ready": bundle_assets_ready,
        "named_asset_registry_ready": named_asset_registry_ready,
        "table_contract_bundle_id": table_contract_bundle.bundle_id,
        "table_contract_coverage_ready": table_contract_coverage_ready,
        "hardware_plan_bundle_id": hardware_plan_bundle.bundle_id,
        "hardware_fallback_ready": hardware_fallback_ready,
        "flow_benchmark_ready": flow_benchmark_ready,
        "public_flow_asset_ready": public_flow_asset_ready,
        "internal_validation_asset_ready": internal_validation_asset_ready,
        "workspace_internal_record_ready": workspace_internal_record_ready,
        "workspace_public_record_ready": workspace_public_record_ready,
        "external_bridge_policy_record_ready": external_bridge_policy_record_ready,
        "freeze_readiness_record_ready": freeze_readiness_record_ready,
        "first_usable_readiness_record_ready": first_usable_readiness_record_ready,
        "first_usable_promotion_gate_records_ready": first_usable_promotion_gate_records_ready,
        "capability_commitment_ready": capability_commitment_ready,
        "user_role_profile_ready": user_role_profile_ready,
        "stage_checklist_ready": stage_checklist_ready,
        "formal_asset_return_paths_ready": formal_asset_return_paths_ready,
        "workspace_route_lookup_ready": workspace_route_lookup_ready,
        "formal_asset_return_lookup_ready": formal_asset_return_lookup_ready,
        "warehouse_compare_ready": warehouse_compare_ready,
        "archived_asset_count": len(foundation_packet.asset_paths),
        "archive_assets_ready": archive_assets_ready,
        "acceptance_passed": acceptance.passed,
        "passed": (
            base_passed
            and freeze_readiness_record_ready
            and first_usable_readiness_record_ready
            and first_usable_promotion_gate_records_ready
        ),
    }


def _build_graph_foundation_workspace_entry(
    foundation_packet: Optional[GraphFoundationPacket] = None,
    *,
    selfcheck: Optional[Mapping[str, Any]] = None,
) -> GraphFoundationWorkspaceEntry:
    if foundation_packet is None:
        foundation_packet = hala_graph_foundation_packet()
    diagnostics = list(foundation_packet.diagnostics)
    workflow_ids = {str(item.get("id", "")) for item in foundation_packet.workflows_served}

    for route in foundation_packet.route_contracts:
        route_passed = True
        if route.target not in foundation_packet.integration_targets:
            route_passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_GRAPH_ROUTE_TARGET_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="graph workspace route target falls outside the frozen integration targets",
                    context={"route_id": route.route_id, "target": route.target},
                )
            )
        if not set(route.required_objects).issubset(
            {item.object_id for item in foundation_packet.formal_objects}
        ):
            route_passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_GRAPH_ROUTE_OBJECT_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="graph workspace route requires objects outside the frozen formal object set",
                    context={
                        "route_id": route.route_id,
                        "required_objects": list(route.required_objects),
                    },
                )
            )
        if not set(route.workflow_lanes).issubset(workflow_ids):
            route_passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_GRAPH_ROUTE_WORKFLOW_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="graph workspace route references workflows outside the frozen workflow set",
                    context={"route_id": route.route_id, "workflow_lanes": list(route.workflow_lanes)},
                )
            )
        if not route.package_kinds:
            route_passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_GRAPH_ROUTE_PACKAGE_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="graph workspace route does not declare supported package kinds",
                    context={"route_id": route.route_id},
                )
            )
        for sample in foundation_packet.public_sample_packages:
            if route.target not in sample.integration_targets:
                route_passed = False
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_GRAPH_ROUTE_SAMPLE_TARGET_GAP",
                        severity=DiagnosticSeverity.WARNING,
                        message="public graph sample does not expose the required integration target",
                        context={
                            "route_id": route.route_id,
                            "sample_id": sample.sample_id,
                            "target": route.target,
                        },
                    )
                )
            if not set(route.package_kinds).intersection(set(sample.package_kinds)):
                route_passed = False
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_GRAPH_ROUTE_SAMPLE_PACKAGE_GAP",
                        severity=DiagnosticSeverity.WARNING,
                        message="public graph sample does not expose a package kind required by the route contract",
                        context={
                            "route_id": route.route_id,
                            "sample_id": sample.sample_id,
                            "required_package_kinds": list(route.package_kinds),
                        },
                    )
                )
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_ROUTE_READY" if route_passed else "HALA_GRAPH_ROUTE_PENDING",
                severity=DiagnosticSeverity.INFO if route_passed else DiagnosticSeverity.WARNING,
                message="graph workspace route is ready for unified workspace integration"
                if route_passed
                else "graph workspace route needs correction before unified workspace integration",
                context={"route_id": route.route_id, "target": route.target, "passed": route_passed},
            )
        )

    if selfcheck is not None:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GRAPH_WORKSPACE_ENTRY_READY"
                if selfcheck["passed"]
                else "HALA_GRAPH_WORKSPACE_ENTRY_PENDING",
                severity=DiagnosticSeverity.INFO if selfcheck["passed"] else DiagnosticSeverity.WARNING,
                message="graph foundation workspace entry is ready for desktop, scheduler, and project routes"
                if selfcheck["passed"]
                else "graph foundation workspace entry exists but still has route or interop gaps",
                context={
                    "entry_id": foundation_packet.workspace_entry_id,
                    "route_count": len(foundation_packet.route_contracts),
                    "public_sample_count": len(foundation_packet.public_sample_packages),
                    "selfcheck": dict(selfcheck),
                },
            )
        )

    return GraphFoundationWorkspaceEntry(
        entry_id=foundation_packet.workspace_entry_id,
        foundation_packet=foundation_packet,
        route_contracts=foundation_packet.route_contracts,
        template_bundle=foundation_packet.template_bundle,
        public_sample_bundle=foundation_packet.public_sample_bundle,
        acceptance_manifest=foundation_packet.acceptance_manifest,
        public_sample_packages=foundation_packet.public_sample_packages,
        template_assets=foundation_packet.template_assets,
        stage_checklist=foundation_packet.stage_checklist,
        formal_asset_return_paths=foundation_packet.formal_asset_return_paths,
        table_contract_bundle=foundation_packet.table_contract_bundle,
        hardware_plan_bundle=foundation_packet.hardware_plan_bundle,
        acceptance_evaluation=foundation_packet.acceptance_evaluation,
        asset_inventory=_asset_inventory(),
        integration_targets=foundation_packet.integration_targets,
        diagnostics=tuple(diagnostics),
    )

@lru_cache(maxsize=1)
def hala_graph_foundation_workspace_entry() -> GraphFoundationWorkspaceEntry:
    return _build_graph_foundation_workspace_entry(
        selfcheck=hala_graph_run_builtin_selfcheck()
    )


def hala_graph_foundation_manifest() -> Mapping[str, Any]:
    foundation_packet = hala_graph_foundation_packet()
    workspace_entry = hala_graph_foundation_workspace_entry()
    return {
        "foundation_packet": _plain_value(foundation_packet),
        "workspace_entry": _plain_value(workspace_entry),
        "phase_progression": _plain_value(hala_graph_phase_progression()),
        "freeze_readiness_report": _plain_value(hala_graph_freeze_readiness_report()),
        "first_usable_readiness_report": _plain_value(
            hala_graph_first_usable_readiness_report()
        ),
        "capability_contracts": _plain_value(foundation_packet.capability_contracts),
        "capability_commitments": _plain_value(foundation_packet.capability_commitments),
        "template_bundle": _plain_value(foundation_packet.template_bundle),
        "template_assets": _plain_value(foundation_packet.template_assets),
        "stage_deliverables": _plain_value(foundation_packet.stage_deliverables),
        "stage_checklist": _plain_value(foundation_packet.stage_checklist),
        "acceptance_manifest": _plain_value(foundation_packet.acceptance_manifest),
        "table_contract_bundle": _plain_value(foundation_packet.table_contract_bundle),
        "public_sample_bundle": _plain_value(foundation_packet.public_sample_bundle),
        "public_sample_packages": _plain_value(foundation_packet.public_sample_packages),
        "promotion_rules": _plain_value(foundation_packet.promotion_rules),
        "user_role_profiles": _plain_value(foundation_packet.user_role_profiles),
        "route_contracts": _plain_value(foundation_packet.route_contracts),
        "formal_asset_return_paths": _plain_value(foundation_packet.formal_asset_return_paths),
        "hardware_plan_bundle": _plain_value(foundation_packet.hardware_plan_bundle),
        "acceptance_evaluation": _plain_value(foundation_packet.acceptance_evaluation),
        "asset_inventory": dict(workspace_entry.asset_inventory),
        "asset_paths": list(foundation_packet.asset_paths),
        "bundle_asset_paths": {
            "template_bundle": foundation_packet.template_bundle_asset_path,
            "public_sample_bundle": foundation_packet.public_sample_bundle_asset_path,
            "acceptance_manifest": foundation_packet.acceptance_manifest_asset_path,
            "table_contract_bundle": foundation_packet.table_contract_asset_path,
            "hardware_plan_bundle": foundation_packet.hardware_plan_asset_path,
        },
        "shared_foundation_alignment": dict(foundation_packet.shared_foundation_alignment),
        "module_relationships": {
            key: dict(value) for key, value in foundation_packet.module_relationships.items()
        },
        "external_bridge_policy": dict(foundation_packet.external_bridge_policy),
    }


__all__ = [
    "GRAPH_FOUNDATION_PACKET",
    "GRAPH_FOUNDATION_STAGE",
    "GRAPH_FOUNDATION_VERSION",
    "GraphAcceptanceCase",
    "GraphAcceptanceManifest",
    "GraphAssetIndexEntry",
    "GraphBridgePlan",
    "GraphCapabilityContract",
    "GraphCapabilityCommitment",
    "GraphCommunityDiscoveryReport",
    "GraphDynamicReplaySet",
    "GraphEdgeRecord",
    "GraphExternalBridgePolicy",
    "GraphFoundationAcceptanceEvaluation",
    "GraphFoundationAcceptanceResult",
    "GraphFlowBenchmark",
    "GraphFormalObjectDescriptor",
    "GraphFormalAssetReturnPath",
    "GraphHardwarePlan",
    "GraphHardwarePlanBundle",
    "GraphFoundationPacket",
    "GraphFoundationWorkspaceEntry",
    "GraphMetadata",
    "GraphNodeRecord",
    "GraphObjectWarehouse",
    "GraphPathAnalysisTask",
    "GraphPhaseProgressionStep",
    "GraphPromotionRule",
    "GraphPublicSampleBundle",
    "GraphPublicSamplePackage",
    "GraphReplayEvent",
    "GraphStageDeliverable",
    "GraphStageChecklistItem",
    "GraphTableContract",
    "GraphTableContractBundle",
    "GraphTableField",
    "GraphTemplateBundle",
    "GraphTemplateAsset",
    "GraphUserRoleProfile",
    "GraphVersionTraceStep",
    "GraphFreezeReadinessReport",
    "GraphFirstUsableReadinessReport",
    "GraphFirstUsablePromotionGate",
    "GraphWarehouseComparison",
    "GraphWarehouseCompression",
    "GRAPH_FROZEN_ASSET_NAMES",
    "hala_graph_acceptance_case",
    "hala_graph_acceptance_case_workspace_record",
    "hala_graph_acceptance_case_workspace_records",
    "hala_graph_acceptance_cases",
    "hala_graph_acceptance_manifest",
    "hala_graph_archive_assets",
    "hala_graph_builtin_workspace_records",
    "hala_graph_bridge_plan",
    "hala_graph_bridge_plan_workspace_record",
    "hala_graph_bridge_plan_workspace_records",
    "hala_graph_bridge_plans",
    "hala_graph_capability_commitment",
    "hala_graph_capability_commitment_workspace_record",
    "hala_graph_capability_commitment_workspace_records",
    "hala_graph_capability_contracts",
    "hala_graph_capability_commitments",
    "hala_graph_compare_assets",
    "hala_graph_compare_builtin_warehouses",
    "hala_graph_external_bridge_policy",
    "hala_graph_external_bridge_policy_workspace_record",
    "hala_graph_first_usable_workspace_records",
    "hala_graph_first_usable_promotion_gate",
    "hala_graph_first_usable_promotion_gate_workspace_record",
    "hala_graph_first_usable_promotion_gates",
    "hala_graph_first_usable_readiness_workspace_record",
    "hala_graph_first_usable_readiness_report",
    "hala_graph_frozen_asset",
    "hala_graph_frozen_asset_names",
    "hala_graph_frozen_asset_path",
    "hala_graph_frozen_assets",
    "hala_graph_freeze_readiness_report",
    "hala_graph_freeze_readiness_workspace_record",
    "hala_graph_formal_object",
    "hala_graph_formal_objects",
    "hala_graph_formal_object_workspace_record",
    "hala_graph_formal_object_workspace_records",
    "hala_graph_foundation_acceptance_evaluation",
    "hala_graph_foundation_acceptance_result",
    "hala_graph_foundation_acceptance_result_workspace_record",
    "hala_graph_foundation_acceptance_result_workspace_records",
    "hala_graph_foundation_acceptance_results",
    "hala_graph_foundation_manifest",
    "hala_graph_foundation_packet",
    "hala_graph_foundation_workspace_entry",
    "hala_graph_formal_asset_return_path",
    "hala_graph_formal_asset_return_path_workspace_record",
    "hala_graph_formal_asset_return_path_workspace_records",
    "hala_graph_formal_asset_return_paths",
    "hala_graph_formal_asset_return_path_for_target_object",
    "hala_graph_formal_asset_return_paths_for_source_object",
    "hala_graph_formal_asset_return_paths_for_workflow",
    "hala_graph_hardware_plan",
    "hala_graph_hardware_plan_bundle",
    "hala_graph_hardware_plan_workspace_record",
    "hala_graph_hardware_plan_workspace_records",
    "hala_graph_hardware_plans",
    "hala_graph_internal_validation_assets",
    "hala_graph_internal_validation_capabilities",
    "hala_graph_list_builtin_community_reports",
    "hala_graph_list_builtin_flow_benchmarks",
    "hala_graph_list_builtin_path_tasks",
    "hala_graph_list_builtin_replay_sets",
    "hala_graph_list_builtin_warehouses",
    "hala_graph_load_builtin_community_report",
    "hala_graph_load_builtin_flow_benchmark",
    "hala_graph_load_builtin_path_task",
    "hala_graph_load_builtin_replay_set",
    "hala_graph_load_builtin_warehouse",
    "hala_graph_load_frozen_asset_text",
    "hala_graph_phase_progression",
    "hala_graph_promotion_rule",
    "hala_graph_promotion_rule_workspace_record",
    "hala_graph_promotion_rule_workspace_records",
    "hala_graph_promotion_rules",
    "hala_graph_promotion_rules_for_stage",
    "hala_graph_public_capabilities",
    "hala_graph_public_sample_assets",
    "hala_graph_public_sample_bundle",
    "hala_graph_public_sample_package",
    "hala_graph_public_sample_package_workspace_record",
    "hala_graph_public_sample_package_workspace_records",
    "hala_graph_public_sample_packages",
    "hala_graph_public_sample_packages_for_object",
    "hala_graph_public_sample_packages_for_workflow",
    "hala_graph_public_sample_workspace_records",
    "hala_graph_run_builtin_selfcheck",
    "hala_graph_stage_deliverable",
    "hala_graph_stage_deliverables",
    "hala_graph_stage_deliverable_workspace_record",
    "hala_graph_stage_deliverable_workspace_records",
    "hala_graph_stage_checklist",
    "hala_graph_stage_checklist_item",
    "hala_graph_stage_checklist_workspace_record",
    "hala_graph_stage_checklist_workspace_records",
    "hala_graph_table_contract",
    "hala_graph_table_contract_bundle",
    "hala_graph_table_contract_columns",
    "hala_graph_table_contract_for_warehouse",
    "hala_graph_table_contract_workspace_record",
    "hala_graph_table_contract_workspace_records",
    "hala_graph_table_contracts",
    "hala_graph_table_contracts_ready_for_warehouse",
    "hala_graph_table_contracts_for_warehouse",
    "hala_graph_template_asset",
    "hala_graph_template_assets_for_object",
    "hala_graph_template_assets_for_workflow",
    "hala_graph_template_asset_workspace_record",
    "hala_graph_template_asset_workspace_records",
    "hala_graph_template_bundle",
    "hala_graph_template_assets",
    "hala_graph_user_role_profile",
    "hala_graph_user_role_profile_workspace_record",
    "hala_graph_user_role_profile_workspace_records",
    "hala_graph_user_role_profiles",
    "hala_graph_workspace_route_workspace_record",
    "hala_graph_workspace_route_workspace_records",
    "hala_graph_validate_builtin_acceptance",
    "hala_graph_warehouse_from_table_rows",
    "hala_graph_warehouse_table_row_bundle",
    "hala_graph_warehouse_table_rows",
    "hala_graph_workspace_route",
    "hala_graph_workspace_entry_routes",
    "hala_graph_workspace_routes_for_object",
    "hala_graph_workspace_routes_for_target",
    "hala_graph_workspace_routes_for_workflow",
]
