from __future__ import annotations

from copy import deepcopy
from dataclasses import asdict, dataclass, is_dataclass
from enum import Enum
from functools import lru_cache
import json
from pathlib import Path
from typing import Any, Dict, Mapping, Optional, Tuple

from hala._paths import hala_project_root
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity

from hala.control.formal import (
    ClassicControlAssetPackage,
    FORMAL_VERSION,
    RESULT_OBJECT_PACKAGE,
    TUNING_CACHE_PACKAGE,
    REGRESSION_SAMPLE_PACKAGE,
    describe_acceptance_note,
    load_formal_asset_package,
    make_foundation_case_package,
    validate_formal_asset_package,
)


CLASSIC_CONTROL_FOUNDATION_PACKET = "P15-CLASSIC-CONTROL-FOUNDATION-001"
CLASSIC_CONTROL_OBJECT_SCHEMA_VERSION = FORMAL_VERSION
CLASSIC_CONTROL_OBJECT_VERSION_TAG = FORMAL_VERSION
CLASSIC_CONTROL_TEACHING_CASE_ID = "classic_control_teaching_case_v1"
CLASSIC_CONTROL_FREQUENCY_RESEARCH_CASE_ID = "classic_control_frequency_research_case_v1"
CLASSIC_CONTROL_RESULT_OBJECT_CASE_ID = "classic_control_result_object_case_v1"
CLASSIC_CONTROL_TUNING_CACHE_CASE_ID = "classic_control_tuning_cache_case_v1"
CLASSIC_CONTROL_PUBLIC_CASE_IDS = (
    CLASSIC_CONTROL_TEACHING_CASE_ID,
    CLASSIC_CONTROL_FREQUENCY_RESEARCH_CASE_ID,
    CLASSIC_CONTROL_RESULT_OBJECT_CASE_ID,
    CLASSIC_CONTROL_TUNING_CACHE_CASE_ID,
)

_CLASSIC_CONTROL_PUBLIC_OPERATIONS = (
    "freeze_control_object",
    "freeze_frequency_response_record",
    "freeze_stability_margin_archive",
    "freeze_explanation_report",
    "evaluate_acceptance_gate",
    "validate_formal_asset_package",
    "build_result_object_package",
    "build_tuning_cache_package",
    "build_regression_sample_package",
    "make_foundation_case_package",
    "make_teaching_example_package",
    "make_frequency_research_package",
    "make_result_object_foundation_package",
    "make_tuning_cache_foundation_package",
    "classic_control_surface_packet",
    "classic_control_acceptance_gates",
    "classic_control_acceptance_gate_spec_find",
    "classic_control_acceptance_cases",
    "classic_control_acceptance_case_find",
    "classic_control_acceptance_case_report",
    "classic_control_acceptance_case_reports",
    "classic_control_acceptance_case_report_format",
    "classic_control_write_acceptance_case_report_document",
    "classic_control_acceptance_evaluation",
    "classic_control_acceptance_evaluation_format",
    "classic_control_write_acceptance_evaluation_document",
    "classic_control_public_acceptance_surfaces",
    "classic_control_public_acceptance_surface_find",
    "classic_control_diagnostic_contract",
    "classic_control_diagnostic_contract_id",
    "classic_control_diagnostic_contract_version",
    "classic_control_diagnostic_formal_object_tags",
    "classic_control_diagnostic_acceptance_notes",
    "classic_control_diagnostic_shared_foundation_tags",
    "classic_control_diagnostic_workspace_entry_tags",
    "classic_control_diagnostic_workspace_route_tags",
    "classic_control_diagnostic_whole_machine_entry_targets",
    "classic_control_diagnostic_workspace_entry_routes",
    "classic_control_validate_diagnostic_contract",
    "classic_control_capability_commitments",
    "classic_control_capability_commitment_find",
    "classic_control_relationship_contracts",
    "classic_control_relationship_contract_find",
    "classic_control_delivery_checklist",
    "classic_control_delivery_checklist_item_find",
    "classic_control_user_role_profiles",
    "classic_control_user_role_profile_find",
    "classic_control_external_bridge_policy",
    "classic_control_external_bridges",
    "classic_control_external_bridge_find",
    "classic_control_performance_profile",
    "classic_control_performance_profile_id",
    "classic_control_performance_measurement_policy",
    "classic_control_performance_baseline_cases",
    "classic_control_performance_baseline_case",
    "classic_control_performance_baseline_case_find",
    "classic_control_shared_foundation_reuse_points",
    "classic_control_shared_foundation_reuse_point_find",
    "classic_control_reference_profiles",
    "classic_control_foundation_backflow_targets",
    "classic_control_foundation_freeze_gate_report",
    "classic_control_foundation_freeze_gate_report_format",
    "classic_control_write_foundation_freeze_gate_report_document",
    "classic_control_foundation_freeze_ready",
    "classic_control_public_capabilities",
    "classic_control_internal_validation_capabilities",
    "classic_control_frozen_objects",
    "classic_control_integration_targets",
    "classic_control_foundation_asset_names",
    "classic_control_asset_paths",
    "classic_control_frozen_asset_descriptors",
    "classic_control_frozen_asset_descriptor_find",
    "classic_control_frozen_asset_text",
    "classic_control_formal_asset_packs",
    "classic_control_formal_asset_pack_find",
    "classic_control_formal_objects",
    "classic_control_formal_object_find",
    "classic_control_workflow_contracts",
    "classic_control_workflow_contract_find",
    "classic_control_foundation_packet",
    "classic_control_workspace_entry_asset_path",
    "classic_control_reference_alignment",
    "classic_control_hardware_evaluation_lanes",
    "classic_control_first_usable_readiness_report",
    "classic_control_first_usable_readiness_report_format",
    "classic_control_write_first_usable_readiness_report_document",
    "classic_control_foundation_source_docs",
    "classic_control_foundation_writeback_documents",
    "classic_control_foundation_writeback_document",
    "classic_control_foundation_asset_documents",
    "classic_control_foundation_asset_document",
    "classic_control_foundation_asset_document_read",
    "classic_control_foundation_asset_status",
    "classic_control_verify_foundation_assets",
    "classic_control_foundation_asset_sync_report_format",
    "classic_control_write_foundation_asset_sync_report_document",
    "classic_control_write_foundation_asset_document",
    "classic_control_write_foundation_writeback_document",
    "classic_control_write_foundation_writeback_documents",
    "classic_control_workspace_entry_routes",
    "classic_control_workspace_route_contracts",
    "classic_control_workspace_route_contract_find",
    "classic_control_foundation_workspace_entry_format",
    "classic_control_template_assets",
    "classic_control_template_asset",
    "classic_control_template_asset_find",
    "classic_control_public_sample_packages",
    "classic_control_public_sample_package",
    "classic_control_public_sample_package_find",
    "classic_control_load_frozen_sample_package",
    "classic_control_promotion_rules",
    "classic_control_promotion_rule_find",
    "classic_control_stage_deliverables",
    "classic_control_stage_deliverable",
    "classic_control_stage_deliverable_find",
    "classic_control_foundation_workspace_entry",
    "classic_control_write_foundation_workspace_entry_document",
    "classic_control_foundation_manifest_format",
    "classic_control_write_foundation_assets",
    "classic_control_write_foundation_manifest_document",
    "classic_control_foundation_manifest",
)

_SHARED_FOUNDATION_ALIGNMENT_KEYS_BY_OWNER = {
    "unified_runtime_and_error_model": "runtime_error_model",
    "unified_memory_allocator_and_object_pool": "allocator_and_object_pool",
    "array_tensor_and_sparse_container": "array_tensor_sparse_container",
    "numeric_and_special_function_core": "numeric_special_core",
}

_CLASSIC_CONTROL_INTERNAL_ACCEPTANCE_GATE_IDS = {
    "classic_control_package_path_gate",
}

_CLASSIC_CONTROL_FIRST_USABLE_TARGET_STAGE_FOCUS = (
    "promote result-object and tuning-cache packages while retiring "
    "workflow-reference and legacy bridge lanes before first usable capability"
)


class ClassicControlStage(str, Enum):
    FOUNDATION_FREEZE = "foundation_freeze"
    FIRST_USABLE_CAPABILITY = "first_usable_capability"
    CROSS_MODULE_COORDINATION = "cross_module_coordination"
    PERFORMANCE_CLOSURE = "performance_closure"


class ClassicControlCommitmentLevel(str, Enum):
    INTERNAL_VALIDATION = "internal_validation"
    PUBLIC_FREEZE = "public_freeze"
    MAINLINE_READY = "mainline_ready"


class ClassicControlGateDimension(str, Enum):
    FUNCTIONAL_COMPLETENESS = "functional_completeness"
    NUMERIC_STABILITY = "numeric_stability"
    PERFORMANCE_CEILING = "performance_ceiling"


class ClassicControlCapabilityDisposition(str, Enum):
    PUBLIC_COMMITMENT = "public_commitment"
    INTERNAL_VALIDATION_ONLY = "internal_validation_only"
    FREEZE_GATE = "freeze_gate"


class ClassicControlRelationshipType(str, Enum):
    WORKFLOW_SERVICE = "workflow_service"
    WORKFLOW_REFERENCE = "workflow_reference"
    SHARED_FOUNDATION_DEPENDENCY = "shared_foundation_dependency"
    WHOLE_MACHINE_INTEGRATION = "whole_machine_integration"


class ClassicControlDeliveryCategory(str, Enum):
    FUNCTION = "function"
    PERFORMANCE = "performance"
    DIAGNOSTICS = "diagnostics"
    DOCUMENTATION = "documentation"
    TEMPLATES = "templates"
    PUBLIC_SAMPLES = "public_samples"
    INTEGRATION = "integration"


_REQUIRED_RELATIONSHIP_COUNTERPARTS = (
    "control_object_model_boundary_confirm",
    "object_loading_identification_data_prepare",
    "controller_selection_tuning_config",
    "MATLAB Control System Toolbox",
    "unified_runtime_and_error_model",
    "unified_memory_allocator_and_object_pool",
    "array_tensor_and_sparse_container",
    "numeric_and_special_function_core",
    "whole_machine_shell_scheduler_project_space",
)

_REQUIRED_DELIVERY_CATEGORIES = (
    ClassicControlDeliveryCategory.FUNCTION,
    ClassicControlDeliveryCategory.PERFORMANCE,
    ClassicControlDeliveryCategory.DIAGNOSTICS,
    ClassicControlDeliveryCategory.DOCUMENTATION,
    ClassicControlDeliveryCategory.TEMPLATES,
    ClassicControlDeliveryCategory.PUBLIC_SAMPLES,
    ClassicControlDeliveryCategory.INTEGRATION,
)

_REQUIRED_ROLE_IDS = (
    "control_system_algorithm_engineer",
    "control_system_application_researcher",
)

_REQUIRED_PACKAGE_KINDS = (
    RESULT_OBJECT_PACKAGE,
    TUNING_CACHE_PACKAGE,
    REGRESSION_SAMPLE_PACKAGE,
)

_CLASSIC_CONTROL_FROZEN_ASSET_ID_BY_PATH = {
    "rsrc/hala-control/assets/classic_control_foundation_freeze.json": "foundation_packet",
    "rsrc/hala-control/assets/classic_control_default_acceptance.json": "default_acceptance",
    "rsrc/hala-control/assets/classic_control_diagnostic_contract.json": "diagnostic_contract",
    "rsrc/hala-control/assets/classic_control_performance_profile.json": "performance_profile",
    "rsrc/hala-control/assets/classic_control_teaching_template.json": "teaching_template",
    "rsrc/hala-control/assets/classic_control_frequency_research_template.json": "frequency_research_template",
    "rsrc/hala-control/workspace-entry/classic_control_workspace_entry.json": "workspace_entry",
    "rsrc/hala-control/assets/classic_control_teaching_case_package.json": "teaching_case_package",
    "rsrc/hala-control/assets/classic_control_frequency_research_case_package.json": "frequency_research_case_package",
    "rsrc/hala-control/assets/classic_control_result_object_case_package.json": "result_object_case_package",
    "rsrc/hala-control/assets/classic_control_tuning_cache_case_package.json": "tuning_cache_case_package",
}


@dataclass(frozen=True)
class ClassicControlFrozenAssetDescriptor:
    asset_id: str
    file_asset: str


@dataclass(frozen=True)
class ClassicControlFormalObject:
    object_id: str
    display_name: str
    asset_path: str
    commitment: ClassicControlCommitmentLevel
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]


@dataclass(frozen=True)
class ClassicControlFormalAssetPack:
    pack_id: str
    display_name: str
    asset_path: str
    commitment: ClassicControlCommitmentLevel
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]


@dataclass(frozen=True)
class ClassicControlWorkflowContract:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    commitment: ClassicControlCommitmentLevel


@dataclass(frozen=True)
class ClassicControlAcceptanceGateSpec:
    gate_id: str
    dimension: ClassicControlGateDimension
    metric_id: str
    comparator: str
    threshold: float
    unit: str
    evidence_assets: Tuple[str, ...]


@dataclass(frozen=True)
class ClassicControlAcceptanceCase:
    case_id: str
    stage: ClassicControlStage
    package_kind: str
    scenario: str
    title: str
    description: str
    workflow_role: str
    template_id: str
    builder: str
    asset_path: str
    workflow_lanes: Tuple[str, ...]
    gate_ids: Tuple[str, ...]
    public: bool


@dataclass(frozen=True)
class ClassicControlTemplateAsset:
    template_id: str
    scenario: str
    workflow_id: str
    asset_path: str
    commitment: ClassicControlCommitmentLevel
    reference_profile: str
    builder: str


@dataclass(frozen=True)
class ClassicControlStageDeliverable:
    deliverable_id: str
    category: str
    asset_path: str
    stage: ClassicControlStage
    commitment: ClassicControlCommitmentLevel
    audience: Tuple[str, ...]


@dataclass(frozen=True)
class ClassicControlCapabilityCommitment:
    capability_id: str
    display_name: str
    covered_capabilities: Tuple[str, ...]
    commitment: ClassicControlCommitmentLevel
    current_stage: ClassicControlStage
    mainline_decision_stage: ClassicControlStage
    disposition: ClassicControlCapabilityDisposition
    served_workflows: Tuple[str, ...]
    evidence_assets: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    summary: str


@dataclass(frozen=True)
class ClassicControlRelationshipContract:
    relationship_id: str
    counterpart_id: str
    relationship_type: ClassicControlRelationshipType
    summary: str
    evidence_assets: Tuple[str, ...]


@dataclass(frozen=True)
class ClassicControlDeliveryChecklistItem:
    delivery_id: str
    category: ClassicControlDeliveryCategory
    commitment: ClassicControlCommitmentLevel
    asset_paths: Tuple[str, ...]
    acceptance_gates: Tuple[str, ...]
    ready: bool
    summary: str


@dataclass(frozen=True)
class ClassicControlUserRoleProfile:
    role_id: str
    display_name: str
    working_mode: str
    served_workflows: Tuple[str, ...]
    required_capabilities: Tuple[str, ...]
    evidence_assets: Tuple[str, ...]
    summary: str


@dataclass(frozen=True)
class ClassicControlExternalBridge:
    bridge_id: str
    upstream: str
    scope: str
    commitment: ClassicControlCommitmentLevel
    replacement_plan: str
    exit_condition: str


@dataclass(frozen=True)
class ClassicControlPromotionRule:
    capability_id: str
    current_commitment: ClassicControlCommitmentLevel
    target_commitment: ClassicControlCommitmentLevel
    target_stage: str
    condition: str


@dataclass(frozen=True)
class ClassicControlSharedFoundationReusePoint:
    reuse_id: str
    foundation_owner: str
    foundation_asset: str
    reuse_kind: str
    purpose: str
    required_objects: Tuple[str, ...]
    workflow_lanes: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    writeback_target: str
    commitment: ClassicControlCommitmentLevel


@dataclass(frozen=True)
class ClassicControlWorkspaceEntryRoute:
    route_id: str
    display_name: str
    target: str
    package_kinds: Tuple[str, ...]
    required_objects: Tuple[str, ...]
    commitment: ClassicControlCommitmentLevel
    project_space_family: str
    scheduler_lane: str
    public: bool


@dataclass(frozen=True)
class ClassicControlDiagnosticRoute:
    route_id: str
    target: str


@dataclass(frozen=True)
class ClassicControlDiagnosticContract:
    contract_id: str
    stage: ClassicControlStage
    version: str
    shared_foundation_tags: Tuple[str, ...]
    formal_object_tags: Dict[str, Tuple[str, ...]]
    acceptance_notes: Tuple[str, ...]
    workspace_entry_id: str
    workspace_entry_tags: Tuple[str, ...]
    workspace_route_tags: Tuple[str, ...]
    whole_machine_entry_targets: Tuple[str, ...]
    workspace_entry_routes: Tuple[ClassicControlDiagnosticRoute, ...]

    @property
    def required_note_codes(self) -> Tuple[str, ...]:
        return self.acceptance_notes

    def to_dict(self) -> Dict[str, Any]:
        return _plain_value(self)


@dataclass(frozen=True)
class ClassicControlPublicSamplePackage:
    sample_id: str
    title: str
    workflow_role: str
    package_kind: str
    description: str
    asset_path: str
    resolved_asset_path: str
    asset_source: str
    frozen_asset_present: bool
    frozen_package_id: Optional[str]
    template_id: str
    scenario: str
    result_package: ClassicControlAssetPackage
    diagnostics: Tuple[DiagnosticRecord, ...]

    @property
    def package(self) -> ClassicControlAssetPackage:
        return self.result_package

    @property
    def uses_frozen_asset(self) -> bool:
        return self.asset_source == "frozen_asset"


@dataclass(frozen=True)
class ClassicControlPublicAcceptanceSurface:
    case_id: str
    title: str
    package_kind: str
    package_id: str
    template_id: str
    asset_path: str
    workspace_entry_id: str
    route_ids: Tuple[str, ...]
    route_targets: Tuple[str, ...]
    failing_gate_ids: Tuple[str, ...]
    passed: bool
    metrics: Dict[str, float]

    @property
    def route_count(self) -> int:
        return len(self.route_ids)

    def to_dict(self) -> Dict[str, Any]:
        return _plain_value(self)


@dataclass(frozen=True)
class ClassicControlPerformanceBaselineCase:
    case_id: str
    package_id: str
    build_time_ms: float
    functional_completeness: float
    numeric_stability: float
    frequency_points: int

    def to_dict(self) -> Dict[str, Any]:
        return _plain_value(self)


@dataclass(frozen=True)
class ClassicControlPerformanceProfile:
    profile_id: str
    stage: ClassicControlStage
    version: str
    measurement_policy: str
    acceptance_targets: Dict[str, float]
    baseline_cases: Tuple[ClassicControlPerformanceBaselineCase, ...]
    hardware_evaluation_lanes: Tuple[str, ...]

    @property
    def minimum_functional_completeness(self) -> float:
        return float(self.acceptance_targets.get("minimum_functional_completeness", 0.0))

    @property
    def minimum_numeric_stability(self) -> float:
        return float(self.acceptance_targets.get("minimum_numeric_stability", 0.0))

    @property
    def maximum_build_time_ms(self) -> float:
        return float(self.acceptance_targets.get("maximum_build_time_ms", 0.0))

    @property
    def minimum_frequency_points(self) -> int:
        return int(self.acceptance_targets.get("minimum_frequency_points", 0))

    def to_dict(self) -> Dict[str, Any]:
        return _plain_value(self)


@dataclass(frozen=True)
class ClassicControlDiagnosticContractEvaluation:
    package_id: str
    package_kind: str
    passed: bool
    missing_tags: Dict[str, Tuple[str, ...]]
    unexpected_tags: Dict[str, Tuple[str, ...]]
    invalid_acceptance_notes: Tuple[str, ...]
    missing_entry_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _plain_value(self)


@dataclass(frozen=True)
class ClassicControlAcceptanceCaseReport:
    case: ClassicControlAcceptanceCase
    result_package: ClassicControlAssetPackage
    frozen_package_path: str
    frozen_package_id: Optional[str]
    metrics: Dict[str, float]
    diagnostics: Tuple[DiagnosticRecord, ...]
    passed: bool

    @property
    def package(self) -> ClassicControlAssetPackage:
        return self.result_package


@dataclass(frozen=True)
class ClassicControlAcceptanceEvaluation:
    metrics: Dict[str, float]
    case_reports: Tuple[ClassicControlAcceptanceCaseReport, ...]
    passed: bool
    failing_gate_ids: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _plain_value(self)


@dataclass(frozen=True)
class ClassicControlFirstUsableReadinessReport:
    packet_id: str
    current_stage: ClassicControlStage
    target_stage: ClassicControlStage
    target_stage_focus: str
    status: str
    foundation_ready: bool
    acceptance_all_passed: bool
    workflow_coverage_ratio: float
    package_kind_coverage_ratio: float
    frozen_asset_ready_ratio: float
    public_case_pass_ratio: float
    public_capability_count: int
    internal_validation_capability_count: int
    deliverable_count: int
    external_bridge_count: int
    integration_target_count: int
    reference_profile_count: int
    pending_promotion_capability_ids: Tuple[str, ...]
    pending_promotion_capability_count: int
    blocking_bridge_ids: Tuple[str, ...]
    blocking_bridge_count: int
    missing_delivery_categories: Tuple[str, ...]
    missing_delivery_category_count: int
    blocking_reasons: Tuple[str, ...]
    blocking_reason_count: int

    @property
    def ready(self) -> bool:
        return self.status == "ready"

    def to_dict(self) -> Dict[str, Any]:
        return _plain_value(self)


@dataclass(frozen=True)
class ClassicControlCapabilityPromotionStatus:
    capability_id: str
    current_commitment: ClassicControlCommitmentLevel
    target_commitment: ClassicControlCommitmentLevel
    target_stage: str
    condition: str
    status: str
    blocking_reasons: Tuple[str, ...]
    blocking_bridge_ids: Tuple[str, ...]

    @property
    def ready(self) -> bool:
        return self.status == "ready_to_promote"

    def to_dict(self) -> Dict[str, Any]:
        return _plain_value(self)


@dataclass(frozen=True)
class ClassicControlFoundationFreezeGateReport:
    packet_id: str
    stage: ClassicControlStage
    ready: bool
    check_results: Dict[str, bool]
    failed_check_ids: Tuple[str, ...]
    metrics: Dict[str, float]
    diagnostics: Tuple[DiagnosticRecord, ...]

    @property
    def status(self) -> str:
        return "ready" if self.ready else "blocked"

    @property
    def check_count(self) -> int:
        return len(self.check_results)

    @property
    def passed_check_count(self) -> int:
        return sum(1 for passed in self.check_results.values() if passed)

    @property
    def failed_check_count(self) -> int:
        return len(self.failed_check_ids)

    def to_dict(self) -> Dict[str, Any]:
        payload = _plain_value(self)
        payload.update(
            {
                "status": self.status,
                "check_count": self.check_count,
                "passed_check_count": self.passed_check_count,
                "failed_check_count": self.failed_check_count,
            }
        )
        return payload


@dataclass(frozen=True)
class ClassicControlAssetStatus:
    asset_path: str
    resolved_path: str
    exists: bool
    in_sync: bool
    drift_fields: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _plain_value(self)


@dataclass(frozen=True)
class ClassicControlAssetSyncReport:
    root_path: str
    checked_assets: int
    in_sync: bool
    missing_assets: Tuple[str, ...]
    drifted_assets: Tuple[str, ...]
    asset_statuses: Tuple[ClassicControlAssetStatus, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _plain_value(self)


@dataclass(frozen=True)
class ClassicControlFoundationWorkspaceEntry:
    entry_id: str
    foundation_packet: "ClassicControlFoundationPacket"
    route_contracts: Tuple[ClassicControlWorkspaceEntryRoute, ...]
    public_sample_packages: Tuple[ClassicControlPublicSamplePackage, ...]
    template_assets: Tuple[ClassicControlTemplateAsset, ...]
    acceptance_evaluation: ClassicControlAcceptanceEvaluation
    asset_inventory: Dict[str, Dict[str, Any]]
    integration_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    @property
    def workspace_entry_id(self) -> str:
        return self.entry_id

    @property
    def asset_path(self) -> str:
        return self.foundation_packet.workspace_entry_asset_path

    @property
    def routes(self) -> Tuple[ClassicControlWorkspaceEntryRoute, ...]:
        return self.route_contracts

    @property
    def ready(self) -> bool:
        return _workspace_entry_ready(
            self.foundation_packet,
            self.route_contracts,
            self.public_sample_packages,
            self.acceptance_evaluation,
        )

    def to_workspace_record(self) -> Dict[str, Any]:
        route_contracts = _plain_value(self.route_contracts)
        public_acceptance_surfaces = _public_acceptance_surfaces(
            case_reports=self.acceptance_evaluation.case_reports,
            public_sample_packages=self.public_sample_packages,
            route_contracts=self.route_contracts,
            workspace_entry_id=self.entry_id,
        )
        diagnostics = [
            item
            for item in _plain_value(self.diagnostics)
            if item.get("code")
            in {
                "HALA_CONTROL_FOUNDATION_FROZEN",
                "HALA_CONTROL_ACCEPTANCE_GATE_PASSED",
                "HALA_CONTROL_WORKSPACE_ROUTE_READY",
                "HALA_CONTROL_WORKSPACE_ENTRY_READY",
            }
        ]
        supported_package_kinds = sorted(
            {
                package_kind
                for route in self.route_contracts
                for package_kind in route.package_kinds
            }
        )
        return {
            "entry_id": self.entry_id,
            "workspace_entry_id": self.workspace_entry_id,
            "asset_path": self.asset_path,
            "foundation_packet_asset": self.foundation_packet.foundation_packet_asset_path,
            "diagnostic_contract_asset": self.foundation_packet.diagnostic_contract_asset_path,
            "acceptance_profile_asset": self.foundation_packet.acceptance_profile_asset_path,
            "performance_profile_asset": self.foundation_packet.performance_profile_asset_path,
            "integration_targets": list(self.integration_targets),
            "route_count": len(self.route_contracts),
            "public_sample_count": len(self.public_sample_packages),
            "route_contracts": route_contracts,
            "routes": route_contracts,
            "public_sample_packages": [
                {
                    "sample_id": sample.sample_id,
                    "title": sample.title,
                    "description": sample.description,
                    "workflow_role": sample.workflow_role,
                    "package_kind": sample.package_kind,
                    "asset_path": sample.asset_path,
                    "template_id": sample.template_id,
                    "scenario": sample.scenario,
                    "required_objects": list(self.foundation_packet.frozen_objects),
                    "integration_targets": list(sample.result_package.entry_targets),
                }
                for sample in self.public_sample_packages
            ],
            "acceptance_evaluation": {
                "public_only": True,
                "passed": self.acceptance_evaluation.passed,
                "case_report_count": len(public_acceptance_surfaces),
                "failing_gate_ids": list(self.acceptance_evaluation.failing_gate_ids),
                "metrics": dict(self.acceptance_evaluation.metrics),
            },
            "public_acceptance_surface_count": len(public_acceptance_surfaces),
            "public_acceptance_surfaces": [
                surface.to_dict() for surface in public_acceptance_surfaces
            ],
            "template_assets": _plain_value(self.template_assets),
            "ready": self.ready,
            "status": "ready" if self.ready else "pending",
            "acceptance_gate_ids": [
                gate.gate_id for gate in classic_control_acceptance_gates()
            ],
            "acceptance_case_ids": [
                sample.sample_id for sample in self.public_sample_packages
            ],
            "supported_package_kinds": supported_package_kinds,
            "diagnostics": diagnostics,
        }

    def to_dict(self) -> Dict[str, Any]:
        payload = _plain_value(self)
        payload.update(
            {
                "workspace_entry_id": self.workspace_entry_id,
                "asset_path": self.asset_path,
                "route_count": len(self.route_contracts),
                "public_sample_count": len(self.public_sample_packages),
                "routes": _plain_value(self.route_contracts),
                "ready": self.ready,
                "status": "ready" if self.ready else "pending",
            }
        )
        payload["foundation_packet"] = self.foundation_packet.to_dict()
        return payload


@dataclass(frozen=True)
class ClassicControlFoundationPacket:
    packet: str
    stage: ClassicControlStage
    surface_packet: "ClassicControlSurfacePacket"
    version_semantics: str
    frozen_objects: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    formal_objects: Tuple[ClassicControlFormalObject, ...]
    formal_asset_packs: Tuple[ClassicControlFormalAssetPack, ...]
    workflows: Tuple[ClassicControlWorkflowContract, ...]
    acceptance_gates: Tuple[ClassicControlAcceptanceGateSpec, ...]
    acceptance_cases: Tuple[ClassicControlAcceptanceCase, ...]
    template_assets: Tuple[ClassicControlTemplateAsset, ...]
    stage_deliverables: Tuple[ClassicControlStageDeliverable, ...]
    capability_commitments: Tuple[ClassicControlCapabilityCommitment, ...]
    relationship_contracts: Tuple[ClassicControlRelationshipContract, ...]
    delivery_checklist: Tuple[ClassicControlDeliveryChecklistItem, ...]
    user_role_profiles: Tuple[ClassicControlUserRoleProfile, ...]
    external_bridges: Tuple[ClassicControlExternalBridge, ...]
    external_bridge_policy: Dict[str, str]
    promotion_rules: Tuple[ClassicControlPromotionRule, ...]
    shared_foundation_reuse_points: Tuple[ClassicControlSharedFoundationReusePoint, ...]
    acceptance_evaluation: ClassicControlAcceptanceEvaluation
    public_sample_packages: Tuple[ClassicControlPublicSamplePackage, ...]
    workspace_entry_id: str
    workspace_entry_asset_path: str
    route_contracts: Tuple[ClassicControlWorkspaceEntryRoute, ...]
    asset_paths: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    shared_foundation_alignment: Dict[str, str]
    reference_profiles: Tuple[str, ...]
    reference_alignment: Dict[str, Any]
    foundation_backflow_targets: Tuple[str, ...]
    hardware_evaluation_lanes: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    @property
    def foundation_packet_asset_path(self) -> str:
        return _asset_path_by_suffix(
            self.asset_paths,
            "classic_control_foundation_freeze.json",
            "rsrc/hala-control/assets/classic_control_foundation_freeze.json",
        )

    @property
    def diagnostic_contract_asset_path(self) -> str:
        return _asset_path_by_suffix(
            self.asset_paths,
            "classic_control_diagnostic_contract.json",
            "rsrc/hala-control/assets/classic_control_diagnostic_contract.json",
        )

    @property
    def acceptance_profile_asset_path(self) -> str:
        return _asset_path_by_suffix(
            self.asset_paths,
            "classic_control_default_acceptance.json",
            "rsrc/hala-control/assets/classic_control_default_acceptance.json",
        )

    @property
    def performance_profile_asset_path(self) -> str:
        return _asset_path_by_suffix(
            self.asset_paths,
            "classic_control_performance_profile.json",
            "rsrc/hala-control/assets/classic_control_performance_profile.json",
        )

    @property
    def performance_profile(self) -> "ClassicControlPerformanceProfile":
        return classic_control_performance_profile()

    def to_dict(self) -> Dict[str, Any]:
        payload = _plain_value(self)
        payload["surface_packet"] = self.surface_packet.to_dict()
        return payload


@dataclass(frozen=True)
class ClassicControlSurfacePacket:
    topic: str
    public_operations: Tuple[str, ...]
    native_library_loaded: bool
    diagnostics: Tuple[DiagnosticRecord, ...]

    @property
    def surface(self) -> str:
        return "classic_control"

    @property
    def selected_backend(self) -> str:
        return "c_ctypes" if self.native_library_loaded else "python"

    @property
    def fallback_backend(self) -> str:
        return "python"

    @property
    def available_backends(self) -> Dict[str, bool]:
        try:
            from hala._bindings import available_backends as _available_backends

            discovered = dict(_available_backends())
        except Exception:
            discovered = {}

        discovered["c_ctypes"] = bool(discovered.get("c_ctypes", False) or self.native_library_loaded)
        return {
            "c_ctypes": bool(discovered.get("c_ctypes", False)),
            "c_pybind": bool(discovered.get("c_pybind", False)),
            "rust": bool(discovered.get("rust", False)),
            "zig": bool(discovered.get("zig", False)),
        }

    @property
    def operations(self) -> Tuple[str, ...]:
        return self.public_operations

    def to_dict(self) -> Dict[str, Any]:
        payload = _plain_value(self)
        payload["surface"] = self.surface
        payload["selected_backend"] = self.selected_backend
        payload["fallback_backend"] = self.fallback_backend
        payload["available_backends"] = dict(self.available_backends)
        payload["operations"] = list(self.operations)
        return payload


def _project_root() -> Path:
    return hala_project_root(__file__)


def _control_asset_dirs() -> Tuple[Path, ...]:
    here = Path(__file__).resolve()
    candidates = [here.with_name("assets")]
    candidates.extend(
        parent / "rsrc" / "hala-control" / "assets"
        for parent in here.parents[:5]
    )
    resolved = []
    for candidate in candidates:
        if candidate.exists() and candidate not in resolved:
            resolved.append(candidate)
    return tuple(resolved)


def _control_asset_dir_rank(path: Path) -> tuple[int, str]:
    normalized = path.as_posix().lower()
    if normalized.endswith("/rsrc/hala-control/assets"):
        return (0, normalized)
    if normalized.endswith("/src/hala/control/assets"):
        return (1, normalized)
    return (2, normalized)


def _find_control_asset(filename: str) -> Path:
    for asset_dir in sorted(_control_asset_dirs(), key=_control_asset_dir_rank):
        candidate = asset_dir / filename
        if candidate.exists():
            return candidate
    raise FileNotFoundError(filename)


def _foundation_asset_path() -> Path:
    return _find_control_asset("classic_control_foundation_freeze.json")


@lru_cache(maxsize=1)
def _foundation_asset() -> Dict[str, Any]:
    with _foundation_asset_path().open("r", encoding="utf-8") as handle:
        return json.load(handle)


def _diagnostic_contract_asset_path() -> Path:
    return _find_control_asset("classic_control_diagnostic_contract.json")


@lru_cache(maxsize=1)
def _diagnostic_contract_asset() -> Dict[str, Any]:
    with _diagnostic_contract_asset_path().open("r", encoding="utf-8") as handle:
        return json.load(handle)


def _performance_profile_asset_path() -> Path:
    return _find_control_asset("classic_control_performance_profile.json")


@lru_cache(maxsize=1)
def _performance_profile_asset() -> Dict[str, Any]:
    with _performance_profile_asset_path().open("r", encoding="utf-8") as handle:
        return json.load(handle)


def _resolve_asset_path(path: str) -> Path:
    candidate = Path(path)
    if candidate.is_absolute():
        return candidate
    resolved = _project_root() / candidate
    if resolved.exists():
        return resolved
    if candidate.suffix.lower() == ".json" and candidate.name.startswith("classic_control_"):
        try:
            return _find_control_asset(candidate.name)
        except FileNotFoundError:
            pass
    return resolved


def _asset_inventory() -> Dict[str, Dict[str, Any]]:
    inventory: Dict[str, Dict[str, Any]] = {}
    for raw_path in _foundation_asset().get("asset_paths", ()):
        asset_path = str(raw_path)
        resolved = _resolve_asset_path(asset_path)
        exists = resolved.exists()
        inventory[asset_path] = {
            "exists": exists,
            "size_bytes": int(resolved.stat().st_size) if exists else 0,
        }
    return inventory


@lru_cache(maxsize=1)
def _frozen_asset_descriptors() -> Tuple[ClassicControlFrozenAssetDescriptor, ...]:
    descriptors = []
    for raw_path in _foundation_asset().get("asset_paths", ()):
        file_asset = str(raw_path)
        asset_id = _CLASSIC_CONTROL_FROZEN_ASSET_ID_BY_PATH.get(file_asset)
        if asset_id is None:
            raise ValueError(f"unsupported frozen asset path: {file_asset}")
        descriptors.append(
            ClassicControlFrozenAssetDescriptor(
                asset_id=asset_id,
                file_asset=file_asset,
            )
        )
    return tuple(descriptors)


def _frozen_asset_lookup_key(name: str) -> str:
    return str(name).strip().replace("\\", "/")


def _asset_path_by_suffix(
    asset_paths: Tuple[str, ...],
    suffix: str,
    default: str,
) -> str:
    normalized_suffix = suffix.replace("\\", "/")
    for asset_path in asset_paths:
        normalized_path = str(asset_path).replace("\\", "/")
        if normalized_path.endswith(normalized_suffix):
            return str(asset_path)
    return default


def _relative_control_asset_path(asset_path: str) -> Path:
    normalized = asset_path.replace("\\", "/")
    prefix = "rsrc/hala-control/"
    if normalized.startswith(prefix):
        normalized = normalized[len(prefix):]
    return Path(normalized)


def _control_output_asset_root(root: str | Path | None) -> Path:
    if root is None:
        return _project_root() / "rsrc" / "hala-control"

    root_path = Path(root)
    if (
        root_path.name == "hala-control"
        or (root_path / "assets").is_dir()
        or (root_path / "workspace-entry").is_dir()
    ):
        return root_path
    return root_path / "rsrc" / "hala-control"


def _control_output_writeback_root(root: str | Path | None) -> Path:
    if root is None:
        return _project_root()

    root_path = Path(root)
    if root_path.name == "document_02":
        return root_path.parent
    return root_path


def _plain_value(value: Any) -> Any:
    if isinstance(value, Enum):
        return value.value
    if is_dataclass(value):
        return {key: _plain_value(item) for key, item in asdict(value).items()}
    if isinstance(value, Mapping):
        return {str(key): _plain_value(item) for key, item in value.items()}
    if isinstance(value, tuple):
        return [_plain_value(item) for item in value]
    if isinstance(value, list):
        return [_plain_value(item) for item in value]
    return value


def _canonical_json(value: Any) -> str:
    return json.dumps(
        _plain_value(value),
        ensure_ascii=True,
        separators=(",", ":"),
        sort_keys=True,
    )


def _find_by_attr(items: Tuple[Any, ...], attr_name: str, attr_value: str) -> Optional[Any]:
    for item in items:
        if getattr(item, attr_name, None) == attr_value:
            return item
    return None


def _workspace_route_contract_ready(
    route: "ClassicControlWorkspaceEntryRoute",
    foundation_packet: "ClassicControlFoundationPacket",
    public_sample_packages: Tuple["ClassicControlPublicSamplePackage", ...],
) -> bool:
    integration_targets = set(foundation_packet.integration_targets)
    frozen_objects = set(foundation_packet.frozen_objects)
    formal_package_kinds = {
        pack.pack_id for pack in foundation_packet.formal_asset_packs
    }

    if route.target not in integration_targets:
        return False
    if not route.public:
        return False
    if not route.project_space_family or not route.scheduler_lane:
        return False
    if not route.package_kinds or set(route.package_kinds) != formal_package_kinds:
        return False
    if not route.required_objects or set(route.required_objects) != frozen_objects:
        return False

    for sample in public_sample_packages:
        if route.target not in sample.result_package.entry_targets:
            return False
        if sample.package_kind not in route.package_kinds:
            return False

    return True


def _workspace_route_contracts_ready(
    foundation_packet: "ClassicControlFoundationPacket",
    route_contracts: Tuple["ClassicControlWorkspaceEntryRoute", ...],
    public_sample_packages: Tuple["ClassicControlPublicSamplePackage", ...],
) -> bool:
    if not route_contracts or not public_sample_packages:
        return False

    route_ids = tuple(route.route_id for route in route_contracts)
    route_targets = tuple(route.target for route in route_contracts)
    integration_targets = tuple(foundation_packet.integration_targets)

    if len(set(route_ids)) != len(route_ids):
        return False
    if len(set(route_targets)) != len(route_targets):
        return False
    if set(route_targets) != set(integration_targets):
        return False

    return all(
        _workspace_route_contract_ready(route, foundation_packet, public_sample_packages)
        for route in route_contracts
    )


def _workspace_entry_ready(
    foundation_packet: "ClassicControlFoundationPacket",
    route_contracts: Tuple["ClassicControlWorkspaceEntryRoute", ...],
    public_sample_packages: Tuple["ClassicControlPublicSamplePackage", ...],
    acceptance_evaluation: ClassicControlAcceptanceEvaluation,
) -> bool:
    return acceptance_evaluation.passed and _workspace_route_contracts_ready(
        foundation_packet,
        route_contracts,
        public_sample_packages,
    )


def _build_foundation_case_package(
    acceptance_case: "ClassicControlAcceptanceCase",
) -> ClassicControlAssetPackage:
    return deepcopy(_cached_foundation_case_package(acceptance_case.case_id))


def _control_native_library_loaded() -> bool:
    try:
        from hala.backends._clib import get_lib

        return get_lib() is not None
    except Exception:
        pass
    try:
        from hala._c_bridge import _get_lib

        return _get_lib() is not None
    except Exception:
        return False


def _surface_packet() -> ClassicControlSurfacePacket:
    native_library_loaded = _control_native_library_loaded()
    diagnostics = [
        DiagnosticRecord(
            code="HALA_CONTROL_SURFACE_PACKET_READY",
            severity=DiagnosticSeverity.INFO,
            message="classic control surface packet enumerates the frozen public operations",
            context={"operations": list(_CLASSIC_CONTROL_PUBLIC_OPERATIONS)},
        )
    ]
    if not native_library_loaded:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_SURFACE_NATIVE_PENDING",
                severity=DiagnosticSeverity.WARNING,
                message="classic control python surface is available but native acceleration is not loaded",
                context={"operations": list(_CLASSIC_CONTROL_PUBLIC_OPERATIONS)},
            )
        )
    return ClassicControlSurfacePacket(
        topic="control.classic",
        public_operations=_CLASSIC_CONTROL_PUBLIC_OPERATIONS,
        native_library_loaded=native_library_loaded,
        diagnostics=tuple(diagnostics),
    )


def classic_control_surface_packet() -> ClassicControlSurfacePacket:
    return _surface_packet()


def _sample_diagnostics(case: ClassicControlAcceptanceCase, package: ClassicControlAssetPackage) -> Tuple[DiagnosticRecord, ...]:
    diagnostics = [
        DiagnosticRecord(
            code="HALA_CONTROL_PUBLIC_SAMPLE_ACCEPTANCE",
            severity=(
                DiagnosticSeverity.INFO
                if package.acceptance_gate.overall_passed
                else DiagnosticSeverity.WARNING
            ),
            message=(
                "classic control public sample passed frozen acceptance gates"
                if package.acceptance_gate.overall_passed
                else "classic control public sample did not pass frozen acceptance gates"
            ),
            context={
                "sample_id": case.case_id,
                "package_id": package.package_id,
                "package_kind": package.package_kind,
            },
        )
    ]
    for note in package.acceptance_gate.notes:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_PUBLIC_SAMPLE_NOTE",
                severity=DiagnosticSeverity.WARNING,
                message=describe_acceptance_note(note),
                context={
                    "note_id": note,
                    "sample_id": case.case_id,
                    "package_id": package.package_id,
                },
            )
        )
    return tuple(diagnostics)


def _resolve_public_sample_package(
    case: ClassicControlAcceptanceCase,
) -> Tuple[
    ClassicControlAssetPackage,
    Tuple[DiagnosticRecord, ...],
    str,
    str,
    bool,
    Optional[str],
]:
    frozen_package_path = _resolve_asset_path(case.asset_path)
    frozen_package: Optional[ClassicControlAssetPackage] = None
    frozen_package_id: Optional[str] = None
    diagnostics = []

    if frozen_package_path.exists():
        try:
            frozen_package = _cached_frozen_sample_package(case.case_id)
            frozen_package_id = frozen_package.package_id
        except ValueError as exc:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_CONTROL_PUBLIC_SAMPLE_FROZEN_ASSET_INVALID",
                    severity=DiagnosticSeverity.WARNING,
                    message=str(exc),
                    context={
                        "sample_id": case.case_id,
                        "asset_path": str(frozen_package_path),
                    },
                )
            )

    if frozen_package is not None:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_PUBLIC_SAMPLE_FROZEN_ASSET",
                severity=DiagnosticSeverity.INFO,
                message="classic-control public sample uses the frozen asset package as its formal entry",
                context={
                    "sample_id": case.case_id,
                    "asset_path": str(frozen_package_path),
                    "package_id": frozen_package.package_id,
                },
            )
        )
        return (
            frozen_package,
            tuple(diagnostics),
            str(frozen_package_path),
            "frozen_asset",
            True,
            frozen_package_id,
        )

    package = _build_foundation_case_package(case)
    source_code = "HALA_CONTROL_PUBLIC_SAMPLE_BUILDER_FALLBACK"
    if frozen_package_path.exists():
        message = (
            "classic-control public sample fell back to the builder because the frozen asset package is invalid"
        )
        context = {
            "sample_id": case.case_id,
            "asset_path": str(frozen_package_path),
            "builder": case.builder,
        }
    else:
        source_code = "HALA_CONTROL_PUBLIC_SAMPLE_ASSET_MISSING"
        message = (
            "classic-control public sample fell back to the builder because the frozen asset package is missing"
        )
        context = {
            "sample_id": case.case_id,
            "asset_path": str(frozen_package_path),
            "builder": case.builder,
        }
    diagnostics.append(
        DiagnosticRecord(
            code=source_code,
            severity=DiagnosticSeverity.WARNING,
            message=message,
            context=context,
        )
    )
    return (
        package,
        tuple(diagnostics),
        str(frozen_package_path),
        "builder_fallback",
        frozen_package_path.exists(),
        frozen_package_id,
    )


def _acceptance_case_by_id(case_id: str) -> ClassicControlAcceptanceCase:
    case = classic_control_acceptance_case_find(case_id)
    if case is not None:
        return case
    raise ValueError(f"unknown classic control acceptance case: {case_id}")


@lru_cache(maxsize=8)
def _cached_foundation_case_package(case_id: str) -> ClassicControlAssetPackage:
    return make_foundation_case_package(case_id)


@lru_cache(maxsize=8)
def _cached_frozen_sample_package(case_id: str) -> ClassicControlAssetPackage:
    acceptance_case = _acceptance_case_by_id(case_id)
    package = load_formal_asset_package(_resolve_asset_path(acceptance_case.asset_path))
    return validate_formal_asset_package(package)


@lru_cache(maxsize=8)
def _cached_acceptance_case_report(case_id: str) -> ClassicControlAcceptanceCaseReport:
    acceptance_case = _acceptance_case_by_id(case_id)
    frozen_package_path = _resolve_asset_path(acceptance_case.asset_path)
    frozen_package: Optional[ClassicControlAssetPackage] = None
    frozen_package_id: Optional[str] = None
    baseline_case = classic_control_performance_baseline_case_find(acceptance_case.case_id)
    diagnostics = []

    if frozen_package_path.exists():
        try:
            frozen_package = _cached_frozen_sample_package(acceptance_case.case_id)
            frozen_package_id = frozen_package.package_id
        except ValueError as exc:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_CONTROL_ACCEPTANCE_FROZEN_ASSET_INVALID",
                    severity=DiagnosticSeverity.WARNING,
                    message=str(exc),
                    context={
                        "case_id": acceptance_case.case_id,
                        "asset_path": str(frozen_package_path),
                    },
                )
            )

    used_frozen_fallback = False
    try:
        package = _cached_foundation_case_package(acceptance_case.case_id)
    except (FileNotFoundError, ValueError) as exc:
        if frozen_package is None:
            raise
        package = frozen_package
        used_frozen_fallback = True
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_ACCEPTANCE_BUILDER_FALLBACK",
                severity=DiagnosticSeverity.WARNING,
                message="classic-control acceptance rebuilt from the frozen public sample because the template builder was unavailable",
                context={
                    "case_id": acceptance_case.case_id,
                    "builder": acceptance_case.builder,
                    "asset_path": str(frozen_package_path),
                    "reason": str(exc),
                },
            )
        )

    diagnostics.extend(_sample_diagnostics(acceptance_case, package))
    contract_evaluation = classic_control_validate_diagnostic_contract(package)
    diagnostics.extend(contract_evaluation.diagnostics)
    passed = True

    try:
        validate_formal_asset_package(package)
    except ValueError as exc:
        passed = False
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_ACCEPTANCE_PACKAGE_INVALID",
                severity=DiagnosticSeverity.WARNING,
                message=str(exc),
                context={"case_id": acceptance_case.case_id, "package_id": package.package_id},
            )
        )
    if not contract_evaluation.passed:
        passed = False

    covered_workflows = tuple(
        workflow_id
        for workflow_id in acceptance_case.workflow_lanes
        if workflow_id in package.control_object.identity.workflow_services
    )
    workflow_coverage_ratio = (
        float(len(covered_workflows) / len(acceptance_case.workflow_lanes))
        if acceptance_case.workflow_lanes
        else 1.0
    )
    if workflow_coverage_ratio < 1.0:
        passed = False
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_ACCEPTANCE_WORKFLOW_COVERAGE_INCOMPLETE",
                severity=DiagnosticSeverity.WARNING,
                message="frozen classic-control sample does not cover every required workflow lane",
                context={
                    "case_id": acceptance_case.case_id,
                    "covered_workflows": list(covered_workflows),
                    "required_workflows": list(acceptance_case.workflow_lanes),
                },
            )
        )

    package_kind_match = 1.0 if package.package_kind == acceptance_case.package_kind else 0.0
    if package_kind_match < 1.0:
        passed = False
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_ACCEPTANCE_PACKAGE_KIND_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="classic-control acceptance builder produced a package kind outside the frozen case contract",
                context={
                    "case_id": acceptance_case.case_id,
                    "expected_package_kind": acceptance_case.package_kind,
                    "actual_package_kind": package.package_kind,
                },
            )
        )

    frozen_match = 0.0
    if not frozen_package_path.exists():
        passed = False
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_ACCEPTANCE_ASSET_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="frozen classic-control sample asset is missing",
                context={
                    "case_id": acceptance_case.case_id,
                    "asset_path": str(frozen_package_path),
                },
            )
        )
    elif used_frozen_fallback:
        frozen_match = 1.0
    elif frozen_package is not None:
        try:
            frozen_match = 1.0 if frozen_package.package_id == package.package_id else 0.0
            if frozen_match < 1.0:
                passed = False
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_CONTROL_ACCEPTANCE_REPRODUCIBILITY_MISMATCH",
                        severity=DiagnosticSeverity.WARNING,
                        message="generated classic-control sample diverges from the frozen public asset package",
                        context={
                            "case_id": acceptance_case.case_id,
                            "generated_package_id": package.package_id,
                            "frozen_package_id": frozen_package.package_id,
                        },
                    )
                )
        except ValueError as exc:
            passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_CONTROL_ACCEPTANCE_FROZEN_ASSET_INVALID",
                    severity=DiagnosticSeverity.WARNING,
                    message=str(exc),
                    context={
                        "case_id": acceptance_case.case_id,
                        "asset_path": str(frozen_package_path),
                    },
                )
            )

    build_time_ms = (
        float(baseline_case.build_time_ms)
        if baseline_case is not None
        else float(package.acceptance_gate.build_time_ms)
    )

    metrics = {
        "functional_completeness": float(package.acceptance_gate.functional_completeness),
        "numeric_stability": float(package.acceptance_gate.numeric_stability),
        "build_time_ms": build_time_ms,
        "workflow_coverage_ratio": workflow_coverage_ratio,
        "package_kind_match": package_kind_match,
        "frozen_package_id_match": frozen_match,
        "diagnostic_contract_ratio": 1.0 if contract_evaluation.passed else 0.0,
    }
    passed = passed and package.acceptance_gate.overall_passed

    diagnostics.append(
        DiagnosticRecord(
            code="HALA_CONTROL_ACCEPTANCE_CASE_REPORT_READY",
            severity=DiagnosticSeverity.INFO if passed else DiagnosticSeverity.WARNING,
            message="classic-control acceptance case report is ready for frozen regression review",
            context={
                "case_id": acceptance_case.case_id,
                "public": acceptance_case.public,
                "passed": passed,
            },
        )
    )

    return ClassicControlAcceptanceCaseReport(
        case=acceptance_case,
        result_package=package,
        frozen_package_path=str(frozen_package_path),
        frozen_package_id=frozen_package_id,
        metrics=metrics,
        diagnostics=tuple(diagnostics),
        passed=passed,
    )


def _gate_metric_value(gate: ClassicControlAcceptanceGateSpec, metrics: Mapping[str, float]) -> Optional[float]:
    metric_map = {
        "formal_object_linkage_ratio": "minimum_functional_completeness",
        "package_kind_coverage_ratio": "package_kind_coverage_ratio",
        "finite_frequency_response_ratio": "minimum_numeric_stability",
        "package_build_time_ms": "maximum_build_time_ms",
    }
    metric_key = metric_map.get(gate.metric_id)
    if metric_key is None:
        return None
    return float(metrics[metric_key])


def classic_control_diagnostic_contract() -> ClassicControlDiagnosticContract:
    asset = _diagnostic_contract_asset()
    return ClassicControlDiagnosticContract(
        contract_id=str(asset["contract_id"]),
        stage=ClassicControlStage(str(asset.get("stage", ClassicControlStage.FOUNDATION_FREEZE.value))),
        version=str(asset["version"]),
        shared_foundation_tags=tuple(str(name) for name in asset.get("shared_foundation_tags", ())),
        formal_object_tags={
            str(key): tuple(str(name) for name in value)
            for key, value in asset.get("formal_object_tags", {}).items()
        },
        acceptance_notes=tuple(str(name) for name in asset.get("acceptance_notes", ())),
        workspace_entry_id=str(asset.get("workspace_entry_id", "")),
        workspace_entry_tags=tuple(str(name) for name in asset.get("workspace_entry_tags", ())),
        workspace_route_tags=tuple(str(name) for name in asset.get("workspace_route_tags", ())),
        whole_machine_entry_targets=tuple(
            str(name) for name in asset.get("whole_machine_entry_targets", ())
        ),
        workspace_entry_routes=tuple(
            ClassicControlDiagnosticRoute(
                route_id=str(item["route_id"]),
                target=str(item["target"]),
            )
            for item in asset.get("workspace_entry_routes", ())
        ),
    )


def classic_control_diagnostic_contract_id() -> str:
    return classic_control_diagnostic_contract().contract_id


def classic_control_diagnostic_contract_version() -> str:
    return classic_control_diagnostic_contract().version


def classic_control_diagnostic_formal_object_tags() -> Dict[str, Tuple[str, ...]]:
    return dict(classic_control_diagnostic_contract().formal_object_tags)


def classic_control_diagnostic_acceptance_notes() -> Tuple[str, ...]:
    return classic_control_diagnostic_contract().acceptance_notes


def classic_control_diagnostic_shared_foundation_tags() -> Tuple[str, ...]:
    return classic_control_diagnostic_contract().shared_foundation_tags


def classic_control_diagnostic_workspace_entry_tags() -> Tuple[str, ...]:
    return classic_control_diagnostic_contract().workspace_entry_tags


def classic_control_diagnostic_workspace_route_tags() -> Tuple[str, ...]:
    return classic_control_diagnostic_contract().workspace_route_tags


def classic_control_diagnostic_whole_machine_entry_targets() -> Tuple[str, ...]:
    return classic_control_diagnostic_contract().whole_machine_entry_targets


def classic_control_diagnostic_workspace_entry_routes() -> Tuple[ClassicControlDiagnosticRoute, ...]:
    return classic_control_diagnostic_contract().workspace_entry_routes


def _coerce_diagnostic_contract_package(
    package: ClassicControlAssetPackage | ClassicControlAcceptanceCase | str | Path,
) -> ClassicControlAssetPackage:
    if isinstance(package, ClassicControlAssetPackage):
        return package
    if isinstance(package, ClassicControlAcceptanceCase):
        frozen_path = _resolve_asset_path(package.asset_path)
        if frozen_path.exists():
            return load_formal_asset_package(frozen_path)
        return _build_foundation_case_package(package)

    package_ref = str(package)
    try:
        acceptance_case = _acceptance_case_by_id(package_ref)
    except ValueError:
        acceptance_case = None
    if acceptance_case is not None:
        frozen_path = _resolve_asset_path(acceptance_case.asset_path)
        if frozen_path.exists():
            return load_formal_asset_package(frozen_path)
        return _build_foundation_case_package(acceptance_case)

    if not Path(package_ref).suffix and "\\" not in package_ref and "/" not in package_ref:
        package_ref = f"{package_ref}.json"
    resolved = _resolve_asset_path(package_ref)
    if not resolved.exists():
        raise FileNotFoundError(package_ref)
    return load_formal_asset_package(resolved)


def classic_control_validate_diagnostic_contract(
    package: ClassicControlAssetPackage | ClassicControlAcceptanceCase | str | Path,
) -> ClassicControlDiagnosticContractEvaluation:
    package = _coerce_diagnostic_contract_package(package)
    contract = classic_control_diagnostic_contract()
    shared_tags = set(contract.shared_foundation_tags)
    allowed_by_owner = contract.formal_object_tags
    missing_tags: Dict[str, Tuple[str, ...]] = {}
    unexpected_tags: Dict[str, Tuple[str, ...]] = {}
    diagnostics = []

    for owner, diagnostic_tags in (
        ("control_object", package.control_object.diagnostic_tags),
        ("frequency_response_record", package.frequency_response_record.diagnostic_tags),
        ("stability_margin_archive", package.stability_margin_archive.diagnostic_tags),
        ("explanation_report", package.explanation_report.diagnostic_tags),
    ):
        actual_tags = set(str(tag) for tag in diagnostic_tags)
        allowed_tags = shared_tags | set(allowed_by_owner.get(owner, ()))
        missing_owner_tags = tuple(sorted(shared_tags - actual_tags))
        unexpected_owner_tags = tuple(sorted(actual_tags - allowed_tags))
        if missing_owner_tags:
            missing_tags[owner] = missing_owner_tags
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_CONTROL_DIAGNOSTIC_CONTRACT_TAGS_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="classic control object is missing frozen diagnostic tags",
                    context={"owner": owner, "missing_tags": list(missing_owner_tags)},
                )
            )
        if unexpected_owner_tags:
            unexpected_tags[owner] = unexpected_owner_tags
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_CONTROL_DIAGNOSTIC_CONTRACT_TAGS_UNEXPECTED",
                    severity=DiagnosticSeverity.WARNING,
                    message="classic control object exposes diagnostic tags outside the frozen contract",
                    context={"owner": owner, "unexpected_tags": list(unexpected_owner_tags)},
                )
            )

    invalid_acceptance_notes = tuple(
        sorted(
            str(note)
            for note in package.acceptance_gate.notes
            if str(note) not in set(contract.acceptance_notes)
        )
    )
    if invalid_acceptance_notes:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_DIAGNOSTIC_CONTRACT_ACCEPTANCE_NOTES_UNEXPECTED",
                severity=DiagnosticSeverity.WARNING,
                message="classic control acceptance gate exposes notes outside the frozen diagnostic contract",
                context={"invalid_acceptance_notes": list(invalid_acceptance_notes)},
            )
        )

    missing_entry_targets = tuple(
        sorted(set(contract.whole_machine_entry_targets) - set(package.entry_targets))
    )
    if missing_entry_targets:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_DIAGNOSTIC_CONTRACT_ENTRY_TARGETS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="classic control package is missing whole-machine entry targets from the frozen diagnostic contract",
                context={"missing_entry_targets": list(missing_entry_targets)},
            )
        )

    passed = (
        not missing_tags
        and not unexpected_tags
        and not invalid_acceptance_notes
        and not missing_entry_targets
    )
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_CONTROL_DIAGNOSTIC_CONTRACT_VALIDATED",
            severity=DiagnosticSeverity.INFO if passed else DiagnosticSeverity.WARNING,
            message="classic control package satisfies the frozen diagnostic contract"
            if passed
            else "classic control package violates the frozen diagnostic contract",
            context={
                "package_id": package.package_id,
                "package_kind": package.package_kind,
                "passed": passed,
            },
        )
    )
    return ClassicControlDiagnosticContractEvaluation(
        package_id=package.package_id,
        package_kind=package.package_kind,
        passed=passed,
        missing_tags=missing_tags,
        unexpected_tags=unexpected_tags,
        invalid_acceptance_notes=invalid_acceptance_notes,
        missing_entry_targets=missing_entry_targets,
        diagnostics=tuple(diagnostics),
    )


def classic_control_formal_objects() -> Tuple[ClassicControlFormalObject, ...]:
    asset = _foundation_asset()
    return tuple(
        ClassicControlFormalObject(
            object_id=str(item["object_id"]),
            display_name=str(item["display_name"]),
            asset_path=str(item["asset_path"]),
            commitment=ClassicControlCommitmentLevel(str(item["commitment"])),
            required_by_workflows=tuple(str(name) for name in item.get("required_by_workflows", ())),
            integration_targets=tuple(str(name) for name in item.get("integration_targets", ())),
        )
        for item in asset.get("formal_objects", ())
    )


def classic_control_foundation_asset_names() -> Tuple[str, ...]:
    return tuple(item.asset_id for item in _frozen_asset_descriptors())


@lru_cache(maxsize=1)
def classic_control_asset_paths() -> Tuple[str, ...]:
    asset_paths = tuple(str(path) for path in _foundation_asset().get("asset_paths", ()))
    if asset_paths:
        return asset_paths
    return tuple(item.file_asset for item in _frozen_asset_descriptors())


def classic_control_frozen_asset_descriptors() -> Tuple[ClassicControlFrozenAssetDescriptor, ...]:
    return _frozen_asset_descriptors()


def classic_control_frozen_asset_descriptor_find(
    name: str,
) -> Optional[ClassicControlFrozenAssetDescriptor]:
    lookup_key = _frozen_asset_lookup_key(name)
    if not lookup_key:
        return None
    for descriptor in _frozen_asset_descriptors():
        if descriptor.asset_id == lookup_key:
            return descriptor
        if descriptor.file_asset.replace("\\", "/") == lookup_key:
            return descriptor
        if Path(descriptor.file_asset).name == Path(lookup_key).name:
            return descriptor
    return None


def classic_control_frozen_asset_text(name: str) -> str:
    descriptor = classic_control_frozen_asset_descriptor_find(name)
    if descriptor is None:
        raise KeyError(f"unknown frozen asset: {name}")
    asset_path = _resolve_asset_path(descriptor.file_asset)
    return asset_path.read_text(encoding="utf-8")


def classic_control_formal_object_find(
    object_id: str,
) -> Optional[ClassicControlFormalObject]:
    return _find_by_attr(
        classic_control_formal_objects(),
        "object_id",
        object_id,
    )


def classic_control_formal_asset_packs() -> Tuple[ClassicControlFormalAssetPack, ...]:
    asset = _foundation_asset()
    return tuple(
        ClassicControlFormalAssetPack(
            pack_id=str(item["pack_id"]),
            display_name=str(item["display_name"]),
            asset_path=str(item["asset_path"]),
            commitment=ClassicControlCommitmentLevel(str(item["commitment"])),
            required_by_workflows=tuple(str(name) for name in item.get("required_by_workflows", ())),
            integration_targets=tuple(str(name) for name in item.get("integration_targets", ())),
        )
        for item in asset.get("formal_asset_packs", ())
    )


def classic_control_formal_asset_pack_find(
    pack_id: str,
) -> Optional[ClassicControlFormalAssetPack]:
    return _find_by_attr(
        classic_control_formal_asset_packs(),
        "pack_id",
        pack_id,
    )


def classic_control_workflow_contracts() -> Tuple[ClassicControlWorkflowContract, ...]:
    asset = _foundation_asset()
    return tuple(
        ClassicControlWorkflowContract(
            workflow_id=str(item["workflow_id"]),
            display_name=str(item["display_name"]),
            required_objects=tuple(str(name) for name in item.get("required_objects", ())),
            outputs=tuple(str(name) for name in item.get("outputs", ())),
            commitment=ClassicControlCommitmentLevel(str(item["commitment"])),
        )
        for item in asset.get("workflows_served", ())
    )


def classic_control_workflow_contract_find(
    workflow_id: str,
) -> Optional[ClassicControlWorkflowContract]:
    return _find_by_attr(
        classic_control_workflow_contracts(),
        "workflow_id",
        workflow_id,
    )


def classic_control_acceptance_gates(
    *,
    public_only: bool = False,
) -> Tuple[ClassicControlAcceptanceGateSpec, ...]:
    asset = _foundation_asset()
    gates = []
    for item in asset.get("acceptance_gates", ()):
        gate = ClassicControlAcceptanceGateSpec(
            gate_id=str(item["gate_id"]),
            dimension=ClassicControlGateDimension(str(item["dimension"])),
            metric_id=str(item["metric_id"]),
            comparator=str(item["comparator"]),
            threshold=float(item["threshold"]),
            unit=str(item["unit"]),
            evidence_assets=tuple(str(name) for name in item.get("evidence_assets", ())),
        )
        if not public_only or gate.gate_id not in _CLASSIC_CONTROL_INTERNAL_ACCEPTANCE_GATE_IDS:
            gates.append(gate)
    return tuple(gates)


def classic_control_acceptance_gate_spec_find(
    gate_id: str,
) -> Optional[ClassicControlAcceptanceGateSpec]:
    return _find_by_attr(
        classic_control_acceptance_gates(),
        "gate_id",
        gate_id,
    )


def classic_control_acceptance_cases(*, public_only: bool = False) -> Tuple[ClassicControlAcceptanceCase, ...]:
    cases = []
    asset = _foundation_asset()
    for item in asset.get("acceptance_cases", ()):
        case = ClassicControlAcceptanceCase(
            case_id=str(item["case_id"]),
            stage=ClassicControlStage(str(item.get("stage", ClassicControlStage.FOUNDATION_FREEZE.value))),
            package_kind=str(item["package_kind"]),
            scenario=str(item["scenario"]),
            title=str(item["title"]),
            description=str(item["description"]),
            workflow_role=str(item["workflow_role"]),
            template_id=str(item["template_id"]),
            builder=str(item["builder"]),
            asset_path=str(item["asset_path"]),
            workflow_lanes=tuple(str(name) for name in item.get("workflow_lanes", ())),
            gate_ids=tuple(str(name) for name in item.get("gate_ids", ())),
            public=bool(item.get("public", True)),
        )
        if not public_only or case.public:
            cases.append(case)
    return tuple(cases)


def classic_control_acceptance_case_find(
    case_id: str,
) -> Optional[ClassicControlAcceptanceCase]:
    return _find_by_attr(
        classic_control_acceptance_cases(),
        "case_id",
        case_id,
    )


def classic_control_template_assets() -> Tuple[ClassicControlTemplateAsset, ...]:
    asset = _foundation_asset()
    return tuple(
        ClassicControlTemplateAsset(
            template_id=str(item["template_id"]),
            scenario=str(item["scenario"]),
            workflow_id=str(item["workflow_id"]),
            asset_path=str(item["asset_path"]),
            commitment=ClassicControlCommitmentLevel(str(item["commitment"])),
            reference_profile=str(item["reference_profile"]),
            builder=str(item["builder"]),
        )
        for item in asset.get("template_assets", ())
    )


def classic_control_template_asset(
    template_id: str,
) -> Optional[ClassicControlTemplateAsset]:
    return _find_by_attr(
        classic_control_template_assets(),
        "template_id",
        template_id,
    )


def classic_control_template_asset_find(
    template_id: str,
) -> Optional[ClassicControlTemplateAsset]:
    return classic_control_template_asset(template_id)


def classic_control_stage_deliverables() -> Tuple[ClassicControlStageDeliverable, ...]:
    asset = _foundation_asset()
    return tuple(
        ClassicControlStageDeliverable(
            deliverable_id=str(item["deliverable_id"]),
            category=str(item["category"]),
            asset_path=str(item["asset_path"]),
            stage=ClassicControlStage(str(item["stage"])),
            commitment=ClassicControlCommitmentLevel(str(item["commitment"])),
            audience=tuple(str(name) for name in item.get("audience", ())),
        )
        for item in asset.get("stage_deliverables", ())
    )


def classic_control_stage_deliverable(
    deliverable_id: str,
) -> Optional[ClassicControlStageDeliverable]:
    return _find_by_attr(
        classic_control_stage_deliverables(),
        "deliverable_id",
        deliverable_id,
    )


def classic_control_stage_deliverable_find(
    deliverable_id: str,
) -> Optional[ClassicControlStageDeliverable]:
    return classic_control_stage_deliverable(deliverable_id)


@lru_cache(maxsize=1)
def classic_control_capability_commitments() -> Tuple[ClassicControlCapabilityCommitment, ...]:
    asset = _foundation_asset()
    return tuple(
        ClassicControlCapabilityCommitment(
            capability_id=str(item["capability_id"]),
            display_name=str(item["display_name"]),
            covered_capabilities=tuple(str(name) for name in item.get("covered_capabilities", ())),
            commitment=ClassicControlCommitmentLevel(str(item["commitment"])),
            current_stage=ClassicControlStage(str(item.get("current_stage", ClassicControlStage.FOUNDATION_FREEZE.value))),
            mainline_decision_stage=ClassicControlStage(
                str(item.get("mainline_decision_stage", ClassicControlStage.FOUNDATION_FREEZE.value))
            ),
            disposition=ClassicControlCapabilityDisposition(
                str(item.get("disposition", ClassicControlCapabilityDisposition.PUBLIC_COMMITMENT.value))
            ),
            served_workflows=tuple(str(name) for name in item.get("served_workflows", ())),
            evidence_assets=tuple(str(path) for path in item.get("evidence_assets", ())),
            integration_targets=tuple(str(name) for name in item.get("integration_targets", ())),
            summary=str(item.get("summary", "")),
        )
        for item in asset.get("capability_commitments", ())
    )


def classic_control_capability_commitment_find(
    capability_id: str,
) -> Optional[ClassicControlCapabilityCommitment]:
    return _find_by_attr(
        classic_control_capability_commitments(),
        "capability_id",
        capability_id,
    )


@lru_cache(maxsize=1)
def classic_control_relationship_contracts() -> Tuple[ClassicControlRelationshipContract, ...]:
    asset = _foundation_asset()
    return tuple(
        ClassicControlRelationshipContract(
            relationship_id=str(item["relationship_id"]),
            counterpart_id=str(item["counterpart_id"]),
            relationship_type=ClassicControlRelationshipType(str(item["relationship_type"])),
            summary=str(item.get("summary", "")),
            evidence_assets=tuple(str(path) for path in item.get("evidence_assets", ())),
        )
        for item in asset.get("relationship_matrix", ())
    )


def classic_control_relationship_contract_find(
    relationship_id: str,
) -> Optional[ClassicControlRelationshipContract]:
    return _find_by_attr(
        classic_control_relationship_contracts(),
        "relationship_id",
        relationship_id,
    )


@lru_cache(maxsize=1)
def classic_control_delivery_checklist() -> Tuple[ClassicControlDeliveryChecklistItem, ...]:
    asset = _foundation_asset()
    return tuple(
        ClassicControlDeliveryChecklistItem(
            delivery_id=str(item["delivery_id"]),
            category=ClassicControlDeliveryCategory(str(item["category"])),
            commitment=ClassicControlCommitmentLevel(
                str(item.get("commitment", ClassicControlCommitmentLevel.PUBLIC_FREEZE.value))
            ),
            asset_paths=tuple(str(path) for path in item.get("asset_paths", ())),
            acceptance_gates=tuple(str(gate_id) for gate_id in item.get("acceptance_gates", ())),
            ready=bool(item.get("ready", False)),
            summary=str(item.get("summary", "")),
        )
        for item in asset.get("delivery_checklist", ())
    )


def classic_control_delivery_checklist_item_find(
    delivery_id: str,
) -> Optional[ClassicControlDeliveryChecklistItem]:
    return _find_by_attr(
        classic_control_delivery_checklist(),
        "delivery_id",
        delivery_id,
    )


@lru_cache(maxsize=1)
def classic_control_user_role_profiles() -> Tuple[ClassicControlUserRoleProfile, ...]:
    asset = _foundation_asset()
    return tuple(
        ClassicControlUserRoleProfile(
            role_id=str(item["role_id"]),
            display_name=str(item["display_name"]),
            working_mode=str(item.get("working_mode", "")),
            served_workflows=tuple(str(name) for name in item.get("served_workflows", ())),
            required_capabilities=tuple(str(name) for name in item.get("required_capabilities", ())),
            evidence_assets=tuple(str(path) for path in item.get("evidence_assets", ())),
            summary=str(item.get("summary", "")),
        )
        for item in asset.get("user_role_profiles", ())
    )


def classic_control_user_role_profile_find(
    role_id: str,
) -> Optional[ClassicControlUserRoleProfile]:
    return _find_by_attr(
        classic_control_user_role_profiles(),
        "role_id",
        role_id,
    )


@lru_cache(maxsize=1)
def classic_control_external_bridge_policy() -> Dict[str, str]:
    asset = _foundation_asset()
    return {
        str(key): str(value)
        for key, value in asset.get("external_bridge_policy", {}).items()
    }


def classic_control_external_bridges() -> Tuple[ClassicControlExternalBridge, ...]:
    asset = _foundation_asset()
    return tuple(
        ClassicControlExternalBridge(
            bridge_id=str(item["bridge_id"]),
            upstream=str(item["upstream"]),
            scope=str(item["scope"]),
            commitment=ClassicControlCommitmentLevel(str(item["commitment"])),
            replacement_plan=str(item["replacement_plan"]),
            exit_condition=str(item["exit_condition"]),
        )
        for item in asset.get("external_bridges", ())
    )


def classic_control_external_bridge_find(
    bridge_id: str,
) -> Optional[ClassicControlExternalBridge]:
    return _find_by_attr(
        classic_control_external_bridges(),
        "bridge_id",
        bridge_id,
    )


def classic_control_promotion_rules() -> Tuple[ClassicControlPromotionRule, ...]:
    asset = _foundation_asset()
    return tuple(
        ClassicControlPromotionRule(
            capability_id=str(item["capability_id"]),
            current_commitment=ClassicControlCommitmentLevel(str(item["current_commitment"])),
            target_commitment=ClassicControlCommitmentLevel(str(item["target_commitment"])),
            target_stage=str(item["target_stage"]),
            condition=str(item["condition"]),
        )
        for item in asset.get("promotion_rules", ())
    )


def classic_control_promotion_rule_find(
    capability_id: str,
) -> Optional[ClassicControlPromotionRule]:
    return _find_by_attr(
        classic_control_promotion_rules(),
        "capability_id",
        capability_id,
    )


def classic_control_capability_promotion_statuses(
    target_stage: Optional[str | ClassicControlStage] = None,
) -> Tuple[ClassicControlCapabilityPromotionStatus, ...]:
    stage_filter = (
        target_stage.value
        if isinstance(target_stage, ClassicControlStage)
        else str(target_stage)
        if target_stage is not None
        else None
    )
    readiness = classic_control_first_usable_readiness_report()
    statuses: List[ClassicControlCapabilityPromotionStatus] = []

    for rule in classic_control_promotion_rules():
        if stage_filter is not None and rule.target_stage != stage_filter:
            continue

        blocking_reasons: List[str] = []
        blocking_bridge_ids: Tuple[str, ...] = ()
        if rule.target_stage == ClassicControlStage.FIRST_USABLE_CAPABILITY.value:
            if not readiness.foundation_ready:
                blocking_reasons.append("foundation_freeze_gate")
            if not readiness.acceptance_all_passed:
                blocking_reasons.append("acceptance_evaluation")
            if readiness.blocking_bridge_ids:
                blocking_reasons.append("blocking_bridges")
                blocking_bridge_ids = readiness.blocking_bridge_ids
            status = "ready_to_promote" if not blocking_reasons else "blocked"
        else:
            blocking_reasons.append("target_stage_deferred")
            status = f"deferred_to_{rule.target_stage}"

        statuses.append(
            ClassicControlCapabilityPromotionStatus(
                capability_id=rule.capability_id,
                current_commitment=rule.current_commitment,
                target_commitment=rule.target_commitment,
                target_stage=rule.target_stage,
                condition=rule.condition,
                status=status,
                blocking_reasons=tuple(blocking_reasons),
                blocking_bridge_ids=blocking_bridge_ids,
            )
        )

    return tuple(statuses)


@lru_cache(maxsize=1)
def classic_control_shared_foundation_reuse_points() -> Tuple[ClassicControlSharedFoundationReusePoint, ...]:
    asset = _foundation_asset()
    return tuple(
        ClassicControlSharedFoundationReusePoint(
            reuse_id=str(item["reuse_id"]),
            foundation_owner=str(item["foundation_owner"]),
            foundation_asset=str(item["foundation_asset"]),
            reuse_kind=str(item["reuse_kind"]),
            purpose=str(item["purpose"]),
            required_objects=tuple(str(name) for name in item.get("required_objects", ())),
            workflow_lanes=tuple(str(name) for name in item.get("workflow_lanes", ())),
            diagnostic_tags=tuple(str(name) for name in item.get("diagnostic_tags", ())),
            writeback_target=str(item.get("writeback_target", "")),
            commitment=ClassicControlCommitmentLevel(str(item["commitment"])),
        )
        for item in asset.get("shared_foundation_reuse_points", ())
    )


def classic_control_shared_foundation_reuse_point_find(
    reuse_id: str,
) -> Optional[ClassicControlSharedFoundationReusePoint]:
    return _find_by_attr(
        classic_control_shared_foundation_reuse_points(),
        "reuse_id",
        reuse_id,
    )


@lru_cache(maxsize=1)
def classic_control_reference_profiles() -> Tuple[str, ...]:
    asset = _foundation_asset()
    configured = tuple(str(name) for name in asset.get("reference_profiles", ()))
    if configured:
        return configured

    alignment = dict(asset.get("reference_alignment", {}))
    profiles = []
    workflow_reference = alignment.get("workflow_reference")
    if workflow_reference:
        profiles.append(str(workflow_reference))
    for value in alignment.get("capability_thresholds", ()):
        profiles.append(str(value))
    return tuple(profiles)


@lru_cache(maxsize=1)
def classic_control_performance_profile() -> ClassicControlPerformanceProfile:
    asset = _performance_profile_asset()
    acceptance_targets = {
        str(key): float(value)
        for key, value in dict(asset.get("acceptance_targets", {})).items()
    }
    baseline_cases = tuple(
        ClassicControlPerformanceBaselineCase(
            case_id=str(item["case_id"]),
            package_id=str(item["package_id"]),
            build_time_ms=float(item["build_time_ms"]),
            functional_completeness=float(item["functional_completeness"]),
            numeric_stability=float(item["numeric_stability"]),
            frequency_points=int(item["frequency_points"]),
        )
        for item in asset.get("baseline_cases", ())
    )
    return ClassicControlPerformanceProfile(
        profile_id=str(asset.get("profile_id", "")),
        stage=ClassicControlStage(str(asset.get("stage", ClassicControlStage.FOUNDATION_FREEZE.value))),
        version=str(asset.get("version", "1.0.0")),
        measurement_policy=str(asset.get("measurement_policy", "")),
        acceptance_targets=acceptance_targets,
        baseline_cases=baseline_cases,
        hardware_evaluation_lanes=tuple(
            str(name) for name in asset.get("hardware_evaluation_lanes", ())
        ),
    )


def classic_control_performance_profile_id() -> str:
    return classic_control_performance_profile().profile_id


def classic_control_performance_measurement_policy() -> str:
    return classic_control_performance_profile().measurement_policy


def classic_control_performance_baseline_cases() -> Tuple[ClassicControlPerformanceBaselineCase, ...]:
    return classic_control_performance_profile().baseline_cases


def classic_control_performance_baseline_case(
    case_id: str,
) -> Optional[ClassicControlPerformanceBaselineCase]:
    return _find_by_attr(
        classic_control_performance_baseline_cases(),
        "case_id",
        case_id,
    )


def classic_control_performance_baseline_case_find(
    case_id: str,
) -> Optional[ClassicControlPerformanceBaselineCase]:
    return classic_control_performance_baseline_case(case_id)


@lru_cache(maxsize=1)
def classic_control_foundation_backflow_targets() -> Tuple[str, ...]:
    asset = _foundation_asset()
    configured = tuple(str(name) for name in asset.get("foundation_backflow_targets", ()))
    if configured:
        return configured

    derived = []
    for point in classic_control_shared_foundation_reuse_points():
        if point.writeback_target and point.writeback_target not in derived:
            derived.append(point.writeback_target)
    return tuple(derived)


@lru_cache(maxsize=1)
def classic_control_public_capabilities() -> Tuple[str, ...]:
    return tuple(str(name) for name in _foundation_asset().get("public_capabilities", ()))


@lru_cache(maxsize=1)
def classic_control_internal_validation_capabilities() -> Tuple[str, ...]:
    return tuple(
        str(name)
        for name in _foundation_asset().get("internal_validation_only_capabilities", ())
    )


def classic_control_frozen_objects() -> Tuple[str, ...]:
    return classic_control_foundation_packet().frozen_objects


def classic_control_integration_targets() -> Tuple[str, ...]:
    return classic_control_foundation_packet().integration_targets


def classic_control_workspace_entry_asset_path() -> str:
    return classic_control_foundation_packet().workspace_entry_asset_path


def classic_control_reference_alignment() -> Dict[str, Any]:
    return dict(classic_control_foundation_packet().reference_alignment)


def classic_control_hardware_evaluation_lanes() -> Tuple[str, ...]:
    return classic_control_foundation_packet().hardware_evaluation_lanes


def classic_control_workspace_entry_routes() -> Tuple[ClassicControlWorkspaceEntryRoute, ...]:
    asset = _foundation_asset()
    return tuple(
        ClassicControlWorkspaceEntryRoute(
            route_id=str(item["route_id"]),
            display_name=str(item.get("display_name", item["route_id"])),
            target=str(item["target"]),
            package_kinds=tuple(str(name) for name in item.get("package_kinds", ())),
            required_objects=tuple(str(name) for name in item.get("required_objects", ())),
            commitment=ClassicControlCommitmentLevel(str(item["commitment"])),
            project_space_family=str(item.get("project_space_family", "")),
            scheduler_lane=str(item.get("scheduler_lane", "")),
            public=bool(item.get("public", True)),
        )
        for item in asset.get("workspace_entry_routes", ())
    )


def classic_control_workspace_route_contracts() -> Tuple[ClassicControlWorkspaceEntryRoute, ...]:
    return classic_control_workspace_entry_routes()


def classic_control_workspace_route_contract_find(
    route_id: str,
) -> ClassicControlWorkspaceEntryRoute:
    for route in classic_control_workspace_route_contracts():
        if route.route_id == route_id:
            return route
    raise ValueError(f"unknown classic control workspace route contract: {route_id}")


@lru_cache(maxsize=2)
def _cached_public_sample_packages(
    public_only: bool,
) -> Tuple[ClassicControlPublicSamplePackage, ...]:
    samples = []
    for case in classic_control_acceptance_cases(public_only=public_only):
        (
            package,
            provenance_diagnostics,
            resolved_asset_path,
            asset_source,
            frozen_asset_present,
            frozen_package_id,
        ) = _resolve_public_sample_package(case)
        contract_evaluation = classic_control_validate_diagnostic_contract(package)
        samples.append(
            ClassicControlPublicSamplePackage(
                sample_id=case.case_id,
                title=case.title,
                workflow_role=case.workflow_role,
                package_kind=case.package_kind,
                description=case.description,
                asset_path=case.asset_path,
                resolved_asset_path=resolved_asset_path,
                asset_source=asset_source,
                frozen_asset_present=frozen_asset_present,
                frozen_package_id=frozen_package_id,
                template_id=case.template_id,
                scenario=case.scenario,
                result_package=package,
                diagnostics=(
                    provenance_diagnostics
                    + _sample_diagnostics(case, package)
                    + contract_evaluation.diagnostics
                ),
            )
        )
    return tuple(samples)


def classic_control_public_sample_packages(
    *,
    public_only: bool = True,
) -> Tuple[ClassicControlPublicSamplePackage, ...]:
    return deepcopy(_cached_public_sample_packages(public_only))


def classic_control_public_sample_package(
    sample_id: str,
    *,
    public_only: bool = True,
) -> Optional[ClassicControlPublicSamplePackage]:
    return _find_by_attr(
        classic_control_public_sample_packages(public_only=public_only),
        "sample_id",
        sample_id,
    )


def classic_control_public_sample_package_find(
    sample_id: str,
    *,
    public_only: bool = True,
) -> Optional[ClassicControlPublicSamplePackage]:
    return classic_control_public_sample_package(sample_id, public_only=public_only)


def _public_acceptance_surfaces(
    *,
    case_reports: Optional[Tuple[ClassicControlAcceptanceCaseReport, ...]] = None,
    public_sample_packages: Optional[Tuple[ClassicControlPublicSamplePackage, ...]] = None,
    route_contracts: Optional[Tuple[ClassicControlWorkspaceEntryRoute, ...]] = None,
    workspace_entry_id: Optional[str] = None,
) -> Tuple[ClassicControlPublicAcceptanceSurface, ...]:
    reports = (
        classic_control_acceptance_evaluation(public_only=True).case_reports
        if case_reports is None
        else case_reports
    )
    public_samples = (
        classic_control_public_sample_packages(public_only=True)
        if public_sample_packages is None
        else public_sample_packages
    )
    routes = classic_control_workspace_entry_routes() if route_contracts is None else route_contracts
    entry_id = (
        str(_foundation_asset().get("workspace_entry_id", ""))
        if workspace_entry_id is None
        else workspace_entry_id
    )
    sample_by_id = {sample.sample_id: sample for sample in public_samples}
    surfaces = []
    for report in reports:
        if not report.case.public:
            continue
        sample = sample_by_id.get(report.case.case_id)
        sample_targets = tuple(
            sample.result_package.entry_targets if sample is not None else report.result_package.entry_targets
        )
        route_ids = []
        route_targets = []
        for route in routes:
            if report.case.package_kind not in route.package_kinds:
                continue
            if route.target not in sample_targets:
                continue
            route_ids.append(route.route_id)
            route_targets.append(route.target)
        surfaces.append(
            ClassicControlPublicAcceptanceSurface(
                case_id=report.case.case_id,
                title=report.case.title,
                package_kind=report.case.package_kind,
                package_id=report.result_package.package_id,
                template_id=report.case.template_id,
                asset_path=report.case.asset_path,
                workspace_entry_id=entry_id,
                route_ids=tuple(route_ids),
                route_targets=tuple(route_targets),
                failing_gate_ids=_acceptance_case_report_failing_gate_ids(report),
                passed=report.passed,
                metrics=dict(report.metrics),
            )
        )
    return tuple(surfaces)


def classic_control_public_acceptance_surfaces() -> Tuple[ClassicControlPublicAcceptanceSurface, ...]:
    return _public_acceptance_surfaces()


def classic_control_public_acceptance_surface_find(
    case_id: str,
) -> Optional[ClassicControlPublicAcceptanceSurface]:
    return _find_by_attr(
        classic_control_public_acceptance_surfaces(),
        "case_id",
        case_id,
    )


def load_classic_control_frozen_sample_package(
    case: ClassicControlAcceptanceCase | str,
) -> ClassicControlAssetPackage:
    acceptance_case = _acceptance_case_by_id(case) if isinstance(case, str) else case
    return deepcopy(_cached_frozen_sample_package(acceptance_case.case_id))


def classic_control_acceptance_case_report(
    case: ClassicControlAcceptanceCase | str,
) -> ClassicControlAcceptanceCaseReport:
    acceptance_case = _acceptance_case_by_id(case) if isinstance(case, str) else case
    return deepcopy(_cached_acceptance_case_report(acceptance_case.case_id))


def _acceptance_case_report_metric_value(
    report: ClassicControlAcceptanceCaseReport,
    gate: ClassicControlAcceptanceGateSpec,
) -> Optional[float]:
    metric_map = {
        "formal_object_linkage_ratio": "functional_completeness",
        "package_kind_coverage_ratio": "package_kind_match",
        "finite_frequency_response_ratio": "numeric_stability",
        "package_build_time_ms": "build_time_ms",
    }
    metric_key = metric_map.get(gate.metric_id)
    if metric_key is None:
        return None
    return float(report.metrics[metric_key])


def _acceptance_case_report_failing_gate_ids(
    report: ClassicControlAcceptanceCaseReport,
) -> Tuple[str, ...]:
    failing_gate_ids = []
    for gate_id in report.case.gate_ids:
        gate = classic_control_acceptance_gate_spec_find(gate_id)
        if gate is None:
            failing_gate_ids.append(gate_id)
            continue
        actual = _acceptance_case_report_metric_value(report, gate)
        if actual is None:
            failing_gate_ids.append(gate.gate_id)
            continue
        passed = actual >= gate.threshold if gate.comparator == ">=" else actual <= gate.threshold
        if not passed:
            failing_gate_ids.append(gate.gate_id)
    return tuple(failing_gate_ids)


def _acceptance_case_public_sample_alignment(case: ClassicControlAcceptanceCase) -> float:
    if case.package_kind not in _REQUIRED_PACKAGE_KINDS:
        return 0.0
    if not case.public:
        return 1.0
    sample = next(
        (
            item
            for item in classic_control_public_sample_packages(public_only=True)
            if item.sample_id == case.case_id
        ),
        None,
    )
    if sample is None:
        return 0.0
    return 1.0 if sample.package_kind == case.package_kind else 0.0


def classic_control_acceptance_case_reports(
    *,
    public_only: bool = False,
) -> Tuple[ClassicControlAcceptanceCaseReport, ...]:
    return tuple(
        classic_control_acceptance_case_report(case)
        for case in classic_control_acceptance_cases(public_only=public_only)
    )


def classic_control_acceptance_evaluation(
    *,
    public_only: bool = False,
) -> ClassicControlAcceptanceEvaluation:
    case_reports = classic_control_acceptance_case_reports(public_only=public_only)
    workflow_ids = tuple(item.workflow_id for item in classic_control_workflow_contracts())
    covered_workflows = {
        workflow_id
        for report in case_reports
        for workflow_id in report.case.workflow_lanes
        if report.metrics["workflow_coverage_ratio"] >= 1.0
    }
    covered_package_kinds = {
        report.case.package_kind
        for report in case_reports
        if report.metrics["package_kind_match"] >= 1.0
    }
    public_case_reports = tuple(report for report in case_reports if report.case.public)
    metrics = {
        "minimum_functional_completeness": (
            min(report.metrics["functional_completeness"] for report in case_reports)
            if case_reports
            else 0.0
        ),
        "minimum_numeric_stability": (
            min(report.metrics["numeric_stability"] for report in case_reports)
            if case_reports
            else 0.0
        ),
        "maximum_build_time_ms": (
            max(report.metrics["build_time_ms"] for report in case_reports)
            if case_reports
            else float("inf")
        ),
        "workflow_coverage_ratio": (
            float(len(covered_workflows) / len(workflow_ids))
            if workflow_ids
            else 1.0
        ),
        "package_kind_coverage_ratio": (
            float(len(covered_package_kinds) / len(_REQUIRED_PACKAGE_KINDS))
            if _REQUIRED_PACKAGE_KINDS
            else 1.0
        ),
        "frozen_sample_reproducibility_ratio": (
            float(
                sum(report.metrics["frozen_package_id_match"] for report in case_reports)
                / len(case_reports)
            )
            if case_reports
            else 0.0
        ),
        "frozen_asset_ready_ratio": (
            float(
                sum(report.metrics["frozen_package_id_match"] for report in case_reports)
                / len(case_reports)
            )
            if case_reports
            else 0.0
        ),
        "public_case_pass_ratio": (
            float(sum(1 for report in public_case_reports if report.passed) / len(public_case_reports))
            if public_case_reports
            else 0.0
        ),
        "diagnostic_contract_ratio": (
            float(sum(report.metrics["diagnostic_contract_ratio"] for report in case_reports) / len(case_reports))
            if case_reports
            else 0.0
        ),
    }

    diagnostics = []
    for report in case_reports:
        diagnostics.extend(report.diagnostics)

    failing_gate_ids = []
    for gate in classic_control_acceptance_gates():
        actual = _gate_metric_value(gate, metrics)
        if actual is None:
            failing_gate_ids.append(gate.gate_id)
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_CONTROL_ACCEPTANCE_METRIC_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message=f"missing classic-control acceptance metric: {gate.metric_id}",
                    context={"gate_id": gate.gate_id},
                )
            )
            continue
        passed = (
            actual >= gate.threshold if gate.comparator == ">=" else actual <= gate.threshold
        )
        if not passed:
            failing_gate_ids.append(gate.gate_id)
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_CONTROL_ACCEPTANCE_GATE_FAILED",
                    severity=DiagnosticSeverity.WARNING,
                    message=f"classic-control foundation acceptance gate {gate.gate_id} failed",
                    context={
                        "metric_id": gate.metric_id,
                        "actual": actual,
                        "threshold": gate.threshold,
                        "comparator": gate.comparator,
                    },
                )
            )

    if metrics["workflow_coverage_ratio"] < 1.0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_ACCEPTANCE_WORKFLOW_SUITE_INCOMPLETE",
                severity=DiagnosticSeverity.WARNING,
                message="classic-control acceptance suite does not cover every frozen workflow",
                context={
                    "covered_workflows": sorted(covered_workflows),
                    "required_workflows": list(workflow_ids),
                },
            )
        )
    if metrics["package_kind_coverage_ratio"] < 1.0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_ACCEPTANCE_PACKAGE_SUITE_INCOMPLETE",
                severity=DiagnosticSeverity.WARNING,
                message="classic-control acceptance suite does not cover every frozen formal package kind",
                context={
                    "covered_package_kinds": sorted(covered_package_kinds),
                    "required_package_kinds": list(_REQUIRED_PACKAGE_KINDS),
                },
            )
        )
    if metrics["frozen_sample_reproducibility_ratio"] < 1.0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_ACCEPTANCE_REPRODUCIBILITY_INCOMPLETE",
                severity=DiagnosticSeverity.WARNING,
                message="one or more frozen public sample packages are not reproducible from the current formal builders",
                context={"frozen_sample_reproducibility_ratio": metrics["frozen_sample_reproducibility_ratio"]},
            )
        )
    if (
        not failing_gate_ids
        and metrics["workflow_coverage_ratio"] >= 1.0
        and metrics["package_kind_coverage_ratio"] >= 1.0
        and metrics["frozen_sample_reproducibility_ratio"] >= 1.0
    ):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_ACCEPTANCE_GATE_PASSED",
                severity=DiagnosticSeverity.INFO,
                message="classic-control foundation acceptance gates and frozen sample reproducibility checks are satisfied",
                context={"gate_count": len(classic_control_acceptance_gates())},
            )
        )

    passed = (
        not failing_gate_ids
        and all(report.passed for report in case_reports)
        and metrics["workflow_coverage_ratio"] >= 1.0
        and metrics["package_kind_coverage_ratio"] >= 1.0
        and metrics["frozen_sample_reproducibility_ratio"] >= 1.0
    )
    return ClassicControlAcceptanceEvaluation(
        metrics=metrics,
        case_reports=case_reports,
        passed=passed,
        failing_gate_ids=tuple(failing_gate_ids),
        diagnostics=tuple(diagnostics),
    )


def classic_control_acceptance_case_report_format(
    report: ClassicControlAcceptanceCaseReport | ClassicControlAcceptanceCase | str,
) -> str:
    formatted_report = report
    if not isinstance(report, ClassicControlAcceptanceCaseReport):
        formatted_report = classic_control_acceptance_case_report(report)

    assert isinstance(formatted_report, ClassicControlAcceptanceCaseReport)
    package = formatted_report.result_package
    metrics = formatted_report.metrics
    failing_gate_ids = _acceptance_case_report_failing_gate_ids(formatted_report)
    template_asset_ready = any(
        template.template_id == formatted_report.case.template_id
        and _resolve_asset_path(template.asset_path).exists()
        for template in classic_control_template_assets()
    )
    frozen_asset_ready = _resolve_asset_path(formatted_report.case.asset_path).exists()
    lines = [
        f"AcceptanceCase: {formatted_report.case.case_id}",
        f"PackageKind: {formatted_report.case.package_kind}",
        f"PackageId: {package.package_id}",
        f"Public: {'yes' if formatted_report.case.public else 'no'}",
        f"Passed: {'yes' if formatted_report.passed else 'no'}",
        f"FunctionalCompleteness: {metrics['functional_completeness']:.6f}",
        f"NumericStability: {metrics['numeric_stability']:.6f}",
        f"BuildTimeMs: {metrics['build_time_ms']:.6f}",
        f"WorkflowCoverage: {metrics['workflow_coverage_ratio']:.6f}",
        f"PackageKindMatch: {metrics['package_kind_match']:.6f}",
        f"TemplateAssetReady: {'yes' if template_asset_ready else 'no'}",
        f"FrozenAssetReady: {'yes' if frozen_asset_ready else 'no'}",
        (
            "PublicSampleAlignment: "
            f"{'yes' if _acceptance_case_public_sample_alignment(formatted_report.case) >= 1.0 else 'no'}"
        ),
        f"FailingGates: {len(failing_gate_ids)}",
    ]
    lines.extend(
        f"FailingGate[{index}]: {gate_id}"
        for index, gate_id in enumerate(failing_gate_ids)
    )
    return "\n".join(lines) + "\n"


def classic_control_write_acceptance_case_report_document(
    output_path: str | Path,
    report: ClassicControlAcceptanceCaseReport | ClassicControlAcceptanceCase | str,
) -> Path:
    rendered = classic_control_acceptance_case_report_format(report)
    path = Path(output_path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(rendered, encoding="utf-8")
    return path


def classic_control_acceptance_evaluation_format(
    evaluation: Optional[ClassicControlAcceptanceEvaluation] = None,
    *,
    public_only: bool = False,
) -> str:
    if evaluation is None:
        evaluation = classic_control_acceptance_evaluation(public_only=public_only)

    lines = [
        f"PublicOnly: {'yes' if public_only else 'no'}",
        f"CaseReports: {len(evaluation.case_reports)}",
        f"Passed: {'yes' if evaluation.passed else 'no'}",
        f"MinFunctionalCompleteness: {evaluation.metrics['minimum_functional_completeness']:.6f}",
        f"MinNumericStability: {evaluation.metrics['minimum_numeric_stability']:.6f}",
        f"MaxBuildTimeMs: {evaluation.metrics['maximum_build_time_ms']:.6f}",
        f"WorkflowCoverage: {evaluation.metrics['workflow_coverage_ratio']:.6f}",
        f"PackageKindCoverage: {evaluation.metrics['package_kind_coverage_ratio']:.6f}",
        f"FrozenAssetReady: {evaluation.metrics['frozen_asset_ready_ratio']:.6f}",
        f"PublicCasePassRatio: {evaluation.metrics['public_case_pass_ratio']:.6f}",
        f"FailingGates: {len(evaluation.failing_gate_ids)}",
    ]
    lines.extend(
        f"FailingGate[{index}]: {gate_id}"
        for index, gate_id in enumerate(evaluation.failing_gate_ids)
    )
    return "\n".join(lines) + "\n"


def classic_control_write_acceptance_evaluation_document(
    output_path: str | Path,
    evaluation: Optional[ClassicControlAcceptanceEvaluation] = None,
    *,
    public_only: bool = False,
) -> Path:
    rendered = classic_control_acceptance_evaluation_format(
        evaluation,
        public_only=public_only,
    )
    path = Path(output_path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(rendered, encoding="utf-8")
    return path


def classic_control_foundation_packet() -> ClassicControlFoundationPacket:
    asset = _foundation_asset()
    surface_packet = _surface_packet()
    public_samples = classic_control_public_sample_packages(public_only=True)
    acceptance_evaluation = classic_control_acceptance_evaluation(public_only=False)
    route_contracts = classic_control_workspace_entry_routes()
    capability_commitments = classic_control_capability_commitments()
    relationship_contracts = classic_control_relationship_contracts()
    delivery_checklist = classic_control_delivery_checklist()
    user_role_profiles = classic_control_user_role_profiles()
    shared_reuse_points = classic_control_shared_foundation_reuse_points()
    backflow_targets = classic_control_foundation_backflow_targets()
    reference_profiles = classic_control_reference_profiles()
    external_bridge_policy = classic_control_external_bridge_policy()
    diagnostics = list(surface_packet.diagnostics)
    workflow_ids = {item.workflow_id for item in classic_control_workflow_contracts()}
    frozen_objects = {str(name) for name in asset.get("frozen_objects", ())}
    public_capabilities = classic_control_public_capabilities()
    internal_validation_capabilities = classic_control_internal_validation_capabilities()
    integration_targets = tuple(str(name) for name in asset.get("integration_targets", ()))
    missing_assets = [
        path
        for path in asset.get("asset_paths", ())
        if not _resolve_asset_path(str(path)).exists()
    ]

    if not surface_packet.native_library_loaded:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_FOUNDATION_NATIVE_PENDING",
                severity=DiagnosticSeverity.WARNING,
                message="classic control foundation contracts are frozen but native runtime integration is not loaded",
                context={"integration_targets": list(asset.get("integration_targets", ()))},
            )
        )
    if missing_assets:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_FOUNDATION_ASSET_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="one or more classic-control foundation assets are missing",
                context={"missing_assets": missing_assets},
            )
        )
    else:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_FOUNDATION_FROZEN",
                severity=DiagnosticSeverity.INFO,
                message="classic control analysis freezes formal objects, acceptance gates, templates, and machine entry routes",
                context={
                    "frozen_objects": list(asset.get("frozen_objects", ())),
                    "integration_targets": list(asset.get("integration_targets", ())),
                },
            )
        )

    if not route_contracts:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_FOUNDATION_ROUTE_CONTRACTS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="classic control foundation is missing whole-machine route contracts",
                context={"integration_targets": list(asset.get("integration_targets", ()))},
            )
        )

    if not shared_reuse_points:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_SHARED_FOUNDATION_REUSE_POINTS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="classic control foundation is missing formal shared-foundation reuse points",
                context={"packet": str(asset.get("packet", CLASSIC_CONTROL_FOUNDATION_PACKET))},
            )
        )
    if not backflow_targets:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_FOUNDATION_BACKFLOW_TARGETS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="classic control foundation does not declare document-02 backflow targets for reusable contracts",
                context={"packet": str(asset.get("packet", CLASSIC_CONTROL_FOUNDATION_PACKET))},
            )
        )
    if not reference_profiles:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_REFERENCE_PROFILES_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="classic control foundation is missing frozen reference profiles for workflow and threshold alignment",
                context={"packet": str(asset.get("packet", CLASSIC_CONTROL_FOUNDATION_PACKET))},
            )
        )

    if not capability_commitments:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_CAPABILITY_COMMITMENTS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="classic control foundation is missing the formal capability commitment ledger",
                context={"packet": str(asset.get("packet", CLASSIC_CONTROL_FOUNDATION_PACKET))},
            )
        )
    else:
        covered_capabilities = {
            capability
            for commitment in capability_commitments
            for capability in commitment.covered_capabilities
        }
        missing_public_capabilities = sorted(set(public_capabilities) - covered_capabilities)
        missing_internal_capabilities = sorted(
            set(internal_validation_capabilities) - covered_capabilities
        )
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_CAPABILITY_COMMITMENT_COVERAGE",
                severity=(
                    DiagnosticSeverity.INFO
                    if not missing_public_capabilities and not missing_internal_capabilities
                    else DiagnosticSeverity.WARNING
                ),
                message="classic control capability commitments cover all public and internal-validation capabilities"
                if not missing_public_capabilities and not missing_internal_capabilities
                else "classic control capability commitments do not cover every declared public or internal-validation capability",
                context={
                    "missing_public_capabilities": missing_public_capabilities,
                    "missing_internal_capabilities": missing_internal_capabilities,
                },
            )
        )
        integration_target_set = set(integration_targets)
        for commitment in capability_commitments:
            commitment_passed = (
                bool(commitment.covered_capabilities)
                and set(commitment.served_workflows).issubset(workflow_ids)
                and bool(commitment.evidence_assets)
                and bool(commitment.summary)
            )
            if commitment.commitment == ClassicControlCommitmentLevel.PUBLIC_FREEZE:
                commitment_passed = commitment_passed and set(commitment.integration_targets).issubset(
                    integration_target_set
                )
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_CONTROL_CAPABILITY_COMMITMENT_READY",
                    severity=DiagnosticSeverity.INFO if commitment_passed else DiagnosticSeverity.WARNING,
                    message="classic control capability commitment is frozen and queryable"
                    if commitment_passed
                    else "classic control capability commitment is inconsistent with workflows, evidence, or integration targets",
                    context={
                        "capability_id": commitment.capability_id,
                        "commitment": commitment.commitment.value,
                        "disposition": commitment.disposition.value,
                        "passed": commitment_passed,
                    },
                )
            )

    if not relationship_contracts:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_RELATIONSHIP_CONTRACTS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="classic control foundation is missing formal relationship contracts for workflows and shared foundations",
                context={"packet": str(asset.get("packet", CLASSIC_CONTROL_FOUNDATION_PACKET))},
            )
        )
    else:
        relationship_counterparts = {item.counterpart_id for item in relationship_contracts}
        missing_counterparts = sorted(
            set(_REQUIRED_RELATIONSHIP_COUNTERPARTS) - relationship_counterparts
        )
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_RELATIONSHIP_CONTRACT_COVERAGE",
                severity=DiagnosticSeverity.INFO if not missing_counterparts else DiagnosticSeverity.WARNING,
                message="classic control relationship contracts cover workflows, references, and shared foundations"
                if not missing_counterparts
                else "classic control relationship contracts are missing one or more required workflow, reference, or foundation counterparts",
                context={"missing_counterparts": missing_counterparts},
            )
        )
        for relationship in relationship_contracts:
            relationship_passed = bool(relationship.summary) and bool(relationship.evidence_assets)
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_CONTROL_RELATIONSHIP_CONTRACT_READY",
                    severity=DiagnosticSeverity.INFO if relationship_passed else DiagnosticSeverity.WARNING,
                    message="classic control relationship contract is frozen and backed by evidence assets"
                    if relationship_passed
                    else "classic control relationship contract is missing summary text or evidence assets",
                    context={
                        "relationship_id": relationship.relationship_id,
                        "counterpart_id": relationship.counterpart_id,
                        "relationship_type": relationship.relationship_type.value,
                        "passed": relationship_passed,
                    },
                )
            )

    if not delivery_checklist:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_DELIVERY_CHECKLIST_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="classic control foundation is missing the stage delivery checklist",
                context={"packet": str(asset.get("packet", CLASSIC_CONTROL_FOUNDATION_PACKET))},
            )
        )
    else:
        present_categories = {item.category for item in delivery_checklist}
        missing_categories = [
            category.value
            for category in _REQUIRED_DELIVERY_CATEGORIES
            if category not in present_categories
        ]
        not_ready_items = [item.delivery_id for item in delivery_checklist if not item.ready]
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_DELIVERY_CHECKLIST_READY",
                severity=(
                    DiagnosticSeverity.INFO
                    if not missing_categories and not not_ready_items
                    else DiagnosticSeverity.WARNING
                ),
                message="classic control delivery checklist covers function, performance, diagnostics, documentation, templates, public samples, and integration"
                if not missing_categories and not not_ready_items
                else "classic control delivery checklist is missing required categories or still contains unready items",
                context={
                    "missing_categories": missing_categories,
                    "not_ready_items": not_ready_items,
                },
            )
        )

    if not user_role_profiles:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_USER_ROLE_PROFILES_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="classic control foundation is missing formal user-role support profiles",
                context={"packet": str(asset.get("packet", CLASSIC_CONTROL_FOUNDATION_PACKET))},
            )
        )
    else:
        known_capabilities = set(public_capabilities) | set(internal_validation_capabilities)
        role_ids = {item.role_id for item in user_role_profiles}
        missing_role_ids = sorted(set(_REQUIRED_ROLE_IDS) - role_ids)
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_USER_ROLE_PROFILE_COVERAGE",
                severity=DiagnosticSeverity.INFO if not missing_role_ids else DiagnosticSeverity.WARNING,
                message="classic control user-role profiles cover both formal user groups"
                if not missing_role_ids
                else "classic control user-role profiles are missing one or more required formal user groups",
                context={"missing_role_ids": missing_role_ids},
            )
        )
        for role in user_role_profiles:
            role_passed = (
                set(role.served_workflows).issubset(workflow_ids)
                and set(role.required_capabilities).issubset(known_capabilities)
                and bool(role.evidence_assets)
                and bool(role.summary)
            )
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_CONTROL_USER_ROLE_PROFILE_READY",
                    severity=DiagnosticSeverity.INFO if role_passed else DiagnosticSeverity.WARNING,
                    message="classic control user-role profile is frozen and supported by evidence assets"
                    if role_passed
                    else "classic control user-role profile is inconsistent with workflows, capabilities, or evidence assets",
                    context={"role_id": role.role_id, "passed": role_passed},
                )
            )

    if not external_bridge_policy:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_EXTERNAL_BRIDGE_POLICY_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="classic control foundation is missing the consolidated external bridge policy",
                context={"packet": str(asset.get("packet", CLASSIC_CONTROL_FOUNDATION_PACKET))},
            )
        )
    else:
        required_policy_keys = {"temporary_bridge_scope", "replacement_plan", "exit_condition"}
        missing_policy_keys = sorted(required_policy_keys - set(external_bridge_policy))
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_EXTERNAL_BRIDGE_POLICY_READY",
                severity=DiagnosticSeverity.INFO if not missing_policy_keys else DiagnosticSeverity.WARNING,
                message="classic control external bridge policy is frozen with explicit scope, replacement, and exit conditions"
                if not missing_policy_keys
                else "classic control external bridge policy is missing required scope, replacement, or exit fields",
                context={"missing_policy_keys": missing_policy_keys},
            )
        )

    backflow_target_set = set(backflow_targets)
    for point in shared_reuse_points:
        point_passed = True
        if not set(point.workflow_lanes).issubset(workflow_ids):
            point_passed = False
        if not set(point.required_objects).issubset(frozen_objects):
            point_passed = False
        if not point.writeback_target or point.writeback_target not in backflow_target_set:
            point_passed = False
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_SHARED_FOUNDATION_REUSE_POINT_READY",
                severity=DiagnosticSeverity.INFO if point_passed else DiagnosticSeverity.WARNING,
                message="classic control shared-foundation reuse point is frozen and ready for engineering writeback"
                if point_passed
                else "classic control shared-foundation reuse point is inconsistent with workflows, objects, or backflow targets",
                context={
                    "reuse_id": point.reuse_id,
                    "foundation_owner": point.foundation_owner,
                    "writeback_target": point.writeback_target,
                    "passed": point_passed,
                },
            )
            )

    package_kind_coverage_ratio = acceptance_evaluation.metrics.get("package_kind_coverage_ratio", 0.0)
    if package_kind_coverage_ratio < 1.0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_FOUNDATION_PACKAGE_KIND_COVERAGE_INCOMPLETE",
                severity=DiagnosticSeverity.WARNING,
                message="classic control foundation acceptance does not yet cover every frozen formal package kind",
                context={"package_kind_coverage_ratio": package_kind_coverage_ratio},
            )
        )
    else:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_FOUNDATION_PACKAGE_KIND_COVERAGE_READY",
                severity=DiagnosticSeverity.INFO,
                message="classic control foundation acceptance covers result-object, tuning-cache, and regression package kinds",
                context={"package_kind_coverage_ratio": package_kind_coverage_ratio},
            )
        )

    diagnostics.extend(acceptance_evaluation.diagnostics)
    if acceptance_evaluation.metrics.get("diagnostic_contract_ratio", 0.0) < 1.0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_FOUNDATION_DIAGNOSTIC_CONTRACT_INCOMPLETE",
                severity=DiagnosticSeverity.WARNING,
                message="one or more classic-control public samples violate the frozen diagnostic contract",
                context={
                    "diagnostic_contract_ratio": acceptance_evaluation.metrics.get(
                        "diagnostic_contract_ratio", 0.0
                    )
                },
            )
        )

    return ClassicControlFoundationPacket(
        packet=str(asset["packet"]),
        stage=ClassicControlStage(str(asset["stage"])),
        surface_packet=surface_packet,
        version_semantics=str(asset["version_semantics"]),
        frozen_objects=tuple(str(name) for name in asset.get("frozen_objects", ())),
        public_capabilities=public_capabilities,
        internal_validation_capabilities=internal_validation_capabilities,
        formal_objects=classic_control_formal_objects(),
        formal_asset_packs=classic_control_formal_asset_packs(),
        workflows=classic_control_workflow_contracts(),
        acceptance_gates=classic_control_acceptance_gates(public_only=True),
        acceptance_cases=classic_control_acceptance_cases(public_only=True),
        template_assets=classic_control_template_assets(),
        stage_deliverables=classic_control_stage_deliverables(),
        capability_commitments=capability_commitments,
        relationship_contracts=relationship_contracts,
        delivery_checklist=delivery_checklist,
        user_role_profiles=user_role_profiles,
        external_bridges=classic_control_external_bridges(),
        external_bridge_policy=external_bridge_policy,
        promotion_rules=classic_control_promotion_rules(),
        shared_foundation_reuse_points=shared_reuse_points,
        acceptance_evaluation=acceptance_evaluation,
        public_sample_packages=public_samples,
        workspace_entry_id=str(asset.get("workspace_entry_id", "workspace_entry.classic_control_foundation")),
        workspace_entry_asset_path=str(
            asset.get(
                "workspace_entry_asset",
                "rsrc/hala-control/workspace-entry/classic_control_workspace_entry.json",
            )
        ),
        route_contracts=route_contracts,
        asset_paths=tuple(str(name) for name in asset.get("asset_paths", ())),
        integration_targets=integration_targets,
        shared_foundation_alignment={
            str(key): str(value) for key, value in asset.get("shared_foundation_alignment", {}).items()
        },
        reference_profiles=reference_profiles,
        reference_alignment=dict(asset.get("reference_alignment", {})),
        foundation_backflow_targets=backflow_targets,
        hardware_evaluation_lanes=tuple(str(name) for name in asset.get("hardware_evaluation_lanes", ())),
        diagnostics=tuple(diagnostics),
    )


def _foundation_freeze_gate_report(
    foundation_packet: ClassicControlFoundationPacket,
) -> ClassicControlFoundationFreezeGateReport:
    acceptance = foundation_packet.acceptance_evaluation
    workflow_ids = {item.workflow_id for item in foundation_packet.workflows}
    frozen_objects = set(foundation_packet.frozen_objects)
    backflow_targets = set(foundation_packet.foundation_backflow_targets)
    writeback_documents = classic_control_foundation_writeback_documents()
    workspace_entry_asset_ready = (
        bool(foundation_packet.workspace_entry_asset_path)
        and foundation_packet.workspace_entry_asset_path in foundation_packet.asset_paths
        and _resolve_asset_path(foundation_packet.workspace_entry_asset_path).exists()
    )
    capability_coverage = {
        capability
        for commitment in foundation_packet.capability_commitments
        for capability in commitment.covered_capabilities
    }
    capability_commitments_ready = (
        bool(foundation_packet.capability_commitments)
        and set(foundation_packet.public_capabilities).issubset(capability_coverage)
        and set(foundation_packet.internal_validation_capabilities).issubset(capability_coverage)
    )
    relationship_ready = (
        bool(foundation_packet.relationship_contracts)
        and set(_REQUIRED_RELATIONSHIP_COUNTERPARTS).issubset(
            {item.counterpart_id for item in foundation_packet.relationship_contracts}
        )
    )
    delivery_ready = (
        bool(foundation_packet.delivery_checklist)
        and set(_REQUIRED_DELIVERY_CATEGORIES).issubset(
            {item.category for item in foundation_packet.delivery_checklist}
        )
        and all(item.ready for item in foundation_packet.delivery_checklist)
    )
    role_ready = (
        bool(foundation_packet.user_role_profiles)
        and set(_REQUIRED_ROLE_IDS).issubset(
            {item.role_id for item in foundation_packet.user_role_profiles}
        )
    )
    bridge_policy_ready = {"temporary_bridge_scope", "replacement_plan", "exit_condition"}.issubset(
        foundation_packet.external_bridge_policy
    )
    shared_reuse_ready = bool(foundation_packet.shared_foundation_reuse_points) and all(
        set(point.workflow_lanes).issubset(workflow_ids)
        and set(point.required_objects).issubset(frozen_objects)
        and bool(point.writeback_target)
        and point.writeback_target in backflow_targets
        for point in foundation_packet.shared_foundation_reuse_points
    )
    workspace_routes_ready = _workspace_route_contracts_ready(
        foundation_packet,
        foundation_packet.route_contracts,
        foundation_packet.public_sample_packages,
    )
    asset_sync_report = classic_control_verify_foundation_assets()
    asset_sync_ready = asset_sync_report.in_sync and (
        asset_sync_report.checked_assets == len(foundation_packet.asset_paths)
    )
    writeback_documents_ready = (
        bool(writeback_documents)
        and set(writeback_documents) == backflow_targets
        and all(
            target in document and document.endswith("\n")
            for target, document in writeback_documents.items()
        )
    )
    check_results = {
        "acceptance_evaluation": acceptance.passed,
        "workspace_routes": workspace_routes_ready,
        "workspace_entry_asset": workspace_entry_asset_ready,
        "package_kind_coverage": acceptance.metrics.get(
            "package_kind_coverage_ratio", 0.0
        )
        >= 1.0,
        "reference_profiles": bool(foundation_packet.reference_profiles),
        "foundation_backflow_targets": bool(
            foundation_packet.foundation_backflow_targets
        ),
        "capability_commitments": capability_commitments_ready,
        "relationship_contracts": relationship_ready,
        "delivery_checklist": delivery_ready,
        "user_role_profiles": role_ready,
        "external_bridge_policy": bridge_policy_ready,
        "shared_foundation_reuse_points": shared_reuse_ready,
        "shared_foundation_writeback_documents": writeback_documents_ready,
        "frozen_assets": asset_sync_ready,
    }
    failed_check_ids = tuple(
        check_id for check_id, passed in check_results.items() if not passed
    )
    diagnostics = list(asset_sync_report.diagnostics)
    check_messages = {
        "acceptance_evaluation": (
            "classic control frozen acceptance cases passed all required gates",
            "classic control frozen acceptance cases still have failing gates",
        ),
        "workspace_routes": (
            "classic control workspace routes remain aligned with formal packages and frozen objects",
            "classic control workspace routes are no longer aligned with formal packages or frozen objects",
        ),
        "workspace_entry_asset": (
            "classic control workspace entry asset remains part of the frozen asset inventory",
            "classic control workspace entry asset is missing from the frozen asset inventory",
        ),
        "package_kind_coverage": (
            "classic control acceptance covers every frozen package kind",
            "classic control acceptance does not yet cover every frozen package kind",
        ),
        "reference_profiles": (
            "classic control frozen reference profiles remain declared",
            "classic control frozen reference profiles are missing",
        ),
        "foundation_backflow_targets": (
            "classic control reusable contracts retain explicit backflow targets",
            "classic control reusable contracts are missing explicit backflow targets",
        ),
        "capability_commitments": (
            "classic control capability commitments cover all public and internal validation capabilities",
            "classic control capability commitments no longer cover all public and internal validation capabilities",
        ),
        "relationship_contracts": (
            "classic control relationship contracts still cover required workflows and shared foundations",
            "classic control relationship contracts are missing required workflow or shared-foundation counterparts",
        ),
        "delivery_checklist": (
            "classic control delivery checklist remains complete for foundation freeze",
            "classic control delivery checklist is missing required categories or contains unready items",
        ),
        "user_role_profiles": (
            "classic control user-role profiles still cover both formal audiences",
            "classic control user-role profiles are missing one or more formal audiences",
        ),
        "external_bridge_policy": (
            "classic control external bridge policy still declares scope, replacement, and exit fields",
            "classic control external bridge policy is missing scope, replacement, or exit fields",
        ),
        "shared_foundation_reuse_points": (
            "classic control shared-foundation reuse points remain aligned with workflows, objects, and writeback targets",
            "classic control shared-foundation reuse points are inconsistent with workflows, objects, or writeback targets",
        ),
        "shared_foundation_writeback_documents": (
            "classic control shared-foundation writeback documents remain canonical for every backflow target",
            "classic control shared-foundation writeback documents are missing or inconsistent with the declared backflow targets",
        ),
        "frozen_assets": (
            "classic control frozen assets remain materialized and in sync with the canonical contracts",
            "classic control frozen assets are missing or have drifted from the canonical contracts",
        ),
    }
    check_contexts = {
        "acceptance_evaluation": {
            "workflow_coverage_ratio": float(
                acceptance.metrics.get("workflow_coverage_ratio", 0.0)
            ),
            "public_case_pass_ratio": float(
                acceptance.metrics.get("public_case_pass_ratio", 0.0)
            ),
            "diagnostic_contract_ratio": float(
                acceptance.metrics.get("diagnostic_contract_ratio", 0.0)
            ),
        },
        "workspace_routes": {"route_count": len(foundation_packet.route_contracts)},
        "workspace_entry_asset": {
            "workspace_entry_asset_path": foundation_packet.workspace_entry_asset_path
        },
        "package_kind_coverage": {
            "package_kind_coverage_ratio": float(
                acceptance.metrics.get("package_kind_coverage_ratio", 0.0)
            )
        },
        "reference_profiles": {
            "reference_profile_count": len(foundation_packet.reference_profiles)
        },
        "foundation_backflow_targets": {
            "backflow_target_count": len(foundation_packet.foundation_backflow_targets)
        },
        "capability_commitments": {
            "capability_commitment_count": len(foundation_packet.capability_commitments)
        },
        "relationship_contracts": {
            "relationship_contract_count": len(foundation_packet.relationship_contracts)
        },
        "delivery_checklist": {
            "delivery_item_count": len(foundation_packet.delivery_checklist)
        },
        "user_role_profiles": {
            "user_role_profile_count": len(foundation_packet.user_role_profiles)
        },
        "external_bridge_policy": {
            "policy_keys": sorted(foundation_packet.external_bridge_policy)
        },
        "shared_foundation_reuse_points": {
            "reuse_point_count": len(foundation_packet.shared_foundation_reuse_points)
        },
        "shared_foundation_writeback_documents": {
            "writeback_document_count": len(writeback_documents),
            "backflow_target_count": len(foundation_packet.foundation_backflow_targets),
        },
        "frozen_assets": {
            "checked_assets": asset_sync_report.checked_assets,
            "asset_path_count": len(foundation_packet.asset_paths),
        },
    }
    for check_id, passed in check_results.items():
        ok_message, fail_message = check_messages[check_id]
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_FOUNDATION_FREEZE_GATE_CHECK",
                severity=DiagnosticSeverity.INFO
                if passed
                else DiagnosticSeverity.WARNING,
                message=ok_message if passed else fail_message,
                context={
                    "check_id": check_id,
                    "passed": passed,
                    **check_contexts[check_id],
                },
            )
        )
    diagnostics.append(
        DiagnosticRecord(
            code=(
                "HALA_CONTROL_FOUNDATION_FREEZE_GATE_READY"
                if not failed_check_ids
                else "HALA_CONTROL_FOUNDATION_FREEZE_GATE_BLOCKED"
            ),
            severity=DiagnosticSeverity.INFO
            if not failed_check_ids
            else DiagnosticSeverity.WARNING,
            message=(
                "classic control foundation freeze gate is fully satisfied"
                if not failed_check_ids
                else "classic control foundation freeze gate is blocked by one or more checks"
            ),
            context={
                "failed_check_ids": list(failed_check_ids),
                "check_count": len(check_results),
                "passed_check_count": sum(
                    1 for passed in check_results.values() if passed
                ),
            },
        )
    )
    return ClassicControlFoundationFreezeGateReport(
        packet_id=foundation_packet.packet,
        stage=foundation_packet.stage,
        ready=not failed_check_ids,
        check_results=dict(check_results),
        failed_check_ids=failed_check_ids,
        metrics={
            "workflow_coverage_ratio": float(
                acceptance.metrics.get("workflow_coverage_ratio", 0.0)
            ),
            "package_kind_coverage_ratio": float(
                acceptance.metrics.get("package_kind_coverage_ratio", 0.0)
            ),
            "frozen_asset_ready_ratio": 1.0 if asset_sync_ready else 0.0,
            "diagnostic_contract_ratio": float(
                acceptance.metrics.get("diagnostic_contract_ratio", 0.0)
            ),
            "public_case_pass_ratio": float(
                acceptance.metrics.get("public_case_pass_ratio", 0.0)
            ),
            "route_contract_ready_ratio": 1.0 if workspace_routes_ready else 0.0,
            "checked_asset_count": float(asset_sync_report.checked_assets),
            "writeback_document_count": float(len(writeback_documents)),
            "route_contract_count": float(len(foundation_packet.route_contracts)),
        },
        diagnostics=tuple(diagnostics),
    )


def classic_control_foundation_freeze_gate_report(
) -> ClassicControlFoundationFreezeGateReport:
    return _foundation_freeze_gate_report(classic_control_foundation_packet())


def classic_control_foundation_freeze_ready() -> bool:
    return classic_control_foundation_freeze_gate_report().ready


def classic_control_foundation_freeze_gate_report_format(
    report: Optional[ClassicControlFoundationFreezeGateReport] = None,
) -> str:
    if report is None:
        report = classic_control_foundation_freeze_gate_report()

    lines = [
        f"PacketId: {report.packet_id}",
        f"Stage: {report.stage.value}",
        f"Status: {report.status}",
        f"Ready: {'yes' if report.ready else 'no'}",
        f"Checks: {report.check_count}",
        f"PassedChecks: {report.passed_check_count}",
        f"FailedChecks: {report.failed_check_count}",
        f"WorkflowCoverage: {report.metrics['workflow_coverage_ratio']:.6f}",
        f"PackageKindCoverage: {report.metrics['package_kind_coverage_ratio']:.6f}",
        f"FrozenAssetReady: {report.metrics['frozen_asset_ready_ratio']:.6f}",
        f"DiagnosticContractRatio: {report.metrics['diagnostic_contract_ratio']:.6f}",
        f"PublicCasePassRatio: {report.metrics['public_case_pass_ratio']:.6f}",
        f"RouteContractReady: {report.metrics['route_contract_ready_ratio']:.6f}",
        f"CheckedAssets: {int(report.metrics['checked_asset_count'])}",
        f"RouteContracts: {int(report.metrics['route_contract_count'])}",
        f"Diagnostics: {len(report.diagnostics)}",
    ]
    lines.extend(
        f"Check[{index}]: {check_id} passed={'yes' if passed else 'no'}"
        for index, (check_id, passed) in enumerate(report.check_results.items())
    )
    lines.extend(
        f"FailedCheck[{index}]: {check_id}"
        for index, check_id in enumerate(report.failed_check_ids)
    )
    return "\n".join(lines) + "\n"


def classic_control_write_foundation_freeze_gate_report_document(
    output_path: str | Path,
    report: Optional[ClassicControlFoundationFreezeGateReport] = None,
) -> Path:
    rendered = classic_control_foundation_freeze_gate_report_format(report)
    path = Path(output_path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(rendered, encoding="utf-8")
    return path


def classic_control_first_usable_readiness_report() -> ClassicControlFirstUsableReadinessReport:
    foundation_packet = classic_control_foundation_packet()
    acceptance = foundation_packet.acceptance_evaluation
    freeze_gate_report = _foundation_freeze_gate_report(foundation_packet)

    pending_promotion_capability_ids = []
    for rule in foundation_packet.promotion_rules:
        if (
            rule.capability_id
            and rule.target_commitment == ClassicControlCommitmentLevel.MAINLINE_READY
            and rule.target_stage == ClassicControlStage.FIRST_USABLE_CAPABILITY.value
            and rule.capability_id not in pending_promotion_capability_ids
        ):
            pending_promotion_capability_ids.append(rule.capability_id)

    blocking_bridge_ids = []
    for bridge in foundation_packet.external_bridges:
        if (
            bridge.bridge_id
            and ClassicControlStage.FIRST_USABLE_CAPABILITY.value in bridge.replacement_plan
            and bridge.bridge_id not in blocking_bridge_ids
        ):
            blocking_bridge_ids.append(bridge.bridge_id)

    missing_delivery_categories = []
    for category in _REQUIRED_DELIVERY_CATEGORIES:
        if not any(
            item.ready and item.category == category
            for item in foundation_packet.delivery_checklist
        ):
            missing_delivery_categories.append(category.value)

    blocking_reasons = []
    foundation_ready = freeze_gate_report.ready
    if not foundation_ready:
        blocking_reasons.append("foundation_freeze_gate")
    if not acceptance.passed:
        blocking_reasons.append("acceptance_evaluation")
    if not pending_promotion_capability_ids:
        blocking_reasons.append("promotion_candidates")
    if missing_delivery_categories:
        blocking_reasons.append("delivery_checklist")
    if blocking_bridge_ids:
        blocking_reasons.append("blocking_bridges")

    return ClassicControlFirstUsableReadinessReport(
        packet_id=foundation_packet.packet,
        current_stage=foundation_packet.stage,
        target_stage=ClassicControlStage.FIRST_USABLE_CAPABILITY,
        target_stage_focus=_CLASSIC_CONTROL_FIRST_USABLE_TARGET_STAGE_FOCUS,
        status="ready" if not blocking_reasons else "blocked",
        foundation_ready=foundation_ready,
        acceptance_all_passed=acceptance.passed,
        workflow_coverage_ratio=float(acceptance.metrics.get("workflow_coverage_ratio", 0.0)),
        package_kind_coverage_ratio=float(
            acceptance.metrics.get("package_kind_coverage_ratio", 0.0)
        ),
        frozen_asset_ready_ratio=float(
            acceptance.metrics.get(
                "frozen_asset_ready_ratio",
                acceptance.metrics.get("frozen_sample_reproducibility_ratio", 0.0),
            )
        ),
        public_case_pass_ratio=float(acceptance.metrics.get("public_case_pass_ratio", 0.0)),
        public_capability_count=len(foundation_packet.public_capabilities),
        internal_validation_capability_count=len(
            foundation_packet.internal_validation_capabilities
        ),
        deliverable_count=len(foundation_packet.stage_deliverables),
        external_bridge_count=len(foundation_packet.external_bridges),
        integration_target_count=len(foundation_packet.route_contracts),
        reference_profile_count=len(foundation_packet.reference_profiles),
        pending_promotion_capability_ids=tuple(pending_promotion_capability_ids),
        pending_promotion_capability_count=len(pending_promotion_capability_ids),
        blocking_bridge_ids=tuple(blocking_bridge_ids),
        blocking_bridge_count=len(blocking_bridge_ids),
        missing_delivery_categories=tuple(missing_delivery_categories),
        missing_delivery_category_count=len(missing_delivery_categories),
        blocking_reasons=tuple(blocking_reasons),
        blocking_reason_count=len(blocking_reasons),
    )


def classic_control_first_usable_readiness_report_format(
    report: Optional[ClassicControlFirstUsableReadinessReport] = None,
) -> str:
    if report is None:
        report = classic_control_first_usable_readiness_report()

    lines = [
        f"PacketId: {report.packet_id}",
        f"CurrentStage: {report.current_stage.value}",
        f"TargetStage: {report.target_stage.value}",
        f"TargetStageFocus: {report.target_stage_focus}",
        f"Status: {report.status}",
        f"FoundationReady: {'yes' if report.foundation_ready else 'no'}",
        f"AcceptanceAllPassed: {'yes' if report.acceptance_all_passed else 'no'}",
        f"WorkflowCoverage: {report.workflow_coverage_ratio:.6f}",
        f"PackageKindCoverage: {report.package_kind_coverage_ratio:.6f}",
        f"FrozenAssetReady: {report.frozen_asset_ready_ratio:.6f}",
        f"PublicCasePassRatio: {report.public_case_pass_ratio:.6f}",
        f"PublicCapabilities: {report.public_capability_count}",
        (
            "InternalValidationCapabilities: "
            f"{report.internal_validation_capability_count}"
        ),
        f"Deliverables: {report.deliverable_count}",
        f"ExternalBridges: {report.external_bridge_count}",
        f"IntegrationTargets: {report.integration_target_count}",
        f"ReferenceProfiles: {report.reference_profile_count}",
        f"PendingPromotions: {report.pending_promotion_capability_count}",
        f"BlockingBridges: {report.blocking_bridge_count}",
        f"MissingDeliveryCategories: {report.missing_delivery_category_count}",
        f"BlockingReasons: {report.blocking_reason_count}",
    ]
    lines.extend(
        f"PendingPromotion[{index}]: {capability_id}"
        for index, capability_id in enumerate(report.pending_promotion_capability_ids)
    )
    lines.extend(
        f"BlockingBridge[{index}]: {bridge_id}"
        for index, bridge_id in enumerate(report.blocking_bridge_ids)
    )
    lines.extend(
        f"MissingDeliveryCategory[{index}]: {category}"
        for index, category in enumerate(report.missing_delivery_categories)
    )
    lines.extend(
        f"BlockingReason[{index}]: {reason}"
        for index, reason in enumerate(report.blocking_reasons)
    )
    return "\n".join(lines) + "\n"


def classic_control_write_first_usable_readiness_report_document(
    output_path: str | Path,
    report: Optional[ClassicControlFirstUsableReadinessReport] = None,
) -> Path:
    rendered = classic_control_first_usable_readiness_report_format(report)
    path = Path(output_path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(rendered, encoding="utf-8")
    return path


def classic_control_foundation_source_docs() -> Mapping[str, Tuple[str, ...]]:
    return {
        "python_surface": (
            "src/hala/control/foundation.py",
            "src/hala/control/__init__.py",
        ),
        "native_surface": (
            "csrc/legacy/control/hala_control_classic_freeze.h",
            "csrc/legacy/control/hala_control_classic_freeze.c",
        ),
        "rust_surface": (
            "rsrc/hala-control/src/lib.rs",
        ),
        "python_validation_surface": (
            "src/hala/control/test_foundation_contracts.py",
        ),
        "native_validation_surface": (
            "csrc/legacy/control/test_hala_control_classic_freeze.c",
        ),
        "rust_validation_surface": (
            "rsrc/hala-control/src/lib.rs",
        ),
        "asset_surface": tuple(str(name) for name in _foundation_asset().get("asset_paths", ())),
        "validation_surface": (
            "tests/test_phase1_foundation.py",
            "tests/test_hala_python.py",
            "tests/test_control.py",
            "src/hala/control/test_foundation_contracts.py",
            "csrc/legacy/control/test_hala_control_classic_freeze.c",
            "rsrc/hala-control/src/lib.rs",
        ),
    }


def _canonical_writeback_target(target_ref: str | Path) -> str | None:
    lookup_key = str(target_ref).replace("\\", "/").strip()
    if not lookup_key:
        return None

    documents = classic_control_foundation_writeback_documents()
    if lookup_key in documents:
        return lookup_key

    basename = Path(lookup_key).name
    for target in documents:
        if Path(target).name == basename:
            return target
    return None


def _shared_foundation_alignment_note(
    point: ClassicControlSharedFoundationReusePoint,
) -> str:
    alignment = classic_control_foundation_packet().shared_foundation_alignment
    alignment_key = _SHARED_FOUNDATION_ALIGNMENT_KEYS_BY_OWNER.get(
        point.foundation_owner
    )
    if alignment_key is None:
        return ""
    return str(alignment.get(alignment_key, ""))


def _shared_foundation_writeback_document_format(
    point: ClassicControlSharedFoundationReusePoint,
) -> str:
    alignment_note = _shared_foundation_alignment_note(point)
    reference_profiles = classic_control_reference_profiles()
    source_docs = classic_control_foundation_source_docs()
    lines = [
        f"WritebackTarget: {point.writeback_target}",
        f"ReuseId: {point.reuse_id}",
        f"FoundationOwner: {point.foundation_owner}",
        f"FoundationAsset: {point.foundation_asset}",
        f"ReuseKind: {point.reuse_kind}",
        f"Commitment: {point.commitment.value}",
        f"Purpose: {point.purpose}",
        f"RequiredObjects: {len(point.required_objects)}",
        f"WorkflowLanes: {len(point.workflow_lanes)}",
        f"DiagnosticTags: {len(point.diagnostic_tags)}",
        f"ReferenceProfiles: {len(reference_profiles)}",
        f"SourceDocOwners: {len(source_docs)}",
    ]
    if alignment_note:
        lines.append(f"AlignmentNote: {alignment_note}")
    lines.extend(
        f"RequiredObject[{index}]: {object_id}"
        for index, object_id in enumerate(point.required_objects)
    )
    lines.extend(
        f"WorkflowLane[{index}]: {workflow_id}"
        for index, workflow_id in enumerate(point.workflow_lanes)
    )
    lines.extend(
        f"DiagnosticTag[{index}]: {tag}"
        for index, tag in enumerate(point.diagnostic_tags)
    )
    lines.extend(
        f"ReferenceProfile[{index}]: {profile}"
        for index, profile in enumerate(reference_profiles)
    )
    lines.extend(
        f"SourceDoc[{owner}]: {len(paths)}"
        for owner, paths in source_docs.items()
    )
    return "\n".join(lines) + "\n"


@lru_cache(maxsize=1)
def classic_control_foundation_writeback_documents() -> Mapping[str, str]:
    documents: Dict[str, str] = {}
    for point in classic_control_shared_foundation_reuse_points():
        if not point.writeback_target:
            continue
        documents[point.writeback_target] = _shared_foundation_writeback_document_format(
            point
        )
    return documents


def classic_control_foundation_writeback_document(
    target_ref: str | Path,
) -> str | None:
    target = _canonical_writeback_target(target_ref)
    if target is None:
        return None
    return classic_control_foundation_writeback_documents().get(target)


def classic_control_write_foundation_writeback_document(
    target_ref: str | Path,
    *,
    root: str | Path | None = None,
) -> Path:
    target = _canonical_writeback_target(target_ref)
    if target is None:
        raise KeyError(
            f"unknown classic control foundation writeback document: {target_ref}"
        )
    rendered = classic_control_foundation_writeback_document(target)
    assert rendered is not None
    path = _control_output_writeback_root(root) / Path(target)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(rendered, encoding="utf-8")
    return path


def classic_control_write_foundation_writeback_documents(
    *,
    root: str | Path | None = None,
) -> Tuple[Path, ...]:
    return tuple(
        classic_control_write_foundation_writeback_document(target, root=root)
        for target in classic_control_foundation_writeback_documents()
    )


def classic_control_foundation_manifest() -> Mapping[str, Any]:
    foundation_packet = classic_control_foundation_packet()
    freeze_gate_report = _foundation_freeze_gate_report(foundation_packet)
    workspace_entry = classic_control_foundation_workspace_entry()
    workspace_record = workspace_entry.to_workspace_record()
    writeback_documents = classic_control_foundation_writeback_documents()
    return {
        "foundation_ready": freeze_gate_report.ready,
        "foundation_freeze_gate_report": freeze_gate_report.to_dict(),
        "workspace_entry_id": foundation_packet.workspace_entry_id,
        "workspace_entry_asset_path": foundation_packet.workspace_entry_asset_path,
        "surface_packet": foundation_packet.surface_packet.to_dict(),
        "foundation_packet": foundation_packet.to_dict(),
        "public_capabilities": list(foundation_packet.public_capabilities),
        "internal_validation_capabilities": list(foundation_packet.internal_validation_capabilities),
        "formal_objects": _plain_value(foundation_packet.formal_objects),
        "formal_asset_packs": _plain_value(foundation_packet.formal_asset_packs),
        "workflows_served": _plain_value(foundation_packet.workflows),
        "acceptance_gates": _plain_value(classic_control_acceptance_gates()),
        "acceptance_cases": _plain_value(classic_control_acceptance_cases()),
        "capability_commitments": _plain_value(foundation_packet.capability_commitments),
        "relationship_contracts": _plain_value(foundation_packet.relationship_contracts),
        "delivery_checklist": _plain_value(foundation_packet.delivery_checklist),
        "user_role_profiles": _plain_value(foundation_packet.user_role_profiles),
        "diagnostic_contract": _plain_value(classic_control_diagnostic_contract()),
        "shared_foundation_reuse_points": _plain_value(foundation_packet.shared_foundation_reuse_points),
        "foundation_backflow_targets": list(foundation_packet.foundation_backflow_targets),
        "writeback_documents": [
            {
                "writeback_target": point.writeback_target,
                "reuse_id": point.reuse_id,
                "foundation_owner": point.foundation_owner,
                "foundation_asset": point.foundation_asset,
                "line_count": len(
                    writeback_documents.get(point.writeback_target, "").splitlines()
                ),
            }
            for point in foundation_packet.shared_foundation_reuse_points
            if point.writeback_target
        ],
        "reference_profiles": list(foundation_packet.reference_profiles),
        "workspace_entry": workspace_record,
        "public_sample_packages": _plain_value(workspace_entry.public_sample_packages),
        "public_acceptance_surfaces": _plain_value(
            classic_control_public_acceptance_surfaces()
        ),
        "acceptance_evaluation": _plain_value(workspace_entry.acceptance_evaluation),
        "first_usable_readiness_report": _plain_value(
            classic_control_first_usable_readiness_report()
        ),
        "route_contracts": _plain_value(foundation_packet.route_contracts),
        "workspace_entry_routes": _plain_value(foundation_packet.route_contracts),
        "template_assets": _plain_value(foundation_packet.template_assets),
        "stage_deliverables": _plain_value(foundation_packet.stage_deliverables),
        "external_bridges": _plain_value(foundation_packet.external_bridges),
        "external_bridge_policy": dict(foundation_packet.external_bridge_policy),
        "promotion_rules": _plain_value(foundation_packet.promotion_rules),
        "asset_inventory": dict(workspace_entry.asset_inventory),
        "asset_paths": list(foundation_packet.asset_paths),
        "integration_targets": list(foundation_packet.integration_targets),
        "hardware_evaluation_lanes": list(foundation_packet.hardware_evaluation_lanes),
        "shared_foundation_alignment": dict(foundation_packet.shared_foundation_alignment),
        "reference_alignment": dict(foundation_packet.reference_alignment),
        "source_docs": {
            key: list(paths)
            for key, paths in classic_control_foundation_source_docs().items()
        },
    }


def classic_control_foundation_manifest_format(
    manifest: Optional[Mapping[str, Any]] = None,
) -> str:
    if manifest is None:
        manifest = classic_control_foundation_manifest()

    foundation_packet = dict(manifest["foundation_packet"])
    surface_packet = dict(manifest["surface_packet"])
    workspace_entry = dict(manifest["workspace_entry"])
    freeze_gate_report = dict(manifest["foundation_freeze_gate_report"])
    readiness_report = dict(manifest["first_usable_readiness_report"])

    lines = [
        f"PacketId: {foundation_packet['packet']}",
        f"Stage: {foundation_packet['stage']}",
        f"VersionSemantics: {foundation_packet['version_semantics']}",
        f"FoundationReady: {'yes' if manifest['foundation_ready'] else 'no'}",
        f"FoundationFreezeGateStatus: {freeze_gate_report['status']}",
        f"FoundationFreezeGateFailedChecks: {freeze_gate_report['failed_check_count']}",
        f"WorkspaceEntryId: {manifest['workspace_entry_id']}",
        f"WorkspaceEntryAssetPath: {manifest['workspace_entry_asset_path']}",
        f"Surface: {surface_packet['surface']}",
        f"SelectedBackend: {surface_packet['selected_backend']}",
        f"FallbackBackend: {surface_packet['fallback_backend']}",
        f"PublicCapabilities: {len(manifest['public_capabilities'])}",
        f"InternalValidationCapabilities: {len(manifest['internal_validation_capabilities'])}",
        f"FormalObjects: {len(manifest['formal_objects'])}",
        f"FormalAssetPacks: {len(manifest['formal_asset_packs'])}",
        f"Workflows: {len(manifest['workflows_served'])}",
        f"AcceptanceGates: {len(manifest['acceptance_gates'])}",
        f"AcceptanceCases: {len(manifest['acceptance_cases'])}",
        f"CapabilityCommitments: {len(manifest['capability_commitments'])}",
        f"RelationshipContracts: {len(manifest['relationship_contracts'])}",
        f"DeliveryChecklist: {len(manifest['delivery_checklist'])}",
        f"UserRoleProfiles: {len(manifest['user_role_profiles'])}",
        f"TemplateAssets: {len(manifest['template_assets'])}",
        f"PublicSamplePackages: {len(manifest['public_sample_packages'])}",
        f"PublicAcceptanceSurfaces: {len(manifest['public_acceptance_surfaces'])}",
        f"StageDeliverables: {len(manifest['stage_deliverables'])}",
        f"ExternalBridges: {len(manifest['external_bridges'])}",
        f"PromotionRules: {len(manifest['promotion_rules'])}",
        f"RouteContracts: {len(manifest['route_contracts'])}",
        f"IntegrationTargets: {len(manifest['integration_targets'])}",
        f"FrozenAssets: {len(manifest['asset_paths'])}",
        f"WritebackDocuments: {len(manifest['writeback_documents'])}",
        f"WorkspaceEntryReady: {'yes' if workspace_entry['ready'] else 'no'}",
        f"WorkspaceEntryStatus: {workspace_entry['status']}",
        f"AcceptancePassed: {'yes' if manifest['acceptance_evaluation']['passed'] else 'no'}",
        f"FirstUsableStatus: {readiness_report['status']}",
        f"SourceDocOwners: {len(manifest['source_docs'])}",
    ]
    lines.extend(
        f"FrozenObject[{index}]: {object_id}"
        for index, object_id in enumerate(foundation_packet["frozen_objects"])
    )
    lines.extend(
        f"IntegrationTarget[{index}]: {target}"
        for index, target in enumerate(manifest["integration_targets"])
    )
    lines.extend(
        f"FormalObject[{index}]: {item['object_id']} asset={item['asset_path']}"
        for index, item in enumerate(manifest["formal_objects"])
    )
    lines.extend(
        f"FormalAssetPack[{index}]: {item['pack_id']} asset={item['asset_path']}"
        for index, item in enumerate(manifest["formal_asset_packs"])
    )
    lines.extend(
        (
            "RouteContract[{index}]: {route_id} target={target} "
            "packages={packages} scheduler={scheduler} project={project} public={public}"
        ).format(
            index=index,
            route_id=item["route_id"],
            target=item["target"],
            packages=",".join(item["package_kinds"]),
            scheduler=item["scheduler_lane"],
            project=item["project_space_family"],
            public="yes" if item["public"] else "no",
        )
        for index, item in enumerate(manifest["route_contracts"])
    )
    lines.extend(
        (
            "WritebackDocument[{index}]: {target} reuse={reuse_id} "
            "owner={owner} asset={asset} lines={line_count}"
        ).format(
            index=index,
            target=item["writeback_target"],
            reuse_id=item["reuse_id"],
            owner=item["foundation_owner"],
            asset=item["foundation_asset"],
            line_count=item["line_count"],
        )
        for index, item in enumerate(manifest["writeback_documents"])
    )
    lines.extend(
        f"SourceDoc[{owner}]: {len(paths)}"
        for owner, paths in manifest["source_docs"].items()
    )
    return "\n".join(lines) + "\n"


def classic_control_foundation_asset_documents() -> Mapping[str, Any]:
    documents: Dict[str, Any] = {}
    for raw_path in classic_control_asset_paths():
        asset_path = str(raw_path)
        if asset_path == classic_control_workspace_entry_asset_path():
            documents[asset_path] = (
                classic_control_foundation_workspace_entry().to_workspace_record()
            )
            continue
        with _resolve_asset_path(asset_path).open("r", encoding="utf-8") as handle:
            documents[asset_path] = json.load(handle)
    return documents


def _canonical_foundation_asset_path(asset_ref: str) -> str | None:
    lookup_key = _frozen_asset_lookup_key(asset_ref)
    if not lookup_key:
        return None
    descriptor = classic_control_frozen_asset_descriptor_find(lookup_key)
    if descriptor is None:
        return None
    return descriptor.file_asset


def classic_control_foundation_asset_document(
    asset_path: str,
) -> Mapping[str, Any] | None:
    path = _canonical_foundation_asset_path(asset_path)
    if not path:
        return None
    document = classic_control_foundation_asset_documents().get(path)
    return None if document is None else _plain_value(document)


def classic_control_foundation_asset_document_read(
    asset_path: str,
    root: str | Path | None = None,
) -> str:
    path = _canonical_foundation_asset_path(asset_path)
    if not path:
        raise KeyError(
            f"unknown classic control foundation asset document: {asset_path}"
        )
    asset_root = _control_output_asset_root(root)
    return (asset_root / _relative_control_asset_path(path)).read_text(
        encoding="utf-8"
    )


def classic_control_foundation_asset_status(
    asset_path: str,
    root: str | Path | None = None,
) -> ClassicControlAssetStatus | None:
    path = _canonical_foundation_asset_path(asset_path)
    if not path:
        return None
    for status in classic_control_verify_foundation_assets(root=root).asset_statuses:
        if status.asset_path == path:
            return status
    return None


def classic_control_verify_foundation_assets(
    root: str | Path | None = None,
) -> ClassicControlAssetSyncReport:
    asset_root = _control_output_asset_root(root)
    expected_documents = classic_control_foundation_asset_documents()
    asset_statuses = []
    diagnostics = []
    missing_assets = []
    drifted_assets = []

    for asset_path, expected_document in expected_documents.items():
        resolved_path = asset_root / _relative_control_asset_path(asset_path)
        exists = resolved_path.exists()
        drift_fields = []
        in_sync = False

        if not exists:
            missing_assets.append(asset_path)
        else:
            try:
                on_disk_document = json.loads(resolved_path.read_text(encoding="utf-8"))
            except json.JSONDecodeError:
                drift_fields.append("json_invalid")
            else:
                if _canonical_json(expected_document) != _canonical_json(
                    on_disk_document
                ):
                    drift_fields.append("document")

            if not drift_fields:
                in_sync = True

        if not in_sync:
            drifted_assets.append(asset_path)

        asset_statuses.append(
            ClassicControlAssetStatus(
                asset_path=asset_path,
                resolved_path=str(resolved_path),
                exists=exists,
                in_sync=in_sync,
                drift_fields=tuple(drift_fields),
            )
        )

    if missing_assets:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_RESOURCE_ASSETS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="one or more classic-control foundation assets are missing from the selected root",
                context={
                    "missing_asset_paths": tuple(missing_assets),
                    "root_path": str(asset_root),
                },
            )
        )
    if drifted_assets:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_RESOURCE_ASSET_DRIFT",
                severity=DiagnosticSeverity.WARNING,
                message="one or more classic-control foundation assets have drifted from the frozen document contract",
                context={
                    "drifted_asset_paths": tuple(drifted_assets),
                    "root_path": str(asset_root),
                },
            )
        )
    if not diagnostics:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_RESOURCE_ASSETS_IN_SYNC",
                severity=DiagnosticSeverity.INFO,
                message="all classic-control foundation assets match the frozen document contract",
                context={
                    "checked_assets": len(asset_statuses),
                    "root_path": str(asset_root),
                },
            )
        )

    return ClassicControlAssetSyncReport(
        root_path=str(asset_root),
        checked_assets=len(asset_statuses),
        in_sync=not missing_assets and not drifted_assets,
        missing_assets=tuple(missing_assets),
        drifted_assets=tuple(drifted_assets),
        asset_statuses=tuple(asset_statuses),
        diagnostics=tuple(diagnostics),
    )


def classic_control_foundation_asset_sync_report_format(
    report: Optional[ClassicControlAssetSyncReport] = None,
    *,
    root: str | Path | None = None,
) -> str:
    if report is None:
        report = classic_control_verify_foundation_assets(root=root)

    lines = [
        f"RootPath: {report.root_path}",
        f"CheckedAssets: {report.checked_assets}",
        f"InSync: {'yes' if report.in_sync else 'no'}",
        f"MissingAssets: {len(report.missing_assets)}",
        f"DriftedAssets: {len(report.drifted_assets)}",
        f"Diagnostics: {len(report.diagnostics)}",
    ]
    lines.extend(
        f"Missing[{index}]: {asset_path}"
        for index, asset_path in enumerate(report.missing_assets)
    )
    lines.extend(
        f"Drifted[{index}]: {asset_path}"
        for index, asset_path in enumerate(report.drifted_assets)
    )
    lines.extend(
        "AssetStatus[{index}]: {asset_path} exists={exists} in_sync={in_sync} drift={drift}".format(
            index=index,
            asset_path=status.asset_path,
            exists="yes" if status.exists else "no",
            in_sync="yes" if status.in_sync else "no",
            drift=",".join(status.drift_fields) if status.drift_fields else "-",
        )
        for index, status in enumerate(report.asset_statuses)
    )
    return "\n".join(lines) + "\n"


def classic_control_write_foundation_asset_sync_report_document(
    output_path: str | Path,
    report: Optional[ClassicControlAssetSyncReport] = None,
    *,
    root: str | Path | None = None,
) -> Path:
    rendered = classic_control_foundation_asset_sync_report_format(report, root=root)
    path = Path(output_path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(rendered, encoding="utf-8")
    return path


def classic_control_write_foundation_asset_document(
    asset_path: str,
    root: str | Path | None = None,
) -> Path:
    path = _canonical_foundation_asset_path(asset_path)
    if not path:
        raise KeyError(
            f"unknown classic control foundation asset document: {asset_path}"
        )

    document = classic_control_foundation_asset_document(path)
    if document is None:
        raise KeyError(
            f"unknown classic control foundation asset document: {asset_path}"
        )
    target = _control_output_asset_root(root) / _relative_control_asset_path(path)
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(
        json.dumps(document, ensure_ascii=False, indent=2, sort_keys=False) + "\n",
        encoding="utf-8",
    )
    return target


def classic_control_foundation_workspace_entry_format(
    entry: Optional[ClassicControlFoundationWorkspaceEntry] = None,
) -> str:
    if entry is None:
        entry = classic_control_foundation_workspace_entry()

    workspace_record = entry.to_workspace_record()
    lines = [
        f"EntryId: {workspace_record['entry_id']}",
        f"AssetPath: {workspace_record['asset_path']}",
        f"FoundationPacketAsset: {workspace_record['foundation_packet_asset']}",
        f"DiagnosticContractAsset: {workspace_record['diagnostic_contract_asset']}",
        f"AcceptanceProfileAsset: {workspace_record['acceptance_profile_asset']}",
        f"PerformanceProfileAsset: {workspace_record['performance_profile_asset']}",
        f"Status: {workspace_record['status']}",
        f"Ready: {'yes' if workspace_record['ready'] else 'no'}",
        f"RouteCount: {workspace_record['route_count']}",
        f"PublicSamples: {workspace_record['public_sample_count']}",
        f"TemplateAssets: {len(workspace_record['template_assets'])}",
        f"AcceptanceGates: {len(workspace_record['acceptance_gate_ids'])}",
        f"AcceptanceCases: {len(workspace_record['acceptance_case_ids'])}",
        f"AcceptancePassed: {'yes' if workspace_record['acceptance_evaluation']['passed'] else 'no'}",
        f"AcceptanceFailingGates: {len(workspace_record['acceptance_evaluation']['failing_gate_ids'])}",
        f"PublicAcceptanceSurfaces: {workspace_record['public_acceptance_surface_count']}",
        f"SupportedPackageKinds: {len(workspace_record['supported_package_kinds'])}",
        f"IntegrationTargets: {len(workspace_record['integration_targets'])}",
        f"Diagnostics: {len(workspace_record['diagnostics'])}",
    ]
    lines.extend(
        f"IntegrationTarget[{index}]: {target}"
        for index, target in enumerate(workspace_record["integration_targets"])
    )
    lines.extend(
        (
            "Route[{index}]: {route_id} target={target} "
            "packages={packages} scheduler={scheduler} project={project} public={public}"
        ).format(
            index=index,
            route_id=item["route_id"],
            target=item["target"],
            packages=",".join(item["package_kinds"]),
            scheduler=item["scheduler_lane"],
            project=item["project_space_family"],
            public="yes" if item["public"] else "no",
        )
        for index, item in enumerate(workspace_record["route_contracts"])
    )
    lines.extend(
        (
            "PublicSample[{index}]: {sample_id} package={package_kind} "
            "scenario={scenario} targets={targets}"
        ).format(
            index=index,
            sample_id=item["sample_id"],
            package_kind=item["package_kind"],
            scenario=item["scenario"],
            targets=",".join(item["integration_targets"]),
        )
        for index, item in enumerate(workspace_record["public_sample_packages"])
    )
    lines.extend(
        (
            "AcceptanceCase[{index}]: {case_id} passed={passed} "
            "package={package_kind} routes={route_count}"
        ).format(
            index=index,
            case_id=item["case_id"],
            passed="yes" if item["passed"] else "no",
            package_kind=item["package_kind"],
            route_count=len(item["route_ids"]),
        )
        for index, item in enumerate(workspace_record["public_acceptance_surfaces"])
    )
    lines.extend(
        f"Template[{index}]: {item['template_id']} workflow={item['workflow_id']} scenario={item['scenario']}"
        for index, item in enumerate(workspace_record["template_assets"])
    )
    lines.extend(
        f"Diagnostic[{index}]: {item['code']} severity={item['severity']}"
        for index, item in enumerate(workspace_record["diagnostics"])
    )
    return "\n".join(lines) + "\n"


def classic_control_write_foundation_workspace_entry_document(
    output_path: str | Path,
    entry: Optional[ClassicControlFoundationWorkspaceEntry] = None,
) -> Path:
    rendered = classic_control_foundation_workspace_entry_format(entry)
    path = Path(output_path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(rendered, encoding="utf-8")
    return path


def classic_control_write_foundation_manifest_document(
    output_path: str | Path,
    manifest: Optional[Mapping[str, Any]] = None,
) -> Path:
    rendered = classic_control_foundation_manifest_format(manifest)
    path = Path(output_path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(rendered, encoding="utf-8")
    return path


def classic_control_foundation_workspace_entry() -> ClassicControlFoundationWorkspaceEntry:
    foundation_packet = classic_control_foundation_packet()
    route_contracts = foundation_packet.route_contracts
    public_sample_packages = foundation_packet.public_sample_packages
    public_acceptance_evaluation = classic_control_acceptance_evaluation(public_only=True)
    diagnostics = list(foundation_packet.diagnostics)
    formal_package_kinds = {
        pack.pack_id for pack in foundation_packet.formal_asset_packs
    }

    for route in route_contracts:
        route_passed = True
        if route.target not in foundation_packet.integration_targets:
            route_passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_CONTROL_WORKSPACE_ROUTE_TARGET_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="classic control workspace route target is outside the frozen integration targets",
                    context={"route_id": route.route_id, "target": route.target},
                )
            )
        if not route.public:
            route_passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_CONTROL_WORKSPACE_ROUTE_PUBLIC_FREEZE_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="classic control workspace route must remain public during foundation freeze",
                    context={"route_id": route.route_id},
                )
            )
        if set(route.required_objects) != set(foundation_packet.frozen_objects):
            route_passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_CONTROL_WORKSPACE_ROUTE_OBJECT_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="classic control workspace route requires objects outside the frozen object set",
                    context={
                        "route_id": route.route_id,
                        "required_objects": list(route.required_objects),
                    },
                )
            )
        if not route.package_kinds:
            route_passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_CONTROL_WORKSPACE_ROUTE_PACKAGE_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="classic control workspace route does not declare supported package kinds",
                    context={"route_id": route.route_id},
                )
            )
        elif set(route.package_kinds) != formal_package_kinds:
            route_passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_CONTROL_WORKSPACE_ROUTE_PACKAGE_KIND_UNKNOWN",
                    severity=DiagnosticSeverity.WARNING,
                    message="classic control workspace route package kinds do not match the frozen formal package set",
                    context={
                        "route_id": route.route_id,
                        "package_kinds": list(route.package_kinds),
                    },
                )
            )
        if not route.project_space_family or not route.scheduler_lane:
            route_passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_CONTROL_WORKSPACE_ROUTE_BINDING_INCOMPLETE",
                    severity=DiagnosticSeverity.WARNING,
                    message="classic control workspace route is missing project-space or scheduler binding",
                    context={"route_id": route.route_id},
                )
            )
        for sample in public_sample_packages:
            if route.target not in sample.result_package.entry_targets:
                route_passed = False
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_CONTROL_WORKSPACE_ROUTE_SAMPLE_TARGET_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="public classic-control sample does not expose the frozen route target",
                        context={
                            "route_id": route.route_id,
                            "sample_id": sample.sample_id,
                            "target": route.target,
                        },
                    )
                )
            if sample.package_kind not in route.package_kinds:
                route_passed = False
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_CONTROL_WORKSPACE_ROUTE_SAMPLE_PACKAGE_UNSUPPORTED",
                        severity=DiagnosticSeverity.WARNING,
                        message="public classic-control sample package kind is not listed on the frozen route contract",
                        context={
                            "route_id": route.route_id,
                            "sample_id": sample.sample_id,
                            "package_kind": sample.package_kind,
                        },
                    )
                )
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTROL_WORKSPACE_ROUTE_READY",
                severity=DiagnosticSeverity.INFO if route_passed else DiagnosticSeverity.WARNING,
                message="classic control workspace route contract is ready for whole-machine integration"
                if route_passed
                else "classic control workspace route contract requires correction before whole-machine integration",
                context={"route_id": route.route_id, "target": route.target, "passed": route_passed},
            )
        )

    diagnostics.append(
        DiagnosticRecord(
            code="HALA_CONTROL_WORKSPACE_ENTRY_READY",
            severity=(
                DiagnosticSeverity.INFO
                if _workspace_entry_ready(
                    foundation_packet,
                    route_contracts,
                    public_sample_packages,
                    public_acceptance_evaluation,
                )
                else DiagnosticSeverity.WARNING
            ),
            message="classic control foundation workspace entry is ready for unified desktop, scheduler, and project routes"
            if _workspace_entry_ready(
                foundation_packet,
                route_contracts,
                public_sample_packages,
                public_acceptance_evaluation,
            )
            else "classic control foundation workspace entry is present but one or more route or acceptance checks are still failing",
            context={
                "entry_id": foundation_packet.workspace_entry_id,
                "route_count": len(route_contracts),
                "public_sample_count": len(public_sample_packages),
            },
        )
    )

    return ClassicControlFoundationWorkspaceEntry(
        entry_id=foundation_packet.workspace_entry_id,
        foundation_packet=foundation_packet,
        route_contracts=route_contracts,
        public_sample_packages=public_sample_packages,
        template_assets=foundation_packet.template_assets,
        acceptance_evaluation=public_acceptance_evaluation,
        asset_inventory=_asset_inventory(),
        integration_targets=foundation_packet.integration_targets,
        diagnostics=tuple(diagnostics),
    )


def classic_control_write_foundation_assets(
    root: str | Path | None = None,
) -> Tuple[Path, ...]:
    return tuple(
        classic_control_write_foundation_asset_document(asset_path, root=root)
        for asset_path in classic_control_asset_paths()
    )


hala_control_classic_acceptance_cases = classic_control_acceptance_cases
hala_control_classic_acceptance_case_find = classic_control_acceptance_case_find
hala_control_classic_acceptance_case_report = classic_control_acceptance_case_report
hala_control_classic_acceptance_case_reports = classic_control_acceptance_case_reports
hala_control_classic_acceptance_case_report_format = classic_control_acceptance_case_report_format
hala_control_classic_write_acceptance_case_report_document = (
    classic_control_write_acceptance_case_report_document
)
hala_control_classic_acceptance_evaluation = classic_control_acceptance_evaluation
hala_control_classic_acceptance_evaluation_format = classic_control_acceptance_evaluation_format
hala_control_classic_write_acceptance_evaluation_document = (
    classic_control_write_acceptance_evaluation_document
)
hala_control_classic_acceptance_gates = classic_control_acceptance_gates
hala_control_classic_acceptance_gate_spec_find = classic_control_acceptance_gate_spec_find
hala_control_classic_capability_commitments = classic_control_capability_commitments
hala_control_classic_capability_commitment_find = (
    classic_control_capability_commitment_find
)
hala_control_classic_relationship_contracts = classic_control_relationship_contracts
hala_control_classic_relationship_contract_find = (
    classic_control_relationship_contract_find
)
hala_control_classic_delivery_checklist = classic_control_delivery_checklist
hala_control_classic_delivery_checklist_item_find = (
    classic_control_delivery_checklist_item_find
)
hala_control_classic_diagnostic_contract = classic_control_diagnostic_contract
hala_control_classic_diagnostic_contract_id = classic_control_diagnostic_contract_id
hala_control_classic_diagnostic_contract_version = classic_control_diagnostic_contract_version
hala_control_classic_diagnostic_formal_object_tags = (
    classic_control_diagnostic_formal_object_tags
)
hala_control_classic_diagnostic_acceptance_notes = (
    classic_control_diagnostic_acceptance_notes
)
hala_control_classic_diagnostic_shared_foundation_tags = (
    classic_control_diagnostic_shared_foundation_tags
)
hala_control_classic_diagnostic_workspace_entry_tags = (
    classic_control_diagnostic_workspace_entry_tags
)
hala_control_classic_diagnostic_workspace_route_tags = (
    classic_control_diagnostic_workspace_route_tags
)
hala_control_classic_diagnostic_whole_machine_entry_targets = (
    classic_control_diagnostic_whole_machine_entry_targets
)
hala_control_classic_diagnostic_workspace_entry_routes = (
    classic_control_diagnostic_workspace_entry_routes
)
hala_control_classic_validate_diagnostic_contract = classic_control_validate_diagnostic_contract
hala_control_classic_user_role_profiles = classic_control_user_role_profiles
hala_control_classic_user_role_profile_find = classic_control_user_role_profile_find
hala_control_classic_external_bridges = classic_control_external_bridges
hala_control_classic_external_bridge_find = classic_control_external_bridge_find
hala_control_classic_external_bridge_policy = classic_control_external_bridge_policy
hala_control_classic_performance_profile = classic_control_performance_profile
hala_control_classic_performance_profile_id = classic_control_performance_profile_id
hala_control_classic_performance_measurement_policy = classic_control_performance_measurement_policy
hala_control_classic_performance_baseline_cases = classic_control_performance_baseline_cases
hala_control_classic_performance_baseline_case = classic_control_performance_baseline_case
hala_control_classic_performance_baseline_case_find = (
    classic_control_performance_baseline_case_find
)
hala_control_classic_foundation_backflow_targets = classic_control_foundation_backflow_targets
hala_control_classic_foundation_freeze_gate_report = (
    classic_control_foundation_freeze_gate_report
)
hala_control_classic_foundation_freeze_gate_report_format = (
    classic_control_foundation_freeze_gate_report_format
)
hala_control_classic_write_foundation_freeze_gate_report_document = (
    classic_control_write_foundation_freeze_gate_report_document
)
hala_control_classic_foundation_freeze_ready = classic_control_foundation_freeze_ready
hala_control_classic_first_usable_readiness_report = (
    classic_control_first_usable_readiness_report
)
hala_control_classic_first_usable_readiness_report_format = (
    classic_control_first_usable_readiness_report_format
)
hala_control_classic_write_first_usable_readiness_report_document = (
    classic_control_write_first_usable_readiness_report_document
)
hala_control_classic_public_capabilities = classic_control_public_capabilities
hala_control_classic_internal_validation_capabilities = classic_control_internal_validation_capabilities
hala_control_classic_frozen_objects = classic_control_frozen_objects
hala_control_classic_integration_targets = classic_control_integration_targets
hala_control_classic_foundation_asset_names = classic_control_foundation_asset_names
hala_control_classic_asset_paths = classic_control_asset_paths
hala_control_classic_frozen_asset_descriptors = classic_control_frozen_asset_descriptors
hala_control_classic_frozen_asset_descriptor_find = classic_control_frozen_asset_descriptor_find
hala_control_classic_frozen_asset_text = classic_control_frozen_asset_text
hala_control_classic_formal_asset_packs = classic_control_formal_asset_packs
hala_control_classic_formal_asset_pack_find = classic_control_formal_asset_pack_find
hala_control_classic_formal_objects = classic_control_formal_objects
hala_control_classic_formal_object_find = classic_control_formal_object_find
hala_control_classic_foundation_manifest = classic_control_foundation_manifest
hala_control_classic_foundation_manifest_format = classic_control_foundation_manifest_format
hala_control_classic_foundation_packet = classic_control_foundation_packet
hala_control_classic_workspace_entry_asset_path = classic_control_workspace_entry_asset_path
hala_control_classic_reference_alignment = classic_control_reference_alignment
hala_control_classic_hardware_evaluation_lanes = classic_control_hardware_evaluation_lanes
hala_control_classic_foundation_source_docs = classic_control_foundation_source_docs
hala_control_classic_foundation_writeback_documents = (
    classic_control_foundation_writeback_documents
)
hala_control_classic_foundation_writeback_document = (
    classic_control_foundation_writeback_document
)
hala_control_classic_foundation_asset_documents = (
    classic_control_foundation_asset_documents
)
hala_control_classic_foundation_asset_document = (
    classic_control_foundation_asset_document
)
hala_control_classic_foundation_asset_document_read = (
    classic_control_foundation_asset_document_read
)
hala_control_classic_foundation_asset_status = classic_control_foundation_asset_status
hala_control_classic_foundation_asset_sync_report_format = (
    classic_control_foundation_asset_sync_report_format
)
hala_control_classic_write_foundation_asset_sync_report_document = (
    classic_control_write_foundation_asset_sync_report_document
)
hala_control_classic_verify_foundation_assets = classic_control_verify_foundation_assets
hala_control_classic_foundation_workspace_entry = classic_control_foundation_workspace_entry
hala_control_classic_workspace_entry_format = (
    classic_control_foundation_workspace_entry_format
)
hala_control_classic_surface_packet = classic_control_surface_packet
classic_control_load_frozen_sample_package = load_classic_control_frozen_sample_package
hala_control_classic_load_frozen_sample_package = load_classic_control_frozen_sample_package
hala_control_classic_promotion_rules = classic_control_promotion_rules
hala_control_classic_promotion_rule_find = classic_control_promotion_rule_find
hala_control_classic_capability_promotion_statuses = (
    classic_control_capability_promotion_statuses
)
hala_control_classic_public_acceptance_surfaces = (
    classic_control_public_acceptance_surfaces
)
hala_control_classic_public_acceptance_surface_find = (
    classic_control_public_acceptance_surface_find
)
hala_control_classic_public_sample_packages = classic_control_public_sample_packages
hala_control_classic_public_sample_package = classic_control_public_sample_package
hala_control_classic_public_sample_package_find = (
    classic_control_public_sample_package_find
)
hala_control_classic_reference_profiles = classic_control_reference_profiles
hala_control_classic_shared_foundation_reuse_point_find = classic_control_shared_foundation_reuse_point_find
hala_control_classic_shared_foundation_reuse_points = classic_control_shared_foundation_reuse_points
hala_control_classic_stage_deliverable = classic_control_stage_deliverable
hala_control_classic_stage_deliverable_find = classic_control_stage_deliverable_find
hala_control_classic_stage_deliverables = classic_control_stage_deliverables
hala_control_classic_template_asset = classic_control_template_asset
hala_control_classic_template_asset_find = classic_control_template_asset_find
hala_control_classic_template_assets = classic_control_template_assets
hala_control_classic_workflow_contracts = classic_control_workflow_contracts
hala_control_classic_workflow_contract_find = classic_control_workflow_contract_find
hala_control_classic_workspace_entry_routes = classic_control_workspace_entry_routes
hala_control_classic_workspace_route_contracts = classic_control_workspace_route_contracts
hala_control_classic_workspace_route_contract_find = (
    classic_control_workspace_route_contract_find
)
hala_control_classic_write_foundation_asset_document = (
    classic_control_write_foundation_asset_document
)
hala_control_classic_write_foundation_writeback_document = (
    classic_control_write_foundation_writeback_document
)
hala_control_classic_write_foundation_writeback_documents = (
    classic_control_write_foundation_writeback_documents
)
hala_control_classic_write_workspace_entry_document = (
    classic_control_write_foundation_workspace_entry_document
)
hala_control_classic_write_foundation_assets = classic_control_write_foundation_assets
hala_control_classic_write_foundation_manifest_document = (
    classic_control_write_foundation_manifest_document
)


__all__ = [
    "CLASSIC_CONTROL_FOUNDATION_PACKET",
    "CLASSIC_CONTROL_OBJECT_SCHEMA_VERSION",
    "CLASSIC_CONTROL_OBJECT_VERSION_TAG",
    "ClassicControlAcceptanceCase",
    "ClassicControlAcceptanceCaseReport",
    "ClassicControlAcceptanceEvaluation",
    "ClassicControlAcceptanceGateSpec",
    "ClassicControlAssetStatus",
    "ClassicControlAssetSyncReport",
    "ClassicControlCapabilityCommitment",
    "ClassicControlCapabilityDisposition",
    "ClassicControlCapabilityPromotionStatus",
    "ClassicControlCommitmentLevel",
    "ClassicControlDiagnosticContract",
    "ClassicControlDiagnosticContractEvaluation",
    "ClassicControlDiagnosticRoute",
    "ClassicControlDeliveryCategory",
    "ClassicControlDeliveryChecklistItem",
    "ClassicControlExternalBridge",
    "ClassicControlFoundationFreezeGateReport",
    "ClassicControlFirstUsableReadinessReport",
    "ClassicControlFormalAssetPack",
    "ClassicControlFrozenAssetDescriptor",
    "ClassicControlFormalObject",
    "ClassicControlFoundationPacket",
    "ClassicControlFoundationWorkspaceEntry",
    "ClassicControlGateDimension",
    "ClassicControlPerformanceBaselineCase",
    "ClassicControlPerformanceProfile",
    "ClassicControlPromotionRule",
    "ClassicControlPublicAcceptanceSurface",
    "ClassicControlPublicSamplePackage",
    "ClassicControlRelationshipContract",
    "ClassicControlRelationshipType",
    "ClassicControlSharedFoundationReusePoint",
    "ClassicControlStage",
    "ClassicControlStageDeliverable",
    "ClassicControlSurfacePacket",
    "ClassicControlTemplateAsset",
    "ClassicControlUserRoleProfile",
    "ClassicControlWorkflowContract",
    "ClassicControlWorkspaceEntryRoute",
    "classic_control_acceptance_cases",
    "classic_control_acceptance_case_find",
    "classic_control_acceptance_case_report",
    "classic_control_acceptance_case_reports",
    "classic_control_acceptance_case_report_format",
    "classic_control_write_acceptance_case_report_document",
    "classic_control_acceptance_evaluation",
    "classic_control_acceptance_evaluation_format",
    "classic_control_write_acceptance_evaluation_document",
    "classic_control_acceptance_gates",
    "classic_control_acceptance_gate_spec_find",
    "classic_control_capability_commitments",
    "classic_control_capability_commitment_find",
    "classic_control_relationship_contracts",
    "classic_control_relationship_contract_find",
    "classic_control_delivery_checklist",
    "classic_control_delivery_checklist_item_find",
    "classic_control_diagnostic_contract",
    "classic_control_diagnostic_contract_id",
    "classic_control_diagnostic_contract_version",
    "classic_control_diagnostic_formal_object_tags",
    "classic_control_diagnostic_acceptance_notes",
    "classic_control_diagnostic_shared_foundation_tags",
    "classic_control_diagnostic_workspace_entry_tags",
    "classic_control_diagnostic_workspace_route_tags",
    "classic_control_diagnostic_whole_machine_entry_targets",
    "classic_control_diagnostic_workspace_entry_routes",
    "classic_control_validate_diagnostic_contract",
    "classic_control_user_role_profiles",
    "classic_control_user_role_profile_find",
    "classic_control_external_bridges",
    "classic_control_external_bridge_find",
    "classic_control_external_bridge_policy",
    "classic_control_performance_profile",
    "classic_control_performance_profile_id",
    "classic_control_performance_measurement_policy",
    "classic_control_performance_baseline_cases",
    "classic_control_performance_baseline_case",
    "classic_control_performance_baseline_case_find",
    "classic_control_foundation_backflow_targets",
    "classic_control_foundation_freeze_gate_report",
    "classic_control_foundation_freeze_gate_report_format",
    "classic_control_write_foundation_freeze_gate_report_document",
    "classic_control_foundation_freeze_ready",
    "classic_control_first_usable_readiness_report",
    "classic_control_first_usable_readiness_report_format",
    "classic_control_write_first_usable_readiness_report_document",
    "classic_control_public_capabilities",
    "classic_control_internal_validation_capabilities",
    "classic_control_frozen_objects",
    "classic_control_integration_targets",
    "classic_control_foundation_asset_names",
    "classic_control_asset_paths",
    "classic_control_frozen_asset_descriptors",
    "classic_control_frozen_asset_descriptor_find",
    "classic_control_frozen_asset_text",
    "classic_control_formal_asset_packs",
    "classic_control_formal_asset_pack_find",
    "classic_control_formal_objects",
    "classic_control_formal_object_find",
    "classic_control_foundation_manifest",
    "classic_control_foundation_manifest_format",
    "classic_control_foundation_packet",
    "classic_control_workspace_entry_asset_path",
    "classic_control_reference_alignment",
    "classic_control_hardware_evaluation_lanes",
    "classic_control_foundation_source_docs",
    "classic_control_foundation_writeback_documents",
    "classic_control_foundation_writeback_document",
    "classic_control_foundation_asset_documents",
    "classic_control_foundation_asset_document",
    "classic_control_foundation_asset_document_read",
    "classic_control_foundation_asset_status",
    "classic_control_foundation_asset_sync_report_format",
    "classic_control_write_foundation_asset_sync_report_document",
    "classic_control_write_foundation_writeback_document",
    "classic_control_write_foundation_writeback_documents",
    "classic_control_foundation_workspace_entry",
    "classic_control_foundation_workspace_entry_format",
    "classic_control_verify_foundation_assets",
    "classic_control_write_foundation_asset_document",
    "classic_control_write_foundation_workspace_entry_document",
    "classic_control_write_foundation_assets",
    "classic_control_write_foundation_manifest_document",
    "classic_control_surface_packet",
    "classic_control_load_frozen_sample_package",
    "classic_control_capability_promotion_statuses",
    "classic_control_promotion_rules",
    "classic_control_promotion_rule_find",
    "classic_control_public_acceptance_surfaces",
    "classic_control_public_acceptance_surface_find",
    "classic_control_public_sample_packages",
    "classic_control_public_sample_package",
    "classic_control_public_sample_package_find",
    "classic_control_reference_profiles",
    "classic_control_shared_foundation_reuse_point_find",
    "classic_control_shared_foundation_reuse_points",
    "classic_control_stage_deliverable",
    "classic_control_stage_deliverable_find",
    "classic_control_workspace_entry_routes",
    "classic_control_workspace_route_contracts",
    "classic_control_workspace_route_contract_find",
    "load_classic_control_frozen_sample_package",
    "classic_control_stage_deliverables",
    "classic_control_template_asset",
    "classic_control_template_asset_find",
    "classic_control_template_assets",
    "classic_control_workflow_contracts",
    "classic_control_workflow_contract_find",
    "hala_control_classic_acceptance_cases",
    "hala_control_classic_acceptance_case_find",
    "hala_control_classic_acceptance_case_report",
    "hala_control_classic_acceptance_case_reports",
    "hala_control_classic_acceptance_case_report_format",
    "hala_control_classic_write_acceptance_case_report_document",
    "hala_control_classic_acceptance_evaluation",
    "hala_control_classic_acceptance_evaluation_format",
    "hala_control_classic_write_acceptance_evaluation_document",
    "hala_control_classic_acceptance_gates",
    "hala_control_classic_acceptance_gate_spec_find",
    "hala_control_classic_capability_commitments",
    "hala_control_classic_capability_commitment_find",
    "hala_control_classic_relationship_contracts",
    "hala_control_classic_relationship_contract_find",
    "hala_control_classic_delivery_checklist",
    "hala_control_classic_delivery_checklist_item_find",
    "hala_control_classic_diagnostic_contract",
    "hala_control_classic_diagnostic_contract_id",
    "hala_control_classic_diagnostic_contract_version",
    "hala_control_classic_diagnostic_formal_object_tags",
    "hala_control_classic_diagnostic_acceptance_notes",
    "hala_control_classic_diagnostic_shared_foundation_tags",
    "hala_control_classic_diagnostic_workspace_entry_tags",
    "hala_control_classic_diagnostic_workspace_route_tags",
    "hala_control_classic_diagnostic_whole_machine_entry_targets",
    "hala_control_classic_diagnostic_workspace_entry_routes",
    "hala_control_classic_validate_diagnostic_contract",
    "hala_control_classic_user_role_profiles",
    "hala_control_classic_user_role_profile_find",
    "hala_control_classic_external_bridges",
    "hala_control_classic_external_bridge_find",
    "hala_control_classic_external_bridge_policy",
    "hala_control_classic_performance_profile",
    "hala_control_classic_performance_profile_id",
    "hala_control_classic_performance_measurement_policy",
    "hala_control_classic_performance_baseline_cases",
    "hala_control_classic_performance_baseline_case",
    "hala_control_classic_performance_baseline_case_find",
    "hala_control_classic_foundation_backflow_targets",
    "hala_control_classic_foundation_freeze_gate_report",
    "hala_control_classic_foundation_freeze_gate_report_format",
    "hala_control_classic_write_foundation_freeze_gate_report_document",
    "hala_control_classic_foundation_freeze_ready",
    "hala_control_classic_first_usable_readiness_report",
    "hala_control_classic_first_usable_readiness_report_format",
    "hala_control_classic_write_first_usable_readiness_report_document",
    "hala_control_classic_public_capabilities",
    "hala_control_classic_internal_validation_capabilities",
    "hala_control_classic_frozen_objects",
    "hala_control_classic_integration_targets",
    "hala_control_classic_foundation_asset_names",
    "hala_control_classic_asset_paths",
    "hala_control_classic_frozen_asset_descriptors",
    "hala_control_classic_frozen_asset_descriptor_find",
    "hala_control_classic_frozen_asset_text",
    "hala_control_classic_formal_asset_packs",
    "hala_control_classic_formal_asset_pack_find",
    "hala_control_classic_formal_objects",
    "hala_control_classic_formal_object_find",
    "hala_control_classic_foundation_manifest",
    "hala_control_classic_foundation_manifest_format",
    "hala_control_classic_foundation_packet",
    "hala_control_classic_workspace_entry_asset_path",
    "hala_control_classic_reference_alignment",
    "hala_control_classic_hardware_evaluation_lanes",
    "hala_control_classic_foundation_source_docs",
    "hala_control_classic_foundation_writeback_documents",
    "hala_control_classic_foundation_writeback_document",
    "hala_control_classic_foundation_asset_documents",
    "hala_control_classic_foundation_asset_document",
    "hala_control_classic_foundation_asset_document_read",
    "hala_control_classic_foundation_asset_status",
    "hala_control_classic_foundation_asset_sync_report_format",
    "hala_control_classic_write_foundation_asset_sync_report_document",
    "hala_control_classic_write_foundation_writeback_document",
    "hala_control_classic_write_foundation_writeback_documents",
    "hala_control_classic_foundation_workspace_entry",
    "hala_control_classic_workspace_entry_format",
    "hala_control_classic_verify_foundation_assets",
    "hala_control_classic_write_foundation_asset_document",
    "hala_control_classic_write_workspace_entry_document",
    "hala_control_classic_write_foundation_assets",
    "hala_control_classic_write_foundation_manifest_document",
    "hala_control_classic_surface_packet",
    "hala_control_classic_load_frozen_sample_package",
    "hala_control_classic_capability_promotion_statuses",
    "hala_control_classic_promotion_rules",
    "hala_control_classic_promotion_rule_find",
    "hala_control_classic_public_acceptance_surfaces",
    "hala_control_classic_public_acceptance_surface_find",
    "hala_control_classic_public_sample_packages",
    "hala_control_classic_public_sample_package",
    "hala_control_classic_public_sample_package_find",
    "hala_control_classic_reference_profiles",
    "hala_control_classic_shared_foundation_reuse_point_find",
    "hala_control_classic_shared_foundation_reuse_points",
    "hala_control_classic_stage_deliverable",
    "hala_control_classic_stage_deliverable_find",
    "hala_control_classic_stage_deliverables",
    "hala_control_classic_template_asset",
    "hala_control_classic_template_asset_find",
    "hala_control_classic_template_assets",
    "hala_control_classic_workflow_contracts",
    "hala_control_classic_workflow_contract_find",
    "hala_control_classic_workspace_entry_routes",
    "hala_control_classic_workspace_route_contracts",
    "hala_control_classic_workspace_route_contract_find",
]
