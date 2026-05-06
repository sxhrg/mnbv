"""Foundation-frozen control-volume and finite-volume contracts."""

from __future__ import annotations

import copy
import ctypes as _ct
import json
import os
from dataclasses import dataclass, fields, replace
from enum import Enum
from functools import lru_cache
from pathlib import Path
from typing import Any, Dict, Mapping, Optional, Sequence, Tuple

import numpy as np

from hala.backends._native_types import HALA_OK
from hala._paths import hala_project_root, hala_resource_root
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from hala.numeric._surface import (
    PythonSurfaceBackendPacket,
    available_native_backends,
    get_c_library,
)


HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION = 1
HALA_PHYSICS_FV_OBJECT_VERSION_TAG = "hala.physics.control_volume_fv.foundation.v1"
HALA_PHYSICS_FV_FOUNDATION_PACKET = "P1-PHYSICS-FV-FOUNDATION-001"
_FV_WORKFLOW_FLUID_OBJECT_MODELING = "fluid_object_modeling_and_boundary_confirmation"
_FV_WORKFLOW_MESH_ASSET_LOADING = "mesh_asset_and_material_loading"
_FV_WORKFLOW_SOLVER_STRATEGY = "solver_strategy_and_turbulence_configuration"
_FV_DEDICATED_NATIVE_ENV = "HALA_PHYSICS_FV_LIB_PATH"
_FV_DEDICATED_NATIVE_LIBRARY_NAMES = (
    "hala_physics_finite_volume.dll",
    "libhala_physics_finite_volume.dll",
    "hala_physics_fv.dll",
    "libhala_physics_fv.dll",
)
_FV_BRIDGE_POLICY_ALIASES = {
    "ansys_fluent": "ansys_fluent_reference_bridge",
    "openfoam": "openfoam_threshold_bridge",
    "comsol_cfd": "comsol_interpretation_bridge",
    "mesh_format_bridge": "mesh_format_ingress_bridge",
    "legacy_mesh_format": "mesh_format_ingress_bridge",
}

_FV_PUBLIC_OPERATIONS = (
    "control_volume_object",
    "flux_table",
    "discretization_record",
    "interpretation_report",
    "finite_volume_fluid_object_modeling_and_boundary_confirmation",
    "finite_volume_mesh_asset_and_material_loading",
    "finite_volume_solver_strategy_and_turbulence_configuration",
    "finite_volume_formal_objects",
    "finite_volume_workflow_contracts",
    "finite_volume_acceptance_gates",
    "finite_volume_template_assets",
    "finite_volume_stage_deliverables",
    "finite_volume_external_bridges",
    "finite_volume_capability_contracts",
    "finite_volume_relationship_contracts",
    "finite_volume_promotion_rules",
    "finite_volume_workspace_route_contracts",
    "finite_volume_foundation_readiness",
    "finite_volume_foundation_packet",
    "finite_volume_foundation_commitment_ledger",
    "finite_volume_acceptance_suite",
    "finite_volume_result_object_packs",
    "finite_volume_field_cache_packs",
    "finite_volume_regression_sample_packs",
    "finite_volume_workspace_entry",
)

_FV_REQUIRED_NATIVE_SYMBOLS = (
    "hala_physics_fv_control_volume_init",
    "hala_physics_fv_flux_table_build",
    "hala_physics_fv_discretization_record_build",
    "hala_physics_fv_interpretation_report_build",
    "hala_physics_fv_result_object_pack_build",
    "hala_physics_fv_field_cache_pack_build",
    "hala_physics_fv_regression_sample_pack_build",
    "hala_physics_fv_workspace_entry_build",
    "hala_physics_fv_foundation_packet",
    "hala_physics_fv_run_acceptance_case",
)

_FV_NATIVE_DISPATCH_SYMBOLS = (
    "hala_physics_fv_control_volume_init",
    "hala_physics_fv_control_volume_reset",
    "hala_physics_fv_flux_table_build",
    "hala_physics_fv_flux_table_reset",
    "hala_physics_fv_discretization_record_build",
    "hala_physics_fv_discretization_record_reset",
    "hala_physics_fv_interpretation_report_build",
)

_FV_NATIVE_PACK_DISPATCH_SYMBOLS = (
    "hala_physics_fv_regression_sample_pack_build_for_sample",
    "hala_physics_fv_regression_sample_pack_reset",
    "hala_physics_fv_workspace_entry_build",
    "hala_physics_fv_workspace_entry_reset",
)

_FV_NATIVE_SAMPLE_PACK_DISPATCH_SYMBOLS = (
    "hala_physics_fv_result_object_pack_build_for_sample",
    "hala_physics_fv_result_object_pack_reset",
    "hala_physics_fv_field_cache_pack_build_for_sample",
    "hala_physics_fv_field_cache_pack_reset",
)

_FV_NATIVE_REGISTRY_SYMBOLS = (
    "hala_physics_fv_capability_contract_count",
    "hala_physics_fv_capability_contract_at",
    "hala_physics_fv_formal_object_count",
    "hala_physics_fv_formal_object_at",
    "hala_physics_fv_object_semantic_contract_count",
    "hala_physics_fv_object_semantic_contract_at",
    "hala_physics_fv_workflow_count",
    "hala_physics_fv_workflow_at",
    "hala_physics_fv_acceptance_gate_count",
    "hala_physics_fv_acceptance_gate_at",
    "hala_physics_fv_template_asset_count",
    "hala_physics_fv_template_asset_at",
    "hala_physics_fv_stage_deliverable_count",
    "hala_physics_fv_stage_deliverable_at",
    "hala_physics_fv_external_bridge_count",
    "hala_physics_fv_external_bridge_at",
    "hala_physics_fv_relationship_contract_count",
    "hala_physics_fv_relationship_contract_at",
    "hala_physics_fv_shared_recovery_point_count",
    "hala_physics_fv_shared_recovery_point_at",
    "hala_physics_fv_promotion_rule_count",
    "hala_physics_fv_promotion_rule_at",
    "hala_physics_fv_workspace_route_contract_count",
    "hala_physics_fv_workspace_route_contract_at",
    "hala_physics_fv_acceptance_case_count",
    "hala_physics_fv_acceptance_case_at",
)

_FV_NATIVE_PERFORMANCE_SYMBOLS = (
    "hala_physics_fv_face_update_baseline",
    "hala_physics_fv_face_update_baseline_metric_count",
    "hala_physics_fv_face_update_baseline_metric_at",
    "hala_physics_fv_hardware_promotion_evaluation",
    "hala_physics_fv_hardware_promotion_candidate_count",
    "hala_physics_fv_hardware_promotion_candidate_at",
)

_FV_NATIVE_LABEL_MAX = 64
_FV_NATIVE_DIAG_MAX = 8
_FV_NATIVE_PATH_MAX = 512
_FV_NATIVE_DOUBLE_P = _ct.POINTER(_ct.c_double)
_FV_NATIVE_STRING_ARRAY_P = _ct.POINTER(_ct.c_char_p)
_FV_NATIVE_STATUS = _ct.c_int32


class _CFiniteVolumeBoundarySpec(_ct.Structure):
    _fields_ = [
        ("kind", _ct.c_int32),
        ("value", _ct.c_double),
    ]


_CFiniteVolumeDiagnosticBlock = (_ct.c_char * _FV_NATIVE_LABEL_MAX) * _FV_NATIVE_DIAG_MAX


class _CFiniteVolumeControlVolume(_ct.Structure):
    _fields_ = [
        ("schema_version", _ct.c_uint32),
        ("version_tag", _ct.c_char_p),
        ("control_volume_id", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("mesh_asset_id", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("material_asset_id", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("cell_count", _ct.c_size_t),
        ("face_count", _ct.c_size_t),
        ("cell_centers", _FV_NATIVE_DOUBLE_P),
        ("cell_widths", _FV_NATIVE_DOUBLE_P),
        ("cell_volumes", _FV_NATIVE_DOUBLE_P),
        ("face_areas", _FV_NATIVE_DOUBLE_P),
        ("left_boundary", _CFiniteVolumeBoundarySpec),
        ("right_boundary", _CFiniteVolumeBoundarySpec),
        ("geometry_tensor", _ct.c_void_p),
        ("field_tensor", _ct.c_void_p),
        ("diagnostics", _CFiniteVolumeDiagnosticBlock),
        ("diagnostic_count", _ct.c_size_t),
        ("asset_path", _ct.c_char * _FV_NATIVE_PATH_MAX),
    ]


class _CFiniteVolumeFluxTable(_ct.Structure):
    _fields_ = [
        ("schema_version", _ct.c_uint32),
        ("version_tag", _ct.c_char_p),
        ("control_volume_id", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("reconstruction_scheme", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("face_count", _ct.c_size_t),
        ("face_velocity", _FV_NATIVE_DOUBLE_P),
        ("face_diffusivity", _FV_NATIVE_DOUBLE_P),
        ("convective_flux", _FV_NATIVE_DOUBLE_P),
        ("diffusive_flux", _FV_NATIVE_DOUBLE_P),
        ("total_flux", _FV_NATIVE_DOUBLE_P),
        ("diagnostics", _CFiniteVolumeDiagnosticBlock),
        ("diagnostic_count", _ct.c_size_t),
        ("asset_path", _ct.c_char * _FV_NATIVE_PATH_MAX),
    ]


class _CFiniteVolumeDiscretizationRecord(_ct.Structure):
    _fields_ = [
        ("schema_version", _ct.c_uint32),
        ("version_tag", _ct.c_char_p),
        ("control_volume_id", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("equation_name", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("cell_count", _ct.c_size_t),
        ("time_step", _ct.c_double),
        ("cfl", _ct.c_double),
        ("balance_error", _ct.c_double),
        ("residual_l1", _ct.c_double),
        ("convection_scheme", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("diffusion_scheme", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("time_integration", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("pressure_velocity_coupling", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("turbulence_model", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("source_term", _FV_NATIVE_DOUBLE_P),
        ("old_field", _FV_NATIVE_DOUBLE_P),
        ("updated_field", _FV_NATIVE_DOUBLE_P),
        ("diagnostics", _CFiniteVolumeDiagnosticBlock),
        ("diagnostic_count", _ct.c_size_t),
        ("asset_path", _ct.c_char * _FV_NATIVE_PATH_MAX),
    ]


class _CFiniteVolumeInterpretationReport(_ct.Structure):
    _fields_ = [
        ("schema_version", _ct.c_uint32),
        ("version_tag", _ct.c_char_p),
        ("control_volume_id", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("workflow_lane", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("min_field", _ct.c_double),
        ("max_field", _ct.c_double),
        ("balance_error", _ct.c_double),
        ("overshoot", _ct.c_double),
        ("undershoot", _ct.c_double),
        ("throughput_ratio", _ct.c_double),
        ("functional_completeness", _ct.c_bool),
        ("numerical_stability", _ct.c_bool),
        ("performance_ceiling", _ct.c_bool),
        ("diagnostics", _CFiniteVolumeDiagnosticBlock),
        ("diagnostic_count", _ct.c_size_t),
        ("asset_path", _ct.c_char * _FV_NATIVE_PATH_MAX),
    ]


class _CFiniteVolumeResultObjectPack(_ct.Structure):
    _fields_ = [
        ("schema_version", _ct.c_uint32),
        ("version_tag", _ct.c_char_p),
        ("pack_id", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("sample_id", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("primary_result_name", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("result_cell_count", _ct.c_size_t),
        ("result_preview", _ct.c_double * 6),
        ("result_preview_count", _ct.c_size_t),
        ("control_volume_object", _CFiniteVolumeControlVolume),
        ("interpretation_report", _CFiniteVolumeInterpretationReport),
        ("workflow_lanes", _ct.POINTER(_ct.c_char_p)),
        ("workflow_lane_count", _ct.c_size_t),
        ("workspace_targets", _ct.POINTER(_ct.c_char_p)),
        ("workspace_target_count", _ct.c_size_t),
        ("diagnostics", _CFiniteVolumeDiagnosticBlock),
        ("diagnostic_count", _ct.c_size_t),
    ]


class _CFiniteVolumeFieldCachePack(_ct.Structure):
    _fields_ = [
        ("schema_version", _ct.c_uint32),
        ("version_tag", _ct.c_char_p),
        ("pack_id", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("sample_id", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("equation_name", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("hardware_lane", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("face_update_count", _ct.c_size_t),
        ("baseline_face_updates", _ct.c_size_t),
        ("throughput_ratio", _ct.c_double),
        ("flux_table", _CFiniteVolumeFluxTable),
        ("discretization_record", _CFiniteVolumeDiscretizationRecord),
        ("diagnostics", _CFiniteVolumeDiagnosticBlock),
        ("diagnostic_count", _ct.c_size_t),
    ]


class _CFiniteVolumeRegressionSamplePack(_ct.Structure):
    _fields_ = [
        ("schema_version", _ct.c_uint32),
        ("version_tag", _ct.c_char_p),
        ("pack_id", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("sample_id", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("scenario", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("workflow_id", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("reference_profile", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("public_case", _ct.c_bool),
        ("result_object_pack", _CFiniteVolumeResultObjectPack),
        ("field_cache_pack", _CFiniteVolumeFieldCachePack),
        ("diagnostics", _CFiniteVolumeDiagnosticBlock),
        ("diagnostic_count", _ct.c_size_t),
    ]


class _CFiniteVolumeWorkspaceEntry(_ct.Structure):
    _fields_ = [
        ("schema_version", _ct.c_uint32),
        ("version_tag", _ct.c_char_p),
        ("entry_id", _ct.c_char * _FV_NATIVE_LABEL_MAX),
        ("foundation_packet", _ct.c_void_p),
        ("route_contracts", _ct.c_void_p),
        ("route_contract_count", _ct.c_size_t),
        ("regression_samples", _ct.POINTER(_CFiniteVolumeRegressionSamplePack)),
        ("regression_sample_count", _ct.c_size_t),
        ("integration_targets", _ct.POINTER(_ct.c_char_p)),
        ("integration_target_count", _ct.c_size_t),
        ("diagnostics", _CFiniteVolumeDiagnosticBlock),
        ("diagnostic_count", _ct.c_size_t),
    ]


class _CFiniteVolumeFormalObject(_ct.Structure):
    _fields_ = [
        ("object_id", _ct.c_char_p),
        ("display_name", _ct.c_char_p),
        ("asset_path", _ct.c_char_p),
        ("commitment", _ct.c_int32),
        ("required_by_workflows", _FV_NATIVE_STRING_ARRAY_P),
        ("required_by_workflow_count", _ct.c_size_t),
        ("integration_targets", _FV_NATIVE_STRING_ARRAY_P),
        ("integration_target_count", _ct.c_size_t),
    ]


class _CFiniteVolumeObjectSemanticContract(_ct.Structure):
    _fields_ = [
        ("object_id", _ct.c_char_p),
        ("semantic_role", _ct.c_char_p),
        ("version_semantics", _ct.c_char_p),
        ("workflow_bindings", _FV_NATIVE_STRING_ARRAY_P),
        ("workflow_binding_count", _ct.c_size_t),
        ("package_bindings", _FV_NATIVE_STRING_ARRAY_P),
        ("package_binding_count", _ct.c_size_t),
        ("shared_foundation_dependencies", _FV_NATIVE_STRING_ARRAY_P),
        ("shared_foundation_dependency_count", _ct.c_size_t),
        ("parameter_fields", _FV_NATIVE_STRING_ARRAY_P),
        ("parameter_field_count", _ct.c_size_t),
        ("interpretation_focus", _FV_NATIVE_STRING_ARRAY_P),
        ("interpretation_focus_count", _ct.c_size_t),
    ]


class _CFiniteVolumeWorkflowContract(_ct.Structure):
    _fields_ = [
        ("workflow_id", _ct.c_char_p),
        ("display_name", _ct.c_char_p),
        ("required_objects", _FV_NATIVE_STRING_ARRAY_P),
        ("required_object_count", _ct.c_size_t),
        ("outputs", _FV_NATIVE_STRING_ARRAY_P),
        ("output_count", _ct.c_size_t),
        ("commitment", _ct.c_int32),
    ]


class _CFiniteVolumeAcceptanceGate(_ct.Structure):
    _fields_ = [
        ("gate_id", _ct.c_char_p),
        ("dimension", _ct.c_int32),
        ("metric_id", _ct.c_char_p),
        ("comparator", _ct.c_char_p),
        ("threshold", _ct.c_double),
        ("unit", _ct.c_char_p),
        ("evidence_assets", _FV_NATIVE_STRING_ARRAY_P),
        ("evidence_asset_count", _ct.c_size_t),
    ]


class _CFiniteVolumeTemplateAsset(_ct.Structure):
    _fields_ = [
        ("template_id", _ct.c_char_p),
        ("scenario", _ct.c_char_p),
        ("workflow_id", _ct.c_char_p),
        ("asset_path", _ct.c_char_p),
        ("commitment", _ct.c_int32),
        ("reference_profile", _ct.c_char_p),
    ]


class _CFiniteVolumeStageDeliverable(_ct.Structure):
    _fields_ = [
        ("deliverable_id", _ct.c_char_p),
        ("category", _ct.c_char_p),
        ("asset_path", _ct.c_char_p),
        ("stage", _ct.c_int32),
        ("commitment", _ct.c_int32),
        ("audience", _FV_NATIVE_STRING_ARRAY_P),
        ("audience_count", _ct.c_size_t),
    ]


class _CFiniteVolumeExternalBridge(_ct.Structure):
    _fields_ = [
        ("bridge_id", _ct.c_char_p),
        ("upstream", _ct.c_char_p),
        ("scope", _ct.c_char_p),
        ("commitment", _ct.c_int32),
        ("replacement_plan", _ct.c_char_p),
        ("exit_condition", _ct.c_char_p),
    ]


class _CFiniteVolumeCapabilityContract(_ct.Structure):
    _fields_ = [
        ("capability_id", _ct.c_char_p),
        ("display_name", _ct.c_char_p),
        ("commitment", _ct.c_int32),
        ("availability_stage", _ct.c_int32),
        ("mainline_target", _ct.c_char_p),
        ("owner_workflows", _FV_NATIVE_STRING_ARRAY_P),
        ("owner_workflow_count", _ct.c_size_t),
        ("evidence_assets", _FV_NATIVE_STRING_ARRAY_P),
        ("evidence_asset_count", _ct.c_size_t),
    ]


class _CFiniteVolumeRelationshipContract(_ct.Structure):
    _fields_ = [
        ("relation_id", _ct.c_char_p),
        ("counterpart", _ct.c_char_p),
        ("relation_kind", _ct.c_char_p),
        ("scope", _ct.c_char_p),
        ("commitment", _ct.c_int32),
        ("evidence_assets", _FV_NATIVE_STRING_ARRAY_P),
        ("evidence_asset_count", _ct.c_size_t),
    ]


class _CFiniteVolumeSharedRecoveryPoint(_ct.Structure):
    _fields_ = [
        ("recovery_id", _ct.c_char_p),
        ("source_scope", _ct.c_char_p),
        ("writeback_target", _ct.c_char_p),
        ("shared_owner", _ct.c_char_p),
        ("freeze_requirement", _ct.c_char_p),
        ("trigger_workflows", _FV_NATIVE_STRING_ARRAY_P),
        ("trigger_workflow_count", _ct.c_size_t),
        ("evidence_assets", _FV_NATIVE_STRING_ARRAY_P),
        ("evidence_asset_count", _ct.c_size_t),
    ]


class _CFiniteVolumePromotionRule(_ct.Structure):
    _fields_ = [
        ("rule_id", _ct.c_char_p),
        ("from_stage", _ct.c_int32),
        ("to_stage", _ct.c_int32),
        ("required_gate_ids", _FV_NATIVE_STRING_ARRAY_P),
        ("required_gate_count", _ct.c_size_t),
        ("required_deliverable_ids", _FV_NATIVE_STRING_ARRAY_P),
        ("required_deliverable_count", _ct.c_size_t),
        ("required_bridge_ids", _FV_NATIVE_STRING_ARRAY_P),
        ("required_bridge_count", _ct.c_size_t),
        ("promoted_capabilities", _FV_NATIVE_STRING_ARRAY_P),
        ("promoted_capability_count", _ct.c_size_t),
        ("note", _ct.c_char_p),
    ]


class _CFiniteVolumeWorkspaceRouteContract(_ct.Structure):
    _fields_ = [
        ("route_id", _ct.c_char_p),
        ("target", _ct.c_char_p),
        ("required_objects", _FV_NATIVE_STRING_ARRAY_P),
        ("required_object_count", _ct.c_size_t),
        ("workflow_ids", _FV_NATIVE_STRING_ARRAY_P),
        ("workflow_id_count", _ct.c_size_t),
        ("package_kinds", _FV_NATIVE_STRING_ARRAY_P),
        ("package_kind_count", _ct.c_size_t),
        ("workspace_entry", _ct.c_char_p),
        ("scheduler_entry", _ct.c_char_p),
        ("project_entry", _ct.c_char_p),
        ("public_route", _ct.c_bool),
    ]


class _CFiniteVolumeAcceptanceCase(_ct.Structure):
    _fields_ = [
        ("case_id", _ct.c_char_p),
        ("stage", _ct.c_char_p),
        ("scenario", _ct.c_char_p),
        ("model", _ct.c_char_p),
        ("cell_centers", _FV_NATIVE_DOUBLE_P),
        ("cell_widths", _FV_NATIVE_DOUBLE_P),
        ("initial_field", _FV_NATIVE_DOUBLE_P),
        ("face_velocity", _FV_NATIVE_DOUBLE_P),
        ("face_diffusivity", _FV_NATIVE_DOUBLE_P),
        ("source_term", _FV_NATIVE_DOUBLE_P),
        ("cell_count", _ct.c_size_t),
        ("face_count", _ct.c_size_t),
        ("left_boundary", _CFiniteVolumeBoundarySpec),
        ("right_boundary", _CFiniteVolumeBoundarySpec),
        ("dt", _ct.c_double),
        ("expected_minimum", _ct.c_double),
        ("expected_maximum", _ct.c_double),
        ("expected_max_balance_error", _ct.c_double),
        ("expected_max_overshoot", _ct.c_double),
        ("workflow_lanes", _FV_NATIVE_STRING_ARRAY_P),
        ("workflow_lane_count", _ct.c_size_t),
        ("public_case", _ct.c_bool),
    ]


class _CFiniteVolumePerformanceMetric(_ct.Structure):
    _fields_ = [
        ("device", _ct.c_char_p),
        ("kernel_name", _ct.c_char_p),
        ("metric_id", _ct.c_char_p),
        ("unit", _ct.c_char_p),
        ("value", _ct.c_double),
        ("workflow_id", _ct.c_char_p),
    ]


class _CFiniteVolumeHardwarePromotionCandidate(_ct.Structure):
    _fields_ = [
        ("lane", _ct.c_char_p),
        ("baseline_metric_id", _ct.c_char_p),
        ("baseline_value", _ct.c_double),
        ("candidate_value", _ct.c_double),
        ("promotion_condition", _ct.c_char_p),
        ("user_visible_gain_required", _ct.c_bool),
        ("user_workflow", _ct.c_char_p),
    ]


class _CFiniteVolumeFaceUpdateBaseline(_ct.Structure):
    _fields_ = [
        ("packet_id", _ct.c_char_p),
        ("asset_path", _ct.c_char_p),
        ("stage", _ct.c_int32),
        ("reference_profile", _ct.c_char_p),
        ("baseline_metrics", _ct.POINTER(_CFiniteVolumePerformanceMetric)),
        ("baseline_metric_count", _ct.c_size_t),
        ("runtime_alignment", _FV_NATIVE_STRING_ARRAY_P),
        ("runtime_alignment_count", _ct.c_size_t),
    ]


class _CFiniteVolumeHardwarePromotionEvaluation(_ct.Structure):
    _fields_ = [
        ("packet_id", _ct.c_char_p),
        ("asset_path", _ct.c_char_p),
        ("stage", _ct.c_int32),
        ("exit_rule", _ct.c_char_p),
        ("promotion_candidates", _ct.POINTER(_CFiniteVolumeHardwarePromotionCandidate)),
        ("promotion_candidate_count", _ct.c_size_t),
        ("runtime_alignment", _FV_NATIVE_STRING_ARRAY_P),
        ("runtime_alignment_count", _ct.c_size_t),
    ]


class FiniteVolumeStage(str, Enum):
    FOUNDATION_FREEZE = "foundation_freeze"
    FOUNDATION_FROZEN = "foundation_freeze"
    FIRST_USABLE = "first_usable_capability"
    CROSS_MODULE = "cross_module_coordination"
    PERFORMANCE_CLOSURE = "performance_closure"


class FiniteVolumeCommitmentLevel(str, Enum):
    PUBLIC_MAINLINE = "public_mainline"
    INTERNAL_VALIDATION = "internal_validation"


class FiniteVolumeGateDimension(str, Enum):
    FUNCTIONAL_COMPLETENESS = "functional_completeness"
    NUMERICAL_STABILITY = "numerical_stability"
    PERFORMANCE_CEILING = "performance_ceiling"


class FiniteVolumeBoundaryKind(str, Enum):
    DIRICHLET = "dirichlet"
    NEUMANN = "neumann"
    SYMMETRY = "symmetry"
    OUTFLOW = "outflow"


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


def _project_root() -> Path:
    return hala_project_root(__file__)


class _FiniteVolumeCombinedCDLL:
    def __init__(self, *libraries: Any) -> None:
        self._libraries = tuple(library for library in libraries if library is not None)
        self._name = next(
            (
                getattr(library, "_name", None)
                for library in self._libraries
                if getattr(library, "_name", None)
            ),
            None,
        )

    def __getattr__(self, name: str) -> Any:
        for library in self._libraries:
            try:
                return getattr(library, name)
            except AttributeError:
                continue
        raise AttributeError(name)


@dataclass(frozen=True)
class _FiniteVolumeNativeBridgeState:
    library: Any | None
    source: str
    loaded_library_paths: Tuple[str, ...]
    generic_library_loaded: bool
    generic_library_paths: Tuple[str, ...]
    dedicated_candidate_paths: Tuple[str, ...]
    dedicated_search_roots: Tuple[str, ...]


def _finite_volume_path_key(path: Path) -> str:
    try:
        resolved = path.resolve()
    except Exception:
        resolved = path
    key = str(resolved)
    return key.lower() if os.name == "nt" else key


def _finite_volume_unique_paths(paths: Sequence[Path]) -> Tuple[Path, ...]:
    ordered = []
    seen = set()
    for raw_path in paths:
        candidate = Path(raw_path)
        key = _finite_volume_path_key(candidate)
        if key in seen:
            continue
        seen.add(key)
        ordered.append(candidate)
    return tuple(ordered)


def _finite_volume_library_paths(library: Any) -> Tuple[str, ...]:
    if library is None:
        return ()

    nested = getattr(library, "_libraries", None)
    if nested is not None:
        paths = []
        for child in nested:
            paths.extend(_finite_volume_library_paths(child))
        return tuple(dict.fromkeys(paths))

    raw_name = getattr(library, "_name", None)
    if raw_name is None:
        return ()

    candidate = Path(str(raw_name))
    try:
        candidate = candidate.resolve()
    except Exception:
        pass
    return (str(candidate),)


def _finite_volume_native_symbol_state_for_library(
    library: Any,
    required_symbols: Sequence[str],
) -> Tuple[Tuple[str, ...], Tuple[str, ...]]:
    if library is None:
        return (), tuple(str(symbol) for symbol in required_symbols)

    available = []
    missing = []
    for symbol in required_symbols:
        if hasattr(library, symbol):
            available.append(str(symbol))
        else:
            missing.append(str(symbol))
    return tuple(available), tuple(missing)


def _finite_volume_dedicated_native_search_roots() -> Tuple[Path, ...]:
    root = _project_root()
    search_roots = []

    env_path = os.environ.get(_FV_DEDICATED_NATIVE_ENV, "").strip()
    if env_path:
        search_roots.append(Path(env_path))

    search_roots.extend(
        (
            root / "csrc" / "legacy" / "physics",
            root / "build",
            root / "build" / "Release",
            root / "build" / "Debug",
            root / "build" / "lib.win-amd64-cpython-312" / "hala",
            root / "dist" / "hala",
            root / "src" / "hala",
            root / ".tmp" / "codex_target2" / "hala",
            root / ".tmp" / "accel_off",
        )
    )
    return _finite_volume_unique_paths(search_roots)


def _finite_volume_dedicated_native_candidates() -> Tuple[Path, ...]:
    candidates = []
    for root in _finite_volume_dedicated_native_search_roots():
        if root.suffix:
            candidates.append(root)
            continue
        for name in _FV_DEDICATED_NATIVE_LIBRARY_NAMES:
            candidates.append(root / name)
    return _finite_volume_unique_paths(candidates)


def _finite_volume_native_dependency_dirs(generic_library: Any) -> Tuple[Path, ...]:
    dependency_dirs = [Path(path).parent for path in _finite_volume_library_paths(generic_library)]
    dependency_dirs.extend(_finite_volume_dedicated_native_search_roots())
    return _finite_volume_unique_paths(
        directory for directory in dependency_dirs if directory is not None and directory.exists()
    )


def _finite_volume_load_cdll(
    library_path: Path,
    dependency_dirs: Sequence[Path],
) -> Any | None:
    if not library_path.exists():
        return None

    handles = []
    try:
        if hasattr(os, "add_dll_directory"):
            for directory in _finite_volume_unique_paths(dependency_dirs):
                try:
                    handles.append(os.add_dll_directory(str(directory)))
                except OSError:
                    continue
        return _ct.CDLL(str(library_path))
    except OSError:
        return None
    finally:
        for handle in reversed(handles):
            try:
                handle.close()
            except Exception:
                continue


@lru_cache(maxsize=1)
def _finite_volume_native_bridge_state() -> _FiniteVolumeNativeBridgeState:
    generic_library = get_c_library()
    generic_paths = _finite_volume_library_paths(generic_library)
    generic_available, _generic_missing = _finite_volume_native_symbol_state_for_library(
        generic_library,
        _FV_REQUIRED_NATIVE_SYMBOLS,
    )

    best_library = generic_library
    best_source = "generic" if generic_library is not None else "none"
    best_paths = generic_paths
    best_available_count = len(generic_available)

    dependency_dirs = _finite_volume_native_dependency_dirs(generic_library)
    existing_dedicated_candidates = tuple(
        candidate for candidate in _finite_volume_dedicated_native_candidates() if candidate.exists()
    )

    for candidate in existing_dedicated_candidates:
        dedicated_library = _finite_volume_load_cdll(
            candidate,
            (*dependency_dirs, candidate.parent),
        )
        if dedicated_library is None:
            continue

        combined_library = (
            _FiniteVolumeCombinedCDLL(dedicated_library, generic_library)
            if generic_library is not None
            else dedicated_library
        )
        available, missing = _finite_volume_native_symbol_state_for_library(
            combined_library,
            _FV_REQUIRED_NATIVE_SYMBOLS,
        )
        if len(available) >= best_available_count and len(available) > 0:
            best_library = combined_library
            best_source = "combined" if generic_library is not None else "dedicated"
            best_paths = _finite_volume_library_paths(combined_library)
            best_available_count = len(available)
        if not missing:
            break

    return _FiniteVolumeNativeBridgeState(
        library=best_library,
        source=best_source,
        loaded_library_paths=tuple(best_paths),
        generic_library_loaded=generic_library is not None,
        generic_library_paths=tuple(generic_paths),
        dedicated_candidate_paths=tuple(str(path) for path in existing_dedicated_candidates),
        dedicated_search_roots=tuple(
            str(path) for path in _finite_volume_dedicated_native_search_roots()
        ),
    )


def _asset_path() -> Path:
    return hala_resource_root(
        __file__,
        "hala-physics",
        "assets",
        "control_volume_finite_volume_foundation_freeze.json",
    )


def _face_update_baseline_asset_path() -> Path:
    return hala_resource_root(
        __file__,
        "hala-physics",
        "performance_profiles",
        "foundation_frozen_face_update_baseline.json",
    )


def _hardware_promotion_evaluation_asset_path() -> Path:
    return hala_resource_root(
        __file__,
        "hala-physics",
        "performance_profiles",
        "hardware_promotion_evaluation.json",
    )


def _foundation_packet_asset_path() -> Path:
    return hala_resource_root(
        __file__,
        "hala-physics",
        "foundation_packet.json",
    )


def _finite_volume_native_symbol_state(
    required_symbols: Sequence[str] = _FV_REQUIRED_NATIVE_SYMBOLS,
) -> Tuple[Tuple[str, ...], Tuple[str, ...]]:
    return _finite_volume_native_symbol_state_for_library(
        _finite_volume_native_bridge_state().library,
        required_symbols,
    )


def _finite_volume_native_dispatch_symbol_state() -> Tuple[Tuple[str, ...], Tuple[str, ...]]:
    return _finite_volume_native_symbol_state(_FV_NATIVE_DISPATCH_SYMBOLS)


def _finite_volume_native_pack_symbol_state() -> Tuple[Tuple[str, ...], Tuple[str, ...]]:
    return _finite_volume_native_symbol_state(_FV_NATIVE_PACK_DISPATCH_SYMBOLS)


def _finite_volume_native_sample_pack_symbol_state() -> Tuple[Tuple[str, ...], Tuple[str, ...]]:
    return _finite_volume_native_symbol_state(_FV_NATIVE_SAMPLE_PACK_DISPATCH_SYMBOLS)


def _finite_volume_native_registry_symbol_state() -> Tuple[Tuple[str, ...], Tuple[str, ...]]:
    return _finite_volume_native_symbol_state(_FV_NATIVE_REGISTRY_SYMBOLS)


def _finite_volume_native_performance_symbol_state() -> Tuple[Tuple[str, ...], Tuple[str, ...]]:
    return _finite_volume_native_symbol_state(_FV_NATIVE_PERFORMANCE_SYMBOLS)


def _finite_volume_native_label_fits(value: str) -> bool:
    return len(value.encode("utf-8")) < _FV_NATIVE_LABEL_MAX


def _finite_volume_native_boundary_kind_value(kind: FiniteVolumeBoundaryKind) -> int:
    if kind == FiniteVolumeBoundaryKind.DIRICHLET:
        return 0
    if kind == FiniteVolumeBoundaryKind.NEUMANN:
        return 1
    if kind == FiniteVolumeBoundaryKind.SYMMETRY:
        return 2
    return 3


def _finite_volume_native_boundary_spec(
    boundary: "FiniteVolumeBoundarySpec",
) -> _CFiniteVolumeBoundarySpec:
    return _CFiniteVolumeBoundarySpec(
        kind=_finite_volume_native_boundary_kind_value(boundary.kind),
        value=float(boundary.value),
    )


def _finite_volume_native_array_arg(values: Sequence[float]) -> tuple[np.ndarray, _FV_NATIVE_DOUBLE_P]:
    array = np.ascontiguousarray(values, dtype=np.float64)
    return array, array.ctypes.data_as(_FV_NATIVE_DOUBLE_P)


def _finite_volume_native_array_copy(
    pointer: _FV_NATIVE_DOUBLE_P,
    count: int,
) -> Tuple[float, ...]:
    if count <= 0 or not bool(pointer):
        return ()
    array = np.ctypeslib.as_array(pointer, shape=(count,))
    return tuple(float(value) for value in np.array(array, dtype=np.float64, copy=True))


def _finite_volume_native_decode_label(value: Any) -> str:
    if isinstance(value, (bytes, bytearray)):
        raw = bytes(value)
    else:
        raw = bytes(value)
    return raw.split(b"\0", 1)[0].decode("utf-8")


def _finite_volume_native_copy_string_array(
    pointer: Any,
    count: int,
) -> Tuple[str, ...]:
    if count <= 0 or not bool(pointer):
        return ()
    return tuple(
        pointer[index].decode("utf-8") if pointer[index] is not None else ""
        for index in range(count)
    )


def _finite_volume_native_decode_text(value: Any) -> str:
    return value.decode("utf-8") if value is not None else ""


def _finite_volume_native_boundary_kind(kind_value: int) -> FiniteVolumeBoundaryKind:
    if kind_value == 0:
        return FiniteVolumeBoundaryKind.DIRICHLET
    if kind_value == 1:
        return FiniteVolumeBoundaryKind.NEUMANN
    if kind_value == 2:
        return FiniteVolumeBoundaryKind.SYMMETRY
    return FiniteVolumeBoundaryKind.OUTFLOW


def _finite_volume_native_boundary_from_struct(
    boundary: _CFiniteVolumeBoundarySpec,
) -> "FiniteVolumeBoundarySpec":
    return FiniteVolumeBoundarySpec(
        kind=_finite_volume_native_boundary_kind(int(boundary.kind)),
        value=float(boundary.value),
    )


def _finite_volume_native_stage(stage_value: int) -> FiniteVolumeStage:
    if stage_value == 0:
        return FiniteVolumeStage.FOUNDATION_FREEZE
    if stage_value == 1:
        return FiniteVolumeStage.FIRST_USABLE
    if stage_value == 2:
        return FiniteVolumeStage.CROSS_MODULE
    return FiniteVolumeStage.PERFORMANCE_CLOSURE


def _finite_volume_native_commitment(commitment_value: int) -> FiniteVolumeCommitmentLevel:
    if commitment_value == 0:
        return FiniteVolumeCommitmentLevel.PUBLIC_MAINLINE
    return FiniteVolumeCommitmentLevel.INTERNAL_VALIDATION


def _finite_volume_native_gate_dimension(dimension_value: int) -> FiniteVolumeGateDimension:
    if dimension_value == 0:
        return FiniteVolumeGateDimension.FUNCTIONAL_COMPLETENESS
    if dimension_value == 1:
        return FiniteVolumeGateDimension.NUMERICAL_STABILITY
    return FiniteVolumeGateDimension.PERFORMANCE_CEILING


@lru_cache(maxsize=1)
def _finite_volume_native_dispatch_library():
    available_symbols, missing_symbols = _finite_volume_native_dispatch_symbol_state()
    if missing_symbols:
        return None

    library = _finite_volume_native_bridge_state().library
    if library is None:
        return None

    library.hala_physics_fv_control_volume_init.argtypes = [
        _ct.POINTER(_CFiniteVolumeControlVolume),
        _ct.c_char_p,
        _ct.c_char_p,
        _ct.c_char_p,
        _FV_NATIVE_DOUBLE_P,
        _FV_NATIVE_DOUBLE_P,
        _ct.c_size_t,
        _CFiniteVolumeBoundarySpec,
        _CFiniteVolumeBoundarySpec,
    ]
    library.hala_physics_fv_control_volume_init.restype = _FV_NATIVE_STATUS
    library.hala_physics_fv_control_volume_reset.argtypes = [_ct.POINTER(_CFiniteVolumeControlVolume)]
    library.hala_physics_fv_control_volume_reset.restype = None
    library.hala_physics_fv_flux_table_build.argtypes = [
        _ct.POINTER(_CFiniteVolumeFluxTable),
        _ct.POINTER(_CFiniteVolumeControlVolume),
        _FV_NATIVE_DOUBLE_P,
        _FV_NATIVE_DOUBLE_P,
        _FV_NATIVE_DOUBLE_P,
    ]
    library.hala_physics_fv_flux_table_build.restype = _FV_NATIVE_STATUS
    library.hala_physics_fv_flux_table_reset.argtypes = [_ct.POINTER(_CFiniteVolumeFluxTable)]
    library.hala_physics_fv_flux_table_reset.restype = None
    library.hala_physics_fv_discretization_record_build.argtypes = [
        _ct.POINTER(_CFiniteVolumeDiscretizationRecord),
        _ct.POINTER(_CFiniteVolumeControlVolume),
        _ct.POINTER(_CFiniteVolumeFluxTable),
        _FV_NATIVE_DOUBLE_P,
        _FV_NATIVE_DOUBLE_P,
        _ct.c_double,
    ]
    library.hala_physics_fv_discretization_record_build.restype = _FV_NATIVE_STATUS
    library.hala_physics_fv_discretization_record_reset.argtypes = [
        _ct.POINTER(_CFiniteVolumeDiscretizationRecord)
    ]
    library.hala_physics_fv_discretization_record_reset.restype = None
    library.hala_physics_fv_interpretation_report_build.argtypes = [
        _ct.POINTER(_CFiniteVolumeInterpretationReport),
        _ct.POINTER(_CFiniteVolumeControlVolume),
        _ct.POINTER(_CFiniteVolumeFluxTable),
        _ct.POINTER(_CFiniteVolumeDiscretizationRecord),
        _ct.c_char_p,
        _ct.c_double,
        _ct.c_double,
        _ct.c_double,
        _ct.c_double,
        _ct.c_double,
    ]
    library.hala_physics_fv_interpretation_report_build.restype = _FV_NATIVE_STATUS
    return library


@lru_cache(maxsize=1)
def _finite_volume_native_pack_library():
    available_symbols, missing_symbols = _finite_volume_native_pack_symbol_state()
    if missing_symbols:
        return None

    library = _finite_volume_native_bridge_state().library
    if library is None:
        return None

    library.hala_physics_fv_regression_sample_pack_build_for_sample.argtypes = [
        _ct.POINTER(_CFiniteVolumeRegressionSamplePack),
        _ct.c_char_p,
    ]
    library.hala_physics_fv_regression_sample_pack_build_for_sample.restype = _FV_NATIVE_STATUS
    library.hala_physics_fv_regression_sample_pack_reset.argtypes = [
        _ct.POINTER(_CFiniteVolumeRegressionSamplePack)
    ]
    library.hala_physics_fv_regression_sample_pack_reset.restype = None
    library.hala_physics_fv_workspace_entry_build.argtypes = [
        _ct.POINTER(_CFiniteVolumeWorkspaceEntry),
        _ct.c_bool,
    ]
    library.hala_physics_fv_workspace_entry_build.restype = _FV_NATIVE_STATUS
    library.hala_physics_fv_workspace_entry_reset.argtypes = [
        _ct.POINTER(_CFiniteVolumeWorkspaceEntry)
    ]
    library.hala_physics_fv_workspace_entry_reset.restype = None
    return library


@lru_cache(maxsize=1)
def _finite_volume_native_sample_pack_library():
    available_symbols, missing_symbols = _finite_volume_native_sample_pack_symbol_state()
    if missing_symbols:
        return None

    library = _finite_volume_native_bridge_state().library
    if library is None:
        return None

    library.hala_physics_fv_result_object_pack_build_for_sample.argtypes = [
        _ct.POINTER(_CFiniteVolumeResultObjectPack),
        _ct.c_char_p,
    ]
    library.hala_physics_fv_result_object_pack_build_for_sample.restype = _FV_NATIVE_STATUS
    library.hala_physics_fv_result_object_pack_reset.argtypes = [
        _ct.POINTER(_CFiniteVolumeResultObjectPack)
    ]
    library.hala_physics_fv_result_object_pack_reset.restype = None
    library.hala_physics_fv_field_cache_pack_build_for_sample.argtypes = [
        _ct.POINTER(_CFiniteVolumeFieldCachePack),
        _ct.c_char_p,
    ]
    library.hala_physics_fv_field_cache_pack_build_for_sample.restype = _FV_NATIVE_STATUS
    library.hala_physics_fv_field_cache_pack_reset.argtypes = [
        _ct.POINTER(_CFiniteVolumeFieldCachePack)
    ]
    library.hala_physics_fv_field_cache_pack_reset.restype = None
    return library


@lru_cache(maxsize=1)
def _finite_volume_native_acceptance_library():
    library = _finite_volume_native_bridge_state().library
    if library is None or not hasattr(library, "hala_physics_fv_run_acceptance_case"):
        return None

    library.hala_physics_fv_run_acceptance_case.argtypes = [
        _ct.c_size_t,
        _ct.POINTER(_CFiniteVolumeInterpretationReport),
    ]
    library.hala_physics_fv_run_acceptance_case.restype = _FV_NATIVE_STATUS
    if hasattr(library, "hala_physics_fv_run_acceptance_case_by_id"):
        library.hala_physics_fv_run_acceptance_case_by_id.argtypes = [
            _ct.c_char_p,
            _ct.POINTER(_CFiniteVolumeInterpretationReport),
        ]
        library.hala_physics_fv_run_acceptance_case_by_id.restype = _FV_NATIVE_STATUS
    return library


@lru_cache(maxsize=1)
def _finite_volume_native_registry_library():
    _available_symbols, missing_symbols = _finite_volume_native_registry_symbol_state()
    if missing_symbols:
        return None

    library = _finite_volume_native_bridge_state().library
    if library is None:
        return None

    registry_bindings = (
        ("hala_physics_fv_capability_contract_count", _ct.POINTER(_CFiniteVolumeCapabilityContract), "hala_physics_fv_capability_contract_at"),
        ("hala_physics_fv_formal_object_count", _ct.POINTER(_CFiniteVolumeFormalObject), "hala_physics_fv_formal_object_at"),
        ("hala_physics_fv_object_semantic_contract_count", _ct.POINTER(_CFiniteVolumeObjectSemanticContract), "hala_physics_fv_object_semantic_contract_at"),
        ("hala_physics_fv_workflow_count", _ct.POINTER(_CFiniteVolumeWorkflowContract), "hala_physics_fv_workflow_at"),
        ("hala_physics_fv_acceptance_gate_count", _ct.POINTER(_CFiniteVolumeAcceptanceGate), "hala_physics_fv_acceptance_gate_at"),
        ("hala_physics_fv_template_asset_count", _ct.POINTER(_CFiniteVolumeTemplateAsset), "hala_physics_fv_template_asset_at"),
        ("hala_physics_fv_stage_deliverable_count", _ct.POINTER(_CFiniteVolumeStageDeliverable), "hala_physics_fv_stage_deliverable_at"),
        ("hala_physics_fv_external_bridge_count", _ct.POINTER(_CFiniteVolumeExternalBridge), "hala_physics_fv_external_bridge_at"),
        ("hala_physics_fv_relationship_contract_count", _ct.POINTER(_CFiniteVolumeRelationshipContract), "hala_physics_fv_relationship_contract_at"),
        ("hala_physics_fv_shared_recovery_point_count", _ct.POINTER(_CFiniteVolumeSharedRecoveryPoint), "hala_physics_fv_shared_recovery_point_at"),
        ("hala_physics_fv_promotion_rule_count", _ct.POINTER(_CFiniteVolumePromotionRule), "hala_physics_fv_promotion_rule_at"),
        ("hala_physics_fv_workspace_route_contract_count", _ct.POINTER(_CFiniteVolumeWorkspaceRouteContract), "hala_physics_fv_workspace_route_contract_at"),
        ("hala_physics_fv_acceptance_case_count", _ct.POINTER(_CFiniteVolumeAcceptanceCase), "hala_physics_fv_acceptance_case_at"),
    )
    for count_name, pointer_type, at_name in registry_bindings:
        getattr(library, count_name).argtypes = []
        getattr(library, count_name).restype = _ct.c_size_t
        getattr(library, at_name).argtypes = [_ct.c_size_t]
        getattr(library, at_name).restype = pointer_type
    return library


@lru_cache(maxsize=1)
def _finite_volume_native_performance_library():
    _available_symbols, missing_symbols = _finite_volume_native_performance_symbol_state()
    if missing_symbols:
        return None

    library = _finite_volume_native_bridge_state().library
    if library is None:
        return None

    library.hala_physics_fv_face_update_baseline.argtypes = []
    library.hala_physics_fv_face_update_baseline.restype = _ct.POINTER(_CFiniteVolumeFaceUpdateBaseline)
    library.hala_physics_fv_face_update_baseline_metric_count.argtypes = []
    library.hala_physics_fv_face_update_baseline_metric_count.restype = _ct.c_size_t
    library.hala_physics_fv_face_update_baseline_metric_at.argtypes = [_ct.c_size_t]
    library.hala_physics_fv_face_update_baseline_metric_at.restype = _ct.POINTER(
        _CFiniteVolumePerformanceMetric
    )
    library.hala_physics_fv_hardware_promotion_evaluation.argtypes = []
    library.hala_physics_fv_hardware_promotion_evaluation.restype = _ct.POINTER(
        _CFiniteVolumeHardwarePromotionEvaluation
    )
    library.hala_physics_fv_hardware_promotion_candidate_count.argtypes = []
    library.hala_physics_fv_hardware_promotion_candidate_count.restype = _ct.c_size_t
    library.hala_physics_fv_hardware_promotion_candidate_at.argtypes = [_ct.c_size_t]
    library.hala_physics_fv_hardware_promotion_candidate_at.restype = _ct.POINTER(
        _CFiniteVolumeHardwarePromotionCandidate
    )
    return library


def _finite_volume_surface_diagnostic_context(
    *,
    enabled_backends: Sequence[str],
    native_library_loaded: bool,
    available_symbols: Sequence[str],
    missing_symbols: Sequence[str],
    registered_native_dispatch: bool,
    pack_dispatch_available: Sequence[str],
    pack_dispatch_missing: Sequence[str],
    registered_native_pack_dispatch: bool,
    dispatch_available: Sequence[str] = (),
    dispatch_missing: Sequence[str] = (),
) -> Dict[str, Any]:
    context: Dict[str, Any] = {
        "requested_backend": "c_ctypes",
        "available_native_backends": list(enabled_backends),
        "native_library_loaded": bool(native_library_loaded),
        "required_native_symbols": list(_FV_REQUIRED_NATIVE_SYMBOLS),
        "available_native_symbols": list(available_symbols),
        "missing_native_symbols": list(missing_symbols),
        "registered_native_dispatch": bool(registered_native_dispatch),
        "pack_dispatch_required_symbols": list(_FV_NATIVE_PACK_DISPATCH_SYMBOLS),
        "pack_dispatch_available_symbols": list(pack_dispatch_available),
        "pack_dispatch_missing_symbols": list(pack_dispatch_missing),
        "registered_native_pack_dispatch": bool(registered_native_pack_dispatch),
    }
    if dispatch_available or dispatch_missing or registered_native_dispatch:
        context["dispatch_required_symbols"] = list(_FV_NATIVE_DISPATCH_SYMBOLS)
        context["dispatch_available_symbols"] = list(dispatch_available)
        context["dispatch_missing_symbols"] = list(dispatch_missing)
    return context


def _finite_volume_surface_fallback_diagnostic(
    *,
    enabled_backends: Sequence[str],
    native_library_loaded: bool,
    available_symbols: Sequence[str],
    missing_symbols: Sequence[str],
    pack_dispatch_available: Sequence[str],
    pack_dispatch_missing: Sequence[str],
    registered_native_pack_dispatch: bool,
    reason: str,
) -> DiagnosticRecord:
    if reason == "missing_symbols":
        severity = DiagnosticSeverity.INFO
        message = (
            "physics_finite_volume surface is using the Python fallback "
            "because the loaded native library does not export the "
            "finite-volume symbols yet"
        )
    elif reason == "dispatch_unregistered":
        severity = DiagnosticSeverity.INFO
        message = (
            "physics_finite_volume surface is using the Python fallback "
            "because finite-volume ctypes dispatch is not registered "
            "even though the native symbols are available"
        )
    elif reason == "no_advertised_backend":
        severity = DiagnosticSeverity.WARNING
        message = (
            "physics_finite_volume surface is using the Python fallback "
            "because no advertised native backend is currently available"
        )
    else:
        severity = DiagnosticSeverity.WARNING
        message = (
            "physics_finite_volume surface is using the Python fallback "
            "because no native backend is currently available"
        )

    return DiagnosticRecord(
        code="HALA_PHYSICS_FINITE_VOLUME_PYTHON_FALLBACK",
        severity=severity,
        message=message,
        context=_finite_volume_surface_diagnostic_context(
            enabled_backends=enabled_backends,
            native_library_loaded=native_library_loaded,
            available_symbols=available_symbols,
            missing_symbols=missing_symbols,
            registered_native_dispatch=False,
            pack_dispatch_available=pack_dispatch_available,
            pack_dispatch_missing=pack_dispatch_missing,
            registered_native_pack_dispatch=registered_native_pack_dispatch,
        ),
    )


def _finite_volume_surface_packet() -> PythonSurfaceBackendPacket:
    bridge_state = _finite_volume_native_bridge_state()
    backends = dict(available_native_backends())
    native_library_loaded = bridge_state.library is not None
    if native_library_loaded:
        backends["c_ctypes"] = True
    available_symbols, missing_symbols = _finite_volume_native_symbol_state()
    dispatch_available, dispatch_missing = _finite_volume_native_dispatch_symbol_state()
    pack_dispatch_available, pack_dispatch_missing = _finite_volume_native_pack_symbol_state()
    native_dispatch_library = _finite_volume_native_dispatch_library()
    native_pack_library = _finite_volume_native_pack_library()
    enabled_backends = tuple(
        name for name, is_enabled in sorted(backends.items()) if is_enabled
    )

    if not native_library_loaded:
        diagnostics = (
            _finite_volume_surface_fallback_diagnostic(
                enabled_backends=enabled_backends,
                native_library_loaded=False,
                available_symbols=available_symbols,
                missing_symbols=missing_symbols,
                pack_dispatch_available=pack_dispatch_available,
                pack_dispatch_missing=pack_dispatch_missing,
                registered_native_pack_dispatch=False,
                reason="unavailable",
            ),
        )
        selected_backend = "python"
    elif native_dispatch_library is not None:
        if missing_symbols:
            diagnostics = (
                DiagnosticRecord(
                    code="HALA_PHYSICS_FINITE_VOLUME_CTYPES_ACTIVE",
                    severity=DiagnosticSeverity.INFO,
                    message=(
                        "physics_finite_volume surface is dispatching operational "
                        "finite-volume builders through the ctypes native bridge "
                        "while higher-level convenience symbols remain optional"
                    ),
                    context=_finite_volume_surface_diagnostic_context(
                        enabled_backends=enabled_backends,
                        native_library_loaded=True,
                        available_symbols=available_symbols,
                        missing_symbols=missing_symbols,
                        registered_native_dispatch=True,
                        dispatch_available=dispatch_available,
                        dispatch_missing=dispatch_missing,
                        pack_dispatch_available=pack_dispatch_available,
                        pack_dispatch_missing=pack_dispatch_missing,
                        registered_native_pack_dispatch=native_pack_library is not None,
                    ),
                ),
            )
        else:
            diagnostics = (
                DiagnosticRecord(
                    code="HALA_PHYSICS_FINITE_VOLUME_CTYPES_ACTIVE",
                    severity=DiagnosticSeverity.INFO,
                    message=(
                        "physics_finite_volume surface is dispatching through the "
                        "ctypes native bridge"
                    ),
                    context=_finite_volume_surface_diagnostic_context(
                        enabled_backends=enabled_backends,
                        native_library_loaded=True,
                        available_symbols=available_symbols,
                        missing_symbols=missing_symbols,
                        registered_native_dispatch=True,
                        dispatch_available=dispatch_available,
                        dispatch_missing=dispatch_missing,
                        pack_dispatch_available=pack_dispatch_available,
                        pack_dispatch_missing=pack_dispatch_missing,
                        registered_native_pack_dispatch=native_pack_library is not None,
                    ),
                ),
            )
        selected_backend = "c_ctypes"
    elif missing_symbols:
        diagnostics = (
            _finite_volume_surface_fallback_diagnostic(
                enabled_backends=enabled_backends,
                native_library_loaded=True,
                available_symbols=available_symbols,
                missing_symbols=missing_symbols,
                pack_dispatch_available=pack_dispatch_available,
                pack_dispatch_missing=pack_dispatch_missing,
                registered_native_pack_dispatch=False,
                reason="missing_symbols",
            ),
        )
        selected_backend = "python"
    elif enabled_backends:
        diagnostics = (
            _finite_volume_surface_fallback_diagnostic(
                enabled_backends=enabled_backends,
                native_library_loaded=native_library_loaded,
                available_symbols=available_symbols,
                missing_symbols=missing_symbols,
                pack_dispatch_available=pack_dispatch_available,
                pack_dispatch_missing=pack_dispatch_missing,
                registered_native_pack_dispatch=native_pack_library is not None,
                reason="dispatch_unregistered",
            ),
        )
        selected_backend = "python"
    else:
        diagnostics = (
            _finite_volume_surface_fallback_diagnostic(
                enabled_backends=enabled_backends,
                native_library_loaded=native_library_loaded,
                available_symbols=available_symbols,
                missing_symbols=missing_symbols,
                pack_dispatch_available=pack_dispatch_available,
                pack_dispatch_missing=pack_dispatch_missing,
                registered_native_pack_dispatch=native_pack_library is not None,
                reason="no_advertised_backend",
            ),
        )
        selected_backend = "python"

    return PythonSurfaceBackendPacket(
        surface="physics_finite_volume",
        selected_backend=selected_backend,
        fallback_backend="python",
        native_library_loaded=native_library_loaded,
        available_backends=backends,
        operations=tuple(_FV_PUBLIC_OPERATIONS),
        diagnostics=diagnostics,
    )


@lru_cache(maxsize=1)
def _foundation_asset() -> Dict[str, Any]:
    asset_file = _asset_path()
    if not asset_file.exists():
        return {
            "packet": HALA_PHYSICS_FV_FOUNDATION_PACKET,
            "stage": "foundation_freeze",
            "version_semantics": HALA_PHYSICS_FV_OBJECT_VERSION_TAG,
            "frozen_objects": (),
            "public_capabilities": (),
            "internal_validation_only_capabilities": (),
            "capability_contracts": (),
            "formal_objects": (),
            "object_semantics": (),
            "workflow_contracts": (),
            "acceptance_gates": (),
            "template_assets": (),
            "stage_deliverables": (),
            "external_bridges": (),
            "relationship_contracts": (),
            "shared_recovery_points": (),
            "promotion_rules": (),
            "runtime_alignment": (),
            "reference_profiles": (),
            "shared_foundation_alignment": {},
            "acceptance_thresholds": {},
            "acceptance_cases": (),
            "asset_paths": (),
            "integration_targets": (),
            "workspace_entry_id": "workspace_entry.control_volume_finite_volume_framework",
            "route_contracts": (),
            "hardware_evaluation_lanes": (),
            "external_bridge_policy": {},
        }
    with asset_file.open("r", encoding="utf-8") as handle:
        return json.load(handle)


@lru_cache(maxsize=1)
def _foundation_packet_asset() -> Dict[str, Any]:
    asset_file = _foundation_packet_asset_path()
    if asset_file.exists():
        with asset_file.open("r", encoding="utf-8") as handle:
            return json.load(handle)

    manifest_asset = _foundation_asset()
    return {
        "packet": manifest_asset.get("packet", HALA_PHYSICS_FV_FOUNDATION_PACKET),
        "stage": manifest_asset.get("stage", "foundation_freeze"),
        "frozen_objects": manifest_asset.get("frozen_objects", ()),
        "public_capabilities": manifest_asset.get("public_capabilities", ()),
        "internal_validation_capabilities": manifest_asset.get(
            "internal_validation_capabilities",
            manifest_asset.get("internal_validation_only_capabilities", ()),
        ),
        "runtime_alignment": manifest_asset.get("runtime_alignment", ()),
        "integration_targets": manifest_asset.get("integration_targets", ()),
        "reference_profiles": manifest_asset.get("reference_profiles", ()),
        "shared_foundation_alignment": manifest_asset.get(
            "shared_foundation_alignment",
            {},
        ),
        "acceptance_thresholds": manifest_asset.get("acceptance_thresholds", {}),
        "acceptance_cases": manifest_asset.get(
            "acceptance_cases",
            manifest_asset.get("acceptance_suite", ()),
        ),
        "asset_paths": manifest_asset.get("asset_paths", ()),
        "hardware_evaluation_lanes": manifest_asset.get(
            "hardware_evaluation_lanes",
            (),
        ),
        "workspace_entry_id": manifest_asset.get(
            "workspace_entry_id",
            "workspace_entry.control_volume_finite_volume_framework",
        ),
        "route_contracts": manifest_asset.get(
            "route_contracts",
            manifest_asset.get("workspace_route_contracts", ()),
        ),
        "external_bridge_policy": manifest_asset.get("external_bridge_policy", {}),
    }


@lru_cache(maxsize=1)
def _face_update_baseline_asset() -> Dict[str, Any]:
    asset_file = _face_update_baseline_asset_path()
    if not asset_file.exists():
        return {
            "packet": "P1-PHYSICS-FV-FACE-UPDATE-BASELINE-001",
            "stage": FiniteVolumeStage.FOUNDATION_FREEZE.value,
            "reference_profile": "openfoam_capability_threshold",
            "baseline_metrics": (),
            "runtime_alignment": (),
            "diagnostics": (),
            "asset_path": "performance_profiles/foundation_frozen_face_update_baseline",
        }
    with asset_file.open("r", encoding="utf-8") as handle:
        return json.load(handle)


@lru_cache(maxsize=1)
def _hardware_promotion_evaluation_asset() -> Dict[str, Any]:
    asset_file = _hardware_promotion_evaluation_asset_path()
    if not asset_file.exists():
        return {
            "packet": "P1-PHYSICS-FV-HARDWARE-EVAL-001",
            "stage": FiniteVolumeStage.FOUNDATION_FREEZE.value,
            "exit_rule": "",
            "promotion_candidates": (),
            "runtime_alignment": (),
            "diagnostics": (),
            "asset_path": "performance_profiles/hardware_promotion_evaluation",
        }
    with asset_file.open("r", encoding="utf-8") as handle:
        return json.load(handle)


def _coerce_1d(values: Sequence[float], name: str) -> np.ndarray:
    array = np.asarray(values, dtype=np.float64)
    if array.ndim != 1 or array.size == 0:
        raise ValueError(f"{name} must be a non-empty 1-D sequence")
    return array


def _tuple_f64(values: Sequence[float]) -> Tuple[float, ...]:
    return tuple(float(value) for value in values)


def _preview_field(values: Sequence[float], *, max_items: int = 6) -> Tuple[float, ...]:
    return tuple(float(value) for value in tuple(values)[:max_items])


def _face_areas(face_areas: Optional[Sequence[float]], cell_count: int) -> np.ndarray:
    if face_areas is None:
        return np.ones(cell_count + 1, dtype=np.float64)
    areas = _coerce_1d(face_areas, "face_areas")
    if areas.size != cell_count + 1:
        raise ValueError("face_areas length must equal cell_count + 1")
    return areas


def _boundary_face_value(boundary: "FiniteVolumeBoundarySpec", cell_value: float, dx_half: float) -> float:
    if boundary.kind == FiniteVolumeBoundaryKind.DIRICHLET:
        return boundary.value
    if boundary.kind == FiniteVolumeBoundaryKind.NEUMANN:
        return cell_value - boundary.value * dx_half
    return cell_value


def _coerce_boundary_spec(
    boundary: FiniteVolumeBoundarySpec | str,
    *,
    fallback_value: float,
) -> FiniteVolumeBoundarySpec:
    if isinstance(boundary, FiniteVolumeBoundarySpec):
        return boundary
    return FiniteVolumeBoundarySpec(
        FiniteVolumeBoundaryKind(str(boundary)),
        float(fallback_value),
    )


@dataclass(frozen=True)
class FiniteVolumeBoundarySpec:
    kind: FiniteVolumeBoundaryKind
    value: float

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeControlVolumeObject:
    control_volume_id: str
    mesh_asset_id: str
    material_asset_id: str
    cell_centers: Tuple[float, ...]
    cell_widths: Tuple[float, ...]
    cell_volumes: Tuple[float, ...]
    face_areas: Tuple[float, ...]
    left_boundary: FiniteVolumeBoundarySpec
    right_boundary: FiniteVolumeBoundarySpec
    integration_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_PHYSICS_FV_OBJECT_VERSION_TAG
    asset_path: str = "fluid_thermal_result_object_package/control_volume_object"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeFluxTable:
    control_volume_id: str
    reconstruction_scheme: str
    face_velocity: Tuple[float, ...]
    face_diffusivity: Tuple[float, ...]
    convective_flux: Tuple[float, ...]
    diffusive_flux: Tuple[float, ...]
    total_flux: Tuple[float, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_PHYSICS_FV_OBJECT_VERSION_TAG
    asset_path: str = "solver_and_field_cache_package/flux_table"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeDiscretizationRecord:
    control_volume_id: str
    equation_name: str
    convection_scheme: str
    diffusion_scheme: str
    time_integration: str
    pressure_velocity_coupling: str
    turbulence_model: str
    dt: float
    cfl: float
    source_term: Tuple[float, ...]
    old_field: Tuple[float, ...]
    updated_field: Tuple[float, ...]
    balance_error: float
    residual_l1: float
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_PHYSICS_FV_OBJECT_VERSION_TAG
    asset_path: str = "solver_and_field_cache_package/discretization_record"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeInterpretationReport:
    control_volume_id: str
    workflow_lane: str
    summary_metrics: Mapping[str, float]
    gates: Mapping[str, bool]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_PHYSICS_FV_OBJECT_VERSION_TAG
    asset_path: str = "fluid_thermal_result_object_package/interpretation_report"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeFormalObject:
    object_id: str
    display_name: str
    asset_path: str
    commitment: FiniteVolumeCommitmentLevel
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    schema_version: int = HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_PHYSICS_FV_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeObjectSemanticContract:
    object_id: str
    semantic_role: str
    version_semantics: str
    workflow_bindings: Tuple[str, ...]
    package_bindings: Tuple[str, ...]
    shared_foundation_dependencies: Tuple[str, ...]
    parameter_fields: Tuple[str, ...]
    interpretation_focus: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeWorkflowContract:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    commitment: FiniteVolumeCommitmentLevel

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeAcceptanceGate:
    gate_id: str
    dimension: FiniteVolumeGateDimension
    metric_id: str
    comparator: str
    threshold: float
    unit: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeTemplateAsset:
    template_id: str
    scenario: str
    workflow_id: str
    asset_path: str
    commitment: FiniteVolumeCommitmentLevel
    reference_profile: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeStageDeliverable:
    deliverable_id: str
    category: str
    asset_path: str
    stage: FiniteVolumeStage
    commitment: FiniteVolumeCommitmentLevel
    audience: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeExternalBridge:
    bridge_id: str
    upstream: str
    scope: str
    commitment: FiniteVolumeCommitmentLevel
    replacement_plan: str
    exit_condition: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeCapabilityContract:
    capability_id: str
    display_name: str
    commitment: FiniteVolumeCommitmentLevel
    availability_stage: FiniteVolumeStage
    mainline_target: str
    owner_workflows: Tuple[str, ...]
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeRelationshipContract:
    relation_id: str
    counterpart: str
    relation_kind: str
    scope: str
    commitment: FiniteVolumeCommitmentLevel
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeSharedRecoveryPoint:
    recovery_id: str
    source_scope: str
    writeback_target: str
    shared_owner: str
    freeze_requirement: str
    trigger_workflows: Tuple[str, ...]
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumePromotionRule:
    rule_id: str
    from_stage: FiniteVolumeStage
    to_stage: FiniteVolumeStage
    required_gate_ids: Tuple[str, ...]
    required_deliverable_ids: Tuple[str, ...]
    required_bridge_ids: Tuple[str, ...]
    promoted_capabilities: Tuple[str, ...]
    note: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeBridgePolicy:
    bridge_id: str
    policy: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeWorkspaceRouteContract:
    route_id: str
    target: str
    required_objects: Tuple[str, ...]
    workflow_ids: Tuple[str, ...]
    package_kinds: Tuple[str, ...]
    workspace_entry: str
    scheduler_entry: str
    project_entry: str
    public: bool = True

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeAcceptanceCase:
    case_id: str
    stage: str
    scenario: str
    model: str
    cell_centers: Tuple[float, ...]
    cell_widths: Tuple[float, ...]
    initial_field: Tuple[float, ...]
    face_velocity: Tuple[float, ...]
    face_diffusivity: Tuple[float, ...]
    source_term: Tuple[float, ...]
    left_boundary: FiniteVolumeBoundarySpec
    right_boundary: FiniteVolumeBoundarySpec
    dt: float
    expected_minimum: float
    expected_maximum: float
    expected_max_balance_error: float
    expected_max_overshoot: float
    workflow_lanes: Tuple[str, ...]
    public: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeResultObjectPack:
    pack_id: str
    sample_id: str
    primary_result_name: str
    result_cell_count: int
    result_preview: Tuple[float, ...]
    control_volume_object: FiniteVolumeControlVolumeObject
    interpretation_report: FiniteVolumeInterpretationReport
    workflow_lanes: Tuple[str, ...]
    workspace_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_PHYSICS_FV_OBJECT_VERSION_TAG
    asset_path: str = "fluid_thermal_result_object_package/result_object_pack"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeFieldCachePack:
    pack_id: str
    sample_id: str
    equation_name: str
    hardware_lane: str
    face_update_count: int
    baseline_face_updates: int
    throughput_ratio: float
    flux_table: FiniteVolumeFluxTable
    discretization_record: FiniteVolumeDiscretizationRecord
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_PHYSICS_FV_OBJECT_VERSION_TAG
    asset_path: str = "solver_and_field_cache_package/field_cache_pack"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeRegressionSamplePack:
    pack_id: str
    sample_id: str
    scenario: str
    workflow_id: str
    reference_profile: str
    public: bool
    result_object_pack: FiniteVolumeResultObjectPack
    field_cache_pack: FiniteVolumeFieldCachePack
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_PHYSICS_FV_OBJECT_VERSION_TAG
    asset_path: str = "industrial_case_and_public_regression_package/finite_volume_sample_pack"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeFoundationPacket:
    packet: str
    stage: FiniteVolumeStage
    surface_packet: PythonSurfaceBackendPacket
    frozen_objects: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    capability_contracts: Tuple[FiniteVolumeCapabilityContract, ...]
    formal_objects: Tuple[FiniteVolumeFormalObject, ...]
    object_semantics: Tuple[FiniteVolumeObjectSemanticContract, ...]
    workflows: Tuple[FiniteVolumeWorkflowContract, ...]
    acceptance_gates: Tuple[FiniteVolumeAcceptanceGate, ...]
    template_assets: Tuple[FiniteVolumeTemplateAsset, ...]
    stage_deliverables: Tuple[FiniteVolumeStageDeliverable, ...]
    external_bridges: Tuple[FiniteVolumeExternalBridge, ...]
    relationship_contracts: Tuple[FiniteVolumeRelationshipContract, ...]
    shared_recovery_points: Tuple[FiniteVolumeSharedRecoveryPoint, ...]
    promotion_rules: Tuple[FiniteVolumePromotionRule, ...]
    runtime_alignment: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    reference_profiles: Tuple[str, ...]
    shared_foundation_alignment: Mapping[str, str]
    acceptance_thresholds: Mapping[str, Any]
    acceptance_cases: Tuple[FiniteVolumeAcceptanceCase, ...]
    asset_paths: Tuple[str, ...]
    hardware_evaluation_lanes: Tuple[str, ...]
    workspace_entry_id: str
    route_contracts: Tuple[FiniteVolumeWorkspaceRouteContract, ...]
    external_bridge_policy: Mapping[str, str]
    readiness: "FiniteVolumeFoundationReadiness"
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeCapabilityPromotionPath:
    capability_id: str
    current_commitment: FiniteVolumeCommitmentLevel
    availability_stage: FiniteVolumeStage
    mainline_target: str
    promotion_rule_ids: Tuple[str, ...]
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeFoundationCommitmentLedger:
    stage: FiniteVolumeStage
    public_workflows: Tuple[FiniteVolumeWorkflowContract, ...]
    internal_validation_workflows: Tuple[FiniteVolumeWorkflowContract, ...]
    public_template_assets: Tuple[FiniteVolumeTemplateAsset, ...]
    internal_validation_template_assets: Tuple[FiniteVolumeTemplateAsset, ...]
    public_capability_contracts: Tuple[FiniteVolumeCapabilityContract, ...]
    internal_validation_capability_contracts: Tuple[FiniteVolumeCapabilityContract, ...]
    public_stage_deliverables: Tuple[FiniteVolumeStageDeliverable, ...]
    internal_validation_stage_deliverables: Tuple[FiniteVolumeStageDeliverable, ...]
    public_relationship_contracts: Tuple[FiniteVolumeRelationshipContract, ...]
    internal_validation_relationship_contracts: Tuple[FiniteVolumeRelationshipContract, ...]
    public_external_bridges: Tuple[FiniteVolumeExternalBridge, ...]
    internal_validation_external_bridges: Tuple[FiniteVolumeExternalBridge, ...]
    promotion_paths: Tuple[FiniteVolumeCapabilityPromotionPath, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeSharedFoundationAlignment:
    runtime_error_model: str
    allocator_and_object_pool: str
    array_tensor_sparse_container: str
    numeric_special_core: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeFunctionalityCompletenessThresholds:
    required_public_entrypoints: Tuple[str, ...]
    required_frozen_objects: Tuple[str, ...]
    required_workflows: Tuple[str, ...]
    required_stage_deliverable_categories: Tuple[str, ...]
    required_workspace_route_targets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeNumericalStabilityThresholds:
    global_relative_tolerance: float
    global_absolute_tolerance: float
    scalar_transport_1d_max_balance_error: float
    scalar_transport_1d_max_overshoot: float

    def to_dict(self) -> Dict[str, Any]:
        return {
            "global_relative_tolerance": float(self.global_relative_tolerance),
            "global_absolute_tolerance": float(self.global_absolute_tolerance),
            "transport_thresholds": {
                "scalar_transport_1d": {
                    "max_balance_error": float(
                        self.scalar_transport_1d_max_balance_error
                    ),
                    "max_overshoot": float(self.scalar_transport_1d_max_overshoot),
                }
            },
        }


@dataclass(frozen=True)
class FiniteVolumePerformanceCeilingThresholds:
    result_package_required: bool
    field_cache_package_required: bool
    hardware_evaluation_lanes: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeFoundationFreezeAlignmentThresholds:
    required_object_semantic_ids: Tuple[str, ...]
    required_shared_recovery_point_ids: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeAcceptanceThresholds:
    functionality_completeness: FiniteVolumeFunctionalityCompletenessThresholds
    numerical_stability: FiniteVolumeNumericalStabilityThresholds
    performance_ceiling: FiniteVolumePerformanceCeilingThresholds
    foundation_freeze_alignment: FiniteVolumeFoundationFreezeAlignmentThresholds

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeFoundationReadiness:
    current_stage: FiniteVolumeStage
    promotion_target: FiniteVolumeStage
    public_entrypoint_coverage_ratio: float
    frozen_object_coverage_ratio: float
    object_semantic_coverage_ratio: float
    workflow_coverage_ratio: float
    deliverable_category_coverage_ratio: float
    workspace_route_coverage_ratio: float
    bridge_exit_coverage_ratio: float
    shared_recovery_coverage_ratio: float
    worst_balance_error: float
    worst_overshoot: float
    worst_undershoot: float
    min_throughput_ratio: float
    gate_statuses: Mapping[str, bool]
    blocking_items: Tuple[str, ...]
    promotion_ready: bool
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeWorkspaceEntry:
    entry_id: str
    foundation_packet: FiniteVolumeFoundationPacket
    route_contracts: Tuple[FiniteVolumeWorkspaceRouteContract, ...]
    regression_samples: Tuple[FiniteVolumeRegressionSamplePack, ...]
    integration_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_PHYSICS_FV_OBJECT_VERSION_TAG
    asset_path: str = "unified_desktop_shell_workspace/finite_volume_workspace_entry"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumePerformanceMetric:
    device: str
    kernel_name: str
    metric_id: str
    unit: str
    value: float
    workflow_id: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeFaceUpdateBaseline:
    packet: str
    stage: FiniteVolumeStage
    reference_profile: str
    baseline_metrics: Tuple[FiniteVolumePerformanceMetric, ...]
    runtime_alignment: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    asset_path: str = "performance_profiles/foundation_frozen_face_update_baseline"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeHardwarePromotionCandidate:
    lane: str
    baseline_metric_id: str
    baseline_value: float
    candidate_value: float
    promotion_condition: str
    user_visible_gain_required: bool
    user_workflow: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FiniteVolumeHardwarePromotionEvaluation:
    packet: str
    stage: FiniteVolumeStage
    exit_rule: str
    promotion_candidates: Tuple[FiniteVolumeHardwarePromotionCandidate, ...]
    runtime_alignment: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    asset_path: str = "performance_profiles/hardware_promotion_evaluation"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class _FiniteVolumeWorkflowInput:
    control_volume_id: str
    mesh_asset_id: str
    material_asset_id: str
    equation_name: str
    cell_centers: Tuple[float, ...]
    cell_widths: Tuple[float, ...]
    face_areas: Optional[Tuple[float, ...]]
    initial_field: Tuple[float, ...]
    face_velocity: Tuple[float, ...]
    face_diffusivity: Tuple[float, ...]
    source_term: Tuple[float, ...]
    dt: float
    left_boundary: FiniteVolumeBoundarySpec
    right_boundary: FiniteVolumeBoundarySpec
    expected_minimum: Optional[float]
    expected_maximum: Optional[float]
    max_balance_error: float
    max_overshoot: float


def _boundary_from_asset(data: Mapping[str, Any]) -> FiniteVolumeBoundarySpec:
    return FiniteVolumeBoundarySpec(
        kind=FiniteVolumeBoundaryKind(str(data.get("kind", "dirichlet"))),
        value=float(data.get("value", 0.0)),
    )


def _diagnostic_from_mapping(data: Mapping[str, Any]) -> DiagnosticRecord:
    return DiagnosticRecord(
        code=str(data.get("code", "HALA_PHYSICS_FV_DIAGNOSTIC")),
        severity=DiagnosticSeverity(str(data.get("severity", DiagnosticSeverity.INFO.value))),
        message=str(data.get("message", "")),
        context=dict(data.get("context", {})),
    )


def _diagnostics_from_mapping(values: Sequence[Mapping[str, Any]]) -> Tuple[DiagnosticRecord, ...]:
    return tuple(_diagnostic_from_mapping(item) for item in values)


def _surface_packet_from_mapping(data: Mapping[str, Any]) -> PythonSurfaceBackendPacket:
    return PythonSurfaceBackendPacket(
        surface=str(data.get("surface", "physics_finite_volume")),
        selected_backend=str(data.get("selected_backend", "python")),
        fallback_backend=str(data.get("fallback_backend", "python")),
        native_library_loaded=bool(data.get("native_library_loaded", False)),
        available_backends={
            str(key): bool(value) for key, value in dict(data.get("available_backends", {})).items()
        },
        operations=tuple(str(item) for item in data.get("operations", ())),
        diagnostics=_diagnostics_from_mapping(data.get("diagnostics", ())),
    )


def _find_by_attr(values: Sequence[Any], attribute: str, target: str) -> Optional[Any]:
    for value in values:
        if getattr(value, attribute, None) == target:
            return value
    return None


def _formal_object_from_mapping(data: Mapping[str, Any]) -> FiniteVolumeFormalObject:
    return FiniteVolumeFormalObject(
        object_id=str(data.get("object_id", "")),
        display_name=str(data.get("display_name", "")),
        asset_path=str(data.get("asset_path", "fluid_thermal_result_object_package/control_volume_object")),
        commitment=FiniteVolumeCommitmentLevel(str(data.get("commitment", FiniteVolumeCommitmentLevel.PUBLIC_MAINLINE.value))),
        required_by_workflows=tuple(str(item) for item in data.get("required_by_workflows", ())),
        integration_targets=tuple(str(item) for item in data.get("integration_targets", ())),
        schema_version=int(data.get("schema_version", HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION)),
        version_tag=str(data.get("version_tag", HALA_PHYSICS_FV_OBJECT_VERSION_TAG)),
    )


def _object_semantic_from_mapping(data: Mapping[str, Any]) -> FiniteVolumeObjectSemanticContract:
    return FiniteVolumeObjectSemanticContract(
        object_id=str(data.get("object_id", "")),
        semantic_role=str(data.get("semantic_role", "")),
        version_semantics=str(data.get("version_semantics", HALA_PHYSICS_FV_OBJECT_VERSION_TAG)),
        workflow_bindings=tuple(str(item) for item in data.get("workflow_bindings", ())),
        package_bindings=tuple(str(item) for item in data.get("package_bindings", ())),
        shared_foundation_dependencies=tuple(
            str(item) for item in data.get("shared_foundation_dependencies", ())
        ),
        parameter_fields=tuple(str(item) for item in data.get("parameter_fields", ())),
        interpretation_focus=tuple(str(item) for item in data.get("interpretation_focus", ())),
    )


def _workflow_contract_from_mapping(data: Mapping[str, Any]) -> FiniteVolumeWorkflowContract:
    return FiniteVolumeWorkflowContract(
        workflow_id=str(data.get("workflow_id", "")),
        display_name=str(data.get("display_name", "")),
        required_objects=tuple(str(item) for item in data.get("required_objects", ())),
        outputs=tuple(str(item) for item in data.get("outputs", ())),
        commitment=FiniteVolumeCommitmentLevel(
            str(data.get("commitment", FiniteVolumeCommitmentLevel.PUBLIC_MAINLINE.value))
        ),
    )


def _acceptance_gate_from_mapping(data: Mapping[str, Any]) -> FiniteVolumeAcceptanceGate:
    return FiniteVolumeAcceptanceGate(
        gate_id=str(data.get("gate_id", "")),
        dimension=FiniteVolumeGateDimension(
            str(data.get("dimension", FiniteVolumeGateDimension.FUNCTIONAL_COMPLETENESS.value))
        ),
        metric_id=str(data.get("metric_id", "")),
        comparator=str(data.get("comparator", ">=")),
        threshold=float(data.get("threshold", 0.0)),
        unit=str(data.get("unit", "ratio")),
        evidence_assets=tuple(str(item) for item in data.get("evidence_assets", ())),
    )


def _template_asset_from_mapping(data: Mapping[str, Any]) -> FiniteVolumeTemplateAsset:
    return FiniteVolumeTemplateAsset(
        template_id=str(data.get("template_id", "")),
        scenario=str(data.get("scenario", "")),
        workflow_id=str(data.get("workflow_id", "")),
        asset_path=str(data.get("asset_path", "")),
        commitment=FiniteVolumeCommitmentLevel(
            str(data.get("commitment", FiniteVolumeCommitmentLevel.PUBLIC_MAINLINE.value))
        ),
        reference_profile=str(data.get("reference_profile", "")),
    )


def _stage_deliverable_from_mapping(data: Mapping[str, Any]) -> FiniteVolumeStageDeliverable:
    return FiniteVolumeStageDeliverable(
        deliverable_id=str(data.get("deliverable_id", "")),
        category=str(data.get("category", "")),
        asset_path=str(data.get("asset_path", "")),
        stage=FiniteVolumeStage(str(data.get("stage", FiniteVolumeStage.FOUNDATION_FREEZE.value))),
        commitment=FiniteVolumeCommitmentLevel(
            str(data.get("commitment", FiniteVolumeCommitmentLevel.PUBLIC_MAINLINE.value))
        ),
        audience=tuple(str(item) for item in data.get("audience", ())),
    )


def _external_bridge_from_mapping(data: Mapping[str, Any]) -> FiniteVolumeExternalBridge:
    return FiniteVolumeExternalBridge(
        bridge_id=str(data.get("bridge_id", "")),
        upstream=str(data.get("upstream", "")),
        scope=str(data.get("scope", "")),
        commitment=FiniteVolumeCommitmentLevel(
            str(data.get("commitment", FiniteVolumeCommitmentLevel.INTERNAL_VALIDATION.value))
        ),
        replacement_plan=str(data.get("replacement_plan", "")),
        exit_condition=str(data.get("exit_condition", "")),
    )


def _capability_contract_from_mapping(data: Mapping[str, Any]) -> FiniteVolumeCapabilityContract:
    return FiniteVolumeCapabilityContract(
        capability_id=str(data.get("capability_id", "")),
        display_name=str(data.get("display_name", "")),
        commitment=FiniteVolumeCommitmentLevel(
            str(data.get("commitment", FiniteVolumeCommitmentLevel.PUBLIC_MAINLINE.value))
        ),
        availability_stage=FiniteVolumeStage(
            str(data.get("availability_stage", FiniteVolumeStage.FOUNDATION_FREEZE.value))
        ),
        mainline_target=str(data.get("mainline_target", "")),
        owner_workflows=tuple(str(item) for item in data.get("owner_workflows", ())),
        evidence_assets=tuple(str(item) for item in data.get("evidence_assets", ())),
    )


def _relationship_contract_from_mapping(data: Mapping[str, Any]) -> FiniteVolumeRelationshipContract:
    return FiniteVolumeRelationshipContract(
        relation_id=str(data.get("relation_id", "")),
        counterpart=str(data.get("counterpart", "")),
        relation_kind=str(data.get("relation_kind", "")),
        scope=str(data.get("scope", "")),
        commitment=FiniteVolumeCommitmentLevel(
            str(data.get("commitment", FiniteVolumeCommitmentLevel.PUBLIC_MAINLINE.value))
        ),
        evidence_assets=tuple(str(item) for item in data.get("evidence_assets", ())),
    )


def _shared_recovery_point_from_mapping(data: Mapping[str, Any]) -> FiniteVolumeSharedRecoveryPoint:
    return FiniteVolumeSharedRecoveryPoint(
        recovery_id=str(data.get("recovery_id", "")),
        source_scope=str(data.get("source_scope", "")),
        writeback_target=str(data.get("writeback_target", "")),
        shared_owner=str(data.get("shared_owner", "")),
        freeze_requirement=str(data.get("freeze_requirement", "")),
        trigger_workflows=tuple(str(item) for item in data.get("trigger_workflows", ())),
        evidence_assets=tuple(str(item) for item in data.get("evidence_assets", ())),
    )


def _promotion_rule_from_mapping(data: Mapping[str, Any]) -> FiniteVolumePromotionRule:
    return FiniteVolumePromotionRule(
        rule_id=str(data.get("rule_id", "")),
        from_stage=FiniteVolumeStage(str(data.get("from_stage", FiniteVolumeStage.FOUNDATION_FREEZE.value))),
        to_stage=FiniteVolumeStage(str(data.get("to_stage", FiniteVolumeStage.FIRST_USABLE.value))),
        required_gate_ids=tuple(str(item) for item in data.get("required_gate_ids", ())),
        required_deliverable_ids=tuple(str(item) for item in data.get("required_deliverable_ids", ())),
        required_bridge_ids=tuple(str(item) for item in data.get("required_bridge_ids", ())),
        promoted_capabilities=tuple(str(item) for item in data.get("promoted_capabilities", ())),
        note=str(data.get("note", "")),
    )


def _workspace_route_contract_from_mapping(
    data: Mapping[str, Any],
) -> FiniteVolumeWorkspaceRouteContract:
    return FiniteVolumeWorkspaceRouteContract(
        route_id=str(data.get("route_id", "")),
        target=str(data.get("target", "")),
        required_objects=tuple(str(item) for item in data.get("required_objects", ())),
        workflow_ids=tuple(str(item) for item in data.get("workflow_ids", ())),
        package_kinds=tuple(str(item) for item in data.get("package_kinds", ())),
        workspace_entry=str(data.get("workspace_entry", "")),
        scheduler_entry=str(data.get("scheduler_entry", "")),
        project_entry=str(data.get("project_entry", "")),
        public=bool(data.get("public", True)),
    )


def _acceptance_case_from_mapping(data: Mapping[str, Any]) -> FiniteVolumeAcceptanceCase:
    return FiniteVolumeAcceptanceCase(
        case_id=str(data.get("case_id", "")),
        stage=str(data.get("stage", FiniteVolumeStage.FOUNDATION_FREEZE.value)),
        scenario=str(data.get("scenario", "")),
        model=str(data.get("model", "scalar_transport_1d")),
        cell_centers=_tuple_f64(data.get("cell_centers", ())),
        cell_widths=_tuple_f64(data.get("cell_widths", ())),
        initial_field=_tuple_f64(data.get("initial_field", ())),
        face_velocity=_tuple_f64(data.get("face_velocity", ())),
        face_diffusivity=_tuple_f64(data.get("face_diffusivity", ())),
        source_term=_tuple_f64(data.get("source_term", ())),
        left_boundary=_boundary_from_asset(data.get("left_boundary", {})),
        right_boundary=_boundary_from_asset(data.get("right_boundary", {})),
        dt=float(data.get("dt", 0.0)),
        expected_minimum=float(data.get("expected_minimum", 0.0)),
        expected_maximum=float(data.get("expected_maximum", 0.0)),
        expected_max_balance_error=float(data.get("expected_max_balance_error", 0.0)),
        expected_max_overshoot=float(data.get("expected_max_overshoot", 0.0)),
        workflow_lanes=tuple(str(item) for item in data.get("workflow_lanes", ())),
        public=bool(data.get("public", False)),
    )


def _control_volume_from_mapping(data: Mapping[str, Any]) -> FiniteVolumeControlVolumeObject:
    return FiniteVolumeControlVolumeObject(
        control_volume_id=str(data.get("control_volume_id", "")),
        mesh_asset_id=str(data.get("mesh_asset_id", "")),
        material_asset_id=str(data.get("material_asset_id", "")),
        cell_centers=_tuple_f64(data.get("cell_centers", ())),
        cell_widths=_tuple_f64(data.get("cell_widths", ())),
        cell_volumes=_tuple_f64(data.get("cell_volumes", ())),
        face_areas=_tuple_f64(data.get("face_areas", ())),
        left_boundary=_boundary_from_asset(data.get("left_boundary", {})),
        right_boundary=_boundary_from_asset(data.get("right_boundary", {})),
        integration_targets=tuple(str(item) for item in data.get("integration_targets", ())),
        diagnostics=_diagnostics_from_mapping(data.get("diagnostics", ())),
        schema_version=int(data.get("schema_version", HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION)),
        version_tag=str(data.get("version_tag", HALA_PHYSICS_FV_OBJECT_VERSION_TAG)),
        asset_path=str(
            data.get(
                "asset_path", "fluid_thermal_result_object_package/control_volume_object"
            )
        ),
    )


def _control_volume_object_sample_asset_path(sample_id: str) -> str:
    return f"fluid_thermal_result_object_package/control_volume_object/{sample_id}"


def _flux_table_sample_asset_path(sample_id: str) -> str:
    return f"solver_and_field_cache_package/flux_table/{sample_id}"


def _discretization_record_sample_asset_path(sample_id: str) -> str:
    return f"solver_and_field_cache_package/discretization_record/{sample_id}"


def _interpretation_report_sample_asset_path(sample_id: str) -> str:
    return f"fluid_thermal_result_object_package/interpretation_report/{sample_id}"


def _sample_scoped_result_pack_members(
    sample_id: str,
    control_volume: FiniteVolumeControlVolumeObject,
    interpretation_report: FiniteVolumeInterpretationReport,
) -> Tuple[FiniteVolumeControlVolumeObject, FiniteVolumeInterpretationReport]:
    if not sample_id:
        return control_volume, interpretation_report
    return (
        replace(
            control_volume,
            asset_path=_control_volume_object_sample_asset_path(sample_id),
        ),
        replace(
            interpretation_report,
            asset_path=_interpretation_report_sample_asset_path(sample_id),
        ),
    )


def _sample_scoped_field_cache_pack_members(
    sample_id: str,
    flux_table: FiniteVolumeFluxTable,
    discretization_record: FiniteVolumeDiscretizationRecord,
) -> Tuple[FiniteVolumeFluxTable, FiniteVolumeDiscretizationRecord]:
    if not sample_id:
        return flux_table, discretization_record
    return (
        replace(flux_table, asset_path=_flux_table_sample_asset_path(sample_id)),
        replace(
            discretization_record,
            asset_path=_discretization_record_sample_asset_path(sample_id),
        ),
    )


def _flux_table_from_mapping(data: Mapping[str, Any]) -> FiniteVolumeFluxTable:
    return FiniteVolumeFluxTable(
        control_volume_id=str(data.get("control_volume_id", "")),
        reconstruction_scheme=str(data.get("reconstruction_scheme", "upwind_two_point_flux")),
        face_velocity=_tuple_f64(data.get("face_velocity", ())),
        face_diffusivity=_tuple_f64(data.get("face_diffusivity", ())),
        convective_flux=_tuple_f64(data.get("convective_flux", ())),
        diffusive_flux=_tuple_f64(data.get("diffusive_flux", ())),
        total_flux=_tuple_f64(data.get("total_flux", ())),
        diagnostics=_diagnostics_from_mapping(data.get("diagnostics", ())),
        schema_version=int(data.get("schema_version", HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION)),
        version_tag=str(data.get("version_tag", HALA_PHYSICS_FV_OBJECT_VERSION_TAG)),
        asset_path=str(data.get("asset_path", "solver_and_field_cache_package/flux_table")),
    )


def _discretization_record_from_mapping(
    data: Mapping[str, Any],
) -> FiniteVolumeDiscretizationRecord:
    return FiniteVolumeDiscretizationRecord(
        control_volume_id=str(data.get("control_volume_id", "")),
        equation_name=str(data.get("equation_name", "scalar_transport_1d")),
        convection_scheme=str(data.get("convection_scheme", "upwind")),
        diffusion_scheme=str(data.get("diffusion_scheme", "two_point_flux")),
        time_integration=str(data.get("time_integration", "explicit_euler")),
        pressure_velocity_coupling=str(
            data.get("pressure_velocity_coupling", "segregated_reference")
        ),
        turbulence_model=str(data.get("turbulence_model", "laminar_reference")),
        dt=float(data.get("dt", 0.0)),
        cfl=float(data.get("cfl", 0.0)),
        source_term=_tuple_f64(data.get("source_term", ())),
        old_field=_tuple_f64(data.get("old_field", ())),
        updated_field=_tuple_f64(data.get("updated_field", ())),
        balance_error=float(data.get("balance_error", 0.0)),
        residual_l1=float(data.get("residual_l1", 0.0)),
        diagnostics=_diagnostics_from_mapping(data.get("diagnostics", ())),
        schema_version=int(data.get("schema_version", HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION)),
        version_tag=str(data.get("version_tag", HALA_PHYSICS_FV_OBJECT_VERSION_TAG)),
        asset_path=str(
            data.get("asset_path", "solver_and_field_cache_package/discretization_record")
        ),
    )


def _interpretation_report_from_mapping(
    data: Mapping[str, Any],
) -> FiniteVolumeInterpretationReport:
    return FiniteVolumeInterpretationReport(
        control_volume_id=str(data.get("control_volume_id", "")),
        workflow_lane=str(data.get("workflow_lane", "")),
        summary_metrics={
            str(key): float(value) for key, value in dict(data.get("summary_metrics", {})).items()
        },
        gates={str(key): bool(value) for key, value in dict(data.get("gates", {})).items()},
        diagnostics=_diagnostics_from_mapping(data.get("diagnostics", ())),
        schema_version=int(data.get("schema_version", HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION)),
        version_tag=str(data.get("version_tag", HALA_PHYSICS_FV_OBJECT_VERSION_TAG)),
        asset_path=str(
            data.get(
                "asset_path", "fluid_thermal_result_object_package/interpretation_report"
            )
        ),
    )


def _result_object_pack_from_mapping(data: Mapping[str, Any]) -> FiniteVolumeResultObjectPack:
    sample_id = str(data.get("sample_id", ""))
    control_volume, interpretation_report = _sample_scoped_result_pack_members(
        sample_id,
        _control_volume_from_mapping(data.get("control_volume_object", {})),
        _interpretation_report_from_mapping(data.get("interpretation_report", {})),
    )
    return FiniteVolumeResultObjectPack(
        pack_id=str(data.get("pack_id", "")),
        sample_id=sample_id,
        primary_result_name=str(data.get("primary_result_name", "scalar_field")),
        result_cell_count=int(data.get("result_cell_count", 0)),
        result_preview=_tuple_f64(data.get("result_preview", ())),
        control_volume_object=control_volume,
        interpretation_report=interpretation_report,
        workflow_lanes=tuple(str(item) for item in data.get("workflow_lanes", ())),
        workspace_targets=tuple(str(item) for item in data.get("workspace_targets", ())),
        diagnostics=_diagnostics_from_mapping(data.get("diagnostics", ())),
        schema_version=int(data.get("schema_version", HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION)),
        version_tag=str(data.get("version_tag", HALA_PHYSICS_FV_OBJECT_VERSION_TAG)),
        asset_path=str(
            data.get("asset_path", "fluid_thermal_result_object_package/result_object_pack")
        ),
    )


def _field_cache_pack_from_mapping(data: Mapping[str, Any]) -> FiniteVolumeFieldCachePack:
    sample_id = str(data.get("sample_id", ""))
    flux_table, discretization_record = _sample_scoped_field_cache_pack_members(
        sample_id,
        _flux_table_from_mapping(data.get("flux_table", {})),
        _discretization_record_from_mapping(data.get("discretization_record", {})),
    )
    return FiniteVolumeFieldCachePack(
        pack_id=str(data.get("pack_id", "")),
        sample_id=sample_id,
        equation_name=str(data.get("equation_name", "scalar_transport_1d")),
        hardware_lane=str(data.get("hardware_lane", "python_reference")),
        face_update_count=int(data.get("face_update_count", 0)),
        baseline_face_updates=int(data.get("baseline_face_updates", 0)),
        throughput_ratio=float(data.get("throughput_ratio", 0.0)),
        flux_table=flux_table,
        discretization_record=discretization_record,
        diagnostics=_diagnostics_from_mapping(data.get("diagnostics", ())),
        schema_version=int(data.get("schema_version", HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION)),
        version_tag=str(data.get("version_tag", HALA_PHYSICS_FV_OBJECT_VERSION_TAG)),
        asset_path=str(
            data.get("asset_path", "solver_and_field_cache_package/field_cache_pack")
        ),
    )


def _regression_sample_pack_from_mapping(
    data: Mapping[str, Any],
) -> FiniteVolumeRegressionSamplePack:
    return FiniteVolumeRegressionSamplePack(
        pack_id=str(data.get("pack_id", "")),
        sample_id=str(data.get("sample_id", "")),
        scenario=str(data.get("scenario", "")),
        workflow_id=str(data.get("workflow_id", "")),
        reference_profile=str(data.get("reference_profile", "")),
        public=bool(data.get("public", False)),
        result_object_pack=_result_object_pack_from_mapping(
            data.get("result_object_pack", {})
        ),
        field_cache_pack=_field_cache_pack_from_mapping(data.get("field_cache_pack", {})),
        diagnostics=_diagnostics_from_mapping(data.get("diagnostics", ())),
        schema_version=int(data.get("schema_version", HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION)),
        version_tag=str(data.get("version_tag", HALA_PHYSICS_FV_OBJECT_VERSION_TAG)),
        asset_path=str(
            data.get(
                "asset_path",
                "industrial_case_and_public_regression_package/finite_volume_sample_pack",
            )
        ),
    )


def _shared_foundation_alignment_from_mapping(
    data: Mapping[str, Any],
) -> FiniteVolumeSharedFoundationAlignment:
    return FiniteVolumeSharedFoundationAlignment(
        runtime_error_model=str(data.get("runtime_error_model", "")),
        allocator_and_object_pool=str(data.get("allocator_and_object_pool", "")),
        array_tensor_sparse_container=str(data.get("array_tensor_sparse_container", "")),
        numeric_special_core=str(data.get("numeric_special_core", "")),
    )


def _functionality_completeness_thresholds_from_mapping(
    data: Mapping[str, Any],
) -> FiniteVolumeFunctionalityCompletenessThresholds:
    return FiniteVolumeFunctionalityCompletenessThresholds(
        required_public_entrypoints=tuple(
            str(item) for item in data.get("required_public_entrypoints", ())
        ),
        required_frozen_objects=tuple(
            str(item) for item in data.get("required_frozen_objects", ())
        ),
        required_workflows=tuple(str(item) for item in data.get("required_workflows", ())),
        required_stage_deliverable_categories=tuple(
            str(item) for item in data.get("required_stage_deliverable_categories", ())
        ),
        required_workspace_route_targets=tuple(
            str(item) for item in data.get("required_workspace_route_targets", ())
        ),
    )


def _numerical_stability_thresholds_from_mapping(
    data: Mapping[str, Any],
) -> FiniteVolumeNumericalStabilityThresholds:
    transport_thresholds = dict(data.get("transport_thresholds", {}))
    scalar_transport = dict(transport_thresholds.get("scalar_transport_1d", {}))
    return FiniteVolumeNumericalStabilityThresholds(
        global_relative_tolerance=float(data.get("global_relative_tolerance", 0.0)),
        global_absolute_tolerance=float(data.get("global_absolute_tolerance", 0.0)),
        scalar_transport_1d_max_balance_error=float(
            data.get(
                "scalar_transport_1d_max_balance_error",
                scalar_transport.get("max_balance_error", 0.0),
            )
        ),
        scalar_transport_1d_max_overshoot=float(
            data.get(
                "scalar_transport_1d_max_overshoot",
                scalar_transport.get("max_overshoot", 0.0),
            )
        ),
    )


def _performance_ceiling_thresholds_from_mapping(
    data: Mapping[str, Any],
) -> FiniteVolumePerformanceCeilingThresholds:
    return FiniteVolumePerformanceCeilingThresholds(
        result_package_required=bool(data.get("result_package_required", False)),
        field_cache_package_required=bool(data.get("field_cache_package_required", False)),
        hardware_evaluation_lanes=tuple(
            str(item) for item in data.get("hardware_evaluation_lanes", ())
        ),
    )


def _foundation_freeze_alignment_thresholds_from_mapping(
    data: Mapping[str, Any],
) -> FiniteVolumeFoundationFreezeAlignmentThresholds:
    return FiniteVolumeFoundationFreezeAlignmentThresholds(
        required_object_semantic_ids=tuple(
            str(item) for item in data.get("required_object_semantic_ids", ())
        ),
        required_shared_recovery_point_ids=tuple(
            str(item) for item in data.get("required_shared_recovery_point_ids", ())
        ),
    )


def _acceptance_thresholds_from_mapping(
    data: Mapping[str, Any],
) -> FiniteVolumeAcceptanceThresholds:
    return FiniteVolumeAcceptanceThresholds(
        functionality_completeness=_functionality_completeness_thresholds_from_mapping(
            dict(data.get("functionality_completeness", {}))
        ),
        numerical_stability=_numerical_stability_thresholds_from_mapping(
            dict(data.get("numerical_stability", {}))
        ),
        performance_ceiling=_performance_ceiling_thresholds_from_mapping(
            dict(data.get("performance_ceiling", {}))
        ),
        foundation_freeze_alignment=_foundation_freeze_alignment_thresholds_from_mapping(
            dict(data.get("foundation_freeze_alignment", {}))
        ),
    )


def _bridge_policy_from_mapping(bridge_id: str, policy: Any) -> FiniteVolumeBridgePolicy:
    return FiniteVolumeBridgePolicy(
        bridge_id=_canonical_bridge_policy_id(str(bridge_id)),
        policy=str(policy),
    )


def _canonical_bridge_policy_id(bridge_id: str) -> str:
    return _FV_BRIDGE_POLICY_ALIASES.get(bridge_id, bridge_id)


def _foundation_readiness_from_mapping(
    data: Mapping[str, Any],
) -> FiniteVolumeFoundationReadiness:
    return FiniteVolumeFoundationReadiness(
        current_stage=FiniteVolumeStage(
            str(data.get("current_stage", FiniteVolumeStage.FOUNDATION_FREEZE.value))
        ),
        promotion_target=FiniteVolumeStage(
            str(data.get("promotion_target", FiniteVolumeStage.FIRST_USABLE.value))
        ),
        public_entrypoint_coverage_ratio=float(
            data.get("public_entrypoint_coverage_ratio", 0.0)
        ),
        frozen_object_coverage_ratio=float(data.get("frozen_object_coverage_ratio", 0.0)),
        object_semantic_coverage_ratio=float(
            data.get("object_semantic_coverage_ratio", 0.0)
        ),
        workflow_coverage_ratio=float(data.get("workflow_coverage_ratio", 0.0)),
        deliverable_category_coverage_ratio=float(
            data.get("deliverable_category_coverage_ratio", 0.0)
        ),
        workspace_route_coverage_ratio=float(
            data.get("workspace_route_coverage_ratio", 0.0)
        ),
        bridge_exit_coverage_ratio=float(data.get("bridge_exit_coverage_ratio", 0.0)),
        shared_recovery_coverage_ratio=float(
            data.get("shared_recovery_coverage_ratio", 0.0)
        ),
        worst_balance_error=float(data.get("worst_balance_error", 0.0)),
        worst_overshoot=float(data.get("worst_overshoot", 0.0)),
        worst_undershoot=float(data.get("worst_undershoot", 0.0)),
        min_throughput_ratio=float(data.get("min_throughput_ratio", 0.0)),
        gate_statuses={
            str(key): bool(value) for key, value in dict(data.get("gate_statuses", {})).items()
        },
        blocking_items=tuple(str(item) for item in data.get("blocking_items", ())),
        promotion_ready=bool(data.get("promotion_ready", False)),
        diagnostics=_diagnostics_from_mapping(data.get("diagnostics", ())),
    )


def _foundation_packet_from_mapping(data: Mapping[str, Any]) -> FiniteVolumeFoundationPacket:
    return FiniteVolumeFoundationPacket(
        packet=str(data.get("packet", HALA_PHYSICS_FV_FOUNDATION_PACKET)),
        stage=FiniteVolumeStage(str(data.get("stage", FiniteVolumeStage.FOUNDATION_FREEZE.value))),
        surface_packet=_surface_packet_from_mapping(data.get("surface_packet", {})),
        frozen_objects=tuple(str(item) for item in data.get("frozen_objects", ())),
        public_capabilities=tuple(str(item) for item in data.get("public_capabilities", ())),
        internal_validation_capabilities=tuple(
            str(item) for item in data.get("internal_validation_capabilities", ())
        ),
        capability_contracts=tuple(
            _capability_contract_from_mapping(item)
            for item in data.get("capability_contracts", ())
        ),
        formal_objects=tuple(_formal_object_from_mapping(item) for item in data.get("formal_objects", ())),
        object_semantics=tuple(
            _object_semantic_from_mapping(item) for item in data.get("object_semantics", ())
        ),
        workflows=tuple(
            _workflow_contract_from_mapping(item) for item in data.get("workflows", ())
        ),
        acceptance_gates=tuple(
            _acceptance_gate_from_mapping(item) for item in data.get("acceptance_gates", ())
        ),
        template_assets=tuple(
            _template_asset_from_mapping(item) for item in data.get("template_assets", ())
        ),
        stage_deliverables=tuple(
            _stage_deliverable_from_mapping(item)
            for item in data.get("stage_deliverables", ())
        ),
        external_bridges=tuple(
            _external_bridge_from_mapping(item) for item in data.get("external_bridges", ())
        ),
        relationship_contracts=tuple(
            _relationship_contract_from_mapping(item)
            for item in data.get("relationship_contracts", ())
        ),
        shared_recovery_points=tuple(
            _shared_recovery_point_from_mapping(item)
            for item in data.get("shared_recovery_points", ())
        ),
        promotion_rules=tuple(
            _promotion_rule_from_mapping(item) for item in data.get("promotion_rules", ())
        ),
        runtime_alignment=tuple(str(item) for item in data.get("runtime_alignment", ())),
        integration_targets=tuple(str(item) for item in data.get("integration_targets", ())),
        reference_profiles=tuple(str(item) for item in data.get("reference_profiles", ())),
        shared_foundation_alignment={
            str(key): str(value)
            for key, value in dict(data.get("shared_foundation_alignment", {})).items()
        },
        acceptance_thresholds=dict(data.get("acceptance_thresholds", {})),
        acceptance_cases=tuple(
            _acceptance_case_from_mapping(item) for item in data.get("acceptance_cases", ())
        ),
        asset_paths=tuple(str(item) for item in data.get("asset_paths", ())),
        hardware_evaluation_lanes=tuple(
            str(item) for item in data.get("hardware_evaluation_lanes", ())
        ),
        workspace_entry_id=str(
            data.get("workspace_entry_id", "workspace_entry.control_volume_finite_volume_framework")
        ),
        route_contracts=tuple(
            _workspace_route_contract_from_mapping(item)
            for item in data.get("route_contracts", ())
        ),
        external_bridge_policy={
            _canonical_bridge_policy_id(str(key)): str(value)
            for key, value in dict(data.get("external_bridge_policy", {})).items()
        },
        readiness=_foundation_readiness_from_mapping(data.get("readiness", {})),
        diagnostics=_diagnostics_from_mapping(data.get("diagnostics", ())),
    )


def _workspace_entry_from_mapping(data: Mapping[str, Any]) -> FiniteVolumeWorkspaceEntry:
    return FiniteVolumeWorkspaceEntry(
        entry_id=str(data.get("entry_id", "workspace_entry.control_volume_finite_volume_framework")),
        foundation_packet=_foundation_packet_from_mapping(data.get("foundation_packet", {})),
        route_contracts=tuple(
            _workspace_route_contract_from_mapping(item)
            for item in data.get("route_contracts", ())
        ),
        regression_samples=tuple(
            _regression_sample_pack_from_mapping(item)
            for item in data.get("regression_samples", ())
        ),
        integration_targets=tuple(str(item) for item in data.get("integration_targets", ())),
        diagnostics=_diagnostics_from_mapping(data.get("diagnostics", ())),
        schema_version=int(data.get("schema_version", HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION)),
        version_tag=str(data.get("version_tag", HALA_PHYSICS_FV_OBJECT_VERSION_TAG)),
        asset_path=str(
            data.get("asset_path", "unified_desktop_shell_workspace/finite_volume_workspace_entry")
        ),
    )


def _performance_metric_from_mapping(data: Mapping[str, Any]) -> FiniteVolumePerformanceMetric:
    return FiniteVolumePerformanceMetric(
        device=str(data.get("device", "")),
        kernel_name=str(data.get("kernel_name", "")),
        metric_id=str(data.get("metric_id", "")),
        unit=str(data.get("unit", "")),
        value=float(data.get("value", 0.0)),
        workflow_id=str(data.get("workflow_id", "")),
    )


def _face_update_baseline_from_mapping(
    data: Mapping[str, Any],
) -> FiniteVolumeFaceUpdateBaseline:
    return FiniteVolumeFaceUpdateBaseline(
        packet=str(data.get("packet", "P1-PHYSICS-FV-FACE-UPDATE-BASELINE-001")),
        stage=FiniteVolumeStage(
            str(data.get("stage", FiniteVolumeStage.FOUNDATION_FREEZE.value))
        ),
        reference_profile=str(data.get("reference_profile", "openfoam_capability_threshold")),
        baseline_metrics=tuple(
            _performance_metric_from_mapping(item)
            for item in data.get("baseline_metrics", ())
        ),
        runtime_alignment=tuple(str(item) for item in data.get("runtime_alignment", ())),
        diagnostics=_diagnostics_from_mapping(data.get("diagnostics", ())),
        asset_path=str(
            data.get(
                "asset_path",
                "performance_profiles/foundation_frozen_face_update_baseline",
            )
        ),
    )


def _hardware_promotion_candidate_from_mapping(
    data: Mapping[str, Any],
) -> FiniteVolumeHardwarePromotionCandidate:
    return FiniteVolumeHardwarePromotionCandidate(
        lane=str(data.get("lane", "")),
        baseline_metric_id=str(data.get("baseline_metric_id", "")),
        baseline_value=float(data.get("baseline_value", 0.0)),
        candidate_value=float(data.get("candidate_value", 0.0)),
        promotion_condition=str(data.get("promotion_condition", "")),
        user_visible_gain_required=bool(data.get("user_visible_gain_required", False)),
        user_workflow=str(data.get("user_workflow", "")),
    )


def _hardware_promotion_evaluation_from_mapping(
    data: Mapping[str, Any],
) -> FiniteVolumeHardwarePromotionEvaluation:
    return FiniteVolumeHardwarePromotionEvaluation(
        packet=str(data.get("packet", "P1-PHYSICS-FV-HARDWARE-EVAL-001")),
        stage=FiniteVolumeStage(
            str(data.get("stage", FiniteVolumeStage.FOUNDATION_FREEZE.value))
        ),
        exit_rule=str(data.get("exit_rule", "")),
        promotion_candidates=tuple(
            _hardware_promotion_candidate_from_mapping(item)
            for item in data.get("promotion_candidates", ())
        ),
        runtime_alignment=tuple(str(item) for item in data.get("runtime_alignment", ())),
        diagnostics=_diagnostics_from_mapping(data.get("diagnostics", ())),
        asset_path=str(
            data.get("asset_path", "performance_profiles/hardware_promotion_evaluation")
        ),
    )


def finite_volume_formal_objects() -> Tuple[FiniteVolumeFormalObject, ...]:
    try:
        native_objects = _native_formal_objects()
        if native_objects is not None:
            return native_objects
    except Exception:
        pass
    asset = _foundation_asset()
    integration_targets = tuple(str(item) for item in asset.get("integration_targets", ()))
    return tuple(
        FiniteVolumeFormalObject(
            object_id=str(item["object_id"]),
            display_name=str(item["display_name"]),
            asset_path=str(item["asset_path"]),
            commitment=FiniteVolumeCommitmentLevel(str(item["commitment"])),
            required_by_workflows=tuple(str(name) for name in item.get("required_by_workflows", ())),
            integration_targets=integration_targets,
        )
        for item in asset.get("formal_objects", ())
    )


def _object_semantics_from_asset() -> Tuple[FiniteVolumeObjectSemanticContract, ...]:
    asset = _foundation_asset()
    return tuple(
        FiniteVolumeObjectSemanticContract(
            object_id=str(item["object_id"]),
            semantic_role=str(item["semantic_role"]),
            version_semantics=str(item.get("version_semantics", HALA_PHYSICS_FV_OBJECT_VERSION_TAG)),
            workflow_bindings=tuple(str(name) for name in item.get("workflow_bindings", ())),
            package_bindings=tuple(str(name) for name in item.get("package_bindings", ())),
            shared_foundation_dependencies=tuple(
                str(name) for name in item.get("shared_foundation_dependencies", ())
            ),
            parameter_fields=tuple(str(name) for name in item.get("parameter_fields", ())),
            interpretation_focus=tuple(str(name) for name in item.get("interpretation_focus", ())),
        )
        for item in asset.get("object_semantics", ())
    )


def finite_volume_object_semantics() -> Tuple[FiniteVolumeObjectSemanticContract, ...]:
    try:
        native_semantics = _native_object_semantics()
        if native_semantics is not None:
            return native_semantics
    except Exception:
        pass
    return _object_semantics_from_asset()


def finite_volume_workflow_contracts() -> Tuple[FiniteVolumeWorkflowContract, ...]:
    try:
        native_workflows = _native_workflow_contracts()
        if native_workflows is not None:
            return native_workflows
    except Exception:
        pass
    asset = _foundation_asset()
    return tuple(
        FiniteVolumeWorkflowContract(
            workflow_id=str(item["workflow_id"]),
            display_name=str(item["display_name"]),
            required_objects=tuple(str(name) for name in item.get("required_objects", ())),
            outputs=tuple(str(name) for name in item.get("outputs", ())),
            commitment=FiniteVolumeCommitmentLevel(str(item["commitment"])),
        )
        for item in asset.get("workflow_contracts", ())
    )


def finite_volume_acceptance_gates() -> Tuple[FiniteVolumeAcceptanceGate, ...]:
    try:
        native_gates = _native_acceptance_gates()
        if native_gates is not None:
            return native_gates
    except Exception:
        pass
    asset = _foundation_asset()
    return tuple(
        FiniteVolumeAcceptanceGate(
            gate_id=str(item["gate_id"]),
            dimension=FiniteVolumeGateDimension(str(item["dimension"])),
            metric_id=str(item["metric_id"]),
            comparator=str(item["comparator"]),
            threshold=float(item["threshold"]),
            unit=str(item["unit"]),
            evidence_assets=tuple(str(name) for name in item.get("evidence_assets", ())),
        )
        for item in asset.get("acceptance_gates", ())
    )


def finite_volume_template_assets() -> Tuple[FiniteVolumeTemplateAsset, ...]:
    try:
        native_assets = _native_template_assets()
        if native_assets is not None:
            return native_assets
    except Exception:
        pass
    asset = _foundation_asset()
    return tuple(
        FiniteVolumeTemplateAsset(
            template_id=str(item["template_id"]),
            scenario=str(item["scenario"]),
            workflow_id=str(item["workflow_id"]),
            asset_path=str(item["asset_path"]),
            commitment=FiniteVolumeCommitmentLevel(str(item["commitment"])),
            reference_profile=str(item["reference_profile"]),
        )
        for item in asset.get("template_assets", ())
    )


def finite_volume_stage_deliverables() -> Tuple[FiniteVolumeStageDeliverable, ...]:
    try:
        native_deliverables = _native_stage_deliverables()
        if native_deliverables is not None:
            return native_deliverables
    except Exception:
        pass
    asset = _foundation_asset()
    return tuple(
        FiniteVolumeStageDeliverable(
            deliverable_id=str(item["deliverable_id"]),
            category=str(item["category"]),
            asset_path=str(item["asset_path"]),
            stage=FiniteVolumeStage(str(item["stage"])),
            commitment=FiniteVolumeCommitmentLevel(str(item["commitment"])),
            audience=tuple(str(name) for name in item.get("audience", ())),
        )
        for item in asset.get("stage_deliverables", ())
    )


def finite_volume_external_bridges() -> Tuple[FiniteVolumeExternalBridge, ...]:
    try:
        native_bridges = _native_external_bridges()
        if native_bridges is not None:
            return native_bridges
    except Exception:
        pass
    asset = _foundation_asset()
    return tuple(
        FiniteVolumeExternalBridge(
            bridge_id=str(item["bridge_id"]),
            upstream=str(item["upstream"]),
            scope=str(item["scope"]),
            commitment=FiniteVolumeCommitmentLevel(str(item["commitment"])),
            replacement_plan=str(item["replacement_plan"]),
            exit_condition=str(item["exit_condition"]),
        )
        for item in asset.get("external_bridges", ())
    )


def hala_physics_fv_capability_contracts() -> Tuple[FiniteVolumeCapabilityContract, ...]:
    if _finite_volume_native_bridge_state().source != "generic":
        try:
            native_contracts = _native_capability_contracts()
            if native_contracts is not None:
                return native_contracts
        except Exception:
            pass
    asset = _foundation_packet_asset()
    return tuple(
        FiniteVolumeCapabilityContract(
            capability_id=str(item["capability_id"]),
            display_name=str(item["display_name"]),
            commitment=FiniteVolumeCommitmentLevel(str(item["commitment"])),
            availability_stage=FiniteVolumeStage(str(item["availability_stage"])),
            mainline_target=str(item["mainline_target"]),
            owner_workflows=tuple(str(name) for name in item.get("owner_workflows", ())),
            evidence_assets=tuple(str(name) for name in item.get("evidence_assets", ())),
        )
        for item in asset.get("capability_contracts", ())
    )


def finite_volume_capability_contracts() -> Tuple[FiniteVolumeCapabilityContract, ...]:
    return hala_physics_fv_capability_contracts()


def hala_physics_fv_relationship_contracts() -> Tuple[FiniteVolumeRelationshipContract, ...]:
    try:
        native_relationships = _native_relationship_contracts()
        if native_relationships is not None:
            return native_relationships
    except Exception:
        pass
    asset = _foundation_asset()
    return tuple(
        FiniteVolumeRelationshipContract(
            relation_id=str(item["relation_id"]),
            counterpart=str(item["counterpart"]),
            relation_kind=str(item["relation_kind"]),
            scope=str(item["scope"]),
            commitment=FiniteVolumeCommitmentLevel(str(item["commitment"])),
            evidence_assets=tuple(str(name) for name in item.get("evidence_assets", ())),
        )
        for item in asset.get("relationship_contracts", ())
    )


def finite_volume_relationship_contracts() -> Tuple[FiniteVolumeRelationshipContract, ...]:
    return hala_physics_fv_relationship_contracts()


def _shared_recovery_points_from_asset() -> Tuple[FiniteVolumeSharedRecoveryPoint, ...]:
    asset = _foundation_asset()
    return tuple(
        FiniteVolumeSharedRecoveryPoint(
            recovery_id=str(item["recovery_id"]),
            source_scope=str(item["source_scope"]),
            writeback_target=str(item["writeback_target"]),
            shared_owner=str(item["shared_owner"]),
            freeze_requirement=str(item["freeze_requirement"]),
            trigger_workflows=tuple(str(name) for name in item.get("trigger_workflows", ())),
            evidence_assets=tuple(str(name) for name in item.get("evidence_assets", ())),
        )
        for item in asset.get("shared_recovery_points", ())
    )


def finite_volume_shared_recovery_points() -> Tuple[FiniteVolumeSharedRecoveryPoint, ...]:
    try:
        native_recovery_points = _native_shared_recovery_points()
        if native_recovery_points is not None:
            return native_recovery_points
    except Exception:
        pass
    return _shared_recovery_points_from_asset()


def hala_physics_fv_promotion_rules() -> Tuple[FiniteVolumePromotionRule, ...]:
    if _finite_volume_native_bridge_state().source != "generic":
        try:
            native_rules = _native_promotion_rules()
            if native_rules is not None:
                return native_rules
        except Exception:
            pass
    asset = _foundation_packet_asset()
    return tuple(
        FiniteVolumePromotionRule(
            rule_id=str(item["rule_id"]),
            from_stage=FiniteVolumeStage(str(item["from_stage"])),
            to_stage=FiniteVolumeStage(str(item["to_stage"])),
            required_gate_ids=tuple(str(name) for name in item.get("required_gate_ids", ())),
            required_deliverable_ids=tuple(str(name) for name in item.get("required_deliverable_ids", ())),
            required_bridge_ids=tuple(str(name) for name in item.get("required_bridge_ids", ())),
            promoted_capabilities=tuple(str(name) for name in item.get("promoted_capabilities", ())),
            note=str(item.get("note", "")),
        )
        for item in asset.get("promotion_rules", ())
    )


def finite_volume_promotion_rules() -> Tuple[FiniteVolumePromotionRule, ...]:
    return hala_physics_fv_promotion_rules()


def _records_for_commitment(
    records: Sequence[Any],
    commitment: FiniteVolumeCommitmentLevel,
) -> Tuple[Any, ...]:
    return tuple(record for record in records if record.commitment == commitment)


def _build_capability_promotion_paths(
    capabilities: Sequence[FiniteVolumeCapabilityContract],
    promotion_rules: Sequence[FiniteVolumePromotionRule],
) -> Tuple[FiniteVolumeCapabilityPromotionPath, ...]:
    return tuple(
        FiniteVolumeCapabilityPromotionPath(
            capability_id=capability.capability_id,
            current_commitment=capability.commitment,
            availability_stage=capability.availability_stage,
            mainline_target=capability.mainline_target,
            promotion_rule_ids=tuple(
                rule.rule_id
                for rule in promotion_rules
                if capability.capability_id in rule.promoted_capabilities
            ),
            evidence_assets=capability.evidence_assets,
        )
        for capability in capabilities
    )


def _foundation_commitment_ledger_from_packet(
    foundation_packet: FiniteVolumeFoundationPacket,
) -> FiniteVolumeFoundationCommitmentLedger:
    public_commitment = FiniteVolumeCommitmentLevel.PUBLIC_MAINLINE
    internal_commitment = FiniteVolumeCommitmentLevel.INTERNAL_VALIDATION
    promotion_paths = _build_capability_promotion_paths(
        foundation_packet.capability_contracts,
        foundation_packet.promotion_rules,
    )
    diagnostics = [
        DiagnosticRecord(
            code="HALA_PHYSICS_FV_COMMITMENT_LEDGER_READY",
            severity=DiagnosticSeverity.INFO,
            message="finite-volume foundation commitment ledger separates public mainline contracts from internal validation work",
            context={
                "stage": foundation_packet.stage.value,
                "public_capability_count": len(foundation_packet.public_capabilities),
                "internal_validation_capability_count": len(
                    foundation_packet.internal_validation_capabilities
                ),
            },
        )
    ]
    for path in promotion_paths:
        if (
            path.current_commitment == internal_commitment
            and path.mainline_target != foundation_packet.stage.value
            and not path.promotion_rule_ids
        ):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_PHYSICS_FV_PROMOTION_PATH_UNBOUND",
                    severity=DiagnosticSeverity.WARNING,
                    message="finite-volume internal-validation capability is missing an explicit promotion rule binding",
                    context={
                        "capability_id": path.capability_id,
                        "mainline_target": path.mainline_target,
                    },
                )
            )
    return FiniteVolumeFoundationCommitmentLedger(
        stage=foundation_packet.stage,
        public_workflows=_records_for_commitment(
            foundation_packet.workflows, public_commitment
        ),
        internal_validation_workflows=_records_for_commitment(
            foundation_packet.workflows, internal_commitment
        ),
        public_template_assets=_records_for_commitment(
            foundation_packet.template_assets, public_commitment
        ),
        internal_validation_template_assets=_records_for_commitment(
            foundation_packet.template_assets, internal_commitment
        ),
        public_capability_contracts=_records_for_commitment(
            foundation_packet.capability_contracts, public_commitment
        ),
        internal_validation_capability_contracts=_records_for_commitment(
            foundation_packet.capability_contracts, internal_commitment
        ),
        public_stage_deliverables=_records_for_commitment(
            foundation_packet.stage_deliverables, public_commitment
        ),
        internal_validation_stage_deliverables=_records_for_commitment(
            foundation_packet.stage_deliverables, internal_commitment
        ),
        public_relationship_contracts=_records_for_commitment(
            foundation_packet.relationship_contracts, public_commitment
        ),
        internal_validation_relationship_contracts=_records_for_commitment(
            foundation_packet.relationship_contracts, internal_commitment
        ),
        public_external_bridges=_records_for_commitment(
            foundation_packet.external_bridges, public_commitment
        ),
        internal_validation_external_bridges=_records_for_commitment(
            foundation_packet.external_bridges, internal_commitment
        ),
        promotion_paths=promotion_paths,
        diagnostics=tuple(diagnostics),
    )


def finite_volume_foundation_commitment_ledger() -> FiniteVolumeFoundationCommitmentLedger:
    return _foundation_commitment_ledger_from_packet(
        finite_volume_foundation_packet()
    )


def hala_physics_fv_foundation_commitment_ledger() -> FiniteVolumeFoundationCommitmentLedger:
    return finite_volume_foundation_commitment_ledger()


def finite_volume_commitment_promotion_paths(
) -> Tuple[FiniteVolumeCapabilityPromotionPath, ...]:
    return finite_volume_foundation_commitment_ledger().promotion_paths


def hala_physics_fv_commitment_promotion_paths(
) -> Tuple[FiniteVolumeCapabilityPromotionPath, ...]:
    return finite_volume_commitment_promotion_paths()


def finite_volume_commitment_promotion_path_find(
    capability_id: str,
) -> Optional[FiniteVolumeCapabilityPromotionPath]:
    return _find_by_attr(
        finite_volume_commitment_promotion_paths(),
        "capability_id",
        capability_id,
    )


def hala_physics_fv_commitment_promotion_path_find(
    capability_id: str,
) -> Optional[FiniteVolumeCapabilityPromotionPath]:
    return finite_volume_commitment_promotion_path_find(capability_id)


def finite_volume_commitment_diagnostics() -> Tuple[DiagnosticRecord, ...]:
    return finite_volume_foundation_commitment_ledger().diagnostics


def hala_physics_fv_commitment_diagnostics() -> Tuple[DiagnosticRecord, ...]:
    return finite_volume_commitment_diagnostics()


def finite_volume_commitment_diagnostic_find(
    code: str,
    *,
    capability_id: Optional[str] = None,
) -> Optional[DiagnosticRecord]:
    if not code:
        return None
    for diagnostic in finite_volume_commitment_diagnostics():
        if diagnostic.code != code:
            continue
        if capability_id is None:
            return diagnostic
        if str(diagnostic.context.get("capability_id", "")) == capability_id:
            return diagnostic
    return None


def hala_physics_fv_commitment_diagnostic_find(
    code: str,
    *,
    capability_id: Optional[str] = None,
) -> Optional[DiagnosticRecord]:
    return finite_volume_commitment_diagnostic_find(
        code,
        capability_id=capability_id,
    )


def hala_physics_fv_workspace_route_contracts() -> Tuple[FiniteVolumeWorkspaceRouteContract, ...]:
    try:
        native_routes = _native_workspace_route_contracts()
        if native_routes is not None:
            return native_routes
    except Exception:
        pass
    asset = _foundation_packet_asset()
    return tuple(
        FiniteVolumeWorkspaceRouteContract(
            route_id=str(item["route_id"]),
            target=str(item["target"]),
            required_objects=tuple(str(name) for name in item.get("required_objects", ())),
            workflow_ids=tuple(str(name) for name in item.get("workflow_ids", ())),
            package_kinds=tuple(str(name) for name in item.get("package_kinds", ())),
            workspace_entry=str(item.get("workspace_entry", "hala.workspace.physics.fv")),
            scheduler_entry=str(item.get("scheduler_entry", "hala.scheduler.physics.fv")),
            project_entry=str(item.get("project_entry", "hala.project.physics.fv")),
            public=bool(item.get("public", True)),
        )
        for item in asset.get("route_contracts", ())
    )


def finite_volume_workspace_route_contracts() -> Tuple[FiniteVolumeWorkspaceRouteContract, ...]:
    return hala_physics_fv_workspace_route_contracts()


def finite_volume_acceptance_suite(case_id: Optional[str] = None) -> Tuple[FiniteVolumeAcceptanceCase, ...]:
    try:
        native_cases = _native_acceptance_suite()
        if native_cases is not None:
            if case_id is None:
                return native_cases
            return tuple(case for case in native_cases if case.case_id == case_id)
    except Exception:
        pass
    asset = _foundation_packet_asset()
    cases = []
    for item in asset.get("acceptance_cases", ()):
        case = FiniteVolumeAcceptanceCase(
            case_id=str(item["case_id"]),
            stage=str(item["stage"]),
            scenario=str(item["scenario"]),
            model=str(item["model"]),
            cell_centers=tuple(float(value) for value in item["cell_centers"]),
            cell_widths=tuple(float(value) for value in item["cell_widths"]),
            initial_field=tuple(float(value) for value in item["initial_field"]),
            face_velocity=tuple(float(value) for value in item["face_velocity"]),
            face_diffusivity=tuple(float(value) for value in item["face_diffusivity"]),
            source_term=tuple(float(value) for value in item["source_term"]),
            left_boundary=_boundary_from_asset(item["left_boundary"]),
            right_boundary=_boundary_from_asset(item["right_boundary"]),
            dt=float(item["dt"]),
            expected_minimum=float(item["expected_minimum"]),
            expected_maximum=float(item["expected_maximum"]),
            expected_max_balance_error=float(item["expected_max_balance_error"]),
            expected_max_overshoot=float(item["expected_max_overshoot"]),
            workflow_lanes=tuple(str(name) for name in item.get("workflow_lanes", ())),
            public=bool(item.get("public", True)),
        )
        if case_id is None or case.case_id == case_id:
            cases.append(case)
    return tuple(cases)


def hala_physics_fv_acceptance_suite(case_id: Optional[str] = None) -> Tuple[FiniteVolumeAcceptanceCase, ...]:
    return finite_volume_acceptance_suite(case_id)


def _build_control_volume_diagnostics(
    centers: np.ndarray,
    widths: np.ndarray,
    *,
    control_volume_id: str,
) -> Tuple[DiagnosticRecord, ...]:
    diagnostics = []
    if np.any(widths <= 0.0):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_PHYSICS_FV_NONPOSITIVE_WIDTH",
                severity=DiagnosticSeverity.WARNING,
                message="control-volume widths must stay positive",
                context={"control_volume_id": control_volume_id},
            )
        )
    if np.any(np.diff(centers) <= 0.0):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_PHYSICS_FV_CENTER_ORDER_WARNING",
                severity=DiagnosticSeverity.WARNING,
                message="control-volume centers are not strictly increasing",
                context={"control_volume_id": control_volume_id},
            )
        )
    return tuple(diagnostics)


def _build_control_volume_object(
    centers: Sequence[float],
    widths: Sequence[float],
    *,
    face_areas: Sequence[float],
    left_boundary: FiniteVolumeBoundarySpec,
    right_boundary: FiniteVolumeBoundarySpec,
    control_volume_id: str,
    mesh_asset_id: str,
    material_asset_id: str,
) -> FiniteVolumeControlVolumeObject:
    centers_array = _coerce_1d(centers, "cell_centers")
    widths_array = _coerce_1d(widths, "cell_widths")
    areas_array = _coerce_1d(face_areas, "face_areas")
    volumes = widths_array * 0.5 * (areas_array[:-1] + areas_array[1:])
    diagnostics = _build_control_volume_diagnostics(
        centers_array,
        widths_array,
        control_volume_id=control_volume_id,
    )
    asset_path = (
        _control_volume_object_sample_asset_path(control_volume_id)
        if control_volume_id
        else FiniteVolumeControlVolumeObject.asset_path
    )
    return FiniteVolumeControlVolumeObject(
        control_volume_id=control_volume_id,
        mesh_asset_id=mesh_asset_id,
        material_asset_id=material_asset_id,
        cell_centers=_tuple_f64(centers_array),
        cell_widths=_tuple_f64(widths_array),
        cell_volumes=_tuple_f64(volumes),
        face_areas=_tuple_f64(areas_array),
        left_boundary=left_boundary,
        right_boundary=right_boundary,
        integration_targets=tuple(
            str(item) for item in _foundation_asset().get("integration_targets", ())
        ),
        diagnostics=diagnostics,
        asset_path=asset_path,
    )


def _build_flux_table_object(
    control_volume_id: str,
    *,
    reconstruction_scheme: str,
    face_velocity: Sequence[float],
    face_diffusivity: Sequence[float],
    convective_flux: Sequence[float],
    diffusive_flux: Sequence[float],
    total_flux: Sequence[float],
) -> FiniteVolumeFluxTable:
    asset_path = (
        _flux_table_sample_asset_path(control_volume_id)
        if control_volume_id
        else FiniteVolumeFluxTable.asset_path
    )
    return FiniteVolumeFluxTable(
        control_volume_id=control_volume_id,
        reconstruction_scheme=reconstruction_scheme,
        face_velocity=_tuple_f64(face_velocity),
        face_diffusivity=_tuple_f64(face_diffusivity),
        convective_flux=_tuple_f64(convective_flux),
        diffusive_flux=_tuple_f64(diffusive_flux),
        total_flux=_tuple_f64(total_flux),
        diagnostics=(),
        asset_path=asset_path,
    )


def _build_discretization_diagnostics(
    *,
    cfl: float,
    balance_error: float,
) -> Tuple[DiagnosticRecord, ...]:
    diagnostics = []
    if cfl > 1.0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_PHYSICS_FV_CFL_WARNING",
                severity=DiagnosticSeverity.WARNING,
                message="explicit finite-volume update exceeds the frozen CFL guidance",
                context={"cfl": cfl},
            )
        )
    if balance_error > 0.05:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_PHYSICS_FV_BALANCE_WARNING",
                severity=DiagnosticSeverity.WARNING,
                message="finite-volume balance error exceeds the foundation threshold",
                context={"balance_error": balance_error},
            )
        )
    return tuple(diagnostics)


def _build_discretization_record_object(
    control_volume_id: str,
    *,
    equation_name: str,
    convection_scheme: str,
    diffusion_scheme: str,
    time_integration: str,
    pressure_velocity_coupling: str,
    turbulence_model: str,
    dt: float,
    cfl: float,
    source_term: Sequence[float],
    old_field: Sequence[float],
    updated_field: Sequence[float],
    balance_error: float,
    residual_l1: float,
) -> FiniteVolumeDiscretizationRecord:
    asset_path = (
        _discretization_record_sample_asset_path(control_volume_id)
        if control_volume_id
        else FiniteVolumeDiscretizationRecord.asset_path
    )
    return FiniteVolumeDiscretizationRecord(
        control_volume_id=control_volume_id,
        equation_name=equation_name,
        convection_scheme=convection_scheme,
        diffusion_scheme=diffusion_scheme,
        time_integration=time_integration,
        pressure_velocity_coupling=pressure_velocity_coupling,
        turbulence_model=turbulence_model,
        dt=float(dt),
        cfl=float(cfl),
        source_term=_tuple_f64(source_term),
        old_field=_tuple_f64(old_field),
        updated_field=_tuple_f64(updated_field),
        balance_error=float(balance_error),
        residual_l1=float(residual_l1),
        diagnostics=_build_discretization_diagnostics(
            cfl=float(cfl),
            balance_error=float(balance_error),
        ),
        asset_path=asset_path,
    )


def _build_interpretation_report_object(
    control_volume_id: str,
    *,
    workflow_lane: str,
    minimum: float,
    maximum: float,
    balance_error: float,
    overshoot: float,
    undershoot: float,
    residual_l1: float,
    cfl: float,
    throughput_ratio: float,
    functionality_ok: bool,
    stability_ok: bool,
    performance_ok: bool,
) -> FiniteVolumeInterpretationReport:
    diagnostics = []
    if functionality_ok:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_PHYSICS_FV_FUNCTIONAL_GATE_PASS",
                severity=DiagnosticSeverity.INFO,
                message="formal finite-volume objects cover the required workflow lane",
                context={"workflow_lane": workflow_lane},
            )
        )
    if not stability_ok:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_PHYSICS_FV_STABILITY_GATE_FAIL",
                severity=DiagnosticSeverity.WARNING,
                message="finite-volume boundedness or balance thresholds were exceeded",
                context={
                    "balance_error": float(balance_error),
                    "overshoot": float(overshoot),
                    "undershoot": float(undershoot),
                },
            )
        )
    if performance_ok:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_PHYSICS_FV_PERFORMANCE_GATE_PASS",
                severity=DiagnosticSeverity.INFO,
                message="finite-volume face updates satisfy the frozen baseline ratio",
                context={"throughput_ratio": float(throughput_ratio)},
            )
        )
    asset_path = (
        _interpretation_report_sample_asset_path(control_volume_id)
        if control_volume_id
        else FiniteVolumeInterpretationReport.asset_path
    )

    return FiniteVolumeInterpretationReport(
        control_volume_id=control_volume_id,
        workflow_lane=workflow_lane,
        summary_metrics={
            "min_field": float(minimum),
            "max_field": float(maximum),
            "balance_error": float(balance_error),
            "overshoot": float(overshoot),
            "undershoot": float(undershoot),
            "residual_l1": float(residual_l1),
            "cfl": float(cfl),
            "throughput_ratio": float(throughput_ratio),
        },
        gates={
            "functional_completeness": bool(functionality_ok),
            "numerical_stability": bool(stability_ok),
            "performance_ceiling": bool(performance_ok),
        },
        diagnostics=tuple(diagnostics),
        asset_path=asset_path,
    )


def _build_interpretation_report_from_thresholds(
    control_volume: FiniteVolumeControlVolumeObject,
    flux: FiniteVolumeFluxTable,
    discretization: FiniteVolumeDiscretizationRecord,
    *,
    workflow_lane: str,
    expected_minimum: Optional[float],
    expected_maximum: Optional[float],
    max_balance_error: float,
    max_overshoot: float,
    baseline_face_updates: Optional[float],
) -> FiniteVolumeInterpretationReport:
    updated = np.asarray(discretization.updated_field, dtype=np.float64)
    face_count = float(len(flux.total_flux))
    baseline = (
        face_count
        if baseline_face_updates is None
        else max(float(baseline_face_updates), 1.0)
    )
    minimum = float(np.min(updated))
    maximum = float(np.max(updated))
    overshoot = (
        0.0
        if expected_maximum is None
        else max(0.0, maximum - float(expected_maximum))
    )
    undershoot = (
        0.0
        if expected_minimum is None
        else max(0.0, float(expected_minimum) - minimum)
    )
    throughput_ratio = face_count / baseline
    functionality_ok = len(control_volume.cell_centers) > 0 and len(flux.total_flux) == len(
        control_volume.cell_centers
    ) + 1
    stability_ok = (
        discretization.balance_error <= max_balance_error
        and overshoot <= max_overshoot
        and undershoot <= max_overshoot
    )
    performance_ok = throughput_ratio >= 1.0
    return _build_interpretation_report_object(
        control_volume.control_volume_id,
        workflow_lane=workflow_lane,
        minimum=minimum,
        maximum=maximum,
        balance_error=float(discretization.balance_error),
        overshoot=float(overshoot),
        undershoot=float(undershoot),
        residual_l1=float(discretization.residual_l1),
        cfl=float(discretization.cfl),
        throughput_ratio=float(throughput_ratio),
        functionality_ok=functionality_ok,
        stability_ok=stability_ok,
        performance_ok=performance_ok,
    )


def _reference_control_volume_object(
    cell_centers: Sequence[float],
    cell_widths: Sequence[float],
    *,
    face_areas: Optional[Sequence[float]] = None,
    left_boundary: FiniteVolumeBoundarySpec | str = FiniteVolumeBoundarySpec(
        FiniteVolumeBoundaryKind.DIRICHLET,
        0.0,
    ),
    right_boundary: FiniteVolumeBoundarySpec | str = FiniteVolumeBoundarySpec(
        FiniteVolumeBoundaryKind.DIRICHLET,
        0.0,
    ),
    left_value: float = 0.0,
    right_value: float = 0.0,
    control_volume_id: str = "control_volume",
    mesh_asset_id: str = "mesh_asset",
    material_asset_id: str = "material_asset",
) -> FiniteVolumeControlVolumeObject:
    centers = _coerce_1d(cell_centers, "cell_centers")
    widths = _coerce_1d(cell_widths, "cell_widths")
    if centers.size != widths.size:
        raise ValueError("cell_centers and cell_widths must have the same length")
    areas = _face_areas(face_areas, int(widths.size))
    left_spec = _coerce_boundary_spec(left_boundary, fallback_value=left_value)
    right_spec = _coerce_boundary_spec(right_boundary, fallback_value=right_value)
    return _build_control_volume_object(
        centers,
        widths,
        face_areas=areas,
        left_boundary=left_spec,
        right_boundary=right_spec,
        control_volume_id=control_volume_id,
        mesh_asset_id=mesh_asset_id,
        material_asset_id=material_asset_id,
    )


def _reference_flux_table(
    control_volume: FiniteVolumeControlVolumeObject,
    field: Sequence[float],
    *,
    face_velocity: Sequence[float],
    face_diffusivity: Sequence[float],
    reconstruction_scheme: str = "upwind_two_point_flux",
) -> FiniteVolumeFluxTable:
    phi = _coerce_1d(field, "field")
    velocities = _coerce_1d(face_velocity, "face_velocity")
    diffusivity = _coerce_1d(face_diffusivity, "face_diffusivity")
    widths = np.asarray(control_volume.cell_widths, dtype=np.float64)
    areas = np.asarray(control_volume.face_areas, dtype=np.float64)
    if phi.size != widths.size:
        raise ValueError("field length must equal control-volume cell count")
    if velocities.size != phi.size + 1 or diffusivity.size != phi.size + 1:
        raise ValueError(
            "face_velocity and face_diffusivity must have cell_count + 1 entries"
        )

    convective = np.zeros_like(velocities)
    diffusive = np.zeros_like(velocities)
    total = np.zeros_like(velocities)

    left_dx = 0.5 * widths[0]
    left_value = _boundary_face_value(
        control_volume.left_boundary,
        float(phi[0]),
        float(left_dx),
    )
    left_gradient = (phi[0] - left_value) / left_dx if left_dx > 0.0 else 0.0
    convective[0] = (
        velocities[0] * areas[0] * (left_value if velocities[0] >= 0.0 else phi[0])
    )
    diffusive[0] = -diffusivity[0] * areas[0] * left_gradient
    total[0] = convective[0] + diffusive[0]

    for face_index in range(1, phi.size):
        dx = 0.5 * (widths[face_index - 1] + widths[face_index])
        left_state = phi[face_index - 1]
        right_state = phi[face_index]
        upwind = left_state if velocities[face_index] >= 0.0 else right_state
        gradient = (right_state - left_state) / dx if dx > 0.0 else 0.0
        convective[face_index] = velocities[face_index] * areas[face_index] * upwind
        diffusive[face_index] = -diffusivity[face_index] * areas[face_index] * gradient
        total[face_index] = convective[face_index] + diffusive[face_index]

    right_dx = 0.5 * widths[-1]
    right_value = _boundary_face_value(
        control_volume.right_boundary,
        float(phi[-1]),
        float(right_dx),
    )
    right_gradient = (right_value - phi[-1]) / right_dx if right_dx > 0.0 else 0.0
    convective[-1] = (
        velocities[-1]
        * areas[-1]
        * (phi[-1] if velocities[-1] >= 0.0 else right_value)
    )
    diffusive[-1] = -diffusivity[-1] * areas[-1] * right_gradient
    total[-1] = convective[-1] + diffusive[-1]

    return _build_flux_table_object(
        control_volume.control_volume_id,
        reconstruction_scheme=reconstruction_scheme,
        face_velocity=velocities,
        face_diffusivity=diffusivity,
        convective_flux=convective,
        diffusive_flux=diffusive,
        total_flux=total,
    )


def _reference_discretization_record(
    control_volume: FiniteVolumeControlVolumeObject,
    flux: FiniteVolumeFluxTable,
    field: Sequence[float],
    *,
    dt: float,
    source_term: Optional[Sequence[float]] = None,
    equation_name: str = "scalar_transport_1d",
    convection_scheme: str = "upwind",
    diffusion_scheme: str = "two_point_flux",
    time_integration: str = "explicit_euler",
    pressure_velocity_coupling: str = "segregated_reference",
    turbulence_model: str = "laminar_reference",
) -> FiniteVolumeDiscretizationRecord:
    phi_old = _coerce_1d(field, "field")
    volumes = _coerce_1d(control_volume.cell_volumes, "cell_volumes")
    total_flux = _coerce_1d(flux.total_flux, "total_flux")
    if source_term is None:
        source = np.zeros_like(phi_old)
    else:
        source = _coerce_1d(source_term, "source_term")
        if source.size != phi_old.size:
            raise ValueError("source_term length must equal control-volume cell count")

    phi_new = np.zeros_like(phi_old)
    for index in range(phi_old.size):
        phi_new[index] = (
            phi_old[index]
            - dt * (total_flux[index + 1] - total_flux[index]) / volumes[index]
            + dt * source[index]
        )

    old_mass = float(np.dot(phi_old, volumes))
    new_mass = float(np.dot(phi_new, volumes))
    source_mass = float(np.dot(source, volumes) * dt)
    expected_mass = old_mass - dt * (total_flux[-1] - total_flux[0]) + source_mass
    balance_error = abs(new_mass - expected_mass) / max(1.0, abs(expected_mass))
    residual_l1 = float(np.mean(np.abs(phi_new - phi_old)))
    cfl = float(
        abs(dt)
        * np.max(np.abs(np.asarray(flux.face_velocity)))
        / max(np.min(np.asarray(control_volume.cell_widths)), 1e-12)
    )
    return _build_discretization_record_object(
        control_volume.control_volume_id,
        equation_name=equation_name,
        convection_scheme=convection_scheme,
        diffusion_scheme=diffusion_scheme,
        time_integration=time_integration,
        pressure_velocity_coupling=pressure_velocity_coupling,
        turbulence_model=turbulence_model,
        dt=float(dt),
        cfl=float(cfl),
        source_term=source,
        old_field=phi_old,
        updated_field=phi_new,
        balance_error=float(balance_error),
        residual_l1=float(residual_l1),
    )


def _native_control_volume_object(
    cell_centers: Sequence[float],
    cell_widths: Sequence[float],
    *,
    face_areas: Sequence[float],
    left_boundary: FiniteVolumeBoundarySpec,
    right_boundary: FiniteVolumeBoundarySpec,
    control_volume_id: str,
    mesh_asset_id: str,
    material_asset_id: str,
) -> FiniteVolumeControlVolumeObject:
    library = _finite_volume_native_dispatch_library()
    if library is None:
        raise RuntimeError("finite-volume native dispatch is unavailable")
    if not all(
        _finite_volume_native_label_fits(label)
        for label in (control_volume_id, mesh_asset_id, material_asset_id)
    ):
        raise ValueError("finite-volume native dispatch labels exceed the ABI limit")

    centers_array, centers_ptr = _finite_volume_native_array_arg(cell_centers)
    widths_array, widths_ptr = _finite_volume_native_array_arg(cell_widths)
    areas_array = np.ascontiguousarray(face_areas, dtype=np.float64)
    native = _CFiniteVolumeControlVolume()
    status = library.hala_physics_fv_control_volume_init(
        _ct.byref(native),
        control_volume_id.encode("utf-8"),
        mesh_asset_id.encode("utf-8"),
        material_asset_id.encode("utf-8"),
        centers_ptr,
        widths_ptr,
        int(centers_array.size),
        _finite_volume_native_boundary_spec(left_boundary),
        _finite_volume_native_boundary_spec(right_boundary),
    )
    if int(status) != HALA_OK:
        raise RuntimeError(
            f"native finite-volume control-volume construction failed with status {int(status)}"
        )

    try:
        if bool(native.face_areas):
            np.ctypeslib.as_array(native.face_areas, shape=(areas_array.size,))[:] = areas_array
        if bool(native.cell_volumes):
            np.ctypeslib.as_array(native.cell_volumes, shape=(widths_array.size,))[:] = (
                widths_array * 0.5 * (areas_array[:-1] + areas_array[1:])
            )
        return _build_control_volume_object(
            _finite_volume_native_array_copy(native.cell_centers, int(native.cell_count)),
            _finite_volume_native_array_copy(native.cell_widths, int(native.cell_count)),
            face_areas=_finite_volume_native_array_copy(native.face_areas, int(native.face_count)),
            left_boundary=left_boundary,
            right_boundary=right_boundary,
            control_volume_id=control_volume_id,
            mesh_asset_id=mesh_asset_id,
            material_asset_id=material_asset_id,
        )
    finally:
        library.hala_physics_fv_control_volume_reset(_ct.byref(native))


def _native_flux_table(
    control_volume: FiniteVolumeControlVolumeObject,
    field: Sequence[float],
    *,
    face_velocity: Sequence[float],
    face_diffusivity: Sequence[float],
    reconstruction_scheme: str,
) -> FiniteVolumeFluxTable:
    library = _finite_volume_native_dispatch_library()
    if library is None:
        raise RuntimeError("finite-volume native dispatch is unavailable")
    if not all(
        _finite_volume_native_label_fits(label)
        for label in (
            control_volume.control_volume_id,
            control_volume.mesh_asset_id,
            control_volume.material_asset_id,
        )
    ):
        raise ValueError("finite-volume native dispatch labels exceed the ABI limit")
    native_cv_struct = _CFiniteVolumeControlVolume()
    field_array, field_ptr = _finite_volume_native_array_arg(field)
    velocity_array, velocity_ptr = _finite_volume_native_array_arg(face_velocity)
    diffusivity_array, diffusivity_ptr = _finite_volume_native_array_arg(face_diffusivity)
    centers_array, centers_ptr = _finite_volume_native_array_arg(control_volume.cell_centers)
    widths_array, widths_ptr = _finite_volume_native_array_arg(control_volume.cell_widths)
    control_face_areas = np.ascontiguousarray(control_volume.face_areas, dtype=np.float64)
    control_volumes = np.ascontiguousarray(control_volume.cell_volumes, dtype=np.float64)
    flux_table = _CFiniteVolumeFluxTable()
    status = HALA_OK
    try:
        status = library.hala_physics_fv_control_volume_init(
            _ct.byref(native_cv_struct),
            control_volume.control_volume_id.encode("utf-8"),
            control_volume.mesh_asset_id.encode("utf-8"),
            control_volume.material_asset_id.encode("utf-8"),
            centers_ptr,
            widths_ptr,
            int(centers_array.size),
            _finite_volume_native_boundary_spec(control_volume.left_boundary),
            _finite_volume_native_boundary_spec(control_volume.right_boundary),
        )
        if int(status) != HALA_OK:
            raise RuntimeError(
                f"native finite-volume control-volume reconstruction failed with status {int(status)}"
            )
        if bool(native_cv_struct.face_areas):
            np.ctypeslib.as_array(
                native_cv_struct.face_areas,
                shape=(control_face_areas.size,),
            )[:] = control_face_areas
        if bool(native_cv_struct.cell_volumes):
            np.ctypeslib.as_array(
                native_cv_struct.cell_volumes,
                shape=(control_volumes.size,),
            )[:] = control_volumes

        status = library.hala_physics_fv_flux_table_build(
            _ct.byref(flux_table),
            _ct.byref(native_cv_struct),
            field_ptr,
            velocity_ptr,
            diffusivity_ptr,
        )
        if int(status) != HALA_OK:
            raise RuntimeError(
                f"native finite-volume flux build failed with status {int(status)}"
            )
        return _build_flux_table_object(
            control_volume.control_volume_id,
            reconstruction_scheme=reconstruction_scheme,
            face_velocity=velocity_array,
            face_diffusivity=diffusivity_array,
            convective_flux=_finite_volume_native_array_copy(
                flux_table.convective_flux,
                int(flux_table.face_count),
            ),
            diffusive_flux=_finite_volume_native_array_copy(
                flux_table.diffusive_flux,
                int(flux_table.face_count),
            ),
            total_flux=_finite_volume_native_array_copy(
                flux_table.total_flux,
                int(flux_table.face_count),
            ),
        )
    finally:
        library.hala_physics_fv_flux_table_reset(_ct.byref(flux_table))
        library.hala_physics_fv_control_volume_reset(_ct.byref(native_cv_struct))


def _native_discretization_record(
    control_volume: FiniteVolumeControlVolumeObject,
    flux: FiniteVolumeFluxTable,
    field: Sequence[float],
    *,
    dt: float,
    source_term: Optional[Sequence[float]],
    equation_name: str,
    convection_scheme: str,
    diffusion_scheme: str,
    time_integration: str,
    pressure_velocity_coupling: str,
    turbulence_model: str,
) -> FiniteVolumeDiscretizationRecord:
    library = _finite_volume_native_dispatch_library()
    if library is None:
        raise RuntimeError("finite-volume native dispatch is unavailable")
    if not all(
        _finite_volume_native_label_fits(label)
        for label in (
            control_volume.control_volume_id,
            control_volume.mesh_asset_id,
            control_volume.material_asset_id,
        )
    ):
        raise ValueError("finite-volume native dispatch labels exceed the ABI limit")
    native_cv_struct = _CFiniteVolumeControlVolume()
    native_flux_struct = _CFiniteVolumeFluxTable()
    native_record = _CFiniteVolumeDiscretizationRecord()
    field_array, field_ptr = _finite_volume_native_array_arg(field)
    source_ptr = None
    if source_term is None:
        source_array = np.zeros_like(field_array)
    else:
        source_array, source_ptr = _finite_volume_native_array_arg(source_term)
    centers_array, centers_ptr = _finite_volume_native_array_arg(control_volume.cell_centers)
    widths_array, widths_ptr = _finite_volume_native_array_arg(control_volume.cell_widths)
    velocity_array, velocity_ptr = _finite_volume_native_array_arg(flux.face_velocity)
    diffusivity_array, diffusivity_ptr = _finite_volume_native_array_arg(flux.face_diffusivity)
    control_face_areas = np.ascontiguousarray(control_volume.face_areas, dtype=np.float64)
    control_volumes = np.ascontiguousarray(control_volume.cell_volumes, dtype=np.float64)
    status = library.hala_physics_fv_control_volume_init(
        _ct.byref(native_cv_struct),
        control_volume.control_volume_id.encode("utf-8"),
        control_volume.mesh_asset_id.encode("utf-8"),
        control_volume.material_asset_id.encode("utf-8"),
        centers_ptr,
        widths_ptr,
        int(centers_array.size),
        _finite_volume_native_boundary_spec(control_volume.left_boundary),
        _finite_volume_native_boundary_spec(control_volume.right_boundary),
    )
    if int(status) != HALA_OK:
        raise RuntimeError(
            f"native finite-volume control-volume reconstruction failed with status {int(status)}"
        )
    try:
        if bool(native_cv_struct.face_areas):
            np.ctypeslib.as_array(
                native_cv_struct.face_areas,
                shape=(control_face_areas.size,),
            )[:] = control_face_areas
        if bool(native_cv_struct.cell_volumes):
            np.ctypeslib.as_array(
                native_cv_struct.cell_volumes,
                shape=(control_volumes.size,),
            )[:] = control_volumes

        status = library.hala_physics_fv_flux_table_build(
            _ct.byref(native_flux_struct),
            _ct.byref(native_cv_struct),
            field_ptr,
            velocity_ptr,
            diffusivity_ptr,
        )
        if int(status) != HALA_OK:
            raise RuntimeError(f"native finite-volume flux build failed with status {int(status)}")

        status = library.hala_physics_fv_discretization_record_build(
            _ct.byref(native_record),
            _ct.byref(native_cv_struct),
            _ct.byref(native_flux_struct),
            field_ptr,
            source_ptr,
            float(dt),
        )
        if int(status) != HALA_OK:
            raise RuntimeError(
                f"native finite-volume discretization build failed with status {int(status)}"
            )

        return _build_discretization_record_object(
            control_volume.control_volume_id,
            equation_name=equation_name,
            convection_scheme=convection_scheme,
            diffusion_scheme=diffusion_scheme,
            time_integration=time_integration,
            pressure_velocity_coupling=pressure_velocity_coupling,
            turbulence_model=turbulence_model,
            dt=float(dt),
            cfl=float(native_record.cfl),
            source_term=source_array,
            old_field=field_array,
            updated_field=_finite_volume_native_array_copy(
                native_record.updated_field,
                int(native_record.cell_count),
            ),
            balance_error=float(native_record.balance_error),
            residual_l1=float(native_record.residual_l1),
        )
    finally:
        library.hala_physics_fv_discretization_record_reset(_ct.byref(native_record))
        library.hala_physics_fv_flux_table_reset(_ct.byref(native_flux_struct))
        library.hala_physics_fv_control_volume_reset(_ct.byref(native_cv_struct))


def _native_interpretation_report(
    control_volume: FiniteVolumeControlVolumeObject,
    flux: FiniteVolumeFluxTable,
    discretization: FiniteVolumeDiscretizationRecord,
    *,
    workflow_lane: str,
    expected_minimum: Optional[float],
    expected_maximum: Optional[float],
    max_balance_error: float,
    max_overshoot: float,
    baseline_face_updates: Optional[float],
) -> FiniteVolumeInterpretationReport:
    library = _finite_volume_native_dispatch_library()
    if library is None:
        raise RuntimeError("finite-volume native dispatch is unavailable")
    if not _finite_volume_native_label_fits(workflow_lane) or not all(
        _finite_volume_native_label_fits(label)
        for label in (
            control_volume.control_volume_id,
            control_volume.mesh_asset_id,
            control_volume.material_asset_id,
        )
    ):
        raise ValueError("finite-volume native workflow lane exceeds the ABI limit")

    native_cv_struct = _CFiniteVolumeControlVolume()
    native_flux_struct = _CFiniteVolumeFluxTable()
    native_record = _CFiniteVolumeDiscretizationRecord()
    native_report = _CFiniteVolumeInterpretationReport()
    centers_array, centers_ptr = _finite_volume_native_array_arg(control_volume.cell_centers)
    widths_array, widths_ptr = _finite_volume_native_array_arg(control_volume.cell_widths)
    field_array, field_ptr = _finite_volume_native_array_arg(discretization.old_field)
    velocity_array, velocity_ptr = _finite_volume_native_array_arg(flux.face_velocity)
    diffusivity_array, diffusivity_ptr = _finite_volume_native_array_arg(flux.face_diffusivity)
    source_array, source_ptr = _finite_volume_native_array_arg(discretization.source_term)
    control_face_areas = np.ascontiguousarray(control_volume.face_areas, dtype=np.float64)
    control_volumes = np.ascontiguousarray(control_volume.cell_volumes, dtype=np.float64)
    status = library.hala_physics_fv_control_volume_init(
        _ct.byref(native_cv_struct),
        control_volume.control_volume_id.encode("utf-8"),
        control_volume.mesh_asset_id.encode("utf-8"),
        control_volume.material_asset_id.encode("utf-8"),
        centers_ptr,
        widths_ptr,
        int(centers_array.size),
        _finite_volume_native_boundary_spec(control_volume.left_boundary),
        _finite_volume_native_boundary_spec(control_volume.right_boundary),
    )
    if int(status) != HALA_OK:
        raise RuntimeError(
            f"native finite-volume control-volume reconstruction failed with status {int(status)}"
        )
    try:
        if bool(native_cv_struct.face_areas):
            np.ctypeslib.as_array(
                native_cv_struct.face_areas,
                shape=(control_face_areas.size,),
            )[:] = control_face_areas
        if bool(native_cv_struct.cell_volumes):
            np.ctypeslib.as_array(
                native_cv_struct.cell_volumes,
                shape=(control_volumes.size,),
            )[:] = control_volumes

        status = library.hala_physics_fv_flux_table_build(
            _ct.byref(native_flux_struct),
            _ct.byref(native_cv_struct),
            field_ptr,
            velocity_ptr,
            diffusivity_ptr,
        )
        if int(status) != HALA_OK:
            raise RuntimeError(f"native finite-volume flux build failed with status {int(status)}")

        status = library.hala_physics_fv_discretization_record_build(
            _ct.byref(native_record),
            _ct.byref(native_cv_struct),
            _ct.byref(native_flux_struct),
            field_ptr,
            source_ptr,
            float(discretization.dt),
        )
        if int(status) != HALA_OK:
            raise RuntimeError(
                f"native finite-volume discretization build failed with status {int(status)}"
            )

        baseline = (
            float(len(flux.total_flux))
            if baseline_face_updates is None
            else max(float(baseline_face_updates), 1.0)
        )
        native_expected_minimum = (
            float(np.min(np.asarray(discretization.updated_field, dtype=np.float64)))
            if expected_minimum is None
            else float(expected_minimum)
        )
        native_expected_maximum = (
            float(np.max(np.asarray(discretization.updated_field, dtype=np.float64)))
            if expected_maximum is None
            else float(expected_maximum)
        )
        status = library.hala_physics_fv_interpretation_report_build(
            _ct.byref(native_report),
            _ct.byref(native_cv_struct),
            _ct.byref(native_flux_struct),
            _ct.byref(native_record),
            workflow_lane.encode("utf-8"),
            native_expected_minimum,
            native_expected_maximum,
            float(max_balance_error),
            float(max_overshoot),
            float(baseline),
        )
        if int(status) != HALA_OK:
            raise RuntimeError(
                f"native finite-volume interpretation build failed with status {int(status)}"
            )

        return _build_interpretation_report_object(
            control_volume.control_volume_id,
            workflow_lane=workflow_lane,
            minimum=float(native_report.min_field),
            maximum=float(native_report.max_field),
            balance_error=float(native_report.balance_error),
            overshoot=float(native_report.overshoot),
            undershoot=float(native_report.undershoot),
            residual_l1=float(discretization.residual_l1),
            cfl=float(discretization.cfl),
            throughput_ratio=float(native_report.throughput_ratio),
            functionality_ok=bool(native_report.functional_completeness),
            stability_ok=bool(native_report.numerical_stability),
            performance_ok=bool(native_report.performance_ceiling),
        )
    finally:
        library.hala_physics_fv_discretization_record_reset(_ct.byref(native_record))
        library.hala_physics_fv_flux_table_reset(_ct.byref(native_flux_struct))
        library.hala_physics_fv_control_volume_reset(_ct.byref(native_cv_struct))


def _native_run_acceptance_case(
    case: FiniteVolumeAcceptanceCase,
) -> Tuple[
    FiniteVolumeControlVolumeObject,
    FiniteVolumeFluxTable,
    FiniteVolumeDiscretizationRecord,
    FiniteVolumeInterpretationReport,
]:
    control_volume = _native_control_volume_object(
        case.cell_centers,
        case.cell_widths,
        face_areas=np.ones(len(case.cell_centers) + 1, dtype=np.float64),
        left_boundary=case.left_boundary,
        right_boundary=case.right_boundary,
        control_volume_id=case.case_id,
        mesh_asset_id=case.case_id,
        material_asset_id=case.model,
    )
    flux = _native_flux_table(
        control_volume,
        case.initial_field,
        face_velocity=case.face_velocity,
        face_diffusivity=case.face_diffusivity,
        reconstruction_scheme="upwind_two_point_flux",
    )
    discretization = _native_discretization_record(
        control_volume,
        flux,
        case.initial_field,
        dt=case.dt,
        source_term=case.source_term,
        equation_name=case.model,
        convection_scheme="upwind",
        diffusion_scheme="two_point_flux",
        time_integration="explicit_euler",
        pressure_velocity_coupling="segregated_reference",
        turbulence_model="laminar_reference",
    )
    try:
        report = _native_acceptance_report(
            case,
            residual_l1=float(discretization.residual_l1),
            cfl=float(discretization.cfl),
        )
    except Exception:
        report = _native_interpretation_report(
            control_volume,
            flux,
            discretization,
            workflow_lane=(
                case.workflow_lanes[0]
                if case.workflow_lanes
                else "solver_strategy_and_turbulence_configuration"
            ),
            expected_minimum=case.expected_minimum,
            expected_maximum=case.expected_maximum,
            max_balance_error=case.expected_max_balance_error,
            max_overshoot=case.expected_max_overshoot,
            baseline_face_updates=float(len(case.face_velocity)),
        )
    return control_volume, flux, discretization, report


def _native_acceptance_report(
    case: FiniteVolumeAcceptanceCase,
    *,
    residual_l1: float,
    cfl: float,
) -> FiniteVolumeInterpretationReport:
    library = _finite_volume_native_acceptance_library()
    if library is None:
        raise RuntimeError("finite-volume native acceptance dispatch is unavailable")

    native_report = _CFiniteVolumeInterpretationReport()
    if hasattr(library, "hala_physics_fv_run_acceptance_case_by_id"):
        status = library.hala_physics_fv_run_acceptance_case_by_id(
            case.case_id.encode("utf-8"),
            _ct.byref(native_report),
        )
    else:
        case_index = next(
            (
                index
                for index, candidate in enumerate(finite_volume_acceptance_suite())
                if candidate.case_id == case.case_id
            ),
            None,
        )
        if case_index is None:
            raise KeyError(f"unknown finite-volume acceptance case: {case.case_id}")
        status = library.hala_physics_fv_run_acceptance_case(
            int(case_index),
            _ct.byref(native_report),
        )
    if int(status) != HALA_OK:
        raise RuntimeError(
            f"native finite-volume acceptance run failed with status {int(status)}"
        )

    return _finite_volume_native_interpretation_from_struct(
        native_report,
        residual_l1=residual_l1,
        cfl=cfl,
    )


def control_volume_object(
    cell_centers: Sequence[float],
    cell_widths: Sequence[float],
    *,
    face_areas: Optional[Sequence[float]] = None,
    left_boundary: FiniteVolumeBoundarySpec | str = FiniteVolumeBoundarySpec(FiniteVolumeBoundaryKind.DIRICHLET, 0.0),
    right_boundary: FiniteVolumeBoundarySpec | str = FiniteVolumeBoundarySpec(FiniteVolumeBoundaryKind.DIRICHLET, 0.0),
    left_value: float = 0.0,
    right_value: float = 0.0,
    control_volume_id: str = "control_volume",
    mesh_asset_id: str = "mesh_asset",
    material_asset_id: str = "material_asset",
) -> FiniteVolumeControlVolumeObject:
    centers = _coerce_1d(cell_centers, "cell_centers")
    widths = _coerce_1d(cell_widths, "cell_widths")
    if centers.size != widths.size:
        raise ValueError("cell_centers and cell_widths must have the same length")
    areas = _face_areas(face_areas, int(widths.size))
    left_spec = _coerce_boundary_spec(left_boundary, fallback_value=left_value)
    right_spec = _coerce_boundary_spec(right_boundary, fallback_value=right_value)
    if _finite_volume_native_dispatch_library() is not None:
        try:
            return _native_control_volume_object(
                centers,
                widths,
                face_areas=areas,
                left_boundary=left_spec,
                right_boundary=right_spec,
                control_volume_id=control_volume_id,
                mesh_asset_id=mesh_asset_id,
                material_asset_id=material_asset_id,
            )
        except Exception:
            pass
    return _build_control_volume_object(
        centers,
        widths,
        face_areas=areas,
        left_boundary=left_spec,
        right_boundary=right_spec,
        control_volume_id=control_volume_id,
        mesh_asset_id=mesh_asset_id,
        material_asset_id=material_asset_id,
    )


def hala_physics_fv_control_volume_object(
    cell_centers: Sequence[float],
    cell_widths: Sequence[float],
    *,
    face_areas: Optional[Sequence[float]] = None,
    left_boundary: FiniteVolumeBoundarySpec | str = FiniteVolumeBoundarySpec(FiniteVolumeBoundaryKind.DIRICHLET, 0.0),
    right_boundary: FiniteVolumeBoundarySpec | str = FiniteVolumeBoundarySpec(FiniteVolumeBoundaryKind.DIRICHLET, 0.0),
    left_value: float = 0.0,
    right_value: float = 0.0,
    control_volume_id: str = "control_volume",
    mesh_asset_id: str = "mesh_asset",
    material_asset_id: str = "material_asset",
) -> FiniteVolumeControlVolumeObject:
    return control_volume_object(
        cell_centers,
        cell_widths,
        face_areas=face_areas,
        left_boundary=left_boundary,
        right_boundary=right_boundary,
        left_value=left_value,
        right_value=right_value,
        control_volume_id=control_volume_id,
        mesh_asset_id=mesh_asset_id,
        material_asset_id=material_asset_id,
    )


def flux_table(
    control_volume: FiniteVolumeControlVolumeObject,
    field: Sequence[float],
    *,
    face_velocity: Sequence[float],
    face_diffusivity: Sequence[float],
    reconstruction_scheme: str = "upwind_two_point_flux",
) -> FiniteVolumeFluxTable:
    phi = _coerce_1d(field, "field")
    velocities = _coerce_1d(face_velocity, "face_velocity")
    diffusivity = _coerce_1d(face_diffusivity, "face_diffusivity")
    widths = np.asarray(control_volume.cell_widths, dtype=np.float64)
    areas = np.asarray(control_volume.face_areas, dtype=np.float64)
    if phi.size != widths.size:
        raise ValueError("field length must equal control-volume cell count")
    if velocities.size != phi.size + 1 or diffusivity.size != phi.size + 1:
        raise ValueError("face_velocity and face_diffusivity must have cell_count + 1 entries")
    if _finite_volume_native_dispatch_library() is not None:
        try:
            return _native_flux_table(
                control_volume,
                phi,
                face_velocity=velocities,
                face_diffusivity=diffusivity,
                reconstruction_scheme=reconstruction_scheme,
            )
        except Exception:
            pass

    convective = np.zeros_like(velocities)
    diffusive = np.zeros_like(velocities)
    total = np.zeros_like(velocities)

    left_dx = 0.5 * widths[0]
    left_value = _boundary_face_value(control_volume.left_boundary, float(phi[0]), float(left_dx))
    left_gradient = (phi[0] - left_value) / left_dx if left_dx > 0.0 else 0.0
    convective[0] = velocities[0] * areas[0] * (left_value if velocities[0] >= 0.0 else phi[0])
    diffusive[0] = -diffusivity[0] * areas[0] * left_gradient
    total[0] = convective[0] + diffusive[0]

    for face_index in range(1, phi.size):
        dx = 0.5 * (widths[face_index - 1] + widths[face_index])
        left_state = phi[face_index - 1]
        right_state = phi[face_index]
        upwind = left_state if velocities[face_index] >= 0.0 else right_state
        gradient = (right_state - left_state) / dx if dx > 0.0 else 0.0
        convective[face_index] = velocities[face_index] * areas[face_index] * upwind
        diffusive[face_index] = -diffusivity[face_index] * areas[face_index] * gradient
        total[face_index] = convective[face_index] + diffusive[face_index]

    right_dx = 0.5 * widths[-1]
    right_value = _boundary_face_value(control_volume.right_boundary, float(phi[-1]), float(right_dx))
    right_gradient = (right_value - phi[-1]) / right_dx if right_dx > 0.0 else 0.0
    convective[-1] = velocities[-1] * areas[-1] * (phi[-1] if velocities[-1] >= 0.0 else right_value)
    diffusive[-1] = -diffusivity[-1] * areas[-1] * right_gradient
    total[-1] = convective[-1] + diffusive[-1]

    return _build_flux_table_object(
        control_volume.control_volume_id,
        reconstruction_scheme=reconstruction_scheme,
        face_velocity=velocities,
        face_diffusivity=diffusivity,
        convective_flux=convective,
        diffusive_flux=diffusive,
        total_flux=total,
    )


def hala_physics_fv_flux_table(
    control_volume: FiniteVolumeControlVolumeObject,
    field: Sequence[float],
    *,
    face_velocity: Sequence[float],
    face_diffusivity: Sequence[float],
    reconstruction_scheme: str = "upwind_two_point_flux",
) -> FiniteVolumeFluxTable:
    return flux_table(
        control_volume,
        field,
        face_velocity=face_velocity,
        face_diffusivity=face_diffusivity,
        reconstruction_scheme=reconstruction_scheme,
    )


def discretization_record(
    control_volume: FiniteVolumeControlVolumeObject,
    flux: FiniteVolumeFluxTable,
    field: Sequence[float],
    *,
    dt: float,
    source_term: Optional[Sequence[float]] = None,
    equation_name: str = "scalar_transport_1d",
    convection_scheme: str = "upwind",
    diffusion_scheme: str = "two_point_flux",
    time_integration: str = "explicit_euler",
    pressure_velocity_coupling: str = "segregated_reference",
    turbulence_model: str = "laminar_reference",
) -> FiniteVolumeDiscretizationRecord:
    phi_old = _coerce_1d(field, "field")
    volumes = _coerce_1d(control_volume.cell_volumes, "cell_volumes")
    total_flux = _coerce_1d(flux.total_flux, "total_flux")
    if source_term is None:
        source = np.zeros_like(phi_old)
    else:
        source = _coerce_1d(source_term, "source_term")
        if source.size != phi_old.size:
            raise ValueError("source_term length must equal control-volume cell count")
    if _finite_volume_native_dispatch_library() is not None:
        try:
            return _native_discretization_record(
                control_volume,
                flux,
                phi_old,
                dt=dt,
                source_term=source,
                equation_name=equation_name,
                convection_scheme=convection_scheme,
                diffusion_scheme=diffusion_scheme,
                time_integration=time_integration,
                pressure_velocity_coupling=pressure_velocity_coupling,
                turbulence_model=turbulence_model,
            )
        except Exception:
            pass

    phi_new = np.zeros_like(phi_old)
    for index in range(phi_old.size):
        phi_new[index] = phi_old[index] - dt * (total_flux[index + 1] - total_flux[index]) / volumes[index] + dt * source[index]

    old_mass = float(np.dot(phi_old, volumes))
    new_mass = float(np.dot(phi_new, volumes))
    source_mass = float(np.dot(source, volumes) * dt)
    expected_mass = old_mass - dt * (total_flux[-1] - total_flux[0]) + source_mass
    balance_error = abs(new_mass - expected_mass) / max(1.0, abs(expected_mass))
    residual_l1 = float(np.mean(np.abs(phi_new - phi_old)))
    cfl = float(abs(dt) * np.max(np.abs(np.asarray(flux.face_velocity))) / max(np.min(np.asarray(control_volume.cell_widths)), 1e-12))
    return _build_discretization_record_object(
        control_volume.control_volume_id,
        equation_name=equation_name,
        convection_scheme=convection_scheme,
        diffusion_scheme=diffusion_scheme,
        time_integration=time_integration,
        pressure_velocity_coupling=pressure_velocity_coupling,
        turbulence_model=turbulence_model,
        dt=float(dt),
        cfl=cfl,
        source_term=source,
        old_field=phi_old,
        updated_field=phi_new,
        balance_error=float(balance_error),
        residual_l1=float(residual_l1),
    )


def hala_physics_fv_discretization_record(
    control_volume: FiniteVolumeControlVolumeObject,
    flux: FiniteVolumeFluxTable,
    field: Sequence[float],
    *,
    dt: float,
    source_term: Optional[Sequence[float]] = None,
    equation_name: str = "scalar_transport_1d",
    convection_scheme: str = "upwind",
    diffusion_scheme: str = "two_point_flux",
    time_integration: str = "explicit_euler",
    pressure_velocity_coupling: str = "segregated_reference",
    turbulence_model: str = "laminar_reference",
) -> FiniteVolumeDiscretizationRecord:
    return discretization_record(
        control_volume,
        flux,
        field,
        dt=dt,
        source_term=source_term,
        equation_name=equation_name,
        convection_scheme=convection_scheme,
        diffusion_scheme=diffusion_scheme,
        time_integration=time_integration,
        pressure_velocity_coupling=pressure_velocity_coupling,
        turbulence_model=turbulence_model,
    )


def interpretation_report(
    control_volume: FiniteVolumeControlVolumeObject,
    flux: FiniteVolumeFluxTable,
    discretization: FiniteVolumeDiscretizationRecord,
    *,
    workflow_lane: str,
    expected_minimum: Optional[float] = None,
    expected_maximum: Optional[float] = None,
    max_balance_error: float = 0.05,
    max_overshoot: float = 1e-6,
    baseline_face_updates: Optional[float] = None,
) -> FiniteVolumeInterpretationReport:
    if _finite_volume_native_dispatch_library() is not None:
        try:
            return _native_interpretation_report(
                control_volume,
                flux,
                discretization,
                workflow_lane=workflow_lane,
                expected_minimum=expected_minimum,
                expected_maximum=expected_maximum,
                max_balance_error=max_balance_error,
                max_overshoot=max_overshoot,
                baseline_face_updates=baseline_face_updates,
            )
        except Exception:
            pass
    return _build_interpretation_report_from_thresholds(
        control_volume,
        flux,
        discretization,
        workflow_lane=workflow_lane,
        expected_minimum=expected_minimum,
        expected_maximum=expected_maximum,
        max_balance_error=max_balance_error,
        max_overshoot=max_overshoot,
        baseline_face_updates=baseline_face_updates,
    )


def hala_physics_fv_interpretation_report(
    control_volume: FiniteVolumeControlVolumeObject,
    flux: FiniteVolumeFluxTable,
    discretization: FiniteVolumeDiscretizationRecord,
    *,
    workflow_lane: str,
    expected_minimum: Optional[float] = None,
    expected_maximum: Optional[float] = None,
    max_balance_error: float = 0.05,
    max_overshoot: float = 1e-6,
    baseline_face_updates: Optional[float] = None,
) -> FiniteVolumeInterpretationReport:
    return interpretation_report(
        control_volume,
        flux,
        discretization,
        workflow_lane=workflow_lane,
        expected_minimum=expected_minimum,
        expected_maximum=expected_maximum,
        max_balance_error=max_balance_error,
        max_overshoot=max_overshoot,
        baseline_face_updates=baseline_face_updates,
    )


def run_finite_volume_acceptance_case(
    case: FiniteVolumeAcceptanceCase | str,
) -> Tuple[FiniteVolumeControlVolumeObject, FiniteVolumeFluxTable, FiniteVolumeDiscretizationRecord, FiniteVolumeInterpretationReport]:
    resolved_case = case
    if isinstance(case, str):
        matches = finite_volume_acceptance_suite(case)
        if not matches:
            raise KeyError(f"unknown finite-volume acceptance case: {case}")
        resolved_case = matches[0]
    if _finite_volume_native_dispatch_library() is not None:
        try:
            return _native_run_acceptance_case(resolved_case)
        except Exception:
            pass

    return _run_finite_volume_acceptance_case_reference(resolved_case)


def _run_finite_volume_acceptance_case_reference(
    resolved_case: FiniteVolumeAcceptanceCase,
) -> Tuple[
    FiniteVolumeControlVolumeObject,
    FiniteVolumeFluxTable,
    FiniteVolumeDiscretizationRecord,
    FiniteVolumeInterpretationReport,
]:
    control_volume = _reference_control_volume_object(
        resolved_case.cell_centers,
        resolved_case.cell_widths,
        left_boundary=resolved_case.left_boundary,
        right_boundary=resolved_case.right_boundary,
        control_volume_id=resolved_case.case_id,
        mesh_asset_id=resolved_case.case_id,
        material_asset_id=resolved_case.model,
    )
    flux = _reference_flux_table(
        control_volume,
        resolved_case.initial_field,
        face_velocity=resolved_case.face_velocity,
        face_diffusivity=resolved_case.face_diffusivity,
    )
    discretization = _reference_discretization_record(
        control_volume,
        flux,
        resolved_case.initial_field,
        dt=resolved_case.dt,
        source_term=resolved_case.source_term,
        equation_name=resolved_case.model,
    )
    report = _build_interpretation_report_from_thresholds(
        control_volume,
        flux,
        discretization,
        workflow_lane=resolved_case.workflow_lanes[0] if resolved_case.workflow_lanes else "solver_strategy_and_turbulence_configuration",
        expected_minimum=resolved_case.expected_minimum,
        expected_maximum=resolved_case.expected_maximum,
        max_balance_error=resolved_case.expected_max_balance_error,
        max_overshoot=resolved_case.expected_max_overshoot,
        baseline_face_updates=float(len(resolved_case.face_velocity)),
    )
    return control_volume, flux, discretization, report


def hala_physics_fv_run_acceptance_case(
    case: FiniteVolumeAcceptanceCase | str,
) -> Tuple[FiniteVolumeControlVolumeObject, FiniteVolumeFluxTable, FiniteVolumeDiscretizationRecord, FiniteVolumeInterpretationReport]:
    return run_finite_volume_acceptance_case(case)


def _finite_volume_acceptance_case_from_value(
    case: Optional[FiniteVolumeAcceptanceCase | str],
) -> Optional[FiniteVolumeAcceptanceCase]:
    if case is None:
        return None
    if isinstance(case, FiniteVolumeAcceptanceCase):
        return case
    matches = finite_volume_acceptance_suite(case)
    if not matches:
        raise KeyError(f"unknown finite-volume acceptance case: {case}")
    return matches[0]


def _resolve_finite_volume_workflow_input(
    case: Optional[FiniteVolumeAcceptanceCase | str] = None,
    *,
    cell_centers: Optional[Sequence[float]] = None,
    cell_widths: Optional[Sequence[float]] = None,
    face_areas: Optional[Sequence[float]] = None,
    initial_field: Optional[Sequence[float]] = None,
    face_velocity: Optional[Sequence[float]] = None,
    face_diffusivity: Optional[Sequence[float]] = None,
    source_term: Optional[Sequence[float]] = None,
    dt: Optional[float] = None,
    left_boundary: FiniteVolumeBoundarySpec | str | None = None,
    right_boundary: FiniteVolumeBoundarySpec | str | None = None,
    left_value: float = 0.0,
    right_value: float = 0.0,
    control_volume_id: Optional[str] = None,
    mesh_asset_id: Optional[str] = None,
    material_asset_id: Optional[str] = None,
    equation_name: Optional[str] = None,
    expected_minimum: Optional[float] = None,
    expected_maximum: Optional[float] = None,
    max_balance_error: Optional[float] = None,
    max_overshoot: Optional[float] = None,
) -> _FiniteVolumeWorkflowInput:
    resolved_case = _finite_volume_acceptance_case_from_value(case)

    resolved_centers = (
        cell_centers if cell_centers is not None else (
            resolved_case.cell_centers if resolved_case is not None else None
        )
    )
    resolved_widths = (
        cell_widths if cell_widths is not None else (
            resolved_case.cell_widths if resolved_case is not None else None
        )
    )
    resolved_field = (
        initial_field if initial_field is not None else (
            resolved_case.initial_field if resolved_case is not None else None
        )
    )
    resolved_face_velocity = (
        face_velocity if face_velocity is not None else (
            resolved_case.face_velocity if resolved_case is not None else None
        )
    )
    resolved_face_diffusivity = (
        face_diffusivity if face_diffusivity is not None else (
            resolved_case.face_diffusivity if resolved_case is not None else None
        )
    )
    resolved_dt = float(dt) if dt is not None else (
        float(resolved_case.dt) if resolved_case is not None else None
    )

    missing = []
    if resolved_centers is None:
        missing.append("cell_centers")
    if resolved_widths is None:
        missing.append("cell_widths")
    if resolved_field is None:
        missing.append("initial_field")
    if resolved_face_velocity is None:
        missing.append("face_velocity")
    if resolved_face_diffusivity is None:
        missing.append("face_diffusivity")
    if resolved_dt is None:
        missing.append("dt")
    if missing:
        raise ValueError(
            "finite-volume workflow execution requires "
            + ", ".join(missing)
            + " when no frozen acceptance case supplies them"
        )

    centers_array = _coerce_1d(resolved_centers, "cell_centers")
    widths_array = _coerce_1d(resolved_widths, "cell_widths")
    if centers_array.size != widths_array.size:
        raise ValueError("cell_centers and cell_widths must have the same length")

    field_array = _coerce_1d(resolved_field, "initial_field")
    if field_array.size != centers_array.size:
        raise ValueError("initial_field length must equal control-volume cell count")

    area_values = None
    if face_areas is not None:
        area_values = _tuple_f64(_face_areas(face_areas, int(widths_array.size)))

    velocity_array = _coerce_1d(resolved_face_velocity, "face_velocity")
    diffusivity_array = _coerce_1d(resolved_face_diffusivity, "face_diffusivity")
    if velocity_array.size != centers_array.size + 1:
        raise ValueError("face_velocity length must equal control-volume cell count + 1")
    if diffusivity_array.size != centers_array.size + 1:
        raise ValueError("face_diffusivity length must equal control-volume cell count + 1")

    if source_term is not None:
        source_array = _coerce_1d(source_term, "source_term")
    elif resolved_case is not None:
        source_array = _coerce_1d(resolved_case.source_term, "source_term")
    else:
        source_array = np.zeros_like(field_array)
    if source_array.size != field_array.size:
        raise ValueError("source_term length must equal control-volume cell count")

    default_left_boundary = (
        resolved_case.left_boundary
        if resolved_case is not None
        else FiniteVolumeBoundarySpec(FiniteVolumeBoundaryKind.DIRICHLET, 0.0)
    )
    default_right_boundary = (
        resolved_case.right_boundary
        if resolved_case is not None
        else FiniteVolumeBoundarySpec(FiniteVolumeBoundaryKind.DIRICHLET, 0.0)
    )
    left_spec = (
        default_left_boundary
        if left_boundary is None
        else _coerce_boundary_spec(left_boundary, fallback_value=left_value)
    )
    right_spec = (
        default_right_boundary
        if right_boundary is None
        else _coerce_boundary_spec(right_boundary, fallback_value=right_value)
    )

    resolved_control_volume_id = (
        str(control_volume_id)
        if control_volume_id is not None
        else (
            resolved_case.case_id
            if resolved_case is not None
            else "control_volume"
        )
    )
    resolved_mesh_asset_id = (
        str(mesh_asset_id)
        if mesh_asset_id is not None
        else (
            resolved_case.case_id
            if resolved_case is not None
            else resolved_control_volume_id
        )
    )
    resolved_material_asset_id = (
        str(material_asset_id)
        if material_asset_id is not None
        else (
            resolved_case.model
            if resolved_case is not None
            else "scalar_transport_1d"
        )
    )
    resolved_equation_name = (
        str(equation_name)
        if equation_name is not None
        else resolved_material_asset_id
    )
    resolved_expected_minimum = (
        float(expected_minimum)
        if expected_minimum is not None
        else (
            float(resolved_case.expected_minimum)
            if resolved_case is not None
            else None
        )
    )
    resolved_expected_maximum = (
        float(expected_maximum)
        if expected_maximum is not None
        else (
            float(resolved_case.expected_maximum)
            if resolved_case is not None
            else None
        )
    )
    resolved_max_balance_error = (
        float(max_balance_error)
        if max_balance_error is not None
        else (
            float(resolved_case.expected_max_balance_error)
            if resolved_case is not None
            else 0.05
        )
    )
    resolved_max_overshoot = (
        float(max_overshoot)
        if max_overshoot is not None
        else (
            float(resolved_case.expected_max_overshoot)
            if resolved_case is not None
            else 1.0e-6
        )
    )

    return _FiniteVolumeWorkflowInput(
        control_volume_id=resolved_control_volume_id,
        mesh_asset_id=resolved_mesh_asset_id,
        material_asset_id=resolved_material_asset_id,
        equation_name=resolved_equation_name,
        cell_centers=_tuple_f64(centers_array),
        cell_widths=_tuple_f64(widths_array),
        face_areas=area_values,
        initial_field=_tuple_f64(field_array),
        face_velocity=_tuple_f64(velocity_array),
        face_diffusivity=_tuple_f64(diffusivity_array),
        source_term=_tuple_f64(source_array),
        dt=float(resolved_dt),
        left_boundary=left_spec,
        right_boundary=right_spec,
        expected_minimum=resolved_expected_minimum,
        expected_maximum=resolved_expected_maximum,
        max_balance_error=resolved_max_balance_error,
        max_overshoot=resolved_max_overshoot,
    )


def _build_finite_volume_workflow_control_volume(
    workflow_input: _FiniteVolumeWorkflowInput,
) -> FiniteVolumeControlVolumeObject:
    return control_volume_object(
        workflow_input.cell_centers,
        workflow_input.cell_widths,
        face_areas=workflow_input.face_areas,
        left_boundary=workflow_input.left_boundary,
        right_boundary=workflow_input.right_boundary,
        control_volume_id=workflow_input.control_volume_id,
        mesh_asset_id=workflow_input.mesh_asset_id,
        material_asset_id=workflow_input.material_asset_id,
    )


def _build_finite_volume_workflow_flux(
    workflow_input: _FiniteVolumeWorkflowInput,
    control_volume: FiniteVolumeControlVolumeObject,
    *,
    reconstruction_scheme: str,
) -> FiniteVolumeFluxTable:
    return flux_table(
        control_volume,
        workflow_input.initial_field,
        face_velocity=workflow_input.face_velocity,
        face_diffusivity=workflow_input.face_diffusivity,
        reconstruction_scheme=reconstruction_scheme,
    )


def _build_finite_volume_workflow_discretization(
    workflow_input: _FiniteVolumeWorkflowInput,
    control_volume: FiniteVolumeControlVolumeObject,
    flux: FiniteVolumeFluxTable,
    *,
    convection_scheme: str,
    diffusion_scheme: str,
    time_integration: str,
    pressure_velocity_coupling: str,
    turbulence_model: str,
) -> FiniteVolumeDiscretizationRecord:
    return discretization_record(
        control_volume,
        flux,
        workflow_input.initial_field,
        dt=workflow_input.dt,
        source_term=workflow_input.source_term,
        equation_name=workflow_input.equation_name,
        convection_scheme=convection_scheme,
        diffusion_scheme=diffusion_scheme,
        time_integration=time_integration,
        pressure_velocity_coupling=pressure_velocity_coupling,
        turbulence_model=turbulence_model,
    )


def finite_volume_fluid_object_modeling_and_boundary_confirmation(
    case: Optional[FiniteVolumeAcceptanceCase | str] = None,
    *,
    cell_centers: Optional[Sequence[float]] = None,
    cell_widths: Optional[Sequence[float]] = None,
    face_areas: Optional[Sequence[float]] = None,
    initial_field: Optional[Sequence[float]] = None,
    face_velocity: Optional[Sequence[float]] = None,
    face_diffusivity: Optional[Sequence[float]] = None,
    source_term: Optional[Sequence[float]] = None,
    dt: Optional[float] = None,
    left_boundary: FiniteVolumeBoundarySpec | str | None = None,
    right_boundary: FiniteVolumeBoundarySpec | str | None = None,
    left_value: float = 0.0,
    right_value: float = 0.0,
    control_volume_id: Optional[str] = None,
    mesh_asset_id: Optional[str] = None,
    material_asset_id: Optional[str] = None,
    equation_name: Optional[str] = None,
    reconstruction_scheme: str = "upwind_two_point_flux",
    convection_scheme: str = "upwind",
    diffusion_scheme: str = "two_point_flux",
    time_integration: str = "explicit_euler",
    pressure_velocity_coupling: str = "segregated_reference",
    turbulence_model: str = "laminar_reference",
) -> Tuple[FiniteVolumeControlVolumeObject, FiniteVolumeDiscretizationRecord]:
    workflow_input = _resolve_finite_volume_workflow_input(
        case,
        cell_centers=cell_centers,
        cell_widths=cell_widths,
        face_areas=face_areas,
        initial_field=initial_field,
        face_velocity=face_velocity,
        face_diffusivity=face_diffusivity,
        source_term=source_term,
        dt=dt,
        left_boundary=left_boundary,
        right_boundary=right_boundary,
        left_value=left_value,
        right_value=right_value,
        control_volume_id=control_volume_id,
        mesh_asset_id=mesh_asset_id,
        material_asset_id=material_asset_id,
        equation_name=equation_name,
    )
    control_volume = _build_finite_volume_workflow_control_volume(workflow_input)
    flux = _build_finite_volume_workflow_flux(
        workflow_input,
        control_volume,
        reconstruction_scheme=reconstruction_scheme,
    )
    discretization = _build_finite_volume_workflow_discretization(
        workflow_input,
        control_volume,
        flux,
        convection_scheme=convection_scheme,
        diffusion_scheme=diffusion_scheme,
        time_integration=time_integration,
        pressure_velocity_coupling=pressure_velocity_coupling,
        turbulence_model=turbulence_model,
    )
    return control_volume, discretization


def hala_physics_fv_fluid_object_modeling_and_boundary_confirmation(
    case: Optional[FiniteVolumeAcceptanceCase | str] = None,
    **kwargs: Any,
) -> Tuple[FiniteVolumeControlVolumeObject, FiniteVolumeDiscretizationRecord]:
    return finite_volume_fluid_object_modeling_and_boundary_confirmation(case, **kwargs)


def finite_volume_mesh_asset_and_material_loading(
    case: Optional[FiniteVolumeAcceptanceCase | str] = None,
    *,
    cell_centers: Optional[Sequence[float]] = None,
    cell_widths: Optional[Sequence[float]] = None,
    face_areas: Optional[Sequence[float]] = None,
    initial_field: Optional[Sequence[float]] = None,
    face_velocity: Optional[Sequence[float]] = None,
    face_diffusivity: Optional[Sequence[float]] = None,
    dt: Optional[float] = None,
    left_boundary: FiniteVolumeBoundarySpec | str | None = None,
    right_boundary: FiniteVolumeBoundarySpec | str | None = None,
    left_value: float = 0.0,
    right_value: float = 0.0,
    control_volume_id: Optional[str] = None,
    mesh_asset_id: Optional[str] = None,
    material_asset_id: Optional[str] = None,
    reconstruction_scheme: str = "upwind_two_point_flux",
) -> Tuple[FiniteVolumeControlVolumeObject, FiniteVolumeFluxTable]:
    workflow_input = _resolve_finite_volume_workflow_input(
        case,
        cell_centers=cell_centers,
        cell_widths=cell_widths,
        face_areas=face_areas,
        initial_field=initial_field,
        face_velocity=face_velocity,
        face_diffusivity=face_diffusivity,
        dt=dt,
        left_boundary=left_boundary,
        right_boundary=right_boundary,
        left_value=left_value,
        right_value=right_value,
        control_volume_id=control_volume_id,
        mesh_asset_id=mesh_asset_id,
        material_asset_id=material_asset_id,
    )
    control_volume = _build_finite_volume_workflow_control_volume(workflow_input)
    flux = _build_finite_volume_workflow_flux(
        workflow_input,
        control_volume,
        reconstruction_scheme=reconstruction_scheme,
    )
    return control_volume, flux


def hala_physics_fv_mesh_asset_and_material_loading(
    case: Optional[FiniteVolumeAcceptanceCase | str] = None,
    **kwargs: Any,
) -> Tuple[FiniteVolumeControlVolumeObject, FiniteVolumeFluxTable]:
    return finite_volume_mesh_asset_and_material_loading(case, **kwargs)


def finite_volume_solver_strategy_and_turbulence_configuration(
    case: Optional[FiniteVolumeAcceptanceCase | str] = None,
    *,
    cell_centers: Optional[Sequence[float]] = None,
    cell_widths: Optional[Sequence[float]] = None,
    face_areas: Optional[Sequence[float]] = None,
    initial_field: Optional[Sequence[float]] = None,
    face_velocity: Optional[Sequence[float]] = None,
    face_diffusivity: Optional[Sequence[float]] = None,
    source_term: Optional[Sequence[float]] = None,
    dt: Optional[float] = None,
    left_boundary: FiniteVolumeBoundarySpec | str | None = None,
    right_boundary: FiniteVolumeBoundarySpec | str | None = None,
    left_value: float = 0.0,
    right_value: float = 0.0,
    control_volume_id: Optional[str] = None,
    mesh_asset_id: Optional[str] = None,
    material_asset_id: Optional[str] = None,
    equation_name: Optional[str] = None,
    reconstruction_scheme: str = "upwind_two_point_flux",
    convection_scheme: str = "upwind",
    diffusion_scheme: str = "two_point_flux",
    time_integration: str = "explicit_euler",
    pressure_velocity_coupling: str = "segregated_reference",
    turbulence_model: str = "laminar_reference",
    expected_minimum: Optional[float] = None,
    expected_maximum: Optional[float] = None,
    max_balance_error: Optional[float] = None,
    max_overshoot: Optional[float] = None,
    baseline_face_updates: Optional[float] = None,
) -> Tuple[FiniteVolumeDiscretizationRecord, FiniteVolumeInterpretationReport]:
    workflow_input = _resolve_finite_volume_workflow_input(
        case,
        cell_centers=cell_centers,
        cell_widths=cell_widths,
        face_areas=face_areas,
        initial_field=initial_field,
        face_velocity=face_velocity,
        face_diffusivity=face_diffusivity,
        source_term=source_term,
        dt=dt,
        left_boundary=left_boundary,
        right_boundary=right_boundary,
        left_value=left_value,
        right_value=right_value,
        control_volume_id=control_volume_id,
        mesh_asset_id=mesh_asset_id,
        material_asset_id=material_asset_id,
        equation_name=equation_name,
        expected_minimum=expected_minimum,
        expected_maximum=expected_maximum,
        max_balance_error=max_balance_error,
        max_overshoot=max_overshoot,
    )
    control_volume = _build_finite_volume_workflow_control_volume(workflow_input)
    flux = _build_finite_volume_workflow_flux(
        workflow_input,
        control_volume,
        reconstruction_scheme=reconstruction_scheme,
    )
    discretization = _build_finite_volume_workflow_discretization(
        workflow_input,
        control_volume,
        flux,
        convection_scheme=convection_scheme,
        diffusion_scheme=diffusion_scheme,
        time_integration=time_integration,
        pressure_velocity_coupling=pressure_velocity_coupling,
        turbulence_model=turbulence_model,
    )
    report = interpretation_report(
        control_volume,
        flux,
        discretization,
        workflow_lane=_FV_WORKFLOW_SOLVER_STRATEGY,
        expected_minimum=workflow_input.expected_minimum,
        expected_maximum=workflow_input.expected_maximum,
        max_balance_error=workflow_input.max_balance_error,
        max_overshoot=workflow_input.max_overshoot,
        baseline_face_updates=baseline_face_updates,
    )
    return discretization, report


def hala_physics_fv_solver_strategy_and_turbulence_configuration(
    case: Optional[FiniteVolumeAcceptanceCase | str] = None,
    **kwargs: Any,
) -> Tuple[FiniteVolumeDiscretizationRecord, FiniteVolumeInterpretationReport]:
    return finite_volume_solver_strategy_and_turbulence_configuration(case, **kwargs)


def _reference_profile_for_case(case_id: str) -> str:
    if case_id.startswith("teaching_"):
        return "ansys_fluent_workflow_reference"
    if case_id.startswith("research_"):
        return "openfoam_capability_threshold"
    return "comsol_result_interpretation_threshold"


def _finite_volume_native_control_volume_from_struct(
    native: _CFiniteVolumeControlVolume,
) -> FiniteVolumeControlVolumeObject:
    control_volume = _build_control_volume_object(
        _finite_volume_native_array_copy(native.cell_centers, int(native.cell_count)),
        _finite_volume_native_array_copy(native.cell_widths, int(native.cell_count)),
        face_areas=_finite_volume_native_array_copy(native.face_areas, int(native.face_count)),
        left_boundary=_finite_volume_native_boundary_from_struct(native.left_boundary),
        right_boundary=_finite_volume_native_boundary_from_struct(native.right_boundary),
        control_volume_id=_finite_volume_native_decode_label(native.control_volume_id),
        mesh_asset_id=_finite_volume_native_decode_label(native.mesh_asset_id),
        material_asset_id=_finite_volume_native_decode_label(native.material_asset_id),
    )
    native_asset_path = _finite_volume_native_decode_label(native.asset_path)
    if not native_asset_path and control_volume.control_volume_id:
        native_asset_path = _control_volume_object_sample_asset_path(
            control_volume.control_volume_id
        )
    if native_asset_path:
        control_volume = replace(control_volume, asset_path=native_asset_path)
    return control_volume


def _finite_volume_native_flux_table_from_struct(
    native: _CFiniteVolumeFluxTable,
) -> FiniteVolumeFluxTable:
    flux_table = _build_flux_table_object(
        _finite_volume_native_decode_label(native.control_volume_id),
        reconstruction_scheme=_finite_volume_native_decode_label(native.reconstruction_scheme),
        face_velocity=_finite_volume_native_array_copy(native.face_velocity, int(native.face_count)),
        face_diffusivity=_finite_volume_native_array_copy(
            native.face_diffusivity,
            int(native.face_count),
        ),
        convective_flux=_finite_volume_native_array_copy(
            native.convective_flux,
            int(native.face_count),
        ),
        diffusive_flux=_finite_volume_native_array_copy(
            native.diffusive_flux,
            int(native.face_count),
        ),
        total_flux=_finite_volume_native_array_copy(native.total_flux, int(native.face_count)),
    )
    native_asset_path = _finite_volume_native_decode_label(native.asset_path)
    if not native_asset_path and flux_table.control_volume_id:
        native_asset_path = _flux_table_sample_asset_path(flux_table.control_volume_id)
    if native_asset_path:
        flux_table = replace(flux_table, asset_path=native_asset_path)
    return flux_table


def _finite_volume_native_discretization_from_struct(
    native: _CFiniteVolumeDiscretizationRecord,
) -> FiniteVolumeDiscretizationRecord:
    discretization = _build_discretization_record_object(
        _finite_volume_native_decode_label(native.control_volume_id),
        equation_name=_finite_volume_native_decode_label(native.equation_name),
        convection_scheme=_finite_volume_native_decode_label(native.convection_scheme),
        diffusion_scheme=_finite_volume_native_decode_label(native.diffusion_scheme),
        time_integration=_finite_volume_native_decode_label(native.time_integration),
        pressure_velocity_coupling=_finite_volume_native_decode_label(
            native.pressure_velocity_coupling
        ),
        turbulence_model=_finite_volume_native_decode_label(native.turbulence_model),
        dt=float(native.time_step),
        cfl=float(native.cfl),
        source_term=_finite_volume_native_array_copy(native.source_term, int(native.cell_count)),
        old_field=_finite_volume_native_array_copy(native.old_field, int(native.cell_count)),
        updated_field=_finite_volume_native_array_copy(
            native.updated_field,
            int(native.cell_count),
        ),
        balance_error=float(native.balance_error),
        residual_l1=float(native.residual_l1),
    )
    native_asset_path = _finite_volume_native_decode_label(native.asset_path)
    if not native_asset_path and discretization.control_volume_id:
        native_asset_path = _discretization_record_sample_asset_path(
            discretization.control_volume_id
        )
    if native_asset_path:
        discretization = replace(discretization, asset_path=native_asset_path)
    return discretization


def _finite_volume_native_interpretation_from_struct(
    native: _CFiniteVolumeInterpretationReport,
    *,
    residual_l1: float,
    cfl: float,
) -> FiniteVolumeInterpretationReport:
    report = _build_interpretation_report_object(
        _finite_volume_native_decode_label(native.control_volume_id),
        workflow_lane=_finite_volume_native_decode_label(native.workflow_lane),
        minimum=float(native.min_field),
        maximum=float(native.max_field),
        balance_error=float(native.balance_error),
        overshoot=float(native.overshoot),
        undershoot=float(native.undershoot),
        residual_l1=float(residual_l1),
        cfl=float(cfl),
        throughput_ratio=float(native.throughput_ratio),
        functionality_ok=bool(native.functional_completeness),
        stability_ok=bool(native.numerical_stability),
        performance_ok=bool(native.performance_ceiling),
    )
    native_asset_path = _finite_volume_native_decode_label(native.asset_path)
    if not native_asset_path and report.control_volume_id:
        native_asset_path = _interpretation_report_sample_asset_path(
            report.control_volume_id
        )
    if native_asset_path:
        report = replace(report, asset_path=native_asset_path)
    return report


def _finite_volume_native_formal_object_from_struct(
    native: _CFiniteVolumeFormalObject,
) -> FiniteVolumeFormalObject:
    return FiniteVolumeFormalObject(
        object_id=_finite_volume_native_decode_text(native.object_id),
        display_name=_finite_volume_native_decode_text(native.display_name),
        asset_path=_finite_volume_native_decode_text(native.asset_path),
        commitment=_finite_volume_native_commitment(int(native.commitment)),
        required_by_workflows=_finite_volume_native_copy_string_array(
            native.required_by_workflows,
            int(native.required_by_workflow_count),
        ),
        integration_targets=_finite_volume_native_copy_string_array(
            native.integration_targets,
            int(native.integration_target_count),
        ),
    )


def _finite_volume_native_object_semantic_from_struct(
    native: _CFiniteVolumeObjectSemanticContract,
) -> FiniteVolumeObjectSemanticContract:
    return FiniteVolumeObjectSemanticContract(
        object_id=_finite_volume_native_decode_text(native.object_id),
        semantic_role=_finite_volume_native_decode_text(native.semantic_role),
        version_semantics=_finite_volume_native_decode_text(native.version_semantics),
        workflow_bindings=_finite_volume_native_copy_string_array(
            native.workflow_bindings,
            int(native.workflow_binding_count),
        ),
        package_bindings=_finite_volume_native_copy_string_array(
            native.package_bindings,
            int(native.package_binding_count),
        ),
        shared_foundation_dependencies=_finite_volume_native_copy_string_array(
            native.shared_foundation_dependencies,
            int(native.shared_foundation_dependency_count),
        ),
        parameter_fields=_finite_volume_native_copy_string_array(
            native.parameter_fields,
            int(native.parameter_field_count),
        ),
        interpretation_focus=_finite_volume_native_copy_string_array(
            native.interpretation_focus,
            int(native.interpretation_focus_count),
        ),
    )


def _finite_volume_native_workflow_contract_from_struct(
    native: _CFiniteVolumeWorkflowContract,
) -> FiniteVolumeWorkflowContract:
    return FiniteVolumeWorkflowContract(
        workflow_id=_finite_volume_native_decode_text(native.workflow_id),
        display_name=_finite_volume_native_decode_text(native.display_name),
        required_objects=_finite_volume_native_copy_string_array(
            native.required_objects,
            int(native.required_object_count),
        ),
        outputs=_finite_volume_native_copy_string_array(
            native.outputs,
            int(native.output_count),
        ),
        commitment=_finite_volume_native_commitment(int(native.commitment)),
    )


def _finite_volume_native_acceptance_gate_from_struct(
    native: _CFiniteVolumeAcceptanceGate,
) -> FiniteVolumeAcceptanceGate:
    return FiniteVolumeAcceptanceGate(
        gate_id=_finite_volume_native_decode_text(native.gate_id),
        dimension=_finite_volume_native_gate_dimension(int(native.dimension)),
        metric_id=_finite_volume_native_decode_text(native.metric_id),
        comparator=_finite_volume_native_decode_text(native.comparator),
        threshold=float(native.threshold),
        unit=_finite_volume_native_decode_text(native.unit),
        evidence_assets=_finite_volume_native_copy_string_array(
            native.evidence_assets,
            int(native.evidence_asset_count),
        ),
    )


def _finite_volume_native_template_asset_from_struct(
    native: _CFiniteVolumeTemplateAsset,
) -> FiniteVolumeTemplateAsset:
    return FiniteVolumeTemplateAsset(
        template_id=_finite_volume_native_decode_text(native.template_id),
        scenario=_finite_volume_native_decode_text(native.scenario),
        workflow_id=_finite_volume_native_decode_text(native.workflow_id),
        asset_path=_finite_volume_native_decode_text(native.asset_path),
        commitment=_finite_volume_native_commitment(int(native.commitment)),
        reference_profile=_finite_volume_native_decode_text(native.reference_profile),
    )


def _finite_volume_native_stage_deliverable_from_struct(
    native: _CFiniteVolumeStageDeliverable,
) -> FiniteVolumeStageDeliverable:
    return FiniteVolumeStageDeliverable(
        deliverable_id=_finite_volume_native_decode_text(native.deliverable_id),
        category=_finite_volume_native_decode_text(native.category),
        asset_path=_finite_volume_native_decode_text(native.asset_path),
        stage=_finite_volume_native_stage(int(native.stage)),
        commitment=_finite_volume_native_commitment(int(native.commitment)),
        audience=_finite_volume_native_copy_string_array(
            native.audience,
            int(native.audience_count),
        ),
    )


def _finite_volume_native_external_bridge_from_struct(
    native: _CFiniteVolumeExternalBridge,
) -> FiniteVolumeExternalBridge:
    return FiniteVolumeExternalBridge(
        bridge_id=_finite_volume_native_decode_text(native.bridge_id),
        upstream=_finite_volume_native_decode_text(native.upstream),
        scope=_finite_volume_native_decode_text(native.scope),
        commitment=_finite_volume_native_commitment(int(native.commitment)),
        replacement_plan=_finite_volume_native_decode_text(native.replacement_plan),
        exit_condition=_finite_volume_native_decode_text(native.exit_condition),
    )


def _finite_volume_native_capability_contract_from_struct(
    native: _CFiniteVolumeCapabilityContract,
) -> FiniteVolumeCapabilityContract:
    return FiniteVolumeCapabilityContract(
        capability_id=_finite_volume_native_decode_text(native.capability_id),
        display_name=_finite_volume_native_decode_text(native.display_name),
        commitment=_finite_volume_native_commitment(int(native.commitment)),
        availability_stage=_finite_volume_native_stage(int(native.availability_stage)),
        mainline_target=_finite_volume_native_decode_text(native.mainline_target),
        owner_workflows=_finite_volume_native_copy_string_array(
            native.owner_workflows,
            int(native.owner_workflow_count),
        ),
        evidence_assets=_finite_volume_native_copy_string_array(
            native.evidence_assets,
            int(native.evidence_asset_count),
        ),
    )


def _finite_volume_native_relationship_contract_from_struct(
    native: _CFiniteVolumeRelationshipContract,
) -> FiniteVolumeRelationshipContract:
    return FiniteVolumeRelationshipContract(
        relation_id=_finite_volume_native_decode_text(native.relation_id),
        counterpart=_finite_volume_native_decode_text(native.counterpart),
        relation_kind=_finite_volume_native_decode_text(native.relation_kind),
        scope=_finite_volume_native_decode_text(native.scope),
        commitment=_finite_volume_native_commitment(int(native.commitment)),
        evidence_assets=_finite_volume_native_copy_string_array(
            native.evidence_assets,
            int(native.evidence_asset_count),
        ),
    )


def _finite_volume_native_shared_recovery_point_from_struct(
    native: _CFiniteVolumeSharedRecoveryPoint,
) -> FiniteVolumeSharedRecoveryPoint:
    return FiniteVolumeSharedRecoveryPoint(
        recovery_id=_finite_volume_native_decode_text(native.recovery_id),
        source_scope=_finite_volume_native_decode_text(native.source_scope),
        writeback_target=_finite_volume_native_decode_text(native.writeback_target),
        shared_owner=_finite_volume_native_decode_text(native.shared_owner),
        freeze_requirement=_finite_volume_native_decode_text(native.freeze_requirement),
        trigger_workflows=_finite_volume_native_copy_string_array(
            native.trigger_workflows,
            int(native.trigger_workflow_count),
        ),
        evidence_assets=_finite_volume_native_copy_string_array(
            native.evidence_assets,
            int(native.evidence_asset_count),
        ),
    )


def _finite_volume_native_promotion_rule_from_struct(
    native: _CFiniteVolumePromotionRule,
) -> FiniteVolumePromotionRule:
    return FiniteVolumePromotionRule(
        rule_id=_finite_volume_native_decode_text(native.rule_id),
        from_stage=_finite_volume_native_stage(int(native.from_stage)),
        to_stage=_finite_volume_native_stage(int(native.to_stage)),
        required_gate_ids=_finite_volume_native_copy_string_array(
            native.required_gate_ids,
            int(native.required_gate_count),
        ),
        required_deliverable_ids=_finite_volume_native_copy_string_array(
            native.required_deliverable_ids,
            int(native.required_deliverable_count),
        ),
        required_bridge_ids=_finite_volume_native_copy_string_array(
            native.required_bridge_ids,
            int(native.required_bridge_count),
        ),
        promoted_capabilities=_finite_volume_native_copy_string_array(
            native.promoted_capabilities,
            int(native.promoted_capability_count),
        ),
        note=_finite_volume_native_decode_text(native.note),
    )


def _finite_volume_native_workspace_route_contract_from_struct(
    native: _CFiniteVolumeWorkspaceRouteContract,
) -> FiniteVolumeWorkspaceRouteContract:
    return FiniteVolumeWorkspaceRouteContract(
        route_id=_finite_volume_native_decode_text(native.route_id),
        target=_finite_volume_native_decode_text(native.target),
        required_objects=_finite_volume_native_copy_string_array(
            native.required_objects,
            int(native.required_object_count),
        ),
        workflow_ids=_finite_volume_native_copy_string_array(
            native.workflow_ids,
            int(native.workflow_id_count),
        ),
        package_kinds=_finite_volume_native_copy_string_array(
            native.package_kinds,
            int(native.package_kind_count),
        ),
        workspace_entry=_finite_volume_native_decode_text(native.workspace_entry),
        scheduler_entry=_finite_volume_native_decode_text(native.scheduler_entry),
        project_entry=_finite_volume_native_decode_text(native.project_entry),
        public=bool(native.public_route),
    )


def _finite_volume_native_acceptance_case_from_struct(
    native: _CFiniteVolumeAcceptanceCase,
) -> FiniteVolumeAcceptanceCase:
    return FiniteVolumeAcceptanceCase(
        case_id=_finite_volume_native_decode_text(native.case_id),
        stage=_finite_volume_native_decode_text(native.stage),
        scenario=_finite_volume_native_decode_text(native.scenario),
        model=_finite_volume_native_decode_text(native.model),
        cell_centers=_finite_volume_native_array_copy(native.cell_centers, int(native.cell_count)),
        cell_widths=_finite_volume_native_array_copy(native.cell_widths, int(native.cell_count)),
        initial_field=_finite_volume_native_array_copy(native.initial_field, int(native.cell_count)),
        face_velocity=_finite_volume_native_array_copy(native.face_velocity, int(native.face_count)),
        face_diffusivity=_finite_volume_native_array_copy(
            native.face_diffusivity,
            int(native.face_count),
        ),
        source_term=_finite_volume_native_array_copy(native.source_term, int(native.cell_count)),
        left_boundary=_finite_volume_native_boundary_from_struct(native.left_boundary),
        right_boundary=_finite_volume_native_boundary_from_struct(native.right_boundary),
        dt=float(native.dt),
        expected_minimum=float(native.expected_minimum),
        expected_maximum=float(native.expected_maximum),
        expected_max_balance_error=float(native.expected_max_balance_error),
        expected_max_overshoot=float(native.expected_max_overshoot),
        workflow_lanes=_finite_volume_native_copy_string_array(
            native.workflow_lanes,
            int(native.workflow_lane_count),
        ),
        public=bool(native.public_case),
    )


def _finite_volume_native_performance_metric_from_struct(
    native: _CFiniteVolumePerformanceMetric,
) -> FiniteVolumePerformanceMetric:
    return FiniteVolumePerformanceMetric(
        device=_finite_volume_native_decode_text(native.device),
        kernel_name=_finite_volume_native_decode_text(native.kernel_name),
        metric_id=_finite_volume_native_decode_text(native.metric_id),
        unit=_finite_volume_native_decode_text(native.unit),
        value=float(native.value),
        workflow_id=_finite_volume_native_decode_text(native.workflow_id),
    )


def _finite_volume_native_hardware_promotion_candidate_from_struct(
    native: _CFiniteVolumeHardwarePromotionCandidate,
) -> FiniteVolumeHardwarePromotionCandidate:
    return FiniteVolumeHardwarePromotionCandidate(
        lane=_finite_volume_native_decode_text(native.lane),
        baseline_metric_id=_finite_volume_native_decode_text(native.baseline_metric_id),
        baseline_value=float(native.baseline_value),
        candidate_value=float(native.candidate_value),
        promotion_condition=_finite_volume_native_decode_text(native.promotion_condition),
        user_visible_gain_required=bool(native.user_visible_gain_required),
        user_workflow=_finite_volume_native_decode_text(native.user_workflow),
    )


def _finite_volume_native_registry_records(
    count_name: str,
    at_name: str,
    converter: Any,
) -> Optional[Tuple[Any, ...]]:
    library = _finite_volume_native_registry_library()
    if library is None:
        return None

    count = int(getattr(library, count_name)())
    items = []
    at_fn = getattr(library, at_name)
    for index in range(count):
        item_ptr = at_fn(index)
        if not bool(item_ptr):
            raise RuntimeError(f"finite-volume native registry lookup returned null at index {index}")
        items.append(converter(item_ptr.contents))
    return tuple(items)


def _finite_volume_native_performance_records(
    count_name: str,
    at_name: str,
    converter: Any,
) -> Optional[Tuple[Any, ...]]:
    library = _finite_volume_native_performance_library()
    if library is None:
        return None

    count = int(getattr(library, count_name)())
    items = []
    at_fn = getattr(library, at_name)
    for index in range(count):
        item_ptr = at_fn(index)
        if not bool(item_ptr):
            raise RuntimeError(
                f"finite-volume native performance lookup returned null at index {index}"
            )
        items.append(converter(item_ptr.contents))
    return tuple(items)


@lru_cache(maxsize=1)
def _native_formal_objects() -> Optional[Tuple[FiniteVolumeFormalObject, ...]]:
    return _finite_volume_native_registry_records(
        "hala_physics_fv_formal_object_count",
        "hala_physics_fv_formal_object_at",
        _finite_volume_native_formal_object_from_struct,
    )


@lru_cache(maxsize=1)
def _native_object_semantics() -> Optional[Tuple[FiniteVolumeObjectSemanticContract, ...]]:
    return _finite_volume_native_registry_records(
        "hala_physics_fv_object_semantic_contract_count",
        "hala_physics_fv_object_semantic_contract_at",
        _finite_volume_native_object_semantic_from_struct,
    )


@lru_cache(maxsize=1)
def _native_workflow_contracts() -> Optional[Tuple[FiniteVolumeWorkflowContract, ...]]:
    return _finite_volume_native_registry_records(
        "hala_physics_fv_workflow_count",
        "hala_physics_fv_workflow_at",
        _finite_volume_native_workflow_contract_from_struct,
    )


@lru_cache(maxsize=1)
def _native_acceptance_gates() -> Optional[Tuple[FiniteVolumeAcceptanceGate, ...]]:
    return _finite_volume_native_registry_records(
        "hala_physics_fv_acceptance_gate_count",
        "hala_physics_fv_acceptance_gate_at",
        _finite_volume_native_acceptance_gate_from_struct,
    )


@lru_cache(maxsize=1)
def _native_template_assets() -> Optional[Tuple[FiniteVolumeTemplateAsset, ...]]:
    return _finite_volume_native_registry_records(
        "hala_physics_fv_template_asset_count",
        "hala_physics_fv_template_asset_at",
        _finite_volume_native_template_asset_from_struct,
    )


@lru_cache(maxsize=1)
def _native_stage_deliverables() -> Optional[Tuple[FiniteVolumeStageDeliverable, ...]]:
    return _finite_volume_native_registry_records(
        "hala_physics_fv_stage_deliverable_count",
        "hala_physics_fv_stage_deliverable_at",
        _finite_volume_native_stage_deliverable_from_struct,
    )


@lru_cache(maxsize=1)
def _native_external_bridges() -> Optional[Tuple[FiniteVolumeExternalBridge, ...]]:
    return _finite_volume_native_registry_records(
        "hala_physics_fv_external_bridge_count",
        "hala_physics_fv_external_bridge_at",
        _finite_volume_native_external_bridge_from_struct,
    )


@lru_cache(maxsize=1)
def _native_capability_contracts() -> Optional[Tuple[FiniteVolumeCapabilityContract, ...]]:
    return _finite_volume_native_registry_records(
        "hala_physics_fv_capability_contract_count",
        "hala_physics_fv_capability_contract_at",
        _finite_volume_native_capability_contract_from_struct,
    )


@lru_cache(maxsize=1)
def _native_relationship_contracts() -> Optional[Tuple[FiniteVolumeRelationshipContract, ...]]:
    return _finite_volume_native_registry_records(
        "hala_physics_fv_relationship_contract_count",
        "hala_physics_fv_relationship_contract_at",
        _finite_volume_native_relationship_contract_from_struct,
    )


@lru_cache(maxsize=1)
def _native_shared_recovery_points() -> Optional[Tuple[FiniteVolumeSharedRecoveryPoint, ...]]:
    return _finite_volume_native_registry_records(
        "hala_physics_fv_shared_recovery_point_count",
        "hala_physics_fv_shared_recovery_point_at",
        _finite_volume_native_shared_recovery_point_from_struct,
    )


@lru_cache(maxsize=1)
def _native_promotion_rules() -> Optional[Tuple[FiniteVolumePromotionRule, ...]]:
    return _finite_volume_native_registry_records(
        "hala_physics_fv_promotion_rule_count",
        "hala_physics_fv_promotion_rule_at",
        _finite_volume_native_promotion_rule_from_struct,
    )


@lru_cache(maxsize=1)
def _native_workspace_route_contracts() -> Optional[Tuple[FiniteVolumeWorkspaceRouteContract, ...]]:
    return _finite_volume_native_registry_records(
        "hala_physics_fv_workspace_route_contract_count",
        "hala_physics_fv_workspace_route_contract_at",
        _finite_volume_native_workspace_route_contract_from_struct,
    )


@lru_cache(maxsize=1)
def _native_acceptance_suite() -> Optional[Tuple[FiniteVolumeAcceptanceCase, ...]]:
    return _finite_volume_native_registry_records(
        "hala_physics_fv_acceptance_case_count",
        "hala_physics_fv_acceptance_case_at",
        _finite_volume_native_acceptance_case_from_struct,
    )


@lru_cache(maxsize=1)
def _native_face_update_baseline() -> Optional[FiniteVolumeFaceUpdateBaseline]:
    library = _finite_volume_native_performance_library()
    if library is None:
        return None

    baseline_ptr = library.hala_physics_fv_face_update_baseline()
    if not bool(baseline_ptr):
        raise RuntimeError("finite-volume native face-update baseline is unavailable")
    asset = _face_update_baseline_asset()
    baseline = baseline_ptr.contents
    metrics = _finite_volume_native_performance_records(
        "hala_physics_fv_face_update_baseline_metric_count",
        "hala_physics_fv_face_update_baseline_metric_at",
        _finite_volume_native_performance_metric_from_struct,
    )
    return FiniteVolumeFaceUpdateBaseline(
        packet=_finite_volume_native_decode_text(baseline.packet_id),
        stage=_finite_volume_native_stage(int(baseline.stage)),
        reference_profile=_finite_volume_native_decode_text(baseline.reference_profile),
        baseline_metrics=tuple(metrics or ()),
        runtime_alignment=_finite_volume_native_copy_string_array(
            baseline.runtime_alignment,
            int(baseline.runtime_alignment_count),
        ),
        diagnostics=_diagnostics_from_mapping(asset.get("diagnostics", ())),
        asset_path=str(
            asset.get(
                "asset_path",
                "performance_profiles/foundation_frozen_face_update_baseline",
            )
        ),
    )


@lru_cache(maxsize=1)
def _native_hardware_promotion_evaluation() -> Optional[FiniteVolumeHardwarePromotionEvaluation]:
    library = _finite_volume_native_performance_library()
    if library is None:
        return None

    evaluation_ptr = library.hala_physics_fv_hardware_promotion_evaluation()
    if not bool(evaluation_ptr):
        raise RuntimeError("finite-volume native hardware promotion evaluation is unavailable")
    asset = _hardware_promotion_evaluation_asset()
    evaluation = evaluation_ptr.contents
    candidates = _finite_volume_native_performance_records(
        "hala_physics_fv_hardware_promotion_candidate_count",
        "hala_physics_fv_hardware_promotion_candidate_at",
        _finite_volume_native_hardware_promotion_candidate_from_struct,
    )
    return FiniteVolumeHardwarePromotionEvaluation(
        packet=_finite_volume_native_decode_text(evaluation.packet_id),
        stage=_finite_volume_native_stage(int(evaluation.stage)),
        exit_rule=_finite_volume_native_decode_text(evaluation.exit_rule),
        promotion_candidates=tuple(candidates or ()),
        runtime_alignment=_finite_volume_native_copy_string_array(
            evaluation.runtime_alignment,
            int(evaluation.runtime_alignment_count),
        ),
        diagnostics=_diagnostics_from_mapping(asset.get("diagnostics", ())),
        asset_path=str(
            asset.get("asset_path", "performance_profiles/hardware_promotion_evaluation")
        ),
    )


def _finite_volume_native_regression_sample_from_struct(
    native: _CFiniteVolumeRegressionSamplePack,
) -> FiniteVolumeRegressionSamplePack:
    control_volume = _finite_volume_native_control_volume_from_struct(
        native.result_object_pack.control_volume_object
    )
    flux_table = _finite_volume_native_flux_table_from_struct(native.field_cache_pack.flux_table)
    discretization = _finite_volume_native_discretization_from_struct(
        native.field_cache_pack.discretization_record
    )
    interpretation = _finite_volume_native_interpretation_from_struct(
        native.result_object_pack.interpretation_report,
        residual_l1=discretization.residual_l1,
        cfl=discretization.cfl,
    )
    result_sample_id = _finite_volume_native_decode_label(native.result_object_pack.sample_id)
    field_sample_id = _finite_volume_native_decode_label(native.field_cache_pack.sample_id)
    pack_sample_id = _finite_volume_native_decode_label(native.sample_id)
    control_volume, interpretation = _sample_scoped_result_pack_members(
        result_sample_id,
        control_volume,
        interpretation,
    )
    flux_table, discretization = _sample_scoped_field_cache_pack_members(
        field_sample_id,
        flux_table,
        discretization,
    )
    result_preview_count = min(
        int(native.result_object_pack.result_preview_count),
        len(native.result_object_pack.result_preview),
    )
    result_pack = FiniteVolumeResultObjectPack(
        pack_id=_finite_volume_native_decode_label(native.result_object_pack.pack_id),
        sample_id=result_sample_id,
        primary_result_name=_finite_volume_native_decode_label(
            native.result_object_pack.primary_result_name
        ),
        result_cell_count=int(native.result_object_pack.result_cell_count),
        result_preview=tuple(
            float(native.result_object_pack.result_preview[index])
            for index in range(result_preview_count)
        ),
        control_volume_object=control_volume,
        interpretation_report=interpretation,
        workflow_lanes=_finite_volume_native_copy_string_array(
            native.result_object_pack.workflow_lanes,
            int(native.result_object_pack.workflow_lane_count),
        ),
        workspace_targets=_finite_volume_native_copy_string_array(
            native.result_object_pack.workspace_targets,
            int(native.result_object_pack.workspace_target_count),
        ),
        diagnostics=tuple(control_volume.diagnostics + interpretation.diagnostics),
        asset_path=(
            "fluid_thermal_result_object_package/result_object_pack/"
            f"{result_sample_id}"
        ),
    )
    field_cache_pack = FiniteVolumeFieldCachePack(
        pack_id=_finite_volume_native_decode_label(native.field_cache_pack.pack_id),
        sample_id=field_sample_id,
        equation_name=_finite_volume_native_decode_label(native.field_cache_pack.equation_name),
        hardware_lane=_finite_volume_native_decode_label(native.field_cache_pack.hardware_lane),
        face_update_count=int(native.field_cache_pack.face_update_count),
        baseline_face_updates=int(native.field_cache_pack.baseline_face_updates),
        throughput_ratio=float(native.field_cache_pack.throughput_ratio),
        flux_table=flux_table,
        discretization_record=discretization,
        diagnostics=tuple(
            flux_table.diagnostics + discretization.diagnostics + interpretation.diagnostics
        ),
        asset_path=(
            "solver_and_field_cache_package/field_cache_pack/"
            f"{field_sample_id}"
        ),
    )
    return FiniteVolumeRegressionSamplePack(
        pack_id=_finite_volume_native_decode_label(native.pack_id),
        sample_id=pack_sample_id,
        scenario=_finite_volume_native_decode_label(native.scenario),
        workflow_id=_finite_volume_native_decode_label(native.workflow_id),
        reference_profile=_finite_volume_native_decode_label(native.reference_profile),
        public=bool(native.public_case),
        result_object_pack=result_pack,
        field_cache_pack=field_cache_pack,
        diagnostics=tuple(result_pack.diagnostics + field_cache_pack.diagnostics),
        asset_path=(
            "industrial_case_and_public_regression_package/finite_volume_sample_pack/"
            f"{pack_sample_id}"
        ),
    )


def _finite_volume_native_result_and_field_cache_from_structs(
    result_native: _CFiniteVolumeResultObjectPack,
    field_native: _CFiniteVolumeFieldCachePack,
) -> Tuple[FiniteVolumeResultObjectPack, FiniteVolumeFieldCachePack]:
    control_volume = _finite_volume_native_control_volume_from_struct(
        result_native.control_volume_object
    )
    flux_table = _finite_volume_native_flux_table_from_struct(field_native.flux_table)
    discretization = _finite_volume_native_discretization_from_struct(
        field_native.discretization_record
    )
    interpretation = _finite_volume_native_interpretation_from_struct(
        result_native.interpretation_report,
        residual_l1=discretization.residual_l1,
        cfl=discretization.cfl,
    )
    result_sample_id = _finite_volume_native_decode_label(result_native.sample_id)
    field_sample_id = _finite_volume_native_decode_label(field_native.sample_id)
    control_volume, interpretation = _sample_scoped_result_pack_members(
        result_sample_id,
        control_volume,
        interpretation,
    )
    flux_table, discretization = _sample_scoped_field_cache_pack_members(
        field_sample_id,
        flux_table,
        discretization,
    )
    result_preview_count = min(
        int(result_native.result_preview_count),
        len(result_native.result_preview),
    )
    result_pack = FiniteVolumeResultObjectPack(
        pack_id=_finite_volume_native_decode_label(result_native.pack_id),
        sample_id=result_sample_id,
        primary_result_name=_finite_volume_native_decode_label(
            result_native.primary_result_name
        ),
        result_cell_count=int(result_native.result_cell_count),
        result_preview=tuple(
            float(result_native.result_preview[index])
            for index in range(result_preview_count)
        ),
        control_volume_object=control_volume,
        interpretation_report=interpretation,
        workflow_lanes=_finite_volume_native_copy_string_array(
            result_native.workflow_lanes,
            int(result_native.workflow_lane_count),
        ),
        workspace_targets=_finite_volume_native_copy_string_array(
            result_native.workspace_targets,
            int(result_native.workspace_target_count),
        ),
        diagnostics=tuple(control_volume.diagnostics + interpretation.diagnostics),
        asset_path=(
            "fluid_thermal_result_object_package/result_object_pack/"
            f"{result_sample_id}"
        ),
    )
    field_cache_pack = FiniteVolumeFieldCachePack(
        pack_id=_finite_volume_native_decode_label(field_native.pack_id),
        sample_id=field_sample_id,
        equation_name=_finite_volume_native_decode_label(field_native.equation_name),
        hardware_lane=_finite_volume_native_decode_label(field_native.hardware_lane),
        face_update_count=int(field_native.face_update_count),
        baseline_face_updates=int(field_native.baseline_face_updates),
        throughput_ratio=float(field_native.throughput_ratio),
        flux_table=flux_table,
        discretization_record=discretization,
        diagnostics=tuple(
            flux_table.diagnostics + discretization.diagnostics + interpretation.diagnostics
        ),
        asset_path=(
            "solver_and_field_cache_package/field_cache_pack/"
            f"{field_sample_id}"
        ),
    )
    return result_pack, field_cache_pack


@lru_cache(maxsize=None)
def _native_result_and_field_cache_pack(
    sample_id: str,
) -> Tuple[FiniteVolumeResultObjectPack, FiniteVolumeFieldCachePack]:
    library = _finite_volume_native_sample_pack_library()
    if library is None:
        raise RuntimeError("finite-volume native sample-pack dispatch is unavailable")
    if not _finite_volume_native_label_fits(sample_id):
        raise ValueError("finite-volume native sample identifier exceeds the ABI limit")

    native_result = _CFiniteVolumeResultObjectPack()
    native_field = _CFiniteVolumeFieldCachePack()
    sample_id_bytes = sample_id.encode("utf-8")
    status = library.hala_physics_fv_result_object_pack_build_for_sample(
        _ct.byref(native_result),
        sample_id_bytes,
    )
    if int(status) != HALA_OK:
        raise RuntimeError(
            f"native finite-volume result pack build failed with status {int(status)}"
        )

    try:
        status = library.hala_physics_fv_field_cache_pack_build_for_sample(
            _ct.byref(native_field),
            sample_id_bytes,
        )
        if int(status) != HALA_OK:
            raise RuntimeError(
                f"native finite-volume field-cache pack build failed with status {int(status)}"
            )
        try:
            return _finite_volume_native_result_and_field_cache_from_structs(
                native_result,
                native_field,
            )
        finally:
            library.hala_physics_fv_field_cache_pack_reset(_ct.byref(native_field))
    finally:
        library.hala_physics_fv_result_object_pack_reset(_ct.byref(native_result))


def _native_result_and_field_cache_packs(
    case_id: Optional[str] = None,
) -> Tuple[Tuple[FiniteVolumeResultObjectPack, FiniteVolumeFieldCachePack], ...]:
    return tuple(
        _native_result_and_field_cache_pack(case.case_id)
        for case in finite_volume_acceptance_suite(case_id)
    )


@lru_cache(maxsize=None)
def _native_regression_sample_pack(sample_id: str) -> FiniteVolumeRegressionSamplePack:
    library = _finite_volume_native_pack_library()
    if library is None:
        raise RuntimeError("finite-volume native pack dispatch is unavailable")
    if not _finite_volume_native_label_fits(sample_id):
        raise ValueError("finite-volume native sample identifier exceeds the ABI limit")

    native = _CFiniteVolumeRegressionSamplePack()
    status = library.hala_physics_fv_regression_sample_pack_build_for_sample(
        _ct.byref(native),
        sample_id.encode("utf-8"),
    )
    if int(status) != HALA_OK:
        raise RuntimeError(
            f"native finite-volume regression sample build failed with status {int(status)}"
        )
    try:
        return _finite_volume_native_regression_sample_from_struct(native)
    finally:
        library.hala_physics_fv_regression_sample_pack_reset(_ct.byref(native))


def _native_regression_sample_packs(
    case_id: Optional[str] = None,
    *,
    public_only: bool = False,
) -> Tuple[FiniteVolumeRegressionSamplePack, ...]:
    samples = []
    for case in finite_volume_acceptance_suite(case_id):
        if public_only and not case.public:
            continue
        samples.append(_native_regression_sample_pack(case.case_id))
    return tuple(samples)


def _native_workspace_entry_payload(
    *,
    public_only: bool = False,
) -> Tuple[str, Tuple[FiniteVolumeRegressionSamplePack, ...], Tuple[str, ...]]:
    library = _finite_volume_native_pack_library()
    if library is None:
        raise RuntimeError("finite-volume native workspace dispatch is unavailable")

    native = _CFiniteVolumeWorkspaceEntry()
    status = library.hala_physics_fv_workspace_entry_build(_ct.byref(native), bool(public_only))
    if int(status) != HALA_OK:
        raise RuntimeError(
            f"native finite-volume workspace entry build failed with status {int(status)}"
        )
    try:
        regression_samples = tuple(
            _finite_volume_native_regression_sample_from_struct(native.regression_samples[index])
            for index in range(int(native.regression_sample_count))
        )
        return (
            _finite_volume_native_decode_label(native.entry_id),
            regression_samples,
            _finite_volume_native_copy_string_array(
                native.integration_targets,
                int(native.integration_target_count),
            ),
        )
    finally:
        library.hala_physics_fv_workspace_entry_reset(_ct.byref(native))


def _reference_result_and_field_cache_pack(
    case: FiniteVolumeAcceptanceCase,
) -> Tuple[FiniteVolumeResultObjectPack, FiniteVolumeFieldCachePack]:
    workspace_targets = tuple(
        str(item) for item in _foundation_asset().get("integration_targets", ())
    )
    control_volume, flux, discretization, report = (
        _run_finite_volume_acceptance_case_reference(case)
    )
    control_volume, report = _sample_scoped_result_pack_members(
        case.case_id,
        control_volume,
        report,
    )
    flux, discretization = _sample_scoped_field_cache_pack_members(
        case.case_id,
        flux,
        discretization,
    )
    result_pack = FiniteVolumeResultObjectPack(
        pack_id=f"result_object_pack.{case.case_id}",
        sample_id=case.case_id,
        primary_result_name="scalar_field",
        result_cell_count=len(discretization.updated_field),
        result_preview=_preview_field(discretization.updated_field),
        control_volume_object=control_volume,
        interpretation_report=report,
        workflow_lanes=case.workflow_lanes,
        workspace_targets=workspace_targets,
        diagnostics=tuple(control_volume.diagnostics + report.diagnostics),
        asset_path=f"fluid_thermal_result_object_package/result_object_pack/{case.case_id}",
    )
    field_cache_pack = FiniteVolumeFieldCachePack(
        pack_id=f"field_cache_pack.{case.case_id}",
        sample_id=case.case_id,
        equation_name=case.model,
        hardware_lane="python_reference",
        face_update_count=len(flux.total_flux),
        baseline_face_updates=len(case.face_velocity),
        throughput_ratio=float(report.summary_metrics["throughput_ratio"]),
        flux_table=flux,
        discretization_record=discretization,
        diagnostics=tuple(
            flux.diagnostics + discretization.diagnostics + report.diagnostics
        ),
        asset_path=f"solver_and_field_cache_package/field_cache_pack/{case.case_id}",
    )
    return result_pack, field_cache_pack


def _reference_result_and_field_cache_packs(
    case_id: Optional[str] = None,
) -> Tuple[Tuple[FiniteVolumeResultObjectPack, FiniteVolumeFieldCachePack], ...]:
    return tuple(
        _reference_result_and_field_cache_pack(case)
        for case in finite_volume_acceptance_suite(case_id)
    )


def _result_and_field_cache_packs(
    case_id: Optional[str] = None,
) -> Tuple[Tuple[FiniteVolumeResultObjectPack, FiniteVolumeFieldCachePack], ...]:
    try:
        return _native_result_and_field_cache_packs(case_id)
    except Exception:
        return _reference_result_and_field_cache_packs(case_id)


def finite_volume_result_object_packs(
    case_id: Optional[str] = None,
) -> Tuple[FiniteVolumeResultObjectPack, ...]:
    return tuple(result_pack for result_pack, _ in _result_and_field_cache_packs(case_id))


def hala_physics_fv_result_object_packs(case_id: Optional[str] = None) -> Tuple[FiniteVolumeResultObjectPack, ...]:
    return finite_volume_result_object_packs(case_id)


def finite_volume_field_cache_packs(
    case_id: Optional[str] = None,
) -> Tuple[FiniteVolumeFieldCachePack, ...]:
    return tuple(field_cache_pack for _, field_cache_pack in _result_and_field_cache_packs(case_id))


def hala_physics_fv_field_cache_packs(case_id: Optional[str] = None) -> Tuple[FiniteVolumeFieldCachePack, ...]:
    return finite_volume_field_cache_packs(case_id)


def finite_volume_regression_sample_packs(
    case_id: Optional[str] = None,
    *,
    public_only: bool = False,
) -> Tuple[FiniteVolumeRegressionSamplePack, ...]:
    try:
        return _native_regression_sample_packs(case_id, public_only=public_only)
    except Exception:
        pass

    case_map = {case.case_id: case for case in finite_volume_acceptance_suite(case_id)}
    pack_pairs = {
        result_pack.sample_id: (result_pack, field_cache_pack)
        for result_pack, field_cache_pack in _result_and_field_cache_packs(case_id)
    }
    samples = []
    for case in case_map.values():
        if public_only and not case.public:
            continue
        result_pack, cache_pack = pack_pairs[case.case_id]
        samples.append(
            FiniteVolumeRegressionSamplePack(
                pack_id=f"finite_volume_sample_pack.{case.case_id}",
                sample_id=case.case_id,
                scenario=case.scenario,
                workflow_id=case.workflow_lanes[0] if case.workflow_lanes else "solver_strategy_and_turbulence_configuration",
                reference_profile=_reference_profile_for_case(case.case_id),
                public=case.public,
                result_object_pack=result_pack,
                field_cache_pack=cache_pack,
                diagnostics=tuple(result_pack.diagnostics + cache_pack.diagnostics),
                asset_path=f"industrial_case_and_public_regression_package/finite_volume_sample_pack/{case.case_id}",
            )
        )
    return tuple(samples)


def hala_physics_fv_regression_sample_packs(
    case_id: Optional[str] = None,
    *,
    public_only: bool = False,
) -> Tuple[FiniteVolumeRegressionSamplePack, ...]:
    return finite_volume_regression_sample_packs(case_id, public_only=public_only)


def finite_volume_formal_object_find(object_id: str) -> Optional[FiniteVolumeFormalObject]:
    return _find_by_attr(finite_volume_formal_objects(), "object_id", object_id)


def hala_physics_fv_formal_object_find(object_id: str) -> Optional[FiniteVolumeFormalObject]:
    return finite_volume_formal_object_find(object_id)


def finite_volume_object_semantic_find(
    object_id: str,
) -> Optional[FiniteVolumeObjectSemanticContract]:
    return _find_by_attr(finite_volume_object_semantics(), "object_id", object_id)


def hala_physics_fv_object_semantic_find(
    object_id: str,
) -> Optional[FiniteVolumeObjectSemanticContract]:
    return finite_volume_object_semantic_find(object_id)


def finite_volume_workflow_contract_find(
    workflow_id: str,
) -> Optional[FiniteVolumeWorkflowContract]:
    return _find_by_attr(finite_volume_workflow_contracts(), "workflow_id", workflow_id)


def hala_physics_fv_workflow_contract_find(
    workflow_id: str,
) -> Optional[FiniteVolumeWorkflowContract]:
    return finite_volume_workflow_contract_find(workflow_id)


def finite_volume_acceptance_gate_find(gate_id: str) -> Optional[FiniteVolumeAcceptanceGate]:
    return _find_by_attr(finite_volume_acceptance_gates(), "gate_id", gate_id)


def hala_physics_fv_acceptance_gate_find(
    gate_id: str,
) -> Optional[FiniteVolumeAcceptanceGate]:
    return finite_volume_acceptance_gate_find(gate_id)


def finite_volume_template_asset_find(
    template_id: str,
) -> Optional[FiniteVolumeTemplateAsset]:
    return _find_by_attr(finite_volume_template_assets(), "template_id", template_id)


def hala_physics_fv_template_asset_find(
    template_id: str,
) -> Optional[FiniteVolumeTemplateAsset]:
    return finite_volume_template_asset_find(template_id)


def finite_volume_stage_deliverable_find(
    deliverable_id: str,
) -> Optional[FiniteVolumeStageDeliverable]:
    return _find_by_attr(
        finite_volume_stage_deliverables(), "deliverable_id", deliverable_id
    )


def hala_physics_fv_stage_deliverable_find(
    deliverable_id: str,
) -> Optional[FiniteVolumeStageDeliverable]:
    return finite_volume_stage_deliverable_find(deliverable_id)


def finite_volume_external_bridge_find(
    bridge_id: str,
) -> Optional[FiniteVolumeExternalBridge]:
    return _find_by_attr(finite_volume_external_bridges(), "bridge_id", bridge_id)


def hala_physics_fv_external_bridge_find(
    bridge_id: str,
) -> Optional[FiniteVolumeExternalBridge]:
    return finite_volume_external_bridge_find(bridge_id)


def finite_volume_capability_contract_find(
    capability_id: str,
) -> Optional[FiniteVolumeCapabilityContract]:
    return _find_by_attr(
        finite_volume_capability_contracts(), "capability_id", capability_id
    )


def hala_physics_fv_capability_contract_find(
    capability_id: str,
) -> Optional[FiniteVolumeCapabilityContract]:
    return finite_volume_capability_contract_find(capability_id)


def finite_volume_relationship_contract_find(
    relation_id: str,
) -> Optional[FiniteVolumeRelationshipContract]:
    return _find_by_attr(
        finite_volume_relationship_contracts(), "relation_id", relation_id
    )


def hala_physics_fv_relationship_contract_find(
    relation_id: str,
) -> Optional[FiniteVolumeRelationshipContract]:
    return finite_volume_relationship_contract_find(relation_id)


def finite_volume_shared_recovery_point_find(
    recovery_id: str,
) -> Optional[FiniteVolumeSharedRecoveryPoint]:
    return _find_by_attr(
        finite_volume_shared_recovery_points(), "recovery_id", recovery_id
    )


def hala_physics_fv_shared_recovery_point_find(
    recovery_id: str,
) -> Optional[FiniteVolumeSharedRecoveryPoint]:
    return finite_volume_shared_recovery_point_find(recovery_id)


def finite_volume_promotion_rule_find(rule_id: str) -> Optional[FiniteVolumePromotionRule]:
    return _find_by_attr(finite_volume_promotion_rules(), "rule_id", rule_id)


def hala_physics_fv_promotion_rule_find(
    rule_id: str,
) -> Optional[FiniteVolumePromotionRule]:
    return finite_volume_promotion_rule_find(rule_id)


def finite_volume_workspace_route_contract_find(
    route_id: str,
) -> Optional[FiniteVolumeWorkspaceRouteContract]:
    return _find_by_attr(finite_volume_workspace_route_contracts(), "route_id", route_id)


def hala_physics_fv_workspace_route_contract_find(
    route_id: str,
) -> Optional[FiniteVolumeWorkspaceRouteContract]:
    return finite_volume_workspace_route_contract_find(route_id)


def finite_volume_acceptance_case_find(
    case_id: str,
) -> Optional[FiniteVolumeAcceptanceCase]:
    return _find_by_attr(finite_volume_acceptance_suite(), "case_id", case_id)


def hala_physics_fv_acceptance_case_find(
    case_id: str,
) -> Optional[FiniteVolumeAcceptanceCase]:
    return finite_volume_acceptance_case_find(case_id)


def finite_volume_regression_sample_pack_find(
    sample_id: str,
) -> Optional[FiniteVolumeRegressionSamplePack]:
    try:
        return _native_regression_sample_pack(sample_id)
    except Exception:
        pass
    return _find_by_attr(finite_volume_regression_sample_packs(), "sample_id", sample_id)


def hala_physics_fv_regression_sample_pack_find(
    sample_id: str,
) -> Optional[FiniteVolumeRegressionSamplePack]:
    return finite_volume_regression_sample_pack_find(sample_id)


def finite_volume_result_object_pack_find(
    sample_id: str,
) -> Optional[FiniteVolumeResultObjectPack]:
    try:
        result_pack, _field_cache_pack = _native_result_and_field_cache_pack(sample_id)
        return result_pack
    except Exception:
        pass
    return _find_by_attr(finite_volume_result_object_packs(), "sample_id", sample_id)


def hala_physics_fv_result_object_pack_find(
    sample_id: str,
) -> Optional[FiniteVolumeResultObjectPack]:
    return finite_volume_result_object_pack_find(sample_id)


def finite_volume_field_cache_pack_find(
    sample_id: str,
) -> Optional[FiniteVolumeFieldCachePack]:
    try:
        _result_pack, field_cache_pack = _native_result_and_field_cache_pack(sample_id)
        return field_cache_pack
    except Exception:
        pass
    return _find_by_attr(finite_volume_field_cache_packs(), "sample_id", sample_id)


def hala_physics_fv_field_cache_pack_find(
    sample_id: str,
) -> Optional[FiniteVolumeFieldCachePack]:
    return finite_volume_field_cache_pack_find(sample_id)


def finite_volume_control_volume_object_find(
    sample_id: str,
) -> Optional[FiniteVolumeControlVolumeObject]:
    try:
        result_pack, _field_cache_pack = _native_result_and_field_cache_pack(sample_id)
        return result_pack.control_volume_object
    except Exception:
        pass
    result_pack = finite_volume_result_object_pack_find(sample_id)
    return None if result_pack is None else result_pack.control_volume_object


def hala_physics_fv_control_volume_object_find(
    sample_id: str,
) -> Optional[FiniteVolumeControlVolumeObject]:
    return finite_volume_control_volume_object_find(sample_id)


def finite_volume_flux_table_find(sample_id: str) -> Optional[FiniteVolumeFluxTable]:
    try:
        _result_pack, field_cache_pack = _native_result_and_field_cache_pack(sample_id)
        return field_cache_pack.flux_table
    except Exception:
        pass
    field_cache_pack = finite_volume_field_cache_pack_find(sample_id)
    return None if field_cache_pack is None else field_cache_pack.flux_table


def hala_physics_fv_flux_table_find(sample_id: str) -> Optional[FiniteVolumeFluxTable]:
    return finite_volume_flux_table_find(sample_id)


def finite_volume_discretization_record_find(
    sample_id: str,
) -> Optional[FiniteVolumeDiscretizationRecord]:
    try:
        _result_pack, field_cache_pack = _native_result_and_field_cache_pack(sample_id)
        return field_cache_pack.discretization_record
    except Exception:
        pass
    field_cache_pack = finite_volume_field_cache_pack_find(sample_id)
    return None if field_cache_pack is None else field_cache_pack.discretization_record


def hala_physics_fv_discretization_record_find(
    sample_id: str,
) -> Optional[FiniteVolumeDiscretizationRecord]:
    return finite_volume_discretization_record_find(sample_id)


def finite_volume_interpretation_report_find(
    sample_id: str,
) -> Optional[FiniteVolumeInterpretationReport]:
    try:
        result_pack, _field_cache_pack = _native_result_and_field_cache_pack(sample_id)
        return result_pack.interpretation_report
    except Exception:
        pass
    result_pack = finite_volume_result_object_pack_find(sample_id)
    return None if result_pack is None else result_pack.interpretation_report


def hala_physics_fv_interpretation_report_find(
    sample_id: str,
) -> Optional[FiniteVolumeInterpretationReport]:
    return finite_volume_interpretation_report_find(sample_id)


def finite_volume_face_update_baseline() -> FiniteVolumeFaceUpdateBaseline:
    try:
        native_baseline = _native_face_update_baseline()
        if native_baseline is not None:
            return native_baseline
    except Exception:
        pass
    return _face_update_baseline_from_mapping(_face_update_baseline_asset())


def hala_physics_fv_face_update_baseline() -> FiniteVolumeFaceUpdateBaseline:
    return finite_volume_face_update_baseline()


def finite_volume_face_update_baseline_metrics(
) -> Tuple[FiniteVolumePerformanceMetric, ...]:
    return tuple(finite_volume_face_update_baseline().baseline_metrics)


def hala_physics_fv_face_update_baseline_metrics(
) -> Tuple[FiniteVolumePerformanceMetric, ...]:
    return finite_volume_face_update_baseline_metrics()


def finite_volume_face_update_baseline_metric_find(
    metric_id: str,
) -> Optional[FiniteVolumePerformanceMetric]:
    return _find_by_attr(
        finite_volume_face_update_baseline_metrics(),
        "metric_id",
        metric_id,
    )


def hala_physics_fv_face_update_baseline_metric_find(
    metric_id: str,
) -> Optional[FiniteVolumePerformanceMetric]:
    return finite_volume_face_update_baseline_metric_find(metric_id)


def finite_volume_hardware_promotion_evaluation() -> FiniteVolumeHardwarePromotionEvaluation:
    try:
        native_evaluation = _native_hardware_promotion_evaluation()
        if native_evaluation is not None:
            return native_evaluation
    except Exception:
        pass
    return _hardware_promotion_evaluation_from_mapping(
        _hardware_promotion_evaluation_asset()
    )


def hala_physics_fv_hardware_promotion_evaluation(
) -> FiniteVolumeHardwarePromotionEvaluation:
    return finite_volume_hardware_promotion_evaluation()


def finite_volume_hardware_promotion_candidates(
) -> Tuple[FiniteVolumeHardwarePromotionCandidate, ...]:
    return tuple(finite_volume_hardware_promotion_evaluation().promotion_candidates)


def hala_physics_fv_hardware_promotion_candidates(
) -> Tuple[FiniteVolumeHardwarePromotionCandidate, ...]:
    return finite_volume_hardware_promotion_candidates()


def finite_volume_hardware_promotion_candidate_find(
    lane: str,
) -> Optional[FiniteVolumeHardwarePromotionCandidate]:
    return _find_by_attr(
        finite_volume_hardware_promotion_candidates(),
        "lane",
        lane,
    )


def hala_physics_fv_hardware_promotion_candidate_find(
    lane: str,
) -> Optional[FiniteVolumeHardwarePromotionCandidate]:
    return finite_volume_hardware_promotion_candidate_find(lane)


def finite_volume_pack_to_json(value: Any, *, indent: int = 2) -> str:
    return json.dumps(_plain_value(value), indent=indent, ensure_ascii=False, sort_keys=True)


def hala_physics_fv_pack_to_json(value: Any, *, indent: int = 2) -> str:
    return finite_volume_pack_to_json(value, indent=indent)


def finite_volume_pack_to_jsonl(values: Sequence[Any]) -> str:
    return "\n".join(
        json.dumps(_plain_value(value), ensure_ascii=False, sort_keys=True)
        for value in values
    )


def hala_physics_fv_pack_to_jsonl(values: Sequence[Any]) -> str:
    return finite_volume_pack_to_jsonl(values)


def _safe_ratio(numerator: int, denominator: int) -> float:
    if denominator <= 0:
        return 1.0
    return float(numerator) / float(denominator)


def _collect_required_stage_categories(stage_deliverables: Sequence[FiniteVolumeStageDeliverable]) -> Tuple[str, ...]:
    categories = []
    for item in stage_deliverables:
        if item.stage != FiniteVolumeStage.FOUNDATION_FREEZE:
            continue
        if item.category not in categories:
            categories.append(item.category)
    return tuple(categories)


def _build_foundation_readiness(
    surface_packet: PythonSurfaceBackendPacket,
    stage_deliverables: Sequence[FiniteVolumeStageDeliverable],
    external_bridges: Sequence[FiniteVolumeExternalBridge],
    route_contracts: Sequence[FiniteVolumeWorkspaceRouteContract],
) -> FiniteVolumeFoundationReadiness:
    asset = _foundation_packet_asset()
    acceptance_cases = finite_volume_acceptance_suite()
    reports = [_run_finite_volume_acceptance_case_reference(case)[3] for case in acceptance_cases]
    thresholds = dict(asset.get("acceptance_thresholds", {}))
    functionality_thresholds = dict(thresholds.get("functionality_completeness", {}))
    required_entrypoints = tuple(str(item) for item in functionality_thresholds.get("required_public_entrypoints", ()))
    required_frozen_objects = tuple(str(item) for item in functionality_thresholds.get("required_frozen_objects", ()))
    required_workflows = tuple(str(item) for item in functionality_thresholds.get("required_workflows", ()))
    required_stage_categories = tuple(str(item) for item in functionality_thresholds.get("required_stage_deliverable_categories", _collect_required_stage_categories(stage_deliverables)))
    required_workspace_route_targets = tuple(
        str(item)
        for item in functionality_thresholds.get(
            "required_workspace_route_targets",
            (
                "unified_desktop_shell_workspace",
                "unified_task_scheduler",
                "unified_project_engineering_space",
            ),
        )
    )

    public_entrypoints = set(str(item) for item in surface_packet.operations)
    frozen_objects = set(str(item) for item in asset.get("frozen_objects", ()))
    required_alignment = asset.get("acceptance_thresholds", {}).get("foundation_freeze_alignment", {})
    required_object_semantic_ids = tuple(
        str(item) for item in required_alignment.get("required_object_semantic_ids", ())
    )
    required_shared_recovery_ids = tuple(
        str(item) for item in required_alignment.get("required_shared_recovery_point_ids", ())
    )
    object_semantic_ids = {item.object_id for item in finite_volume_object_semantics()}
    shared_recovery_ids = {item.recovery_id for item in finite_volume_shared_recovery_points()}
    workflows = {workflow.workflow_id for workflow in finite_volume_workflow_contracts()}
    workspace_route_targets = {
        route.target
        for route in route_contracts
        if route.public
    }
    deliverable_categories = {
        item.category
        for item in stage_deliverables
        if item.stage == FiniteVolumeStage.FOUNDATION_FREEZE
    }

    public_entrypoint_coverage_ratio = _safe_ratio(len(public_entrypoints & set(required_entrypoints)), len(required_entrypoints))
    frozen_object_coverage_ratio = _safe_ratio(len(frozen_objects & set(required_frozen_objects)), len(required_frozen_objects))
    object_semantic_coverage_ratio = _safe_ratio(
        len(object_semantic_ids & set(required_object_semantic_ids)),
        len(required_object_semantic_ids),
    )
    workflow_coverage_ratio = _safe_ratio(len(workflows & set(required_workflows)), len(required_workflows))
    deliverable_category_coverage_ratio = _safe_ratio(len(deliverable_categories & set(required_stage_categories)), len(required_stage_categories))
    workspace_route_coverage_ratio = _safe_ratio(
        len(workspace_route_targets & set(required_workspace_route_targets)),
        len(required_workspace_route_targets),
    )

    bridge_complete_count = sum(
        1
        for item in external_bridges
        if item.replacement_plan.strip() and item.exit_condition.strip()
    )
    bridge_exit_coverage_ratio = _safe_ratio(bridge_complete_count, len(external_bridges))
    shared_recovery_coverage_ratio = _safe_ratio(
        len(shared_recovery_ids & set(required_shared_recovery_ids)),
        len(required_shared_recovery_ids),
    )

    worst_balance_error = max(
        (float(report.summary_metrics.get("balance_error", 0.0)) for report in reports),
        default=0.0,
    )
    worst_overshoot = max(
        (float(report.summary_metrics.get("overshoot", 0.0)) for report in reports),
        default=0.0,
    )
    worst_undershoot = max(
        (float(report.summary_metrics.get("undershoot", 0.0)) for report in reports),
        default=0.0,
    )
    min_throughput_ratio = min(
        (float(report.summary_metrics.get("throughput_ratio", 1.0)) for report in reports),
        default=1.0,
    )

    gate_statuses = {
        "functional_object_coverage": (
            public_entrypoint_coverage_ratio >= 1.0
            and frozen_object_coverage_ratio >= 1.0
            and object_semantic_coverage_ratio >= 1.0
        ),
        "workflow_coverage": workflow_coverage_ratio >= 1.0,
        "transport_balance_and_boundedness": all(
            bool(report.gates.get("numerical_stability", False)) for report in reports
        ),
        "frozen_baseline_face_updates": all(
            bool(report.gates.get("performance_ceiling", False)) for report in reports
        ),
        "object_semantics_frozen": object_semantic_coverage_ratio >= 1.0,
        "stage_deliverable_coverage": deliverable_category_coverage_ratio >= 1.0,
        "workspace_route_coverage": workspace_route_coverage_ratio >= 1.0,
        "external_bridge_exit_plans": bridge_exit_coverage_ratio >= 1.0,
        "shared_recovery_points_frozen": shared_recovery_coverage_ratio >= 1.0,
    }
    blocking_items = tuple(key for key, value in gate_statuses.items() if not value)
    promotion_ready = not blocking_items

    diagnostics = []
    if promotion_ready:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_PHYSICS_FV_PROMOTION_READY",
                severity=DiagnosticSeverity.INFO,
                message="finite-volume foundation freeze is ready for first usable capability promotion",
                context={
                    "promotion_target": FiniteVolumeStage.FIRST_USABLE.value,
                    "minimum_throughput_ratio": min_throughput_ratio,
                },
            )
        )
    else:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_PHYSICS_FV_PROMOTION_BLOCKED",
                severity=DiagnosticSeverity.WARNING,
                message="finite-volume foundation freeze still has unresolved promotion blockers",
                context={"blocking_items": list(blocking_items)},
            )
        )

    return FiniteVolumeFoundationReadiness(
        current_stage=FiniteVolumeStage(str(asset.get("stage", FiniteVolumeStage.FOUNDATION_FREEZE.value))),
        promotion_target=FiniteVolumeStage.FIRST_USABLE,
        public_entrypoint_coverage_ratio=public_entrypoint_coverage_ratio,
        frozen_object_coverage_ratio=frozen_object_coverage_ratio,
        object_semantic_coverage_ratio=object_semantic_coverage_ratio,
        workflow_coverage_ratio=workflow_coverage_ratio,
        deliverable_category_coverage_ratio=deliverable_category_coverage_ratio,
        workspace_route_coverage_ratio=workspace_route_coverage_ratio,
        bridge_exit_coverage_ratio=bridge_exit_coverage_ratio,
        shared_recovery_coverage_ratio=shared_recovery_coverage_ratio,
        worst_balance_error=worst_balance_error,
        worst_overshoot=worst_overshoot,
        worst_undershoot=worst_undershoot,
        min_throughput_ratio=min_throughput_ratio,
        gate_statuses=gate_statuses,
        blocking_items=blocking_items,
        promotion_ready=promotion_ready,
        diagnostics=tuple(diagnostics),
    )


def hala_physics_fv_foundation_readiness() -> FiniteVolumeFoundationReadiness:
    surface_packet = _finite_volume_surface_packet()
    return _build_foundation_readiness(
        surface_packet,
        finite_volume_stage_deliverables(),
        finite_volume_external_bridges(),
        finite_volume_workspace_route_contracts(),
    )


def finite_volume_foundation_readiness() -> FiniteVolumeFoundationReadiness:
    return hala_physics_fv_foundation_readiness()


def hala_physics_fv_formal_objects() -> Tuple[FiniteVolumeFormalObject, ...]:
    return finite_volume_formal_objects()


def hala_physics_fv_object_semantics() -> Tuple[FiniteVolumeObjectSemanticContract, ...]:
    return finite_volume_object_semantics()


def hala_physics_fv_workflow_contracts() -> Tuple[FiniteVolumeWorkflowContract, ...]:
    return finite_volume_workflow_contracts()


def hala_physics_fv_acceptance_gates() -> Tuple[FiniteVolumeAcceptanceGate, ...]:
    return finite_volume_acceptance_gates()


def hala_physics_fv_template_assets() -> Tuple[FiniteVolumeTemplateAsset, ...]:
    return finite_volume_template_assets()


def hala_physics_fv_stage_deliverables() -> Tuple[FiniteVolumeStageDeliverable, ...]:
    return finite_volume_stage_deliverables()


def hala_physics_fv_external_bridges() -> Tuple[FiniteVolumeExternalBridge, ...]:
    return finite_volume_external_bridges()


def hala_physics_fv_shared_recovery_points() -> Tuple[FiniteVolumeSharedRecoveryPoint, ...]:
    return finite_volume_shared_recovery_points()


@lru_cache(maxsize=1)
def finite_volume_shared_foundation_alignment() -> FiniteVolumeSharedFoundationAlignment:
    asset = _foundation_packet_asset()
    return _shared_foundation_alignment_from_mapping(
        dict(asset.get("shared_foundation_alignment", {}))
    )


def hala_physics_fv_shared_foundation_alignment() -> FiniteVolumeSharedFoundationAlignment:
    return finite_volume_shared_foundation_alignment()


@lru_cache(maxsize=1)
def finite_volume_acceptance_thresholds() -> FiniteVolumeAcceptanceThresholds:
    asset = _foundation_packet_asset()
    return _acceptance_thresholds_from_mapping(dict(asset.get("acceptance_thresholds", {})))


def hala_physics_fv_acceptance_thresholds() -> FiniteVolumeAcceptanceThresholds:
    return finite_volume_acceptance_thresholds()


@lru_cache(maxsize=1)
def finite_volume_external_bridge_policy() -> Tuple[FiniteVolumeBridgePolicy, ...]:
    asset = _foundation_packet_asset()
    return tuple(
        _bridge_policy_from_mapping(key, value)
        for key, value in dict(asset.get("external_bridge_policy", {})).items()
    )


def hala_physics_fv_external_bridge_policy() -> Tuple[FiniteVolumeBridgePolicy, ...]:
    return finite_volume_external_bridge_policy()


def finite_volume_external_bridge_policy_find(
    bridge_id: str,
) -> Optional[FiniteVolumeBridgePolicy]:
    return _find_by_attr(
        finite_volume_external_bridge_policy(),
        "bridge_id",
        _canonical_bridge_policy_id(bridge_id),
    )


def hala_physics_fv_external_bridge_policy_find(
    bridge_id: str,
) -> Optional[FiniteVolumeBridgePolicy]:
    return finite_volume_external_bridge_policy_find(bridge_id)


def finite_volume_foundation_packet() -> FiniteVolumeFoundationPacket:
    asset = _foundation_packet_asset()
    surface_packet = _finite_volume_surface_packet()
    object_semantics = finite_volume_object_semantics()
    stage_deliverables = finite_volume_stage_deliverables()
    external_bridges = finite_volume_external_bridges()
    shared_recovery_points = finite_volume_shared_recovery_points()
    route_contracts = finite_volume_workspace_route_contracts()
    readiness = _build_foundation_readiness(surface_packet, stage_deliverables, external_bridges, route_contracts)
    diagnostics = list(surface_packet.diagnostics)
    if not _asset_path().exists():
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_PHYSICS_FV_ASSET_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="finite-volume foundation asset is missing from the physics resource bundle",
                context={"expected_path": str(_asset_path())},
            )
        )
    elif not surface_packet.native_library_loaded:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_PHYSICS_FV_NATIVE_PENDING",
                severity=DiagnosticSeverity.WARNING,
                message="finite-volume foundation objects are frozen but native bridge integration is not loaded",
                context={"integration_targets": list(asset.get("integration_targets", ()))},
            )
        )
    else:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_PHYSICS_FV_FOUNDATION_FROZEN",
                severity=DiagnosticSeverity.INFO,
                message="finite-volume foundation objects are aligned with runtime, memory, and array baselines",
            context={"runtime_alignment": list(asset.get("runtime_alignment", ()))},
        )
    )
    diagnostics.append(
        DiagnosticRecord(
            code=(
                "HALA_PHYSICS_FV_OBJECT_SEMANTICS_FROZEN"
                if object_semantics
                else "HALA_PHYSICS_FV_OBJECT_SEMANTICS_MISSING"
            ),
            severity=DiagnosticSeverity.INFO if object_semantics else DiagnosticSeverity.WARNING,
            message="finite-volume object semantics are frozen as formal contracts"
            if object_semantics
            else "finite-volume object semantics have not been frozen into formal contracts",
            context={"object_semantic_count": len(object_semantics)},
        )
    )
    diagnostics.append(
        DiagnosticRecord(
            code=(
                "HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS_FROZEN"
                if shared_recovery_points
                else "HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS_MISSING"
            ),
            severity=DiagnosticSeverity.INFO if shared_recovery_points else DiagnosticSeverity.WARNING,
            message="finite-volume shared-foundation recovery points are frozen for document-02 writeback"
            if shared_recovery_points
            else "finite-volume shared-foundation recovery points are not frozen",
            context={"shared_recovery_point_count": len(shared_recovery_points)},
        )
    )
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_PHYSICS_FV_STAGE_DELIVERABLES_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="finite-volume foundation deliverables cover function, performance, diagnostics, documentation, templates, and public samples",
            context={"deliverable_count": len(stage_deliverables)},
        )
    )
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_PHYSICS_FV_ACCEPTANCE_SAMPLES_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="finite-volume acceptance samples are frozen before first usable capability promotion",
            context={"case_ids": [item.case_id for item in finite_volume_acceptance_suite()]},
        )
    )
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_PHYSICS_FV_WHOLE_MACHINE_ROUTE_FROZEN",
            severity=DiagnosticSeverity.INFO if route_contracts else DiagnosticSeverity.WARNING,
            message="finite-volume whole-machine route contracts are frozen for workspace, scheduler, and project integration"
            if route_contracts
            else "finite-volume whole-machine route contracts are not yet frozen",
            context={
                "workspace_entry_id": str(
                    asset.get(
                        "workspace_entry_id",
                        "workspace_entry.control_volume_finite_volume_framework",
                    )
                ),
                "route_count": len(route_contracts),
            },
        )
    )
    diagnostics.extend(readiness.diagnostics)
    diagnostics.extend(
        (
            DiagnosticRecord(
                code="HALA_PHYSICS_FV_REFERENCE_ANSYS_FLUENT",
                severity=DiagnosticSeverity.INFO,
                message="Ansys Fluent is retained as a workflow reference rather than an implementation dependency",
                context={"reference_profile": "ansys_fluent_workflow_reference"},
            ),
            DiagnosticRecord(
                code="HALA_PHYSICS_FV_REFERENCE_OPENFOAM",
                severity=DiagnosticSeverity.INFO,
                message="OpenFOAM defines the capability threshold and template comparison bar only",
                context={"reference_profile": "openfoam_capability_threshold"},
            ),
            DiagnosticRecord(
                code="HALA_PHYSICS_FV_REFERENCE_COMSOL",
                severity=DiagnosticSeverity.INFO,
                message="COMSOL CFD defines the result interpretation threshold only",
                context={"reference_profile": "comsol_result_interpretation_threshold"},
            ),
        )
    )

    return FiniteVolumeFoundationPacket(
        packet=str(asset.get("packet", HALA_PHYSICS_FV_FOUNDATION_PACKET)),
        stage=FiniteVolumeStage(str(asset.get("stage", FiniteVolumeStage.FOUNDATION_FREEZE.value))),
        surface_packet=surface_packet,
        frozen_objects=tuple(str(item) for item in asset.get("frozen_objects", ())),
        public_capabilities=tuple(str(item) for item in asset.get("public_capabilities", ())),
        internal_validation_capabilities=tuple(
            str(item)
            for item in asset.get(
                "internal_validation_capabilities",
                asset.get("internal_validation_only_capabilities", ()),
            )
        ),
        capability_contracts=finite_volume_capability_contracts(),
        formal_objects=finite_volume_formal_objects(),
        object_semantics=object_semantics,
        workflows=finite_volume_workflow_contracts(),
        acceptance_gates=finite_volume_acceptance_gates(),
        template_assets=finite_volume_template_assets(),
        stage_deliverables=stage_deliverables,
        external_bridges=external_bridges,
        relationship_contracts=finite_volume_relationship_contracts(),
        shared_recovery_points=shared_recovery_points,
        promotion_rules=finite_volume_promotion_rules(),
        runtime_alignment=tuple(str(item) for item in asset.get("runtime_alignment", ())),
        integration_targets=tuple(str(item) for item in asset.get("integration_targets", ())),
        reference_profiles=tuple(str(item) for item in asset.get("reference_profiles", ())),
        shared_foundation_alignment=finite_volume_shared_foundation_alignment().to_dict(),
        acceptance_thresholds=finite_volume_acceptance_thresholds().to_dict(),
        acceptance_cases=finite_volume_acceptance_suite(),
        asset_paths=tuple(str(item) for item in asset.get("asset_paths", ())),
        hardware_evaluation_lanes=tuple(str(item) for item in asset.get("hardware_evaluation_lanes", ())),
        workspace_entry_id=str(asset.get("workspace_entry_id", "workspace_entry.control_volume_finite_volume_framework")),
        route_contracts=route_contracts,
        external_bridge_policy={
            item.bridge_id: item.policy for item in finite_volume_external_bridge_policy()
        },
        readiness=readiness,
        diagnostics=tuple(diagnostics),
    )


def hala_physics_fv_foundation_packet() -> FiniteVolumeFoundationPacket:
    return finite_volume_foundation_packet()


def finite_volume_workspace_entry(*, public_only: bool = False) -> FiniteVolumeWorkspaceEntry:
    foundation_packet = finite_volume_foundation_packet()
    entry_id = foundation_packet.workspace_entry_id
    integration_targets = foundation_packet.integration_targets
    try:
        native_entry_id, regression_samples, native_targets = _native_workspace_entry_payload(
            public_only=public_only
        )
        if native_entry_id:
            entry_id = native_entry_id
        if native_targets:
            integration_targets = native_targets
    except Exception:
        regression_samples = finite_volume_regression_sample_packs(public_only=public_only)
    diagnostics = list(foundation_packet.diagnostics)
    workflow_ids = {workflow.workflow_id for workflow in foundation_packet.workflows}
    frozen_objects = set(foundation_packet.frozen_objects)
    supported_package_kinds = {"result_object_pack", "field_cache_pack", "regression_sample_pack"}
    route_ready_count = 0
    for route in foundation_packet.route_contracts:
        route_passed = True
        if route.target not in foundation_packet.integration_targets:
            route_passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_PHYSICS_FV_ROUTE_TARGET_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="finite-volume workspace route target is outside the frozen integration targets",
                    context={"route_id": route.route_id, "target": route.target},
                )
            )
        if not set(route.required_objects).issubset(frozen_objects):
            route_passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_PHYSICS_FV_ROUTE_OBJECT_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="finite-volume workspace route requires objects outside the frozen object set",
                    context={
                        "route_id": route.route_id,
                        "required_objects": list(route.required_objects),
                    },
                )
            )
        if not set(route.workflow_ids).issubset(workflow_ids):
            route_passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_PHYSICS_FV_ROUTE_WORKFLOW_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="finite-volume workspace route references workflows outside the frozen workflow set",
                    context={"route_id": route.route_id, "workflow_ids": list(route.workflow_ids)},
                )
            )
        if not route.package_kinds:
            route_passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_PHYSICS_FV_ROUTE_PACKAGE_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="finite-volume workspace route does not declare supported package kinds",
                    context={"route_id": route.route_id},
                )
            )
        if not set(route.package_kinds).issubset(supported_package_kinds):
            route_passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_PHYSICS_FV_ROUTE_PACKAGE_KIND_UNSUPPORTED",
                    severity=DiagnosticSeverity.WARNING,
                    message="finite-volume workspace route declares a package kind outside the frozen pack set",
                    context={"route_id": route.route_id, "package_kinds": list(route.package_kinds)},
                )
            )
        if not route.workspace_entry or not route.scheduler_entry or not route.project_entry:
            route_passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_PHYSICS_FV_ROUTE_BINDING_INCOMPLETE",
                    severity=DiagnosticSeverity.WARNING,
                    message="finite-volume workspace route is missing workspace, scheduler, or project binding",
                    context={"route_id": route.route_id},
                )
            )
        for sample in regression_samples:
            if route.public and route.target not in sample.result_object_pack.workspace_targets:
                route_passed = False
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_PHYSICS_FV_ROUTE_SAMPLE_TARGET_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="finite-volume regression sample does not expose the frozen route target",
                        context={
                            "route_id": route.route_id,
                            "sample_id": sample.sample_id,
                            "target": route.target,
                        },
                    )
                )
        if route_passed:
            route_ready_count += 1
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_PHYSICS_FV_ROUTE_CONTRACT_READY",
                    severity=DiagnosticSeverity.INFO,
                    message="finite-volume workspace route contract is ready for whole-machine integration",
                    context={"route_id": route.route_id, "target": route.target},
                )
            )
    for sample in regression_samples:
        diagnostics.extend(sample.diagnostics)
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_PHYSICS_FV_WORKSPACE_ENTRY_READY",
            severity=(
                DiagnosticSeverity.INFO
                if foundation_packet.readiness.promotion_ready
                and route_ready_count == len(foundation_packet.route_contracts)
                else DiagnosticSeverity.WARNING
            ),
            message="finite-volume workspace entry is ready for desktop shell, scheduler, and project integration"
            if foundation_packet.readiness.promotion_ready
            and route_ready_count == len(foundation_packet.route_contracts)
            else "finite-volume workspace entry is present but one or more route or readiness checks are still failing",
            context={
                "entry_id": entry_id,
                "route_count": len(foundation_packet.route_contracts),
                "ready_route_count": route_ready_count,
                "regression_sample_count": len(regression_samples),
            },
        )
    )
    return FiniteVolumeWorkspaceEntry(
        entry_id=entry_id,
        foundation_packet=foundation_packet,
        route_contracts=foundation_packet.route_contracts,
        regression_samples=regression_samples,
        integration_targets=integration_targets,
        diagnostics=tuple(diagnostics),
    )


def hala_physics_fv_workspace_entry(*, public_only: bool = False) -> FiniteVolumeWorkspaceEntry:
    return finite_volume_workspace_entry(public_only=public_only)


def finite_volume_foundation_manifest() -> Dict[str, Any]:
    from hala.physics.finite_volume_assets import (
        hala_physics_fv_asset_digest,
        hala_physics_fv_asset_names,
        hala_physics_fv_asset_path,
        hala_physics_fv_topic_shell_documents,
    )

    foundation_packet = finite_volume_foundation_packet()
    workspace_entry = finite_volume_workspace_entry()
    face_update_baseline = finite_volume_face_update_baseline()
    hardware_promotion_evaluation = finite_volume_hardware_promotion_evaluation()
    result_object_packs = finite_volume_result_object_packs()
    field_cache_packs = finite_volume_field_cache_packs()
    regression_sample_packs = workspace_entry.regression_samples
    topic_shell_documents = hala_physics_fv_topic_shell_documents(
        foundation_packet.stage.value
    )
    public_sample_ids = tuple(
        sample.sample_id for sample in regression_sample_packs if sample.public
    )
    asset_inventory = tuple(
        {
            "asset": name,
            "path": hala_physics_fv_asset_path(name),
            "digest": (
                None
                if name == "finite_volume_foundation_freeze_manifest"
                else hala_physics_fv_asset_digest(name)
            ),
        }
        for name in hala_physics_fv_asset_names()
    )
    manifest_diagnostics = (
        DiagnosticRecord(
            code="HALA_PHYSICS_FV_ASSET_CATALOG_READY",
            severity=DiagnosticSeverity.INFO,
            message="finite-volume asset catalog is frozen for foundation manifest export",
            context={
                "asset_count": len(asset_inventory),
                "asset_path_count": len(foundation_packet.asset_paths),
            },
        ),
        DiagnosticRecord(
            code="HALA_PHYSICS_FV_WORKSPACE_ENTRY_READY",
            severity=DiagnosticSeverity.INFO,
            message="finite-volume workspace entry is frozen inside the foundation manifest",
            context={
                "entry_id": workspace_entry.entry_id,
                "route_count": len(workspace_entry.route_contracts),
                "public_sample_count": len(public_sample_ids),
            },
        ),
        DiagnosticRecord(
            code="HALA_PHYSICS_FV_FOUNDATION_MANIFEST_READY",
            severity=DiagnosticSeverity.INFO,
            message="finite-volume foundation manifest freezes assets, packs, and whole-machine routes in one bundle",
            context={
                "result_object_pack_count": len(result_object_packs),
                "field_cache_pack_count": len(field_cache_packs),
                "regression_sample_pack_count": len(regression_sample_packs),
                "topic_shell_document_count": len(topic_shell_documents),
            },
        ),
    )
    return {
        "packet": foundation_packet.packet,
        "stage": foundation_packet.stage.value,
        "version_semantics": HALA_PHYSICS_FV_OBJECT_VERSION_TAG,
        "foundation_packet": foundation_packet.to_dict(),
        "workspace_entry": workspace_entry.to_dict(),
        "formal_objects": _plain_value(foundation_packet.formal_objects),
        "object_semantics": _plain_value(foundation_packet.object_semantics),
        "workflow_contracts": _plain_value(foundation_packet.workflows),
        "capability_contracts": _plain_value(foundation_packet.capability_contracts),
        "acceptance_gates": _plain_value(foundation_packet.acceptance_gates),
        "acceptance_suite": _plain_value(foundation_packet.acceptance_cases),
        "stage_deliverables": _plain_value(foundation_packet.stage_deliverables),
        "external_bridges": _plain_value(foundation_packet.external_bridges),
        "relationship_contracts": _plain_value(foundation_packet.relationship_contracts),
        "shared_recovery_points": _plain_value(
            foundation_packet.shared_recovery_points
        ),
        "promotion_rules": _plain_value(foundation_packet.promotion_rules),
        "workspace_route_contracts": _plain_value(foundation_packet.route_contracts),
        "foundation_frozen_face_update_baseline": face_update_baseline.to_dict(),
        "hardware_promotion_evaluation": hardware_promotion_evaluation.to_dict(),
        "result_object_packs": _plain_value(result_object_packs),
        "field_cache_packs": _plain_value(field_cache_packs),
        "regression_sample_packs": _plain_value(regression_sample_packs),
        "topic_shell_documents": {
            topic_id: copy.deepcopy(document)
            for topic_id, document in topic_shell_documents.items()
        },
        "public_sample_ids": list(public_sample_ids),
        "integration_targets": list(foundation_packet.integration_targets),
        "asset_paths": list(foundation_packet.asset_paths),
        "asset_inventory": list(asset_inventory),
        "source_docs": {
            "python_surface": [
                "src/hala/physics/finite_volume.py",
                "src/hala/physics/finite_volume_assets.py",
                "src/hala/physics/__init__.py",
            ],
            "native_surface": [
                "csrc/legacy/physics/hala_physics_finite_volume.h",
                "csrc/legacy/physics/hala_physics_finite_volume.c",
            ],
            "rust_surface": [
                "rsrc/hala-physics/src/lib.rs",
                "rsrc/hala-physics/src/finite_volume.rs",
            ],
            "asset_surface": [
                "rsrc/hala-physics/assets/control_volume_finite_volume_foundation_freeze.json",
                "rsrc/hala-physics/foundation_packet.json",
                "rsrc/hala-physics/workspace_entry.json",
                "rsrc/hala-physics/teaching_samples/control_volume_scalar_transport.json",
                "rsrc/hala-physics/research_samples/mesh_import_boundary_reproduction.json",
                "rsrc/hala-physics/industrial_samples/regression_case_pack.json",
                "rsrc/hala-physics/performance_profiles/foundation_frozen_face_update_baseline.json",
                "rsrc/hala-physics/performance_profiles/hardware_promotion_evaluation.json",
            ],
            "validation_surface": [
                "tests/test_physics_finite_volume.py",
                "tests/test_hala_python.py",
                "tests/test_phase1_foundation.py",
            ],
        },
        "archive_targets": {
            "result_object_pack_root": "fluid_thermal_result_object_package/result_object_pack",
            "field_cache_pack_root": "solver_and_field_cache_package/field_cache_pack",
            "regression_sample_pack_root": "industrial_case_and_public_regression_package/finite_volume_sample_pack",
            "workspace_entry": "unified_desktop_shell_workspace/finite_volume_workspace_entry",
            "topic_shell_root": "topic_shells",
        },
        "shared_foundation_alignment": _plain_value(
            foundation_packet.shared_foundation_alignment
        ),
        "acceptance_thresholds": _plain_value(
            foundation_packet.acceptance_thresholds
        ),
        "hardware_evaluation_lanes": _plain_value(
            foundation_packet.hardware_evaluation_lanes
        ),
        "workspace_entry_id": foundation_packet.workspace_entry_id,
        "external_bridge_policy": dict(foundation_packet.external_bridge_policy),
        "diagnostics": _plain_value(manifest_diagnostics),
    }


def hala_physics_fv_foundation_manifest() -> Dict[str, Any]:
    return finite_volume_foundation_manifest()


__all__ = [
    "HALA_PHYSICS_FV_FOUNDATION_PACKET",
    "HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION",
    "HALA_PHYSICS_FV_OBJECT_VERSION_TAG",
    "FiniteVolumeAcceptanceCase",
    "FiniteVolumeAcceptanceGate",
    "FiniteVolumeBoundaryKind",
    "FiniteVolumeBoundarySpec",
    "FiniteVolumeCommitmentLevel",
    "FiniteVolumeCapabilityPromotionPath",
    "FiniteVolumeCapabilityContract",
    "FiniteVolumeControlVolumeObject",
    "FiniteVolumeDiscretizationRecord",
    "FiniteVolumeFluxTable",
    "FiniteVolumeBridgePolicy",
    "FiniteVolumeFieldCachePack",
    "FiniteVolumeFoundationCommitmentLedger",
    "FiniteVolumeFoundationPacket",
    "FiniteVolumeFoundationReadiness",
    "FiniteVolumeSharedFoundationAlignment",
    "FiniteVolumeFunctionalityCompletenessThresholds",
    "FiniteVolumeNumericalStabilityThresholds",
    "FiniteVolumePerformanceCeilingThresholds",
    "FiniteVolumeFoundationFreezeAlignmentThresholds",
    "FiniteVolumeAcceptanceThresholds",
    "FiniteVolumeFormalObject",
    "FiniteVolumeObjectSemanticContract",
    "FiniteVolumeGateDimension",
    "FiniteVolumeInterpretationReport",
    "FiniteVolumePromotionRule",
    "FiniteVolumeRegressionSamplePack",
    "FiniteVolumeRelationshipContract",
    "FiniteVolumeSharedRecoveryPoint",
    "FiniteVolumeResultObjectPack",
    "FiniteVolumeStage",
    "FiniteVolumeTemplateAsset",
    "FiniteVolumeStageDeliverable",
    "FiniteVolumeExternalBridge",
    "FiniteVolumeFaceUpdateBaseline",
    "FiniteVolumeHardwarePromotionCandidate",
    "FiniteVolumeHardwarePromotionEvaluation",
    "FiniteVolumePerformanceMetric",
    "FiniteVolumeWorkspaceRouteContract",
    "FiniteVolumeWorkflowContract",
    "FiniteVolumeWorkspaceEntry",
    "control_volume_object",
    "finite_volume_control_volume_object_find",
    "discretization_record",
    "finite_volume_discretization_record_find",
    "finite_volume_acceptance_gates",
    "finite_volume_acceptance_gate_find",
    "finite_volume_acceptance_suite",
    "finite_volume_acceptance_case_find",
    "finite_volume_fluid_object_modeling_and_boundary_confirmation",
    "finite_volume_capability_contracts",
    "finite_volume_capability_contract_find",
    "finite_volume_external_bridge_find",
    "finite_volume_external_bridge_policy",
    "finite_volume_external_bridge_policy_find",
    "finite_volume_commitment_diagnostic_find",
    "finite_volume_commitment_diagnostics",
    "finite_volume_commitment_promotion_path_find",
    "finite_volume_commitment_promotion_paths",
    "finite_volume_face_update_baseline",
    "finite_volume_face_update_baseline_metrics",
    "finite_volume_face_update_baseline_metric_find",
    "finite_volume_field_cache_packs",
    "finite_volume_field_cache_pack_find",
    "finite_volume_formal_objects",
    "finite_volume_formal_object_find",
    "finite_volume_flux_table_find",
    "finite_volume_interpretation_report_find",
    "finite_volume_foundation_manifest",
    "finite_volume_foundation_commitment_ledger",
    "finite_volume_foundation_packet",
    "finite_volume_foundation_readiness",
    "finite_volume_shared_foundation_alignment",
    "finite_volume_acceptance_thresholds",
    "finite_volume_hardware_promotion_candidates",
    "finite_volume_object_semantics",
    "finite_volume_object_semantic_find",
    "finite_volume_pack_to_json",
    "finite_volume_pack_to_jsonl",
    "finite_volume_promotion_rules",
    "finite_volume_promotion_rule_find",
    "finite_volume_regression_sample_pack_find",
    "finite_volume_mesh_asset_and_material_loading",
    "finite_volume_hardware_promotion_candidate_find",
    "finite_volume_hardware_promotion_evaluation",
    "finite_volume_workspace_route_contracts",
    "finite_volume_workspace_route_contract_find",
    "finite_volume_regression_sample_packs",
    "finite_volume_relationship_contracts",
    "finite_volume_relationship_contract_find",
    "finite_volume_result_object_packs",
    "finite_volume_result_object_pack_find",
    "finite_volume_solver_strategy_and_turbulence_configuration",
    "finite_volume_shared_recovery_points",
    "finite_volume_shared_recovery_point_find",
    "finite_volume_stage_deliverables",
    "finite_volume_stage_deliverable_find",
    "finite_volume_template_assets",
    "finite_volume_template_asset_find",
    "finite_volume_external_bridges",
    "finite_volume_workflow_contracts",
    "finite_volume_workflow_contract_find",
    "finite_volume_workspace_entry",
    "hala_physics_fv_acceptance_gates",
    "hala_physics_fv_acceptance_gate_find",
    "hala_physics_fv_acceptance_suite",
    "hala_physics_fv_acceptance_case_find",
    "hala_physics_fv_capability_contract_find",
    "hala_physics_fv_capability_contracts",
    "hala_physics_fv_control_volume_object",
    "hala_physics_fv_control_volume_object_find",
    "hala_physics_fv_discretization_record",
    "hala_physics_fv_discretization_record_find",
    "hala_physics_fv_external_bridges",
    "hala_physics_fv_external_bridge_find",
    "hala_physics_fv_external_bridge_policy",
    "hala_physics_fv_external_bridge_policy_find",
    "hala_physics_fv_commitment_diagnostic_find",
    "hala_physics_fv_commitment_diagnostics",
    "hala_physics_fv_commitment_promotion_path_find",
    "hala_physics_fv_commitment_promotion_paths",
    "hala_physics_fv_face_update_baseline",
    "hala_physics_fv_face_update_baseline_metrics",
    "hala_physics_fv_face_update_baseline_metric_find",
    "hala_physics_fv_field_cache_pack_find",
    "hala_physics_fv_field_cache_packs",
    "hala_physics_fv_fluid_object_modeling_and_boundary_confirmation",
    "hala_physics_fv_flux_table",
    "hala_physics_fv_flux_table_find",
    "hala_physics_fv_formal_object_find",
    "hala_physics_fv_formal_objects",
    "hala_physics_fv_foundation_manifest",
    "hala_physics_fv_foundation_commitment_ledger",
    "hala_physics_fv_foundation_packet",
    "hala_physics_fv_foundation_readiness",
    "hala_physics_fv_shared_foundation_alignment",
    "hala_physics_fv_acceptance_thresholds",
    "hala_physics_fv_hardware_promotion_candidates",
    "hala_physics_fv_hardware_promotion_candidate_find",
    "hala_physics_fv_hardware_promotion_evaluation",
    "hala_physics_fv_interpretation_report",
    "hala_physics_fv_interpretation_report_find",
    "hala_physics_fv_object_semantic_find",
    "hala_physics_fv_object_semantics",
    "hala_physics_fv_pack_to_json",
    "hala_physics_fv_pack_to_jsonl",
    "hala_physics_fv_promotion_rule_find",
    "hala_physics_fv_promotion_rules",
    "hala_physics_fv_regression_sample_pack_find",
    "hala_physics_fv_regression_sample_packs",
    "hala_physics_fv_relationship_contract_find",
    "hala_physics_fv_relationship_contracts",
    "hala_physics_fv_result_object_pack_find",
    "hala_physics_fv_result_object_packs",
    "hala_physics_fv_run_acceptance_case",
    "hala_physics_fv_mesh_asset_and_material_loading",
    "hala_physics_fv_shared_recovery_point_find",
    "hala_physics_fv_shared_recovery_points",
    "hala_physics_fv_solver_strategy_and_turbulence_configuration",
    "hala_physics_fv_stage_deliverable_find",
    "hala_physics_fv_stage_deliverables",
    "hala_physics_fv_template_asset_find",
    "hala_physics_fv_template_assets",
    "hala_physics_fv_workflow_contract_find",
    "hala_physics_fv_workflow_contracts",
    "hala_physics_fv_workspace_entry",
    "hala_physics_fv_workspace_route_contract_find",
    "hala_physics_fv_workspace_route_contracts",
    "flux_table",
    "interpretation_report",
    "run_finite_volume_acceptance_case",
]
