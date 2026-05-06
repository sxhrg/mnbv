"""Foundation-frozen contracts for the HaLa pixel and colorspace surface."""

from __future__ import annotations

import copy
import hashlib
import json
import math
from collections import abc as collections_abc
from dataclasses import MISSING, dataclass, field, fields, replace
from enum import Enum
from functools import lru_cache
from pathlib import Path
from typing import Any, Dict, Mapping, Optional, Tuple, Union, get_args, get_origin, get_type_hints

from hala._paths import hala_resource_root
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from hala.image.color import (
    HALA_IMAGE_COLORSPACE_TABLE_CONTRACT_ID,
    HALA_IMAGE_CONVERSION_TRACE_CONTRACT_ID,
    HALA_IMAGE_OBJECT_SCHEMA_VERSION,
    HALA_IMAGE_OBJECT_VERSION_TAG,
    HALA_IMAGE_PIXEL_OBJECT_CONTRACT_ID,
    HALA_IMAGE_PRECISION_CARD_CONTRACT_ID,
    _conversion_illuminant_adaptations,
    ColorConversionTrace,
    ColorSpaceTable,
    PixelObject,
    PrecisionCard,
    build_color_space_table,
    compute_precision_card,
    convert_pixel_object,
    make_pixel_object,
)
from hala.image._surface import PythonSurfaceBackendPacket, python_surface_backend_packet


HALA_IMAGE_FOUNDATION_PACKET = "P1-IMAGE-PIXEL-COLORSPACE-001"
HALA_IMAGE_WORKSPACE_ENTRY_ID = "workspace.image_pixel_colorspace.foundation.v1"

_IMAGE_PUBLIC_OPERATIONS = (
    "pixel_object",
    "color_space_table",
    "conversion_trajectory_record",
    "precision_card",
    "visual_object_modeling_and_capture_boundary_confirmation",
    "data_ingress_and_annotation_asset_loading",
    "algorithm_selection_and_processing_chain_configuration",
    "workspace_entry",
)

_IMAGE_PUBLIC_CAPABILITIES = (
    "formal_pixel_object",
    "formal_color_space_table",
    "formal_conversion_trajectory_record",
    "formal_precision_card",
    "formal_visual_result_object_package",
    "formal_image_video_processing_cache_package",
    "formal_dataset_and_evaluation_sample_package",
    "formal_image_workspace_entry",
    "public_teaching_sample_template",
    "public_io_metadata_reproducibility_template",
    "workflow_visual_object_modeling_and_capture_boundary_confirmation",
    "workflow_data_ingress_and_annotation_asset_loading",
    "workflow_algorithm_selection_and_processing_chain_configuration",
)

_IMAGE_INTERNAL_VALIDATION_CAPABILITIES = (
    "opencv_workflow_organization_reference_only",
    "matlab_image_processing_toolbox_capability_threshold",
    "matlab_computer_vision_toolbox_result_interpretation_threshold",
    "foundation_frozen_scalar_baseline_profile",
    "avx2_pixel_transform_and_convolution_evaluation",
    "avx512_feature_detection_and_morphology_evaluation",
    "cuda_image_video_operator_and_batch_inference_evaluation",
    "external_bridge_exit_plan",
)

_IMAGE_FROZEN_OBJECTS = (
    "pixel_object",
    "color_space_table",
    "conversion_trajectory_record",
    "precision_card",
)

_IMAGE_RUNTIME_ALIGNMENT = (
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
)

_IMAGE_INTEGRATION_TARGETS = (
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space",
)

_IMAGE_REFERENCE_PROFILES = (
    "opencv_workflow_organization_reference",
    "matlab_image_processing_toolbox_capability_threshold",
    "matlab_computer_vision_toolbox_result_interpretation_threshold",
)

_IMAGE_DATASET_SAMPLE_PACK_PATH = "dataset_and_evaluation_sample_pack"
_IMAGE_PUBLIC_REGRESSION_SAMPLES_PATH = f"{_IMAGE_DATASET_SAMPLE_PACK_PATH}/public_regression_samples"
_IMAGE_TEACHING_SAMPLE_ID = "pixel_and_colorspace_teaching_sample"
_IMAGE_TEACHING_SAMPLE_ASSET_PATH = f"{_IMAGE_DATASET_SAMPLE_PACK_PATH}/{_IMAGE_TEACHING_SAMPLE_ID}"
_IMAGE_TEACHING_SAMPLE_PACKAGE_ID = "hala.image.dataset_sample_pack.teaching.v1"
_IMAGE_IO_METADATA_SAMPLE_ID = "image_io_metadata_reproducibility_sample"
_IMAGE_IO_METADATA_SAMPLE_ASSET_PATH = f"{_IMAGE_DATASET_SAMPLE_PACK_PATH}/{_IMAGE_IO_METADATA_SAMPLE_ID}"
_IMAGE_IO_METADATA_SAMPLE_PACKAGE_ID = "hala.image.dataset_sample_pack.io_metadata.v1"
_IMAGE_ALGORITHM_CHAIN_SAMPLE_ID = "image_algorithm_chain_lab_projection"
_IMAGE_ALGORITHM_CHAIN_SAMPLE_ASSET_PATH = f"{_IMAGE_DATASET_SAMPLE_PACK_PATH}/{_IMAGE_ALGORITHM_CHAIN_SAMPLE_ID}"
_IMAGE_INTERNAL_WIDE_GAMUT_SAMPLE_ID = "image_internal_wide_gamut_bridge"
_IMAGE_INTERNAL_WIDE_GAMUT_SAMPLE_ASSET_PATH = f"{_IMAGE_DATASET_SAMPLE_PACK_PATH}/{_IMAGE_INTERNAL_WIDE_GAMUT_SAMPLE_ID}"

_IMAGE_DIAGNOSTIC_TAGS = (
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "image.pixel_object",
    "image.color_space_table",
    "image.conversion_trajectory_record",
    "image.precision_card",
)

_IMAGE_AUDIENCE = (
    "image_vision_algorithm_engineer",
    "image_vision_application_researcher",
)

_IMAGE_EXTERNAL_BRIDGE_POLICY = {
    "opencv_scope": "acceptance_and_migration_reference_only",
    "opencv_replacement_plan": "keep_public_workflows_on_self_developed_pixel_and_colorspace_objects",
    "opencv_exit_condition": "all_public_workflows_run_through_hala_image_foundation_objects_and_self_developed_paths",
    "matlab_scope": "capability_threshold_and_template_reference_only",
    "matlab_exit_condition": "result_interpretation_and_template_assets_are_fully_internalized",
}

_IMAGE_PIXEL_OBJECT_ASSET_NAME = "image_pixel_colorspace_pixel_object"
_IMAGE_COLOR_SPACE_TABLE_ASSET_NAME = "image_pixel_colorspace_color_space_table"
_IMAGE_CONVERSION_TRAJECTORY_ASSET_NAME = "image_pixel_colorspace_conversion_trajectory_record"
_IMAGE_PRECISION_CARD_ASSET_NAME = "image_pixel_colorspace_precision_card"
_IMAGE_FOUNDATION_OBJECT_ASSET_NAMES: Dict[str, str] = {
    "pixel_object": _IMAGE_PIXEL_OBJECT_ASSET_NAME,
    "color_space_table": _IMAGE_COLOR_SPACE_TABLE_ASSET_NAME,
    "conversion_trajectory_record": _IMAGE_CONVERSION_TRAJECTORY_ASSET_NAME,
    "precision_card": _IMAGE_PRECISION_CARD_ASSET_NAME,
}
_IMAGE_QUARTET_ASSET_NAMES = tuple(_IMAGE_FOUNDATION_OBJECT_ASSET_NAMES.values())

_IMAGE_PUBLIC_ASSET_FILES = {
    "image_pixel_colorspace_foundation_packet": "foundation_packet.json",
    "image_pixel_colorspace_visual_result_object_package": "object_packs/visual_result_object_package.json",
    "image_pixel_colorspace_processing_cache_package": "cache_packs/processing_cache_package.json",
    _IMAGE_PIXEL_OBJECT_ASSET_NAME: "quartet/pixel_object.json",
    _IMAGE_COLOR_SPACE_TABLE_ASSET_NAME: "quartet/color_space_table.json",
    _IMAGE_CONVERSION_TRAJECTORY_ASSET_NAME: "quartet/conversion_trajectory_record.json",
    _IMAGE_PRECISION_CARD_ASSET_NAME: "quartet/precision_card.json",
    "image_pixel_colorspace_public_teaching_sample": "teaching_samples/pixel_and_colorspace_teaching_sample.json",
    "image_pixel_colorspace_public_io_metadata_sample": "research_samples/image_io_metadata_reproducibility_sample.json",
    "image_pixel_colorspace_public_algorithm_chain_sample": "regression_samples/image_algorithm_chain_lab_projection.json",
    "image_pixel_colorspace_public_regression_samples": "regression_samples/public_regression_samples.json",
    "image_pixel_colorspace_acceptance_report": "acceptance/acceptance_report.json",
    "image_pixel_colorspace_performance_baseline": "performance_profiles/foundation_frozen_scalar_baseline.json",
    "image_pixel_colorspace_hardware_promotion_evaluation": "performance_profiles/hardware_promotion_evaluation.json",
    "image_pixel_colorspace_workspace_entry": "workspace_entry.json",
}

_IMAGE_INTERNAL_ASSET_FILES = {
    "image_pixel_colorspace_internal_wide_gamut_sample": "regression_samples/image_internal_wide_gamut_bridge.json",
}

_IMAGE_ASSET_FILES = {
    **_IMAGE_PUBLIC_ASSET_FILES,
    **_IMAGE_INTERNAL_ASSET_FILES,
}

_IMAGE_ASSET_ALIASES = {
    "foundation_packet": "image_pixel_colorspace_foundation_packet",
    "visual_result_object_package": "image_pixel_colorspace_visual_result_object_package",
    "processing_cache_package": "image_pixel_colorspace_processing_cache_package",
    "pixel_object": _IMAGE_PIXEL_OBJECT_ASSET_NAME,
    "color_space_table": _IMAGE_COLOR_SPACE_TABLE_ASSET_NAME,
    "conversion_trajectory_record": _IMAGE_CONVERSION_TRAJECTORY_ASSET_NAME,
    "precision_card": _IMAGE_PRECISION_CARD_ASSET_NAME,
    "teaching_sample": "image_pixel_colorspace_public_teaching_sample",
    "io_metadata_sample": "image_pixel_colorspace_public_io_metadata_sample",
    "algorithm_chain_sample": "image_pixel_colorspace_public_algorithm_chain_sample",
    "image_algorithm_chain_lab_projection": "image_pixel_colorspace_public_algorithm_chain_sample",
    "public_regression_samples": "image_pixel_colorspace_public_regression_samples",
    "internal_wide_gamut_sample": "image_pixel_colorspace_internal_wide_gamut_sample",
    "image_internal_wide_gamut_bridge": "image_pixel_colorspace_internal_wide_gamut_sample",
    "acceptance_report": "image_pixel_colorspace_acceptance_report",
    "performance_baseline": "image_pixel_colorspace_performance_baseline",
    "hardware_promotion_evaluation": "image_pixel_colorspace_hardware_promotion_evaluation",
    "workspace_entry": "image_pixel_colorspace_workspace_entry",
}

_IMAGE_PUBLIC_REGRESSION_SAMPLE_ASSET_NAMES = (
    "image_pixel_colorspace_public_teaching_sample",
    "image_pixel_colorspace_public_io_metadata_sample",
    "image_pixel_colorspace_public_algorithm_chain_sample",
)

_IMAGE_FROZEN_FLOAT_DECIMALS = 12
_IMAGE_FROZEN_FLOAT_EPSILON = 10.0 ** (-_IMAGE_FROZEN_FLOAT_DECIMALS)


class ImageStage(str, Enum):
    FOUNDATION_FROZEN = "foundation_frozen"
    FIRST_USABLE = "first_usable_capability"
    CROSS_MODULE = "cross_module_coordination"
    PERFORMANCE_CLOSURE = "performance_closure"


class ImageCommitmentLevel(str, Enum):
    PUBLIC_MAINLINE = "public_mainline"
    INTERNAL_VALIDATION = "internal_validation"


class ImageGateDimension(str, Enum):
    FUNCTIONAL_COMPLETENESS = "functional_completeness"
    NUMERICAL_STABILITY = "numerical_stability"
    PERFORMANCE_CEILING = "performance_ceiling"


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


def _normalize_frozen_float(value: float) -> float:
    if not math.isfinite(value):
        return value
    if abs(value) < _IMAGE_FROZEN_FLOAT_EPSILON:
        return 0.0
    normalized = round(value, _IMAGE_FROZEN_FLOAT_DECIMALS)
    if normalized == 0.0:
        return 0.0
    return normalized


def _frozen_asset_value(value: Any) -> Any:
    plain = _plain_value(value)
    if isinstance(plain, float):
        return _normalize_frozen_float(plain)
    if isinstance(plain, list):
        return [_frozen_asset_value(item) for item in plain]
    if isinstance(plain, tuple):
        return [_frozen_asset_value(item) for item in plain]
    if isinstance(plain, dict):
        return {key: _frozen_asset_value(item) for key, item in plain.items()}
    return plain


def _dataclass_to_dict(value: Any) -> Dict[str, Any]:
    return {field.name: _plain_value(getattr(value, field.name)) for field in fields(value)}


def _workspace_record(kind: str, version_tag: str, payload: Any) -> Dict[str, Any]:
    return {
        "kind": kind,
        "version_tag": version_tag,
        "payload": _plain_value(payload),
    }


def _diagnostic(
    code: str,
    severity: DiagnosticSeverity,
    message: str,
    **context: Any,
) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=severity, message=message, context=context)


@dataclass(frozen=True)
class ImageFormalObjectSemantics:
    canonical_name: str = ""
    version_semantics: str = ""
    parameter_contract: Mapping[str, Any] = field(default_factory=dict)
    result_interpretation: Mapping[str, Any] = field(default_factory=dict)
    accepted_carriers: Tuple[str, ...] = ()
    shared_foundation_dependencies: Tuple[str, ...] = ()

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageFormalObject:
    object_id: str
    display_name: str
    asset_path: str
    commitment: ImageCommitmentLevel
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    contract_id: str = ""
    semantics: ImageFormalObjectSemantics = field(default_factory=ImageFormalObjectSemantics)
    schema_version: int = HALA_IMAGE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_IMAGE_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageWorkflowContract:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    commitment: ImageCommitmentLevel

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageCapabilityContract:
    capability_id: str
    commitment: ImageCommitmentLevel
    promotion_stage: ImageStage
    promotion_rule: str
    workflows: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageCapabilityCommitmentMatrix:
    matrix_id: str
    stage: ImageStage
    public_mainline_capabilities: Tuple[str, ...]
    internal_validation_only_capabilities: Tuple[str, ...]
    promotion_schedule: Mapping[str, Tuple[str, ...]]
    workflow_capabilities: Mapping[str, Tuple[str, ...]]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_IMAGE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_IMAGE_OBJECT_VERSION_TAG
    asset_path: str = "foundation/image_pixel_colorspace_packet/capability_commitment_matrix"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("image_capability_commitment_matrix", self.version_tag, self)


@dataclass(frozen=True)
class ImageWorkflowServiceBinding:
    workflow_id: str
    commitment: ImageCommitmentLevel
    entrypoints: Tuple[str, ...]
    relation_notes: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageFormalAssetPack:
    pack_id: str
    display_name: str
    asset_path: str
    contained_assets: Tuple[str, ...]
    reuse_workflows: Tuple[str, ...]
    commitment: ImageCommitmentLevel
    integration_targets: Tuple[str, ...]
    schema_version: int = HALA_IMAGE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_IMAGE_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageAcceptanceGate:
    gate_id: str
    dimension: ImageGateDimension
    metric_id: str
    comparator: str
    threshold: float
    unit: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageTemplateAsset:
    template_id: str
    scenario: str
    workflow_id: str
    asset_path: str
    commitment: ImageCommitmentLevel
    reference_profile: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageHardwareEvaluationLane:
    lane_id: str
    display_name: str
    commitment: ImageCommitmentLevel
    intended_stage: ImageStage
    exit_condition: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageExternalBridgePlan:
    bridge_id: str
    scope: str
    replacement_plan: str
    exit_condition: str
    reference_only: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageSharedFoundationRecyclePoint:
    recycle_id: str
    target_foundation: str
    commitment: ImageCommitmentLevel
    stage: ImageStage
    reuse_policy: str
    affected_objects: Tuple[str, ...]
    blocked_private_forks: Tuple[str, ...]
    evidence_assets: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageRelationContract:
    relation_id: str
    counterparty: str
    relation_kind: str
    commitment: ImageCommitmentLevel
    stage: ImageStage
    summary: str
    frozen_boundaries: Tuple[str, ...]
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImagePerformanceBaseline:
    baseline_id: str
    stage: ImageStage
    commitment: ImageCommitmentLevel
    profile_path: str
    scalar_path_name: str
    workload: str
    pixels_per_batch: int
    target_latency_ms: float
    target_pixels_per_second: float
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("image_performance_baseline", HALA_IMAGE_OBJECT_VERSION_TAG, self)


@dataclass(frozen=True)
class ImageHardwarePromotionEvaluation:
    evaluation_id: str
    stage: ImageStage
    baseline_profile_path: str
    candidate_lanes: Tuple[str, ...]
    promotion_policy: str
    evidence_requirements: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record(
            "image_hardware_promotion_evaluation",
            HALA_IMAGE_OBJECT_VERSION_TAG,
            self,
        )


@dataclass(frozen=True)
class ImageStageDeliverable:
    deliverable_id: str
    category: str
    stage: ImageStage
    summary: str
    asset_path: str
    commitment: ImageCommitmentLevel
    promotion_target: ImageStage
    audience: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageTaskSheetEntry:
    task_id: str
    stage: ImageStage
    summary: str
    status: str
    public: bool
    owner_scope: str
    outputs: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageAcceptanceCase:
    case_id: str
    scenario: str
    workflow_id: str
    source_pixel_values: Tuple[float, ...]
    source_colorspace: str
    destination_colorspace: str
    sample_count: int
    public: bool
    expected_note_prefix: str
    reference_profile: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageFoundationQuartetAudit:
    passed: bool
    failure_codes: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageFreezeAuditCheck:
    check_id: str
    summary: str
    passed: bool
    affected_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageFreezeAuditReport:
    report_id: str
    stage: ImageStage
    checked_assets: Tuple[str, ...]
    checks: Tuple[ImageFreezeAuditCheck, ...]
    passed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageAssetDriftCheck:
    asset_name: str
    kind: str
    asset_file: str
    logical_asset_path: str
    status: str
    passed: bool
    frozen_digest: Optional[str]
    regenerated_digest: Optional[str]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageAssetDriftAuditReport:
    report_id: str
    stage: ImageStage
    checked_assets: Tuple[str, ...]
    added_assets: Tuple[str, ...]
    removed_assets: Tuple[str, ...]
    checks: Tuple[ImageAssetDriftCheck, ...]
    passed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageAssetSyncStatus:
    asset_name: str
    kind: str
    asset_file: str
    logical_asset_path: str
    status: str
    passed: bool
    frozen_digest: str
    written_digest: Optional[str]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageAssetSyncAuditReport:
    report_id: str
    stage: ImageStage
    checked_assets: Tuple[str, ...]
    missing_written_assets: Tuple[str, ...]
    changed_assets: Tuple[str, ...]
    checks: Tuple[ImageAssetSyncStatus, ...]
    passed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageWorkspaceRecordSyncStatus:
    record_name: str
    kind: str
    record_file: str
    source_reference: str
    status: str
    passed: bool
    generated_digest: str
    written_digest: Optional[str]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageWorkspaceRecordSyncAuditReport:
    report_id: str
    stage: ImageStage
    checked_records: Tuple[str, ...]
    missing_written_records: Tuple[str, ...]
    changed_records: Tuple[str, ...]
    checks: Tuple[ImageWorkspaceRecordSyncStatus, ...]
    passed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageFoundationReadinessSnapshot:
    snapshot_id: str
    stage: ImageStage
    passed: bool
    workspace_entry_id: str
    frozen_objects: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    freeze_audit: ImageFreezeAuditReport
    drift_audit: ImageAssetDriftAuditReport
    acceptance_report: "ImageAcceptanceReport"
    asset_sync_audit: Optional[ImageAssetSyncAuditReport]
    workspace_record_sync_audit: Optional[ImageWorkspaceRecordSyncAuditReport]
    blocking_failure_codes: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_IMAGE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_IMAGE_OBJECT_VERSION_TAG
    asset_path: str = "workspace/image_pixel_colorspace_entry/readiness_snapshot"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("image_foundation_readiness_snapshot", self.version_tag, self)


@dataclass(frozen=True)
class ImageVisualResultObjectPackage:
    package_id: str
    pixel_object: PixelObject
    color_space_table: ColorSpaceTable
    conversion_trajectory_record: ColorConversionTrace
    precision_card: PrecisionCard
    workspace_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_IMAGE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_IMAGE_OBJECT_VERSION_TAG
    asset_path: str = "visual_result_object_pack"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("image_visual_result_object_package", self.version_tag, self)


@dataclass(frozen=True)
class ImageProcessingCachePackage:
    package_id: str
    pixel_object: PixelObject
    color_space_table: ColorSpaceTable
    conversion_trajectory_record: ColorConversionTrace
    precision_card: PrecisionCard
    workspace_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_IMAGE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_IMAGE_OBJECT_VERSION_TAG
    asset_path: str = "image_video_processing_cache_pack"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("image_processing_cache_package", self.version_tag, self)


@dataclass(frozen=True)
class ImageFoundationQuartet:
    quartet_id: str
    pixel_object: PixelObject
    color_space_table: ColorSpaceTable
    conversion_trajectory_record: ColorConversionTrace
    precision_card: PrecisionCard
    stage: ImageStage
    workflow_roles: Tuple[str, ...]
    workspace_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_IMAGE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_IMAGE_OBJECT_VERSION_TAG
    asset_path: str = "foundation/image_pixel_colorspace_quartet"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("image_foundation_quartet", self.version_tag, self)


@dataclass(frozen=True)
class ImageDatasetSamplePackage:
    package_id: str
    sample_id: str
    scenario: str
    workflow_id: str
    pixel_object: PixelObject
    color_space_table: ColorSpaceTable
    conversion_trajectory_record: ColorConversionTrace
    precision_card: PrecisionCard
    workspace_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_IMAGE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_IMAGE_OBJECT_VERSION_TAG
    asset_path: str = "dataset_and_evaluation_sample_pack"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("image_dataset_sample_package", self.version_tag, self)


@dataclass(frozen=True)
class ImageAcceptanceEvaluation:
    case: ImageAcceptanceCase
    sample_package: ImageDatasetSamplePackage
    passed: bool
    measured_max_roundtrip_error: float
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageGateEvaluation:
    gate: ImageAcceptanceGate
    measured_value: float
    passed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ImageAcceptanceReport:
    report_id: str
    evaluations: Tuple[ImageAcceptanceEvaluation, ...]
    gate_evaluations: Tuple[ImageGateEvaluation, ...]
    metrics: Mapping[str, float]
    diagnostics: Tuple[DiagnosticRecord, ...]
    passed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("image_acceptance_report", HALA_IMAGE_OBJECT_VERSION_TAG, self)


@dataclass(frozen=True)
class ImageFoundationPacket:
    packet_id: str
    stage: ImageStage
    surface_packet: PythonSurfaceBackendPacket
    frozen_objects: Tuple[str, ...]
    public_operations: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    internal_validation_only_capabilities: Tuple[str, ...]
    capability_contracts: Tuple[ImageCapabilityContract, ...]
    workflow_service_bindings: Tuple[ImageWorkflowServiceBinding, ...]
    formal_objects: Tuple[ImageFormalObject, ...]
    formal_asset_packs: Tuple[ImageFormalAssetPack, ...]
    workflows: Tuple[ImageWorkflowContract, ...]
    acceptance_gates: Tuple[ImageAcceptanceGate, ...]
    template_assets: Tuple[ImageTemplateAsset, ...]
    stage_deliverables: Tuple[ImageStageDeliverable, ...]
    task_sheet: Tuple[ImageTaskSheetEntry, ...]
    acceptance_cases: Tuple[ImageAcceptanceCase, ...]
    hardware_evaluation_lanes: Tuple[ImageHardwareEvaluationLane, ...]
    external_bridge_plans: Tuple[ImageExternalBridgePlan, ...]
    shared_foundation_alignment: Mapping[str, str]
    acceptance_thresholds: Mapping[str, Any]
    asset_paths: Tuple[str, ...]
    external_bridge_policy: Mapping[str, str]
    integration_targets: Tuple[str, ...]
    runtime_alignment: Tuple[str, ...]
    reference_profiles: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    performance_baseline: ImagePerformanceBaseline
    hardware_promotion_evaluation: ImageHardwarePromotionEvaluation
    diagnostics: Tuple[DiagnosticRecord, ...]
    relation_contracts: Tuple[ImageRelationContract, ...] = ()
    shared_foundation_recycle_points: Tuple[ImageSharedFoundationRecyclePoint, ...] = ()
    schema_version: int = HALA_IMAGE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_IMAGE_OBJECT_VERSION_TAG
    asset_path: str = "foundation/image_pixel_colorspace_packet"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("image_foundation_packet", self.version_tag, self)

    @property
    def packet(self) -> str:
        return self.packet_id

    @property
    def workspace_entry_id(self) -> str:
        return HALA_IMAGE_WORKSPACE_ENTRY_ID

    @property
    def acceptance_report(self) -> "ImageAcceptanceReport":
        return image_acceptance_report(public_only=True)

    @property
    def public_sample_packages(self) -> Tuple["ImageDatasetSamplePackage", ...]:
        return image_regression_sample_packages(public_only=True)


@dataclass(frozen=True)
class ImageWorkspaceEntry:
    entry_id: str
    foundation_packet: ImageFoundationPacket
    visual_result_object_package: ImageVisualResultObjectPackage
    processing_cache_package: ImageProcessingCachePackage
    regression_samples: Tuple[ImageDatasetSamplePackage, ...]
    acceptance_report: ImageAcceptanceReport
    integration_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("image_workspace_entry", HALA_IMAGE_OBJECT_VERSION_TAG, self)

    @property
    def workspace_entry_id(self) -> str:
        return self.entry_id


def _formal_objects() -> Tuple[ImageFormalObject, ...]:
    workflows = (
        "visual_object_modeling_and_capture_boundary_confirmation",
        "data_ingress_and_annotation_asset_loading",
        "algorithm_selection_and_processing_chain_configuration",
    )
    semantics = {
        "pixel_object": ImageFormalObjectSemantics(
            canonical_name="pixel_object",
            version_semantics=(
                "schema_version changes only when pixel carrier fields, value interpretation, or diagnostic meaning "
                "change; version_tag changes when the frozen foundation bundle advances"
            ),
            parameter_contract={
                "value_layout": "channel tuple ordered by the bound color_space_record",
                "source_dtype": "ingress dtype label is preserved for workspace replay and asset export",
                "range_reference": "channel limits are enforced by color_space_table channel_min/channel_max",
                "alpha_policy": "missing alpha defaults to channel_max and emits HALA_IMAGE_ALPHA_DEFAULTED",
            },
            result_interpretation={
                "primary_question": "what formal channel values crossed the workflow boundary",
                "diagnostic_tags": ("runtime.error_model", "runtime.diagnostic_tags", "image.pixel_object"),
                "acceptance_role": "required frozen object in visual result object package and workspace entry",
            },
            accepted_carriers=(
                "visual_result_object_pack/pixel_object",
                "workspace/image_pixel_colorspace_entry",
            ),
            shared_foundation_dependencies=(
                "runtime.error_model",
                "runtime.diagnostic_tags",
                "memory.object_pool",
                "array.tensor_sparse_container",
            ),
        ),
        "color_space_table": ImageFormalObjectSemantics(
            canonical_name="color_space_table",
            version_semantics=(
                "schema_version changes only when record order, alias lookup, channel ranges, or illuminant "
                "interpretation change; version_tag changes with the frozen bundle"
            ),
            parameter_contract={
                "record_order": "table order is canonical for workspace and asset interchange",
                "alias_policy": "aliases resolve onto the canonical identifier and are frozen for acceptance replay",
                "channel_range_policy": "channel_min/channel_max define the only formal input and output envelope",
                "illuminant_policy": "non-null illuminants are interpreted as part of the formal colorspace meaning",
            },
            result_interpretation={
                "primary_question": "how a pixel object should be read, validated, and displayed",
                "diagnostic_tags": ("runtime.error_model", "runtime.diagnostic_tags", "image.color_space_table"),
                "acceptance_role": "required frozen object in visual result object package and dataset/sample replay",
            },
            accepted_carriers=(
                "visual_result_object_pack/color_space_table",
                "workspace/image_pixel_colorspace_entry",
            ),
            shared_foundation_dependencies=(
                "runtime.error_model",
                "runtime.diagnostic_tags",
                "array.tensor_sparse_container",
                "numeric.special_function_core",
            ),
        ),
        "conversion_trajectory_record": ImageFormalObjectSemantics(
            canonical_name="conversion_trajectory_record",
            version_semantics=(
                "schema_version changes only when path topology, per-step metrics, or cache semantics change; "
                "version_tag changes with the frozen bundle"
            ),
            parameter_contract={
                "path": "canonical ordered colorspace identifiers showing the explainable rewrite route",
                "per_step_metrics": "max_error and elapsed_us are recorded per step for cache diagnostics",
                "backend": "backend labels identify which self-developed execution lane produced the record",
                "cache_role": "the object is the only formal conversion-history carrier in processing cache packs",
            },
            result_interpretation={
                "primary_question": "how and why a pixel representation changed across the workflow",
                "diagnostic_tags": (
                    "runtime.error_model",
                    "runtime.diagnostic_tags",
                    "image.conversion_trajectory_record",
                ),
                "acceptance_role": "required frozen cache object for visual review and processing-chain replay",
            },
            accepted_carriers=(
                "image_video_processing_cache_pack/conversion_trajectory_record",
                "workspace/image_pixel_colorspace_entry",
            ),
            shared_foundation_dependencies=(
                "runtime.error_model",
                "runtime.diagnostic_tags",
                "memory.object_pool",
                "array.tensor_sparse_container",
            ),
        ),
        "precision_card": ImageFormalObjectSemantics(
            canonical_name="precision_card",
            version_semantics=(
                "schema_version changes only when error metrics, interpretation tokens, or gate semantics change; "
                "version_tag changes with the frozen bundle"
            ),
            parameter_contract={
                "sample_count": "sample_count is the only formal replay density input for numeric evidence",
                "error_metrics": "max_roundtrip_error, mean_roundtrip_error, and max_channel_error are frozen gates",
                "interpretation_tokens": "note, contract_level, interpretation_status, performance_path, and stage "
                "must remain mutually consistent",
                "gate_usage": "the object is the only formal numeric evidence carrier for acceptance replay",
            },
            result_interpretation={
                "primary_question": "whether a conversion path is public-mainline safe or validation-only",
                "diagnostic_tags": ("runtime.error_model", "runtime.diagnostic_tags", "image.precision_card"),
                "acceptance_role": "required frozen cache object for numerical stability and result explanation",
            },
            accepted_carriers=(
                "image_video_processing_cache_pack/precision_card",
                "workspace/image_pixel_colorspace_entry",
            ),
            shared_foundation_dependencies=(
                "runtime.error_model",
                "runtime.diagnostic_tags",
                "array.tensor_sparse_container",
                "numeric.special_function_core",
            ),
        ),
    }
    return (
        ImageFormalObject(
            object_id="pixel_object",
            display_name="Pixel Object",
            asset_path="visual_result_object_pack/pixel_object",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=workflows,
            integration_targets=_IMAGE_INTEGRATION_TARGETS,
            contract_id=HALA_IMAGE_PIXEL_OBJECT_CONTRACT_ID,
            semantics=semantics["pixel_object"],
        ),
        ImageFormalObject(
            object_id="color_space_table",
            display_name="Color Space Table",
            asset_path="visual_result_object_pack/color_space_table",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=workflows,
            integration_targets=_IMAGE_INTEGRATION_TARGETS,
            contract_id=HALA_IMAGE_COLORSPACE_TABLE_CONTRACT_ID,
            semantics=semantics["color_space_table"],
        ),
        ImageFormalObject(
            object_id="conversion_trajectory_record",
            display_name="Conversion Trajectory Record",
            asset_path="image_video_processing_cache_pack/conversion_trajectory_record",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=workflows,
            integration_targets=_IMAGE_INTEGRATION_TARGETS,
            contract_id=HALA_IMAGE_CONVERSION_TRACE_CONTRACT_ID,
            semantics=semantics["conversion_trajectory_record"],
        ),
        ImageFormalObject(
            object_id="precision_card",
            display_name="Precision Card",
            asset_path="image_video_processing_cache_pack/precision_card",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=workflows,
            integration_targets=_IMAGE_INTEGRATION_TARGETS,
            contract_id=HALA_IMAGE_PRECISION_CARD_CONTRACT_ID,
            semantics=semantics["precision_card"],
        ),
    )


def _workflow_contracts() -> Tuple[ImageWorkflowContract, ...]:
    return (
        ImageWorkflowContract(
            workflow_id="visual_object_modeling_and_capture_boundary_confirmation",
            display_name="Visual Object Modeling And Capture Boundary Confirmation",
            required_objects=("pixel_object", "color_space_table", "conversion_trajectory_record"),
            outputs=("visual_result_object_pack",),
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
        ),
        ImageWorkflowContract(
            workflow_id="data_ingress_and_annotation_asset_loading",
            display_name="Data Ingress And Annotation Asset Loading",
            required_objects=("pixel_object", "color_space_table", "precision_card"),
            outputs=("dataset_and_evaluation_sample_pack",),
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
        ),
        ImageWorkflowContract(
            workflow_id="algorithm_selection_and_processing_chain_configuration",
            display_name="Algorithm Selection And Processing Chain Configuration",
            required_objects=("pixel_object", "color_space_table", "conversion_trajectory_record", "precision_card"),
            outputs=("image_video_processing_cache_pack",),
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
        ),
    )


def _capability_contracts() -> Tuple[ImageCapabilityContract, ...]:
    return (
        ImageCapabilityContract(
            capability_id="formal_pixel_object",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=ImageStage.FOUNDATION_FROZEN,
            promotion_rule="pixel_object_schema_range_and_workspace_entry_are_frozen",
            workflows=(
                "visual_object_modeling_and_capture_boundary_confirmation",
                "data_ingress_and_annotation_asset_loading",
                "algorithm_selection_and_processing_chain_configuration",
            ),
        ),
        ImageCapabilityContract(
            capability_id="formal_color_space_table",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=ImageStage.FOUNDATION_FROZEN,
            promotion_rule="color_space_table_alias_order_and_channel_ranges_are_frozen",
            workflows=(
                "visual_object_modeling_and_capture_boundary_confirmation",
                "data_ingress_and_annotation_asset_loading",
                "algorithm_selection_and_processing_chain_configuration",
            ),
        ),
        ImageCapabilityContract(
            capability_id="formal_conversion_trajectory_record",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=ImageStage.FOUNDATION_FROZEN,
            promotion_rule="conversion_trajectory_record_is_cache_ready_and_diagnostic_aligned",
            workflows=(
                "visual_object_modeling_and_capture_boundary_confirmation",
                "algorithm_selection_and_processing_chain_configuration",
            ),
        ),
        ImageCapabilityContract(
            capability_id="formal_precision_card",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=ImageStage.FOUNDATION_FROZEN,
            promotion_rule="precision_card_quantifies_roundtrip_error_for_public_workflows",
            workflows=(
                "data_ingress_and_annotation_asset_loading",
                "algorithm_selection_and_processing_chain_configuration",
            ),
        ),
        ImageCapabilityContract(
            capability_id="formal_visual_result_object_package",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=ImageStage.FOUNDATION_FROZEN,
            promotion_rule="pixel_object_and_color_space_table_are_packaged_for_workspace_entry",
            workflows=("visual_object_modeling_and_capture_boundary_confirmation",),
        ),
        ImageCapabilityContract(
            capability_id="formal_image_video_processing_cache_package",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=ImageStage.FOUNDATION_FROZEN,
            promotion_rule="conversion_trajectory_record_and_precision_card_are_packaged_for_processing_cache_reuse",
            workflows=("algorithm_selection_and_processing_chain_configuration",),
        ),
        ImageCapabilityContract(
            capability_id="formal_dataset_and_evaluation_sample_package",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=ImageStage.FOUNDATION_FROZEN,
            promotion_rule="teaching_and_research_samples_load_without_ad_hoc_bridge_scripts",
            workflows=(
                "visual_object_modeling_and_capture_boundary_confirmation",
                "data_ingress_and_annotation_asset_loading",
                "algorithm_selection_and_processing_chain_configuration",
            ),
        ),
        ImageCapabilityContract(
            capability_id="formal_image_workspace_entry",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=ImageStage.FOUNDATION_FROZEN,
            promotion_rule="workspace_scheduler_project_entry_is_registered_with_formal_image_assets",
            workflows=(
                "visual_object_modeling_and_capture_boundary_confirmation",
                "data_ingress_and_annotation_asset_loading",
                "algorithm_selection_and_processing_chain_configuration",
            ),
        ),
        ImageCapabilityContract(
            capability_id="public_teaching_sample_template",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=ImageStage.FOUNDATION_FROZEN,
            promotion_rule="pixel_and_colorspace_teaching_sample_is_part_of_frozen_regression_bundle",
            workflows=("visual_object_modeling_and_capture_boundary_confirmation",),
        ),
        ImageCapabilityContract(
            capability_id="public_io_metadata_reproducibility_template",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=ImageStage.FOUNDATION_FROZEN,
            promotion_rule="image_io_metadata_reproducibility_sample_is_part_of_frozen_regression_bundle",
            workflows=("data_ingress_and_annotation_asset_loading",),
        ),
        ImageCapabilityContract(
            capability_id="workflow_visual_object_modeling_and_capture_boundary_confirmation",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=ImageStage.FOUNDATION_FROZEN,
            promotion_rule="workflow_is_bound_to_pixel_object_color_space_table_and_conversion_trace",
            workflows=("visual_object_modeling_and_capture_boundary_confirmation",),
        ),
        ImageCapabilityContract(
            capability_id="workflow_data_ingress_and_annotation_asset_loading",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=ImageStage.FOUNDATION_FROZEN,
            promotion_rule="workflow_uses_formal_pixel_objects_precision_cards_and_shared_diagnostic_tags",
            workflows=("data_ingress_and_annotation_asset_loading",),
        ),
        ImageCapabilityContract(
            capability_id="workflow_algorithm_selection_and_processing_chain_configuration",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            promotion_stage=ImageStage.FOUNDATION_FROZEN,
            promotion_rule="workflow_reuses_processing_cache_package_and_shared_runtime_diagnostics",
            workflows=("algorithm_selection_and_processing_chain_configuration",),
        ),
        ImageCapabilityContract(
            capability_id="opencv_workflow_organization_reference_only",
            commitment=ImageCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=ImageStage.FIRST_USABLE,
            promotion_rule="opencv_references_are_removed_from_public_workflow_wording",
            workflows=(
                "visual_object_modeling_and_capture_boundary_confirmation",
                "data_ingress_and_annotation_asset_loading",
                "algorithm_selection_and_processing_chain_configuration",
            ),
        ),
        ImageCapabilityContract(
            capability_id="matlab_image_processing_toolbox_capability_threshold",
            commitment=ImageCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=ImageStage.FIRST_USABLE,
            promotion_rule="self_hosted_pixel_and_color_space_contracts_match_threshold_reference_assets",
            workflows=(
                "data_ingress_and_annotation_asset_loading",
                "algorithm_selection_and_processing_chain_configuration",
            ),
        ),
        ImageCapabilityContract(
            capability_id="matlab_computer_vision_toolbox_result_interpretation_threshold",
            commitment=ImageCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=ImageStage.FIRST_USABLE,
            promotion_rule="result_interpretation_is_stable_without_external_toolbox_replay",
            workflows=("algorithm_selection_and_processing_chain_configuration",),
        ),
        ImageCapabilityContract(
            capability_id="foundation_frozen_scalar_baseline_profile",
            commitment=ImageCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=ImageStage.FIRST_USABLE,
            promotion_rule="scalar_baseline_is_linked_to_long_horizon_image_regression",
            workflows=(
                "data_ingress_and_annotation_asset_loading",
                "algorithm_selection_and_processing_chain_configuration",
            ),
        ),
        ImageCapabilityContract(
            capability_id="avx2_pixel_transform_and_convolution_evaluation",
            commitment=ImageCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=ImageStage.PERFORMANCE_CLOSURE,
            promotion_rule="avx2_lane_beats_scalar_baseline_on_user_visible_pixel_transform_workloads",
            workflows=("algorithm_selection_and_processing_chain_configuration",),
        ),
        ImageCapabilityContract(
            capability_id="avx512_feature_detection_and_morphology_evaluation",
            commitment=ImageCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=ImageStage.PERFORMANCE_CLOSURE,
            promotion_rule="avx512_lane_beats_scalar_baseline_for_feature_and_morphology_batches",
            workflows=("algorithm_selection_and_processing_chain_configuration",),
        ),
        ImageCapabilityContract(
            capability_id="cuda_image_video_operator_and_batch_inference_evaluation",
            commitment=ImageCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=ImageStage.PERFORMANCE_CLOSURE,
            promotion_rule="cuda_lane_improves_interactive_or_batch_image_workflows_without_breaking_formal_object_paths",
            workflows=("algorithm_selection_and_processing_chain_configuration",),
        ),
        ImageCapabilityContract(
            capability_id="external_bridge_exit_plan",
            commitment=ImageCommitmentLevel.INTERNAL_VALIDATION,
            promotion_stage=ImageStage.FIRST_USABLE,
            promotion_rule="all_public_assets_load_without_ad_hoc_external_bridge_scripts",
            workflows=(
                "visual_object_modeling_and_capture_boundary_confirmation",
                "data_ingress_and_annotation_asset_loading",
                "algorithm_selection_and_processing_chain_configuration",
            ),
        ),
    )


def _workflow_service_bindings() -> Tuple[ImageWorkflowServiceBinding, ...]:
    return (
        ImageWorkflowServiceBinding(
            workflow_id="visual_object_modeling_and_capture_boundary_confirmation",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            entrypoints=("pixel_object", "color_space_table", "conversion_trajectory_record"),
            relation_notes=(
                "pixel_object_is_the_primary_capture_boundary_entry",
                "conversion_trajectory_record_preserves_explainable_color_rewrites_for_visual_review",
            ),
        ),
        ImageWorkflowServiceBinding(
            workflow_id="data_ingress_and_annotation_asset_loading",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            entrypoints=("pixel_object", "color_space_table", "precision_card"),
            relation_notes=(
                "data_ingress_reuses_shared_runtime_diagnostic_tags",
                "precision_card_explains_channel_and_roundtrip_tolerance_before_annotation_reuse",
            ),
        ),
        ImageWorkflowServiceBinding(
            workflow_id="algorithm_selection_and_processing_chain_configuration",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            entrypoints=("pixel_object", "color_space_table", "conversion_trajectory_record", "precision_card"),
            relation_notes=(
                "processing_chain_configuration_reads_from_image_video_processing_cache_pack",
                "reference_profiles_remain_validation_only_and_do_not_replace_hala_owned_objects",
            ),
        ),
    )


def _workflow_service_binding(workflow_id: str) -> ImageWorkflowServiceBinding:
    for binding in _workflow_service_bindings():
        if binding.workflow_id == workflow_id:
            return binding
    raise KeyError(f"unknown image workflow binding: {workflow_id}")


def _attach_workflow_entry_diagnostic(
    package: Any,
    *,
    workflow_id: str,
    message: str,
) -> Any:
    binding = _workflow_service_binding(workflow_id)
    return replace(
        package,
        diagnostics=package.diagnostics
        + (
            _diagnostic(
                "HALA_IMAGE_WORKFLOW_ENTRY_DISPATCHED",
                DiagnosticSeverity.INFO,
                message,
                workflow_id=workflow_id,
                entrypoints=binding.entrypoints,
                commitment=binding.commitment.value,
                output_package_id=getattr(package, "package_id", ""),
                output_asset_path=getattr(package, "asset_path", ""),
                workspace_targets=getattr(package, "workspace_targets", ()),
            ),
        ),
    )


def _relation_contracts() -> Tuple[ImageRelationContract, ...]:
    return (
        ImageRelationContract(
            relation_id="relation.visual_object_modeling_and_capture_boundary_confirmation",
            counterparty="visual_object_modeling_and_capture_boundary_confirmation",
            relation_kind="workflow_service",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            stage=ImageStage.FOUNDATION_FROZEN,
            summary="pixel object, color space table, and conversion trajectory record are the only formal capture-boundary carriers",
            frozen_boundaries=(
                "pixel_object_starts_the_capture_boundary",
                "color_space_table_defines_reading_of_pixel_channels",
                "conversion_trace_preserves_explainable_visual_rewrites",
            ),
            evidence_assets=(
                "visual_result_object_pack/pixel_object",
                "visual_result_object_pack/color_space_table",
                "image_video_processing_cache_pack/conversion_trajectory_record",
            ),
        ),
        ImageRelationContract(
            relation_id="relation.data_ingress_and_annotation_asset_loading",
            counterparty="data_ingress_and_annotation_asset_loading",
            relation_kind="workflow_service",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            stage=ImageStage.FOUNDATION_FROZEN,
            summary="data ingress is frozen to consume formal pixel objects, color space tables, and precision cards instead of ad hoc loaders",
            frozen_boundaries=(
                "pixel_object_carries_dtype_and_channel_values_into_ingress",
                "color_space_table_carries_alias_and_range_meaning",
                "precision_card_explains_roundtrip_tolerance_before_annotation_reuse",
            ),
            evidence_assets=(
                "dataset_and_evaluation_sample_pack/image_io_metadata_reproducibility_sample",
                "image_video_processing_cache_pack/precision_card",
            ),
        ),
        ImageRelationContract(
            relation_id="relation.algorithm_selection_and_processing_chain_configuration",
            counterparty="algorithm_selection_and_processing_chain_configuration",
            relation_kind="workflow_service",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            stage=ImageStage.FOUNDATION_FROZEN,
            summary="algorithm chain configuration is frozen to reuse processing cache packages and public precision evidence",
            frozen_boundaries=(
                "processing_chain_reads_conversion_trace_from_processing_cache_pack",
                "precision_card_is_the_only_formal_numeric_explanation_card",
                "public_workflows_must_not_bypass_workspace_entry_or_cache_paths",
            ),
            evidence_assets=(
                "image_video_processing_cache_pack",
                "dataset_and_evaluation_sample_pack/image_algorithm_chain_lab_projection",
            ),
        ),
        ImageRelationContract(
            relation_id="relation.opencv_reference_scope",
            counterparty="OpenCV",
            relation_kind="reference_only",
            commitment=ImageCommitmentLevel.INTERNAL_VALIDATION,
            stage=ImageStage.FOUNDATION_FROZEN,
            summary="OpenCV is frozen as workflow-organization and migration reference only, never as the default implementation body",
            frozen_boundaries=(
                "reference_only_for_acceptance_and_migration",
                "public_objects_and_paths_remain_self_developed",
                "external_bridge_exit_condition_is_tracked_in_foundation_packet",
            ),
            evidence_assets=(
                "foundation/image_pixel_colorspace_packet",
                "dataset_and_evaluation_sample_pack/public_regression_samples",
            ),
        ),
        ImageRelationContract(
            relation_id="relation.runtime_error_model",
            counterparty="runtime.error_model",
            relation_kind="shared_foundation_dependency",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            stage=ImageStage.FOUNDATION_FROZEN,
            summary="pixel/colorspace diagnostics and failure semantics are frozen to the shared runtime error model and diagnostic tags",
            frozen_boundaries=(
                "no_private_exception_semantics",
                "diagnostic_tags_must_reuse_runtime_labels",
                "workspace_and_acceptance_assets_replay_runtime_codes_verbatim",
            ),
            evidence_assets=(
                "foundation/image_pixel_colorspace_packet",
                "foundation/image_pixel_colorspace_packet/acceptance_report",
                "workspace/image_pixel_colorspace_entry",
            ),
        ),
    )


def _shared_foundation_recycle_points() -> Tuple[ImageSharedFoundationRecyclePoint, ...]:
    all_objects = (
        "pixel_object",
        "color_space_table",
        "conversion_trajectory_record",
        "precision_card",
    )
    return (
        ImageSharedFoundationRecyclePoint(
            recycle_id="recycle.runtime_error_model",
            target_foundation="runtime.error_model",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            stage=ImageStage.FOUNDATION_FROZEN,
            reuse_policy="must_reuse_shared_runtime_failure_semantics",
            affected_objects=all_objects,
            blocked_private_forks=("private_exception_semantics",),
            evidence_assets=(
                "foundation/image_pixel_colorspace_packet",
                "foundation/image_pixel_colorspace_packet/acceptance_report",
            ),
            diagnostic_tags=("runtime.error_model",),
        ),
        ImageSharedFoundationRecyclePoint(
            recycle_id="recycle.runtime_diagnostic_tags",
            target_foundation="runtime.diagnostic_tags",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            stage=ImageStage.FOUNDATION_FROZEN,
            reuse_policy="must_reuse_shared_runtime_diagnostic_labels",
            affected_objects=all_objects,
            blocked_private_forks=("private_diagnostic_taxonomy",),
            evidence_assets=(
                "foundation/image_pixel_colorspace_packet",
                "workspace/image_pixel_colorspace_entry",
            ),
            diagnostic_tags=("runtime.diagnostic_tags",),
        ),
        ImageSharedFoundationRecyclePoint(
            recycle_id="recycle.memory_object_pool",
            target_foundation="memory.object_pool",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            stage=ImageStage.FOUNDATION_FROZEN,
            reuse_policy="must_reuse_shared_object_pool_for_intermediate_buffers",
            affected_objects=("pixel_object", "conversion_trajectory_record"),
            blocked_private_forks=("private_cache_model",),
            evidence_assets=(
                "image_video_processing_cache_pack",
                "foundation/image_pixel_colorspace_packet",
            ),
            diagnostic_tags=("runtime.diagnostic_tags", "image.pixel_object"),
        ),
        ImageSharedFoundationRecyclePoint(
            recycle_id="recycle.array_tensor_sparse_container",
            target_foundation="array.tensor_sparse_container",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            stage=ImageStage.FOUNDATION_FROZEN,
            reuse_policy="must_reuse_shared_tensor_and_sparse_container_exports",
            affected_objects=("pixel_object", "color_space_table", "precision_card"),
            blocked_private_forks=("private_shared_operator_exit",),
            evidence_assets=(
                "visual_result_object_pack/color_space_table",
                "image_video_processing_cache_pack/precision_card",
            ),
            diagnostic_tags=("runtime.diagnostic_tags", "image.color_space_table"),
        ),
        ImageSharedFoundationRecyclePoint(
            recycle_id="recycle.numeric_special_function_core",
            target_foundation="numeric.special_function_core",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            stage=ImageStage.FOUNDATION_FROZEN,
            reuse_policy="must_reuse_shared_numeric_core_for_conversion_and_precision_math",
            affected_objects=("color_space_table", "precision_card"),
            blocked_private_forks=("private_numeric_helper_stack",),
            evidence_assets=(
                "image_video_processing_cache_pack/precision_card",
                "dataset_and_evaluation_sample_pack/public_regression_samples",
            ),
            diagnostic_tags=("runtime.diagnostic_tags", "image.precision_card"),
        ),
    )


def _formal_asset_packs() -> Tuple[ImageFormalAssetPack, ...]:
    return (
        ImageFormalAssetPack(
            pack_id="visual_result_object_pack",
            display_name="Visual Result Object Pack",
            asset_path="visual_result_object_pack",
            contained_assets=(
                "visual_result_object_pack/pixel_object",
                "visual_result_object_pack/color_space_table",
            ),
            reuse_workflows=(
                "visual_object_modeling_and_capture_boundary_confirmation",
                "data_ingress_and_annotation_asset_loading",
            ),
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            integration_targets=_IMAGE_INTEGRATION_TARGETS,
        ),
        ImageFormalAssetPack(
            pack_id="image_video_processing_cache_pack",
            display_name="Image Video Processing Cache Pack",
            asset_path="image_video_processing_cache_pack",
            contained_assets=(
                "image_video_processing_cache_pack/conversion_trajectory_record",
                "image_video_processing_cache_pack/precision_card",
            ),
            reuse_workflows=(
                "data_ingress_and_annotation_asset_loading",
                "algorithm_selection_and_processing_chain_configuration",
            ),
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            integration_targets=_IMAGE_INTEGRATION_TARGETS,
        ),
        ImageFormalAssetPack(
            pack_id="dataset_and_evaluation_sample_pack",
            display_name="Dataset And Evaluation Sample Pack",
            asset_path=_IMAGE_DATASET_SAMPLE_PACK_PATH,
            contained_assets=(
                _IMAGE_TEACHING_SAMPLE_ASSET_PATH,
                _IMAGE_IO_METADATA_SAMPLE_ASSET_PATH,
                _IMAGE_ALGORITHM_CHAIN_SAMPLE_ASSET_PATH,
                _IMAGE_PUBLIC_REGRESSION_SAMPLES_PATH,
            ),
            reuse_workflows=(
                "visual_object_modeling_and_capture_boundary_confirmation",
                "data_ingress_and_annotation_asset_loading",
                "algorithm_selection_and_processing_chain_configuration",
            ),
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            integration_targets=_IMAGE_INTEGRATION_TARGETS,
        ),
    )


def _acceptance_gates() -> Tuple[ImageAcceptanceGate, ...]:
    return (
        ImageAcceptanceGate(
            gate_id="image_functional_completeness_gate",
            dimension=ImageGateDimension.FUNCTIONAL_COMPLETENESS,
            metric_id="formal_object_coverage_ratio",
            comparator=">=",
            threshold=1.0,
            unit="ratio",
            evidence_assets=(
                "visual_result_object_pack/pixel_object",
                "visual_result_object_pack/color_space_table",
                "image_video_processing_cache_pack/conversion_trajectory_record",
                "image_video_processing_cache_pack/precision_card",
            ),
        ),
        ImageAcceptanceGate(
            gate_id="image_numerical_stability_gate",
            dimension=ImageGateDimension.NUMERICAL_STABILITY,
            metric_id="max_roundtrip_error",
            comparator="<=",
            threshold=5.0e-3,
            unit="unit_interval_or_native_channel_range",
            evidence_assets=("image_video_processing_cache_pack/precision_card",),
        ),
        ImageAcceptanceGate(
            gate_id="image_performance_ceiling_gate",
            dimension=ImageGateDimension.PERFORMANCE_CEILING,
            metric_id="baseline_scalar_path_ready_ratio",
            comparator=">=",
            threshold=1.0,
            unit="ratio",
            evidence_assets=("image_video_processing_cache_pack/conversion_trajectory_record",),
        ),
    )


def _template_assets() -> Tuple[ImageTemplateAsset, ...]:
    return (
        ImageTemplateAsset(
            template_id="pixel_and_colorspace_teaching_sample",
            scenario="pixel_and_colorspace_teaching_sample",
            workflow_id="visual_object_modeling_and_capture_boundary_confirmation",
            asset_path=_IMAGE_TEACHING_SAMPLE_ASSET_PATH,
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="opencv_workflow_organization_reference",
        ),
        ImageTemplateAsset(
            template_id="image_io_metadata_reproducibility_sample",
            scenario="image_io_and_metadata_research_reproduction",
            workflow_id="data_ingress_and_annotation_asset_loading",
            asset_path=_IMAGE_IO_METADATA_SAMPLE_ASSET_PATH,
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="matlab_image_processing_toolbox_capability_threshold",
        ),
    )


def _hardware_evaluation_lanes() -> Tuple[ImageHardwareEvaluationLane, ...]:
    return (
        ImageHardwareEvaluationLane(
            lane_id="avx2_pixel_transform_and_convolution",
            display_name="AVX2 Pixel Transform And Convolution",
            commitment=ImageCommitmentLevel.INTERNAL_VALIDATION,
            intended_stage=ImageStage.PERFORMANCE_CLOSURE,
            exit_condition="promote_only_if_user_visible_latency_or_throughput_improves",
        ),
        ImageHardwareEvaluationLane(
            lane_id="avx512_feature_detection_and_morphology",
            display_name="AVX-512 Feature Detection And Morphology",
            commitment=ImageCommitmentLevel.INTERNAL_VALIDATION,
            intended_stage=ImageStage.PERFORMANCE_CLOSURE,
            exit_condition="promote_only_if_batch_feature_workflows_show_stable_user_benefit",
        ),
        ImageHardwareEvaluationLane(
            lane_id="cuda_image_video_operator_and_batch_inference",
            display_name="CUDA Image Video Operator And Batch Inference",
            commitment=ImageCommitmentLevel.INTERNAL_VALIDATION,
            intended_stage=ImageStage.PERFORMANCE_CLOSURE,
            exit_condition="promote_only_if_interactive_or_batch_user_experience_improves",
        ),
    )


def _external_bridge_plans() -> Tuple[ImageExternalBridgePlan, ...]:
    return (
        ImageExternalBridgePlan(
            bridge_id="opencv_workflow_reference",
            scope=_IMAGE_EXTERNAL_BRIDGE_POLICY["opencv_scope"],
            replacement_plan=_IMAGE_EXTERNAL_BRIDGE_POLICY["opencv_replacement_plan"],
            exit_condition=_IMAGE_EXTERNAL_BRIDGE_POLICY["opencv_exit_condition"],
            reference_only=True,
        ),
        ImageExternalBridgePlan(
            bridge_id="matlab_template_threshold_reference",
            scope=_IMAGE_EXTERNAL_BRIDGE_POLICY["matlab_scope"],
            replacement_plan="retain_only_template_and_threshold_reference_materials",
            exit_condition=_IMAGE_EXTERNAL_BRIDGE_POLICY["matlab_exit_condition"],
            reference_only=True,
        ),
    )


def _performance_baseline() -> ImagePerformanceBaseline:
    return ImagePerformanceBaseline(
        baseline_id="hala.image.performance_baseline.foundation_frozen.scalar.v1",
        stage=ImageStage.FOUNDATION_FROZEN,
        commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
        profile_path="performance_profiles/foundation_frozen_scalar_baseline",
        scalar_path_name="self_developed_scalar_reference_path",
        workload="srgb_lab_ycbcr_and_hsv_public_acceptance_bundle",
        pixels_per_batch=4096,
        target_latency_ms=2.5,
        target_pixels_per_second=1600000.0,
        diagnostics=(
            _diagnostic(
                "HALA_IMAGE_SCALAR_BASELINE_FROZEN",
                DiagnosticSeverity.INFO,
                "scalar baseline is frozen as the performance floor for pixel and colorspace regression",
                pixels_per_batch=4096,
                target_latency_ms=2.5,
            ),
        ),
    )


def _hardware_promotion_evaluation() -> ImageHardwarePromotionEvaluation:
    return ImageHardwarePromotionEvaluation(
        evaluation_id="hala.image.hardware_promotion_evaluation.v1",
        stage=ImageStage.FOUNDATION_FROZEN,
        baseline_profile_path="performance_profiles/foundation_frozen_scalar_baseline",
        candidate_lanes=tuple(item.lane_id for item in _hardware_evaluation_lanes()),
        promotion_policy="promote_only_when_user_visible_latency_or_throughput_improves_without_breaking_formal_object_paths",
        evidence_requirements=(
            "public_acceptance_gates_remain_green",
            "workspace_entry_and_processing_cache_paths_remain_stable",
            "teaching_sample_and_io_metadata_sample_replay_without_bridge_regression",
        ),
        diagnostics=(
            _diagnostic(
                "HALA_IMAGE_HARDWARE_PROMOTION_EVALUATION_READY",
                DiagnosticSeverity.INFO,
                "hardware promotion evaluation is frozen behind the scalar baseline and public workflow evidence",
                candidate_lane_count=3,
            ),
        ),
    )


def _shared_foundation_alignment() -> Dict[str, str]:
    return {
        "runtime_error_model": "aligned",
        "runtime_diagnostic_tags": "aligned",
        "memory_object_pool": "reuse_required",
        "array_tensor_sparse_container": "reuse_required",
        "numeric_special_function_core": "reuse_required",
    }


def _acceptance_thresholds() -> Dict[str, Any]:
    return {
        "functionality_completeness": {
            "required_frozen_objects": (
                "pixel_object",
                "color_space_table",
                "conversion_trajectory_record",
                "precision_card",
            ),
            "required_workflow_contracts": (
                "visual_object_modeling_and_capture_boundary_confirmation",
                "data_ingress_and_annotation_asset_loading",
                "algorithm_selection_and_processing_chain_configuration",
            ),
            "required_relation_contracts": 5,
            "required_shared_recycle_points": 5,
            "required_public_template_assets": 2,
            "required_public_task_entries": 5,
            "required_public_acceptance_cases": 3,
            "required_public_archivable_assets": len(_IMAGE_PUBLIC_ASSET_FILES),
        },
        "numerical_stability": {
            "max_roundtrip_error": 5.0e-3,
        },
        "performance_ceiling": {
            "baseline_scalar_path_ready_ratio": 1.0,
        },
    }


def _asset_paths() -> Tuple[str, ...]:
    return (
        "foundation/image_pixel_colorspace_packet",
        "visual_result_object_pack",
        "visual_result_object_pack/pixel_object",
        "visual_result_object_pack/color_space_table",
        "image_video_processing_cache_pack",
        "image_video_processing_cache_pack/conversion_trajectory_record",
        "image_video_processing_cache_pack/precision_card",
        _IMAGE_DATASET_SAMPLE_PACK_PATH,
        _IMAGE_TEACHING_SAMPLE_ASSET_PATH,
        _IMAGE_IO_METADATA_SAMPLE_ASSET_PATH,
        _IMAGE_ALGORITHM_CHAIN_SAMPLE_ASSET_PATH,
        _IMAGE_INTERNAL_WIDE_GAMUT_SAMPLE_ASSET_PATH,
        _IMAGE_PUBLIC_REGRESSION_SAMPLES_PATH,
        "performance_profiles/foundation_frozen_scalar_baseline",
        "performance_profiles/hardware_promotion_evaluation",
        "workspace/image_pixel_colorspace_entry",
    )


def _stage_deliverables() -> Tuple[ImageStageDeliverable, ...]:
    return (
        ImageStageDeliverable(
            deliverable_id="foundation_function_contracts",
            category="function",
            stage=ImageStage.FOUNDATION_FROZEN,
            summary="freeze pixel object, color space table, conversion trajectory record, and precision card semantics inside formal asset packs",
            asset_path="visual_result_object_pack",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            promotion_target=ImageStage.FIRST_USABLE,
            audience=_IMAGE_AUDIENCE,
        ),
        ImageStageDeliverable(
            deliverable_id="foundation_performance_baseline",
            category="performance",
            stage=ImageStage.FOUNDATION_FROZEN,
            summary="freeze scalar baseline metrics before AVX2, AVX-512, or CUDA promotion enters the mainline",
            asset_path="performance_profiles/foundation_frozen_scalar_baseline",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            promotion_target=ImageStage.FIRST_USABLE,
            audience=("image_vision_algorithm_engineer",),
        ),
        ImageStageDeliverable(
            deliverable_id="foundation_diagnostic_contracts",
            category="diagnostics",
            stage=ImageStage.FOUNDATION_FROZEN,
            summary="align runtime error model, diagnostic tags, allocator reuse, tensor containers, and numeric helpers",
            asset_path="runtime.error_model",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            promotion_target=ImageStage.FIRST_USABLE,
            audience=_IMAGE_AUDIENCE,
        ),
        ImageStageDeliverable(
            deliverable_id="foundation_shared_recycle_points",
            category="foundation",
            stage=ImageStage.FOUNDATION_FROZEN,
            summary="freeze shared runtime, allocator, tensor, numeric reuse points and the workflow/OpenCV/runtime relation contracts",
            asset_path="foundation/image_pixel_colorspace_packet",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            promotion_target=ImageStage.FIRST_USABLE,
            audience=_IMAGE_AUDIENCE,
        ),
        ImageStageDeliverable(
            deliverable_id="foundation_reference_documentation",
            category="documentation",
            stage=ImageStage.FOUNDATION_FROZEN,
            summary="limit OpenCV to workflow reference and MATLAB toolboxes to thresholds and interpretation assets",
            asset_path="opencv_workflow_organization_reference",
            commitment=ImageCommitmentLevel.INTERNAL_VALIDATION,
            promotion_target=ImageStage.FIRST_USABLE,
            audience=("image_vision_algorithm_engineer",),
        ),
        ImageStageDeliverable(
            deliverable_id="foundation_packet_manifest",
            category="documentation",
            stage=ImageStage.FOUNDATION_FROZEN,
            summary="publish the image pixel and colorspace foundation packet as a formal engineering asset",
            asset_path="foundation/image_pixel_colorspace_packet",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            promotion_target=ImageStage.FIRST_USABLE,
            audience=_IMAGE_AUDIENCE,
        ),
        ImageStageDeliverable(
            deliverable_id="foundation_workspace_integration_entry",
            category="integration",
            stage=ImageStage.FOUNDATION_FROZEN,
            summary="route frozen pixel and colorspace packages into desktop shell, task scheduler, and project space",
            asset_path="workspace/image_pixel_colorspace_entry",
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            promotion_target=ImageStage.CROSS_MODULE,
            audience=_IMAGE_AUDIENCE,
        ),
        ImageStageDeliverable(
            deliverable_id="foundation_template_assets",
            category="templates",
            stage=ImageStage.FOUNDATION_FROZEN,
            summary="publish teaching and image I/O metadata reproducibility samples as formal reusable assets",
            asset_path=_IMAGE_TEACHING_SAMPLE_ASSET_PATH,
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            promotion_target=ImageStage.FIRST_USABLE,
            audience=_IMAGE_AUDIENCE,
        ),
        ImageStageDeliverable(
            deliverable_id="foundation_public_samples",
            category="public_samples",
            stage=ImageStage.FOUNDATION_FROZEN,
            summary="land public I/O metadata reproducibility and regression samples as reusable engineering assets",
            asset_path=_IMAGE_PUBLIC_REGRESSION_SAMPLES_PATH,
            commitment=ImageCommitmentLevel.PUBLIC_MAINLINE,
            promotion_target=ImageStage.FIRST_USABLE,
            audience=_IMAGE_AUDIENCE,
        ),
    )


def _task_sheet() -> Tuple[ImageTaskSheetEntry, ...]:
    return (
        ImageTaskSheetEntry(
            task_id="freeze.pixel_object.contract",
            stage=ImageStage.FOUNDATION_FROZEN,
            summary="formalize pixel object naming, version semantics, parameter ranges, and workspace carrier",
            status="public",
            public=True,
            owner_scope="image.pixel_colorspace",
            outputs=("visual_result_object_pack/pixel_object",),
        ),
        ImageTaskSheetEntry(
            task_id="freeze.colorspace_table.contract",
            stage=ImageStage.FOUNDATION_FROZEN,
            summary="freeze color space table order, aliases, native channel ranges, and workflow roles",
            status="public",
            public=True,
            owner_scope="image.pixel_colorspace",
            outputs=("visual_result_object_pack/color_space_table",),
        ),
        ImageTaskSheetEntry(
            task_id="freeze.trace_and_precision.acceptance",
            stage=ImageStage.FOUNDATION_FROZEN,
            summary="publish conversion trajectory and precision card acceptance metrics for formal workflows",
            status="public",
            public=True,
            owner_scope="image.pixel_colorspace",
            outputs=(
                "image_video_processing_cache_pack/conversion_trajectory_record",
                "image_video_processing_cache_pack/precision_card",
            ),
        ),
        ImageTaskSheetEntry(
            task_id="freeze.shared_foundation.and_relation_contracts",
            stage=ImageStage.FOUNDATION_FROZEN,
            summary="freeze shared runtime/memory/tensor/numeric recycle points and relations to workflows, OpenCV, and runtime error model",
            status="public",
            public=True,
            owner_scope="image.pixel_colorspace",
            outputs=(
                "foundation/image_pixel_colorspace_packet",
                "workspace/image_pixel_colorspace_entry",
            ),
        ),
        ImageTaskSheetEntry(
            task_id="freeze.public_examples.and_workspace_entry",
            stage=ImageStage.FOUNDATION_FROZEN,
            summary="land public teaching, I/O metadata reproducibility, and regression sample assets plus workspace entry",
            status="public",
            public=True,
            owner_scope="image.pixel_colorspace",
            outputs=(
                _IMAGE_TEACHING_SAMPLE_ASSET_PATH,
                _IMAGE_IO_METADATA_SAMPLE_ASSET_PATH,
                _IMAGE_ALGORITHM_CHAIN_SAMPLE_ASSET_PATH,
                _IMAGE_PUBLIC_REGRESSION_SAMPLES_PATH,
                "workspace/image_pixel_colorspace_entry",
            ),
        ),
        ImageTaskSheetEntry(
            task_id="validate.hardware.promotion.exit",
            stage=ImageStage.PERFORMANCE_CLOSURE,
            summary="measure AVX2, AVX-512, and CUDA benefit before any public performance promise",
            status="internal_validation",
            public=False,
            owner_scope="image.pixel_colorspace.performance",
            outputs=(
                "performance_profiles/foundation_frozen_scalar_baseline",
                "performance_profiles/hardware_promotion_evaluation",
            ),
        ),
    )


def _acceptance_cases() -> Tuple[ImageAcceptanceCase, ...]:
    return (
        ImageAcceptanceCase(
            case_id="image_public_teaching_sample",
            scenario="pixel_and_colorspace_teaching_sample",
            workflow_id="visual_object_modeling_and_capture_boundary_confirmation",
            source_pixel_values=(0.10, 0.60, 0.25),
            source_colorspace="srgb",
            destination_colorspace="hsv",
            sample_count=64,
            public=True,
            expected_note_prefix="formal_external_contract",
            reference_profile="opencv_workflow_organization_reference",
        ),
        ImageAcceptanceCase(
            case_id="image_public_io_metadata_sample",
            scenario="image_io_and_metadata_research_reproduction",
            workflow_id="data_ingress_and_annotation_asset_loading",
            source_pixel_values=(0.80, 0.30, 0.15),
            source_colorspace="srgb",
            destination_colorspace="ycbcr601",
            sample_count=64,
            public=True,
            expected_note_prefix="formal_external_contract",
            reference_profile="matlab_image_processing_toolbox_capability_threshold",
        ),
        ImageAcceptanceCase(
            case_id="image_algorithm_chain_lab_projection",
            scenario="algorithm_selection_and_processing_chain_configuration",
            workflow_id="algorithm_selection_and_processing_chain_configuration",
            source_pixel_values=(0.25, 0.50, 0.75),
            source_colorspace="srgb",
            destination_colorspace="lab",
            sample_count=96,
            public=True,
            expected_note_prefix="formal_external_contract",
            reference_profile="matlab_computer_vision_toolbox_result_interpretation_threshold",
        ),
        ImageAcceptanceCase(
            case_id="image_internal_wide_gamut_bridge",
            scenario="wide_gamut_bridge_internal_validation",
            workflow_id="algorithm_selection_and_processing_chain_configuration",
            source_pixel_values=(0.20, 0.40, 0.60),
            source_colorspace="rec2020",
            destination_colorspace="displayp3",
            sample_count=96,
            public=False,
            expected_note_prefix="internal_validation_only",
            reference_profile="opencv_workflow_organization_reference",
        ),
    )


def _dataset_sample_identity(sample_id: str, scenario: str) -> Tuple[str, str, str]:
    if scenario == "pixel_and_colorspace_teaching_sample":
        return (
            _IMAGE_TEACHING_SAMPLE_ID,
            _IMAGE_TEACHING_SAMPLE_ASSET_PATH,
            _IMAGE_TEACHING_SAMPLE_PACKAGE_ID,
        )
    if scenario == "image_io_and_metadata_research_reproduction":
        return (
            _IMAGE_IO_METADATA_SAMPLE_ID,
            _IMAGE_IO_METADATA_SAMPLE_ASSET_PATH,
            _IMAGE_IO_METADATA_SAMPLE_PACKAGE_ID,
        )
    if sample_id == _IMAGE_ALGORITHM_CHAIN_SAMPLE_ID:
        return (
            sample_id,
            _IMAGE_ALGORITHM_CHAIN_SAMPLE_ASSET_PATH,
            f"hala.image.dataset_sample_pack.{sample_id}.v1",
        )
    if sample_id == _IMAGE_INTERNAL_WIDE_GAMUT_SAMPLE_ID:
        return (
            sample_id,
            _IMAGE_INTERNAL_WIDE_GAMUT_SAMPLE_ASSET_PATH,
            f"hala.image.dataset_sample_pack.{sample_id}.v1",
        )
    return (
        sample_id,
        f"{_IMAGE_DATASET_SAMPLE_PACK_PATH}/{sample_id}",
        f"hala.image.dataset_sample_pack.{sample_id}.v1",
    )


def _normalize_regression_sample_identifier(identifier: str) -> str:
    if not isinstance(identifier, str):
        raise TypeError("image regression sample identifier must be a string")
    normalized = identifier.strip()
    if not normalized:
        raise ValueError("image regression sample identifier must be non-empty")
    return normalized


def _acceptance_case_lookup_keys(case: ImageAcceptanceCase) -> Tuple[str, ...]:
    sample_id, asset_path, package_id = _dataset_sample_identity(case.case_id, case.scenario)
    return tuple(
        dict.fromkeys(
            (
                case.case_id,
                sample_id,
                package_id,
                case.scenario,
                asset_path,
            )
        )
    )


def _resolve_acceptance_case(
    case: ImageAcceptanceCase | str,
    *,
    public_only: bool | None = None,
) -> ImageAcceptanceCase:
    if isinstance(case, ImageAcceptanceCase):
        if public_only and not case.public:
            raise KeyError(
                "image regression sample is internal_validation_only; "
                "pass public_only=False to resolve it"
            )
        return case

    lookup_key = _normalize_regression_sample_identifier(case)
    internal_only_match = False

    for acceptance_case in _acceptance_cases():
        if lookup_key not in _acceptance_case_lookup_keys(acceptance_case):
            continue
        if public_only and not acceptance_case.public:
            internal_only_match = True
            break
        return acceptance_case

    if internal_only_match:
        raise KeyError(
            f"image regression sample {case!r} is internal_validation_only; "
            "pass public_only=False to resolve it"
        )

    scope = "public " if public_only else ""
    raise KeyError(f"unknown {scope}image regression sample: {case}")


def _metric_passes(comparator: str, measured_value: float, threshold: float) -> bool:
    if comparator == ">=":
        return measured_value >= threshold
    if comparator == "<=":
        return measured_value <= threshold
    raise ValueError(f"unsupported comparator: {comparator}")


def _precision_note_contract_fields(note: str) -> Dict[str, str]:
    tokens = [token.strip() for token in str(note).split(";") if token.strip()]
    interpretation_status = ""
    performance_path = ""
    stage = ""

    for token in tokens[1:]:
        if "=" in token:
            key, value = token.split("=", 1)
            normalized_key = key.strip().lower().replace("-", "_")
            normalized_value = value.strip()
            if normalized_key == "performance_path":
                performance_path = normalized_value
            elif normalized_key == "stage":
                stage = normalized_value
        elif not interpretation_status:
            interpretation_status = token

    return {
        "contract_level": tokens[0] if tokens else "",
        "interpretation_status": interpretation_status,
        "performance_path": performance_path,
        "stage": stage,
    }


def _public_acceptance_evaluations(
    evaluations: collections_abc.Iterable[ImageAcceptanceEvaluation],
) -> Tuple[ImageAcceptanceEvaluation, ...]:
    return tuple(item for item in evaluations if item.case.public)


def _acceptance_case_pass_ratio(
    evaluations: collections_abc.Sequence[ImageAcceptanceEvaluation],
) -> float:
    if not evaluations:
        return 0.0
    return float(sum(1 for item in evaluations if item.passed)) / float(len(evaluations))


def _acceptance_scalar_ready_ratio(
    evaluations: collections_abc.Sequence[ImageAcceptanceEvaluation],
) -> float:
    if not evaluations:
        return 0.0
    return float(
        sum(
            1
            for item in evaluations
            if item.sample_package.precision_card.performance_path == "scalar"
        )
    ) / float(len(evaluations))


def _acceptance_report_failure_codes(report: ImageAcceptanceReport) -> Tuple[str, ...]:
    failure_codes = []
    tolerance = 1.0e-9
    public_evaluations = _public_acceptance_evaluations(report.evaluations)

    for evaluation in report.evaluations:
        note_fields = _precision_note_contract_fields(evaluation.sample_package.precision_card.note)
        observed_contract_level = (
            evaluation.sample_package.precision_card.contract_level or note_fields["contract_level"]
        )
        expected_passed = observed_contract_level == evaluation.case.expected_note_prefix
        if evaluation.passed != expected_passed:
            failure_codes.append("acceptance_evaluation_passed_mismatch")

        expected_roundtrip_error = float(evaluation.sample_package.precision_card.max_roundtrip_error)
        if abs(float(evaluation.measured_max_roundtrip_error) - expected_roundtrip_error) > tolerance:
            failure_codes.append("acceptance_evaluation_roundtrip_error_mismatch")

    derived_metrics = {
        "public_acceptance_case_pass_ratio": _acceptance_case_pass_ratio(public_evaluations),
        "max_roundtrip_error": max(
            (item.measured_max_roundtrip_error for item in public_evaluations),
            default=0.0,
        ),
        "baseline_scalar_path_ready_ratio": _acceptance_scalar_ready_ratio(public_evaluations),
    }
    for metric_id, expected_value in derived_metrics.items():
        observed_value = report.metrics.get(metric_id)
        if observed_value is None:
            failure_codes.append(f"acceptance_metric_{metric_id}_missing")
            continue
        if abs(float(observed_value) - float(expected_value)) > tolerance:
            failure_codes.append(f"acceptance_metric_{metric_id}_mismatch")

    for gate_evaluation in report.gate_evaluations:
        metric_id = gate_evaluation.gate.metric_id
        observed_metric = report.metrics.get(metric_id)
        if observed_metric is None:
            failure_codes.append(f"acceptance_gate_metric_{metric_id}_missing")
            continue
        if abs(float(gate_evaluation.measured_value) - float(observed_metric)) > tolerance:
            failure_codes.append(f"acceptance_gate_measured_value_{metric_id}_mismatch")
        expected_gate_passed = _metric_passes(
            gate_evaluation.gate.comparator,
            float(observed_metric),
            float(gate_evaluation.gate.threshold),
        )
        if gate_evaluation.passed != expected_gate_passed:
            failure_codes.append(f"acceptance_gate_passed_{metric_id}_mismatch")

    expected_report_passed = all(item.passed for item in public_evaluations) and all(
        item.passed for item in report.gate_evaluations
    )
    if report.passed != expected_report_passed:
        failure_codes.append("acceptance_report_passed_mismatch")

    return tuple(dict.fromkeys(failure_codes))


def _foundation_packet_failure_codes(packet: ImageFoundationPacket) -> Tuple[str, ...]:
    failure_codes = []

    if packet.packet_id != HALA_IMAGE_FOUNDATION_PACKET:
        failure_codes.append("foundation_packet_id_mismatch")
    if packet.stage != ImageStage.FOUNDATION_FROZEN:
        failure_codes.append("foundation_stage_not_foundation_frozen")
    if tuple(packet.frozen_objects) != _IMAGE_FROZEN_OBJECTS:
        failure_codes.append("foundation_frozen_objects_mismatch")
    if tuple(packet.public_operations) != _IMAGE_PUBLIC_OPERATIONS:
        failure_codes.append("foundation_public_operations_mismatch")
    if tuple(packet.public_capabilities) != _IMAGE_PUBLIC_CAPABILITIES:
        failure_codes.append("foundation_public_capabilities_mismatch")
    if tuple(packet.internal_validation_capabilities) != _IMAGE_INTERNAL_VALIDATION_CAPABILITIES:
        failure_codes.append("foundation_internal_validation_capabilities_mismatch")
    if tuple(packet.internal_validation_only_capabilities) != _IMAGE_INTERNAL_VALIDATION_CAPABILITIES:
        failure_codes.append("foundation_internal_validation_only_capabilities_mismatch")
    if tuple(packet.runtime_alignment) != _IMAGE_RUNTIME_ALIGNMENT:
        failure_codes.append("foundation_runtime_alignment_mismatch")
    if tuple(packet.integration_targets) != _IMAGE_INTEGRATION_TARGETS:
        failure_codes.append("foundation_integration_targets_mismatch")
    if tuple(packet.reference_profiles) != _IMAGE_REFERENCE_PROFILES:
        failure_codes.append("foundation_reference_profiles_mismatch")
    if tuple(packet.diagnostic_tags) != _IMAGE_DIAGNOSTIC_TAGS:
        failure_codes.append("foundation_diagnostic_tags_mismatch")
    if tuple(packet.asset_paths) != _asset_paths():
        failure_codes.append("foundation_asset_paths_mismatch")
    if dict(packet.external_bridge_policy) != dict(_IMAGE_EXTERNAL_BRIDGE_POLICY):
        failure_codes.append("foundation_external_bridge_policy_mismatch")
    if _canonical_json(packet.external_bridge_plans) != _canonical_json(_external_bridge_plans()):
        failure_codes.append("foundation_external_bridge_plans_mismatch")
    if "external_bridge_exit_plan" not in packet.internal_validation_capabilities:
        failure_codes.append("foundation_external_bridge_exit_plan_missing")
    if "external_bridge_exit_plan" not in packet.internal_validation_only_capabilities:
        failure_codes.append("foundation_external_bridge_exit_plan_not_internal_only")
    if _IMAGE_PUBLIC_REGRESSION_SAMPLES_PATH not in packet.asset_paths:
        failure_codes.append("foundation_public_regression_bundle_untracked")
    if _IMAGE_INTERNAL_WIDE_GAMUT_SAMPLE_ASSET_PATH not in packet.asset_paths:
        failure_codes.append("foundation_internal_bridge_sample_untracked")

    public_sample_payload = _hala_image_frozen_asset_payload("image_pixel_colorspace_public_regression_samples")
    public_samples = tuple(
        _load_frozen_image_dataclass(ImageDatasetSamplePackage, item)
        for item in public_sample_payload
    )
    failure_codes.extend(_public_regression_sample_failure_codes(public_samples))
    if any(sample.sample_id == _IMAGE_INTERNAL_WIDE_GAMUT_SAMPLE_ID for sample in public_samples):
        failure_codes.append("foundation_public_bundle_contains_internal_bridge_sample")
    if any(sample.asset_path == _IMAGE_INTERNAL_WIDE_GAMUT_SAMPLE_ASSET_PATH for sample in public_samples):
        failure_codes.append("foundation_public_bundle_contains_internal_bridge_asset_path")

    return tuple(dict.fromkeys(failure_codes))


def _dataclass_field_default(dataclass_type: Any, field_name: str) -> Any:
    field_info = dataclass_type.__dataclass_fields__[field_name]
    if field_info.default is not MISSING:
        return field_info.default
    if field_info.default_factory is not MISSING:
        return field_info.default_factory()
    raise KeyError(f"{dataclass_type.__name__}.{field_name} does not define a default value")


def _audit_carrier_metadata(
    failure_codes: list[str],
    *,
    failure_prefix: str,
    value: Any,
    dataclass_type: Any,
    targets_field: str,
    expected_targets: Any = None,
) -> None:
    expected_contract_id = _dataclass_field_default(dataclass_type, "contract_id")
    if getattr(value, "contract_id", None) != expected_contract_id:
        failure_codes.append(f"{failure_prefix}_contract_id_mismatch")

    expected_semantic_tags = tuple(_dataclass_field_default(dataclass_type, "semantic_tags"))
    if tuple(getattr(value, "semantic_tags", ())) != expected_semantic_tags:
        failure_codes.append(f"{failure_prefix}_semantic_tags_mismatch")

    if expected_targets is None:
        expected_targets = _dataclass_field_default(dataclass_type, targets_field)
    expected_targets = tuple(expected_targets)
    if tuple(getattr(value, targets_field, ())) != expected_targets:
        failure_codes.append(f"{failure_prefix}_{targets_field}_mismatch")

    expected_schema_version = _dataclass_field_default(dataclass_type, "schema_version")
    if int(getattr(value, "schema_version", -1)) != int(expected_schema_version):
        failure_codes.append(f"{failure_prefix}_schema_version_mismatch")

    expected_version_tag = _dataclass_field_default(dataclass_type, "version_tag")
    if getattr(value, "version_tag", None) != expected_version_tag:
        failure_codes.append(f"{failure_prefix}_version_tag_mismatch")

    expected_asset_path = _dataclass_field_default(dataclass_type, "asset_path")
    if getattr(value, "asset_path", None) != expected_asset_path:
        failure_codes.append(f"{failure_prefix}_asset_path_mismatch")


def _find_diagnostic(
    diagnostics: Tuple[DiagnosticRecord, ...],
    code: str,
) -> Optional[DiagnosticRecord]:
    return next((diagnostic for diagnostic in diagnostics if diagnostic.code == code), None)


def _diagnostic_context_mapping(diagnostic: Optional[DiagnosticRecord]) -> Mapping[str, Any]:
    if diagnostic is None or not isinstance(diagnostic.context, collections_abc.Mapping):
        return {}
    return diagnostic.context


def _diagnostic_context_tuple(value: Any) -> Tuple[Any, ...]:
    if isinstance(value, tuple):
        return value
    if isinstance(value, list):
        return tuple(value)
    return ()


def _diagnostic_context_int(context: Mapping[str, Any], key: str) -> Optional[int]:
    try:
        return int(context[key])
    except (KeyError, TypeError, ValueError):
        return None


def _diagnostic_context_float_matches(
    context: Mapping[str, Any],
    key: str,
    expected: float,
    *,
    tolerance: float = 1.0e-9,
) -> bool:
    try:
        observed = float(context[key])
    except (KeyError, TypeError, ValueError):
        return False
    return math.isclose(observed, float(expected), rel_tol=0.0, abs_tol=tolerance)


def audit_image_foundation_quartet(
    pixel_object: PixelObject,
    color_space_table: ColorSpaceTable,
    conversion_trajectory_record: ColorConversionTrace,
    precision_card: PrecisionCard,
) -> ImageFoundationQuartetAudit:
    failure_codes = []
    colorspace_map = {record.identifier: record for record in color_space_table.records}
    tolerance = 1.0e-9

    _audit_carrier_metadata(
        failure_codes,
        failure_prefix="pixel_object",
        value=pixel_object,
        dataclass_type=PixelObject,
        targets_field="workspace_targets",
    )
    _audit_carrier_metadata(
        failure_codes,
        failure_prefix="color_space_table",
        value=color_space_table,
        dataclass_type=ColorSpaceTable,
        targets_field="integrations",
        expected_targets=_IMAGE_INTEGRATION_TARGETS,
    )
    _audit_carrier_metadata(
        failure_codes,
        failure_prefix="conversion_trajectory_record",
        value=conversion_trajectory_record,
        dataclass_type=ColorConversionTrace,
        targets_field="workspace_targets",
    )
    _audit_carrier_metadata(
        failure_codes,
        failure_prefix="precision_card",
        value=precision_card,
        dataclass_type=PrecisionCard,
        targets_field="workspace_targets",
    )
    if not conversion_trajectory_record.backend:
        failure_codes.append("conversion_trajectory_record_backend_missing")

    if len(colorspace_map) != len(color_space_table.records):
        failure_codes.append("duplicate_colorspace_identifier")

    pixel_record = colorspace_map.get(pixel_object.colorspace.identifier)
    if pixel_record is None:
        failure_codes.append("pixel_colorspace_missing_from_table")
    else:
        if len(pixel_object.values) != int(pixel_record.channels):
            failure_codes.append("pixel_channel_count_mismatch")
        else:
            for value, lo, hi in zip(pixel_object.values, pixel_record.channel_min, pixel_record.channel_max):
                if float(value) < float(lo) - tolerance or float(value) > float(hi) + tolerance:
                    failure_codes.append("pixel_value_out_of_range")
                    break

    table_diagnostic = _find_diagnostic(
        color_space_table.diagnostics,
        "HALA_IMAGE_COLORSPACE_TABLE_FROZEN",
    )
    table_context = _diagnostic_context_mapping(table_diagnostic)
    expected_alias_count = sum(len(record.aliases) for record in color_space_table.records)
    if table_diagnostic is None:
        failure_codes.append("color_space_table_frozen_diagnostic_missing")
    else:
        if _diagnostic_context_int(table_context, "record_count") != len(color_space_table.records):
            failure_codes.append("color_space_table_record_count_diagnostic_mismatch")
        if _diagnostic_context_int(table_context, "alias_count") != expected_alias_count:
            failure_codes.append("color_space_table_alias_count_diagnostic_mismatch")

    for record in color_space_table.records:
        _audit_carrier_metadata(
            failure_codes,
            failure_prefix=f"color_space_record_{record.identifier}",
            value=record,
            dataclass_type=type(record),
            targets_field="integrations",
            expected_targets=_IMAGE_INTEGRATION_TARGETS,
        )
        record_diagnostic = _find_diagnostic(record.diagnostics, "HALA_IMAGE_COLORSPACE_FROZEN")
        record_context = _diagnostic_context_mapping(record_diagnostic)
        if record_diagnostic is None:
            failure_codes.append(f"color_space_record_{record.identifier}_frozen_diagnostic_missing")
        elif record_context.get("colorspace") != record.identifier:
            failure_codes.append(f"color_space_record_{record.identifier}_colorspace_diagnostic_mismatch")

    for failure_code, colorspace_name in (
        ("trace_source_missing_from_table", conversion_trajectory_record.source_colorspace),
        ("trace_destination_missing_from_table", conversion_trajectory_record.destination_colorspace),
        ("precision_source_missing_from_table", precision_card.source_colorspace),
        ("precision_destination_missing_from_table", precision_card.destination_colorspace),
    ):
        if colorspace_name not in colorspace_map:
            failure_codes.append(failure_code)

    if not conversion_trajectory_record.path:
        failure_codes.append("trace_path_empty")
    else:
        if conversion_trajectory_record.path[0] != conversion_trajectory_record.source_colorspace:
            failure_codes.append("trace_source_path_mismatch")
        if conversion_trajectory_record.path[-1] != conversion_trajectory_record.destination_colorspace:
            failure_codes.append("trace_destination_path_mismatch")
        if (
            conversion_trajectory_record.source_colorspace != conversion_trajectory_record.destination_colorspace
            and len(conversion_trajectory_record.path) < 2
        ):
            failure_codes.append("trace_path_too_short")
        if any(colorspace_name not in colorspace_map for colorspace_name in conversion_trajectory_record.path):
            failure_codes.append("trace_path_colorspace_missing_from_table")

    trace_ready_diagnostic = _find_diagnostic(
        conversion_trajectory_record.diagnostics,
        "HALA_IMAGE_CONVERSION_TRACE_READY",
    )
    trace_ready_context = _diagnostic_context_mapping(trace_ready_diagnostic)
    if trace_ready_diagnostic is None:
        failure_codes.append("trace_ready_diagnostic_missing")
    else:
        if _diagnostic_context_tuple(trace_ready_context.get("path")) != tuple(
            conversion_trajectory_record.path
        ):
            failure_codes.append("trace_path_diagnostic_mismatch")
        if trace_ready_context.get("backend") != conversion_trajectory_record.backend:
            failure_codes.append("trace_backend_diagnostic_mismatch")
        if _diagnostic_context_int(trace_ready_context, "step_count") != len(
            conversion_trajectory_record.steps
        ):
            failure_codes.append("trace_step_count_diagnostic_mismatch")
        if not _diagnostic_context_float_matches(
            trace_ready_context,
            "final_step_max_error",
            conversion_trajectory_record.final_step_max_error,
        ):
            failure_codes.append("trace_final_step_max_error_diagnostic_mismatch")
        if not _diagnostic_context_float_matches(
            trace_ready_context,
            "total_elapsed_us",
            conversion_trajectory_record.total_elapsed_us,
        ):
            failure_codes.append("trace_total_elapsed_us_diagnostic_mismatch")

    expected_step_count = max(0, len(conversion_trajectory_record.path) - 1)
    if conversion_trajectory_record.steps and len(conversion_trajectory_record.steps) != expected_step_count:
        failure_codes.append("trace_step_count_mismatch")
    for index, step in enumerate(conversion_trajectory_record.steps):
        if int(step.step_index) != index:
            failure_codes.append("trace_step_index_mismatch")
            break
        if conversion_trajectory_record.path:
            if index + 1 >= len(conversion_trajectory_record.path):
                failure_codes.append("trace_step_count_mismatch")
                break
            if step.source_colorspace != conversion_trajectory_record.path[index]:
                failure_codes.append("trace_step_source_mismatch")
                break
            if step.destination_colorspace != conversion_trajectory_record.path[index + 1]:
                failure_codes.append("trace_step_destination_mismatch")
                break

    trace_source_record = colorspace_map.get(conversion_trajectory_record.source_colorspace)
    trace_destination_record = colorspace_map.get(conversion_trajectory_record.destination_colorspace)
    expected_adaptations = ()
    if trace_source_record is not None and trace_destination_record is not None:
        expected_adaptations = tuple(
            dict(item)
            for item in _conversion_illuminant_adaptations(
                trace_source_record,
                trace_destination_record,
            )
        )

    adaptation_diagnostic = next(
        (
            diag
            for diag in conversion_trajectory_record.diagnostics
            if diag.code == "HALA_IMAGE_ILLUMINANT_ADAPTATION_APPLIED"
        ),
        None,
    )
    if expected_adaptations:
        if adaptation_diagnostic is None:
            failure_codes.append("trace_illuminant_adaptation_diagnostic_missing")
        else:
            try:
                observed_adaptation_count = int(adaptation_diagnostic.context.get("adaptation_count", -1))
            except (TypeError, ValueError):
                observed_adaptation_count = -1
            observed_adaptations = tuple(
                dict(item)
                for item in adaptation_diagnostic.context.get("adaptations", ())
                if isinstance(item, collections_abc.Mapping)
            )
            if observed_adaptation_count != len(expected_adaptations):
                failure_codes.append("trace_illuminant_adaptation_count_mismatch")
            if observed_adaptations != expected_adaptations:
                failure_codes.append("trace_illuminant_adaptation_context_mismatch")
    elif adaptation_diagnostic is not None:
        failure_codes.append("trace_unexpected_illuminant_adaptation_diagnostic")

    if conversion_trajectory_record.destination_colorspace != pixel_object.colorspace.identifier:
        failure_codes.append("pixel_destination_mismatch")
    if precision_card.source_colorspace != conversion_trajectory_record.source_colorspace:
        failure_codes.append("precision_source_mismatch")
    if precision_card.destination_colorspace != conversion_trajectory_record.destination_colorspace:
        failure_codes.append("precision_destination_mismatch")
    if precision_card.destination_colorspace != pixel_object.colorspace.identifier:
        failure_codes.append("precision_pixel_colorspace_mismatch")
    if int(precision_card.sample_count) < 3:
        failure_codes.append("precision_sample_count_too_small")
    if (
        float(precision_card.max_roundtrip_error) < 0.0
        or float(precision_card.mean_roundtrip_error) < 0.0
        or float(precision_card.max_channel_error) < 0.0
    ):
        failure_codes.append("precision_metric_negative")

    note_fields = _precision_note_contract_fields(precision_card.note)
    if note_fields["contract_level"] != precision_card.contract_level:
        failure_codes.append("precision_contract_level_mismatch")
    if note_fields["interpretation_status"] != precision_card.interpretation_status:
        failure_codes.append("precision_interpretation_status_mismatch")
    if note_fields["performance_path"] != precision_card.performance_path:
        failure_codes.append("precision_performance_path_mismatch")
    if note_fields["stage"] != precision_card.stage:
        failure_codes.append("precision_stage_field_mismatch")
    if precision_card.stage != ImageStage.FOUNDATION_FROZEN.value:
        failure_codes.append("precision_stage_not_foundation_frozen")

    precision_ready_diagnostic = _find_diagnostic(
        precision_card.diagnostics,
        "HALA_IMAGE_PRECISION_CARD_READY",
    )
    precision_ready_context = _diagnostic_context_mapping(precision_ready_diagnostic)
    if precision_ready_diagnostic is None:
        failure_codes.append("precision_ready_diagnostic_missing")
    else:
        if precision_ready_context.get("source") != precision_card.source_colorspace:
            failure_codes.append("precision_source_diagnostic_mismatch")
        if precision_ready_context.get("destination") != precision_card.destination_colorspace:
            failure_codes.append("precision_destination_diagnostic_mismatch")
        if _diagnostic_context_int(precision_ready_context, "samples") != int(precision_card.sample_count):
            failure_codes.append("precision_sample_count_diagnostic_mismatch")
        if precision_ready_context.get("backend") not in {"python", "c_ctypes"}:
            failure_codes.append("precision_backend_diagnostic_invalid")
        if precision_ready_context.get("contract_level") != precision_card.contract_level:
            failure_codes.append("precision_contract_level_diagnostic_mismatch")
        if precision_ready_context.get("interpretation_status") != precision_card.interpretation_status:
            failure_codes.append("precision_interpretation_status_diagnostic_mismatch")
        if precision_ready_context.get("performance_path") != precision_card.performance_path:
            failure_codes.append("precision_performance_path_diagnostic_mismatch")
        if precision_ready_context.get("stage") != precision_card.stage:
            failure_codes.append("precision_stage_diagnostic_mismatch")

    normalized_failures = tuple(dict.fromkeys(failure_codes))
    passed = not normalized_failures
    diagnostics = (
        _diagnostic(
            "HALA_IMAGE_FOUNDATION_QUARTET_AUDITED",
            DiagnosticSeverity.INFO if passed else DiagnosticSeverity.WARNING,
            (
                "frozen pixel/colorspace quartet passed the foundation contract audit"
                if passed
                else "frozen pixel/colorspace quartet violated the foundation contract audit"
            ),
            passed=passed,
            failure_codes=normalized_failures,
            source_colorspace=conversion_trajectory_record.source_colorspace,
            destination_colorspace=conversion_trajectory_record.destination_colorspace,
            stage=precision_card.stage,
        ),
    )
    return ImageFoundationQuartetAudit(
        passed=passed,
        failure_codes=normalized_failures,
        diagnostics=diagnostics,
    )


def _require_image_foundation_quartet(
    pixel_object: PixelObject,
    color_space_table: ColorSpaceTable,
    conversion_trajectory_record: ColorConversionTrace,
    precision_card: PrecisionCard,
) -> None:
    audit = audit_image_foundation_quartet(
        pixel_object,
        color_space_table,
        conversion_trajectory_record,
        precision_card,
    )
    if audit.passed:
        return
    raise ValueError(
        "image foundation quartet audit failed: " + ", ".join(audit.failure_codes)
    )


def _freeze_foundation_trace_record(trace: ColorConversionTrace) -> ColorConversionTrace:
    diagnostics = []
    for diagnostic in trace.diagnostics:
        if diagnostic.code == "HALA_IMAGE_CONVERSION_TRACE_READY":
            diagnostics.append(
                replace(
                    diagnostic,
                    context={**diagnostic.context, "total_elapsed_us": 0.0},
                )
            )
        else:
            diagnostics.append(diagnostic)
    return replace(
        trace,
        steps=tuple(replace(step, elapsed_us=0.0) for step in trace.steps),
        total_elapsed_us=0.0,
        diagnostics=tuple(diagnostics),
    )


def _build_core_objects(
    source_pixel_values: Tuple[float, ...],
    source_colorspace: str,
    destination_colorspace: str,
    sample_count: int,
) -> Tuple[PixelObject, ColorSpaceTable, ColorConversionTrace, PrecisionCard]:
    source_pixel = make_pixel_object(source_pixel_values, source_colorspace)
    converted_pixel, trace = convert_pixel_object(source_pixel, destination_colorspace)
    trace = _freeze_foundation_trace_record(trace)
    precision = compute_precision_card(source_colorspace, destination_colorspace, sample_count=sample_count)
    table = build_color_space_table()
    _require_image_foundation_quartet(converted_pixel, table, trace, precision)
    return converted_pixel, table, trace, precision


def build_image_visual_result_object_package(
    source_pixel_values: Tuple[float, ...] = (0.25, 0.50, 0.75),
    source_colorspace: str = "srgb",
    destination_colorspace: str = "lab",
    sample_count: int = 96,
) -> ImageVisualResultObjectPackage:
    pixel_object, color_space_table, trace, precision = _build_core_objects(
        source_pixel_values,
        source_colorspace,
        destination_colorspace,
        sample_count,
    )
    return ImageVisualResultObjectPackage(
        package_id="hala.image.visual_result_object_pack.v1",
        pixel_object=pixel_object,
        color_space_table=color_space_table,
        conversion_trajectory_record=trace,
        precision_card=precision,
        workspace_targets=_IMAGE_INTEGRATION_TARGETS,
        diagnostics=(
            _diagnostic(
                "HALA_IMAGE_VISUAL_RESULT_OBJECT_PACKAGE_READY",
                DiagnosticSeverity.INFO,
                "visual result object package is ready for workspace and project integration",
                source_colorspace=source_colorspace,
                destination_colorspace=destination_colorspace,
            ),
        ),
    )


def build_image_processing_cache_package(
    source_pixel_values: Tuple[float, ...] = (0.20, 0.40, 0.60),
    source_colorspace: str = "srgb",
    destination_colorspace: str = "ycbcr601",
    sample_count: int = 96,
) -> ImageProcessingCachePackage:
    pixel_object, color_space_table, trace, precision = _build_core_objects(
        source_pixel_values,
        source_colorspace,
        destination_colorspace,
        sample_count,
    )
    return ImageProcessingCachePackage(
        package_id="hala.image.processing_cache_pack.v1",
        pixel_object=pixel_object,
        color_space_table=color_space_table,
        conversion_trajectory_record=trace,
        precision_card=precision,
        workspace_targets=_IMAGE_INTEGRATION_TARGETS,
        diagnostics=(
            _diagnostic(
                "HALA_IMAGE_PROCESSING_CACHE_PACKAGE_READY",
                DiagnosticSeverity.INFO,
                "processing cache package is frozen for algorithm chain configuration",
                source_colorspace=source_colorspace,
                destination_colorspace=destination_colorspace,
            ),
        ),
    )


def build_image_teaching_sample() -> ImageDatasetSamplePackage:
    _, _, package_id = _dataset_sample_identity(
        _IMAGE_TEACHING_SAMPLE_ID,
        "pixel_and_colorspace_teaching_sample",
    )
    pixel_object, color_space_table, trace, precision = _build_core_objects(
        (0.10, 0.60, 0.25),
        "srgb",
        "hsv",
        64,
    )
    return ImageDatasetSamplePackage(
        package_id=package_id,
        sample_id=_IMAGE_TEACHING_SAMPLE_ID,
        scenario="pixel_and_colorspace_teaching_sample",
        workflow_id="visual_object_modeling_and_capture_boundary_confirmation",
        pixel_object=pixel_object,
        color_space_table=color_space_table,
        conversion_trajectory_record=trace,
        precision_card=precision,
        workspace_targets=_IMAGE_INTEGRATION_TARGETS,
        asset_path=_IMAGE_TEACHING_SAMPLE_ASSET_PATH,
        diagnostics=(
            _diagnostic(
                "HALA_IMAGE_TEACHING_SAMPLE_READY",
                DiagnosticSeverity.INFO,
                "teaching sample is frozen as a formal public example",
                sample_id=_IMAGE_TEACHING_SAMPLE_ID,
            ),
        ),
    )


def build_image_io_metadata_reproducibility_sample() -> ImageDatasetSamplePackage:
    _, _, package_id = _dataset_sample_identity(
        _IMAGE_IO_METADATA_SAMPLE_ID,
        "image_io_and_metadata_research_reproduction",
    )
    pixel_object, color_space_table, trace, precision = _build_core_objects(
        (0.80, 0.30, 0.15),
        "srgb",
        "ycbcr601",
        64,
    )
    return ImageDatasetSamplePackage(
        package_id=package_id,
        sample_id=_IMAGE_IO_METADATA_SAMPLE_ID,
        scenario="image_io_and_metadata_research_reproduction",
        workflow_id="data_ingress_and_annotation_asset_loading",
        pixel_object=pixel_object,
        color_space_table=color_space_table,
        conversion_trajectory_record=trace,
        precision_card=precision,
        workspace_targets=_IMAGE_INTEGRATION_TARGETS,
        asset_path=_IMAGE_IO_METADATA_SAMPLE_ASSET_PATH,
        diagnostics=(
            _diagnostic(
                "HALA_IMAGE_IO_METADATA_SAMPLE_READY",
                DiagnosticSeverity.INFO,
                "image I/O and metadata reproducibility sample is frozen as a formal public example",
                metadata_fields=(
                    "colorspace",
                    "dtype",
                    "format",
                    "precision_card",
                    "conversion_trajectory_record",
                ),
            ),
        ),
    )


def build_image_algorithm_chain_sample() -> ImageDatasetSamplePackage:
    return build_image_regression_sample_package(_IMAGE_ALGORITHM_CHAIN_SAMPLE_ID)


def build_image_internal_wide_gamut_bridge_sample() -> ImageDatasetSamplePackage:
    return build_image_regression_sample_package(_IMAGE_INTERNAL_WIDE_GAMUT_SAMPLE_ID)


def build_image_regression_sample_package(case: ImageAcceptanceCase | str) -> ImageDatasetSamplePackage:
    acceptance_case = _resolve_acceptance_case(case, public_only=False)
    canonical_sample_id, asset_path, package_id = _dataset_sample_identity(
        acceptance_case.case_id,
        acceptance_case.scenario,
    )
    pixel_object, color_space_table, trace, precision = _build_core_objects(
        acceptance_case.source_pixel_values,
        acceptance_case.source_colorspace,
        acceptance_case.destination_colorspace,
        acceptance_case.sample_count,
    )
    return ImageDatasetSamplePackage(
        package_id=package_id,
        sample_id=canonical_sample_id,
        scenario=acceptance_case.scenario,
        workflow_id=acceptance_case.workflow_id,
        pixel_object=pixel_object,
        color_space_table=color_space_table,
        conversion_trajectory_record=trace,
        precision_card=precision,
        workspace_targets=_IMAGE_INTEGRATION_TARGETS,
        asset_path=asset_path,
        diagnostics=(
            _diagnostic(
                "HALA_IMAGE_REGRESSION_SAMPLE_READY",
                DiagnosticSeverity.INFO,
                "image regression sample package is ready for frozen acceptance and workspace replay",
                case_id=acceptance_case.case_id,
                workflow_id=acceptance_case.workflow_id,
                reference_profile=acceptance_case.reference_profile,
            ),
        ),
    )


def visual_object_modeling_and_capture_boundary_confirmation(
    source_pixel_values: Tuple[float, ...] = (0.10, 0.60, 0.25),
    source_colorspace: str = "srgb",
    destination_colorspace: str = "hsv",
    sample_count: int = 64,
) -> ImageVisualResultObjectPackage:
    package = build_image_visual_result_object_package(
        source_pixel_values=source_pixel_values,
        source_colorspace=source_colorspace,
        destination_colorspace=destination_colorspace,
        sample_count=sample_count,
    )
    return _attach_workflow_entry_diagnostic(
        package,
        workflow_id="visual_object_modeling_and_capture_boundary_confirmation",
        message="capture-boundary confirmation is dispatching through the formal visual result package",
    )


def data_ingress_and_annotation_asset_loading(
    path: Union[str, Path],
    *,
    source_colorspace: Optional[str] = None,
    destination_colorspace: str = "ycbcr601",
    sample_count: int = 64,
    representative_strategy: str = "mean",
    sample_id: Optional[str] = None,
) -> ImageDatasetSamplePackage:
    from hala.image.io import build_image_io_metadata_package

    package = build_image_io_metadata_package(
        path,
        source_colorspace=source_colorspace,
        destination_colorspace=destination_colorspace,
        sample_count=sample_count,
        representative_strategy=representative_strategy,
        sample_id=sample_id,
    )
    return _attach_workflow_entry_diagnostic(
        package,
        workflow_id="data_ingress_and_annotation_asset_loading",
        message="data ingress and annotation asset loading is dispatching through the formal I/O metadata package",
    )


def algorithm_selection_and_processing_chain_configuration(
    source_pixel_values: Tuple[float, ...] = (0.25, 0.50, 0.75),
    source_colorspace: str = "srgb",
    destination_colorspace: str = "lab",
    sample_count: int = 96,
) -> ImageProcessingCachePackage:
    package = build_image_processing_cache_package(
        source_pixel_values=source_pixel_values,
        source_colorspace=source_colorspace,
        destination_colorspace=destination_colorspace,
        sample_count=sample_count,
    )
    return _attach_workflow_entry_diagnostic(
        package,
        workflow_id="algorithm_selection_and_processing_chain_configuration",
        message="algorithm chain configuration is dispatching through the formal processing cache package",
    )


def image_regression_sample_packages(*, public_only: bool = True) -> Tuple[ImageDatasetSamplePackage, ...]:
    if public_only:
        payload = _hala_image_frozen_asset_payload("image_pixel_colorspace_public_regression_samples")
        packages = tuple(
            _load_frozen_image_dataclass(ImageDatasetSamplePackage, item)
            for item in payload
        )
        failure_codes = _public_regression_sample_failure_codes(packages)
        if failure_codes:
            raise ValueError(
                "frozen public ImageDatasetSamplePackage replay failed bundle audit: "
                + ", ".join(failure_codes)
            )
        return packages

    packages = []
    for case in _acceptance_cases():
        if public_only and not case.public:
            continue
        packages.append(build_image_regression_sample_package(case))
    return tuple(packages)


def image_regression_sample_package(
    identifier: str,
    *,
    public_only: bool = True,
) -> ImageDatasetSamplePackage:
    acceptance_case = _resolve_acceptance_case(identifier, public_only=public_only)
    if not acceptance_case.public:
        return build_image_regression_sample_package(acceptance_case)

    canonical_sample_id, asset_path, package_id = _dataset_sample_identity(
        acceptance_case.case_id,
        acceptance_case.scenario,
    )
    for package in image_regression_sample_packages(public_only=True):
        if (
            package.sample_id == canonical_sample_id
            and package.asset_path == asset_path
            and package.package_id == package_id
        ):
            return package

    raise KeyError(
        f"frozen public image regression sample is missing for {acceptance_case.case_id!r}"
    )


def _build_image_acceptance_report(*, public_only: bool) -> ImageAcceptanceReport:
    thresholds = _acceptance_thresholds()
    public_tasks = tuple(item for item in _task_sheet() if item.public)
    public_templates = tuple(item for item in _template_assets() if item.commitment == ImageCommitmentLevel.PUBLIC_MAINLINE)
    evaluations = []

    for case in _acceptance_cases():
        if public_only and not case.public:
            continue
        sample = build_image_regression_sample_package(case)
        note = sample.precision_card.note
        observed_contract_level = sample.precision_card.contract_level or note.split(";", 1)[0]
        passed = observed_contract_level == case.expected_note_prefix
        diagnostics = list(sample.diagnostics)
        if not passed:
            diagnostics.append(
                _diagnostic(
                    "HALA_IMAGE_ACCEPTANCE_NOTE_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "precision card note does not satisfy the frozen acceptance case expectation",
                    case_id=case.case_id,
                    expected_prefix=case.expected_note_prefix,
                    observed_contract_level=observed_contract_level,
                    observed_note=note,
                )
            )
        evaluations.append(
            ImageAcceptanceEvaluation(
                case=case,
                sample_package=sample,
                passed=passed,
                measured_max_roundtrip_error=sample.precision_card.max_roundtrip_error,
                diagnostics=tuple(diagnostics),
            )
        )

    public_evaluations = _public_acceptance_evaluations(evaluations)
    metrics = {
        "formal_object_coverage_ratio": float(len(_formal_objects())) / float(
            len(thresholds["functionality_completeness"]["required_frozen_objects"])
        ),
        "formal_asset_pack_coverage_ratio": float(len(_formal_asset_packs())) / 3.0,
        "workflow_coverage_ratio": float(len(_workflow_contracts())) / float(
            len(thresholds["functionality_completeness"]["required_workflow_contracts"])
        ),
        "workflow_binding_ratio": float(len(_workflow_service_bindings())) / float(len(_workflow_contracts())),
        "relation_contract_coverage_ratio": float(len(_relation_contracts())) / float(
            thresholds["functionality_completeness"]["required_relation_contracts"]
        ),
        "shared_recycle_point_coverage_ratio": float(len(_shared_foundation_recycle_points())) / float(
            thresholds["functionality_completeness"]["required_shared_recycle_points"]
        ),
        "capability_contract_coverage_ratio": float(len(_capability_contracts())) / float(
            len(_IMAGE_PUBLIC_CAPABILITIES) + len(_IMAGE_INTERNAL_VALIDATION_CAPABILITIES)
        ),
        "public_template_example_ratio": float(len(public_templates)) / float(
            thresholds["functionality_completeness"]["required_public_template_assets"]
        ),
        "public_task_sheet_ratio": float(len(public_tasks)) / float(
            thresholds["functionality_completeness"]["required_public_task_entries"]
        ),
        "public_acceptance_case_coverage_ratio": float(len(public_evaluations)) / float(
            thresholds["functionality_completeness"]["required_public_acceptance_cases"]
        ),
        "public_acceptance_case_pass_ratio": _acceptance_case_pass_ratio(public_evaluations),
        "public_archivable_asset_ratio": float(len(_IMAGE_PUBLIC_ASSET_FILES)) / float(
            thresholds["functionality_completeness"]["required_public_archivable_assets"]
        ),
        "max_roundtrip_error": max(
            (item.measured_max_roundtrip_error for item in public_evaluations),
            default=0.0,
        ),
        "baseline_scalar_path_ready_ratio": _acceptance_scalar_ready_ratio(public_evaluations),
    }

    gate_evaluations = []
    diagnostics = []
    for gate in _acceptance_gates():
        measured_value = float(metrics.get(gate.metric_id, 0.0))
        passed = _metric_passes(gate.comparator, measured_value, gate.threshold)
        gate_evaluations.append(
            ImageGateEvaluation(
                gate=gate,
                measured_value=measured_value,
                passed=passed,
            )
        )
        if not passed:
            diagnostics.append(
                _diagnostic(
                    "HALA_IMAGE_ACCEPTANCE_GATE_FAILED",
                    DiagnosticSeverity.WARNING,
                    "image pixel/colorspace acceptance gate failed",
                    gate_id=gate.gate_id,
                    metric_id=gate.metric_id,
                    measured_value=measured_value,
                    threshold=gate.threshold,
                    comparator=gate.comparator,
                )
            )

    failed_public_cases = tuple(item.case.case_id for item in public_evaluations if not item.passed)
    if failed_public_cases:
        diagnostics.append(
            _diagnostic(
                "HALA_IMAGE_ACCEPTANCE_CASE_FAILED",
                DiagnosticSeverity.WARNING,
                "public image acceptance cases failed the frozen precision-card contract check",
                failed_case_ids=failed_public_cases,
                failed_case_count=len(failed_public_cases),
            )
        )

    if not diagnostics:
        diagnostics.append(
            _diagnostic(
                "HALA_IMAGE_ACCEPTANCE_GATE_PASSED",
                DiagnosticSeverity.INFO,
                "image pixel/colorspace frozen acceptance gates and public cases are satisfied",
                gate_count=len(gate_evaluations),
            )
        )

    return ImageAcceptanceReport(
        report_id="hala.image.acceptance_report.foundation.v1",
        evaluations=tuple(evaluations),
        gate_evaluations=tuple(gate_evaluations),
        metrics=metrics,
        diagnostics=tuple(diagnostics),
        passed=(not failed_public_cases) and all(item.passed for item in gate_evaluations),
    )


def image_acceptance_report(*, public_only: bool = True) -> ImageAcceptanceReport:
    if public_only:
        return _load_frozen_image_dataclass(
            ImageAcceptanceReport,
            _hala_image_frozen_asset_payload("image_pixel_colorspace_acceptance_report"),
        )

    return _build_image_acceptance_report(public_only=False)


def _assemble_image_workspace_entry(
    foundation_packet: ImageFoundationPacket,
    visual_result_pack: ImageVisualResultObjectPackage,
    processing_cache_pack: ImageProcessingCachePackage,
    regression_samples: Tuple[ImageDatasetSamplePackage, ...],
    acceptance_report: ImageAcceptanceReport,
) -> ImageWorkspaceEntry:
    diagnostics = list(foundation_packet.diagnostics)
    diagnostics.extend(visual_result_pack.diagnostics)
    diagnostics.extend(processing_cache_pack.diagnostics)
    diagnostics.extend(acceptance_report.diagnostics)
    for sample in regression_samples:
        diagnostics.extend(sample.diagnostics)
    return ImageWorkspaceEntry(
        entry_id=HALA_IMAGE_WORKSPACE_ENTRY_ID,
        foundation_packet=foundation_packet,
        visual_result_object_package=visual_result_pack,
        processing_cache_package=processing_cache_pack,
        regression_samples=regression_samples,
        acceptance_report=acceptance_report,
        integration_targets=_IMAGE_INTEGRATION_TARGETS,
        diagnostics=tuple(diagnostics),
    )


def hala_image_workspace_entry() -> ImageWorkspaceEntry:
    foundation_packet = hala_image_foundation_packet()
    visual_result_pack = frozen_image_visual_result_object_package()
    processing_cache_pack = frozen_image_processing_cache_package()
    regression_samples = image_regression_sample_packages(public_only=True)
    acceptance_report = image_acceptance_report(public_only=True)
    return _assemble_image_workspace_entry(
        foundation_packet=foundation_packet,
        visual_result_pack=visual_result_pack,
        processing_cache_pack=processing_cache_pack,
        regression_samples=regression_samples,
        acceptance_report=acceptance_report,
    )


def hala_image_foundation_packet() -> ImageFoundationPacket:
    surface_packet = python_surface_backend_packet("image_pixel_colorspace", _IMAGE_PUBLIC_OPERATIONS)
    diagnostics = list(surface_packet.diagnostics)
    stage_deliverables = _stage_deliverables()
    task_sheet = _task_sheet()
    acceptance_cases = _acceptance_cases()
    capability_contracts = _capability_contracts()
    workflow_service_bindings = _workflow_service_bindings()
    relation_contracts = _relation_contracts()
    formal_asset_packs = _formal_asset_packs()
    shared_foundation_recycle_points = _shared_foundation_recycle_points()
    performance_baseline = _performance_baseline()
    hardware_promotion_evaluation = _hardware_promotion_evaluation()
    diagnostics.append(
        _diagnostic(
            "HALA_IMAGE_FOUNDATION_FROZEN",
            DiagnosticSeverity.INFO,
            "pixel and colorspace foundation is frozen around formal objects, workflows, acceptance gates, and integration targets",
            stage=ImageStage.FOUNDATION_FROZEN.value,
        )
    )
    diagnostics.append(
        _diagnostic(
            "HALA_IMAGE_REFERENCE_SCOPE",
            DiagnosticSeverity.INFO,
            "OpenCV is limited to workflow reference while MATLAB toolboxes define capability and interpretation thresholds",
            reference_profiles=_IMAGE_REFERENCE_PROFILES,
        )
    )
    diagnostics.append(
        _diagnostic(
            "HALA_IMAGE_FOUNDATION_STAGE_DELIVERABLES_READY",
            DiagnosticSeverity.INFO,
            "foundation stage deliverables, task sheet, and acceptance cases are frozen for formal project reuse",
            deliverable_count=len(stage_deliverables),
            task_count=len(task_sheet),
            acceptance_case_count=len(acceptance_cases),
        )
    )
    diagnostics.append(
        _diagnostic(
            "HALA_IMAGE_CAPABILITY_CONTRACTS_FROZEN",
            DiagnosticSeverity.INFO,
            "public and internal-validation image capabilities are frozen with explicit promotion stages",
            public_capabilities=len(_IMAGE_PUBLIC_CAPABILITIES),
            internal_validation_capabilities=len(_IMAGE_INTERNAL_VALIDATION_CAPABILITIES),
            capability_contracts=len(capability_contracts),
        )
    )
    diagnostics.append(
        _diagnostic(
            "HALA_IMAGE_WORKFLOW_RELATIONS_FROZEN",
            DiagnosticSeverity.INFO,
            "image workflows are bound to formal pixel and colorspace objects plus reusable asset packs",
            workflow_bindings=len(workflow_service_bindings),
            formal_asset_packs=len(formal_asset_packs),
        )
    )
    diagnostics.append(
        _diagnostic(
            "HALA_IMAGE_RELATION_CONTRACTS_READY",
            DiagnosticSeverity.INFO,
            "workflow, OpenCV reference scope, and runtime error model relations are frozen as formal contracts",
            relation_contracts=len(relation_contracts),
        )
    )
    diagnostics.append(
        _diagnostic(
            "HALA_IMAGE_SHARED_RECYCLE_POINTS_FROZEN",
            DiagnosticSeverity.INFO,
            "shared runtime, memory, tensor, and numeric recycle points are frozen with explicit no-fork boundaries",
            recycle_points=len(shared_foundation_recycle_points),
        )
    )
    return ImageFoundationPacket(
        packet_id=HALA_IMAGE_FOUNDATION_PACKET,
        stage=ImageStage.FOUNDATION_FROZEN,
        surface_packet=surface_packet,
        frozen_objects=_IMAGE_FROZEN_OBJECTS,
        public_operations=_IMAGE_PUBLIC_OPERATIONS,
        public_capabilities=_IMAGE_PUBLIC_CAPABILITIES,
        internal_validation_capabilities=_IMAGE_INTERNAL_VALIDATION_CAPABILITIES,
        internal_validation_only_capabilities=_IMAGE_INTERNAL_VALIDATION_CAPABILITIES,
        capability_contracts=capability_contracts,
        workflow_service_bindings=workflow_service_bindings,
        relation_contracts=relation_contracts,
        formal_objects=_formal_objects(),
        formal_asset_packs=formal_asset_packs,
        workflows=_workflow_contracts(),
        acceptance_gates=_acceptance_gates(),
        template_assets=_template_assets(),
        stage_deliverables=stage_deliverables,
        task_sheet=task_sheet,
        acceptance_cases=acceptance_cases,
        hardware_evaluation_lanes=_hardware_evaluation_lanes(),
        external_bridge_plans=_external_bridge_plans(),
        shared_foundation_alignment=_shared_foundation_alignment(),
        shared_foundation_recycle_points=shared_foundation_recycle_points,
        acceptance_thresholds=_acceptance_thresholds(),
        asset_paths=_asset_paths(),
        external_bridge_policy=dict(_IMAGE_EXTERNAL_BRIDGE_POLICY),
        integration_targets=_IMAGE_INTEGRATION_TARGETS,
        runtime_alignment=_IMAGE_RUNTIME_ALIGNMENT,
        reference_profiles=_IMAGE_REFERENCE_PROFILES,
        diagnostic_tags=_IMAGE_DIAGNOSTIC_TAGS,
        performance_baseline=performance_baseline,
        hardware_promotion_evaluation=hardware_promotion_evaluation,
        diagnostics=tuple(diagnostics),
    )


def _canonical_json(value: Any) -> str:
    return json.dumps(_frozen_asset_value(value), indent=2, sort_keys=True, ensure_ascii=True)


def _canonical_asset_digest(value: Any) -> str:
    return hashlib.sha256(_canonical_json(value).encode("utf-8")).hexdigest()


def _canonical_asset_text(text: str) -> str:
    try:
        return _canonical_json(json.loads(text))
    except json.JSONDecodeError:
        return text


def _canonical_text_digest(text: str) -> str:
    return hashlib.sha256(_canonical_asset_text(text).encode("utf-8")).hexdigest()


def _hala_image_repo_root() -> Path:
    return hala_resource_root(__file__).parent


def _hala_image_asset_dir() -> Path:
    return hala_resource_root(__file__, "hala-image")


def _hala_image_asset_path(name: str) -> Path:
    name = _resolve_image_asset_name(name)
    try:
        relative_path = _IMAGE_ASSET_FILES[name]
    except KeyError as exc:
        raise KeyError(f"unknown image asset: {name}") from exc
    return _hala_image_asset_dir() / relative_path


@lru_cache(maxsize=None)
def _hala_image_frozen_asset_text(name: str) -> str:
    return _hala_image_asset_path(name).read_text(encoding="utf-8")


@lru_cache(maxsize=None)
def _hala_image_frozen_asset_json(name: str) -> Dict[str, Any]:
    return json.loads(_hala_image_frozen_asset_text(name))


@lru_cache(maxsize=None)
def _image_type_hints(cls: type) -> Dict[str, Any]:
    return get_type_hints(cls, globalns=globals(), localns=globals())


def _coerce_frozen_image_value(value: Any, annotation: Any) -> Any:
    if annotation is Any:
        return copy.deepcopy(value)

    origin = get_origin(annotation)
    if origin is Union:
        options = get_args(annotation)
        if value is None and type(None) in options:
            return None
        for option in options:
            if option is type(None):
                continue
            try:
                return _coerce_frozen_image_value(value, option)
            except Exception:
                continue
        return copy.deepcopy(value)

    if origin in (tuple, Tuple):
        item_types = get_args(annotation)
        if len(item_types) == 2 and item_types[1] is Ellipsis:
            return tuple(_coerce_frozen_image_value(item, item_types[0]) for item in value)
        return tuple(
            _coerce_frozen_image_value(item, item_type)
            for item, item_type in zip(value, item_types)
        )

    if origin in (list,):
        item_type = get_args(annotation)[0] if get_args(annotation) else Any
        return [_coerce_frozen_image_value(item, item_type) for item in value]

    if origin in (dict, Dict, Mapping, collections_abc.Mapping):
        key_type, value_type = (get_args(annotation) + (Any, Any))[:2]
        return {
            _coerce_frozen_image_value(key, key_type): _coerce_frozen_image_value(item, value_type)
            for key, item in value.items()
        }

    if isinstance(annotation, type):
        if issubclass(annotation, Enum):
            return annotation(value)
        if hasattr(annotation, "__dataclass_fields__"):
            return _load_frozen_image_dataclass(annotation, value)

    return copy.deepcopy(value)


def _load_frozen_image_dataclass(cls: type, payload: Any) -> Any:
    if isinstance(payload, cls):
        return _validate_frozen_image_dataclass(payload)
    if not isinstance(payload, dict):
        raise TypeError(f"expected mapping payload for {cls.__name__}")

    hints = _image_type_hints(cls)
    kwargs = {}
    for field in fields(cls):
        if field.name not in payload:
            if field.default is not MISSING or field.default_factory is not MISSING:
                continue
            raise KeyError(f"missing field {field.name!r} for {cls.__name__}")
        kwargs[field.name] = _coerce_frozen_image_value(
            payload[field.name],
            hints.get(field.name, field.type),
        )
    return _validate_frozen_image_dataclass(cls(**kwargs))


def _validate_frozen_image_dataclass(value: Any) -> Any:
    if isinstance(
        value,
        (
            ImageVisualResultObjectPackage,
            ImageProcessingCachePackage,
            ImageDatasetSamplePackage,
        ),
    ):
        try:
            _require_image_foundation_quartet(
                value.pixel_object,
                value.color_space_table,
                value.conversion_trajectory_record,
                value.precision_card,
            )
        except ValueError as exc:
            raise ValueError(
                f"frozen {type(value).__name__} replay failed quartet audit: {exc}"
            ) from exc
    if isinstance(value, ImageAcceptanceReport):
        failure_codes = _acceptance_report_failure_codes(value)
        if failure_codes:
            raise ValueError(
                "frozen ImageAcceptanceReport replay failed acceptance audit: "
                + ", ".join(failure_codes)
            )
    if isinstance(value, ImageFoundationPacket):
        failure_codes = _foundation_packet_failure_codes(value)
        if failure_codes:
            raise ValueError(
                "frozen ImageFoundationPacket replay failed foundation audit: "
                + ", ".join(failure_codes)
            )
    return value


def _hala_image_frozen_asset_payload(name: str) -> Any:
    asset = _hala_image_frozen_asset_json(name)
    return copy.deepcopy(asset["payload"])


def _load_frozen_foundation_quartet_assets() -> Tuple[PixelObject, ColorSpaceTable, ColorConversionTrace, PrecisionCard]:
    pixel_object = _load_frozen_image_dataclass(
        PixelObject,
        _hala_image_frozen_asset_payload(_IMAGE_PIXEL_OBJECT_ASSET_NAME),
    )
    color_space_table = _load_frozen_image_dataclass(
        ColorSpaceTable,
        _hala_image_frozen_asset_payload(_IMAGE_COLOR_SPACE_TABLE_ASSET_NAME),
    )
    conversion_trajectory_record = _load_frozen_image_dataclass(
        ColorConversionTrace,
        _hala_image_frozen_asset_payload(_IMAGE_CONVERSION_TRAJECTORY_ASSET_NAME),
    )
    precision_card = _load_frozen_image_dataclass(
        PrecisionCard,
        _hala_image_frozen_asset_payload(_IMAGE_PRECISION_CARD_ASSET_NAME),
    )
    _require_image_foundation_quartet(
        pixel_object,
        color_space_table,
        conversion_trajectory_record,
        precision_card,
    )
    return (
        pixel_object,
        color_space_table,
        conversion_trajectory_record,
        precision_card,
    )


def _build_official_foundation_quartet() -> Tuple[PixelObject, ColorSpaceTable, ColorConversionTrace, PrecisionCard]:
    return _build_core_objects(
        (0.25, 0.50, 0.75),
        "srgb",
        "lab",
        96,
    )


def _generated_official_quartet_assets() -> Dict[str, Dict[str, Any]]:
    (
        pixel_object,
        color_space_table,
        conversion_trajectory_record,
        precision_card,
    ) = _build_official_foundation_quartet()
    return {
        _IMAGE_PIXEL_OBJECT_ASSET_NAME: _image_generated_asset(
            _IMAGE_PIXEL_OBJECT_ASSET_NAME,
            "image_pixel_object",
            pixel_object.asset_path,
            pixel_object,
        ),
        _IMAGE_COLOR_SPACE_TABLE_ASSET_NAME: _image_generated_asset(
            _IMAGE_COLOR_SPACE_TABLE_ASSET_NAME,
            "image_color_space_table",
            color_space_table.asset_path,
            color_space_table,
        ),
        _IMAGE_CONVERSION_TRAJECTORY_ASSET_NAME: _image_generated_asset(
            _IMAGE_CONVERSION_TRAJECTORY_ASSET_NAME,
            "image_conversion_trajectory_record",
            conversion_trajectory_record.asset_path,
            conversion_trajectory_record,
        ),
        _IMAGE_PRECISION_CARD_ASSET_NAME: _image_generated_asset(
            _IMAGE_PRECISION_CARD_ASSET_NAME,
            "image_precision_card",
            precision_card.asset_path,
            precision_card,
        ),
    }


def _formal_quartet_asset_failure_codes() -> Tuple[str, ...]:
    generated_assets = _generated_official_quartet_assets()
    frozen_assets = {}
    for name in generated_assets:
        frozen_asset = hala_image_asset(name)
        frozen_asset["payload"] = _frozen_asset_value(_hala_image_frozen_asset_payload(name))
        frozen_assets[name] = frozen_asset
    comparison = hala_image_compare_assets(frozen_assets, generated_assets)
    failure_codes = []

    if comparison["added"]:
        failure_codes.append("formal_quartet_asset_missing_frozen_entry")
    if comparison["removed"]:
        failure_codes.append("formal_quartet_asset_missing_generated_entry")
    if comparison["changed"]:
        failure_codes.append("formal_quartet_asset_payload_mismatch")

    return tuple(dict.fromkeys(failure_codes))


@lru_cache(maxsize=1)
def _hala_image_asset_payloads() -> Dict[str, Dict[str, Any]]:
    return {
        name: _hala_image_frozen_asset_json(name)
        for name in hala_image_asset_names()
    }


def _resolve_image_asset_name(name: str) -> str:
    canonical_name = _IMAGE_ASSET_ALIASES.get(name, name)
    if canonical_name in _IMAGE_ASSET_FILES:
        return canonical_name
    raise KeyError(f"unknown image asset: {name}")


def hala_image_asset_names() -> Tuple[str, ...]:
    return tuple(_IMAGE_ASSET_FILES.keys())


def hala_image_asset(name: str) -> Dict[str, Any]:
    payload = _hala_image_asset_payloads()[_resolve_image_asset_name(name)]
    return copy.deepcopy(payload)


def hala_image_asset_text(name: str) -> str:
    return _hala_image_frozen_asset_text(_resolve_image_asset_name(name))


def hala_image_asset_file(name: str) -> str:
    return _IMAGE_ASSET_FILES[_resolve_image_asset_name(name)]


def hala_image_asset_logical_path(name: str) -> str:
    payload = hala_image_asset(name)
    logical_asset_path = payload.get("logical_asset_path")
    if isinstance(logical_asset_path, str):
        return logical_asset_path
    raise KeyError(f"image asset {name} does not declare a logical_asset_path")


def hala_image_asset_digest(name: str) -> str:
    payload = hala_image_asset_text(name).encode("utf-8")
    return hashlib.sha256(payload).hexdigest()


def hala_image_asset_version(name: str) -> str:
    payload = hala_image_asset(name)
    version_tag = payload.get("version_tag")
    if isinstance(version_tag, str):
        return version_tag
    raise KeyError(f"image asset {name} does not declare a version_tag")


def hala_image_asset_manifest() -> Tuple[Dict[str, str], ...]:
    return tuple(
        {
            "asset_name": name,
            "filename": _IMAGE_ASSET_FILES[name],
            "kind": str(_hala_image_asset_payloads()[name]["kind"]),
            "version_tag": hala_image_asset_version(name),
            "digest": hala_image_asset_digest(name),
            "logical_asset_path": str(_hala_image_asset_payloads()[name]["logical_asset_path"]),
        }
        for name in hala_image_asset_names()
    )


def hala_image_assets() -> Dict[str, Dict[str, Any]]:
    return {name: hala_image_asset(name) for name in hala_image_asset_names()}


_IMAGE_WORKSPACE_RECORD_FILES: Dict[str, str] = {
    "foundation_packet": "foundation_packet.json",
    "capability_commitment_matrix": "foundation/capability_commitment_matrix.json",
    "visual_result_object_package": "object_packs/visual_result_object_package.json",
    "processing_cache_package": "cache_packs/processing_cache_package.json",
    "acceptance_report": "acceptance/acceptance_report.json",
    "performance_baseline": "performance_profiles/foundation_frozen_scalar_baseline.json",
    "hardware_promotion_evaluation": "performance_profiles/hardware_promotion_evaluation.json",
    "workspace_entry": "workspace_entry.json",
    "pixel_object": "quartet/pixel_object.json",
    "color_space_table": "quartet/color_space_table.json",
    "conversion_trajectory_record": "quartet/conversion_trajectory_record.json",
    "precision_card": "quartet/precision_card.json",
    _IMAGE_TEACHING_SAMPLE_ID: _IMAGE_PUBLIC_ASSET_FILES["image_pixel_colorspace_public_teaching_sample"],
    _IMAGE_IO_METADATA_SAMPLE_ID: _IMAGE_PUBLIC_ASSET_FILES["image_pixel_colorspace_public_io_metadata_sample"],
    _IMAGE_ALGORITHM_CHAIN_SAMPLE_ID: _IMAGE_PUBLIC_ASSET_FILES[
        "image_pixel_colorspace_public_algorithm_chain_sample"
    ],
}

_IMAGE_WORKSPACE_RECORD_KINDS: Dict[str, str] = {
    "foundation_packet": "image_foundation_packet",
    "capability_commitment_matrix": "image_capability_commitment_matrix",
    "visual_result_object_package": "image_visual_result_object_package",
    "processing_cache_package": "image_processing_cache_package",
    "acceptance_report": "image_acceptance_report",
    "performance_baseline": "image_performance_baseline",
    "hardware_promotion_evaluation": "image_hardware_promotion_evaluation",
    "workspace_entry": "image_workspace_entry",
    "pixel_object": "image_pixel_object",
    "color_space_table": "image_color_space_table",
    "conversion_trajectory_record": "image_conversion_trajectory_record",
    "precision_card": "image_precision_card",
    _IMAGE_TEACHING_SAMPLE_ID: "image_dataset_sample_package",
    _IMAGE_IO_METADATA_SAMPLE_ID: "image_dataset_sample_package",
    _IMAGE_ALGORITHM_CHAIN_SAMPLE_ID: "image_dataset_sample_package",
}

_IMAGE_WORKSPACE_RECORD_SOURCE_REFERENCES: Dict[str, str] = {
    "foundation_packet": "image_pixel_colorspace_foundation_packet",
    "capability_commitment_matrix": "image_pixel_colorspace_capability_commitment_matrix",
    "visual_result_object_package": "image_pixel_colorspace_visual_result_object_package",
    "processing_cache_package": "image_pixel_colorspace_processing_cache_package",
    "acceptance_report": "image_pixel_colorspace_acceptance_report",
    "performance_baseline": "image_pixel_colorspace_performance_baseline",
    "hardware_promotion_evaluation": "image_pixel_colorspace_hardware_promotion_evaluation",
    "workspace_entry": "image_pixel_colorspace_workspace_entry",
    "pixel_object": "pixel_object",
    "color_space_table": "color_space_table",
    "conversion_trajectory_record": "conversion_trajectory_record",
    "precision_card": "precision_card",
    _IMAGE_TEACHING_SAMPLE_ID: "image_pixel_colorspace_public_teaching_sample",
    _IMAGE_IO_METADATA_SAMPLE_ID: "image_pixel_colorspace_public_io_metadata_sample",
    _IMAGE_ALGORITHM_CHAIN_SAMPLE_ID: "image_pixel_colorspace_public_algorithm_chain_sample",
}

_IMAGE_WORKSPACE_RECORD_ALIASES: Dict[str, str] = {
    "foundation_packet": "foundation_packet",
    "image_pixel_colorspace_foundation_packet": "foundation_packet",
    "capability_commitment_matrix": "capability_commitment_matrix",
    "image_pixel_colorspace_capability_commitment_matrix": "capability_commitment_matrix",
    "visual_result_object_package": "visual_result_object_package",
    "image_pixel_colorspace_visual_result_object_package": "visual_result_object_package",
    "processing_cache_package": "processing_cache_package",
    "image_pixel_colorspace_processing_cache_package": "processing_cache_package",
    "acceptance_report": "acceptance_report",
    "image_pixel_colorspace_acceptance_report": "acceptance_report",
    "performance_baseline": "performance_baseline",
    "image_pixel_colorspace_performance_baseline": "performance_baseline",
    "hardware_promotion_evaluation": "hardware_promotion_evaluation",
    "image_pixel_colorspace_hardware_promotion_evaluation": "hardware_promotion_evaluation",
    "workspace_entry": "workspace_entry",
    "image_pixel_colorspace_workspace_entry": "workspace_entry",
    "pixel_object": "pixel_object",
    "color_space_table": "color_space_table",
    "conversion_trajectory_record": "conversion_trajectory_record",
    "precision_card": "precision_card",
    "teaching_sample": _IMAGE_TEACHING_SAMPLE_ID,
    "image_pixel_colorspace_public_teaching_sample": _IMAGE_TEACHING_SAMPLE_ID,
    "io_metadata_sample": _IMAGE_IO_METADATA_SAMPLE_ID,
    "image_pixel_colorspace_public_io_metadata_sample": _IMAGE_IO_METADATA_SAMPLE_ID,
    "algorithm_chain_sample": _IMAGE_ALGORITHM_CHAIN_SAMPLE_ID,
    "image_pixel_colorspace_public_algorithm_chain_sample": _IMAGE_ALGORITHM_CHAIN_SAMPLE_ID,
}


def _resolve_image_foundation_asset_reference(asset_reference: str) -> str:
    reference = str(asset_reference).strip()
    if not reference:
        raise KeyError("image foundation asset reference must be non-empty")

    try:
        return hala_image_asset_file(reference)
    except KeyError:
        pass

    for name in hala_image_asset_names():
        asset_file = hala_image_asset_file(name)
        if reference == asset_file or reference == hala_image_asset_logical_path(name):
            return asset_file

    raise KeyError(f"unknown image foundation asset document: {asset_reference}")


def _resolve_image_foundation_document_reference(asset_reference: str) -> str:
    return _resolve_image_foundation_asset_reference(asset_reference)


def _image_asset_filename(asset_name: str) -> str:
    return Path(hala_image_asset_file(asset_name)).name


def _hala_image_workspace_record_dir() -> Path:
    return _hala_image_asset_dir() / "workspace_records"


def _resolve_image_workspace_record_name(record_reference: str) -> str:
    reference = str(record_reference).strip()
    if not reference:
        raise KeyError("image workspace record reference must be non-empty")

    if reference in _IMAGE_WORKSPACE_RECORD_FILES:
        return reference

    alias = _IMAGE_WORKSPACE_RECORD_ALIASES.get(reference)
    if alias is not None:
        return alias

    for name, filename in _IMAGE_WORKSPACE_RECORD_FILES.items():
        if reference == filename:
            return name

    raise KeyError(f"unknown image workspace record: {record_reference}")


def hala_image_foundation_asset_documents() -> Dict[str, Any]:
    foundation_packet = hala_image_foundation_packet().to_dict()
    workspace_entry = hala_image_workspace_entry().to_dict()

    documents: Dict[str, Any] = {}
    for name in hala_image_asset_names():
        asset_file = hala_image_asset_file(name)
        if name == "image_pixel_colorspace_foundation_packet":
            documents[asset_file] = foundation_packet
        elif name == "image_pixel_colorspace_workspace_entry":
            documents[asset_file] = workspace_entry
        else:
            documents[asset_file] = hala_image_asset(name)
    for object_name, asset_name in _IMAGE_FOUNDATION_OBJECT_ASSET_NAMES.items():
        documents[object_name] = copy.deepcopy(documents[hala_image_asset_file(asset_name)])
    return documents


def hala_image_foundation_asset_document(asset_reference: str) -> Any | None:
    try:
        asset_file = _resolve_image_foundation_document_reference(asset_reference)
    except KeyError:
        return None
    if asset_file == hala_image_asset_file("foundation_packet"):
        return hala_image_foundation_packet().to_dict()
    if asset_file == hala_image_asset_file("workspace_entry"):
        return hala_image_workspace_entry().to_dict()
    for name in hala_image_asset_names():
        if hala_image_asset_file(name) == asset_file:
            return hala_image_asset(name)
    return None


def hala_image_foundation_asset_document_read(
    asset_reference: str,
    root: str | Path | None = None,
) -> str:
    asset_file = _resolve_image_foundation_asset_reference(asset_reference)
    root_path = Path(root) if root is not None else _hala_image_asset_dir()
    text = (root_path / asset_file).read_text(encoding="utf-8")
    try:
        stored = json.loads(text)
    except json.JSONDecodeError:
        return text

    document = hala_image_foundation_asset_document(asset_reference)
    if (
        document is not None
        and isinstance(stored, dict)
        and "payload" in stored
        and _canonical_asset_digest(stored) != _canonical_asset_digest(document)
    ):
        return json.dumps(document, ensure_ascii=True)
    return text

def hala_image_foundation_asset_status(
    asset_reference: str,
    *,
    public_only: bool = False,
) -> ImageAssetDriftCheck | None:
    try:
        asset_file = _resolve_image_foundation_document_reference(asset_reference)
    except KeyError:
        return None
    asset_filename = Path(asset_file).name
    for check in hala_image_foundation_drift_audit(public_only=public_only).checks:
        if check.asset_file == asset_filename or hala_image_asset_file(check.asset_name) == asset_file:
            return check
    return None


def hala_image_write_foundation_asset_document(
    asset_reference: str,
    root: str | Path | None = None,
    *,
    indent: int = 2,
) -> Path:
    asset_file = _resolve_image_foundation_asset_reference(asset_reference)
    document = hala_image_foundation_asset_document(asset_file)
    if document is None:
        raise KeyError(f"unknown image foundation asset document: {asset_reference}")

    root_path = Path(root) if root is not None else _hala_image_asset_dir()
    target = root_path / asset_file
    target.parent.mkdir(parents=True, exist_ok=True)
    with target.open("w", encoding="utf-8", newline="\n") as handle:
        handle.write(json.dumps(document, indent=indent, ensure_ascii=True) + "\n")
    return target


def hala_image_write_foundation_asset_documents(
    root: str | Path | None = None,
    *,
    public_only: bool = False,
    indent: int = 2,
) -> Dict[str, Path]:
    root_path = Path(root) if root is not None else _hala_image_asset_dir()
    return {
        name: hala_image_write_foundation_asset_document(name, root=root_path, indent=indent)
        for name in _image_checked_asset_names(public_only=public_only)
    }


def _foundation_asset_sync_status(
    asset_name: str,
    *,
    root: Path,
) -> ImageAssetSyncStatus:
    document = hala_image_foundation_asset_document(asset_name)
    if document is None:
        raise KeyError(f"unknown image foundation asset document: {asset_name}")

    asset = hala_image_asset(asset_name)
    asset_file = hala_image_asset_file(asset_name)
    frozen_digest = _canonical_asset_digest(document)
    target = root / asset_file

    try:
        written_text = target.read_text(encoding="utf-8")
    except FileNotFoundError:
        written_digest = None
        passed = False
        status = "missing_written"
    else:
        written_digest = _canonical_text_digest(written_text)
        passed = written_digest == frozen_digest
        status = "aligned" if passed else "changed"

    return ImageAssetSyncStatus(
        asset_name=asset_name,
        kind=str(asset.get("kind", "")),
        asset_file=Path(asset_file).name,
        logical_asset_path=hala_image_asset_logical_path(asset_name),
        status=status,
        passed=passed,
        frozen_digest=frozen_digest,
        written_digest=written_digest,
    )


def hala_image_foundation_asset_sync_audit(
    root: str | Path | None = None,
    *,
    public_only: bool = False,
) -> ImageAssetSyncAuditReport:
    root_path = Path(root) if root is not None else _hala_image_asset_dir()
    checked_assets = _image_checked_asset_names(public_only=public_only)
    checks = tuple(
        _foundation_asset_sync_status(asset_name, root=root_path)
        for asset_name in checked_assets
    )
    missing_written_assets = tuple(
        check.asset_name for check in checks if check.status == "missing_written"
    )
    changed_assets = tuple(check.asset_name for check in checks if check.status == "changed")
    return ImageAssetSyncAuditReport(
        report_id="hala.image.asset_sync_audit.foundation.v1",
        stage=ImageStage.FOUNDATION_FROZEN,
        checked_assets=checked_assets,
        missing_written_assets=missing_written_assets,
        changed_assets=changed_assets,
        checks=checks,
        passed=not missing_written_assets and not changed_assets and all(check.passed for check in checks),
    )


def hala_image_write_foundation_assets(
    root: str | Path | None = None,
    *,
    indent: int = 2,
) -> Tuple[Path, ...]:
    root_path = Path(root) if root is not None else _hala_image_asset_dir()
    written = hala_image_write_foundation_asset_documents(
        root=root_path,
        public_only=False,
        indent=indent,
    )
    return tuple(written[name] for name in _image_checked_asset_names(public_only=False))


def hala_image_workspace_record_names() -> Tuple[str, ...]:
    return tuple(_IMAGE_WORKSPACE_RECORD_FILES.keys())


def hala_image_workspace_record_file(record_reference: str) -> str:
    name = _resolve_image_workspace_record_name(record_reference)
    return _IMAGE_WORKSPACE_RECORD_FILES[name]


def hala_image_workspace_records() -> Dict[str, Any]:
    foundation_packet = hala_image_foundation_packet()
    visual_result_pack = frozen_image_visual_result_object_package()
    processing_cache_pack = frozen_image_processing_cache_package()
    regression_samples = image_regression_sample_packages(public_only=True)
    public_sample_records = (
        hala_image_teaching_sample(),
        hala_image_io_metadata_reproducibility_sample(),
        hala_image_algorithm_chain_sample(),
    )
    acceptance_report = image_acceptance_report(public_only=True)
    performance_baseline = hala_image_performance_baseline()
    hardware_promotion_evaluation = hala_image_hardware_promotion_evaluation()
    capability_commitment_matrix = hala_image_capability_commitment_matrix()
    workspace_entry = _assemble_image_workspace_entry(
        foundation_packet=foundation_packet,
        visual_result_pack=visual_result_pack,
        processing_cache_pack=processing_cache_pack,
        regression_samples=regression_samples,
        acceptance_report=acceptance_report,
    )

    records: Dict[str, Any] = {
        "foundation_packet": foundation_packet.to_workspace_record(),
        "capability_commitment_matrix": capability_commitment_matrix.to_workspace_record(),
        "visual_result_object_package": visual_result_pack.to_workspace_record(),
        "processing_cache_package": processing_cache_pack.to_workspace_record(),
        "acceptance_report": acceptance_report.to_workspace_record(),
        "performance_baseline": performance_baseline.to_workspace_record(),
        "hardware_promotion_evaluation": hardware_promotion_evaluation.to_workspace_record(),
        "workspace_entry": workspace_entry.to_workspace_record(),
        "pixel_object": hala_image_pixel_object().to_workspace_record(),
        "color_space_table": hala_image_color_space_table().to_workspace_record(),
        "conversion_trajectory_record": hala_image_conversion_trajectory_record().to_workspace_record(),
        "precision_card": hala_image_precision_card().to_workspace_record(),
    }
    for sample in public_sample_records:
        records[sample.sample_id] = sample.to_workspace_record()
    return records


def hala_image_workspace_record(record_reference: str) -> Any | None:
    try:
        name = _resolve_image_workspace_record_name(record_reference)
    except KeyError:
        return None
    return copy.deepcopy(hala_image_workspace_records()[name])


def hala_image_workspace_record_text(
    record_reference: str,
    *,
    indent: int = 2,
) -> str | None:
    record = hala_image_workspace_record(record_reference)
    if record is None:
        return None
    return json.dumps(record, indent=indent, ensure_ascii=True) + "\n"


def hala_image_generated_workspace_records(
    *,
    indent: int = 2,
) -> Dict[str, str]:
    return {
        name: text
        for name in hala_image_workspace_record_names()
        if (text := hala_image_workspace_record_text(name, indent=indent)) is not None
    }


def hala_image_workspace_record_manifest(
    *,
    indent: int = 2,
) -> Tuple[Dict[str, str], ...]:
    return tuple(
        {
            "record_name": name,
            "filename": _IMAGE_WORKSPACE_RECORD_FILES[name],
            "kind": _IMAGE_WORKSPACE_RECORD_KINDS[name],
            "version_tag": HALA_IMAGE_OBJECT_VERSION_TAG,
            "source_reference": _IMAGE_WORKSPACE_RECORD_SOURCE_REFERENCES[name],
            "generated_digest": _canonical_text_digest(text),
        }
        for name in hala_image_workspace_record_names()
        if (text := hala_image_workspace_record_text(name, indent=indent)) is not None
    )


def hala_image_write_workspace_record(
    record_reference: str,
    root: str | Path | None = None,
    *,
    indent: int = 2,
) -> Path:
    name = _resolve_image_workspace_record_name(record_reference)
    record = hala_image_workspace_record(name)
    if record is None:
        raise KeyError(f"unknown image workspace record: {record_reference}")

    root_path = Path(root) if root is not None else _hala_image_workspace_record_dir()
    target = root_path / _IMAGE_WORKSPACE_RECORD_FILES[name]
    target.parent.mkdir(parents=True, exist_ok=True)
    with target.open("w", encoding="utf-8", newline="\n") as handle:
        handle.write(json.dumps(record, indent=indent, ensure_ascii=True) + "\n")
    return target


def hala_image_write_workspace_records(
    root: str | Path | None = None,
    *,
    indent: int = 2,
) -> Tuple[Path, ...]:
    root_path = Path(root) if root is not None else _hala_image_workspace_record_dir()
    return tuple(
        hala_image_write_workspace_record(name, root=root_path, indent=indent)
        for name in hala_image_workspace_record_names()
    )


def hala_image_workspace_record_status(
    record_reference: str,
    root: str | Path | None = None,
    *,
    indent: int = 2,
) -> ImageWorkspaceRecordSyncStatus | None:
    try:
        name = _resolve_image_workspace_record_name(record_reference)
    except KeyError:
        return None

    generated_text = hala_image_workspace_record_text(name, indent=indent)
    if generated_text is None:
        raise KeyError(f"unknown image workspace record: {record_reference}")

    record_file = _IMAGE_WORKSPACE_RECORD_FILES[name]
    root_path = Path(root) if root is not None else _hala_image_workspace_record_dir()
    target = root_path / record_file
    generated_digest = _canonical_text_digest(generated_text)

    try:
        written_text = target.read_text(encoding="utf-8")
    except FileNotFoundError:
        written_digest = None
        passed = False
        status = "missing_written"
    else:
        written_digest = _canonical_text_digest(written_text)
        passed = written_digest == generated_digest
        status = "aligned" if passed else "changed"

    return ImageWorkspaceRecordSyncStatus(
        record_name=name,
        kind=_IMAGE_WORKSPACE_RECORD_KINDS[name],
        record_file=record_file,
        source_reference=_IMAGE_WORKSPACE_RECORD_SOURCE_REFERENCES[name],
        status=status,
        passed=passed,
        generated_digest=generated_digest,
        written_digest=written_digest,
    )


def hala_image_workspace_record_sync_audit(
    root: str | Path | None = None,
    *,
    indent: int = 2,
) -> ImageWorkspaceRecordSyncAuditReport:
    root_path = Path(root) if root is not None else _hala_image_workspace_record_dir()
    checked_records = hala_image_workspace_record_names()
    checks = tuple(
        status
        for name in checked_records
        if (status := hala_image_workspace_record_status(name, root=root_path, indent=indent)) is not None
    )
    missing_written_records = tuple(
        check.record_name for check in checks if check.status == "missing_written"
    )
    changed_records = tuple(check.record_name for check in checks if check.status == "changed")
    return ImageWorkspaceRecordSyncAuditReport(
        report_id="hala.image.workspace_record_sync_audit.foundation.v1",
        stage=ImageStage.FOUNDATION_FROZEN,
        checked_records=checked_records,
        missing_written_records=missing_written_records,
        changed_records=changed_records,
        checks=checks,
        passed=not missing_written_records and not changed_records and all(check.passed for check in checks),
    )


def hala_image_foundation_readiness_snapshot(
    *,
    asset_root: str | Path | None = None,
    workspace_root: str | Path | None = None,
    include_sync: bool = False,
    public_only: bool = False,
    indent: int = 2,
) -> ImageFoundationReadinessSnapshot:
    foundation_packet = hala_image_foundation_packet()
    workspace_entry = hala_image_workspace_entry()
    freeze_audit = hala_image_foundation_freeze_audit()
    drift_audit = hala_image_foundation_drift_audit(public_only=public_only)
    acceptance_report = image_acceptance_report(public_only=True)

    should_check_asset_sync = include_sync or asset_root is not None
    should_check_workspace_sync = include_sync or workspace_root is not None
    asset_sync_audit = (
        hala_image_foundation_asset_sync_audit(
            root=asset_root,
            public_only=public_only,
        )
        if should_check_asset_sync
        else None
    )
    workspace_record_sync_audit = (
        hala_image_workspace_record_sync_audit(root=workspace_root, indent=indent)
        if should_check_workspace_sync
        else None
    )

    failure_codes = []
    if not freeze_audit.passed:
        failure_codes.append("freeze_audit_failed")
    if not drift_audit.passed:
        failure_codes.append("asset_drift_detected")
    if not acceptance_report.passed:
        failure_codes.append("acceptance_report_failed")
    if asset_sync_audit is not None and not asset_sync_audit.passed:
        failure_codes.append("foundation_asset_sync_failed")
    if workspace_record_sync_audit is not None and not workspace_record_sync_audit.passed:
        failure_codes.append("workspace_record_sync_failed")

    passed = not failure_codes
    diagnostics = (
        _diagnostic(
            "HALA_IMAGE_FOUNDATION_READINESS_READY"
            if passed
            else "HALA_IMAGE_FOUNDATION_READINESS_BLOCKED",
            DiagnosticSeverity.INFO if passed else DiagnosticSeverity.ERROR,
            (
                "image pixel/colorspace foundation is ready for formal workspace reuse"
                if passed
                else "image pixel/colorspace foundation readiness is blocked"
            ),
            freeze_audit_passed=freeze_audit.passed,
            drift_audit_passed=drift_audit.passed,
            acceptance_report_passed=acceptance_report.passed,
            asset_sync_checked=asset_sync_audit is not None,
            asset_sync_passed=None if asset_sync_audit is None else asset_sync_audit.passed,
            workspace_record_sync_checked=workspace_record_sync_audit is not None,
            workspace_record_sync_passed=(
                None if workspace_record_sync_audit is None else workspace_record_sync_audit.passed
            ),
            blocking_failure_codes=tuple(failure_codes),
        ),
    )

    return ImageFoundationReadinessSnapshot(
        snapshot_id="hala.image.foundation_readiness_snapshot.v1",
        stage=ImageStage.FOUNDATION_FROZEN,
        passed=passed,
        workspace_entry_id=workspace_entry.entry_id,
        frozen_objects=foundation_packet.frozen_objects,
        public_capabilities=foundation_packet.public_capabilities,
        internal_validation_capabilities=foundation_packet.internal_validation_capabilities,
        integration_targets=foundation_packet.integration_targets,
        freeze_audit=freeze_audit,
        drift_audit=drift_audit,
        acceptance_report=acceptance_report,
        asset_sync_audit=asset_sync_audit,
        workspace_record_sync_audit=workspace_record_sync_audit,
        blocking_failure_codes=tuple(failure_codes),
        diagnostics=diagnostics,
    )


def frozen_image_color_space_table() -> ColorSpaceTable:
    _, color_space_table, _, _ = _load_frozen_foundation_quartet_assets()
    return color_space_table


def frozen_image_pixel_object() -> PixelObject:
    pixel_object, _, _, _ = _load_frozen_foundation_quartet_assets()
    return pixel_object


def frozen_image_conversion_trajectory_record() -> ColorConversionTrace:
    _, _, conversion_trajectory_record, _ = _load_frozen_foundation_quartet_assets()
    return conversion_trajectory_record


def frozen_image_precision_card() -> PrecisionCard:
    _, _, _, precision_card = _load_frozen_foundation_quartet_assets()
    return precision_card


def _bundle_image_foundation_quartet(
    pixel_object: PixelObject,
    color_space_table: ColorSpaceTable,
    conversion_trajectory_record: ColorConversionTrace,
    precision_card: PrecisionCard,
    *,
    quartet_id: str,
    stage: ImageStage,
) -> ImageFoundationQuartet:
    audit = audit_image_foundation_quartet(
        pixel_object,
        color_space_table,
        conversion_trajectory_record,
        precision_card,
    )
    diagnostics = (
        _diagnostic(
            "HALA_IMAGE_FOUNDATION_QUARTET_FROZEN"
            if audit.passed
            else "HALA_IMAGE_FOUNDATION_QUARTET_DRIFTED",
            DiagnosticSeverity.INFO if audit.passed else DiagnosticSeverity.ERROR,
            "pixel/colorspace quartet is bundled as a formal frozen carrier"
            if audit.passed
            else "pixel/colorspace quartet bundle failed the frozen carrier audit",
            quartet_id=quartet_id,
            stage=stage.value,
            audit_passed=audit.passed,
            failure_codes=audit.failure_codes,
        ),
    )
    return ImageFoundationQuartet(
        quartet_id=quartet_id,
        pixel_object=pixel_object,
        color_space_table=color_space_table,
        conversion_trajectory_record=conversion_trajectory_record,
        precision_card=precision_card,
        stage=stage,
        workflow_roles=tuple(
            binding.workflow_id for binding in _workflow_service_bindings()
        ),
        workspace_targets=_IMAGE_INTEGRATION_TARGETS,
        diagnostics=diagnostics,
    )


def frozen_image_foundation_quartet() -> ImageFoundationQuartet:
    return _bundle_image_foundation_quartet(
        *_load_frozen_foundation_quartet_assets(),
        quartet_id="hala.image.foundation_quartet.frozen.v1",
        stage=ImageStage.FOUNDATION_FROZEN,
    )


def hala_image_color_space_table() -> ColorSpaceTable:
    return frozen_image_color_space_table()


def hala_image_pixel_object() -> PixelObject:
    return frozen_image_pixel_object()


def hala_image_conversion_trajectory_record() -> ColorConversionTrace:
    return frozen_image_conversion_trajectory_record()


def hala_image_precision_card() -> PrecisionCard:
    return frozen_image_precision_card()


def hala_image_foundation_quartet() -> ImageFoundationQuartet:
    return frozen_image_foundation_quartet()


def frozen_image_foundation_packet() -> ImageFoundationPacket:
    return _load_frozen_image_dataclass(
        ImageFoundationPacket,
        _hala_image_frozen_asset_payload("image_pixel_colorspace_foundation_packet"),
    )


def build_image_capability_commitment_matrix(
    packet: Optional[ImageFoundationPacket] = None,
) -> ImageCapabilityCommitmentMatrix:
    packet = packet or hala_image_foundation_packet()
    contracts = tuple(packet.capability_contracts)
    public_mainline = tuple(
        contract.capability_id
        for contract in contracts
        if contract.commitment == ImageCommitmentLevel.PUBLIC_MAINLINE
    )
    internal_validation_only = tuple(
        contract.capability_id
        for contract in contracts
        if contract.commitment == ImageCommitmentLevel.INTERNAL_VALIDATION
    )
    promotion_schedule = {
        stage.value: tuple(
            contract.capability_id
            for contract in contracts
            if contract.promotion_stage == stage
        )
        for stage in ImageStage
    }
    workflow_capabilities = {
        workflow.workflow_id: tuple(
            contract.capability_id
            for contract in contracts
            if workflow.workflow_id in contract.workflows
        )
        for workflow in packet.workflows
    }
    public_aligned = public_mainline == tuple(packet.public_capabilities)
    internal_aligned = internal_validation_only == tuple(packet.internal_validation_only_capabilities)
    workflow_aligned = all(
        workflow.workflow_id in workflow_capabilities and bool(workflow_capabilities[workflow.workflow_id])
        for workflow in packet.workflows
    )
    passed = public_aligned and internal_aligned and workflow_aligned
    return ImageCapabilityCommitmentMatrix(
        matrix_id="hala.image.capability_commitment_matrix.foundation.v1",
        stage=packet.stage,
        public_mainline_capabilities=public_mainline,
        internal_validation_only_capabilities=internal_validation_only,
        promotion_schedule=promotion_schedule,
        workflow_capabilities=workflow_capabilities,
        diagnostics=(
            _diagnostic(
                "HALA_IMAGE_CAPABILITY_COMMITMENT_MATRIX_READY"
                if passed
                else "HALA_IMAGE_CAPABILITY_COMMITMENT_MATRIX_DRIFTED",
                DiagnosticSeverity.INFO if passed else DiagnosticSeverity.WARNING,
                "image pixel/colorspace capability commitments and promotion stages are frozen",
                public_capabilities=len(public_mainline),
                internal_validation_only_capabilities=len(internal_validation_only),
                workflow_count=len(workflow_capabilities),
                public_aligned=public_aligned,
                internal_aligned=internal_aligned,
                workflow_aligned=workflow_aligned,
            ),
        ),
    )


def hala_image_capability_commitment_matrix() -> ImageCapabilityCommitmentMatrix:
    return build_image_capability_commitment_matrix(frozen_image_foundation_packet())


def frozen_image_visual_result_object_package() -> ImageVisualResultObjectPackage:
    return _load_frozen_image_dataclass(
        ImageVisualResultObjectPackage,
        _hala_image_frozen_asset_payload("image_pixel_colorspace_visual_result_object_package"),
    )


def frozen_image_processing_cache_package() -> ImageProcessingCachePackage:
    return _load_frozen_image_dataclass(
        ImageProcessingCachePackage,
        _hala_image_frozen_asset_payload("image_pixel_colorspace_processing_cache_package"),
    )


def hala_image_performance_baseline() -> ImagePerformanceBaseline:
    return _load_frozen_image_dataclass(
        ImagePerformanceBaseline,
        _hala_image_frozen_asset_payload("image_pixel_colorspace_performance_baseline"),
    )


def hala_image_hardware_promotion_evaluation() -> ImageHardwarePromotionEvaluation:
    return _load_frozen_image_dataclass(
        ImageHardwarePromotionEvaluation,
        _hala_image_frozen_asset_payload("image_pixel_colorspace_hardware_promotion_evaluation"),
    )


def hala_image_teaching_sample() -> ImageDatasetSamplePackage:
    return _load_frozen_image_dataclass(
        ImageDatasetSamplePackage,
        _hala_image_frozen_asset_payload("image_pixel_colorspace_public_teaching_sample"),
    )


def hala_image_io_metadata_reproducibility_sample() -> ImageDatasetSamplePackage:
    return _load_frozen_image_dataclass(
        ImageDatasetSamplePackage,
        _hala_image_frozen_asset_payload("image_pixel_colorspace_public_io_metadata_sample"),
    )


def hala_image_algorithm_chain_sample() -> ImageDatasetSamplePackage:
    return _load_frozen_image_dataclass(
        ImageDatasetSamplePackage,
        _hala_image_frozen_asset_payload("image_pixel_colorspace_public_algorithm_chain_sample"),
    )


def hala_image_internal_wide_gamut_bridge_sample() -> ImageDatasetSamplePackage:
    return _load_frozen_image_dataclass(
        ImageDatasetSamplePackage,
        _hala_image_frozen_asset_payload("image_pixel_colorspace_internal_wide_gamut_sample"),
    )


def hala_image_visual_result_object_package() -> ImageVisualResultObjectPackage:
    return frozen_image_visual_result_object_package()


def hala_image_processing_cache_package() -> ImageProcessingCachePackage:
    return frozen_image_processing_cache_package()


def hala_image_foundation_freeze_audit() -> ImageFreezeAuditReport:
    foundation_packet = hala_image_foundation_packet()
    workspace_entry = hala_image_workspace_entry()
    public_samples = image_regression_sample_packages(public_only=True)
    internal_bridge_sample = hala_image_internal_wide_gamut_bridge_sample()
    acceptance_report = image_acceptance_report(public_only=True)
    checked_assets = hala_image_asset_names()

    expected_formal_objects = set(_IMAGE_FROZEN_OBJECTS)
    actual_formal_objects = {item.object_id for item in foundation_packet.formal_objects}
    foundation_targets = set(foundation_packet.integration_targets)
    public_sample_ids = {sample.sample_id for sample in public_samples}
    expected_public_workflows = {
        "visual_object_modeling_and_capture_boundary_confirmation",
        "data_ingress_and_annotation_asset_loading",
        "algorithm_selection_and_processing_chain_configuration",
    }
    actual_public_workflows = {sample.workflow_id for sample in public_samples}
    evaluated_sample_ids = {
        evaluation.sample_package.sample_id for evaluation in acceptance_report.evaluations
    }
    workspace_sample_ids = {sample.sample_id for sample in workspace_entry.regression_samples}

    checks = (
        ImageFreezeAuditCheck(
            check_id="formal_object_quartet_frozen",
            summary=(
                "foundation packet freezes exactly the pixel object, color space table, conversion "
                "trajectory record, and precision card quartet"
            ),
            passed=actual_formal_objects == expected_formal_objects,
            affected_assets=(
                "image_pixel_colorspace_foundation_packet",
                "image_pixel_colorspace_visual_result_object_package",
                "image_pixel_colorspace_processing_cache_package",
            ),
        ),
        ImageFreezeAuditCheck(
            check_id="frozen_asset_registry_aligned",
            summary=(
                "frozen asset registry keeps canonical paths and version tags aligned with the formal "
                "packs, public samples, acceptance report, and workspace entry"
            ),
            passed={
                "image_pixel_colorspace_foundation_packet",
                "image_pixel_colorspace_visual_result_object_package",
                "image_pixel_colorspace_processing_cache_package",
                "image_pixel_colorspace_public_regression_samples",
                "image_pixel_colorspace_acceptance_report",
                "image_pixel_colorspace_workspace_entry",
            }.issubset(set(checked_assets))
            and hala_image_asset_logical_path("image_pixel_colorspace_visual_result_object_package")
            == hala_image_visual_result_object_package().asset_path
            and hala_image_asset_logical_path("image_pixel_colorspace_processing_cache_package")
            == hala_image_processing_cache_package().asset_path
            and hala_image_asset_logical_path("image_pixel_colorspace_public_teaching_sample")
            == hala_image_teaching_sample().asset_path
            and hala_image_asset_logical_path("image_pixel_colorspace_public_io_metadata_sample")
            == hala_image_io_metadata_reproducibility_sample().asset_path
            and hala_image_asset_logical_path("image_pixel_colorspace_public_algorithm_chain_sample")
            == hala_image_algorithm_chain_sample().asset_path
            and hala_image_asset_logical_path("image_pixel_colorspace_internal_wide_gamut_sample")
            == internal_bridge_sample.asset_path
            and hala_image_asset_logical_path("image_pixel_colorspace_workspace_entry")
            == "workspace/image_pixel_colorspace_entry"
            and hala_image_asset_version("image_pixel_colorspace_workspace_entry")
            == HALA_IMAGE_OBJECT_VERSION_TAG,
            affected_assets=checked_assets,
        ),
        ImageFreezeAuditCheck(
            check_id="public_workflow_coverage_frozen",
            summary=(
                "public regression samples cover capture-boundary confirmation, data ingress, and "
                "algorithm-chain configuration without ad hoc scripts"
            ),
            passed=len(public_samples) == 3 and actual_public_workflows == expected_public_workflows,
            affected_assets=(
                "image_pixel_colorspace_public_teaching_sample",
                "image_pixel_colorspace_public_io_metadata_sample",
                "image_pixel_colorspace_public_algorithm_chain_sample",
                "image_pixel_colorspace_public_regression_samples",
            ),
        ),
        ImageFreezeAuditCheck(
            check_id="public_regression_bundle_matches_embedded_payload",
            summary=(
                "the embedded public regression bundle stays canonically aligned with the generated "
                "public helper trio"
            ),
            passed=not _public_regression_sample_failure_codes(public_samples),
            affected_assets=("image_pixel_colorspace_public_regression_samples",),
        ),
        ImageFreezeAuditCheck(
            check_id="formal_package_assets_match_embedded_payloads",
            summary=(
                "the embedded visual-result and processing-cache formal packages stay canonically "
                "aligned with the generated frozen helper surface"
            ),
            passed=not _formal_package_asset_failure_codes(),
            affected_assets=(
                "image_pixel_colorspace_visual_result_object_package",
                "image_pixel_colorspace_processing_cache_package",
            ),
        ),
        ImageFreezeAuditCheck(
            check_id="formal_quartet_assets_are_first_class_frozen_carriers",
            summary=(
                "pixel object, color-space table, conversion trajectory, and precision card stay "
                "published as standalone frozen assets aligned with the generated quartet surface"
            ),
            passed=not _formal_quartet_asset_failure_codes(),
            affected_assets=_IMAGE_QUARTET_ASSET_NAMES,
        ),
        ImageFreezeAuditCheck(
            check_id="acceptance_replay_stays_green",
            summary=(
                "public acceptance replay stays aligned with public regression samples and all "
                "foundation-frozen gates remain green"
            ),
            passed=acceptance_report.passed
            and len(acceptance_report.evaluations) == len(public_samples)
            and evaluated_sample_ids == public_sample_ids
            and all(item.passed for item in acceptance_report.gate_evaluations),
            affected_assets=(
                "image_pixel_colorspace_public_regression_samples",
                "image_pixel_colorspace_acceptance_report",
            ),
        ),
        ImageFreezeAuditCheck(
            check_id="workspace_entry_wires_formal_assets",
            summary=(
                "workspace entry reuses the same integration targets and exposes the formal packs plus "
                "public regression samples as the only frozen carriers"
            ),
            passed=workspace_entry.entry_id == HALA_IMAGE_WORKSPACE_ENTRY_ID
            and workspace_sample_ids == public_sample_ids
            and set(workspace_entry.integration_targets) == foundation_targets
            and set(workspace_entry.visual_result_object_package.workspace_targets) == foundation_targets
            and set(workspace_entry.processing_cache_package.workspace_targets) == foundation_targets
            and all(set(sample.workspace_targets) == foundation_targets for sample in workspace_entry.regression_samples)
            and workspace_entry.acceptance_report.passed == acceptance_report.passed,
            affected_assets=(
                "image_pixel_colorspace_visual_result_object_package",
                "image_pixel_colorspace_processing_cache_package",
                "image_pixel_colorspace_public_regression_samples",
                "image_pixel_colorspace_workspace_entry",
            ),
        ),
        ImageFreezeAuditCheck(
            check_id="external_bridge_boundary_is_explicit",
            summary=(
                "internal wide-gamut bridge validation stays outside the public regression bundle while "
                "the exit-plan capability remains tracked in the frozen foundation packet"
            ),
            passed=internal_bridge_sample.sample_id not in public_sample_ids
            and "external_bridge_exit_plan" in foundation_packet.internal_validation_capabilities,
            affected_assets=(
                "image_pixel_colorspace_foundation_packet",
                "image_pixel_colorspace_internal_wide_gamut_sample",
                "image_pixel_colorspace_public_regression_samples",
            ),
        ),
    )
    return ImageFreezeAuditReport(
        report_id="hala.image.freeze_audit.foundation.v1",
        stage=ImageStage.FOUNDATION_FROZEN,
        checked_assets=checked_assets,
        checks=checks,
        passed=all(check.passed for check in checks),
    )


def _generated_public_image_regression_sample_packages() -> Tuple[ImageDatasetSamplePackage, ...]:
    return (
        build_image_teaching_sample(),
        build_image_io_metadata_reproducibility_sample(),
        build_image_algorithm_chain_sample(),
    )


def _image_checked_asset_names(*, public_only: bool) -> Tuple[str, ...]:
    if public_only:
        return tuple(_IMAGE_PUBLIC_ASSET_FILES.keys())
    return hala_image_asset_names()


def _frozen_public_image_regression_sample_assets() -> Tuple[ImageDatasetSamplePackage, ...]:
    return tuple(
        _load_frozen_image_dataclass(
            ImageDatasetSamplePackage,
            _hala_image_frozen_asset_payload(name),
        )
        for name in _IMAGE_PUBLIC_REGRESSION_SAMPLE_ASSET_NAMES
    )


def _public_regression_sample_asset_consistency_failure_codes(
    packages: Tuple[ImageDatasetSamplePackage, ...],
) -> Tuple[str, ...]:
    frozen_assets = _frozen_public_image_regression_sample_assets()
    failure_codes = []

    if len(frozen_assets) != len(packages):
        failure_codes.append("public_regression_sample_standalone_asset_count_mismatch")
        return tuple(failure_codes)

    if tuple(asset.sample_id for asset in frozen_assets) != tuple(package.sample_id for package in packages):
        failure_codes.append("public_regression_sample_standalone_asset_id_sequence_mismatch")

    frozen_payloads = tuple(_frozen_asset_value(asset) for asset in frozen_assets)
    bundle_payloads = tuple(_frozen_asset_value(package) for package in packages)
    if frozen_payloads != bundle_payloads:
        failure_codes.append("public_regression_sample_standalone_asset_payload_mismatch")

    return tuple(dict.fromkeys(failure_codes))


def _public_regression_sample_failure_codes(
    packages: Tuple[ImageDatasetSamplePackage, ...],
) -> Tuple[str, ...]:
    expected_packages = _generated_public_image_regression_sample_packages()
    failure_codes = []

    if len(packages) != len(expected_packages):
        failure_codes.append("public_regression_sample_count_mismatch")
    if tuple(package.sample_id for package in packages) != tuple(
        package.sample_id for package in expected_packages
    ):
        failure_codes.append("public_regression_sample_id_sequence_mismatch")
    if tuple(package.package_id for package in packages) != tuple(
        package.package_id for package in expected_packages
    ):
        failure_codes.append("public_regression_sample_package_id_sequence_mismatch")
    if tuple(package.workflow_id for package in packages) != tuple(
        package.workflow_id for package in expected_packages
    ):
        failure_codes.append("public_regression_sample_workflow_sequence_mismatch")
    if tuple(package.asset_path for package in packages) != tuple(
        package.asset_path for package in expected_packages
    ):
        failure_codes.append("public_regression_sample_asset_path_sequence_mismatch")
    failure_codes.extend(_public_regression_sample_asset_consistency_failure_codes(packages))

    return tuple(dict.fromkeys(failure_codes))


def _formal_package_asset_failure_codes() -> Tuple[str, ...]:
    generated_assets = {
        "image_pixel_colorspace_visual_result_object_package": _image_generated_asset(
            "image_pixel_colorspace_visual_result_object_package",
            "image_visual_result_object_package",
            "visual_result_object_pack",
            build_image_visual_result_object_package(),
        ),
        "image_pixel_colorspace_processing_cache_package": _image_generated_asset(
            "image_pixel_colorspace_processing_cache_package",
            "image_processing_cache_package",
            "image_video_processing_cache_pack",
            build_image_processing_cache_package(),
        ),
    }
    frozen_assets = {}
    for name in generated_assets:
        frozen_asset = hala_image_asset(name)
        frozen_asset["payload"] = _frozen_asset_value(_hala_image_frozen_asset_payload(name))
        frozen_assets[name] = frozen_asset
    comparison = hala_image_compare_assets(frozen_assets, generated_assets)
    failure_codes = []

    if comparison["added"]:
        failure_codes.append("formal_package_asset_missing_frozen_entry")
    if comparison["removed"]:
        failure_codes.append("formal_package_asset_missing_generated_entry")
    if comparison["changed"]:
        failure_codes.append("formal_package_asset_payload_mismatch")

    return tuple(dict.fromkeys(failure_codes))


def _image_generated_asset(
    name: str,
    kind: str,
    logical_asset_path: str,
    payload: Any,
) -> Dict[str, Any]:
    return {
        "asset_name": name,
        "kind": kind,
        "logical_asset_path": logical_asset_path,
        "payload": _frozen_asset_value(payload),
        "version_tag": HALA_IMAGE_OBJECT_VERSION_TAG,
    }


def hala_image_generated_assets(*, public_only: bool = False) -> Dict[str, Dict[str, Any]]:
    """Build the formal image asset bundle directly from live code paths."""
    foundation_packet = hala_image_foundation_packet()
    visual_result_pack = build_image_visual_result_object_package()
    processing_cache_pack = build_image_processing_cache_package()
    teaching_sample = build_image_teaching_sample()
    io_metadata_sample = build_image_io_metadata_reproducibility_sample()
    algorithm_chain_sample = build_image_algorithm_chain_sample()
    public_regression_samples = _generated_public_image_regression_sample_packages()
    acceptance_report = _build_image_acceptance_report(public_only=True)
    performance_baseline = _performance_baseline()
    hardware_promotion_evaluation = _hardware_promotion_evaluation()
    workspace_entry = _assemble_image_workspace_entry(
        foundation_packet=foundation_packet,
        visual_result_pack=visual_result_pack,
        processing_cache_pack=processing_cache_pack,
        regression_samples=public_regression_samples,
        acceptance_report=acceptance_report,
    )

    assets = {
        "image_pixel_colorspace_foundation_packet": _image_generated_asset(
            "image_pixel_colorspace_foundation_packet",
            "image_foundation_packet",
            "foundation/image_pixel_colorspace_packet",
            foundation_packet,
        ),
        "image_pixel_colorspace_visual_result_object_package": _image_generated_asset(
            "image_pixel_colorspace_visual_result_object_package",
            "image_visual_result_object_package",
            "visual_result_object_pack",
            visual_result_pack,
        ),
        "image_pixel_colorspace_processing_cache_package": _image_generated_asset(
            "image_pixel_colorspace_processing_cache_package",
            "image_processing_cache_package",
            "image_video_processing_cache_pack",
            processing_cache_pack,
        ),
        **_generated_official_quartet_assets(),
        "image_pixel_colorspace_public_teaching_sample": _image_generated_asset(
            "image_pixel_colorspace_public_teaching_sample",
            "image_dataset_sample_package",
            _IMAGE_TEACHING_SAMPLE_ASSET_PATH,
            teaching_sample,
        ),
        "image_pixel_colorspace_public_io_metadata_sample": _image_generated_asset(
            "image_pixel_colorspace_public_io_metadata_sample",
            "image_dataset_sample_package",
            _IMAGE_IO_METADATA_SAMPLE_ASSET_PATH,
            io_metadata_sample,
        ),
        "image_pixel_colorspace_public_algorithm_chain_sample": _image_generated_asset(
            "image_pixel_colorspace_public_algorithm_chain_sample",
            "image_dataset_sample_package",
            _IMAGE_ALGORITHM_CHAIN_SAMPLE_ASSET_PATH,
            algorithm_chain_sample,
        ),
        "image_pixel_colorspace_public_regression_samples": _image_generated_asset(
            "image_pixel_colorspace_public_regression_samples",
            "image_dataset_sample_package_collection",
            _IMAGE_PUBLIC_REGRESSION_SAMPLES_PATH,
            public_regression_samples,
        ),
        "image_pixel_colorspace_acceptance_report": _image_generated_asset(
            "image_pixel_colorspace_acceptance_report",
            "image_acceptance_report",
            "foundation/image_pixel_colorspace_packet/acceptance_report",
            acceptance_report,
        ),
        "image_pixel_colorspace_performance_baseline": _image_generated_asset(
            "image_pixel_colorspace_performance_baseline",
            "image_performance_baseline",
            "performance_profiles/foundation_frozen_scalar_baseline",
            performance_baseline,
        ),
        "image_pixel_colorspace_hardware_promotion_evaluation": _image_generated_asset(
            "image_pixel_colorspace_hardware_promotion_evaluation",
            "image_hardware_promotion_evaluation",
            "performance_profiles/hardware_promotion_evaluation",
            hardware_promotion_evaluation,
        ),
        "image_pixel_colorspace_workspace_entry": _image_generated_asset(
            "image_pixel_colorspace_workspace_entry",
            "image_workspace_entry",
            "workspace/image_pixel_colorspace_entry",
            workspace_entry,
        ),
    }

    if not public_only:
        assets["image_pixel_colorspace_internal_wide_gamut_sample"] = _image_generated_asset(
            "image_pixel_colorspace_internal_wide_gamut_sample",
            "image_dataset_sample_package",
            _IMAGE_INTERNAL_WIDE_GAMUT_SAMPLE_ASSET_PATH,
            build_image_internal_wide_gamut_bridge_sample(),
        )

    return assets


def hala_image_compare_assets(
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
                    "asset_name": name,
                    "left_digest": _canonical_asset_digest(left[name]),
                    "right_digest": _canonical_asset_digest(right[name]),
                }
            )

    return {
        "added": sorted(right_names - left_names),
        "removed": sorted(left_names - right_names),
        "changed": changed,
    }


def hala_image_foundation_drift_audit(*, public_only: bool = False) -> ImageAssetDriftAuditReport:
    frozen_assets = {
        name: hala_image_asset(name)
        for name in _image_checked_asset_names(public_only=public_only)
    }
    regenerated_assets = hala_image_generated_assets(public_only=public_only)
    comparison = hala_image_compare_assets(frozen_assets, regenerated_assets)
    checked_assets = tuple(
        dict.fromkeys(
            (
                *frozen_assets.keys(),
                *comparison["removed"],
                *comparison["added"],
            )
        )
    )
    checks = []
    for asset_name in checked_assets:
        frozen_asset = frozen_assets.get(asset_name)
        regenerated_asset = regenerated_assets.get(asset_name)
        asset_metadata = frozen_asset if frozen_asset is not None else regenerated_asset
        if frozen_asset is None:
            status = "missing_frozen"
            passed = False
            frozen_digest = None
            regenerated_digest = _canonical_asset_digest(regenerated_asset)
        elif regenerated_asset is None:
            status = "missing_regenerated"
            passed = False
            frozen_digest = _canonical_asset_digest(frozen_asset)
            regenerated_digest = None
        else:
            frozen_digest = _canonical_asset_digest(frozen_asset)
            regenerated_digest = _canonical_asset_digest(regenerated_asset)
            passed = frozen_digest == regenerated_digest
            status = "aligned" if passed else "changed"
        checks.append(
            ImageAssetDriftCheck(
                asset_name=asset_name,
                kind=str((asset_metadata or {}).get("kind", "")),
                asset_file=Path(_IMAGE_ASSET_FILES.get(asset_name, "")).name,
                logical_asset_path=str((asset_metadata or {}).get("logical_asset_path", "")),
                status=status,
                passed=passed,
                frozen_digest=frozen_digest,
                regenerated_digest=regenerated_digest,
            )
        )
    return ImageAssetDriftAuditReport(
        report_id="hala.image.asset_drift_audit.foundation.v1",
        stage=ImageStage.FOUNDATION_FROZEN,
        checked_assets=checked_assets,
        added_assets=tuple(comparison["added"]),
        removed_assets=tuple(comparison["removed"]),
        checks=tuple(checks),
        passed=not comparison["added"]
        and not comparison["removed"]
        and all(check.passed for check in checks),
    )


def hala_image_archive_assets(root: Union[str, Path]) -> Dict[str, str]:
    root_path = Path(root)
    root_path.mkdir(parents=True, exist_ok=True)

    written: Dict[str, str] = {}
    for name, filename in _IMAGE_ASSET_FILES.items():
        target = root_path / filename
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(_hala_image_frozen_asset_text(name), encoding="utf-8")
        written[name] = str(target)
    return written


def image_foundation_manifest() -> Dict[str, Any]:
    foundation_packet = hala_image_foundation_packet()
    capability_commitment_matrix = hala_image_capability_commitment_matrix()
    teaching_sample = _load_frozen_image_dataclass(
        ImageDatasetSamplePackage,
        _hala_image_frozen_asset_payload("image_pixel_colorspace_public_teaching_sample"),
    )
    io_metadata_sample = _load_frozen_image_dataclass(
        ImageDatasetSamplePackage,
        _hala_image_frozen_asset_payload("image_pixel_colorspace_public_io_metadata_sample"),
    )
    algorithm_chain_sample = _load_frozen_image_dataclass(
        ImageDatasetSamplePackage,
        _hala_image_frozen_asset_payload("image_pixel_colorspace_public_algorithm_chain_sample"),
    )
    internal_wide_gamut_sample = _load_frozen_image_dataclass(
        ImageDatasetSamplePackage,
        _hala_image_frozen_asset_payload("image_pixel_colorspace_internal_wide_gamut_sample"),
    )
    visual_result_pack = frozen_image_visual_result_object_package()
    processing_cache_pack = frozen_image_processing_cache_package()
    regression_samples = image_regression_sample_packages(public_only=True)
    acceptance_report = image_acceptance_report(public_only=True)
    performance_baseline = _load_frozen_image_dataclass(
        ImagePerformanceBaseline,
        _hala_image_frozen_asset_payload("image_pixel_colorspace_performance_baseline"),
    )
    hardware_promotion_evaluation = _load_frozen_image_dataclass(
        ImageHardwarePromotionEvaluation,
        _hala_image_frozen_asset_payload("image_pixel_colorspace_hardware_promotion_evaluation"),
    )
    workspace_entry = hala_image_workspace_entry()
    workspace_records = hala_image_workspace_records()
    return {
        "packet": foundation_packet.packet,
        "stage": ImageStage.FOUNDATION_FROZEN.value,
        "workspace_entry_id": foundation_packet.workspace_entry_id,
        "surface_packet": foundation_packet.surface_packet.to_dict(),
        "foundation_packet": foundation_packet.to_dict(),
        "public_visual_result_object_package": visual_result_pack.to_dict(),
        "public_processing_cache_package": processing_cache_pack.to_dict(),
        "public_teaching_sample": teaching_sample.to_dict(),
        "public_io_metadata_reproducibility_sample": io_metadata_sample.to_dict(),
        "public_algorithm_chain_sample": algorithm_chain_sample.to_dict(),
        "internal_wide_gamut_bridge_sample": internal_wide_gamut_sample.to_dict(),
        "public_regression_samples": _plain_value(regression_samples),
        "acceptance_report": acceptance_report.to_dict(),
        "performance_baseline": performance_baseline.to_dict(),
        "hardware_promotion_evaluation": hardware_promotion_evaluation.to_dict(),
        "workspace_entry": workspace_entry.to_dict(),
        "workspace_records": _plain_value(workspace_records),
        "workspace_record_manifest": _plain_value(hala_image_workspace_record_manifest()),
        "frozen_objects": list(foundation_packet.frozen_objects),
        "capability_commitment_matrix": capability_commitment_matrix.to_dict(),
        "capability_contracts": _plain_value(foundation_packet.capability_contracts),
        "workflow_service_bindings": _plain_value(foundation_packet.workflow_service_bindings),
        "relation_contracts": _plain_value(foundation_packet.relation_contracts),
        "formal_asset_packs": _plain_value(foundation_packet.formal_asset_packs),
        "stage_deliverables": _plain_value(foundation_packet.stage_deliverables),
        "task_sheet": _plain_value(foundation_packet.task_sheet),
        "acceptance_cases": _plain_value(foundation_packet.acceptance_cases),
        "shared_foundation_recycle_points": _plain_value(foundation_packet.shared_foundation_recycle_points),
        "shared_foundations": foundation_packet.shared_foundation_alignment,
        "acceptance_thresholds": _plain_value(foundation_packet.acceptance_thresholds),
        "asset_paths": list(foundation_packet.asset_paths),
        "asset_manifest": _plain_value(hala_image_asset_manifest()),
        "external_bridge_policy": dict(_IMAGE_EXTERNAL_BRIDGE_POLICY),
        "diagnostic_tags": list(foundation_packet.diagnostic_tags),
    }


def image_foundation_packet() -> ImageFoundationPacket:
    return hala_image_foundation_packet()


def image_foundation_quartet() -> ImageFoundationQuartet:
    return hala_image_foundation_quartet()


def image_workspace_entry() -> ImageWorkspaceEntry:
    return hala_image_workspace_entry()


def image_foundation_freeze_audit() -> ImageFreezeAuditReport:
    return hala_image_foundation_freeze_audit()


def image_foundation_drift_audit(*, public_only: bool = False) -> ImageAssetDriftAuditReport:
    return hala_image_foundation_drift_audit(public_only=public_only)


def image_foundation_readiness_snapshot(
    *,
    asset_root: str | Path | None = None,
    workspace_root: str | Path | None = None,
    include_sync: bool = False,
    public_only: bool = False,
    indent: int = 2,
) -> ImageFoundationReadinessSnapshot:
    return hala_image_foundation_readiness_snapshot(
        asset_root=asset_root,
        workspace_root=workspace_root,
        include_sync=include_sync,
        public_only=public_only,
        indent=indent,
    )


__all__ = [
    "HALA_IMAGE_FOUNDATION_PACKET",
    "HALA_IMAGE_WORKSPACE_ENTRY_ID",
    "ImageAcceptanceCase",
    "ImageAcceptanceEvaluation",
    "ImageAcceptanceGate",
    "ImageAcceptanceReport",
    "ImageCapabilityContract",
    "ImageCapabilityCommitmentMatrix",
    "ImageCommitmentLevel",
    "ImageAssetDriftCheck",
    "ImageAssetDriftAuditReport",
    "ImageAssetSyncStatus",
    "ImageAssetSyncAuditReport",
    "ImageWorkspaceRecordSyncStatus",
    "ImageWorkspaceRecordSyncAuditReport",
    "ImageDatasetSamplePackage",
    "ImageExternalBridgePlan",
    "ImageFreezeAuditCheck",
    "ImageFreezeAuditReport",
    "ImageFoundationReadinessSnapshot",
    "ImageFoundationQuartet",
    "ImageFoundationQuartetAudit",
    "ImageFormalObject",
    "ImageFormalObjectSemantics",
    "ImageFormalAssetPack",
    "ImageFoundationPacket",
    "ImageGateEvaluation",
    "ImageGateDimension",
    "ImageHardwareEvaluationLane",
    "ImageHardwarePromotionEvaluation",
    "ImageProcessingCachePackage",
    "ImagePerformanceBaseline",
    "ImageRelationContract",
    "ImageSharedFoundationRecyclePoint",
    "ImageStage",
    "ImageStageDeliverable",
    "ImageTaskSheetEntry",
    "ImageTemplateAsset",
    "ImageVisualResultObjectPackage",
    "ImageWorkflowServiceBinding",
    "ImageWorkflowContract",
    "ImageWorkspaceEntry",
    "build_image_capability_commitment_matrix",
    "build_image_algorithm_chain_sample",
    "build_image_io_metadata_reproducibility_sample",
    "build_image_internal_wide_gamut_bridge_sample",
    "build_image_processing_cache_package",
    "build_image_regression_sample_package",
    "build_image_teaching_sample",
    "build_image_visual_result_object_package",
    "audit_image_foundation_quartet",
    "frozen_image_color_space_table",
    "frozen_image_conversion_trajectory_record",
    "frozen_image_foundation_quartet",
    "frozen_image_foundation_packet",
    "frozen_image_pixel_object",
    "frozen_image_processing_cache_package",
    "frozen_image_precision_card",
    "frozen_image_visual_result_object_package",
    "hala_image_archive_assets",
    "hala_image_asset",
    "hala_image_capability_commitment_matrix",
    "hala_image_color_space_table",
    "hala_image_conversion_trajectory_record",
    "hala_image_foundation_asset_document",
    "hala_image_foundation_asset_document_read",
    "hala_image_foundation_asset_documents",
    "hala_image_foundation_asset_sync_audit",
    "hala_image_foundation_asset_status",
    "hala_image_foundation_quartet",
    "hala_image_write_foundation_asset_document",
    "hala_image_write_foundation_asset_documents",
    "hala_image_write_foundation_assets",
    "hala_image_workspace_record",
    "hala_image_workspace_record_file",
    "hala_image_workspace_record_names",
    "hala_image_workspace_record_status",
    "hala_image_workspace_record_sync_audit",
    "hala_image_workspace_record_text",
    "hala_image_workspace_records",
    "hala_image_generated_workspace_records",
    "hala_image_workspace_record_manifest",
    "hala_image_write_workspace_record",
    "hala_image_write_workspace_records",
    "hala_image_asset_file",
    "hala_image_asset_digest",
    "hala_image_asset_logical_path",
    "hala_image_asset_manifest",
    "hala_image_asset_names",
    "hala_image_asset_text",
    "hala_image_asset_version",
    "hala_image_algorithm_chain_sample",
    "hala_image_assets",
    "hala_image_generated_assets",
    "hala_image_compare_assets",
    "hala_image_foundation_drift_audit",
    "hala_image_foundation_freeze_audit",
    "hala_image_hardware_promotion_evaluation",
    "image_foundation_packet",
    "image_foundation_quartet",
    "image_foundation_drift_audit",
    "image_foundation_freeze_audit",
    "image_workspace_entry",
    "hala_image_internal_wide_gamut_bridge_sample",
    "hala_image_io_metadata_reproducibility_sample",
    "hala_image_performance_baseline",
    "hala_image_pixel_object",
    "hala_image_processing_cache_package",
    "hala_image_precision_card",
    "hala_image_teaching_sample",
    "hala_image_visual_result_object_package",
    "hala_image_workspace_entry",
    "image_acceptance_report",
    "visual_object_modeling_and_capture_boundary_confirmation",
    "data_ingress_and_annotation_asset_loading",
    "algorithm_selection_and_processing_chain_configuration",
    "hala_image_foundation_packet",
    "image_foundation_manifest",
    "hala_image_foundation_readiness_snapshot",
    "image_foundation_readiness_snapshot",
    "image_regression_sample_package",
    "image_regression_sample_packages",
]
