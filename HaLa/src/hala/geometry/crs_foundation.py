"""Formal CRS foundation assets for the coordinate reference system freeze packet."""

from __future__ import annotations

import ctypes
from copy import deepcopy
from dataclasses import dataclass, fields, replace
from enum import Enum
from functools import lru_cache
import json
import math
from pathlib import Path
from typing import Any, Dict, Mapping, Optional, Tuple

from hala.numeric._surface import PythonSurfaceBackendPacket, python_surface_backend_packet


HALA_CRS_FOUNDATION_PACKET = "P1-GIS-CRS-FOUNDATION-001"
HALA_CRS_WORKSPACE_ENTRY_ID = "workspace_entry.geometry.coordinate_reference_system"

_CRS_ASSET_MANIFEST = {
    "foundation_packet": "src/hala/geometry/assets/crs_foundation_packet.json",
    "foundation_freeze_manifest": "src/hala/geometry/assets/crs_foundation_freeze_manifest.json",
    "workspace_entry": "src/hala/geometry/assets/crs_workspace_entry.json",
    "registry_catalog": "src/hala/geometry/assets/crs_registry_catalog.json",
    "registry_compare_pairs": "src/hala/geometry/assets/crs_registry_compare_pairs.json",
    "survey_area_templates": "src/hala/geometry/assets/crs_survey_area_templates.json",
    "remote_sensing_task_sheets": "src/hala/geometry/assets/crs_remote_sensing_task_sheets.json",
    "dem_layer_caches": "src/hala/geometry/assets/crs_dem_layer_caches.json",
    "execution_chains": "src/hala/geometry/assets/crs_execution_chains.json",
    "bridge_plans": "src/hala/geometry/assets/crs_bridge_plans.json",
    "promotion_plans": "src/hala/geometry/assets/crs_promotion_plans.json",
    "workspace_assets": "src/hala/geometry/assets/crs_workspace_assets.json",
    "temporal_reference_contracts": "src/hala/geometry/assets/crs_temporal_reference_contracts.json",
}

_REQUIRED_VIEW_MODES = ("view", "reuse", "compare", "archive")
_REQUIRED_CORE_FORMATS = ("GeoJSON", "GeoPackage", "GeoTIFF", "COG", "Shapefile", "FileGDB")
_REQUIRED_TRACE_METADATA_KEYS = (
    "scene_id",
    "sensor",
    "acquisition_time",
    "declared_input_format",
    "declared_output_products",
    "format_version_declaration",
    "unit_declaration",
    "encoding_declaration",
    "precision_declaration",
    "source_temporal_frame_id",
    "source_reference_epoch",
    "target_temporal_frame_id",
    "target_reference_epoch",
    "temporal_reference_policy",
    "baseline_reference",
)

_CRS_SURFACE_OPERATIONS = (
    "crs_ellipsoid_lookup",
    "crs_geodesic_inverse",
    "crs_geodesic_forward",
    "crs_registry_compare",
    "crs_seven_parameter_apply",
    "crs_grid_correction_grids",
    "crs_grid_correction_grid_lookup",
    "crs_grid_correction_apply",
    "crs_projection_trace_build",
    "crs_projection_trace_build_for_task_sheet",
    "crs_projection_trace_format",
    "crs_format_routes",
    "crs_format_routes_for_workflow",
    "crs_format_route_lookup",
    "crs_registry_entry_records",
    "crs_registry_entry_record_lookup",
    "crs_survey_area_template_records",
    "crs_survey_area_template_record_lookup",
    "crs_dem_layer_cache_records",
    "crs_dem_layer_cache_record_lookup",
    "crs_dem_layer_cache_validate",
    "crs_dem_layer_cache_format",
    "crs_remote_sensing_task_sheet_records",
    "crs_remote_sensing_task_sheet_record_lookup",
    "crs_remote_sensing_task_sheet_format",
    "crs_task_trace_reports",
    "crs_task_trace_reports_for_workflow",
    "crs_task_trace_report",
    "crs_execution_chain_records",
    "crs_execution_chain_records_for_workflow",
    "crs_execution_chain_record_lookup",
    "crs_execution_chain_record_for_route",
    "crs_execution_chain_format",
    "crs_execution_chains_for_capability",
    "crs_bridge_plan_records",
    "crs_bridge_plan_record_lookup",
    "crs_promotion_plan_records",
    "crs_promotion_plan_record_lookup",
    "crs_promotion_plan_record_for_capability",
    "crs_promotion_readiness_records",
    "crs_promotion_readiness_for_capability",
    "crs_promotion_readiness_lookup",
    "crs_promotion_readiness_format",
    "crs_reference_relation_records",
    "crs_reference_relation_record_lookup",
    "crs_workspace_asset_records",
    "crs_workspace_asset_record_lookup",
    "crs_workspace_assets_for_workflow",
    "crs_archive_records",
    "crs_archive_record_lookup",
    "crs_asset_snapshot_record_lookup",
    "crs_workflow_asset_bundles",
    "crs_workflow_asset_bundle",
    "crs_workflow_asset_bundle_format",
    "crs_workflow_freeze_records",
    "crs_workflow_freeze_record_lookup",
    "crs_workflow_freeze_record_format",
    "crs_temporal_reference_contract_records",
    "crs_temporal_reference_contract_record_lookup",
    "crs_temporal_reference_contract_record_for_owner",
    "crs_temporal_reference_contract_records_for_workflow",
    "crs_acceptance_report_record",
    "crs_acceptance_gates",
    "crs_acceptance_gate_lookup",
    "crs_workspace_entry_format",
    "crs_workspace_asset_format",
    "crs_workspace_coverage",
    "crs_workspace_coverage_format",
    "crs_freeze_summary",
    "crs_freeze_summary_format",
    "crs_freeze_readiness_report",
    "crs_freeze_readiness_report_format",
)

_CRS_NATIVE_OPERATION_EXPORTS = {
    "crs_ellipsoid_lookup": ("hala_gis_crs_ellipsoid_lookup_by_crs",),
    "crs_geodesic_inverse": ("hala_gis_crs_geodesic_inverse",),
    "crs_geodesic_forward": ("hala_gis_crs_geodesic_forward",),
    "crs_registry_compare": ("hala_gis_crs_registry_compare",),
    "crs_seven_parameter_apply": ("hala_gis_crs_seven_parameter_apply",),
    "crs_grid_correction_grids": (
        "hala_gis_crs_grid_correction_count",
        "hala_gis_crs_grid_correction_get",
    ),
    "crs_grid_correction_grid_lookup": ("hala_gis_crs_grid_correction_lookup",),
    "crs_grid_correction_apply": (
        "hala_gis_crs_grid_correction_lookup",
        "hala_gis_crs_grid_correction_apply",
    ),
    "crs_projection_trace_build": ("hala_gis_crs_projection_trace_build",),
    "crs_projection_trace_build_for_task_sheet": (
        "hala_gis_crs_projection_trace_build_for_task_sheet",
    ),
    "crs_projection_trace_format": ("hala_gis_crs_projection_trace_format",),
    "crs_format_routes": (
        "hala_gis_crs_format_route_count",
        "hala_gis_crs_format_route_get",
    ),
    "crs_format_routes_for_workflow": (
        "hala_gis_crs_format_route_count_for_workflow",
        "hala_gis_crs_format_route_get_for_workflow",
    ),
    "crs_format_route_lookup": ("hala_gis_crs_format_route_lookup",),
    "crs_registry_entry_records": (
        "hala_gis_crs_registry_count",
        "hala_gis_crs_registry_get",
    ),
    "crs_registry_entry_record_lookup": ("hala_gis_crs_registry_lookup",),
    "crs_survey_area_template_records": (
        "hala_gis_crs_survey_area_template_count",
        "hala_gis_crs_survey_area_template_get",
    ),
    "crs_survey_area_template_record_lookup": (
        "hala_gis_crs_survey_area_template_lookup",
    ),
    "crs_dem_layer_cache_records": (
        "hala_gis_crs_dem_layer_cache_count",
        "hala_gis_crs_dem_layer_cache_get",
    ),
    "crs_dem_layer_cache_record_lookup": (
        "hala_gis_crs_dem_layer_cache_lookup",
    ),
    "crs_dem_layer_cache_validate": (
        "hala_gis_crs_dem_layer_cache_validate",
    ),
    "crs_dem_layer_cache_format": (
        "hala_gis_crs_dem_layer_cache_format",
    ),
    "crs_remote_sensing_task_sheet_records": (
        "hala_gis_crs_remote_task_sheet_count",
        "hala_gis_crs_remote_task_sheet_get",
    ),
    "crs_remote_sensing_task_sheet_record_lookup": (
        "hala_gis_crs_remote_task_sheet_lookup",
    ),
    "crs_remote_sensing_task_sheet_format": (
        "hala_gis_crs_remote_task_sheet_format",
    ),
    "crs_task_trace_reports": (
        "hala_gis_crs_task_trace_report_count",
        "hala_gis_crs_task_trace_report_get",
    ),
    "crs_task_trace_reports_for_workflow": (
        "hala_gis_crs_task_trace_report_count_for_workflow",
        "hala_gis_crs_task_trace_report_get_for_workflow",
    ),
    "crs_task_trace_report": ("hala_gis_crs_task_trace_report_lookup",),
    "crs_execution_chain_records": (
        "hala_gis_crs_execution_chain_count",
        "hala_gis_crs_execution_chain_get",
    ),
    "crs_execution_chain_records_for_workflow": (
        "hala_gis_crs_execution_chain_count_for_workflow",
        "hala_gis_crs_execution_chain_get_for_workflow",
    ),
    "crs_execution_chain_record_lookup": ("hala_gis_crs_execution_chain_lookup",),
    "crs_execution_chain_record_for_route": (
        "hala_gis_crs_execution_chain_lookup_for_route",
    ),
    "crs_execution_chain_format": ("hala_gis_crs_execution_chain_format",),
    "crs_execution_chains_for_capability": (
        "hala_gis_crs_execution_chain_count_for_capability",
        "hala_gis_crs_execution_chain_get_for_capability",
    ),
    "crs_bridge_plan_records": (
        "hala_gis_crs_bridge_plan_count",
        "hala_gis_crs_bridge_plan_get",
    ),
    "crs_bridge_plan_record_lookup": ("hala_gis_crs_bridge_plan_lookup",),
    "crs_promotion_plan_records": (
        "hala_gis_crs_promotion_plan_count",
        "hala_gis_crs_promotion_plan_get",
    ),
    "crs_promotion_plan_record_lookup": ("hala_gis_crs_promotion_plan_lookup",),
    "crs_promotion_plan_record_for_capability": (
        "hala_gis_crs_promotion_plan_lookup_for_capability",
    ),
    "crs_promotion_readiness_records": (
        "hala_gis_crs_promotion_readiness_count",
        "hala_gis_crs_promotion_readiness_get",
    ),
    "crs_promotion_readiness_lookup": ("hala_gis_crs_promotion_readiness_lookup",),
    "crs_promotion_readiness_for_capability": (
        "hala_gis_crs_promotion_readiness_lookup_for_capability",
    ),
    "crs_promotion_readiness_format": (
        "hala_gis_crs_promotion_readiness_format",
    ),
    "crs_reference_relation_records": (
        "hala_gis_crs_reference_relation_count",
        "hala_gis_crs_reference_relation_get",
    ),
    "crs_reference_relation_record_lookup": (
        "hala_gis_crs_reference_relation_lookup",
    ),
    "crs_workspace_asset_records": (
        "hala_gis_crs_workspace_asset_count",
        "hala_gis_crs_workspace_asset_get",
    ),
    "crs_workspace_asset_record_lookup": ("hala_gis_crs_workspace_asset_lookup",),
    "crs_workspace_assets_for_workflow": (
        "hala_gis_crs_workflow_asset_count",
        "hala_gis_crs_workflow_asset_get",
    ),
    "crs_archive_records": (
        "hala_gis_crs_archive_record_count",
        "hala_gis_crs_archive_record_get",
    ),
    "crs_archive_record_lookup": ("hala_gis_crs_archive_record_lookup",),
    "crs_asset_snapshot_record_lookup": (
        "hala_gis_crs_asset_snapshot_clone",
        "hala_gis_crs_asset_snapshot_free",
    ),
    "crs_workflow_asset_bundles": (
        "hala_gis_crs_workflow_asset_bundle_count",
        "hala_gis_crs_workflow_asset_bundle_get",
    ),
    "crs_workflow_asset_bundle": ("hala_gis_crs_workflow_asset_bundle_lookup",),
    "crs_workflow_asset_bundle_format": (
        "hala_gis_crs_workflow_asset_bundle_format",
    ),
    "crs_workflow_freeze_records": (
        "hala_gis_crs_workflow_freeze_record_count",
        "hala_gis_crs_workflow_freeze_record_get",
    ),
    "crs_workflow_freeze_record_lookup": (
        "hala_gis_crs_workflow_freeze_record_lookup",
    ),
    "crs_workflow_freeze_record_format": (
        "hala_gis_crs_workflow_freeze_record_format",
    ),
    "crs_temporal_reference_contract_records": (
        "hala_gis_crs_temporal_reference_contract_count",
        "hala_gis_crs_temporal_reference_contract_get",
    ),
    "crs_temporal_reference_contract_record_lookup": (
        "hala_gis_crs_temporal_reference_contract_lookup",
    ),
    "crs_temporal_reference_contract_record_for_owner": (
        "hala_gis_crs_temporal_reference_contract_lookup_for_owner",
    ),
    "crs_temporal_reference_contract_records_for_workflow": (
        "hala_gis_crs_temporal_reference_contract_count_for_workflow",
        "hala_gis_crs_temporal_reference_contract_get_for_workflow",
    ),
    "crs_acceptance_report_record": (
        "hala_gis_crs_frozen_metric_count",
        "hala_gis_crs_frozen_metric_get",
        "hala_gis_crs_acceptance_report_evaluate",
        "hala_gis_crs_acceptance_report_gate_get",
    ),
    "crs_acceptance_gates": (
        "hala_gis_crs_frozen_metric_count",
        "hala_gis_crs_frozen_metric_get",
        "hala_gis_crs_acceptance_report_evaluate",
        "hala_gis_crs_acceptance_report_gate_get",
    ),
    "crs_acceptance_gate_lookup": (
        "hala_gis_crs_frozen_metric_count",
        "hala_gis_crs_frozen_metric_get",
        "hala_gis_crs_acceptance_report_evaluate",
        "hala_gis_crs_acceptance_report_gate_get",
    ),
    "crs_workspace_entry_format": ("hala_gis_crs_workspace_entry_format",),
    "crs_workspace_asset_format": ("hala_gis_crs_workspace_asset_format",),
    "crs_workspace_coverage": ("hala_gis_crs_workspace_coverage_build",),
    "crs_workspace_coverage_format": ("hala_gis_crs_workspace_coverage_format",),
    "crs_freeze_summary": ("hala_gis_crs_freeze_summary_build",),
    "crs_freeze_summary_format": ("hala_gis_crs_freeze_summary_format",),
    "crs_freeze_readiness_report": ("hala_gis_crs_freeze_readiness_report_build",),
    "crs_freeze_readiness_report_format": (
        "hala_gis_crs_freeze_readiness_report_format",
    ),
}


class CrsFoundationStage(str, Enum):
    FOUNDATION_FROZEN = "foundation_frozen"
    FIRST_USABLE = "first_usable"
    CROSS_MODULE = "cross_module"
    PERFORMANCE_CLOSURE = "performance_closure"
    INDUSTRY_TEMPLATE = "industry_template"
    LONG_TERM_EVOLUTION = "long_term_evolution"


class CrsCommitment(str, Enum):
    PUBLIC_MAINLINE = "public_mainline"
    INTERNAL_VALIDATION = "internal_validation"


class CrsObjectType(str, Enum):
    CRS_REGISTRY = "crs_registry"
    SURVEY_AREA_TEMPLATE = "survey_area_template"
    REMOTE_SENSING_TASK_SHEET = "remote_sensing_task_sheet"
    DEM_LAYER_CACHE = "dem_layer_cache"


_STAGE_ORDER = {
    CrsFoundationStage.FOUNDATION_FROZEN: 0,
    CrsFoundationStage.FIRST_USABLE: 1,
    CrsFoundationStage.CROSS_MODULE: 2,
    CrsFoundationStage.PERFORMANCE_CLOSURE: 3,
    CrsFoundationStage.INDUSTRY_TEMPLATE: 4,
    CrsFoundationStage.LONG_TERM_EVOLUTION: 5,
}


@dataclass(frozen=True)
class CrsAcceptanceGate:
    gate_id: str
    dimension: str
    metric_id: str
    comparator: str
    threshold: float
    observed_value: float
    unit: str
    passed: bool
    evidence_assets: Tuple[str, ...]
    diagnostic_tag: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsAcceptanceReport:
    stage: CrsFoundationStage
    gate_count: int
    passed_gate_count: int
    failed_gate_count: int
    pass_ratio: float
    all_passed: bool
    gates: Tuple[CrsAcceptanceGate, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsFreezeSummary:
    packet: str
    stage: CrsFoundationStage
    public_capability_count: int
    internal_capability_count: int
    compare_ready_asset_count: int
    archive_ready_asset_count: int
    traceable_task_sheet_count: int
    formal_object_count: int
    workflow_count: int
    stage_delivery_count: int
    public_sample_count: int
    bridge_plan_count: int
    promotion_plan_count: int
    all_acceptance_passed: bool
    all_core_formats_covered: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsWorkspaceAsset:
    object_type: CrsObjectType
    object_id: str
    display_name: str
    asset_path: str
    commitment: CrsCommitment
    reuse_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    compare_anchor: str
    archive_scope: str
    trace_anchor: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsWorkspaceEntry:
    entry_id: str
    display_name: str
    focus_workflows: Tuple[str, ...]
    view_modes: Tuple[str, ...]
    compare_ready_assets: Tuple[str, ...]
    archive_ready_assets: Tuple[str, ...]
    formal_asset_manifest: Mapping[str, str]
    acceptance_report_source: str
    acceptance_report: CrsAcceptanceReport

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsWorkspaceCoverage:
    entry_id: str
    workspace_asset_count: int
    compare_ready_assets: Tuple[str, ...]
    archive_ready_assets: Tuple[str, ...]
    trace_ready_assets: Tuple[str, ...]
    compare_ready_asset_count: int
    archive_ready_asset_count: int
    trace_ready_asset_count: int
    all_workspace_assets_compare_ready: bool
    all_workspace_assets_archive_ready: bool
    all_task_sheets_trace_ready: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsFoundationPacket:
    packet: str
    stage: CrsFoundationStage
    version_semantics: str
    workspace_entry_id: str
    public_capabilities: Tuple[str, ...]
    internal_capabilities: Tuple[str, ...]
    frozen_asset_ids: Tuple[str, ...]
    acceptance_gate_ids: Tuple[str, ...]
    public_sample_ids: Tuple[str, ...]
    bridge_plan_ids: Tuple[str, ...]
    promotion_plan_ids: Tuple[str, ...]
    asset_paths: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsCapability:
    capability_id: str
    display_name: str
    commitment: CrsCommitment
    promotion_stage: CrsFoundationStage
    status_note: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsCapabilityBoundary:
    capability_id: str
    display_name: str
    commitment: CrsCommitment
    promised_surface: str
    promotion_stage: CrsFoundationStage
    workflow_ids: Tuple[str, ...]
    execution_chain_ids: Tuple[str, ...]
    required_gate_ids: Tuple[str, ...]
    evidence_assets: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    shared_reuse_ids: Tuple[str, ...]
    bridge_dependency_ids: Tuple[str, ...]
    bridge_exit_conditions: Tuple[str, ...]
    promotion_exit_condition: str
    integration_targets: Tuple[str, ...]
    public_mainline_ready: bool
    boundary_status: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsSharedReusePoint:
    reuse_id: str
    display_name: str
    shared_components: Tuple[str, ...]
    owner_topics: Tuple[str, ...]
    recovered_scope: str
    forbidden_local_scope: str
    consumer_workflows: Tuple[str, ...]
    diagnostic_tag: str
    frozen_stage: CrsFoundationStage

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsFormalObject:
    object_id: str
    display_name: str
    object_type: CrsObjectType
    asset_path: str
    commitment: CrsCommitment
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsWorkflowContract:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    commitment: CrsCommitment

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsStageDelivery:
    delivery_id: str
    stage: CrsFoundationStage
    category: str
    asset_id: str
    asset_path: str
    commitment: CrsCommitment
    completion_rule: str
    consumer_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsPublicSample:
    sample_id: str
    scenario: str
    asset_path: str
    purpose: str
    commitment: CrsCommitment

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsArchiveRecord:
    object_type: CrsObjectType
    object_id: str
    display_name: str
    workflow_ids: Tuple[str, ...]
    asset_path: str
    version_tag: str
    commitment: CrsCommitment
    integration_targets: Tuple[str, ...]
    compare_anchor: str
    archive_scope: str
    trace_anchor: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsAssetSnapshot:
    object_type: CrsObjectType
    object_id: str
    asset_path: str
    schema_version: int
    version_tag: str
    payload: CrsRegistryEntry | CrsSurveyAreaTemplate | CrsRemoteSensingTaskSheet | CrsDemLayerCache

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsWorkflowAssetBundle:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    output_objects: Tuple[str, ...]
    asset_ids: Tuple[str, ...]
    compare_ready_asset_ids: Tuple[str, ...]
    archive_ready_asset_ids: Tuple[str, ...]
    trace_ready_asset_ids: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    missing_required_objects: Tuple[str, ...]
    public_mainline_ready: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsWorkflowFreezeRecord:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    output_objects: Tuple[str, ...]
    workspace_asset_keys: Tuple[str, ...]
    compare_ready_asset_keys: Tuple[str, ...]
    archive_ready_asset_keys: Tuple[str, ...]
    trace_ready_asset_keys: Tuple[str, ...]
    format_route_ids: Tuple[str, ...]
    temporal_contract_ids: Tuple[str, ...]
    task_trace_report_ids: Tuple[str, ...]
    public_sample_ids: Tuple[str, ...]
    public_execution_chain_ids: Tuple[str, ...]
    internal_validation_chain_ids: Tuple[str, ...]
    reference_relation_ids: Tuple[str, ...]
    shared_reuse_ids: Tuple[str, ...]
    bridge_dependency_ids: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    public_mainline_ready: bool
    compare_ready: bool
    archive_ready: bool
    trace_ready: bool
    temporal_reference_aligned: bool
    task_traceability_ready: bool
    freeze_ready: bool
    blocking_reasons: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsFormatRoute:
    route_id: str
    route_kind: str
    owner_id: str
    display_name: str
    workflow_id: str
    input_formats: Tuple[str, ...]
    output_formats: Tuple[str, ...]
    boundary_version_declaration: str
    boundary_unit_declaration: str
    boundary_encoding_declaration: str
    boundary_precision_declaration: str
    integration_targets: Tuple[str, ...]
    compare_anchor: str
    baseline_reference: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsTaskTraceReport:
    task_sheet_id: str
    display_name: str
    workflow_id: str
    scenario: str
    source_crs_id: str
    target_crs_id: str
    source_temporal_frame_id: str
    target_temporal_frame_id: str
    target_template_id: str
    dem_cache_id: str
    metadata_field_count: int
    diagnostic_count: int
    version_trace_count: int
    diagnostic_tags: Tuple[str, ...]
    version_tags: Tuple[str, ...]
    baseline_reference: str
    latest_version_tag: str
    latest_evidence_asset: str
    latest_recorded_at: str
    declared_input_format: str
    source_reference_epoch: str
    target_reference_epoch: str
    temporal_reference_policy: str
    format_version_declaration: str
    unit_declaration: str
    encoding_declaration: str
    precision_declaration: str
    compare_anchor: str
    archive_scope: str
    trace_anchor: str
    integration_targets: Tuple[str, ...]
    temporal_reference_aligned: bool
    traceable: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsTemporalReferenceContract:
    contract_id: str
    contract_kind: str
    owner_kind: str
    owner_id: str
    workflow_id: str
    scenario: str
    source_crs_id: Optional[str]
    target_crs_id: str
    source_temporal_frame_id: Optional[str]
    target_temporal_frame_id: str
    source_reference_epoch: Optional[float]
    target_reference_epoch: float
    temporal_reference_policy: str
    linked_template_id: str
    linked_dem_cache_id: str
    evidence_asset: str
    compare_anchor: str
    archive_scope: str
    trace_anchor: str
    integration_targets: Tuple[str, ...]
    alignment_status: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsExecutionChain:
    chain_id: str
    display_name: str
    capability_id: str
    chain_kind: str
    owner_kind: str
    owner_id: str
    workflow_id: str
    source_crs_id: str
    target_crs_id: str
    compare_anchor: str
    trace_anchor: str
    baseline_reference: str
    evidence_assets: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    shared_reuse_ids: Tuple[str, ...]
    bridge_dependencies: Tuple[str, ...]
    current_commitment: CrsCommitment
    target_commitment: CrsCommitment
    promotion_stage: CrsFoundationStage
    step_count: int
    compare_ready: bool
    archive_ready: bool
    trace_ready: bool
    public_mainline_ready: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsBridgePlan:
    bridge_id: str
    bridge_scope: str
    allowed_stage: CrsFoundationStage
    replacement_plan: str
    exit_condition: str
    validation_reference: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsPromotionPlan:
    promotion_id: str
    capability_id: str
    current_commitment: CrsCommitment
    target_commitment: CrsCommitment
    promotion_stage: CrsFoundationStage
    required_gate_ids: Tuple[str, ...]
    evidence_assets: Tuple[str, ...]
    exit_condition: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsReferenceRelation:
    relation_id: str
    workflow_id: str
    subject_id: str
    reference_profile: str
    relation_kind: str
    requirement_note: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsPromotionReadiness:
    promotion_id: str
    capability_id: str
    display_name: str
    current_commitment: CrsCommitment
    target_commitment: CrsCommitment
    promotion_stage: CrsFoundationStage
    required_gate_ids: Tuple[str, ...]
    passed_gate_ids: Tuple[str, ...]
    missing_gate_ids: Tuple[str, ...]
    evidence_assets: Tuple[str, ...]
    bridge_dependency_ids: Tuple[str, ...]
    chain_ids: Tuple[str, ...]
    stage_requirement_satisfied: bool
    all_chains_compare_ready: bool
    all_chains_archive_ready: bool
    all_chains_trace_ready: bool
    ready_for_promotion: bool
    blocking_reasons: Tuple[str, ...]
    next_action: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsFreezeReadinessReport:
    packet: str
    stage: CrsFoundationStage
    status: str
    public_capability_count: int
    internal_capability_count: int
    formal_object_count: int
    workflow_count: int
    stage_delivery_count: int
    public_sample_count: int
    bridge_plan_count: int
    promotion_plan_count: int
    compare_ready_asset_count: int
    archive_ready_asset_count: int
    traceable_task_sheet_count: int
    workflow_bundle_count: int
    covered_core_formats: Tuple[str, ...]
    missing_core_formats: Tuple[str, ...]
    missing_required_objects: Tuple[str, ...]
    all_acceptance_passed: bool
    all_core_formats_covered: bool
    all_view_modes_covered: bool
    blocking_reasons: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsEllipsoid:
    crs_id: str
    datum_id: str
    ellipsoid_id: str
    semi_major_axis_m: float
    inverse_flattening: float

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsGeodesicInverseResult:
    crs_id: str
    ellipsoid_id: str
    distance_m: float
    forward_azimuth_deg: float
    reverse_azimuth_deg: float
    iteration_count: int
    converged: bool
    residual: float
    diagnostic_tag: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsGeodesicForwardResult:
    crs_id: str
    ellipsoid_id: str
    end_latitude_deg: float
    end_longitude_deg: float
    end_azimuth_deg: float
    iteration_count: int
    converged: bool
    residual: float
    diagnostic_tag: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsCartesianPoint:
    x_m: float
    y_m: float
    z_m: float

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsSevenParameterTransform:
    transform_id: str
    translation_x_m: float
    translation_y_m: float
    translation_z_m: float
    rotation_x_arcsec: float
    rotation_y_arcsec: float
    rotation_z_arcsec: float
    scale_ppm: float
    diagnostic_tag: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsSevenParameterResult:
    transform_id: str
    output_point: CrsCartesianPoint
    scale_factor: float
    diagnostic_tag: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsGridCorrectionOffset:
    offset_x_m: float
    offset_y_m: float
    offset_z_m: float

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsGridCorrectionGrid:
    grid_id: str
    source_crs_id: str
    target_crs_id: str
    interpolation_method: str
    evidence_asset: str
    diagnostic_tag: str
    origin_x_m: float
    origin_y_m: float
    spacing_x_m: float
    spacing_y_m: float
    column_count: int
    row_count: int
    offsets: Tuple[CrsGridCorrectionOffset, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsGridCorrectionResult:
    grid_id: str
    input_point: CrsCartesianPoint
    output_point: CrsCartesianPoint
    offset_x_m: float
    offset_y_m: float
    offset_z_m: float
    normalized_column: float
    normalized_row: float
    cell_column: int
    cell_row: int
    interpolation_method: str
    diagnostic_tag: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsProjectionTrace:
    source_crs_id: str
    target_crs_id: str
    workflow_id: str
    task_sheet_id: Optional[str]
    baseline_group: str
    source_pipeline: str
    target_pipeline: str
    evidence_asset: str
    diagnostic_tag: str
    step_count: int
    uses_geodesic: bool
    uses_seven_parameter: bool
    uses_grid_correction: bool
    uses_projection: bool
    public_mainline_ready: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsRegistryEntry:
    crs_id: str
    display_name: str
    authority: str
    datum_id: str
    coordinate_kind: str
    coordinate_system: str
    projection_pipeline: str
    unit_name: str
    area_of_use: str
    temporal_frame_id: str
    vertical_reference_id: str
    asset_path: str
    comparison_group: str
    srid: int
    axis_count: int
    commitment: CrsCommitment
    reference_epoch: float
    measurement_accuracy_m: float
    supports_geodesic_mainline: bool
    supports_seven_parameter_chain: bool
    supports_grid_correction_chain: bool
    supports_projection_pipeline_eval: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsRegistryDiff:
    left_crs_id: str
    right_crs_id: str
    same_datum: bool
    same_temporal_frame: bool
    same_coordinate_kind: bool
    same_unit: bool
    same_axis_count: bool
    accuracy_gap_m: float
    epoch_gap_years: float
    compatibility_score: float
    compare_basis: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsSurveyAreaTemplate:
    template_id: str
    display_name: str
    scenario: str
    workflow_id: str
    default_horizontal_crs_id: str
    default_vertical_reference_id: str
    default_temporal_frame_id: str
    temporal_reference_policy: str
    asset_path: str
    integration_targets: Tuple[str, ...]
    input_formats: Tuple[str, ...]
    output_formats: Tuple[str, ...]
    dem_cache_id: str
    guidance_note: str
    boundary_version_declaration: str
    boundary_unit_declaration: str
    boundary_encoding_declaration: str
    boundary_precision_declaration: str
    commitment: CrsCommitment
    default_reference_epoch: float
    nominal_map_scale: float
    nominal_resolution_m: float
    max_ground_control_error_m: float

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsDemLayerLevel:
    level_index: int
    cell_size_m: float
    tile_size: int
    resample_kernel: str
    storage_tier: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsDemLayerCache:
    cache_id: str
    display_name: str
    owning_template_id: str
    crs_id: str
    asset_path: str
    consumers: Tuple[str, ...]
    storage_policy: str
    commitment: CrsCommitment
    min_elevation_m: float
    max_elevation_m: float
    levels: Tuple[CrsDemLayerLevel, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsRemoteSensingMetadataField:
    key: str
    value: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsRemoteSensingDiagnostic:
    code: str
    severity: str
    message: str
    diagnostic_tag: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsRemoteSensingVersionTrace:
    version_tag: str
    change_note: str
    evidence_asset: str
    recorded_at: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class CrsRemoteSensingTaskSheet:
    task_sheet_id: str
    display_name: str
    scenario: str
    workflow_id: str
    source_crs_id: str
    target_crs_id: str
    source_formats: Tuple[str, ...]
    target_products: Tuple[str, ...]
    asset_path: str
    dem_cache_id: str
    commitment: CrsCommitment
    target_gsd_m: float
    metadata_fields: Tuple[CrsRemoteSensingMetadataField, ...]
    diagnostics: Tuple[CrsRemoteSensingDiagnostic, ...]
    version_traces: Tuple[CrsRemoteSensingVersionTrace, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


_HALA_OK = 0
_HALA_ERR_CONVERGENCE = -7
_HALA_ERR_INVALID_ARG = -8
_CRS_ID_CAP = 128
_CRS_LIST_CAP = 1024
_CRS_STATUS_CAP = 32
_CRS_FORMAT_BUFFER_CAP = 8192
_CRS_GEODESIC_TOL = 1.0e-12
_CRS_GEODESIC_MAX_ITER = 200
_CRS_GRID_TOL = 1.0e-12
_NATIVE_CRS_STAGE_MAP = {
    0: CrsFoundationStage.FOUNDATION_FROZEN,
    1: CrsFoundationStage.FIRST_USABLE,
    2: CrsFoundationStage.CROSS_MODULE,
    3: CrsFoundationStage.PERFORMANCE_CLOSURE,
    4: CrsFoundationStage.INDUSTRY_TEMPLATE,
    5: CrsFoundationStage.LONG_TERM_EVOLUTION,
}
_NATIVE_CRS_STAGE_CODE_MAP = {stage: code for code, stage in _NATIVE_CRS_STAGE_MAP.items()}
_NATIVE_CRS_COMMITMENT_MAP = {
    0: CrsCommitment.PUBLIC_MAINLINE,
    1: CrsCommitment.INTERNAL_VALIDATION,
}
_NATIVE_CRS_COMMITMENT_CODE_MAP = {
    CrsCommitment.PUBLIC_MAINLINE: 0,
    CrsCommitment.INTERNAL_VALIDATION: 1,
}
_NATIVE_CRS_OBJECT_TYPE_MAP = {
    0: CrsObjectType.CRS_REGISTRY,
    1: CrsObjectType.SURVEY_AREA_TEMPLATE,
    2: CrsObjectType.REMOTE_SENSING_TASK_SHEET,
    3: CrsObjectType.DEM_LAYER_CACHE,
}
_NATIVE_CRS_OBJECT_TYPE_CODE_MAP = {
    CrsObjectType.CRS_REGISTRY: 0,
    CrsObjectType.SURVEY_AREA_TEMPLATE: 1,
    CrsObjectType.REMOTE_SENSING_TASK_SHEET: 2,
    CrsObjectType.DEM_LAYER_CACHE: 3,
}
_NATIVE_CRS_GATE_DIMENSION_MAP = {
    0: "surveying_precision",
    1: "spatial_correctness",
    2: "imagery_throughput_memory",
    3: "diagnostic_completeness",
}
_CRS_FROZEN_ELLIPSOIDS = {
    "CGCS2000": {
        "ellipsoid_id": "GRS80_CGCS2000",
        "semi_major_axis_m": 6378137.0,
        "inverse_flattening": 298.257222101,
    },
    "WGS84": {
        "ellipsoid_id": "WGS84",
        "semi_major_axis_m": 6378137.0,
        "inverse_flattening": 298.257223563,
    },
}
_CRS_FROZEN_GRID_CORRECTION_PROBE = CrsGridCorrectionGrid(
    grid_id="grid_correction_internal_validation_probe",
    source_crs_id="EPSG:4326",
    target_crs_id="HALA:CGCS2000_GK_CM114E",
    interpolation_method="bilinear",
    evidence_asset="acceptance_samples/grid_correction_comparison_pack",
    diagnostic_tag="crs.pipeline.grid_correction",
    origin_x_m=500000.0,
    origin_y_m=4200000.0,
    spacing_x_m=1000.0,
    spacing_y_m=1000.0,
    column_count=3,
    row_count=3,
    offsets=(
        CrsGridCorrectionOffset(0.10, -0.05, 0.30),
        CrsGridCorrectionOffset(0.20, 0.00, 0.40),
        CrsGridCorrectionOffset(0.30, 0.05, 0.50),
        CrsGridCorrectionOffset(0.15, 0.00, 0.35),
        CrsGridCorrectionOffset(0.25, 0.05, 0.45),
        CrsGridCorrectionOffset(0.35, 0.10, 0.55),
        CrsGridCorrectionOffset(0.20, 0.05, 0.40),
        CrsGridCorrectionOffset(0.30, 0.10, 0.50),
        CrsGridCorrectionOffset(0.40, 0.15, 0.60),
    ),
)
_CRS_FROZEN_GRID_CORRECTIONS = {
    _CRS_FROZEN_GRID_CORRECTION_PROBE.grid_id: _CRS_FROZEN_GRID_CORRECTION_PROBE,
}


class _NativeCrsEllipsoid(ctypes.Structure):
    _fields_ = [
        ("crs_id", ctypes.c_char_p),
        ("datum_id", ctypes.c_char_p),
        ("ellipsoid_id", ctypes.c_char_p),
        ("semi_major_axis_m", ctypes.c_double),
        ("inverse_flattening", ctypes.c_double),
    ]


class _NativeCrsGeodesicInverseResult(ctypes.Structure):
    _fields_ = [
        ("crs_id", ctypes.c_char_p),
        ("ellipsoid_id", ctypes.c_char_p),
        ("distance_m", ctypes.c_double),
        ("forward_azimuth_deg", ctypes.c_double),
        ("reverse_azimuth_deg", ctypes.c_double),
        ("iteration_count", ctypes.c_int32),
        ("converged", ctypes.c_int32),
        ("residual", ctypes.c_double),
        ("diagnostic_tag", ctypes.c_char_p),
    ]


class _NativeCrsGeodesicForwardResult(ctypes.Structure):
    _fields_ = [
        ("crs_id", ctypes.c_char_p),
        ("ellipsoid_id", ctypes.c_char_p),
        ("end_latitude_deg", ctypes.c_double),
        ("end_longitude_deg", ctypes.c_double),
        ("end_azimuth_deg", ctypes.c_double),
        ("iteration_count", ctypes.c_int32),
        ("converged", ctypes.c_int32),
        ("residual", ctypes.c_double),
        ("diagnostic_tag", ctypes.c_char_p),
    ]


class _NativeCrsCartesianPoint(ctypes.Structure):
    _fields_ = [
        ("x_m", ctypes.c_double),
        ("y_m", ctypes.c_double),
        ("z_m", ctypes.c_double),
    ]


class _NativeCrsSevenParameter(ctypes.Structure):
    _fields_ = [
        ("transform_id", ctypes.c_char_p),
        ("translation_x_m", ctypes.c_double),
        ("translation_y_m", ctypes.c_double),
        ("translation_z_m", ctypes.c_double),
        ("rotation_x_arcsec", ctypes.c_double),
        ("rotation_y_arcsec", ctypes.c_double),
        ("rotation_z_arcsec", ctypes.c_double),
        ("scale_ppm", ctypes.c_double),
        ("diagnostic_tag", ctypes.c_char_p),
    ]


class _NativeCrsSevenParameterResult(ctypes.Structure):
    _fields_ = [
        ("transform_id", ctypes.c_char_p),
        ("output_point", _NativeCrsCartesianPoint),
        ("scale_factor", ctypes.c_double),
        ("diagnostic_tag", ctypes.c_char_p),
    ]


class _NativeCrsGridCorrectionOffset(ctypes.Structure):
    _fields_ = [
        ("offset_x_m", ctypes.c_double),
        ("offset_y_m", ctypes.c_double),
        ("offset_z_m", ctypes.c_double),
    ]


class _NativeCrsGridCorrectionGrid(ctypes.Structure):
    _fields_ = [
        ("grid_id", ctypes.c_char_p),
        ("source_crs_id", ctypes.c_char_p),
        ("target_crs_id", ctypes.c_char_p),
        ("interpolation_method", ctypes.c_char_p),
        ("evidence_asset", ctypes.c_char_p),
        ("diagnostic_tag", ctypes.c_char_p),
        ("origin_x_m", ctypes.c_double),
        ("origin_y_m", ctypes.c_double),
        ("spacing_x_m", ctypes.c_double),
        ("spacing_y_m", ctypes.c_double),
        ("column_count", ctypes.c_int32),
        ("row_count", ctypes.c_int32),
        ("offset_count", ctypes.c_int32),
        ("offsets", ctypes.POINTER(_NativeCrsGridCorrectionOffset)),
    ]


class _NativeCrsGridCorrectionResult(ctypes.Structure):
    _fields_ = [
        ("grid_id", ctypes.c_char_p),
        ("input_point", _NativeCrsCartesianPoint),
        ("output_point", _NativeCrsCartesianPoint),
        ("offset_x_m", ctypes.c_double),
        ("offset_y_m", ctypes.c_double),
        ("offset_z_m", ctypes.c_double),
        ("normalized_column", ctypes.c_double),
        ("normalized_row", ctypes.c_double),
        ("cell_column", ctypes.c_int32),
        ("cell_row", ctypes.c_int32),
        ("interpolation_method", ctypes.c_char_p),
        ("diagnostic_tag", ctypes.c_char_p),
    ]


class _NativeCrsProjectionTrace(ctypes.Structure):
    _fields_ = [
        ("source_crs_id", ctypes.c_char_p),
        ("target_crs_id", ctypes.c_char_p),
        ("workflow_id", ctypes.c_char_p),
        ("task_sheet_id", ctypes.c_char_p),
        ("baseline_group", ctypes.c_char_p),
        ("source_pipeline", ctypes.c_char_p),
        ("target_pipeline", ctypes.c_char_p),
        ("evidence_asset", ctypes.c_char_p),
        ("diagnostic_tag", ctypes.c_char_p),
        ("step_count", ctypes.c_int32),
        ("uses_geodesic", ctypes.c_int32),
        ("uses_seven_parameter", ctypes.c_int32),
        ("uses_grid_correction", ctypes.c_int32),
        ("uses_projection", ctypes.c_int32),
        ("public_mainline_ready", ctypes.c_int32),
    ]


class _NativeCrsRegistryEntry(ctypes.Structure):
    _fields_ = [
        ("crs_id", ctypes.c_char_p),
        ("display_name", ctypes.c_char_p),
        ("authority", ctypes.c_char_p),
        ("datum_id", ctypes.c_char_p),
        ("coordinate_kind", ctypes.c_char_p),
        ("coordinate_system", ctypes.c_char_p),
        ("projection_pipeline", ctypes.c_char_p),
        ("unit_name", ctypes.c_char_p),
        ("area_of_use", ctypes.c_char_p),
        ("temporal_frame_id", ctypes.c_char_p),
        ("vertical_reference_id", ctypes.c_char_p),
        ("asset_path", ctypes.c_char_p),
        ("comparison_group", ctypes.c_char_p),
        ("srid", ctypes.c_int32),
        ("axis_count", ctypes.c_int32),
        ("commitment", ctypes.c_int32),
        ("reference_epoch", ctypes.c_double),
        ("measurement_accuracy_m", ctypes.c_double),
        ("supports_geodesic_mainline", ctypes.c_int32),
        ("supports_seven_parameter_chain", ctypes.c_int32),
        ("supports_grid_correction_chain", ctypes.c_int32),
        ("supports_projection_pipeline_eval", ctypes.c_int32),
    ]


class _NativeCrsRegistryDiff(ctypes.Structure):
    _fields_ = [
        ("left_crs_id", ctypes.c_char_p),
        ("right_crs_id", ctypes.c_char_p),
        ("same_datum", ctypes.c_int32),
        ("same_temporal_frame", ctypes.c_int32),
        ("same_coordinate_kind", ctypes.c_int32),
        ("same_unit", ctypes.c_int32),
        ("same_axis_count", ctypes.c_int32),
        ("accuracy_gap_m", ctypes.c_double),
        ("epoch_gap_years", ctypes.c_double),
        ("compatibility_score", ctypes.c_double),
        ("compare_basis", ctypes.c_char_p),
    ]


class _NativeCrsSurveyAreaTemplate(ctypes.Structure):
    _fields_ = [
        ("template_id", ctypes.c_char_p),
        ("display_name", ctypes.c_char_p),
        ("scenario", ctypes.c_char_p),
        ("workflow_id", ctypes.c_char_p),
        ("default_horizontal_crs_id", ctypes.c_char_p),
        ("default_vertical_reference_id", ctypes.c_char_p),
        ("default_temporal_frame_id", ctypes.c_char_p),
        ("temporal_reference_policy", ctypes.c_char_p),
        ("asset_path", ctypes.c_char_p),
        ("integration_targets", ctypes.c_char_p),
        ("input_formats", ctypes.c_char_p),
        ("output_formats", ctypes.c_char_p),
        ("dem_cache_id", ctypes.c_char_p),
        ("guidance_note", ctypes.c_char_p),
        ("boundary_version_declaration", ctypes.c_char_p),
        ("boundary_unit_declaration", ctypes.c_char_p),
        ("boundary_encoding_declaration", ctypes.c_char_p),
        ("boundary_precision_declaration", ctypes.c_char_p),
        ("commitment", ctypes.c_int32),
        ("default_reference_epoch", ctypes.c_double),
        ("nominal_map_scale", ctypes.c_double),
        ("nominal_resolution_m", ctypes.c_double),
        ("max_ground_control_error_m", ctypes.c_double),
    ]


class _NativeCrsDemLayerLevel(ctypes.Structure):
    _fields_ = [
        ("level_index", ctypes.c_int32),
        ("cell_size_m", ctypes.c_double),
        ("tile_size", ctypes.c_int32),
        ("resample_kernel", ctypes.c_char_p),
        ("storage_tier", ctypes.c_char_p),
    ]


class _NativeCrsDemLayerCache(ctypes.Structure):
    _fields_ = [
        ("cache_id", ctypes.c_char_p),
        ("display_name", ctypes.c_char_p),
        ("owning_template_id", ctypes.c_char_p),
        ("crs_id", ctypes.c_char_p),
        ("asset_path", ctypes.c_char_p),
        ("consumers", ctypes.c_char_p),
        ("storage_policy", ctypes.c_char_p),
        ("levels", ctypes.POINTER(_NativeCrsDemLayerLevel)),
        ("level_count", ctypes.c_int32),
        ("schema_version", ctypes.c_int32),
        ("commitment", ctypes.c_int32),
        ("min_elevation_m", ctypes.c_double),
        ("max_elevation_m", ctypes.c_double),
    ]


class _NativeCrsRemoteSensingMetadataField(ctypes.Structure):
    _fields_ = [
        ("key", ctypes.c_char_p),
        ("value", ctypes.c_char_p),
    ]


class _NativeCrsRemoteSensingDiagnostic(ctypes.Structure):
    _fields_ = [
        ("code", ctypes.c_char_p),
        ("severity", ctypes.c_char_p),
        ("message", ctypes.c_char_p),
        ("diagnostic_tag", ctypes.c_char_p),
    ]


class _NativeCrsRemoteSensingVersionTrace(ctypes.Structure):
    _fields_ = [
        ("version_tag", ctypes.c_char_p),
        ("change_note", ctypes.c_char_p),
        ("evidence_asset", ctypes.c_char_p),
        ("recorded_at", ctypes.c_char_p),
    ]


class _NativeCrsRemoteTaskSheet(ctypes.Structure):
    _fields_ = [
        ("task_sheet_id", ctypes.c_char_p),
        ("display_name", ctypes.c_char_p),
        ("scenario", ctypes.c_char_p),
        ("workflow_id", ctypes.c_char_p),
        ("source_crs_id", ctypes.c_char_p),
        ("target_crs_id", ctypes.c_char_p),
        ("source_formats", ctypes.c_char_p),
        ("target_products", ctypes.c_char_p),
        ("asset_path", ctypes.c_char_p),
        ("dem_cache_id", ctypes.c_char_p),
        ("metadata_fields", ctypes.POINTER(_NativeCrsRemoteSensingMetadataField)),
        ("metadata_field_count", ctypes.c_int32),
        ("diagnostics", ctypes.POINTER(_NativeCrsRemoteSensingDiagnostic)),
        ("diagnostic_count", ctypes.c_int32),
        ("version_traces", ctypes.POINTER(_NativeCrsRemoteSensingVersionTrace)),
        ("version_trace_count", ctypes.c_int32),
        ("schema_version", ctypes.c_int32),
        ("commitment", ctypes.c_int32),
        ("target_gsd_m", ctypes.c_double),
    ]


class _NativeCrsArchiveRecord(ctypes.Structure):
    _fields_ = [
        ("object_type", ctypes.c_int32),
        ("object_id", ctypes.c_char_p),
        ("display_name", ctypes.c_char_p),
        ("workflow_id", ctypes.c_char_p),
        ("asset_path", ctypes.c_char_p),
        ("version_tag", ctypes.c_char_p),
        ("commitment", ctypes.c_int32),
        ("integration_targets", ctypes.c_char_p),
        ("compare_anchor", ctypes.c_char_p),
        ("archive_scope", ctypes.c_char_p),
        ("trace_anchor", ctypes.c_char_p),
    ]


class _NativeCrsAssetSnapshotPayload(ctypes.Union):
    _fields_ = [
        ("registry_entry", _NativeCrsRegistryEntry),
        ("survey_area_template", _NativeCrsSurveyAreaTemplate),
        ("remote_task_sheet", _NativeCrsRemoteTaskSheet),
        ("dem_layer_cache", _NativeCrsDemLayerCache),
    ]


class _NativeCrsAssetSnapshot(ctypes.Structure):
    _fields_ = [
        ("object_type", ctypes.c_int32),
        ("object_id", ctypes.c_char_p),
        ("asset_path", ctypes.c_char_p),
        ("schema_version", ctypes.c_int32),
        ("version_tag", ctypes.c_char_p),
        ("payload", _NativeCrsAssetSnapshotPayload),
    ]


class _NativeCrsWorkspaceAsset(ctypes.Structure):
    _fields_ = [
        ("object_type", ctypes.c_int32),
        ("object_id", ctypes.c_char_p),
        ("display_name", ctypes.c_char_p),
        ("asset_path", ctypes.c_char_p),
        ("commitment", ctypes.c_int32),
        ("reuse_workflows", ctypes.c_char_p),
        ("integration_targets", ctypes.c_char_p),
        ("compare_anchor", ctypes.c_char_p),
        ("archive_scope", ctypes.c_char_p),
        ("trace_anchor", ctypes.c_char_p),
    ]


class _NativeCrsWorkspaceEntry(ctypes.Structure):
    _fields_ = [
        ("entry_id", ctypes.c_char_p),
        ("display_name", ctypes.c_char_p),
        ("focus_workflows", ctypes.c_char * _CRS_LIST_CAP),
        ("view_modes", ctypes.c_char * _CRS_LIST_CAP),
        ("compare_ready_assets", ctypes.c_char * _CRS_LIST_CAP),
        ("archive_ready_assets", ctypes.c_char * _CRS_LIST_CAP),
        ("formal_asset_manifest", ctypes.c_char * _CRS_LIST_CAP),
        ("formal_asset_manifest_keys", ctypes.c_char * _CRS_LIST_CAP),
        ("acceptance_report_source", ctypes.c_char_p),
        ("workspace_asset_count", ctypes.c_int32),
        ("compare_ready_asset_count", ctypes.c_int32),
        ("archive_ready_asset_count", ctypes.c_int32),
        ("trace_ready_asset_count", ctypes.c_int32),
        ("all_workspace_assets_compare_ready", ctypes.c_int32),
        ("all_workspace_assets_archive_ready", ctypes.c_int32),
        ("all_task_sheets_trace_ready", ctypes.c_int32),
    ]


class _NativeCrsWorkflowAssetBundle(ctypes.Structure):
    _fields_ = [
        ("workflow_id", ctypes.c_char_p),
        ("display_name", ctypes.c_char_p),
        ("required_objects", ctypes.c_char * _CRS_LIST_CAP),
        ("output_objects", ctypes.c_char * _CRS_LIST_CAP),
        ("asset_ids", ctypes.c_char * _CRS_LIST_CAP),
        ("compare_ready_asset_ids", ctypes.c_char * _CRS_LIST_CAP),
        ("archive_ready_asset_ids", ctypes.c_char * _CRS_LIST_CAP),
        ("trace_ready_asset_ids", ctypes.c_char * _CRS_LIST_CAP),
        ("integration_targets", ctypes.c_char * _CRS_LIST_CAP),
        ("missing_required_objects", ctypes.c_char * _CRS_LIST_CAP),
        ("public_mainline_ready", ctypes.c_int32),
    ]


class _NativeCrsWorkflowFreezeRecord(ctypes.Structure):
    _fields_ = [
        ("workflow_id", ctypes.c_char_p),
        ("display_name", ctypes.c_char_p),
        ("required_objects", ctypes.c_char * _CRS_LIST_CAP),
        ("output_objects", ctypes.c_char * _CRS_LIST_CAP),
        ("workspace_asset_keys", ctypes.c_char * _CRS_LIST_CAP),
        ("compare_ready_asset_keys", ctypes.c_char * _CRS_LIST_CAP),
        ("archive_ready_asset_keys", ctypes.c_char * _CRS_LIST_CAP),
        ("trace_ready_asset_keys", ctypes.c_char * _CRS_LIST_CAP),
        ("format_route_ids", ctypes.c_char * _CRS_LIST_CAP),
        ("temporal_contract_ids", ctypes.c_char * _CRS_LIST_CAP),
        ("task_trace_report_ids", ctypes.c_char * _CRS_LIST_CAP),
        ("public_sample_ids", ctypes.c_char * _CRS_LIST_CAP),
        ("public_execution_chain_ids", ctypes.c_char * _CRS_LIST_CAP),
        ("internal_validation_chain_ids", ctypes.c_char * _CRS_LIST_CAP),
        ("reference_relation_ids", ctypes.c_char * _CRS_LIST_CAP),
        ("shared_reuse_ids", ctypes.c_char * _CRS_LIST_CAP),
        ("bridge_dependency_ids", ctypes.c_char * _CRS_LIST_CAP),
        ("integration_targets", ctypes.c_char * _CRS_LIST_CAP),
        ("public_mainline_ready", ctypes.c_int32),
        ("compare_ready", ctypes.c_int32),
        ("archive_ready", ctypes.c_int32),
        ("trace_ready", ctypes.c_int32),
        ("temporal_reference_aligned", ctypes.c_int32),
        ("task_traceability_ready", ctypes.c_int32),
        ("freeze_ready", ctypes.c_int32),
        ("blocking_reasons", ctypes.c_char * _CRS_LIST_CAP),
    ]


class _NativeCrsMetricObservation(ctypes.Structure):
    _fields_ = [
        ("metric_id", ctypes.c_char_p),
        ("value", ctypes.c_double),
    ]


class _NativeCrsGateEvaluation(ctypes.Structure):
    _fields_ = [
        ("gate_id", ctypes.c_char_p),
        ("dimension", ctypes.c_int32),
        ("metric_id", ctypes.c_char_p),
        ("comparator", ctypes.c_char_p),
        ("threshold", ctypes.c_double),
        ("observed_value", ctypes.c_double),
        ("unit", ctypes.c_char_p),
        ("passed", ctypes.c_int32),
        ("evidence_assets", ctypes.c_char_p),
        ("diagnostic_tag", ctypes.c_char_p),
    ]


class _NativeCrsBridgePlan(ctypes.Structure):
    _fields_ = [
        ("bridge_id", ctypes.c_char_p),
        ("bridge_scope", ctypes.c_char_p),
        ("allowed_stage", ctypes.c_int32),
        ("replacement_plan", ctypes.c_char_p),
        ("exit_condition", ctypes.c_char_p),
        ("validation_reference", ctypes.c_char_p),
    ]


class _NativeCrsPromotionPlan(ctypes.Structure):
    _fields_ = [
        ("promotion_id", ctypes.c_char_p),
        ("capability_id", ctypes.c_char_p),
        ("current_commitment", ctypes.c_int32),
        ("target_commitment", ctypes.c_int32),
        ("promotion_stage", ctypes.c_int32),
        ("required_gates", ctypes.c_char_p),
        ("evidence_assets", ctypes.c_char_p),
        ("exit_condition", ctypes.c_char_p),
    ]


class _NativeCrsReferenceRelation(ctypes.Structure):
    _fields_ = [
        ("relation_id", ctypes.c_char_p),
        ("workflow_id", ctypes.c_char_p),
        ("subject_id", ctypes.c_char_p),
        ("reference_profile", ctypes.c_char_p),
        ("relation_kind", ctypes.c_char_p),
        ("requirement_note", ctypes.c_char_p),
    ]


class _NativeCrsAcceptanceReport(ctypes.Structure):
    _fields_ = [
        ("packet_id", ctypes.c_char_p),
        ("stage", ctypes.c_int32),
        ("gate_count", ctypes.c_int32),
        ("passed_gate_count", ctypes.c_int32),
        ("failed_gate_count", ctypes.c_int32),
        ("pass_ratio", ctypes.c_double),
        ("all_passed", ctypes.c_int32),
    ]


class _NativeCrsFreezeSummary(ctypes.Structure):
    _fields_ = [
        ("packet_id", ctypes.c_char_p),
        ("stage", ctypes.c_int32),
        ("public_capability_count", ctypes.c_int32),
        ("internal_capability_count", ctypes.c_int32),
        ("compare_ready_asset_count", ctypes.c_int32),
        ("archive_ready_asset_count", ctypes.c_int32),
        ("traceable_task_sheet_count", ctypes.c_int32),
        ("formal_object_count", ctypes.c_int32),
        ("workflow_count", ctypes.c_int32),
        ("stage_delivery_count", ctypes.c_int32),
        ("public_sample_count", ctypes.c_int32),
        ("bridge_plan_count", ctypes.c_int32),
        ("promotion_plan_count", ctypes.c_int32),
        ("all_acceptance_passed", ctypes.c_int32),
        ("all_core_formats_covered", ctypes.c_int32),
    ]


class _NativeCrsWorkspaceCoverage(ctypes.Structure):
    _fields_ = [
        ("entry_id", ctypes.c_char_p),
        ("workspace_asset_count", ctypes.c_int32),
        ("compare_ready_asset_count", ctypes.c_int32),
        ("archive_ready_asset_count", ctypes.c_int32),
        ("trace_ready_asset_count", ctypes.c_int32),
        ("all_workspace_assets_compare_ready", ctypes.c_int32),
        ("all_workspace_assets_archive_ready", ctypes.c_int32),
        ("all_task_sheets_trace_ready", ctypes.c_int32),
    ]


class _NativeCrsFormatRoute(ctypes.Structure):
    _fields_ = [
        ("route_id", ctypes.c_char * _CRS_ID_CAP),
        ("route_kind", ctypes.c_char_p),
        ("owner_id", ctypes.c_char_p),
        ("display_name", ctypes.c_char_p),
        ("workflow_id", ctypes.c_char_p),
        ("input_formats", ctypes.c_char_p),
        ("output_formats", ctypes.c_char_p),
        ("boundary_version_declaration", ctypes.c_char_p),
        ("boundary_unit_declaration", ctypes.c_char_p),
        ("boundary_encoding_declaration", ctypes.c_char_p),
        ("boundary_precision_declaration", ctypes.c_char_p),
        ("integration_targets", ctypes.c_char_p),
        ("compare_anchor", ctypes.c_char_p),
        ("baseline_reference", ctypes.c_char_p),
    ]


class _NativeCrsTaskTraceReport(ctypes.Structure):
    _fields_ = [
        ("task_sheet_id", ctypes.c_char_p),
        ("display_name", ctypes.c_char_p),
        ("workflow_id", ctypes.c_char_p),
        ("scenario", ctypes.c_char_p),
        ("source_crs_id", ctypes.c_char_p),
        ("target_crs_id", ctypes.c_char_p),
        ("source_temporal_frame_id", ctypes.c_char_p),
        ("target_temporal_frame_id", ctypes.c_char_p),
        ("target_template_id", ctypes.c_char_p),
        ("dem_cache_id", ctypes.c_char_p),
        ("metadata_field_count", ctypes.c_int32),
        ("diagnostic_count", ctypes.c_int32),
        ("version_trace_count", ctypes.c_int32),
        ("diagnostic_tags", ctypes.c_char * _CRS_LIST_CAP),
        ("version_tags", ctypes.c_char * _CRS_LIST_CAP),
        ("baseline_reference", ctypes.c_char_p),
        ("latest_version_tag", ctypes.c_char_p),
        ("latest_evidence_asset", ctypes.c_char_p),
        ("latest_recorded_at", ctypes.c_char_p),
        ("declared_input_format", ctypes.c_char_p),
        ("source_reference_epoch", ctypes.c_char_p),
        ("target_reference_epoch", ctypes.c_char_p),
        ("temporal_reference_policy", ctypes.c_char_p),
        ("format_version_declaration", ctypes.c_char_p),
        ("unit_declaration", ctypes.c_char_p),
        ("encoding_declaration", ctypes.c_char_p),
        ("precision_declaration", ctypes.c_char_p),
        ("compare_anchor", ctypes.c_char_p),
        ("archive_scope", ctypes.c_char_p),
        ("trace_anchor", ctypes.c_char_p),
        ("integration_targets", ctypes.c_char_p),
        ("temporal_reference_aligned", ctypes.c_int32),
        ("traceable", ctypes.c_int32),
    ]


class _NativeCrsTemporalReferenceContract(ctypes.Structure):
    _fields_ = [
        ("contract_id", ctypes.c_char_p),
        ("contract_kind", ctypes.c_char_p),
        ("owner_kind", ctypes.c_char_p),
        ("owner_id", ctypes.c_char_p),
        ("workflow_id", ctypes.c_char_p),
        ("scenario", ctypes.c_char_p),
        ("source_crs_id", ctypes.c_char_p),
        ("target_crs_id", ctypes.c_char_p),
        ("source_temporal_frame_id", ctypes.c_char_p),
        ("target_temporal_frame_id", ctypes.c_char_p),
        ("source_reference_epoch", ctypes.c_double),
        ("target_reference_epoch", ctypes.c_double),
        ("has_source_reference_epoch", ctypes.c_int32),
        ("temporal_reference_policy", ctypes.c_char_p),
        ("linked_template_id", ctypes.c_char_p),
        ("linked_dem_cache_id", ctypes.c_char_p),
        ("evidence_asset", ctypes.c_char_p),
        ("compare_anchor", ctypes.c_char_p),
        ("archive_scope", ctypes.c_char_p),
        ("trace_anchor", ctypes.c_char_p),
        ("integration_targets", ctypes.c_char_p),
        ("alignment_status", ctypes.c_char_p),
    ]


class _NativeCrsExecutionChain(ctypes.Structure):
    _fields_ = [
        ("chain_id", ctypes.c_char_p),
        ("display_name", ctypes.c_char_p),
        ("capability_id", ctypes.c_char_p),
        ("chain_kind", ctypes.c_char_p),
        ("owner_kind", ctypes.c_char_p),
        ("owner_id", ctypes.c_char_p),
        ("workflow_id", ctypes.c_char_p),
        ("source_crs_id", ctypes.c_char_p),
        ("target_crs_id", ctypes.c_char_p),
        ("compare_anchor", ctypes.c_char_p),
        ("trace_anchor", ctypes.c_char_p),
        ("baseline_reference", ctypes.c_char_p),
        ("evidence_assets", ctypes.c_char_p),
        ("diagnostic_tags", ctypes.c_char_p),
        ("shared_reuse_ids", ctypes.c_char_p),
        ("bridge_dependencies", ctypes.c_char_p),
        ("current_commitment", ctypes.c_int32),
        ("target_commitment", ctypes.c_int32),
        ("promotion_stage", ctypes.c_int32),
        ("step_count", ctypes.c_int32),
        ("compare_ready", ctypes.c_int32),
        ("archive_ready", ctypes.c_int32),
        ("trace_ready", ctypes.c_int32),
        ("public_mainline_ready", ctypes.c_int32),
    ]


class _NativeCrsPromotionReadiness(ctypes.Structure):
    _fields_ = [
        ("promotion_id", ctypes.c_char_p),
        ("capability_id", ctypes.c_char_p),
        ("display_name", ctypes.c_char_p),
        ("current_commitment", ctypes.c_int32),
        ("target_commitment", ctypes.c_int32),
        ("promotion_stage", ctypes.c_int32),
        ("required_gate_ids", ctypes.c_char * _CRS_LIST_CAP),
        ("passed_gate_ids", ctypes.c_char * _CRS_LIST_CAP),
        ("missing_gate_ids", ctypes.c_char * _CRS_LIST_CAP),
        ("evidence_assets", ctypes.c_char * _CRS_LIST_CAP),
        ("bridge_dependency_ids", ctypes.c_char * _CRS_LIST_CAP),
        ("chain_ids", ctypes.c_char * _CRS_LIST_CAP),
        ("stage_requirement_satisfied", ctypes.c_int32),
        ("all_chains_compare_ready", ctypes.c_int32),
        ("all_chains_archive_ready", ctypes.c_int32),
        ("all_chains_trace_ready", ctypes.c_int32),
        ("ready_for_promotion", ctypes.c_int32),
        ("blocking_reasons", ctypes.c_char * _CRS_LIST_CAP),
        ("next_action", ctypes.c_char * _CRS_LIST_CAP),
    ]


class _NativeCrsFreezeReadinessReport(ctypes.Structure):
    _fields_ = [
        ("packet_id", ctypes.c_char_p),
        ("stage", ctypes.c_int32),
        ("status", ctypes.c_char * _CRS_STATUS_CAP),
        ("public_capability_count", ctypes.c_int32),
        ("internal_capability_count", ctypes.c_int32),
        ("formal_object_count", ctypes.c_int32),
        ("workflow_count", ctypes.c_int32),
        ("stage_delivery_count", ctypes.c_int32),
        ("public_sample_count", ctypes.c_int32),
        ("bridge_plan_count", ctypes.c_int32),
        ("promotion_plan_count", ctypes.c_int32),
        ("compare_ready_asset_count", ctypes.c_int32),
        ("archive_ready_asset_count", ctypes.c_int32),
        ("traceable_task_sheet_count", ctypes.c_int32),
        ("workflow_bundle_count", ctypes.c_int32),
        ("covered_core_formats", ctypes.c_char * _CRS_LIST_CAP),
        ("missing_core_formats", ctypes.c_char * _CRS_LIST_CAP),
        ("missing_required_objects", ctypes.c_char * _CRS_LIST_CAP),
        ("all_acceptance_passed", ctypes.c_int32),
        ("all_core_formats_covered", ctypes.c_int32),
        ("all_view_modes_covered", ctypes.c_int32),
        ("blocking_reasons", ctypes.c_char * _CRS_LIST_CAP),
    ]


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
    manifest_path = _CRS_ASSET_MANIFEST.get(name)
    if manifest_path is not None:
        filename = Path(manifest_path).name
    else:
        filename = name if name.endswith(".json") else f"{name}.json"
    return _asset_dir() / filename


def _project_root() -> Path:
    return Path(__file__).resolve().parents[3]


@lru_cache(maxsize=None)
def _load_asset(name: str) -> Any:
    return json.loads(_asset_path(name).read_text(encoding="utf-8"))


def _lookup(items: Tuple[Dict[str, Any], ...], field_name: str, value: str) -> Optional[Dict[str, Any]]:
    for item in items:
        if item.get(field_name) == value:
            return item
    return None


def _lookup_record(items: Tuple[Any, ...], field_name: str, value: str) -> Optional[Any]:
    for item in items:
        if getattr(item, field_name) == value:
            return item
    return None


def _split_tokens(value: Optional[str]) -> Tuple[str, ...]:
    if not value:
        return ()
    return tuple(token for token in (item.strip() for item in value.split(";")) if token)


def _merge_tokens(*values: Tuple[str, ...]) -> Tuple[str, ...]:
    merged = []
    seen = set()
    for tokens in values:
        for token in tokens:
            if token not in seen:
                seen.add(token)
                merged.append(token)
    return tuple(merged)


def _format_token_string(values: Tuple[str, ...]) -> str:
    return ";".join(values)


def _format_bool_flag(value: bool) -> str:
    return "1" if value else "0"


def _format_key_value_lines(*pairs: Tuple[str, str]) -> str:
    return "\n".join(f"{key}={value}" for key, value in pairs) + "\n"


def _resolve_stage(value: str) -> CrsFoundationStage:
    if isinstance(value, CrsFoundationStage):
        return value
    if isinstance(value, Enum):
        return CrsFoundationStage(value.value)
    return CrsFoundationStage(value)


def _resolve_commitment(value: str) -> CrsCommitment:
    if isinstance(value, CrsCommitment):
        return value
    if isinstance(value, Enum):
        return CrsCommitment(value.value)
    return CrsCommitment(value)


def _resolve_object_type(value: str) -> CrsObjectType:
    if isinstance(value, CrsObjectType):
        return value
    if isinstance(value, Enum):
        return CrsObjectType(value.value)
    return CrsObjectType(value)


def _stage_is_at_least(current: CrsFoundationStage | str, required: CrsFoundationStage | str) -> bool:
    return _STAGE_ORDER[_resolve_stage(current)] >= _STAGE_ORDER[_resolve_stage(required)]


def _workspace_asset_key(object_type: CrsObjectType | str, object_id: str) -> str:
    return f"{_resolve_object_type(object_type).value}::{object_id}"


def _metadata_map(fields_: Tuple[Mapping[str, Any], ...]) -> Dict[str, str]:
    return {str(field["key"]): str(field["value"]) for field in fields_}


def _optional_text(value: Any) -> Optional[str]:
    if value is None:
        return None
    return str(value)


def _safe_float(value: Any) -> Optional[float]:
    try:
        return float(value)
    except (TypeError, ValueError):
        return None


def _native_text(value: Any) -> str:
    if value is None:
        return ""
    if isinstance(value, bytes):
        return value.decode("utf-8")
    return str(value)


def _normalize_longitude_deg(value: float) -> float:
    normalized = math.fmod(value, 360.0)
    if normalized <= -180.0:
        normalized += 360.0
    elif normalized > 180.0:
        normalized -= 360.0
    return 0.0 if abs(normalized) <= _CRS_GEODESIC_TOL else normalized


def _normalize_azimuth_deg(value: float) -> float:
    normalized = math.fmod(value, 360.0)
    if normalized < 0.0:
        normalized += 360.0
    if abs(normalized) <= _CRS_GEODESIC_TOL or abs(normalized - 360.0) <= _CRS_GEODESIC_TOL:
        return 0.0
    return normalized


def _normalize_delta_rad(value: float) -> float:
    normalized = math.fmod(value, 2.0 * math.pi)
    if normalized <= -math.pi:
        normalized += 2.0 * math.pi
    elif normalized > math.pi:
        normalized -= 2.0 * math.pi
    return 0.0 if abs(normalized) <= _CRS_GEODESIC_TOL else normalized


def _count_pipeline_steps(pipeline: str) -> int:
    return len(_split_tokens(pipeline))


def _projection_trace_diagnostic_tag(
    uses_geodesic: bool,
    uses_seven_parameter: bool,
    uses_grid_correction: bool,
    uses_projection: bool,
) -> str:
    if uses_grid_correction:
        return "crs.pipeline.grid_correction"
    if uses_seven_parameter:
        return "crs.pipeline.seven_parameter"
    if uses_geodesic and uses_projection:
        return "crs.pipeline.geodesic_projection"
    if uses_projection:
        return "crs.pipeline.projection_only"
    if uses_geodesic:
        return "crs.pipeline.geodesic_only"
    return "crs.pipeline.identity"


def _grid_offset_at(grid: CrsGridCorrectionGrid, row: int, column: int) -> CrsGridCorrectionOffset:
    return grid.offsets[row * grid.column_count + column]


def _native_configure_signature(lib: Any, name: str, argtypes: list[Any], restype: Any) -> None:
    fn = getattr(lib, name, None)
    if fn is None:
        return
    fn.argtypes = argtypes
    fn.restype = restype


def _native_stage(value: int) -> CrsFoundationStage:
    stage = _NATIVE_CRS_STAGE_MAP.get(int(value))
    if stage is None:
        raise ValueError(f"unsupported native CRS stage value {value}")
    return stage


def _native_commitment(value: int) -> CrsCommitment:
    commitment = _NATIVE_CRS_COMMITMENT_MAP.get(int(value))
    if commitment is None:
        raise ValueError(f"unsupported native CRS commitment value {value}")
    return commitment


def _native_commitment_code(value: CrsCommitment | str) -> int:
    commitment = _resolve_commitment(value)
    code = _NATIVE_CRS_COMMITMENT_CODE_MAP.get(commitment)
    if code is None:
        raise ValueError(f"unsupported CRS commitment {commitment}")
    return code


def _native_stage_code(value: CrsFoundationStage | str) -> int:
    stage = _resolve_stage(value)
    code = _NATIVE_CRS_STAGE_CODE_MAP.get(stage)
    if code is None:
        raise ValueError(f"unsupported CRS stage {stage}")
    return code


def _native_object_type(value: int) -> CrsObjectType:
    object_type = _NATIVE_CRS_OBJECT_TYPE_MAP.get(int(value))
    if object_type is None:
        raise ValueError(f"unsupported native CRS object type value {value}")
    return object_type


def _native_gate_dimension(value: int) -> str:
    dimension = _NATIVE_CRS_GATE_DIMENSION_MAP.get(int(value))
    if dimension is None:
        raise ValueError(f"unsupported native CRS gate dimension value {value}")
    return dimension


def _native_object_type_code(value: CrsObjectType | str) -> int:
    object_type = _resolve_object_type(value)
    code = _NATIVE_CRS_OBJECT_TYPE_CODE_MAP.get(object_type)
    if code is None:
        raise ValueError(f"unsupported CRS object type {object_type}")
    return code


def _native_tokens(value: Any) -> Tuple[str, ...]:
    return _split_tokens(_native_text(value))


def _native_crs_schema_version() -> int:
    lib = _load_native_crs_lib()
    if lib is None:
        return 1
    schema_fn = getattr(lib, "hala_gis_crs_schema_version", None)
    if schema_fn is None:
        return 1
    try:
        return int(schema_fn())
    except Exception:
        return 1


@lru_cache(maxsize=1)
def _load_native_crs_lib() -> Any:
    try:
        from hala.backends._clib import get_lib
    except Exception:
        return None

    lib = get_lib()
    if lib is None:
        return None
    if getattr(lib, "_hala_geometry_crs_signatures_ready", False):
        return lib

    _native_configure_signature(lib, "hala_gis_crs_schema_version", [], ctypes.c_int32)
    _native_configure_signature(
        lib,
        "hala_gis_crs_ellipsoid_lookup_by_crs",
        [ctypes.c_char_p, ctypes.POINTER(_NativeCrsEllipsoid)],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_geodesic_inverse",
        [
            ctypes.c_char_p,
            ctypes.c_double,
            ctypes.c_double,
            ctypes.c_double,
            ctypes.c_double,
            ctypes.POINTER(_NativeCrsGeodesicInverseResult),
        ],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_geodesic_forward",
        [
            ctypes.c_char_p,
            ctypes.c_double,
            ctypes.c_double,
            ctypes.c_double,
            ctypes.c_double,
            ctypes.POINTER(_NativeCrsGeodesicForwardResult),
        ],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_seven_parameter_apply",
        [
            ctypes.POINTER(_NativeCrsSevenParameter),
            ctypes.POINTER(_NativeCrsCartesianPoint),
            ctypes.POINTER(_NativeCrsSevenParameterResult),
        ],
        ctypes.c_int32,
    )
    _native_configure_signature(lib, "hala_gis_crs_grid_correction_count", [], ctypes.c_int32)
    _native_configure_signature(
        lib,
        "hala_gis_crs_grid_correction_get",
        [ctypes.c_int32],
        ctypes.POINTER(_NativeCrsGridCorrectionGrid),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_grid_correction_lookup",
        [ctypes.c_char_p],
        ctypes.POINTER(_NativeCrsGridCorrectionGrid),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_grid_correction_apply",
        [
            ctypes.POINTER(_NativeCrsGridCorrectionGrid),
            ctypes.POINTER(_NativeCrsCartesianPoint),
            ctypes.POINTER(_NativeCrsGridCorrectionResult),
        ],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_projection_trace_build",
        [
            ctypes.c_char_p,
            ctypes.c_char_p,
            ctypes.c_char_p,
            ctypes.POINTER(_NativeCrsProjectionTrace),
        ],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_projection_trace_build_for_task_sheet",
        [ctypes.c_char_p, ctypes.POINTER(_NativeCrsProjectionTrace)],
        ctypes.c_int32,
    )
    _native_configure_signature(lib, "hala_gis_crs_registry_count", [], ctypes.c_int32)
    _native_configure_signature(
        lib,
        "hala_gis_crs_registry_get",
        [ctypes.c_int32],
        ctypes.POINTER(_NativeCrsRegistryEntry),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_registry_lookup",
        [ctypes.c_char_p],
        ctypes.POINTER(_NativeCrsRegistryEntry),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_registry_compare",
        [ctypes.c_char_p, ctypes.c_char_p, ctypes.POINTER(_NativeCrsRegistryDiff)],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_survey_area_template_count",
        [],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_survey_area_template_get",
        [ctypes.c_int32],
        ctypes.POINTER(_NativeCrsSurveyAreaTemplate),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_survey_area_template_lookup",
        [ctypes.c_char_p],
        ctypes.POINTER(_NativeCrsSurveyAreaTemplate),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_dem_layer_cache_count",
        [],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_dem_layer_cache_get",
        [ctypes.c_int32],
        ctypes.POINTER(_NativeCrsDemLayerCache),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_dem_layer_cache_lookup",
        [ctypes.c_char_p],
        ctypes.POINTER(_NativeCrsDemLayerCache),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_dem_layer_cache_validate",
        [ctypes.POINTER(_NativeCrsDemLayerCache)],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_dem_layer_cache_format",
        [
            ctypes.POINTER(_NativeCrsDemLayerCache),
            ctypes.POINTER(ctypes.c_char),
            ctypes.c_size_t,
        ],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_remote_task_sheet_count",
        [],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_remote_task_sheet_get",
        [ctypes.c_int32],
        ctypes.POINTER(_NativeCrsRemoteTaskSheet),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_remote_task_sheet_lookup",
        [ctypes.c_char_p],
        ctypes.POINTER(_NativeCrsRemoteTaskSheet),
    )
    _native_configure_signature(lib, "hala_gis_crs_frozen_metric_count", [], ctypes.c_int32)
    _native_configure_signature(
        lib,
        "hala_gis_crs_frozen_metric_get",
        [ctypes.c_int32],
        ctypes.POINTER(_NativeCrsMetricObservation),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_acceptance_report_evaluate",
        [
            ctypes.POINTER(_NativeCrsMetricObservation),
            ctypes.c_int32,
            ctypes.POINTER(_NativeCrsAcceptanceReport),
        ],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_acceptance_report_gate_get",
        [
            ctypes.POINTER(_NativeCrsMetricObservation),
            ctypes.c_int32,
            ctypes.c_int32,
            ctypes.POINTER(_NativeCrsGateEvaluation),
        ],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_workspace_coverage_build",
        [ctypes.POINTER(_NativeCrsWorkspaceCoverage)],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_freeze_summary_build",
        [ctypes.POINTER(_NativeCrsFreezeSummary)],
        ctypes.c_int32,
    )
    _native_configure_signature(lib, "hala_gis_crs_workspace_asset_count", [], ctypes.c_int32)
    _native_configure_signature(
        lib,
        "hala_gis_crs_workspace_asset_get",
        [ctypes.c_int32, ctypes.POINTER(_NativeCrsWorkspaceAsset)],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_workspace_asset_lookup",
        [ctypes.c_int32, ctypes.c_char_p, ctypes.POINTER(_NativeCrsWorkspaceAsset)],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_workflow_asset_count",
        [ctypes.c_char_p, ctypes.POINTER(ctypes.c_int32)],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_workflow_asset_get",
        [ctypes.c_char_p, ctypes.c_int32, ctypes.POINTER(_NativeCrsWorkspaceAsset)],
        ctypes.c_int32,
    )
    _native_configure_signature(lib, "hala_gis_crs_archive_record_count", [], ctypes.c_int32)
    _native_configure_signature(
        lib,
        "hala_gis_crs_archive_record_get",
        [ctypes.c_int32, ctypes.POINTER(_NativeCrsArchiveRecord)],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_archive_record_lookup",
        [ctypes.c_int32, ctypes.c_char_p, ctypes.POINTER(_NativeCrsArchiveRecord)],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_asset_snapshot_clone",
        [ctypes.c_int32, ctypes.c_char_p],
        ctypes.POINTER(_NativeCrsAssetSnapshot),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_asset_snapshot_free",
        [ctypes.POINTER(_NativeCrsAssetSnapshot)],
        None,
    )
    _native_configure_signature(lib, "hala_gis_crs_workflow_asset_bundle_count", [], ctypes.c_int32)
    _native_configure_signature(
        lib,
        "hala_gis_crs_workflow_asset_bundle_get",
        [ctypes.c_int32, ctypes.POINTER(_NativeCrsWorkflowAssetBundle)],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_workflow_asset_bundle_lookup",
        [ctypes.c_char_p, ctypes.POINTER(_NativeCrsWorkflowAssetBundle)],
        ctypes.c_int32,
    )
    _native_configure_signature(lib, "hala_gis_crs_workflow_freeze_record_count", [], ctypes.c_int32)
    _native_configure_signature(
        lib,
        "hala_gis_crs_workflow_freeze_record_get",
        [ctypes.c_int32, ctypes.POINTER(_NativeCrsWorkflowFreezeRecord)],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_workflow_freeze_record_lookup",
        [ctypes.c_char_p, ctypes.POINTER(_NativeCrsWorkflowFreezeRecord)],
        ctypes.c_int32,
    )
    _native_configure_signature(lib, "hala_gis_crs_format_route_count", [], ctypes.c_int32)
    _native_configure_signature(
        lib,
        "hala_gis_crs_format_route_get",
        [ctypes.c_int32, ctypes.POINTER(_NativeCrsFormatRoute)],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_format_route_lookup",
        [ctypes.c_char_p, ctypes.POINTER(_NativeCrsFormatRoute)],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_format_route_count_for_workflow",
        [ctypes.c_char_p, ctypes.POINTER(ctypes.c_int32)],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_format_route_get_for_workflow",
        [ctypes.c_char_p, ctypes.c_int32, ctypes.POINTER(_NativeCrsFormatRoute)],
        ctypes.c_int32,
    )
    _native_configure_signature(lib, "hala_gis_crs_task_trace_report_count", [], ctypes.c_int32)
    _native_configure_signature(
        lib,
        "hala_gis_crs_task_trace_report_get",
        [ctypes.c_int32, ctypes.POINTER(_NativeCrsTaskTraceReport)],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_task_trace_report_lookup",
        [ctypes.c_char_p, ctypes.POINTER(_NativeCrsTaskTraceReport)],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_task_trace_report_count_for_workflow",
        [ctypes.c_char_p, ctypes.POINTER(ctypes.c_int32)],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_task_trace_report_get_for_workflow",
        [ctypes.c_char_p, ctypes.c_int32, ctypes.POINTER(_NativeCrsTaskTraceReport)],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_temporal_reference_contract_count",
        [],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_temporal_reference_contract_get",
        [ctypes.c_int32],
        ctypes.POINTER(_NativeCrsTemporalReferenceContract),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_temporal_reference_contract_lookup",
        [ctypes.c_char_p],
        ctypes.POINTER(_NativeCrsTemporalReferenceContract),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_temporal_reference_contract_lookup_for_owner",
        [ctypes.c_char_p, ctypes.c_char_p],
        ctypes.POINTER(_NativeCrsTemporalReferenceContract),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_temporal_reference_contract_count_for_workflow",
        [ctypes.c_char_p],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_temporal_reference_contract_get_for_workflow",
        [ctypes.c_char_p, ctypes.c_int32],
        ctypes.POINTER(_NativeCrsTemporalReferenceContract),
    )
    _native_configure_signature(lib, "hala_gis_crs_execution_chain_count", [], ctypes.c_int32)
    _native_configure_signature(
        lib,
        "hala_gis_crs_execution_chain_get",
        [ctypes.c_int32],
        ctypes.POINTER(_NativeCrsExecutionChain),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_execution_chain_lookup",
        [ctypes.c_char_p],
        ctypes.POINTER(_NativeCrsExecutionChain),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_execution_chain_count_for_workflow",
        [ctypes.c_char_p],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_execution_chain_get_for_workflow",
        [ctypes.c_char_p, ctypes.c_int32],
        ctypes.POINTER(_NativeCrsExecutionChain),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_execution_chain_lookup_for_route",
        [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_char_p],
        ctypes.POINTER(_NativeCrsExecutionChain),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_execution_chain_count_for_capability",
        [ctypes.c_char_p],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_execution_chain_get_for_capability",
        [ctypes.c_char_p, ctypes.c_int32],
        ctypes.POINTER(_NativeCrsExecutionChain),
    )
    _native_configure_signature(lib, "hala_gis_crs_bridge_plan_count", [], ctypes.c_int32)
    _native_configure_signature(
        lib,
        "hala_gis_crs_bridge_plan_get",
        [ctypes.c_int32],
        ctypes.POINTER(_NativeCrsBridgePlan),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_bridge_plan_lookup",
        [ctypes.c_char_p],
        ctypes.POINTER(_NativeCrsBridgePlan),
    )
    _native_configure_signature(lib, "hala_gis_crs_promotion_plan_count", [], ctypes.c_int32)
    _native_configure_signature(
        lib,
        "hala_gis_crs_promotion_plan_get",
        [ctypes.c_int32],
        ctypes.POINTER(_NativeCrsPromotionPlan),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_promotion_plan_lookup",
        [ctypes.c_char_p],
        ctypes.POINTER(_NativeCrsPromotionPlan),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_promotion_plan_lookup_for_capability",
        [ctypes.c_char_p],
        ctypes.POINTER(_NativeCrsPromotionPlan),
    )
    _native_configure_signature(lib, "hala_gis_crs_promotion_readiness_count", [], ctypes.c_int32)
    _native_configure_signature(
        lib,
        "hala_gis_crs_promotion_readiness_get",
        [ctypes.c_int32, ctypes.POINTER(_NativeCrsPromotionReadiness)],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_promotion_readiness_lookup",
        [ctypes.c_char_p, ctypes.POINTER(_NativeCrsPromotionReadiness)],
        ctypes.c_int32,
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_promotion_readiness_lookup_for_capability",
        [ctypes.c_char_p, ctypes.POINTER(_NativeCrsPromotionReadiness)],
        ctypes.c_int32,
    )
    _native_configure_signature(lib, "hala_gis_crs_reference_relation_count", [], ctypes.c_int32)
    _native_configure_signature(
        lib,
        "hala_gis_crs_reference_relation_get",
        [ctypes.c_int32],
        ctypes.POINTER(_NativeCrsReferenceRelation),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_reference_relation_lookup",
        [ctypes.c_char_p],
        ctypes.POINTER(_NativeCrsReferenceRelation),
    )
    _native_configure_signature(
        lib,
        "hala_gis_crs_freeze_readiness_report_build",
        [ctypes.POINTER(_NativeCrsFreezeReadinessReport)],
        ctypes.c_int32,
    )
    setattr(lib, "_hala_geometry_crs_signatures_ready", True)
    return lib


def _native_temporal_contract_backfill_available(lib: Any) -> bool:
    required_exports = (
        "hala_gis_crs_survey_area_template_count",
        "hala_gis_crs_survey_area_template_get",
        "hala_gis_crs_task_trace_report_count",
        "hala_gis_crs_task_trace_report_get",
    )
    return all(getattr(lib, export_name, None) is not None for export_name in required_exports)


def crs_fast_path_probe() -> Dict[str, bool]:
    """Summarize which CRS surface operations can use native execution."""
    probe: Dict[str, bool] = {
        operation: False for operation in _CRS_SURFACE_OPERATIONS
    }
    lib = _load_native_crs_lib()
    if lib is None:
        return probe
    temporal_backfill = _native_temporal_contract_backfill_available(lib)
    for operation, export_names in _CRS_NATIVE_OPERATION_EXPORTS.items():
        has_direct_exports = all(
            getattr(lib, export_name, None) is not None for export_name in export_names
        )
        if has_direct_exports:
            probe[operation] = True
            continue
        if operation.startswith("crs_temporal_reference_contract_"):
            probe[operation] = temporal_backfill
            continue
        probe[operation] = False
    return probe


def crs_surface_packet() -> PythonSurfaceBackendPacket:
    """Return backend/fallback state for the CRS public facade."""
    return python_surface_backend_packet("geometry-crs", _CRS_SURFACE_OPERATIONS)


def crs_backend_report() -> Dict[str, Any]:
    """Summarize native coverage and fallback behavior for the CRS public facade."""
    packet = crs_surface_packet()
    accelerated = crs_fast_path_probe()
    return {
        "public_surface_module": "hala.geometry",
        "surface_packet": packet.to_dict(),
        "accelerated_operations": tuple(
            operation for operation in _CRS_SURFACE_OPERATIONS if accelerated.get(operation, False)
        ),
        "fast_path_probe": accelerated,
        "python_fallback_contract": "per_operation_try_native_then_delegate_to_python",
        "python_only_operations": tuple(
            operation for operation in _CRS_SURFACE_OPERATIONS if not accelerated.get(operation, False)
        ),
    }


def _ellipsoid_from_native(native: _NativeCrsEllipsoid) -> CrsEllipsoid:
    return CrsEllipsoid(
        crs_id=_native_text(native.crs_id),
        datum_id=_native_text(native.datum_id),
        ellipsoid_id=_native_text(native.ellipsoid_id),
        semi_major_axis_m=float(native.semi_major_axis_m),
        inverse_flattening=float(native.inverse_flattening),
    )


def _cartesian_point_from_native(native: _NativeCrsCartesianPoint) -> CrsCartesianPoint:
    return CrsCartesianPoint(
        x_m=float(native.x_m),
        y_m=float(native.y_m),
        z_m=float(native.z_m),
    )


def _native_cartesian_point_value(point: CrsCartesianPoint) -> _NativeCrsCartesianPoint:
    return _NativeCrsCartesianPoint(
        x_m=float(point.x_m),
        y_m=float(point.y_m),
        z_m=float(point.z_m),
    )


def _grid_record_from_native(native: _NativeCrsGridCorrectionGrid) -> CrsGridCorrectionGrid:
    offset_count = int(native.offset_count)
    offsets = tuple(
        CrsGridCorrectionOffset(
            offset_x_m=float(native.offsets[index].offset_x_m),
            offset_y_m=float(native.offsets[index].offset_y_m),
            offset_z_m=float(native.offsets[index].offset_z_m),
        )
        for index in range(max(offset_count, 0))
    )
    return CrsGridCorrectionGrid(
        grid_id=_native_text(native.grid_id),
        source_crs_id=_native_text(native.source_crs_id),
        target_crs_id=_native_text(native.target_crs_id),
        interpolation_method=_native_text(native.interpolation_method),
        evidence_asset=_native_text(native.evidence_asset),
        diagnostic_tag=_native_text(native.diagnostic_tag),
        origin_x_m=float(native.origin_x_m),
        origin_y_m=float(native.origin_y_m),
        spacing_x_m=float(native.spacing_x_m),
        spacing_y_m=float(native.spacing_y_m),
        column_count=int(native.column_count),
        row_count=int(native.row_count),
        offsets=offsets,
    )


def _geodesic_inverse_from_native(
    native: _NativeCrsGeodesicInverseResult,
) -> CrsGeodesicInverseResult:
    return CrsGeodesicInverseResult(
        crs_id=_native_text(native.crs_id),
        ellipsoid_id=_native_text(native.ellipsoid_id),
        distance_m=float(native.distance_m),
        forward_azimuth_deg=float(native.forward_azimuth_deg),
        reverse_azimuth_deg=float(native.reverse_azimuth_deg),
        iteration_count=int(native.iteration_count),
        converged=bool(native.converged),
        residual=float(native.residual),
        diagnostic_tag=_native_text(native.diagnostic_tag),
    )


def _geodesic_forward_from_native(
    native: _NativeCrsGeodesicForwardResult,
) -> CrsGeodesicForwardResult:
    return CrsGeodesicForwardResult(
        crs_id=_native_text(native.crs_id),
        ellipsoid_id=_native_text(native.ellipsoid_id),
        end_latitude_deg=float(native.end_latitude_deg),
        end_longitude_deg=float(native.end_longitude_deg),
        end_azimuth_deg=float(native.end_azimuth_deg),
        iteration_count=int(native.iteration_count),
        converged=bool(native.converged),
        residual=float(native.residual),
        diagnostic_tag=_native_text(native.diagnostic_tag),
    )


def _seven_parameter_result_from_native(
    native: _NativeCrsSevenParameterResult,
) -> CrsSevenParameterResult:
    return CrsSevenParameterResult(
        transform_id=_native_text(native.transform_id),
        output_point=_cartesian_point_from_native(native.output_point),
        scale_factor=float(native.scale_factor),
        diagnostic_tag=_native_text(native.diagnostic_tag),
    )


def _grid_correction_result_from_native(
    native: _NativeCrsGridCorrectionResult,
) -> CrsGridCorrectionResult:
    return CrsGridCorrectionResult(
        grid_id=_native_text(native.grid_id),
        input_point=_cartesian_point_from_native(native.input_point),
        output_point=_cartesian_point_from_native(native.output_point),
        offset_x_m=float(native.offset_x_m),
        offset_y_m=float(native.offset_y_m),
        offset_z_m=float(native.offset_z_m),
        normalized_column=float(native.normalized_column),
        normalized_row=float(native.normalized_row),
        cell_column=int(native.cell_column),
        cell_row=int(native.cell_row),
        interpolation_method=_native_text(native.interpolation_method),
        diagnostic_tag=_native_text(native.diagnostic_tag),
    )


def _projection_trace_from_native(native: _NativeCrsProjectionTrace) -> CrsProjectionTrace:
    return CrsProjectionTrace(
        source_crs_id=_native_text(native.source_crs_id),
        target_crs_id=_native_text(native.target_crs_id),
        workflow_id=_native_text(native.workflow_id),
        task_sheet_id=_native_text(native.task_sheet_id) or None,
        baseline_group=_native_text(native.baseline_group),
        source_pipeline=_native_text(native.source_pipeline),
        target_pipeline=_native_text(native.target_pipeline),
        evidence_asset=_native_text(native.evidence_asset),
        diagnostic_tag=_native_text(native.diagnostic_tag),
        step_count=int(native.step_count),
        uses_geodesic=bool(native.uses_geodesic),
        uses_seven_parameter=bool(native.uses_seven_parameter),
        uses_grid_correction=bool(native.uses_grid_correction),
        uses_projection=bool(native.uses_projection),
        public_mainline_ready=bool(native.public_mainline_ready),
    )


def _registry_entry_from_mapping(item: Mapping[str, Any]) -> CrsRegistryEntry:
    return CrsRegistryEntry(
        crs_id=str(item["crs_id"]),
        display_name=str(item["display_name"]),
        authority=str(item["authority"]),
        datum_id=str(item["datum_id"]),
        coordinate_kind=str(item["coordinate_kind"]),
        coordinate_system=str(item["coordinate_system"]),
        projection_pipeline=str(item["projection_pipeline"]),
        unit_name=str(item["unit_name"]),
        area_of_use=str(item["area_of_use"]),
        temporal_frame_id=str(item["temporal_frame_id"]),
        vertical_reference_id=str(item["vertical_reference_id"]),
        asset_path=str(item["asset_path"]),
        comparison_group=str(item["comparison_group"]),
        srid=int(item["srid"]),
        axis_count=int(item["axis_count"]),
        commitment=_resolve_commitment(str(item["commitment"])),
        reference_epoch=float(item["reference_epoch"]),
        measurement_accuracy_m=float(item["measurement_accuracy_m"]),
        supports_geodesic_mainline=bool(item["supports_geodesic_mainline"]),
        supports_seven_parameter_chain=bool(item["supports_seven_parameter_chain"]),
        supports_grid_correction_chain=bool(item["supports_grid_correction_chain"]),
        supports_projection_pipeline_eval=bool(item["supports_projection_pipeline_eval"]),
    )


def _capability_from_mapping(item: Mapping[str, Any]) -> CrsCapability:
    return CrsCapability(
        capability_id=str(item["capability_id"]),
        display_name=str(item["display_name"]),
        commitment=_resolve_commitment(str(item["commitment"])),
        promotion_stage=_resolve_stage(str(item["promotion_stage"])),
        status_note=str(item["status_note"]),
    )


def _shared_reuse_point_from_mapping(item: Mapping[str, Any]) -> CrsSharedReusePoint:
    return CrsSharedReusePoint(
        reuse_id=str(item["reuse_id"]),
        display_name=str(item["display_name"]),
        shared_components=_split_tokens(str(item["shared_components"])),
        owner_topics=_split_tokens(str(item["owner_topics"])),
        recovered_scope=str(item["recovered_scope"]),
        forbidden_local_scope=str(item["forbidden_local_scope"]),
        consumer_workflows=_split_tokens(str(item["consumer_workflows"])),
        diagnostic_tag=str(item["diagnostic_tag"]),
        frozen_stage=_resolve_stage(str(item["frozen_stage"])),
    )


def _formal_object_from_mapping(item: Mapping[str, Any]) -> CrsFormalObject:
    return CrsFormalObject(
        object_id=str(item["object_id"]),
        display_name=str(item["display_name"]),
        object_type=_resolve_object_type(str(item["object_type"])),
        asset_path=str(item["asset_path"]),
        commitment=_resolve_commitment(str(item["commitment"])),
        required_by_workflows=_split_tokens(str(item["required_by_workflows"])),
        integration_targets=_split_tokens(str(item["integration_targets"])),
    )


def _workflow_contract_from_mapping(item: Mapping[str, Any]) -> CrsWorkflowContract:
    return CrsWorkflowContract(
        workflow_id=str(item["workflow_id"]),
        display_name=str(item["display_name"]),
        required_objects=_split_tokens(str(item["required_objects"])),
        outputs=_split_tokens(str(item["outputs"])),
        commitment=_resolve_commitment(str(item["commitment"])),
    )


def _stage_delivery_from_mapping(item: Mapping[str, Any]) -> CrsStageDelivery:
    return CrsStageDelivery(
        delivery_id=str(item["delivery_id"]),
        stage=_resolve_stage(str(item["stage"])),
        category=str(item["category"]),
        asset_id=str(item["asset_id"]),
        asset_path=str(item["asset_path"]),
        commitment=_resolve_commitment(str(item["commitment"])),
        completion_rule=str(item["completion_rule"]),
        consumer_workflows=_split_tokens(str(item["consumer_workflows"])),
        integration_targets=_split_tokens(str(item["integration_targets"])),
    )


def _public_sample_from_mapping(item: Mapping[str, Any]) -> CrsPublicSample:
    return CrsPublicSample(
        sample_id=str(item["sample_id"]),
        scenario=str(item["scenario"]),
        asset_path=str(item["asset_path"]),
        purpose=str(item["purpose"]),
        commitment=_resolve_commitment(str(item["commitment"])),
    )


def _bridge_plan_from_mapping(item: Mapping[str, Any]) -> CrsBridgePlan:
    return CrsBridgePlan(
        bridge_id=str(item["bridge_id"]),
        bridge_scope=str(item["bridge_scope"]),
        allowed_stage=_resolve_stage(str(item["allowed_stage"])),
        replacement_plan=str(item["replacement_plan"]),
        exit_condition=str(item["exit_condition"]),
        validation_reference=str(item["validation_reference"]),
    )


def _promotion_plan_from_mapping(item: Mapping[str, Any]) -> CrsPromotionPlan:
    return CrsPromotionPlan(
        promotion_id=str(item["promotion_id"]),
        capability_id=str(item["capability_id"]),
        current_commitment=_resolve_commitment(str(item["current_commitment"])),
        target_commitment=_resolve_commitment(str(item["target_commitment"])),
        promotion_stage=_resolve_stage(str(item["promotion_stage"])),
        required_gate_ids=_split_tokens(str(item["required_gates"])),
        evidence_assets=_split_tokens(str(item["evidence_assets"])),
        exit_condition=str(item["exit_condition"]),
    )


def _reference_relation_from_mapping(item: Mapping[str, Any]) -> CrsReferenceRelation:
    return CrsReferenceRelation(
        relation_id=str(item["relation_id"]),
        workflow_id=str(item["workflow_id"]),
        subject_id=str(item["subject_id"]),
        reference_profile=str(item["reference_profile"]),
        relation_kind=str(item["relation_kind"]),
        requirement_note=str(item["requirement_note"]),
    )


def _registry_entry_from_native(native: _NativeCrsRegistryEntry) -> CrsRegistryEntry:
    return CrsRegistryEntry(
        crs_id=_native_text(native.crs_id),
        display_name=_native_text(native.display_name),
        authority=_native_text(native.authority),
        datum_id=_native_text(native.datum_id),
        coordinate_kind=_native_text(native.coordinate_kind),
        coordinate_system=_native_text(native.coordinate_system),
        projection_pipeline=_native_text(native.projection_pipeline),
        unit_name=_native_text(native.unit_name),
        area_of_use=_native_text(native.area_of_use),
        temporal_frame_id=_native_text(native.temporal_frame_id),
        vertical_reference_id=_native_text(native.vertical_reference_id),
        asset_path=_native_text(native.asset_path),
        comparison_group=_native_text(native.comparison_group),
        srid=int(native.srid),
        axis_count=int(native.axis_count),
        commitment=_native_commitment(native.commitment),
        reference_epoch=float(native.reference_epoch),
        measurement_accuracy_m=float(native.measurement_accuracy_m),
        supports_geodesic_mainline=bool(native.supports_geodesic_mainline),
        supports_seven_parameter_chain=bool(native.supports_seven_parameter_chain),
        supports_grid_correction_chain=bool(native.supports_grid_correction_chain),
        supports_projection_pipeline_eval=bool(native.supports_projection_pipeline_eval),
    )


def _registry_diff_compare_basis(left_crs_id: str, right_crs_id: str) -> str:
    pair = crs_registry_compare_pair_lookup(left_crs_id, right_crs_id)
    if pair is None:
        return ""
    return str(pair.get("compare_basis", ""))


def _registry_diff_from_native(native: _NativeCrsRegistryDiff) -> CrsRegistryDiff:
    left_crs_id = _native_text(native.left_crs_id)
    right_crs_id = _native_text(native.right_crs_id)
    compare_basis = _native_text(native.compare_basis)
    if not compare_basis:
        compare_basis = _registry_diff_compare_basis(left_crs_id, right_crs_id)
    return CrsRegistryDiff(
        left_crs_id=left_crs_id,
        right_crs_id=right_crs_id,
        same_datum=bool(native.same_datum),
        same_temporal_frame=bool(native.same_temporal_frame),
        same_coordinate_kind=bool(native.same_coordinate_kind),
        same_unit=bool(native.same_unit),
        same_axis_count=bool(native.same_axis_count),
        accuracy_gap_m=float(native.accuracy_gap_m),
        epoch_gap_years=float(native.epoch_gap_years),
        compatibility_score=float(native.compatibility_score),
        compare_basis=compare_basis,
    )


def _survey_area_template_from_mapping(item: Mapping[str, Any]) -> CrsSurveyAreaTemplate:
    return CrsSurveyAreaTemplate(
        template_id=str(item["template_id"]),
        display_name=str(item["display_name"]),
        scenario=str(item["scenario"]),
        workflow_id=str(item["workflow_id"]),
        default_horizontal_crs_id=str(item["default_horizontal_crs_id"]),
        default_vertical_reference_id=str(item["default_vertical_reference_id"]),
        default_temporal_frame_id=str(item["default_temporal_frame_id"]),
        temporal_reference_policy=str(item["temporal_reference_policy"]),
        asset_path=str(item["asset_path"]),
        integration_targets=_split_tokens(str(item["integration_targets"])),
        input_formats=_split_tokens(str(item["input_formats"])),
        output_formats=_split_tokens(str(item["output_formats"])),
        dem_cache_id=str(item["dem_cache_id"]),
        guidance_note=str(item["guidance_note"]),
        boundary_version_declaration=str(item["boundary_version_declaration"]),
        boundary_unit_declaration=str(item["boundary_unit_declaration"]),
        boundary_encoding_declaration=str(item["boundary_encoding_declaration"]),
        boundary_precision_declaration=str(item["boundary_precision_declaration"]),
        commitment=_resolve_commitment(str(item["commitment"])),
        default_reference_epoch=float(item["default_reference_epoch"]),
        nominal_map_scale=float(item["nominal_map_scale"]),
        nominal_resolution_m=float(item["nominal_resolution_m"]),
        max_ground_control_error_m=float(item["max_ground_control_error_m"]),
    )


def _survey_area_template_from_native(native: _NativeCrsSurveyAreaTemplate) -> CrsSurveyAreaTemplate:
    return CrsSurveyAreaTemplate(
        template_id=_native_text(native.template_id),
        display_name=_native_text(native.display_name),
        scenario=_native_text(native.scenario),
        workflow_id=_native_text(native.workflow_id),
        default_horizontal_crs_id=_native_text(native.default_horizontal_crs_id),
        default_vertical_reference_id=_native_text(native.default_vertical_reference_id),
        default_temporal_frame_id=_native_text(native.default_temporal_frame_id),
        temporal_reference_policy=_native_text(native.temporal_reference_policy),
        asset_path=_native_text(native.asset_path),
        integration_targets=_native_tokens(native.integration_targets),
        input_formats=_native_tokens(native.input_formats),
        output_formats=_native_tokens(native.output_formats),
        dem_cache_id=_native_text(native.dem_cache_id),
        guidance_note=_native_text(native.guidance_note),
        boundary_version_declaration=_native_text(native.boundary_version_declaration),
        boundary_unit_declaration=_native_text(native.boundary_unit_declaration),
        boundary_encoding_declaration=_native_text(native.boundary_encoding_declaration),
        boundary_precision_declaration=_native_text(native.boundary_precision_declaration),
        commitment=_native_commitment(native.commitment),
        default_reference_epoch=float(native.default_reference_epoch),
        nominal_map_scale=float(native.nominal_map_scale),
        nominal_resolution_m=float(native.nominal_resolution_m),
        max_ground_control_error_m=float(native.max_ground_control_error_m),
    )

def _dem_layer_level_from_mapping(item: Mapping[str, Any]) -> CrsDemLayerLevel:
    return CrsDemLayerLevel(
        level_index=int(item["level_index"]),
        cell_size_m=float(item["cell_size_m"]),
        tile_size=int(item["tile_size"]),
        resample_kernel=str(item["resample_kernel"]),
        storage_tier=str(item["storage_tier"]),
    )


def _dem_layer_level_from_native(native: _NativeCrsDemLayerLevel) -> CrsDemLayerLevel:
    return CrsDemLayerLevel(
        level_index=int(native.level_index),
        cell_size_m=float(native.cell_size_m),
        tile_size=int(native.tile_size),
        resample_kernel=_native_text(native.resample_kernel),
        storage_tier=_native_text(native.storage_tier),
    )


def _dem_layer_cache_from_mapping(item: Mapping[str, Any]) -> CrsDemLayerCache:
    levels = tuple(_dem_layer_level_from_mapping(level) for level in item.get("levels", ()))
    return CrsDemLayerCache(
        cache_id=str(item["cache_id"]),
        display_name=str(item["display_name"]),
        owning_template_id=str(item["owning_template_id"]),
        crs_id=str(item["crs_id"]),
        asset_path=str(item["asset_path"]),
        consumers=_split_tokens(str(item["consumers"])),
        storage_policy=str(item["storage_policy"]),
        commitment=_resolve_commitment(str(item["commitment"])),
        min_elevation_m=float(item["min_elevation_m"]),
        max_elevation_m=float(item["max_elevation_m"]),
        levels=levels,
    )


def _dem_layer_cache_from_native(native: _NativeCrsDemLayerCache) -> CrsDemLayerCache:
    level_count = max(int(native.level_count), 0)
    levels = (
        tuple(_dem_layer_level_from_native(native.levels[index]) for index in range(level_count))
        if native.levels
        else ()
    )
    return CrsDemLayerCache(
        cache_id=_native_text(native.cache_id),
        display_name=_native_text(native.display_name),
        owning_template_id=_native_text(native.owning_template_id),
        crs_id=_native_text(native.crs_id),
        asset_path=_native_text(native.asset_path),
        consumers=_native_tokens(native.consumers),
        storage_policy=_native_text(native.storage_policy),
        commitment=_native_commitment(native.commitment),
        min_elevation_m=float(native.min_elevation_m),
        max_elevation_m=float(native.max_elevation_m),
        levels=levels,
    )


def _coerce_dem_layer_cache(cache: CrsDemLayerCache | Mapping[str, Any]) -> CrsDemLayerCache:
    if isinstance(cache, CrsDemLayerCache):
        return cache
    if isinstance(cache, Mapping):
        return _dem_layer_cache_from_mapping(cache)
    raise TypeError("cache must be a CrsDemLayerCache or mapping")


def _native_crs_dem_layer_cache_value(
    cache: CrsDemLayerCache,
) -> Tuple[_NativeCrsDemLayerCache, Any, Tuple[bytes, ...], Tuple[Tuple[bytes, bytes], ...]]:
    level_refs: list[tuple[bytes, bytes]] = []
    native_levels = []
    for level in cache.levels:
        resample_kernel = str(level.resample_kernel).encode("utf-8")
        storage_tier = str(level.storage_tier).encode("utf-8")
        level_refs.append((resample_kernel, storage_tier))
        native_levels.append(
            _NativeCrsDemLayerLevel(
                level_index=int(level.level_index),
                cell_size_m=float(level.cell_size_m),
                tile_size=int(level.tile_size),
                resample_kernel=resample_kernel,
                storage_tier=storage_tier,
            )
        )

    native_level_array = None
    native_level_ptr = ctypes.POINTER(_NativeCrsDemLayerLevel)()
    if native_levels:
        native_level_array_type = _NativeCrsDemLayerLevel * len(native_levels)
        native_level_array = native_level_array_type(*native_levels)
        native_level_ptr = ctypes.cast(
            native_level_array,
            ctypes.POINTER(_NativeCrsDemLayerLevel),
        )

    text_refs = (
        str(cache.cache_id).encode("utf-8"),
        str(cache.display_name).encode("utf-8"),
        str(cache.owning_template_id).encode("utf-8"),
        str(cache.crs_id).encode("utf-8"),
        str(cache.asset_path).encode("utf-8"),
        ";".join(cache.consumers).encode("utf-8"),
        str(cache.storage_policy).encode("utf-8"),
    )
    native_cache = _NativeCrsDemLayerCache(
        cache_id=text_refs[0],
        display_name=text_refs[1],
        owning_template_id=text_refs[2],
        crs_id=text_refs[3],
        asset_path=text_refs[4],
        consumers=text_refs[5],
        storage_policy=text_refs[6],
        levels=native_level_ptr,
        level_count=len(cache.levels),
        schema_version=_native_crs_schema_version(),
        commitment=_native_commitment_code(cache.commitment),
        min_elevation_m=float(cache.min_elevation_m),
        max_elevation_m=float(cache.max_elevation_m),
    )
    return native_cache, native_level_array, text_refs, tuple(level_refs)


def _native_crs_remote_task_sheet_value(
    task_sheet: CrsRemoteSensingTaskSheet,
) -> Tuple[
    _NativeCrsRemoteTaskSheet,
    Any,
    Any,
    Any,
    Tuple[bytes, ...],
    Tuple[Tuple[bytes, bytes], ...],
    Tuple[Tuple[bytes, bytes, bytes, bytes], ...],
    Tuple[Tuple[bytes, bytes, bytes, bytes], ...],
]:
    metadata_refs = tuple(
        (str(field.key).encode("utf-8"), str(field.value).encode("utf-8"))
        for field in task_sheet.metadata_fields
    )
    native_metadata_array = None
    metadata_ptr = ctypes.POINTER(_NativeCrsRemoteSensingMetadataField)()
    if metadata_refs:
        native_metadata_array = (_NativeCrsRemoteSensingMetadataField * len(metadata_refs))(
            *(
                _NativeCrsRemoteSensingMetadataField(key=key, value=value)
                for key, value in metadata_refs
            )
        )
        metadata_ptr = ctypes.cast(
            native_metadata_array,
            ctypes.POINTER(_NativeCrsRemoteSensingMetadataField),
        )

    diagnostic_refs = tuple(
        (
            str(diagnostic.code).encode("utf-8"),
            str(diagnostic.severity).encode("utf-8"),
            str(diagnostic.message).encode("utf-8"),
            str(diagnostic.diagnostic_tag).encode("utf-8"),
        )
        for diagnostic in task_sheet.diagnostics
    )
    native_diagnostic_array = None
    diagnostic_ptr = ctypes.POINTER(_NativeCrsRemoteSensingDiagnostic)()
    if diagnostic_refs:
        native_diagnostic_array = (_NativeCrsRemoteSensingDiagnostic * len(diagnostic_refs))(
            *(
                _NativeCrsRemoteSensingDiagnostic(
                    code=code,
                    severity=severity,
                    message=message,
                    diagnostic_tag=diagnostic_tag,
                )
                for code, severity, message, diagnostic_tag in diagnostic_refs
            )
        )
        diagnostic_ptr = ctypes.cast(
            native_diagnostic_array,
            ctypes.POINTER(_NativeCrsRemoteSensingDiagnostic),
        )

    version_refs = tuple(
        (
            str(version.version_tag).encode("utf-8"),
            str(version.change_note).encode("utf-8"),
            str(version.evidence_asset).encode("utf-8"),
            str(version.recorded_at).encode("utf-8"),
        )
        for version in task_sheet.version_traces
    )
    native_version_array = None
    version_ptr = ctypes.POINTER(_NativeCrsRemoteSensingVersionTrace)()
    if version_refs:
        native_version_array = (_NativeCrsRemoteSensingVersionTrace * len(version_refs))(
            *(
                _NativeCrsRemoteSensingVersionTrace(
                    version_tag=version_tag,
                    change_note=change_note,
                    evidence_asset=evidence_asset,
                    recorded_at=recorded_at,
                )
                for version_tag, change_note, evidence_asset, recorded_at in version_refs
            )
        )
        version_ptr = ctypes.cast(
            native_version_array,
            ctypes.POINTER(_NativeCrsRemoteSensingVersionTrace),
        )

    text_refs = (
        str(task_sheet.task_sheet_id).encode("utf-8"),
        str(task_sheet.display_name).encode("utf-8"),
        str(task_sheet.scenario).encode("utf-8"),
        str(task_sheet.workflow_id).encode("utf-8"),
        str(task_sheet.source_crs_id).encode("utf-8"),
        str(task_sheet.target_crs_id).encode("utf-8"),
        ";".join(task_sheet.source_formats).encode("utf-8"),
        ";".join(task_sheet.target_products).encode("utf-8"),
        str(task_sheet.asset_path).encode("utf-8"),
        str(task_sheet.dem_cache_id).encode("utf-8"),
    )
    native_task_sheet = _NativeCrsRemoteTaskSheet(
        task_sheet_id=text_refs[0],
        display_name=text_refs[1],
        scenario=text_refs[2],
        workflow_id=text_refs[3],
        source_crs_id=text_refs[4],
        target_crs_id=text_refs[5],
        source_formats=text_refs[6],
        target_products=text_refs[7],
        asset_path=text_refs[8],
        dem_cache_id=text_refs[9],
        metadata_fields=metadata_ptr,
        metadata_field_count=len(metadata_refs),
        diagnostics=diagnostic_ptr,
        diagnostic_count=len(diagnostic_refs),
        version_traces=version_ptr,
        version_trace_count=len(version_refs),
        schema_version=_native_crs_schema_version(),
        commitment=_native_commitment_code(task_sheet.commitment),
        target_gsd_m=float(task_sheet.target_gsd_m),
    )
    return (
        native_task_sheet,
        native_metadata_array,
        native_diagnostic_array,
        native_version_array,
        text_refs,
        metadata_refs,
        diagnostic_refs,
        version_refs,
    )


def _remote_sensing_metadata_field_from_mapping(
    item: Mapping[str, Any],
) -> CrsRemoteSensingMetadataField:
    return CrsRemoteSensingMetadataField(
        key=str(item["key"]),
        value=str(item["value"]),
    )


def _remote_sensing_metadata_field_from_native(
    native: _NativeCrsRemoteSensingMetadataField,
) -> CrsRemoteSensingMetadataField:
    return CrsRemoteSensingMetadataField(
        key=_native_text(native.key),
        value=_native_text(native.value),
    )


def _remote_sensing_diagnostic_from_mapping(
    item: Mapping[str, Any],
) -> CrsRemoteSensingDiagnostic:
    return CrsRemoteSensingDiagnostic(
        code=str(item["code"]),
        severity=str(item["severity"]),
        message=str(item["message"]),
        diagnostic_tag=str(item["diagnostic_tag"]),
    )


def _remote_sensing_diagnostic_from_native(
    native: _NativeCrsRemoteSensingDiagnostic,
) -> CrsRemoteSensingDiagnostic:
    return CrsRemoteSensingDiagnostic(
        code=_native_text(native.code),
        severity=_native_text(native.severity),
        message=_native_text(native.message),
        diagnostic_tag=_native_text(native.diagnostic_tag),
    )


def _remote_sensing_version_trace_from_mapping(
    item: Mapping[str, Any],
) -> CrsRemoteSensingVersionTrace:
    return CrsRemoteSensingVersionTrace(
        version_tag=str(item["version_tag"]),
        change_note=str(item["change_note"]),
        evidence_asset=str(item["evidence_asset"]),
        recorded_at=str(item["recorded_at"]),
    )


def _remote_sensing_version_trace_from_native(
    native: _NativeCrsRemoteSensingVersionTrace,
) -> CrsRemoteSensingVersionTrace:
    return CrsRemoteSensingVersionTrace(
        version_tag=_native_text(native.version_tag),
        change_note=_native_text(native.change_note),
        evidence_asset=_native_text(native.evidence_asset),
        recorded_at=_native_text(native.recorded_at),
    )


def _remote_sensing_task_sheet_from_mapping(item: Mapping[str, Any]) -> CrsRemoteSensingTaskSheet:
    metadata_fields = tuple(
        _remote_sensing_metadata_field_from_mapping(field)
        for field in item.get("metadata_fields", ())
    )
    diagnostics = tuple(
        _remote_sensing_diagnostic_from_mapping(field)
        for field in item.get("diagnostics", ())
    )
    version_traces = tuple(
        _remote_sensing_version_trace_from_mapping(field)
        for field in item.get("version_traces", ())
    )
    return CrsRemoteSensingTaskSheet(
        task_sheet_id=str(item["task_sheet_id"]),
        display_name=str(item["display_name"]),
        scenario=str(item["scenario"]),
        workflow_id=str(item["workflow_id"]),
        source_crs_id=str(item["source_crs_id"]),
        target_crs_id=str(item["target_crs_id"]),
        source_formats=_split_tokens(str(item["source_formats"])),
        target_products=_split_tokens(str(item["target_products"])),
        asset_path=str(item["asset_path"]),
        dem_cache_id=str(item["dem_cache_id"]),
        commitment=_resolve_commitment(str(item["commitment"])),
        target_gsd_m=float(item["target_gsd_m"]),
        metadata_fields=metadata_fields,
        diagnostics=diagnostics,
        version_traces=version_traces,
    )


def _remote_sensing_task_sheet_from_native(
    native: _NativeCrsRemoteTaskSheet,
) -> CrsRemoteSensingTaskSheet:
    metadata_field_count = max(int(native.metadata_field_count), 0)
    diagnostic_count = max(int(native.diagnostic_count), 0)
    version_trace_count = max(int(native.version_trace_count), 0)
    metadata_fields = (
        tuple(
            _remote_sensing_metadata_field_from_native(native.metadata_fields[index])
            for index in range(metadata_field_count)
        )
        if native.metadata_fields
        else ()
    )
    diagnostics = (
        tuple(
            _remote_sensing_diagnostic_from_native(native.diagnostics[index])
            for index in range(diagnostic_count)
        )
        if native.diagnostics
        else ()
    )
    version_traces = (
        tuple(
            _remote_sensing_version_trace_from_native(native.version_traces[index])
            for index in range(version_trace_count)
        )
        if native.version_traces
        else ()
    )
    return CrsRemoteSensingTaskSheet(
        task_sheet_id=_native_text(native.task_sheet_id),
        display_name=_native_text(native.display_name),
        scenario=_native_text(native.scenario),
        workflow_id=_native_text(native.workflow_id),
        source_crs_id=_native_text(native.source_crs_id),
        target_crs_id=_native_text(native.target_crs_id),
        source_formats=_native_tokens(native.source_formats),
        target_products=_native_tokens(native.target_products),
        asset_path=_native_text(native.asset_path),
        dem_cache_id=_native_text(native.dem_cache_id),
        commitment=_native_commitment(native.commitment),
        target_gsd_m=float(native.target_gsd_m),
        metadata_fields=metadata_fields,
        diagnostics=diagnostics,
        version_traces=version_traces,
    )


def _workspace_asset_from_native(native: _NativeCrsWorkspaceAsset) -> CrsWorkspaceAsset:
    return CrsWorkspaceAsset(
        object_type=_native_object_type(native.object_type),
        object_id=_native_text(native.object_id),
        display_name=_native_text(native.display_name),
        asset_path=_native_text(native.asset_path),
        commitment=_native_commitment(native.commitment),
        reuse_workflows=_native_tokens(native.reuse_workflows),
        integration_targets=_native_tokens(native.integration_targets),
        compare_anchor=_native_text(native.compare_anchor),
        archive_scope=_native_text(native.archive_scope),
        trace_anchor=_native_text(native.trace_anchor),
    )


def _archive_record_from_native(
    native: _NativeCrsArchiveRecord,
    *,
    workspace_asset: Optional[CrsWorkspaceAsset] = None,
    object_type: Optional[CrsObjectType] = None,
    object_id: Optional[str] = None,
) -> CrsArchiveRecord:
    return CrsArchiveRecord(
        object_type=(
            workspace_asset.object_type
            if workspace_asset is not None
            else (object_type if object_type is not None else _native_object_type(native.object_type))
        ),
        object_id=(
            workspace_asset.object_id
            if workspace_asset is not None
            else (object_id if object_id is not None else _native_text(native.object_id))
        ),
        display_name=_native_text(native.display_name),
        workflow_ids=_native_tokens(native.workflow_id),
        asset_path=_native_text(native.asset_path),
        version_tag=_native_text(native.version_tag),
        commitment=_native_commitment(native.commitment),
        integration_targets=_native_tokens(native.integration_targets),
        compare_anchor=(
            workspace_asset.compare_anchor
            if workspace_asset is not None
            else _native_text(native.compare_anchor)
        ),
        archive_scope=(
            workspace_asset.archive_scope
            if workspace_asset is not None
            else _native_text(native.archive_scope)
        ),
        trace_anchor=(
            workspace_asset.trace_anchor
            if workspace_asset is not None
            else _native_text(native.trace_anchor)
        ),
    )


def _asset_snapshot_payload_from_native(
    native: _NativeCrsAssetSnapshot,
) -> CrsRegistryEntry | CrsSurveyAreaTemplate | CrsRemoteSensingTaskSheet | CrsDemLayerCache:
    object_type = _native_object_type(native.object_type)
    if object_type is CrsObjectType.CRS_REGISTRY:
        return _registry_entry_from_native(native.payload.registry_entry)
    if object_type is CrsObjectType.SURVEY_AREA_TEMPLATE:
        return _survey_area_template_from_native(native.payload.survey_area_template)
    if object_type is CrsObjectType.REMOTE_SENSING_TASK_SHEET:
        return _remote_sensing_task_sheet_from_native(native.payload.remote_task_sheet)
    return _dem_layer_cache_from_native(native.payload.dem_layer_cache)


def _asset_snapshot_from_native(native: _NativeCrsAssetSnapshot) -> CrsAssetSnapshot:
    return CrsAssetSnapshot(
        object_type=_native_object_type(native.object_type),
        object_id=_native_text(native.object_id),
        asset_path=_native_text(native.asset_path),
        schema_version=int(native.schema_version),
        version_tag=_native_text(native.version_tag),
        payload=_asset_snapshot_payload_from_native(native),
    )


def _workflow_asset_bundle_from_native(
    native: _NativeCrsWorkflowAssetBundle,
) -> CrsWorkflowAssetBundle:
    return CrsWorkflowAssetBundle(
        workflow_id=_native_text(native.workflow_id),
        display_name=_native_text(native.display_name),
        required_objects=_native_tokens(native.required_objects),
        output_objects=_native_tokens(native.output_objects),
        asset_ids=_native_tokens(native.asset_ids),
        compare_ready_asset_ids=_native_tokens(native.compare_ready_asset_ids),
        archive_ready_asset_ids=_native_tokens(native.archive_ready_asset_ids),
        trace_ready_asset_ids=_native_tokens(native.trace_ready_asset_ids),
        integration_targets=_native_tokens(native.integration_targets),
        missing_required_objects=_native_tokens(native.missing_required_objects),
        public_mainline_ready=bool(native.public_mainline_ready),
    )


def _workflow_freeze_record_from_native(
    native: _NativeCrsWorkflowFreezeRecord,
) -> CrsWorkflowFreezeRecord:
    return CrsWorkflowFreezeRecord(
        workflow_id=_native_text(native.workflow_id),
        display_name=_native_text(native.display_name),
        required_objects=_native_tokens(native.required_objects),
        output_objects=_native_tokens(native.output_objects),
        workspace_asset_keys=_native_tokens(native.workspace_asset_keys),
        compare_ready_asset_keys=_native_tokens(native.compare_ready_asset_keys),
        archive_ready_asset_keys=_native_tokens(native.archive_ready_asset_keys),
        trace_ready_asset_keys=_native_tokens(native.trace_ready_asset_keys),
        format_route_ids=_native_tokens(native.format_route_ids),
        temporal_contract_ids=_native_tokens(native.temporal_contract_ids),
        task_trace_report_ids=_native_tokens(native.task_trace_report_ids),
        public_sample_ids=_native_tokens(native.public_sample_ids),
        public_execution_chain_ids=_native_tokens(native.public_execution_chain_ids),
        internal_validation_chain_ids=_native_tokens(native.internal_validation_chain_ids),
        reference_relation_ids=_native_tokens(native.reference_relation_ids),
        shared_reuse_ids=_native_tokens(native.shared_reuse_ids),
        bridge_dependency_ids=_native_tokens(native.bridge_dependency_ids),
        integration_targets=_native_tokens(native.integration_targets),
        public_mainline_ready=bool(native.public_mainline_ready),
        compare_ready=bool(native.compare_ready),
        archive_ready=bool(native.archive_ready),
        trace_ready=bool(native.trace_ready),
        temporal_reference_aligned=bool(native.temporal_reference_aligned),
        task_traceability_ready=bool(native.task_traceability_ready),
        freeze_ready=bool(native.freeze_ready),
        blocking_reasons=_native_tokens(native.blocking_reasons),
    )


def _workflow_freeze_record_has_current_native_layout(record: CrsWorkflowFreezeRecord) -> bool:
    public_sample_ids = {sample.sample_id for sample in crs_public_sample_records()}
    return bool(record.public_sample_ids) and all(
        sample_id in public_sample_ids for sample_id in record.public_sample_ids
    )


def _format_route_from_native(native: _NativeCrsFormatRoute) -> CrsFormatRoute:
    return CrsFormatRoute(
        route_id=_native_text(native.route_id),
        route_kind=_native_text(native.route_kind),
        owner_id=_native_text(native.owner_id),
        display_name=_native_text(native.display_name),
        workflow_id=_native_text(native.workflow_id),
        input_formats=_native_tokens(native.input_formats),
        output_formats=_native_tokens(native.output_formats),
        boundary_version_declaration=_native_text(native.boundary_version_declaration),
        boundary_unit_declaration=_native_text(native.boundary_unit_declaration),
        boundary_encoding_declaration=_native_text(native.boundary_encoding_declaration),
        boundary_precision_declaration=_native_text(native.boundary_precision_declaration),
        integration_targets=_native_tokens(native.integration_targets),
        compare_anchor=_native_text(native.compare_anchor),
        baseline_reference=_native_text(native.baseline_reference),
    )


def _task_trace_report_from_native(native: _NativeCrsTaskTraceReport) -> CrsTaskTraceReport:
    return CrsTaskTraceReport(
        task_sheet_id=_native_text(native.task_sheet_id),
        display_name=_native_text(native.display_name),
        workflow_id=_native_text(native.workflow_id),
        scenario=_native_text(native.scenario),
        source_crs_id=_native_text(native.source_crs_id),
        target_crs_id=_native_text(native.target_crs_id),
        source_temporal_frame_id=_native_text(native.source_temporal_frame_id),
        target_temporal_frame_id=_native_text(native.target_temporal_frame_id),
        target_template_id=_native_text(native.target_template_id),
        dem_cache_id=_native_text(native.dem_cache_id),
        metadata_field_count=int(native.metadata_field_count),
        diagnostic_count=int(native.diagnostic_count),
        version_trace_count=int(native.version_trace_count),
        diagnostic_tags=_native_tokens(native.diagnostic_tags),
        version_tags=_native_tokens(native.version_tags),
        baseline_reference=_native_text(native.baseline_reference),
        latest_version_tag=_native_text(native.latest_version_tag),
        latest_evidence_asset=_native_text(native.latest_evidence_asset),
        latest_recorded_at=_native_text(native.latest_recorded_at),
        declared_input_format=_native_text(native.declared_input_format),
        source_reference_epoch=_native_text(native.source_reference_epoch),
        target_reference_epoch=_native_text(native.target_reference_epoch),
        temporal_reference_policy=_native_text(native.temporal_reference_policy),
        format_version_declaration=_native_text(native.format_version_declaration),
        unit_declaration=_native_text(native.unit_declaration),
        encoding_declaration=_native_text(native.encoding_declaration),
        precision_declaration=_native_text(native.precision_declaration),
        compare_anchor=_native_text(native.compare_anchor),
        archive_scope=_native_text(native.archive_scope),
        trace_anchor=_native_text(native.trace_anchor),
        integration_targets=_native_tokens(native.integration_targets),
        temporal_reference_aligned=bool(native.temporal_reference_aligned),
        traceable=bool(native.traceable),
    )


def _temporal_reference_contract_from_native(
    native: _NativeCrsTemporalReferenceContract,
) -> CrsTemporalReferenceContract:
    return CrsTemporalReferenceContract(
        contract_id=_native_text(native.contract_id),
        contract_kind=_native_text(native.contract_kind),
        owner_kind=_native_text(native.owner_kind),
        owner_id=_native_text(native.owner_id),
        workflow_id=_native_text(native.workflow_id),
        scenario=_native_text(native.scenario),
        source_crs_id=_native_text(native.source_crs_id) or None,
        target_crs_id=_native_text(native.target_crs_id),
        source_temporal_frame_id=_native_text(native.source_temporal_frame_id) or None,
        target_temporal_frame_id=_native_text(native.target_temporal_frame_id),
        source_reference_epoch=(
            float(native.source_reference_epoch) if native.has_source_reference_epoch else None
        ),
        target_reference_epoch=float(native.target_reference_epoch),
        temporal_reference_policy=_native_text(native.temporal_reference_policy),
        linked_template_id=_native_text(native.linked_template_id),
        linked_dem_cache_id=_native_text(native.linked_dem_cache_id),
        evidence_asset=_native_text(native.evidence_asset),
        compare_anchor=_native_text(native.compare_anchor),
        archive_scope=_native_text(native.archive_scope),
        trace_anchor=_native_text(native.trace_anchor),
        integration_targets=_native_tokens(native.integration_targets),
        alignment_status=_native_text(native.alignment_status),
    )


def _execution_chain_from_native(native: _NativeCrsExecutionChain) -> CrsExecutionChain:
    return CrsExecutionChain(
        chain_id=_native_text(native.chain_id),
        display_name=_native_text(native.display_name),
        capability_id=_native_text(native.capability_id),
        chain_kind=_native_text(native.chain_kind),
        owner_kind=_native_text(native.owner_kind),
        owner_id=_native_text(native.owner_id),
        workflow_id=_native_text(native.workflow_id),
        source_crs_id=_native_text(native.source_crs_id),
        target_crs_id=_native_text(native.target_crs_id),
        compare_anchor=_native_text(native.compare_anchor),
        trace_anchor=_native_text(native.trace_anchor),
        baseline_reference=_native_text(native.baseline_reference),
        evidence_assets=_native_tokens(native.evidence_assets),
        diagnostic_tags=_native_tokens(native.diagnostic_tags),
        shared_reuse_ids=_native_tokens(native.shared_reuse_ids),
        bridge_dependencies=_native_tokens(native.bridge_dependencies),
        current_commitment=_native_commitment(native.current_commitment),
        target_commitment=_native_commitment(native.target_commitment),
        promotion_stage=_native_stage(native.promotion_stage),
        step_count=int(native.step_count),
        compare_ready=bool(native.compare_ready),
        archive_ready=bool(native.archive_ready),
        trace_ready=bool(native.trace_ready),
        public_mainline_ready=bool(native.public_mainline_ready),
    )


def _bridge_plan_from_native(native: _NativeCrsBridgePlan) -> CrsBridgePlan:
    return CrsBridgePlan(
        bridge_id=_native_text(native.bridge_id),
        bridge_scope=_native_text(native.bridge_scope),
        allowed_stage=_native_stage(native.allowed_stage),
        replacement_plan=_native_text(native.replacement_plan),
        exit_condition=_native_text(native.exit_condition),
        validation_reference=_native_text(native.validation_reference),
    )


def _promotion_plan_from_native(native: _NativeCrsPromotionPlan) -> CrsPromotionPlan:
    return CrsPromotionPlan(
        promotion_id=_native_text(native.promotion_id),
        capability_id=_native_text(native.capability_id),
        current_commitment=_native_commitment(native.current_commitment),
        target_commitment=_native_commitment(native.target_commitment),
        promotion_stage=_native_stage(native.promotion_stage),
        required_gate_ids=_native_tokens(native.required_gates),
        evidence_assets=_native_tokens(native.evidence_assets),
        exit_condition=_native_text(native.exit_condition),
    )


def _reference_relation_from_native(
    native: _NativeCrsReferenceRelation,
) -> CrsReferenceRelation:
    return CrsReferenceRelation(
        relation_id=_native_text(native.relation_id),
        workflow_id=_native_text(native.workflow_id),
        subject_id=_native_text(native.subject_id),
        reference_profile=_native_text(native.reference_profile),
        relation_kind=_native_text(native.relation_kind),
        requirement_note=_native_text(native.requirement_note),
    )


def _promotion_readiness_from_native(
    native: _NativeCrsPromotionReadiness,
) -> CrsPromotionReadiness:
    return CrsPromotionReadiness(
        promotion_id=_native_text(native.promotion_id),
        capability_id=_native_text(native.capability_id),
        display_name=_native_text(native.display_name),
        current_commitment=_native_commitment(native.current_commitment),
        target_commitment=_native_commitment(native.target_commitment),
        promotion_stage=_native_stage(native.promotion_stage),
        required_gate_ids=_native_tokens(native.required_gate_ids),
        passed_gate_ids=_native_tokens(native.passed_gate_ids),
        missing_gate_ids=_native_tokens(native.missing_gate_ids),
        evidence_assets=_native_tokens(native.evidence_assets),
        bridge_dependency_ids=_native_tokens(native.bridge_dependency_ids),
        chain_ids=_native_tokens(native.chain_ids),
        stage_requirement_satisfied=bool(native.stage_requirement_satisfied),
        all_chains_compare_ready=bool(native.all_chains_compare_ready),
        all_chains_archive_ready=bool(native.all_chains_archive_ready),
        all_chains_trace_ready=bool(native.all_chains_trace_ready),
        ready_for_promotion=bool(native.ready_for_promotion),
        blocking_reasons=_native_tokens(native.blocking_reasons),
        next_action=_native_text(native.next_action),
    )


def _acceptance_gate_from_native(native: _NativeCrsGateEvaluation) -> CrsAcceptanceGate:
    return CrsAcceptanceGate(
        gate_id=_native_text(native.gate_id),
        dimension=_native_gate_dimension(native.dimension),
        metric_id=_native_text(native.metric_id),
        comparator=_native_text(native.comparator),
        threshold=float(native.threshold),
        observed_value=float(native.observed_value),
        unit=_native_text(native.unit),
        passed=bool(native.passed),
        evidence_assets=_native_tokens(native.evidence_assets),
        diagnostic_tag=_native_text(native.diagnostic_tag),
    )


def _acceptance_report_from_native(
    native: _NativeCrsAcceptanceReport,
    gates: Tuple[CrsAcceptanceGate, ...],
) -> CrsAcceptanceReport:
    return CrsAcceptanceReport(
        stage=_native_stage(native.stage),
        gate_count=int(native.gate_count),
        passed_gate_count=int(native.passed_gate_count),
        failed_gate_count=int(native.failed_gate_count),
        pass_ratio=float(native.pass_ratio),
        all_passed=bool(native.all_passed),
        gates=gates,
    )


def _freeze_summary_from_native(native: _NativeCrsFreezeSummary) -> CrsFreezeSummary:
    return CrsFreezeSummary(
        packet=_native_text(native.packet_id),
        stage=_native_stage(native.stage),
        public_capability_count=int(native.public_capability_count),
        internal_capability_count=int(native.internal_capability_count),
        compare_ready_asset_count=int(native.compare_ready_asset_count),
        archive_ready_asset_count=int(native.archive_ready_asset_count),
        traceable_task_sheet_count=int(native.traceable_task_sheet_count),
        formal_object_count=int(native.formal_object_count),
        workflow_count=int(native.workflow_count),
        stage_delivery_count=int(native.stage_delivery_count),
        public_sample_count=int(native.public_sample_count),
        bridge_plan_count=int(native.bridge_plan_count),
        promotion_plan_count=int(native.promotion_plan_count),
        all_acceptance_passed=bool(native.all_acceptance_passed),
        all_core_formats_covered=bool(native.all_core_formats_covered),
    )


def _native_ellipsoid_lookup(crs_id: str) -> Optional[CrsEllipsoid]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_ellipsoid_lookup_by_crs", None)
    if lookup_fn is None:
        return None
    result = _NativeCrsEllipsoid()
    status = int(lookup_fn(crs_id.encode("utf-8"), ctypes.byref(result)))
    if status != _HALA_OK:
        return None
    return _ellipsoid_from_native(result)


def _native_geodesic_inverse(
    crs_id: str,
    start_latitude_deg: float,
    start_longitude_deg: float,
    end_latitude_deg: float,
    end_longitude_deg: float,
) -> Optional[CrsGeodesicInverseResult]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    inverse_fn = getattr(lib, "hala_gis_crs_geodesic_inverse", None)
    if inverse_fn is None:
        return None
    result = _NativeCrsGeodesicInverseResult()
    status = int(
        inverse_fn(
            crs_id.encode("utf-8"),
            ctypes.c_double(start_latitude_deg),
            ctypes.c_double(start_longitude_deg),
            ctypes.c_double(end_latitude_deg),
            ctypes.c_double(end_longitude_deg),
            ctypes.byref(result),
        )
    )
    if status != _HALA_OK:
        return None
    return _geodesic_inverse_from_native(result)


def _native_geodesic_forward(
    crs_id: str,
    start_latitude_deg: float,
    start_longitude_deg: float,
    forward_azimuth_deg: float,
    distance_m: float,
) -> Optional[CrsGeodesicForwardResult]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    forward_fn = getattr(lib, "hala_gis_crs_geodesic_forward", None)
    if forward_fn is None:
        return None
    result = _NativeCrsGeodesicForwardResult()
    status = int(
        forward_fn(
            crs_id.encode("utf-8"),
            ctypes.c_double(start_latitude_deg),
            ctypes.c_double(start_longitude_deg),
            ctypes.c_double(forward_azimuth_deg),
            ctypes.c_double(distance_m),
            ctypes.byref(result),
        )
    )
    if status != _HALA_OK:
        return None
    return _geodesic_forward_from_native(result)


def _native_seven_parameter_apply(
    transform: CrsSevenParameterTransform,
    input_point: CrsCartesianPoint,
) -> Optional[CrsSevenParameterResult]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    apply_fn = getattr(lib, "hala_gis_crs_seven_parameter_apply", None)
    if apply_fn is None:
        return None
    native_transform = _NativeCrsSevenParameter(
        transform_id=transform.transform_id.encode("utf-8"),
        translation_x_m=float(transform.translation_x_m),
        translation_y_m=float(transform.translation_y_m),
        translation_z_m=float(transform.translation_z_m),
        rotation_x_arcsec=float(transform.rotation_x_arcsec),
        rotation_y_arcsec=float(transform.rotation_y_arcsec),
        rotation_z_arcsec=float(transform.rotation_z_arcsec),
        scale_ppm=float(transform.scale_ppm),
        diagnostic_tag=transform.diagnostic_tag.encode("utf-8"),
    )
    native_input = _NativeCrsCartesianPoint(
        x_m=float(input_point.x_m),
        y_m=float(input_point.y_m),
        z_m=float(input_point.z_m),
    )
    result = _NativeCrsSevenParameterResult()
    status = int(
        apply_fn(
            ctypes.byref(native_transform),
            ctypes.byref(native_input),
            ctypes.byref(result),
        )
    )
    if status != _HALA_OK:
        return None
    return _seven_parameter_result_from_native(result)


@lru_cache(maxsize=1)
def _native_grid_correction_records() -> Tuple[CrsGridCorrectionGrid, ...]:
    lib = _load_native_crs_lib()
    if lib is None:
        return ()
    count_fn = getattr(lib, "hala_gis_crs_grid_correction_count", None)
    get_fn = getattr(lib, "hala_gis_crs_grid_correction_get", None)
    if count_fn is None or get_fn is None:
        return ()
    count = int(count_fn())
    records = []
    for index in range(max(count, 0)):
        ptr = get_fn(index)
        if ptr:
            records.append(_grid_record_from_native(ptr.contents))
    return tuple(records)


def _native_grid_correction_lookup(grid_id: str) -> Optional[CrsGridCorrectionGrid]:
    for grid in _native_grid_correction_records():
        if grid.grid_id == grid_id:
            return grid
    return None


def _native_grid_correction_apply_by_id(
    grid_id: str,
    input_point: CrsCartesianPoint,
) -> Optional[CrsGridCorrectionResult]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_grid_correction_lookup", None)
    apply_fn = getattr(lib, "hala_gis_crs_grid_correction_apply", None)
    if lookup_fn is None or apply_fn is None:
        return None
    grid_ptr = lookup_fn(grid_id.encode("utf-8"))
    if not grid_ptr:
        return None
    native_input = _NativeCrsCartesianPoint(
        x_m=float(input_point.x_m),
        y_m=float(input_point.y_m),
        z_m=float(input_point.z_m),
    )
    result = _NativeCrsGridCorrectionResult()
    status = int(apply_fn(grid_ptr, ctypes.byref(native_input), ctypes.byref(result)))
    if status != _HALA_OK:
        return None
    return _grid_correction_result_from_native(result)


def _native_projection_trace_build(
    source_crs_id: str,
    target_crs_id: str,
    workflow_id: str,
) -> Optional[CrsProjectionTrace]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    build_fn = getattr(lib, "hala_gis_crs_projection_trace_build", None)
    if build_fn is None:
        return None
    result = _NativeCrsProjectionTrace()
    status = int(
        build_fn(
            source_crs_id.encode("utf-8"),
            target_crs_id.encode("utf-8"),
            workflow_id.encode("utf-8"),
            ctypes.byref(result),
        )
    )
    if status != _HALA_OK:
        return None
    return _projection_trace_from_native(result)


def _native_projection_trace_build_for_task_sheet(task_sheet_id: str) -> Optional[CrsProjectionTrace]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    build_fn = getattr(lib, "hala_gis_crs_projection_trace_build_for_task_sheet", None)
    if build_fn is None:
        return None
    result = _NativeCrsProjectionTrace()
    status = int(
        build_fn(
            task_sheet_id.encode("utf-8"),
            ctypes.byref(result),
        )
    )
    if status != _HALA_OK:
        return None
    return _projection_trace_from_native(result)


def _native_format_text(symbol_name: str, native_value: ctypes.Structure) -> Optional[str]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    format_fn = getattr(lib, symbol_name, None)
    if format_fn is None:
        return None
    try:
        buffer = ctypes.create_string_buffer(_CRS_FORMAT_BUFFER_CAP)
        status = int(format_fn(ctypes.byref(native_value), buffer, len(buffer)))
        if status != _HALA_OK:
            return None
        return buffer.value.decode("utf-8", errors="replace")
    except Exception:
        return None


def _native_crs_geodesic_inverse_format(result: CrsGeodesicInverseResult) -> Optional[str]:
    native_result = _NativeCrsGeodesicInverseResult(
        crs_id=result.crs_id.encode("utf-8"),
        ellipsoid_id=result.ellipsoid_id.encode("utf-8"),
        distance_m=float(result.distance_m),
        forward_azimuth_deg=float(result.forward_azimuth_deg),
        reverse_azimuth_deg=float(result.reverse_azimuth_deg),
        iteration_count=int(result.iteration_count),
        converged=int(bool(result.converged)),
        residual=float(result.residual),
        diagnostic_tag=result.diagnostic_tag.encode("utf-8"),
    )
    return _native_format_text("hala_gis_crs_geodesic_inverse_format", native_result)


def _native_crs_geodesic_forward_format(result: CrsGeodesicForwardResult) -> Optional[str]:
    native_result = _NativeCrsGeodesicForwardResult(
        crs_id=result.crs_id.encode("utf-8"),
        ellipsoid_id=result.ellipsoid_id.encode("utf-8"),
        end_latitude_deg=float(result.end_latitude_deg),
        end_longitude_deg=float(result.end_longitude_deg),
        end_azimuth_deg=float(result.end_azimuth_deg),
        iteration_count=int(result.iteration_count),
        converged=int(bool(result.converged)),
        residual=float(result.residual),
        diagnostic_tag=result.diagnostic_tag.encode("utf-8"),
    )
    return _native_format_text("hala_gis_crs_geodesic_forward_format", native_result)


def _native_crs_seven_parameter_result_format(
    result: CrsSevenParameterResult,
) -> Optional[str]:
    native_result = _NativeCrsSevenParameterResult(
        transform_id=result.transform_id.encode("utf-8"),
        output_point=_native_cartesian_point_value(result.output_point),
        scale_factor=float(result.scale_factor),
        diagnostic_tag=result.diagnostic_tag.encode("utf-8"),
    )
    return _native_format_text("hala_gis_crs_seven_parameter_result_format", native_result)


def _native_crs_grid_correction_result_format(
    result: CrsGridCorrectionResult,
) -> Optional[str]:
    native_result = _NativeCrsGridCorrectionResult(
        grid_id=result.grid_id.encode("utf-8"),
        input_point=_native_cartesian_point_value(result.input_point),
        output_point=_native_cartesian_point_value(result.output_point),
        offset_x_m=float(result.offset_x_m),
        offset_y_m=float(result.offset_y_m),
        offset_z_m=float(result.offset_z_m),
        normalized_column=float(result.normalized_column),
        normalized_row=float(result.normalized_row),
        cell_column=int(result.cell_column),
        cell_row=int(result.cell_row),
        interpolation_method=result.interpolation_method.encode("utf-8"),
        diagnostic_tag=result.diagnostic_tag.encode("utf-8"),
    )
    return _native_format_text("hala_gis_crs_grid_correction_result_format", native_result)


def _native_crs_projection_trace_format(trace: CrsProjectionTrace) -> Optional[str]:
    native_trace = _NativeCrsProjectionTrace(
        source_crs_id=trace.source_crs_id.encode("utf-8"),
        target_crs_id=trace.target_crs_id.encode("utf-8"),
        workflow_id=trace.workflow_id.encode("utf-8"),
        task_sheet_id=(trace.task_sheet_id or "").encode("utf-8"),
        baseline_group=trace.baseline_group.encode("utf-8"),
        source_pipeline=trace.source_pipeline.encode("utf-8"),
        target_pipeline=trace.target_pipeline.encode("utf-8"),
        evidence_asset=trace.evidence_asset.encode("utf-8"),
        diagnostic_tag=trace.diagnostic_tag.encode("utf-8"),
        step_count=int(trace.step_count),
        uses_geodesic=int(bool(trace.uses_geodesic)),
        uses_seven_parameter=int(bool(trace.uses_seven_parameter)),
        uses_grid_correction=int(bool(trace.uses_grid_correction)),
        uses_projection=int(bool(trace.uses_projection)),
        public_mainline_ready=int(bool(trace.public_mainline_ready)),
    )
    return _native_format_text("hala_gis_crs_projection_trace_format", native_trace)


def _native_crs_remote_task_sheet_format(
    task_sheet: CrsRemoteSensingTaskSheet,
) -> Optional[str]:
    native_value = _native_crs_remote_task_sheet_value(task_sheet)
    return _native_format_text("hala_gis_crs_remote_task_sheet_format", native_value[0])


def _native_crs_workflow_asset_bundle_format(
    bundle: CrsWorkflowAssetBundle,
) -> Optional[str]:
    native_bundle = _NativeCrsWorkflowAssetBundle(
        workflow_id=bundle.workflow_id.encode("utf-8"),
        display_name=bundle.display_name.encode("utf-8"),
        required_objects=_format_token_string(bundle.required_objects).encode("utf-8"),
        output_objects=_format_token_string(bundle.output_objects).encode("utf-8"),
        asset_ids=_format_token_string(bundle.asset_ids).encode("utf-8"),
        compare_ready_asset_ids=_format_token_string(bundle.compare_ready_asset_ids).encode("utf-8"),
        archive_ready_asset_ids=_format_token_string(bundle.archive_ready_asset_ids).encode("utf-8"),
        trace_ready_asset_ids=_format_token_string(bundle.trace_ready_asset_ids).encode("utf-8"),
        integration_targets=_format_token_string(bundle.integration_targets).encode("utf-8"),
        missing_required_objects=_format_token_string(bundle.missing_required_objects).encode("utf-8"),
        public_mainline_ready=int(bool(bundle.public_mainline_ready)),
    )
    return _native_format_text("hala_gis_crs_workflow_asset_bundle_format", native_bundle)


def _native_crs_workspace_asset_format(
    asset: CrsWorkspaceAsset,
) -> Optional[str]:
    native_asset = _NativeCrsWorkspaceAsset(
        object_type=_native_object_type_code(asset.object_type),
        object_id=asset.object_id.encode("utf-8"),
        display_name=asset.display_name.encode("utf-8"),
        asset_path=asset.asset_path.encode("utf-8"),
        commitment=_native_commitment_code(asset.commitment),
        reuse_workflows=_format_token_string(asset.reuse_workflows).encode("utf-8"),
        integration_targets=_format_token_string(asset.integration_targets).encode("utf-8"),
        compare_anchor=asset.compare_anchor.encode("utf-8"),
        archive_scope=asset.archive_scope.encode("utf-8"),
        trace_anchor=asset.trace_anchor.encode("utf-8"),
    )
    return _native_format_text("hala_gis_crs_workspace_asset_format", native_asset)


def _native_crs_workspace_entry_format(
    entry: CrsWorkspaceEntry,
) -> Optional[str]:
    coverage = crs_workspace_coverage()
    native_entry = _NativeCrsWorkspaceEntry(
        entry_id=entry.entry_id.encode("utf-8"),
        display_name=entry.display_name.encode("utf-8"),
        focus_workflows=_format_token_string(entry.focus_workflows).encode("utf-8"),
        view_modes=_format_token_string(entry.view_modes).encode("utf-8"),
        compare_ready_assets=_format_token_string(entry.compare_ready_assets).encode("utf-8"),
        archive_ready_assets=_format_token_string(entry.archive_ready_assets).encode("utf-8"),
        formal_asset_manifest=_format_token_string(
            tuple(f"{key}={value}" for key, value in entry.formal_asset_manifest.items())
        ).encode("utf-8"),
        formal_asset_manifest_keys=_format_token_string(
            tuple(entry.formal_asset_manifest.keys())
        ).encode("utf-8"),
        acceptance_report_source=entry.acceptance_report_source.encode("utf-8"),
        workspace_asset_count=int(coverage.workspace_asset_count),
        compare_ready_asset_count=int(coverage.compare_ready_asset_count),
        archive_ready_asset_count=int(coverage.archive_ready_asset_count),
        trace_ready_asset_count=int(coverage.trace_ready_asset_count),
        all_workspace_assets_compare_ready=int(bool(coverage.all_workspace_assets_compare_ready)),
        all_workspace_assets_archive_ready=int(bool(coverage.all_workspace_assets_archive_ready)),
        all_task_sheets_trace_ready=int(bool(coverage.all_task_sheets_trace_ready)),
    )
    return _native_format_text("hala_gis_crs_workspace_entry_format", native_entry)


def _native_crs_workflow_freeze_record_format(
    record: CrsWorkflowFreezeRecord,
) -> Optional[str]:
    native_record = _NativeCrsWorkflowFreezeRecord(
        workflow_id=record.workflow_id.encode("utf-8"),
        display_name=record.display_name.encode("utf-8"),
        required_objects=_format_token_string(record.required_objects).encode("utf-8"),
        output_objects=_format_token_string(record.output_objects).encode("utf-8"),
        workspace_asset_keys=_format_token_string(record.workspace_asset_keys).encode("utf-8"),
        compare_ready_asset_keys=_format_token_string(record.compare_ready_asset_keys).encode("utf-8"),
        archive_ready_asset_keys=_format_token_string(record.archive_ready_asset_keys).encode("utf-8"),
        trace_ready_asset_keys=_format_token_string(record.trace_ready_asset_keys).encode("utf-8"),
        format_route_ids=_format_token_string(record.format_route_ids).encode("utf-8"),
        temporal_contract_ids=_format_token_string(record.temporal_contract_ids).encode("utf-8"),
        task_trace_report_ids=_format_token_string(record.task_trace_report_ids).encode("utf-8"),
        public_sample_ids=_format_token_string(record.public_sample_ids).encode("utf-8"),
        public_execution_chain_ids=_format_token_string(record.public_execution_chain_ids).encode("utf-8"),
        internal_validation_chain_ids=_format_token_string(record.internal_validation_chain_ids).encode("utf-8"),
        reference_relation_ids=_format_token_string(record.reference_relation_ids).encode("utf-8"),
        shared_reuse_ids=_format_token_string(record.shared_reuse_ids).encode("utf-8"),
        bridge_dependency_ids=_format_token_string(record.bridge_dependency_ids).encode("utf-8"),
        integration_targets=_format_token_string(record.integration_targets).encode("utf-8"),
        public_mainline_ready=int(bool(record.public_mainline_ready)),
        compare_ready=int(bool(record.compare_ready)),
        archive_ready=int(bool(record.archive_ready)),
        trace_ready=int(bool(record.trace_ready)),
        temporal_reference_aligned=int(bool(record.temporal_reference_aligned)),
        task_traceability_ready=int(bool(record.task_traceability_ready)),
        freeze_ready=int(bool(record.freeze_ready)),
        blocking_reasons=_format_token_string(record.blocking_reasons).encode("utf-8"),
    )
    native_text = _native_format_text("hala_gis_crs_workflow_freeze_record_format", native_record)
    if native_text is not None and "public_sample_ids=" in native_text:
        return native_text
    return None


def _native_crs_workspace_coverage_format(
    coverage: CrsWorkspaceCoverage,
) -> Optional[str]:
    native_coverage = _NativeCrsWorkspaceCoverage(
        entry_id=coverage.entry_id.encode("utf-8"),
        workspace_asset_count=int(coverage.workspace_asset_count),
        compare_ready_asset_count=int(coverage.compare_ready_asset_count),
        archive_ready_asset_count=int(coverage.archive_ready_asset_count),
        trace_ready_asset_count=int(coverage.trace_ready_asset_count),
        all_workspace_assets_compare_ready=int(bool(coverage.all_workspace_assets_compare_ready)),
        all_workspace_assets_archive_ready=int(bool(coverage.all_workspace_assets_archive_ready)),
        all_task_sheets_trace_ready=int(bool(coverage.all_task_sheets_trace_ready)),
    )
    return _native_format_text("hala_gis_crs_workspace_coverage_format", native_coverage)


def _native_crs_execution_chain_format(
    chain: CrsExecutionChain,
) -> Optional[str]:
    native_chain = _NativeCrsExecutionChain(
        chain_id=chain.chain_id.encode("utf-8"),
        display_name=chain.display_name.encode("utf-8"),
        capability_id=chain.capability_id.encode("utf-8"),
        chain_kind=chain.chain_kind.encode("utf-8"),
        owner_kind=chain.owner_kind.encode("utf-8"),
        owner_id=chain.owner_id.encode("utf-8"),
        workflow_id=chain.workflow_id.encode("utf-8"),
        source_crs_id=chain.source_crs_id.encode("utf-8"),
        target_crs_id=chain.target_crs_id.encode("utf-8"),
        compare_anchor=chain.compare_anchor.encode("utf-8"),
        trace_anchor=chain.trace_anchor.encode("utf-8"),
        baseline_reference=chain.baseline_reference.encode("utf-8"),
        evidence_assets=_format_token_string(chain.evidence_assets).encode("utf-8"),
        diagnostic_tags=_format_token_string(chain.diagnostic_tags).encode("utf-8"),
        shared_reuse_ids=_format_token_string(chain.shared_reuse_ids).encode("utf-8"),
        bridge_dependencies=_format_token_string(chain.bridge_dependencies).encode("utf-8"),
        current_commitment=_native_commitment_code(chain.current_commitment),
        target_commitment=_native_commitment_code(chain.target_commitment),
        promotion_stage=_native_stage_code(chain.promotion_stage),
        step_count=int(chain.step_count),
        compare_ready=int(bool(chain.compare_ready)),
        archive_ready=int(bool(chain.archive_ready)),
        trace_ready=int(bool(chain.trace_ready)),
        public_mainline_ready=int(bool(chain.public_mainline_ready)),
    )
    return _native_format_text("hala_gis_crs_execution_chain_format", native_chain)


def _native_crs_promotion_readiness_format(
    readiness: CrsPromotionReadiness,
) -> Optional[str]:
    native_readiness = _NativeCrsPromotionReadiness(
        promotion_id=readiness.promotion_id.encode("utf-8"),
        capability_id=readiness.capability_id.encode("utf-8"),
        display_name=readiness.display_name.encode("utf-8"),
        current_commitment=_native_commitment_code(readiness.current_commitment),
        target_commitment=_native_commitment_code(readiness.target_commitment),
        promotion_stage=_native_stage_code(readiness.promotion_stage),
        required_gate_ids=_format_token_string(readiness.required_gate_ids).encode("utf-8"),
        passed_gate_ids=_format_token_string(readiness.passed_gate_ids).encode("utf-8"),
        missing_gate_ids=_format_token_string(readiness.missing_gate_ids).encode("utf-8"),
        evidence_assets=_format_token_string(readiness.evidence_assets).encode("utf-8"),
        bridge_dependency_ids=_format_token_string(readiness.bridge_dependency_ids).encode("utf-8"),
        chain_ids=_format_token_string(readiness.chain_ids).encode("utf-8"),
        stage_requirement_satisfied=int(bool(readiness.stage_requirement_satisfied)),
        all_chains_compare_ready=int(bool(readiness.all_chains_compare_ready)),
        all_chains_archive_ready=int(bool(readiness.all_chains_archive_ready)),
        all_chains_trace_ready=int(bool(readiness.all_chains_trace_ready)),
        ready_for_promotion=int(bool(readiness.ready_for_promotion)),
        blocking_reasons=_format_token_string(readiness.blocking_reasons).encode("utf-8"),
        next_action=readiness.next_action.encode("utf-8"),
    )
    return _native_format_text("hala_gis_crs_promotion_readiness_format", native_readiness)


def _native_crs_freeze_summary_format(
    summary: CrsFreezeSummary,
) -> Optional[str]:
    native_summary = _NativeCrsFreezeSummary(
        packet_id=summary.packet.encode("utf-8"),
        stage=_native_stage_code(summary.stage),
        public_capability_count=int(summary.public_capability_count),
        internal_capability_count=int(summary.internal_capability_count),
        compare_ready_asset_count=int(summary.compare_ready_asset_count),
        archive_ready_asset_count=int(summary.archive_ready_asset_count),
        traceable_task_sheet_count=int(summary.traceable_task_sheet_count),
        formal_object_count=int(summary.formal_object_count),
        workflow_count=int(summary.workflow_count),
        stage_delivery_count=int(summary.stage_delivery_count),
        public_sample_count=int(summary.public_sample_count),
        bridge_plan_count=int(summary.bridge_plan_count),
        promotion_plan_count=int(summary.promotion_plan_count),
        all_acceptance_passed=int(bool(summary.all_acceptance_passed)),
        all_core_formats_covered=int(bool(summary.all_core_formats_covered)),
    )
    return _native_format_text("hala_gis_crs_freeze_summary_format", native_summary)


def _native_crs_freeze_readiness_report_format(
    report: CrsFreezeReadinessReport,
) -> Optional[str]:
    native_report = _NativeCrsFreezeReadinessReport(
        packet_id=report.packet.encode("utf-8"),
        stage=_native_stage_code(report.stage),
        status=report.status.encode("utf-8"),
        public_capability_count=int(report.public_capability_count),
        internal_capability_count=int(report.internal_capability_count),
        formal_object_count=int(report.formal_object_count),
        workflow_count=int(report.workflow_count),
        stage_delivery_count=int(report.stage_delivery_count),
        public_sample_count=int(report.public_sample_count),
        bridge_plan_count=int(report.bridge_plan_count),
        promotion_plan_count=int(report.promotion_plan_count),
        compare_ready_asset_count=int(report.compare_ready_asset_count),
        archive_ready_asset_count=int(report.archive_ready_asset_count),
        traceable_task_sheet_count=int(report.traceable_task_sheet_count),
        workflow_bundle_count=int(report.workflow_bundle_count),
        covered_core_formats=_format_token_string(report.covered_core_formats).encode("utf-8"),
        missing_core_formats=_format_token_string(report.missing_core_formats).encode("utf-8"),
        missing_required_objects=_format_token_string(report.missing_required_objects).encode("utf-8"),
        all_acceptance_passed=int(bool(report.all_acceptance_passed)),
        all_core_formats_covered=int(bool(report.all_core_formats_covered)),
        all_view_modes_covered=int(bool(report.all_view_modes_covered)),
        blocking_reasons=_format_token_string(report.blocking_reasons).encode("utf-8"),
    )
    return _native_format_text("hala_gis_crs_freeze_readiness_report_format", native_report)


@lru_cache(maxsize=1)
def _native_crs_registry_entry_records() -> Tuple[CrsRegistryEntry, ...]:
    lib = _load_native_crs_lib()
    if lib is None:
        return ()
    count_fn = getattr(lib, "hala_gis_crs_registry_count", None)
    get_fn = getattr(lib, "hala_gis_crs_registry_get", None)
    if count_fn is None or get_fn is None:
        return ()
    try:
        count = int(count_fn())
        records = []
        for index in range(max(count, 0)):
            ptr = get_fn(index)
            if not ptr:
                return ()
            records.append(_registry_entry_from_native(ptr.contents))
        return tuple(records)
    except Exception:
        return ()


@lru_cache(maxsize=None)
def _native_crs_registry_entry_record_lookup(crs_id: str) -> Optional[CrsRegistryEntry]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_registry_lookup", None)
    if lookup_fn is None:
        return None
    try:
        ptr = lookup_fn(crs_id.encode("utf-8"))
        if not ptr:
            return None
        return _registry_entry_from_native(ptr.contents)
    except Exception:
        return None


def _python_crs_registry_compare(left_crs_id: str, right_crs_id: str) -> CrsRegistryDiff:
    left_entry = crs_registry_entry_record_lookup(left_crs_id)
    right_entry = crs_registry_entry_record_lookup(right_crs_id)
    if left_entry is None:
        raise ValueError(f"unknown CRS {left_crs_id}")
    if right_entry is None:
        raise ValueError(f"unknown CRS {right_crs_id}")

    same_datum = left_entry.datum_id == right_entry.datum_id
    same_temporal_frame = left_entry.temporal_frame_id == right_entry.temporal_frame_id
    same_coordinate_kind = left_entry.coordinate_kind == right_entry.coordinate_kind
    same_unit = left_entry.unit_name == right_entry.unit_name
    same_axis_count = left_entry.axis_count == right_entry.axis_count
    accuracy_gap_m = abs(left_entry.measurement_accuracy_m - right_entry.measurement_accuracy_m)
    epoch_gap_years = abs(left_entry.reference_epoch - right_entry.reference_epoch)

    compatibility_score = 0.0
    compatibility_score += 25.0 if same_datum else 0.0
    compatibility_score += 20.0 if same_temporal_frame else 0.0
    compatibility_score += 15.0 if same_coordinate_kind else 0.0
    compatibility_score += 15.0 if same_unit else 0.0
    compatibility_score += 15.0 if same_axis_count else 0.0
    compatibility_score += 10.0 if left_entry.comparison_group == right_entry.comparison_group else 0.0
    compatibility_score -= accuracy_gap_m * 5.0
    compatibility_score -= epoch_gap_years * 0.5
    compatibility_score = max(0.0, min(100.0, compatibility_score))

    return CrsRegistryDiff(
        left_crs_id=left_entry.crs_id,
        right_crs_id=right_entry.crs_id,
        same_datum=same_datum,
        same_temporal_frame=same_temporal_frame,
        same_coordinate_kind=same_coordinate_kind,
        same_unit=same_unit,
        same_axis_count=same_axis_count,
        accuracy_gap_m=accuracy_gap_m,
        epoch_gap_years=epoch_gap_years,
        compatibility_score=compatibility_score,
        compare_basis=_registry_diff_compare_basis(left_entry.crs_id, right_entry.crs_id),
    )


def _native_crs_registry_compare(
    left_crs_id: str,
    right_crs_id: str,
) -> Optional[CrsRegistryDiff]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    compare_fn = getattr(lib, "hala_gis_crs_registry_compare", None)
    if compare_fn is None:
        return None
    try:
        native = _NativeCrsRegistryDiff()
        status = int(
            compare_fn(
                left_crs_id.encode("utf-8"),
                right_crs_id.encode("utf-8"),
                ctypes.byref(native),
            )
        )
        if status != _HALA_OK:
            return None
        return _registry_diff_from_native(native)
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_crs_survey_area_template_records() -> Tuple[CrsSurveyAreaTemplate, ...]:
    lib = _load_native_crs_lib()
    if lib is None:
        return ()
    count_fn = getattr(lib, "hala_gis_crs_survey_area_template_count", None)
    get_fn = getattr(lib, "hala_gis_crs_survey_area_template_get", None)
    if count_fn is None or get_fn is None:
        return ()
    try:
        count = int(count_fn())
        records = []
        for index in range(max(count, 0)):
            ptr = get_fn(index)
            if not ptr:
                return ()
            records.append(_survey_area_template_from_native(ptr.contents))
        return tuple(records)
    except Exception:
        return ()


@lru_cache(maxsize=None)
def _native_crs_survey_area_template_record_lookup(
    template_id: str,
) -> Optional[CrsSurveyAreaTemplate]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_survey_area_template_lookup", None)
    if lookup_fn is None:
        return None
    try:
        ptr = lookup_fn(template_id.encode("utf-8"))
        if not ptr:
            return None
        return _survey_area_template_from_native(ptr.contents)
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_crs_dem_layer_cache_records() -> Tuple[CrsDemLayerCache, ...]:
    lib = _load_native_crs_lib()
    if lib is None:
        return ()
    count_fn = getattr(lib, "hala_gis_crs_dem_layer_cache_count", None)
    get_fn = getattr(lib, "hala_gis_crs_dem_layer_cache_get", None)
    if count_fn is None or get_fn is None:
        return ()
    try:
        count = int(count_fn())
        records = []
        for index in range(max(count, 0)):
            ptr = get_fn(index)
            if not ptr:
                return ()
            records.append(_dem_layer_cache_from_native(ptr.contents))
        return tuple(records)
    except Exception:
        return ()


@lru_cache(maxsize=None)
def _native_crs_dem_layer_cache_record_lookup(
    cache_id: str,
) -> Optional[CrsDemLayerCache]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_dem_layer_cache_lookup", None)
    if lookup_fn is None:
        return None
    try:
        ptr = lookup_fn(cache_id.encode("utf-8"))
        if not ptr:
            return None
        return _dem_layer_cache_from_native(ptr.contents)
    except Exception:
        return None


def _native_crs_dem_layer_cache_validate(cache: CrsDemLayerCache) -> Optional[bool]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    validate_fn = getattr(lib, "hala_gis_crs_dem_layer_cache_validate", None)
    if validate_fn is None:
        return None
    try:
        native_cache, native_level_array, text_refs, level_refs = _native_crs_dem_layer_cache_value(
            cache
        )
        status = int(validate_fn(ctypes.byref(native_cache)))
        if status == _HALA_OK:
            return True
        if status == _HALA_ERR_INVALID_ARG:
            return False
    except Exception:
        return None
    return None


def _native_crs_dem_layer_cache_format(cache: CrsDemLayerCache) -> Optional[str]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    format_fn = getattr(lib, "hala_gis_crs_dem_layer_cache_format", None)
    if format_fn is None:
        return None
    try:
        native_cache, native_level_array, text_refs, level_refs = _native_crs_dem_layer_cache_value(
            cache
        )
        buffer = ctypes.create_string_buffer(_CRS_FORMAT_BUFFER_CAP)
        status = int(format_fn(ctypes.byref(native_cache), buffer, len(buffer)))
        if status != _HALA_OK:
            return None
        return buffer.value.decode("utf-8", errors="replace")
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_crs_remote_sensing_task_sheet_records() -> Tuple[CrsRemoteSensingTaskSheet, ...]:
    lib = _load_native_crs_lib()
    if lib is None:
        return ()
    count_fn = getattr(lib, "hala_gis_crs_remote_task_sheet_count", None)
    get_fn = getattr(lib, "hala_gis_crs_remote_task_sheet_get", None)
    if count_fn is None or get_fn is None:
        return ()
    try:
        count = int(count_fn())
        records = []
        for index in range(max(count, 0)):
            ptr = get_fn(index)
            if not ptr:
                return ()
            records.append(_remote_sensing_task_sheet_from_native(ptr.contents))
        return tuple(records)
    except Exception:
        return ()


@lru_cache(maxsize=None)
def _native_crs_remote_sensing_task_sheet_record_lookup(
    task_sheet_id: str,
) -> Optional[CrsRemoteSensingTaskSheet]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_remote_task_sheet_lookup", None)
    if lookup_fn is None:
        return None
    try:
        ptr = lookup_fn(task_sheet_id.encode("utf-8"))
        if not ptr:
            return None
        return _remote_sensing_task_sheet_from_native(ptr.contents)
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_workspace_asset_records() -> Tuple[CrsWorkspaceAsset, ...]:
    lib = _load_native_crs_lib()
    if lib is None:
        return ()
    count_fn = getattr(lib, "hala_gis_crs_workspace_asset_count", None)
    get_fn = getattr(lib, "hala_gis_crs_workspace_asset_get", None)
    if count_fn is None or get_fn is None:
        return ()
    try:
        count = int(count_fn())
        records = []
        for index in range(max(count, 0)):
            result = _NativeCrsWorkspaceAsset()
            status = int(get_fn(index, ctypes.byref(result)))
            if status != _HALA_OK:
                return ()
            records.append(_workspace_asset_from_native(result))
        return tuple(records)
    except Exception:
        return ()


def _native_workspace_asset_lookup(
    object_type: CrsObjectType | str,
    object_id: str,
) -> Optional[CrsWorkspaceAsset]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_workspace_asset_lookup", None)
    if lookup_fn is None:
        return None
    try:
        result = _NativeCrsWorkspaceAsset()
        status = int(
            lookup_fn(
                _native_object_type_code(object_type),
                object_id.encode("utf-8"),
                ctypes.byref(result),
            )
        )
        if status != _HALA_OK:
            return None
        return _workspace_asset_from_native(result)
    except Exception:
        return None


@lru_cache(maxsize=None)
def _native_workspace_assets_for_workflow(
    workflow_id: str,
) -> Optional[Tuple[CrsWorkspaceAsset, ...]]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    count_fn = getattr(lib, "hala_gis_crs_workflow_asset_count", None)
    get_fn = getattr(lib, "hala_gis_crs_workflow_asset_get", None)
    if count_fn is None or get_fn is None:
        return None
    try:
        encoded_workflow_id = workflow_id.encode("utf-8")
        count = ctypes.c_int32()
        status = int(count_fn(encoded_workflow_id, ctypes.byref(count)))
        if status != _HALA_OK:
            return None
        records = []
        for index in range(max(int(count.value), 0)):
            result = _NativeCrsWorkspaceAsset()
            status = int(get_fn(encoded_workflow_id, index, ctypes.byref(result)))
            if status != _HALA_OK:
                return None
            records.append(_workspace_asset_from_native(result))
        return tuple(records)
    except Exception:
        return None


@lru_cache(maxsize=None)
def _native_format_routes_for_workflow(
    workflow_id: str,
) -> Optional[Tuple[CrsFormatRoute, ...]]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    count_fn = getattr(lib, "hala_gis_crs_format_route_count_for_workflow", None)
    get_fn = getattr(lib, "hala_gis_crs_format_route_get_for_workflow", None)
    if count_fn is None or get_fn is None:
        return None
    try:
        encoded_workflow_id = workflow_id.encode("utf-8")
        count = ctypes.c_int32()
        status = int(count_fn(encoded_workflow_id, ctypes.byref(count)))
        if status != _HALA_OK:
            return None
        records = []
        for index in range(max(int(count.value), 0)):
            result = _NativeCrsFormatRoute()
            status = int(get_fn(encoded_workflow_id, index, ctypes.byref(result)))
            if status != _HALA_OK:
                return None
            records.append(_format_route_from_native(result))
        return tuple(records)
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_archive_records() -> Tuple[CrsArchiveRecord, ...]:
    lib = _load_native_crs_lib()
    if lib is None:
        return ()
    count_fn = getattr(lib, "hala_gis_crs_archive_record_count", None)
    get_fn = getattr(lib, "hala_gis_crs_archive_record_get", None)
    if count_fn is None or get_fn is None:
        return ()
    try:
        workspace_asset_by_key = {
            _workspace_asset_key(asset.object_type, asset.object_id): asset
            for asset in _native_workspace_asset_records()
        }
        count = int(count_fn())
        records = []
        for index in range(max(count, 0)):
            result = _NativeCrsArchiveRecord()
            status = int(get_fn(index, ctypes.byref(result)))
            if status != _HALA_OK:
                return ()
            object_type = _native_object_type(result.object_type)
            object_id = _native_text(result.object_id)
            records.append(
                _archive_record_from_native(
                    result,
                    workspace_asset=workspace_asset_by_key.get(
                        _workspace_asset_key(object_type, object_id)
                    ),
                    object_type=object_type,
                    object_id=object_id,
                )
            )
        return tuple(records)
    except Exception:
        return ()


def _native_archive_record_lookup(
    object_type: CrsObjectType | str,
    object_id: str,
) -> Optional[CrsArchiveRecord]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_archive_record_lookup", None)
    if lookup_fn is None:
        return None
    try:
        result = _NativeCrsArchiveRecord()
        status = int(
            lookup_fn(
                _native_object_type_code(object_type),
                object_id.encode("utf-8"),
                ctypes.byref(result),
            )
        )
        if status != _HALA_OK:
            return None
        return _archive_record_from_native(
            result,
            workspace_asset=_native_workspace_asset_lookup(object_type, object_id),
            object_type=_resolve_object_type(object_type),
            object_id=object_id,
        )
    except Exception:
        return None


def _native_asset_snapshot_record_lookup(
    object_type: CrsObjectType | str,
    object_id: str,
) -> Optional[CrsAssetSnapshot]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    clone_fn = getattr(lib, "hala_gis_crs_asset_snapshot_clone", None)
    free_fn = getattr(lib, "hala_gis_crs_asset_snapshot_free", None)
    if clone_fn is None or free_fn is None:
        return None
    try:
        snapshot_ptr = clone_fn(
            _native_object_type_code(object_type),
            object_id.encode("utf-8"),
        )
        if not snapshot_ptr:
            return None
        try:
            return _asset_snapshot_from_native(snapshot_ptr.contents)
        finally:
            free_fn(snapshot_ptr)
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_workflow_asset_bundles() -> Tuple[CrsWorkflowAssetBundle, ...]:
    lib = _load_native_crs_lib()
    if lib is None:
        return ()
    count_fn = getattr(lib, "hala_gis_crs_workflow_asset_bundle_count", None)
    get_fn = getattr(lib, "hala_gis_crs_workflow_asset_bundle_get", None)
    if count_fn is None or get_fn is None:
        return ()
    try:
        count = int(count_fn())
        records = []
        for index in range(max(count, 0)):
            result = _NativeCrsWorkflowAssetBundle()
            status = int(get_fn(index, ctypes.byref(result)))
            if status != _HALA_OK:
                return ()
            records.append(_workflow_asset_bundle_from_native(result))
        return tuple(records)
    except Exception:
        return ()


def _native_workflow_asset_bundle_lookup(workflow_id: str) -> Optional[CrsWorkflowAssetBundle]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_workflow_asset_bundle_lookup", None)
    if lookup_fn is None:
        return None
    try:
        result = _NativeCrsWorkflowAssetBundle()
        status = int(lookup_fn(workflow_id.encode("utf-8"), ctypes.byref(result)))
        if status != _HALA_OK:
            return None
        return _workflow_asset_bundle_from_native(result)
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_workflow_freeze_records() -> Tuple[CrsWorkflowFreezeRecord, ...]:
    lib = _load_native_crs_lib()
    if lib is None:
        return ()
    count_fn = getattr(lib, "hala_gis_crs_workflow_freeze_record_count", None)
    get_fn = getattr(lib, "hala_gis_crs_workflow_freeze_record_get", None)
    if count_fn is None or get_fn is None:
        return ()
    try:
        count = int(count_fn())
        records = []
        for index in range(max(count, 0)):
            result = _NativeCrsWorkflowFreezeRecord()
            status = int(get_fn(index, ctypes.byref(result)))
            if status != _HALA_OK:
                return ()
            records.append(_workflow_freeze_record_from_native(result))
        if not all(_workflow_freeze_record_has_current_native_layout(record) for record in records):
            return ()
        return tuple(records)
    except Exception:
        return ()


def _native_workflow_freeze_record_lookup(workflow_id: str) -> Optional[CrsWorkflowFreezeRecord]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_workflow_freeze_record_lookup", None)
    if lookup_fn is None:
        return None
    try:
        result = _NativeCrsWorkflowFreezeRecord()
        status = int(lookup_fn(workflow_id.encode("utf-8"), ctypes.byref(result)))
        if status != _HALA_OK:
            return None
        record = _workflow_freeze_record_from_native(result)
        if not _workflow_freeze_record_has_current_native_layout(record):
            return None
        return record
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_format_route_records() -> Tuple[CrsFormatRoute, ...]:
    lib = _load_native_crs_lib()
    if lib is None:
        return ()
    count_fn = getattr(lib, "hala_gis_crs_format_route_count", None)
    get_fn = getattr(lib, "hala_gis_crs_format_route_get", None)
    if count_fn is None or get_fn is None:
        return ()
    try:
        count = int(count_fn())
        records = []
        for index in range(max(count, 0)):
            result = _NativeCrsFormatRoute()
            status = int(get_fn(index, ctypes.byref(result)))
            if status != _HALA_OK:
                return ()
            records.append(_format_route_from_native(result))
        return tuple(records)
    except Exception:
        return ()


@lru_cache(maxsize=None)
def _native_format_route_lookup(route_id: str) -> Optional[CrsFormatRoute]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_format_route_lookup", None)
    if lookup_fn is None:
        return None
    try:
        result = _NativeCrsFormatRoute()
        status = int(lookup_fn(route_id.encode("utf-8"), ctypes.byref(result)))
        if status != _HALA_OK:
            return None
        return _format_route_from_native(result)
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_task_trace_reports() -> Tuple[CrsTaskTraceReport, ...]:
    lib = _load_native_crs_lib()
    if lib is None:
        return ()
    count_fn = getattr(lib, "hala_gis_crs_task_trace_report_count", None)
    get_fn = getattr(lib, "hala_gis_crs_task_trace_report_get", None)
    if count_fn is None or get_fn is None:
        return ()
    try:
        count = int(count_fn())
        records = []
        for index in range(max(count, 0)):
            result = _NativeCrsTaskTraceReport()
            status = int(get_fn(index, ctypes.byref(result)))
            if status != _HALA_OK:
                return ()
            records.append(_task_trace_report_from_native(result))
        return tuple(records)
    except Exception:
        return ()


@lru_cache(maxsize=None)
def _native_task_trace_reports_for_workflow(
    workflow_id: str,
) -> Optional[Tuple[CrsTaskTraceReport, ...]]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    count_fn = getattr(lib, "hala_gis_crs_task_trace_report_count_for_workflow", None)
    get_fn = getattr(lib, "hala_gis_crs_task_trace_report_get_for_workflow", None)
    if count_fn is None or get_fn is None:
        return None
    try:
        encoded_workflow_id = workflow_id.encode("utf-8")
        count = ctypes.c_int32()
        status = int(count_fn(encoded_workflow_id, ctypes.byref(count)))
        if status != _HALA_OK:
            return None
        records = []
        for index in range(max(int(count.value), 0)):
            result = _NativeCrsTaskTraceReport()
            status = int(get_fn(encoded_workflow_id, index, ctypes.byref(result)))
            if status != _HALA_OK:
                return None
            records.append(_task_trace_report_from_native(result))
        return tuple(records)
    except Exception:
        return None


@lru_cache(maxsize=None)
def _native_task_trace_report_lookup(task_sheet_id: str) -> Optional[CrsTaskTraceReport]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_task_trace_report_lookup", None)
    if lookup_fn is None:
        return None
    try:
        result = _NativeCrsTaskTraceReport()
        status = int(lookup_fn(task_sheet_id.encode("utf-8"), ctypes.byref(result)))
        if status != _HALA_OK:
            return None
        return _task_trace_report_from_native(result)
    except Exception:
        return None


def _native_temporal_reference_contract_from_template(
    template: CrsSurveyAreaTemplate,
) -> CrsTemporalReferenceContract:
    return CrsTemporalReferenceContract(
        contract_id=f"survey_area_template::{template.template_id}",
        contract_kind="survey_area_template_target_reference",
        owner_kind="survey_area_template",
        owner_id=template.template_id,
        workflow_id=template.workflow_id,
        scenario=template.scenario,
        source_crs_id=None,
        target_crs_id=template.default_horizontal_crs_id,
        source_temporal_frame_id=None,
        target_temporal_frame_id=template.default_temporal_frame_id,
        source_reference_epoch=None,
        target_reference_epoch=template.default_reference_epoch,
        temporal_reference_policy=template.temporal_reference_policy,
        linked_template_id=template.template_id,
        linked_dem_cache_id=template.dem_cache_id,
        evidence_asset=template.asset_path,
        compare_anchor=template.default_horizontal_crs_id,
        archive_scope=template.scenario,
        trace_anchor="template.target_temporal_frame",
        integration_targets=template.integration_targets,
        alignment_status="aligned_with_registry",
    )


def _native_temporal_reference_contract_from_task_trace(
    report: CrsTaskTraceReport,
) -> CrsTemporalReferenceContract:
    source_reference_epoch = _safe_float(report.source_reference_epoch)
    target_reference_epoch = _safe_float(report.target_reference_epoch)
    return CrsTemporalReferenceContract(
        contract_id=f"remote_sensing_task_sheet::{report.task_sheet_id}",
        contract_kind="remote_task_sheet_temporal_trace",
        owner_kind="remote_sensing_task_sheet",
        owner_id=report.task_sheet_id,
        workflow_id=report.workflow_id,
        scenario=report.scenario,
        source_crs_id=report.source_crs_id,
        target_crs_id=report.target_crs_id,
        source_temporal_frame_id=report.source_temporal_frame_id,
        target_temporal_frame_id=report.target_temporal_frame_id,
        source_reference_epoch=source_reference_epoch,
        target_reference_epoch=(
            float(target_reference_epoch) if target_reference_epoch is not None else 0.0
        ),
        temporal_reference_policy=report.temporal_reference_policy,
        linked_template_id=report.target_template_id,
        linked_dem_cache_id=report.dem_cache_id,
        evidence_asset=report.latest_evidence_asset,
        compare_anchor=report.compare_anchor,
        archive_scope=report.archive_scope,
        trace_anchor=report.trace_anchor,
        integration_targets=report.integration_targets,
        alignment_status=(
            "aligned_with_registry_and_template"
            if report.temporal_reference_aligned and report.target_template_id
            else "aligned_with_registry"
        ),
    )


@lru_cache(maxsize=1)
def _native_temporal_reference_contract_records_from_related_surfaces(
) -> Tuple[CrsTemporalReferenceContract, ...]:
    """Backfill temporal contracts from native template and task-trace surfaces."""
    templates = _native_crs_survey_area_template_records()
    task_reports = _native_task_trace_reports()
    if not templates or not task_reports:
        return ()
    records = [
        _native_temporal_reference_contract_from_template(template) for template in templates
    ]
    records.extend(
        _native_temporal_reference_contract_from_task_trace(report) for report in task_reports
    )
    return tuple(records)


@lru_cache(maxsize=1)
def _native_temporal_reference_contract_records() -> Tuple[CrsTemporalReferenceContract, ...]:
    lib = _load_native_crs_lib()
    if lib is None:
        return ()
    count_fn = getattr(lib, "hala_gis_crs_temporal_reference_contract_count", None)
    get_fn = getattr(lib, "hala_gis_crs_temporal_reference_contract_get", None)
    if count_fn is None or get_fn is None:
        return _native_temporal_reference_contract_records_from_related_surfaces()
    try:
        count = int(count_fn())
        records = []
        for index in range(max(count, 0)):
            ptr = get_fn(index)
            if not ptr:
                return _native_temporal_reference_contract_records_from_related_surfaces()
            records.append(_temporal_reference_contract_from_native(ptr.contents))
        return tuple(records)
    except Exception:
        return _native_temporal_reference_contract_records_from_related_surfaces()


@lru_cache(maxsize=None)
def _native_temporal_reference_contract_record_lookup(
    contract_id: str,
) -> Optional[CrsTemporalReferenceContract]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_temporal_reference_contract_lookup", None)
    if lookup_fn is None:
        return None
    try:
        ptr = lookup_fn(contract_id.encode("utf-8"))
        if not ptr:
            return None
        return _temporal_reference_contract_from_native(ptr.contents)
    except Exception:
        return None


@lru_cache(maxsize=None)
def _native_temporal_reference_contract_record_for_owner(
    owner_kind: str,
    owner_id: str,
) -> Optional[CrsTemporalReferenceContract]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_temporal_reference_contract_lookup_for_owner", None)
    if lookup_fn is None:
        return None
    try:
        ptr = lookup_fn(owner_kind.encode("utf-8"), owner_id.encode("utf-8"))
        if not ptr:
            return None
        return _temporal_reference_contract_from_native(ptr.contents)
    except Exception:
        return None


@lru_cache(maxsize=None)
def _native_temporal_reference_contract_records_for_workflow(
    workflow_id: str,
) -> Optional[Tuple[CrsTemporalReferenceContract, ...]]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    count_fn = getattr(lib, "hala_gis_crs_temporal_reference_contract_count_for_workflow", None)
    get_fn = getattr(lib, "hala_gis_crs_temporal_reference_contract_get_for_workflow", None)
    if count_fn is None or get_fn is None:
        return None
    try:
        encoded_workflow_id = workflow_id.encode("utf-8")
        count = int(count_fn(encoded_workflow_id))
        if count <= 0:
            return ()
        records = []
        for index in range(count):
            ptr = get_fn(encoded_workflow_id, index)
            if not ptr:
                return None
            records.append(_temporal_reference_contract_from_native(ptr.contents))
        return tuple(records)
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_execution_chain_records() -> Tuple[CrsExecutionChain, ...]:
    lib = _load_native_crs_lib()
    if lib is None:
        return ()
    count_fn = getattr(lib, "hala_gis_crs_execution_chain_count", None)
    get_fn = getattr(lib, "hala_gis_crs_execution_chain_get", None)
    if count_fn is None or get_fn is None:
        return ()
    try:
        count = int(count_fn())
        records = []
        for index in range(max(count, 0)):
            ptr = get_fn(index)
            if not ptr:
                return ()
            records.append(_execution_chain_from_native(ptr.contents))
        return tuple(records)
    except Exception:
        return ()


@lru_cache(maxsize=None)
def _native_execution_chain_records_for_workflow(
    workflow_id: str,
) -> Optional[Tuple[CrsExecutionChain, ...]]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    count_fn = getattr(lib, "hala_gis_crs_execution_chain_count_for_workflow", None)
    get_fn = getattr(lib, "hala_gis_crs_execution_chain_get_for_workflow", None)
    if count_fn is None or get_fn is None:
        return None
    try:
        encoded_workflow_id = workflow_id.encode("utf-8")
        count = int(count_fn(encoded_workflow_id))
        if count <= 0:
            return ()
        records = []
        for index in range(count):
            ptr = get_fn(encoded_workflow_id, index)
            if not ptr:
                return None
            records.append(_execution_chain_from_native(ptr.contents))
        return tuple(records)
    except Exception:
        return None


@lru_cache(maxsize=None)
def _native_execution_chain_record_lookup(chain_id: str) -> Optional[CrsExecutionChain]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_execution_chain_lookup", None)
    if lookup_fn is None:
        return None
    try:
        ptr = lookup_fn(chain_id.encode("utf-8"))
        if not ptr:
            return None
        return _execution_chain_from_native(ptr.contents)
    except Exception:
        return None


@lru_cache(maxsize=None)
def _native_execution_chain_record_for_route(
    source_crs_id: str,
    target_crs_id: str,
    workflow_id: str,
) -> Optional[CrsExecutionChain]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_execution_chain_lookup_for_route", None)
    if lookup_fn is None:
        return None
    try:
        ptr = lookup_fn(
            source_crs_id.encode("utf-8"),
            target_crs_id.encode("utf-8"),
            workflow_id.encode("utf-8"),
        )
        if not ptr:
            return None
        return _execution_chain_from_native(ptr.contents)
    except Exception:
        return None


@lru_cache(maxsize=None)
def _native_execution_chains_for_capability(
    capability_id: str,
) -> Optional[Tuple[CrsExecutionChain, ...]]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    count_fn = getattr(lib, "hala_gis_crs_execution_chain_count_for_capability", None)
    get_fn = getattr(lib, "hala_gis_crs_execution_chain_get_for_capability", None)
    if count_fn is None or get_fn is None:
        return None
    try:
        count = int(count_fn(capability_id.encode("utf-8")))
        if count <= 0:
            return ()
        records = []
        for index in range(count):
            ptr = get_fn(capability_id.encode("utf-8"), index)
            if not ptr:
                return None
            records.append(_execution_chain_from_native(ptr.contents))
        return tuple(records)
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_bridge_plan_records() -> Tuple[CrsBridgePlan, ...]:
    lib = _load_native_crs_lib()
    if lib is None:
        return ()
    count_fn = getattr(lib, "hala_gis_crs_bridge_plan_count", None)
    get_fn = getattr(lib, "hala_gis_crs_bridge_plan_get", None)
    if count_fn is None or get_fn is None:
        return ()
    try:
        count = int(count_fn())
        records = []
        for index in range(max(count, 0)):
            ptr = get_fn(index)
            if not ptr:
                return ()
            records.append(_bridge_plan_from_native(ptr.contents))
        return tuple(records)
    except Exception:
        return ()


@lru_cache(maxsize=None)
def _native_bridge_plan_record_lookup(bridge_id: str) -> Optional[CrsBridgePlan]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_bridge_plan_lookup", None)
    if lookup_fn is None:
        return None
    try:
        ptr = lookup_fn(bridge_id.encode("utf-8"))
        if not ptr:
            return None
        return _bridge_plan_from_native(ptr.contents)
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_promotion_plan_records() -> Tuple[CrsPromotionPlan, ...]:
    lib = _load_native_crs_lib()
    if lib is None:
        return ()
    count_fn = getattr(lib, "hala_gis_crs_promotion_plan_count", None)
    get_fn = getattr(lib, "hala_gis_crs_promotion_plan_get", None)
    if count_fn is None or get_fn is None:
        return ()
    try:
        count = int(count_fn())
        records = []
        for index in range(max(count, 0)):
            ptr = get_fn(index)
            if not ptr:
                return ()
            records.append(_promotion_plan_from_native(ptr.contents))
        return tuple(records)
    except Exception:
        return ()


@lru_cache(maxsize=None)
def _native_promotion_plan_record_lookup(
    promotion_id: str,
) -> Optional[CrsPromotionPlan]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_promotion_plan_lookup", None)
    if lookup_fn is None:
        return None
    try:
        ptr = lookup_fn(promotion_id.encode("utf-8"))
        if not ptr:
            return None
        return _promotion_plan_from_native(ptr.contents)
    except Exception:
        return None


@lru_cache(maxsize=None)
def _native_promotion_plan_record_for_capability(
    capability_id: str,
) -> Optional[CrsPromotionPlan]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_promotion_plan_lookup_for_capability", None)
    if lookup_fn is None:
        return None
    try:
        ptr = lookup_fn(capability_id.encode("utf-8"))
        if not ptr:
            return None
        return _promotion_plan_from_native(ptr.contents)
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_promotion_readiness_records() -> Tuple[CrsPromotionReadiness, ...]:
    lib = _load_native_crs_lib()
    if lib is None:
        return ()
    count_fn = getattr(lib, "hala_gis_crs_promotion_readiness_count", None)
    get_fn = getattr(lib, "hala_gis_crs_promotion_readiness_get", None)
    if count_fn is None or get_fn is None:
        return ()
    try:
        count = int(count_fn())
        records = []
        for index in range(max(count, 0)):
            result = _NativeCrsPromotionReadiness()
            status = int(get_fn(index, ctypes.byref(result)))
            if status != _HALA_OK:
                return ()
            records.append(_promotion_readiness_from_native(result))
        return tuple(records)
    except Exception:
        return ()


@lru_cache(maxsize=None)
def _native_promotion_readiness_lookup(
    promotion_id: str,
) -> Optional[CrsPromotionReadiness]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_promotion_readiness_lookup", None)
    if lookup_fn is None:
        return None
    try:
        result = _NativeCrsPromotionReadiness()
        status = int(lookup_fn(promotion_id.encode("utf-8"), ctypes.byref(result)))
        if status != _HALA_OK:
            return None
        return _promotion_readiness_from_native(result)
    except Exception:
        return None


@lru_cache(maxsize=None)
def _native_promotion_readiness_lookup_for_capability(
    capability_id: str,
) -> Optional[CrsPromotionReadiness]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_promotion_readiness_lookup_for_capability", None)
    if lookup_fn is None:
        return None
    try:
        result = _NativeCrsPromotionReadiness()
        status = int(lookup_fn(capability_id.encode("utf-8"), ctypes.byref(result)))
        if status != _HALA_OK:
            return None
        return _promotion_readiness_from_native(result)
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_reference_relation_records() -> Tuple[CrsReferenceRelation, ...]:
    lib = _load_native_crs_lib()
    if lib is None:
        return ()
    count_fn = getattr(lib, "hala_gis_crs_reference_relation_count", None)
    get_fn = getattr(lib, "hala_gis_crs_reference_relation_get", None)
    if count_fn is None or get_fn is None:
        return ()
    try:
        count = int(count_fn())
        records = []
        for index in range(max(count, 0)):
            ptr = get_fn(index)
            if not ptr:
                return ()
            records.append(_reference_relation_from_native(ptr.contents))
        return tuple(records)
    except Exception:
        return ()


@lru_cache(maxsize=None)
def _native_reference_relation_record_lookup(
    relation_id: str,
) -> Optional[CrsReferenceRelation]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    lookup_fn = getattr(lib, "hala_gis_crs_reference_relation_lookup", None)
    if lookup_fn is None:
        return None
    try:
        ptr = lookup_fn(relation_id.encode("utf-8"))
        if not ptr:
            return None
        return _reference_relation_from_native(ptr.contents)
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_acceptance_report_record() -> Optional[CrsAcceptanceReport]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    metric_count_fn = getattr(lib, "hala_gis_crs_frozen_metric_count", None)
    metric_get_fn = getattr(lib, "hala_gis_crs_frozen_metric_get", None)
    report_fn = getattr(lib, "hala_gis_crs_acceptance_report_evaluate", None)
    gate_fn = getattr(lib, "hala_gis_crs_acceptance_report_gate_get", None)
    if (
        metric_count_fn is None
        or metric_get_fn is None
        or report_fn is None
        or gate_fn is None
    ):
        return None

    try:
        metric_count = int(metric_count_fn())
        if metric_count <= 0:
            return None

        metrics = (_NativeCrsMetricObservation * metric_count)()
        for index in range(metric_count):
            ptr = metric_get_fn(index)
            if not ptr:
                return None
            metrics[index].metric_id = ptr.contents.metric_id
            metrics[index].value = float(ptr.contents.value)
        metrics_ptr = ctypes.cast(metrics, ctypes.POINTER(_NativeCrsMetricObservation))

        report = _NativeCrsAcceptanceReport()
        status = int(report_fn(metrics_ptr, metric_count, ctypes.byref(report)))
        if status != _HALA_OK:
            return None

        gates = []
        for index in range(int(report.gate_count)):
            evaluation = _NativeCrsGateEvaluation()
            status = int(gate_fn(metrics_ptr, metric_count, index, ctypes.byref(evaluation)))
            if status != _HALA_OK:
                return None
            gates.append(_acceptance_gate_from_native(evaluation))
        return _acceptance_report_from_native(report, tuple(gates))
    except Exception:
        return None


def _native_workspace_coverage_summary() -> Optional[_NativeCrsWorkspaceCoverage]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    build_fn = getattr(lib, "hala_gis_crs_workspace_coverage_build", None)
    if build_fn is None:
        return None
    try:
        result = _NativeCrsWorkspaceCoverage()
        status = int(build_fn(ctypes.byref(result)))
        if status != _HALA_OK:
            return None
        return result
    except Exception:
        return None


def _native_freeze_summary() -> Optional[_NativeCrsFreezeSummary]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    build_fn = getattr(lib, "hala_gis_crs_freeze_summary_build", None)
    if build_fn is None:
        return None
    try:
        result = _NativeCrsFreezeSummary()
        status = int(build_fn(ctypes.byref(result)))
        if status != _HALA_OK:
            return None
        return result
    except Exception:
        return None


def _native_freeze_readiness_summary() -> Optional[_NativeCrsFreezeReadinessReport]:
    lib = _load_native_crs_lib()
    if lib is None:
        return None
    build_fn = getattr(lib, "hala_gis_crs_freeze_readiness_report_build", None)
    if build_fn is None:
        return None
    try:
        result = _NativeCrsFreezeReadinessReport()
        status = int(build_fn(ctypes.byref(result)))
        if status != _HALA_OK:
            return None
        return result
    except Exception:
        return None


def _registry_entry_or_raise(crs_id: str) -> Dict[str, Any]:
    entry = crs_registry_lookup(crs_id)
    if entry is None:
        raise ValueError(f"unknown CRS {crs_id}")
    return entry


def _resolve_frozen_ellipsoid(crs_id: str) -> CrsEllipsoid:
    entry = _registry_entry_or_raise(crs_id)
    datum_id = str(entry["datum_id"])
    ellipsoid = _CRS_FROZEN_ELLIPSOIDS.get(datum_id)
    if ellipsoid is None:
        raise ValueError(f"datum {datum_id} does not have a frozen ellipsoid profile")
    return CrsEllipsoid(
        crs_id=str(entry["crs_id"]),
        datum_id=datum_id,
        ellipsoid_id=str(ellipsoid["ellipsoid_id"]),
        semi_major_axis_m=float(ellipsoid["semi_major_axis_m"]),
        inverse_flattening=float(ellipsoid["inverse_flattening"]),
    )


def _resolve_geodesic_entry(crs_id: str) -> tuple[Dict[str, Any], CrsEllipsoid]:
    entry = _registry_entry_or_raise(crs_id)
    if str(entry["coordinate_kind"]) != "geodetic":
        raise ValueError(f"CRS {crs_id} must be geodetic for ellipsoid mainline evaluation")
    if not bool(entry["supports_geodesic_mainline"]):
        raise ValueError(f"CRS {crs_id} does not expose geodesic mainline support")
    return entry, _resolve_frozen_ellipsoid(crs_id)


def crs_ellipsoid_lookup(crs_id: str) -> CrsEllipsoid:
    native = _native_ellipsoid_lookup(crs_id)
    if native is not None:
        return native
    return _resolve_frozen_ellipsoid(crs_id)


def crs_geodesic_inverse(
    crs_id: str,
    start_latitude_deg: float,
    start_longitude_deg: float,
    end_latitude_deg: float,
    end_longitude_deg: float,
) -> CrsGeodesicInverseResult:
    native = _native_geodesic_inverse(
        crs_id,
        start_latitude_deg,
        start_longitude_deg,
        end_latitude_deg,
        end_longitude_deg,
    )
    if native is not None:
        return native

    if (
        not math.isfinite(start_latitude_deg)
        or not math.isfinite(start_longitude_deg)
        or not math.isfinite(end_latitude_deg)
        or not math.isfinite(end_longitude_deg)
        or abs(start_latitude_deg) > 90.0
        or abs(end_latitude_deg) > 90.0
    ):
        raise ValueError("geodesic inverse expects finite latitude/longitude degrees")

    entry, ellipsoid = _resolve_geodesic_entry(crs_id)
    if (
        abs(start_latitude_deg - end_latitude_deg) <= _CRS_GEODESIC_TOL
        and abs(_normalize_longitude_deg(end_longitude_deg - start_longitude_deg)) <= _CRS_GEODESIC_TOL
    ):
        return CrsGeodesicInverseResult(
            crs_id=str(entry["crs_id"]),
            ellipsoid_id=ellipsoid.ellipsoid_id,
            distance_m=0.0,
            forward_azimuth_deg=0.0,
            reverse_azimuth_deg=0.0,
            iteration_count=0,
            converged=True,
            residual=0.0,
            diagnostic_tag="crs.geodesic.inverse",
        )

    a = ellipsoid.semi_major_axis_m
    f = 1.0 / ellipsoid.inverse_flattening
    b = a * (1.0 - f)
    phi1 = math.radians(start_latitude_deg)
    phi2 = math.radians(end_latitude_deg)
    l = _normalize_delta_rad(math.radians(end_longitude_deg - start_longitude_deg))
    u1 = math.atan((1.0 - f) * math.tan(phi1))
    u2 = math.atan((1.0 - f) * math.tan(phi2))
    sin_u1 = math.sin(u1)
    cos_u1 = math.cos(u1)
    sin_u2 = math.sin(u2)
    cos_u2 = math.cos(u2)
    lamb = l
    residual = 0.0

    for iteration in range(_CRS_GEODESIC_MAX_ITER):
        sin_lambda = math.sin(lamb)
        cos_lambda = math.cos(lamb)
        sigma_term_a = cos_u2 * sin_lambda
        sigma_term_b = cos_u1 * sin_u2 - sin_u1 * cos_u2 * cos_lambda
        sin_sigma = math.sqrt(sigma_term_a * sigma_term_a + sigma_term_b * sigma_term_b)
        if sin_sigma <= _CRS_GEODESIC_TOL:
            return CrsGeodesicInverseResult(
                crs_id=str(entry["crs_id"]),
                ellipsoid_id=ellipsoid.ellipsoid_id,
                distance_m=0.0,
                forward_azimuth_deg=0.0,
                reverse_azimuth_deg=0.0,
                iteration_count=iteration + 1,
                converged=True,
                residual=0.0,
                diagnostic_tag="crs.geodesic.inverse",
            )

        cos_sigma = sin_u1 * sin_u2 + cos_u1 * cos_u2 * cos_lambda
        sigma = math.atan2(sin_sigma, cos_sigma)
        sin_alpha = (cos_u1 * cos_u2 * sin_lambda) / sin_sigma
        cos_sq_alpha = 1.0 - sin_alpha * sin_alpha
        if abs(cos_sq_alpha) <= _CRS_GEODESIC_TOL:
            cos2_sigma_m = 0.0
        else:
            cos2_sigma_m = cos_sigma - (2.0 * sin_u1 * sin_u2) / cos_sq_alpha
        c = (f / 16.0) * cos_sq_alpha * (4.0 + f * (4.0 - 3.0 * cos_sq_alpha))
        lambda_next = l + (1.0 - c) * f * sin_alpha * (
            sigma
            + c
            * sin_sigma
            * (cos2_sigma_m + c * cos_sigma * (-1.0 + 2.0 * cos2_sigma_m * cos2_sigma_m))
        )
        residual = abs(lambda_next - lamb)
        lamb = lambda_next
        if residual <= _CRS_GEODESIC_TOL:
            u_sq = cos_sq_alpha * (a * a - b * b) / (b * b)
            big_a = 1.0 + (u_sq / 16384.0) * (
                4096.0 + u_sq * (-768.0 + u_sq * (320.0 - 175.0 * u_sq))
            )
            big_b = (u_sq / 1024.0) * (
                256.0 + u_sq * (-128.0 + u_sq * (74.0 - 47.0 * u_sq))
            )
            delta_sigma = big_b * sin_sigma * (
                cos2_sigma_m
                + (big_b / 4.0)
                * (
                    cos_sigma * (-1.0 + 2.0 * cos2_sigma_m * cos2_sigma_m)
                    - (big_b / 6.0)
                    * cos2_sigma_m
                    * (-3.0 + 4.0 * sin_sigma * sin_sigma)
                    * (-3.0 + 4.0 * cos2_sigma_m * cos2_sigma_m)
                )
            )
            alpha1 = math.atan2(
                cos_u2 * math.sin(lamb),
                cos_u1 * sin_u2 - sin_u1 * cos_u2 * math.cos(lamb),
            )
            alpha2 = math.atan2(
                cos_u1 * math.sin(lamb),
                -sin_u1 * cos_u2 + cos_u1 * sin_u2 * math.cos(lamb),
            )
            return CrsGeodesicInverseResult(
                crs_id=str(entry["crs_id"]),
                ellipsoid_id=ellipsoid.ellipsoid_id,
                distance_m=b * big_a * (sigma - delta_sigma),
                forward_azimuth_deg=_normalize_azimuth_deg(math.degrees(alpha1)),
                reverse_azimuth_deg=_normalize_azimuth_deg(math.degrees(alpha2) + 180.0),
                iteration_count=iteration + 1,
                converged=True,
                residual=residual,
                diagnostic_tag="crs.geodesic.inverse",
            )

    raise RuntimeError(f"geodesic inverse failed to converge for CRS {crs_id}")


def _python_crs_geodesic_inverse_format(result: CrsGeodesicInverseResult) -> str:
    return _format_key_value_lines(
        ("crs_id", result.crs_id),
        ("ellipsoid_id", result.ellipsoid_id),
        ("distance_m", f"{result.distance_m:.6f}"),
        ("forward_azimuth_deg", f"{result.forward_azimuth_deg:.12f}"),
        ("reverse_azimuth_deg", f"{result.reverse_azimuth_deg:.12f}"),
        ("iteration_count", str(result.iteration_count)),
        ("converged", str(int(result.converged))),
        ("residual", f"{result.residual:.12e}"),
        ("diagnostic_tag", result.diagnostic_tag),
    )


def crs_geodesic_inverse_format(result: CrsGeodesicInverseResult) -> str:
    native = _native_crs_geodesic_inverse_format(result)
    if native is not None:
        return native
    return _python_crs_geodesic_inverse_format(result)


def crs_geodesic_forward(
    crs_id: str,
    start_latitude_deg: float,
    start_longitude_deg: float,
    forward_azimuth_deg: float,
    distance_m: float,
) -> CrsGeodesicForwardResult:
    native = _native_geodesic_forward(
        crs_id,
        start_latitude_deg,
        start_longitude_deg,
        forward_azimuth_deg,
        distance_m,
    )
    if native is not None:
        return native

    if (
        not math.isfinite(start_latitude_deg)
        or not math.isfinite(start_longitude_deg)
        or not math.isfinite(forward_azimuth_deg)
        or not math.isfinite(distance_m)
        or abs(start_latitude_deg) > 90.0
        or distance_m < 0.0
    ):
        raise ValueError("geodesic forward expects finite inputs and non-negative distance")

    entry, ellipsoid = _resolve_geodesic_entry(crs_id)
    if distance_m == 0.0:
        return CrsGeodesicForwardResult(
            crs_id=str(entry["crs_id"]),
            ellipsoid_id=ellipsoid.ellipsoid_id,
            end_latitude_deg=start_latitude_deg,
            end_longitude_deg=_normalize_longitude_deg(start_longitude_deg),
            end_azimuth_deg=_normalize_azimuth_deg(forward_azimuth_deg + 180.0),
            iteration_count=0,
            converged=True,
            residual=0.0,
            diagnostic_tag="crs.geodesic.forward",
        )

    a = ellipsoid.semi_major_axis_m
    f = 1.0 / ellipsoid.inverse_flattening
    b = a * (1.0 - f)
    alpha1 = math.radians(_normalize_azimuth_deg(forward_azimuth_deg))
    phi1 = math.radians(start_latitude_deg)
    tan_u1 = (1.0 - f) * math.tan(phi1)
    cos_u1 = 1.0 / math.sqrt(1.0 + tan_u1 * tan_u1)
    sin_u1 = tan_u1 * cos_u1
    sigma1 = math.atan2(tan_u1, math.cos(alpha1))
    sin_alpha = cos_u1 * math.sin(alpha1)
    cos_sq_alpha = 1.0 - sin_alpha * sin_alpha
    u_sq = cos_sq_alpha * (a * a - b * b) / (b * b)
    big_a = 1.0 + (u_sq / 16384.0) * (4096.0 + u_sq * (-768.0 + u_sq * (320.0 - 175.0 * u_sq)))
    big_b = (u_sq / 1024.0) * (256.0 + u_sq * (-128.0 + u_sq * (74.0 - 47.0 * u_sq)))
    sigma = distance_m / (b * big_a)
    residual = 0.0

    for iteration in range(_CRS_GEODESIC_MAX_ITER):
        cos2_sigma_m = math.cos(2.0 * sigma1 + sigma)
        sin_sigma = math.sin(sigma)
        cos_sigma = math.cos(sigma)
        delta_sigma = big_b * sin_sigma * (
            cos2_sigma_m
            + (big_b / 4.0)
            * (
                cos_sigma * (-1.0 + 2.0 * cos2_sigma_m * cos2_sigma_m)
                - (big_b / 6.0)
                * cos2_sigma_m
                * (-3.0 + 4.0 * sin_sigma * sin_sigma)
                * (-3.0 + 4.0 * cos2_sigma_m * cos2_sigma_m)
            )
        )
        sigma_next = distance_m / (b * big_a) + delta_sigma
        residual = abs(sigma_next - sigma)
        sigma = sigma_next
        if residual <= _CRS_GEODESIC_TOL:
            sin_sigma = math.sin(sigma)
            cos_sigma = math.cos(sigma)
            cos2_sigma_m = math.cos(2.0 * sigma1 + sigma)
            tmp = sin_u1 * sin_sigma - cos_u1 * cos_sigma * math.cos(alpha1)
            lamb = math.atan2(
                sin_sigma * math.sin(alpha1),
                cos_u1 * cos_sigma - sin_u1 * sin_sigma * math.cos(alpha1),
            )
            c = (f / 16.0) * cos_sq_alpha * (4.0 + f * (4.0 - 3.0 * cos_sq_alpha))
            delta_longitude = lamb - (1.0 - c) * f * sin_alpha * (
                sigma
                + c
                * sin_sigma
                * (cos2_sigma_m + c * cos_sigma * (-1.0 + 2.0 * cos2_sigma_m * cos2_sigma_m))
            )
            phi2 = math.atan2(
                sin_u1 * cos_sigma + cos_u1 * sin_sigma * math.cos(alpha1),
                (1.0 - f) * math.sqrt(sin_alpha * sin_alpha + tmp * tmp),
            )
            alpha2 = math.atan2(sin_alpha, -tmp)
            return CrsGeodesicForwardResult(
                crs_id=str(entry["crs_id"]),
                ellipsoid_id=ellipsoid.ellipsoid_id,
                end_latitude_deg=math.degrees(phi2),
                end_longitude_deg=_normalize_longitude_deg(
                    start_longitude_deg + math.degrees(delta_longitude)
                ),
                end_azimuth_deg=_normalize_azimuth_deg(math.degrees(alpha2) + 180.0),
                iteration_count=iteration + 1,
                converged=True,
                residual=residual,
                diagnostic_tag="crs.geodesic.forward",
            )

    raise RuntimeError(f"geodesic forward failed to converge for CRS {crs_id}")


def _python_crs_geodesic_forward_format(result: CrsGeodesicForwardResult) -> str:
    return _format_key_value_lines(
        ("crs_id", result.crs_id),
        ("ellipsoid_id", result.ellipsoid_id),
        ("end_latitude_deg", f"{result.end_latitude_deg:.12f}"),
        ("end_longitude_deg", f"{result.end_longitude_deg:.12f}"),
        ("end_azimuth_deg", f"{result.end_azimuth_deg:.12f}"),
        ("iteration_count", str(result.iteration_count)),
        ("converged", str(int(result.converged))),
        ("residual", f"{result.residual:.12e}"),
        ("diagnostic_tag", result.diagnostic_tag),
    )


def crs_geodesic_forward_format(result: CrsGeodesicForwardResult) -> str:
    native = _native_crs_geodesic_forward_format(result)
    if native is not None:
        return native
    return _python_crs_geodesic_forward_format(result)


def crs_seven_parameter_apply(
    transform: CrsSevenParameterTransform,
    input_point: CrsCartesianPoint,
) -> CrsSevenParameterResult:
    native = _native_seven_parameter_apply(transform, input_point)
    if native is not None:
        return native

    if not transform.transform_id:
        raise ValueError("transform_id must be non-empty")
    if not transform.diagnostic_tag:
        raise ValueError("diagnostic_tag must be non-empty")
    values = (
        input_point.x_m,
        input_point.y_m,
        input_point.z_m,
        transform.translation_x_m,
        transform.translation_y_m,
        transform.translation_z_m,
        transform.rotation_x_arcsec,
        transform.rotation_y_arcsec,
        transform.rotation_z_arcsec,
        transform.scale_ppm,
    )
    if not all(math.isfinite(value) for value in values):
        raise ValueError("seven parameter transform expects finite numeric inputs")

    scale_factor = 1.0 + transform.scale_ppm * 1.0e-6
    rx = math.radians(transform.rotation_x_arcsec / 3600.0)
    ry = math.radians(transform.rotation_y_arcsec / 3600.0)
    rz = math.radians(transform.rotation_z_arcsec / 3600.0)
    output_point = CrsCartesianPoint(
        x_m=transform.translation_x_m + scale_factor * input_point.x_m - rz * input_point.y_m + ry * input_point.z_m,
        y_m=transform.translation_y_m + rz * input_point.x_m + scale_factor * input_point.y_m - rx * input_point.z_m,
        z_m=transform.translation_z_m - ry * input_point.x_m + rx * input_point.y_m + scale_factor * input_point.z_m,
    )
    return CrsSevenParameterResult(
        transform_id=transform.transform_id,
        output_point=output_point,
        scale_factor=scale_factor,
        diagnostic_tag=transform.diagnostic_tag,
    )


def _python_crs_seven_parameter_result_format(result: CrsSevenParameterResult) -> str:
    return _format_key_value_lines(
        ("transform_id", result.transform_id),
        ("scale_factor", f"{result.scale_factor:.12f}"),
        ("x_m", f"{result.output_point.x_m:.12f}"),
        ("y_m", f"{result.output_point.y_m:.12f}"),
        ("z_m", f"{result.output_point.z_m:.12f}"),
        ("diagnostic_tag", result.diagnostic_tag),
    )


def crs_seven_parameter_result_format(result: CrsSevenParameterResult) -> str:
    native = _native_crs_seven_parameter_result_format(result)
    if native is not None:
        return native
    return _python_crs_seven_parameter_result_format(result)


def crs_grid_correction_grids() -> Tuple[CrsGridCorrectionGrid, ...]:
    native = _native_grid_correction_records()
    if native:
        return native
    return tuple(_CRS_FROZEN_GRID_CORRECTIONS.values())


def crs_grid_correction_grid_lookup(grid_id: str) -> Optional[CrsGridCorrectionGrid]:
    native = _native_grid_correction_lookup(grid_id)
    if native is not None:
        return native
    return _CRS_FROZEN_GRID_CORRECTIONS.get(grid_id)


def crs_grid_correction_apply(
    grid: str | CrsGridCorrectionGrid,
    input_point: CrsCartesianPoint,
) -> CrsGridCorrectionResult:
    if isinstance(grid, str):
        native = _native_grid_correction_apply_by_id(grid, input_point)
        if native is not None:
            return native
        grid_record = crs_grid_correction_grid_lookup(grid)
        if grid_record is None:
            raise ValueError(f"unknown grid correction {grid}")
    else:
        grid_record = grid

    if not grid_record.grid_id:
        raise ValueError("grid_id must be non-empty")
    if not grid_record.interpolation_method:
        raise ValueError("interpolation_method must be non-empty")
    if not grid_record.diagnostic_tag:
        raise ValueError("diagnostic_tag must be non-empty")
    if grid_record.interpolation_method != "bilinear":
        raise ValueError(f"grid correction {grid_record.grid_id} only supports bilinear interpolation")
    if (
        len(grid_record.offsets) != grid_record.column_count * grid_record.row_count
        or grid_record.column_count < 2
        or grid_record.row_count < 2
        or not math.isfinite(grid_record.origin_x_m)
        or not math.isfinite(grid_record.origin_y_m)
        or not math.isfinite(grid_record.spacing_x_m)
        or not math.isfinite(grid_record.spacing_y_m)
        or grid_record.spacing_x_m <= 0.0
        or grid_record.spacing_y_m <= 0.0
        or not math.isfinite(input_point.x_m)
        or not math.isfinite(input_point.y_m)
        or not math.isfinite(input_point.z_m)
    ):
        raise ValueError(
            f"grid correction {grid_record.grid_id} expects finite lattice metadata and input coordinates"
        )

    normalized_column = (input_point.x_m - grid_record.origin_x_m) / grid_record.spacing_x_m
    normalized_row = (input_point.y_m - grid_record.origin_y_m) / grid_record.spacing_y_m
    max_column = float(grid_record.column_count - 1)
    max_row = float(grid_record.row_count - 1)
    if (
        normalized_column < -_CRS_GRID_TOL
        or normalized_row < -_CRS_GRID_TOL
        or normalized_column > max_column + _CRS_GRID_TOL
        or normalized_row > max_row + _CRS_GRID_TOL
    ):
        raise ValueError(f"grid correction {grid_record.grid_id} input lies outside the frozen lattice")

    normalized_column = max(0.0, min(max_column, normalized_column))
    normalized_row = max(0.0, min(max_row, normalized_row))
    cell_column = grid_record.column_count - 2 if normalized_column >= max_column else int(math.floor(normalized_column))
    cell_row = grid_record.row_count - 2 if normalized_row >= max_row else int(math.floor(normalized_row))
    tx = normalized_column - float(cell_column)
    ty = normalized_row - float(cell_row)

    v00 = _grid_offset_at(grid_record, cell_row, cell_column)
    v10 = _grid_offset_at(grid_record, cell_row, cell_column + 1)
    v01 = _grid_offset_at(grid_record, cell_row + 1, cell_column)
    v11 = _grid_offset_at(grid_record, cell_row + 1, cell_column + 1)
    offset_x = (1.0 - ty) * ((1.0 - tx) * v00.offset_x_m + tx * v10.offset_x_m) + ty * (
        (1.0 - tx) * v01.offset_x_m + tx * v11.offset_x_m
    )
    offset_y = (1.0 - ty) * ((1.0 - tx) * v00.offset_y_m + tx * v10.offset_y_m) + ty * (
        (1.0 - tx) * v01.offset_y_m + tx * v11.offset_y_m
    )
    offset_z = (1.0 - ty) * ((1.0 - tx) * v00.offset_z_m + tx * v10.offset_z_m) + ty * (
        (1.0 - tx) * v01.offset_z_m + tx * v11.offset_z_m
    )
    output_point = CrsCartesianPoint(
        x_m=input_point.x_m + offset_x,
        y_m=input_point.y_m + offset_y,
        z_m=input_point.z_m + offset_z,
    )
    return CrsGridCorrectionResult(
        grid_id=grid_record.grid_id,
        input_point=input_point,
        output_point=output_point,
        offset_x_m=offset_x,
        offset_y_m=offset_y,
        offset_z_m=offset_z,
        normalized_column=normalized_column,
        normalized_row=normalized_row,
        cell_column=cell_column,
        cell_row=cell_row,
        interpolation_method=grid_record.interpolation_method,
        diagnostic_tag=grid_record.diagnostic_tag,
    )


def _python_crs_grid_correction_result_format(result: CrsGridCorrectionResult) -> str:
    return _format_key_value_lines(
        ("grid_id", result.grid_id),
        ("input_x_m", f"{result.input_point.x_m:.12f}"),
        ("input_y_m", f"{result.input_point.y_m:.12f}"),
        ("input_z_m", f"{result.input_point.z_m:.12f}"),
        ("offset_x_m", f"{result.offset_x_m:.12f}"),
        ("offset_y_m", f"{result.offset_y_m:.12f}"),
        ("offset_z_m", f"{result.offset_z_m:.12f}"),
        ("output_x_m", f"{result.output_point.x_m:.12f}"),
        ("output_y_m", f"{result.output_point.y_m:.12f}"),
        ("output_z_m", f"{result.output_point.z_m:.12f}"),
        ("normalized_column", f"{result.normalized_column:.12f}"),
        ("normalized_row", f"{result.normalized_row:.12f}"),
        ("cell_column", str(result.cell_column)),
        ("cell_row", str(result.cell_row)),
        ("interpolation_method", result.interpolation_method),
        ("diagnostic_tag", result.diagnostic_tag),
    )


def crs_grid_correction_result_format(result: CrsGridCorrectionResult) -> str:
    native = _native_crs_grid_correction_result_format(result)
    if native is not None:
        return native
    return _python_crs_grid_correction_result_format(result)


@lru_cache(maxsize=None)
def crs_execution_chain_record_for_route(
    source_crs_id: str,
    target_crs_id: str,
    workflow_id: str,
) -> Optional[CrsExecutionChain]:
    native = _native_execution_chain_record_for_route(
        source_crs_id,
        target_crs_id,
        workflow_id,
    )
    if native is not None:
        return native
    best_match: Optional[CrsExecutionChain] = None
    for chain in crs_execution_chain_records():
        if (
            chain.source_crs_id != source_crs_id
            or chain.target_crs_id != target_crs_id
            or chain.workflow_id != workflow_id
        ):
            continue
        if best_match is None or chain.step_count > best_match.step_count:
            best_match = chain
    return best_match


def crs_projection_trace_build(
    source_crs_id: str,
    target_crs_id: str,
    workflow_id: str,
) -> CrsProjectionTrace:
    native = _native_projection_trace_build(source_crs_id, target_crs_id, workflow_id)
    if native is not None:
        return native

    if not source_crs_id:
        raise ValueError("source_crs_id must be non-empty")
    if not target_crs_id:
        raise ValueError("target_crs_id must be non-empty")
    if not workflow_id:
        raise ValueError("workflow_id must be non-empty")

    source_entry = crs_registry_lookup(source_crs_id)
    target_entry = crs_registry_lookup(target_crs_id)
    workflow = crs_workflow_contract_lookup(workflow_id)
    if source_entry is None or target_entry is None or workflow is None:
        raise ValueError("projection trace requires known source CRS, target CRS, and workflow")

    route_chain = crs_execution_chain_record_for_route(
        source_crs_id,
        target_crs_id,
        workflow_id,
    )
    route_grid = (
        crs_grid_correction_grid_lookup(route_chain.chain_id)
        if route_chain is not None and route_chain.chain_kind == "grid_correction"
        else None
    )

    source_pipeline = str(source_entry["projection_pipeline"])
    target_pipeline = str(target_entry["projection_pipeline"])
    source_group = str(source_entry["comparison_group"])
    target_group = str(target_entry["comparison_group"])
    source_kind = str(source_entry["coordinate_kind"])
    target_kind = str(target_entry["coordinate_kind"])
    source_datum = str(source_entry["datum_id"])
    target_datum = str(target_entry["datum_id"])

    uses_geodesic = "ellipsoid_forward_inverse" in _split_tokens(source_pipeline) or (
        "ellipsoid_forward_inverse" in _split_tokens(target_pipeline)
    )
    uses_projection = source_kind == "projected" or target_kind == "projected"
    uses_seven_parameter = (
        (
            source_datum != target_datum
            and bool(source_entry["supports_seven_parameter_chain"])
            and bool(target_entry["supports_seven_parameter_chain"])
        )
        or (
            route_chain is not None
            and route_chain.chain_kind in ("seven_parameter", "grid_correction")
        )
    )
    uses_grid_correction = (
        (route_chain is not None and route_chain.chain_kind == "grid_correction")
        or (
            source_datum != target_datum
            and bool(source_entry["supports_grid_correction_chain"])
            and bool(target_entry["supports_grid_correction_chain"])
        )
    )

    if route_chain is not None and route_chain.step_count > 0:
        step_count = route_chain.step_count
    else:
        step_count = 0
        if str(source_entry["temporal_frame_id"]) != str(target_entry["temporal_frame_id"]):
            step_count += 1
        if uses_geodesic:
            step_count += 1
        if uses_seven_parameter:
            step_count += 1
        if uses_grid_correction:
            step_count += 1
        if uses_projection:
            step_count += max(
                1,
                _count_pipeline_steps(target_pipeline if target_kind == "projected" else source_pipeline),
            )
        if step_count == 0:
            step_count = 1

    seven_parameter_capability = crs_capability_lookup("seven_parameter_chain")
    grid_correction_capability = crs_capability_lookup("grid_correction_chain")
    public_mainline_ready = (
        bool(source_entry["supports_projection_pipeline_eval"])
        and bool(target_entry["supports_projection_pipeline_eval"])
        and str(workflow["commitment"]) == CrsCommitment.PUBLIC_MAINLINE.value
    )
    if uses_seven_parameter:
        public_mainline_ready = (
            public_mainline_ready
            and seven_parameter_capability is not None
            and str(seven_parameter_capability["commitment"]) == CrsCommitment.PUBLIC_MAINLINE.value
        )
    if uses_grid_correction:
        public_mainline_ready = (
            public_mainline_ready
            and grid_correction_capability is not None
            and str(grid_correction_capability["commitment"]) == CrsCommitment.PUBLIC_MAINLINE.value
        )
    if route_chain is not None and (uses_seven_parameter or uses_grid_correction):
        public_mainline_ready = public_mainline_ready and route_chain.public_mainline_ready

    return CrsProjectionTrace(
        source_crs_id=str(source_entry["crs_id"]),
        target_crs_id=str(target_entry["crs_id"]),
        workflow_id=str(workflow["workflow_id"]),
        task_sheet_id=None,
        baseline_group=source_group if source_group == target_group else "cross_profile_interop",
        source_pipeline=source_pipeline,
        target_pipeline=target_pipeline,
        evidence_asset=route_grid.evidence_asset if route_grid is not None else "",
        diagnostic_tag=_projection_trace_diagnostic_tag(
            uses_geodesic,
            uses_seven_parameter,
            uses_grid_correction,
            uses_projection,
        ),
        step_count=step_count,
        uses_geodesic=uses_geodesic,
        uses_seven_parameter=uses_seven_parameter,
        uses_grid_correction=uses_grid_correction,
        uses_projection=uses_projection,
        public_mainline_ready=public_mainline_ready,
    )


def crs_projection_trace_build_for_task_sheet(task_sheet_id: str) -> CrsProjectionTrace:
    native = _native_projection_trace_build_for_task_sheet(task_sheet_id)
    if native is not None:
        return native

    if not task_sheet_id:
        raise ValueError("task_sheet_id must be non-empty")

    task_sheet = crs_remote_sensing_task_sheet_lookup(task_sheet_id)
    if task_sheet is None:
        raise ValueError(f"unknown task sheet {task_sheet_id}")

    trace = crs_projection_trace_build(
        str(task_sheet["source_crs_id"]),
        str(task_sheet["target_crs_id"]),
        str(task_sheet["workflow_id"]),
    )
    version_traces = task_sheet.get("version_traces") or ()
    if version_traces:
        evidence_asset = str(version_traces[-1].get("evidence_asset") or task_sheet["asset_path"])
    else:
        evidence_asset = str(task_sheet["asset_path"])
    return replace(
        trace,
        task_sheet_id=str(task_sheet["task_sheet_id"]),
        evidence_asset=evidence_asset,
    )


def _python_crs_projection_trace_format(trace: CrsProjectionTrace) -> str:
    return _format_key_value_lines(
        ("source_crs_id", trace.source_crs_id),
        ("target_crs_id", trace.target_crs_id),
        ("workflow_id", trace.workflow_id),
        ("task_sheet_id", trace.task_sheet_id or ""),
        ("baseline_group", trace.baseline_group),
        ("source_pipeline", trace.source_pipeline),
        ("target_pipeline", trace.target_pipeline),
        ("evidence_asset", trace.evidence_asset),
        ("diagnostic_tag", trace.diagnostic_tag),
        ("step_count", str(trace.step_count)),
        ("uses_geodesic", _format_bool_flag(trace.uses_geodesic)),
        ("uses_seven_parameter", _format_bool_flag(trace.uses_seven_parameter)),
        ("uses_grid_correction", _format_bool_flag(trace.uses_grid_correction)),
        ("uses_projection", _format_bool_flag(trace.uses_projection)),
        ("public_mainline_ready", _format_bool_flag(trace.public_mainline_ready)),
    )


def crs_projection_trace_format(trace: CrsProjectionTrace) -> str:
    native_text = _native_crs_projection_trace_format(trace)
    if native_text is not None:
        return native_text
    return _python_crs_projection_trace_format(trace)


def _task_sheet_temporal_contract_aligned(
    task_sheet: Mapping[str, Any],
    metadata: Mapping[str, str],
) -> bool:
    contract = crs_temporal_reference_contract_record_for_owner(
        "remote_sensing_task_sheet",
        str(task_sheet["task_sheet_id"]),
    )
    source_entry = crs_registry_lookup(str(task_sheet["source_crs_id"]))
    target_entry = crs_registry_lookup(str(task_sheet["target_crs_id"]))
    cache = crs_dem_layer_cache_lookup(str(task_sheet["dem_cache_id"]))
    template = (
        crs_survey_area_template_lookup(str(cache["owning_template_id"]))
        if cache is not None
        else None
    )
    source_epoch = _safe_float(metadata.get("source_reference_epoch"))
    target_epoch = _safe_float(metadata.get("target_reference_epoch"))

    if not contract or not source_entry or not target_entry or not cache or not template:
        return False
    if source_epoch is None or target_epoch is None or source_epoch <= 0.0:
        return False
    if contract.linked_dem_cache_id != str(cache["cache_id"]):
        return False
    if contract.linked_template_id != str(template["template_id"]):
        return False
    if contract.source_crs_id != str(task_sheet["source_crs_id"]):
        return False
    if contract.target_crs_id != str(task_sheet["target_crs_id"]):
        return False
    if metadata.get("source_temporal_frame_id") != contract.source_temporal_frame_id:
        return False
    if metadata.get("target_temporal_frame_id") != contract.target_temporal_frame_id:
        return False
    if metadata.get("temporal_reference_policy") != contract.temporal_reference_policy:
        return False
    if contract.source_reference_epoch is None:
        return False
    if abs(source_epoch - contract.source_reference_epoch) > 1e-9:
        return False
    if abs(target_epoch - contract.target_reference_epoch) > 1e-9:
        return False
    if contract.source_temporal_frame_id != str(source_entry["temporal_frame_id"]):
        return False
    if contract.target_temporal_frame_id != str(target_entry["temporal_frame_id"]):
        return False
    if contract.target_temporal_frame_id != str(template["default_temporal_frame_id"]):
        return False
    if contract.temporal_reference_policy != str(template["temporal_reference_policy"]):
        return False
    return (
        abs(contract.target_reference_epoch - float(template["default_reference_epoch"])) <= 1e-9
        and abs(contract.target_reference_epoch - float(target_entry["reference_epoch"])) <= 1e-9
    )


def crs_asset(name: str) -> Any:
    return deepcopy(_load_asset(name))


def crs_asset_manifest() -> Dict[str, str]:
    return dict(_CRS_ASSET_MANIFEST)


def crs_asset_names() -> Tuple[str, ...]:
    return tuple(_CRS_ASSET_MANIFEST)


def _foundation_asset_spec(value: str) -> Optional[Tuple[str, str]]:
    token = str(value).strip()
    if not token:
        return None
    asset_path = _CRS_ASSET_MANIFEST.get(token)
    if asset_path is not None:
        return token, asset_path
    for asset_name, candidate_path in _CRS_ASSET_MANIFEST.items():
        if candidate_path == token:
            return asset_name, candidate_path
    return None


def crs_foundation_asset_documents() -> Mapping[str, Any]:
    documents: Dict[str, Any] = {}
    for asset_name, asset_path in _CRS_ASSET_MANIFEST.items():
        if asset_name == "foundation_packet":
            documents[asset_path] = crs_foundation_packet_record().to_dict()
        elif asset_name == "workspace_entry":
            documents[asset_path] = crs_workspace_entry_record().to_dict()
        else:
            documents[asset_path] = crs_asset(asset_name)
    return documents


def crs_foundation_asset_document(asset: str) -> Mapping[str, Any] | None:
    spec = _foundation_asset_spec(asset)
    if spec is None:
        return None
    _, asset_path = spec
    document = crs_foundation_asset_documents().get(asset_path)
    return None if document is None else _plain_value(document)


def crs_foundation_asset_document_read(
    asset: str,
    root: str | Path | None = None,
) -> str:
    spec = _foundation_asset_spec(asset)
    if spec is None:
        raise KeyError(f"unknown CRS foundation asset document: {asset}")
    _, asset_path = spec
    root_path = Path(root) if root is not None else _project_root()
    return (root_path / asset_path).read_text(encoding="utf-8")


def crs_foundation_packet() -> Dict[str, Any]:
    return crs_asset("crs_foundation_packet")


def crs_workspace_entry() -> Dict[str, Any]:
    return crs_asset("crs_workspace_entry")


def crs_foundation_manifest() -> Dict[str, Any]:
    return crs_asset("crs_foundation_freeze_manifest")


def crs_registry_catalog() -> Dict[str, Any]:
    return crs_asset("crs_registry_catalog")


def crs_registry_entries() -> Tuple[Dict[str, Any], ...]:
    return tuple(crs_registry_catalog()["entries"])


def crs_registry_lookup(crs_id: str) -> Optional[Dict[str, Any]]:
    return _lookup(crs_registry_entries(), "crs_id", crs_id)


@lru_cache(maxsize=1)
def crs_registry_entry_records() -> Tuple[CrsRegistryEntry, ...]:
    native = _native_crs_registry_entry_records()
    if native:
        return native
    return tuple(_registry_entry_from_mapping(item) for item in crs_registry_entries())


def crs_registry_entry_record_lookup(crs_id: str) -> Optional[CrsRegistryEntry]:
    native = _native_crs_registry_entry_record_lookup(crs_id)
    if native is not None:
        return native
    return _lookup_record(crs_registry_entry_records(), "crs_id", crs_id)


def crs_registry_entry_format(entry: CrsRegistryEntry | str) -> str:
    record = entry
    if isinstance(entry, str):
        record = crs_registry_entry_record_lookup(entry)
        if record is None:
            raise KeyError(f"unknown CRS registry entry: {entry}")

    return _format_key_value_lines(
        ("crs_id", record.crs_id),
        ("name", record.display_name),
        ("authority", record.authority),
        ("datum", record.datum_id),
        ("kind", record.coordinate_kind),
        ("system", record.coordinate_system),
        ("pipeline", record.projection_pipeline),
        ("unit", record.unit_name),
        ("area", record.area_of_use),
        ("temporal_frame", record.temporal_frame_id),
        ("vertical_reference", record.vertical_reference_id),
        ("asset_path", record.asset_path),
        ("comparison_group", record.comparison_group),
        ("commitment", record.commitment.value),
        ("schema_version", str(_native_crs_schema_version())),
        ("srid", str(record.srid)),
        ("axis_count", str(record.axis_count)),
        ("reference_epoch", f"{record.reference_epoch:.3f}"),
        ("measurement_accuracy_m", f"{record.measurement_accuracy_m:.6f}"),
        ("supports_geodesic_mainline", _format_bool_flag(record.supports_geodesic_mainline)),
        (
            "supports_seven_parameter_chain",
            _format_bool_flag(record.supports_seven_parameter_chain),
        ),
        (
            "supports_grid_correction_chain",
            _format_bool_flag(record.supports_grid_correction_chain),
        ),
        (
            "supports_projection_pipeline_eval",
            _format_bool_flag(record.supports_projection_pipeline_eval),
        ),
    )


def crs_registry_compare_pairs() -> Tuple[Dict[str, Any], ...]:
    return tuple(crs_asset("crs_registry_compare_pairs")["pairs"])


def crs_registry_compare_pair_lookup(left_crs_id: str, right_crs_id: str) -> Optional[Dict[str, Any]]:
    for pair in crs_registry_compare_pairs():
        if pair["left_crs_id"] == left_crs_id and pair["right_crs_id"] == right_crs_id:
            return pair
        if pair["left_crs_id"] == right_crs_id and pair["right_crs_id"] == left_crs_id:
            reversed_pair = dict(pair)
            reversed_pair["left_crs_id"] = left_crs_id
            reversed_pair["right_crs_id"] = right_crs_id
            return reversed_pair
    return None


def crs_survey_area_templates() -> Tuple[Dict[str, Any], ...]:
    return tuple(crs_asset("crs_survey_area_templates")["templates"])


def crs_survey_area_template_lookup(template_id: str) -> Optional[Dict[str, Any]]:
    return _lookup(crs_survey_area_templates(), "template_id", template_id)


@lru_cache(maxsize=1)
def crs_survey_area_template_records() -> Tuple[CrsSurveyAreaTemplate, ...]:
    native = _native_crs_survey_area_template_records()
    if native:
        return native
    return tuple(_survey_area_template_from_mapping(item) for item in crs_survey_area_templates())


def crs_survey_area_template_record_lookup(template_id: str) -> Optional[CrsSurveyAreaTemplate]:
    native = _native_crs_survey_area_template_record_lookup(template_id)
    if native is not None:
        return native
    return _lookup_record(crs_survey_area_template_records(), "template_id", template_id)


def crs_survey_area_template_format(template_asset: CrsSurveyAreaTemplate | str) -> str:
    record = template_asset
    if isinstance(template_asset, str):
        record = crs_survey_area_template_record_lookup(template_asset)
        if record is None:
            raise KeyError(f"unknown CRS survey area template: {template_asset}")

    return _format_key_value_lines(
        ("template_id", record.template_id),
        ("name", record.display_name),
        ("scenario", record.scenario),
        ("workflow", record.workflow_id),
        ("horizontal_crs", record.default_horizontal_crs_id),
        ("vertical_reference", record.default_vertical_reference_id),
        ("temporal_frame", record.default_temporal_frame_id),
        ("default_reference_epoch", f"{record.default_reference_epoch:.3f}"),
        ("temporal_reference_policy", record.temporal_reference_policy),
        ("integration_targets", _format_token_string(record.integration_targets)),
        ("input_formats", _format_token_string(record.input_formats)),
        ("output_formats", _format_token_string(record.output_formats)),
        ("dem_cache", record.dem_cache_id),
        ("boundary_version", record.boundary_version_declaration),
        ("boundary_unit", record.boundary_unit_declaration),
        ("boundary_encoding", record.boundary_encoding_declaration),
        ("boundary_precision", record.boundary_precision_declaration),
        ("guidance_note", record.guidance_note),
        ("asset_path", record.asset_path),
        ("commitment", record.commitment.value),
        ("schema_version", str(_native_crs_schema_version())),
        ("nominal_map_scale", f"{record.nominal_map_scale:.3f}"),
        ("nominal_resolution_m", f"{record.nominal_resolution_m:.3f}"),
        ("max_ground_control_error_m", f"{record.max_ground_control_error_m:.3f}"),
    )


def crs_remote_sensing_task_sheets() -> Tuple[Dict[str, Any], ...]:
    return tuple(crs_asset("crs_remote_sensing_task_sheets")["task_sheets"])


def crs_remote_sensing_task_sheet_lookup(task_sheet_id: str) -> Optional[Dict[str, Any]]:
    return _lookup(crs_remote_sensing_task_sheets(), "task_sheet_id", task_sheet_id)


@lru_cache(maxsize=1)
def crs_remote_sensing_task_sheet_records() -> Tuple[CrsRemoteSensingTaskSheet, ...]:
    native = _native_crs_remote_sensing_task_sheet_records()
    if native:
        return native
    return tuple(
        _remote_sensing_task_sheet_from_mapping(item)
        for item in crs_remote_sensing_task_sheets()
    )


def crs_remote_sensing_task_sheet_record_lookup(
    task_sheet_id: str,
) -> Optional[CrsRemoteSensingTaskSheet]:
    native = _native_crs_remote_sensing_task_sheet_record_lookup(task_sheet_id)
    if native is not None:
        return native
    return _lookup_record(
        crs_remote_sensing_task_sheet_records(),
        "task_sheet_id",
        task_sheet_id,
    )


def crs_remote_sensing_task_sheet_format(
    task_sheet: CrsRemoteSensingTaskSheet | str,
) -> str:
    record = task_sheet
    if isinstance(task_sheet, str):
        record = crs_remote_sensing_task_sheet_record_lookup(task_sheet)
        if record is None:
            raise KeyError(f"unknown CRS remote sensing task sheet: {task_sheet}")

    native_text = _native_crs_remote_task_sheet_format(record)
    if native_text is not None:
        return native_text

    lines = [
        f"task_sheet_id={record.task_sheet_id}\n",
        f"name={record.display_name}\n",
        f"scenario={record.scenario}\n",
        f"workflow={record.workflow_id}\n",
        f"source_crs={record.source_crs_id}\n",
        f"target_crs={record.target_crs_id}\n",
        f"source_formats={_format_token_string(record.source_formats)}\n",
        f"target_products={_format_token_string(record.target_products)}\n",
        f"dem_cache={record.dem_cache_id}\n",
        f"target_gsd_m={record.target_gsd_m:.3f}\n",
        f"asset_path={record.asset_path}\n",
        f"commitment={record.commitment.value}\n",
        f"schema_version={_native_crs_schema_version()}\n",
        "metadata:\n",
    ]
    lines.extend(f"  {field.key}={field.value}\n" for field in record.metadata_fields)
    lines.append("diagnostics:\n")
    lines.extend(
        f"  {diagnostic.code}|{diagnostic.severity}|{diagnostic.diagnostic_tag}\n"
        for diagnostic in record.diagnostics
    )
    lines.append("version_traces:\n")
    lines.extend(
        f"  {version.version_tag}|{version.recorded_at}|{version.evidence_asset}\n"
        for version in record.version_traces
    )
    return "".join(lines)


def crs_dem_layer_caches() -> Tuple[Dict[str, Any], ...]:
    return tuple(crs_asset("crs_dem_layer_caches")["caches"])


def crs_dem_layer_cache_lookup(cache_id: str) -> Optional[Dict[str, Any]]:
    return _lookup(crs_dem_layer_caches(), "cache_id", cache_id)


@lru_cache(maxsize=1)
def crs_dem_layer_cache_records() -> Tuple[CrsDemLayerCache, ...]:
    native = _native_crs_dem_layer_cache_records()
    if native:
        return native
    return tuple(_dem_layer_cache_from_mapping(item) for item in crs_dem_layer_caches())


def crs_dem_layer_cache_record_lookup(cache_id: str) -> Optional[CrsDemLayerCache]:
    native = _native_crs_dem_layer_cache_record_lookup(cache_id)
    if native is not None:
        return native
    return _lookup_record(crs_dem_layer_cache_records(), "cache_id", cache_id)


def _python_crs_dem_layer_cache_validate(cache: CrsDemLayerCache) -> bool:
    if not cache.cache_id:
        return False
    if not cache.display_name:
        return False
    if not cache.owning_template_id:
        return False
    if not cache.crs_id:
        return False
    if not cache.asset_path:
        return False
    if not cache.consumers:
        return False
    if not cache.storage_policy:
        return False
    if not cache.levels:
        return False
    if cache.min_elevation_m > cache.max_elevation_m:
        return False

    previous_level_index: Optional[int] = None
    for level in cache.levels:
        if level.level_index < 0:
            return False
        if previous_level_index is not None and level.level_index <= previous_level_index:
            return False
        if level.cell_size_m <= 0.0:
            return False
        if level.tile_size <= 0:
            return False
        if not level.resample_kernel:
            return False
        if not level.storage_tier:
            return False
        previous_level_index = int(level.level_index)

    return True


def _dem_layer_cache_summary_text(cache: CrsDemLayerCache) -> str:
    return "\n".join(
        (
            f"cache_id={cache.cache_id}",
            f"owning_template_id={cache.owning_template_id}",
            f"crs_id={cache.crs_id}",
            f"asset_path={cache.asset_path}",
            f"level_count={len(cache.levels)}",
            (
                "elevation_range_m="
                f"{float(cache.min_elevation_m):.3f}..{float(cache.max_elevation_m):.3f}"
            ),
            f"commitment={cache.commitment.value}",
        )
    )


def _python_crs_dem_layer_cache_format(cache: CrsDemLayerCache) -> str:
    return _dem_layer_cache_summary_text(cache)


def crs_dem_layer_cache_validate(cache: CrsDemLayerCache | Mapping[str, Any]) -> bool:
    try:
        record = _coerce_dem_layer_cache(cache)
    except (KeyError, TypeError, ValueError):
        return False

    native = _native_crs_dem_layer_cache_validate(record)
    if native is not None:
        return native
    return _python_crs_dem_layer_cache_validate(record)


def crs_dem_layer_cache_format(cache: CrsDemLayerCache | Mapping[str, Any]) -> str:
    record = _coerce_dem_layer_cache(cache)
    native = _native_crs_dem_layer_cache_format(record)
    if native is not None:
        # Normalize to a backend-independent summary so native and Python paths stay stable.
        return _dem_layer_cache_summary_text(record)
    return _python_crs_dem_layer_cache_format(record)


def crs_execution_chains() -> Tuple[Dict[str, Any], ...]:
    return tuple(crs_asset("crs_execution_chains")["chains"])


def crs_execution_chain_lookup(chain_id: str) -> Optional[Dict[str, Any]]:
    return _lookup(crs_execution_chains(), "chain_id", chain_id)


def crs_workspace_assets() -> Tuple[Dict[str, Any], ...]:
    return tuple(crs_asset("crs_workspace_assets")["assets"])


def crs_workspace_asset_lookup(object_type: str, object_id: str) -> Optional[Dict[str, Any]]:
    for asset in crs_workspace_assets():
        if asset["object_type"] == object_type and asset["object_id"] == object_id:
            return asset
    return None


def crs_temporal_reference_contracts() -> Tuple[Dict[str, Any], ...]:
    return tuple(crs_asset("crs_temporal_reference_contracts")["contracts"])


def crs_temporal_reference_contract_lookup(contract_id: str) -> Optional[Dict[str, Any]]:
    return _lookup(crs_temporal_reference_contracts(), "contract_id", contract_id)


@lru_cache(maxsize=1)
def crs_temporal_reference_contract_records() -> Tuple[CrsTemporalReferenceContract, ...]:
    native = _native_temporal_reference_contract_records()
    if native:
        return native
    return tuple(
        CrsTemporalReferenceContract(
            contract_id=str(item["contract_id"]),
            contract_kind=str(item["contract_kind"]),
            owner_kind=str(item["owner_kind"]),
            owner_id=str(item["owner_id"]),
            workflow_id=str(item["workflow_id"]),
            scenario=str(item["scenario"]),
            source_crs_id=_optional_text(item.get("source_crs_id")),
            target_crs_id=str(item["target_crs_id"]),
            source_temporal_frame_id=_optional_text(item.get("source_temporal_frame_id")),
            target_temporal_frame_id=str(item["target_temporal_frame_id"]),
            source_reference_epoch=_safe_float(item.get("source_reference_epoch")),
            target_reference_epoch=float(item["target_reference_epoch"]),
            temporal_reference_policy=str(item["temporal_reference_policy"]),
            linked_template_id=str(item["linked_template_id"]),
            linked_dem_cache_id=str(item["linked_dem_cache_id"]),
            evidence_asset=str(item["evidence_asset"]),
            compare_anchor=str(item["compare_anchor"]),
            archive_scope=str(item["archive_scope"]),
            trace_anchor=str(item["trace_anchor"]),
            integration_targets=_split_tokens(str(item["integration_targets"])),
            alignment_status=str(item["alignment_status"]),
        )
        for item in crs_temporal_reference_contracts()
    )


def crs_temporal_reference_contract_record_lookup(
    contract_id: str,
) -> Optional[CrsTemporalReferenceContract]:
    native = _native_temporal_reference_contract_record_lookup(contract_id)
    if native is not None:
        return native
    return _lookup_record(crs_temporal_reference_contract_records(), "contract_id", contract_id)


def crs_temporal_reference_contract_record_for_owner(
    owner_kind: str,
    owner_id: str,
) -> Optional[CrsTemporalReferenceContract]:
    native = _native_temporal_reference_contract_record_for_owner(owner_kind, owner_id)
    if native is not None:
        return native
    for contract in crs_temporal_reference_contract_records():
        if contract.owner_kind == owner_kind and contract.owner_id == owner_id:
            return contract
    return None


def crs_temporal_reference_contract_records_for_workflow(
    workflow_id: str,
) -> Tuple[CrsTemporalReferenceContract, ...]:
    native = _native_temporal_reference_contract_records_for_workflow(workflow_id)
    if native is not None:
        return native
    return tuple(
        contract
        for contract in crs_temporal_reference_contract_records()
        if contract.workflow_id == workflow_id
    )


def crs_temporal_reference_contract_format(
    contract: CrsTemporalReferenceContract | str,
) -> str:
    record = contract
    if isinstance(contract, str):
        record = crs_temporal_reference_contract_record_lookup(contract)
        if record is None:
            raise KeyError(f"unknown CRS temporal reference contract: {contract}")

    return _format_key_value_lines(
        ("contract_id", record.contract_id),
        ("contract_kind", record.contract_kind),
        ("owner_kind", record.owner_kind),
        ("owner_id", record.owner_id),
        ("workflow_id", record.workflow_id),
        ("scenario", record.scenario),
        ("source_crs_id", record.source_crs_id or ""),
        ("target_crs_id", record.target_crs_id),
        ("source_temporal_frame_id", record.source_temporal_frame_id or ""),
        ("target_temporal_frame_id", record.target_temporal_frame_id),
        (
            "source_reference_epoch",
            "" if record.source_reference_epoch is None else f"{record.source_reference_epoch:.3f}",
        ),
        ("target_reference_epoch", f"{record.target_reference_epoch:.3f}"),
        ("temporal_reference_policy", record.temporal_reference_policy),
        ("linked_template_id", record.linked_template_id),
        ("linked_dem_cache_id", record.linked_dem_cache_id),
        ("evidence_asset", record.evidence_asset),
        ("compare_anchor", record.compare_anchor),
        ("archive_scope", record.archive_scope),
        ("trace_anchor", record.trace_anchor),
        ("integration_targets", _format_token_string(record.integration_targets)),
        ("alignment_status", record.alignment_status),
    )


def crs_capabilities() -> Tuple[Dict[str, Any], ...]:
    return tuple(crs_foundation_manifest()["capabilities"])


def crs_capability_lookup(capability_id: str) -> Optional[Dict[str, Any]]:
    return _lookup(crs_capabilities(), "capability_id", capability_id)


@lru_cache(maxsize=1)
def crs_capability_records() -> Tuple[CrsCapability, ...]:
    return tuple(_capability_from_mapping(item) for item in crs_capabilities())


def crs_capability_record_lookup(capability_id: str) -> Optional[CrsCapability]:
    return _lookup_record(crs_capability_records(), "capability_id", capability_id)


def crs_capability_format(capability: CrsCapability | str) -> str:
    record = capability
    if isinstance(capability, str):
        record = crs_capability_record_lookup(capability)
        if record is None:
            raise KeyError(f"unknown CRS capability: {capability}")

    return _format_key_value_lines(
        ("capability_id", record.capability_id),
        ("name", record.display_name),
        ("commitment", record.commitment.value),
        ("promotion_stage", record.promotion_stage.value),
        ("status_note", record.status_note),
    )


def crs_shared_reuse_points() -> Tuple[Dict[str, Any], ...]:
    return tuple(crs_foundation_manifest()["shared_reuse_points"])


def crs_shared_reuse_point_lookup(reuse_id: str) -> Optional[Dict[str, Any]]:
    return _lookup(crs_shared_reuse_points(), "reuse_id", reuse_id)


@lru_cache(maxsize=1)
def crs_shared_reuse_point_records() -> Tuple[CrsSharedReusePoint, ...]:
    return tuple(_shared_reuse_point_from_mapping(item) for item in crs_shared_reuse_points())


def crs_shared_reuse_point_record_lookup(reuse_id: str) -> Optional[CrsSharedReusePoint]:
    return _lookup_record(crs_shared_reuse_point_records(), "reuse_id", reuse_id)


def crs_shared_reuse_point_format(reuse_point: CrsSharedReusePoint | str) -> str:
    record = reuse_point
    if isinstance(reuse_point, str):
        record = crs_shared_reuse_point_record_lookup(reuse_point)
        if record is None:
            raise KeyError(f"unknown CRS shared reuse point: {reuse_point}")

    return _format_key_value_lines(
        ("reuse_id", record.reuse_id),
        ("name", record.display_name),
        ("shared_components", _format_token_string(record.shared_components)),
        ("owner_topics", _format_token_string(record.owner_topics)),
        ("recovered_scope", record.recovered_scope),
        ("forbidden_local_scope", record.forbidden_local_scope),
        ("consumer_workflows", _format_token_string(record.consumer_workflows)),
        ("diagnostic_tag", record.diagnostic_tag),
        ("frozen_stage", record.frozen_stage.value),
    )


def crs_formal_objects() -> Tuple[Dict[str, Any], ...]:
    return tuple(crs_foundation_manifest()["formal_objects"])


def crs_formal_object_lookup(object_id: str) -> Optional[Dict[str, Any]]:
    return _lookup(crs_formal_objects(), "object_id", object_id)


@lru_cache(maxsize=1)
def crs_formal_object_records() -> Tuple[CrsFormalObject, ...]:
    return tuple(_formal_object_from_mapping(item) for item in crs_formal_objects())


def crs_formal_object_record_lookup(object_id: str) -> Optional[CrsFormalObject]:
    return _lookup_record(crs_formal_object_records(), "object_id", object_id)


def crs_formal_object_format(formal_object: CrsFormalObject | str) -> str:
    record = formal_object
    if isinstance(formal_object, str):
        record = crs_formal_object_record_lookup(formal_object)
        if record is None:
            raise KeyError(f"unknown CRS formal object: {formal_object}")

    return _format_key_value_lines(
        ("object_id", record.object_id),
        ("name", record.display_name),
        ("object_type", record.object_type.value),
        ("asset_path", record.asset_path),
        ("commitment", record.commitment.value),
        ("required_workflows", _format_token_string(record.required_by_workflows)),
        ("integration_targets", _format_token_string(record.integration_targets)),
    )


def crs_workflow_contracts() -> Tuple[Dict[str, Any], ...]:
    return tuple(crs_foundation_manifest()["workflow_contracts"])


def crs_workflow_contract_lookup(workflow_id: str) -> Optional[Dict[str, Any]]:
    return _lookup(crs_workflow_contracts(), "workflow_id", workflow_id)


@lru_cache(maxsize=1)
def crs_workflow_contract_records() -> Tuple[CrsWorkflowContract, ...]:
    return tuple(_workflow_contract_from_mapping(item) for item in crs_workflow_contracts())


def crs_workflow_contract_record_lookup(workflow_id: str) -> Optional[CrsWorkflowContract]:
    return _lookup_record(crs_workflow_contract_records(), "workflow_id", workflow_id)


def crs_workflow_contract_format(workflow: CrsWorkflowContract | str) -> str:
    record = workflow
    if isinstance(workflow, str):
        record = crs_workflow_contract_record_lookup(workflow)
        if record is None:
            raise KeyError(f"unknown CRS workflow contract: {workflow}")

    return _format_key_value_lines(
        ("workflow_id", record.workflow_id),
        ("name", record.display_name),
        ("required_objects", _format_token_string(record.required_objects)),
        ("outputs", _format_token_string(record.outputs)),
        ("commitment", record.commitment.value),
    )


def crs_stage_deliveries() -> Tuple[Dict[str, Any], ...]:
    return tuple(crs_foundation_manifest()["stage_deliveries"])


def crs_stage_delivery_lookup(delivery_id: str) -> Optional[Dict[str, Any]]:
    return _lookup(crs_stage_deliveries(), "delivery_id", delivery_id)


@lru_cache(maxsize=1)
def crs_stage_delivery_records() -> Tuple[CrsStageDelivery, ...]:
    return tuple(_stage_delivery_from_mapping(item) for item in crs_stage_deliveries())


def crs_stage_delivery_record_lookup(delivery_id: str) -> Optional[CrsStageDelivery]:
    return _lookup_record(crs_stage_delivery_records(), "delivery_id", delivery_id)


def crs_stage_delivery_format(delivery: CrsStageDelivery | str) -> str:
    record = delivery
    if isinstance(delivery, str):
        record = crs_stage_delivery_record_lookup(delivery)
        if record is None:
            raise KeyError(f"unknown CRS stage delivery: {delivery}")

    return _format_key_value_lines(
        ("delivery_id", record.delivery_id),
        ("stage", record.stage.value),
        ("category", record.category),
        ("asset_id", record.asset_id),
        ("asset_path", record.asset_path),
        ("commitment", record.commitment.value),
        ("completion_rule", record.completion_rule),
        ("consumer_workflows", _format_token_string(record.consumer_workflows)),
        ("integration_targets", _format_token_string(record.integration_targets)),
    )


def crs_acceptance_report() -> Dict[str, Any]:
    return crs_foundation_manifest()["acceptance_report"]


def crs_public_samples() -> Tuple[Dict[str, Any], ...]:
    return tuple(crs_foundation_manifest()["public_samples"])


def crs_public_sample_lookup(sample_id: str) -> Optional[Dict[str, Any]]:
    return _lookup(crs_public_samples(), "sample_id", sample_id)


@lru_cache(maxsize=1)
def crs_public_sample_records() -> Tuple[CrsPublicSample, ...]:
    return tuple(_public_sample_from_mapping(item) for item in crs_public_samples())


def crs_public_sample_record_lookup(sample_id: str) -> Optional[CrsPublicSample]:
    return _lookup_record(crs_public_sample_records(), "sample_id", sample_id)


def _public_sample_ids_from_assets(*asset_groups: Tuple[str, ...]) -> Tuple[str, ...]:
    sample_ids_by_asset = {sample.asset_path: sample.sample_id for sample in crs_public_sample_records()}
    sample_ids = []
    seen = set()
    for assets in asset_groups:
        for asset in assets:
            sample_id = sample_ids_by_asset.get(asset)
            if sample_id and sample_id not in seen:
                seen.add(sample_id)
                sample_ids.append(sample_id)
    return tuple(sample_ids)


def crs_public_sample_format(public_sample: CrsPublicSample | str) -> str:
    record = public_sample
    if isinstance(public_sample, str):
        record = crs_public_sample_record_lookup(public_sample)
        if record is None:
            raise KeyError(f"unknown CRS public sample: {public_sample}")

    return _format_key_value_lines(
        ("sample_id", record.sample_id),
        ("scenario", record.scenario),
        ("asset_path", record.asset_path),
        ("purpose", record.purpose),
        ("commitment", record.commitment.value),
    )


def crs_bridge_plans() -> Tuple[Dict[str, Any], ...]:
    return tuple(crs_asset("bridge_plans")["bridge_plans"])


def crs_bridge_plan_lookup(bridge_id: str) -> Optional[Dict[str, Any]]:
    return _lookup(crs_bridge_plans(), "bridge_id", bridge_id)


@lru_cache(maxsize=1)
def crs_bridge_plan_records() -> Tuple[CrsBridgePlan, ...]:
    native = _native_bridge_plan_records()
    if native:
        return native
    return tuple(_bridge_plan_from_mapping(item) for item in crs_bridge_plans())


def crs_bridge_plan_record_lookup(bridge_id: str) -> Optional[CrsBridgePlan]:
    native = _native_bridge_plan_record_lookup(bridge_id)
    if native is not None:
        return native
    return _lookup_record(crs_bridge_plan_records(), "bridge_id", bridge_id)


def crs_bridge_plan_format(plan: CrsBridgePlan | str) -> str:
    record = plan
    if isinstance(plan, str):
        record = crs_bridge_plan_record_lookup(plan)
        if record is None:
            raise KeyError(f"unknown CRS bridge plan: {plan}")

    return _format_key_value_lines(
        ("bridge_id", record.bridge_id),
        ("bridge_scope", record.bridge_scope),
        ("allowed_stage", record.allowed_stage.value),
        ("replacement_plan", record.replacement_plan),
        ("exit_condition", record.exit_condition),
        ("validation_reference", record.validation_reference),
    )


def crs_promotion_plans() -> Tuple[Dict[str, Any], ...]:
    return tuple(crs_asset("promotion_plans")["promotion_plans"])


def crs_promotion_plan_lookup(promotion_id: str) -> Optional[Dict[str, Any]]:
    return _lookup(crs_promotion_plans(), "promotion_id", promotion_id)


def crs_promotion_plan_for_capability(capability_id: str) -> Optional[Dict[str, Any]]:
    return _lookup(crs_promotion_plans(), "capability_id", capability_id)


@lru_cache(maxsize=1)
def crs_promotion_plan_records() -> Tuple[CrsPromotionPlan, ...]:
    native = _native_promotion_plan_records()
    if native:
        return native
    return tuple(_promotion_plan_from_mapping(item) for item in crs_promotion_plans())


def crs_promotion_plan_record_lookup(promotion_id: str) -> Optional[CrsPromotionPlan]:
    native = _native_promotion_plan_record_lookup(promotion_id)
    if native is not None:
        return native
    return _lookup_record(crs_promotion_plan_records(), "promotion_id", promotion_id)


def crs_promotion_plan_record_for_capability(
    capability_id: str,
) -> Optional[CrsPromotionPlan]:
    native = _native_promotion_plan_record_for_capability(capability_id)
    if native is not None:
        return native
    return _lookup_record(crs_promotion_plan_records(), "capability_id", capability_id)


def crs_promotion_plan_format(plan: CrsPromotionPlan | str) -> str:
    record = plan
    if isinstance(plan, str):
        record = crs_promotion_plan_record_lookup(plan)
        if record is None:
            raise KeyError(f"unknown CRS promotion plan: {plan}")

    return _format_key_value_lines(
        ("promotion_id", record.promotion_id),
        ("capability_id", record.capability_id),
        ("current_commitment", record.current_commitment.value),
        ("target_commitment", record.target_commitment.value),
        ("promotion_stage", record.promotion_stage.value),
        ("required_gates", _format_token_string(record.required_gate_ids)),
        ("evidence_assets", _format_token_string(record.evidence_assets)),
        ("exit_condition", record.exit_condition),
    )


def crs_reference_relations() -> Tuple[Dict[str, Any], ...]:
    return tuple(crs_foundation_manifest()["reference_relations"])


def crs_reference_relation_lookup(relation_id: str) -> Optional[Dict[str, Any]]:
    return _lookup(crs_reference_relations(), "relation_id", relation_id)


@lru_cache(maxsize=1)
def crs_reference_relation_records() -> Tuple[CrsReferenceRelation, ...]:
    native = _native_reference_relation_records()
    if native:
        return native
    return tuple(_reference_relation_from_mapping(item) for item in crs_reference_relations())


def crs_reference_relation_record_lookup(
    relation_id: str,
) -> Optional[CrsReferenceRelation]:
    native = _native_reference_relation_record_lookup(relation_id)
    if native is not None:
        return native
    return _lookup_record(crs_reference_relation_records(), "relation_id", relation_id)


def crs_reference_relation_format(relation: CrsReferenceRelation | str) -> str:
    record = relation
    if isinstance(relation, str):
        record = crs_reference_relation_record_lookup(relation)
        if record is None:
            raise KeyError(f"unknown CRS reference relation: {relation}")

    return _format_key_value_lines(
        ("relation_id", record.relation_id),
        ("workflow_id", record.workflow_id),
        ("subject_id", record.subject_id),
        ("reference_profile", record.reference_profile),
        ("relation_kind", record.relation_kind),
        ("requirement_note", record.requirement_note),
    )


def crs_runtime_alignment() -> Tuple[str, ...]:
    return tuple(crs_foundation_manifest()["runtime_alignment"])


def crs_integration_targets() -> Tuple[str, ...]:
    return tuple(crs_foundation_manifest()["integration_targets"])


def crs_reference_profiles() -> Tuple[str, ...]:
    return tuple(crs_foundation_manifest()["reference_profiles"])


@lru_cache(maxsize=1)
def crs_acceptance_report_record() -> CrsAcceptanceReport:
    native = _native_acceptance_report_record()
    if native is not None:
        return native
    payload = crs_acceptance_report()
    gates = tuple(
        CrsAcceptanceGate(
            gate_id=str(item["gate_id"]),
            dimension=str(item["dimension"]),
            metric_id=str(item["metric_id"]),
            comparator=str(item["comparator"]),
            threshold=float(item["threshold"]),
            observed_value=float(item["observed_value"]),
            unit=str(item["unit"]),
            passed=bool(item["passed"]),
            evidence_assets=_split_tokens(str(item["evidence_assets"])),
            diagnostic_tag=str(item["diagnostic_tag"]),
        )
        for item in payload["gates"]
    )
    return CrsAcceptanceReport(
        stage=_resolve_stage(str(payload["stage"])),
        gate_count=int(payload["gate_count"]),
        passed_gate_count=int(payload["passed_gate_count"]),
        failed_gate_count=int(payload["failed_gate_count"]),
        pass_ratio=float(payload["pass_ratio"]),
        all_passed=bool(payload["all_passed"]),
        gates=gates,
    )


def crs_acceptance_gates() -> Tuple[CrsAcceptanceGate, ...]:
    return crs_acceptance_report_record().gates


def crs_acceptance_gate_lookup(gate_id: str) -> Optional[CrsAcceptanceGate]:
    return _lookup_record(crs_acceptance_gates(), "gate_id", gate_id)


def crs_acceptance_gate_format(gate: CrsAcceptanceGate | str) -> str:
    record = gate
    if isinstance(gate, str):
        record = crs_acceptance_gate_lookup(gate)
        if record is None:
            raise KeyError(f"unknown CRS acceptance gate: {gate}")

    return _format_key_value_lines(
        ("gate_id", record.gate_id),
        ("dimension", record.dimension),
        ("metric_id", record.metric_id),
        ("comparator", record.comparator),
        ("threshold", f"{record.threshold:.6f}"),
        ("observed_value", f"{record.observed_value:.6f}"),
        ("unit", record.unit),
        ("passed", _format_bool_flag(record.passed)),
        ("evidence_assets", _format_token_string(record.evidence_assets)),
        ("diagnostic_tag", record.diagnostic_tag),
    )


def crs_acceptance_report_format(report: Optional[CrsAcceptanceReport] = None) -> str:
    report_record = crs_acceptance_report_record() if report is None else report
    gate_ids = tuple(gate.gate_id for gate in report_record.gates)
    passed_gate_ids = tuple(gate.gate_id for gate in report_record.gates if gate.passed)
    failed_gate_ids = tuple(gate.gate_id for gate in report_record.gates if not gate.passed)
    diagnostic_tags = tuple(gate.diagnostic_tag for gate in report_record.gates)
    evidence_assets = _merge_tokens(*(gate.evidence_assets for gate in report_record.gates))

    return _format_key_value_lines(
        ("stage", report_record.stage.value),
        ("gate_count", str(report_record.gate_count)),
        ("passed_gate_count", str(report_record.passed_gate_count)),
        ("failed_gate_count", str(report_record.failed_gate_count)),
        ("pass_ratio", f"{report_record.pass_ratio:.3f}"),
        ("all_passed", _format_bool_flag(report_record.all_passed)),
        ("gate_ids", _format_token_string(gate_ids)),
        ("passed_gate_ids", _format_token_string(passed_gate_ids)),
        ("failed_gate_ids", _format_token_string(failed_gate_ids)),
        ("diagnostic_tags", _format_token_string(diagnostic_tags)),
        ("evidence_assets", _format_token_string(evidence_assets)),
    )


@lru_cache(maxsize=1)
def crs_capability_commitment_split() -> Dict[str, Tuple[str, ...]]:
    public = []
    internal = []
    for item in crs_capabilities():
        capability_id = str(item["capability_id"])
        commitment = _resolve_commitment(str(item["commitment"]))
        if commitment is CrsCommitment.PUBLIC_MAINLINE:
            public.append(capability_id)
        else:
            internal.append(capability_id)
    return {
        "public_mainline": tuple(public),
        "internal_validation": tuple(internal),
    }


@lru_cache(maxsize=1)
def crs_workspace_asset_records() -> Tuple[CrsWorkspaceAsset, ...]:
    native = _native_workspace_asset_records()
    if native:
        return native
    return tuple(
        CrsWorkspaceAsset(
            object_type=_resolve_object_type(str(item["object_type"])),
            object_id=str(item["object_id"]),
            display_name=str(item["display_name"]),
            asset_path=str(item["asset_path"]),
            commitment=_resolve_commitment(str(item["commitment"])),
            reuse_workflows=_split_tokens(str(item["reuse_workflows"])),
            integration_targets=_split_tokens(str(item["integration_targets"])),
            compare_anchor=str(item["compare_anchor"]),
            archive_scope=str(item["archive_scope"]),
            trace_anchor=str(item["trace_anchor"]),
        )
        for item in crs_workspace_assets()
    )


def crs_workspace_asset_record_lookup(
    object_type: CrsObjectType | str,
    object_id: str,
) -> Optional[CrsWorkspaceAsset]:
    native = _native_workspace_asset_lookup(object_type, object_id)
    if native is not None:
        return native
    resolved_type = _resolve_object_type(object_type)
    for asset in crs_workspace_asset_records():
        if asset.object_type is resolved_type and asset.object_id == object_id:
            return asset
    return None


def crs_workspace_assets_for_workflow(workflow_id: str) -> Tuple[CrsWorkspaceAsset, ...]:
    native = _native_workspace_assets_for_workflow(workflow_id)
    if native is not None:
        return native
    return tuple(
        asset for asset in crs_workspace_asset_records() if workflow_id in asset.reuse_workflows
    )


def crs_workspace_asset_format(
    asset: CrsWorkspaceAsset | CrsObjectType | str,
    object_id: Optional[str] = None,
) -> str:
    asset_record = asset
    if not isinstance(asset, CrsWorkspaceAsset):
        if object_id is None:
            raise ValueError("object_id is required when asset is not a CrsWorkspaceAsset")
        asset_record = crs_workspace_asset_record_lookup(asset, object_id)
        if asset_record is None:
            raise KeyError(f"unknown CRS workspace asset: {asset}:{object_id}")

    native_text = _native_crs_workspace_asset_format(asset_record)
    if native_text is not None:
        return native_text

    return _format_key_value_lines(
        ("object_key", crs_workspace_asset_key(asset_record)),
        ("object_type", asset_record.object_type.value),
        ("object_id", asset_record.object_id),
        ("display_name", asset_record.display_name),
        ("asset_path", asset_record.asset_path),
        ("commitment", asset_record.commitment.value),
        ("reuse_workflows", _format_token_string(asset_record.reuse_workflows)),
        (
            "integration_targets",
            _format_token_string(asset_record.integration_targets),
        ),
        ("compare_anchor", asset_record.compare_anchor),
        ("archive_scope", asset_record.archive_scope),
        ("trace_anchor", asset_record.trace_anchor),
    )


def crs_workspace_asset_key(
    object_type: CrsWorkspaceAsset | CrsObjectType | str,
    object_id: Optional[str] = None,
) -> str:
    if isinstance(object_type, CrsWorkspaceAsset):
        return _workspace_asset_key(object_type.object_type, object_type.object_id)
    if object_id is None:
        raise ValueError("object_id is required when object_type is not a CrsWorkspaceAsset")
    return _workspace_asset_key(object_type, object_id)


def crs_workspace_compare_ready_asset_records() -> Tuple[CrsWorkspaceAsset, ...]:
    return tuple(asset for asset in crs_workspace_asset_records() if asset.compare_anchor)


def crs_workspace_compare_ready_asset_keys() -> Tuple[str, ...]:
    return tuple(crs_workspace_asset_key(asset) for asset in crs_workspace_compare_ready_asset_records())


def crs_workspace_archive_ready_asset_records() -> Tuple[CrsWorkspaceAsset, ...]:
    return tuple(
        asset
        for asset in crs_workspace_asset_records()
        if asset.archive_scope and asset.trace_anchor
    )


def crs_workspace_archive_ready_asset_keys() -> Tuple[str, ...]:
    return tuple(crs_workspace_asset_key(asset) for asset in crs_workspace_archive_ready_asset_records())


def crs_workspace_trace_ready_asset_records() -> Tuple[CrsWorkspaceAsset, ...]:
    return tuple(asset for asset in crs_workspace_asset_records() if asset.trace_anchor)


def crs_workspace_trace_ready_asset_keys() -> Tuple[str, ...]:
    return tuple(crs_workspace_asset_key(asset) for asset in crs_workspace_trace_ready_asset_records())


@lru_cache(maxsize=1)
def crs_workspace_entry_record() -> CrsWorkspaceEntry:
    payload = crs_workspace_entry()
    return CrsWorkspaceEntry(
        entry_id=str(payload["entry_id"]),
        display_name=str(payload["display_name"]),
        focus_workflows=tuple(str(item) for item in payload["focus_workflows"]),
        view_modes=tuple(str(item) for item in payload["view_modes"]),
        compare_ready_assets=tuple(str(item) for item in payload["compare_ready_assets"]),
        archive_ready_assets=tuple(str(item) for item in payload["archive_ready_assets"]),
        formal_asset_manifest={str(key): str(value) for key, value in payload["formal_asset_manifest"].items()},
        acceptance_report_source=str(payload["acceptance_report_source"]),
        acceptance_report=crs_acceptance_report_record(),
    )


def crs_workspace_entry_format(entry: CrsWorkspaceEntry | str | None = None) -> str:
    workspace_entry = entry
    if workspace_entry is None:
        workspace_entry = crs_workspace_entry_record()
    elif isinstance(workspace_entry, str):
        record = crs_workspace_entry_record()
        if workspace_entry != record.entry_id:
            raise KeyError(f"unknown CRS workspace entry: {workspace_entry}")
        workspace_entry = record

    native_text = _native_crs_workspace_entry_format(workspace_entry)
    if native_text is not None:
        return native_text

    coverage = crs_workspace_coverage()
    return _format_key_value_lines(
        ("entry_id", workspace_entry.entry_id),
        ("display_name", workspace_entry.display_name),
        ("focus_workflows", _format_token_string(workspace_entry.focus_workflows)),
        ("view_modes", _format_token_string(workspace_entry.view_modes)),
        ("workspace_asset_count", str(coverage.workspace_asset_count)),
        ("compare_ready_asset_count", str(coverage.compare_ready_asset_count)),
        ("archive_ready_asset_count", str(coverage.archive_ready_asset_count)),
        ("trace_ready_asset_count", str(coverage.trace_ready_asset_count)),
        (
            "compare_ready_assets",
            _format_token_string(workspace_entry.compare_ready_assets),
        ),
        (
            "archive_ready_assets",
            _format_token_string(workspace_entry.archive_ready_assets),
        ),
        (
            "formal_asset_manifest_keys",
            _format_token_string(tuple(workspace_entry.formal_asset_manifest.keys())),
        ),
        ("acceptance_report_source", workspace_entry.acceptance_report_source),
        (
            "all_workspace_assets_compare_ready",
            _format_bool_flag(coverage.all_workspace_assets_compare_ready),
        ),
        (
            "all_workspace_assets_archive_ready",
            _format_bool_flag(coverage.all_workspace_assets_archive_ready),
        ),
        (
            "all_task_sheets_trace_ready",
            _format_bool_flag(coverage.all_task_sheets_trace_ready),
        ),
    )


@lru_cache(maxsize=1)
def crs_workspace_coverage() -> CrsWorkspaceCoverage:
    assets = crs_workspace_asset_records()
    compare_ready_assets = crs_workspace_compare_ready_asset_keys()
    archive_ready_assets = crs_workspace_archive_ready_asset_keys()
    trace_ready_assets = crs_workspace_trace_ready_asset_keys()
    native = _native_workspace_coverage_summary()

    if native is not None:
        return CrsWorkspaceCoverage(
            entry_id=_native_text(native.entry_id),
            workspace_asset_count=int(native.workspace_asset_count),
            compare_ready_assets=compare_ready_assets,
            archive_ready_assets=archive_ready_assets,
            trace_ready_assets=trace_ready_assets,
            compare_ready_asset_count=int(native.compare_ready_asset_count),
            archive_ready_asset_count=int(native.archive_ready_asset_count),
            trace_ready_asset_count=int(native.trace_ready_asset_count),
            all_workspace_assets_compare_ready=bool(native.all_workspace_assets_compare_ready),
            all_workspace_assets_archive_ready=bool(native.all_workspace_assets_archive_ready),
            all_task_sheets_trace_ready=bool(native.all_task_sheets_trace_ready),
        )

    trace_reports = crs_task_trace_reports()
    return CrsWorkspaceCoverage(
        entry_id=HALA_CRS_WORKSPACE_ENTRY_ID,
        workspace_asset_count=len(assets),
        compare_ready_assets=compare_ready_assets,
        archive_ready_assets=archive_ready_assets,
        trace_ready_assets=trace_ready_assets,
        compare_ready_asset_count=len(compare_ready_assets),
        archive_ready_asset_count=len(archive_ready_assets),
        trace_ready_asset_count=len(trace_ready_assets),
        all_workspace_assets_compare_ready=len(compare_ready_assets) == len(assets),
        all_workspace_assets_archive_ready=len(archive_ready_assets) == len(assets),
        all_task_sheets_trace_ready=sum(report.traceable for report in trace_reports) == len(trace_reports),
    )


def crs_workspace_coverage_format(
    coverage: CrsWorkspaceCoverage | str | None = None,
) -> str:
    coverage_record = coverage
    if coverage_record is None:
        coverage_record = crs_workspace_coverage()
    elif isinstance(coverage_record, str):
        record = crs_workspace_coverage()
        if coverage_record != record.entry_id:
            raise KeyError(f"unknown CRS workspace coverage entry: {coverage_record}")
        coverage_record = record

    native_text = _native_crs_workspace_coverage_format(coverage_record)
    if native_text is not None:
        return native_text

    return _format_key_value_lines(
        ("entry_id", coverage_record.entry_id),
        ("workspace_asset_count", str(coverage_record.workspace_asset_count)),
        ("compare_ready_asset_count", str(coverage_record.compare_ready_asset_count)),
        ("archive_ready_asset_count", str(coverage_record.archive_ready_asset_count)),
        ("trace_ready_asset_count", str(coverage_record.trace_ready_asset_count)),
        (
            "compare_ready_assets",
            _format_token_string(coverage_record.compare_ready_assets),
        ),
        (
            "archive_ready_assets",
            _format_token_string(coverage_record.archive_ready_assets),
        ),
        ("trace_ready_assets", _format_token_string(coverage_record.trace_ready_assets)),
        (
            "all_workspace_assets_compare_ready",
            _format_bool_flag(coverage_record.all_workspace_assets_compare_ready),
        ),
        (
            "all_workspace_assets_archive_ready",
            _format_bool_flag(coverage_record.all_workspace_assets_archive_ready),
        ),
        (
            "all_task_sheets_trace_ready",
            _format_bool_flag(coverage_record.all_task_sheets_trace_ready),
        ),
    )


@lru_cache(maxsize=1)
def crs_freeze_summary() -> CrsFreezeSummary:
    native = _native_freeze_summary()
    report = crs_freeze_readiness_report()
    derived_summary = CrsFreezeSummary(
        packet=report.packet,
        stage=report.stage,
        public_capability_count=report.public_capability_count,
        internal_capability_count=report.internal_capability_count,
        compare_ready_asset_count=report.compare_ready_asset_count,
        archive_ready_asset_count=report.archive_ready_asset_count,
        traceable_task_sheet_count=report.traceable_task_sheet_count,
        formal_object_count=report.formal_object_count,
        workflow_count=report.workflow_count,
        stage_delivery_count=report.stage_delivery_count,
        public_sample_count=report.public_sample_count,
        bridge_plan_count=report.bridge_plan_count,
        promotion_plan_count=report.promotion_plan_count,
        all_acceptance_passed=report.all_acceptance_passed,
        all_core_formats_covered=report.all_core_formats_covered,
    )

    # Only trust the native summary when it agrees with the current frozen asset graph.
    # This keeps the public summary stable while local DLLs lag behind source assets.
    if native is not None:
        native_summary = _freeze_summary_from_native(native)
        if native_summary == derived_summary:
            return native_summary
    return derived_summary


def crs_freeze_summary_format(
    summary: CrsFreezeSummary | str | None = None,
) -> str:
    summary_record = summary
    if summary_record is None:
        summary_record = crs_freeze_summary()
    elif isinstance(summary_record, str):
        record = crs_freeze_summary()
        if summary_record != record.packet:
            raise KeyError(f"unknown CRS freeze summary packet: {summary_record}")
        summary_record = record

    native_text = _native_crs_freeze_summary_format(summary_record)
    if native_text is not None:
        return native_text

    return _format_key_value_lines(
        ("packet_id", summary_record.packet),
        ("stage", summary_record.stage.value),
        ("public_capability_count", str(summary_record.public_capability_count)),
        ("internal_capability_count", str(summary_record.internal_capability_count)),
        ("compare_ready_asset_count", str(summary_record.compare_ready_asset_count)),
        ("archive_ready_asset_count", str(summary_record.archive_ready_asset_count)),
        ("traceable_task_sheet_count", str(summary_record.traceable_task_sheet_count)),
        ("formal_object_count", str(summary_record.formal_object_count)),
        ("workflow_count", str(summary_record.workflow_count)),
        ("stage_delivery_count", str(summary_record.stage_delivery_count)),
        ("public_sample_count", str(summary_record.public_sample_count)),
        ("bridge_plan_count", str(summary_record.bridge_plan_count)),
        ("promotion_plan_count", str(summary_record.promotion_plan_count)),
        ("all_acceptance_passed", _format_bool_flag(summary_record.all_acceptance_passed)),
        ("all_core_formats_covered", _format_bool_flag(summary_record.all_core_formats_covered)),
    )


@lru_cache(maxsize=1)
def crs_foundation_packet_record() -> CrsFoundationPacket:
    payload = crs_foundation_packet()
    return CrsFoundationPacket(
        packet=str(payload["packet"]),
        stage=_resolve_stage(str(payload["stage"])),
        version_semantics=str(payload["version_semantics"]),
        workspace_entry_id=str(payload["workspace_entry_id"]),
        public_capabilities=tuple(str(item) for item in payload["public_capabilities"]),
        internal_capabilities=tuple(str(item) for item in payload["internal_capabilities"]),
        frozen_asset_ids=tuple(str(item) for item in payload["frozen_asset_ids"]),
        acceptance_gate_ids=tuple(str(item) for item in payload["acceptance_gate_ids"]),
        public_sample_ids=tuple(str(item) for item in payload["public_sample_ids"]),
        bridge_plan_ids=tuple(str(item) for item in payload["bridge_plan_ids"]),
        promotion_plan_ids=tuple(str(item) for item in payload["promotion_plan_ids"]),
        asset_paths=tuple(crs_asset_manifest().values()),
    )


def crs_foundation_packet_format(
    packet: CrsFoundationPacket | str | None = None,
) -> str:
    packet_record = packet
    if packet_record is None:
        packet_record = crs_foundation_packet_record()
    elif isinstance(packet_record, str):
        record = crs_foundation_packet_record()
        if packet_record != record.packet:
            raise KeyError(f"unknown CRS foundation packet: {packet_record}")
        packet_record = record

    return _format_key_value_lines(
        ("packet", packet_record.packet),
        ("stage", packet_record.stage.value),
        ("version_semantics", packet_record.version_semantics),
        ("workspace_entry_id", packet_record.workspace_entry_id),
        ("public_capabilities", _format_token_string(packet_record.public_capabilities)),
        (
            "internal_capabilities",
            _format_token_string(packet_record.internal_capabilities),
        ),
        ("frozen_asset_ids", _format_token_string(packet_record.frozen_asset_ids)),
        (
            "acceptance_gate_ids",
            _format_token_string(packet_record.acceptance_gate_ids),
        ),
        ("public_sample_ids", _format_token_string(packet_record.public_sample_ids)),
        ("bridge_plan_ids", _format_token_string(packet_record.bridge_plan_ids)),
        (
            "promotion_plan_ids",
            _format_token_string(packet_record.promotion_plan_ids),
        ),
        ("asset_paths", _format_token_string(packet_record.asset_paths)),
    )


def crs_registry_compare_pairs_for_crs(crs_id: str) -> Tuple[Dict[str, Any], ...]:
    return tuple(
        pair
        for pair in crs_registry_compare_pairs()
        if pair["left_crs_id"] == crs_id or pair["right_crs_id"] == crs_id
    )


def crs_registry_compare(left_crs_id: str, right_crs_id: str) -> CrsRegistryDiff:
    native = _native_crs_registry_compare(left_crs_id, right_crs_id)
    if native is not None:
        return native
    return _python_crs_registry_compare(left_crs_id, right_crs_id)


def crs_registry_diff_format(
    diff_or_left: CrsRegistryDiff | str,
    right_crs_id: Optional[str] = None,
) -> str:
    record = diff_or_left
    if isinstance(diff_or_left, str):
        if right_crs_id is None:
            raise ValueError("right_crs_id is required when formatting by CRS id pair")
        record = crs_registry_compare(diff_or_left, right_crs_id)

    return _format_key_value_lines(
        ("left_crs", record.left_crs_id),
        ("right_crs", record.right_crs_id),
        ("same_datum", _format_bool_flag(record.same_datum)),
        ("same_temporal_frame", _format_bool_flag(record.same_temporal_frame)),
        ("same_coordinate_kind", _format_bool_flag(record.same_coordinate_kind)),
        ("same_unit", _format_bool_flag(record.same_unit)),
        ("same_axis_count", _format_bool_flag(record.same_axis_count)),
        ("accuracy_gap_m", f"{record.accuracy_gap_m:.6f}"),
        ("epoch_gap_years", f"{record.epoch_gap_years:.6f}"),
        ("compatibility_score", f"{record.compatibility_score:.3f}"),
        ("compare_basis", record.compare_basis),
    )


@lru_cache(maxsize=1)
def crs_archive_records() -> Tuple[CrsArchiveRecord, ...]:
    native = _native_archive_records()
    if native:
        return native
    packet = crs_foundation_packet_record()
    records = []
    for asset in crs_workspace_asset_records():
        version_tag = packet.version_semantics
        if asset.object_type is CrsObjectType.REMOTE_SENSING_TASK_SHEET:
            task_sheet = crs_remote_sensing_task_sheet_lookup(asset.object_id)
            if task_sheet and task_sheet.get("version_traces"):
                version_tag = str(task_sheet["version_traces"][-1]["version_tag"])
        records.append(
            CrsArchiveRecord(
                object_type=asset.object_type,
                object_id=asset.object_id,
                display_name=asset.display_name,
                workflow_ids=asset.reuse_workflows,
                asset_path=asset.asset_path,
                version_tag=version_tag,
                commitment=asset.commitment,
                integration_targets=asset.integration_targets,
                compare_anchor=asset.compare_anchor,
                archive_scope=asset.archive_scope,
                trace_anchor=asset.trace_anchor,
            )
        )
    return tuple(records)


def crs_archive_record_lookup(
    object_type: CrsObjectType | str,
    object_id: str,
) -> Optional[CrsArchiveRecord]:
    native = _native_archive_record_lookup(object_type, object_id)
    if native is not None:
        return native
    resolved_type = _resolve_object_type(object_type)
    for record in crs_archive_records():
        if record.object_type is resolved_type and record.object_id == object_id:
            return record
    return None


def crs_archive_record_format(
    record: CrsArchiveRecord | CrsObjectType | str,
    object_id: Optional[str] = None,
) -> str:
    archive_record = record
    if not isinstance(record, CrsArchiveRecord):
        if object_id is None:
            raise ValueError("object_id is required when record is not a CrsArchiveRecord")
        archive_record = crs_archive_record_lookup(record, object_id)
        if archive_record is None:
            raise KeyError(f"unknown CRS archive record: {record}:{object_id}")

    return _format_key_value_lines(
        ("object_key", _workspace_asset_key(archive_record.object_type, archive_record.object_id)),
        ("object_type", archive_record.object_type.value),
        ("object_id", archive_record.object_id),
        ("display_name", archive_record.display_name),
        ("workflow_ids", _format_token_string(archive_record.workflow_ids)),
        ("asset_path", archive_record.asset_path),
        ("version_tag", archive_record.version_tag),
        ("commitment", archive_record.commitment.value),
        (
            "integration_targets",
            _format_token_string(archive_record.integration_targets),
        ),
        ("compare_anchor", archive_record.compare_anchor),
        ("archive_scope", archive_record.archive_scope),
        ("trace_anchor", archive_record.trace_anchor),
    )


def _asset_snapshot_payload_lookup(
    object_type: CrsObjectType | str,
    object_id: str,
) -> Optional[CrsRegistryEntry | CrsSurveyAreaTemplate | CrsRemoteSensingTaskSheet | CrsDemLayerCache]:
    resolved_type = _resolve_object_type(object_type)
    if resolved_type is CrsObjectType.CRS_REGISTRY:
        return crs_registry_entry_record_lookup(object_id)
    if resolved_type is CrsObjectType.SURVEY_AREA_TEMPLATE:
        return crs_survey_area_template_record_lookup(object_id)
    if resolved_type is CrsObjectType.REMOTE_SENSING_TASK_SHEET:
        return crs_remote_sensing_task_sheet_record_lookup(object_id)
    return crs_dem_layer_cache_record_lookup(object_id)


def _asset_version_tag(
    payload: CrsRegistryEntry | CrsSurveyAreaTemplate | CrsRemoteSensingTaskSheet | CrsDemLayerCache,
    default_version_tag: str,
) -> str:
    if isinstance(payload, CrsRemoteSensingTaskSheet) and payload.version_traces:
        return payload.version_traces[-1].version_tag
    return default_version_tag


def _registry_entry_summary_text(record: CrsRegistryEntry) -> str:
    return _format_key_value_lines(
        ("crs_id", record.crs_id),
        ("name", record.display_name),
        ("authority", record.authority),
        ("datum", record.datum_id),
        ("kind", record.coordinate_kind),
        ("system", record.coordinate_system),
        ("pipeline", record.projection_pipeline),
        ("unit", record.unit_name),
        ("area", record.area_of_use),
        ("temporal_frame", record.temporal_frame_id),
        ("vertical_reference", record.vertical_reference_id),
        ("asset_path", record.asset_path),
        ("comparison_group", record.comparison_group),
        ("commitment", record.commitment.value),
        ("srid", str(record.srid)),
        ("axis_count", str(record.axis_count)),
        ("reference_epoch", f"{record.reference_epoch:.3f}"),
        ("measurement_accuracy_m", f"{record.measurement_accuracy_m:.6f}"),
        ("supports_geodesic_mainline", _format_bool_flag(record.supports_geodesic_mainline)),
        (
            "supports_seven_parameter_chain",
            _format_bool_flag(record.supports_seven_parameter_chain),
        ),
        (
            "supports_grid_correction_chain",
            _format_bool_flag(record.supports_grid_correction_chain),
        ),
        (
            "supports_projection_pipeline_eval",
            _format_bool_flag(record.supports_projection_pipeline_eval),
        ),
    )


def _survey_area_template_summary_text(record: CrsSurveyAreaTemplate) -> str:
    return _format_key_value_lines(
        ("template_id", record.template_id),
        ("name", record.display_name),
        ("scenario", record.scenario),
        ("workflow", record.workflow_id),
        ("horizontal_crs", record.default_horizontal_crs_id),
        ("vertical_reference", record.default_vertical_reference_id),
        ("temporal_frame", record.default_temporal_frame_id),
        ("default_reference_epoch", f"{record.default_reference_epoch:.3f}"),
        ("temporal_reference_policy", record.temporal_reference_policy),
        ("integration_targets", _format_token_string(record.integration_targets)),
        ("input_formats", _format_token_string(record.input_formats)),
        ("output_formats", _format_token_string(record.output_formats)),
        ("dem_cache", record.dem_cache_id),
        ("boundary_version", record.boundary_version_declaration),
        ("boundary_unit", record.boundary_unit_declaration),
        ("boundary_encoding", record.boundary_encoding_declaration),
        ("boundary_precision", record.boundary_precision_declaration),
        ("guidance_note", record.guidance_note),
        ("asset_path", record.asset_path),
        ("commitment", record.commitment.value),
        ("nominal_map_scale", f"{record.nominal_map_scale:.3f}"),
        ("nominal_resolution_m", f"{record.nominal_resolution_m:.3f}"),
        ("max_ground_control_error_m", f"{record.max_ground_control_error_m:.3f}"),
    )


def _asset_snapshot_payload_format(
    payload: CrsRegistryEntry | CrsSurveyAreaTemplate | CrsRemoteSensingTaskSheet | CrsDemLayerCache,
) -> str:
    if isinstance(payload, CrsRegistryEntry):
        return _registry_entry_summary_text(payload)
    if isinstance(payload, CrsSurveyAreaTemplate):
        return _survey_area_template_summary_text(payload)
    if isinstance(payload, CrsRemoteSensingTaskSheet):
        return crs_remote_sensing_task_sheet_format(payload)
    return crs_dem_layer_cache_format(payload)


def crs_asset_snapshot_record_lookup(
    object_type: CrsObjectType | str,
    object_id: str,
) -> Optional[CrsAssetSnapshot]:
    native = _native_asset_snapshot_record_lookup(object_type, object_id)
    if native is not None:
        corrected_version_tag = _asset_version_tag(native.payload, native.version_tag)
        if corrected_version_tag != native.version_tag:
            return replace(native, version_tag=corrected_version_tag)
        return native
    resolved_type = _resolve_object_type(object_type)
    payload = _asset_snapshot_payload_lookup(resolved_type, object_id)
    if payload is None:
        return None
    packet = crs_foundation_packet_record()
    return CrsAssetSnapshot(
        object_type=resolved_type,
        object_id=object_id,
        asset_path=payload.asset_path,
        schema_version=_native_crs_schema_version(),
        version_tag=_asset_version_tag(payload, packet.version_semantics),
        payload=payload,
    )


def crs_asset_snapshot_format(
    snapshot: CrsAssetSnapshot | CrsObjectType | str,
    object_id: Optional[str] = None,
) -> str:
    snapshot_record = snapshot
    if not isinstance(snapshot, CrsAssetSnapshot):
        if object_id is None:
            raise ValueError("object_id is required when snapshot is not a CrsAssetSnapshot")
        snapshot_record = crs_asset_snapshot_record_lookup(snapshot, object_id)
        if snapshot_record is None:
            raise KeyError(f"unknown CRS asset snapshot: {snapshot}:{object_id}")

    header = _format_key_value_lines(
        ("snapshot_object_key", _workspace_asset_key(snapshot_record.object_type, snapshot_record.object_id)),
        ("snapshot_object_type", snapshot_record.object_type.value),
        ("snapshot_object_id", snapshot_record.object_id),
        ("snapshot_asset_path", snapshot_record.asset_path),
        ("snapshot_schema_version", str(snapshot_record.schema_version)),
        ("snapshot_version_tag", snapshot_record.version_tag),
    )
    return header + _asset_snapshot_payload_format(snapshot_record.payload)


@lru_cache(maxsize=1)
def crs_workflow_asset_bundles() -> Tuple[CrsWorkflowAssetBundle, ...]:
    native = _native_workflow_asset_bundles()
    if native:
        return native
    bundles = []
    for workflow in crs_workflow_contracts():
        workflow_id = str(workflow["workflow_id"])
        required_objects = _split_tokens(str(workflow["required_objects"]))
        assets = crs_workspace_assets_for_workflow(workflow_id)
        present_object_types = {asset.object_type.value for asset in assets}
        missing_required_objects = tuple(
            object_id for object_id in required_objects if object_id not in present_object_types
        )
        bundles.append(
            CrsWorkflowAssetBundle(
                workflow_id=workflow_id,
                display_name=str(workflow["display_name"]),
                required_objects=required_objects,
                output_objects=_split_tokens(str(workflow["outputs"])),
                asset_ids=tuple(asset.object_id for asset in assets),
                compare_ready_asset_ids=tuple(asset.object_id for asset in assets if asset.compare_anchor),
                archive_ready_asset_ids=tuple(
                    asset.object_id for asset in assets if asset.archive_scope and asset.trace_anchor
                ),
                trace_ready_asset_ids=tuple(asset.object_id for asset in assets if asset.trace_anchor),
                integration_targets=_merge_tokens(*(asset.integration_targets for asset in assets)),
                missing_required_objects=missing_required_objects,
                public_mainline_ready=not missing_required_objects
                and all(asset.commitment is CrsCommitment.PUBLIC_MAINLINE for asset in assets),
            )
        )
    return tuple(bundles)


def crs_workflow_asset_bundle(workflow_id: str) -> Optional[CrsWorkflowAssetBundle]:
    native = _native_workflow_asset_bundle_lookup(workflow_id)
    if native is not None:
        return native
    return _lookup_record(crs_workflow_asset_bundles(), "workflow_id", workflow_id)


def crs_workflow_asset_bundle_format(
    bundle: CrsWorkflowAssetBundle | str,
) -> str:
    workflow_bundle = bundle
    if isinstance(bundle, str):
        workflow_bundle = crs_workflow_asset_bundle(bundle)
        if workflow_bundle is None:
            raise KeyError(f"unknown CRS workflow asset bundle: {bundle}")

    native_text = _native_crs_workflow_asset_bundle_format(workflow_bundle)
    if native_text is not None:
        return native_text

    return _format_key_value_lines(
        ("workflow_id", workflow_bundle.workflow_id),
        ("display_name", workflow_bundle.display_name),
        ("required_objects", _format_token_string(workflow_bundle.required_objects)),
        ("output_objects", _format_token_string(workflow_bundle.output_objects)),
        ("asset_ids", _format_token_string(workflow_bundle.asset_ids)),
        (
            "compare_ready_asset_ids",
            _format_token_string(workflow_bundle.compare_ready_asset_ids),
        ),
        (
            "archive_ready_asset_ids",
            _format_token_string(workflow_bundle.archive_ready_asset_ids),
        ),
        (
            "trace_ready_asset_ids",
            _format_token_string(workflow_bundle.trace_ready_asset_ids),
        ),
        (
            "integration_targets",
            _format_token_string(workflow_bundle.integration_targets),
        ),
        (
            "missing_required_objects",
            _format_token_string(workflow_bundle.missing_required_objects),
        ),
        (
            "public_mainline_ready",
            _format_bool_flag(workflow_bundle.public_mainline_ready),
        ),
    )


@lru_cache(maxsize=1)
def crs_workflow_freeze_records() -> Tuple[CrsWorkflowFreezeRecord, ...]:
    native = _native_workflow_freeze_records()
    if native:
        return native

    records = []
    for workflow in crs_workflow_contracts():
        workflow_id = str(workflow["workflow_id"])
        bundle = crs_workflow_asset_bundle(workflow_id)
        assets = crs_workspace_assets_for_workflow(workflow_id)
        routes = crs_format_routes_for_workflow(workflow_id)
        contracts = crs_temporal_reference_contract_records_for_workflow(workflow_id)
        task_reports = crs_task_trace_reports_for_workflow(workflow_id)
        chains = crs_execution_chain_records_for_workflow(workflow_id)
        workspace_asset_keys = tuple(crs_workspace_asset_key(asset) for asset in assets)
        compare_ready_asset_keys = tuple(
            crs_workspace_asset_key(asset) for asset in assets if asset.compare_anchor
        )
        archive_ready_asset_keys = tuple(
            crs_workspace_asset_key(asset)
            for asset in assets
            if asset.archive_scope and asset.trace_anchor
        )
        trace_ready_asset_keys = tuple(
            crs_workspace_asset_key(asset) for asset in assets if asset.trace_anchor
        )
        public_chains = tuple(
            chain for chain in chains if chain.current_commitment is CrsCommitment.PUBLIC_MAINLINE
        )
        internal_validation_chains = tuple(
            chain
            for chain in chains
            if chain.current_commitment is CrsCommitment.INTERNAL_VALIDATION
        )
        manifest_reuse_ids = tuple(
            str(point["reuse_id"])
            for point in crs_shared_reuse_points()
            if workflow_id in _split_tokens(str(point["consumer_workflows"]))
        )
        chain_reuse_ids = (
            _merge_tokens(*(chain.shared_reuse_ids for chain in chains)) if chains else ()
        )
        bridge_dependency_ids = (
            _merge_tokens(*(chain.bridge_dependencies for chain in chains)) if chains else ()
        )
        chain_capability_ids = {chain.capability_id for chain in chains}
        promotion_plans = tuple(
            plan for plan in crs_promotion_plan_records() if plan.capability_id in chain_capability_ids
        )
        required_gate_ids = (
            _merge_tokens(*(plan.required_gate_ids for plan in promotion_plans))
            if promotion_plans
            else ()
        )
        gate_evidence_assets = _merge_tokens(
            *(
                gate.evidence_assets
                for gate_id in required_gate_ids
                for gate in [crs_acceptance_gate_lookup(gate_id)]
                if gate is not None
            )
        )
        bridge_validation_assets = tuple(
            bridge.validation_reference
            for bridge_id in bridge_dependency_ids
            for bridge in [crs_bridge_plan_record_lookup(bridge_id)]
            if bridge is not None
        )
        public_sample_ids = _public_sample_ids_from_assets(
            tuple(route.baseline_reference for route in routes if route.baseline_reference),
            tuple(
                report.latest_evidence_asset
                for report in task_reports
                if report.latest_evidence_asset
            ),
            gate_evidence_assets,
            tuple(chain.baseline_reference for chain in chains if chain.baseline_reference),
            *(chain.evidence_assets for chain in chains),
            bridge_validation_assets,
        )
        temporal_reference_aligned = all(
            contract.alignment_status.startswith("aligned") for contract in contracts
        )
        task_traceability_ready = all(report.traceable for report in task_reports)
        public_chain_archive_ready = all(chain.archive_ready for chain in public_chains)
        public_chain_trace_ready = all(chain.trace_ready for chain in public_chains)
        compare_ready = bool(workspace_asset_keys) and len(compare_ready_asset_keys) == len(
            workspace_asset_keys
        )
        archive_ready = bool(workspace_asset_keys) and len(archive_ready_asset_keys) == len(
            workspace_asset_keys
        )
        archive_ready = archive_ready and public_chain_archive_ready
        trace_ready = bool(workspace_asset_keys) and len(trace_ready_asset_keys) == len(
            workspace_asset_keys
        )
        trace_ready = trace_ready and public_chain_trace_ready and task_traceability_ready

        blocking_reasons = []
        if not bundle or not bundle.public_mainline_ready:
            blocking_reasons.append("public_mainline_assets")
        if not compare_ready:
            blocking_reasons.append("compare_ready_assets")
        if not archive_ready:
            blocking_reasons.append("archive_ready_assets")
        if len(trace_ready_asset_keys) != len(workspace_asset_keys):
            blocking_reasons.append("trace_ready_assets")
        if not public_chain_trace_ready:
            blocking_reasons.append("public_execution_trace")
        if not task_traceability_ready:
            blocking_reasons.append("task_sheet_traceability")
        if not temporal_reference_aligned:
            blocking_reasons.append("temporal_reference_contracts")

        records.append(
            CrsWorkflowFreezeRecord(
                workflow_id=workflow_id,
                display_name=str(workflow["display_name"]),
                required_objects=_split_tokens(str(workflow["required_objects"])),
                output_objects=_split_tokens(str(workflow["outputs"])),
                workspace_asset_keys=workspace_asset_keys,
                compare_ready_asset_keys=compare_ready_asset_keys,
                archive_ready_asset_keys=archive_ready_asset_keys,
                trace_ready_asset_keys=trace_ready_asset_keys,
                format_route_ids=tuple(route.route_id for route in routes),
                temporal_contract_ids=tuple(contract.contract_id for contract in contracts),
                task_trace_report_ids=tuple(report.task_sheet_id for report in task_reports),
                public_sample_ids=public_sample_ids,
                public_execution_chain_ids=tuple(chain.chain_id for chain in public_chains),
                internal_validation_chain_ids=tuple(
                    chain.chain_id for chain in internal_validation_chains
                ),
                reference_relation_ids=tuple(
                    str(relation["relation_id"])
                    for relation in crs_reference_relations()
                    if str(relation.get("workflow_id")) == workflow_id
                ),
                shared_reuse_ids=_merge_tokens(manifest_reuse_ids, chain_reuse_ids),
                bridge_dependency_ids=bridge_dependency_ids,
                integration_targets=_merge_tokens(*(asset.integration_targets for asset in assets)),
                public_mainline_ready=bool(bundle and bundle.public_mainline_ready),
                compare_ready=compare_ready,
                archive_ready=archive_ready,
                trace_ready=trace_ready,
                temporal_reference_aligned=temporal_reference_aligned,
                task_traceability_ready=task_traceability_ready,
                freeze_ready=not blocking_reasons,
                blocking_reasons=tuple(blocking_reasons),
            )
        )
    return tuple(records)


def crs_workflow_freeze_record_lookup(workflow_id: str) -> Optional[CrsWorkflowFreezeRecord]:
    native = _native_workflow_freeze_record_lookup(workflow_id)
    if native is not None:
        return native
    return _lookup_record(crs_workflow_freeze_records(), "workflow_id", workflow_id)


def crs_workflow_freeze_record_format(
    record: CrsWorkflowFreezeRecord | str,
) -> str:
    workflow_record = record
    if isinstance(record, str):
        workflow_record = crs_workflow_freeze_record_lookup(record)
        if workflow_record is None:
            raise KeyError(f"unknown CRS workflow freeze record: {record}")

    native_text = _native_crs_workflow_freeze_record_format(workflow_record)
    if native_text is not None:
        return native_text

    return _format_key_value_lines(
        ("workflow_id", workflow_record.workflow_id),
        ("name", workflow_record.display_name),
        ("required_objects", _format_token_string(workflow_record.required_objects)),
        ("output_objects", _format_token_string(workflow_record.output_objects)),
        (
            "workspace_asset_keys",
            _format_token_string(workflow_record.workspace_asset_keys),
        ),
        (
            "compare_ready_asset_keys",
            _format_token_string(workflow_record.compare_ready_asset_keys),
        ),
        (
            "archive_ready_asset_keys",
            _format_token_string(workflow_record.archive_ready_asset_keys),
        ),
        (
            "trace_ready_asset_keys",
            _format_token_string(workflow_record.trace_ready_asset_keys),
        ),
        ("format_route_ids", _format_token_string(workflow_record.format_route_ids)),
        (
            "temporal_contract_ids",
            _format_token_string(workflow_record.temporal_contract_ids),
        ),
        (
            "task_trace_report_ids",
            _format_token_string(workflow_record.task_trace_report_ids),
        ),
        (
            "public_sample_ids",
            _format_token_string(workflow_record.public_sample_ids),
        ),
        (
            "public_execution_chain_ids",
            _format_token_string(workflow_record.public_execution_chain_ids),
        ),
        (
            "internal_validation_chain_ids",
            _format_token_string(workflow_record.internal_validation_chain_ids),
        ),
        (
            "reference_relation_ids",
            _format_token_string(workflow_record.reference_relation_ids),
        ),
        ("shared_reuse_ids", _format_token_string(workflow_record.shared_reuse_ids)),
        (
            "bridge_dependency_ids",
            _format_token_string(workflow_record.bridge_dependency_ids),
        ),
        (
            "integration_targets",
            _format_token_string(workflow_record.integration_targets),
        ),
        (
            "public_mainline_ready",
            _format_bool_flag(workflow_record.public_mainline_ready),
        ),
        ("compare_ready", _format_bool_flag(workflow_record.compare_ready)),
        ("archive_ready", _format_bool_flag(workflow_record.archive_ready)),
        ("trace_ready", _format_bool_flag(workflow_record.trace_ready)),
        (
            "temporal_reference_aligned",
            _format_bool_flag(workflow_record.temporal_reference_aligned),
        ),
        (
            "task_traceability_ready",
            _format_bool_flag(workflow_record.task_traceability_ready),
        ),
        ("freeze_ready", _format_bool_flag(workflow_record.freeze_ready)),
        ("blocking_reasons", _format_token_string(workflow_record.blocking_reasons)),
    )


@lru_cache(maxsize=1)
def crs_format_routes() -> Tuple[CrsFormatRoute, ...]:
    native = _native_format_route_records()
    if native:
        return native

    routes = []
    for template in crs_survey_area_templates():
        routes.append(
            CrsFormatRoute(
                route_id=f"survey_area_template:{template['template_id']}",
                route_kind="survey_area_template",
                owner_id=str(template["template_id"]),
                display_name=str(template["display_name"]),
                workflow_id=str(template["workflow_id"]),
                input_formats=_split_tokens(str(template["input_formats"])),
                output_formats=_split_tokens(str(template["output_formats"])),
                boundary_version_declaration=str(template["boundary_version_declaration"]),
                boundary_unit_declaration=str(template["boundary_unit_declaration"]),
                boundary_encoding_declaration=str(template["boundary_encoding_declaration"]),
                boundary_precision_declaration=str(template["boundary_precision_declaration"]),
                integration_targets=_split_tokens(str(template["integration_targets"])),
                compare_anchor=str(template["default_horizontal_crs_id"]),
                baseline_reference="",
            )
        )
    for task_sheet in crs_remote_sensing_task_sheets():
        metadata = _metadata_map(tuple(task_sheet["metadata_fields"]))
        workspace_asset = crs_workspace_asset_record_lookup(
            CrsObjectType.REMOTE_SENSING_TASK_SHEET, str(task_sheet["task_sheet_id"])
        )
        routes.append(
            CrsFormatRoute(
                route_id=f"remote_task_sheet:{task_sheet['task_sheet_id']}",
                route_kind="remote_task_sheet",
                owner_id=str(task_sheet["task_sheet_id"]),
                display_name=str(task_sheet["display_name"]),
                workflow_id=str(task_sheet["workflow_id"]),
                input_formats=_split_tokens(str(task_sheet["source_formats"])),
                output_formats=_split_tokens(str(task_sheet["target_products"])),
                boundary_version_declaration=metadata.get("format_version_declaration", ""),
                boundary_unit_declaration=metadata.get("unit_declaration", ""),
                boundary_encoding_declaration=metadata.get("encoding_declaration", ""),
                boundary_precision_declaration=metadata.get("precision_declaration", ""),
                integration_targets=workspace_asset.integration_targets if workspace_asset else (),
                compare_anchor=str(task_sheet["target_crs_id"]),
                baseline_reference=metadata.get("baseline_reference", ""),
            )
        )
    return tuple(routes)


@lru_cache(maxsize=None)
def crs_format_routes_for_workflow(workflow_id: str) -> Tuple[CrsFormatRoute, ...]:
    if not workflow_id:
        return ()
    native = _native_format_routes_for_workflow(workflow_id)
    if native is not None:
        return native
    return tuple(route for route in crs_format_routes() if route.workflow_id == workflow_id)


def crs_format_route_lookup(route_id: str) -> Optional[CrsFormatRoute]:
    native = _native_format_route_lookup(route_id)
    if native is not None:
        return native
    return _lookup_record(crs_format_routes(), "route_id", route_id)


def crs_format_route_format(route: CrsFormatRoute | str) -> str:
    record = route
    if isinstance(route, str):
        record = crs_format_route_lookup(route)
        if record is None:
            raise KeyError(f"unknown CRS format route: {route}")

    return _format_key_value_lines(
        ("route_id", record.route_id),
        ("route_kind", record.route_kind),
        ("owner_id", record.owner_id),
        ("name", record.display_name),
        ("workflow_id", record.workflow_id),
        ("input_formats", _format_token_string(record.input_formats)),
        ("output_formats", _format_token_string(record.output_formats)),
        ("boundary_version", record.boundary_version_declaration),
        ("boundary_unit", record.boundary_unit_declaration),
        ("boundary_encoding", record.boundary_encoding_declaration),
        ("boundary_precision", record.boundary_precision_declaration),
        ("integration_targets", _format_token_string(record.integration_targets)),
        ("compare_anchor", record.compare_anchor),
        ("baseline_reference", record.baseline_reference),
    )


@lru_cache(maxsize=1)
def crs_task_trace_reports() -> Tuple[CrsTaskTraceReport, ...]:
    native = _native_task_trace_reports()
    if native:
        return native

    reports = []
    for task_sheet in crs_remote_sensing_task_sheets():
        metadata = _metadata_map(tuple(task_sheet["metadata_fields"]))
        latest_trace = task_sheet["version_traces"][-1] if task_sheet["version_traces"] else {}
        cache = crs_dem_layer_cache_lookup(str(task_sheet["dem_cache_id"]))
        workspace_asset = crs_workspace_asset_record_lookup(
            CrsObjectType.REMOTE_SENSING_TASK_SHEET, str(task_sheet["task_sheet_id"])
        )
        temporal_aligned = _task_sheet_temporal_contract_aligned(task_sheet, metadata)
        missing_metadata = tuple(
            key for key in _REQUIRED_TRACE_METADATA_KEYS if not metadata.get(key)
        )
        reports.append(
            CrsTaskTraceReport(
                task_sheet_id=str(task_sheet["task_sheet_id"]),
                display_name=str(task_sheet["display_name"]),
                workflow_id=str(task_sheet["workflow_id"]),
                scenario=str(task_sheet["scenario"]),
                source_crs_id=str(task_sheet["source_crs_id"]),
                target_crs_id=str(task_sheet["target_crs_id"]),
                source_temporal_frame_id=metadata.get("source_temporal_frame_id", ""),
                target_temporal_frame_id=metadata.get("target_temporal_frame_id", ""),
                target_template_id=str(cache["owning_template_id"]) if cache else "",
                dem_cache_id=str(task_sheet["dem_cache_id"]),
                metadata_field_count=len(task_sheet["metadata_fields"]),
                diagnostic_count=len(task_sheet["diagnostics"]),
                version_trace_count=len(task_sheet["version_traces"]),
                diagnostic_tags=tuple(str(item["diagnostic_tag"]) for item in task_sheet["diagnostics"]),
                version_tags=tuple(str(item["version_tag"]) for item in task_sheet["version_traces"]),
                baseline_reference=metadata.get("baseline_reference", ""),
                latest_version_tag=str(latest_trace.get("version_tag", "")),
                latest_evidence_asset=str(latest_trace.get("evidence_asset", "")),
                latest_recorded_at=str(latest_trace.get("recorded_at", "")),
                declared_input_format=metadata.get("declared_input_format", ""),
                source_reference_epoch=metadata.get("source_reference_epoch", ""),
                target_reference_epoch=metadata.get("target_reference_epoch", ""),
                temporal_reference_policy=metadata.get("temporal_reference_policy", ""),
                format_version_declaration=metadata.get("format_version_declaration", ""),
                unit_declaration=metadata.get("unit_declaration", ""),
                encoding_declaration=metadata.get("encoding_declaration", ""),
                precision_declaration=metadata.get("precision_declaration", ""),
                compare_anchor=workspace_asset.compare_anchor if workspace_asset else "",
                archive_scope=workspace_asset.archive_scope if workspace_asset else "",
                trace_anchor=workspace_asset.trace_anchor if workspace_asset else "",
                integration_targets=workspace_asset.integration_targets if workspace_asset else (),
                temporal_reference_aligned=temporal_aligned,
                traceable=not missing_metadata
                and bool(task_sheet["diagnostics"])
                and any(str(item["code"]) == "CRS_CHAIN_TRACE" for item in task_sheet["diagnostics"])
                and any(
                    str(item["code"]) == "CRS_TEMPORAL_REFERENCE_LOCK"
                    for item in task_sheet["diagnostics"]
                )
                and bool(task_sheet["version_traces"])
                and bool(workspace_asset)
                and bool(workspace_asset.trace_anchor)
                and temporal_aligned,
            )
        )
    return tuple(reports)


@lru_cache(maxsize=None)
def crs_task_trace_reports_for_workflow(workflow_id: str) -> Tuple[CrsTaskTraceReport, ...]:
    if not workflow_id:
        return ()
    native = _native_task_trace_reports_for_workflow(workflow_id)
    if native is not None:
        return native
    return tuple(report for report in crs_task_trace_reports() if report.workflow_id == workflow_id)


def crs_task_trace_report(task_sheet_id: str) -> Optional[CrsTaskTraceReport]:
    native = _native_task_trace_report_lookup(task_sheet_id)
    if native is not None:
        return native
    return _lookup_record(crs_task_trace_reports(), "task_sheet_id", task_sheet_id)


def crs_task_trace_report_format(report: CrsTaskTraceReport | str) -> str:
    record = report
    if isinstance(report, str):
        record = crs_task_trace_report(report)
        if record is None:
            raise KeyError(f"unknown CRS task trace report: {report}")

    return _format_key_value_lines(
        ("task_sheet_id", record.task_sheet_id),
        ("name", record.display_name),
        ("workflow_id", record.workflow_id),
        ("scenario", record.scenario),
        ("source_crs_id", record.source_crs_id),
        ("target_crs_id", record.target_crs_id),
        ("source_temporal_frame_id", record.source_temporal_frame_id),
        ("target_temporal_frame_id", record.target_temporal_frame_id),
        ("target_template_id", record.target_template_id),
        ("dem_cache_id", record.dem_cache_id),
        ("metadata_field_count", str(record.metadata_field_count)),
        ("diagnostic_count", str(record.diagnostic_count)),
        ("version_trace_count", str(record.version_trace_count)),
        ("diagnostic_tags", _format_token_string(record.diagnostic_tags)),
        ("version_tags", _format_token_string(record.version_tags)),
        ("baseline_reference", record.baseline_reference),
        ("latest_version_tag", record.latest_version_tag),
        ("latest_evidence_asset", record.latest_evidence_asset),
        ("latest_recorded_at", record.latest_recorded_at),
        ("declared_input_format", record.declared_input_format),
        ("source_reference_epoch", record.source_reference_epoch),
        ("target_reference_epoch", record.target_reference_epoch),
        ("temporal_reference_policy", record.temporal_reference_policy),
        ("format_version_declaration", record.format_version_declaration),
        ("unit_declaration", record.unit_declaration),
        ("encoding_declaration", record.encoding_declaration),
        ("precision_declaration", record.precision_declaration),
        ("compare_anchor", record.compare_anchor),
        ("archive_scope", record.archive_scope),
        ("trace_anchor", record.trace_anchor),
        ("integration_targets", _format_token_string(record.integration_targets)),
        (
            "temporal_reference_aligned",
            _format_bool_flag(record.temporal_reference_aligned),
        ),
        ("traceable", _format_bool_flag(record.traceable)),
    )


@lru_cache(maxsize=1)
def crs_execution_chain_records() -> Tuple[CrsExecutionChain, ...]:
    native = _native_execution_chain_records()
    if native:
        return native

    return tuple(
        CrsExecutionChain(
            chain_id=str(item["chain_id"]),
            display_name=str(item["display_name"]),
            capability_id=str(item["capability_id"]),
            chain_kind=str(item["chain_kind"]),
            owner_kind=str(item["owner_kind"]),
            owner_id=str(item["owner_id"]),
            workflow_id=str(item["workflow_id"]),
            source_crs_id=str(item["source_crs_id"]),
            target_crs_id=str(item["target_crs_id"]),
            compare_anchor=str(item["compare_anchor"]),
            trace_anchor=str(item["trace_anchor"]),
            baseline_reference=str(item["baseline_reference"]),
            evidence_assets=_split_tokens(str(item["evidence_assets"])),
            diagnostic_tags=_split_tokens(str(item["diagnostic_tags"])),
            shared_reuse_ids=_split_tokens(str(item["shared_reuse_ids"])),
            bridge_dependencies=_split_tokens(str(item["bridge_dependencies"])),
            current_commitment=_resolve_commitment(str(item["current_commitment"])),
            target_commitment=_resolve_commitment(str(item["target_commitment"])),
            promotion_stage=_resolve_stage(str(item["promotion_stage"])),
            step_count=int(item["step_count"]),
            compare_ready=bool(item["compare_ready"]),
            archive_ready=bool(item["archive_ready"]),
            trace_ready=bool(item["trace_ready"]),
            public_mainline_ready=bool(item["public_mainline_ready"]),
        )
        for item in crs_execution_chains()
    )


@lru_cache(maxsize=None)
def crs_execution_chain_records_for_workflow(
    workflow_id: str,
) -> Tuple[CrsExecutionChain, ...]:
    if not workflow_id:
        return ()
    native = _native_execution_chain_records_for_workflow(workflow_id)
    if native is not None:
        return native
    return tuple(
        chain for chain in crs_execution_chain_records() if chain.workflow_id == workflow_id
    )


def crs_execution_chain_record_lookup(chain_id: str) -> Optional[CrsExecutionChain]:
    native = _native_execution_chain_record_lookup(chain_id)
    if native is not None:
        return native
    return _lookup_record(crs_execution_chain_records(), "chain_id", chain_id)


def crs_execution_chains_for_capability(capability_id: str) -> Tuple[CrsExecutionChain, ...]:
    native = _native_execution_chains_for_capability(capability_id)
    if native is not None:
        return native
    return tuple(
        chain for chain in crs_execution_chain_records() if chain.capability_id == capability_id
    )


@lru_cache(maxsize=1)
def crs_capability_boundary_records() -> Tuple[CrsCapabilityBoundary, ...]:
    records = []
    for capability in crs_capability_records():
        chains = crs_execution_chains_for_capability(capability.capability_id)
        promotion = crs_promotion_plan_record_for_capability(capability.capability_id)
        readiness = (
            crs_promotion_readiness_for_capability(capability.capability_id)
            if promotion is not None
            else None
        )
        bridge_ids = _merge_tokens(*(chain.bridge_dependencies for chain in chains))
        bridge_exit_conditions = tuple(
            f"{bridge_id}:{plan.exit_condition}"
            for bridge_id in bridge_ids
            for plan in [crs_bridge_plan_record_lookup(bridge_id)]
            if plan is not None
        )
        workflow_ids = _merge_tokens(*((chain.workflow_id,) for chain in chains))
        integration_targets = _merge_tokens(
            *(
                workflow.integration_targets
                for workflow_id in workflow_ids
                for workflow in [crs_workflow_freeze_record_lookup(workflow_id)]
                if workflow is not None
            )
        )
        public_mainline_ready = (
            capability.commitment == CrsCommitment.PUBLIC_MAINLINE
            and all(chain.public_mainline_ready for chain in chains)
        )
        boundary_status = (
            "public_mainline_frozen"
            if public_mainline_ready
            else "internal_until_promotion_gates_close"
            if promotion is not None
            else "asset_contract_only"
        )
        records.append(
            CrsCapabilityBoundary(
                capability_id=capability.capability_id,
                display_name=capability.display_name,
                commitment=capability.commitment,
                promised_surface=(
                    "public_workspace_contract"
                    if capability.commitment == CrsCommitment.PUBLIC_MAINLINE
                    else "internal_validation_contract"
                ),
                promotion_stage=(
                    promotion.promotion_stage
                    if promotion is not None
                    else capability.promotion_stage
                ),
                workflow_ids=workflow_ids,
                execution_chain_ids=tuple(chain.chain_id for chain in chains),
                required_gate_ids=(
                    promotion.required_gate_ids if promotion is not None else ()
                ),
                evidence_assets=_merge_tokens(
                    *(chain.evidence_assets for chain in chains),
                    promotion.evidence_assets if promotion is not None else (),
                ),
                diagnostic_tags=_merge_tokens(*(chain.diagnostic_tags for chain in chains)),
                shared_reuse_ids=_merge_tokens(*(chain.shared_reuse_ids for chain in chains)),
                bridge_dependency_ids=bridge_ids,
                bridge_exit_conditions=bridge_exit_conditions,
                promotion_exit_condition=(
                    promotion.exit_condition if promotion is not None else capability.status_note
                ),
                integration_targets=integration_targets,
                public_mainline_ready=public_mainline_ready
                or bool(readiness and readiness.ready_for_promotion),
                boundary_status=boundary_status,
            )
        )
    return tuple(records)


def crs_capability_boundary_lookup(
    capability_id: str,
) -> Optional[CrsCapabilityBoundary]:
    return _lookup_record(crs_capability_boundary_records(), "capability_id", capability_id)


def crs_capability_boundary_format(boundary: CrsCapabilityBoundary | str) -> str:
    record = boundary
    if isinstance(boundary, str):
        record = crs_capability_boundary_lookup(boundary)
        if record is None:
            raise KeyError(f"unknown CRS capability boundary: {boundary}")

    return _format_key_value_lines(
        ("capability_id", record.capability_id),
        ("name", record.display_name),
        ("commitment", record.commitment.value),
        ("promised_surface", record.promised_surface),
        ("promotion_stage", record.promotion_stage.value),
        ("workflow_ids", _format_token_string(record.workflow_ids)),
        ("execution_chain_ids", _format_token_string(record.execution_chain_ids)),
        ("required_gate_ids", _format_token_string(record.required_gate_ids)),
        ("evidence_assets", _format_token_string(record.evidence_assets)),
        ("diagnostic_tags", _format_token_string(record.diagnostic_tags)),
        ("shared_reuse_ids", _format_token_string(record.shared_reuse_ids)),
        ("bridge_dependency_ids", _format_token_string(record.bridge_dependency_ids)),
        ("bridge_exit_conditions", _format_token_string(record.bridge_exit_conditions)),
        ("promotion_exit_condition", record.promotion_exit_condition),
        ("integration_targets", _format_token_string(record.integration_targets)),
        ("public_mainline_ready", _format_bool_flag(record.public_mainline_ready)),
        ("boundary_status", record.boundary_status),
    )


def crs_execution_chain_format(
    chain: CrsExecutionChain | str,
) -> str:
    record = chain
    if isinstance(chain, str):
        record = crs_execution_chain_record_lookup(chain)
        if record is None:
            raise KeyError(f"unknown CRS execution chain: {chain}")

    native_text = _native_crs_execution_chain_format(record)
    if native_text is not None:
        return native_text

    return _format_key_value_lines(
        ("chain_id", record.chain_id),
        ("display_name", record.display_name),
        ("capability_id", record.capability_id),
        ("chain_kind", record.chain_kind),
        ("owner_kind", record.owner_kind),
        ("owner_id", record.owner_id),
        ("workflow_id", record.workflow_id),
        ("source_crs_id", record.source_crs_id),
        ("target_crs_id", record.target_crs_id),
        ("compare_anchor", record.compare_anchor),
        ("trace_anchor", record.trace_anchor),
        ("baseline_reference", record.baseline_reference),
        ("evidence_assets", _format_token_string(record.evidence_assets)),
        ("diagnostic_tags", _format_token_string(record.diagnostic_tags)),
        ("shared_reuse_ids", _format_token_string(record.shared_reuse_ids)),
        ("bridge_dependencies", _format_token_string(record.bridge_dependencies)),
        ("current_commitment", record.current_commitment.value),
        ("target_commitment", record.target_commitment.value),
        ("promotion_stage", record.promotion_stage.value),
        ("step_count", str(record.step_count)),
        ("compare_ready", _format_bool_flag(record.compare_ready)),
        ("archive_ready", _format_bool_flag(record.archive_ready)),
        ("trace_ready", _format_bool_flag(record.trace_ready)),
        ("public_mainline_ready", _format_bool_flag(record.public_mainline_ready)),
    )


@lru_cache(maxsize=1)
def crs_promotion_readiness_records() -> Tuple[CrsPromotionReadiness, ...]:
    native = _native_promotion_readiness_records()
    if native:
        return native

    packet = crs_foundation_packet_record()
    records = []
    for plan in crs_promotion_plans():
        promotion_id = str(plan["promotion_id"])
        capability_id = str(plan["capability_id"])
        capability = crs_capability_lookup(capability_id) or {}
        required_gate_ids = _split_tokens(str(plan["required_gates"]))
        passed_gate_ids = tuple(
            gate_id
            for gate_id in required_gate_ids
            if crs_acceptance_gate_lookup(gate_id) and crs_acceptance_gate_lookup(gate_id).passed
        )
        missing_gate_ids = tuple(
            gate_id for gate_id in required_gate_ids if gate_id not in passed_gate_ids
        )
        chains = crs_execution_chains_for_capability(capability_id)
        chain_ids = tuple(chain.chain_id for chain in chains)
        bridge_dependency_ids = _merge_tokens(*(chain.bridge_dependencies for chain in chains))
        stage_requirement_satisfied = _stage_is_at_least(
            packet.stage, str(plan["promotion_stage"])
        )
        all_chains_compare_ready = bool(chains) and all(chain.compare_ready for chain in chains)
        all_chains_archive_ready = bool(chains) and all(chain.archive_ready for chain in chains)
        all_chains_trace_ready = bool(chains) and all(chain.trace_ready for chain in chains)

        blocking_reasons = []
        if not stage_requirement_satisfied:
            blocking_reasons.append("stage_gate")
        if missing_gate_ids:
            blocking_reasons.append("acceptance_gates")
        if not chain_ids:
            blocking_reasons.append("execution_chain_contracts")
        if chain_ids and not all_chains_compare_ready:
            blocking_reasons.append("compare_ready")
        if chain_ids and not all_chains_archive_ready:
            blocking_reasons.append("archive_ready")
        if chain_ids and not all_chains_trace_ready:
            blocking_reasons.append("trace_ready")
        if bridge_dependency_ids:
            blocking_reasons.append("external_bridges")

        if "stage_gate" in blocking_reasons:
            next_action = (
                f"Advance the topic to {str(plan['promotion_stage'])} and keep the archived evidence chain intact."
            )
        elif "acceptance_gates" in blocking_reasons:
            next_action = (
                "Close the remaining acceptance gates: " + ";".join(missing_gate_ids)
            )
        elif "external_bridges" in blocking_reasons:
            next_action = (
                "Retire the remaining bridge plans: " + ";".join(bridge_dependency_ids)
            )
        elif any(
            reason in blocking_reasons
            for reason in ("execution_chain_contracts", "compare_ready", "archive_ready", "trace_ready")
        ):
            next_action = "Freeze compare, archive, and trace surfaces for every execution chain."
        else:
            next_action = "Promote this capability to the public mainline."

        records.append(
            CrsPromotionReadiness(
                promotion_id=promotion_id,
                capability_id=capability_id,
                display_name=str(capability.get("display_name", capability_id)),
                current_commitment=_resolve_commitment(str(plan["current_commitment"])),
                target_commitment=_resolve_commitment(str(plan["target_commitment"])),
                promotion_stage=_resolve_stage(str(plan["promotion_stage"])),
                required_gate_ids=required_gate_ids,
                passed_gate_ids=passed_gate_ids,
                missing_gate_ids=missing_gate_ids,
                evidence_assets=_split_tokens(str(plan["evidence_assets"])),
                bridge_dependency_ids=bridge_dependency_ids,
                chain_ids=chain_ids,
                stage_requirement_satisfied=stage_requirement_satisfied,
                all_chains_compare_ready=all_chains_compare_ready,
                all_chains_archive_ready=all_chains_archive_ready,
                all_chains_trace_ready=all_chains_trace_ready,
                ready_for_promotion=not blocking_reasons,
                blocking_reasons=tuple(blocking_reasons),
                next_action=next_action,
            )
        )
    return tuple(records)


def crs_promotion_readiness_lookup(promotion_id: str) -> Optional[CrsPromotionReadiness]:
    native = _native_promotion_readiness_lookup(promotion_id)
    if native is not None:
        return native
    return _lookup_record(crs_promotion_readiness_records(), "promotion_id", promotion_id)


def crs_promotion_readiness_for_capability(
    capability_id: str,
) -> Optional[CrsPromotionReadiness]:
    native = _native_promotion_readiness_lookup_for_capability(capability_id)
    if native is not None:
        return native
    return _lookup_record(
        crs_promotion_readiness_records(),
        "capability_id",
        capability_id,
    )


def crs_promotion_readiness_format(
    readiness: CrsPromotionReadiness | str,
) -> str:
    record = readiness
    if isinstance(readiness, str):
        record = crs_promotion_readiness_lookup(readiness)
        if record is None:
            raise KeyError(f"unknown CRS promotion readiness: {readiness}")

    native_text = _native_crs_promotion_readiness_format(record)
    if native_text is not None:
        return native_text

    return _format_key_value_lines(
        ("promotion_id", record.promotion_id),
        ("capability_id", record.capability_id),
        ("display_name", record.display_name),
        ("current_commitment", record.current_commitment.value),
        ("target_commitment", record.target_commitment.value),
        ("promotion_stage", record.promotion_stage.value),
        ("required_gate_ids", _format_token_string(record.required_gate_ids)),
        ("passed_gate_ids", _format_token_string(record.passed_gate_ids)),
        ("missing_gate_ids", _format_token_string(record.missing_gate_ids)),
        ("evidence_assets", _format_token_string(record.evidence_assets)),
        (
            "bridge_dependency_ids",
            _format_token_string(record.bridge_dependency_ids),
        ),
        ("chain_ids", _format_token_string(record.chain_ids)),
        (
            "stage_requirement_satisfied",
            _format_bool_flag(record.stage_requirement_satisfied),
        ),
        (
            "all_chains_compare_ready",
            _format_bool_flag(record.all_chains_compare_ready),
        ),
        (
            "all_chains_archive_ready",
            _format_bool_flag(record.all_chains_archive_ready),
        ),
        (
            "all_chains_trace_ready",
            _format_bool_flag(record.all_chains_trace_ready),
        ),
        ("ready_for_promotion", _format_bool_flag(record.ready_for_promotion)),
        ("blocking_reasons", _format_token_string(record.blocking_reasons)),
        ("next_action", record.next_action),
    )


@lru_cache(maxsize=1)
def crs_freeze_readiness_report() -> CrsFreezeReadinessReport:
    bundles = crs_workflow_asset_bundles()
    native = _native_freeze_readiness_summary()
    native_report = None

    if native is not None:
        native_report = CrsFreezeReadinessReport(
            packet=_native_text(native.packet_id),
            stage=_native_stage(native.stage),
            status=_native_text(native.status),
            public_capability_count=int(native.public_capability_count),
            internal_capability_count=int(native.internal_capability_count),
            formal_object_count=int(native.formal_object_count),
            workflow_count=int(native.workflow_count),
            stage_delivery_count=int(native.stage_delivery_count),
            public_sample_count=int(native.public_sample_count),
            bridge_plan_count=int(native.bridge_plan_count),
            promotion_plan_count=int(native.promotion_plan_count),
            compare_ready_asset_count=int(native.compare_ready_asset_count),
            archive_ready_asset_count=int(native.archive_ready_asset_count),
            traceable_task_sheet_count=int(native.traceable_task_sheet_count),
            workflow_bundle_count=len(bundles),
            covered_core_formats=_native_tokens(native.covered_core_formats),
            missing_core_formats=_native_tokens(native.missing_core_formats),
            missing_required_objects=_native_tokens(native.missing_required_objects),
            all_acceptance_passed=bool(native.all_acceptance_passed),
            all_core_formats_covered=bool(native.all_core_formats_covered),
            all_view_modes_covered=bool(native.all_view_modes_covered),
            blocking_reasons=_native_tokens(native.blocking_reasons),
        )

    packet = crs_foundation_packet_record()
    workspace = crs_workspace_entry_record()
    coverage = crs_workspace_coverage()
    acceptance = crs_acceptance_report_record()
    capability_split = crs_capability_commitment_split()
    trace_reports = crs_task_trace_reports()
    seen_formats = []
    covered = set()
    for route in crs_format_routes():
        for fmt in route.input_formats + route.output_formats:
            if fmt in _REQUIRED_CORE_FORMATS and fmt not in covered:
                covered.add(fmt)
                seen_formats.append(fmt)
    missing_core_formats = tuple(fmt for fmt in _REQUIRED_CORE_FORMATS if fmt not in covered)
    missing_required_objects = tuple(
        f"{bundle.workflow_id}:{object_id}"
        for bundle in bundles
        for object_id in bundle.missing_required_objects
    )

    blocking_reasons = []
    if not acceptance.all_passed:
        blocking_reasons.append("acceptance_gates")
    if missing_core_formats:
        blocking_reasons.append("core_format_coverage")
    if missing_required_objects:
        blocking_reasons.append("workflow_required_objects")
    if sum(report.traceable for report in trace_reports) != len(trace_reports):
        blocking_reasons.append("task_sheet_traceability")
    if any(not report.temporal_reference_aligned for report in trace_reports):
        blocking_reasons.append("temporal_reference_contracts")
    if any(mode not in workspace.view_modes for mode in _REQUIRED_VIEW_MODES):
        blocking_reasons.append("workspace_view_modes")
    if not coverage.all_workspace_assets_compare_ready:
        blocking_reasons.append("workspace_compare_readiness")
    if not coverage.all_workspace_assets_archive_ready:
        blocking_reasons.append("workspace_archive_readiness")
    if workspace.compare_ready_assets != coverage.compare_ready_assets:
        blocking_reasons.append("workspace_compare_manifest")
    if workspace.archive_ready_assets != coverage.archive_ready_assets:
        blocking_reasons.append("workspace_archive_manifest")

    derived_report = CrsFreezeReadinessReport(
        packet=packet.packet,
        stage=packet.stage,
        status="ready" if not blocking_reasons else "blocked",
        public_capability_count=len(capability_split["public_mainline"]),
        internal_capability_count=len(capability_split["internal_validation"]),
        formal_object_count=len(crs_formal_objects()),
        workflow_count=len(crs_workflow_contracts()),
        stage_delivery_count=len(crs_stage_deliveries()),
        public_sample_count=len(crs_public_samples()),
        bridge_plan_count=len(crs_bridge_plans()),
        promotion_plan_count=len(crs_promotion_plans()),
        compare_ready_asset_count=coverage.compare_ready_asset_count,
        archive_ready_asset_count=coverage.archive_ready_asset_count,
        traceable_task_sheet_count=sum(report.traceable for report in trace_reports),
        workflow_bundle_count=len(bundles),
        covered_core_formats=tuple(seen_formats),
        missing_core_formats=missing_core_formats,
        missing_required_objects=missing_required_objects,
        all_acceptance_passed=acceptance.all_passed,
        all_core_formats_covered=not missing_core_formats,
        all_view_modes_covered=not any(mode not in workspace.view_modes for mode in _REQUIRED_VIEW_MODES),
        blocking_reasons=tuple(blocking_reasons),
    )

    # Trust the native readiness packet only when it matches the frozen asset graph.
    # This keeps the public freeze report stable across partially upgraded native builds.
    if native_report == derived_report:
        return native_report
    return derived_report


def crs_freeze_readiness_report_format(
    report: CrsFreezeReadinessReport | str | None = None,
) -> str:
    report_record = report
    if report_record is None:
        report_record = crs_freeze_readiness_report()
    elif isinstance(report_record, str):
        record = crs_freeze_readiness_report()
        if report_record != record.packet:
            raise KeyError(f"unknown CRS freeze readiness packet: {report_record}")
        report_record = record

    native_text = _native_crs_freeze_readiness_report_format(report_record)
    if native_text is not None:
        return native_text

    return _format_key_value_lines(
        ("packet_id", report_record.packet),
        ("stage", report_record.stage.value),
        ("status", report_record.status),
        ("public_capability_count", str(report_record.public_capability_count)),
        ("internal_capability_count", str(report_record.internal_capability_count)),
        ("formal_object_count", str(report_record.formal_object_count)),
        ("workflow_count", str(report_record.workflow_count)),
        ("stage_delivery_count", str(report_record.stage_delivery_count)),
        ("public_sample_count", str(report_record.public_sample_count)),
        ("bridge_plan_count", str(report_record.bridge_plan_count)),
        ("promotion_plan_count", str(report_record.promotion_plan_count)),
        ("compare_ready_asset_count", str(report_record.compare_ready_asset_count)),
        ("archive_ready_asset_count", str(report_record.archive_ready_asset_count)),
        ("traceable_task_sheet_count", str(report_record.traceable_task_sheet_count)),
        ("workflow_bundle_count", str(report_record.workflow_bundle_count)),
        ("covered_core_formats", _format_token_string(report_record.covered_core_formats)),
        ("missing_core_formats", _format_token_string(report_record.missing_core_formats)),
        (
            "missing_required_objects",
            _format_token_string(report_record.missing_required_objects),
        ),
        (
            "all_acceptance_passed",
            _format_bool_flag(report_record.all_acceptance_passed),
        ),
        (
            "all_core_formats_covered",
            _format_bool_flag(report_record.all_core_formats_covered),
        ),
        (
            "all_view_modes_covered",
            _format_bool_flag(report_record.all_view_modes_covered),
        ),
        ("blocking_reasons", _format_token_string(report_record.blocking_reasons)),
    )

__all__ = [
    "HALA_CRS_FOUNDATION_PACKET",
    "HALA_CRS_WORKSPACE_ENTRY_ID",
    "CrsAcceptanceGate",
    "CrsAcceptanceReport",
    "CrsArchiveRecord",
    "CrsAssetSnapshot",
    "CrsCapability",
    "CrsCapabilityBoundary",
    "CrsCartesianPoint",
    "CrsCommitment",
    "CrsDemLayerCache",
    "CrsDemLayerLevel",
    "CrsEllipsoid",
    "CrsExecutionChain",
    "CrsBridgePlan",
    "CrsFormalObject",
    "CrsFormatRoute",
    "CrsFoundationPacket",
    "CrsFoundationStage",
    "CrsFreezeSummary",
    "CrsFreezeReadinessReport",
    "CrsGeodesicForwardResult",
    "CrsGeodesicInverseResult",
    "CrsGridCorrectionGrid",
    "CrsGridCorrectionOffset",
    "CrsGridCorrectionResult",
    "CrsObjectType",
    "CrsProjectionTrace",
    "CrsPromotionPlan",
    "CrsPromotionReadiness",
    "CrsPublicSample",
    "CrsReferenceRelation",
    "CrsRegistryDiff",
    "CrsRegistryEntry",
    "CrsRemoteSensingDiagnostic",
    "CrsRemoteSensingMetadataField",
    "CrsSevenParameterResult",
    "CrsSevenParameterTransform",
    "CrsRemoteSensingTaskSheet",
    "CrsRemoteSensingVersionTrace",
    "CrsSharedReusePoint",
    "CrsStageDelivery",
    "CrsSurveyAreaTemplate",
    "CrsTaskTraceReport",
    "CrsTemporalReferenceContract",
    "CrsWorkflowAssetBundle",
    "CrsWorkflowFreezeRecord",
    "CrsWorkflowContract",
    "CrsWorkspaceAsset",
    "CrsWorkspaceCoverage",
    "CrsWorkspaceEntry",
    "crs_acceptance_gate_lookup",
    "crs_acceptance_gates",
    "crs_acceptance_gate_format",
    "crs_acceptance_report",
    "crs_acceptance_report_record",
    "crs_acceptance_report_format",
    "crs_archive_record_format",
    "crs_archive_record_lookup",
    "crs_archive_records",
    "crs_asset_snapshot_format",
    "crs_asset_snapshot_record_lookup",
    "crs_asset",
    "crs_asset_manifest",
    "crs_asset_names",
    "crs_backend_report",
    "crs_bridge_plans",
    "crs_bridge_plan_lookup",
    "crs_bridge_plan_records",
    "crs_bridge_plan_record_lookup",
    "crs_bridge_plan_format",
    "crs_fast_path_probe",
    "crs_capabilities",
    "crs_capability_boundary_format",
    "crs_capability_boundary_lookup",
    "crs_capability_boundary_records",
    "crs_capability_format",
    "crs_capability_record_lookup",
    "crs_capability_records",
    "crs_capability_lookup",
    "crs_capability_commitment_split",
    "crs_dem_layer_cache_lookup",
    "crs_dem_layer_caches",
    "crs_dem_layer_cache_record_lookup",
    "crs_dem_layer_cache_records",
    "crs_dem_layer_cache_validate",
    "crs_dem_layer_cache_format",
    "crs_ellipsoid_lookup",
    "crs_execution_chain_lookup",
    "crs_execution_chain_format",
    "crs_execution_chain_record_lookup",
    "crs_execution_chain_record_for_route",
    "crs_execution_chain_records",
    "crs_execution_chain_records_for_workflow",
    "crs_execution_chains",
    "crs_execution_chains_for_capability",
    "crs_format_routes",
    "crs_format_routes_for_workflow",
    "crs_format_route_format",
    "crs_format_route_lookup",
    "crs_formal_objects",
    "crs_formal_object_format",
    "crs_formal_object_record_lookup",
    "crs_formal_object_records",
    "crs_formal_object_lookup",
    "crs_foundation_asset_document",
    "crs_foundation_asset_document_read",
    "crs_foundation_asset_documents",
    "crs_foundation_manifest",
    "crs_foundation_packet",
    "crs_foundation_packet_record",
    "crs_foundation_packet_format",
    "crs_freeze_summary",
    "crs_freeze_summary_format",
    "crs_freeze_readiness_report",
    "crs_freeze_readiness_report_format",
    "crs_geodesic_forward",
    "crs_geodesic_forward_format",
    "crs_geodesic_inverse",
    "crs_geodesic_inverse_format",
    "crs_grid_correction_apply",
    "crs_grid_correction_grid_lookup",
    "crs_grid_correction_grids",
    "crs_grid_correction_result_format",
    "crs_integration_targets",
    "crs_promotion_plan_for_capability",
    "crs_promotion_plans",
    "crs_promotion_plan_lookup",
    "crs_promotion_plan_records",
    "crs_promotion_plan_record_lookup",
    "crs_promotion_plan_record_for_capability",
    "crs_promotion_plan_format",
    "crs_promotion_readiness_for_capability",
    "crs_promotion_readiness_format",
    "crs_promotion_readiness_lookup",
    "crs_promotion_readiness_records",
    "crs_public_samples",
    "crs_public_sample_format",
    "crs_public_sample_record_lookup",
    "crs_public_sample_records",
    "crs_public_sample_lookup",
    "crs_reference_profiles",
    "crs_reference_relations",
    "crs_reference_relation_records",
    "crs_reference_relation_lookup",
    "crs_reference_relation_record_lookup",
    "crs_reference_relation_format",
    "crs_registry_compare",
    "crs_registry_catalog",
    "crs_registry_diff_format",
    "crs_registry_compare_pair_lookup",
    "crs_registry_compare_pairs",
    "crs_registry_compare_pairs_for_crs",
    "crs_registry_entry_format",
    "crs_registry_entry_record_lookup",
    "crs_registry_entry_records",
    "crs_registry_entries",
    "crs_registry_lookup",
    "crs_remote_sensing_task_sheet_record_lookup",
    "crs_remote_sensing_task_sheet_records",
    "crs_remote_sensing_task_sheet_format",
    "crs_remote_sensing_task_sheet_lookup",
    "crs_remote_sensing_task_sheets",
    "crs_runtime_alignment",
    "crs_projection_trace_build",
    "crs_projection_trace_build_for_task_sheet",
    "crs_projection_trace_format",
    "crs_seven_parameter_apply",
    "crs_seven_parameter_result_format",
    "crs_shared_reuse_points",
    "crs_shared_reuse_point_format",
    "crs_shared_reuse_point_record_lookup",
    "crs_shared_reuse_point_records",
    "crs_shared_reuse_point_lookup",
    "crs_surface_packet",
    "crs_stage_deliveries",
    "crs_stage_delivery_format",
    "crs_stage_delivery_record_lookup",
    "crs_stage_delivery_records",
    "crs_stage_delivery_lookup",
    "crs_survey_area_template_format",
    "crs_survey_area_template_record_lookup",
    "crs_survey_area_template_records",
    "crs_survey_area_template_lookup",
    "crs_survey_area_templates",
    "crs_temporal_reference_contract_lookup",
    "crs_temporal_reference_contract_format",
    "crs_temporal_reference_contract_record_for_owner",
    "crs_temporal_reference_contract_record_lookup",
    "crs_temporal_reference_contract_records",
    "crs_temporal_reference_contract_records_for_workflow",
    "crs_temporal_reference_contracts",
    "crs_task_trace_report",
    "crs_task_trace_report_format",
    "crs_task_trace_reports",
    "crs_task_trace_reports_for_workflow",
    "crs_workflow_asset_bundle",
    "crs_workflow_asset_bundle_format",
    "crs_workflow_asset_bundles",
    "crs_workflow_contracts",
    "crs_workflow_contract_format",
    "crs_workflow_contract_record_lookup",
    "crs_workflow_contract_records",
    "crs_workflow_contract_lookup",
    "crs_workflow_freeze_record_format",
    "crs_workflow_freeze_record_lookup",
    "crs_workflow_freeze_records",
    "crs_workspace_asset_lookup",
    "crs_workspace_asset_format",
    "crs_workspace_asset_key",
    "crs_workspace_asset_record_lookup",
    "crs_workspace_asset_records",
    "crs_workspace_archive_ready_asset_keys",
    "crs_workspace_archive_ready_asset_records",
    "crs_workspace_compare_ready_asset_keys",
    "crs_workspace_compare_ready_asset_records",
    "crs_workspace_coverage",
    "crs_workspace_coverage_format",
    "crs_workspace_assets",
    "crs_workspace_assets_for_workflow",
    "crs_workspace_entry",
    "crs_workspace_entry_format",
    "crs_workspace_entry_record",
    "crs_workspace_trace_ready_asset_keys",
    "crs_workspace_trace_ready_asset_records",
]
