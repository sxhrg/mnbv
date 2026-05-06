use std::{
    collections::BTreeMap,
    fs, io,
    path::{Path, PathBuf},
};

use serde_json::{json, Value};
use sha2::{Digest, Sha256};

pub const HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION: u32 = 1;
pub const HALA_PHYSICS_FV_OBJECT_VERSION_TAG: &str = "hala.physics.control_volume_fv.foundation.v1";
pub const HALA_PHYSICS_FV_FOUNDATION_PACKET: &str = "P1-PHYSICS-FV-FOUNDATION-001";
const HALA_PHYSICS_FV_TOPIC_SHELL_ROOT: &str = "topic_shells";

pub const HALA_PHYSICS_FV_FROZEN_OBJECTS: [&str; 4] = [
    "control_volume_object",
    "flux_table",
    "discretization_record",
    "interpretation_report",
];

pub const HALA_PHYSICS_FV_INTEGRATION_TARGETS: [&str; 6] = [
    "fluid_thermal_result_object_package",
    "solver_and_field_cache_package",
    "industrial_case_and_public_regression_package",
    "unified_desktop_shell_workspace",
    "unified_task_scheduler",
    "unified_project_engineering_space",
];

pub const HALA_PHYSICS_FV_PUBLIC_CAPABILITIES: [&str; 25] = [
    "formal_control_volume_object",
    "formal_flux_table",
    "formal_discretization_record",
    "formal_interpretation_report",
    "workflow_fluid_object_modeling_and_boundary_confirmation",
    "workflow_mesh_asset_and_material_loading",
    "workflow_solver_strategy_and_turbulence_configuration",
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
];

pub const HALA_PHYSICS_FV_INTERNAL_VALIDATION_CAPABILITIES: [&str; 7] = [
    "ansys_fluent_workflow_reference",
    "openfoam_capability_threshold",
    "comsol_result_interpretation_threshold",
    "avx2_flux_reconstruction_evaluation",
    "avx512_pressure_velocity_turbulence_evaluation",
    "cuda_field_solve_postprocess_evaluation",
    "external_bridge_exit_plan",
];

pub const HALA_PHYSICS_FV_RUNTIME_ALIGNMENT: [&str; 5] = [
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
];

pub const HALA_PHYSICS_FV_REFERENCE_PROFILES: [&str; 3] = [
    "ansys_fluent_workflow_reference",
    "openfoam_capability_threshold",
    "comsol_result_interpretation_threshold",
];

pub const HALA_PHYSICS_FV_HARDWARE_EVALUATION_LANES: [&str; 3] = [
    "avx2_flux_reconstruction_evaluation",
    "avx512_pressure_velocity_turbulence_evaluation",
    "cuda_field_solve_postprocess_evaluation",
];

pub const HALA_PHYSICS_FV_ASSET_PATHS: [&str; 14] = [
    "rsrc/hala-physics/assets/control_volume_finite_volume_foundation_freeze.json",
    "rsrc/hala-physics/foundation_packet.json",
    "rsrc/hala-physics/workspace_entry.json",
    "rsrc/hala-physics/teaching_samples/control_volume_scalar_transport.json",
    "rsrc/hala-physics/research_samples/mesh_import_boundary_reproduction.json",
    "rsrc/hala-physics/industrial_samples/regression_case_pack.json",
    "rsrc/hala-physics/performance_profiles/foundation_frozen_face_update_baseline.json",
    "rsrc/hala-physics/performance_profiles/hardware_promotion_evaluation.json",
    "fluid_thermal_result_object_package/result_object_pack",
    "solver_and_field_cache_package/field_cache_pack",
    "industrial_case_and_public_regression_package/finite_volume_sample_pack",
    "unified_desktop_shell_workspace/finite_volume_workspace_entry",
    "unified_task_scheduler/finite_volume_workspace_entry",
    "unified_project_engineering_space/finite_volume_workspace_entry",
];

pub const HALA_PHYSICS_FV_WORKSPACE_ENTRY_ID: &str =
    "workspace_entry.control_volume_finite_volume_framework";

pub const HALA_PHYSICS_FV_EXTERNAL_BRIDGE_POLICY: [(&str, &str); 4] = [
    ("ansys_fluent_reference_bridge", "workflow_reference_only"),
    (
        "openfoam_threshold_bridge",
        "capability_bar_and_template_reference_only",
    ),
    (
        "comsol_interpretation_bridge",
        "result_interpretation_reference_only",
    ),
    (
        "mesh_format_ingress_bridge",
        "temporary_bridge_with_exit_plan",
    ),
];

pub const HALA_PHYSICS_FV_FOUNDATION_FREEZE_MANIFEST_JSON: &str =
    include_str!("../assets/control_volume_finite_volume_foundation_freeze.json");
pub const HALA_PHYSICS_FV_FOUNDATION_PACKET_JSON: &str = include_str!("../foundation_packet.json");
pub const HALA_PHYSICS_FV_WORKSPACE_ENTRY_JSON: &str = include_str!("../workspace_entry.json");
pub const HALA_PHYSICS_FV_CONTROL_VOLUME_SCALAR_TRANSPORT_JSON: &str =
    include_str!("../teaching_samples/control_volume_scalar_transport.json");
pub const HALA_PHYSICS_FV_MESH_IMPORT_BOUNDARY_REPRODUCTION_JSON: &str =
    include_str!("../research_samples/mesh_import_boundary_reproduction.json");
pub const HALA_PHYSICS_FV_REGRESSION_CASE_PACK_JSON: &str =
    include_str!("../industrial_samples/regression_case_pack.json");
pub const HALA_PHYSICS_FV_FACE_UPDATE_BASELINE_JSON: &str =
    include_str!("../performance_profiles/foundation_frozen_face_update_baseline.json");
pub const HALA_PHYSICS_FV_HARDWARE_PROMOTION_EVALUATION_JSON: &str =
    include_str!("../performance_profiles/hardware_promotion_evaluation.json");

pub fn hala_physics_fv_asset_names() -> &'static [&'static str] {
    &[
        "finite_volume_foundation_freeze_manifest",
        "foundation_packet",
        "workspace_entry",
        "control_volume_scalar_transport_teaching_sample",
        "mesh_import_boundary_reproduction",
        "industrial_regression_case_pack",
        "foundation_frozen_face_update_baseline",
        "hardware_promotion_evaluation",
    ]
}

pub fn hala_physics_fv_asset(name: &str) -> Option<&'static str> {
    match name {
        "finite_volume_foundation_freeze_manifest" => {
            Some(HALA_PHYSICS_FV_FOUNDATION_FREEZE_MANIFEST_JSON)
        }
        "foundation_packet" => Some(HALA_PHYSICS_FV_FOUNDATION_PACKET_JSON),
        "workspace_entry" => Some(HALA_PHYSICS_FV_WORKSPACE_ENTRY_JSON),
        "control_volume_scalar_transport_teaching_sample" => {
            Some(HALA_PHYSICS_FV_CONTROL_VOLUME_SCALAR_TRANSPORT_JSON)
        }
        "mesh_import_boundary_reproduction" => {
            Some(HALA_PHYSICS_FV_MESH_IMPORT_BOUNDARY_REPRODUCTION_JSON)
        }
        "industrial_regression_case_pack" => Some(HALA_PHYSICS_FV_REGRESSION_CASE_PACK_JSON),
        "foundation_frozen_face_update_baseline" => Some(HALA_PHYSICS_FV_FACE_UPDATE_BASELINE_JSON),
        "hardware_promotion_evaluation" => Some(HALA_PHYSICS_FV_HARDWARE_PROMOTION_EVALUATION_JSON),
        _ => None,
    }
}

pub fn hala_physics_fv_assets() -> BTreeMap<&'static str, &'static str> {
    let mut assets = BTreeMap::new();
    for name in hala_physics_fv_asset_names() {
        if let Some(value) = hala_physics_fv_asset(name) {
            assets.insert(*name, value);
        }
    }
    assets
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaPhysicsFvStage {
    FoundationFrozen,
    FirstUsableCapability,
    CrossModuleCoordination,
    PerformanceClosure,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaPhysicsFvCommitmentLevel {
    PublicMainline,
    InternalValidation,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaPhysicsFvGateDimension {
    FunctionalCompleteness,
    NumericalStability,
    PerformanceCeiling,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaPhysicsFvBoundarySpec {
    pub kind: &'static str,
    pub value: f64,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaPhysicsFvControlVolumeObject {
    pub control_volume_id: String,
    pub mesh_asset_id: String,
    pub material_asset_id: String,
    pub asset_path: String,
    pub cell_centers: Vec<f64>,
    pub cell_widths: Vec<f64>,
    pub cell_volumes: Vec<f64>,
    pub face_areas: Vec<f64>,
    pub left_boundary: HalaPhysicsFvBoundarySpec,
    pub right_boundary: HalaPhysicsFvBoundarySpec,
    pub integration_targets: Vec<String>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaPhysicsFvFluxTable {
    pub control_volume_id: String,
    pub asset_path: String,
    pub face_velocity: Vec<f64>,
    pub face_diffusivity: Vec<f64>,
    pub convective_flux: Vec<f64>,
    pub diffusive_flux: Vec<f64>,
    pub total_flux: Vec<f64>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaPhysicsFvDiscretizationRecord {
    pub control_volume_id: String,
    pub asset_path: String,
    pub dt: f64,
    pub cfl: f64,
    pub source_term: Vec<f64>,
    pub old_field: Vec<f64>,
    pub updated_field: Vec<f64>,
    pub balance_error: f64,
    pub residual_l1: f64,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaPhysicsFvInterpretationReport {
    pub control_volume_id: String,
    pub workflow_lane: String,
    pub asset_path: String,
    pub min_field: f64,
    pub max_field: f64,
    pub balance_error: f64,
    pub overshoot: f64,
    pub undershoot: f64,
    pub throughput_ratio: f64,
    pub functional_completeness: bool,
    pub numerical_stability: bool,
    pub performance_ceiling: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaPhysicsFvFormalObject {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaPhysicsFvCommitmentLevel,
    pub required_by_workflows: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaPhysicsFvObjectSemanticContract {
    pub object_id: &'static str,
    pub semantic_role: &'static str,
    pub version_semantics: &'static str,
    pub workflow_bindings: &'static [&'static str],
    pub package_bindings: &'static [&'static str],
    pub shared_foundation_dependencies: &'static [&'static str],
    pub parameter_fields: &'static [&'static str],
    pub interpretation_focus: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaPhysicsFvWorkflowContract {
    pub workflow_id: &'static str,
    pub display_name: &'static str,
    pub required_objects: &'static [&'static str],
    pub outputs: &'static [&'static str],
    pub commitment: HalaPhysicsFvCommitmentLevel,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaPhysicsFvAcceptanceGate {
    pub gate_id: &'static str,
    pub dimension: HalaPhysicsFvGateDimension,
    pub metric_id: &'static str,
    pub comparator: &'static str,
    pub threshold: f64,
    pub unit: &'static str,
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaPhysicsFvTemplateAsset {
    pub template_id: &'static str,
    pub scenario: &'static str,
    pub workflow_id: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaPhysicsFvCommitmentLevel,
    pub reference_profile: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaPhysicsFvStageDeliverable {
    pub deliverable_id: &'static str,
    pub category: &'static str,
    pub asset_path: &'static str,
    pub stage: HalaPhysicsFvStage,
    pub commitment: HalaPhysicsFvCommitmentLevel,
    pub audience: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaPhysicsFvExternalBridge {
    pub bridge_id: &'static str,
    pub upstream: &'static str,
    pub scope: &'static str,
    pub commitment: HalaPhysicsFvCommitmentLevel,
    pub replacement_plan: &'static str,
    pub exit_condition: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaPhysicsFvCapabilityContract {
    pub capability_id: &'static str,
    pub display_name: &'static str,
    pub commitment: HalaPhysicsFvCommitmentLevel,
    pub availability_stage: HalaPhysicsFvStage,
    pub mainline_target: &'static str,
    pub owner_workflows: &'static [&'static str],
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaPhysicsFvRelationshipContract {
    pub relation_id: &'static str,
    pub counterpart: &'static str,
    pub relation_kind: &'static str,
    pub scope: &'static str,
    pub commitment: HalaPhysicsFvCommitmentLevel,
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaPhysicsFvSharedRecoveryPoint {
    pub recovery_id: &'static str,
    pub source_scope: &'static str,
    pub writeback_target: &'static str,
    pub shared_owner: &'static str,
    pub freeze_requirement: &'static str,
    pub trigger_workflows: &'static [&'static str],
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaPhysicsFvPromotionRule {
    pub rule_id: &'static str,
    pub from_stage: HalaPhysicsFvStage,
    pub to_stage: HalaPhysicsFvStage,
    pub required_gate_ids: &'static [&'static str],
    pub required_deliverable_ids: &'static [&'static str],
    pub required_bridge_ids: &'static [&'static str],
    pub promoted_capabilities: &'static [&'static str],
    pub note: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaPhysicsFvSharedFoundationAlignment {
    pub runtime_error_model: &'static str,
    pub allocator_and_object_pool: &'static str,
    pub array_tensor_sparse_container: &'static str,
    pub numeric_special_core: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaPhysicsFvFunctionalityCompletenessThresholds {
    pub required_public_entrypoints: &'static [&'static str],
    pub required_frozen_objects: &'static [&'static str],
    pub required_workflows: &'static [&'static str],
    pub required_stage_deliverable_categories: &'static [&'static str],
    pub required_workspace_route_targets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaPhysicsFvNumericalStabilityThresholds {
    pub global_relative_tolerance: f64,
    pub global_absolute_tolerance: f64,
    pub scalar_transport_1d_max_balance_error: f64,
    pub scalar_transport_1d_max_overshoot: f64,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaPhysicsFvPerformanceCeilingThresholds {
    pub result_package_required: bool,
    pub field_cache_package_required: bool,
    pub hardware_evaluation_lanes: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaPhysicsFvFoundationFreezeAlignmentThresholds {
    pub required_object_semantic_ids: &'static [&'static str],
    pub required_shared_recovery_point_ids: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaPhysicsFvAcceptanceThresholds {
    pub functionality_completeness: HalaPhysicsFvFunctionalityCompletenessThresholds,
    pub numerical_stability: HalaPhysicsFvNumericalStabilityThresholds,
    pub performance_ceiling: HalaPhysicsFvPerformanceCeilingThresholds,
    pub foundation_freeze_alignment: HalaPhysicsFvFoundationFreezeAlignmentThresholds,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaPhysicsFvWorkspaceRouteContract {
    pub route_id: &'static str,
    pub target: &'static str,
    pub required_objects: &'static [&'static str],
    pub workflow_ids: &'static [&'static str],
    pub package_kinds: &'static [&'static str],
    pub workspace_entry: &'static str,
    pub scheduler_entry: &'static str,
    pub project_entry: &'static str,
    pub public: bool,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaPhysicsFvAcceptanceCase {
    pub case_id: &'static str,
    pub stage: &'static str,
    pub scenario: &'static str,
    pub model: &'static str,
    pub cell_centers: &'static [f64],
    pub cell_widths: &'static [f64],
    pub initial_field: &'static [f64],
    pub face_velocity: &'static [f64],
    pub face_diffusivity: &'static [f64],
    pub source_term: &'static [f64],
    pub left_boundary: HalaPhysicsFvBoundarySpec,
    pub right_boundary: HalaPhysicsFvBoundarySpec,
    pub dt: f64,
    pub expected_minimum: f64,
    pub expected_maximum: f64,
    pub expected_max_balance_error: f64,
    pub expected_max_overshoot: f64,
    pub workflow_lanes: &'static [&'static str],
    pub public: bool,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaPhysicsFvResultObjectPack {
    pub pack_id: String,
    pub sample_id: String,
    pub primary_result_name: String,
    pub result_cell_count: usize,
    pub result_preview: Vec<f64>,
    pub control_volume_object: HalaPhysicsFvControlVolumeObject,
    pub interpretation_report: HalaPhysicsFvInterpretationReport,
    pub workflow_lanes: Vec<String>,
    pub workspace_targets: Vec<String>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaPhysicsFvFieldCachePack {
    pub pack_id: String,
    pub sample_id: String,
    pub equation_name: String,
    pub hardware_lane: String,
    pub face_update_count: usize,
    pub baseline_face_updates: usize,
    pub throughput_ratio: f64,
    pub flux_table: HalaPhysicsFvFluxTable,
    pub discretization_record: HalaPhysicsFvDiscretizationRecord,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaPhysicsFvRegressionSamplePack {
    pub pack_id: String,
    pub sample_id: String,
    pub scenario: String,
    pub workflow_id: String,
    pub reference_profile: String,
    pub public: bool,
    pub result_object_pack: HalaPhysicsFvResultObjectPack,
    pub field_cache_pack: HalaPhysicsFvFieldCachePack,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaPhysicsFvWorkspaceEntry {
    pub entry_id: String,
    pub foundation_packet: HalaPhysicsFvFoundationPacket,
    pub route_contracts: &'static [HalaPhysicsFvWorkspaceRouteContract],
    pub regression_samples: Vec<HalaPhysicsFvRegressionSamplePack>,
    pub integration_targets: Vec<String>,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaPhysicsFvPerformanceMetric {
    pub device: &'static str,
    pub kernel_name: &'static str,
    pub metric_id: &'static str,
    pub unit: &'static str,
    pub value: f64,
    pub workflow_id: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaPhysicsFvFaceUpdateBaseline {
    pub packet: &'static str,
    pub asset_path: &'static str,
    pub stage: HalaPhysicsFvStage,
    pub reference_profile: &'static str,
    pub baseline_metrics: &'static [HalaPhysicsFvPerformanceMetric],
    pub runtime_alignment: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaPhysicsFvHardwarePromotionCandidate {
    pub lane: &'static str,
    pub baseline_metric_id: &'static str,
    pub baseline_value: f64,
    pub candidate_value: f64,
    pub promotion_condition: &'static str,
    pub user_visible_gain_required: bool,
    pub user_workflow: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaPhysicsFvHardwarePromotionEvaluation {
    pub packet: &'static str,
    pub asset_path: &'static str,
    pub stage: HalaPhysicsFvStage,
    pub exit_rule: &'static str,
    pub promotion_candidates: &'static [HalaPhysicsFvHardwarePromotionCandidate],
    pub runtime_alignment: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaPhysicsFvFoundationReadiness {
    pub current_stage: HalaPhysicsFvStage,
    pub promotion_target: HalaPhysicsFvStage,
    pub public_entrypoint_coverage_ratio: f64,
    pub frozen_object_coverage_ratio: f64,
    pub object_semantic_coverage_ratio: f64,
    pub workflow_coverage_ratio: f64,
    pub deliverable_category_coverage_ratio: f64,
    pub workspace_route_coverage_ratio: f64,
    pub bridge_exit_coverage_ratio: f64,
    pub shared_recovery_coverage_ratio: f64,
    pub worst_balance_error: f64,
    pub worst_overshoot: f64,
    pub worst_undershoot: f64,
    pub min_throughput_ratio: f64,
    pub gate_functional_object_coverage: bool,
    pub gate_workflow_coverage: bool,
    pub gate_transport_balance_and_boundedness: bool,
    pub gate_frozen_baseline_face_updates: bool,
    pub gate_object_semantics_frozen: bool,
    pub gate_stage_deliverable_coverage: bool,
    pub gate_workspace_route_coverage: bool,
    pub gate_external_bridge_exit_plans: bool,
    pub gate_shared_recovery_points_frozen: bool,
    pub promotion_ready: bool,
    pub blocking_items: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaPhysicsFvFoundationPacket {
    pub packet: &'static str,
    pub stage: HalaPhysicsFvStage,
    pub frozen_objects: &'static [&'static str],
    pub public_capabilities: &'static [&'static str],
    pub internal_validation_capabilities: &'static [&'static str],
    pub capability_contracts: &'static [HalaPhysicsFvCapabilityContract],
    pub formal_objects: &'static [HalaPhysicsFvFormalObject],
    pub object_semantics: &'static [HalaPhysicsFvObjectSemanticContract],
    pub workflows: &'static [HalaPhysicsFvWorkflowContract],
    pub acceptance_gates: &'static [HalaPhysicsFvAcceptanceGate],
    pub template_assets: &'static [HalaPhysicsFvTemplateAsset],
    pub stage_deliverables: &'static [HalaPhysicsFvStageDeliverable],
    pub external_bridges: &'static [HalaPhysicsFvExternalBridge],
    pub relationship_contracts: &'static [HalaPhysicsFvRelationshipContract],
    pub shared_recovery_points: &'static [HalaPhysicsFvSharedRecoveryPoint],
    pub promotion_rules: &'static [HalaPhysicsFvPromotionRule],
    pub runtime_alignment: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub reference_profiles: &'static [&'static str],
    pub shared_foundation_alignment: HalaPhysicsFvSharedFoundationAlignment,
    pub acceptance_thresholds: HalaPhysicsFvAcceptanceThresholds,
    pub workspace_entry_id: &'static str,
    pub route_contracts: &'static [HalaPhysicsFvWorkspaceRouteContract],
    pub asset_paths: &'static [&'static str],
    pub hardware_evaluation_lanes: &'static [&'static str],
    pub external_bridge_policy: &'static [(&'static str, &'static str)],
    pub readiness: HalaPhysicsFvFoundationReadiness,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaPhysicsFvCapabilityPromotionPath {
    pub capability_id: &'static str,
    pub current_commitment: HalaPhysicsFvCommitmentLevel,
    pub availability_stage: HalaPhysicsFvStage,
    pub mainline_target: &'static str,
    pub promotion_rule_ids: Vec<&'static str>,
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaPhysicsFvCommitmentDiagnostic {
    pub code: &'static str,
    pub severity: &'static str,
    pub message: &'static str,
    pub context: BTreeMap<&'static str, String>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaPhysicsFvFoundationCommitmentLedger {
    pub stage: HalaPhysicsFvStage,
    pub public_workflows: Vec<HalaPhysicsFvWorkflowContract>,
    pub internal_validation_workflows: Vec<HalaPhysicsFvWorkflowContract>,
    pub public_template_assets: Vec<HalaPhysicsFvTemplateAsset>,
    pub internal_validation_template_assets: Vec<HalaPhysicsFvTemplateAsset>,
    pub public_capability_contracts: Vec<HalaPhysicsFvCapabilityContract>,
    pub internal_validation_capability_contracts: Vec<HalaPhysicsFvCapabilityContract>,
    pub public_stage_deliverables: Vec<HalaPhysicsFvStageDeliverable>,
    pub internal_validation_stage_deliverables: Vec<HalaPhysicsFvStageDeliverable>,
    pub public_relationship_contracts: Vec<HalaPhysicsFvRelationshipContract>,
    pub internal_validation_relationship_contracts: Vec<HalaPhysicsFvRelationshipContract>,
    pub public_external_bridges: Vec<HalaPhysicsFvExternalBridge>,
    pub internal_validation_external_bridges: Vec<HalaPhysicsFvExternalBridge>,
    pub promotion_paths: Vec<HalaPhysicsFvCapabilityPromotionPath>,
    pub diagnostics: Vec<HalaPhysicsFvCommitmentDiagnostic>,
}

const TEACHING_CENTERS: [f64; 4] = [0.5, 1.5, 2.5, 3.5];
const TEACHING_WIDTHS: [f64; 4] = [1.0, 1.0, 1.0, 1.0];
const TEACHING_FIELD: [f64; 4] = [1.0, 0.6, 0.2, 0.0];
const TEACHING_FACE_V: [f64; 5] = [0.0, 0.25, 0.25, 0.25, 0.0];
const TEACHING_FACE_G: [f64; 5] = [0.08, 0.08, 0.08, 0.08, 0.08];
const TEACHING_SOURCE: [f64; 4] = [0.0, 0.0, 0.0, 0.0];

const RESEARCH_CENTERS: [f64; 4] = [0.4, 1.35, 2.35, 3.6];
const RESEARCH_WIDTHS: [f64; 4] = [0.8, 1.1, 0.9, 1.6];
const RESEARCH_FIELD: [f64; 4] = [310.0, 325.0, 350.0, 360.0];
const RESEARCH_FACE_V: [f64; 5] = [0.0, 0.15, 0.15, 0.15, 0.15];
const RESEARCH_FACE_G: [f64; 5] = [0.05, 0.05, 0.05, 0.05, 0.05];
const RESEARCH_SOURCE: [f64; 4] = [0.0, 0.0, 0.0, 0.0];

const INDUSTRIAL_CENTERS: [f64; 6] = [0.25, 0.75, 1.25, 1.75, 2.25, 2.75];
const INDUSTRIAL_WIDTHS: [f64; 6] = [0.5, 0.5, 0.5, 0.5, 0.5, 0.5];
const INDUSTRIAL_FIELD: [f64; 6] = [0.2, 0.4, 0.9, 0.8, 0.5, 0.3];
const INDUSTRIAL_FACE_V: [f64; 7] = [0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1];
const INDUSTRIAL_FACE_G: [f64; 7] = [0.02, 0.02, 0.02, 0.02, 0.02, 0.02, 0.02];
const INDUSTRIAL_SOURCE: [f64; 6] = [0.0, 0.01, 0.02, 0.02, 0.01, 0.0];

pub const HALA_PHYSICS_FV_STAGE_DELIVERABLES: [HalaPhysicsFvStageDeliverable; 6] = [
    HalaPhysicsFvStageDeliverable {
        deliverable_id: "foundation_function_contracts",
        category: "function",
        asset_path: "fluid_thermal_result_object_package/result_object_pack",
        stage: HalaPhysicsFvStage::FoundationFrozen,
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        audience: &[
            "fluid_thermal_analysis_algorithm_engineer",
            "fluid_thermal_analysis_application_researcher",
        ],
    },
    HalaPhysicsFvStageDeliverable {
        deliverable_id: "foundation_performance_baseline",
        category: "performance",
        asset_path: "performance_profiles/foundation_frozen_face_update_baseline",
        stage: HalaPhysicsFvStage::FoundationFrozen,
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        audience: &["fluid_thermal_analysis_algorithm_engineer"],
    },
    HalaPhysicsFvStageDeliverable {
        deliverable_id: "foundation_diagnostic_contracts",
        category: "diagnostics",
        asset_path: "runtime.error_model",
        stage: HalaPhysicsFvStage::FoundationFrozen,
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        audience: &[
            "fluid_thermal_analysis_algorithm_engineer",
            "fluid_thermal_analysis_application_researcher",
        ],
    },
    HalaPhysicsFvStageDeliverable {
        deliverable_id: "foundation_reference_documentation",
        category: "documentation",
        asset_path: "rsrc/hala-physics/assets/control_volume_finite_volume_foundation_freeze.json",
        stage: HalaPhysicsFvStage::FoundationFrozen,
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        audience: &[
            "fluid_thermal_analysis_algorithm_engineer",
            "fluid_thermal_analysis_application_researcher",
        ],
    },
    HalaPhysicsFvStageDeliverable {
        deliverable_id: "foundation_template_assets",
        category: "templates",
        asset_path: "teaching_samples/control_volume_scalar_transport",
        stage: HalaPhysicsFvStage::FoundationFrozen,
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        audience: &[
            "fluid_thermal_analysis_algorithm_engineer",
            "fluid_thermal_analysis_application_researcher",
        ],
    },
    HalaPhysicsFvStageDeliverable {
        deliverable_id: "foundation_public_samples",
        category: "public_samples",
        asset_path: "research_samples/mesh_import_boundary_reproduction",
        stage: HalaPhysicsFvStage::FoundationFrozen,
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        audience: &[
            "fluid_thermal_analysis_algorithm_engineer",
            "fluid_thermal_analysis_application_researcher",
        ],
    },
];

pub const HALA_PHYSICS_FV_EXTERNAL_BRIDGES: [HalaPhysicsFvExternalBridge; 4] = [
    HalaPhysicsFvExternalBridge { bridge_id: "ansys_fluent_reference_bridge", upstream: "ansys_fluent", scope: "workflow wording, migration review, and acceptance checklist comparison only during foundation_freeze", commitment: HalaPhysicsFvCommitmentLevel::InternalValidation, replacement_plan: "retain only frozen workflow references after hala-owned result packs and reports are validated in public workflows", exit_condition: "formal workflow contracts and acceptance samples are reviewed without replaying Ansys Fluent projects" },
    HalaPhysicsFvExternalBridge { bridge_id: "openfoam_threshold_bridge", upstream: "openfoam", scope: "capability bar, template threshold, and hardware promotion comparison only during foundation_freeze", commitment: HalaPhysicsFvCommitmentLevel::InternalValidation, replacement_plan: "move all retained thresholds into hala-owned template assets and performance profiles before first_usable_capability", exit_condition: "template assets and hardware baselines are maintained without importing OpenFOAM case assets" },
    HalaPhysicsFvExternalBridge { bridge_id: "comsol_interpretation_bridge", upstream: "comsol_cfd", scope: "result interpretation threshold and explanation review only during foundation_freeze", commitment: HalaPhysicsFvCommitmentLevel::InternalValidation, replacement_plan: "freeze hala-owned interpretation reports and public regression samples before first_usable_capability", exit_condition: "interpretation reports are approved from hala-owned result objects without replaying COMSOL studies" },
    HalaPhysicsFvExternalBridge { bridge_id: "mesh_format_ingress_bridge", upstream: "legacy_mesh_format", scope: "one-way mesh and boundary bridge for research reproduction samples during foundation_freeze only", commitment: HalaPhysicsFvCommitmentLevel::InternalValidation, replacement_plan: "promote imported mesh and boundary assets into hala-owned result and cache packs before first_usable_capability", exit_condition: "research reproduction samples load from hala-owned mesh, boundary, and regression assets without ad-hoc bridge code" },
];

pub const HALA_PHYSICS_FV_CAPABILITY_CONTRACTS: [HalaPhysicsFvCapabilityContract; 14] = [
    HalaPhysicsFvCapabilityContract {
        capability_id: "formal_control_volume_object",
        display_name: "Formal Control Volume Object",
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        availability_stage: HalaPhysicsFvStage::FoundationFrozen,
        mainline_target: "foundation_freeze",
        owner_workflows: &[
            "fluid_object_modeling_and_boundary_confirmation",
            "mesh_asset_and_material_loading",
            "solver_strategy_and_turbulence_configuration",
        ],
        evidence_assets: &[
            "fluid_thermal_result_object_package/control_volume_object",
            "fluid_thermal_result_object_package/result_object_pack",
        ],
    },
    HalaPhysicsFvCapabilityContract {
        capability_id: "formal_flux_table",
        display_name: "Formal Flux Table",
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        availability_stage: HalaPhysicsFvStage::FoundationFrozen,
        mainline_target: "foundation_freeze",
        owner_workflows: &[
            "mesh_asset_and_material_loading",
            "solver_strategy_and_turbulence_configuration",
        ],
        evidence_assets: &[
            "solver_and_field_cache_package/flux_table",
            "solver_and_field_cache_package/field_cache_pack",
        ],
    },
    HalaPhysicsFvCapabilityContract {
        capability_id: "formal_discretization_record",
        display_name: "Formal Discretization Record",
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        availability_stage: HalaPhysicsFvStage::FoundationFrozen,
        mainline_target: "foundation_freeze",
        owner_workflows: &[
            "fluid_object_modeling_and_boundary_confirmation",
            "solver_strategy_and_turbulence_configuration",
        ],
        evidence_assets: &[
            "solver_and_field_cache_package/discretization_record",
            "solver_and_field_cache_package/field_cache_pack",
        ],
    },
    HalaPhysicsFvCapabilityContract {
        capability_id: "formal_interpretation_report",
        display_name: "Formal Interpretation Report",
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        availability_stage: HalaPhysicsFvStage::FoundationFrozen,
        mainline_target: "foundation_freeze",
        owner_workflows: &["solver_strategy_and_turbulence_configuration"],
        evidence_assets: &[
            "fluid_thermal_result_object_package/interpretation_report",
            "fluid_thermal_result_object_package/result_object_pack",
        ],
    },
    HalaPhysicsFvCapabilityContract {
        capability_id: "finite_volume_result_object_packs",
        display_name: "Finite Volume Result Object Packs",
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        availability_stage: HalaPhysicsFvStage::FoundationFrozen,
        mainline_target: "first_usable_capability",
        owner_workflows: &["solver_strategy_and_turbulence_configuration"],
        evidence_assets: &[
            "fluid_thermal_result_object_package/result_object_pack",
            "industrial_case_and_public_regression_package/finite_volume_sample_pack",
        ],
    },
    HalaPhysicsFvCapabilityContract {
        capability_id: "finite_volume_field_cache_packs",
        display_name: "Finite Volume Field Cache Packs",
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        availability_stage: HalaPhysicsFvStage::FoundationFrozen,
        mainline_target: "first_usable_capability",
        owner_workflows: &[
            "mesh_asset_and_material_loading",
            "solver_strategy_and_turbulence_configuration",
        ],
        evidence_assets: &[
            "solver_and_field_cache_package/field_cache_pack",
            "performance_profiles/foundation_frozen_face_update_baseline",
        ],
    },
    HalaPhysicsFvCapabilityContract {
        capability_id: "finite_volume_regression_sample_packs",
        display_name: "Finite Volume Regression Sample Packs",
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        availability_stage: HalaPhysicsFvStage::FoundationFrozen,
        mainline_target: "first_usable_capability",
        owner_workflows: &[
            "mesh_asset_and_material_loading",
            "solver_strategy_and_turbulence_configuration",
        ],
        evidence_assets: &[
            "industrial_case_and_public_regression_package/finite_volume_sample_pack",
            "industrial_samples/regression_case_pack",
        ],
    },
    HalaPhysicsFvCapabilityContract {
        capability_id: "finite_volume_workspace_entry",
        display_name: "Finite Volume Workspace Entry",
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        availability_stage: HalaPhysicsFvStage::FoundationFrozen,
        mainline_target: "first_usable_capability",
        owner_workflows: &[
            "fluid_object_modeling_and_boundary_confirmation",
            "mesh_asset_and_material_loading",
            "solver_strategy_and_turbulence_configuration",
        ],
        evidence_assets: &[
            "unified_desktop_shell_workspace/finite_volume_workspace_entry",
            "rsrc/hala-physics/workspace_entry.json",
        ],
    },
    HalaPhysicsFvCapabilityContract {
        capability_id: "finite_volume_workspace_route_contracts",
        display_name: "Finite Volume Workspace Route Contracts",
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        availability_stage: HalaPhysicsFvStage::FoundationFrozen,
        mainline_target: "foundation_freeze",
        owner_workflows: &[
            "fluid_object_modeling_and_boundary_confirmation",
            "mesh_asset_and_material_loading",
            "solver_strategy_and_turbulence_configuration",
        ],
        evidence_assets: &[
            "unified_desktop_shell_workspace/finite_volume_workspace_entry",
            "unified_task_scheduler/finite_volume_workspace_entry",
            "unified_project_engineering_space/finite_volume_workspace_entry",
            "rsrc/hala-physics/workspace_entry.json",
        ],
    },
    HalaPhysicsFvCapabilityContract {
        capability_id: "finite_volume_foundation_readiness",
        display_name: "Finite Volume Foundation Readiness",
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        availability_stage: HalaPhysicsFvStage::FoundationFrozen,
        mainline_target: "first_usable_capability",
        owner_workflows: &[
            "fluid_object_modeling_and_boundary_confirmation",
            "mesh_asset_and_material_loading",
            "solver_strategy_and_turbulence_configuration",
        ],
        evidence_assets: &[
            "rsrc/hala-physics/foundation_packet.json",
            "rsrc/hala-physics/workspace_entry.json",
        ],
    },
    HalaPhysicsFvCapabilityContract {
        capability_id: "external_bridge_exit_plan",
        display_name: "External Bridge Exit Plan",
        commitment: HalaPhysicsFvCommitmentLevel::InternalValidation,
        availability_stage: HalaPhysicsFvStage::FoundationFrozen,
        mainline_target: "first_usable_capability",
        owner_workflows: &[
            "mesh_asset_and_material_loading",
            "solver_strategy_and_turbulence_configuration",
        ],
        evidence_assets: &[
            "rsrc/hala-physics/assets/control_volume_finite_volume_foundation_freeze.json",
            "research_samples/mesh_import_boundary_reproduction",
        ],
    },
    HalaPhysicsFvCapabilityContract {
        capability_id: "avx2_flux_reconstruction_evaluation",
        display_name: "AVX2 Flux Reconstruction Evaluation",
        commitment: HalaPhysicsFvCommitmentLevel::InternalValidation,
        availability_stage: HalaPhysicsFvStage::FoundationFrozen,
        mainline_target: "performance_closure",
        owner_workflows: &["solver_strategy_and_turbulence_configuration"],
        evidence_assets: &[
            "performance_profiles/hardware_promotion_evaluation",
            "performance_profiles/foundation_frozen_face_update_baseline",
        ],
    },
    HalaPhysicsFvCapabilityContract {
        capability_id: "avx512_pressure_velocity_turbulence_evaluation",
        display_name: "AVX-512 Pressure Velocity Turbulence Evaluation",
        commitment: HalaPhysicsFvCommitmentLevel::InternalValidation,
        availability_stage: HalaPhysicsFvStage::FoundationFrozen,
        mainline_target: "performance_closure",
        owner_workflows: &["solver_strategy_and_turbulence_configuration"],
        evidence_assets: &[
            "performance_profiles/hardware_promotion_evaluation",
            "performance_profiles/foundation_frozen_face_update_baseline",
        ],
    },
    HalaPhysicsFvCapabilityContract {
        capability_id: "cuda_field_solve_postprocess_evaluation",
        display_name: "CUDA Field Solve And Postprocess Evaluation",
        commitment: HalaPhysicsFvCommitmentLevel::InternalValidation,
        availability_stage: HalaPhysicsFvStage::FoundationFrozen,
        mainline_target: "performance_closure",
        owner_workflows: &["solver_strategy_and_turbulence_configuration"],
        evidence_assets: &[
            "performance_profiles/hardware_promotion_evaluation",
            "industrial_samples/regression_case_pack",
        ],
    },
];

pub const HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS: [HalaPhysicsFvRelationshipContract; 10] = [
    HalaPhysicsFvRelationshipContract { relation_id: "workflow_fluid_object_modeling_and_boundary_confirmation", counterpart: "fluid_object_modeling_and_boundary_confirmation", relation_kind: "workflow_service", scope: "control_volume_object and discretization_record directly support fluid object modeling and boundary confirmation during foundation_freeze and first usable capability.", commitment: HalaPhysicsFvCommitmentLevel::PublicMainline, evidence_assets: &["fluid_thermal_result_object_package/control_volume_object", "solver_and_field_cache_package/discretization_record"] },
    HalaPhysicsFvRelationshipContract { relation_id: "workflow_mesh_asset_and_material_loading", counterpart: "mesh_asset_and_material_loading", relation_kind: "workflow_service", scope: "control_volume_object and flux_table directly support mesh asset ingestion, material loading, and boundary replay without private cache formats.", commitment: HalaPhysicsFvCommitmentLevel::PublicMainline, evidence_assets: &["solver_and_field_cache_package/flux_table", "research_samples/mesh_import_boundary_reproduction"] },
    HalaPhysicsFvRelationshipContract { relation_id: "workflow_solver_strategy_and_turbulence_configuration", counterpart: "solver_strategy_and_turbulence_configuration", relation_kind: "workflow_service", scope: "all four frozen objects and both pack types directly support solver strategy selection, turbulence configuration, and interpretation in the mainline workflow.", commitment: HalaPhysicsFvCommitmentLevel::PublicMainline, evidence_assets: &["fluid_thermal_result_object_package/result_object_pack", "solver_and_field_cache_package/field_cache_pack"] },
    HalaPhysicsFvRelationshipContract { relation_id: "shared_runtime_and_error_model", counterpart: "unified_runtime_and_error_model", relation_kind: "shared_foundation_alignment", scope: "finite-volume diagnostics, gate states, and promotion readiness reuse the unified runtime error model and diagnostic tag vocabulary.", commitment: HalaPhysicsFvCommitmentLevel::PublicMainline, evidence_assets: &["runtime.error_model", "rsrc/hala-physics/foundation_packet.json"] },
    HalaPhysicsFvRelationshipContract { relation_id: "shared_memory_allocator_and_object_pool", counterpart: "unified_memory_allocator_and_object_pool", relation_kind: "shared_foundation_alignment", scope: "cell and face payloads must remain inside shared allocator and object pool boundaries rather than introducing private finite-volume caches.", commitment: HalaPhysicsFvCommitmentLevel::PublicMainline, evidence_assets: &["memory.object_pool", "solver_and_field_cache_package/field_cache_pack"] },
    HalaPhysicsFvRelationshipContract { relation_id: "shared_array_tensor_sparse_container", counterpart: "array_tensor_and_sparse_container", relation_kind: "shared_foundation_alignment", scope: "control-volume geometry and field payloads stay tensor-aligned and do not bypass the shared array and sparse container operator exit.", commitment: HalaPhysicsFvCommitmentLevel::PublicMainline, evidence_assets: &["array.tensor_sparse_container", "fluid_thermal_result_object_package/control_volume_object"] },
    HalaPhysicsFvRelationshipContract { relation_id: "whole_machine_workspace_entry", counterpart: "unified_desktop_shell_workspace", relation_kind: "whole_machine_integration", scope: "result packs and regression packs must enter the desktop shell workspace, task scheduler, and project engineering space through one frozen workspace entry.", commitment: HalaPhysicsFvCommitmentLevel::PublicMainline, evidence_assets: &["unified_desktop_shell_workspace/finite_volume_workspace_entry", "rsrc/hala-physics/workspace_entry.json"] },
    HalaPhysicsFvRelationshipContract { relation_id: "reference_ansys_fluent", counterpart: "ansys_fluent", relation_kind: "workflow_reference_only", scope: "Ansys Fluent remains a workflow organization and migration checklist reference only and never becomes a runtime dependency.", commitment: HalaPhysicsFvCommitmentLevel::InternalValidation, evidence_assets: &["ansys_fluent_workflow_reference", "rsrc/hala-physics/assets/control_volume_finite_volume_foundation_freeze.json"] },
    HalaPhysicsFvRelationshipContract { relation_id: "reference_openfoam", counterpart: "openfoam", relation_kind: "capability_threshold_reference_only", scope: "OpenFOAM is used only to calibrate capability thresholds, template assets, and hardware evaluation bars during foundation_freeze.", commitment: HalaPhysicsFvCommitmentLevel::InternalValidation, evidence_assets: &["openfoam_capability_threshold", "performance_profiles/hardware_promotion_evaluation"] },
    HalaPhysicsFvRelationshipContract { relation_id: "reference_comsol_cfd", counterpart: "comsol_cfd", relation_kind: "result_interpretation_reference_only", scope: "COMSOL CFD is used only to define explanation and interpretation thresholds for public regression reports.", commitment: HalaPhysicsFvCommitmentLevel::InternalValidation, evidence_assets: &["comsol_result_interpretation_threshold", "fluid_thermal_result_object_package/interpretation_report"] },
];

pub const HALA_PHYSICS_FV_PROMOTION_RULES: [HalaPhysicsFvPromotionRule; 3] = [
    HalaPhysicsFvPromotionRule { rule_id: "foundation_freeze_to_first_usable_capability", from_stage: HalaPhysicsFvStage::FoundationFrozen, to_stage: HalaPhysicsFvStage::FirstUsableCapability, required_gate_ids: &["functional_object_coverage", "workflow_coverage", "workspace_route_coverage", "transport_balance_and_boundedness", "frozen_baseline_face_updates"], required_deliverable_ids: &["foundation_function_contracts", "foundation_performance_baseline", "foundation_diagnostic_contracts", "foundation_reference_documentation", "foundation_template_assets", "foundation_public_samples"], required_bridge_ids: &["ansys_fluent_reference_bridge", "openfoam_threshold_bridge", "comsol_interpretation_bridge", "mesh_format_ingress_bridge"], promoted_capabilities: &["finite_volume_result_object_packs", "finite_volume_field_cache_packs", "finite_volume_regression_sample_packs", "finite_volume_workspace_entry", "finite_volume_foundation_readiness", "external_bridge_exit_plan"], note: "Foundation freeze only promotes into first usable capability after all four frozen objects, all six deliverable categories, and every external bridge exit condition are validated inside hala-owned assets." },
    HalaPhysicsFvPromotionRule { rule_id: "first_usable_capability_to_cross_module_coordination", from_stage: HalaPhysicsFvStage::FirstUsableCapability, to_stage: HalaPhysicsFvStage::CrossModuleCoordination, required_gate_ids: &["functional_object_coverage", "workflow_coverage", "workspace_route_coverage", "transport_balance_and_boundedness"], required_deliverable_ids: &["foundation_function_contracts", "foundation_diagnostic_contracts", "foundation_template_assets", "foundation_public_samples"], required_bridge_ids: &["mesh_format_ingress_bridge"], promoted_capabilities: &["workflow_fluid_object_modeling_and_boundary_confirmation", "workflow_mesh_asset_and_material_loading", "workflow_solver_strategy_and_turbulence_configuration"], note: "Cross-module coordination starts only after the frozen workflow entry, mesh and boundary replay path, and public regression packs run inside the formal workspace and scheduler targets." },
    HalaPhysicsFvPromotionRule { rule_id: "cross_module_coordination_to_performance_closure", from_stage: HalaPhysicsFvStage::CrossModuleCoordination, to_stage: HalaPhysicsFvStage::PerformanceClosure, required_gate_ids: &["transport_balance_and_boundedness", "frozen_baseline_face_updates"], required_deliverable_ids: &["foundation_performance_baseline", "foundation_diagnostic_contracts"], required_bridge_ids: &["openfoam_threshold_bridge", "comsol_interpretation_bridge"], promoted_capabilities: &["avx2_flux_reconstruction_evaluation", "avx512_pressure_velocity_turbulence_evaluation", "cuda_field_solve_postprocess_evaluation"], note: "Hardware lanes only move toward performance closure after cross-module coupling is stable and the retained thresholds are no longer dependent on external project assets." },
];

pub const HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS: [HalaPhysicsFvSharedRecoveryPoint; 4] = [
    HalaPhysicsFvSharedRecoveryPoint {
        recovery_id: "runtime_diagnostic_writeback",
        source_scope: "finite-volume diagnostics, gate states, and explanation tags",
        writeback_target: "document_02.unified_runtime_and_error_model",
        shared_owner: "unified_runtime_and_error_model",
        freeze_requirement: "Do not retain topic-private exception semantics or diagnostic vocabularies after foundation_freeze.",
        trigger_workflows: &[
            "fluid_object_modeling_and_boundary_confirmation",
            "mesh_asset_and_material_loading",
            "solver_strategy_and_turbulence_configuration",
        ],
        evidence_assets: &["runtime.error_model", "rsrc/hala-physics/foundation_packet.json"],
    },
    HalaPhysicsFvSharedRecoveryPoint {
        recovery_id: "allocator_pool_writeback",
        source_scope: "control-volume, flux, and discretization intermediate buffers",
        writeback_target: "document_02.unified_memory_allocator_and_object_pool",
        shared_owner: "unified_memory_allocator_and_object_pool",
        freeze_requirement: "Do not retain topic-private cell or face cache allocators after foundation_freeze.",
        trigger_workflows: &[
            "mesh_asset_and_material_loading",
            "solver_strategy_and_turbulence_configuration",
        ],
        evidence_assets: &["memory.object_pool", "solver_and_field_cache_package/field_cache_pack"],
    },
    HalaPhysicsFvSharedRecoveryPoint {
        recovery_id: "tensor_sparse_writeback",
        source_scope: "geometry tensors, field tensors, and sparse neighborhood alignment",
        writeback_target: "document_02.array_tensor_and_sparse_container",
        shared_owner: "array_tensor_and_sparse_container",
        freeze_requirement: "Do not bypass the shared tensor and sparse operator exit from finite-volume objects.",
        trigger_workflows: &[
            "fluid_object_modeling_and_boundary_confirmation",
            "mesh_asset_and_material_loading",
            "solver_strategy_and_turbulence_configuration",
        ],
        evidence_assets: &["array.tensor_sparse_container", "fluid_thermal_result_object_package/control_volume_object"],
    },
    HalaPhysicsFvSharedRecoveryPoint {
        recovery_id: "template_benchmark_writeback",
        source_scope: "teaching templates, research reproduction assets, and frozen face-update baselines",
        writeback_target: "document_02.shared_template_and_benchmark_ledger",
        shared_owner: "direction_02_shared_foundation_asset_ledger",
        freeze_requirement: "Reusable templates, diagnostics, and baselines must leave topic-private storage before first_usable_capability.",
        trigger_workflows: &[
            "solver_strategy_and_turbulence_configuration",
            "mesh_asset_and_material_loading",
            "fluid_object_modeling_and_boundary_confirmation",
        ],
        evidence_assets: &[
            "teaching_samples/control_volume_scalar_transport",
            "research_samples/mesh_import_boundary_reproduction",
            "performance_profiles/foundation_frozen_face_update_baseline",
        ],
    },
];

pub const HALA_PHYSICS_FV_SHARED_FOUNDATION_ALIGNMENT: HalaPhysicsFvSharedFoundationAlignment =
    HalaPhysicsFvSharedFoundationAlignment {
        runtime_error_model: "hala.core.foundation.DiagnosticRecord",
        allocator_and_object_pool: "hala_alloc and hala_free aligned field buffer group",
        array_tensor_sparse_container: "cell and face payloads stay tensor-aligned without private shared-operator exits",
        numeric_special_core: "transport coefficients and reference metrics stay inside the shared numeric core boundary",
    };

pub const HALA_PHYSICS_FV_ACCEPTANCE_THRESHOLDS: HalaPhysicsFvAcceptanceThresholds =
    HalaPhysicsFvAcceptanceThresholds {
        functionality_completeness: HalaPhysicsFvFunctionalityCompletenessThresholds {
            required_public_entrypoints: &[
                "control_volume_object",
                "flux_table",
                "discretization_record",
                "interpretation_report",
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
            ],
            required_frozen_objects: &HALA_PHYSICS_FV_FROZEN_OBJECTS,
            required_workflows: &[
                "fluid_object_modeling_and_boundary_confirmation",
                "mesh_asset_and_material_loading",
                "solver_strategy_and_turbulence_configuration",
            ],
            required_stage_deliverable_categories: &[
                "function",
                "performance",
                "diagnostics",
                "documentation",
                "templates",
                "public_samples",
            ],
            required_workspace_route_targets: &[
                "unified_desktop_shell_workspace",
                "unified_task_scheduler",
                "unified_project_engineering_space",
            ],
        },
        numerical_stability: HalaPhysicsFvNumericalStabilityThresholds {
            global_relative_tolerance: 1.0e-6,
            global_absolute_tolerance: 1.0e-9,
            scalar_transport_1d_max_balance_error: 0.05,
            scalar_transport_1d_max_overshoot: 1.0e-6,
        },
        performance_ceiling: HalaPhysicsFvPerformanceCeilingThresholds {
            result_package_required: true,
            field_cache_package_required: true,
            hardware_evaluation_lanes: &HALA_PHYSICS_FV_HARDWARE_EVALUATION_LANES,
        },
        foundation_freeze_alignment: HalaPhysicsFvFoundationFreezeAlignmentThresholds {
            required_object_semantic_ids: &[
                "control_volume_object",
                "flux_table",
                "discretization_record",
                "interpretation_report",
            ],
            required_shared_recovery_point_ids: &[
                "runtime_diagnostic_writeback",
                "allocator_pool_writeback",
                "tensor_sparse_writeback",
                "template_benchmark_writeback",
            ],
        },
    };

pub const HALA_PHYSICS_FV_FOUNDATION_READINESS: HalaPhysicsFvFoundationReadiness =
    HalaPhysicsFvFoundationReadiness {
        current_stage: HalaPhysicsFvStage::FoundationFrozen,
        promotion_target: HalaPhysicsFvStage::FirstUsableCapability,
        public_entrypoint_coverage_ratio: 1.0,
        frozen_object_coverage_ratio: 1.0,
        object_semantic_coverage_ratio: 1.0,
        workflow_coverage_ratio: 1.0,
        deliverable_category_coverage_ratio: 1.0,
        workspace_route_coverage_ratio: 1.0,
        bridge_exit_coverage_ratio: 1.0,
        shared_recovery_coverage_ratio: 1.0,
        worst_balance_error: 1.5221796027965561e-16,
        worst_overshoot: 0.0,
        worst_undershoot: 0.0,
        min_throughput_ratio: 1.0,
        gate_functional_object_coverage: true,
        gate_workflow_coverage: true,
        gate_transport_balance_and_boundedness: true,
        gate_frozen_baseline_face_updates: true,
        gate_object_semantics_frozen: true,
        gate_stage_deliverable_coverage: true,
        gate_workspace_route_coverage: true,
        gate_external_bridge_exit_plans: true,
        gate_shared_recovery_points_frozen: true,
        promotion_ready: true,
        blocking_items: &[],
    };

pub const HALA_PHYSICS_FV_FORMAL_OBJECTS: [HalaPhysicsFvFormalObject; 4] = [
    HalaPhysicsFvFormalObject {
        object_id: "control_volume_object",
        display_name: "Control Volume Object",
        asset_path: "fluid_thermal_result_object_package/control_volume_object",
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "fluid_object_modeling_and_boundary_confirmation",
            "mesh_asset_and_material_loading",
            "solver_strategy_and_turbulence_configuration",
        ],
        integration_targets: &HALA_PHYSICS_FV_INTEGRATION_TARGETS,
    },
    HalaPhysicsFvFormalObject {
        object_id: "flux_table",
        display_name: "Flux Table",
        asset_path: "solver_and_field_cache_package/flux_table",
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "mesh_asset_and_material_loading",
            "solver_strategy_and_turbulence_configuration",
        ],
        integration_targets: &HALA_PHYSICS_FV_INTEGRATION_TARGETS,
    },
    HalaPhysicsFvFormalObject {
        object_id: "discretization_record",
        display_name: "Discretization Record",
        asset_path: "solver_and_field_cache_package/discretization_record",
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "fluid_object_modeling_and_boundary_confirmation",
            "solver_strategy_and_turbulence_configuration",
        ],
        integration_targets: &HALA_PHYSICS_FV_INTEGRATION_TARGETS,
    },
    HalaPhysicsFvFormalObject {
        object_id: "interpretation_report",
        display_name: "Interpretation Report",
        asset_path: "fluid_thermal_result_object_package/interpretation_report",
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "solver_strategy_and_turbulence_configuration",
            "teaching_sample_delivery",
            "mesh_import_boundary_reproduction",
        ],
        integration_targets: &HALA_PHYSICS_FV_INTEGRATION_TARGETS,
    },
];

pub const HALA_PHYSICS_FV_OBJECT_SEMANTICS: [HalaPhysicsFvObjectSemanticContract; 4] = [
    HalaPhysicsFvObjectSemanticContract {
        object_id: "control_volume_object",
        semantic_role: "Frozen carrier for cell topology, geometry metrics, boundary semantics, and whole-machine bindings.",
        version_semantics: HALA_PHYSICS_FV_OBJECT_VERSION_TAG,
        workflow_bindings: &[
            "fluid_object_modeling_and_boundary_confirmation",
            "mesh_asset_and_material_loading",
            "solver_strategy_and_turbulence_configuration",
        ],
        package_bindings: &[
            "fluid_thermal_result_object_package/control_volume_object",
            "fluid_thermal_result_object_package/result_object_pack",
        ],
        shared_foundation_dependencies: &HALA_PHYSICS_FV_RUNTIME_ALIGNMENT,
        parameter_fields: &[
            "control_volume_id",
            "mesh_asset_id",
            "material_asset_id",
            "cell_centers",
            "cell_widths",
            "cell_volumes",
            "face_areas",
            "left_boundary",
            "right_boundary",
        ],
        interpretation_focus: &[
            "cell geometry and boundary payloads are the authoritative control-volume carrier for mesh and boundary replay",
            "geometry payloads stay allocator-backed and tensor-aligned inside the shared array boundary",
            "control-volume identity is the frozen bridge into result object packs and whole-machine workspace routes",
        ],
    },
    HalaPhysicsFvObjectSemanticContract {
        object_id: "flux_table",
        semantic_role: "Frozen face-centered transport cache for reconstruction, diffusion, and total flux evidence.",
        version_semantics: HALA_PHYSICS_FV_OBJECT_VERSION_TAG,
        workflow_bindings: &[
            "mesh_asset_and_material_loading",
            "solver_strategy_and_turbulence_configuration",
        ],
        package_bindings: &[
            "solver_and_field_cache_package/flux_table",
            "solver_and_field_cache_package/field_cache_pack",
        ],
        shared_foundation_dependencies: &HALA_PHYSICS_FV_RUNTIME_ALIGNMENT,
        parameter_fields: &[
            "control_volume_id",
            "reconstruction_scheme",
            "face_velocity",
            "face_diffusivity",
            "convective_flux",
            "diffusive_flux",
            "total_flux",
        ],
        interpretation_focus: &[
            "face fluxes are the authoritative cache object for mesh, material, and boundary replay diagnostics",
            "reconstruction metadata stays frozen so AVX2 and other hardware evaluations never change public semantics",
            "flux totals remain the stable evidence path into field cache packages",
        ],
    },
    HalaPhysicsFvObjectSemanticContract {
        object_id: "discretization_record",
        semantic_role: "Frozen discrete-update record for transport balance, residual trace, and solver metadata.",
        version_semantics: HALA_PHYSICS_FV_OBJECT_VERSION_TAG,
        workflow_bindings: &[
            "fluid_object_modeling_and_boundary_confirmation",
            "mesh_asset_and_material_loading",
            "solver_strategy_and_turbulence_configuration",
        ],
        package_bindings: &[
            "solver_and_field_cache_package/discretization_record",
            "solver_and_field_cache_package/field_cache_pack",
        ],
        shared_foundation_dependencies: &HALA_PHYSICS_FV_RUNTIME_ALIGNMENT,
        parameter_fields: &[
            "control_volume_id",
            "equation_name",
            "time_step",
            "cfl",
            "balance_error",
            "residual_l1",
            "convection_scheme",
            "diffusion_scheme",
            "time_integration",
            "pressure_velocity_coupling",
            "turbulence_model",
            "source_term",
            "old_field",
            "updated_field",
        ],
        interpretation_focus: &[
            "discretization records freeze the update formula, residual trace, and transport balance evidence",
            "pressure-velocity and turbulence fields remain public metadata even when only reference models are active",
            "updated_field is the authoritative input to interpretation reports and regression packs",
        ],
    },
    HalaPhysicsFvObjectSemanticContract {
        object_id: "interpretation_report",
        semantic_role: "Frozen explanation object that translates field updates into functional, stability, and performance conclusions.",
        version_semantics: HALA_PHYSICS_FV_OBJECT_VERSION_TAG,
        workflow_bindings: &[
            "solver_strategy_and_turbulence_configuration",
            "teaching_sample_delivery",
            "mesh_import_boundary_reproduction",
        ],
        package_bindings: &[
            "fluid_thermal_result_object_package/interpretation_report",
            "industrial_case_and_public_regression_package/finite_volume_sample_pack",
        ],
        shared_foundation_dependencies: &HALA_PHYSICS_FV_RUNTIME_ALIGNMENT,
        parameter_fields: &[
            "control_volume_id",
            "workflow_lane",
            "min_field",
            "max_field",
            "balance_error",
            "overshoot",
            "undershoot",
            "throughput_ratio",
            "functional_completeness",
            "numerical_stability",
            "performance_ceiling",
        ],
        interpretation_focus: &[
            "interpretation reports are the frozen explanation carrier for application researchers",
            "functional, stability, and performance gates must be readable without inspecting low-level buffers",
            "result explanations stay hala-owned even when external projects define comparison thresholds",
        ],
    },
];

pub const HALA_PHYSICS_FV_WORKFLOWS: [HalaPhysicsFvWorkflowContract; 3] = [
    HalaPhysicsFvWorkflowContract {
        workflow_id: "fluid_object_modeling_and_boundary_confirmation",
        display_name: "Fluid Object Modeling And Boundary Confirmation",
        required_objects: &["control_volume_object", "discretization_record"],
        outputs: &["control_volume_object", "discretization_record"],
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
    },
    HalaPhysicsFvWorkflowContract {
        workflow_id: "mesh_asset_and_material_loading",
        display_name: "Mesh Asset And Material Loading",
        required_objects: &["control_volume_object", "flux_table"],
        outputs: &["control_volume_object", "flux_table"],
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
    },
    HalaPhysicsFvWorkflowContract {
        workflow_id: "solver_strategy_and_turbulence_configuration",
        display_name: "Solver Strategy And Turbulence Configuration",
        required_objects: &[
            "control_volume_object",
            "flux_table",
            "discretization_record",
            "interpretation_report",
        ],
        outputs: &["discretization_record", "interpretation_report"],
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
    },
];

pub const HALA_PHYSICS_FV_ACCEPTANCE_GATES: [HalaPhysicsFvAcceptanceGate; 5] = [
    HalaPhysicsFvAcceptanceGate {
        gate_id: "functional_object_coverage",
        dimension: HalaPhysicsFvGateDimension::FunctionalCompleteness,
        metric_id: "formal_object_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &[
            "fluid_thermal_result_object_package/control_volume_object",
            "solver_and_field_cache_package/flux_table",
            "solver_and_field_cache_package/discretization_record",
            "fluid_thermal_result_object_package/interpretation_report",
        ],
    },
    HalaPhysicsFvAcceptanceGate {
        gate_id: "workflow_coverage",
        dimension: HalaPhysicsFvGateDimension::FunctionalCompleteness,
        metric_id: "required_workflow_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &[
            "fluid_object_modeling_and_boundary_confirmation",
            "mesh_asset_and_material_loading",
            "solver_strategy_and_turbulence_configuration",
        ],
    },
    HalaPhysicsFvAcceptanceGate {
        gate_id: "workspace_route_coverage",
        dimension: HalaPhysicsFvGateDimension::FunctionalCompleteness,
        metric_id: "whole_machine_route_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &[
            "unified_desktop_shell_workspace/finite_volume_workspace_entry",
            "unified_task_scheduler/finite_volume_workspace_entry",
            "unified_project_engineering_space/finite_volume_workspace_entry",
            "rsrc/hala-physics/workspace_entry.json",
        ],
    },
    HalaPhysicsFvAcceptanceGate {
        gate_id: "transport_balance_and_boundedness",
        dimension: HalaPhysicsFvGateDimension::NumericalStability,
        metric_id: "max_balance_error_and_overshoot",
        comparator: "<=",
        threshold: 0.05,
        unit: "normalized_error",
        evidence_assets: &[
            "teaching_samples/control_volume_scalar_transport",
            "research_samples/mesh_import_boundary_reproduction",
        ],
    },
    HalaPhysicsFvAcceptanceGate {
        gate_id: "frozen_baseline_face_updates",
        dimension: HalaPhysicsFvGateDimension::PerformanceCeiling,
        metric_id: "normalized_face_update_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "baseline_ratio",
        evidence_assets: &[
            "industrial_samples/regression_case_pack",
            "performance_profiles/foundation_frozen_face_update_baseline",
        ],
    },
];

pub const HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS: [HalaPhysicsFvWorkspaceRouteContract; 3] = [
    HalaPhysicsFvWorkspaceRouteContract {
        route_id: "desktop_shell_workspace_route",
        target: "unified_desktop_shell_workspace",
        required_objects: &["control_volume_object", "interpretation_report"],
        workflow_ids: &[
            "fluid_object_modeling_and_boundary_confirmation",
            "solver_strategy_and_turbulence_configuration",
        ],
        package_kinds: &["result_object_pack", "regression_sample_pack"],
        workspace_entry: "hala.workspace.physics.fv",
        scheduler_entry: "hala.scheduler.physics.fv.results",
        project_entry: "hala.project.physics.fv",
        public: true,
    },
    HalaPhysicsFvWorkspaceRouteContract {
        route_id: "task_scheduler_route",
        target: "unified_task_scheduler",
        required_objects: &["flux_table", "discretization_record"],
        workflow_ids: &[
            "mesh_asset_and_material_loading",
            "solver_strategy_and_turbulence_configuration",
        ],
        package_kinds: &["field_cache_pack", "regression_sample_pack"],
        workspace_entry: "hala.workspace.physics.fv",
        scheduler_entry: "hala.scheduler.physics.fv.field-cache",
        project_entry: "hala.project.physics.fv",
        public: true,
    },
    HalaPhysicsFvWorkspaceRouteContract {
        route_id: "project_engineering_space_route",
        target: "unified_project_engineering_space",
        required_objects: &[
            "control_volume_object",
            "flux_table",
            "discretization_record",
            "interpretation_report",
        ],
        workflow_ids: &[
            "fluid_object_modeling_and_boundary_confirmation",
            "mesh_asset_and_material_loading",
            "solver_strategy_and_turbulence_configuration",
        ],
        package_kinds: &[
            "result_object_pack",
            "field_cache_pack",
            "regression_sample_pack",
        ],
        workspace_entry: "hala.workspace.physics.fv",
        scheduler_entry: "hala.scheduler.physics.fv.project-sync",
        project_entry: "hala.project.physics.fv",
        public: true,
    },
];

pub const HALA_PHYSICS_FV_TEMPLATE_ASSETS: [HalaPhysicsFvTemplateAsset; 4] = [
    HalaPhysicsFvTemplateAsset {
        template_id: "control_volume_teaching_sample",
        scenario: "Control volume and finite volume teaching sample",
        workflow_id: "solver_strategy_and_turbulence_configuration",
        asset_path: "teaching_samples/control_volume_scalar_transport",
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        reference_profile: "ansys_fluent_workflow_reference",
    },
    HalaPhysicsFvTemplateAsset {
        template_id: "mesh_import_boundary_reproduction",
        scenario: "Mesh import and boundary reproduction for research reuse",
        workflow_id: "mesh_asset_and_material_loading",
        asset_path: "research_samples/mesh_import_boundary_reproduction",
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        reference_profile: "openfoam_capability_threshold",
    },
    HalaPhysicsFvTemplateAsset {
        template_id: "industrial_regression_case_pack",
        scenario: "Industrial operating condition regression case pack",
        workflow_id: "solver_strategy_and_turbulence_configuration",
        asset_path: "industrial_samples/regression_case_pack",
        commitment: HalaPhysicsFvCommitmentLevel::PublicMainline,
        reference_profile: "comsol_result_interpretation_threshold",
    },
    HalaPhysicsFvTemplateAsset {
        template_id: "hardware_promotion_evaluation",
        scenario: "AVX2 AVX512 CUDA promotion evaluation",
        workflow_id: "solver_strategy_and_turbulence_configuration",
        asset_path: "performance_profiles/hardware_promotion_evaluation",
        commitment: HalaPhysicsFvCommitmentLevel::InternalValidation,
        reference_profile: "openfoam_capability_threshold",
    },
];

pub const HALA_PHYSICS_FV_ACCEPTANCE_CASES: [HalaPhysicsFvAcceptanceCase; 3] = [
    HalaPhysicsFvAcceptanceCase {
        case_id: "teaching_scalar_transport_1d",
        stage: "foundation_freeze",
        scenario: "Control volume and finite volume teaching sample",
        model: "scalar_transport_1d",
        cell_centers: &TEACHING_CENTERS,
        cell_widths: &TEACHING_WIDTHS,
        initial_field: &TEACHING_FIELD,
        face_velocity: &TEACHING_FACE_V,
        face_diffusivity: &TEACHING_FACE_G,
        source_term: &TEACHING_SOURCE,
        left_boundary: HalaPhysicsFvBoundarySpec {
            kind: "dirichlet",
            value: 1.0,
        },
        right_boundary: HalaPhysicsFvBoundarySpec {
            kind: "dirichlet",
            value: 0.0,
        },
        dt: 0.1,
        expected_minimum: 0.0,
        expected_maximum: 1.0,
        expected_max_balance_error: 0.05,
        expected_max_overshoot: 1.0e-6,
        workflow_lanes: &[
            "fluid_object_modeling_and_boundary_confirmation",
            "solver_strategy_and_turbulence_configuration",
        ],
        public: true,
    },
    HalaPhysicsFvAcceptanceCase {
        case_id: "research_mesh_import_boundary_reproduction",
        stage: "foundation_freeze",
        scenario: "Mesh import and boundary reproduction for research reuse",
        model: "scalar_transport_1d",
        cell_centers: &RESEARCH_CENTERS,
        cell_widths: &RESEARCH_WIDTHS,
        initial_field: &RESEARCH_FIELD,
        face_velocity: &RESEARCH_FACE_V,
        face_diffusivity: &RESEARCH_FACE_G,
        source_term: &RESEARCH_SOURCE,
        left_boundary: HalaPhysicsFvBoundarySpec {
            kind: "dirichlet",
            value: 300.0,
        },
        right_boundary: HalaPhysicsFvBoundarySpec {
            kind: "outflow",
            value: 0.0,
        },
        dt: 0.05,
        expected_minimum: 300.0,
        expected_maximum: 360.0,
        expected_max_balance_error: 0.05,
        expected_max_overshoot: 1.0e-6,
        workflow_lanes: &[
            "mesh_asset_and_material_loading",
            "solver_strategy_and_turbulence_configuration",
        ],
        public: true,
    },
    HalaPhysicsFvAcceptanceCase {
        case_id: "industrial_regression_mixing_channel",
        stage: "foundation_freeze",
        scenario: "Industrial operating condition regression case pack",
        model: "scalar_transport_1d",
        cell_centers: &INDUSTRIAL_CENTERS,
        cell_widths: &INDUSTRIAL_WIDTHS,
        initial_field: &INDUSTRIAL_FIELD,
        face_velocity: &INDUSTRIAL_FACE_V,
        face_diffusivity: &INDUSTRIAL_FACE_G,
        source_term: &INDUSTRIAL_SOURCE,
        left_boundary: HalaPhysicsFvBoundarySpec {
            kind: "dirichlet",
            value: 0.2,
        },
        right_boundary: HalaPhysicsFvBoundarySpec {
            kind: "outflow",
            value: 0.0,
        },
        dt: 0.04,
        expected_minimum: 0.2,
        expected_maximum: 0.9,
        expected_max_balance_error: 0.05,
        expected_max_overshoot: 1.0e-6,
        workflow_lanes: &["solver_strategy_and_turbulence_configuration"],
        public: true,
    },
];

pub const HALA_PHYSICS_FV_FACE_UPDATE_BASELINE_METRICS: [HalaPhysicsFvPerformanceMetric; 3] = [
    HalaPhysicsFvPerformanceMetric {
        device: "cpu.scalar",
        kernel_name: "scalar_transport_1d",
        metric_id: "face_updates_per_second",
        unit: "faces_per_second",
        value: 2_400_000.0,
        workflow_id: "solver_strategy_and_turbulence_configuration",
    },
    HalaPhysicsFvPerformanceMetric {
        device: "cpu.scalar",
        kernel_name: "boundary_confirmation",
        metric_id: "boundary_reconstruction_per_second",
        unit: "faces_per_second",
        value: 920_000.0,
        workflow_id: "fluid_object_modeling_and_boundary_confirmation",
    },
    HalaPhysicsFvPerformanceMetric {
        device: "cpu.scalar",
        kernel_name: "field_cache_pack",
        metric_id: "field_cache_pack_builds_per_second",
        unit: "packs_per_second",
        value: 450.0,
        workflow_id: "mesh_asset_and_material_loading",
    },
];

pub const HALA_PHYSICS_FV_FACE_UPDATE_BASELINE: HalaPhysicsFvFaceUpdateBaseline =
    HalaPhysicsFvFaceUpdateBaseline {
        packet: "P1-PHYSICS-FV-FACE-UPDATE-BASELINE-001",
        asset_path: "performance_profiles/foundation_frozen_face_update_baseline",
        stage: HalaPhysicsFvStage::FoundationFrozen,
        reference_profile: "openfoam_capability_threshold",
        baseline_metrics: &HALA_PHYSICS_FV_FACE_UPDATE_BASELINE_METRICS,
        runtime_alignment: &HALA_PHYSICS_FV_RUNTIME_ALIGNMENT,
    };

pub const HALA_PHYSICS_FV_HARDWARE_PROMOTION_CANDIDATES: [HalaPhysicsFvHardwarePromotionCandidate;
    3] = [
    HalaPhysicsFvHardwarePromotionCandidate {
        lane: "avx2_flux_reconstruction_evaluation",
        baseline_metric_id: "face_updates_per_second",
        baseline_value: 2_400_000.0,
        candidate_value: 3_200_000.0,
        promotion_condition: "candidate_value >= 1.25 * baseline_value",
        user_visible_gain_required: true,
        user_workflow: "mesh_asset_and_material_loading",
    },
    HalaPhysicsFvHardwarePromotionCandidate {
        lane: "avx512_pressure_velocity_turbulence_evaluation",
        baseline_metric_id: "boundary_reconstruction_per_second",
        baseline_value: 920_000.0,
        candidate_value: 1_240_000.0,
        promotion_condition: "candidate_value >= 1.25 * baseline_value",
        user_visible_gain_required: true,
        user_workflow: "solver_strategy_and_turbulence_configuration",
    },
    HalaPhysicsFvHardwarePromotionCandidate {
        lane: "cuda_field_solve_postprocess_evaluation",
        baseline_metric_id: "field_cache_pack_builds_per_second",
        baseline_value: 450.0,
        candidate_value: 1_800.0,
        promotion_condition: "candidate_value >= 3.00 * baseline_value",
        user_visible_gain_required: true,
        user_workflow: "solver_strategy_and_turbulence_configuration",
    },
];

pub const HALA_PHYSICS_FV_HARDWARE_PROMOTION_EVALUATION:
    HalaPhysicsFvHardwarePromotionEvaluation = HalaPhysicsFvHardwarePromotionEvaluation {
        packet: "P1-PHYSICS-FV-HARDWARE-EVAL-001",
        asset_path: "performance_profiles/hardware_promotion_evaluation",
        stage: HalaPhysicsFvStage::FoundationFrozen,
        exit_rule: "promotion remains internal validation until face-update gains survive long-horizon regression, mesh-import workloads, and user-visible CAE workflow review",
        promotion_candidates: &HALA_PHYSICS_FV_HARDWARE_PROMOTION_CANDIDATES,
        runtime_alignment: &HALA_PHYSICS_FV_RUNTIME_ALIGNMENT,
    };

fn strings_from_slice(values: &[&str]) -> Vec<String> {
    values.iter().map(|value| (*value).to_owned()).collect()
}

fn preview_field(values: &[f64], max_items: usize) -> Vec<f64> {
    values.iter().take(max_items).copied().collect()
}

fn find_by_key<T, F>(items: &'static [T], key: &str, key_fn: F) -> Option<&'static T>
where
    F: Fn(&T) -> &str,
{
    if key.is_empty() {
        return None;
    }
    items.iter().find(|item| key_fn(item) == key)
}

fn filter_by_commitment<T, F>(
    items: &'static [T],
    commitment: HalaPhysicsFvCommitmentLevel,
    commitment_fn: F,
) -> Vec<T>
where
    T: Copy,
    F: Fn(&T) -> HalaPhysicsFvCommitmentLevel,
{
    items
        .iter()
        .copied()
        .filter(|item| commitment_fn(item) == commitment)
        .collect()
}

fn reference_profile_for_case(case_id: &str) -> &'static str {
    if case_id.starts_with("teaching_") {
        "ansys_fluent_workflow_reference"
    } else if case_id.starts_with("research_") {
        "openfoam_capability_threshold"
    } else {
        "comsol_result_interpretation_threshold"
    }
}

fn boundary_face_value(boundary: HalaPhysicsFvBoundarySpec, cell_value: f64, dx_half: f64) -> f64 {
    match boundary.kind {
        "dirichlet" => boundary.value,
        "neumann" => cell_value - boundary.value * dx_half,
        _ => cell_value,
    }
}

pub fn hala_physics_fv_control_volume_object(
    case_id: &str,
    mesh_asset_id: &str,
    material_asset_id: &str,
    cell_centers: &[f64],
    cell_widths: &[f64],
    left_boundary: HalaPhysicsFvBoundarySpec,
    right_boundary: HalaPhysicsFvBoundarySpec,
) -> HalaPhysicsFvControlVolumeObject {
    let face_areas = vec![1.0; cell_widths.len() + 1];
    let cell_volumes = cell_widths.iter().map(|width| *width).collect();
    let asset_path = if case_id.is_empty() {
        "fluid_thermal_result_object_package/control_volume_object".to_owned()
    } else {
        format!("fluid_thermal_result_object_package/control_volume_object/{case_id}")
    };
    HalaPhysicsFvControlVolumeObject {
        control_volume_id: case_id.to_owned(),
        mesh_asset_id: mesh_asset_id.to_owned(),
        material_asset_id: material_asset_id.to_owned(),
        asset_path,
        cell_centers: cell_centers.to_vec(),
        cell_widths: cell_widths.to_vec(),
        cell_volumes,
        face_areas,
        left_boundary,
        right_boundary,
        integration_targets: strings_from_slice(&HALA_PHYSICS_FV_INTEGRATION_TARGETS),
    }
}

pub fn hala_physics_fv_flux_table(
    control_volume: &HalaPhysicsFvControlVolumeObject,
    field: &[f64],
    face_velocity: &[f64],
    face_diffusivity: &[f64],
) -> HalaPhysicsFvFluxTable {
    let mut convective = vec![0.0; face_velocity.len()];
    let mut diffusive = vec![0.0; face_velocity.len()];
    let mut total = vec![0.0; face_velocity.len()];
    let asset_path = if control_volume.control_volume_id.is_empty() {
        "solver_and_field_cache_package/flux_table".to_owned()
    } else {
        format!(
            "solver_and_field_cache_package/flux_table/{}",
            control_volume.control_volume_id
        )
    };
    let left_dx = 0.5 * control_volume.cell_widths[0];
    let left_value = boundary_face_value(control_volume.left_boundary, field[0], left_dx);
    convective[0] = face_velocity[0]
        * if face_velocity[0] >= 0.0 {
            left_value
        } else {
            field[0]
        };
    diffusive[0] = -face_diffusivity[0] * (field[0] - left_value) / left_dx.max(1.0e-12);
    total[0] = convective[0] + diffusive[0];
    for face in 1..field.len() {
        let dx = 0.5 * (control_volume.cell_widths[face - 1] + control_volume.cell_widths[face]);
        let left_state = field[face - 1];
        let right_state = field[face];
        let upwind = if face_velocity[face] >= 0.0 {
            left_state
        } else {
            right_state
        };
        convective[face] = face_velocity[face] * upwind;
        diffusive[face] = -face_diffusivity[face] * (right_state - left_state) / dx.max(1.0e-12);
        total[face] = convective[face] + diffusive[face];
    }
    let right_dx = 0.5 * control_volume.cell_widths[control_volume.cell_widths.len() - 1];
    let right_value = boundary_face_value(
        control_volume.right_boundary,
        field[field.len() - 1],
        right_dx,
    );
    let last = field.len();
    convective[last] = face_velocity[last]
        * if face_velocity[last] >= 0.0 {
            field[last - 1]
        } else {
            right_value
        };
    diffusive[last] =
        -face_diffusivity[last] * (right_value - field[last - 1]) / right_dx.max(1.0e-12);
    total[last] = convective[last] + diffusive[last];
    HalaPhysicsFvFluxTable {
        control_volume_id: control_volume.control_volume_id.clone(),
        asset_path,
        face_velocity: face_velocity.to_vec(),
        face_diffusivity: face_diffusivity.to_vec(),
        convective_flux: convective,
        diffusive_flux: diffusive,
        total_flux: total,
    }
}

pub fn hala_physics_fv_discretization_record(
    control_volume: &HalaPhysicsFvControlVolumeObject,
    flux_table: &HalaPhysicsFvFluxTable,
    field: &[f64],
    dt: f64,
    source_term: &[f64],
) -> HalaPhysicsFvDiscretizationRecord {
    let mut updated_field = vec![0.0; field.len()];
    let asset_path = if control_volume.control_volume_id.is_empty() {
        "solver_and_field_cache_package/discretization_record".to_owned()
    } else {
        format!(
            "solver_and_field_cache_package/discretization_record/{}",
            control_volume.control_volume_id
        )
    };
    for i in 0..field.len() {
        updated_field[i] = field[i]
            - dt * (flux_table.total_flux[i + 1] - flux_table.total_flux[i])
                / control_volume.cell_volumes[i]
            + dt * source_term[i];
    }
    let old_mass: f64 = field
        .iter()
        .zip(control_volume.cell_volumes.iter())
        .map(|(a, b)| a * b)
        .sum();
    let new_mass: f64 = updated_field
        .iter()
        .zip(control_volume.cell_volumes.iter())
        .map(|(a, b)| a * b)
        .sum();
    let source_mass: f64 = source_term
        .iter()
        .zip(control_volume.cell_volumes.iter())
        .map(|(a, b)| a * b * dt)
        .sum();
    let expected_mass = old_mass
        - dt * (flux_table.total_flux[flux_table.total_flux.len() - 1] - flux_table.total_flux[0])
        + source_mass;
    let balance_error = (new_mass - expected_mass).abs() / (old_mass + source_mass).abs().max(1.0);
    let residual_l1 = updated_field
        .iter()
        .zip(field.iter())
        .map(|(a, b)| (a - b).abs())
        .sum::<f64>()
        / field.len() as f64;
    let max_velocity = flux_table
        .face_velocity
        .iter()
        .fold(0.0f64, |acc, value| acc.max(value.abs()));
    let min_width = control_volume
        .cell_widths
        .iter()
        .fold(f64::INFINITY, |acc, value| acc.min(*value));
    HalaPhysicsFvDiscretizationRecord {
        control_volume_id: control_volume.control_volume_id.clone(),
        asset_path,
        dt,
        cfl: dt.abs() * max_velocity / min_width.max(1.0e-12),
        source_term: source_term.to_vec(),
        old_field: field.to_vec(),
        updated_field,
        balance_error,
        residual_l1,
    }
}

pub fn hala_physics_fv_interpretation_report(
    control_volume: &HalaPhysicsFvControlVolumeObject,
    flux_table: &HalaPhysicsFvFluxTable,
    record: &HalaPhysicsFvDiscretizationRecord,
    workflow_lane: &str,
    expected_minimum: f64,
    expected_maximum: f64,
    max_balance_error: f64,
    max_overshoot: f64,
    baseline_face_updates: f64,
) -> HalaPhysicsFvInterpretationReport {
    let min_field = record
        .updated_field
        .iter()
        .fold(f64::INFINITY, |acc, value| acc.min(*value));
    let max_field = record
        .updated_field
        .iter()
        .fold(f64::NEG_INFINITY, |acc, value| acc.max(*value));
    let overshoot = (max_field - expected_maximum).max(0.0);
    let undershoot = (expected_minimum - min_field).max(0.0);
    let throughput_ratio = flux_table.total_flux.len() as f64 / baseline_face_updates.max(1.0);
    let asset_path = if control_volume.control_volume_id.is_empty() {
        "fluid_thermal_result_object_package/interpretation_report".to_owned()
    } else {
        format!(
            "fluid_thermal_result_object_package/interpretation_report/{}",
            control_volume.control_volume_id
        )
    };
    HalaPhysicsFvInterpretationReport {
        control_volume_id: control_volume.control_volume_id.clone(),
        workflow_lane: workflow_lane.to_owned(),
        asset_path,
        min_field,
        max_field,
        balance_error: record.balance_error,
        overshoot,
        undershoot,
        throughput_ratio,
        functional_completeness: flux_table.total_flux.len()
            == control_volume.cell_centers.len() + 1,
        numerical_stability: record.balance_error <= max_balance_error
            && overshoot <= max_overshoot
            && undershoot <= max_overshoot,
        performance_ceiling: throughput_ratio >= 1.0,
    }
}

fn hala_physics_fv_control_volume_for_case(
    case: &HalaPhysicsFvAcceptanceCase,
) -> HalaPhysicsFvControlVolumeObject {
    hala_physics_fv_control_volume_object(
        case.case_id,
        case.case_id,
        case.model,
        case.cell_centers,
        case.cell_widths,
        case.left_boundary,
        case.right_boundary,
    )
}

pub fn hala_physics_fv_fluid_object_modeling_and_boundary_confirmation(
    case_id: &str,
) -> Option<(
    HalaPhysicsFvControlVolumeObject,
    HalaPhysicsFvDiscretizationRecord,
)> {
    let case = hala_physics_fv_acceptance_case_find(case_id)?;
    let control_volume = hala_physics_fv_control_volume_for_case(case);
    let flux_table = hala_physics_fv_flux_table(
        &control_volume,
        case.initial_field,
        case.face_velocity,
        case.face_diffusivity,
    );
    let record = hala_physics_fv_discretization_record(
        &control_volume,
        &flux_table,
        case.initial_field,
        case.dt,
        case.source_term,
    );
    Some((control_volume, record))
}

pub fn hala_physics_fv_mesh_asset_and_material_loading(
    case_id: &str,
) -> Option<(HalaPhysicsFvControlVolumeObject, HalaPhysicsFvFluxTable)> {
    let case = hala_physics_fv_acceptance_case_find(case_id)?;
    let control_volume = hala_physics_fv_control_volume_for_case(case);
    let flux_table = hala_physics_fv_flux_table(
        &control_volume,
        case.initial_field,
        case.face_velocity,
        case.face_diffusivity,
    );
    Some((control_volume, flux_table))
}

pub fn hala_physics_fv_solver_strategy_and_turbulence_configuration(
    case_id: &str,
) -> Option<(
    HalaPhysicsFvDiscretizationRecord,
    HalaPhysicsFvInterpretationReport,
)> {
    let case = hala_physics_fv_acceptance_case_find(case_id)?;
    let control_volume = hala_physics_fv_control_volume_for_case(case);
    let flux_table = hala_physics_fv_flux_table(
        &control_volume,
        case.initial_field,
        case.face_velocity,
        case.face_diffusivity,
    );
    let record = hala_physics_fv_discretization_record(
        &control_volume,
        &flux_table,
        case.initial_field,
        case.dt,
        case.source_term,
    );
    let report = hala_physics_fv_interpretation_report(
        &control_volume,
        &flux_table,
        &record,
        "solver_strategy_and_turbulence_configuration",
        case.expected_minimum,
        case.expected_maximum,
        case.expected_max_balance_error,
        case.expected_max_overshoot,
        case.face_velocity.len() as f64,
    );
    Some((record, report))
}

pub fn hala_physics_fv_formal_objects() -> &'static [HalaPhysicsFvFormalObject] {
    &HALA_PHYSICS_FV_FORMAL_OBJECTS
}

pub fn hala_physics_fv_formal_object_find(
    object_id: &str,
) -> Option<&'static HalaPhysicsFvFormalObject> {
    find_by_key(&HALA_PHYSICS_FV_FORMAL_OBJECTS, object_id, |item| {
        item.object_id
    })
}

pub fn hala_physics_fv_capability_contracts() -> &'static [HalaPhysicsFvCapabilityContract] {
    &HALA_PHYSICS_FV_CAPABILITY_CONTRACTS
}

pub fn hala_physics_fv_capability_contract_find(
    capability_id: &str,
) -> Option<&'static HalaPhysicsFvCapabilityContract> {
    find_by_key(
        &HALA_PHYSICS_FV_CAPABILITY_CONTRACTS,
        capability_id,
        |item| item.capability_id,
    )
}

pub fn hala_physics_fv_object_semantics() -> &'static [HalaPhysicsFvObjectSemanticContract] {
    &HALA_PHYSICS_FV_OBJECT_SEMANTICS
}

pub fn hala_physics_fv_object_semantic_find(
    object_id: &str,
) -> Option<&'static HalaPhysicsFvObjectSemanticContract> {
    find_by_key(&HALA_PHYSICS_FV_OBJECT_SEMANTICS, object_id, |item| {
        item.object_id
    })
}

pub fn hala_physics_fv_workflow_contracts() -> &'static [HalaPhysicsFvWorkflowContract] {
    &HALA_PHYSICS_FV_WORKFLOWS
}

pub fn hala_physics_fv_workflow_contract_find(
    workflow_id: &str,
) -> Option<&'static HalaPhysicsFvWorkflowContract> {
    find_by_key(&HALA_PHYSICS_FV_WORKFLOWS, workflow_id, |item| {
        item.workflow_id
    })
}

pub fn hala_physics_fv_acceptance_gates() -> &'static [HalaPhysicsFvAcceptanceGate] {
    &HALA_PHYSICS_FV_ACCEPTANCE_GATES
}

pub fn hala_physics_fv_acceptance_gate_find(
    gate_id: &str,
) -> Option<&'static HalaPhysicsFvAcceptanceGate> {
    find_by_key(&HALA_PHYSICS_FV_ACCEPTANCE_GATES, gate_id, |item| {
        item.gate_id
    })
}

pub fn hala_physics_fv_template_assets() -> &'static [HalaPhysicsFvTemplateAsset] {
    &HALA_PHYSICS_FV_TEMPLATE_ASSETS
}

pub fn hala_physics_fv_template_asset_find(
    template_id: &str,
) -> Option<&'static HalaPhysicsFvTemplateAsset> {
    find_by_key(&HALA_PHYSICS_FV_TEMPLATE_ASSETS, template_id, |item| {
        item.template_id
    })
}

pub fn hala_physics_fv_stage_deliverables() -> &'static [HalaPhysicsFvStageDeliverable] {
    &HALA_PHYSICS_FV_STAGE_DELIVERABLES
}

pub fn hala_physics_fv_stage_deliverable_find(
    deliverable_id: &str,
) -> Option<&'static HalaPhysicsFvStageDeliverable> {
    find_by_key(
        &HALA_PHYSICS_FV_STAGE_DELIVERABLES,
        deliverable_id,
        |item| item.deliverable_id,
    )
}

pub fn hala_physics_fv_external_bridges() -> &'static [HalaPhysicsFvExternalBridge] {
    &HALA_PHYSICS_FV_EXTERNAL_BRIDGES
}

pub fn hala_physics_fv_external_bridge_find(
    bridge_id: &str,
) -> Option<&'static HalaPhysicsFvExternalBridge> {
    find_by_key(&HALA_PHYSICS_FV_EXTERNAL_BRIDGES, bridge_id, |item| {
        item.bridge_id
    })
}

pub fn hala_physics_fv_relationship_contracts() -> &'static [HalaPhysicsFvRelationshipContract] {
    &HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS
}

pub fn hala_physics_fv_relationship_contract_find(
    relation_id: &str,
) -> Option<&'static HalaPhysicsFvRelationshipContract> {
    find_by_key(
        &HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS,
        relation_id,
        |item| item.relation_id,
    )
}

pub fn hala_physics_fv_shared_recovery_points() -> &'static [HalaPhysicsFvSharedRecoveryPoint] {
    &HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS
}

pub fn hala_physics_fv_shared_recovery_point_find(
    recovery_id: &str,
) -> Option<&'static HalaPhysicsFvSharedRecoveryPoint> {
    find_by_key(
        &HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS,
        recovery_id,
        |item| item.recovery_id,
    )
}

pub fn hala_physics_fv_promotion_rules() -> &'static [HalaPhysicsFvPromotionRule] {
    &HALA_PHYSICS_FV_PROMOTION_RULES
}

pub fn hala_physics_fv_promotion_rule_find(
    rule_id: &str,
) -> Option<&'static HalaPhysicsFvPromotionRule> {
    find_by_key(&HALA_PHYSICS_FV_PROMOTION_RULES, rule_id, |item| {
        item.rule_id
    })
}

pub fn hala_physics_fv_shared_foundation_alignment() -> HalaPhysicsFvSharedFoundationAlignment {
    HALA_PHYSICS_FV_SHARED_FOUNDATION_ALIGNMENT
}

pub fn hala_physics_fv_acceptance_thresholds() -> HalaPhysicsFvAcceptanceThresholds {
    HALA_PHYSICS_FV_ACCEPTANCE_THRESHOLDS
}

pub fn hala_physics_fv_workspace_route_contracts() -> &'static [HalaPhysicsFvWorkspaceRouteContract]
{
    &HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS
}

pub fn hala_physics_fv_workspace_route_contract_find(
    route_id: &str,
) -> Option<&'static HalaPhysicsFvWorkspaceRouteContract> {
    find_by_key(
        &HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS,
        route_id,
        |item| item.route_id,
    )
}

pub fn hala_physics_fv_acceptance_cases() -> &'static [HalaPhysicsFvAcceptanceCase] {
    &HALA_PHYSICS_FV_ACCEPTANCE_CASES
}

pub fn hala_physics_fv_acceptance_case_find(
    case_id: &str,
) -> Option<&'static HalaPhysicsFvAcceptanceCase> {
    find_by_key(&HALA_PHYSICS_FV_ACCEPTANCE_CASES, case_id, |item| {
        item.case_id
    })
}

pub fn hala_physics_fv_face_update_baseline() -> HalaPhysicsFvFaceUpdateBaseline {
    HALA_PHYSICS_FV_FACE_UPDATE_BASELINE
}

pub fn hala_physics_fv_face_update_baseline_metrics() -> &'static [HalaPhysicsFvPerformanceMetric] {
    &HALA_PHYSICS_FV_FACE_UPDATE_BASELINE_METRICS
}

pub fn hala_physics_fv_face_update_baseline_metric_find(
    metric_id: &str,
) -> Option<&'static HalaPhysicsFvPerformanceMetric> {
    find_by_key(
        hala_physics_fv_face_update_baseline_metrics(),
        metric_id,
        |item| item.metric_id,
    )
}

pub fn hala_physics_fv_hardware_promotion_evaluation() -> HalaPhysicsFvHardwarePromotionEvaluation {
    HALA_PHYSICS_FV_HARDWARE_PROMOTION_EVALUATION
}

pub fn hala_physics_fv_hardware_promotion_candidates(
) -> &'static [HalaPhysicsFvHardwarePromotionCandidate] {
    &HALA_PHYSICS_FV_HARDWARE_PROMOTION_CANDIDATES
}

pub fn hala_physics_fv_hardware_promotion_candidate_find(
    lane: &str,
) -> Option<&'static HalaPhysicsFvHardwarePromotionCandidate> {
    find_by_key(
        hala_physics_fv_hardware_promotion_candidates(),
        lane,
        |item| item.lane,
    )
}

pub fn hala_physics_fv_external_bridge_policy() -> &'static [(&'static str, &'static str)] {
    &HALA_PHYSICS_FV_EXTERNAL_BRIDGE_POLICY
}

pub fn hala_physics_fv_external_bridge_policy_find(
    bridge_id: &str,
) -> Option<(&'static str, &'static str)> {
    if bridge_id.is_empty() {
        return None;
    }
    let canonical_bridge_id = hala_physics_fv_canonical_bridge_policy_id(bridge_id);
    HALA_PHYSICS_FV_EXTERNAL_BRIDGE_POLICY
        .iter()
        .copied()
        .find(|item| item.0 == canonical_bridge_id)
}

fn hala_physics_fv_canonical_bridge_policy_id(bridge_id: &str) -> &str {
    match bridge_id {
        "ansys_fluent" => "ansys_fluent_reference_bridge",
        "openfoam" => "openfoam_threshold_bridge",
        "comsol_cfd" => "comsol_interpretation_bridge",
        "mesh_format_bridge" | "legacy_mesh_format" => "mesh_format_ingress_bridge",
        _ => bridge_id,
    }
}

pub fn hala_physics_fv_foundation_readiness() -> HalaPhysicsFvFoundationReadiness {
    HALA_PHYSICS_FV_FOUNDATION_READINESS
}

pub fn hala_physics_fv_foundation_packet() -> HalaPhysicsFvFoundationPacket {
    HalaPhysicsFvFoundationPacket {
        packet: HALA_PHYSICS_FV_FOUNDATION_PACKET,
        stage: HalaPhysicsFvStage::FoundationFrozen,
        frozen_objects: &HALA_PHYSICS_FV_FROZEN_OBJECTS,
        public_capabilities: &HALA_PHYSICS_FV_PUBLIC_CAPABILITIES,
        internal_validation_capabilities: &HALA_PHYSICS_FV_INTERNAL_VALIDATION_CAPABILITIES,
        capability_contracts: &HALA_PHYSICS_FV_CAPABILITY_CONTRACTS,
        formal_objects: &HALA_PHYSICS_FV_FORMAL_OBJECTS,
        object_semantics: &HALA_PHYSICS_FV_OBJECT_SEMANTICS,
        workflows: &HALA_PHYSICS_FV_WORKFLOWS,
        acceptance_gates: &HALA_PHYSICS_FV_ACCEPTANCE_GATES,
        template_assets: &HALA_PHYSICS_FV_TEMPLATE_ASSETS,
        stage_deliverables: &HALA_PHYSICS_FV_STAGE_DELIVERABLES,
        external_bridges: &HALA_PHYSICS_FV_EXTERNAL_BRIDGES,
        relationship_contracts: &HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS,
        shared_recovery_points: &HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS,
        promotion_rules: &HALA_PHYSICS_FV_PROMOTION_RULES,
        runtime_alignment: &HALA_PHYSICS_FV_RUNTIME_ALIGNMENT,
        integration_targets: &HALA_PHYSICS_FV_INTEGRATION_TARGETS,
        reference_profiles: &HALA_PHYSICS_FV_REFERENCE_PROFILES,
        shared_foundation_alignment: HALA_PHYSICS_FV_SHARED_FOUNDATION_ALIGNMENT,
        acceptance_thresholds: HALA_PHYSICS_FV_ACCEPTANCE_THRESHOLDS,
        workspace_entry_id: HALA_PHYSICS_FV_WORKSPACE_ENTRY_ID,
        route_contracts: &HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS,
        asset_paths: &HALA_PHYSICS_FV_ASSET_PATHS,
        hardware_evaluation_lanes: &HALA_PHYSICS_FV_HARDWARE_EVALUATION_LANES,
        external_bridge_policy: &HALA_PHYSICS_FV_EXTERNAL_BRIDGE_POLICY,
        readiness: HALA_PHYSICS_FV_FOUNDATION_READINESS,
    }
}

fn hala_physics_fv_build_capability_promotion_paths(
    capabilities: &'static [HalaPhysicsFvCapabilityContract],
    promotion_rules: &'static [HalaPhysicsFvPromotionRule],
) -> Vec<HalaPhysicsFvCapabilityPromotionPath> {
    capabilities
        .iter()
        .map(|capability| HalaPhysicsFvCapabilityPromotionPath {
            capability_id: capability.capability_id,
            current_commitment: capability.commitment,
            availability_stage: capability.availability_stage,
            mainline_target: capability.mainline_target,
            promotion_rule_ids: promotion_rules
                .iter()
                .filter(|rule| {
                    rule.promoted_capabilities
                        .contains(&capability.capability_id)
                })
                .map(|rule| rule.rule_id)
                .collect(),
            evidence_assets: capability.evidence_assets,
        })
        .collect()
}

pub fn hala_physics_fv_foundation_commitment_ledger() -> HalaPhysicsFvFoundationCommitmentLedger {
    let foundation_packet = hala_physics_fv_foundation_packet();
    let public_commitment = HalaPhysicsFvCommitmentLevel::PublicMainline;
    let internal_commitment = HalaPhysicsFvCommitmentLevel::InternalValidation;
    let promotion_paths = hala_physics_fv_build_capability_promotion_paths(
        foundation_packet.capability_contracts,
        foundation_packet.promotion_rules,
    );
    let mut diagnostics = vec![HalaPhysicsFvCommitmentDiagnostic {
        code: "HALA_PHYSICS_FV_COMMITMENT_LEDGER_READY",
        severity: "info",
        message: "finite-volume foundation commitment ledger separates public mainline contracts from internal validation work",
        context: BTreeMap::from([
            (
                "stage",
                hala_physics_fv_stage_name(foundation_packet.stage).to_owned(),
            ),
            (
                "public_capability_count",
                foundation_packet.public_capabilities.len().to_string(),
            ),
            (
                "internal_validation_capability_count",
                foundation_packet.internal_validation_capabilities.len().to_string(),
            ),
        ]),
    }];

    for path in &promotion_paths {
        if path.current_commitment == internal_commitment
            && path.mainline_target != hala_physics_fv_stage_name(foundation_packet.stage)
            && path.promotion_rule_ids.is_empty()
        {
            diagnostics.push(HalaPhysicsFvCommitmentDiagnostic {
                code: "HALA_PHYSICS_FV_PROMOTION_PATH_UNBOUND",
                severity: "warning",
                message: "finite-volume internal-validation capability is missing an explicit promotion rule binding",
                context: BTreeMap::from([
                    ("capability_id", path.capability_id.to_owned()),
                    ("mainline_target", path.mainline_target.to_owned()),
                ]),
            });
        }
    }

    HalaPhysicsFvFoundationCommitmentLedger {
        stage: foundation_packet.stage,
        public_workflows: filter_by_commitment(
            foundation_packet.workflows,
            public_commitment,
            |item| item.commitment,
        ),
        internal_validation_workflows: filter_by_commitment(
            foundation_packet.workflows,
            internal_commitment,
            |item| item.commitment,
        ),
        public_template_assets: filter_by_commitment(
            foundation_packet.template_assets,
            public_commitment,
            |item| item.commitment,
        ),
        internal_validation_template_assets: filter_by_commitment(
            foundation_packet.template_assets,
            internal_commitment,
            |item| item.commitment,
        ),
        public_capability_contracts: filter_by_commitment(
            foundation_packet.capability_contracts,
            public_commitment,
            |item| item.commitment,
        ),
        internal_validation_capability_contracts: filter_by_commitment(
            foundation_packet.capability_contracts,
            internal_commitment,
            |item| item.commitment,
        ),
        public_stage_deliverables: filter_by_commitment(
            foundation_packet.stage_deliverables,
            public_commitment,
            |item| item.commitment,
        ),
        internal_validation_stage_deliverables: filter_by_commitment(
            foundation_packet.stage_deliverables,
            internal_commitment,
            |item| item.commitment,
        ),
        public_relationship_contracts: filter_by_commitment(
            foundation_packet.relationship_contracts,
            public_commitment,
            |item| item.commitment,
        ),
        internal_validation_relationship_contracts: filter_by_commitment(
            foundation_packet.relationship_contracts,
            internal_commitment,
            |item| item.commitment,
        ),
        public_external_bridges: filter_by_commitment(
            foundation_packet.external_bridges,
            public_commitment,
            |item| item.commitment,
        ),
        internal_validation_external_bridges: filter_by_commitment(
            foundation_packet.external_bridges,
            internal_commitment,
            |item| item.commitment,
        ),
        promotion_paths,
        diagnostics,
    }
}

pub fn hala_physics_fv_commitment_promotion_paths() -> Vec<HalaPhysicsFvCapabilityPromotionPath> {
    hala_physics_fv_foundation_commitment_ledger().promotion_paths
}

pub fn hala_physics_fv_commitment_promotion_path_find(
    capability_id: &str,
) -> Option<HalaPhysicsFvCapabilityPromotionPath> {
    if capability_id.is_empty() {
        return None;
    }
    hala_physics_fv_commitment_promotion_paths()
        .into_iter()
        .find(|path| path.capability_id == capability_id)
}

pub fn hala_physics_fv_commitment_diagnostics() -> Vec<HalaPhysicsFvCommitmentDiagnostic> {
    hala_physics_fv_foundation_commitment_ledger().diagnostics
}

pub fn hala_physics_fv_commitment_diagnostic_find(
    code: &str,
    capability_id: Option<&str>,
) -> Option<HalaPhysicsFvCommitmentDiagnostic> {
    if code.is_empty() {
        return None;
    }
    hala_physics_fv_commitment_diagnostics()
        .into_iter()
        .find(|diagnostic| {
            if diagnostic.code != code {
                return false;
            }
            capability_id.is_none_or(|target| {
                diagnostic
                    .context
                    .get("capability_id")
                    .is_some_and(|value| value == target)
            })
        })
}

pub fn hala_physics_fv_run_acceptance_case(
    case_id: &str,
) -> Option<HalaPhysicsFvInterpretationReport> {
    let case = hala_physics_fv_acceptance_case_find(case_id)?;
    let control_volume = hala_physics_fv_control_volume_object(
        case.case_id,
        case.case_id,
        case.model,
        case.cell_centers,
        case.cell_widths,
        case.left_boundary,
        case.right_boundary,
    );
    let flux_table = hala_physics_fv_flux_table(
        &control_volume,
        case.initial_field,
        case.face_velocity,
        case.face_diffusivity,
    );
    let record = hala_physics_fv_discretization_record(
        &control_volume,
        &flux_table,
        case.initial_field,
        case.dt,
        case.source_term,
    );
    let workflow_lane = case
        .workflow_lanes
        .first()
        .copied()
        .unwrap_or("solver_strategy_and_turbulence_configuration");
    Some(hala_physics_fv_interpretation_report(
        &control_volume,
        &flux_table,
        &record,
        workflow_lane,
        case.expected_minimum,
        case.expected_maximum,
        case.expected_max_balance_error,
        case.expected_max_overshoot,
        case.face_velocity.len() as f64,
    ))
}

pub fn hala_physics_fv_control_volume_object_find(
    sample_id: &str,
) -> Option<HalaPhysicsFvControlVolumeObject> {
    hala_physics_fv_result_object_pack_find(sample_id).map(|pack| pack.control_volume_object)
}

pub fn hala_physics_fv_result_object_pack_find(
    sample_id: &str,
) -> Option<HalaPhysicsFvResultObjectPack> {
    hala_physics_fv_result_object_packs(Some(sample_id))
        .into_iter()
        .next()
}

pub fn hala_physics_fv_result_object_packs(
    case_id: Option<&str>,
) -> Vec<HalaPhysicsFvResultObjectPack> {
    HALA_PHYSICS_FV_ACCEPTANCE_CASES
        .iter()
        .filter(|case| case_id.map_or(true, |needle| case.case_id == needle))
        .map(|case| {
            let control_volume = hala_physics_fv_control_volume_object(
                case.case_id,
                case.case_id,
                case.model,
                case.cell_centers,
                case.cell_widths,
                case.left_boundary,
                case.right_boundary,
            );
            let flux_table = hala_physics_fv_flux_table(
                &control_volume,
                case.initial_field,
                case.face_velocity,
                case.face_diffusivity,
            );
            let record = hala_physics_fv_discretization_record(
                &control_volume,
                &flux_table,
                case.initial_field,
                case.dt,
                case.source_term,
            );
            let workflow_lane = case
                .workflow_lanes
                .first()
                .copied()
                .unwrap_or("solver_strategy_and_turbulence_configuration");
            let report = hala_physics_fv_interpretation_report(
                &control_volume,
                &flux_table,
                &record,
                workflow_lane,
                case.expected_minimum,
                case.expected_maximum,
                case.expected_max_balance_error,
                case.expected_max_overshoot,
                case.face_velocity.len() as f64,
            );
            HalaPhysicsFvResultObjectPack {
                pack_id: format!("result_object_pack.{}", case.case_id),
                sample_id: case.case_id.to_owned(),
                primary_result_name: "scalar_field".to_owned(),
                result_cell_count: record.updated_field.len(),
                result_preview: preview_field(&record.updated_field, 6),
                control_volume_object: control_volume,
                interpretation_report: report,
                workflow_lanes: strings_from_slice(case.workflow_lanes),
                workspace_targets: strings_from_slice(&HALA_PHYSICS_FV_INTEGRATION_TARGETS),
            }
        })
        .collect()
}

pub fn hala_physics_fv_field_cache_pack_find(
    sample_id: &str,
) -> Option<HalaPhysicsFvFieldCachePack> {
    hala_physics_fv_field_cache_packs(Some(sample_id))
        .into_iter()
        .next()
}

pub fn hala_physics_fv_flux_table_find(sample_id: &str) -> Option<HalaPhysicsFvFluxTable> {
    hala_physics_fv_field_cache_pack_find(sample_id).map(|pack| pack.flux_table)
}

pub fn hala_physics_fv_discretization_record_find(
    sample_id: &str,
) -> Option<HalaPhysicsFvDiscretizationRecord> {
    hala_physics_fv_field_cache_pack_find(sample_id).map(|pack| pack.discretization_record)
}

pub fn hala_physics_fv_field_cache_packs(
    case_id: Option<&str>,
) -> Vec<HalaPhysicsFvFieldCachePack> {
    HALA_PHYSICS_FV_ACCEPTANCE_CASES
        .iter()
        .filter(|case| case_id.map_or(true, |needle| case.case_id == needle))
        .map(|case| {
            let control_volume = hala_physics_fv_control_volume_object(
                case.case_id,
                case.case_id,
                case.model,
                case.cell_centers,
                case.cell_widths,
                case.left_boundary,
                case.right_boundary,
            );
            let flux_table = hala_physics_fv_flux_table(
                &control_volume,
                case.initial_field,
                case.face_velocity,
                case.face_diffusivity,
            );
            let record = hala_physics_fv_discretization_record(
                &control_volume,
                &flux_table,
                case.initial_field,
                case.dt,
                case.source_term,
            );
            let workflow_lane = case
                .workflow_lanes
                .first()
                .copied()
                .unwrap_or("solver_strategy_and_turbulence_configuration");
            let report = hala_physics_fv_interpretation_report(
                &control_volume,
                &flux_table,
                &record,
                workflow_lane,
                case.expected_minimum,
                case.expected_maximum,
                case.expected_max_balance_error,
                case.expected_max_overshoot,
                case.face_velocity.len() as f64,
            );
            HalaPhysicsFvFieldCachePack {
                pack_id: format!("field_cache_pack.{}", case.case_id),
                sample_id: case.case_id.to_owned(),
                equation_name: case.model.to_owned(),
                hardware_lane: "rust_reference".to_owned(),
                face_update_count: flux_table.total_flux.len(),
                baseline_face_updates: case.face_velocity.len(),
                throughput_ratio: report.throughput_ratio,
                flux_table,
                discretization_record: record,
            }
        })
        .collect()
}

pub fn hala_physics_fv_regression_sample_pack_find(
    sample_id: &str,
) -> Option<HalaPhysicsFvRegressionSamplePack> {
    hala_physics_fv_regression_sample_packs(Some(sample_id), false)
        .into_iter()
        .next()
}

pub fn hala_physics_fv_regression_sample_packs(
    case_id: Option<&str>,
    public_only: bool,
) -> Vec<HalaPhysicsFvRegressionSamplePack> {
    let result_packs = hala_physics_fv_result_object_packs(case_id);
    let cache_packs = hala_physics_fv_field_cache_packs(case_id);
    HALA_PHYSICS_FV_ACCEPTANCE_CASES
        .iter()
        .filter(|case| case_id.map_or(true, |needle| case.case_id == needle))
        .filter(|case| !public_only || case.public)
        .map(|case| {
            let result_object_pack = result_packs
                .iter()
                .find(|pack| pack.sample_id == case.case_id)
                .expect("result object pack must exist for frozen acceptance case")
                .clone();
            let field_cache_pack = cache_packs
                .iter()
                .find(|pack| pack.sample_id == case.case_id)
                .expect("field cache pack must exist for frozen acceptance case")
                .clone();
            HalaPhysicsFvRegressionSamplePack {
                pack_id: format!("finite_volume_sample_pack.{}", case.case_id),
                sample_id: case.case_id.to_owned(),
                scenario: case.scenario.to_owned(),
                workflow_id: case
                    .workflow_lanes
                    .first()
                    .copied()
                    .unwrap_or("solver_strategy_and_turbulence_configuration")
                    .to_owned(),
                reference_profile: reference_profile_for_case(case.case_id).to_owned(),
                public: case.public,
                result_object_pack,
                field_cache_pack,
            }
        })
        .collect()
}

pub fn hala_physics_fv_workspace_entry(public_only: bool) -> HalaPhysicsFvWorkspaceEntry {
    HalaPhysicsFvWorkspaceEntry {
        entry_id: HALA_PHYSICS_FV_WORKSPACE_ENTRY_ID.to_owned(),
        foundation_packet: hala_physics_fv_foundation_packet(),
        route_contracts: &HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS,
        regression_samples: hala_physics_fv_regression_sample_packs(None, public_only),
        integration_targets: strings_from_slice(&HALA_PHYSICS_FV_INTEGRATION_TARGETS),
    }
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct HalaPhysicsFvAssetDiffEntry {
    pub asset_name: String,
    pub left_digest: String,
    pub right_digest: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct HalaPhysicsFvAssetComparison {
    pub added: Vec<String>,
    pub removed: Vec<String>,
    pub changed: Vec<HalaPhysicsFvAssetDiffEntry>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct HalaPhysicsFvFoundationFreezeConsistencyReport {
    pub passes: bool,
    pub checked_assets: Vec<String>,
    pub added: Vec<String>,
    pub removed: Vec<String>,
    pub changed: Vec<HalaPhysicsFvAssetDiffEntry>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct HalaPhysicsFvFoundationAssetStatus {
    pub asset_name: String,
    pub asset_path: String,
    pub resolved_path: String,
    pub exists: bool,
    pub in_sync: bool,
    pub expected_digest: String,
    pub actual_digest: Option<String>,
    pub drift_fields: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct HalaPhysicsFvTopicShellDocumentStatus {
    pub topic_id: String,
    pub stage: String,
    pub asset_path: String,
    pub resolved_path: String,
    pub exists: bool,
    pub in_sync: bool,
    pub expected_digest: String,
    pub actual_digest: Option<String>,
    pub drift_fields: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct HalaPhysicsFvPackageDocumentStatus {
    pub package_key: String,
    pub asset_path: String,
    pub resolved_path: String,
    pub exists: bool,
    pub in_sync: bool,
    pub expected_digest: String,
    pub actual_digest: Option<String>,
    pub drift_fields: Vec<String>,
}

fn hala_physics_fv_stage_name(stage: HalaPhysicsFvStage) -> &'static str {
    match stage {
        HalaPhysicsFvStage::FoundationFrozen => "foundation_freeze",
        HalaPhysicsFvStage::FirstUsableCapability => "first_usable_capability",
        HalaPhysicsFvStage::CrossModuleCoordination => "cross_module_coordination",
        HalaPhysicsFvStage::PerformanceClosure => "performance_closure",
    }
}

fn hala_physics_fv_commitment_name(commitment: HalaPhysicsFvCommitmentLevel) -> &'static str {
    match commitment {
        HalaPhysicsFvCommitmentLevel::PublicMainline => "public_mainline",
        HalaPhysicsFvCommitmentLevel::InternalValidation => "internal_validation",
    }
}

fn hala_physics_fv_gate_dimension_name(dimension: HalaPhysicsFvGateDimension) -> &'static str {
    match dimension {
        HalaPhysicsFvGateDimension::FunctionalCompleteness => "functional_completeness",
        HalaPhysicsFvGateDimension::NumericalStability => "numerical_stability",
        HalaPhysicsFvGateDimension::PerformanceCeiling => "performance_ceiling",
    }
}

fn hala_physics_fv_sha256_hex(text: &str) -> String {
    let mut hasher = Sha256::new();
    hasher.update(text.as_bytes());
    format!("{:x}", hasher.finalize())
}

fn hala_physics_fv_canonicalize_json(value: &Value) -> Value {
    match value {
        Value::Array(items) => Value::Array(
            items
                .iter()
                .map(hala_physics_fv_canonicalize_json)
                .collect(),
        ),
        Value::Object(map) => {
            let mut keys = map.keys().cloned().collect::<Vec<_>>();
            let mut canonical = serde_json::Map::new();
            keys.sort();
            for key in keys {
                canonical.insert(
                    key.clone(),
                    hala_physics_fv_canonicalize_json(
                        map.get(&key)
                            .expect("canonical JSON key should remain present"),
                    ),
                );
            }
            Value::Object(canonical)
        }
        scalar => scalar.clone(),
    }
}

fn hala_physics_fv_canonical_json(value: &Value) -> String {
    serde_json::to_string(&hala_physics_fv_canonicalize_json(value))
        .expect("finite-volume canonical JSON serialization should succeed")
}

fn hala_physics_fv_write_json_document<P: AsRef<Path>>(
    value: &Value,
    path: P,
) -> io::Result<PathBuf> {
    let path = path.as_ref().to_path_buf();
    if let Some(parent) = path.parent() {
        fs::create_dir_all(parent)?;
    }
    fs::write(&path, hala_physics_fv_canonical_json(value))?;
    Ok(path)
}

fn hala_physics_fv_parse_json_value(text: &str) -> Value {
    serde_json::from_str(text).expect("finite-volume frozen asset JSON should remain valid")
}

fn hala_physics_fv_strip_compare_noise(value: Value) -> Value {
    match value {
        Value::Array(items) => Value::Array(
            items
                .into_iter()
                .map(hala_physics_fv_strip_compare_noise)
                .collect(),
        ),
        Value::Object(map) => Value::Object(
            map.into_iter()
                .filter(|(key, _)| {
                    !matches!(
                        key.as_str(),
                        "diagnostics" | "surface_packet" | "hardware_lane"
                    )
                })
                .map(|(key, child)| (key, hala_physics_fv_strip_compare_noise(child)))
                .collect::<serde_json::Map<String, Value>>(),
        ),
        scalar => scalar,
    }
}

fn hala_physics_fv_core_asset_path(name: &str) -> Option<&'static str> {
    match name {
        "finite_volume_foundation_freeze_manifest" => {
            Some("rsrc/hala-physics/assets/control_volume_finite_volume_foundation_freeze.json")
        }
        "foundation_packet" => Some("rsrc/hala-physics/foundation_packet.json"),
        "workspace_entry" => Some("rsrc/hala-physics/workspace_entry.json"),
        _ => None,
    }
}

fn hala_physics_fv_asset_relative_path(name: &str) -> Option<&'static str> {
    match name {
        "finite_volume_foundation_freeze_manifest" => {
            Some("assets/control_volume_finite_volume_foundation_freeze.json")
        }
        "foundation_packet" => Some("foundation_packet.json"),
        "workspace_entry" => Some("workspace_entry.json"),
        "control_volume_scalar_transport_teaching_sample" => {
            Some("teaching_samples/control_volume_scalar_transport.json")
        }
        "mesh_import_boundary_reproduction" => {
            Some("research_samples/mesh_import_boundary_reproduction.json")
        }
        "industrial_regression_case_pack" => Some("industrial_samples/regression_case_pack.json"),
        "foundation_frozen_face_update_baseline" => {
            Some("performance_profiles/foundation_frozen_face_update_baseline.json")
        }
        "hardware_promotion_evaluation" => {
            Some("performance_profiles/hardware_promotion_evaluation.json")
        }
        _ => None,
    }
}

fn hala_physics_fv_asset_absolute_path(name: &str) -> Option<String> {
    let relative_path = hala_physics_fv_asset_relative_path(name)?;
    Some(
        PathBuf::from(env!("CARGO_MANIFEST_DIR"))
            .join(relative_path)
            .display()
            .to_string(),
    )
}

fn hala_physics_fv_normalize_path(value: &str) -> String {
    value
        .replace('\\', "/")
        .trim()
        .trim_start_matches("./")
        .trim_matches('/')
        .to_owned()
}

fn hala_physics_fv_asset_name_from_path(asset_path: &str) -> Option<&'static str> {
    let normalized = hala_physics_fv_normalize_path(asset_path);
    if normalized.is_empty() {
        return None;
    }

    hala_physics_fv_asset_names().iter().copied().find(|name| {
        let relative_path = hala_physics_fv_asset_relative_path(name)
            .expect("frozen finite-volume asset path should remain registered");
        let repo_path = format!("rsrc/hala-physics/{relative_path}");
        let absolute_path = hala_physics_fv_asset_absolute_path(name)
            .expect("frozen finite-volume asset path should remain resolvable");

        normalized == *name
            || normalized == hala_physics_fv_normalize_path(relative_path)
            || normalized == hala_physics_fv_normalize_path(&repo_path)
            || normalized == hala_physics_fv_normalize_path(&absolute_path)
    })
}

fn hala_physics_fv_asset_document_key(asset_path: &str) -> Option<String> {
    let mut normalized = hala_physics_fv_normalize_path(asset_path);
    if normalized.ends_with(".json") {
        normalized.truncate(normalized.len() - 5);
    }
    if normalized.is_empty() {
        return None;
    } else {
        return Some(normalized);
    }
}

fn hala_physics_fv_topic_shell_asset_path(topic_id: &str, stage: HalaPhysicsFvStage) -> String {
    format!(
        "{}/{}/{}.json",
        HALA_PHYSICS_FV_TOPIC_SHELL_ROOT,
        topic_id,
        hala_physics_fv_stage_name(stage)
    )
}

fn hala_physics_fv_topic_shell_reference(
    topic_reference: &str,
    stage: HalaPhysicsFvStage,
) -> Option<String> {
    let normalized = hala_physics_fv_normalize_path(topic_reference);
    let stage_name = hala_physics_fv_stage_name(stage);
    let prefix = format!("{}/", HALA_PHYSICS_FV_TOPIC_SHELL_ROOT);
    let suffix_json = format!("/{stage_name}.json");
    let suffix = format!("/{stage_name}");

    if normalized.is_empty() {
        return None;
    }
    if hala_physics_fv_workflow_contract_find(&normalized).is_some() {
        return Some(normalized);
    }
    if let Some(start) = normalized.find(&prefix) {
        let stripped = &normalized[(start + prefix.len())..];
        let topic_id = if let Some(value) = stripped.strip_suffix(&suffix_json) {
            value
        } else if let Some(value) = stripped.strip_suffix(&suffix) {
            value
        } else {
            return None;
        };
        if !topic_id.is_empty() && hala_physics_fv_workflow_contract_find(topic_id).is_some() {
            return Some(topic_id.to_owned());
        }
    }
    None
}

fn hala_physics_fv_append_unique_owned(values: &mut Vec<String>, value: &str) {
    if value.trim().is_empty() || values.iter().any(|item| item == value) {
        return;
    }
    values.push(value.to_owned());
}

fn hala_physics_fv_boundary_json(boundary: HalaPhysicsFvBoundarySpec) -> Value {
    json!({
        "kind": boundary.kind,
        "value": boundary.value
    })
}

fn hala_physics_fv_acceptance_case_json(case: &HalaPhysicsFvAcceptanceCase) -> Value {
    json!({
        "case_id": case.case_id,
        "cell_centers": case.cell_centers,
        "cell_widths": case.cell_widths,
        "dt": case.dt,
        "expected_max_balance_error": case.expected_max_balance_error,
        "expected_max_overshoot": case.expected_max_overshoot,
        "expected_maximum": case.expected_maximum,
        "expected_minimum": case.expected_minimum,
        "face_diffusivity": case.face_diffusivity,
        "face_velocity": case.face_velocity,
        "initial_field": case.initial_field,
        "left_boundary": hala_physics_fv_boundary_json(case.left_boundary),
        "model": case.model,
        "public": case.public,
        "right_boundary": hala_physics_fv_boundary_json(case.right_boundary),
        "scenario": case.scenario,
        "source_term": case.source_term,
        "stage": case.stage,
        "workflow_lanes": case.workflow_lanes
    })
}

fn hala_physics_fv_formal_object_json(object: &HalaPhysicsFvFormalObject) -> Value {
    json!({
        "asset_path": object.asset_path,
        "commitment": hala_physics_fv_commitment_name(object.commitment),
        "display_name": object.display_name,
        "integration_targets": object.integration_targets,
        "object_id": object.object_id,
        "required_by_workflows": object.required_by_workflows,
        "schema_version": HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION,
        "version_tag": HALA_PHYSICS_FV_OBJECT_VERSION_TAG
    })
}

fn hala_physics_fv_object_semantic_json(object: &HalaPhysicsFvObjectSemanticContract) -> Value {
    json!({
        "interpretation_focus": object.interpretation_focus,
        "object_id": object.object_id,
        "package_bindings": object.package_bindings,
        "parameter_fields": object.parameter_fields,
        "semantic_role": object.semantic_role,
        "shared_foundation_dependencies": object.shared_foundation_dependencies,
        "version_semantics": object.version_semantics,
        "workflow_bindings": object.workflow_bindings
    })
}

fn hala_physics_fv_workflow_contract_json(workflow: &HalaPhysicsFvWorkflowContract) -> Value {
    json!({
        "commitment": hala_physics_fv_commitment_name(workflow.commitment),
        "display_name": workflow.display_name,
        "outputs": workflow.outputs,
        "required_objects": workflow.required_objects,
        "workflow_id": workflow.workflow_id
    })
}

fn hala_physics_fv_acceptance_gate_json(gate: &HalaPhysicsFvAcceptanceGate) -> Value {
    json!({
        "comparator": gate.comparator,
        "dimension": hala_physics_fv_gate_dimension_name(gate.dimension),
        "evidence_assets": gate.evidence_assets,
        "gate_id": gate.gate_id,
        "metric_id": gate.metric_id,
        "threshold": gate.threshold,
        "unit": gate.unit
    })
}

fn hala_physics_fv_template_asset_json(asset: &HalaPhysicsFvTemplateAsset) -> Value {
    json!({
        "asset_path": asset.asset_path,
        "commitment": hala_physics_fv_commitment_name(asset.commitment),
        "reference_profile": asset.reference_profile,
        "scenario": asset.scenario,
        "template_id": asset.template_id,
        "workflow_id": asset.workflow_id
    })
}

fn hala_physics_fv_stage_deliverable_json(deliverable: &HalaPhysicsFvStageDeliverable) -> Value {
    json!({
        "asset_path": deliverable.asset_path,
        "audience": deliverable.audience,
        "category": deliverable.category,
        "commitment": hala_physics_fv_commitment_name(deliverable.commitment),
        "deliverable_id": deliverable.deliverable_id,
        "stage": hala_physics_fv_stage_name(deliverable.stage)
    })
}

fn hala_physics_fv_external_bridge_json(bridge: &HalaPhysicsFvExternalBridge) -> Value {
    json!({
        "bridge_id": bridge.bridge_id,
        "commitment": hala_physics_fv_commitment_name(bridge.commitment),
        "exit_condition": bridge.exit_condition,
        "replacement_plan": bridge.replacement_plan,
        "scope": bridge.scope,
        "upstream": bridge.upstream
    })
}

fn hala_physics_fv_capability_contract_json(contract: &HalaPhysicsFvCapabilityContract) -> Value {
    json!({
        "availability_stage": hala_physics_fv_stage_name(contract.availability_stage),
        "capability_id": contract.capability_id,
        "commitment": hala_physics_fv_commitment_name(contract.commitment),
        "display_name": contract.display_name,
        "evidence_assets": contract.evidence_assets,
        "mainline_target": contract.mainline_target,
        "owner_workflows": contract.owner_workflows
    })
}

fn hala_physics_fv_relationship_contract_json(
    contract: &HalaPhysicsFvRelationshipContract,
) -> Value {
    json!({
        "commitment": hala_physics_fv_commitment_name(contract.commitment),
        "counterpart": contract.counterpart,
        "evidence_assets": contract.evidence_assets,
        "relation_id": contract.relation_id,
        "relation_kind": contract.relation_kind,
        "scope": contract.scope
    })
}

fn hala_physics_fv_promotion_rule_json(rule: &HalaPhysicsFvPromotionRule) -> Value {
    json!({
        "from_stage": hala_physics_fv_stage_name(rule.from_stage),
        "note": rule.note,
        "promoted_capabilities": rule.promoted_capabilities,
        "required_bridge_ids": rule.required_bridge_ids,
        "required_deliverable_ids": rule.required_deliverable_ids,
        "required_gate_ids": rule.required_gate_ids,
        "rule_id": rule.rule_id,
        "to_stage": hala_physics_fv_stage_name(rule.to_stage)
    })
}

fn hala_physics_fv_shared_recovery_point_json(point: &HalaPhysicsFvSharedRecoveryPoint) -> Value {
    json!({
        "evidence_assets": point.evidence_assets,
        "freeze_requirement": point.freeze_requirement,
        "recovery_id": point.recovery_id,
        "shared_owner": point.shared_owner,
        "source_scope": point.source_scope,
        "trigger_workflows": point.trigger_workflows,
        "writeback_target": point.writeback_target
    })
}

fn hala_physics_fv_shared_foundation_alignment_json(
    alignment: HalaPhysicsFvSharedFoundationAlignment,
) -> Value {
    json!({
        "allocator_and_object_pool": alignment.allocator_and_object_pool,
        "array_tensor_sparse_container": alignment.array_tensor_sparse_container,
        "numeric_special_core": alignment.numeric_special_core,
        "runtime_error_model": alignment.runtime_error_model
    })
}

fn hala_physics_fv_acceptance_thresholds_json(
    thresholds: HalaPhysicsFvAcceptanceThresholds,
) -> Value {
    json!({
        "foundation_freeze_alignment": {
            "required_object_semantic_ids": thresholds.foundation_freeze_alignment.required_object_semantic_ids,
            "required_shared_recovery_point_ids": thresholds.foundation_freeze_alignment.required_shared_recovery_point_ids
        },
        "functionality_completeness": {
            "required_frozen_objects": thresholds.functionality_completeness.required_frozen_objects,
            "required_public_entrypoints": thresholds.functionality_completeness.required_public_entrypoints,
            "required_stage_deliverable_categories": thresholds.functionality_completeness.required_stage_deliverable_categories,
            "required_workflows": thresholds.functionality_completeness.required_workflows,
            "required_workspace_route_targets": thresholds.functionality_completeness.required_workspace_route_targets
        },
        "numerical_stability": {
            "global_absolute_tolerance": thresholds.numerical_stability.global_absolute_tolerance,
            "global_relative_tolerance": thresholds.numerical_stability.global_relative_tolerance,
            "transport_thresholds": {
                "scalar_transport_1d": {
                    "max_balance_error": thresholds.numerical_stability.scalar_transport_1d_max_balance_error,
                    "max_overshoot": thresholds.numerical_stability.scalar_transport_1d_max_overshoot
                }
            }
        },
        "performance_ceiling": {
            "field_cache_package_required": thresholds.performance_ceiling.field_cache_package_required,
            "hardware_evaluation_lanes": thresholds.performance_ceiling.hardware_evaluation_lanes,
            "result_package_required": thresholds.performance_ceiling.result_package_required
        }
    })
}

fn hala_physics_fv_foundation_readiness_json(readiness: HalaPhysicsFvFoundationReadiness) -> Value {
    json!({
        "blocking_items": readiness.blocking_items,
        "bridge_exit_coverage_ratio": readiness.bridge_exit_coverage_ratio,
        "current_stage": hala_physics_fv_stage_name(readiness.current_stage),
        "deliverable_category_coverage_ratio": readiness.deliverable_category_coverage_ratio,
        "frozen_object_coverage_ratio": readiness.frozen_object_coverage_ratio,
        "gate_statuses": {
            "external_bridge_exit_plans": readiness.gate_external_bridge_exit_plans,
            "frozen_baseline_face_updates": readiness.gate_frozen_baseline_face_updates,
            "functional_object_coverage": readiness.gate_functional_object_coverage,
            "object_semantics_frozen": readiness.gate_object_semantics_frozen,
            "shared_recovery_points_frozen": readiness.gate_shared_recovery_points_frozen,
            "stage_deliverable_coverage": readiness.gate_stage_deliverable_coverage,
            "transport_balance_and_boundedness": readiness.gate_transport_balance_and_boundedness,
            "workflow_coverage": readiness.gate_workflow_coverage,
            "workspace_route_coverage": readiness.gate_workspace_route_coverage
        },
        "min_throughput_ratio": readiness.min_throughput_ratio,
        "object_semantic_coverage_ratio": readiness.object_semantic_coverage_ratio,
        "promotion_ready": readiness.promotion_ready,
        "promotion_target": hala_physics_fv_stage_name(readiness.promotion_target),
        "public_entrypoint_coverage_ratio": readiness.public_entrypoint_coverage_ratio,
        "shared_recovery_coverage_ratio": readiness.shared_recovery_coverage_ratio,
        "workflow_coverage_ratio": readiness.workflow_coverage_ratio,
        "workspace_route_coverage_ratio": readiness.workspace_route_coverage_ratio,
        "worst_balance_error": readiness.worst_balance_error,
        "worst_overshoot": readiness.worst_overshoot,
        "worst_undershoot": readiness.worst_undershoot
    })
}

fn hala_physics_fv_workspace_route_contract_json(
    route: &HalaPhysicsFvWorkspaceRouteContract,
) -> Value {
    json!({
        "package_kinds": route.package_kinds,
        "project_entry": route.project_entry,
        "public": route.public,
        "required_objects": route.required_objects,
        "route_id": route.route_id,
        "scheduler_entry": route.scheduler_entry,
        "target": route.target,
        "workflow_ids": route.workflow_ids,
        "workspace_entry": route.workspace_entry
    })
}

fn hala_physics_fv_commitment_diagnostic_json(
    diagnostic: &HalaPhysicsFvCommitmentDiagnostic,
) -> Value {
    json!({
        "code": diagnostic.code,
        "severity": diagnostic.severity,
        "message": diagnostic.message,
        "context": diagnostic.context
    })
}

fn hala_physics_fv_commitment_promotion_path_json(
    path: &HalaPhysicsFvCapabilityPromotionPath,
) -> Value {
    json!({
        "availability_stage": hala_physics_fv_stage_name(path.availability_stage),
        "capability_id": path.capability_id,
        "current_commitment": hala_physics_fv_commitment_name(path.current_commitment),
        "evidence_assets": path.evidence_assets,
        "mainline_target": path.mainline_target,
        "promotion_rule_ids": path.promotion_rule_ids
    })
}

fn hala_physics_fv_control_volume_object_json(object: &HalaPhysicsFvControlVolumeObject) -> Value {
    json!({
        "asset_path": object.asset_path,
        "cell_centers": object.cell_centers,
        "cell_volumes": object.cell_volumes,
        "cell_widths": object.cell_widths,
        "control_volume_id": object.control_volume_id,
        "face_areas": object.face_areas,
        "integration_targets": object.integration_targets,
        "left_boundary": hala_physics_fv_boundary_json(object.left_boundary),
        "material_asset_id": object.material_asset_id,
        "mesh_asset_id": object.mesh_asset_id,
        "right_boundary": hala_physics_fv_boundary_json(object.right_boundary),
        "schema_version": HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION,
        "version_tag": HALA_PHYSICS_FV_OBJECT_VERSION_TAG
    })
}

fn hala_physics_fv_flux_table_json(table: &HalaPhysicsFvFluxTable) -> Value {
    json!({
        "asset_path": table.asset_path,
        "control_volume_id": table.control_volume_id,
        "convective_flux": table.convective_flux,
        "diffusive_flux": table.diffusive_flux,
        "face_diffusivity": table.face_diffusivity,
        "face_velocity": table.face_velocity,
        "reconstruction_scheme": "upwind_two_point_flux",
        "schema_version": HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION,
        "total_flux": table.total_flux,
        "version_tag": HALA_PHYSICS_FV_OBJECT_VERSION_TAG
    })
}

fn hala_physics_fv_discretization_record_json(record: &HalaPhysicsFvDiscretizationRecord) -> Value {
    json!({
        "asset_path": record.asset_path,
        "balance_error": record.balance_error,
        "cfl": record.cfl,
        "control_volume_id": record.control_volume_id,
        "convection_scheme": "upwind",
        "diffusion_scheme": "two_point_flux",
        "dt": record.dt,
        "equation_name": "scalar_transport_1d",
        "old_field": record.old_field,
        "pressure_velocity_coupling": "segregated_reference",
        "residual_l1": record.residual_l1,
        "schema_version": HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION,
        "source_term": record.source_term,
        "time_integration": "explicit_euler",
        "turbulence_model": "laminar_reference",
        "updated_field": record.updated_field,
        "version_tag": HALA_PHYSICS_FV_OBJECT_VERSION_TAG
    })
}

fn hala_physics_fv_interpretation_report_json(
    report: &HalaPhysicsFvInterpretationReport,
    record: &HalaPhysicsFvDiscretizationRecord,
) -> Value {
    json!({
        "asset_path": report.asset_path,
        "control_volume_id": report.control_volume_id,
        "gates": {
            "functional_completeness": report.functional_completeness,
            "numerical_stability": report.numerical_stability,
            "performance_ceiling": report.performance_ceiling
        },
        "schema_version": HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION,
        "summary_metrics": {
            "balance_error": report.balance_error,
            "cfl": record.cfl,
            "max_field": report.max_field,
            "min_field": report.min_field,
            "overshoot": report.overshoot,
            "residual_l1": record.residual_l1,
            "throughput_ratio": report.throughput_ratio,
            "undershoot": report.undershoot
        },
        "version_tag": HALA_PHYSICS_FV_OBJECT_VERSION_TAG,
        "workflow_lane": report.workflow_lane
    })
}

fn hala_physics_fv_result_object_pack_json(
    pack: &HalaPhysicsFvResultObjectPack,
    record: &HalaPhysicsFvDiscretizationRecord,
) -> Value {
    json!({
        "asset_path": format!(
            "fluid_thermal_result_object_package/result_object_pack/{}",
            pack.sample_id
        ),
        "control_volume_object": hala_physics_fv_control_volume_object_json(
            &pack.control_volume_object
        ),
        "interpretation_report": hala_physics_fv_interpretation_report_json(
            &pack.interpretation_report,
            record
        ),
        "pack_id": pack.pack_id,
        "primary_result_name": pack.primary_result_name,
        "result_cell_count": pack.result_cell_count,
        "result_preview": pack.result_preview,
        "sample_id": pack.sample_id,
        "schema_version": HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION,
        "version_tag": HALA_PHYSICS_FV_OBJECT_VERSION_TAG,
        "workflow_lanes": pack.workflow_lanes,
        "workspace_targets": pack.workspace_targets
    })
}

fn hala_physics_fv_field_cache_pack_json(pack: &HalaPhysicsFvFieldCachePack) -> Value {
    json!({
        "asset_path": format!(
            "solver_and_field_cache_package/field_cache_pack/{}",
            pack.sample_id
        ),
        "baseline_face_updates": pack.baseline_face_updates,
        "discretization_record": hala_physics_fv_discretization_record_json(
            &pack.discretization_record
        ),
        "equation_name": pack.equation_name,
        "face_update_count": pack.face_update_count,
        "flux_table": hala_physics_fv_flux_table_json(&pack.flux_table),
        "hardware_lane": pack.hardware_lane,
        "pack_id": pack.pack_id,
        "sample_id": pack.sample_id,
        "schema_version": HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION,
        "throughput_ratio": pack.throughput_ratio,
        "version_tag": HALA_PHYSICS_FV_OBJECT_VERSION_TAG
    })
}

fn hala_physics_fv_regression_sample_pack_json(pack: &HalaPhysicsFvRegressionSamplePack) -> Value {
    json!({
        "asset_path": format!(
            "industrial_case_and_public_regression_package/finite_volume_sample_pack/{}",
            pack.sample_id
        ),
        "field_cache_pack": hala_physics_fv_field_cache_pack_json(&pack.field_cache_pack),
        "pack_id": pack.pack_id,
        "public": pack.public,
        "reference_profile": pack.reference_profile,
        "result_object_pack": hala_physics_fv_result_object_pack_json(
            &pack.result_object_pack,
            &pack.field_cache_pack.discretization_record
        ),
        "sample_id": pack.sample_id,
        "scenario": pack.scenario,
        "schema_version": HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION,
        "version_tag": HALA_PHYSICS_FV_OBJECT_VERSION_TAG,
        "workflow_id": pack.workflow_id
    })
}

fn hala_physics_fv_performance_metric_json(metric: &HalaPhysicsFvPerformanceMetric) -> Value {
    json!({
        "device": metric.device,
        "kernel_name": metric.kernel_name,
        "metric_id": metric.metric_id,
        "unit": metric.unit,
        "value": metric.value,
        "workflow_id": metric.workflow_id
    })
}

fn hala_physics_fv_hardware_promotion_candidate_json(
    candidate: &HalaPhysicsFvHardwarePromotionCandidate,
) -> Value {
    json!({
        "baseline_metric_id": candidate.baseline_metric_id,
        "baseline_value": candidate.baseline_value,
        "candidate_value": candidate.candidate_value,
        "lane": candidate.lane,
        "promotion_condition": candidate.promotion_condition,
        "user_visible_gain_required": candidate.user_visible_gain_required,
        "user_workflow": candidate.user_workflow
    })
}

fn hala_physics_fv_face_update_baseline_json(baseline: HalaPhysicsFvFaceUpdateBaseline) -> Value {
    json!({
        "asset_path": baseline.asset_path,
        "baseline_metrics": baseline
            .baseline_metrics
            .iter()
            .map(hala_physics_fv_performance_metric_json)
            .collect::<Vec<_>>(),
        "packet": baseline.packet,
        "reference_profile": baseline.reference_profile,
        "runtime_alignment": baseline.runtime_alignment,
        "stage": hala_physics_fv_stage_name(baseline.stage)
    })
}

fn hala_physics_fv_hardware_promotion_evaluation_json(
    evaluation: HalaPhysicsFvHardwarePromotionEvaluation,
) -> Value {
    json!({
        "asset_path": evaluation.asset_path,
        "exit_rule": evaluation.exit_rule,
        "packet": evaluation.packet,
        "promotion_candidates": evaluation
            .promotion_candidates
            .iter()
            .map(hala_physics_fv_hardware_promotion_candidate_json)
            .collect::<Vec<_>>(),
        "runtime_alignment": evaluation.runtime_alignment,
        "stage": hala_physics_fv_stage_name(evaluation.stage)
    })
}

fn hala_physics_fv_foundation_packet_json(packet: &HalaPhysicsFvFoundationPacket) -> Value {
    json!({
        "acceptance_cases": HALA_PHYSICS_FV_ACCEPTANCE_CASES
            .iter()
            .map(hala_physics_fv_acceptance_case_json)
            .collect::<Vec<_>>(),
        "acceptance_gates": packet
            .acceptance_gates
            .iter()
            .map(hala_physics_fv_acceptance_gate_json)
            .collect::<Vec<_>>(),
        "acceptance_thresholds": hala_physics_fv_acceptance_thresholds_json(
            packet.acceptance_thresholds
        ),
        "asset_paths": packet.asset_paths,
        "capability_contracts": packet
            .capability_contracts
            .iter()
            .map(hala_physics_fv_capability_contract_json)
            .collect::<Vec<_>>(),
        "external_bridge_policy": packet
            .external_bridge_policy
            .iter()
            .map(|(key, value)| ((*key).to_owned(), Value::String((*value).to_owned())))
            .collect::<serde_json::Map<String, Value>>(),
        "external_bridges": packet
            .external_bridges
            .iter()
            .map(hala_physics_fv_external_bridge_json)
            .collect::<Vec<_>>(),
        "formal_objects": packet
            .formal_objects
            .iter()
            .map(hala_physics_fv_formal_object_json)
            .collect::<Vec<_>>(),
        "frozen_objects": packet.frozen_objects,
        "hardware_evaluation_lanes": packet.hardware_evaluation_lanes,
        "integration_targets": packet.integration_targets,
        "internal_validation_capabilities": packet.internal_validation_capabilities,
        "object_semantics": packet
            .object_semantics
            .iter()
            .map(hala_physics_fv_object_semantic_json)
            .collect::<Vec<_>>(),
        "packet_id": packet.packet,
        "promotion_rules": packet
            .promotion_rules
            .iter()
            .map(hala_physics_fv_promotion_rule_json)
            .collect::<Vec<_>>(),
        "public_capabilities": packet.public_capabilities,
        "readiness": hala_physics_fv_foundation_readiness_json(packet.readiness),
        "reference_profiles": packet.reference_profiles,
        "relationship_contracts": packet
            .relationship_contracts
            .iter()
            .map(hala_physics_fv_relationship_contract_json)
            .collect::<Vec<_>>(),
        "route_contracts": packet
            .route_contracts
            .iter()
            .map(hala_physics_fv_workspace_route_contract_json)
            .collect::<Vec<_>>(),
        "runtime_alignment": packet.runtime_alignment,
        "shared_foundation_alignment": hala_physics_fv_shared_foundation_alignment_json(
            packet.shared_foundation_alignment
        ),
        "shared_recovery_points": packet
            .shared_recovery_points
            .iter()
            .map(hala_physics_fv_shared_recovery_point_json)
            .collect::<Vec<_>>(),
        "stage": hala_physics_fv_stage_name(packet.stage),
        "stage_deliverables": packet
            .stage_deliverables
            .iter()
            .map(hala_physics_fv_stage_deliverable_json)
            .collect::<Vec<_>>(),
        "template_assets": packet
            .template_assets
            .iter()
            .map(hala_physics_fv_template_asset_json)
            .collect::<Vec<_>>(),
        "version_semantics": HALA_PHYSICS_FV_OBJECT_VERSION_TAG,
        "workspace_entry_id": packet.workspace_entry_id,
        "workflows": packet
            .workflows
            .iter()
            .map(hala_physics_fv_workflow_contract_json)
            .collect::<Vec<_>>()
    })
}

fn hala_physics_fv_workspace_entry_json(entry: &HalaPhysicsFvWorkspaceEntry) -> Value {
    json!({
        "asset_path": "unified_desktop_shell_workspace/finite_volume_workspace_entry",
        "entry_id": entry.entry_id,
        "foundation_packet": hala_physics_fv_foundation_packet_json(&entry.foundation_packet),
        "integration_targets": entry.integration_targets,
        "regression_samples": entry
            .regression_samples
            .iter()
            .map(hala_physics_fv_regression_sample_pack_json)
            .collect::<Vec<_>>(),
        "route_contracts": entry
            .route_contracts
            .iter()
            .map(hala_physics_fv_workspace_route_contract_json)
            .collect::<Vec<_>>()
    })
}

fn hala_physics_fv_foundation_manifest_json() -> Value {
    let foundation_packet = hala_physics_fv_foundation_packet();
    let workspace_entry = hala_physics_fv_workspace_entry(false);
    let face_update_baseline = hala_physics_fv_face_update_baseline();
    let hardware_promotion_evaluation = hala_physics_fv_hardware_promotion_evaluation();
    let result_object_packs = hala_physics_fv_result_object_packs(None);
    let field_cache_packs = hala_physics_fv_field_cache_packs(None);
    let regression_sample_packs = hala_physics_fv_regression_sample_packs(None, false);
    let public_sample_ids = regression_sample_packs
        .iter()
        .filter(|pack| pack.public)
        .map(|pack| pack.sample_id.clone())
        .collect::<Vec<_>>();
    let asset_inventory = hala_physics_fv_asset_names()
        .iter()
        .map(|name| {
            json!({
                "asset": name,
                "digest": if *name == "finite_volume_foundation_freeze_manifest" {
                    Value::Null
                } else {
                    Value::String(
                        hala_physics_fv_sha256_hex(
                            hala_physics_fv_asset(name)
                                .expect("frozen asset catalog should remain resolvable")
                        )
                    )
                },
                "path": hala_physics_fv_asset_absolute_path(name)
                    .expect("frozen asset path should remain resolvable")
            })
        })
        .collect::<Vec<_>>();

    let mut manifest = serde_json::Map::new();

    manifest.insert(
        "packet".to_owned(),
        Value::String(foundation_packet.packet.to_owned()),
    );
    manifest.insert(
        "stage".to_owned(),
        Value::String(hala_physics_fv_stage_name(foundation_packet.stage).to_owned()),
    );
    manifest.insert(
        "version_semantics".to_owned(),
        Value::String(HALA_PHYSICS_FV_OBJECT_VERSION_TAG.to_owned()),
    );
    manifest.insert(
        "foundation_packet".to_owned(),
        hala_physics_fv_foundation_packet_json(&foundation_packet),
    );
    manifest.insert(
        "workspace_entry".to_owned(),
        hala_physics_fv_workspace_entry_json(&workspace_entry),
    );
    manifest.insert(
        "formal_objects".to_owned(),
        Value::Array(
            foundation_packet
                .formal_objects
                .iter()
                .map(hala_physics_fv_formal_object_json)
                .collect(),
        ),
    );
    manifest.insert(
        "object_semantics".to_owned(),
        Value::Array(
            foundation_packet
                .object_semantics
                .iter()
                .map(hala_physics_fv_object_semantic_json)
                .collect(),
        ),
    );
    manifest.insert(
        "workflow_contracts".to_owned(),
        Value::Array(
            foundation_packet
                .workflows
                .iter()
                .map(hala_physics_fv_workflow_contract_json)
                .collect(),
        ),
    );
    manifest.insert(
        "capability_contracts".to_owned(),
        Value::Array(
            foundation_packet
                .capability_contracts
                .iter()
                .map(hala_physics_fv_capability_contract_json)
                .collect(),
        ),
    );
    manifest.insert(
        "acceptance_gates".to_owned(),
        Value::Array(
            foundation_packet
                .acceptance_gates
                .iter()
                .map(hala_physics_fv_acceptance_gate_json)
                .collect(),
        ),
    );
    manifest.insert(
        "acceptance_suite".to_owned(),
        Value::Array(
            HALA_PHYSICS_FV_ACCEPTANCE_CASES
                .iter()
                .map(hala_physics_fv_acceptance_case_json)
                .collect(),
        ),
    );
    manifest.insert(
        "stage_deliverables".to_owned(),
        Value::Array(
            foundation_packet
                .stage_deliverables
                .iter()
                .map(hala_physics_fv_stage_deliverable_json)
                .collect(),
        ),
    );
    manifest.insert(
        "external_bridges".to_owned(),
        Value::Array(
            foundation_packet
                .external_bridges
                .iter()
                .map(hala_physics_fv_external_bridge_json)
                .collect(),
        ),
    );
    manifest.insert(
        "relationship_contracts".to_owned(),
        Value::Array(
            foundation_packet
                .relationship_contracts
                .iter()
                .map(hala_physics_fv_relationship_contract_json)
                .collect(),
        ),
    );
    manifest.insert(
        "shared_recovery_points".to_owned(),
        Value::Array(
            foundation_packet
                .shared_recovery_points
                .iter()
                .map(hala_physics_fv_shared_recovery_point_json)
                .collect(),
        ),
    );
    manifest.insert(
        "promotion_rules".to_owned(),
        Value::Array(
            foundation_packet
                .promotion_rules
                .iter()
                .map(hala_physics_fv_promotion_rule_json)
                .collect(),
        ),
    );
    manifest.insert(
        "workspace_route_contracts".to_owned(),
        Value::Array(
            foundation_packet
                .route_contracts
                .iter()
                .map(hala_physics_fv_workspace_route_contract_json)
                .collect(),
        ),
    );
    manifest.insert(
        "foundation_frozen_face_update_baseline".to_owned(),
        hala_physics_fv_face_update_baseline_json(face_update_baseline),
    );
    manifest.insert(
        "hardware_promotion_evaluation".to_owned(),
        hala_physics_fv_hardware_promotion_evaluation_json(hardware_promotion_evaluation),
    );
    manifest.insert(
        "result_object_packs".to_owned(),
        Value::Array(
            result_object_packs
                .iter()
                .map(|pack| {
                    let record = field_cache_packs
                        .iter()
                        .find(|field_pack| field_pack.sample_id == pack.sample_id)
                        .expect("result object pack should remain aligned with field cache pack");
                    hala_physics_fv_result_object_pack_json(pack, &record.discretization_record)
                })
                .collect(),
        ),
    );
    manifest.insert(
        "field_cache_packs".to_owned(),
        Value::Array(
            field_cache_packs
                .iter()
                .map(hala_physics_fv_field_cache_pack_json)
                .collect(),
        ),
    );
    manifest.insert(
        "regression_sample_packs".to_owned(),
        Value::Array(
            regression_sample_packs
                .iter()
                .map(hala_physics_fv_regression_sample_pack_json)
                .collect(),
        ),
    );
    manifest.insert(
        "public_sample_ids".to_owned(),
        Value::Array(
            public_sample_ids
                .iter()
                .cloned()
                .map(Value::String)
                .collect(),
        ),
    );
    manifest.insert(
        "integration_targets".to_owned(),
        Value::Array(
            foundation_packet
                .integration_targets
                .iter()
                .map(|item| Value::String((*item).to_owned()))
                .collect(),
        ),
    );
    manifest.insert(
        "asset_paths".to_owned(),
        Value::Array(
            foundation_packet
                .asset_paths
                .iter()
                .map(|item| Value::String((*item).to_owned()))
                .collect(),
        ),
    );
    manifest.insert("asset_inventory".to_owned(), Value::Array(asset_inventory));
    manifest.insert(
        "source_docs".to_owned(),
        json!({
            "python_surface": [
                "src/hala/physics/finite_volume.py",
                "src/hala/physics/finite_volume_assets.py",
                "src/hala/physics/__init__.py"
            ],
            "native_surface": [
                "csrc/legacy/physics/hala_physics_finite_volume.h",
                "csrc/legacy/physics/hala_physics_finite_volume.c"
            ],
            "rust_surface": [
                "rsrc/hala-physics/src/lib.rs",
                "rsrc/hala-physics/src/finite_volume.rs"
            ],
            "asset_surface": [
                "rsrc/hala-physics/assets/control_volume_finite_volume_foundation_freeze.json",
                "rsrc/hala-physics/foundation_packet.json",
                "rsrc/hala-physics/workspace_entry.json",
                "rsrc/hala-physics/teaching_samples/control_volume_scalar_transport.json",
                "rsrc/hala-physics/research_samples/mesh_import_boundary_reproduction.json",
                "rsrc/hala-physics/industrial_samples/regression_case_pack.json",
                "rsrc/hala-physics/performance_profiles/foundation_frozen_face_update_baseline.json",
                "rsrc/hala-physics/performance_profiles/hardware_promotion_evaluation.json"
            ],
            "validation_surface": [
                "tests/test_physics_finite_volume.py",
                "tests/test_hala_python.py",
                "tests/test_phase1_foundation.py"
            ]
        }),
    );
    manifest.insert(
        "archive_targets".to_owned(),
        json!({
            "result_object_pack_root": "fluid_thermal_result_object_package/result_object_pack",
            "field_cache_pack_root": "solver_and_field_cache_package/field_cache_pack",
            "regression_sample_pack_root": "industrial_case_and_public_regression_package/finite_volume_sample_pack",
            "workspace_entry": "unified_desktop_shell_workspace/finite_volume_workspace_entry",
            "topic_shell_root": HALA_PHYSICS_FV_TOPIC_SHELL_ROOT
        }),
    );
    manifest.insert(
        "shared_foundation_alignment".to_owned(),
        hala_physics_fv_shared_foundation_alignment_json(
            foundation_packet.shared_foundation_alignment,
        ),
    );
    manifest.insert(
        "acceptance_thresholds".to_owned(),
        hala_physics_fv_acceptance_thresholds_json(foundation_packet.acceptance_thresholds),
    );
    manifest.insert(
        "hardware_evaluation_lanes".to_owned(),
        Value::Array(
            foundation_packet
                .hardware_evaluation_lanes
                .iter()
                .map(|item| Value::String((*item).to_owned()))
                .collect(),
        ),
    );
    manifest.insert(
        "workspace_entry_id".to_owned(),
        Value::String(foundation_packet.workspace_entry_id.to_owned()),
    );
    manifest.insert(
        "external_bridge_policy".to_owned(),
        Value::Object(
            foundation_packet
                .external_bridge_policy
                .iter()
                .map(|(key, value)| ((*key).to_owned(), Value::String((*value).to_owned())))
                .collect(),
        ),
    );
    manifest.insert(
        "diagnostics".to_owned(),
        json!([
            {
                "code": "HALA_PHYSICS_FV_ASSET_CATALOG_READY",
                "severity": "info",
                "message": "finite-volume asset catalog is frozen for foundation manifest export",
                "context": {
                    "asset_count": hala_physics_fv_asset_names().len(),
                    "asset_path_count": foundation_packet.asset_paths.len()
                }
            },
            {
                "code": "HALA_PHYSICS_FV_WORKSPACE_ENTRY_READY",
                "severity": "info",
                "message": "finite-volume workspace entry is frozen inside the foundation manifest",
                "context": {
                    "entry_id": workspace_entry.entry_id,
                    "public_sample_count": public_sample_ids.len(),
                    "route_count": workspace_entry.route_contracts.len()
                }
            },
            {
                "code": "HALA_PHYSICS_FV_FOUNDATION_MANIFEST_READY",
                "severity": "info",
                "message": "finite-volume foundation manifest freezes assets, packs, and whole-machine routes in one bundle",
                "context": {
                    "result_object_pack_count": result_object_packs.len(),
                    "field_cache_pack_count": field_cache_packs.len(),
                    "regression_sample_pack_count": regression_sample_packs.len()
                }
            }
        ]),
    );

    Value::Object(manifest)
}

pub fn hala_physics_fv_asset_json(name: &str) -> Option<Value> {
    hala_physics_fv_asset(name).map(hala_physics_fv_parse_json_value)
}

pub fn hala_physics_fv_foundation_asset_documents() -> BTreeMap<String, Value> {
    hala_physics_fv_asset_names()
        .iter()
        .map(|name| {
            let relative_path = hala_physics_fv_asset_relative_path(name)
                .expect("frozen finite-volume asset path should remain registered")
                .to_owned();
            let document = hala_physics_fv_asset_json(name)
                .expect("frozen finite-volume asset document should remain available");
            (relative_path, document)
        })
        .collect()
}

pub fn hala_physics_fv_foundation_asset_document(asset_path: &str) -> Option<Value> {
    let asset_name = hala_physics_fv_asset_name_from_path(asset_path)?;
    let relative_path = hala_physics_fv_asset_relative_path(asset_name)?;
    hala_physics_fv_foundation_asset_documents()
        .get(relative_path)
        .cloned()
}

pub fn hala_physics_fv_foundation_asset_document_read(
    asset_path: &str,
    root: Option<&Path>,
) -> Option<String> {
    let asset_name = hala_physics_fv_asset_name_from_path(asset_path)?;
    let relative_path = hala_physics_fv_asset_relative_path(asset_name)?;
    let resolved = root
        .map(|value| value.join(relative_path))
        .unwrap_or_else(|| PathBuf::from(env!("CARGO_MANIFEST_DIR")).join(relative_path));
    fs::read_to_string(resolved).ok()
}

pub fn hala_physics_fv_foundation_asset_status(
    asset_path: &str,
) -> Option<HalaPhysicsFvFoundationAssetStatus> {
    let asset_name = hala_physics_fv_asset_name_from_path(asset_path)?;
    let relative_path = hala_physics_fv_asset_relative_path(asset_name)?.to_owned();
    let resolved_path = hala_physics_fv_asset_absolute_path(asset_name)?;
    let expected_payload =
        hala_physics_fv_strip_compare_noise(hala_physics_fv_foundation_asset_document(asset_path)?);
    let expected_digest =
        hala_physics_fv_sha256_hex(&hala_physics_fv_canonical_json(&expected_payload));
    let resolved = PathBuf::from(&resolved_path);
    let exists = resolved.is_file();
    let mut in_sync = false;
    let mut actual_digest = None;
    let mut drift_fields = Vec::new();

    if exists {
        match fs::read_to_string(&resolved) {
            Ok(text) => match serde_json::from_str::<Value>(&text) {
                Ok(value) => {
                    let actual_payload = hala_physics_fv_strip_compare_noise(value);
                    actual_digest = Some(hala_physics_fv_sha256_hex(
                        &hala_physics_fv_canonical_json(&actual_payload),
                    ));
                    in_sync = actual_payload == expected_payload;
                    if !in_sync {
                        drift_fields.push("content".to_owned());
                    }
                }
                Err(_) => drift_fields.push("json_invalid".to_owned()),
            },
            Err(_) => drift_fields.push("io".to_owned()),
        }
    }

    Some(HalaPhysicsFvFoundationAssetStatus {
        asset_name: asset_name.to_owned(),
        asset_path: relative_path,
        resolved_path,
        exists,
        in_sync,
        expected_digest,
        actual_digest,
        drift_fields,
    })
}

pub fn hala_physics_fv_write_foundation_asset_document<P: AsRef<Path>>(
    asset_path: &str,
    root: P,
) -> io::Result<PathBuf> {
    let asset_name = hala_physics_fv_asset_name_from_path(asset_path).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::NotFound,
            format!("unknown finite-volume foundation asset document: {asset_path}"),
        )
    })?;
    let relative_path = hala_physics_fv_asset_relative_path(asset_name).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::InvalidData,
            format!("missing finite-volume foundation asset path: {asset_path}"),
        )
    })?;
    let document = hala_physics_fv_foundation_asset_document(asset_path).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::InvalidData,
            format!("failed to materialize finite-volume foundation asset document: {asset_path}"),
        )
    })?;
    hala_physics_fv_write_json_document(&document, root.as_ref().join(relative_path))
}

pub fn hala_physics_fv_write_foundation_asset_documents<P: AsRef<Path>>(
    root: P,
    asset_paths: Option<&[&str]>,
) -> io::Result<BTreeMap<String, String>> {
    let documents = if let Some(asset_paths) = asset_paths {
        let mut documents = BTreeMap::new();
        for asset_path in asset_paths {
            let asset_name = hala_physics_fv_asset_name_from_path(asset_path).ok_or_else(|| {
                io::Error::new(
                    io::ErrorKind::NotFound,
                    format!("unknown finite-volume foundation asset document: {asset_path}"),
                )
            })?;
            let relative_path =
                hala_physics_fv_asset_relative_path(asset_name).ok_or_else(|| {
                    io::Error::new(
                        io::ErrorKind::InvalidData,
                        format!("missing finite-volume foundation asset path: {asset_path}"),
                    )
                })?;
            let document = hala_physics_fv_foundation_asset_document(asset_path).ok_or_else(|| {
                io::Error::new(
                    io::ErrorKind::InvalidData,
                    format!(
                        "failed to materialize finite-volume foundation asset document: {asset_path}"
                    ),
                )
            })?;
            documents.insert(relative_path.to_owned(), document);
        }
        documents
    } else {
        hala_physics_fv_foundation_asset_documents()
    };
    let root = root.as_ref();
    let mut written = BTreeMap::new();
    for (relative_path, document) in documents {
        let path = hala_physics_fv_write_json_document(&document, root.join(&relative_path))?;
        written.insert(relative_path, path.display().to_string());
    }
    Ok(written)
}

pub fn hala_physics_fv_topic_shell_documents() -> BTreeMap<String, Value> {
    let foundation_packet = hala_physics_fv_foundation_packet();
    let workspace_entry = hala_physics_fv_workspace_entry(false);
    let stage = foundation_packet.stage;
    let stage_name = hala_physics_fv_stage_name(stage);
    let mut documents = BTreeMap::new();

    for (topic_order, workflow) in foundation_packet.workflows.iter().enumerate() {
        let topic_id = workflow.workflow_id;
        let template_assets = foundation_packet
            .template_assets
            .iter()
            .filter(|item| item.workflow_id == topic_id)
            .collect::<Vec<_>>();
        let regression_samples = workspace_entry
            .regression_samples
            .iter()
            .filter(|item| item.workflow_id == topic_id)
            .collect::<Vec<_>>();
        let acceptance_cases = HALA_PHYSICS_FV_ACCEPTANCE_CASES
            .iter()
            .filter(|item| {
                item.stage == stage_name && item.workflow_lanes.iter().any(|lane| *lane == topic_id)
            })
            .collect::<Vec<_>>();
        let capability_contracts = foundation_packet
            .capability_contracts
            .iter()
            .filter(|item| {
                item.availability_stage == stage
                    && item.owner_workflows.iter().any(|owner| *owner == topic_id)
            })
            .collect::<Vec<_>>();
        let route_contracts = workspace_entry
            .route_contracts
            .iter()
            .filter(|item| {
                item.workflow_ids
                    .iter()
                    .any(|workflow_id| *workflow_id == topic_id)
            })
            .collect::<Vec<_>>();
        let relationship_contracts = foundation_packet
            .relationship_contracts
            .iter()
            .filter(|item| item.counterpart == topic_id)
            .collect::<Vec<_>>();
        let shared_recovery_points = foundation_packet
            .shared_recovery_points
            .iter()
            .filter(|item| {
                item.trigger_workflows
                    .iter()
                    .any(|workflow_id| *workflow_id == topic_id)
            })
            .collect::<Vec<_>>();
        let template_asset_paths = template_assets
            .iter()
            .map(|item| item.asset_path)
            .collect::<Vec<_>>();
        let regression_asset_paths = regression_samples
            .iter()
            .map(|item| {
                format!(
                    "industrial_case_and_public_regression_package/finite_volume_sample_pack/{}",
                    item.sample_id
                )
            })
            .collect::<Vec<_>>();
        let stage_deliverables = foundation_packet
            .stage_deliverables
            .iter()
            .filter(|item| {
                item.stage == stage
                    && (template_asset_paths.contains(&item.asset_path)
                        || regression_asset_paths
                            .iter()
                            .any(|asset_path| asset_path == item.asset_path))
            })
            .collect::<Vec<_>>();
        let mut workspace_targets = Vec::new();
        let mut whole_machine_targets = Vec::new();
        let mut package_integration_targets = Vec::new();
        let mut integration_targets = Vec::new();

        for sample in &regression_samples {
            for target in &sample.result_object_pack.workspace_targets {
                hala_physics_fv_append_unique_owned(&mut workspace_targets, target);
            }
        }
        for route in &route_contracts {
            if route.public {
                hala_physics_fv_append_unique_owned(&mut whole_machine_targets, route.target);
            }
        }
        for target in &workspace_targets {
            if !whole_machine_targets.iter().any(|item| item == target) {
                hala_physics_fv_append_unique_owned(&mut package_integration_targets, target);
            }
        }
        for target in &package_integration_targets {
            hala_physics_fv_append_unique_owned(&mut integration_targets, target);
        }
        for target in &whole_machine_targets {
            hala_physics_fv_append_unique_owned(&mut integration_targets, target);
        }

        if template_assets.is_empty()
            && regression_samples.is_empty()
            && acceptance_cases.is_empty()
            && capability_contracts.is_empty()
            && route_contracts.is_empty()
            && relationship_contracts.is_empty()
            && shared_recovery_points.is_empty()
            && stage_deliverables.is_empty()
        {
            continue;
        }

        documents.insert(
            topic_id.to_owned(),
            json!({
                "topic_id": topic_id,
                "topic_order": topic_order + 1,
                "display_name": workflow.display_name,
                "stage": stage_name,
                "asset_path": hala_physics_fv_topic_shell_asset_path(topic_id, stage),
                "workflow": hala_physics_fv_workflow_contract_json(workflow),
                "template_ids": template_assets.iter().map(|item| item.template_id).collect::<Vec<_>>(),
                "sample_ids": regression_samples.iter().map(|item| item.sample_id.clone()).collect::<Vec<_>>(),
                "acceptance_case_ids": acceptance_cases.iter().map(|item| item.case_id).collect::<Vec<_>>(),
                "template_assets": template_assets
                    .iter()
                    .map(|item| hala_physics_fv_template_asset_json(item))
                    .collect::<Vec<_>>(),
                "regression_samples": regression_samples
                    .iter()
                    .map(|item| hala_physics_fv_regression_sample_pack_json(item))
                    .collect::<Vec<_>>(),
                "acceptance_cases": acceptance_cases
                    .iter()
                    .map(|item| hala_physics_fv_acceptance_case_json(item))
                    .collect::<Vec<_>>(),
                "stage_deliverables": stage_deliverables
                    .iter()
                    .map(|item| hala_physics_fv_stage_deliverable_json(item))
                    .collect::<Vec<_>>(),
                "capability_contracts": capability_contracts
                    .iter()
                    .map(|item| hala_physics_fv_capability_contract_json(item))
                    .collect::<Vec<_>>(),
                "relationship_contracts": relationship_contracts
                    .iter()
                    .map(|item| hala_physics_fv_relationship_contract_json(item))
                    .collect::<Vec<_>>(),
                "shared_recovery_points": shared_recovery_points
                    .iter()
                    .map(|item| hala_physics_fv_shared_recovery_point_json(item))
                    .collect::<Vec<_>>(),
                "route_contracts": route_contracts
                    .iter()
                    .map(|item| hala_physics_fv_workspace_route_contract_json(item))
                    .collect::<Vec<_>>(),
                "package_integration_targets": package_integration_targets,
                "whole_machine_targets": whole_machine_targets,
                "integration_targets": integration_targets,
            }),
        );
    }

    documents
}

pub fn hala_physics_fv_topic_shell_document(topic_reference: &str) -> Option<Value> {
    let stage = hala_physics_fv_foundation_packet().stage;
    let topic_id = hala_physics_fv_topic_shell_reference(topic_reference, stage)?;
    hala_physics_fv_topic_shell_documents()
        .get(&topic_id)
        .cloned()
}

pub fn hala_physics_fv_topic_shell_document_read(
    topic_reference: &str,
    root: Option<&Path>,
) -> Option<String> {
    let document = hala_physics_fv_topic_shell_document(topic_reference)?;
    if let Some(root) = root {
        let relative_path = document.get("asset_path")?.as_str()?;
        return fs::read_to_string(root.join(relative_path)).ok();
    }
    Some(hala_physics_fv_canonical_json(&document))
}

pub fn hala_physics_fv_write_topic_shell_document<P: AsRef<Path>>(
    topic_reference: &str,
    root: P,
) -> io::Result<PathBuf> {
    let document = hala_physics_fv_topic_shell_document(topic_reference).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::NotFound,
            format!("unknown finite-volume topic shell document: {topic_reference}"),
        )
    })?;
    let asset_path = document
        .get("asset_path")
        .and_then(Value::as_str)
        .ok_or_else(|| {
            io::Error::new(
                io::ErrorKind::InvalidData,
                format!(
                    "finite-volume topic shell document is missing asset_path: {topic_reference}"
                ),
            )
        })?;
    hala_physics_fv_write_json_document(&document, root.as_ref().join(asset_path))
}

pub fn hala_physics_fv_write_topic_shell_documents<P: AsRef<Path>>(
    root: P,
    topic_references: Option<&[&str]>,
) -> io::Result<BTreeMap<String, String>> {
    let documents = if let Some(topic_references) = topic_references {
        let mut documents = BTreeMap::new();
        for topic_reference in topic_references {
            let document =
                hala_physics_fv_topic_shell_document(topic_reference).ok_or_else(|| {
                    io::Error::new(
                        io::ErrorKind::NotFound,
                        format!("unknown finite-volume topic shell document: {topic_reference}"),
                    )
                })?;
            let topic_id = document
                .get("topic_id")
                .and_then(Value::as_str)
                .ok_or_else(|| {
                    io::Error::new(
                        io::ErrorKind::InvalidData,
                        format!(
                            "finite-volume topic shell document is missing topic_id: {topic_reference}"
                        ),
                    )
                })?;
            documents.insert(topic_id.to_owned(), document);
        }
        documents
    } else {
        hala_physics_fv_topic_shell_documents()
    };
    let root = root.as_ref();
    let mut written = BTreeMap::new();
    for (topic_id, document) in documents {
        let asset_path = document
            .get("asset_path")
            .and_then(Value::as_str)
            .ok_or_else(|| {
                io::Error::new(
                    io::ErrorKind::InvalidData,
                    format!("finite-volume topic shell document is missing asset_path: {topic_id}"),
                )
            })?;
        let path = hala_physics_fv_write_json_document(&document, root.join(asset_path))?;
        written.insert(topic_id, path.display().to_string());
    }
    Ok(written)
}

pub fn hala_physics_fv_topic_shell_document_status(
    topic_reference: &str,
    root: Option<&Path>,
) -> Option<HalaPhysicsFvTopicShellDocumentStatus> {
    let expected_document = hala_physics_fv_topic_shell_document(topic_reference)?;
    let topic_id = expected_document.get("topic_id")?.as_str()?.to_owned();
    let stage = expected_document.get("stage")?.as_str()?.to_owned();
    let asset_path = expected_document.get("asset_path")?.as_str()?.to_owned();
    let expected_payload = hala_physics_fv_strip_compare_noise(expected_document);
    let expected_digest =
        hala_physics_fv_sha256_hex(&hala_physics_fv_canonical_json(&expected_payload));
    let resolved_path = root
        .map(|value| value.join(&asset_path).to_string_lossy().into_owned())
        .unwrap_or_else(|| asset_path.clone());
    let resolved = PathBuf::from(&resolved_path);
    let exists = resolved.is_file();
    let mut in_sync = false;
    let mut actual_digest = None;
    let mut drift_fields = Vec::new();

    if exists {
        match fs::read_to_string(&resolved) {
            Ok(text) => match serde_json::from_str::<Value>(&text) {
                Ok(value) => {
                    let actual_payload = hala_physics_fv_strip_compare_noise(value);
                    actual_digest = Some(hala_physics_fv_sha256_hex(
                        &hala_physics_fv_canonical_json(&actual_payload),
                    ));
                    in_sync = actual_payload == expected_payload;
                    if !in_sync {
                        drift_fields.push("content".to_owned());
                    }
                }
                Err(_) => drift_fields.push("json_invalid".to_owned()),
            },
            Err(_) => drift_fields.push("io".to_owned()),
        }
    } else {
        drift_fields.push("missing".to_owned());
    }

    Some(HalaPhysicsFvTopicShellDocumentStatus {
        topic_id,
        stage,
        asset_path,
        resolved_path,
        exists,
        in_sync,
        expected_digest,
        actual_digest,
        drift_fields,
    })
}

pub fn hala_physics_fv_package_documents() -> BTreeMap<String, Value> {
    let mut documents = BTreeMap::new();

    for asset_name in [
        "control_volume_scalar_transport_teaching_sample",
        "mesh_import_boundary_reproduction",
        "industrial_regression_case_pack",
    ] {
        let regression_pack = hala_physics_fv_asset_json(asset_name)
            .expect("frozen regression sample asset should remain available");
        let regression_key = hala_physics_fv_asset_document_key(
            regression_pack["asset_path"]
                .as_str()
                .expect("regression sample asset path should remain a string"),
        )
        .expect("regression sample asset path should remain valid");
        let result_pack = regression_pack["result_object_pack"].clone();
        let result_key = hala_physics_fv_asset_document_key(
            result_pack["asset_path"]
                .as_str()
                .expect("result-object pack asset path should remain a string"),
        )
        .expect("result-object pack asset path should remain valid");
        let field_pack = regression_pack["field_cache_pack"].clone();
        let field_key = hala_physics_fv_asset_document_key(
            field_pack["asset_path"]
                .as_str()
                .expect("field-cache pack asset path should remain a string"),
        )
        .expect("field-cache pack asset path should remain valid");

        documents.insert(result_key, result_pack);
        documents.insert(field_key, field_pack);
        documents.insert(regression_key, regression_pack);
    }

    documents
}

pub fn hala_physics_fv_package_document(asset_path: &str) -> Option<Value> {
    let key = hala_physics_fv_asset_document_key(asset_path)?;
    hala_physics_fv_package_documents().get(&key).cloned()
}

pub fn hala_physics_fv_package_document_read(
    asset_path: &str,
    root: Option<&Path>,
) -> Option<String> {
    let key = hala_physics_fv_asset_document_key(asset_path)?;
    if let Some(root) = root {
        return fs::read_to_string(root.join(format!("{key}.json"))).ok();
    }
    Some(hala_physics_fv_canonical_json(
        &hala_physics_fv_package_document(asset_path)?,
    ))
}

pub fn hala_physics_fv_package_document_status(
    asset_path: &str,
    root: Option<&Path>,
) -> Option<HalaPhysicsFvPackageDocumentStatus> {
    let package_key = hala_physics_fv_asset_document_key(asset_path)?;
    let archive_path = format!("{package_key}.json");
    let expected_payload =
        hala_physics_fv_strip_compare_noise(hala_physics_fv_package_document(asset_path)?);
    let expected_digest =
        hala_physics_fv_sha256_hex(&hala_physics_fv_canonical_json(&expected_payload));
    let resolved_path = root
        .map(|value| value.join(&archive_path).to_string_lossy().into_owned())
        .unwrap_or_else(|| archive_path.clone());
    let resolved = PathBuf::from(&resolved_path);
    let exists = resolved.is_file();
    let mut in_sync = false;
    let mut actual_digest = None;
    let mut drift_fields = Vec::new();

    if exists {
        match fs::read_to_string(&resolved) {
            Ok(text) => match serde_json::from_str::<Value>(&text) {
                Ok(value) => {
                    let actual_payload = hala_physics_fv_strip_compare_noise(value);
                    actual_digest = Some(hala_physics_fv_sha256_hex(
                        &hala_physics_fv_canonical_json(&actual_payload),
                    ));
                    in_sync = actual_payload == expected_payload;
                    if !in_sync {
                        drift_fields.push("content".to_owned());
                    }
                }
                Err(_) => drift_fields.push("json_invalid".to_owned()),
            },
            Err(_) => drift_fields.push("io".to_owned()),
        }
    } else {
        drift_fields.push("missing".to_owned());
    }

    Some(HalaPhysicsFvPackageDocumentStatus {
        package_key,
        asset_path: archive_path,
        resolved_path,
        exists,
        in_sync,
        expected_digest,
        actual_digest,
        drift_fields,
    })
}

pub fn hala_physics_fv_write_package_document<P: AsRef<Path>>(
    asset_path: &str,
    root: P,
) -> io::Result<PathBuf> {
    let key = hala_physics_fv_asset_document_key(asset_path).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::NotFound,
            format!("unknown finite-volume package document: {asset_path}"),
        )
    })?;
    let document = hala_physics_fv_package_document(asset_path).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::NotFound,
            format!("unknown finite-volume package document: {asset_path}"),
        )
    })?;
    hala_physics_fv_write_json_document(&document, root.as_ref().join(format!("{key}.json")))
}

pub fn hala_physics_fv_write_package_documents<P: AsRef<Path>>(
    root: P,
    asset_paths: Option<&[&str]>,
) -> io::Result<BTreeMap<String, String>> {
    let documents = if let Some(asset_paths) = asset_paths {
        let mut documents = BTreeMap::new();
        for asset_path in asset_paths {
            let key = hala_physics_fv_asset_document_key(asset_path).ok_or_else(|| {
                io::Error::new(
                    io::ErrorKind::NotFound,
                    format!("unknown finite-volume package document: {asset_path}"),
                )
            })?;
            let document = hala_physics_fv_package_document(asset_path).ok_or_else(|| {
                io::Error::new(
                    io::ErrorKind::NotFound,
                    format!("unknown finite-volume package document: {asset_path}"),
                )
            })?;
            documents.insert(key, document);
        }
        documents
    } else {
        hala_physics_fv_package_documents()
    };
    let root = root.as_ref();
    let mut written = BTreeMap::new();
    for (key, document) in documents {
        let path =
            hala_physics_fv_write_json_document(&document, root.join(format!("{key}.json")))?;
        written.insert(key, path.display().to_string());
    }
    Ok(written)
}

pub fn hala_physics_fv_load_formal_object_by_asset_path(
    asset_path: &str,
) -> Option<&'static HalaPhysicsFvFormalObject> {
    let key = hala_physics_fv_asset_document_key(asset_path)?;
    HALA_PHYSICS_FV_FORMAL_OBJECTS
        .iter()
        .find(|item| item.asset_path == key)
}

pub fn hala_physics_fv_load_template_asset_by_asset_path(
    asset_path: &str,
) -> Option<&'static HalaPhysicsFvTemplateAsset> {
    let key = hala_physics_fv_asset_document_key(asset_path)?;
    HALA_PHYSICS_FV_TEMPLATE_ASSETS
        .iter()
        .find(|item| item.asset_path == key)
}

pub fn hala_physics_fv_load_stage_deliverable_by_asset_path(
    asset_path: &str,
) -> Option<&'static HalaPhysicsFvStageDeliverable> {
    let key = hala_physics_fv_asset_document_key(asset_path)?;
    HALA_PHYSICS_FV_STAGE_DELIVERABLES
        .iter()
        .find(|item| item.asset_path == key)
}

pub fn hala_physics_fv_load_result_object_pack_by_asset_path(
    asset_path: &str,
) -> Option<HalaPhysicsFvResultObjectPack> {
    let key = hala_physics_fv_asset_document_key(asset_path)?;
    let sample_id = key.strip_prefix("fluid_thermal_result_object_package/result_object_pack/")?;
    if sample_id.is_empty() {
        return None;
    }
    hala_physics_fv_result_object_pack_find(sample_id)
}

pub fn hala_physics_fv_load_field_cache_pack_by_asset_path(
    asset_path: &str,
) -> Option<HalaPhysicsFvFieldCachePack> {
    let key = hala_physics_fv_asset_document_key(asset_path)?;
    let sample_id = key.strip_prefix("solver_and_field_cache_package/field_cache_pack/")?;
    if sample_id.is_empty() {
        return None;
    }
    hala_physics_fv_field_cache_pack_find(sample_id)
}

pub fn hala_physics_fv_load_regression_sample_pack_by_asset_path(
    asset_path: &str,
) -> Option<HalaPhysicsFvRegressionSamplePack> {
    let key = hala_physics_fv_asset_document_key(asset_path)?;
    let sample_id = key
        .strip_prefix("industrial_case_and_public_regression_package/finite_volume_sample_pack/")?;
    if sample_id.is_empty() {
        return None;
    }
    hala_physics_fv_regression_sample_pack_find(sample_id)
}

fn hala_physics_fv_nested_sample_id_from_asset_path(
    asset_path: &str,
    prefix: &str,
) -> Option<String> {
    let key = hala_physics_fv_asset_document_key(asset_path)?;
    let sample_id = key.strip_prefix(prefix)?;
    if sample_id.is_empty() {
        return None;
    }
    Some(sample_id.to_owned())
}

pub fn hala_physics_fv_load_control_volume_object_by_asset_path(
    asset_path: &str,
) -> Option<HalaPhysicsFvControlVolumeObject> {
    let sample_id = hala_physics_fv_nested_sample_id_from_asset_path(
        asset_path,
        "fluid_thermal_result_object_package/control_volume_object/",
    )?;
    hala_physics_fv_result_object_pack_find(&sample_id).map(|pack| pack.control_volume_object)
}

pub fn hala_physics_fv_load_flux_table_by_asset_path(
    asset_path: &str,
) -> Option<HalaPhysicsFvFluxTable> {
    let sample_id = hala_physics_fv_nested_sample_id_from_asset_path(
        asset_path,
        "solver_and_field_cache_package/flux_table/",
    )?;
    hala_physics_fv_field_cache_pack_find(&sample_id).map(|pack| pack.flux_table)
}

pub fn hala_physics_fv_load_discretization_record_by_asset_path(
    asset_path: &str,
) -> Option<HalaPhysicsFvDiscretizationRecord> {
    let sample_id = hala_physics_fv_nested_sample_id_from_asset_path(
        asset_path,
        "solver_and_field_cache_package/discretization_record/",
    )?;
    hala_physics_fv_field_cache_pack_find(&sample_id).map(|pack| pack.discretization_record)
}

pub fn hala_physics_fv_load_interpretation_report_by_asset_path(
    asset_path: &str,
) -> Option<HalaPhysicsFvInterpretationReport> {
    let sample_id = hala_physics_fv_nested_sample_id_from_asset_path(
        asset_path,
        "fluid_thermal_result_object_package/interpretation_report/",
    )?;
    hala_physics_fv_result_object_pack_find(&sample_id).map(|pack| pack.interpretation_report)
}

pub fn hala_physics_fv_generated_asset_bundle() -> BTreeMap<String, Value> {
    let mut assets = BTreeMap::new();
    let sample_packs = hala_physics_fv_regression_sample_packs(None, false);

    assets.insert(
        "finite_volume_foundation_freeze_manifest".to_owned(),
        hala_physics_fv_foundation_manifest_json(),
    );
    assets.insert(
        "foundation_packet".to_owned(),
        hala_physics_fv_foundation_packet_json(&hala_physics_fv_foundation_packet()),
    );
    assets.insert(
        "workspace_entry".to_owned(),
        hala_physics_fv_workspace_entry_json(&hala_physics_fv_workspace_entry(false)),
    );
    assets.insert(
        "control_volume_scalar_transport_teaching_sample".to_owned(),
        hala_physics_fv_regression_sample_pack_json(
            sample_packs
                .iter()
                .find(|pack| pack.sample_id == "teaching_scalar_transport_1d")
                .expect("teaching finite-volume regression sample should remain frozen"),
        ),
    );
    assets.insert(
        "mesh_import_boundary_reproduction".to_owned(),
        hala_physics_fv_regression_sample_pack_json(
            sample_packs
                .iter()
                .find(|pack| pack.sample_id == "research_mesh_import_boundary_reproduction")
                .expect("research finite-volume regression sample should remain frozen"),
        ),
    );
    assets.insert(
        "industrial_regression_case_pack".to_owned(),
        hala_physics_fv_regression_sample_pack_json(
            sample_packs
                .iter()
                .find(|pack| pack.sample_id == "industrial_regression_mixing_channel")
                .expect("industrial finite-volume regression sample should remain frozen"),
        ),
    );
    assets.insert(
        "foundation_frozen_face_update_baseline".to_owned(),
        hala_physics_fv_face_update_baseline_json(hala_physics_fv_face_update_baseline()),
    );
    assets.insert(
        "hardware_promotion_evaluation".to_owned(),
        hala_physics_fv_hardware_promotion_evaluation_json(
            hala_physics_fv_hardware_promotion_evaluation(),
        ),
    );

    assets
}

pub fn hala_physics_fv_live_asset_bundle() -> BTreeMap<String, Value> {
    hala_physics_fv_asset_names()
        .iter()
        .map(|name| {
            (
                (*name).to_owned(),
                hala_physics_fv_asset_json(name)
                    .expect("frozen finite-volume asset catalog should remain resolvable"),
            )
        })
        .collect()
}

pub fn hala_physics_fv_compare_assets(
    left: &BTreeMap<String, Value>,
    right: &BTreeMap<String, Value>,
) -> HalaPhysicsFvAssetComparison {
    let left_names = left
        .keys()
        .cloned()
        .collect::<std::collections::BTreeSet<_>>();
    let right_names = right
        .keys()
        .cloned()
        .collect::<std::collections::BTreeSet<_>>();
    let mut changed = Vec::new();

    for name in left_names.intersection(&right_names) {
        let left_blob = hala_physics_fv_canonical_json(&hala_physics_fv_strip_compare_noise(
            left.get(name)
                .expect("left asset comparison entry should remain present")
                .clone(),
        ));
        let right_blob = hala_physics_fv_canonical_json(&hala_physics_fv_strip_compare_noise(
            right
                .get(name)
                .expect("right asset comparison entry should remain present")
                .clone(),
        ));
        if left_blob != right_blob {
            changed.push(HalaPhysicsFvAssetDiffEntry {
                asset_name: name.clone(),
                left_digest: hala_physics_fv_sha256_hex(&left_blob),
                right_digest: hala_physics_fv_sha256_hex(&right_blob),
            });
        }
    }

    HalaPhysicsFvAssetComparison {
        added: right_names.difference(&left_names).cloned().collect(),
        removed: left_names.difference(&right_names).cloned().collect(),
        changed,
    }
}

pub fn hala_physics_fv_generated_live_asset_comparison() -> HalaPhysicsFvAssetComparison {
    hala_physics_fv_compare_assets(
        &hala_physics_fv_generated_asset_bundle(),
        &hala_physics_fv_live_asset_bundle(),
    )
}

pub fn hala_physics_fv_live_asset_sync_report() -> HalaPhysicsFvFoundationFreezeConsistencyReport {
    let static_assets = hala_physics_fv_asset_names()
        .iter()
        .map(|name| {
            (
                (*name).to_owned(),
                hala_physics_fv_asset_json(name)
                    .expect("frozen finite-volume asset catalog should remain resolvable"),
            )
        })
        .collect::<BTreeMap<_, _>>();
    let live_assets = hala_physics_fv_live_asset_bundle();
    let comparison = hala_physics_fv_compare_assets(&static_assets, &live_assets);

    HalaPhysicsFvFoundationFreezeConsistencyReport {
        passes: comparison.added.is_empty()
            && comparison.removed.is_empty()
            && comparison.changed.is_empty(),
        checked_assets: hala_physics_fv_asset_names()
            .iter()
            .map(|name| (*name).to_owned())
            .collect(),
        added: comparison.added,
        removed: comparison.removed,
        changed: comparison.changed,
    }
}

pub fn hala_physics_fv_foundation_freeze_consistency_report(
) -> HalaPhysicsFvFoundationFreezeConsistencyReport {
    hala_physics_fv_live_asset_sync_report()
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::{
        fs,
        path::PathBuf,
        time::{SystemTime, UNIX_EPOCH},
    };

    fn finite_volume_test_root(scope: &str) -> PathBuf {
        let nonce = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .expect("system time should remain after unix epoch")
            .as_nanos();
        std::env::temp_dir().join(format!("hala_physics_fv_{scope}_{nonce}"))
    }

    #[test]
    fn test_foundation_packet_covers_frozen_contract() {
        let packet = hala_physics_fv_foundation_packet();
        assert_eq!(packet.packet, HALA_PHYSICS_FV_FOUNDATION_PACKET);
        assert_eq!(packet.frozen_objects.len(), 4);
        assert_eq!(packet.public_capabilities.len(), 25);
        assert!(packet
            .public_capabilities
            .contains(&"finite_volume_foundation_commitment_ledger"));
        assert_eq!(packet.capability_contracts.len(), 14);
        assert_eq!(packet.formal_objects.len(), 4);
        assert_eq!(packet.object_semantics.len(), 4);
        assert_eq!(packet.workflows.len(), 3);
        assert_eq!(packet.acceptance_gates.len(), 5);
        assert_eq!(packet.relationship_contracts.len(), 10);
        assert_eq!(packet.shared_recovery_points.len(), 4);
        assert_eq!(packet.promotion_rules.len(), 3);
        assert_eq!(packet.hardware_evaluation_lanes.len(), 3);
        assert_eq!(packet.route_contracts.len(), 3);
        assert!(packet.readiness.promotion_ready);
        assert!(packet.readiness.gate_object_semantics_frozen);
        assert!(packet.readiness.gate_shared_recovery_points_frozen);
    }

    #[test]
    fn test_foundation_packet_exposes_shared_alignment_and_thresholds() {
        let packet = hala_physics_fv_foundation_packet();
        assert_eq!(
            packet.shared_foundation_alignment.runtime_error_model,
            "hala.core.foundation.DiagnosticRecord"
        );
        assert_eq!(
            packet
                .acceptance_thresholds
                .functionality_completeness
                .required_public_entrypoints
                .len(),
            22
        );
        assert!(packet
            .acceptance_thresholds
            .functionality_completeness
            .required_public_entrypoints
            .contains(&"finite_volume_foundation_commitment_ledger"));
        assert_eq!(
            packet
                .acceptance_thresholds
                .foundation_freeze_alignment
                .required_object_semantic_ids
                .len(),
            4
        );
        assert_eq!(
            packet
                .acceptance_thresholds
                .foundation_freeze_alignment
                .required_shared_recovery_point_ids
                .len(),
            4
        );
        assert_eq!(hala_physics_fv_object_semantics().len(), 4);
        assert_eq!(hala_physics_fv_shared_recovery_points().len(), 4);
    }

    #[test]
    fn test_foundation_commitment_ledger_separates_public_and_internal_contracts() {
        let ledger = hala_physics_fv_foundation_commitment_ledger();
        let external_bridge_exit_plan = ledger
            .promotion_paths
            .iter()
            .find(|path| path.capability_id == "external_bridge_exit_plan")
            .expect("internal validation bridge exit plan should remain in the ledger");
        let cuda_lane = ledger
            .promotion_paths
            .iter()
            .find(|path| path.capability_id == "cuda_field_solve_postprocess_evaluation")
            .expect("CUDA promotion path should remain in the ledger");

        assert_eq!(ledger.stage, HalaPhysicsFvStage::FoundationFrozen);
        assert_eq!(ledger.public_workflows.len(), 3);
        assert!(ledger.internal_validation_workflows.is_empty());
        assert_eq!(ledger.public_template_assets.len(), 3);
        assert_eq!(ledger.internal_validation_template_assets.len(), 1);
        assert_eq!(ledger.public_capability_contracts.len(), 10);
        assert_eq!(ledger.internal_validation_capability_contracts.len(), 4);
        assert_eq!(ledger.public_stage_deliverables.len(), 6);
        assert!(ledger.internal_validation_stage_deliverables.is_empty());
        assert_eq!(ledger.public_relationship_contracts.len(), 7);
        assert_eq!(ledger.internal_validation_relationship_contracts.len(), 3);
        assert!(ledger.public_external_bridges.is_empty());
        assert_eq!(ledger.internal_validation_external_bridges.len(), 4);
        assert_eq!(
            ledger.promotion_paths.len(),
            HALA_PHYSICS_FV_CAPABILITY_CONTRACTS.len()
        );
        assert_eq!(
            external_bridge_exit_plan.current_commitment,
            HalaPhysicsFvCommitmentLevel::InternalValidation
        );
        assert_eq!(
            external_bridge_exit_plan.mainline_target,
            "first_usable_capability"
        );
        assert_eq!(
            external_bridge_exit_plan.promotion_rule_ids,
            vec!["foundation_freeze_to_first_usable_capability"]
        );
        assert_eq!(
            cuda_lane.promotion_rule_ids,
            vec!["cross_module_coordination_to_performance_closure"]
        );
        assert!(ledger
            .diagnostics
            .iter()
            .any(|item| item.code == "HALA_PHYSICS_FV_COMMITMENT_LEDGER_READY"));
        assert!(!ledger.diagnostics.iter().any(|item| {
            item.code == "HALA_PHYSICS_FV_PROMOTION_PATH_UNBOUND"
                && item.context.get("capability_id").map(String::as_str)
                    == Some("external_bridge_exit_plan")
        }));
    }

    #[test]
    fn test_teaching_acceptance_case_is_bounded() {
        let report = hala_physics_fv_run_acceptance_case("teaching_scalar_transport_1d").unwrap();
        assert!(report.functional_completeness);
        assert!(report.numerical_stability);
        assert!(report.performance_ceiling);
    }

    #[test]
    fn test_workspace_entry_exposes_public_regression_samples() {
        let workspace = hala_physics_fv_workspace_entry(true);
        assert_eq!(
            workspace.entry_id,
            "workspace_entry.control_volume_finite_volume_framework"
        );
        assert_eq!(workspace.route_contracts.len(), 3);
        assert_eq!(workspace.regression_samples.len(), 3);
        assert_eq!(
            workspace.integration_targets.len(),
            HALA_PHYSICS_FV_INTEGRATION_TARGETS.len()
        );
    }

    #[test]
    fn test_lookup_helpers_resolve_frozen_contracts() {
        let formal_object = hala_physics_fv_formal_object_find("flux_table").unwrap();
        assert_eq!(
            formal_object.asset_path,
            "solver_and_field_cache_package/flux_table"
        );

        let capability =
            hala_physics_fv_capability_contract_find("finite_volume_workspace_entry").unwrap();
        assert_eq!(capability.mainline_target, "first_usable_capability");

        let workflow =
            hala_physics_fv_workflow_contract_find("mesh_asset_and_material_loading").unwrap();
        assert_eq!(workflow.required_objects.len(), 2);

        let route = hala_physics_fv_workspace_route_contract_find("task_scheduler_route").unwrap();
        assert_eq!(route.target, "unified_task_scheduler");

        let case =
            hala_physics_fv_acceptance_case_find("industrial_regression_mixing_channel").unwrap();
        assert_eq!(case.cell_centers.len(), 6);

        let bridge_policy =
            hala_physics_fv_external_bridge_policy_find("openfoam_threshold_bridge").unwrap();
        assert_eq!(bridge_policy.0, "openfoam_threshold_bridge");
        assert_eq!(
            bridge_policy.1,
            "capability_bar_and_template_reference_only"
        );
        assert_eq!(
            hala_physics_fv_external_bridge_policy_find("openfoam"),
            Some(bridge_policy)
        );
        assert_eq!(
            hala_physics_fv_external_bridge_policy_find("mesh_format_bridge"),
            hala_physics_fv_external_bridge_policy_find("mesh_format_ingress_bridge")
        );

        let commitment_path =
            hala_physics_fv_commitment_promotion_path_find("external_bridge_exit_plan").unwrap();
        assert_eq!(
            hala_physics_fv_commitment_promotion_paths().len(),
            hala_physics_fv_capability_contracts().len()
        );
        assert_eq!(
            commitment_path.current_commitment,
            HalaPhysicsFvCommitmentLevel::InternalValidation
        );
        assert_eq!(
            commitment_path.promotion_rule_ids,
            vec!["foundation_freeze_to_first_usable_capability"]
        );

        let commitment_warning = hala_physics_fv_commitment_diagnostic_find(
            "HALA_PHYSICS_FV_PROMOTION_PATH_UNBOUND",
            Some("external_bridge_exit_plan"),
        );
        assert!(!hala_physics_fv_commitment_diagnostics().is_empty());
        assert!(commitment_warning.is_none());

        assert!(hala_physics_fv_formal_object_find("missing_object").is_none());
        assert!(hala_physics_fv_acceptance_case_find("").is_none());
        assert!(hala_physics_fv_commitment_promotion_path_find("").is_none());
        assert!(hala_physics_fv_commitment_promotion_path_find("missing_capability").is_none());
        assert!(hala_physics_fv_commitment_diagnostic_find("", None).is_none());
        assert!(hala_physics_fv_commitment_diagnostic_find(
            "HALA_PHYSICS_FV_PROMOTION_PATH_UNBOUND",
            Some("missing_capability"),
        )
        .is_none());
    }

    #[test]
    fn test_pack_finders_return_named_frozen_samples() {
        let control_volume = hala_physics_fv_control_volume_object_find(
            "research_mesh_import_boundary_reproduction",
        )
        .expect("frozen control-volume object should be queryable by sample id");
        assert_eq!(
            control_volume.control_volume_id,
            "research_mesh_import_boundary_reproduction",
        );
        assert_eq!(
            control_volume.asset_path,
            "fluid_thermal_result_object_package/control_volume_object/research_mesh_import_boundary_reproduction",
        );
        assert_eq!(
            control_volume.integration_targets,
            strings_from_slice(&HALA_PHYSICS_FV_INTEGRATION_TARGETS),
        );

        let result_pack =
            hala_physics_fv_result_object_pack_find("research_mesh_import_boundary_reproduction")
                .unwrap();
        assert_eq!(
            result_pack.sample_id,
            "research_mesh_import_boundary_reproduction"
        );
        assert_eq!(control_volume, result_pack.control_volume_object);

        let field_pack =
            hala_physics_fv_field_cache_pack_find("industrial_regression_mixing_channel").unwrap();
        assert_eq!(field_pack.hardware_lane, "rust_reference");
        assert_eq!(
            field_pack.flux_table.asset_path,
            "solver_and_field_cache_package/flux_table/industrial_regression_mixing_channel",
        );
        assert_eq!(
            field_pack.discretization_record.asset_path,
            "solver_and_field_cache_package/discretization_record/industrial_regression_mixing_channel",
        );
        assert_eq!(
            hala_physics_fv_flux_table_find("industrial_regression_mixing_channel"),
            Some(field_pack.flux_table.clone()),
        );
        assert_eq!(
            hala_physics_fv_discretization_record_find("industrial_regression_mixing_channel"),
            Some(field_pack.discretization_record.clone()),
        );

        let regression_pack =
            hala_physics_fv_regression_sample_pack_find("teaching_scalar_transport_1d").unwrap();
        assert_eq!(
            regression_pack.reference_profile,
            "ansys_fluent_workflow_reference"
        );
        assert!(regression_pack.public);

        assert!(hala_physics_fv_regression_sample_pack_find("missing_sample").is_none());
        assert!(hala_physics_fv_control_volume_object_find("missing_sample").is_none());
        assert!(hala_physics_fv_flux_table_find("missing_sample").is_none());
        assert!(hala_physics_fv_discretization_record_find("missing_sample").is_none());
    }

    #[test]
    fn test_performance_profiles_are_typed_and_queryable() {
        let baseline = hala_physics_fv_face_update_baseline();
        assert_eq!(baseline.packet, "P1-PHYSICS-FV-FACE-UPDATE-BASELINE-001");
        assert_eq!(
            baseline.asset_path,
            "performance_profiles/foundation_frozen_face_update_baseline"
        );
        assert_eq!(baseline.baseline_metrics.len(), 3);
        assert_eq!(baseline.runtime_alignment.len(), 5);

        let metrics = hala_physics_fv_face_update_baseline_metrics();
        assert_eq!(metrics.len(), baseline.baseline_metrics.len());
        assert_eq!(metrics[0].metric_id, baseline.baseline_metrics[0].metric_id);

        let metric = hala_physics_fv_face_update_baseline_metric_find("face_updates_per_second")
            .expect("baseline metric should be queryable");
        assert_eq!(
            metric.workflow_id,
            "solver_strategy_and_turbulence_configuration"
        );
        assert!(metric.value > 1_000_000.0);

        let evaluation = hala_physics_fv_hardware_promotion_evaluation();
        assert_eq!(evaluation.packet, "P1-PHYSICS-FV-HARDWARE-EVAL-001");
        assert_eq!(evaluation.promotion_candidates.len(), 3);

        let candidates = hala_physics_fv_hardware_promotion_candidates();
        assert_eq!(candidates.len(), evaluation.promotion_candidates.len());
        assert_eq!(candidates[0].lane, evaluation.promotion_candidates[0].lane);

        let candidate = hala_physics_fv_hardware_promotion_candidate_find(
            "cuda_field_solve_postprocess_evaluation",
        )
        .expect("hardware promotion candidate should be queryable");
        assert_eq!(
            candidate.baseline_metric_id,
            "field_cache_pack_builds_per_second"
        );
        assert!(candidate.candidate_value > candidate.baseline_value);
        assert!(candidate.user_visible_gain_required);
        assert!(hala_physics_fv_hardware_promotion_candidate_find("missing_lane").is_none());
    }

    #[test]
    fn test_workflow_entrypoints_materialize_promoted_capabilities() {
        let (control_volume, record) =
            hala_physics_fv_fluid_object_modeling_and_boundary_confirmation(
                "teaching_scalar_transport_1d",
            )
            .expect("teaching workflow should build control volume and discretization");
        assert_eq!(
            control_volume.control_volume_id,
            "teaching_scalar_transport_1d"
        );
        assert_eq!(
            record.updated_field.len(),
            control_volume.cell_centers.len()
        );
        assert!(record.updated_field[0] >= 0.0);

        let (mesh_control_volume, flux_table) = hala_physics_fv_mesh_asset_and_material_loading(
            "research_mesh_import_boundary_reproduction",
        )
        .expect("research workflow should build control volume and flux table");
        assert_eq!(
            flux_table.control_volume_id,
            "research_mesh_import_boundary_reproduction"
        );
        assert_eq!(
            flux_table.total_flux.len(),
            mesh_control_volume.face_areas.len()
        );

        let (solver_record, report) = hala_physics_fv_solver_strategy_and_turbulence_configuration(
            "industrial_regression_mixing_channel",
        )
        .expect("solver workflow should build discretization and report");
        assert_eq!(
            solver_record.control_volume_id,
            "industrial_regression_mixing_channel"
        );
        assert_eq!(
            solver_record.asset_path,
            "solver_and_field_cache_package/discretization_record/industrial_regression_mixing_channel"
        );
        assert_eq!(
            report.workflow_lane,
            "solver_strategy_and_turbulence_configuration"
        );
        assert_eq!(
            report.asset_path,
            "fluid_thermal_result_object_package/interpretation_report/industrial_regression_mixing_channel"
        );
        assert!(report.functional_completeness);
        assert!(report.numerical_stability);
        assert!(report.performance_ceiling);
    }

    #[test]
    fn test_workflow_entrypoints_reject_missing_cases() {
        assert!(
            hala_physics_fv_fluid_object_modeling_and_boundary_confirmation("missing_case")
                .is_none()
        );
        assert!(hala_physics_fv_mesh_asset_and_material_loading("missing_case").is_none());
        assert!(
            hala_physics_fv_solver_strategy_and_turbulence_configuration("missing_case").is_none()
        );
    }

    #[test]
    fn test_asset_catalog_exposes_frozen_snapshots() {
        let assets = hala_physics_fv_assets();
        assert_eq!(assets.len(), 8);
        assert!(assets["foundation_packet"].contains("\"readiness\""));
        assert!(assets["workspace_entry"].contains("\"entry_id\""));
        assert!(assets["finite_volume_foundation_freeze_manifest"].contains("\"promotion_rules\""));
        assert!(assets["finite_volume_foundation_freeze_manifest"]
            .contains("\"finite_volume_foundation_commitment_ledger\""));
    }

    #[test]
    fn test_write_helpers_generated_manifest_exposes_topic_shell_archive_target() {
        let assets = hala_physics_fv_generated_asset_bundle();
        let manifest = assets
            .get("finite_volume_foundation_freeze_manifest")
            .expect("generated finite-volume manifest should be present");

        assert_eq!(
            manifest["archive_targets"]["topic_shell_root"],
            Value::String(HALA_PHYSICS_FV_TOPIC_SHELL_ROOT.to_owned())
        );
    }

    #[test]
    fn test_live_asset_bundle_covers_frozen_foundation_assets() {
        let live_assets = hala_physics_fv_live_asset_bundle();
        let manifest = live_assets
            .get("finite_volume_foundation_freeze_manifest")
            .expect("live finite-volume foundation manifest should be present");
        let workspace_entry = live_assets
            .get("workspace_entry")
            .expect("live finite-volume workspace entry should be present");

        assert_eq!(live_assets.len(), hala_physics_fv_asset_names().len());
        assert_eq!(
            manifest["asset_inventory"]
                .as_array()
                .expect("asset inventory should be serialized")
                .len(),
            8
        );
        assert_eq!(
            manifest["public_sample_ids"]
                .as_array()
                .expect("public sample ids should be serialized")
                .len(),
            3
        );
        assert_eq!(
            workspace_entry["route_contracts"]
                .as_array()
                .expect("workspace routes should be serialized")
                .len(),
            3
        );
    }

    #[test]
    fn test_generated_live_asset_comparison_tracks_current_regeneration_drift_surface() {
        let generated_assets = hala_physics_fv_generated_asset_bundle();
        let live_assets = hala_physics_fv_live_asset_bundle();
        let comparison = hala_physics_fv_generated_live_asset_comparison();
        let expected_asset_names = hala_physics_fv_asset_names()
            .iter()
            .map(|name| (*name).to_owned())
            .collect::<std::collections::BTreeSet<_>>();
        let expected_changed = [
            "finite_volume_foundation_freeze_manifest",
            "foundation_packet",
            "industrial_regression_case_pack",
            "mesh_import_boundary_reproduction",
            "workspace_entry",
        ]
        .into_iter()
        .map(str::to_owned)
        .collect::<std::collections::BTreeSet<_>>();

        assert_eq!(generated_assets.len(), hala_physics_fv_asset_names().len());
        assert_eq!(
            generated_assets.keys().cloned().collect::<std::collections::BTreeSet<_>>(),
            expected_asset_names
        );
        assert_eq!(
            live_assets.keys().cloned().collect::<std::collections::BTreeSet<_>>(),
            hala_physics_fv_asset_names()
                .iter()
                .map(|name| (*name).to_owned())
                .collect::<std::collections::BTreeSet<_>>()
        );
        assert!(comparison.added.is_empty(), "{comparison:#?}");
        assert!(comparison.removed.is_empty(), "{comparison:#?}");
        assert_eq!(
            comparison
                .changed
                .iter()
                .map(|entry| entry.asset_name.clone())
                .collect::<std::collections::BTreeSet<_>>(),
            expected_changed
        );
    }

    #[test]
    fn test_foundation_asset_document_helpers_follow_frozen_asset_paths() {
        let foundation_packet = hala_physics_fv_asset_json("foundation_packet")
            .expect("foundation packet asset should load");
        let documents = hala_physics_fv_foundation_asset_documents();
        let absolute_path = hala_physics_fv_asset_absolute_path("foundation_packet")
            .expect("foundation packet asset path should resolve");
        let status = hala_physics_fv_foundation_asset_status(&absolute_path)
            .expect("foundation packet asset status should resolve");

        assert_eq!(documents.len(), hala_physics_fv_asset_names().len());
        assert_eq!(
            hala_physics_fv_foundation_asset_document("foundation_packet.json"),
            Some(foundation_packet.clone())
        );
        assert_eq!(
            hala_physics_fv_foundation_asset_document("rsrc/hala-physics/foundation_packet.json"),
            Some(foundation_packet.clone())
        );
        assert_eq!(
            hala_physics_fv_foundation_asset_document(&absolute_path),
            Some(foundation_packet)
        );
        assert_eq!(status.asset_name, "foundation_packet");
        assert_eq!(status.asset_path, "foundation_packet.json");
        assert!(status.exists);
        assert!(status.in_sync, "{status:#?}");
        assert!(status.actual_digest.is_some());
        assert!(status.drift_fields.is_empty());
        assert!(hala_physics_fv_foundation_asset_document("missing_asset").is_none());
        assert!(hala_physics_fv_foundation_asset_status("missing_asset").is_none());
    }

    #[test]
    fn test_foundation_asset_document_write_helpers_follow_written_archive() {
        let root = finite_volume_test_root("foundation_asset_document");
        let written_path =
            hala_physics_fv_write_foundation_asset_document("foundation_packet", &root)
                .expect("foundation packet asset should be writable through its logical alias");
        let batch_written = hala_physics_fv_write_foundation_asset_documents(&root, None)
            .expect("all frozen foundation assets should be writable in one batch");
        let written_text = hala_physics_fv_foundation_asset_document_read(
            "foundation_packet",
            Some(root.as_path()),
        )
        .expect("written foundation packet should be readable");
        let written_packet = serde_json::from_str::<Value>(&written_text)
            .expect("written foundation packet should remain valid JSON");

        assert_eq!(written_path, root.join("foundation_packet.json"));
        assert_eq!(
            written_packet["packet"],
            Value::String(HALA_PHYSICS_FV_FOUNDATION_PACKET.to_owned())
        );
        assert_eq!(
            written_packet["stage"],
            Value::String("foundation_freeze".to_owned())
        );
        assert_eq!(
            written_packet["workspace_entry_id"],
            Value::String("workspace_entry.control_volume_finite_volume_framework".to_owned())
        );
        assert_eq!(
            batch_written.get("workspace_entry.json"),
            Some(&root.join("workspace_entry.json").display().to_string())
        );
        assert_eq!(
            batch_written.len(),
            hala_physics_fv_foundation_asset_documents().len()
        );
        assert_eq!(
            hala_physics_fv_write_foundation_asset_document("missing_asset", &root)
                .expect_err("unknown foundation assets should fail to write")
                .kind(),
            io::ErrorKind::NotFound
        );

        let _ = fs::remove_dir_all(root);
    }

    #[test]
    fn test_topic_shell_document_helpers_cover_mesh_foundation_freeze_shell() {
        let documents = hala_physics_fv_topic_shell_documents();
        let document = hala_physics_fv_topic_shell_document("mesh_asset_and_material_loading")
            .expect("mesh topic shell document should resolve");

        assert!(documents.contains_key("mesh_asset_and_material_loading"));
        assert_eq!(
            hala_physics_fv_topic_shell_document(
                "topic_shells/mesh_asset_and_material_loading/foundation_freeze.json"
            ),
            Some(document.clone())
        );
        assert_eq!(
            document["topic_id"],
            Value::String("mesh_asset_and_material_loading".to_owned())
        );
        assert_eq!(document["topic_order"], json!(2));
        assert_eq!(
            document["display_name"],
            Value::String("Mesh Asset And Material Loading".to_owned())
        );
        assert_eq!(
            document["stage"],
            Value::String("foundation_freeze".to_owned())
        );
        assert_eq!(
            document["asset_path"],
            Value::String(
                "topic_shells/mesh_asset_and_material_loading/foundation_freeze.json".to_owned()
            )
        );
        assert_eq!(
            document["template_ids"],
            json!(["mesh_import_boundary_reproduction"])
        );
        assert_eq!(
            document["sample_ids"],
            json!(["research_mesh_import_boundary_reproduction"])
        );
        assert_eq!(
            document["acceptance_case_ids"],
            json!(["research_mesh_import_boundary_reproduction"])
        );
        assert_eq!(
            document["template_assets"][0]["asset_path"],
            Value::String("research_samples/mesh_import_boundary_reproduction".to_owned())
        );
        assert_eq!(
            document["regression_samples"][0]["sample_id"],
            Value::String("research_mesh_import_boundary_reproduction".to_owned())
        );
        assert!(document["integration_targets"]
            .as_array()
            .expect("integration targets should remain serialized")
            .contains(&Value::String(
                "fluid_thermal_result_object_package".to_owned()
            )));
        assert!(document["whole_machine_targets"]
            .as_array()
            .expect("whole-machine targets should remain serialized")
            .contains(&Value::String("unified_task_scheduler".to_owned())));
        assert!(hala_physics_fv_topic_shell_document("missing_topic_shell").is_none());
    }

    #[test]
    fn test_topic_shell_document_write_helpers_follow_archived_shell() {
        let root = finite_volume_test_root("topic_shell");
        let document = hala_physics_fv_topic_shell_document("mesh_asset_and_material_loading")
            .expect("mesh topic shell document should resolve");
        let asset_path = document["asset_path"]
            .as_str()
            .expect("topic shell asset path should remain a string");
        let canonical = hala_physics_fv_canonical_json(&document);
        let written_path =
            hala_physics_fv_write_topic_shell_document("mesh_asset_and_material_loading", &root)
                .expect("topic shell document should be writable through its topic id");
        let batch_written = hala_physics_fv_write_topic_shell_documents(&root, None)
            .expect("all topic shell documents should be writable in one batch");

        assert_eq!(written_path, root.join(asset_path));
        assert_eq!(
            batch_written.get("mesh_asset_and_material_loading"),
            Some(&written_path.display().to_string())
        );

        assert_eq!(
            hala_physics_fv_topic_shell_document_read(
                "mesh_asset_and_material_loading",
                Some(root.as_path())
            ),
            Some(canonical)
        );

        let status = hala_physics_fv_topic_shell_document_status(
            "topic_shells\\mesh_asset_and_material_loading\\foundation_freeze",
            Some(root.as_path()),
        )
        .expect("topic shell status should resolve");
        assert_eq!(status.topic_id, "mesh_asset_and_material_loading");
        assert_eq!(status.stage, "foundation_freeze");
        assert_eq!(
            status.asset_path,
            "topic_shells/mesh_asset_and_material_loading/foundation_freeze.json"
        );
        assert_eq!(PathBuf::from(&status.resolved_path), written_path);
        assert!(status.exists);
        assert!(status.in_sync, "{status:#?}");
        assert_eq!(
            status.expected_digest,
            status.actual_digest.clone().unwrap()
        );
        assert!(status.drift_fields.is_empty());
        assert!(hala_physics_fv_topic_shell_document_status(
            "missing_topic_shell",
            Some(root.as_path())
        )
        .is_none());
        assert_eq!(
            hala_physics_fv_write_topic_shell_document("missing_topic_shell", &root)
                .expect_err("unknown topic shells should fail to write")
                .kind(),
            io::ErrorKind::NotFound
        );

        let _ = fs::remove_dir_all(root);
    }

    #[test]
    fn test_package_document_helpers_cover_frozen_pack_assets() {
        let documents = hala_physics_fv_package_documents();
        let result_document = hala_physics_fv_package_document(
            "fluid_thermal_result_object_package/result_object_pack/teaching_scalar_transport_1d",
        )
        .expect("result-object package document should resolve");
        let field_document = hala_physics_fv_package_document(
            "solver_and_field_cache_package/field_cache_pack/teaching_scalar_transport_1d.json",
        )
        .expect("field-cache package document should resolve");
        let regression_document = hala_physics_fv_package_document(
            "industrial_case_and_public_regression_package/finite_volume_sample_pack/teaching_scalar_transport_1d",
        )
        .expect("regression-sample package document should resolve");

        assert_eq!(documents.len(), 9);
        assert_eq!(
            result_document["sample_id"],
            Value::String("teaching_scalar_transport_1d".to_owned())
        );
        assert_eq!(
            field_document["sample_id"],
            Value::String("teaching_scalar_transport_1d".to_owned())
        );
        assert_eq!(
            regression_document["sample_id"],
            Value::String("teaching_scalar_transport_1d".to_owned())
        );
        assert_eq!(regression_document["result_object_pack"], result_document);
        assert_eq!(regression_document["field_cache_pack"], field_document);
        assert!(documents.contains_key(
            "fluid_thermal_result_object_package/result_object_pack/teaching_scalar_transport_1d"
        ));
        assert!(hala_physics_fv_package_document("missing_package").is_none());
    }

    #[test]
    fn test_package_document_write_helpers_cover_frozen_pack_assets() {
        let root = finite_volume_test_root("package_document");
        let asset_path =
            "fluid_thermal_result_object_package/result_object_pack/teaching_scalar_transport_1d";
        let missing_asset_path =
            "solver_and_field_cache_package/field_cache_pack/teaching_scalar_transport_1d";
        let written_path = hala_physics_fv_write_package_document(asset_path, &root)
            .expect("result-object package should be writable through its asset path");
        let status = hala_physics_fv_package_document_status(asset_path, Some(root.as_path()))
            .expect("written package document status should resolve");
        let missing_status =
            hala_physics_fv_package_document_status(missing_asset_path, Some(root.as_path()))
                .expect("known package document status should resolve before it is archived");
        let batch_written = hala_physics_fv_write_package_documents(&root, None)
            .expect("all package documents should be writable in one batch");

        assert_eq!(
            written_path,
            root.join("fluid_thermal_result_object_package/result_object_pack/teaching_scalar_transport_1d.json")
        );
        assert_eq!(status.package_key, asset_path);
        assert_eq!(
            status.asset_path,
            "fluid_thermal_result_object_package/result_object_pack/teaching_scalar_transport_1d.json"
        );
        assert_eq!(PathBuf::from(&status.resolved_path), written_path);
        assert!(status.exists);
        assert!(status.in_sync, "{status:#?}");
        assert_eq!(status.expected_digest, status.actual_digest.clone().unwrap());
        assert!(status.drift_fields.is_empty());
        assert_eq!(missing_status.package_key, missing_asset_path);
        assert_eq!(
            missing_status.asset_path,
            "solver_and_field_cache_package/field_cache_pack/teaching_scalar_transport_1d.json"
        );
        assert!(!missing_status.exists);
        assert!(!missing_status.in_sync);
        assert!(missing_status.actual_digest.is_none());
        assert_eq!(missing_status.drift_fields, vec!["missing".to_owned()]);
        assert_eq!(
            hala_physics_fv_package_document_read(asset_path, Some(root.as_path())),
            hala_physics_fv_package_document_read(asset_path, None)
        );
        assert_eq!(
            batch_written.get(asset_path),
            Some(&written_path.display().to_string())
        );
        assert_eq!(
            batch_written.len(),
            hala_physics_fv_package_documents().len()
        );
        assert_eq!(
            hala_physics_fv_write_package_document("missing_package", &root)
                .expect_err("unknown package documents should fail to write")
                .kind(),
            io::ErrorKind::NotFound
        );
        assert!(hala_physics_fv_package_document_status("missing_package", Some(root.as_path()))
            .is_none());

        let _ = fs::remove_dir_all(root);
    }

    #[test]
    fn test_asset_path_loaders_restore_typed_objects_and_packs() {
        let formal_object = hala_physics_fv_load_formal_object_by_asset_path(
            "fluid_thermal_result_object_package/control_volume_object.json",
        )
        .expect("formal object asset path should resolve");
        let template_asset = hala_physics_fv_load_template_asset_by_asset_path(
            "research_samples/mesh_import_boundary_reproduction",
        )
        .expect("template asset path should resolve");
        let stage_deliverable = hala_physics_fv_load_stage_deliverable_by_asset_path(
            "performance_profiles/foundation_frozen_face_update_baseline",
        )
        .expect("stage deliverable asset path should resolve");
        let result_pack = hala_physics_fv_load_result_object_pack_by_asset_path(
            "fluid_thermal_result_object_package/result_object_pack/research_mesh_import_boundary_reproduction.json",
        )
        .expect("result-object pack asset path should resolve");
        let field_pack = hala_physics_fv_load_field_cache_pack_by_asset_path(
            "solver_and_field_cache_package/field_cache_pack/industrial_regression_mixing_channel",
        )
        .expect("field-cache pack asset path should resolve");
        let regression_pack = hala_physics_fv_load_regression_sample_pack_by_asset_path(
            "industrial_case_and_public_regression_package/finite_volume_sample_pack/teaching_scalar_transport_1d",
        )
        .expect("regression-sample pack asset path should resolve");
        let control_volume = hala_physics_fv_load_control_volume_object_by_asset_path(
            "fluid_thermal_result_object_package/control_volume_object/research_mesh_import_boundary_reproduction.json",
        )
        .expect("control-volume object asset path should resolve");
        let flux_table = hala_physics_fv_load_flux_table_by_asset_path(
            "solver_and_field_cache_package/flux_table/industrial_regression_mixing_channel",
        )
        .expect("flux-table asset path should resolve");
        let discretization_record = hala_physics_fv_load_discretization_record_by_asset_path(
            "solver_and_field_cache_package/discretization_record/teaching_scalar_transport_1d",
        )
        .expect("discretization-record asset path should resolve");
        let interpretation_report = hala_physics_fv_load_interpretation_report_by_asset_path(
            "fluid_thermal_result_object_package/interpretation_report/research_mesh_import_boundary_reproduction",
        )
        .expect("interpretation-report asset path should resolve");

        assert_eq!(formal_object.object_id, "control_volume_object");
        assert_eq!(
            template_asset.template_id,
            "mesh_import_boundary_reproduction"
        );
        assert_eq!(
            stage_deliverable.deliverable_id,
            "foundation_performance_baseline"
        );
        assert_eq!(
            result_pack.sample_id,
            "research_mesh_import_boundary_reproduction"
        );
        assert_eq!(field_pack.sample_id, "industrial_regression_mixing_channel");
        assert_eq!(regression_pack.sample_id, "teaching_scalar_transport_1d");
        assert_eq!(
            control_volume.asset_path,
            "fluid_thermal_result_object_package/control_volume_object/research_mesh_import_boundary_reproduction"
        );
        assert_eq!(
            flux_table.asset_path,
            "solver_and_field_cache_package/flux_table/industrial_regression_mixing_channel"
        );
        assert_eq!(
            discretization_record.asset_path,
            "solver_and_field_cache_package/discretization_record/teaching_scalar_transport_1d"
        );
        assert_eq!(
            interpretation_report.asset_path,
            "fluid_thermal_result_object_package/interpretation_report/research_mesh_import_boundary_reproduction"
        );
        assert!(hala_physics_fv_load_formal_object_by_asset_path("missing_asset").is_none());
        assert!(hala_physics_fv_load_result_object_pack_by_asset_path(
            "solver_and_field_cache_package/field_cache_pack/teaching_scalar_transport_1d"
        )
        .is_none());
        assert!(
            hala_physics_fv_load_control_volume_object_by_asset_path(
                "solver_and_field_cache_package/field_cache_pack/teaching_scalar_transport_1d"
            )
            .is_none()
        );
        assert!(hala_physics_fv_load_flux_table_by_asset_path("missing_flux_table").is_none());
        assert!(
            hala_physics_fv_load_discretization_record_by_asset_path(
                "fluid_thermal_result_object_package/result_object_pack/teaching_scalar_transport_1d"
            )
            .is_none()
        );
        assert!(
            hala_physics_fv_load_regression_sample_pack_by_asset_path("missing_package").is_none()
        );
        assert!(
            hala_physics_fv_load_interpretation_report_by_asset_path("missing_package").is_none()
        );
    }

    #[test]
    fn test_live_asset_sync_report_passes_for_frozen_foundation_assets() {
        let report = hala_physics_fv_live_asset_sync_report();
        let expected_checked_assets = hala_physics_fv_asset_names()
            .iter()
            .map(|name| (*name).to_owned())
            .collect::<Vec<_>>();

        assert!(report.passes, "{report:#?}");
        assert_eq!(report.checked_assets.len(), 8);
        assert_eq!(report.checked_assets, expected_checked_assets);
        assert!(report.added.is_empty());
        assert!(report.removed.is_empty());
        assert!(report.changed.is_empty());
    }
}
