"""Foundation-frozen contracts for the HaLa 2D scientific visualization surface."""

from __future__ import annotations

import html
import json
import math
from dataclasses import dataclass, fields
from enum import Enum
from functools import lru_cache
from pathlib import Path
from typing import Any, Dict, Literal, Mapping, Optional, Sequence, Tuple

try:
    import numpy as np
except ModuleNotFoundError:
    np = None  # type: ignore[assignment]

try:
    from hala.core.foundation import DenseDescriptor, DiagnosticRecord, DiagnosticSeverity, describe_dense
except ModuleNotFoundError as exc:
    if getattr(exc, "name", None) != "numpy":
        raise

    class DiagnosticSeverity(str, Enum):
        INFO = "info"
        WARNING = "warning"
        ERROR = "error"


    @dataclass(frozen=True)
    class DiagnosticRecord:
        code: str
        severity: DiagnosticSeverity
        message: str
        context: Mapping[str, Any]

        def to_dict(self) -> Dict[str, Any]:
            return _dataclass_to_dict(self)


    @dataclass(frozen=True)
    class DenseDescriptor:
        name: str
        shape: Tuple[int, ...]
        dtype: str
        element_count: int
        finite_ratio: float
        diagnostics: Tuple[DiagnosticRecord, ...]

        def to_dict(self) -> Dict[str, Any]:
            return _dataclass_to_dict(self)


    def describe_dense(array: Any, *, name: str) -> DenseDescriptor:
        np_mod = _require_numpy()
        resolved = np_mod.asarray(array)
        shape = tuple(int(item) for item in resolved.shape)
        element_count = int(resolved.size)
        finite_ratio = _finite_ratio(resolved)
        return DenseDescriptor(
            name=name,
            shape=shape,
            dtype=str(resolved.dtype),
            element_count=element_count,
            finite_ratio=finite_ratio,
            diagnostics=(),
        )

try:
    from hala.numeric._surface import PythonSurfaceBackendPacket, python_surface_backend_packet
except ModuleNotFoundError as exc:
    if getattr(exc, "name", None) != "numpy":
        raise

    @dataclass(frozen=True)
    class PythonSurfaceBackendPacket:
        surface_id: str
        operations: Tuple[str, ...]
        diagnostics: Tuple[DiagnosticRecord, ...]

        def to_dict(self) -> Dict[str, Any]:
            return _dataclass_to_dict(self)


    def python_surface_backend_packet(
        surface_id: str,
        operations: Sequence[str],
    ) -> PythonSurfaceBackendPacket:
        return PythonSurfaceBackendPacket(
            surface_id=surface_id,
            operations=tuple(operations),
            diagnostics=(
                DiagnosticRecord(
                    code="HALA_VIS2D_SURFACE_PACKET_FALLBACK",
                    severity=DiagnosticSeverity.INFO,
                    message="visualization surface packet is resolved through the foundation fallback path",
                    context={"surface_id": surface_id},
                ),
            ),
        )


HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION = 1
HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG = "hala.visualization.2d.foundation.v1"
HALA_VISUALIZATION_2D_FOUNDATION_PACKET = "P1-VIS2D-FOUNDATION-001"

_VIS2D_PUBLIC_OPERATIONS = (
    "result_object_modeling_and_expression_boundary_confirmation",
    "data_ingress_and_view_asset_loading",
    "render_strategy_and_graphic_configuration",
)

_VIS2D_PUBLIC_CAPABILITIES = (
    "formal_chart_object",
    "formal_axis_config_table",
    "formal_series_style_archive",
    "formal_result_description_card",
    "result_object_package_entry",
    "scene_cache_package_entry",
    "visual_regression_gallery_entry",
)

_VIS2D_INTERNAL_VALIDATION_CAPABILITIES = (
    "matlab_graphics_workflow_reference",
    "mathematica_notebook_result_explanation_threshold",
    "vtk_result_interpretation_threshold",
    "avx2_primitive_batch_evaluation",
    "avx512_point_cloud_postprocess_evaluation",
    "cuda_flow_render_evaluation",
    "external_bridge_exit_plan",
)

_VIS2D_INTEGRATION_TARGETS = (
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space",
)

_VIS2D_RUNTIME_ALIGNMENT = (
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
)

_VIS2D_REQUIRED_DIAGNOSTIC_TAGS = (
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "array.tensor_sparse_container",
)

_VIS2D_REFERENCE_PROFILES = (
    "matlab_graphics_workflow_reference",
    "mathematica_notebook_visual_explanation_threshold",
    "vtk_visual_result_interpretation_threshold",
)

_VIS2D_SHARED_FOUNDATION_ALIGNMENT = {
    "error_model": "runtime.error_model",
    "diagnostic_tags": "runtime.diagnostic_tags",
    "memory_pool": "memory.object_pool",
    "tensor_sparse_container": "array.tensor_sparse_container",
    "numeric_core": "numeric.special_function_core",
}

_VIS2D_HARDWARE_EVALUATION_LANES = (
    "avx2_scientific_plot_primitive_batch",
    "avx512_point_cloud_postprocess_batch",
    "cuda_volume_slice_and_flow_render",
)

_VIS2D_FOUNDATION_BACKFLOW_TARGETS = (
    "document_02/shared_visualization_object_contracts/visualization_2d_formal_object_bundle",
    "document_02/unified_runtime_and_error_model/visualization_2d_error_model",
    "document_02/unified_runtime_and_error_model/visualization_2d_diagnostic_tags",
    "document_02/unified_memory_allocator_and_object_pool/visualization_2d_scene_cache_pooling_contract",
    "document_02/array_tensor_and_sparse_container/visualization_2d_series_binding_exchange",
    "document_02/numeric_and_special_function_core/visualization_2d_analytical_sample_kernels",
    "document_02/shared_workflow_templates/visualization_2d_teaching_and_reproduction_templates",
    "document_02/shared_performance_baselines/visualization_2d_render_regression_baseline",
)

_VIS2D_ASSET_PATHS = (
    "visualization_result_object_pack",
    "render_scene_cache_pack",
    "visual_regression_gallery",
    "performance_profiles/foundation_frozen_cpu_baseline",
)

_VIS2D_DEFAULT_COLORS = (
    "#004E89",
    "#FF6B35",
    "#2A9D8F",
    "#6C757D",
    "#8D99AE",
    "#E63946",
)

_NUMPY_GENERIC_TYPES = (np.generic,) if np is not None else ()


class Visualization2DStage(str, Enum):
    FOUNDATION_FROZEN = "foundation_frozen"
    FIRST_USABLE_CAPABILITY = "first_usable_capability"
    CROSS_MODULE_COORDINATION = "cross_module_coordination"
    PERFORMANCE_CLOSURE = "performance_closure"


class Visualization2DCommitmentLevel(str, Enum):
    PUBLIC_MAINLINE = "public_mainline"
    INTERNAL_VALIDATION = "internal_validation"


class Visualization2DGateDimension(str, Enum):
    FUNCTIONAL_COMPLETENESS = "functional_completeness"
    NUMERICAL_STABILITY = "numerical_stability"
    PERFORMANCE_CEILING = "performance_ceiling"


class Visualization2DPlotKind(str, Enum):
    LINE = "line"
    SCATTER = "scatter"
    BAR = "bar"
    HISTOGRAM = "histogram"
    CONTOUR = "contour"
    HEATMAP = "heatmap"


class Visualization2DAxisScale(str, Enum):
    LINEAR = "linear"
    LOG10 = "log10"
    SYMLOG = "symlog"
    CATEGORY = "category"


class Visualization2DLineStyle(str, Enum):
    SOLID = "solid"
    DASH = "dash"
    DOT = "dot"
    DASH_DOT = "dash_dot"
    STEM = "stem"


def _plain_value(value: Any) -> Any:
    if isinstance(value, Enum):
        return value.value
    if isinstance(value, _NUMPY_GENERIC_TYPES):
        return _plain_value(value.item())
    if isinstance(value, Path):
        return str(value)
    if hasattr(value, "to_dict"):
        return value.to_dict()
    if isinstance(value, tuple):
        return [_plain_value(item) for item in value]
    if isinstance(value, list):
        return [_plain_value(item) for item in value]
    if isinstance(value, dict):
        return {key: _plain_value(item) for key, item in value.items()}
    if isinstance(value, float):
        if math.isnan(value):
            return "nan"
        if math.isinf(value):
            return "inf" if value > 0 else "-inf"
    return value


def _dataclass_to_dict(value: Any) -> Dict[str, Any]:
    return {field.name: _plain_value(getattr(value, field.name)) for field in fields(value)}


def _require_numpy() -> Any:
    if np is None:
        raise ModuleNotFoundError(
            "numpy is required for HaLa 2D numerical series binding, sample package generation, and preview rendering"
        )
    return np


def _numeric_payload(array: np.ndarray) -> Tuple[Any, ...]:
    np_mod = _require_numpy()
    return tuple(_plain_value(item) for item in np_mod.asarray(array).reshape(-1))


def _workspace_record(kind: str, version_tag: str, payload: Any) -> Dict[str, Any]:
    return {
        "kind": kind,
        "version_tag": version_tag,
        "payload": _plain_value(payload),
    }


def _coerce_numeric_vector(value: Any, *, name: str) -> np.ndarray:
    np_mod = _require_numpy()
    array = np_mod.asarray(value)
    if array.ndim != 1:
        raise ValueError(f"{name} must be a one-dimensional numeric sequence")
    if not np_mod.issubdtype(array.dtype, np_mod.number):
        raise TypeError(f"{name} must be numeric")
    return array


def _finite_ratio(*arrays: np.ndarray) -> float:
    np_mod = _require_numpy()
    total = 0
    finite = 0
    for array in arrays:
        total += int(array.size)
        if array.size == 0:
            continue
        finite += int(np_mod.count_nonzero(np_mod.isfinite(array)))
    return 1.0 if total == 0 else float(finite / total)


def _series_diagnostics(series_id: str, x_array: np.ndarray, y_array: np.ndarray) -> Tuple[DiagnosticRecord, ...]:
    np_mod = _require_numpy()
    diagnostics = []
    finite_ratio = _finite_ratio(x_array, y_array)
    if finite_ratio < 1.0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_VIS2D_NONFINITE_SERIES_VALUES",
                severity=DiagnosticSeverity.WARNING,
                message=f"{series_id} contains non-finite values",
                context={
                    "series_id": series_id,
                    "finite_ratio": finite_ratio,
                    "point_count": int(x_array.size),
                },
            )
        )
    if x_array.size > 1 and bool(np_mod.any(np_mod.diff(x_array) < 0)):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_VIS2D_NONMONOTONIC_X_AXIS",
                severity=DiagnosticSeverity.INFO,
                message=f"{series_id} uses a non-monotonic x-domain",
                context={"series_id": series_id},
            )
        )
    return tuple(diagnostics)


@dataclass(frozen=True)
class Visualization2DSeriesBinding:
    series_id: str
    label: str
    x_descriptor: DenseDescriptor
    y_descriptor: DenseDescriptor
    x_values: Tuple[Any, ...]
    y_values: Tuple[Any, ...]
    point_count: int
    observation_count: int
    finite_observation_count: int
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
    asset_path: str = "visualization_result_object_pack/chart_object/series_binding"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DChartObject:
    chart_id: str
    display_name: str
    chart_kind: Visualization2DPlotKind
    series_bindings: Tuple[Visualization2DSeriesBinding, ...]
    x_axis_id: str
    y_axis_id: str
    integration_targets: Tuple[str, ...]
    shared_runtime_alignment: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
    asset_path: str = "visualization_result_object_pack/chart_object"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DAxisConfigTable:
    axis_table_id: str
    x_label: str
    y_label: str
    x_scale: Visualization2DAxisScale
    y_scale: Visualization2DAxisScale
    x_limits: Optional[Tuple[float, float]]
    y_limits: Optional[Tuple[float, float]]
    grid_enabled: bool
    legend_enabled: bool
    tick_count: int
    aspect_mode: str
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
    asset_path: str = "render_scene_cache_pack/axis_config_table"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DSeriesStyleEntry:
    series_id: str
    label: str
    color_hex: str
    line_style: Visualization2DLineStyle
    marker: str
    line_width: float
    marker_size: float
    alpha: float
    z_index: int

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DSeriesStyleArchive:
    archive_id: str
    palette_id: str
    entries: Tuple[Visualization2DSeriesStyleEntry, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
    asset_path: str = "render_scene_cache_pack/series_style_archive"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DResultDescriptionCard:
    result_id: str
    title: str
    summary: str
    interpretation: str
    scenario: str
    evidence_assets: Tuple[str, ...]
    runtime_alignment: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
    asset_path: str = "visualization_result_object_pack/result_description_card"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DResultObjectPackage:
    package_id: str
    chart_object: Visualization2DChartObject
    axis_config_table: Visualization2DAxisConfigTable
    style_archive: Visualization2DSeriesStyleArchive
    description_card: Visualization2DResultDescriptionCard
    workspace_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
    asset_path: str = "visualization_result_object_pack/plot_result_package"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("visualization_2d_result_object_package", self.version_tag, self)


@dataclass(frozen=True)
class Visualization2DSceneCachePackage:
    cache_id: str
    chart_id: str
    render_strategy_id: str
    allocator_group: str
    object_pool_name: str
    workspace_budget_bytes: int
    integration_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
    asset_path: str = "render_scene_cache_pack/plot_scene_cache"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("visualization_2d_scene_cache_package", self.version_tag, self)


@dataclass(frozen=True)
class Visualization2DFormalObject:
    object_id: str
    display_name: str
    asset_path: str
    commitment: Visualization2DCommitmentLevel
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    schema_version: int = HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DWorkflowContract:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    commitment: Visualization2DCommitmentLevel
    reference_profile: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DExternalBridgePolicy:
    temporary_bridge_scope: str
    replacement_plan: str
    exit_condition: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DBackflowReusePoint:
    reuse_id: str
    foundation_owner: str
    foundation_asset: str
    reuse_kind: str
    purpose: str
    required_objects: Tuple[str, ...]
    workflow_lanes: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    writeback_target: str
    commitment: Visualization2DCommitmentLevel

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DBackflowWorkflowRelationship:
    workflow_id: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DBackflowContract:
    object_type: str
    packet: str
    topic: str
    workflow_stage: Visualization2DStage
    version_tag: str
    asset_path: str
    foundation_freeze_ready: bool
    writeback_rule: str
    foundation_backflow_targets: Tuple[str, ...]
    shared_foundation_reuse_points: Tuple[Visualization2DBackflowReusePoint, ...]
    required_reuse_kinds: Tuple[str, ...]
    workflow_relationships: Tuple[Visualization2DBackflowWorkflowRelationship, ...]
    integration_targets: Tuple[str, ...]
    shared_foundation_alignment: Mapping[str, str]
    external_bridge_policy: Visualization2DExternalBridgePolicy
    supporting_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DWorkflowRelationshipContract:
    workflow_id: str
    relationship_type: str
    frozen_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    reference_profile: str
    integration_targets: Tuple[str, ...]
    notes: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DReferenceRelationshipContract:
    reference_profile: str
    relationship_type: str
    allowed_scope: Tuple[str, ...]
    prohibited_scope: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DSharedFoundationRelationshipContract:
    foundation_id: str
    reused_contracts: Tuple[str, ...]
    prohibited_forks: Tuple[str, ...]
    rationale: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DRelationshipContracts:
    object_type: str
    version_tag: str
    stage: Visualization2DStage
    workflow_relationships: Tuple[Visualization2DWorkflowRelationshipContract, ...]
    reference_relationships: Tuple[Visualization2DReferenceRelationshipContract, ...]
    shared_foundation_relationships: Tuple[Visualization2DSharedFoundationRelationshipContract, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DDiagnosticTagRequirement:
    tag_id: str
    source: str
    applies_to: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DDiagnosticCode:
    code: str
    severity: DiagnosticSeverity
    trigger: str
    formal_response: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DDiagnosticContracts:
    object_type: str
    version_tag: str
    stage: Visualization2DStage
    required_diagnostic_tags: Tuple[Visualization2DDiagnosticTagRequirement, ...]
    diagnostic_codes: Tuple[Visualization2DDiagnosticCode, ...]
    error_model_rules: Tuple[str, ...]
    acceptance_sample_required_tags: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DAcceptanceGate:
    gate_id: str
    dimension: Visualization2DGateDimension
    metric_id: str
    comparator: str
    threshold: float
    unit: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DGateEvaluation:
    gate: Visualization2DAcceptanceGate
    measured_value: float
    passed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DAcceptanceReport:
    package_id: str
    evaluations: Tuple[Visualization2DGateEvaluation, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    passed: bool
    schema_version: int = HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
    asset_path: str = "visual_regression_gallery/acceptance_report"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("visualization_2d_acceptance_report", self.version_tag, self)


@dataclass(frozen=True)
class Visualization2DWorkflowBundle:
    workflow_id: str
    display_name: str
    sample_id: str
    scenario: str
    reference_profile: str
    result_object_package: Optional[Visualization2DResultObjectPackage]
    scene_cache_package: Optional[Visualization2DSceneCachePackage]
    acceptance_report: Optional[Visualization2DAcceptanceReport]
    integration_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
    asset_path: str = "visualization_result_object_pack/workflow_bundle"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("visualization_2d_workflow_bundle", self.version_tag, self)


@dataclass(frozen=True)
class Visualization2DRegressionSamplePack:
    pack_id: str
    sample_id: str
    scenario: str
    workflow_id: str
    reference_profile: str
    public: bool
    workflow_bundles: Tuple[Visualization2DWorkflowBundle, ...]
    result_object_package: Visualization2DResultObjectPackage
    scene_cache_package: Visualization2DSceneCachePackage
    acceptance_report: Visualization2DAcceptanceReport
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
    asset_path: str = "visual_regression_gallery/regression_sample_pack"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("visualization_2d_regression_sample_pack", self.version_tag, self)


@dataclass(frozen=True)
class Visualization2DTemplateAsset:
    template_id: str
    scenario: str
    workflow_id: str
    asset_path: str
    commitment: Visualization2DCommitmentLevel
    reference_profile: str
    public_example: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DFormalAssetPack:
    pack_id: str
    asset_path: str
    contained_assets: Tuple[str, ...]
    reuse_workflows: Tuple[str, ...]
    commitment: Visualization2DCommitmentLevel

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DStageDeliverable:
    deliverable_id: str
    category: str
    asset_path: str
    stage: Visualization2DStage
    commitment: Visualization2DCommitmentLevel
    audience: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DAcceptanceSample:
    sample_id: str
    stage: Visualization2DStage
    scenario: str
    workflow_id: str
    sample_builder_id: str
    asset_path: str
    render_strategy_id: str
    peak_render_time_ms: float
    regression_pass_rate: float
    expected_diagnostic_tags: Tuple[str, ...]
    commitment: Visualization2DCommitmentLevel
    public_example: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DExternalBridge:
    bridge_id: str
    upstream: str
    scope: str
    commitment: Visualization2DCommitmentLevel
    replacement_plan: str
    exit_condition: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DExternalBridgePlan:
    bridge_id: str
    active_bridge: str
    scope: Tuple[str, ...]
    replacement_stage: Visualization2DStage
    exit_conditions: Tuple[str, ...]
    commitment: Visualization2DCommitmentLevel
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DCapabilityCommitment:
    capability_id: str
    current_commitment: Visualization2DCommitmentLevel
    delivery_stage: Visualization2DStage
    promotion_stage: Optional[Visualization2DStage]
    workflow_scope: Tuple[str, ...]
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DWholeMachineCommitment:
    entry_id: str
    current_commitment: Visualization2DCommitmentLevel
    delivery_stage: Visualization2DStage
    integration_targets: Tuple[str, ...]
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DWholeMachineRoute:
    entry_id: str
    accepted_record_kinds: Tuple[str, ...]
    required_assets: Tuple[str, ...]
    required_contract_assets: Tuple[str, ...]
    default_preview_asset: Optional[str] = None
    required_diagnostic_tags: Tuple[str, ...] = ()

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DPreviewSurfaceContract:
    surface_id: str
    asset_path: str
    bridge_exit_conditions: Tuple[str, ...]
    required_contract_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DWorkspaceEntry:
    entry_id: str
    version_tag: str
    current_commitment: Visualization2DCommitmentLevel
    delivery_stage: Visualization2DStage
    integration_targets: Tuple[str, ...]
    workflow_bundle_assets: Tuple[str, ...]
    sample_pack_assets: Tuple[str, ...]
    public_sample_ids: Tuple[str, ...]
    governance_assets: Mapping[str, str]
    asset_manifest_asset: str
    workspace_record_asset: str
    foundation_packet_asset: str
    foundation_manifest_asset: str
    workspace_template_asset: str
    preview_surface: Visualization2DPreviewSurfaceContract
    whole_machine_commitment: Visualization2DWholeMachineCommitment
    whole_machine_routes: Tuple[Visualization2DWholeMachineRoute, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("visualization_2d_workspace_entry", self.version_tag, self)


@dataclass(frozen=True)
class Visualization2DWorkspaceSurfaceRecord:
    kind: str
    sample_id: str
    asset: str
    surface_id: Optional[str] = None

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DWorkspaceArchiveManifest:
    object_type: str
    packet: str
    stage: Visualization2DStage
    schema_version: int
    version_tag: str
    archive_manifest_asset: str
    public_only: bool
    workspace_surface_sample_id: Optional[str]
    archived_sample_ids: Tuple[str, ...]
    workspace_assets: Mapping[str, str]
    workflow_bundle_assets: Mapping[str, str]
    sample_pack_assets: Mapping[str, str]
    sample_archive_roots: Mapping[str, str]
    workspace_surface_assets: Mapping[str, str]
    metadata_assets: Mapping[str, str]
    governance_assets: Mapping[str, str]
    archive_entry_count: int

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DViewAssetLoadEntry:
    asset_id: str
    asset_group: str
    asset_path: str
    workspace_record_kind: str
    sample_id: Optional[str]
    surface_id: Optional[str]
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    version_tag: str = HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DViewAssetLoadPlan:
    plan_id: str
    stage: Visualization2DStage
    workspace_entry_id: str
    public_only: bool
    required_asset_ids: Tuple[str, ...]
    missing_required_asset_ids: Tuple[str, ...]
    load_entries: Tuple[Visualization2DViewAssetLoadEntry, ...]
    integration_targets: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    passed: bool
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
    asset_path: str = "data_ingress/visualization_2d_view_asset_load_plan"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("visualization_2d_view_asset_load_plan", self.version_tag, self)


Visualization2DWorkspaceArchiveAssetGroup = Literal[
    "workspace_assets",
    "workflow_bundle_assets",
    "sample_pack_assets",
    "sample_archive_roots",
    "workspace_surface_assets",
    "metadata_assets",
    "governance_assets",
]

_VIS2D_WORKSPACE_ARCHIVE_ASSET_GROUPS: Tuple[Visualization2DWorkspaceArchiveAssetGroup, ...] = (
    "workspace_assets",
    "workflow_bundle_assets",
    "sample_pack_assets",
    "sample_archive_roots",
    "workspace_surface_assets",
    "metadata_assets",
    "governance_assets",
)


@dataclass(frozen=True)
class Visualization2DFoundationPacket:
    packet: str
    stage: Visualization2DStage
    surface_packet: PythonSurfaceBackendPacket
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    formal_objects: Tuple[Visualization2DFormalObject, ...]
    formal_asset_packs: Tuple[Visualization2DFormalAssetPack, ...]
    workflows: Tuple[Visualization2DWorkflowContract, ...]
    acceptance_gates: Tuple[Visualization2DAcceptanceGate, ...]
    acceptance_samples: Tuple[Visualization2DAcceptanceSample, ...]
    template_assets: Tuple[Visualization2DTemplateAsset, ...]
    stage_deliverables: Tuple[Visualization2DStageDeliverable, ...]
    external_bridges: Tuple[Visualization2DExternalBridge, ...]
    bridge_plan: Visualization2DExternalBridgePlan
    asset_paths: Tuple[str, ...]
    runtime_alignment: Tuple[str, ...]
    shared_foundation_alignment: Mapping[str, str]
    integration_targets: Tuple[str, ...]
    reference_profiles: Tuple[str, ...]
    hardware_evaluation_lanes: Tuple[str, ...]
    foundation_backflow_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
    workspace_entry_id: str = "workspace_entry.visualization_2d_foundation"
    public_sample_ids: Tuple[str, ...] = ()
    stage_exit_criteria: Tuple[str, ...] = ()

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("visualization_2d_foundation_packet", HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG, self)


@dataclass(frozen=True)
class Visualization2DFoundationReadiness:
    packet: str
    current_stage: Visualization2DStage
    promotion_target: Visualization2DStage
    public_capability_count: int
    internal_validation_capability_count: int
    formal_object_count: int
    workflow_count: int
    stage_deliverable_count: int
    acceptance_sample_count: int
    public_sample_count: int
    whole_machine_route_count: int
    foundation_backflow_target_count: int
    shared_reuse_point_count: int
    public_capability_coverage_ratio: float
    internal_validation_coverage_ratio: float
    formal_object_coverage_ratio: float
    workflow_coverage_ratio: float
    stage_deliverable_coverage_ratio: float
    acceptance_sample_coverage_ratio: float
    public_sample_coverage_ratio: float
    whole_machine_route_coverage_ratio: float
    foundation_backflow_target_coverage_ratio: float
    shared_reuse_point_coverage_ratio: float
    bridge_exit_coverage_ratio: float
    shared_foundation_alignment_ratio: float
    reference_profile_coverage_ratio: float
    public_acceptance_pass_ratio: float
    acceptance_pass_ratio: float
    gate_statuses: Mapping[str, bool]
    blocking_items: Tuple[str, ...]
    promotion_ready: bool
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
    asset_path: str = "foundation_readiness/visualization_2d_foundation_readiness"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("visualization_2d_foundation_readiness", self.version_tag, self)


@dataclass(frozen=True)
class Visualization2DPhaseProgressionStep:
    stage: Visualization2DStage
    focus: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DFirstUsableReadinessReport:
    packet: str
    current_stage: Visualization2DStage
    target_stage: Visualization2DStage
    target_stage_focus: str
    status: str
    foundation_ready: bool
    acceptance_all_passed: bool
    public_capability_count: int
    internal_validation_capability_count: int
    deliverable_count: int
    external_bridge_count: int
    whole_machine_route_count: int
    integration_target_count: int
    reference_profile_count: int
    hardware_evaluation_lane_count: int
    pending_promotion_capability_ids: Tuple[str, ...]
    blocking_bridge_ids: Tuple[str, ...]
    missing_delivery_categories: Tuple[str, ...]
    blocking_reasons: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
    asset_path: str = "first_usable_readiness/visualization_2d_first_usable_readiness_report"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("visualization_2d_first_usable_readiness_report", self.version_tag, self)


@dataclass(frozen=True)
class Visualization2DTemplateValidationReport:
    package_id: str
    template_asset: str
    validated_template_ids: Tuple[str, ...]
    missing_fields: Mapping[str, Tuple[str, ...]]
    contract_mismatches: Mapping[str, Tuple[str, ...]]
    passed: bool
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
    asset_path: str = "validation/visualization_2d_template_validation_report"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("visualization_2d_template_validation_report", self.version_tag, self)


@dataclass(frozen=True)
class Visualization2DFoundationAssetValidationMissingAssets:
    manifest_assets: Tuple[str, ...]
    governance_assets: Tuple[str, ...]
    supporting_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DFoundationAssetValidationChecks:
    manifest_assets_registered: bool
    governance_assets_registered: bool
    supporting_assets_registered: bool
    public_capabilities_frozen: bool
    internal_validation_capabilities_frozen: bool
    acceptance_dimensions_frozen: bool
    public_samples_frozen: bool
    deliverable_categories_complete: bool
    bridge_governance_frozen: bool
    formal_objects_frozen: bool
    whole_machine_routes_frozen: bool
    preview_surface_routed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DFoundationAssetValidationSummary:
    version_tag: str
    stage: Visualization2DStage
    asset_count: int
    manifest_asset_count: int
    public_capability_ids: Tuple[str, ...]
    internal_validation_capability_ids: Tuple[str, ...]
    formal_object_ids: Tuple[str, ...]
    whole_machine_route_ids: Tuple[str, ...]
    public_sample_ids: Tuple[str, ...]
    internal_validation_sample_ids: Tuple[str, ...]
    acceptance_gate_dimensions: Tuple[str, ...]
    deliverable_categories: Tuple[str, ...]
    preview_surface_id: str
    preview_surface_asset: str
    missing_assets: Visualization2DFoundationAssetValidationMissingAssets
    checks: Visualization2DFoundationAssetValidationChecks
    passed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DFrozenAssetDriftEntry:
    asset_name: str
    expected_digest: str
    actual_digest: str
    missing_top_level_fields: Tuple[str, ...]
    unexpected_top_level_fields: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DFrozenAssetAlignmentReport:
    version_tag: str
    checked_assets: Tuple[str, ...]
    aligned_assets: Tuple[str, ...]
    missing_assets: Tuple[str, ...]
    unexpected_assets: Tuple[str, ...]
    drifted_assets: Tuple[Visualization2DFrozenAssetDriftEntry, ...]
    passed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DPerformanceBaselineProfile:
    profile_id: str
    sample_id: str
    scenario: str
    render_strategy_id: str
    peak_render_time_ms: float
    regression_pass_rate: float
    performance_gate: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DHardwareEvaluationLane:
    lane_id: str
    current_commitment: Visualization2DCommitmentLevel
    promotion_stage: Visualization2DStage
    benchmark_focus: str
    promotion_rule: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DPerformanceBaseline:
    object_type: str
    version_tag: str
    stage: Visualization2DStage
    baseline_profiles: Tuple[Visualization2DPerformanceBaselineProfile, ...]
    hardware_evaluation_lanes: Tuple[Visualization2DHardwareEvaluationLane, ...]
    mainline_promotion_policy: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DFoundationFreezeManifest:
    object_type: str
    packet: str
    stage: Visualization2DStage
    version_tag: str
    asset_files: Tuple[str, ...]
    formal_governance_assets: Mapping[str, str]
    public_capabilities: Tuple[str, ...]
    internal_validation_only_capabilities: Tuple[str, ...]
    formal_objects: Tuple[Visualization2DFormalObject, ...]
    formal_asset_packs: Tuple[Visualization2DFormalAssetPack, ...]
    workflows_served: Tuple[Visualization2DWorkflowContract, ...]
    template_assets: Tuple[Visualization2DTemplateAsset, ...]
    stage_deliverables: Tuple[Visualization2DStageDeliverable, ...]
    asset_paths: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    shared_foundation_alignment: Mapping[str, str]
    reference_profiles: Tuple[str, ...]
    workspace_entry_id: str
    backflow_contract_asset: str
    foundation_backflow_targets: Tuple[str, ...]
    public_sample_ids: Tuple[str, ...]
    stage_exit_criteria: Tuple[str, ...]
    hardware_evaluation_lanes: Tuple[str, ...]
    external_bridge_count: int

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DWorkspaceFormalObjectTemplate:
    template_id: str
    object_id: str
    asset_kind: str
    schema_version: int
    required_fields: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...] = ()
    integration_targets: Tuple[str, ...] = ()
    runtime_alignment: Tuple[str, ...] = ()
    entry_fields: Tuple[str, ...] = ()
    explanation_reference_profiles: Tuple[str, ...] = ()

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DWorkspacePackageTemplate:
    template_id: str
    asset_kind: str
    required_objects: Tuple[str, ...] = ()
    required_fields: Tuple[str, ...] = ()
    workspace_record_kind: Optional[str] = None
    runtime_alignment: Tuple[str, ...] = ()

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class Visualization2DWorkspaceTemplates:
    object_type: str
    version_tag: str
    workspace_entry_id: str
    foundation_assets: Mapping[str, str]
    formal_object_templates: Tuple[Visualization2DWorkspaceFormalObjectTemplate, ...]
    package_templates: Tuple[Visualization2DWorkspacePackageTemplate, ...]
    whole_machine_entries: Tuple[Visualization2DWholeMachineRoute, ...]
    preview_surface: Visualization2DPreviewSurfaceContract

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


def visualization_surface_packet() -> PythonSurfaceBackendPacket:
    return python_surface_backend_packet("visualization", _VIS2D_PUBLIC_OPERATIONS)


def _vis2d_stage(value: Optional[str]) -> Optional[Visualization2DStage]:
    if value is None:
        return None
    try:
        return Visualization2DStage(str(value))
    except ValueError:
        return None


def _vis2d_commitment(value: str) -> Visualization2DCommitmentLevel:
    try:
        return Visualization2DCommitmentLevel(str(value))
    except ValueError:
        return Visualization2DCommitmentLevel.INTERNAL_VALIDATION


def _vis2d_diagnostic_severity(value: Any) -> DiagnosticSeverity:
    try:
        return DiagnosticSeverity(str(value))
    except ValueError:
        return DiagnosticSeverity.WARNING


def _vis2d_coverage_ratio(covered: int, expected: int) -> float:
    if expected <= 0:
        return 1.0
    return float(covered / expected)


def _vis2d_str_tuple(values: Any) -> Tuple[str, ...]:
    return tuple(str(item) for item in values or ())


def _vis2d_str_mapping(value: Any) -> Dict[str, str]:
    if not isinstance(value, Mapping):
        return {}
    return {str(key): str(item) for key, item in value.items()}


def _vis2d_plain_mapping(value: Any) -> Dict[str, Any]:
    if not isinstance(value, Mapping):
        return {}
    return {str(key): _plain_value(item) for key, item in value.items()}


def _vis2d_formal_object_from_asset(item: Mapping[str, Any]) -> Visualization2DFormalObject:
    return Visualization2DFormalObject(
        object_id=str(item["object_id"]),
        display_name=str(item["display_name"]),
        asset_path=str(item["asset_path"]),
        commitment=_vis2d_commitment(str(item["commitment"])),
        required_by_workflows=_vis2d_str_tuple(item.get("required_by_workflows")),
        integration_targets=_vis2d_str_tuple(item.get("integration_targets")),
    )


def _vis2d_formal_asset_pack_from_asset(item: Mapping[str, Any]) -> Visualization2DFormalAssetPack:
    return Visualization2DFormalAssetPack(
        pack_id=str(item["pack_id"]),
        asset_path=str(item["asset_path"]),
        contained_assets=_vis2d_str_tuple(item.get("contained_assets")),
        reuse_workflows=_vis2d_str_tuple(item.get("reuse_workflows")),
        commitment=_vis2d_commitment(str(item["commitment"])),
    )


def _vis2d_workflow_contract_from_asset(item: Mapping[str, Any]) -> Visualization2DWorkflowContract:
    return Visualization2DWorkflowContract(
        workflow_id=str(item["workflow_id"]),
        display_name=str(item["display_name"]),
        required_objects=_vis2d_str_tuple(item.get("required_objects")),
        outputs=_vis2d_str_tuple(item.get("outputs")),
        commitment=_vis2d_commitment(str(item["commitment"])),
        reference_profile=str(item["reference_profile"]),
    )


def _vis2d_template_asset_from_asset(item: Mapping[str, Any]) -> Visualization2DTemplateAsset:
    return Visualization2DTemplateAsset(
        template_id=str(item["template_id"]),
        scenario=str(item["scenario"]),
        workflow_id=str(item["workflow_id"]),
        asset_path=str(item["asset_path"]),
        commitment=_vis2d_commitment(str(item["commitment"])),
        reference_profile=str(item["reference_profile"]),
        public_example=bool(item.get("public_example", False)),
    )


def _vis2d_stage_deliverable_from_asset(item: Mapping[str, Any]) -> Visualization2DStageDeliverable:
    return Visualization2DStageDeliverable(
        deliverable_id=str(item["deliverable_id"]),
        category=str(item["category"]),
        asset_path=str(item["asset_path"]),
        stage=_vis2d_stage(str(item["stage"])) or Visualization2DStage.FOUNDATION_FROZEN,
        commitment=_vis2d_commitment(str(item["commitment"])),
        audience=_vis2d_str_tuple(item.get("audience")),
    )


def _vis2d_workspace_formal_object_template_from_asset(
    item: Mapping[str, Any],
) -> Visualization2DWorkspaceFormalObjectTemplate:
    return Visualization2DWorkspaceFormalObjectTemplate(
        template_id=str(item["template_id"]),
        object_id=str(item["object_id"]),
        asset_kind=str(item["asset_kind"]),
        schema_version=int(item.get("schema_version", 0)),
        required_fields=_vis2d_str_tuple(item.get("required_fields")),
        diagnostic_tags=_vis2d_str_tuple(item.get("diagnostic_tags")),
        integration_targets=_vis2d_str_tuple(item.get("integration_targets")),
        runtime_alignment=_vis2d_str_tuple(item.get("runtime_alignment")),
        entry_fields=_vis2d_str_tuple(item.get("entry_fields")),
        explanation_reference_profiles=_vis2d_str_tuple(item.get("explanation_reference_profiles")),
    )


def _vis2d_workspace_package_template_from_asset(
    item: Mapping[str, Any],
) -> Visualization2DWorkspacePackageTemplate:
    return Visualization2DWorkspacePackageTemplate(
        template_id=str(item["template_id"]),
        asset_kind=str(item["asset_kind"]),
        required_objects=_vis2d_str_tuple(item.get("required_objects")),
        required_fields=_vis2d_str_tuple(item.get("required_fields")),
        workspace_record_kind=(
            str(item["workspace_record_kind"])
            if item.get("workspace_record_kind") is not None
            else None
        ),
        runtime_alignment=_vis2d_str_tuple(item.get("runtime_alignment")),
    )


def _vis2d_whole_machine_commitment_from_asset(
    item: Mapping[str, Any],
) -> Visualization2DWholeMachineCommitment:
    return Visualization2DWholeMachineCommitment(
        entry_id=str(item["entry_id"]),
        current_commitment=_vis2d_commitment(str(item["current_commitment"])),
        delivery_stage=_vis2d_stage(str(item["delivery_stage"])) or Visualization2DStage.FOUNDATION_FROZEN,
        integration_targets=_vis2d_str_tuple(item.get("integration_targets")),
        evidence_assets=_vis2d_str_tuple(item.get("evidence_assets")),
    )


def _vis2d_whole_machine_route_from_asset(
    item: Mapping[str, Any],
) -> Visualization2DWholeMachineRoute:
    return Visualization2DWholeMachineRoute(
        entry_id=str(item["entry_id"]),
        accepted_record_kinds=_vis2d_str_tuple(item.get("accepted_record_kinds")),
        required_assets=_vis2d_str_tuple(item.get("required_assets")),
        required_contract_assets=_vis2d_str_tuple(item.get("required_contract_assets")),
        default_preview_asset=(
            str(item["default_preview_asset"])
            if item.get("default_preview_asset") is not None
            else None
        ),
        required_diagnostic_tags=_vis2d_str_tuple(item.get("required_diagnostic_tags")),
    )


def _vis2d_preview_surface_contract_from_asset(
    item: Mapping[str, Any],
) -> Visualization2DPreviewSurfaceContract:
    return Visualization2DPreviewSurfaceContract(
        surface_id=str(item["surface_id"]),
        asset_path=str(item["asset_path"]),
        bridge_exit_conditions=_vis2d_str_tuple(item.get("bridge_exit_conditions")),
        required_contract_assets=_vis2d_str_tuple(item.get("required_contract_assets")),
    )


def _vis2d_performance_baseline_profile_from_asset(
    item: Mapping[str, Any],
) -> Visualization2DPerformanceBaselineProfile:
    return Visualization2DPerformanceBaselineProfile(
        profile_id=str(item["profile_id"]),
        sample_id=str(item["sample_id"]),
        scenario=str(item["scenario"]),
        render_strategy_id=str(item["render_strategy_id"]),
        peak_render_time_ms=float(item["peak_render_time_ms"]),
        regression_pass_rate=float(item["regression_pass_rate"]),
        performance_gate=str(item["performance_gate"]),
        evidence_assets=_vis2d_str_tuple(item.get("evidence_assets")),
    )


def _vis2d_hardware_evaluation_lane_from_asset(
    item: Mapping[str, Any],
) -> Visualization2DHardwareEvaluationLane:
    return Visualization2DHardwareEvaluationLane(
        lane_id=str(item["lane_id"]),
        current_commitment=_vis2d_commitment(str(item["current_commitment"])),
        promotion_stage=(
            _vis2d_stage(str(item.get("promotion_stage")))
            or Visualization2DStage.PERFORMANCE_CLOSURE
        ),
        benchmark_focus=str(item["benchmark_focus"]),
        promotion_rule=str(item["promotion_rule"]),
    )


def _vis2d_backflow_reuse_point_from_asset(
    item: Mapping[str, Any],
) -> Visualization2DBackflowReusePoint:
    return Visualization2DBackflowReusePoint(
        reuse_id=str(item["reuse_id"]),
        foundation_owner=str(item["foundation_owner"]),
        foundation_asset=str(item["foundation_asset"]),
        reuse_kind=str(item["reuse_kind"]),
        purpose=str(item["purpose"]),
        required_objects=_vis2d_str_tuple(item.get("required_objects")),
        workflow_lanes=_vis2d_str_tuple(item.get("workflow_lanes")),
        diagnostic_tags=_vis2d_str_tuple(item.get("diagnostic_tags")),
        writeback_target=str(item["writeback_target"]),
        commitment=_vis2d_commitment(str(item["commitment"])),
    )


def _vis2d_backflow_workflow_relationship_from_asset(
    item: Mapping[str, Any],
) -> Visualization2DBackflowWorkflowRelationship:
    return Visualization2DBackflowWorkflowRelationship(
        workflow_id=str(item["workflow_id"]),
        required_objects=_vis2d_str_tuple(item.get("required_objects")),
        outputs=_vis2d_str_tuple(item.get("outputs")),
    )


def _vis2d_external_bridge_policy_from_asset(
    item: Any,
) -> Visualization2DExternalBridgePolicy:
    if not isinstance(item, Mapping):
        return Visualization2DExternalBridgePolicy(
            temporary_bridge_scope="",
            replacement_plan="",
            exit_condition="",
        )
    return Visualization2DExternalBridgePolicy(
        temporary_bridge_scope=str(item.get("temporary_bridge_scope", "")),
        replacement_plan=str(item.get("replacement_plan", "")),
        exit_condition=str(item.get("exit_condition", "")),
    )


def _vis2d_foundation_asset_validation_missing_assets_from_payload(
    payload: Any,
) -> Visualization2DFoundationAssetValidationMissingAssets:
    if not isinstance(payload, Mapping):
        return Visualization2DFoundationAssetValidationMissingAssets(
            manifest_assets=(),
            governance_assets=(),
            supporting_assets=(),
        )
    return Visualization2DFoundationAssetValidationMissingAssets(
        manifest_assets=_vis2d_str_tuple(payload.get("manifest_assets")),
        governance_assets=_vis2d_str_tuple(payload.get("governance_assets")),
        supporting_assets=_vis2d_str_tuple(payload.get("supporting_assets")),
    )


def _vis2d_foundation_asset_validation_checks_from_payload(
    payload: Any,
) -> Visualization2DFoundationAssetValidationChecks:
    if not isinstance(payload, Mapping):
        return Visualization2DFoundationAssetValidationChecks(
            manifest_assets_registered=False,
            governance_assets_registered=False,
            supporting_assets_registered=False,
            public_capabilities_frozen=False,
            internal_validation_capabilities_frozen=False,
            acceptance_dimensions_frozen=False,
            public_samples_frozen=False,
            deliverable_categories_complete=False,
            bridge_governance_frozen=False,
            formal_objects_frozen=False,
            whole_machine_routes_frozen=False,
            preview_surface_routed=False,
        )
    return Visualization2DFoundationAssetValidationChecks(
        manifest_assets_registered=bool(payload.get("manifest_assets_registered", False)),
        governance_assets_registered=bool(payload.get("governance_assets_registered", False)),
        supporting_assets_registered=bool(payload.get("supporting_assets_registered", False)),
        public_capabilities_frozen=bool(payload.get("public_capabilities_frozen", False)),
        internal_validation_capabilities_frozen=bool(
            payload.get("internal_validation_capabilities_frozen", False)
        ),
        acceptance_dimensions_frozen=bool(payload.get("acceptance_dimensions_frozen", False)),
        public_samples_frozen=bool(payload.get("public_samples_frozen", False)),
        deliverable_categories_complete=bool(payload.get("deliverable_categories_complete", False)),
        bridge_governance_frozen=bool(payload.get("bridge_governance_frozen", False)),
        formal_objects_frozen=bool(payload.get("formal_objects_frozen", False)),
        whole_machine_routes_frozen=bool(payload.get("whole_machine_routes_frozen", False)),
        preview_surface_routed=bool(payload.get("preview_surface_routed", False)),
    )


def _vis2d_frozen_asset_drift_entry_from_payload(
    payload: Any,
) -> Visualization2DFrozenAssetDriftEntry:
    if not isinstance(payload, Mapping):
        return Visualization2DFrozenAssetDriftEntry(
            asset_name="",
            expected_digest="",
            actual_digest="",
            missing_top_level_fields=(),
            unexpected_top_level_fields=(),
        )
    return Visualization2DFrozenAssetDriftEntry(
        asset_name=str(payload.get("asset_name", "")),
        expected_digest=str(payload.get("expected_digest", "")),
        actual_digest=str(payload.get("actual_digest", "")),
        missing_top_level_fields=_vis2d_str_tuple(payload.get("missing_top_level_fields")),
        unexpected_top_level_fields=_vis2d_str_tuple(payload.get("unexpected_top_level_fields")),
    )


@lru_cache(maxsize=1)
def hala_visualization_2d_foundation_asset_validation_summary_contract(
) -> Visualization2DFoundationAssetValidationSummary:
    from hala.visualization.visualization_assets import (
        hala_visualization_2d_foundation_asset_validation_summary,
    )

    payload = hala_visualization_2d_foundation_asset_validation_summary()
    if not isinstance(payload, Mapping):
        raise TypeError("visualization foundation asset validation summary must be a mapping")
    return Visualization2DFoundationAssetValidationSummary(
        version_tag=str(payload.get("version_tag", HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG)),
        stage=_vis2d_stage(payload.get("stage")) or Visualization2DStage.FOUNDATION_FROZEN,
        asset_count=int(payload.get("asset_count", 0)),
        manifest_asset_count=int(payload.get("manifest_asset_count", 0)),
        public_capability_ids=_vis2d_str_tuple(payload.get("public_capability_ids")),
        internal_validation_capability_ids=_vis2d_str_tuple(
            payload.get("internal_validation_capability_ids")
        ),
        formal_object_ids=_vis2d_str_tuple(payload.get("formal_object_ids")),
        whole_machine_route_ids=_vis2d_str_tuple(payload.get("whole_machine_route_ids")),
        public_sample_ids=_vis2d_str_tuple(payload.get("public_sample_ids")),
        internal_validation_sample_ids=_vis2d_str_tuple(
            payload.get("internal_validation_sample_ids")
        ),
        acceptance_gate_dimensions=_vis2d_str_tuple(payload.get("acceptance_gate_dimensions")),
        deliverable_categories=_vis2d_str_tuple(payload.get("deliverable_categories")),
        preview_surface_id=str(payload.get("preview_surface_id", "")),
        preview_surface_asset=str(payload.get("preview_surface_asset", "")),
        missing_assets=_vis2d_foundation_asset_validation_missing_assets_from_payload(
            payload.get("missing_assets")
        ),
        checks=_vis2d_foundation_asset_validation_checks_from_payload(payload.get("checks")),
        passed=bool(payload.get("passed", False)),
    )


@lru_cache(maxsize=1)
def hala_visualization_2d_frozen_asset_alignment_report_contract(
) -> Visualization2DFrozenAssetAlignmentReport:
    from hala.visualization.visualization_assets import hala_visualization_2d_frozen_asset_alignment_report

    payload = hala_visualization_2d_frozen_asset_alignment_report()
    if not isinstance(payload, Mapping):
        raise TypeError("visualization frozen asset alignment report must be a mapping")
    return Visualization2DFrozenAssetAlignmentReport(
        version_tag=str(payload.get("version_tag", HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG)),
        checked_assets=_vis2d_str_tuple(payload.get("checked_assets")),
        aligned_assets=_vis2d_str_tuple(payload.get("aligned_assets")),
        missing_assets=_vis2d_str_tuple(payload.get("missing_assets")),
        unexpected_assets=_vis2d_str_tuple(payload.get("unexpected_assets")),
        drifted_assets=tuple(
            _vis2d_frozen_asset_drift_entry_from_payload(item)
            for item in payload.get("drifted_assets", ())
        ),
        passed=bool(payload.get("passed", False)),
    )


def hala_visualization_2d_capability_commitments() -> Tuple[Visualization2DCapabilityCommitment, ...]:
    from hala.visualization.visualization_assets import hala_visualization_2d_asset

    payload = hala_visualization_2d_asset("visualization_2d_capability_commitments")
    commitments = []
    for item in payload.get("capability_commitments", ()):
        commitments.append(
            Visualization2DCapabilityCommitment(
                capability_id=str(item["capability_id"]),
                current_commitment=_vis2d_commitment(str(item["current_commitment"])),
                delivery_stage=_vis2d_stage(str(item["delivery_stage"])) or Visualization2DStage.FOUNDATION_FROZEN,
                promotion_stage=_vis2d_stage(item.get("promotion_stage")),
                workflow_scope=tuple(str(name) for name in item.get("workflow_scope", ())),
                evidence_assets=tuple(str(name) for name in item.get("evidence_assets", ())),
            )
        )
    return tuple(commitments)


@lru_cache(maxsize=1)
def hala_visualization_2d_backflow_contract() -> Visualization2DBackflowContract:
    from hala.visualization.visualization_assets import hala_visualization_2d_asset

    payload = hala_visualization_2d_asset("visualization_2d_backflow_contract")
    if not isinstance(payload, Mapping):
        raise TypeError("visualization backflow contract must be a mapping")
    return Visualization2DBackflowContract(
        object_type=str(payload.get("object_type", "hala.visualization_2d_backflow_contract")),
        packet=str(payload.get("packet", HALA_VISUALIZATION_2D_FOUNDATION_PACKET)),
        topic=str(payload.get("topic", "two_d_scientific_plotting")),
        workflow_stage=(
            _vis2d_stage(str(payload.get("workflow_stage")))
            or Visualization2DStage.FOUNDATION_FROZEN
        ),
        version_tag=str(payload.get("version_tag", HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG)),
        asset_path=str(payload.get("asset_path", "visualization_2d_backflow_contract")),
        foundation_freeze_ready=bool(payload.get("foundation_freeze_ready", False)),
        writeback_rule=str(payload.get("writeback_rule", "")),
        foundation_backflow_targets=_vis2d_str_tuple(payload.get("foundation_backflow_targets")),
        shared_foundation_reuse_points=tuple(
            _vis2d_backflow_reuse_point_from_asset(item)
            for item in payload.get("shared_foundation_reuse_points", ())
            if isinstance(item, Mapping)
        ),
        required_reuse_kinds=_vis2d_str_tuple(payload.get("required_reuse_kinds")),
        workflow_relationships=tuple(
            _vis2d_backflow_workflow_relationship_from_asset(item)
            for item in payload.get("workflow_relationships", ())
            if isinstance(item, Mapping)
        ),
        integration_targets=_vis2d_str_tuple(payload.get("integration_targets")),
        shared_foundation_alignment=_vis2d_str_mapping(payload.get("shared_foundation_alignment")),
        external_bridge_policy=_vis2d_external_bridge_policy_from_asset(
            payload.get("external_bridge_policy")
        ),
        supporting_assets=_vis2d_str_tuple(payload.get("supporting_assets")),
    )


def hala_visualization_2d_foundation_backflow_targets() -> Tuple[str, ...]:
    payload = hala_visualization_2d_backflow_contract()
    configured = payload.foundation_backflow_targets
    if configured:
        return configured
    return _VIS2D_FOUNDATION_BACKFLOW_TARGETS


@lru_cache(maxsize=1)
def hala_visualization_2d_whole_machine_commitment() -> Visualization2DWholeMachineCommitment:
    from hala.visualization.visualization_assets import hala_visualization_2d_asset

    payload = hala_visualization_2d_asset("visualization_2d_capability_commitments")
    if not isinstance(payload, Mapping):
        raise TypeError("visualization capability commitments must be a mapping")
    item = payload.get("whole_machine_entry")
    if not isinstance(item, Mapping):
        raise KeyError("visualization capability commitments missing whole_machine_entry")
    return _vis2d_whole_machine_commitment_from_asset(item)


@lru_cache(maxsize=1)
def hala_visualization_2d_whole_machine_routes() -> Tuple[Visualization2DWholeMachineRoute, ...]:
    from hala.visualization.visualization_assets import hala_visualization_2d_asset

    payload = hala_visualization_2d_asset("visualization_2d_workspace_templates")
    if not isinstance(payload, Mapping):
        raise TypeError("visualization workspace templates must be a mapping")
    return tuple(
        _vis2d_whole_machine_route_from_asset(item)
        for item in payload.get("whole_machine_entries", ())
        if isinstance(item, Mapping)
    )


@lru_cache(maxsize=1)
def hala_visualization_2d_preview_surface_contract() -> Visualization2DPreviewSurfaceContract:
    from hala.visualization.visualization_assets import hala_visualization_2d_asset

    payload = hala_visualization_2d_asset("visualization_2d_workspace_templates")
    if not isinstance(payload, Mapping):
        raise TypeError("visualization workspace templates must be a mapping")
    preview = payload.get("preview_surface")
    if not isinstance(preview, Mapping):
        raise KeyError("visualization workspace templates missing preview_surface")
    return _vis2d_preview_surface_contract_from_asset(preview)


def hala_visualization_2d_public_sample_ids() -> Tuple[str, ...]:
    from hala.visualization.visualization_assets import hala_visualization_2d_asset

    manifest = hala_visualization_2d_asset("visualization_2d_foundation_freeze_manifest")
    declared = tuple(str(name) for name in manifest.get("public_sample_ids", ()))
    if declared:
        return declared
    return tuple(sample.sample_id for sample in hala_visualization_2d_acceptance_samples(public_only=True))


def hala_visualization_2d_stage_exit_criteria() -> Tuple[str, ...]:
    from hala.visualization.visualization_assets import hala_visualization_2d_asset

    manifest = hala_visualization_2d_asset("visualization_2d_foundation_freeze_manifest")
    return tuple(str(name) for name in manifest.get("stage_exit_criteria", ()))


@lru_cache(maxsize=1)
def hala_visualization_2d_performance_baseline() -> Visualization2DPerformanceBaseline:
    from hala.visualization.visualization_assets import hala_visualization_2d_asset

    payload = hala_visualization_2d_asset("visualization_2d_performance_baseline")
    if not isinstance(payload, Mapping):
        raise TypeError("visualization performance baseline must be a mapping")

    baseline_profiles = tuple(
        _vis2d_performance_baseline_profile_from_asset(item)
        for item in payload.get("baseline_profiles", ())
    )
    hardware_evaluation_lanes = tuple(
        _vis2d_hardware_evaluation_lane_from_asset(item)
        for item in payload.get("hardware_evaluation_lanes", ())
    )

    return Visualization2DPerformanceBaseline(
        object_type=str(payload.get("object_type", "hala.visualization_2d_performance_baseline")),
        version_tag=str(payload.get("version_tag", HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG)),
        stage=_vis2d_stage(str(payload.get("stage"))) or Visualization2DStage.FOUNDATION_FROZEN,
        baseline_profiles=baseline_profiles,
        hardware_evaluation_lanes=hardware_evaluation_lanes,
        mainline_promotion_policy=_vis2d_str_tuple(payload.get("mainline_promotion_policy")),
    )


@lru_cache(maxsize=1)
def hala_visualization_2d_foundation_freeze_manifest() -> Visualization2DFoundationFreezeManifest:
    from hala.visualization.visualization_assets import (
        hala_visualization_2d_asset,
        hala_visualization_2d_asset_names,
    )

    payload = hala_visualization_2d_asset("visualization_2d_foundation_freeze_manifest")
    if not isinstance(payload, Mapping):
        raise TypeError("visualization foundation freeze manifest must be a mapping")

    formal_objects = tuple(
        _vis2d_formal_object_from_asset(item)
        for item in payload.get("formal_objects", ())
    ) or hala_visualization_2d_formal_objects()
    formal_asset_packs = tuple(
        _vis2d_formal_asset_pack_from_asset(item)
        for item in payload.get("formal_asset_packs", ())
    ) or hala_visualization_2d_formal_asset_packs()
    workflows_served = tuple(
        _vis2d_workflow_contract_from_asset(item)
        for item in payload.get("workflows_served", ())
    ) or hala_visualization_2d_workflow_contracts()
    template_assets = tuple(
        _vis2d_template_asset_from_asset(item)
        for item in payload.get("template_assets", ())
    ) or hala_visualization_2d_template_assets()
    stage_deliverables = tuple(
        _vis2d_stage_deliverable_from_asset(item)
        for item in payload.get("stage_deliverables", ())
    ) or hala_visualization_2d_stage_deliverables()

    return Visualization2DFoundationFreezeManifest(
        object_type=str(
            payload.get("object_type", "hala.visualization_2d_foundation_freeze_manifest")
        ),
        packet=str(payload.get("packet", HALA_VISUALIZATION_2D_FOUNDATION_PACKET)),
        stage=_vis2d_stage(str(payload.get("stage"))) or Visualization2DStage.FOUNDATION_FROZEN,
        version_tag=str(payload.get("version_tag", HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG)),
        asset_files=_vis2d_str_tuple(payload.get("asset_files")) or hala_visualization_2d_asset_names(),
        formal_governance_assets=_vis2d_str_mapping(payload.get("formal_governance_assets")),
        public_capabilities=_vis2d_str_tuple(payload.get("public_capabilities")) or _VIS2D_PUBLIC_CAPABILITIES,
        internal_validation_only_capabilities=(
            _vis2d_str_tuple(payload.get("internal_validation_only_capabilities"))
            or _VIS2D_INTERNAL_VALIDATION_CAPABILITIES
        ),
        formal_objects=formal_objects,
        formal_asset_packs=formal_asset_packs,
        workflows_served=workflows_served,
        template_assets=template_assets,
        stage_deliverables=stage_deliverables,
        asset_paths=_vis2d_str_tuple(payload.get("asset_paths")) or _VIS2D_ASSET_PATHS,
        integration_targets=_vis2d_str_tuple(payload.get("integration_targets")) or _VIS2D_INTEGRATION_TARGETS,
        shared_foundation_alignment=(
            _vis2d_str_mapping(payload.get("shared_foundation_alignment"))
            or dict(_VIS2D_SHARED_FOUNDATION_ALIGNMENT)
        ),
        reference_profiles=_vis2d_str_tuple(payload.get("reference_profiles")) or _VIS2D_REFERENCE_PROFILES,
        workspace_entry_id=str(
            payload.get("workspace_entry_id", "workspace_entry.visualization_2d_foundation")
        ),
        backflow_contract_asset=str(
            payload.get("backflow_contract_asset", "visualization_2d_backflow_contract")
        ),
        foundation_backflow_targets=(
            _vis2d_str_tuple(payload.get("foundation_backflow_targets"))
            or hala_visualization_2d_foundation_backflow_targets()
        ),
        public_sample_ids=(
            _vis2d_str_tuple(payload.get("public_sample_ids"))
            or hala_visualization_2d_public_sample_ids()
        ),
        stage_exit_criteria=(
            _vis2d_str_tuple(payload.get("stage_exit_criteria"))
            or hala_visualization_2d_stage_exit_criteria()
        ),
        hardware_evaluation_lanes=(
            _vis2d_str_tuple(payload.get("hardware_evaluation_lanes"))
            or _VIS2D_HARDWARE_EVALUATION_LANES
        ),
        external_bridge_count=len(tuple(payload.get("external_bridges", ()))),
    )


@lru_cache(maxsize=1)
def hala_visualization_2d_workspace_templates() -> Visualization2DWorkspaceTemplates:
    from hala.visualization.visualization_assets import hala_visualization_2d_asset

    payload = hala_visualization_2d_asset("visualization_2d_workspace_templates")
    if not isinstance(payload, Mapping):
        raise TypeError("visualization workspace templates must be a mapping")

    formal_object_templates = tuple(
        _vis2d_workspace_formal_object_template_from_asset(item)
        for item in payload.get("formal_object_templates", ())
    )
    package_templates = tuple(
        _vis2d_workspace_package_template_from_asset(item)
        for item in payload.get("package_templates", ())
    )

    return Visualization2DWorkspaceTemplates(
        object_type=str(payload.get("object_type", "hala.visualization_2d_workspace_templates")),
        version_tag=str(payload.get("version_tag", HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG)),
        workspace_entry_id=str(
            payload.get("workspace_entry_id", "workspace_entry.visualization_2d_foundation")
        ),
        foundation_assets=_vis2d_str_mapping(payload.get("foundation_assets")),
        formal_object_templates=formal_object_templates,
        package_templates=package_templates,
        whole_machine_entries=hala_visualization_2d_whole_machine_routes(),
        preview_surface=hala_visualization_2d_preview_surface_contract(),
    )


def hala_visualization_2d_workspace_formal_object_template(
    object_id: str,
) -> Visualization2DWorkspaceFormalObjectTemplate:
    templates = hala_visualization_2d_workspace_templates()
    for item in templates.formal_object_templates:
        if item.object_id == object_id:
            return item
    raise KeyError(f"visualization workspace templates missing formal object template: {object_id}")


def hala_visualization_2d_workspace_package_template(
    template_id: Optional[str] = None,
    *,
    workspace_record_kind: Optional[str] = None,
) -> Visualization2DWorkspacePackageTemplate:
    if (template_id is None) == (workspace_record_kind is None):
        raise ValueError("template_id or workspace_record_kind must be provided")

    templates = hala_visualization_2d_workspace_templates()
    for item in templates.package_templates:
        if template_id is not None and item.template_id == template_id:
            return item
        if workspace_record_kind is not None and item.workspace_record_kind == workspace_record_kind:
            return item

    if template_id is not None:
        raise KeyError(f"visualization workspace templates missing package template: {template_id}")
    raise KeyError(
        "visualization workspace templates missing package template for workspace record kind: "
        f"{workspace_record_kind}"
    )


def hala_visualization_2d_whole_machine_route(entry_id: str) -> Visualization2DWholeMachineRoute:
    templates = hala_visualization_2d_workspace_templates()
    for item in templates.whole_machine_entries:
        if item.entry_id == entry_id:
            return item
    raise KeyError(f"visualization workspace templates missing whole-machine route: {entry_id}")


def hala_visualization_2d_workspace_entry(
    *,
    public_only: bool = False,
) -> Visualization2DWorkspaceEntry:
    whole_machine = hala_visualization_2d_whole_machine_commitment()
    workspace_templates = hala_visualization_2d_workspace_templates()
    preview_surface = workspace_templates.preview_surface
    workflow_bundle_names = hala_visualization_2d_workflow_bundle_names(public_only=public_only)
    sample_pack_assets = tuple(f"sample_packs/{sample_id}.json" for sample_id in workflow_bundle_names)
    governance_assets = {
        "acceptance_gates": "assets/visualization_2d_acceptance_gates.json",
        "acceptance_samples": "assets/visualization_2d_acceptance_samples.json",
        "capability_commitments": "assets/visualization_2d_capability_commitments.json",
        "backflow_contract": "assets/visualization_2d_backflow_contract.json",
        "relationship_contracts": "assets/visualization_2d_relationship_contracts.json",
        "diagnostic_contracts": "assets/visualization_2d_diagnostic_contracts.json",
        "external_bridge_plan": "assets/visualization_2d_external_bridge_plan.json",
        "performance_baseline": "assets/visualization_2d_performance_baseline.json",
    }
    diagnostics = (
        DiagnosticRecord(
            code="HALA_VIS2D_WORKSPACE_ENTRY_READY",
            severity=DiagnosticSeverity.INFO,
            message="the frozen 2d scientific visualization workspace entry is ready for desktop shell, task scheduler, and project space routing",
            context={
                "entry_id": whole_machine.entry_id,
                "workflow_bundle_count": len(workflow_bundle_names),
                "sample_pack_count": len(sample_pack_assets),
                "public_only": bool(public_only),
            },
        ),
    )
    return Visualization2DWorkspaceEntry(
        entry_id=whole_machine.entry_id,
        version_tag=HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
        current_commitment=whole_machine.current_commitment,
        delivery_stage=whole_machine.delivery_stage,
        integration_targets=whole_machine.integration_targets,
        workflow_bundle_assets=tuple(f"workflow_bundles/{sample_id}.json" for sample_id in workflow_bundle_names),
        sample_pack_assets=sample_pack_assets,
        public_sample_ids=hala_visualization_2d_public_sample_ids(),
        governance_assets=governance_assets,
        asset_manifest_asset="asset_manifest.json",
        workspace_record_asset="workspace_records.json",
        foundation_packet_asset="foundation_packet.json",
        foundation_manifest_asset="foundation_manifest.json",
        workspace_template_asset="assets/visualization_2d_workspace_templates.json",
        preview_surface=preview_surface,
        whole_machine_commitment=whole_machine,
        whole_machine_routes=workspace_templates.whole_machine_entries,
        diagnostics=diagnostics,
    )


def hala_visualization_2d_series_binding(
    series_id: str,
    x: Any,
    y: Any,
    *,
    label: Optional[str] = None,
) -> Visualization2DSeriesBinding:
    np_mod = _require_numpy()
    x_array = _coerce_numeric_vector(x, name=f"{series_id}.x")
    y_array = _coerce_numeric_vector(y, name=f"{series_id}.y")
    if x_array.size != y_array.size:
        raise ValueError(f"{series_id} x/y length mismatch")

    x_descriptor = describe_dense(x_array, name=f"{series_id}.x")
    y_descriptor = describe_dense(y_array, name=f"{series_id}.y")
    diagnostics = list(x_descriptor.diagnostics)
    diagnostics.extend(y_descriptor.diagnostics)
    diagnostics.extend(_series_diagnostics(series_id, x_array, y_array))

    return Visualization2DSeriesBinding(
        series_id=series_id,
        label=label or series_id,
        x_descriptor=x_descriptor,
        y_descriptor=y_descriptor,
        x_values=_numeric_payload(x_array),
        y_values=_numeric_payload(y_array),
        point_count=int(x_array.size),
        observation_count=int(x_array.size + y_array.size),
        finite_observation_count=int(
            np_mod.count_nonzero(np_mod.isfinite(x_array)) +
            np_mod.count_nonzero(np_mod.isfinite(y_array))
        ),
        diagnostics=tuple(diagnostics),
    )


def hala_visualization_2d_chart_object(
    chart_id: str,
    display_name: str,
    chart_kind: Visualization2DPlotKind,
    series_bindings: Sequence[Visualization2DSeriesBinding],
    *,
    x_axis_id: str = "x_axis",
    y_axis_id: str = "y_axis",
) -> Visualization2DChartObject:
    series = tuple(series_bindings)
    if not series:
        raise ValueError("chart object requires at least one series binding")

    diagnostics = []
    for binding in series:
        diagnostics.extend(binding.diagnostics)

    return Visualization2DChartObject(
        chart_id=chart_id,
        display_name=display_name,
        chart_kind=chart_kind,
        series_bindings=series,
        x_axis_id=x_axis_id,
        y_axis_id=y_axis_id,
        integration_targets=_VIS2D_INTEGRATION_TARGETS,
        shared_runtime_alignment=_VIS2D_RUNTIME_ALIGNMENT,
        diagnostic_tags=_VIS2D_REQUIRED_DIAGNOSTIC_TAGS,
        diagnostics=tuple(diagnostics),
    )


def hala_visualization_2d_axis_config_table(
    axis_table_id: str,
    *,
    x_label: str,
    y_label: str,
    x_scale: Visualization2DAxisScale = Visualization2DAxisScale.LINEAR,
    y_scale: Visualization2DAxisScale = Visualization2DAxisScale.LINEAR,
    x_limits: Optional[Tuple[float, float]] = None,
    y_limits: Optional[Tuple[float, float]] = None,
    grid_enabled: bool = True,
    legend_enabled: bool = True,
    tick_count: int = 6,
    aspect_mode: str = "auto",
) -> Visualization2DAxisConfigTable:
    diagnostics = []
    if tick_count <= 0:
        raise ValueError("tick_count must be positive")
    if x_limits is not None and x_limits[0] > x_limits[1]:
        raise ValueError("x_limits must be ordered")
    if y_limits is not None and y_limits[0] > y_limits[1]:
        raise ValueError("y_limits must be ordered")
    if x_scale == Visualization2DAxisScale.LOG10 and x_limits is not None and x_limits[0] <= 0.0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_VIS2D_LOG_X_LIMITS_NONPOSITIVE",
                severity=DiagnosticSeverity.WARNING,
                message="x log-scale limits contain non-positive values",
                context={"x_limits": list(x_limits)},
            )
        )
    if y_scale == Visualization2DAxisScale.LOG10 and y_limits is not None and y_limits[0] <= 0.0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_VIS2D_LOG_Y_LIMITS_NONPOSITIVE",
                severity=DiagnosticSeverity.WARNING,
                message="y log-scale limits contain non-positive values",
                context={"y_limits": list(y_limits)},
            )
        )
    return Visualization2DAxisConfigTable(
        axis_table_id=axis_table_id,
        x_label=x_label,
        y_label=y_label,
        x_scale=x_scale,
        y_scale=y_scale,
        x_limits=x_limits,
        y_limits=y_limits,
        grid_enabled=grid_enabled,
        legend_enabled=legend_enabled,
        tick_count=int(tick_count),
        aspect_mode=aspect_mode,
        diagnostics=tuple(diagnostics),
    )


def hala_visualization_2d_style_entry(
    series_id: str,
    *,
    label: Optional[str] = None,
    color_hex: str = _VIS2D_DEFAULT_COLORS[0],
    line_style: Visualization2DLineStyle = Visualization2DLineStyle.SOLID,
    marker: str = "",
    line_width: float = 1.75,
    marker_size: float = 5.0,
    alpha: float = 1.0,
    z_index: int = 0,
) -> Visualization2DSeriesStyleEntry:
    return Visualization2DSeriesStyleEntry(
        series_id=series_id,
        label=label or series_id,
        color_hex=color_hex,
        line_style=line_style,
        marker=marker,
        line_width=float(line_width),
        marker_size=float(marker_size),
        alpha=float(alpha),
        z_index=int(z_index),
    )


def hala_visualization_2d_series_style_archive(
    archive_id: str,
    entries: Sequence[Visualization2DSeriesStyleEntry],
    *,
    palette_id: str = "hala.scientific.2d.default",
) -> Visualization2DSeriesStyleArchive:
    style_entries = tuple(entries)
    if not style_entries:
        raise ValueError("style archive requires at least one style entry")

    diagnostics = []
    if len({entry.series_id for entry in style_entries}) != len(style_entries):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_VIS2D_DUPLICATE_STYLE_SERIES_ID",
                severity=DiagnosticSeverity.WARNING,
                message="style archive contains duplicate series identifiers",
                context={"archive_id": archive_id},
            )
        )

    return Visualization2DSeriesStyleArchive(
        archive_id=archive_id,
        palette_id=palette_id,
        entries=style_entries,
        diagnostics=tuple(diagnostics),
    )


def hala_visualization_2d_result_description_card(
    result_id: str,
    *,
    title: str,
    summary: str,
    interpretation: str,
    scenario: str,
    evidence_assets: Sequence[str],
) -> Visualization2DResultDescriptionCard:
    diagnostics = []
    if not title.strip():
        raise ValueError("title must be non-empty")
    if not summary.strip():
        raise ValueError("summary must be non-empty")
    if not interpretation.strip():
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_VIS2D_RESULT_INTERPRETATION_EMPTY",
                severity=DiagnosticSeverity.WARNING,
                message="result description card is missing interpretation text",
                context={"result_id": result_id},
            )
        )

    return Visualization2DResultDescriptionCard(
        result_id=result_id,
        title=title,
        summary=summary,
        interpretation=interpretation,
        scenario=scenario,
        evidence_assets=tuple(evidence_assets),
        runtime_alignment=_VIS2D_RUNTIME_ALIGNMENT,
        diagnostics=tuple(diagnostics),
    )


def hala_visualization_2d_result_object_package(
    package_id: str,
    chart_object: Visualization2DChartObject,
    axis_config_table: Visualization2DAxisConfigTable,
    style_archive: Visualization2DSeriesStyleArchive,
    description_card: Visualization2DResultDescriptionCard,
) -> Visualization2DResultObjectPackage:
    style_ids = {entry.series_id for entry in style_archive.entries}
    chart_ids = {binding.series_id for binding in chart_object.series_bindings}
    diagnostics = []
    diagnostics.extend(chart_object.diagnostics)
    diagnostics.extend(axis_config_table.diagnostics)
    diagnostics.extend(style_archive.diagnostics)
    diagnostics.extend(description_card.diagnostics)

    if not chart_ids.issubset(style_ids):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_VIS2D_STYLE_ARCHIVE_INCOMPLETE",
                severity=DiagnosticSeverity.WARNING,
                message="style archive does not cover every chart series",
                context={
                    "missing_series_ids": sorted(chart_ids - style_ids),
                    "package_id": package_id,
                },
            )
        )

    return Visualization2DResultObjectPackage(
        package_id=package_id,
        chart_object=chart_object,
        axis_config_table=axis_config_table,
        style_archive=style_archive,
        description_card=description_card,
        workspace_targets=_VIS2D_INTEGRATION_TARGETS,
        diagnostics=tuple(diagnostics),
    )


def hala_visualization_2d_scene_cache_package(
    cache_id: str,
    source: Visualization2DResultObjectPackage | Visualization2DChartObject,
    *,
    render_strategy_id: str,
    allocator_group: str = "visualization_scene_cache",
    object_pool_name: str = "visualization_chart_object_pool",
    workspace_budget_bytes: int = 0,
) -> Visualization2DSceneCachePackage:
    diagnostics = []
    if workspace_budget_bytes < 0:
        raise ValueError("workspace_budget_bytes must be non-negative")
    if render_strategy_id.startswith("cuda") and workspace_budget_bytes == 0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_VIS2D_CUDA_STRATEGY_WITHOUT_WORKSPACE",
                severity=DiagnosticSeverity.WARNING,
                message="cuda render strategy declared without a workspace budget",
                context={"cache_id": cache_id},
            )
        )
    if isinstance(source, Visualization2DResultObjectPackage):
        chart_id = source.chart_object.chart_id
    elif isinstance(source, Visualization2DChartObject):
        chart_id = source.chart_id
    else:
        raise TypeError("source must be a Visualization2DResultObjectPackage or Visualization2DChartObject")
    return Visualization2DSceneCachePackage(
        cache_id=cache_id,
        chart_id=chart_id,
        render_strategy_id=render_strategy_id,
        allocator_group=allocator_group,
        object_pool_name=object_pool_name,
        workspace_budget_bytes=int(workspace_budget_bytes),
        integration_targets=_VIS2D_INTEGRATION_TARGETS,
        diagnostics=tuple(diagnostics),
    )


def hala_visualization_2d_formal_objects() -> Tuple[Visualization2DFormalObject, ...]:
    return (
        Visualization2DFormalObject(
            object_id="chart_object",
            display_name="Chart Object",
            asset_path="visualization_result_object_pack/chart_object",
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(
                "result_object_modeling_and_expression_boundary_confirmation",
                "data_ingress_and_view_asset_loading",
                "render_strategy_and_graphic_configuration",
            ),
            integration_targets=_VIS2D_INTEGRATION_TARGETS,
        ),
        Visualization2DFormalObject(
            object_id="axis_config_table",
            display_name="Axis Config Table",
            asset_path="render_scene_cache_pack/axis_config_table",
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(
                "data_ingress_and_view_asset_loading",
                "render_strategy_and_graphic_configuration",
            ),
            integration_targets=_VIS2D_INTEGRATION_TARGETS,
        ),
        Visualization2DFormalObject(
            object_id="series_style_archive",
            display_name="Series Style Archive",
            asset_path="render_scene_cache_pack/series_style_archive",
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=("render_strategy_and_graphic_configuration",),
            integration_targets=_VIS2D_INTEGRATION_TARGETS,
        ),
        Visualization2DFormalObject(
            object_id="result_description_card",
            display_name="Result Description Card",
            asset_path="visualization_result_object_pack/result_description_card",
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(
                "result_object_modeling_and_expression_boundary_confirmation",
                "render_strategy_and_graphic_configuration",
            ),
            integration_targets=_VIS2D_INTEGRATION_TARGETS,
        ),
    )


def hala_visualization_2d_formal_asset_packs() -> Tuple[Visualization2DFormalAssetPack, ...]:
    return (
        Visualization2DFormalAssetPack(
            pack_id="visualization_result_object_pack",
            asset_path="visualization_result_object_pack",
            contained_assets=(
                "visualization_result_object_pack/chart_object",
                "visualization_result_object_pack/result_description_card",
                "visualization_result_object_pack/plot_result_package",
            ),
            reuse_workflows=(
                "result_object_modeling_and_expression_boundary_confirmation",
                "render_strategy_and_graphic_configuration",
            ),
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
        ),
        Visualization2DFormalAssetPack(
            pack_id="render_scene_cache_pack",
            asset_path="render_scene_cache_pack",
            contained_assets=(
                "render_scene_cache_pack/axis_config_table",
                "render_scene_cache_pack/series_style_archive",
                "render_scene_cache_pack/plot_scene_cache",
            ),
            reuse_workflows=(
                "data_ingress_and_view_asset_loading",
                "render_strategy_and_graphic_configuration",
            ),
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
        ),
        Visualization2DFormalAssetPack(
            pack_id="visual_regression_gallery",
            asset_path="visual_regression_gallery",
            contained_assets=(
                "visual_regression_gallery/vis2d_teaching_sample",
                "visual_regression_gallery/vis3d_reproduction_slice_report",
                "visual_regression_gallery/baseline_gallery",
            ),
            reuse_workflows=(
                "data_ingress_and_view_asset_loading",
                "render_strategy_and_graphic_configuration",
            ),
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
        ),
    )


def hala_visualization_2d_workflow_contracts() -> Tuple[Visualization2DWorkflowContract, ...]:
    return (
        Visualization2DWorkflowContract(
            workflow_id="result_object_modeling_and_expression_boundary_confirmation",
            display_name="Result Object Modeling And Expression Boundary Confirmation",
            required_objects=("chart_object", "result_description_card"),
            outputs=("chart_object", "result_description_card"),
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="matlab_graphics_workflow_reference",
        ),
        Visualization2DWorkflowContract(
            workflow_id="data_ingress_and_view_asset_loading",
            display_name="Data Ingress And View Asset Loading",
            required_objects=("chart_object", "axis_config_table"),
            outputs=("chart_object", "axis_config_table", "scene_cache_package"),
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="matlab_graphics_workflow_reference",
        ),
        Visualization2DWorkflowContract(
            workflow_id="render_strategy_and_graphic_configuration",
            display_name="Render Strategy And Graphic Configuration",
            required_objects=(
                "chart_object",
                "axis_config_table",
                "series_style_archive",
                "result_description_card",
            ),
            outputs=("result_object_package", "scene_cache_package", "visual_regression_gallery"),
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="vtk_visual_result_interpretation_threshold",
        ),
    )


@lru_cache(maxsize=1)
def hala_visualization_2d_relationship_contracts() -> Visualization2DRelationshipContracts:
    from hala.visualization.visualization_assets import hala_visualization_2d_asset

    payload = hala_visualization_2d_asset("visualization_2d_relationship_contracts")
    return Visualization2DRelationshipContracts(
        object_type=str(payload.get("object_type", "hala.visualization_2d_relationship_contracts")),
        version_tag=str(payload.get("version_tag", HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG)),
        stage=_vis2d_stage(str(payload.get("stage"))) or Visualization2DStage.FOUNDATION_FROZEN,
        workflow_relationships=tuple(
            Visualization2DWorkflowRelationshipContract(
                workflow_id=str(item["workflow_id"]),
                relationship_type=str(item.get("relationship_type", "")),
                frozen_objects=tuple(str(name) for name in item.get("frozen_objects", ())),
                outputs=tuple(str(name) for name in item.get("outputs", ())),
                reference_profile=str(item.get("reference_profile", "")),
                integration_targets=tuple(str(name) for name in item.get("integration_targets", ())),
                notes=str(item.get("notes", "")),
            )
            for item in payload.get("workflow_relationships", ())
        ),
        reference_relationships=tuple(
            Visualization2DReferenceRelationshipContract(
                reference_profile=str(item["reference_profile"]),
                relationship_type=str(item.get("relationship_type", "")),
                allowed_scope=tuple(str(name) for name in item.get("allowed_scope", ())),
                prohibited_scope=tuple(str(name) for name in item.get("prohibited_scope", ())),
            )
            for item in payload.get("reference_relationships", ())
        ),
        shared_foundation_relationships=tuple(
            Visualization2DSharedFoundationRelationshipContract(
                foundation_id=str(item["foundation_id"]),
                reused_contracts=tuple(str(name) for name in item.get("reused_contracts", ())),
                prohibited_forks=tuple(str(name) for name in item.get("prohibited_forks", ())),
                rationale=str(item.get("rationale", "")),
            )
            for item in payload.get("shared_foundation_relationships", ())
        ),
    )


def hala_visualization_2d_diagnostic_contracts() -> Visualization2DDiagnosticContracts:
    from hala.visualization.visualization_assets import hala_visualization_2d_asset

    payload = hala_visualization_2d_asset("visualization_2d_diagnostic_contracts")
    if not isinstance(payload, Mapping):
        raise TypeError("visualization diagnostic contracts must be a mapping")

    return Visualization2DDiagnosticContracts(
        object_type=str(payload.get("object_type", "hala.visualization_2d_diagnostic_contracts")),
        version_tag=str(payload.get("version_tag", HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG)),
        stage=_vis2d_stage(str(payload.get("stage"))) or Visualization2DStage.FOUNDATION_FROZEN,
        required_diagnostic_tags=tuple(
            Visualization2DDiagnosticTagRequirement(
                tag_id=str(item["tag_id"]),
                source=str(item.get("source", "")),
                applies_to=_vis2d_str_tuple(item.get("applies_to")),
            )
            for item in payload.get("required_diagnostic_tags", ())
        ),
        diagnostic_codes=tuple(
            Visualization2DDiagnosticCode(
                code=str(item["code"]),
                severity=_vis2d_diagnostic_severity(item.get("severity")),
                trigger=str(item.get("trigger", "")),
                formal_response=str(item.get("formal_response", "")),
            )
            for item in payload.get("diagnostic_codes", ())
        ),
        error_model_rules=_vis2d_str_tuple(payload.get("error_model_rules")),
        acceptance_sample_required_tags=_vis2d_str_tuple(
            payload.get("acceptance_sample_required_tags")
        ),
    )


def hala_visualization_2d_acceptance_gates() -> Tuple[Visualization2DAcceptanceGate, ...]:
    return (
        Visualization2DAcceptanceGate(
            gate_id="vis2d_functional_completeness_gate",
            dimension=Visualization2DGateDimension.FUNCTIONAL_COMPLETENESS,
            metric_id="functional_completeness_ratio",
            comparator=">=",
            threshold=1.0,
            unit="ratio",
            evidence_assets=(
                "visualization_result_object_pack/plot_result_package",
                "visualization_2d_capability_commitments",
            ),
        ),
        Visualization2DAcceptanceGate(
            gate_id="vis2d_numerical_stability_gate",
            dimension=Visualization2DGateDimension.NUMERICAL_STABILITY,
            metric_id="finite_value_ratio",
            comparator=">=",
            threshold=0.999999,
            unit="ratio",
            evidence_assets=(
                "visualization_result_object_pack/chart_object",
                "visualization_2d_diagnostic_contracts",
            ),
        ),
        Visualization2DAcceptanceGate(
            gate_id="vis2d_performance_ceiling_gate",
            dimension=Visualization2DGateDimension.PERFORMANCE_CEILING,
            metric_id="peak_render_time_ms",
            comparator="<=",
            threshold=33.0,
            unit="ms",
            evidence_assets=(
                "render_scene_cache_pack/plot_scene_cache",
                "visualization_2d_performance_baseline",
            ),
        ),
    )


def hala_visualization_2d_stage_deliverables() -> Tuple[Visualization2DStageDeliverable, ...]:
    return (
        Visualization2DStageDeliverable(
            deliverable_id="foundation_function_contracts",
            category="function",
            asset_path="visualization_2d_capability_commitments",
            stage=Visualization2DStage.FOUNDATION_FROZEN,
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
            audience=("visualization_algorithm_engineer", "visualization_application_researcher"),
        ),
        Visualization2DStageDeliverable(
            deliverable_id="foundation_performance_baseline",
            category="performance",
            asset_path="visualization_2d_performance_baseline",
            stage=Visualization2DStage.FOUNDATION_FROZEN,
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
            audience=("visualization_algorithm_engineer",),
        ),
        Visualization2DStageDeliverable(
            deliverable_id="foundation_diagnostic_contracts",
            category="diagnostics",
            asset_path="visualization_2d_diagnostic_contracts",
            stage=Visualization2DStage.FOUNDATION_FROZEN,
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
            audience=("visualization_algorithm_engineer", "visualization_application_researcher"),
        ),
        Visualization2DStageDeliverable(
            deliverable_id="foundation_reference_documentation",
            category="documentation",
            asset_path="visualization_2d_relationship_contracts",
            stage=Visualization2DStage.FOUNDATION_FROZEN,
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
            audience=("visualization_algorithm_engineer", "visualization_application_researcher"),
        ),
        Visualization2DStageDeliverable(
            deliverable_id="foundation_backflow_contract",
            category="documentation",
            asset_path="visualization_2d_backflow_contract",
            stage=Visualization2DStage.FOUNDATION_FROZEN,
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
            audience=("visualization_algorithm_engineer", "visualization_application_researcher"),
        ),
        Visualization2DStageDeliverable(
            deliverable_id="foundation_template_assets",
            category="templates",
            asset_path="visualization_2d_workspace_templates",
            stage=Visualization2DStage.FOUNDATION_FROZEN,
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
            audience=("visualization_algorithm_engineer", "visualization_application_researcher"),
        ),
        Visualization2DStageDeliverable(
            deliverable_id="foundation_public_samples",
            category="public_samples",
            asset_path="visualization_2d_acceptance_samples",
            stage=Visualization2DStage.FOUNDATION_FROZEN,
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
            audience=("visualization_algorithm_engineer", "visualization_application_researcher"),
        ),
        Visualization2DStageDeliverable(
            deliverable_id="foundation_workspace_entry",
            category="integration",
            asset_path="workspace_entry.visualization_2d_foundation",
            stage=Visualization2DStage.FOUNDATION_FROZEN,
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
            audience=("visualization_algorithm_engineer", "visualization_application_researcher"),
        ),
    )


def hala_visualization_2d_template_assets() -> Tuple[Visualization2DTemplateAsset, ...]:
    return (
        Visualization2DTemplateAsset(
            template_id="vis2d_teaching_sample",
            scenario="two_d_scientific_plot_teaching_sample",
            workflow_id="render_strategy_and_graphic_configuration",
            asset_path="visual_regression_gallery/vis2d_teaching_sample",
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="matlab_graphics_workflow_reference",
            public_example=True,
        ),
        Visualization2DTemplateAsset(
            template_id="vis3d_reproduction_slice_report",
            scenario="three_d_visualization_research_reproduction_experiment",
            workflow_id="render_strategy_and_graphic_configuration",
            asset_path="visual_regression_gallery/vis3d_reproduction_slice_report",
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="vtk_visual_result_interpretation_threshold",
            public_example=True,
        ),
        Visualization2DTemplateAsset(
            template_id="visual_regression_baseline_gallery",
            scenario="visual_regression_and_sample_gallery",
            workflow_id="data_ingress_and_view_asset_loading",
            asset_path="visual_regression_gallery/baseline_gallery",
            commitment=Visualization2DCommitmentLevel.INTERNAL_VALIDATION,
            reference_profile="mathematica_notebook_visual_explanation_threshold",
            public_example=False,
        ),
    )


def hala_visualization_2d_external_bridges() -> Tuple[Visualization2DExternalBridge, ...]:
    return ()


def hala_visualization_2d_external_bridge_plan() -> Visualization2DExternalBridgePlan:
    from hala.visualization.visualization_assets import hala_visualization_2d_asset

    payload = hala_visualization_2d_asset("visualization_2d_external_bridge_plan")
    if not isinstance(payload, Mapping):
        raise TypeError("visualization external bridge plan must be a mapping")

    diagnostics = tuple(
        DiagnosticRecord(
            code=str(item.get("code", "")),
            severity=_vis2d_diagnostic_severity(item.get("severity")),
            message=str(item.get("message", "")),
            context=_vis2d_plain_mapping(item.get("context")),
        )
        for item in payload.get("diagnostics", ())
        if isinstance(item, Mapping)
    )
    return Visualization2DExternalBridgePlan(
        bridge_id=str(payload.get("bridge_id", "vis2d_native_preview_exit_archive")),
        active_bridge=str(payload.get("active_bridge", "native_workspace_preview_surface")),
        scope=_vis2d_str_tuple(payload.get("scope")) or ("native_archive_and_preview_surface",),
        replacement_stage=(
            _vis2d_stage(str(payload.get("replacement_stage")))
            or Visualization2DStage.FIRST_USABLE_CAPABILITY
        ),
        exit_conditions=_vis2d_str_tuple(payload.get("exit_conditions")),
        commitment=_vis2d_commitment(str(payload.get("commitment", "internal_validation"))),
        diagnostics=diagnostics,
    )


def hala_visualization_result_object_modeling_and_expression_boundary_confirmation(
    chart_id: str,
    display_name: str,
    chart_kind: Visualization2DPlotKind,
    series_bindings: Sequence[Visualization2DSeriesBinding],
    *,
    result_id: str,
    title: str,
    summary: str,
    interpretation: str,
    scenario: str,
    evidence_assets: Sequence[str],
    x_axis_id: str = "x_axis",
    y_axis_id: str = "y_axis",
) -> Tuple[Visualization2DChartObject, Visualization2DResultDescriptionCard]:
    chart_object = hala_visualization_2d_chart_object(
        chart_id,
        display_name,
        chart_kind,
        series_bindings,
        x_axis_id=x_axis_id,
        y_axis_id=y_axis_id,
    )
    description_card = hala_visualization_2d_result_description_card(
        result_id,
        title=title,
        summary=summary,
        interpretation=interpretation,
        scenario=scenario,
        evidence_assets=evidence_assets,
    )
    return chart_object, description_card


def hala_visualization_data_ingress_and_view_asset_loading(
    chart_object: Visualization2DChartObject,
    *,
    axis_table_id: str,
    x_label: str,
    y_label: str,
    x_scale: Visualization2DAxisScale = Visualization2DAxisScale.LINEAR,
    y_scale: Visualization2DAxisScale = Visualization2DAxisScale.LINEAR,
    x_limits: Optional[Tuple[float, float]] = None,
    y_limits: Optional[Tuple[float, float]] = None,
    grid_enabled: bool = True,
    legend_enabled: bool = True,
    tick_count: int = 6,
    aspect_mode: str = "auto",
    cache_id: Optional[str] = None,
    render_strategy_id: str = "cpu_reference",
    allocator_group: str = "visualization_scene_cache",
    object_pool_name: str = "visualization_chart_object_pool",
    workspace_budget_bytes: int = 0,
) -> Tuple[Visualization2DChartObject, Visualization2DAxisConfigTable, Visualization2DSceneCachePackage]:
    axis_config_table = hala_visualization_2d_axis_config_table(
        axis_table_id,
        x_label=x_label,
        y_label=y_label,
        x_scale=x_scale,
        y_scale=y_scale,
        x_limits=x_limits,
        y_limits=y_limits,
        grid_enabled=grid_enabled,
        legend_enabled=legend_enabled,
        tick_count=tick_count,
        aspect_mode=aspect_mode,
    )
    scene_cache_package = hala_visualization_2d_scene_cache_package(
        cache_id or f"{chart_object.chart_id}_scene_cache",
        chart_object,
        render_strategy_id=render_strategy_id,
        allocator_group=allocator_group,
        object_pool_name=object_pool_name,
        workspace_budget_bytes=workspace_budget_bytes,
    )
    return chart_object, axis_config_table, scene_cache_package


def hala_visualization_render_strategy_and_graphic_configuration(
    package_id: str,
    chart_object: Visualization2DChartObject,
    axis_config_table: Visualization2DAxisConfigTable,
    style_archive: Visualization2DSeriesStyleArchive,
    description_card: Visualization2DResultDescriptionCard,
    *,
    cache_id: Optional[str] = None,
    render_strategy_id: str = "cpu_reference",
    allocator_group: str = "visualization_scene_cache",
    object_pool_name: str = "visualization_chart_object_pool",
    workspace_budget_bytes: int = 0,
    peak_render_time_ms: float = 33.0,
    regression_pass_rate: float = 1.0,
) -> Tuple[Visualization2DResultObjectPackage, Visualization2DSceneCachePackage, Visualization2DAcceptanceReport]:
    package = hala_visualization_2d_result_object_package(
        package_id,
        chart_object,
        axis_config_table,
        style_archive,
        description_card,
    )
    scene_cache_package = hala_visualization_2d_scene_cache_package(
        cache_id or f"{package_id}_scene_cache",
        package,
        render_strategy_id=render_strategy_id,
        allocator_group=allocator_group,
        object_pool_name=object_pool_name,
        workspace_budget_bytes=workspace_budget_bytes,
    )
    acceptance_report = hala_visualization_2d_acceptance_report(
        package,
        peak_render_time_ms=peak_render_time_ms,
        regression_pass_rate=regression_pass_rate,
    )
    return package, scene_cache_package, acceptance_report


def _functional_completeness_ratio(package: Visualization2DResultObjectPackage, regression_pass_rate: float) -> float:
    object_score = 0.0
    object_score += 1.0 if package.chart_object.series_bindings else 0.0
    object_score += 1.0 if package.axis_config_table.tick_count > 0 else 0.0
    object_score += 1.0 if package.style_archive.entries else 0.0
    object_score += 1.0 if package.description_card.title.strip() else 0.0
    return float(min(object_score / 4.0, regression_pass_rate))


def _chart_finite_ratio(chart_object: Visualization2DChartObject) -> float:
    total = 0
    finite = 0
    for binding in chart_object.series_bindings:
        total += int(binding.observation_count)
        finite += int(binding.finite_observation_count)
    return 1.0 if total == 0 else float(finite / total)


def hala_visualization_2d_acceptance_report(
    package: Visualization2DResultObjectPackage,
    *,
    peak_render_time_ms: float,
    regression_pass_rate: float = 1.0,
) -> Visualization2DAcceptanceReport:
    functional_score = _functional_completeness_ratio(package, regression_pass_rate)
    finite_ratio = _chart_finite_ratio(package.chart_object)
    metrics = {
        "functional_completeness_ratio": functional_score,
        "finite_value_ratio": finite_ratio,
        "peak_render_time_ms": float(peak_render_time_ms),
    }

    evaluations = []
    diagnostics = []
    for gate in hala_visualization_2d_acceptance_gates():
        measured_value = float(metrics[gate.metric_id])
        if gate.comparator == ">=":
            passed = measured_value >= gate.threshold
        elif gate.comparator == "<=":
            passed = measured_value <= gate.threshold
        else:
            raise ValueError(f"unsupported comparator: {gate.comparator}")
        evaluations.append(
            Visualization2DGateEvaluation(
                gate=gate,
                measured_value=measured_value,
                passed=passed,
            )
        )
        if not passed:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_VIS2D_ACCEPTANCE_GATE_FAILED",
                    severity=DiagnosticSeverity.WARNING,
                    message=f"{gate.gate_id} failed",
                    context={
                        "metric_id": gate.metric_id,
                        "measured_value": measured_value,
                        "threshold": gate.threshold,
                    },
                )
            )

    return Visualization2DAcceptanceReport(
        package_id=package.package_id,
        evaluations=tuple(evaluations),
        diagnostics=tuple(diagnostics),
        passed=all(evaluation.passed for evaluation in evaluations),
    )


def _svg_escape(text: str) -> str:
    return html.escape(text, quote=True)


def _series_values_array(binding: Visualization2DSeriesBinding, axis: str) -> np.ndarray:
    np_mod = _require_numpy()
    raw_values = binding.x_values if axis == "x" else binding.y_values
    values = []
    for item in raw_values:
        if item == "nan":
            values.append(math.nan)
        elif item == "inf":
            values.append(math.inf)
        elif item == "-inf":
            values.append(-math.inf)
        else:
            values.append(float(item))
    return np_mod.asarray(values, dtype=np_mod.float64)


def _axis_transform_value(value: float, scale: Visualization2DAxisScale) -> Optional[float]:
    if not math.isfinite(value):
        return None
    if scale in (Visualization2DAxisScale.LINEAR, Visualization2DAxisScale.CATEGORY):
        return value
    if scale == Visualization2DAxisScale.LOG10:
        if value <= 0.0:
            return None
        return math.log10(value)
    if scale == Visualization2DAxisScale.SYMLOG:
        return math.copysign(math.log10(1.0 + abs(value)), value)
    return value


def _axis_inverse_transform(value: float, scale: Visualization2DAxisScale) -> float:
    if scale in (Visualization2DAxisScale.LINEAR, Visualization2DAxisScale.CATEGORY):
        return value
    if scale == Visualization2DAxisScale.LOG10:
        return 10.0 ** value
    if scale == Visualization2DAxisScale.SYMLOG:
        return math.copysign((10.0 ** abs(value)) - 1.0, value)
    return value


def _axis_projectable_values(values: np.ndarray, scale: Visualization2DAxisScale) -> np.ndarray:
    np_mod = _require_numpy()
    projected = []
    for item in np_mod.asarray(values, dtype=np_mod.float64):
        transformed = _axis_transform_value(float(item), scale)
        if transformed is not None and math.isfinite(transformed):
            projected.append(transformed)
    return np_mod.asarray(projected, dtype=np_mod.float64)


def _expanded_limits(values: np.ndarray) -> Tuple[float, float]:
    np_mod = _require_numpy()
    finite = values[np_mod.isfinite(values)]
    if finite.size == 0:
        return 0.0, 1.0
    minimum = float(np_mod.min(finite))
    maximum = float(np_mod.max(finite))
    if minimum == maximum:
        padding = 1.0 if minimum == 0.0 else abs(minimum) * 0.05
        return minimum - padding, maximum + padding
    padding = (maximum - minimum) * 0.05
    return minimum - padding, maximum + padding


def _resolved_axis_limits(
    package: Visualization2DResultObjectPackage,
    axis: str,
) -> Tuple[float, float]:
    np_mod = _require_numpy()
    if axis == "x":
        explicit_limits = package.axis_config_table.x_limits
        scale = package.axis_config_table.x_scale
    else:
        explicit_limits = package.axis_config_table.y_limits
        scale = package.axis_config_table.y_scale

    data_arrays = tuple(_series_values_array(binding, axis) for binding in package.chart_object.series_bindings)
    transformed_arrays = [array for array in (_axis_projectable_values(item, scale) for item in data_arrays) if array.size > 0]
    transformed_data = (
        np_mod.concatenate(transformed_arrays).astype(np_mod.float64, copy=False)
        if transformed_arrays
        else np_mod.asarray([], dtype=np_mod.float64)
    )

    if explicit_limits is not None:
        transformed_limits = []
        for value in explicit_limits:
            transformed = _axis_transform_value(float(value), scale)
            if transformed is None or not math.isfinite(transformed):
                transformed_limits = []
                break
            transformed_limits.append(transformed)
        if len(transformed_limits) == 2 and transformed_limits[0] < transformed_limits[1]:
            return float(transformed_limits[0]), float(transformed_limits[1])

    return _expanded_limits(transformed_data)


def _axis_tick_values(
    minimum: float,
    maximum: float,
    scale: Visualization2DAxisScale,
    tick_count: int,
) -> Tuple[Tuple[float, ...], Tuple[str, ...]]:
    if tick_count < 2:
        tick_count = 2
    if scale == Visualization2DAxisScale.LOG10:
        start = int(math.floor(minimum))
        end = int(math.ceil(maximum))
        ticks = tuple(float(value) for value in range(start, end + 1))
        labels = tuple(f"1e{int(value)}" for value in ticks)
        return ticks, labels
    ticks = tuple(
        minimum + ((maximum - minimum) * index / float(tick_count - 1))
        for index in range(tick_count)
    )
    labels = tuple(f"{_axis_inverse_transform(value, scale):.3g}" for value in ticks)
    return ticks, labels


def _svg_dasharray(style: Visualization2DLineStyle) -> str:
    if style == Visualization2DLineStyle.DASH:
        return "8 6"
    if style == Visualization2DLineStyle.DOT:
        return "2 4"
    if style == Visualization2DLineStyle.DASH_DOT:
        return "10 4 2 4"
    return ""


def _series_style_lookup(
    archive: Visualization2DSeriesStyleArchive,
) -> Dict[str, Visualization2DSeriesStyleEntry]:
    return {entry.series_id: entry for entry in archive.entries}


def _project_svg_point(
    x_value: float,
    y_value: float,
    *,
    x_scale: Visualization2DAxisScale,
    y_scale: Visualization2DAxisScale,
    x_limits: Tuple[float, float],
    y_limits: Tuple[float, float],
    plot_left: float,
    plot_top: float,
    plot_width: float,
    plot_height: float,
) -> Optional[Tuple[float, float]]:
    x_projected = _axis_transform_value(x_value, x_scale)
    y_projected = _axis_transform_value(y_value, y_scale)
    if x_projected is None or y_projected is None:
        return None
    if x_limits[0] == x_limits[1] or y_limits[0] == y_limits[1]:
        return None
    x_ratio = (x_projected - x_limits[0]) / (x_limits[1] - x_limits[0])
    y_ratio = (y_projected - y_limits[0]) / (y_limits[1] - y_limits[0])
    x_screen = plot_left + (x_ratio * plot_width)
    y_screen = plot_top + plot_height - (y_ratio * plot_height)
    return x_screen, y_screen


def hala_visualization_2d_preview_svg(
    package: Visualization2DResultObjectPackage,
    *,
    width: int = 1080,
    height: int = 720,
) -> str:
    _require_numpy()
    style_lookup = _series_style_lookup(package.style_archive)
    x_limits = _resolved_axis_limits(package, "x")
    y_limits = _resolved_axis_limits(package, "y")

    canvas_width = float(max(width, 480))
    canvas_height = float(max(height, 360))
    plot_left = 88.0
    plot_top = 56.0
    plot_bottom = 88.0
    info_panel_width = 296.0
    plot_right_margin = 44.0
    plot_width = canvas_width - plot_left - plot_right_margin - info_panel_width
    plot_height = canvas_height - plot_top - plot_bottom
    plot_right = plot_left + plot_width
    plot_bottom_edge = plot_top + plot_height
    info_left = plot_right + 28.0

    svg = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{int(canvas_width)}" height="{int(canvas_height)}" viewBox="0 0 {int(canvas_width)} {int(canvas_height)}">',
        '<rect width="100%" height="100%" fill="#fbfaf5"/>',
        f'<rect x="{plot_left:.2f}" y="{plot_top:.2f}" width="{plot_width:.2f}" height="{plot_height:.2f}" rx="18" fill="#fffdf8" stroke="#d7d1c4" stroke-width="1.2"/>',
        f'<rect x="{info_left:.2f}" y="{plot_top:.2f}" width="{info_panel_width - 18.0:.2f}" height="{plot_height:.2f}" rx="18" fill="#f1ede2" stroke="#d7d1c4" stroke-width="1.0"/>',
        f'<text x="{plot_left:.2f}" y="32" font-size="24" font-weight="700" fill="#2b2620">{_svg_escape(package.description_card.title)}</text>',
        f'<text x="{plot_left:.2f}" y="50" font-size="12" fill="#6d6354">{_svg_escape(package.chart_object.display_name)}</text>',
    ]

    x_ticks, x_labels = _axis_tick_values(
        x_limits[0],
        x_limits[1],
        package.axis_config_table.x_scale,
        package.axis_config_table.tick_count,
    )
    y_ticks, y_labels = _axis_tick_values(
        y_limits[0],
        y_limits[1],
        package.axis_config_table.y_scale,
        package.axis_config_table.tick_count,
    )

    for tick, label in zip(x_ticks, x_labels):
        x_screen = plot_left + ((tick - x_limits[0]) / (x_limits[1] - x_limits[0]) * plot_width)
        if package.axis_config_table.grid_enabled:
            svg.append(
                f'<line x1="{x_screen:.2f}" y1="{plot_top:.2f}" x2="{x_screen:.2f}" y2="{plot_bottom_edge:.2f}" stroke="#ebe5d8" stroke-width="1"/>'
            )
        svg.append(
            f'<text x="{x_screen:.2f}" y="{plot_bottom_edge + 24.0:.2f}" font-size="11" text-anchor="middle" fill="#665d50">{_svg_escape(label)}</text>'
        )

    for tick, label in zip(y_ticks, y_labels):
        y_screen = plot_top + plot_height - ((tick - y_limits[0]) / (y_limits[1] - y_limits[0]) * plot_height)
        if package.axis_config_table.grid_enabled:
            svg.append(
                f'<line x1="{plot_left:.2f}" y1="{y_screen:.2f}" x2="{plot_right:.2f}" y2="{y_screen:.2f}" stroke="#ebe5d8" stroke-width="1"/>'
            )
        svg.append(
            f'<text x="{plot_left - 12.0:.2f}" y="{y_screen + 4.0:.2f}" font-size="11" text-anchor="end" fill="#665d50">{_svg_escape(label)}</text>'
        )

    svg.extend(
        [
            f'<line x1="{plot_left:.2f}" y1="{plot_bottom_edge:.2f}" x2="{plot_right:.2f}" y2="{plot_bottom_edge:.2f}" stroke="#3b352d" stroke-width="1.4"/>',
            f'<line x1="{plot_left:.2f}" y1="{plot_top:.2f}" x2="{plot_left:.2f}" y2="{plot_bottom_edge:.2f}" stroke="#3b352d" stroke-width="1.4"/>',
            f'<text x="{plot_left + (plot_width / 2.0):.2f}" y="{canvas_height - 28.0:.2f}" font-size="14" text-anchor="middle" fill="#2f2922">{_svg_escape(package.axis_config_table.x_label)}</text>',
            f'<text x="24" y="{plot_top + (plot_height / 2.0):.2f}" font-size="14" text-anchor="middle" transform="rotate(-90 24 {plot_top + (plot_height / 2.0):.2f})" fill="#2f2922">{_svg_escape(package.axis_config_table.y_label)}</text>',
        ]
    )

    for binding in package.chart_object.series_bindings:
        style = style_lookup.get(binding.series_id)
        if style is None:
            style = Visualization2DSeriesStyleEntry(
                series_id=binding.series_id,
                label=binding.label,
                color_hex="#004E89",
                line_style=Visualization2DLineStyle.SOLID,
                marker="o",
                line_width=2.0,
                marker_size=4.0,
                alpha=1.0,
                z_index=0,
            )
        x_values = _series_values_array(binding, "x")
        y_values = _series_values_array(binding, "y")
        projected_points = []
        for x_value, y_value in zip(x_values, y_values):
            point = _project_svg_point(
                float(x_value),
                float(y_value),
                x_scale=package.axis_config_table.x_scale,
                y_scale=package.axis_config_table.y_scale,
                x_limits=x_limits,
                y_limits=y_limits,
                plot_left=plot_left,
                plot_top=plot_top,
                plot_width=plot_width,
                plot_height=plot_height,
            )
            if point is not None:
                projected_points.append(point)
        if not projected_points:
            continue

        dasharray = _svg_dasharray(style.line_style)
        if package.chart_object.chart_kind in (Visualization2DPlotKind.LINE, Visualization2DPlotKind.SCATTER):
            if package.chart_object.chart_kind == Visualization2DPlotKind.LINE:
                if style.line_style == Visualization2DLineStyle.STEM:
                    for x_value, y_value in zip(x_values, y_values):
                        point = _project_svg_point(
                            float(x_value),
                            float(y_value),
                            x_scale=package.axis_config_table.x_scale,
                            y_scale=package.axis_config_table.y_scale,
                            x_limits=x_limits,
                            y_limits=y_limits,
                            plot_left=plot_left,
                            plot_top=plot_top,
                            plot_width=plot_width,
                            plot_height=plot_height,
                        )
                        baseline = _project_svg_point(
                            float(x_value),
                            0.0,
                            x_scale=package.axis_config_table.x_scale,
                            y_scale=package.axis_config_table.y_scale,
                            x_limits=x_limits,
                            y_limits=y_limits,
                            plot_left=plot_left,
                            plot_top=plot_top,
                            plot_width=plot_width,
                            plot_height=plot_height,
                        )
                        if point is None or baseline is None:
                            continue
                        svg.append(
                            f'<line x1="{point[0]:.2f}" y1="{baseline[1]:.2f}" x2="{point[0]:.2f}" y2="{point[1]:.2f}" '
                            f'stroke="{style.color_hex}" stroke-width="{max(style.line_width, 1.0):.2f}" opacity="{max(min(style.alpha, 1.0), 0.0):.2f}"/>'
                        )
                else:
                    point_text = " ".join(f"{x:.2f},{y:.2f}" for x, y in projected_points)
                    polyline = (
                        f'<polyline fill="none" stroke="{style.color_hex}" stroke-width="{max(style.line_width, 1.0):.2f}" '
                        f'stroke-linejoin="round" stroke-linecap="round" opacity="{max(min(style.alpha, 1.0), 0.0):.2f}" '
                    )
                    if dasharray:
                        polyline += f'stroke-dasharray="{dasharray}" '
                    polyline += f'points="{point_text}"/>'
                    svg.append(polyline)
            for x_screen, y_screen in projected_points:
                svg.append(
                    f'<circle cx="{x_screen:.2f}" cy="{y_screen:.2f}" r="{max(style.marker_size * 0.45, 1.4):.2f}" '
                    f'fill="{style.color_hex}" opacity="{max(min(style.alpha, 1.0), 0.0):.2f}"/>'
                )
        elif package.chart_object.chart_kind in (Visualization2DPlotKind.BAR, Visualization2DPlotKind.HISTOGRAM):
            zero_anchor = _project_svg_point(
                float(x_values[0]),
                0.0,
                x_scale=package.axis_config_table.x_scale,
                y_scale=package.axis_config_table.y_scale,
                x_limits=x_limits,
                y_limits=y_limits,
                plot_left=plot_left,
                plot_top=plot_top,
                plot_width=plot_width,
                plot_height=plot_height,
            )
            baseline = zero_anchor[1] if zero_anchor is not None else plot_bottom_edge
            bar_width = max(plot_width / max(binding.point_count * 1.8, 1.0), 3.0)
            for x_screen, y_screen in projected_points:
                top = min(y_screen, baseline)
                height_value = abs(baseline - y_screen)
                svg.append(
                    f'<rect x="{x_screen - (bar_width / 2.0):.2f}" y="{top:.2f}" width="{bar_width:.2f}" '
                    f'height="{max(height_value, 1.0):.2f}" fill="{style.color_hex}" opacity="{max(min(style.alpha, 1.0), 0.0):.2f}"/>'
                )
        else:
            point_text = " ".join(f"{x:.2f},{y:.2f}" for x, y in projected_points)
            svg.append(
                f'<polyline fill="none" stroke="{style.color_hex}" stroke-width="{max(style.line_width, 1.0):.2f}" '
                f'opacity="{max(min(style.alpha, 1.0), 0.0):.2f}" points="{point_text}"/>'
            )

    summary_lines = (
        package.description_card.summary,
        package.description_card.interpretation,
        f"Scenario: {package.description_card.scenario}",
        f"Workspace: {', '.join(package.workspace_targets)}",
    )
    for index, line in enumerate(summary_lines):
        svg.append(
            f'<text x="{info_left + 18.0:.2f}" y="{92.0 + (index * 22.0):.2f}" font-size="12" fill="#433b31">'
            f'{_svg_escape(line)}</text>'
        )

    if package.axis_config_table.legend_enabled:
        legend_top = 214.0
        for index, binding in enumerate(package.chart_object.series_bindings):
            style = style_lookup.get(binding.series_id)
            color_hex = style.color_hex if style is not None else _VIS2D_DEFAULT_COLORS[index % len(_VIS2D_DEFAULT_COLORS)]
            y_line = legend_top + (index * 24.0)
            svg.append(
                f'<line x1="{info_left + 18.0:.2f}" y1="{y_line:.2f}" x2="{info_left + 46.0:.2f}" y2="{y_line:.2f}" '
                f'stroke="{color_hex}" stroke-width="3"/>'
            )
            svg.append(
                f'<text x="{info_left + 56.0:.2f}" y="{y_line + 4.0:.2f}" font-size="12" fill="#433b31">{_svg_escape(binding.label)}</text>'
            )

    evidence_top = min(plot_bottom_edge - 18.0, 438.0)
    svg.append(
        f'<text x="{info_left + 18.0:.2f}" y="{evidence_top:.2f}" font-size="12" font-weight="700" fill="#2f2922">Evidence Assets</text>'
    )
    for index, asset in enumerate(package.description_card.evidence_assets):
        svg.append(
            f'<text x="{info_left + 18.0:.2f}" y="{evidence_top + 20.0 + (index * 18.0):.2f}" font-size="11" fill="#665d50">{_svg_escape(asset)}</text>'
        )

    svg.append("</svg>")
    return "\n".join(svg)


def _write_json_asset(path: Path, payload: Any) -> str:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(payload, indent=2, ensure_ascii=False, allow_nan=False), encoding="utf-8")
    return str(path)


def _hala_visualization_2d_archive_foundation_metadata(root_path: Path) -> Dict[str, str]:
    from hala.visualization.visualization_assets import (
        hala_visualization_2d_asset,
        hala_visualization_2d_asset_manifest,
    )

    foundation_packet = hala_visualization_2d_foundation_packet()
    foundation_readiness = hala_visualization_2d_foundation_readiness()
    foundation_asset_validation_summary = hala_visualization_2d_foundation_asset_validation_summary_contract()
    frozen_asset_alignment_report = hala_visualization_2d_frozen_asset_alignment_report_contract()
    phase_progression = hala_visualization_2d_phase_progression()
    first_usable_readiness = hala_visualization_2d_first_usable_readiness_report()
    relative_paths = _hala_visualization_2d_archive_foundation_metadata_relative_paths()

    return {
        "asset_manifest": _write_json_asset(
            root_path / relative_paths["asset_manifest"],
            {"assets": hala_visualization_2d_asset_manifest()},
        ),
        "foundation_packet": _write_json_asset(
            root_path / relative_paths["foundation_packet"],
            foundation_packet.to_dict(),
        ),
        "foundation_readiness": _write_json_asset(
            root_path / relative_paths["foundation_readiness"],
            foundation_readiness.to_dict(),
        ),
        "foundation_asset_validation_summary": _write_json_asset(
            root_path / relative_paths["foundation_asset_validation_summary"],
            foundation_asset_validation_summary.to_dict(),
        ),
        "frozen_asset_alignment_report": _write_json_asset(
            root_path / relative_paths["frozen_asset_alignment_report"],
            frozen_asset_alignment_report.to_dict(),
        ),
        "phase_progression": _write_json_asset(
            root_path / relative_paths["phase_progression"],
            [item.to_dict() for item in phase_progression],
        ),
        "first_usable_readiness_report": _write_json_asset(
            root_path / relative_paths["first_usable_readiness_report"],
            first_usable_readiness.to_dict(),
        ),
        "foundation_manifest": _write_json_asset(
            root_path / relative_paths["foundation_manifest"],
            hala_visualization_2d_asset("visualization_2d_foundation_freeze_manifest"),
        ),
        "formal_objects": _write_json_asset(
            root_path / relative_paths["formal_objects"],
            {"formal_objects": [item.to_dict() for item in hala_visualization_2d_formal_objects()]},
        ),
        "stage_deliverables": _write_json_asset(
            root_path / relative_paths["stage_deliverables"],
            {"stage_deliverables": [item.to_dict() for item in hala_visualization_2d_stage_deliverables()]},
        ),
        "template_assets": _write_json_asset(
            root_path / relative_paths["template_assets"],
            {"template_assets": [item.to_dict() for item in hala_visualization_2d_template_assets()]},
        ),
    }


def _hala_visualization_2d_archive_foundation_metadata_relative_paths() -> Dict[str, str]:
    return {
        "asset_manifest": "asset_manifest.json",
        "foundation_packet": "foundation_packet.json",
        "foundation_readiness": "foundation_readiness.json",
        "foundation_asset_validation_summary": "foundation_asset_validation_summary.json",
        "frozen_asset_alignment_report": "frozen_asset_alignment_report.json",
        "phase_progression": "phase_progression.json",
        "first_usable_readiness_report": "first_usable_readiness_report.json",
        "foundation_manifest": "foundation_manifest.json",
        "formal_objects": "formal_objects.json",
        "stage_deliverables": "stage_deliverables.json",
        "template_assets": "template_assets.json",
    }


def _hala_visualization_2d_archive_governance_assets() -> Dict[str, str]:
    return {
        "acceptance_gates": "visualization_2d_acceptance_gates",
        "acceptance_samples": "visualization_2d_acceptance_samples",
        "capability_commitments": "visualization_2d_capability_commitments",
        "backflow_contract": "visualization_2d_backflow_contract",
        "relationship_contracts": "visualization_2d_relationship_contracts",
        "diagnostic_contracts": "visualization_2d_diagnostic_contracts",
        "external_bridge_plan": "visualization_2d_external_bridge_plan",
        "performance_baseline": "visualization_2d_performance_baseline",
        "foundation_manifest": "visualization_2d_foundation_freeze_manifest",
    }


def _hala_visualization_2d_sample_archive_manifest(sample_id: str) -> Dict[str, Any]:
    return {
        "sample_id": sample_id,
        "version_tag": HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
        "schema_version": HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION,
        "archive_assets": {
            "chart_object": "visualization_result_object_pack/chart_object.json",
            "result_description_card": "visualization_result_object_pack/result_description_card.json",
            "plot_result_package": "visualization_result_object_pack/plot_result_package.json",
            "workflow_bundle": "visualization_result_object_pack/workflow_bundle.json",
            "axis_config_table": "render_scene_cache_pack/axis_config_table.json",
            "series_style_archive": "render_scene_cache_pack/series_style_archive.json",
            "plot_scene_cache": "render_scene_cache_pack/plot_scene_cache.json",
            "acceptance_report": "visual_regression_gallery/acceptance_report.json",
            "template_validation_report": "validation/template_validation_report.json",
            "gallery_entry": "visual_regression_gallery/gallery_entry.json",
            "sample_manifest": "visual_regression_gallery/sample_manifest.json",
            "regression_sample_pack": "visual_regression_gallery/regression_sample_pack.json",
            "plot_preview": "visual_regression_gallery/plot_preview.svg",
        },
        "governance_assets": _hala_visualization_2d_archive_governance_assets(),
    }


def _hala_visualization_2d_required_field_gaps(
    payload: Mapping[str, Any],
    required_fields: Sequence[str],
) -> Tuple[str, ...]:
    return tuple(str(field) for field in required_fields if str(field) not in payload)


def _hala_visualization_2d_template_contract_gaps(
    actual_values: Sequence[str],
    expected_values: Sequence[str],
) -> Tuple[str, ...]:
    actual = {str(item) for item in actual_values}
    return tuple(str(item) for item in expected_values if str(item) not in actual)


def hala_visualization_2d_template_validation_report(
    package: Visualization2DResultObjectPackage,
    *,
    scene_cache_package: Optional[Visualization2DSceneCachePackage] = None,
) -> Visualization2DTemplateValidationReport:
    workspace_entry = hala_visualization_2d_workspace_entry(public_only=False)
    expected_workspace_targets = workspace_entry.integration_targets
    validated_template_ids = []
    missing_fields: Dict[str, Tuple[str, ...]] = {}
    contract_mismatches: Dict[str, Tuple[str, ...]] = {}
    formal_object_bindings = (
        ("chart_object", package.chart_object),
        ("axis_config_table", package.axis_config_table),
        ("series_style_archive", package.style_archive),
        ("result_description_card", package.description_card),
    )

    for object_id, bound_object in formal_object_bindings:
        template = hala_visualization_2d_workspace_formal_object_template(object_id)
        validated_template_ids.append(template.template_id)
        payload = bound_object.to_dict()
        field_gaps = _hala_visualization_2d_required_field_gaps(
            payload,
            template.required_fields,
        )
        if field_gaps:
            missing_fields[object_id] = field_gaps

        schema_version = template.schema_version
        if int(payload.get("schema_version", -1)) != int(schema_version):
            contract_mismatches[f"{object_id}.schema_version"] = (
                f"expected={int(schema_version)}",
                f"actual={int(payload.get('schema_version', -1))}",
            )

        if object_id == "chart_object":
            integration_gaps = _hala_visualization_2d_template_contract_gaps(
                package.chart_object.integration_targets,
                template.integration_targets,
            )
            if integration_gaps:
                contract_mismatches["chart_object.integration_targets"] = integration_gaps

            alignment_gaps = _hala_visualization_2d_template_contract_gaps(
                package.chart_object.shared_runtime_alignment,
                template.runtime_alignment,
            )
            if alignment_gaps:
                contract_mismatches["chart_object.shared_runtime_alignment"] = alignment_gaps

            diagnostic_tag_gaps = _hala_visualization_2d_template_contract_gaps(
                package.chart_object.diagnostic_tags,
                template.diagnostic_tags,
            )
            if diagnostic_tag_gaps:
                contract_mismatches["chart_object.diagnostic_tags"] = diagnostic_tag_gaps

        if object_id == "series_style_archive":
            entry_field_gaps = []
            for index, entry in enumerate(package.style_archive.entries):
                entry_payload = entry.to_dict()
                for field_name in template.entry_fields:
                    if field_name not in entry_payload:
                        entry_field_gaps.append(f"{index}.{field_name}")
            if entry_field_gaps:
                missing_fields["series_style_archive.entries"] = tuple(entry_field_gaps)

    result_package_template = hala_visualization_2d_workspace_package_template(
        "template.result_object_package.entry"
    )
    validated_template_ids.append(result_package_template.template_id)
    package_object_bindings = {
        "chart_object": package.chart_object,
        "axis_config_table": package.axis_config_table,
        "series_style_archive": package.style_archive,
        "result_description_card": package.description_card,
    }
    required_object_gaps = tuple(
        object_id
        for object_id in result_package_template.required_objects
        if package_object_bindings.get(object_id) is None
    )
    if required_object_gaps:
        missing_fields["result_object_package.required_objects"] = required_object_gaps

    expected_result_record_kind = str(result_package_template.workspace_record_kind or "").strip()
    if expected_result_record_kind:
        actual_result_record_kind = str(package.to_workspace_record()["kind"])
        if actual_result_record_kind != expected_result_record_kind:
            contract_mismatches["result_object_package.workspace_record_kind"] = (
                f"expected={expected_result_record_kind}",
                f"actual={actual_result_record_kind}",
            )
    if int(package.schema_version) != HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION:
        contract_mismatches["result_object_package.schema_version"] = (
            f"expected={HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION}",
            f"actual={int(package.schema_version)}",
        )

    workspace_target_gaps = _hala_visualization_2d_template_contract_gaps(
        package.workspace_targets,
        expected_workspace_targets,
    )
    if workspace_target_gaps:
        contract_mismatches["result_object_package.workspace_targets"] = workspace_target_gaps

    scene_cache_template = hala_visualization_2d_workspace_package_template(
        "template.scene_cache_package.entry"
    )
    validated_template_ids.append(scene_cache_template.template_id)
    if scene_cache_package is None:
        missing_fields["scene_cache_package"] = tuple(scene_cache_template.required_fields)
    else:
        scene_payload = scene_cache_package.to_dict()
        scene_field_gaps = _hala_visualization_2d_required_field_gaps(
            scene_payload,
            scene_cache_template.required_fields,
        )
        if scene_field_gaps:
            missing_fields["scene_cache_package"] = scene_field_gaps

        expected_scene_record_kind = str(scene_cache_template.workspace_record_kind or "").strip()
        if expected_scene_record_kind:
            actual_scene_record_kind = str(scene_cache_package.to_workspace_record()["kind"])
            if actual_scene_record_kind != expected_scene_record_kind:
                contract_mismatches["scene_cache_package.workspace_record_kind"] = (
                    f"expected={expected_scene_record_kind}",
                    f"actual={actual_scene_record_kind}",
                )
        if int(scene_cache_package.schema_version) != HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION:
            contract_mismatches["scene_cache_package.schema_version"] = (
                f"expected={HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION}",
                f"actual={int(scene_cache_package.schema_version)}",
            )

        if scene_cache_package.chart_id != package.chart_object.chart_id:
            contract_mismatches["scene_cache_package.chart_id"] = (
                f"expected={package.chart_object.chart_id}",
                f"actual={scene_cache_package.chart_id}",
            )

        scene_cache_target_gaps = _hala_visualization_2d_template_contract_gaps(
            scene_cache_package.integration_targets,
            expected_workspace_targets,
        )
        if scene_cache_target_gaps:
            contract_mismatches["scene_cache_package.integration_targets"] = (
                scene_cache_target_gaps
            )

    passed = not missing_fields and not contract_mismatches
    diagnostics = (
        DiagnosticRecord(
            code=(
                "HALA_VIS2D_TEMPLATE_VALIDATION_PASSED"
                if passed
                else "HALA_VIS2D_TEMPLATE_VALIDATION_FAILED"
            ),
            severity=(
                DiagnosticSeverity.INFO
                if passed
                else _vis2d_diagnostic_severity("error")
            ),
            message=(
                "visualization 2d workspace templates match the archived package surface"
                if passed
                else "visualization 2d workspace templates drifted from the archived package surface"
            ),
            context={
                "package_id": package.package_id,
                "validated_template_ids": tuple(validated_template_ids),
                "missing_field_groups": tuple(missing_fields.keys()),
                "contract_mismatch_groups": tuple(contract_mismatches.keys()),
            },
        ),
    )
    return Visualization2DTemplateValidationReport(
        package_id=package.package_id,
        template_asset="assets/visualization_2d_workspace_templates.json",
        validated_template_ids=tuple(validated_template_ids),
        missing_fields=missing_fields,
        contract_mismatches=contract_mismatches,
        passed=passed,
        diagnostics=diagnostics,
    )


def _hala_visualization_2d_validate_archive_result_object_package(
    package: Visualization2DResultObjectPackage,
    scene_cache_package: Optional[Visualization2DSceneCachePackage],
    acceptance_report: Optional[Visualization2DAcceptanceReport],
) -> None:
    template_report = hala_visualization_2d_template_validation_report(
        package,
        scene_cache_package=scene_cache_package,
    )
    if scene_cache_package is None:
        raise ValueError(
            "visualization result object package archive requires a scene cache package"
        )
    if not template_report.passed:
        missing_groups = ", ".join(sorted(template_report.missing_fields.keys()))
        mismatch_groups = ", ".join(sorted(template_report.contract_mismatches.keys()))
        details = []
        if missing_groups:
            details.append(f"missing fields: {missing_groups}")
        if mismatch_groups:
            details.append(f"contract mismatches: {mismatch_groups}")
        raise ValueError(
            "visualization result object package does not satisfy the frozen workspace templates"
            + (f" ({'; '.join(details)})" if details else "")
        )
    if not package.package_id.strip() or not package.chart_object.chart_id.strip():
        raise ValueError(
            "visualization result object package requires non-empty package and chart identifiers"
        )
    if (
        not scene_cache_package.chart_id.strip()
        or scene_cache_package.chart_id != package.chart_object.chart_id
    ):
        raise ValueError(
            "visualization scene cache package must reference the archived chart object"
        )
    if acceptance_report is not None:
        if (
            not acceptance_report.package_id.strip()
            or acceptance_report.package_id != package.package_id
        ):
            raise ValueError(
                "visualization acceptance report must reference the archived result object package"
            )


def _hala_visualization_2d_validate_workflow_bundle_template(
    workflow_bundle: Visualization2DWorkflowBundle,
) -> None:
    if workflow_bundle.result_object_package is None:
        raise ValueError(
            "visualization workflow bundle requires a result object package"
        )
    if workflow_bundle.scene_cache_package is None:
        raise ValueError(
            "visualization workflow bundle requires a scene cache package"
        )
    if workflow_bundle.acceptance_report is None:
        raise ValueError(
            "visualization workflow bundle requires an acceptance report"
        )

    _hala_visualization_2d_validate_archive_result_object_package(
        workflow_bundle.result_object_package,
        workflow_bundle.scene_cache_package,
        workflow_bundle.acceptance_report,
    )

    workflow_bundle_template = hala_visualization_2d_workspace_package_template(
        workspace_record_kind="visualization_2d_workflow_bundle"
    )
    payload = workflow_bundle.to_dict()
    missing_fields = list(
        _hala_visualization_2d_required_field_gaps(
            payload,
            workflow_bundle_template.required_fields,
        )
    )
    for field_name in workflow_bundle_template.required_fields:
        key = str(field_name)
        if key not in missing_fields and payload.get(key) is None:
            missing_fields.append(key)

    contract_mismatches = []
    expected_record_kind = str(workflow_bundle_template.workspace_record_kind or "").strip()
    if expected_record_kind:
        actual_record_kind = str(workflow_bundle.to_workspace_record()["kind"])
        if actual_record_kind != expected_record_kind:
            contract_mismatches.append("workflow_bundle.workspace_record_kind")

    if missing_fields or contract_mismatches:
        details = []
        if missing_fields:
            details.append(f"missing fields: {', '.join(sorted(missing_fields))}")
        if contract_mismatches:
            details.append(
                f"contract mismatches: {', '.join(sorted(contract_mismatches))}"
            )
        raise ValueError(
            "visualization workflow bundle does not satisfy the frozen workspace templates"
            + (f" ({'; '.join(details)})" if details else "")
        )
    if not workflow_bundle.sample_id.strip() or not workflow_bundle.workflow_id.strip():
        raise ValueError(
            "visualization workflow bundle requires non-empty sample and workflow identifiers"
        )


def hala_visualization_2d_archive_result_object_package(
    root: str | Path,
    package: Visualization2DResultObjectPackage,
    *,
    scene_cache_package: Optional[Visualization2DSceneCachePackage] = None,
    acceptance_report: Optional[Visualization2DAcceptanceReport] = None,
    preview_svg: Optional[str] = None,
) -> Dict[str, str]:
    _hala_visualization_2d_validate_archive_result_object_package(
        package,
        scene_cache_package,
        acceptance_report,
    )
    if scene_cache_package is None:
        raise ValueError(
            "visualization result object package archive requires a scene cache package"
        )
    template_validation_report = hala_visualization_2d_template_validation_report(
        package,
        scene_cache_package=scene_cache_package,
    )
    root_path = Path(root)
    result_pack_dir = root_path / "visualization_result_object_pack"
    scene_cache_dir = root_path / "render_scene_cache_pack"
    gallery_dir = root_path / "visual_regression_gallery"

    written = {
        "chart_object": _write_json_asset(result_pack_dir / "chart_object.json", package.chart_object.to_dict()),
        "result_description_card": _write_json_asset(
            result_pack_dir / "result_description_card.json",
            package.description_card.to_dict(),
        ),
        "plot_result_package": _write_json_asset(
            result_pack_dir / "plot_result_package.json",
            package.to_dict(),
        ),
        "axis_config_table": _write_json_asset(
            scene_cache_dir / "axis_config_table.json",
            package.axis_config_table.to_dict(),
        ),
        "series_style_archive": _write_json_asset(
            scene_cache_dir / "series_style_archive.json",
            package.style_archive.to_dict(),
        ),
        "template_validation_report": _write_json_asset(
            root_path / "validation" / "template_validation_report.json",
            template_validation_report.to_dict(),
        ),
    }

    written["plot_scene_cache"] = _write_json_asset(
        scene_cache_dir / "plot_scene_cache.json",
        scene_cache_package.to_dict(),
    )

    if acceptance_report is not None:
        written["acceptance_report"] = _write_json_asset(
            gallery_dir / "acceptance_report.json",
            acceptance_report.to_dict(),
        )

    svg_payload = preview_svg or hala_visualization_2d_preview_svg(package)
    gallery_dir.mkdir(parents=True, exist_ok=True)
    preview_path = gallery_dir / "plot_preview.svg"
    preview_path.write_text(svg_payload, encoding="utf-8")
    written["plot_preview_svg"] = str(preview_path)

    gallery_entry = {
        "object_type": "hala.visualization_2d_gallery_entry",
        "version_tag": HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
        "package_id": package.package_id,
        "scenario": package.description_card.scenario,
        "title": package.description_card.title,
        "preview_asset": "visual_regression_gallery/plot_preview.svg",
        "template_validation_asset": "validation/template_validation_report.json",
        "workspace_targets": list(package.workspace_targets),
        "evidence_assets": list(package.description_card.evidence_assets),
        "acceptance_report_asset": (
            "visual_regression_gallery/acceptance_report.json"
            if acceptance_report is not None
            else None
        ),
    }
    written["gallery_entry"] = _write_json_asset(gallery_dir / "gallery_entry.json", gallery_entry)
    return written


def hala_visualization_2d_archive_acceptance_sample(
    root: str | Path,
    sample_id: str,
) -> Dict[str, str]:
    sample = next(
        (candidate for candidate in hala_visualization_2d_acceptance_samples() if candidate.sample_id == sample_id),
        None,
    )
    if sample is None:
        raise KeyError(f"unknown visualization acceptance sample: {sample_id}")

    package = hala_visualization_2d_acceptance_sample_package(sample_id)
    scene_cache_package = hala_visualization_2d_scene_cache_package(
        f"{package.package_id}_scene_cache",
        package,
        render_strategy_id=sample.render_strategy_id,
    )
    acceptance_report = hala_visualization_2d_acceptance_report(
        package,
        peak_render_time_ms=sample.peak_render_time_ms,
        regression_pass_rate=sample.regression_pass_rate,
    )
    workflow_bundle = hala_visualization_2d_workflow_bundle(sample.sample_id)
    sample_pack = hala_visualization_2d_regression_sample_pack(sample.sample_id)

    sample_root = Path(root) / sample.sample_id
    written = hala_visualization_2d_archive_result_object_package(
        sample_root,
        package,
        scene_cache_package=scene_cache_package,
        acceptance_report=acceptance_report,
    )
    written["sample_manifest"] = _write_json_asset(
        sample_root / "visual_regression_gallery" / "sample_manifest.json",
        {
            "object_type": "hala.visualization_2d_sample_manifest",
            "version_tag": HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
            "sample": sample.to_dict(),
            "package_asset": "visualization_result_object_pack/plot_result_package.json",
            "scene_cache_asset": "render_scene_cache_pack/plot_scene_cache.json",
            "workflow_bundle_asset": "visualization_result_object_pack/workflow_bundle.json",
            "regression_sample_pack_asset": "visual_regression_gallery/regression_sample_pack.json",
            "acceptance_report_asset": "visual_regression_gallery/acceptance_report.json",
            "template_validation_report_asset": "validation/template_validation_report.json",
            "preview_asset": "visual_regression_gallery/plot_preview.svg",
            "governance_assets": _hala_visualization_2d_archive_governance_assets(),
        },
    )
    written["workflow_bundle"] = _write_json_asset(
        sample_root / "visualization_result_object_pack" / "workflow_bundle.json",
        workflow_bundle.to_dict(),
    )
    written["regression_sample_pack"] = _write_json_asset(
        sample_root / "visual_regression_gallery" / "regression_sample_pack.json",
        sample_pack.to_dict(),
    )
    written["archive_manifest"] = _write_json_asset(
        sample_root / "archive_manifest.json",
        _hala_visualization_2d_sample_archive_manifest(sample.sample_id),
    )
    return written


def hala_visualization_2d_archive_acceptance_samples(
    root: str | Path,
    *,
    public_only: bool = False,
) -> Dict[str, Dict[str, str]]:
    archived = {}
    for sample in hala_visualization_2d_acceptance_samples(public_only=public_only):
        archived[sample.sample_id] = hala_visualization_2d_archive_acceptance_sample(root, sample.sample_id)
    return archived


def hala_visualization_2d_archive_acceptance_samples_filtered(
    root: str | Path,
    public_only: bool,
) -> Dict[str, Dict[str, str]]:
    return hala_visualization_2d_archive_acceptance_samples(root, public_only=public_only)


def hala_visualization_2d_archive_public_acceptance_samples(
    root: str | Path,
) -> Dict[str, Dict[str, str]]:
    return hala_visualization_2d_archive_acceptance_samples(root, public_only=True)


def _hala_visualization_2d_foundation_archive_manifest(
    written: Mapping[str, str],
    root_path: Path,
) -> Dict[str, Any]:
    governance_assets: Dict[str, str] = {}
    metadata_assets: Dict[str, str] = {}

    for key, path in sorted(written.items()):
        relative_path = Path(path).relative_to(root_path).as_posix()
        if key.startswith("asset:"):
            governance_assets[key.split(":", 1)[1]] = relative_path
        else:
            metadata_assets[key] = relative_path

    return {
        "object_type": "hala.visualization_2d_foundation_archive_manifest",
        "packet": HALA_VISUALIZATION_2D_FOUNDATION_PACKET,
        "stage": Visualization2DStage.FOUNDATION_FROZEN.value,
        "schema_version": HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION,
        "version_tag": HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
        "archive_manifest_asset": "archive_manifest.json",
        "asset_root": "assets",
        "governance_assets": governance_assets,
        "metadata_assets": metadata_assets,
        "archive_entry_count": len(governance_assets) + len(metadata_assets),
    }


def hala_visualization_2d_archive_foundation(
    root: str | Path,
) -> Dict[str, str]:
    from hala.visualization.visualization_assets import hala_visualization_2d_archive_assets

    root_path = Path(root)
    root_path.mkdir(parents=True, exist_ok=True)

    written: Dict[str, str] = {}
    for name, path in hala_visualization_2d_archive_assets(root_path / "assets").items():
        written[f"asset:{name}"] = path
    written.update(_hala_visualization_2d_archive_foundation_metadata(root_path))
    written["archive_manifest"] = _write_json_asset(
        root_path / "archive_manifest.json",
        _hala_visualization_2d_foundation_archive_manifest(written, root_path),
    )
    return written


def _hala_visualization_2d_workspace_surface_sample(
    *,
    public_only: bool,
) -> Visualization2DAcceptanceSample:
    candidates = hala_visualization_2d_acceptance_samples(public_only=public_only)
    if not candidates:
        raise ValueError("visualization workspace archive requires at least one acceptance sample")
    return next(
        (candidate for candidate in candidates if candidate.public_example),
        candidates[0],
    )


def _hala_visualization_2d_workspace_surface_records(
    workspace_entry: Visualization2DWorkspaceEntry,
    sample_id: str,
) -> Dict[str, Visualization2DWorkspaceSurfaceRecord]:
    return {
        "chart_object": Visualization2DWorkspaceSurfaceRecord(
            kind="visualization_2d_chart_object",
            sample_id=sample_id,
            asset="visualization_result_object_pack/chart_object.json",
        ),
        "axis_config_table": Visualization2DWorkspaceSurfaceRecord(
            kind="visualization_2d_axis_config_table",
            sample_id=sample_id,
            asset="render_scene_cache_pack/axis_config_table.json",
        ),
        "series_style_archive": Visualization2DWorkspaceSurfaceRecord(
            kind="visualization_2d_series_style_archive",
            sample_id=sample_id,
            asset="render_scene_cache_pack/series_style_archive.json",
        ),
        "result_description_card": Visualization2DWorkspaceSurfaceRecord(
            kind="visualization_2d_result_description_card",
            sample_id=sample_id,
            asset="visualization_result_object_pack/result_description_card.json",
        ),
        "result_object_package": Visualization2DWorkspaceSurfaceRecord(
            kind="visualization_2d_result_object_package",
            sample_id=sample_id,
            asset="visualization_result_object_pack/plot_result_package.json",
        ),
        "scene_cache_package": Visualization2DWorkspaceSurfaceRecord(
            kind="visualization_2d_scene_cache_package",
            sample_id=sample_id,
            asset="render_scene_cache_pack/plot_scene_cache.json",
        ),
        "acceptance_report": Visualization2DWorkspaceSurfaceRecord(
            kind="visualization_2d_acceptance_report",
            sample_id=sample_id,
            asset="visual_regression_gallery/acceptance_report.json",
        ),
        "template_validation_report": Visualization2DWorkspaceSurfaceRecord(
            kind="visualization_2d_template_validation_report",
            sample_id=sample_id,
            asset="validation/template_validation_report.json",
        ),
        "gallery_entry": Visualization2DWorkspaceSurfaceRecord(
            kind="visualization_2d_gallery_entry",
            sample_id=sample_id,
            asset="visual_regression_gallery/gallery_entry.json",
        ),
        "preview_surface": Visualization2DWorkspaceSurfaceRecord(
            kind="visualization_2d_preview_surface",
            surface_id=workspace_entry.preview_surface.surface_id,
            sample_id=sample_id,
            asset=workspace_entry.preview_surface.asset_path,
        ),
    }


def _hala_visualization_2d_workspace_surface_archive_assets() -> Dict[str, str]:
    return {
        "chart_object": "visualization_result_object_pack/chart_object.json",
        "result_description_card": "visualization_result_object_pack/result_description_card.json",
        "result_object_package": "visualization_result_object_pack/plot_result_package.json",
        "axis_config_table": "render_scene_cache_pack/axis_config_table.json",
        "series_style_archive": "render_scene_cache_pack/series_style_archive.json",
        "scene_cache_package": "render_scene_cache_pack/plot_scene_cache.json",
        "template_validation_report": "validation/template_validation_report.json",
        "acceptance_report": "visual_regression_gallery/acceptance_report.json",
        "gallery_entry": "visual_regression_gallery/gallery_entry.json",
        "preview_surface": "visual_regression_gallery/plot_preview.svg",
    }


def _hala_visualization_2d_workspace_archive_manifest_from_written(
    written: Mapping[str, str],
    root_path: Path,
    *,
    public_only: bool,
    workspace_surface_sample_id: Optional[str],
    archived_sample_ids: Sequence[str],
) -> Visualization2DWorkspaceArchiveManifest:
    governance_assets: Dict[str, str] = {}
    metadata_assets: Dict[str, str] = {}
    workspace_assets: Dict[str, str] = {}
    workflow_bundle_assets: Dict[str, str] = {}
    sample_pack_assets: Dict[str, str] = {}
    workspace_surface_assets: Dict[str, str] = {}
    metadata_keys = {
        "asset_manifest",
        "formal_objects",
        "foundation_manifest",
        "foundation_packet",
        "foundation_readiness",
        "foundation_asset_validation_summary",
        "frozen_asset_alignment_report",
        "phase_progression",
        "first_usable_readiness_report",
        "stage_deliverables",
        "template_assets",
        "view_asset_load_plan",
    }

    for key, path in sorted(written.items()):
        relative_path = Path(path).relative_to(root_path).as_posix()
        if key.startswith("asset:"):
            governance_assets[key.removeprefix("asset:")] = relative_path
        elif key.startswith("workflow_bundle:"):
            workflow_bundle_assets[key.removeprefix("workflow_bundle:")] = relative_path
        elif key.startswith("sample_pack:"):
            sample_pack_assets[key.removeprefix("sample_pack:")] = relative_path
        elif key.startswith("workspace_surface:"):
            workspace_surface_assets[key.removeprefix("workspace_surface:")] = relative_path
        elif key in metadata_keys:
            metadata_assets[key] = relative_path
        elif key in {"workspace_entry", "workspace_records"}:
            workspace_assets[key] = relative_path

    sample_archive_roots = {
        str(sample_id): f"samples/{sample_id}"
        for sample_id in archived_sample_ids
    }
    archive_entry_count = (
        len(governance_assets)
        + len(metadata_assets)
        + len(workspace_assets)
        + len(workflow_bundle_assets)
        + len(sample_pack_assets)
        + len(sample_archive_roots)
        + len(workspace_surface_assets)
    )
    return Visualization2DWorkspaceArchiveManifest(
        object_type="hala.visualization_2d_workspace_archive_manifest",
        packet=HALA_VISUALIZATION_2D_FOUNDATION_PACKET,
        stage=Visualization2DStage.FOUNDATION_FROZEN,
        schema_version=HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION,
        version_tag=HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
        archive_manifest_asset="archive_manifest.json",
        public_only=public_only,
        workspace_surface_sample_id=workspace_surface_sample_id,
        archived_sample_ids=tuple(str(sample_id) for sample_id in archived_sample_ids),
        workspace_assets=workspace_assets,
        workflow_bundle_assets=workflow_bundle_assets,
        sample_pack_assets=sample_pack_assets,
        sample_archive_roots=sample_archive_roots,
        workspace_surface_assets=workspace_surface_assets,
        metadata_assets=metadata_assets,
        governance_assets=governance_assets,
        archive_entry_count=archive_entry_count,
    )


def _hala_visualization_2d_archive_asset_relative_path(asset_name: str) -> str:
    from hala.visualization.visualization_assets import hala_visualization_2d_asset_path

    return f"assets/{Path(hala_visualization_2d_asset_path(asset_name)).name}"


@lru_cache(maxsize=2)
def _hala_visualization_2d_workspace_surface_record_items(
    public_only: bool,
) -> Tuple[Tuple[str, Visualization2DWorkspaceSurfaceRecord], ...]:
    workspace_entry = hala_visualization_2d_workspace_entry(public_only=public_only)
    workspace_surface_sample = _hala_visualization_2d_workspace_surface_sample(
        public_only=public_only
    )
    records = _hala_visualization_2d_workspace_surface_records(
        workspace_entry,
        workspace_surface_sample.sample_id,
    )
    return tuple(records.items())


def hala_visualization_2d_workspace_surface_records(
    *,
    public_only: bool = False,
) -> Dict[str, Visualization2DWorkspaceSurfaceRecord]:
    return dict(_hala_visualization_2d_workspace_surface_record_items(bool(public_only)))


def hala_visualization_2d_workspace_surface_record(
    record_id: str,
    *,
    public_only: bool = False,
) -> Visualization2DWorkspaceSurfaceRecord:
    records = hala_visualization_2d_workspace_surface_records(public_only=public_only)
    try:
        return records[record_id]
    except KeyError as exc:
        raise KeyError(
            f"visualization workspace surface record missing archive record: {record_id}"
        ) from exc


def _hala_visualization_2d_workspace_archive_written_paths(
    *,
    public_only: bool,
) -> Dict[str, str]:
    from hala.visualization.visualization_assets import hala_visualization_2d_asset_names

    workflow_bundle_names = hala_visualization_2d_workflow_bundle_names(public_only=public_only)
    sample_packs = hala_visualization_2d_regression_sample_packs(public_only=public_only)
    written = {
        f"asset:{asset_name}": _hala_visualization_2d_archive_asset_relative_path(asset_name)
        for asset_name in hala_visualization_2d_asset_names()
    }
    written["asset:asset_manifest"] = "assets/asset_manifest.json"
    written.update(_hala_visualization_2d_archive_foundation_metadata_relative_paths())
    written.update(
        {
            "workspace_entry": "workspace_entry.json",
            "workspace_records": "workspace_records.json",
            "view_asset_load_plan": "data_ingress/view_asset_load_plan.json",
        }
    )
    written.update(
        {
            f"workflow_bundle:{sample_id}": f"workflow_bundles/{sample_id}.json"
            for sample_id in workflow_bundle_names
        }
    )
    written.update(
        {
            f"sample_pack:{item.sample_id}": f"sample_packs/{item.sample_id}.json"
            for item in sample_packs
        }
    )
    written.update(
        {
            f"workspace_surface:{key}": relative_path
            for key, relative_path in _hala_visualization_2d_workspace_surface_archive_assets().items()
        }
    )
    return written


@lru_cache(maxsize=2)
def _hala_visualization_2d_workspace_archive_manifest_cached(
    public_only: bool,
) -> Visualization2DWorkspaceArchiveManifest:
    sample_packs = hala_visualization_2d_regression_sample_packs(public_only=public_only)
    workspace_surface_sample = _hala_visualization_2d_workspace_surface_sample(
        public_only=public_only
    )
    root_path = Path("__hala_vis2d_workspace_archive_manifest__")
    written = {
        key: str(root_path / relative_path)
        for key, relative_path in _hala_visualization_2d_workspace_archive_written_paths(
            public_only=public_only
        ).items()
    }
    return _hala_visualization_2d_workspace_archive_manifest_from_written(
        written,
        root_path,
        public_only=public_only,
        workspace_surface_sample_id=workspace_surface_sample.sample_id,
        archived_sample_ids=tuple(item.sample_id for item in sample_packs),
    )


def hala_visualization_2d_workspace_archive_manifest(
    *,
    public_only: bool = False,
) -> Visualization2DWorkspaceArchiveManifest:
    return _hala_visualization_2d_workspace_archive_manifest_cached(bool(public_only))


def _hala_visualization_2d_workspace_archive_asset_map(
    asset_group: Visualization2DWorkspaceArchiveAssetGroup,
    *,
    public_only: bool,
) -> Mapping[str, str]:
    manifest = hala_visualization_2d_workspace_archive_manifest(public_only=public_only)
    group_mappings = {
        "workspace_assets": manifest.workspace_assets,
        "workflow_bundle_assets": manifest.workflow_bundle_assets,
        "sample_pack_assets": manifest.sample_pack_assets,
        "sample_archive_roots": manifest.sample_archive_roots,
        "workspace_surface_assets": manifest.workspace_surface_assets,
        "metadata_assets": manifest.metadata_assets,
        "governance_assets": manifest.governance_assets,
    }
    try:
        return group_mappings[asset_group]
    except KeyError as exc:
        raise KeyError(
            f"visualization workspace archive manifest missing asset group: {asset_group}"
        ) from exc


def hala_visualization_2d_workspace_archive_assets(
    asset_group: Visualization2DWorkspaceArchiveAssetGroup,
    *,
    public_only: bool = False,
) -> Dict[str, str]:
    return dict(
        _hala_visualization_2d_workspace_archive_asset_map(
            asset_group,
            public_only=bool(public_only),
        )
    )


def hala_visualization_2d_workspace_archive_asset(
    asset_group: Visualization2DWorkspaceArchiveAssetGroup,
    asset_id: str,
    *,
    public_only: bool = False,
) -> str:
    assets = _hala_visualization_2d_workspace_archive_asset_map(
        asset_group,
        public_only=bool(public_only),
    )
    try:
        return str(assets[asset_id])
    except KeyError as exc:
        raise KeyError(
            f"visualization workspace archive manifest missing {asset_group} entry: {asset_id}"
        ) from exc


_VIS2D_REQUIRED_VIEW_ASSET_LOAD_IDS = (
    "chart_object",
    "axis_config_table",
    "series_style_archive",
    "result_description_card",
    "result_object_package",
    "scene_cache_package",
    "template_validation_report",
    "preview_surface",
)


@lru_cache(maxsize=2)
def _hala_visualization_2d_view_asset_load_plan_cached(
    public_only: bool,
) -> Visualization2DViewAssetLoadPlan:
    workspace_entry = hala_visualization_2d_workspace_entry(public_only=public_only)
    manifest = hala_visualization_2d_workspace_archive_manifest(public_only=public_only)
    surface_records = hala_visualization_2d_workspace_surface_records(public_only=public_only)
    workflow_contracts = hala_visualization_2d_workflow_contracts()
    required_by_workflows = tuple(item.workflow_id for item in workflow_contracts)
    entries = []

    for asset_id in _VIS2D_REQUIRED_VIEW_ASSET_LOAD_IDS:
        asset_path = str(manifest.workspace_surface_assets.get(asset_id, ""))
        record = surface_records.get(asset_id)
        entries.append(
            Visualization2DViewAssetLoadEntry(
                asset_id=asset_id,
                asset_group="workspace_surface_assets",
                asset_path=asset_path,
                workspace_record_kind=record.kind if record is not None else "",
                sample_id=record.sample_id if record is not None else None,
                surface_id=record.surface_id if record is not None else None,
                required_by_workflows=required_by_workflows,
                integration_targets=workspace_entry.integration_targets,
                diagnostic_tags=_VIS2D_REQUIRED_DIAGNOSTIC_TAGS,
            )
        )

    missing_required_asset_ids = tuple(
        item.asset_id
        for item in entries
        if not item.asset_path or not item.workspace_record_kind
    )
    passed = not missing_required_asset_ids
    diagnostics = (
        DiagnosticRecord(
            code=(
                "HALA_VIS2D_VIEW_ASSET_LOAD_PLAN_READY"
                if passed
                else "HALA_VIS2D_VIEW_ASSET_LOAD_PLAN_INCOMPLETE"
            ),
            severity=(DiagnosticSeverity.INFO if passed else _vis2d_diagnostic_severity("error")),
            message=(
                "visualization 2d view assets are routed through the frozen workspace archive manifest"
                if passed
                else "visualization 2d view assets are missing required frozen workspace archive routes"
            ),
            context={
                "workspace_entry_id": workspace_entry.entry_id,
                "public_only": public_only,
                "missing_required_asset_ids": missing_required_asset_ids,
            },
        ),
    )
    return Visualization2DViewAssetLoadPlan(
        plan_id="visualization_2d_view_asset_load_plan.public"
        if public_only
        else "visualization_2d_view_asset_load_plan.all",
        stage=Visualization2DStage.FOUNDATION_FROZEN,
        workspace_entry_id=workspace_entry.entry_id,
        public_only=public_only,
        required_asset_ids=_VIS2D_REQUIRED_VIEW_ASSET_LOAD_IDS,
        missing_required_asset_ids=missing_required_asset_ids,
        load_entries=tuple(entries),
        integration_targets=workspace_entry.integration_targets,
        diagnostic_tags=_VIS2D_REQUIRED_DIAGNOSTIC_TAGS,
        passed=passed,
        diagnostics=diagnostics,
    )


def hala_visualization_2d_view_asset_load_plan(
    *,
    public_only: bool = False,
) -> Visualization2DViewAssetLoadPlan:
    return _hala_visualization_2d_view_asset_load_plan_cached(bool(public_only))


def hala_visualization_2d_archive_workspace(
    root: str | Path,
    *,
    public_only: bool = False,
) -> Dict[str, str]:
    from hala.visualization.visualization_assets import hala_visualization_2d_archive_assets

    root_path = Path(root)
    workflow_bundles = hala_visualization_2d_workflow_bundles(public_only=public_only)
    sample_packs = hala_visualization_2d_regression_sample_packs(public_only=public_only)
    workspace_entry = hala_visualization_2d_workspace_entry(public_only=public_only)
    workspace_surface_sample = _hala_visualization_2d_workspace_surface_sample(public_only=public_only)
    workspace_surface_package = hala_visualization_2d_acceptance_sample_package(
        workspace_surface_sample.sample_id
    )
    workspace_surface_scene_cache = hala_visualization_2d_scene_cache_package(
        f"{workspace_surface_package.package_id}_scene_cache",
        workspace_surface_package,
        render_strategy_id=workspace_surface_sample.render_strategy_id,
    )
    workspace_surface_acceptance_report = hala_visualization_2d_acceptance_report(
        workspace_surface_package,
        peak_render_time_ms=workspace_surface_sample.peak_render_time_ms,
        regression_pass_rate=workspace_surface_sample.regression_pass_rate,
    )
    written: Dict[str, str] = {}
    workspace_surface_key_aliases = {
        "plot_result_package": "result_object_package",
        "plot_scene_cache": "scene_cache_package",
        "plot_preview_svg": "preview_surface",
    }

    for name, path in hala_visualization_2d_archive_assets(root_path / "assets").items():
        written[f"asset:{name}"] = path

    for key, path in hala_visualization_2d_archive_result_object_package(
        root_path,
        workspace_surface_package,
        scene_cache_package=workspace_surface_scene_cache,
        acceptance_report=workspace_surface_acceptance_report,
    ).items():
        written[f"workspace_surface:{workspace_surface_key_aliases.get(key, key)}"] = path

    foundation_packet = hala_visualization_2d_foundation_packet()
    foundation_readiness = hala_visualization_2d_foundation_readiness()
    phase_progression = hala_visualization_2d_phase_progression()
    first_usable_readiness = hala_visualization_2d_first_usable_readiness_report()
    view_asset_load_plan = hala_visualization_2d_view_asset_load_plan(public_only=public_only)
    written.update(_hala_visualization_2d_archive_foundation_metadata(root_path))
    written["view_asset_load_plan"] = _write_json_asset(
        root_path / "data_ingress" / "view_asset_load_plan.json",
        view_asset_load_plan.to_dict(),
    )

    for workflow_bundle in workflow_bundles:
        written[f"workflow_bundle:{workflow_bundle.sample_id}"] = _write_json_asset(
            root_path / "workflow_bundles" / f"{workflow_bundle.sample_id}.json",
            workflow_bundle.to_dict(),
        )

    for sample_pack in sample_packs:
        written[f"sample_pack:{sample_pack.sample_id}"] = _write_json_asset(
            root_path / "sample_packs" / f"{sample_pack.sample_id}.json",
            sample_pack.to_dict(),
        )
        sample_written = hala_visualization_2d_archive_acceptance_sample(
            root_path / "samples",
            sample_pack.sample_id,
        )
        for key, path in sample_written.items():
            written[f"sample:{sample_pack.sample_id}:{key}"] = path

    written["workspace_entry"] = _write_json_asset(
        root_path / "workspace_entry.json",
        workspace_entry.to_dict(),
    )
    written["workspace_records"] = _write_json_asset(
        root_path / "workspace_records.json",
        {
            "workspace_entry": workspace_entry.to_workspace_record(),
            "foundation_packet": foundation_packet.to_workspace_record(),
            "foundation_readiness": foundation_readiness.to_workspace_record(),
            "phase_progression": _workspace_record(
                "visualization_2d_phase_progression",
                HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
                tuple(item.to_dict() for item in phase_progression),
            ),
            "first_usable_readiness_report": first_usable_readiness.to_workspace_record(),
            "view_asset_load_plan": view_asset_load_plan.to_workspace_record(),
            **{
                key: item.to_dict()
                for key, item in _hala_visualization_2d_workspace_surface_records(
                    workspace_entry,
                    workspace_surface_sample.sample_id,
                ).items()
            },
            "workflow_bundles": [item.to_workspace_record() for item in workflow_bundles],
            "sample_packs": [item.to_workspace_record() for item in sample_packs],
        },
    )
    archive_manifest = _hala_visualization_2d_workspace_archive_manifest_from_written(
        written,
        root_path,
        public_only=public_only,
        workspace_surface_sample_id=workspace_surface_sample.sample_id,
        archived_sample_ids=tuple(item.sample_id for item in sample_packs),
    )
    written["archive_manifest"] = _write_json_asset(
        root_path / "archive_manifest.json",
        archive_manifest.to_dict(),
    )
    return written


def hala_visualization_2d_archive_workspace_filtered(
    root: str | Path,
    public_only: bool,
) -> Dict[str, str]:
    return hala_visualization_2d_archive_workspace(root, public_only=public_only)


def hala_visualization_2d_archive_public_workspace(
    root: str | Path,
) -> Dict[str, str]:
    return hala_visualization_2d_archive_workspace(root, public_only=True)


def hala_visualization_2d_regression_gallery_package() -> Visualization2DResultObjectPackage:
    np_mod = _require_numpy()
    x = np_mod.linspace(-3.0, 3.0, 49, dtype=np_mod.float64)
    profile = np_mod.exp(-(x ** 2)) * np_mod.sin(3.0 * x)
    envelope = np_mod.exp(-(x ** 2))
    profile_series = hala_visualization_2d_series_binding(
        "regression_profile",
        x,
        profile,
        label="regression profile",
    )
    envelope_series = hala_visualization_2d_series_binding(
        "regression_envelope",
        x,
        envelope,
        label="regression envelope",
    )
    chart = hala_visualization_2d_chart_object(
        "vis2d_regression_gallery_chart",
        "Regression Gallery Baseline",
        Visualization2DPlotKind.LINE,
        (profile_series, envelope_series),
        x_axis_id="distance_axis",
        y_axis_id="normalized_response_axis",
    )
    axis_config = hala_visualization_2d_axis_config_table(
        "vis2d_regression_gallery_axis",
        x_label="Normalized Distance",
        y_label="Response",
        x_limits=(float(x[0]), float(x[-1])),
        y_limits=(-1.1, 1.1),
    )
    style_archive = hala_visualization_2d_series_style_archive(
        "vis2d_regression_gallery_styles",
        (
            hala_visualization_2d_style_entry(
                "regression_profile",
                label="regression profile",
                color_hex=_VIS2D_DEFAULT_COLORS[4],
            ),
            hala_visualization_2d_style_entry(
                "regression_envelope",
                label="regression envelope",
                color_hex=_VIS2D_DEFAULT_COLORS[5],
                line_style=Visualization2DLineStyle.DASH,
            ),
        ),
    )
    description = hala_visualization_2d_result_description_card(
        "vis2d_regression_gallery_card",
        title="Visual Regression Baseline Gallery",
        summary="An internal baseline package used to freeze rendering and explanation regressions.",
        interpretation="The package keeps visual regression assets on the formal chart, axis, style, and description path instead of ad-hoc scripts.",
        scenario="visual_regression_and_sample_gallery",
        evidence_assets=("visual_regression_gallery/baseline_gallery",),
    )
    return hala_visualization_2d_result_object_package(
        "vis2d_regression_gallery_package",
        chart,
        axis_config,
        style_archive,
        description,
    )


def hala_visualization_2d_acceptance_samples(
    *,
    public_only: bool = False,
) -> Tuple[Visualization2DAcceptanceSample, ...]:
    samples = (
        Visualization2DAcceptanceSample(
            sample_id="vis2d_teaching_sample_case",
            stage=Visualization2DStage.FOUNDATION_FROZEN,
            scenario="two_d_scientific_plot_teaching_sample",
            workflow_id="render_strategy_and_graphic_configuration",
            sample_builder_id="teaching_sample",
            asset_path="visual_regression_gallery/vis2d_teaching_sample",
            render_strategy_id="cpu_reference",
            peak_render_time_ms=12.0,
            regression_pass_rate=1.0,
            expected_diagnostic_tags=(
                "runtime.error_model",
                "runtime.diagnostic_tags",
                "array.tensor_sparse_container",
            ),
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
            public_example=True,
        ),
        Visualization2DAcceptanceSample(
            sample_id="vis3d_reproduction_slice_case",
            stage=Visualization2DStage.FOUNDATION_FROZEN,
            scenario="three_d_visualization_research_reproduction_experiment",
            workflow_id="render_strategy_and_graphic_configuration",
            sample_builder_id="reproduction_sample",
            asset_path="visual_regression_gallery/vis3d_reproduction_slice_report",
            render_strategy_id="cpu_reference",
            peak_render_time_ms=18.0,
            regression_pass_rate=1.0,
            expected_diagnostic_tags=(
                "runtime.error_model",
                "runtime.diagnostic_tags",
                "array.tensor_sparse_container",
            ),
            commitment=Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
            public_example=True,
        ),
        Visualization2DAcceptanceSample(
            sample_id="vis2d_regression_gallery_case",
            stage=Visualization2DStage.FOUNDATION_FROZEN,
            scenario="visual_regression_and_sample_gallery",
            workflow_id="data_ingress_and_view_asset_loading",
            sample_builder_id="regression_gallery",
            asset_path="visual_regression_gallery/baseline_gallery",
            render_strategy_id="cpu_reference",
            peak_render_time_ms=20.0,
            regression_pass_rate=1.0,
            expected_diagnostic_tags=(
                "runtime.error_model",
                "runtime.diagnostic_tags",
                "array.tensor_sparse_container",
            ),
            commitment=Visualization2DCommitmentLevel.INTERNAL_VALIDATION,
            public_example=False,
        ),
    )
    if public_only:
        return tuple(sample for sample in samples if sample.public_example)
    return samples


def hala_visualization_2d_acceptance_sample_names(
    *,
    public_only: bool = False,
) -> Tuple[str, ...]:
    return tuple(sample.sample_id for sample in hala_visualization_2d_acceptance_samples(public_only=public_only))


def hala_visualization_2d_public_acceptance_sample_names() -> Tuple[str, ...]:
    return hala_visualization_2d_acceptance_sample_names(public_only=True)


def hala_visualization_2d_acceptance_sample(
    sample_id: str,
    *,
    public_only: bool = False,
) -> Visualization2DAcceptanceSample:
    for sample in hala_visualization_2d_acceptance_samples(public_only=public_only):
        if sample.sample_id == sample_id:
            return sample
    visibility = "public " if public_only else ""
    raise KeyError(f"unknown {visibility}visualization acceptance sample: {sample_id}")


def hala_visualization_2d_acceptance_sample_package(
    sample_id: str,
    *,
    public_only: bool = False,
) -> Visualization2DResultObjectPackage:
    builders = {
        "teaching_sample": hala_visualization_2d_teaching_sample_package,
        "reproduction_sample": hala_visualization_2d_reproduction_sample_package,
        "regression_gallery": hala_visualization_2d_regression_gallery_package,
    }
    sample = hala_visualization_2d_acceptance_sample(
        sample_id,
        public_only=public_only,
    )
    return builders[sample.sample_builder_id]()


def hala_visualization_2d_acceptance_sample_report(
    sample_id: str,
    *,
    public_only: bool = False,
) -> Visualization2DAcceptanceReport:
    sample = hala_visualization_2d_acceptance_sample(
        sample_id,
        public_only=public_only,
    )
    return hala_visualization_2d_acceptance_report(
        hala_visualization_2d_acceptance_sample_package(
            sample_id,
            public_only=public_only,
        ),
        peak_render_time_ms=sample.peak_render_time_ms,
        regression_pass_rate=sample.regression_pass_rate,
    )


def hala_visualization_2d_workflow_bundle(
    sample_id: str,
    *,
    public_only: bool = False,
) -> Visualization2DWorkflowBundle:
    contract_map = {
        contract.workflow_id: contract
        for contract in hala_visualization_2d_workflow_contracts()
    }
    sample = hala_visualization_2d_acceptance_sample(
        sample_id,
        public_only=public_only,
    )
    contract = contract_map.get(sample.workflow_id)
    if contract is None:
        raise KeyError(f"unknown visualization workflow contract: {sample.workflow_id}")

    package = hala_visualization_2d_acceptance_sample_package(
        sample_id,
        public_only=public_only,
    )
    scene_cache_package = hala_visualization_2d_scene_cache_package(
        f"{package.package_id}_scene_cache",
        package,
        render_strategy_id=sample.render_strategy_id,
    )
    acceptance_report = hala_visualization_2d_acceptance_report(
        package,
        peak_render_time_ms=sample.peak_render_time_ms,
        regression_pass_rate=sample.regression_pass_rate,
    )
    diagnostics = list(package.diagnostics)
    diagnostics.extend(scene_cache_package.diagnostics)
    diagnostics.extend(acceptance_report.diagnostics)
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_VIS2D_WORKFLOW_BUNDLE_READY",
            severity=DiagnosticSeverity.INFO,
            message=f"{contract.display_name} is frozen as a formal 2d scientific visualization workflow bundle",
            context={
                "sample_id": sample.sample_id,
                "workflow_id": contract.workflow_id,
                "reference_profile": contract.reference_profile,
                "integration_targets": list(_VIS2D_INTEGRATION_TARGETS),
            },
        )
    )
    workflow_bundle = Visualization2DWorkflowBundle(
        workflow_id=contract.workflow_id,
        display_name=contract.display_name,
        sample_id=sample.sample_id,
        scenario=sample.scenario,
        reference_profile=contract.reference_profile,
        result_object_package=package,
        scene_cache_package=scene_cache_package,
        acceptance_report=acceptance_report,
        integration_targets=_VIS2D_INTEGRATION_TARGETS,
        diagnostics=tuple(diagnostics),
        asset_path=(
            "visualization_result_object_pack/workflow_bundle/"
            f"{sample.sample_id}.{contract.workflow_id}"
        ),
    )
    _hala_visualization_2d_validate_workflow_bundle_template(workflow_bundle)
    return workflow_bundle


def hala_visualization_2d_workflow_bundle_names(
    *,
    public_only: bool = False,
) -> Tuple[str, ...]:
    return hala_visualization_2d_acceptance_sample_names(public_only=public_only)


def hala_visualization_2d_public_workflow_bundle_names() -> Tuple[str, ...]:
    return hala_visualization_2d_workflow_bundle_names(public_only=True)


def hala_visualization_2d_workflow_bundles(
    *,
    public_only: bool = False,
) -> Tuple[Visualization2DWorkflowBundle, ...]:
    return tuple(
        hala_visualization_2d_workflow_bundle(
            sample_id,
            public_only=public_only,
        )
        for sample_id in hala_visualization_2d_workflow_bundle_names(public_only=public_only)
    )


def hala_visualization_2d_public_workflow_bundles() -> Tuple[Visualization2DWorkflowBundle, ...]:
    return hala_visualization_2d_workflow_bundles(public_only=True)


def hala_visualization_2d_regression_sample_pack(
    sample_id: str,
    *,
    public_only: bool = False,
) -> Visualization2DRegressionSamplePack:
    workflow_bundle = hala_visualization_2d_workflow_bundle(
        sample_id,
        public_only=public_only,
    )
    sample = hala_visualization_2d_acceptance_sample(
        sample_id,
        public_only=public_only,
    )
    if (
        workflow_bundle.result_object_package is None
        or workflow_bundle.scene_cache_package is None
        or workflow_bundle.acceptance_report is None
    ):
        raise ValueError(f"sample {sample_id} does not yield a complete visualization workflow bundle")

    diagnostics = list(workflow_bundle.diagnostics)
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_VIS2D_REGRESSION_SAMPLE_PACK_READY",
            severity=DiagnosticSeverity.INFO,
            message="a frozen regression sample pack is ready for workspace, scheduler, and project integration",
            context={
                "sample_id": sample.sample_id,
                "workflow_id": sample.workflow_id,
                "public": bool(sample.public_example),
            },
        )
    )
    return Visualization2DRegressionSamplePack(
        pack_id=f"vis2d_sample_pack.{sample.sample_id}",
        sample_id=sample.sample_id,
        scenario=sample.scenario,
        workflow_id=sample.workflow_id,
        reference_profile=workflow_bundle.reference_profile,
        public=bool(sample.public_example),
        workflow_bundles=(workflow_bundle,),
        result_object_package=workflow_bundle.result_object_package,
        scene_cache_package=workflow_bundle.scene_cache_package,
        acceptance_report=workflow_bundle.acceptance_report,
        diagnostics=tuple(diagnostics),
        asset_path=f"visual_regression_gallery/regression_sample_pack/{sample.sample_id}",
    )


def hala_visualization_2d_regression_sample_packs(
    *,
    public_only: bool = False,
) -> Tuple[Visualization2DRegressionSamplePack, ...]:
    return tuple(
        hala_visualization_2d_regression_sample_pack(
            sample_id,
            public_only=public_only,
        )
        for sample_id in hala_visualization_2d_workflow_bundle_names(public_only=public_only)
    )


def hala_visualization_2d_public_regression_sample_packs() -> Tuple[Visualization2DRegressionSamplePack, ...]:
    return hala_visualization_2d_regression_sample_packs(public_only=True)


def hala_visualization_2d_foundation_packet() -> Visualization2DFoundationPacket:
    surface_packet = visualization_surface_packet()
    bridge_plan = hala_visualization_2d_external_bridge_plan()
    formal_asset_packs = hala_visualization_2d_formal_asset_packs()
    acceptance_samples = hala_visualization_2d_acceptance_samples()
    stage_deliverables = hala_visualization_2d_stage_deliverables()
    external_bridges = hala_visualization_2d_external_bridges()
    foundation_backflow_targets = hala_visualization_2d_foundation_backflow_targets()
    diagnostics = list(surface_packet.diagnostics)
    diagnostics.extend(bridge_plan.diagnostics)
    diagnostics.extend(
        (
            DiagnosticRecord(
                code="HALA_VIS2D_FOUNDATION_FROZEN",
                severity=DiagnosticSeverity.INFO,
                message="2d scientific visualization freezes formal objects, shared asset packs, and whole-machine integration targets",
                context={
                    "formal_asset_packs": [item.pack_id for item in formal_asset_packs],
                    "integration_targets": list(_VIS2D_INTEGRATION_TARGETS),
                },
            ),
            DiagnosticRecord(
                code="HALA_VIS2D_STAGE_DELIVERABLES_FROZEN",
                severity=DiagnosticSeverity.INFO,
                message="foundation deliverables cover function, performance, diagnostics, documentation, templates, public samples, and integration",
                context={"deliverable_count": len(stage_deliverables)},
            ),
            DiagnosticRecord(
                code="HALA_VIS2D_ACCEPTANCE_SAMPLES_FROZEN",
                severity=DiagnosticSeverity.INFO,
                message="acceptance samples are frozen before first usable capability promotion",
                context={"sample_ids": [item.sample_id for item in acceptance_samples]},
            ),
            DiagnosticRecord(
                code="HALA_VIS2D_DOCUMENT02_BACKFLOW_FROZEN",
                severity=DiagnosticSeverity.INFO,
                message="shared reuse points and document-02 writeback targets are frozen before cross-module expansion",
                context={"backflow_target_count": len(foundation_backflow_targets)},
            ),
        )
    )
    diagnostics.extend(
        (
            DiagnosticRecord(
                code="HALA_VIS2D_REFERENCE_MATLAB_GRAPHICS",
                severity=DiagnosticSeverity.INFO,
                message="MATLAB Graphics is used as a workflow reference instead of an implementation dependency",
                context={"reference_profile": "matlab_graphics_workflow_reference"},
            ),
            DiagnosticRecord(
                code="HALA_VIS2D_REFERENCE_MATHEMATICA",
                severity=DiagnosticSeverity.INFO,
                message="Mathematica Notebook visualizations define the explanation threshold only",
                context={"reference_profile": "mathematica_notebook_visual_explanation_threshold"},
            ),
            DiagnosticRecord(
                code="HALA_VIS2D_REFERENCE_VTK",
                severity=DiagnosticSeverity.INFO,
                message="VTK defines the interpretation and template threshold only",
                context={"reference_profile": "vtk_visual_result_interpretation_threshold"},
            ),
        )
    )
    return Visualization2DFoundationPacket(
        packet=HALA_VISUALIZATION_2D_FOUNDATION_PACKET,
        stage=Visualization2DStage.FOUNDATION_FROZEN,
        surface_packet=surface_packet,
        public_capabilities=_VIS2D_PUBLIC_CAPABILITIES,
        internal_validation_capabilities=_VIS2D_INTERNAL_VALIDATION_CAPABILITIES,
        formal_objects=hala_visualization_2d_formal_objects(),
        formal_asset_packs=formal_asset_packs,
        workflows=hala_visualization_2d_workflow_contracts(),
        acceptance_gates=hala_visualization_2d_acceptance_gates(),
        acceptance_samples=acceptance_samples,
        template_assets=hala_visualization_2d_template_assets(),
        stage_deliverables=stage_deliverables,
        external_bridges=external_bridges,
        bridge_plan=bridge_plan,
        asset_paths=_VIS2D_ASSET_PATHS,
        runtime_alignment=_VIS2D_RUNTIME_ALIGNMENT,
        shared_foundation_alignment=dict(_VIS2D_SHARED_FOUNDATION_ALIGNMENT),
        integration_targets=_VIS2D_INTEGRATION_TARGETS,
        reference_profiles=_VIS2D_REFERENCE_PROFILES,
        hardware_evaluation_lanes=_VIS2D_HARDWARE_EVALUATION_LANES,
        foundation_backflow_targets=foundation_backflow_targets,
        diagnostics=tuple(diagnostics),
        public_sample_ids=hala_visualization_2d_public_sample_ids(),
        stage_exit_criteria=hala_visualization_2d_stage_exit_criteria(),
    )


def _acceptance_sample_passed_for_readiness(sample: Visualization2DAcceptanceSample) -> bool:
    if np is not None:
        return hala_visualization_2d_acceptance_sample_report(sample.sample_id).passed

    metrics = {
        "functional_completeness_ratio": min(1.0, float(sample.regression_pass_rate)),
        "finite_value_ratio": 1.0,
        "peak_render_time_ms": float(sample.peak_render_time_ms),
    }
    for gate in hala_visualization_2d_acceptance_gates():
        measured_value = float(metrics[gate.metric_id])
        if gate.comparator == ">=" and measured_value < gate.threshold:
            return False
        if gate.comparator == "<=" and measured_value > gate.threshold:
            return False
    return True


@lru_cache(maxsize=1)
def hala_visualization_2d_foundation_readiness() -> Visualization2DFoundationReadiness:
    packet = hala_visualization_2d_foundation_packet()
    backflow_contract = hala_visualization_2d_backflow_contract()
    commitments = hala_visualization_2d_capability_commitments()
    workspace_templates = hala_visualization_2d_workspace_templates()
    whole_machine_routes = workspace_templates.whole_machine_entries
    performance_baseline = hala_visualization_2d_performance_baseline()
    relationship_contracts = hala_visualization_2d_relationship_contracts()

    public_commitment_ids = {
        item.capability_id
        for item in commitments
        if item.current_commitment is Visualization2DCommitmentLevel.PUBLIC_MAINLINE
    }
    internal_commitment_ids = {
        item.capability_id
        for item in commitments
        if item.current_commitment is Visualization2DCommitmentLevel.INTERNAL_VALIDATION
    }
    public_capability_count = len(packet.public_capabilities)
    internal_validation_capability_count = len(packet.internal_validation_capabilities)
    public_capability_coverage_ratio = _vis2d_coverage_ratio(
        sum(1 for capability_id in packet.public_capabilities if capability_id in public_commitment_ids),
        public_capability_count,
    )
    internal_validation_coverage_ratio = _vis2d_coverage_ratio(
        sum(
            1
            for capability_id in packet.internal_validation_capabilities
            if capability_id in internal_commitment_ids
        ),
        internal_validation_capability_count,
    )

    formal_object_templates = {item.object_id for item in workspace_templates.formal_object_templates}
    formal_object_ids = {item.object_id for item in packet.formal_objects}
    formal_object_coverage_ratio = _vis2d_coverage_ratio(
        len(formal_object_ids & formal_object_templates),
        len(formal_object_ids),
    )

    workflow_ids = {item.workflow_id for item in packet.workflows}
    workflow_coverage_ratio = _vis2d_coverage_ratio(
        len(workflow_ids & set(_VIS2D_PUBLIC_OPERATIONS)),
        len(_VIS2D_PUBLIC_OPERATIONS),
    )

    required_deliverable_categories = {
        "function",
        "performance",
        "diagnostics",
        "documentation",
        "templates",
        "public_samples",
        "integration",
    }
    stage_deliverable_categories = {item.category for item in packet.stage_deliverables}
    stage_deliverable_coverage_ratio = _vis2d_coverage_ratio(
        len(stage_deliverable_categories & required_deliverable_categories),
        len(required_deliverable_categories),
    )

    baseline_sample_ids = {
        item.sample_id
        for item in performance_baseline.baseline_profiles
        if item.sample_id
    }
    acceptance_sample_ids = {item.sample_id for item in packet.acceptance_samples}
    acceptance_sample_coverage_ratio = _vis2d_coverage_ratio(
        len(acceptance_sample_ids & baseline_sample_ids),
        len(acceptance_sample_ids),
    )

    public_sample_ids = set(packet.public_sample_ids)
    public_acceptance_samples = tuple(
        item for item in packet.acceptance_samples if item.public_example
    )
    public_sample_coverage_ratio = _vis2d_coverage_ratio(
        len({item.sample_id for item in public_acceptance_samples} & public_sample_ids),
        len(public_sample_ids),
    )

    route_ids = {item.entry_id for item in whole_machine_routes}
    whole_machine_route_coverage_ratio = _vis2d_coverage_ratio(
        len(route_ids & set(packet.integration_targets)),
        len(packet.integration_targets),
    )

    declared_backflow_targets = set(backflow_contract.foundation_backflow_targets)
    packet_backflow_targets = set(packet.foundation_backflow_targets)
    foundation_backflow_target_coverage_ratio = _vis2d_coverage_ratio(
        len(packet_backflow_targets & declared_backflow_targets),
        len(packet_backflow_targets),
    )

    shared_reuse_points = backflow_contract.shared_foundation_reuse_points
    shared_reuse_point_coverage_ratio = _vis2d_coverage_ratio(
        sum(
            1
            for point in shared_reuse_points
            if point.writeback_target in declared_backflow_targets
            and bool(point.reuse_kind)
            and set(point.workflow_lanes).issubset(workflow_ids)
            and set(point.required_objects).issubset(formal_object_ids)
        ),
        len(shared_reuse_points),
    )

    bridge_complete = sum(
        1
        for item in packet.external_bridges
        if item.scope.strip() and item.replacement_plan.strip() and item.exit_condition.strip()
    )
    if packet.bridge_plan.active_bridge and packet.bridge_plan.exit_conditions:
        bridge_complete += 1
    bridge_exit_coverage_ratio = _vis2d_coverage_ratio(
        bridge_complete,
        len(packet.external_bridges) + 1,
    )

    shared_foundation_alignment_ratio = _vis2d_coverage_ratio(
        len(set(packet.shared_foundation_alignment.items()) & set(_VIS2D_SHARED_FOUNDATION_ALIGNMENT.items())),
        len(_VIS2D_SHARED_FOUNDATION_ALIGNMENT),
    )

    reference_relationships = {
        item.reference_profile
        for item in relationship_contracts.reference_relationships
        if item.reference_profile
    }
    reference_profile_coverage_ratio = _vis2d_coverage_ratio(
        len(set(packet.reference_profiles) & reference_relationships),
        len(packet.reference_profiles),
    )

    acceptance_passes = tuple(
        _acceptance_sample_passed_for_readiness(item)
        for item in packet.acceptance_samples
    )
    public_passes = tuple(
        passed
        for sample, passed in zip(packet.acceptance_samples, acceptance_passes)
        if sample.public_example
    )
    public_acceptance_pass_ratio = _vis2d_coverage_ratio(
        sum(int(passed) for passed in public_passes),
        len(public_passes),
    )
    acceptance_pass_ratio = _vis2d_coverage_ratio(
        sum(int(passed) for passed in acceptance_passes),
        len(acceptance_passes),
    )

    gate_statuses = {
        "public_capability_commitments_frozen": public_capability_coverage_ratio >= 1.0,
        "internal_validation_split_frozen": internal_validation_coverage_ratio >= 1.0,
        "formal_object_semantics_frozen": formal_object_coverage_ratio >= 1.0,
        "workflow_coverage_frozen": workflow_coverage_ratio >= 1.0,
        "stage_deliverables_complete": stage_deliverable_coverage_ratio >= 1.0,
        "acceptance_samples_frozen": acceptance_sample_coverage_ratio >= 1.0,
        "public_sample_routing_frozen": public_sample_coverage_ratio >= 1.0,
        "whole_machine_routes_frozen": whole_machine_route_coverage_ratio >= 1.0,
        "foundation_backflow_targets_frozen": foundation_backflow_target_coverage_ratio >= 1.0,
        "shared_reuse_points_frozen": shared_reuse_point_coverage_ratio >= 1.0,
        "bridge_exit_plans_frozen": bridge_exit_coverage_ratio >= 1.0,
        "shared_foundation_alignment_frozen": shared_foundation_alignment_ratio >= 1.0,
        "reference_profiles_frozen": reference_profile_coverage_ratio >= 1.0,
        "public_acceptance_gates_passed": public_acceptance_pass_ratio >= 1.0,
        "acceptance_gates_passed": acceptance_pass_ratio >= 1.0,
    }
    blocking_items = tuple(
        name
        for name, passed in gate_statuses.items()
        if not passed
    )
    promotion_ready = not blocking_items
    diagnostics = [
        DiagnosticRecord(
            code="HALA_VIS2D_FOUNDATION_READINESS",
            severity=DiagnosticSeverity.INFO,
            message="the 2d scientific visualization foundation readiness report summarizes freeze coverage across commitments, samples, routes, and bridge exits",
            context={
                "packet": packet.packet,
                "promotion_target": packet.bridge_plan.replacement_stage.value,
                "promotion_ready": promotion_ready,
                "blocking_items": list(blocking_items),
            },
        ),
        DiagnosticRecord(
            code="HALA_VIS2D_FOUNDATION_READINESS_RATIOS",
            severity=DiagnosticSeverity.INFO,
            message="foundation readiness ratios confirm how much of the frozen scope is covered by formal commitments and archived evidence",
            context={
                "public_capability_coverage_ratio": public_capability_coverage_ratio,
                "formal_object_coverage_ratio": formal_object_coverage_ratio,
                "workflow_coverage_ratio": workflow_coverage_ratio,
                "stage_deliverable_coverage_ratio": stage_deliverable_coverage_ratio,
                "whole_machine_route_coverage_ratio": whole_machine_route_coverage_ratio,
                "foundation_backflow_target_coverage_ratio": foundation_backflow_target_coverage_ratio,
                "shared_reuse_point_coverage_ratio": shared_reuse_point_coverage_ratio,
                "bridge_exit_coverage_ratio": bridge_exit_coverage_ratio,
                "public_acceptance_pass_ratio": public_acceptance_pass_ratio,
            },
        ),
    ]
    if np is None:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_VIS2D_FOUNDATION_READINESS_ASSET_FALLBACK",
                severity=DiagnosticSeverity.INFO,
                message="foundation readiness derived acceptance evidence from frozen sample metadata because numpy-backed sample builders are unavailable",
                context={"acceptance_sample_count": len(packet.acceptance_samples)},
            )
        )
    if blocking_items:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_VIS2D_FOUNDATION_READINESS_BLOCKED",
                severity=DiagnosticSeverity.WARNING,
                message="the 2d scientific visualization foundation is not ready to promote because one or more freeze gates are still incomplete",
                context={"blocking_items": list(blocking_items)},
            )
        )
    else:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_VIS2D_FOUNDATION_READY_FOR_FIRST_USABLE",
                severity=DiagnosticSeverity.INFO,
                message="the 2d scientific visualization foundation is ready to promote into the first usable capability stage",
                context={
                    "promotion_target": packet.bridge_plan.replacement_stage.value,
                    "whole_machine_routes": [item.entry_id for item in whole_machine_routes],
                },
            )
        )

    return Visualization2DFoundationReadiness(
        packet=packet.packet,
        current_stage=packet.stage,
        promotion_target=packet.bridge_plan.replacement_stage,
        public_capability_count=public_capability_count,
        internal_validation_capability_count=internal_validation_capability_count,
        formal_object_count=len(packet.formal_objects),
        workflow_count=len(packet.workflows),
        stage_deliverable_count=len(packet.stage_deliverables),
        acceptance_sample_count=len(packet.acceptance_samples),
        public_sample_count=len(public_sample_ids),
        whole_machine_route_count=len(whole_machine_routes),
        foundation_backflow_target_count=len(packet.foundation_backflow_targets),
        shared_reuse_point_count=len(shared_reuse_points),
        public_capability_coverage_ratio=public_capability_coverage_ratio,
        internal_validation_coverage_ratio=internal_validation_coverage_ratio,
        formal_object_coverage_ratio=formal_object_coverage_ratio,
        workflow_coverage_ratio=workflow_coverage_ratio,
        stage_deliverable_coverage_ratio=stage_deliverable_coverage_ratio,
        acceptance_sample_coverage_ratio=acceptance_sample_coverage_ratio,
        public_sample_coverage_ratio=public_sample_coverage_ratio,
        whole_machine_route_coverage_ratio=whole_machine_route_coverage_ratio,
        foundation_backflow_target_coverage_ratio=foundation_backflow_target_coverage_ratio,
        shared_reuse_point_coverage_ratio=shared_reuse_point_coverage_ratio,
        bridge_exit_coverage_ratio=bridge_exit_coverage_ratio,
        shared_foundation_alignment_ratio=shared_foundation_alignment_ratio,
        reference_profile_coverage_ratio=reference_profile_coverage_ratio,
        public_acceptance_pass_ratio=public_acceptance_pass_ratio,
        acceptance_pass_ratio=acceptance_pass_ratio,
        gate_statuses=gate_statuses,
        blocking_items=blocking_items,
        promotion_ready=promotion_ready,
        diagnostics=tuple(diagnostics),
    )


@lru_cache(maxsize=1)
def hala_visualization_2d_phase_progression() -> Tuple[Visualization2DPhaseProgressionStep, ...]:
    return (
        Visualization2DPhaseProgressionStep(
            stage=Visualization2DStage.FOUNDATION_FROZEN,
            focus="freeze formal chart, axis, style, explanation, routing, and governance contracts before capability promotion",
        ),
        Visualization2DPhaseProgressionStep(
            stage=Visualization2DStage.FIRST_USABLE_CAPABILITY,
            focus="promote native result archive, scene cache, regression gallery preview, and retire the optional matplotlib preview bridge",
        ),
        Visualization2DPhaseProgressionStep(
            stage=Visualization2DStage.CROSS_MODULE_COORDINATION,
            focus="expand the frozen visualization surface across desktop shell, task scheduler, project space, and document-02 writeback reuse",
        ),
        Visualization2DPhaseProgressionStep(
            stage=Visualization2DStage.PERFORMANCE_CLOSURE,
            focus="close avx2, avx512, and cuda evaluation lanes with stable preview throughput and regression baselines",
        ),
    )


@lru_cache(maxsize=1)
def hala_visualization_2d_first_usable_readiness_report() -> Visualization2DFirstUsableReadinessReport:
    packet = hala_visualization_2d_foundation_packet()
    foundation_readiness = hala_visualization_2d_foundation_readiness()
    target_stage = packet.bridge_plan.replacement_stage
    target_step = next(
        (item for item in hala_visualization_2d_phase_progression() if item.stage == target_stage),
        None,
    )
    required_deliverable_categories = (
        "function",
        "performance",
        "diagnostics",
        "documentation",
        "templates",
        "public_samples",
        "integration",
    )
    delivered_categories = {item.category for item in packet.stage_deliverables}
    missing_delivery_categories = tuple(
        category
        for category in required_deliverable_categories
        if category not in delivered_categories
    )
    pending_promotion_capability_ids = tuple(
        sorted(
            item.capability_id
            for item in hala_visualization_2d_capability_commitments()
            if item.delivery_stage == packet.stage and item.promotion_stage == target_stage
        )
    )
    blocking_bridge_ids = tuple(
        sorted(item.bridge_id for item in packet.external_bridges if item.bridge_id)
    )
    blocking_reasons = []
    if not foundation_readiness.promotion_ready:
        blocking_reasons.append("foundation_readiness")
    if not foundation_readiness.acceptance_pass_ratio >= 1.0:
        blocking_reasons.append("acceptance_evidence")
    if not pending_promotion_capability_ids:
        blocking_reasons.append("promotion_candidates")
    if missing_delivery_categories:
        blocking_reasons.append("delivery_categories")
    if blocking_bridge_ids:
        blocking_reasons.append("external_bridges")

    diagnostics = [
        DiagnosticRecord(
            code="HALA_VIS2D_FIRST_USABLE_READINESS",
            severity=DiagnosticSeverity.INFO,
            message="the first usable capability readiness report tracks which frozen capabilities and bridge exits are still blocking promotion",
            context={
                "packet": packet.packet,
                "target_stage": target_stage.value,
                "pending_promotion_capability_ids": list(pending_promotion_capability_ids),
                "blocking_bridge_ids": list(blocking_bridge_ids),
            },
        )
    ]
    if blocking_reasons:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_VIS2D_FIRST_USABLE_BLOCKED",
                severity=DiagnosticSeverity.WARNING,
                message="the first usable capability stage remains blocked until the bridge exits and promotion prerequisites are cleared",
                context={"blocking_reasons": list(blocking_reasons)},
            )
        )
    else:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_VIS2D_FIRST_USABLE_READY",
                severity=DiagnosticSeverity.INFO,
                message="the first usable capability stage is ready to promote because frozen evidence, deliverables, and bridge exits are aligned",
                context={"target_stage_focus": target_step.focus if target_step is not None else ""},
            )
        )

    return Visualization2DFirstUsableReadinessReport(
        packet=packet.packet,
        current_stage=packet.stage,
        target_stage=target_stage,
        target_stage_focus=target_step.focus if target_step is not None else "",
        status="ready" if not blocking_reasons else "blocked",
        foundation_ready=foundation_readiness.promotion_ready,
        acceptance_all_passed=foundation_readiness.acceptance_pass_ratio >= 1.0,
        public_capability_count=len(packet.public_capabilities),
        internal_validation_capability_count=len(packet.internal_validation_capabilities),
        deliverable_count=len(packet.stage_deliverables),
        external_bridge_count=len(packet.external_bridges),
        whole_machine_route_count=len(hala_visualization_2d_whole_machine_routes()),
        integration_target_count=len(packet.integration_targets),
        reference_profile_count=len(packet.reference_profiles),
        hardware_evaluation_lane_count=len(packet.hardware_evaluation_lanes),
        pending_promotion_capability_ids=pending_promotion_capability_ids,
        blocking_bridge_ids=blocking_bridge_ids,
        missing_delivery_categories=missing_delivery_categories,
        blocking_reasons=tuple(blocking_reasons),
        diagnostics=tuple(diagnostics),
    )


def hala_visualization_2d_teaching_sample_package() -> Visualization2DResultObjectPackage:
    np_mod = _require_numpy()
    x = np_mod.linspace(0.0, 2.0 * np_mod.pi, 33, dtype=np_mod.float64)
    sin_series = hala_visualization_2d_series_binding("sin_wave", x, np_mod.sin(x), label="sin(x)")
    cos_series = hala_visualization_2d_series_binding("cos_wave", x, np_mod.cos(x), label="cos(x)")
    chart = hala_visualization_2d_chart_object(
        "vis2d_teaching_chart",
        "Teaching Example Chart",
        Visualization2DPlotKind.LINE,
        (sin_series, cos_series),
    )
    axis_config = hala_visualization_2d_axis_config_table(
        "vis2d_teaching_axis",
        x_label="Angle (rad)",
        y_label="Amplitude",
        x_limits=(0.0, float(2.0 * np_mod.pi)),
        y_limits=(-1.1, 1.1),
    )
    style_archive = hala_visualization_2d_series_style_archive(
        "vis2d_teaching_styles",
        (
            hala_visualization_2d_style_entry("sin_wave", label="sin(x)", color_hex=_VIS2D_DEFAULT_COLORS[0]),
            hala_visualization_2d_style_entry("cos_wave", label="cos(x)", color_hex=_VIS2D_DEFAULT_COLORS[1]),
        ),
    )
    description = hala_visualization_2d_result_description_card(
        "vis2d_teaching_card",
        title="2D Scientific Plot Teaching Example",
        summary="A formal teaching sample showing two analytical sequences with shared axis governance.",
        interpretation="The result package demonstrates that chart, axis, style and explanation objects can move together as a formal asset.",
        scenario="two_d_scientific_plot_teaching_sample",
        evidence_assets=("visual_regression_gallery/vis2d_teaching_sample",),
    )
    return hala_visualization_2d_result_object_package(
        "vis2d_teaching_package",
        chart,
        axis_config,
        style_archive,
        description,
    )


def hala_visualization_2d_reproduction_sample_package() -> Visualization2DResultObjectPackage:
    np_mod = _require_numpy()
    steps = np_mod.arange(0, 12, dtype=np_mod.float64)
    error_norm = np_mod.exp(-0.45 * steps)
    slice_energy = 1.0 - np_mod.exp(-0.30 * steps)
    error_series = hala_visualization_2d_series_binding(
        "slice_error_norm",
        steps,
        error_norm,
        label="slice error norm",
    )
    energy_series = hala_visualization_2d_series_binding(
        "slice_energy_capture",
        steps,
        slice_energy,
        label="slice energy capture",
    )
    chart = hala_visualization_2d_chart_object(
        "vis3d_reproduction_chart",
        "3D Reproduction Slice Report",
        Visualization2DPlotKind.LINE,
        (error_series, energy_series),
        x_axis_id="iteration_axis",
        y_axis_id="slice_metric_axis",
    )
    axis_config = hala_visualization_2d_axis_config_table(
        "vis3d_reproduction_axis",
        x_label="Iteration",
        y_label="Slice Metric",
        x_limits=(0.0, float(steps[-1])),
        y_limits=(0.0, 1.05),
    )
    style_archive = hala_visualization_2d_series_style_archive(
        "vis3d_reproduction_styles",
        (
            hala_visualization_2d_style_entry(
                "slice_error_norm",
                label="slice error norm",
                color_hex=_VIS2D_DEFAULT_COLORS[2],
            ),
            hala_visualization_2d_style_entry(
                "slice_energy_capture",
                label="slice energy capture",
                color_hex=_VIS2D_DEFAULT_COLORS[3],
                line_style=Visualization2DLineStyle.DASH,
            ),
        ),
    )
    description = hala_visualization_2d_result_description_card(
        "vis3d_reproduction_card",
        title="3D Visualization Reproduction Slice Report",
        summary="A formal 2D slice report used inside a 3D visualization reproduction workflow.",
        interpretation="The package proves that 2D scientific plotting can act as an official explanation surface for 3D experiment slices without leaving the formal object path.",
        scenario="three_d_visualization_research_reproduction_experiment",
        evidence_assets=("visual_regression_gallery/vis3d_reproduction_slice_report",),
    )
    return hala_visualization_2d_result_object_package(
        "vis3d_reproduction_package",
        chart,
        axis_config,
        style_archive,
        description,
    )


__all__ = [
    "HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION",
    "HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG",
    "HALA_VISUALIZATION_2D_FOUNDATION_PACKET",
    "Visualization2DStage",
    "Visualization2DCommitmentLevel",
    "Visualization2DGateDimension",
    "Visualization2DPlotKind",
    "Visualization2DAxisScale",
    "Visualization2DLineStyle",
    "Visualization2DSeriesBinding",
    "Visualization2DChartObject",
    "Visualization2DAxisConfigTable",
    "Visualization2DSeriesStyleEntry",
    "Visualization2DSeriesStyleArchive",
    "Visualization2DResultDescriptionCard",
    "Visualization2DResultObjectPackage",
    "Visualization2DSceneCachePackage",
    "Visualization2DFormalObject",
    "Visualization2DWorkflowContract",
    "Visualization2DExternalBridgePolicy",
    "Visualization2DBackflowReusePoint",
    "Visualization2DBackflowWorkflowRelationship",
    "Visualization2DBackflowContract",
    "Visualization2DWorkflowRelationshipContract",
    "Visualization2DReferenceRelationshipContract",
    "Visualization2DSharedFoundationRelationshipContract",
    "Visualization2DRelationshipContracts",
    "Visualization2DDiagnosticTagRequirement",
    "Visualization2DDiagnosticCode",
    "Visualization2DDiagnosticContracts",
    "Visualization2DAcceptanceGate",
    "Visualization2DGateEvaluation",
    "Visualization2DAcceptanceReport",
    "Visualization2DWorkflowBundle",
    "Visualization2DRegressionSamplePack",
    "Visualization2DTemplateAsset",
    "Visualization2DFormalAssetPack",
    "Visualization2DStageDeliverable",
    "Visualization2DAcceptanceSample",
    "Visualization2DExternalBridge",
    "Visualization2DExternalBridgePlan",
    "Visualization2DCapabilityCommitment",
    "Visualization2DWholeMachineCommitment",
    "Visualization2DWholeMachineRoute",
    "Visualization2DPreviewSurfaceContract",
    "Visualization2DWorkspaceEntry",
    "Visualization2DWorkspaceSurfaceRecord",
    "Visualization2DWorkspaceArchiveManifest",
    "Visualization2DViewAssetLoadEntry",
    "Visualization2DViewAssetLoadPlan",
    "Visualization2DFoundationPacket",
    "Visualization2DFoundationReadiness",
    "Visualization2DPhaseProgressionStep",
    "Visualization2DFirstUsableReadinessReport",
    "Visualization2DTemplateValidationReport",
    "Visualization2DFoundationAssetValidationMissingAssets",
    "Visualization2DFoundationAssetValidationChecks",
    "Visualization2DFoundationAssetValidationSummary",
    "Visualization2DFrozenAssetDriftEntry",
    "Visualization2DFrozenAssetAlignmentReport",
    "Visualization2DPerformanceBaselineProfile",
    "Visualization2DHardwareEvaluationLane",
    "Visualization2DPerformanceBaseline",
    "Visualization2DFoundationFreezeManifest",
    "Visualization2DWorkspaceFormalObjectTemplate",
    "Visualization2DWorkspacePackageTemplate",
    "Visualization2DWorkspaceTemplates",
    "visualization_surface_packet",
    "hala_visualization_2d_capability_commitments",
    "hala_visualization_2d_backflow_contract",
    "hala_visualization_2d_foundation_backflow_targets",
    "hala_visualization_2d_whole_machine_commitment",
    "hala_visualization_2d_whole_machine_routes",
    "hala_visualization_2d_preview_surface_contract",
    "hala_visualization_2d_public_sample_ids",
    "hala_visualization_2d_stage_exit_criteria",
    "hala_visualization_2d_performance_baseline",
    "hala_visualization_2d_foundation_freeze_manifest",
    "hala_visualization_2d_workspace_templates",
    "hala_visualization_2d_workspace_formal_object_template",
    "hala_visualization_2d_workspace_package_template",
    "hala_visualization_2d_workspace_entry",
    "hala_visualization_2d_workspace_surface_records",
    "hala_visualization_2d_workspace_surface_record",
    "hala_visualization_2d_workspace_archive_manifest",
    "hala_visualization_2d_workspace_archive_assets",
    "hala_visualization_2d_workspace_archive_asset",
    "hala_visualization_2d_view_asset_load_plan",
    "hala_visualization_2d_whole_machine_route",
    "hala_visualization_2d_series_binding",
    "hala_visualization_2d_chart_object",
    "hala_visualization_2d_axis_config_table",
    "hala_visualization_2d_style_entry",
    "hala_visualization_2d_series_style_archive",
    "hala_visualization_2d_result_description_card",
    "hala_visualization_2d_result_object_package",
    "hala_visualization_2d_scene_cache_package",
    "hala_visualization_2d_formal_objects",
    "hala_visualization_2d_formal_asset_packs",
    "hala_visualization_2d_workflow_contracts",
    "hala_visualization_2d_relationship_contracts",
    "hala_visualization_2d_acceptance_gates",
    "hala_visualization_2d_stage_deliverables",
    "hala_visualization_2d_acceptance_samples",
    "hala_visualization_2d_acceptance_sample_names",
    "hala_visualization_2d_public_acceptance_sample_names",
    "hala_visualization_2d_acceptance_sample_package",
    "hala_visualization_2d_acceptance_sample_report",
    "hala_visualization_2d_workflow_bundle",
    "hala_visualization_2d_workflow_bundle_names",
    "hala_visualization_2d_public_workflow_bundle_names",
    "hala_visualization_2d_workflow_bundles",
    "hala_visualization_2d_public_workflow_bundles",
    "hala_visualization_2d_regression_sample_pack",
    "hala_visualization_2d_regression_sample_packs",
    "hala_visualization_2d_public_regression_sample_packs",
    "hala_visualization_2d_template_assets",
    "hala_visualization_2d_external_bridges",
    "hala_visualization_2d_external_bridge_plan",
    "hala_visualization_2d_diagnostic_contracts",
    "hala_visualization_2d_acceptance_report",
    "hala_visualization_2d_template_validation_report",
    "hala_visualization_2d_foundation_asset_validation_summary_contract",
    "hala_visualization_2d_frozen_asset_alignment_report_contract",
    "hala_visualization_2d_preview_svg",
    "hala_visualization_2d_archive_result_object_package",
    "hala_visualization_2d_archive_acceptance_sample",
    "hala_visualization_2d_archive_acceptance_samples",
    "hala_visualization_2d_archive_acceptance_samples_filtered",
    "hala_visualization_2d_archive_public_acceptance_samples",
    "hala_visualization_2d_archive_foundation",
    "hala_visualization_2d_archive_workspace",
    "hala_visualization_2d_archive_workspace_filtered",
    "hala_visualization_2d_archive_public_workspace",
    "hala_visualization_2d_foundation_packet",
    "hala_visualization_2d_foundation_readiness",
    "hala_visualization_2d_phase_progression",
    "hala_visualization_2d_first_usable_readiness_report",
    "hala_visualization_result_object_modeling_and_expression_boundary_confirmation",
    "hala_visualization_data_ingress_and_view_asset_loading",
    "hala_visualization_render_strategy_and_graphic_configuration",
    "hala_visualization_2d_teaching_sample_package",
    "hala_visualization_2d_reproduction_sample_package",
    "hala_visualization_2d_regression_gallery_package",
]
