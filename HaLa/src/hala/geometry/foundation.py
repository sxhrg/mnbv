"""Foundation metadata and acceptance gates for the public geometry facade."""

from __future__ import annotations

from dataclasses import dataclass, fields
from enum import Enum
from functools import lru_cache
import json
from pathlib import Path
from typing import Any, Dict, Mapping, Tuple

from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from hala.geometry.algorithms import (
    convex_hull,
    line_intersection,
    point_in_polygon,
    polygon_area,
    segment_intersection,
)
from hala.geometry.primitives import Line2D, Point2D, Polygon, Segment2D
from hala.numeric._surface import PythonSurfaceBackendPacket, python_surface_backend_packet


HALA_GEOMETRY_FOUNDATION_PACKET = "P1-GEOMETRY-FOUNDATION-001"
HALA_GEOMETRY_WORKSPACE_ENTRY_ID = "workspace_entry.geometry.computational_geometry"

_GEOMETRY_SURFACE_OPERATIONS = (
    "convex_hull",
    "point_in_polygon",
    "line_intersection",
    "segment_intersection",
    "polygon_area",
    "polygon_centroid",
    "minimum_bounding_rectangle",
    "kdtree",
)


class GeometryFoundationStage(str, Enum):
    FOUNDATION_FREEZE = "foundation_freeze"


@dataclass(frozen=True)
class GeometryAcceptanceGate:
    gate_id: str
    metric_id: str
    comparator: str
    threshold: float
    actual: float
    unit: str
    passed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class GeometryAcceptanceSample:
    sample_id: str
    title: str
    asset_path: str
    workflow_role: str
    gate_ids: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class GeometryAcceptanceReport:
    passed: bool
    metrics: Mapping[str, float]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class GeometryWorkspaceEntry:
    entry_id: str
    display_name: str
    focus_workflows: Tuple[str, ...]
    public_sample_ids: Tuple[str, ...]
    asset_manifest: Mapping[str, str]
    acceptance_report: GeometryAcceptanceReport

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class GeometryFoundationPacket:
    packet: str
    stage: GeometryFoundationStage
    version_semantics: str
    surface_packet: PythonSurfaceBackendPacket
    workspace_entry_id: str
    public_capabilities: Tuple[str, ...]
    acceptance_gates: Tuple[GeometryAcceptanceGate, ...]
    acceptance_samples: Tuple[GeometryAcceptanceSample, ...]
    acceptance_report: GeometryAcceptanceReport
    asset_paths: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


def _plain_value(value: Any) -> Any:
    if isinstance(value, Enum):
        return value.value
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


def _asset_dir() -> Path:
    return Path(__file__).with_name("assets")


def _asset_path(name: str) -> Path:
    filename = name if name.endswith(".json") else f"{name}.json"
    return _asset_dir() / filename


@lru_cache(maxsize=None)
def geometry_asset(name: str) -> Any:
    return json.loads(_asset_path(name).read_text(encoding="utf-8"))


def geometry_asset_manifest() -> Dict[str, str]:
    return {
        "foundation_packet": "src/hala/geometry/assets/geometry_foundation_packet.json",
        "foundation_freeze_manifest": "src/hala/geometry/assets/geometry_foundation_freeze_manifest.json",
        "workspace_entry": "src/hala/geometry/assets/geometry_workspace_entry.json",
        "public_sample:geometry_convex_hull_reference": "src/hala/geometry/assets/geometry_convex_hull_reference_sample.json",
        "public_sample:geometry_point_in_polygon_reference": "src/hala/geometry/assets/geometry_point_in_polygon_reference_sample.json",
        "public_sample:geometry_line_intersection_reference": "src/hala/geometry/assets/geometry_line_intersection_reference_sample.json",
        "public_sample:geometry_segment_intersection_reference": "src/hala/geometry/assets/geometry_segment_intersection_reference_sample.json",
    }


def geometry_asset_names() -> Tuple[str, ...]:
    return tuple(geometry_asset_manifest())


def _load_geom_clib():
    try:
        from hala.backends._clib import get_lib

        return get_lib()
    except Exception:
        pass
    try:
        from hala._c_bridge import _get_lib

        return _get_lib()
    except Exception:
        return None


def geometry_fast_path_probe() -> Dict[str, bool]:
    clib = _load_geom_clib()
    return {
        "convex_hull": bool(clib is not None and hasattr(clib, "hala_geom_convex_hull")),
        "point_in_polygon": bool(clib is not None and hasattr(clib, "hala_geom_point_in_polygon")),
        "line_intersection": bool(clib is not None and hasattr(clib, "hala_geom_line_intersect")),
    }


def geometry_surface_packet() -> PythonSurfaceBackendPacket:
    """Return backend/fallback state for the public geometry facade."""
    return python_surface_backend_packet("geometry", _GEOMETRY_SURFACE_OPERATIONS)


def geometry_backend_report() -> Dict[str, Any]:
    """Summarize accelerated and fallback coverage for the geometry facade."""
    packet = geometry_surface_packet()
    accelerated = geometry_fast_path_probe()
    return {
        "public_surface_module": "hala.geometry",
        "surface_packet": packet.to_dict(),
        "accelerated_operations": tuple(name for name, enabled in accelerated.items() if enabled),
        "fast_path_probe": accelerated,
        "python_fallback_contract": "per_operation_try_native_then_delegate_to_python",
        "python_only_operations": tuple(
            operation for operation in _GEOMETRY_SURFACE_OPERATIONS if not accelerated.get(operation, False)
        ),
    }


def _point_from_pair(pair: Tuple[float, float] | list[float]) -> Point2D:
    return Point2D(float(pair[0]), float(pair[1]))


def _line_from_payload(payload: Mapping[str, Any]) -> Line2D:
    return Line2D(
        _point_from_pair(payload["point"]),
        _point_from_pair(payload["direction"]),
    )


def _segment_from_payload(payload: Mapping[str, Any]) -> Segment2D:
    endpoints = payload["endpoints"]
    return Segment2D(
        _point_from_pair(endpoints[0]),
        _point_from_pair(endpoints[1]),
    )


def _point_matches_expected(
    actual: Point2D | None,
    expected: Point2D | None,
    tolerance: float = 1e-12,
) -> bool:
    if actual is None or expected is None:
        return actual is expected
    return actual.distance_to(expected) <= tolerance

def _evaluate_gate(comparator: str, actual: float, threshold: float) -> bool:
    if comparator == "<=":
        return bool(actual <= threshold)
    if comparator == ">=":
        return bool(actual >= threshold)
    if comparator == "==":
        return bool(actual == threshold)
    raise ValueError(f"unsupported comparator: {comparator}")


def _acceptance_metrics() -> Dict[str, float]:
    hull_sample = geometry_asset("geometry_convex_hull_reference_sample")
    classification_sample = geometry_asset("geometry_point_in_polygon_reference_sample")
    intersection_sample = geometry_asset("geometry_line_intersection_reference_sample")
    segment_sample = geometry_asset("geometry_segment_intersection_reference_sample")

    hull_points = [_point_from_pair(item) for item in hull_sample["points"]]
    hull = convex_hull(hull_points)
    hull_area_error = abs(polygon_area(hull) - float(hull_sample["expected_hull_area"]))

    classification_polygon = Polygon(
        [_point_from_pair(item) for item in classification_sample["polygon"]]
    )
    classification_mismatch_count = 0.0
    for probe in classification_sample["probe_points"]:
        actual = point_in_polygon(_point_from_pair(probe["point"]), classification_polygon)
        expected = bool(probe["inside"])
        if actual != expected:
            classification_mismatch_count += 1.0

    line_one = _line_from_payload(intersection_sample["line1"])
    line_two = _line_from_payload(intersection_sample["line2"])
    expected_intersection = _point_from_pair(intersection_sample["expected_intersection"])
    actual_intersection = line_intersection(line_one, line_two)
    if actual_intersection is None:
        line_intersection_error = float("inf")
    else:
        line_intersection_error = actual_intersection.distance_to(expected_intersection)

    segment_intersection_mismatch_count = 0.0
    for case in segment_sample["cases"]:
        actual = segment_intersection(
            _segment_from_payload(case["segment1"]),
            _segment_from_payload(case["segment2"]),
        )
        expected_payload = case["expected_intersection"]
        expected = None if expected_payload is None else _point_from_pair(expected_payload)
        if not _point_matches_expected(actual, expected):
            segment_intersection_mismatch_count += 1.0

    return {
        "convex_hull_area_error": hull_area_error,
        "point_in_polygon_mismatch_count": classification_mismatch_count,
        "line_intersection_error": line_intersection_error,
        "segment_intersection_mismatch_count": segment_intersection_mismatch_count,
    }


@lru_cache(maxsize=1)
def geometry_acceptance_gates() -> Tuple[GeometryAcceptanceGate, ...]:
    metrics = _acceptance_metrics()
    gate_specs = (
        ("geometry_convex_hull_area_error", "convex_hull_area_error", "<=", 1e-12, "abs_error"),
        (
            "geometry_point_in_polygon_classification",
            "point_in_polygon_mismatch_count",
            "==",
            0.0,
            "count",
        ),
        ("geometry_line_intersection_error", "line_intersection_error", "<=", 1e-12, "euclidean_error"),
        (
            "geometry_segment_intersection_regression",
            "segment_intersection_mismatch_count",
            "==",
            0.0,
            "count",
        ),
    )
    return tuple(
        GeometryAcceptanceGate(
            gate_id=gate_id,
            metric_id=metric_id,
            comparator=comparator,
            threshold=threshold,
            actual=metrics[metric_id],
            unit=unit,
            passed=_evaluate_gate(comparator, metrics[metric_id], threshold),
        )
        for gate_id, metric_id, comparator, threshold, unit in gate_specs
    )


def geometry_acceptance_samples() -> Tuple[GeometryAcceptanceSample, ...]:
    return (
        GeometryAcceptanceSample(
            sample_id="geometry_convex_hull_reference",
            title="Convex hull area reference",
            asset_path="src/hala/geometry/assets/geometry_convex_hull_reference_sample.json",
            workflow_role="convex_hull_regression_reference",
            gate_ids=("geometry_convex_hull_area_error",),
        ),
        GeometryAcceptanceSample(
            sample_id="geometry_point_in_polygon_reference",
            title="Point-in-polygon classification reference",
            asset_path="src/hala/geometry/assets/geometry_point_in_polygon_reference_sample.json",
            workflow_role="point_classification_regression",
            gate_ids=("geometry_point_in_polygon_classification",),
        ),
        GeometryAcceptanceSample(
            sample_id="geometry_line_intersection_reference",
            title="Line intersection regression reference",
            asset_path="src/hala/geometry/assets/geometry_line_intersection_reference_sample.json",
            workflow_role="line_intersection_regression",
            gate_ids=("geometry_line_intersection_error",),
        ),
        GeometryAcceptanceSample(
            sample_id="geometry_segment_intersection_reference",
            title="Segment intersection regression reference",
            asset_path="src/hala/geometry/assets/geometry_segment_intersection_reference_sample.json",
            workflow_role="segment_intersection_regression",
            gate_ids=("geometry_segment_intersection_regression",),
        ),
    )


@lru_cache(maxsize=1)
def geometry_acceptance_report() -> GeometryAcceptanceReport:
    gates = geometry_acceptance_gates()
    metrics = {gate.metric_id: gate.actual for gate in gates}
    diagnostics = []
    for gate in gates:
        if not gate.passed:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_GEOMETRY_ACCEPTANCE_GATE_FAILED",
                    severity=DiagnosticSeverity.WARNING,
                    message=f"{gate.gate_id} exceeded the frozen threshold",
                    context={
                        "metric_id": gate.metric_id,
                        "actual": gate.actual,
                        "threshold": gate.threshold,
                    },
                )
            )
    if not diagnostics:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_GEOMETRY_ACCEPTANCE_GATES_PASSED",
                severity=DiagnosticSeverity.INFO,
                message="geometry foundation acceptance gates matched the frozen thresholds",
                context={
                    "gate_count": len(gates),
                    "accelerated_operation_count": sum(geometry_fast_path_probe().values()),
                },
            )
        )
    return GeometryAcceptanceReport(
        passed=all(gate.passed for gate in gates),
        metrics=metrics,
        diagnostics=tuple(diagnostics),
    )


@lru_cache(maxsize=1)
def geometry_workspace_entry() -> GeometryWorkspaceEntry:
    sample_ids = tuple(sample.sample_id for sample in geometry_acceptance_samples())
    return GeometryWorkspaceEntry(
        entry_id=HALA_GEOMETRY_WORKSPACE_ENTRY_ID,
        display_name="Computational Geometry Foundation Workspace",
        focus_workflows=(
            "convex_hull_regression_reference",
            "point_classification_regression",
            "line_intersection_regression",
            "segment_intersection_regression",
        ),
        public_sample_ids=sample_ids,
        asset_manifest=geometry_asset_manifest(),
        acceptance_report=geometry_acceptance_report(),
    )


@lru_cache(maxsize=1)
def geometry_foundation_packet() -> GeometryFoundationPacket:
    manifest = geometry_asset_manifest()
    return GeometryFoundationPacket(
        packet=HALA_GEOMETRY_FOUNDATION_PACKET,
        stage=GeometryFoundationStage.FOUNDATION_FREEZE,
        version_semantics="hala.geometry.foundation.v1",
        surface_packet=geometry_surface_packet(),
        workspace_entry_id=HALA_GEOMETRY_WORKSPACE_ENTRY_ID,
        public_capabilities=(
            "geometry_surface_packet",
            "geometry_backend_report",
            "geometry_foundation_packet",
            "geometry_workspace_entry",
            "geometry_asset_manifest",
            "convex_hull",
            "point_in_polygon",
            "line_intersection",
            "segment_intersection",
            "polygon_area",
            "polygon_centroid",
            "minimum_bounding_rectangle",
            "kdtree",
        ),
        acceptance_gates=geometry_acceptance_gates(),
        acceptance_samples=geometry_acceptance_samples(),
        acceptance_report=geometry_acceptance_report(),
        asset_paths=tuple(manifest.values()),
    )


def geometry_foundation_manifest() -> Dict[str, Any]:
    packet = geometry_foundation_packet()
    workspace = geometry_workspace_entry()
    return {
        **packet.to_dict(),
        "workspace_entry": workspace.to_dict(),
        "workspace_entry_id": workspace.entry_id,
        "asset_manifest": dict(geometry_asset_manifest()),
    }


__all__ = [
    "HALA_GEOMETRY_FOUNDATION_PACKET",
    "HALA_GEOMETRY_WORKSPACE_ENTRY_ID",
    "GeometryAcceptanceGate",
    "GeometryAcceptanceReport",
    "GeometryAcceptanceSample",
    "GeometryFoundationPacket",
    "GeometryFoundationStage",
    "GeometryWorkspaceEntry",
    "PythonSurfaceBackendPacket",
    "geometry_acceptance_gates",
    "geometry_acceptance_report",
    "geometry_acceptance_samples",
    "geometry_asset",
    "geometry_asset_manifest",
    "geometry_asset_names",
    "geometry_backend_report",
    "geometry_fast_path_probe",
    "geometry_foundation_manifest",
    "geometry_foundation_packet",
    "geometry_surface_packet",
    "geometry_workspace_entry",
]
