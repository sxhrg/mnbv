//! HaLa Circuit — Circuit analysis, SPICE-like simulation

use std::f64::consts::PI;
use std::fs;
use std::io::{self, ErrorKind};
use std::path::{Path, PathBuf};

pub const HALA_CIRCUIT_FOUNDATION_PACKET_ID: &str = "P1-CIRCUIT-SCHEMATIC-001";
pub const HALA_CIRCUIT_FOUNDATION_VERSION_TAG: &str = "hala.circuit.foundation.v1";
pub const HALA_CIRCUIT_FORMAL_OBJECT_SCHEMA_TAG: &str = "hala.circuit.schematic.v1";
pub const HALA_CIRCUIT_WORKSPACE_ENTRY_ID: &str =
    "workspace_entry.circuit_schematic_modeling_foundation";
pub const HALA_CIRCUIT_FOUNDATION_ASSET_IDS: [&str; 10] = [
    "foundation_packet",
    "foundation_workspace_entry",
    "teaching_voltage_divider",
    "device_library_rc_filter_repro",
    "solver_condition_lc_startup",
    "schematic_boundary_confirmation_contract",
    "device_library_loading_contract",
    "solver_condition_setup_contract",
    "external_reference_exit",
    "hardware_promotion_evaluation",
];

pub const HALA_CIRCUIT_FROZEN_OBJECTS: [&str; 4] = [
    "schematic_object",
    "connection_topology_table",
    "layout_record",
    "explanation_card",
];
pub const HALA_CIRCUIT_PUBLIC_CAPABILITIES: [&str; 10] = [
    "formal_schematic_object",
    "formal_connection_topology_table",
    "formal_layout_record",
    "formal_explanation_card",
    "official_result_object_package",
    "official_netlist_solver_cache_package",
    "official_regression_sample_package",
    "stable_json_asset_import_export",
    "frozen_stage_acceptance_evidence",
    "workspace_scheduler_project_entrypoints",
];
pub const HALA_CIRCUIT_INTERNAL_VALIDATION_CAPABILITIES: [&str; 7] = [
    "ltspice_workflow_reference_lane",
    "pspice_capability_threshold_lane",
    "simscape_result_interpretation_lane",
    "avx2_transient_small_signal_evaluation",
    "avx512_parameter_scan_and_monte_carlo_evaluation",
    "cuda_parameter_scan_and_waveform_postprocess_evaluation",
    "external_bridge_exit_plan",
];
pub const HALA_CIRCUIT_RUNTIME_ALIGNMENT: [&str; 5] = [
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
];
pub const HALA_CIRCUIT_INTEGRATION_TARGETS: [&str; 3] =
    ["desktop_shell.workspace", "task_scheduler", "project_space"];
pub const HALA_CIRCUIT_REFERENCE_PROFILES: [&str; 3] = [
    "ltspice_workflow_reference",
    "pspice_capability_threshold",
    "matlab_simscape_electrical_result_interpretation_threshold",
];
pub const HALA_CIRCUIT_ASSET_PATHS: [&str; 10] = [
    "rsrc/hala-circuit/assets/schematic_modeling_foundation_freeze.json",
    "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
    "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
    "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
    "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
    "rsrc/hala-circuit/templates/schematic_boundary_confirmation_contract.json",
    "rsrc/hala-circuit/templates/device_library_loading_contract.json",
    "rsrc/hala-circuit/templates/solver_condition_setup_contract.json",
    "rsrc/hala-circuit/bridge-plans/external_reference_exit.json",
    "rsrc/hala-circuit/performance-profiles/hardware_promotion_evaluation.json",
];
pub const HALA_CIRCUIT_HARDWARE_EVALUATION_LANES: [&str; 3] = [
    "avx2_transient_small_signal_evaluation",
    "avx512_parameter_scan_and_monte_carlo_evaluation",
    "cuda_parameter_scan_and_waveform_postprocess_evaluation",
];
pub const HALA_CIRCUIT_SCHEMATIC_OBJECT_ASSET_PATH: &str =
    "circuit_result_object_package/schematic_object";
pub const HALA_CIRCUIT_TOPOLOGY_TABLE_ASSET_PATH: &str =
    "netlist_solver_cache_package/connection_topology_table";
pub const HALA_CIRCUIT_LAYOUT_RECORD_ASSET_PATH: &str =
    "circuit_result_object_package/layout_record";
pub const HALA_CIRCUIT_EXPLANATION_CARD_ASSET_PATH: &str =
    "circuit_result_object_package/explanation_card";
pub const HALA_CIRCUIT_SOLVER_CONDITION_SNAPSHOT_ASSET_PATH: &str =
    "netlist_solver_cache_package/solver_condition_snapshot";
pub const HALA_CIRCUIT_FORMAL_ASSET_SHARED_PATHS: [&str; 6] = [
    HALA_CIRCUIT_SCHEMATIC_OBJECT_ASSET_PATH,
    HALA_CIRCUIT_TOPOLOGY_TABLE_ASSET_PATH,
    HALA_CIRCUIT_LAYOUT_RECORD_ASSET_PATH,
    HALA_CIRCUIT_EXPLANATION_CARD_ASSET_PATH,
    HALA_CIRCUIT_SOLVER_CONDITION_SNAPSHOT_ASSET_PATH,
    "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
];

const HALA_CIRCUIT_WORKFLOW_ALL: [&str; 3] = [
    "circuit_object_modeling_and_system_boundary_confirmation",
    "device_and_netlist_asset_loading",
    "solver_strategy_and_operating_condition_configuration",
];
const HALA_CIRCUIT_SOLVER_ONLY_WORKFLOWS: [&str; 1] =
    ["solver_strategy_and_operating_condition_configuration"];
const HALA_CIRCUIT_MODELING_AND_DEVICE_WORKFLOWS: [&str; 2] = [
    "circuit_object_modeling_and_system_boundary_confirmation",
    "device_and_netlist_asset_loading",
];
const HALA_CIRCUIT_DEVICE_AND_SOLVER_WORKFLOWS: [&str; 2] = [
    "device_and_netlist_asset_loading",
    "solver_strategy_and_operating_condition_configuration",
];
const HALA_CIRCUIT_DEVICE_ONLY_WORKFLOWS: [&str; 1] = ["device_and_netlist_asset_loading"];
const HALA_CIRCUIT_DESKTOP_AND_PROJECT_TARGETS: [&str; 2] =
    ["desktop_shell.workspace", "project_space"];
const HALA_CIRCUIT_SCHEDULER_ONLY_TARGETS: [&str; 1] = ["task_scheduler"];
const HALA_CIRCUIT_PROJECT_ONLY_TARGETS: [&str; 1] = ["project_space"];
const HALA_CIRCUIT_NO_INTEGRATION_TARGETS: [&str; 0] = [];
const HALA_CIRCUIT_NO_DERIVED_OUTPUTS: [&str; 0] = [];
const HALA_CIRCUIT_SOLVER_DERIVED_OUTPUTS: [&str; 1] =
    ["netlist_solver_cache_package/solver_condition_snapshot"];
const HALA_CIRCUIT_ACCEPTANCE_EVIDENCE_ASSETS: [&str; 3] = [
    "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
    "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
    "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
];
const HALA_CIRCUIT_ACCEPTANCE_EVIDENCE_WITH_HARDWARE: [&str; 4] = [
    "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
    "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
    "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
    "rsrc/hala-circuit/performance-profiles/hardware_promotion_evaluation.json",
];
const HALA_CIRCUIT_PUBLIC_WORKFLOW_SERVICE_EVIDENCE: [&str; 6] = [
    "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
    "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
    "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
    "rsrc/hala-circuit/templates/schematic_boundary_confirmation_contract.json",
    "rsrc/hala-circuit/templates/device_library_loading_contract.json",
    "rsrc/hala-circuit/templates/solver_condition_setup_contract.json",
];
const HALA_CIRCUIT_RESULT_OBJECT_PACKAGE_EVIDENCE: [&str; 2] = [
    "circuit_result_object_package",
    "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
];
const HALA_CIRCUIT_NETLIST_SOLVER_CACHE_PACKAGE_EVIDENCE: [&str; 2] = [
    "netlist_solver_cache_package",
    "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
];
const HALA_CIRCUIT_REGRESSION_SAMPLE_PACKAGE_EVIDENCE: [&str; 4] = [
    "industry_case_regression_sample_package",
    "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
    "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
    "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
];
const HALA_CIRCUIT_STABLE_JSON_ASSET_EVIDENCE: [&str; 4] = [
    "rsrc/hala-circuit/assets/schematic_modeling_foundation_freeze.json",
    "rsrc/hala-circuit/templates/schematic_boundary_confirmation_contract.json",
    "rsrc/hala-circuit/templates/device_library_loading_contract.json",
    "rsrc/hala-circuit/templates/solver_condition_setup_contract.json",
];
const HALA_CIRCUIT_WORKSPACE_ENTRYPOINT_EVIDENCE: [&str; 1] =
    ["rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json"];
const HALA_CIRCUIT_LTSPICE_REFERENCE_LANE_EVIDENCE: [&str; 2] = [
    "rsrc/hala-circuit/templates/schematic_boundary_confirmation_contract.json",
    "rsrc/hala-circuit/bridge-plans/external_reference_exit.json",
];
const HALA_CIRCUIT_PSPICE_THRESHOLD_LANE_EVIDENCE: [&str; 2] = [
    "rsrc/hala-circuit/templates/device_library_loading_contract.json",
    "rsrc/hala-circuit/performance-profiles/hardware_promotion_evaluation.json",
];
const HALA_CIRCUIT_SIMSCAPE_INTERPRETATION_LANE_EVIDENCE: [&str; 1] =
    ["rsrc/hala-circuit/templates/solver_condition_setup_contract.json"];
const HALA_CIRCUIT_HARDWARE_PROMOTION_LANE_EVIDENCE: [&str; 1] =
    ["rsrc/hala-circuit/performance-profiles/hardware_promotion_evaluation.json"];
const HALA_CIRCUIT_EXTERNAL_BRIDGE_EXIT_PLAN_EVIDENCE: [&str; 2] = [
    "rsrc/hala-circuit/bridge-plans/external_reference_exit.json",
    "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
];
const HALA_CIRCUIT_FORMAL_OBJECT_EVIDENCE: [&str; 4] = [
    "circuit_result_object_package/schematic_object",
    "netlist_solver_cache_package/connection_topology_table",
    "circuit_result_object_package/layout_record",
    "circuit_result_object_package/explanation_card",
];
const HALA_CIRCUIT_FORMAL_CARRIER_EVIDENCE: [&str; 3] = [
    "circuit_result_object_package",
    "netlist_solver_cache_package",
    "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
];
const HALA_CIRCUIT_DESKTOP_ROUTE_TAGS: [&str; 3] = [
    "workspace_entry_ready",
    "formal_objects_frozen",
    "public_mainline",
];
const HALA_CIRCUIT_SCHEDULER_ROUTE_TAGS: [&str; 3] = [
    "scheduler_entry_ready",
    "formal_objects_frozen",
    "public_mainline",
];
const HALA_CIRCUIT_PROJECT_ROUTE_TAGS: [&str; 3] = [
    "project_entry_ready",
    "public_sample_ready",
    "public_mainline",
];
const HALA_CIRCUIT_STAGE_DELIVERABLE_PUBLIC_AUDIENCE: [&str; 2] = [
    "circuit_algorithm_engineer",
    "circuit_application_researcher",
];
const HALA_CIRCUIT_STAGE_DELIVERABLE_ENGINEERING_AUDIENCE: [&str; 1] =
    ["circuit_algorithm_engineer"];

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaCircuitStage {
    FoundationFrozen,
    FirstUsableCapability,
    CrossModuleCoordination,
    PerformanceClosure,
}

impl HalaCircuitStage {
    pub const fn as_str(self) -> &'static str {
        match self {
            Self::FoundationFrozen => "foundation_frozen",
            Self::FirstUsableCapability => "first_usable_capability",
            Self::CrossModuleCoordination => "cross_module_coordination",
            Self::PerformanceClosure => "performance_closure",
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaCircuitCommitmentLevel {
    PublicMainline,
    InternalValidation,
}

impl HalaCircuitCommitmentLevel {
    pub const fn as_str(self) -> &'static str {
        match self {
            Self::PublicMainline => "public_mainline",
            Self::InternalValidation => "internal_validation",
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaCircuitCapabilityCommitment {
    pub capability_id: &'static str,
    pub summary: &'static str,
    pub commitment: HalaCircuitCommitmentLevel,
    pub current_stage: HalaCircuitStage,
    pub promotion_stage: HalaCircuitStage,
    pub related_workflows: &'static [&'static str],
    pub acceptance_evidence: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub promotion_condition: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaCircuitGateDimension {
    FunctionalCompleteness,
    NumericalStability,
    PerformanceCeiling,
}

impl HalaCircuitGateDimension {
    pub const fn as_str(self) -> &'static str {
        match self {
            Self::FunctionalCompleteness => "functional_completeness",
            Self::NumericalStability => "numerical_stability",
            Self::PerformanceCeiling => "performance_ceiling",
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaCircuitFormalObject {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaCircuitCommitmentLevel,
    pub required_by_workflows: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub schema_version: u32,
    pub version_tag: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaCircuitFormalObjectSemantic {
    pub object_id: &'static str,
    pub schema_version: &'static str,
    pub version_tag: &'static str,
    pub payload_fields: &'static [&'static str],
    pub workflow_roles: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub runtime_alignment: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaCircuitParameterSemantic {
    pub family_id: &'static str,
    pub component_kinds: &'static [&'static str],
    pub parameter_keys: &'static [&'static str],
    pub unit_policy: &'static str,
    pub default_policy: &'static str,
    pub result_interpretation: &'static str,
    pub required_workflows: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaCircuitFormalAssetPack {
    pub pack_id: &'static str,
    pub asset_path: &'static str,
    pub contained_assets: &'static [&'static str],
    pub carrier_objects: &'static [&'static str],
    pub reuse_workflows: &'static [&'static str],
    pub commitment: HalaCircuitCommitmentLevel,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaCircuitWorkflowContract {
    pub workflow_id: &'static str,
    pub display_name: &'static str,
    pub required_objects: &'static [&'static str],
    pub outputs: &'static [&'static str],
    pub derived_outputs: &'static [&'static str],
    pub commitment: HalaCircuitCommitmentLevel,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaCircuitAcceptanceGate {
    pub gate_id: &'static str,
    pub dimension: HalaCircuitGateDimension,
    pub metric_id: &'static str,
    pub comparator: &'static str,
    pub threshold: f64,
    pub unit: &'static str,
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaCircuitAcceptanceThresholds {
    pub functional_threshold: f64,
    pub numerical_threshold: f64,
    pub performance_threshold: f64,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaCircuitAcceptanceCase {
    pub case_id: &'static str,
    pub scenario: &'static str,
    pub workflow_id: &'static str,
    pub bundle_name: &'static str,
    pub asset_path: &'static str,
    pub required_objects: &'static [&'static str],
    pub thresholds: HalaCircuitAcceptanceThresholds,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaCircuitTemplateAsset {
    pub template_id: &'static str,
    pub scenario: &'static str,
    pub workflow_id: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaCircuitCommitmentLevel,
    pub reference_profile: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaCircuitPublicSamplePackage {
    pub sample_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub workflow_id: &'static str,
    pub bundle_name: &'static str,
    pub required_objects: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaCircuitWorkspaceRoute {
    pub route_id: &'static str,
    pub target: &'static str,
    pub entry_target: &'static str,
    pub package_id: &'static str,
    pub required_objects: &'static [&'static str],
    pub diagnostic_tags: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaCircuitAlignmentEntry {
    pub key: &'static str,
    pub value: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaCircuitSharedFoundationReusePoint {
    pub reuse_id: &'static str,
    pub foundation_owner: &'static str,
    pub alignment_key: &'static str,
    pub summary: &'static str,
    pub written_back_to: &'static str,
    pub reusable_artifacts: &'static [&'static str],
    pub consuming_workflows: &'static [&'static str],
    pub diagnostic_tags: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaCircuitExternalBridge {
    pub bridge_id: &'static str,
    pub upstream: &'static str,
    pub scope: &'static str,
    pub commitment: HalaCircuitCommitmentLevel,
    pub replacement_plan: &'static str,
    pub exit_condition: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaCircuitExternalBridgePolicy {
    pub bridge_scope: &'static str,
    pub replacement_phase: HalaCircuitStage,
    pub exit_evidence_asset: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaCircuitHardwarePromotionBaseline {
    pub path: &'static str,
    pub accepted_min_performance_score: f64,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaCircuitHardwarePromotionLane {
    pub lane_id: &'static str,
    pub scope: &'static str,
    pub promotion_rule: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaCircuitHardwarePromotionEvaluation {
    pub profile_id: &'static str,
    pub stage: HalaCircuitStage,
    pub topic: &'static str,
    pub baseline: HalaCircuitHardwarePromotionBaseline,
    pub promotion_lanes: &'static [HalaCircuitHardwarePromotionLane],
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaCircuitStageDeliverable {
    pub deliverable_id: &'static str,
    pub category: &'static str,
    pub asset_path: &'static str,
    pub stage: HalaCircuitStage,
    pub commitment: HalaCircuitCommitmentLevel,
    pub audience: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaCircuitDiagnosticSeverity {
    Info,
    Warning,
}

impl HalaCircuitDiagnosticSeverity {
    pub const fn as_str(self) -> &'static str {
        match self {
            Self::Info => "info",
            Self::Warning => "warning",
        }
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaCircuitAssetSyncDiagnostic {
    pub code: &'static str,
    pub severity: HalaCircuitDiagnosticSeverity,
    pub message: &'static str,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaCircuitAssetStatus {
    pub asset_id: &'static str,
    pub asset_path: &'static str,
    pub resolved_path: PathBuf,
    pub exists: bool,
    pub in_sync: bool,
    pub drift_fields: Vec<&'static str>,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaCircuitAssetSyncReport {
    pub root_path: PathBuf,
    pub checked_assets: usize,
    pub in_sync: bool,
    pub missing_assets: Vec<&'static str>,
    pub drifted_assets: Vec<&'static str>,
    pub asset_statuses: Vec<HalaCircuitAssetStatus>,
    pub diagnostics: Vec<HalaCircuitAssetSyncDiagnostic>,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaCircuitFormalAssetDocument {
    pub asset_path: String,
    pub resolved_path: PathBuf,
    pub document_text: String,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaCircuitDiagnosticContextEntry {
    pub key: &'static str,
    pub value: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaCircuitDiagnosticRecord {
    pub code: &'static str,
    pub severity: HalaCircuitDiagnosticSeverity,
    pub message: &'static str,
    pub context: &'static [HalaCircuitDiagnosticContextEntry],
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaCircuitAcceptanceMetric {
    pub metric_id: &'static str,
    pub value: f64,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaCircuitAcceptanceCaseReport {
    pub case: HalaCircuitAcceptanceCase,
    pub functional_score: f64,
    pub numerical_score: f64,
    pub performance_score: f64,
    pub failure_count: usize,
    pub diagnostics: &'static [HalaCircuitDiagnosticRecord],
    pub accepted: bool,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaCircuitAcceptanceEvaluation {
    pub metrics: &'static [HalaCircuitAcceptanceMetric],
    pub case_reports: &'static [HalaCircuitAcceptanceCaseReport],
    pub passed: bool,
    pub failing_gate_ids: &'static [&'static str],
    pub diagnostics: &'static [HalaCircuitDiagnosticRecord],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaCircuitAssetInventoryEntry {
    pub asset_path: &'static str,
    pub exists: bool,
    pub size_bytes: usize,
    pub sha256: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaCircuitFoundationContracts {
    pub packet: &'static str,
    pub stage: HalaCircuitStage,
    pub version_tag: &'static str,
    pub workspace_entry_id: &'static str,
    pub workspace_entry_asset: &'static str,
    pub frozen_objects: &'static [&'static str],
    pub public_capabilities: &'static [&'static str],
    pub internal_validation_capabilities: &'static [&'static str],
    pub capability_commitments: &'static [HalaCircuitCapabilityCommitment],
    pub formal_objects: &'static [HalaCircuitFormalObject],
    pub formal_object_semantics: &'static [HalaCircuitFormalObjectSemantic],
    pub parameter_semantics: &'static [HalaCircuitParameterSemantic],
    pub formal_asset_packs: &'static [HalaCircuitFormalAssetPack],
    pub workflows: &'static [HalaCircuitWorkflowContract],
    pub acceptance_gates: &'static [HalaCircuitAcceptanceGate],
    pub acceptance_cases: &'static [HalaCircuitAcceptanceCase],
    pub template_assets: &'static [HalaCircuitTemplateAsset],
    pub public_sample_packages: &'static [HalaCircuitPublicSamplePackage],
    pub workspace_routes: &'static [HalaCircuitWorkspaceRoute],
    pub stage_deliverables: &'static [HalaCircuitStageDeliverable],
    pub external_bridges: &'static [HalaCircuitExternalBridge],
    pub runtime_alignment: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub reference_profiles: &'static [&'static str],
    pub shared_foundation_alignment: &'static [HalaCircuitAlignmentEntry],
    pub shared_foundation_reuse_points: &'static [HalaCircuitSharedFoundationReusePoint],
    pub reference_alignment: &'static [HalaCircuitAlignmentEntry],
    pub external_bridge_policy: HalaCircuitExternalBridgePolicy,
    pub asset_paths: &'static [&'static str],
    pub hardware_promotion: HalaCircuitHardwarePromotionEvaluation,
    pub diagnostics: &'static [HalaCircuitDiagnosticRecord],
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaCircuitFoundationWorkspaceEntry {
    pub entry_id: &'static str,
    pub foundation_packet_asset: &'static str,
    pub route_contracts: &'static [HalaCircuitWorkspaceRoute],
    pub public_sample_packages: &'static [HalaCircuitPublicSamplePackage],
    pub template_assets: &'static [HalaCircuitTemplateAsset],
    pub acceptance_evaluation: HalaCircuitAcceptanceEvaluation,
    pub asset_inventory: &'static [HalaCircuitAssetInventoryEntry],
    pub integration_targets: &'static [&'static str],
    pub diagnostics: &'static [HalaCircuitDiagnosticRecord],
    pub asset_path: &'static str,
}
pub const HALA_CIRCUIT_FOUNDATION_PACKET_JSON: &str =
    include_str!("../assets/schematic_modeling_foundation_freeze.json");
pub const HALA_CIRCUIT_FOUNDATION_WORKSPACE_ENTRY_JSON: &str =
    include_str!("../workspace-entry/schematic_modeling_workspace_entry.json");
pub const HALA_CIRCUIT_TEACHING_VOLTAGE_DIVIDER_JSON: &str =
    include_str!("../freeze-stage/teaching_voltage_divider.json");
pub const HALA_CIRCUIT_DEVICE_LIBRARY_RC_FILTER_REPRO_JSON: &str =
    include_str!("../freeze-stage/device_library_rc_filter_repro.json");
pub const HALA_CIRCUIT_SOLVER_CONDITION_LC_STARTUP_JSON: &str =
    include_str!("../freeze-stage/solver_condition_lc_startup.json");
pub const HALA_CIRCUIT_SCHEMATIC_BOUNDARY_CONFIRMATION_CONTRACT_JSON: &str =
    include_str!("../templates/schematic_boundary_confirmation_contract.json");
pub const HALA_CIRCUIT_DEVICE_LIBRARY_LOADING_CONTRACT_JSON: &str =
    include_str!("../templates/device_library_loading_contract.json");
pub const HALA_CIRCUIT_SOLVER_CONDITION_SETUP_CONTRACT_JSON: &str =
    include_str!("../templates/solver_condition_setup_contract.json");
pub const HALA_CIRCUIT_EXTERNAL_REFERENCE_EXIT_JSON: &str =
    include_str!("../bridge-plans/external_reference_exit.json");
pub const HALA_CIRCUIT_HARDWARE_PROMOTION_EVALUATION_JSON: &str =
    include_str!("../performance-profiles/hardware_promotion_evaluation.json");

pub fn hala_circuit_foundation_asset_text(asset_id: &str) -> Option<&'static str> {
    match asset_id {
        "foundation_packet" => Some(HALA_CIRCUIT_FOUNDATION_PACKET_JSON),
        "foundation_workspace_entry" => Some(HALA_CIRCUIT_FOUNDATION_WORKSPACE_ENTRY_JSON),
        "teaching_voltage_divider" => Some(HALA_CIRCUIT_TEACHING_VOLTAGE_DIVIDER_JSON),
        "device_library_rc_filter_repro" => Some(HALA_CIRCUIT_DEVICE_LIBRARY_RC_FILTER_REPRO_JSON),
        "solver_condition_lc_startup" => Some(HALA_CIRCUIT_SOLVER_CONDITION_LC_STARTUP_JSON),
        "schematic_boundary_confirmation_contract" => {
            Some(HALA_CIRCUIT_SCHEMATIC_BOUNDARY_CONFIRMATION_CONTRACT_JSON)
        }
        "device_library_loading_contract" => {
            Some(HALA_CIRCUIT_DEVICE_LIBRARY_LOADING_CONTRACT_JSON)
        }
        "solver_condition_setup_contract" => {
            Some(HALA_CIRCUIT_SOLVER_CONDITION_SETUP_CONTRACT_JSON)
        }
        "external_reference_exit" => Some(HALA_CIRCUIT_EXTERNAL_REFERENCE_EXIT_JSON),
        "hardware_promotion_evaluation" => Some(HALA_CIRCUIT_HARDWARE_PROMOTION_EVALUATION_JSON),
        _ => None,
    }
}

pub const HALA_CIRCUIT_FORMAL_OBJECTS: [HalaCircuitFormalObject; 4] = [
    HalaCircuitFormalObject {
        object_id: "schematic_object",
        display_name: "Schematic Object",
        asset_path: "circuit_result_object_package/schematic_object",
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        required_by_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
        integration_targets: &HALA_CIRCUIT_INTEGRATION_TARGETS,
        schema_version: 1,
        version_tag: HALA_CIRCUIT_FOUNDATION_VERSION_TAG,
    },
    HalaCircuitFormalObject {
        object_id: "connection_topology_table",
        display_name: "Connection Topology Table",
        asset_path: "netlist_solver_cache_package/connection_topology_table",
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        required_by_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
        integration_targets: &HALA_CIRCUIT_INTEGRATION_TARGETS,
        schema_version: 1,
        version_tag: HALA_CIRCUIT_FOUNDATION_VERSION_TAG,
    },
    HalaCircuitFormalObject {
        object_id: "layout_record",
        display_name: "Layout Record",
        asset_path: "circuit_result_object_package/layout_record",
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        required_by_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
        integration_targets: &HALA_CIRCUIT_INTEGRATION_TARGETS,
        schema_version: 1,
        version_tag: HALA_CIRCUIT_FOUNDATION_VERSION_TAG,
    },
    HalaCircuitFormalObject {
        object_id: "explanation_card",
        display_name: "Explanation Card",
        asset_path: "circuit_result_object_package/explanation_card",
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        required_by_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
        integration_targets: &HALA_CIRCUIT_INTEGRATION_TARGETS,
        schema_version: 1,
        version_tag: HALA_CIRCUIT_FOUNDATION_VERSION_TAG,
    },
];

pub const HALA_CIRCUIT_FORMAL_OBJECT_SEMANTICS: [HalaCircuitFormalObjectSemantic; 4] = [
    HalaCircuitFormalObjectSemantic {
        object_id: "schematic_object",
        schema_version: HALA_CIRCUIT_FORMAL_OBJECT_SCHEMA_TAG,
        version_tag: HALA_CIRCUIT_FOUNDATION_VERSION_TAG,
        payload_fields: &[
            "object_id",
            "display_name",
            "schema_version",
            "components",
            "nets",
            "boundary_ports",
            "workspace_entry",
            "project_entry",
            "solver_entry",
        ],
        workflow_roles: &HALA_CIRCUIT_WORKFLOW_ALL,
        integration_targets: &HALA_CIRCUIT_INTEGRATION_TARGETS,
        runtime_alignment: &[
            "runtime.error_model",
            "runtime.diagnostic_tags",
            "memory.object_pool",
        ],
    },
    HalaCircuitFormalObjectSemantic {
        object_id: "connection_topology_table",
        schema_version: HALA_CIRCUIT_FORMAL_OBJECT_SCHEMA_TAG,
        version_tag: HALA_CIRCUIT_FOUNDATION_VERSION_TAG,
        payload_fields: &[
            "node_names",
            "branches",
            "adjacency",
            "incidence",
            "connected_group_count",
        ],
        workflow_roles: &HALA_CIRCUIT_WORKFLOW_ALL,
        integration_targets: &HALA_CIRCUIT_INTEGRATION_TARGETS,
        runtime_alignment: &[
            "runtime.error_model",
            "runtime.diagnostic_tags",
            "array.tensor_sparse_container",
            "numeric.special_function_core",
        ],
    },
    HalaCircuitFormalObjectSemantic {
        object_id: "layout_record",
        schema_version: HALA_CIRCUIT_FORMAL_OBJECT_SCHEMA_TAG,
        version_tag: HALA_CIRCUIT_FOUNDATION_VERSION_TAG,
        payload_fields: &[
            "layout_id",
            "sheet_name",
            "sheet_size_mm",
            "grid_mm",
            "placements",
            "wires",
            "annotations",
        ],
        workflow_roles: &HALA_CIRCUIT_WORKFLOW_ALL,
        integration_targets: &HALA_CIRCUIT_INTEGRATION_TARGETS,
        runtime_alignment: &[
            "runtime.error_model",
            "runtime.diagnostic_tags",
            "memory.object_pool",
        ],
    },
    HalaCircuitFormalObjectSemantic {
        object_id: "explanation_card",
        schema_version: HALA_CIRCUIT_FORMAL_OBJECT_SCHEMA_TAG,
        version_tag: HALA_CIRCUIT_FOUNDATION_VERSION_TAG,
        payload_fields: &[
            "card_id",
            "title",
            "summary",
            "public_promises",
            "internal_only",
            "notes",
            "migration_reference",
            "benchmark_references",
            "external_bridge_provider",
            "replacement_phase",
            "exit_condition",
        ],
        workflow_roles: &HALA_CIRCUIT_WORKFLOW_ALL,
        integration_targets: &HALA_CIRCUIT_INTEGRATION_TARGETS,
        runtime_alignment: &["runtime.error_model", "runtime.diagnostic_tags"],
    },
];

pub const HALA_CIRCUIT_PARAMETER_SEMANTICS: [HalaCircuitParameterSemantic; 8] = [
    HalaCircuitParameterSemantic {
        family_id: "passive_impedance_value",
        component_kinds: &["resistor", "capacitor", "inductor"],
        parameter_keys: &["resistance", "capacitance", "inductance"],
        unit_policy:
            "store passive values in base SI units and publish unit labels only when bridging to human-facing assets",
        default_policy:
            "finite passive impedance values are required before topology and solver configuration proceed",
        result_interpretation:
            "explain how passive magnitude changes topology weight and operating conditions",
        required_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
    },
    HalaCircuitParameterSemantic {
        family_id: "passive_initial_state",
        component_kinds: &["capacitor", "inductor"],
        parameter_keys: &["initial_voltage", "initial_current"],
        unit_policy:
            "store initial conditions in SI units and omit zero values from public assets unless explanation requires them",
        default_policy:
            "initial state is optional until solver configuration or replayable teaching samples request it",
        result_interpretation:
            "report stored energy assumptions whenever transient behavior depends on them",
        required_workflows: &HALA_CIRCUIT_SOLVER_ONLY_WORKFLOWS,
    },
    HalaCircuitParameterSemantic {
        family_id: "source_bias_value",
        component_kinds: &["voltagesource", "currentsource"],
        parameter_keys: &["voltage", "current"],
        unit_policy:
            "store source bias values in SI base units and keep voltage and current drivers distinct",
        default_policy:
            "public samples require a finite source bias and may not depend on external simulator placeholders",
        result_interpretation: "state the nominal driving condition in user-visible language",
        required_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
    },
    HalaCircuitParameterSemantic {
        family_id: "source_ac_sweep_value",
        component_kinds: &["voltagesource", "currentsource"],
        parameter_keys: &["ac_magnitude", "ac_phase", "frequency"],
        unit_policy:
            "store AC magnitude in SI units, phase in degrees, and frequency in hertz",
        default_policy:
            "AC sweep values are optional until solver strategy or benchmark templates request them",
        result_interpretation:
            "explain sweep intent and phase convention when attaching small-signal evidence",
        required_workflows: &HALA_CIRCUIT_SOLVER_ONLY_WORKFLOWS,
    },
    HalaCircuitParameterSemantic {
        family_id: "diode_model_value",
        component_kinds: &["diode"],
        parameter_keys: &["saturation_current", "thermal_voltage", "ideality_factor"],
        unit_policy:
            "store diode model coefficients in stable public keys independent of vendor card syntax",
        default_policy:
            "diode coefficients become required only when device-library loading claims a full model",
        result_interpretation:
            "explain conduction assumptions instead of mirroring a foreign simulator card",
        required_workflows: &HALA_CIRCUIT_DEVICE_AND_SOLVER_WORKFLOWS,
    },
    HalaCircuitParameterSemantic {
        family_id: "mosfet_model_value",
        component_kinds: &["mosfet"],
        parameter_keys: &[
            "transconductance",
            "threshold_voltage",
            "channel_length_modulation",
        ],
        unit_policy:
            "store compact-model scalars in stable public keys and keep bridge card names outside frozen payloads",
        default_policy:
            "MOSFET coefficients are optional during foundation freeze unless acceptance assets depend on them",
        result_interpretation: "describe switching and gain assumptions in public language",
        required_workflows: &HALA_CIRCUIT_DEVICE_AND_SOLVER_WORKFLOWS,
    },
    HalaCircuitParameterSemantic {
        family_id: "opamp_macro_value",
        component_kinds: &["opamp"],
        parameter_keys: &["gain", "bandwidth", "slew_rate"],
        unit_policy:
            "store macro-model values with stable public keys and consistent default units",
        default_policy:
            "op-amp macro values remain optional until a public asset claims active analog behavior",
        result_interpretation:
            "explain linear range and bandwidth limits when reporting results",
        required_workflows: &HALA_CIRCUIT_DEVICE_AND_SOLVER_WORKFLOWS,
    },
    HalaCircuitParameterSemantic {
        family_id: "generic_scalar_value",
        component_kinds: &[
            "resistor",
            "capacitor",
            "inductor",
            "voltagesource",
            "currentsource",
            "diode",
            "mosfet",
            "opamp",
        ],
        parameter_keys: &["value"],
        unit_policy:
            "generic value is a compatibility bridge that must be resolved before public freeze assets are published",
        default_policy:
            "generic value may appear in internal validation flows but cannot remain the only public parameter contract",
        result_interpretation:
            "flag generic scalar usage as a migration aid that still needs a domain-specific explanation",
        required_workflows: &HALA_CIRCUIT_DEVICE_ONLY_WORKFLOWS,
    },
];

pub const HALA_CIRCUIT_FORMAL_ASSET_PACKS: [HalaCircuitFormalAssetPack; 3] = [
    HalaCircuitFormalAssetPack {
        pack_id: "circuit_result_object_package",
        asset_path: "circuit_result_object_package",
        contained_assets: &[
            "circuit_result_object_package/schematic_object",
            "netlist_solver_cache_package/connection_topology_table",
            "circuit_result_object_package/layout_record",
            "circuit_result_object_package/explanation_card",
        ],
        carrier_objects: &HALA_CIRCUIT_FROZEN_OBJECTS,
        reuse_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
    },
    HalaCircuitFormalAssetPack {
        pack_id: "netlist_solver_cache_package",
        asset_path: "netlist_solver_cache_package",
        contained_assets: &[
            "circuit_result_object_package/schematic_object",
            "netlist_solver_cache_package/connection_topology_table",
            "circuit_result_object_package/layout_record",
            "circuit_result_object_package/explanation_card",
            "netlist_solver_cache_package/solver_condition_snapshot",
        ],
        carrier_objects: &HALA_CIRCUIT_FROZEN_OBJECTS,
        reuse_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
    },
    HalaCircuitFormalAssetPack {
        pack_id: "industry_case_regression_sample_package",
        asset_path: "industry_case_regression_sample_package",
        contained_assets: &HALA_CIRCUIT_ACCEPTANCE_EVIDENCE_ASSETS,
        carrier_objects: &HALA_CIRCUIT_FROZEN_OBJECTS,
        reuse_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
    },
];

pub const HALA_CIRCUIT_WORKFLOWS: [HalaCircuitWorkflowContract; 3] = [
    HalaCircuitWorkflowContract {
        workflow_id: "circuit_object_modeling_and_system_boundary_confirmation",
        display_name: "Circuit Object Modeling And System Boundary Confirmation",
        required_objects: &HALA_CIRCUIT_FROZEN_OBJECTS,
        outputs: &HALA_CIRCUIT_FROZEN_OBJECTS,
        derived_outputs: &HALA_CIRCUIT_NO_DERIVED_OUTPUTS,
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
    },
    HalaCircuitWorkflowContract {
        workflow_id: "device_and_netlist_asset_loading",
        display_name: "Device And Netlist Asset Loading",
        required_objects: &HALA_CIRCUIT_FROZEN_OBJECTS,
        outputs: &HALA_CIRCUIT_FROZEN_OBJECTS,
        derived_outputs: &HALA_CIRCUIT_NO_DERIVED_OUTPUTS,
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
    },
    HalaCircuitWorkflowContract {
        workflow_id: "solver_strategy_and_operating_condition_configuration",
        display_name: "Solver Strategy And Operating Condition Configuration",
        required_objects: &HALA_CIRCUIT_FROZEN_OBJECTS,
        outputs: &HALA_CIRCUIT_FROZEN_OBJECTS,
        derived_outputs: &HALA_CIRCUIT_SOLVER_DERIVED_OUTPUTS,
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
    },
];

pub const HALA_CIRCUIT_ACCEPTANCE_GATES: [HalaCircuitAcceptanceGate; 7] = [
    HalaCircuitAcceptanceGate {
        gate_id: "formal_object_coverage",
        dimension: HalaCircuitGateDimension::FunctionalCompleteness,
        metric_id: "formal_object_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &HALA_CIRCUIT_FORMAL_OBJECT_EVIDENCE,
    },
    HalaCircuitAcceptanceGate {
        gate_id: "workflow_coverage",
        dimension: HalaCircuitGateDimension::FunctionalCompleteness,
        metric_id: "required_workflow_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &HALA_CIRCUIT_WORKFLOW_ALL,
    },
    HalaCircuitAcceptanceGate {
        gate_id: "frozen_bundle_numerical_stability",
        dimension: HalaCircuitGateDimension::NumericalStability,
        metric_id: "min_builtin_numerical_score",
        comparator: ">=",
        threshold: 0.99,
        unit: "score",
        evidence_assets: &HALA_CIRCUIT_ACCEPTANCE_EVIDENCE_ASSETS,
    },
    HalaCircuitAcceptanceGate {
        gate_id: "hardware_promotion_readiness_baseline",
        dimension: HalaCircuitGateDimension::PerformanceCeiling,
        metric_id: "min_builtin_performance_score",
        comparator: ">=",
        threshold: 0.6,
        unit: "score",
        evidence_assets: &HALA_CIRCUIT_ACCEPTANCE_EVIDENCE_WITH_HARDWARE,
    },
    HalaCircuitAcceptanceGate {
        gate_id: "public_workflow_service_coverage",
        dimension: HalaCircuitGateDimension::FunctionalCompleteness,
        metric_id: "public_workflow_service_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &HALA_CIRCUIT_PUBLIC_WORKFLOW_SERVICE_EVIDENCE,
    },
    HalaCircuitAcceptanceGate {
        gate_id: "public_workflow_acceptance_coverage",
        dimension: HalaCircuitGateDimension::FunctionalCompleteness,
        metric_id: "public_workflow_acceptance_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &[
            "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
            "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
            "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
            "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
        ],
    },
    HalaCircuitAcceptanceGate {
        gate_id: "formal_carrier_coverage",
        dimension: HalaCircuitGateDimension::FunctionalCompleteness,
        metric_id: "formal_carrier_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &HALA_CIRCUIT_FORMAL_CARRIER_EVIDENCE,
    },
];

const HALA_CIRCUIT_ACCEPTANCE_THRESHOLDS: HalaCircuitAcceptanceThresholds =
    HalaCircuitAcceptanceThresholds {
        functional_threshold: 0.9,
        numerical_threshold: 0.99,
        performance_threshold: 0.6,
    };

pub const HALA_CIRCUIT_ACCEPTANCE_CASES: [HalaCircuitAcceptanceCase; 3] = [
    HalaCircuitAcceptanceCase {
        case_id: "teaching_voltage_divider_bundle",
        scenario: "schematic modeling teaching sample",
        workflow_id: "circuit_object_modeling_and_system_boundary_confirmation",
        bundle_name: "teaching_voltage_divider",
        asset_path: "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
        required_objects: &HALA_CIRCUIT_FROZEN_OBJECTS,
        thresholds: HALA_CIRCUIT_ACCEPTANCE_THRESHOLDS,
    },
    HalaCircuitAcceptanceCase {
        case_id: "device_library_rc_filter_repro_bundle",
        scenario: "device library research reproduction sample",
        workflow_id: "device_and_netlist_asset_loading",
        bundle_name: "device_library_rc_filter_repro",
        asset_path: "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
        required_objects: &HALA_CIRCUIT_FROZEN_OBJECTS,
        thresholds: HALA_CIRCUIT_ACCEPTANCE_THRESHOLDS,
    },
    HalaCircuitAcceptanceCase {
        case_id: "solver_condition_lc_startup_bundle",
        scenario: "solver strategy and operating condition sample",
        workflow_id: "solver_strategy_and_operating_condition_configuration",
        bundle_name: "solver_condition_lc_startup",
        asset_path: "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
        required_objects: &HALA_CIRCUIT_FROZEN_OBJECTS,
        thresholds: HALA_CIRCUIT_ACCEPTANCE_THRESHOLDS,
    },
];

pub const HALA_CIRCUIT_TEMPLATE_ASSETS: [HalaCircuitTemplateAsset; 5] = [
    HalaCircuitTemplateAsset {
        template_id: "schematic_boundary_confirmation_contract",
        scenario: "formal object and system boundary confirmation contract",
        workflow_id: "circuit_object_modeling_and_system_boundary_confirmation",
        asset_path: "rsrc/hala-circuit/templates/schematic_boundary_confirmation_contract.json",
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        reference_profile: "ltspice_workflow_reference",
    },
    HalaCircuitTemplateAsset {
        template_id: "device_library_loading_contract",
        scenario: "device model library and netlist asset loading template",
        workflow_id: "device_and_netlist_asset_loading",
        asset_path: "rsrc/hala-circuit/templates/device_library_loading_contract.json",
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        reference_profile: "pspice_capability_threshold",
    },
    HalaCircuitTemplateAsset {
        template_id: "solver_condition_setup_contract",
        scenario: "solver strategy and operating condition configuration template",
        workflow_id: "solver_strategy_and_operating_condition_configuration",
        asset_path: "rsrc/hala-circuit/templates/solver_condition_setup_contract.json",
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        reference_profile: "matlab_simscape_electrical_result_interpretation_threshold",
    },
    HalaCircuitTemplateAsset {
        template_id: "hardware_promotion_evaluation",
        scenario: "AVX2 AVX512 CUDA promotion evaluation",
        workflow_id: "solver_strategy_and_operating_condition_configuration",
        asset_path: "rsrc/hala-circuit/performance-profiles/hardware_promotion_evaluation.json",
        commitment: HalaCircuitCommitmentLevel::InternalValidation,
        reference_profile: "pspice_capability_threshold",
    },
    HalaCircuitTemplateAsset {
        template_id: "external_reference_exit",
        scenario: "external bridge replacement and exit plan",
        workflow_id: "device_and_netlist_asset_loading",
        asset_path: "rsrc/hala-circuit/bridge-plans/external_reference_exit.json",
        commitment: HalaCircuitCommitmentLevel::InternalValidation,
        reference_profile: "ltspice_workflow_reference",
    },
];

pub const HALA_CIRCUIT_PUBLIC_SAMPLE_PACKAGES: [HalaCircuitPublicSamplePackage; 3] = [
    HalaCircuitPublicSamplePackage {
        sample_id: "teaching_voltage_divider_bundle",
        display_name: "schematic modeling teaching sample",
        asset_path: "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
        workflow_id: "circuit_object_modeling_and_system_boundary_confirmation",
        bundle_name: "teaching_voltage_divider",
        required_objects: &HALA_CIRCUIT_FROZEN_OBJECTS,
        integration_targets: &HALA_CIRCUIT_INTEGRATION_TARGETS,
    },
    HalaCircuitPublicSamplePackage {
        sample_id: "device_library_rc_filter_repro_bundle",
        display_name: "device library research reproduction sample",
        asset_path: "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
        workflow_id: "device_and_netlist_asset_loading",
        bundle_name: "device_library_rc_filter_repro",
        required_objects: &HALA_CIRCUIT_FROZEN_OBJECTS,
        integration_targets: &HALA_CIRCUIT_INTEGRATION_TARGETS,
    },
    HalaCircuitPublicSamplePackage {
        sample_id: "solver_condition_lc_startup_bundle",
        display_name: "solver strategy and operating condition sample",
        asset_path: "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
        workflow_id: "solver_strategy_and_operating_condition_configuration",
        bundle_name: "solver_condition_lc_startup",
        required_objects: &HALA_CIRCUIT_FROZEN_OBJECTS,
        integration_targets: &HALA_CIRCUIT_INTEGRATION_TARGETS,
    },
];

pub const HALA_CIRCUIT_WORKSPACE_ROUTES: [HalaCircuitWorkspaceRoute; 3] = [
    HalaCircuitWorkspaceRoute {
        route_id: "circuit.schematic.desktop_workspace_entry",
        target: "desktop_shell.workspace",
        entry_target: "hala.workspace.schematic",
        package_id: "circuit_result_object_package",
        required_objects: &HALA_CIRCUIT_FROZEN_OBJECTS,
        diagnostic_tags: &HALA_CIRCUIT_DESKTOP_ROUTE_TAGS,
    },
    HalaCircuitWorkspaceRoute {
        route_id: "circuit.schematic.task_scheduler_entry",
        target: "task_scheduler",
        entry_target: "hala.scheduler.circuit",
        package_id: "netlist_solver_cache_package",
        required_objects: &HALA_CIRCUIT_FROZEN_OBJECTS,
        diagnostic_tags: &HALA_CIRCUIT_SCHEDULER_ROUTE_TAGS,
    },
    HalaCircuitWorkspaceRoute {
        route_id: "circuit.schematic.project_space_entry",
        target: "project_space",
        entry_target: "hala.project.circuit",
        package_id: "industry_case_regression_sample_package",
        required_objects: &HALA_CIRCUIT_FROZEN_OBJECTS,
        diagnostic_tags: &HALA_CIRCUIT_PROJECT_ROUTE_TAGS,
    },
];

pub const HALA_CIRCUIT_STAGE_DELIVERABLES: [HalaCircuitStageDeliverable; 7] = [
    HalaCircuitStageDeliverable {
        deliverable_id: "foundation_functional_contract",
        category: "functional",
        asset_path: "rsrc/hala-circuit/assets/schematic_modeling_foundation_freeze.json",
        stage: HalaCircuitStage::FoundationFrozen,
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        audience: &HALA_CIRCUIT_STAGE_DELIVERABLE_PUBLIC_AUDIENCE,
    },
    HalaCircuitStageDeliverable {
        deliverable_id: "foundation_solver_snapshot_output",
        category: "functional",
        asset_path: "netlist_solver_cache_package/solver_condition_snapshot",
        stage: HalaCircuitStage::FoundationFrozen,
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        audience: &HALA_CIRCUIT_STAGE_DELIVERABLE_PUBLIC_AUDIENCE,
    },
    HalaCircuitStageDeliverable {
        deliverable_id: "foundation_performance_profile",
        category: "performance",
        asset_path: "rsrc/hala-circuit/performance-profiles/hardware_promotion_evaluation.json",
        stage: HalaCircuitStage::FoundationFrozen,
        commitment: HalaCircuitCommitmentLevel::InternalValidation,
        audience: &HALA_CIRCUIT_STAGE_DELIVERABLE_ENGINEERING_AUDIENCE,
    },
    HalaCircuitStageDeliverable {
        deliverable_id: "foundation_diagnostics_workspace_entry",
        category: "diagnostics",
        asset_path: "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
        stage: HalaCircuitStage::FoundationFrozen,
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        audience: &HALA_CIRCUIT_STAGE_DELIVERABLE_PUBLIC_AUDIENCE,
    },
    HalaCircuitStageDeliverable {
        deliverable_id: "foundation_reference_documentation",
        category: "documentation",
        asset_path: "rsrc/hala-circuit/bridge-plans/external_reference_exit.json",
        stage: HalaCircuitStage::FoundationFrozen,
        commitment: HalaCircuitCommitmentLevel::InternalValidation,
        audience: &HALA_CIRCUIT_STAGE_DELIVERABLE_PUBLIC_AUDIENCE,
    },
    HalaCircuitStageDeliverable {
        deliverable_id: "foundation_template_contract",
        category: "template",
        asset_path: "rsrc/hala-circuit/templates/schematic_boundary_confirmation_contract.json",
        stage: HalaCircuitStage::FoundationFrozen,
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        audience: &HALA_CIRCUIT_STAGE_DELIVERABLE_PUBLIC_AUDIENCE,
    },
    HalaCircuitStageDeliverable {
        deliverable_id: "foundation_public_sample_bundle",
        category: "public_sample",
        asset_path: "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
        stage: HalaCircuitStage::FoundationFrozen,
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        audience: &HALA_CIRCUIT_STAGE_DELIVERABLE_PUBLIC_AUDIENCE,
    },
];

pub const HALA_CIRCUIT_EXTERNAL_BRIDGES: [HalaCircuitExternalBridge; 3] = [
    HalaCircuitExternalBridge {
        bridge_id: "ltspice_workflow_reference",
        upstream: "LTspice",
        scope: "workflow comparison, migration wording, and teaching sample organization only",
        commitment: HalaCircuitCommitmentLevel::InternalValidation,
        replacement_plan:
            "retain self-owned object model and keep LTspice mapping in template assets only",
        exit_condition:
            "formal schematic objects and teaching samples run end-to-end without LTspice-specific assumptions",
    },
    HalaCircuitExternalBridge {
        bridge_id: "pspice_capability_threshold",
        upstream: "PSpice",
        scope:
            "capability threshold comparison, template wording, and acceptance result interpretation only",
        commitment: HalaCircuitCommitmentLevel::InternalValidation,
        replacement_plan:
            "keep self-owned acceptance gates and use PSpice numbers only as benchmark evidence",
        exit_condition:
            "frozen acceptance cases and solver narratives remain stable on self-owned implementations",
    },
    HalaCircuitExternalBridge {
        bridge_id: "simscape_result_interpretation_reference",
        upstream: "MATLAB Simscape Electrical",
        scope: "result interpretation standards and template threshold comparison only",
        commitment: HalaCircuitCommitmentLevel::InternalValidation,
        replacement_plan:
            "move all public explanation cards and templates to self-owned interpretation rules",
        exit_condition:
            "public workflows explain operating conditions and results without Simscape-specific bridge text",
    },
];

pub const HALA_CIRCUIT_SHARED_FOUNDATION_ALIGNMENT: [HalaCircuitAlignmentEntry; 5] = [
    HalaCircuitAlignmentEntry {
        key: "runtime_error_model",
        value: "runtime.error_model",
    },
    HalaCircuitAlignmentEntry {
        key: "runtime_diagnostic_tags",
        value: "runtime.diagnostic_tags",
    },
    HalaCircuitAlignmentEntry {
        key: "memory_object_pool",
        value: "memory.object_pool",
    },
    HalaCircuitAlignmentEntry {
        key: "tensor_sparse_container",
        value: "array.tensor_sparse_container",
    },
    HalaCircuitAlignmentEntry {
        key: "numeric_special_function_core",
        value: "numeric.special_function_core",
    },
];

pub const HALA_CIRCUIT_SHARED_FOUNDATION_REUSE_POINTS:
    [HalaCircuitSharedFoundationReusePoint; 5] = [
    HalaCircuitSharedFoundationReusePoint {
        reuse_id: "runtime_error_model_reuse",
        foundation_owner: "runtime.error_model",
        alignment_key: "runtime_error_model",
        summary:
            "schematic bundle validation and acceptance failures stay on the shared runtime error model instead of private exception lanes",
        written_back_to: "02.foundation/runtime_error_model",
        reusable_artifacts: &[
            "frozen_bundle_validation_diagnostics",
            "acceptance_gate_failure_reports",
        ],
        consuming_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
        diagnostic_tags: &["runtime.error_model", "formal_objects_frozen"],
    },
    HalaCircuitSharedFoundationReusePoint {
        reuse_id: "runtime_diagnostic_tags_reuse",
        foundation_owner: "runtime.diagnostic_tags",
        alignment_key: "runtime_diagnostic_tags",
        summary:
            "schematic modeling publishes validation, workspace-route, and acceptance tags through the shared diagnostic vocabulary",
        written_back_to: "02.foundation/runtime_diagnostic_tags",
        reusable_artifacts: &[
            "schematic_validation_tags",
            "workspace_route_tags",
            "acceptance_gate_tags",
        ],
        consuming_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
        diagnostic_tags: &["runtime.diagnostic_tags", "formal_objects_frozen"],
    },
    HalaCircuitSharedFoundationReusePoint {
        reuse_id: "memory_object_pool_reuse",
        foundation_owner: "memory.object_pool",
        alignment_key: "memory_object_pool",
        summary:
            "formal schematic objects and intermediate layout caches stay on the shared object-pool contract during freeze",
        written_back_to: "02.foundation/memory_object_pool",
        reusable_artifacts: &[
            "schematic_object_pool_contract",
            "layout_cache_pool_contract",
        ],
        consuming_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
        diagnostic_tags: &["memory.object_pool", "formal_objects_frozen"],
    },
    HalaCircuitSharedFoundationReusePoint {
        reuse_id: "tensor_sparse_container_reuse",
        foundation_owner: "array.tensor_sparse_container",
        alignment_key: "tensor_sparse_container",
        summary:
            "connection topology tables and solver condition snapshots reuse the shared tensor and sparse-container lane",
        written_back_to: "02.foundation/tensor_sparse_container",
        reusable_artifacts: &[
            "topology_sparse_operator_contract",
            "solver_condition_snapshot_asset",
        ],
        consuming_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
        diagnostic_tags: &["runtime.diagnostic_tags", "scheduler_entry_ready"],
    },
    HalaCircuitSharedFoundationReusePoint {
        reuse_id: "numeric_special_function_core_reuse",
        foundation_owner: "numeric.special_function_core",
        alignment_key: "numeric_special_function_core",
        summary:
            "parameter semantics and compact-model scalar interpretation reuse the shared numeric core instead of private evaluators",
        written_back_to: "02.foundation/numeric_special_function_core",
        reusable_artifacts: &[
            "parameter_semantic_numeric_policy",
            "model_library_scalar_normalization",
        ],
        consuming_workflows: &HALA_CIRCUIT_DEVICE_AND_SOLVER_WORKFLOWS,
        diagnostic_tags: &["runtime.diagnostic_tags", "public_sample_ready"],
    },
];

pub const HALA_CIRCUIT_REFERENCE_ALIGNMENT: [HalaCircuitAlignmentEntry; 3] = [
    HalaCircuitAlignmentEntry {
        key: "ltspice",
        value: "workflow_organization_reference_only",
    },
    HalaCircuitAlignmentEntry {
        key: "pspice",
        value: "capability_threshold_and_template_reference_only",
    },
    HalaCircuitAlignmentEntry {
        key: "matlab_simscape_electrical",
        value: "result_interpretation_reference_only",
    },
];

pub const HALA_CIRCUIT_EXTERNAL_BRIDGE_POLICY: HalaCircuitExternalBridgePolicy =
    HalaCircuitExternalBridgePolicy {
        bridge_scope: "foundation_frozen_templates_and_migration_only",
        replacement_phase: HalaCircuitStage::FirstUsableCapability,
        exit_evidence_asset: "rsrc/hala-circuit/bridge-plans/external_reference_exit.json",
    };

pub const HALA_CIRCUIT_HARDWARE_PROMOTION_LANES: [HalaCircuitHardwarePromotionLane; 3] = [
    HalaCircuitHardwarePromotionLane {
        lane_id: "avx2_transient_small_signal_evaluation",
        scope: "transient and small-signal batch path",
        promotion_rule: "keep only if end-to-end workflow latency improves",
    },
    HalaCircuitHardwarePromotionLane {
        lane_id: "avx512_parameter_scan_and_monte_carlo_evaluation",
        scope: "parameter scan and monte carlo batch path",
        promotion_rule: "keep only if public operating-condition studies speed up materially",
    },
    HalaCircuitHardwarePromotionLane {
        lane_id: "cuda_parameter_scan_and_waveform_postprocess_evaluation",
        scope: "large parameter scan and waveform postprocess path",
        promotion_rule:
            "keep only if user-visible throughput improves without splitting error semantics",
    },
];

pub const HALA_CIRCUIT_HARDWARE_PROMOTION: HalaCircuitHardwarePromotionEvaluation =
    HalaCircuitHardwarePromotionEvaluation {
        profile_id: "hardware_promotion_evaluation",
        stage: HalaCircuitStage::FoundationFrozen,
        topic: "schematic_modeling",
        baseline: HalaCircuitHardwarePromotionBaseline {
            path: "cpu_baseline",
            accepted_min_performance_score: 0.6,
        },
        promotion_lanes: &HALA_CIRCUIT_HARDWARE_PROMOTION_LANES,
        evidence_assets: &HALA_CIRCUIT_ACCEPTANCE_EVIDENCE_ASSETS,
    };

pub const HALA_CIRCUIT_CAPABILITY_COMMITMENTS: [HalaCircuitCapabilityCommitment; 17] = [
    HalaCircuitCapabilityCommitment {
        capability_id: "formal_schematic_object",
        summary:
            "freeze the schematic object as the formal object carrier for modeling, asset loading, and solver setup",
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        current_stage: HalaCircuitStage::FoundationFrozen,
        promotion_stage: HalaCircuitStage::FoundationFrozen,
        related_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
        acceptance_evidence: &HALA_CIRCUIT_ACCEPTANCE_EVIDENCE_ASSETS,
        integration_targets: &HALA_CIRCUIT_INTEGRATION_TARGETS,
        promotion_condition:
            "object semantics, boundary roles, version tag, and diagnostics remain stable across the three public workflows",
    },
    HalaCircuitCapabilityCommitment {
        capability_id: "formal_connection_topology_table",
        summary:
            "freeze the connection topology table as the formal carrier for graph connectivity and solver-cache readiness",
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        current_stage: HalaCircuitStage::FoundationFrozen,
        promotion_stage: HalaCircuitStage::FoundationFrozen,
        related_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
        acceptance_evidence: &HALA_CIRCUIT_ACCEPTANCE_EVIDENCE_ASSETS,
        integration_targets: &HALA_CIRCUIT_INTEGRATION_TARGETS,
        promotion_condition:
            "topology diagnostics, sparse containers, and connected-group evidence stay replayable in public samples",
    },
    HalaCircuitCapabilityCommitment {
        capability_id: "formal_layout_record",
        summary:
            "freeze the layout record as the formal sheet, placement, wire, and annotation carrier for teaching and research assets",
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        current_stage: HalaCircuitStage::FoundationFrozen,
        promotion_stage: HalaCircuitStage::FoundationFrozen,
        related_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
        acceptance_evidence: &HALA_CIRCUIT_ACCEPTANCE_EVIDENCE_ASSETS,
        integration_targets: &HALA_CIRCUIT_INTEGRATION_TARGETS,
        promotion_condition:
            "layout readability and traceability remain stable in teaching and reproducibility assets without temporary scripts",
    },
    HalaCircuitCapabilityCommitment {
        capability_id: "formal_explanation_card",
        summary:
            "freeze the explanation card as the formal narrative carrier for promises, references, diagnostics, and bridge-exit wording",
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        current_stage: HalaCircuitStage::FoundationFrozen,
        promotion_stage: HalaCircuitStage::FoundationFrozen,
        related_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
        acceptance_evidence: &HALA_CIRCUIT_ACCEPTANCE_EVIDENCE_ASSETS,
        integration_targets: &HALA_CIRCUIT_INTEGRATION_TARGETS,
        promotion_condition:
            "public promises, internal-only notes, and bridge exit conditions remain separated under the shared diagnostic vocabulary",
    },
    HalaCircuitCapabilityCommitment {
        capability_id: "official_result_object_package",
        summary:
            "publish the circuit result object package as the formal public carrier for schematic, layout, and explanation objects",
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        current_stage: HalaCircuitStage::FoundationFrozen,
        promotion_stage: HalaCircuitStage::FoundationFrozen,
        related_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
        acceptance_evidence: &HALA_CIRCUIT_RESULT_OBJECT_PACKAGE_EVIDENCE,
        integration_targets: &HALA_CIRCUIT_DESKTOP_AND_PROJECT_TARGETS,
        promotion_condition:
            "the public package keeps all frozen objects discoverable through workspace and project entry contracts",
    },
    HalaCircuitCapabilityCommitment {
        capability_id: "official_netlist_solver_cache_package",
        summary:
            "publish the netlist and solver cache package as the formal public carrier for topology and solver-condition reuse",
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        current_stage: HalaCircuitStage::FoundationFrozen,
        promotion_stage: HalaCircuitStage::FoundationFrozen,
        related_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
        acceptance_evidence: &HALA_CIRCUIT_NETLIST_SOLVER_CACHE_PACKAGE_EVIDENCE,
        integration_targets: &HALA_CIRCUIT_SCHEDULER_ONLY_TARGETS,
        promotion_condition:
            "topology and solver-condition assets remain scheduler-ready without requiring private cache models",
    },
    HalaCircuitCapabilityCommitment {
        capability_id: "official_regression_sample_package",
        summary:
            "publish the regression sample package as the formal public carrier for teaching and research replay assets",
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        current_stage: HalaCircuitStage::FoundationFrozen,
        promotion_stage: HalaCircuitStage::FoundationFrozen,
        related_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
        acceptance_evidence: &HALA_CIRCUIT_REGRESSION_SAMPLE_PACKAGE_EVIDENCE,
        integration_targets: &HALA_CIRCUIT_PROJECT_ONLY_TARGETS,
        promotion_condition:
            "sample assets stay stable enough for long-term regression and direct reuse by algorithm engineers and application researchers",
    },
    HalaCircuitCapabilityCommitment {
        capability_id: "stable_json_asset_import_export",
        summary:
            "commit to stable JSON asset import and export for the frozen schematic bundle and template assets",
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        current_stage: HalaCircuitStage::FoundationFrozen,
        promotion_stage: HalaCircuitStage::FoundationFrozen,
        related_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
        acceptance_evidence: &HALA_CIRCUIT_STABLE_JSON_ASSET_EVIDENCE,
        integration_targets: &HALA_CIRCUIT_INTEGRATION_TARGETS,
        promotion_condition:
            "official object paths and template paths remain usable without ad-hoc bridge scripts",
    },
    HalaCircuitCapabilityCommitment {
        capability_id: "frozen_stage_acceptance_evidence",
        summary:
            "commit to quantitative acceptance evidence across functionality, numerical stability, and performance ceiling",
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        current_stage: HalaCircuitStage::FoundationFrozen,
        promotion_stage: HalaCircuitStage::FoundationFrozen,
        related_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
        acceptance_evidence: &HALA_CIRCUIT_ACCEPTANCE_EVIDENCE_WITH_HARDWARE,
        integration_targets: &HALA_CIRCUIT_INTEGRATION_TARGETS,
        promotion_condition:
            "all three public workflows retain passing acceptance evidence in long-term regression",
    },
    HalaCircuitCapabilityCommitment {
        capability_id: "workspace_scheduler_project_entrypoints",
        summary:
            "commit to whole-machine desktop, scheduler, and project entrypoints for frozen schematic bundles",
        commitment: HalaCircuitCommitmentLevel::PublicMainline,
        current_stage: HalaCircuitStage::FoundationFrozen,
        promotion_stage: HalaCircuitStage::FoundationFrozen,
        related_workflows: &HALA_CIRCUIT_WORKFLOW_ALL,
        acceptance_evidence: &HALA_CIRCUIT_WORKSPACE_ENTRYPOINT_EVIDENCE,
        integration_targets: &HALA_CIRCUIT_INTEGRATION_TARGETS,
        promotion_condition:
            "all frozen objects enter the unified shell, scheduler, and project space through the same formal routes",
    },
    HalaCircuitCapabilityCommitment {
        capability_id: "ltspice_workflow_reference_lane",
        summary:
            "keep LTspice as an internal workflow-organization reference lane without making it the default implementation path",
        commitment: HalaCircuitCommitmentLevel::InternalValidation,
        current_stage: HalaCircuitStage::FoundationFrozen,
        promotion_stage: HalaCircuitStage::FirstUsableCapability,
        related_workflows: &HALA_CIRCUIT_MODELING_AND_DEVICE_WORKFLOWS,
        acceptance_evidence: &HALA_CIRCUIT_LTSPICE_REFERENCE_LANE_EVIDENCE,
        integration_targets: &HALA_CIRCUIT_NO_INTEGRATION_TARGETS,
        promotion_condition:
            "remain reference-only unless migration reporting still needs formal wording after self-owned bundles are stable",
    },
    HalaCircuitCapabilityCommitment {
        capability_id: "pspice_capability_threshold_lane",
        summary:
            "keep PSpice as an internal capability-threshold and template-comparison lane",
        commitment: HalaCircuitCommitmentLevel::InternalValidation,
        current_stage: HalaCircuitStage::FoundationFrozen,
        promotion_stage: HalaCircuitStage::CrossModuleCoordination,
        related_workflows: &HALA_CIRCUIT_DEVICE_AND_SOLVER_WORKFLOWS,
        acceptance_evidence: &HALA_CIRCUIT_PSPICE_THRESHOLD_LANE_EVIDENCE,
        integration_targets: &HALA_CIRCUIT_NO_INTEGRATION_TARGETS,
        promotion_condition:
            "stay internal unless cross-module acceptance reporting explicitly requires a formal benchmark-reference lane",
    },
    HalaCircuitCapabilityCommitment {
        capability_id: "simscape_result_interpretation_lane",
        summary:
            "keep MATLAB Simscape Electrical as an internal result-interpretation threshold lane",
        commitment: HalaCircuitCommitmentLevel::InternalValidation,
        current_stage: HalaCircuitStage::FoundationFrozen,
        promotion_stage: HalaCircuitStage::CrossModuleCoordination,
        related_workflows: &HALA_CIRCUIT_SOLVER_ONLY_WORKFLOWS,
        acceptance_evidence: &HALA_CIRCUIT_SIMSCAPE_INTERPRETATION_LANE_EVIDENCE,
        integration_targets: &HALA_CIRCUIT_NO_INTEGRATION_TARGETS,
        promotion_condition:
            "stay internal until self-owned explanation rules fully cover solver-condition narratives across modules",
    },
    HalaCircuitCapabilityCommitment {
        capability_id: "avx2_transient_small_signal_evaluation",
        summary:
            "keep AVX2 transient and small-signal acceleration as an internal evaluation lane during freeze",
        commitment: HalaCircuitCommitmentLevel::InternalValidation,
        current_stage: HalaCircuitStage::FoundationFrozen,
        promotion_stage: HalaCircuitStage::PerformanceClosure,
        related_workflows: &HALA_CIRCUIT_SOLVER_ONLY_WORKFLOWS,
        acceptance_evidence: &HALA_CIRCUIT_HARDWARE_PROMOTION_LANE_EVIDENCE,
        integration_targets: &HALA_CIRCUIT_NO_INTEGRATION_TARGETS,
        promotion_condition:
            "promote only when AVX2 shows measurable user-visible gains on transient and small-signal batches",
    },
    HalaCircuitCapabilityCommitment {
        capability_id: "avx512_parameter_scan_and_monte_carlo_evaluation",
        summary:
            "keep AVX-512 parameter scanning and Monte Carlo acceleration as an internal evaluation lane during freeze",
        commitment: HalaCircuitCommitmentLevel::InternalValidation,
        current_stage: HalaCircuitStage::FoundationFrozen,
        promotion_stage: HalaCircuitStage::PerformanceClosure,
        related_workflows: &HALA_CIRCUIT_SOLVER_ONLY_WORKFLOWS,
        acceptance_evidence: &HALA_CIRCUIT_HARDWARE_PROMOTION_LANE_EVIDENCE,
        integration_targets: &HALA_CIRCUIT_NO_INTEGRATION_TARGETS,
        promotion_condition:
            "promote only when AVX-512 materially shortens public parameter-scan and Monte Carlo tasks",
    },
    HalaCircuitCapabilityCommitment {
        capability_id: "cuda_parameter_scan_and_waveform_postprocess_evaluation",
        summary:
            "keep CUDA parameter scanning and waveform post-processing as an internal evaluation lane during freeze",
        commitment: HalaCircuitCommitmentLevel::InternalValidation,
        current_stage: HalaCircuitStage::FoundationFrozen,
        promotion_stage: HalaCircuitStage::PerformanceClosure,
        related_workflows: &HALA_CIRCUIT_SOLVER_ONLY_WORKFLOWS,
        acceptance_evidence: &HALA_CIRCUIT_HARDWARE_PROMOTION_LANE_EVIDENCE,
        integration_targets: &HALA_CIRCUIT_NO_INTEGRATION_TARGETS,
        promotion_condition:
            "promote only when CUDA improves large-scale user-facing scans or waveform post-processing in real workflows",
    },
    HalaCircuitCapabilityCommitment {
        capability_id: "external_bridge_exit_plan",
        summary:
            "keep the external-bridge replacement and exit plan as an internal control lane during freeze",
        commitment: HalaCircuitCommitmentLevel::InternalValidation,
        current_stage: HalaCircuitStage::FoundationFrozen,
        promotion_stage: HalaCircuitStage::FirstUsableCapability,
        related_workflows: &HALA_CIRCUIT_DEVICE_ONLY_WORKFLOWS,
        acceptance_evidence: &HALA_CIRCUIT_EXTERNAL_BRIDGE_EXIT_PLAN_EVIDENCE,
        integration_targets: &HALA_CIRCUIT_NO_INTEGRATION_TARGETS,
        promotion_condition:
            "bridge plans may promote only after self-owned loaders fully replace temporary bridge fields in public bundles",
    },
];

const HALA_CIRCUIT_FOUNDATION_FROZEN_CONTEXT: [HalaCircuitDiagnosticContextEntry; 2] = [
    HalaCircuitDiagnosticContextEntry {
        key: "formal_objects",
        value: "4",
    },
    HalaCircuitDiagnosticContextEntry {
        key: "acceptance_cases",
        value: "3",
    },
];
const HALA_CIRCUIT_INTERNAL_LANES_CONTEXT: [HalaCircuitDiagnosticContextEntry; 1] =
    [HalaCircuitDiagnosticContextEntry {
        key: "internal_validation_capabilities",
        value: "7",
    }];
const HALA_CIRCUIT_ACCEPTANCE_EVALUATED_CONTEXT: [HalaCircuitDiagnosticContextEntry; 2] = [
    HalaCircuitDiagnosticContextEntry {
        key: "case_count",
        value: "3",
    },
    HalaCircuitDiagnosticContextEntry {
        key: "failing_gate_count",
        value: "0",
    },
];
const HALA_CIRCUIT_WORKSPACE_ENTRY_READY_CONTEXT: [HalaCircuitDiagnosticContextEntry; 3] = [
    HalaCircuitDiagnosticContextEntry {
        key: "entry_id",
        value: HALA_CIRCUIT_WORKSPACE_ENTRY_ID,
    },
    HalaCircuitDiagnosticContextEntry {
        key: "route_count",
        value: "3",
    },
    HalaCircuitDiagnosticContextEntry {
        key: "public_sample_count",
        value: "3",
    },
];
const HALA_CIRCUIT_FOUNDATION_DIAGNOSTICS: [HalaCircuitDiagnosticRecord; 2] = [
    HalaCircuitDiagnosticRecord {
        code: "HALA_CIRCUIT_FOUNDATION_FROZEN",
        severity: HalaCircuitDiagnosticSeverity::Info,
        message:
            "schematic modeling freezes formal objects, workflow contracts, acceptance cases, and integration targets",
        context: &HALA_CIRCUIT_FOUNDATION_FROZEN_CONTEXT,
    },
    HalaCircuitDiagnosticRecord {
        code: "HALA_CIRCUIT_INTERNAL_LANES_NOT_PUBLIC",
        severity: HalaCircuitDiagnosticSeverity::Warning,
        message:
            "LTspice, PSpice, Simscape, and hardware promotion tracks remain internal-validation lanes during the foundation-frozen stage",
        context: &HALA_CIRCUIT_INTERNAL_LANES_CONTEXT,
    },
];
const HALA_CIRCUIT_ACCEPTANCE_EVALUATION_DIAGNOSTICS: [HalaCircuitDiagnosticRecord; 1] =
    [HalaCircuitDiagnosticRecord {
        code: "HALA_CIRCUIT_ACCEPTANCE_EVALUATED",
        severity: HalaCircuitDiagnosticSeverity::Info,
        message: "foundation-frozen schematic acceptance evidence has been evaluated",
        context: &HALA_CIRCUIT_ACCEPTANCE_EVALUATED_CONTEXT,
    }];
const HALA_CIRCUIT_WORKSPACE_DIAGNOSTICS: [HalaCircuitDiagnosticRecord; 4] = [
    HALA_CIRCUIT_FOUNDATION_DIAGNOSTICS[0],
    HALA_CIRCUIT_FOUNDATION_DIAGNOSTICS[1],
    HALA_CIRCUIT_ACCEPTANCE_EVALUATION_DIAGNOSTICS[0],
    HalaCircuitDiagnosticRecord {
        code: "HALA_CIRCUIT_WORKSPACE_ENTRY_READY",
        severity: HalaCircuitDiagnosticSeverity::Info,
        message:
            "foundation-frozen schematic workspace entry is ready for frozen bundles and public samples",
        context: &HALA_CIRCUIT_WORKSPACE_ENTRY_READY_CONTEXT,
    },
];
const HALA_CIRCUIT_ACCEPTANCE_METRICS: [HalaCircuitAcceptanceMetric; 7] = [
    HalaCircuitAcceptanceMetric {
        metric_id: "formal_object_coverage_ratio",
        value: 1.0,
    },
    HalaCircuitAcceptanceMetric {
        metric_id: "required_workflow_coverage_ratio",
        value: 1.0,
    },
    HalaCircuitAcceptanceMetric {
        metric_id: "public_workflow_service_coverage_ratio",
        value: 1.0,
    },
    HalaCircuitAcceptanceMetric {
        metric_id: "public_workflow_acceptance_coverage_ratio",
        value: 1.0,
    },
    HalaCircuitAcceptanceMetric {
        metric_id: "formal_carrier_coverage_ratio",
        value: 1.0,
    },
    HalaCircuitAcceptanceMetric {
        metric_id: "min_builtin_numerical_score",
        value: 1.0,
    },
    HalaCircuitAcceptanceMetric {
        metric_id: "min_builtin_performance_score",
        value: 0.9249999999999999,
    },
];
const HALA_CIRCUIT_EMPTY_DIAGNOSTICS: [HalaCircuitDiagnosticRecord; 0] = [];
const HALA_CIRCUIT_ACCEPTANCE_CASE_REPORTS: [HalaCircuitAcceptanceCaseReport; 3] = [
    HalaCircuitAcceptanceCaseReport {
        case: HALA_CIRCUIT_ACCEPTANCE_CASES[0],
        functional_score: 1.0,
        numerical_score: 1.0,
        performance_score: 0.9249999999999999,
        failure_count: 0,
        diagnostics: &HALA_CIRCUIT_EMPTY_DIAGNOSTICS,
        accepted: true,
    },
    HalaCircuitAcceptanceCaseReport {
        case: HALA_CIRCUIT_ACCEPTANCE_CASES[1],
        functional_score: 1.0,
        numerical_score: 1.0,
        performance_score: 0.9249999999999999,
        failure_count: 0,
        diagnostics: &HALA_CIRCUIT_EMPTY_DIAGNOSTICS,
        accepted: true,
    },
    HalaCircuitAcceptanceCaseReport {
        case: HALA_CIRCUIT_ACCEPTANCE_CASES[2],
        functional_score: 1.0,
        numerical_score: 1.0,
        performance_score: 0.9249999999999999,
        failure_count: 0,
        diagnostics: &HALA_CIRCUIT_EMPTY_DIAGNOSTICS,
        accepted: true,
    },
];
const HALA_CIRCUIT_EMPTY_FAILING_GATES: [&str; 0] = [];
const HALA_CIRCUIT_ACCEPTANCE_EVALUATION: HalaCircuitAcceptanceEvaluation =
    HalaCircuitAcceptanceEvaluation {
        metrics: &HALA_CIRCUIT_ACCEPTANCE_METRICS,
        case_reports: &HALA_CIRCUIT_ACCEPTANCE_CASE_REPORTS,
        passed: true,
        failing_gate_ids: &HALA_CIRCUIT_EMPTY_FAILING_GATES,
        diagnostics: &HALA_CIRCUIT_ACCEPTANCE_EVALUATION_DIAGNOSTICS,
    };
const HALA_CIRCUIT_WORKSPACE_ASSET_INVENTORY: [HalaCircuitAssetInventoryEntry; 10] = [
    HalaCircuitAssetInventoryEntry {
        asset_path: "rsrc/hala-circuit/assets/schematic_modeling_foundation_freeze.json",
        exists: true,
        size_bytes: 57101,
        sha256: "757dd860bccfd1ca9f84e6fde7632be2dbc576910856943716793ff61113d2af",
    },
    HalaCircuitAssetInventoryEntry {
        asset_path: "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
        exists: true,
        size_bytes: 12893,
        sha256: "2ad88a63cca1328596bf03ef14635ad8a8217a94c8bc42d715f6bee60eae5bcc",
    },
    HalaCircuitAssetInventoryEntry {
        asset_path: "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
        exists: true,
        size_bytes: 5526,
        sha256: "a27c640fc17fffd8fba82251b7c8c8ece14f1ad7c8b30574fffb413c425f8914",
    },
    HalaCircuitAssetInventoryEntry {
        asset_path: "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
        exists: true,
        size_bytes: 6550,
        sha256: "abcbdcbb8e857bae4233060f3cb60ef7a2e377cf31cb54ee5bf18c51d095161d",
    },
    HalaCircuitAssetInventoryEntry {
        asset_path: "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
        exists: true,
        size_bytes: 6586,
        sha256: "ec2af376f4da2c095fbf7da4593477a1aa2e8dbfa4ff581f0533a209cc6fe56e",
    },
    HalaCircuitAssetInventoryEntry {
        asset_path: "rsrc/hala-circuit/templates/schematic_boundary_confirmation_contract.json",
        exists: true,
        size_bytes: 931,
        sha256: "dd204c65338451e1101fbdb3c9d333da419c61c69a50e3b0d616cb47350ee8e5",
    },
    HalaCircuitAssetInventoryEntry {
        asset_path: "rsrc/hala-circuit/templates/device_library_loading_contract.json",
        exists: true,
        size_bytes: 928,
        sha256: "cfa459abf89c753799f9e6f26b8512a79db85edb2a9eec6fa4b56c636f826ff7",
    },
    HalaCircuitAssetInventoryEntry {
        asset_path: "rsrc/hala-circuit/templates/solver_condition_setup_contract.json",
        exists: true,
        size_bytes: 1051,
        sha256: "0e2b265a8d2162ec502e0ecdab6ed13fb14839367a75a0a4a98c1f9830847d83",
    },
    HalaCircuitAssetInventoryEntry {
        asset_path: "rsrc/hala-circuit/bridge-plans/external_reference_exit.json",
        exists: true,
        size_bytes: 1424,
        sha256: "60570b29afe8e7c4e52f6b28c421d8f31452a19a15b2101c2a857d62b20b9e68",
    },
    HalaCircuitAssetInventoryEntry {
        asset_path: "rsrc/hala-circuit/performance-profiles/hardware_promotion_evaluation.json",
        exists: true,
        size_bytes: 1179,
        sha256: "2ef40933bd93c7f9c8c790c2f133226764d13269f38c05406e8248c9814defab",
    },
];

pub const HALA_CIRCUIT_FOUNDATION_CONTRACTS: HalaCircuitFoundationContracts =
    HalaCircuitFoundationContracts {
        packet: HALA_CIRCUIT_FOUNDATION_PACKET_ID,
        stage: HalaCircuitStage::FoundationFrozen,
        version_tag: HALA_CIRCUIT_FOUNDATION_VERSION_TAG,
        workspace_entry_id: HALA_CIRCUIT_WORKSPACE_ENTRY_ID,
        workspace_entry_asset:
            "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
        frozen_objects: &HALA_CIRCUIT_FROZEN_OBJECTS,
        public_capabilities: &HALA_CIRCUIT_PUBLIC_CAPABILITIES,
        internal_validation_capabilities: &HALA_CIRCUIT_INTERNAL_VALIDATION_CAPABILITIES,
        capability_commitments: &HALA_CIRCUIT_CAPABILITY_COMMITMENTS,
        formal_objects: &HALA_CIRCUIT_FORMAL_OBJECTS,
        formal_object_semantics: &HALA_CIRCUIT_FORMAL_OBJECT_SEMANTICS,
        parameter_semantics: &HALA_CIRCUIT_PARAMETER_SEMANTICS,
        formal_asset_packs: &HALA_CIRCUIT_FORMAL_ASSET_PACKS,
        workflows: &HALA_CIRCUIT_WORKFLOWS,
        acceptance_gates: &HALA_CIRCUIT_ACCEPTANCE_GATES,
        acceptance_cases: &HALA_CIRCUIT_ACCEPTANCE_CASES,
        template_assets: &HALA_CIRCUIT_TEMPLATE_ASSETS,
        public_sample_packages: &HALA_CIRCUIT_PUBLIC_SAMPLE_PACKAGES,
        workspace_routes: &HALA_CIRCUIT_WORKSPACE_ROUTES,
        stage_deliverables: &HALA_CIRCUIT_STAGE_DELIVERABLES,
        external_bridges: &HALA_CIRCUIT_EXTERNAL_BRIDGES,
        runtime_alignment: &HALA_CIRCUIT_RUNTIME_ALIGNMENT,
        integration_targets: &HALA_CIRCUIT_INTEGRATION_TARGETS,
        reference_profiles: &HALA_CIRCUIT_REFERENCE_PROFILES,
        shared_foundation_alignment: &HALA_CIRCUIT_SHARED_FOUNDATION_ALIGNMENT,
        shared_foundation_reuse_points: &HALA_CIRCUIT_SHARED_FOUNDATION_REUSE_POINTS,
        reference_alignment: &HALA_CIRCUIT_REFERENCE_ALIGNMENT,
        external_bridge_policy: HALA_CIRCUIT_EXTERNAL_BRIDGE_POLICY,
        asset_paths: &HALA_CIRCUIT_ASSET_PATHS,
        hardware_promotion: HALA_CIRCUIT_HARDWARE_PROMOTION,
        diagnostics: &HALA_CIRCUIT_FOUNDATION_DIAGNOSTICS,
    };

pub const HALA_CIRCUIT_FOUNDATION_WORKSPACE: HalaCircuitFoundationWorkspaceEntry =
    HalaCircuitFoundationWorkspaceEntry {
        entry_id: HALA_CIRCUIT_WORKSPACE_ENTRY_ID,
        foundation_packet_asset:
            "rsrc/hala-circuit/assets/schematic_modeling_foundation_freeze.json",
        route_contracts: &HALA_CIRCUIT_WORKSPACE_ROUTES,
        public_sample_packages: &HALA_CIRCUIT_PUBLIC_SAMPLE_PACKAGES,
        template_assets: &HALA_CIRCUIT_TEMPLATE_ASSETS,
        acceptance_evaluation: HALA_CIRCUIT_ACCEPTANCE_EVALUATION,
        asset_inventory: &HALA_CIRCUIT_WORKSPACE_ASSET_INVENTORY,
        integration_targets: &HALA_CIRCUIT_INTEGRATION_TARGETS,
        diagnostics: &HALA_CIRCUIT_WORKSPACE_DIAGNOSTICS,
        asset_path: "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
    };

// ── Modified Nodal Analysis (MNA) ──

pub fn hala_circuit_foundation_asset_path(asset_id: &str) -> Option<&'static str> {
    match asset_id {
        "foundation_packet" => Some(HALA_CIRCUIT_ASSET_PATHS[0]),
        "foundation_workspace_entry" => Some(HALA_CIRCUIT_ASSET_PATHS[1]),
        "teaching_voltage_divider" => Some(HALA_CIRCUIT_ASSET_PATHS[2]),
        "device_library_rc_filter_repro" => Some(HALA_CIRCUIT_ASSET_PATHS[3]),
        "solver_condition_lc_startup" => Some(HALA_CIRCUIT_ASSET_PATHS[4]),
        "schematic_boundary_confirmation_contract" => Some(HALA_CIRCUIT_ASSET_PATHS[5]),
        "device_library_loading_contract" => Some(HALA_CIRCUIT_ASSET_PATHS[6]),
        "solver_condition_setup_contract" => Some(HALA_CIRCUIT_ASSET_PATHS[7]),
        "external_reference_exit" => Some(HALA_CIRCUIT_ASSET_PATHS[8]),
        "hardware_promotion_evaluation" => Some(HALA_CIRCUIT_ASSET_PATHS[9]),
        _ => None,
    }
}

pub fn hala_circuit_foundation_json() -> &'static str {
    HALA_CIRCUIT_FOUNDATION_PACKET_JSON
}

pub fn hala_circuit_workspace_entry_json() -> &'static str {
    HALA_CIRCUIT_FOUNDATION_WORKSPACE_ENTRY_JSON
}

pub fn hala_circuit_foundation_packet_json() -> &'static str {
    HALA_CIRCUIT_FOUNDATION_PACKET_JSON
}

pub fn hala_circuit_foundation_workspace_entry_json() -> &'static str {
    HALA_CIRCUIT_FOUNDATION_WORKSPACE_ENTRY_JSON
}

pub fn hala_circuit_foundation_asset_ids() -> &'static [&'static str] {
    &HALA_CIRCUIT_FOUNDATION_ASSET_IDS
}

pub fn hala_circuit_foundation_contracts() -> &'static HalaCircuitFoundationContracts {
    &HALA_CIRCUIT_FOUNDATION_CONTRACTS
}

pub fn hala_circuit_foundation_workspace_entry() -> HalaCircuitFoundationWorkspaceEntry {
    HALA_CIRCUIT_FOUNDATION_WORKSPACE
}

pub fn hala_circuit_public_capability_ids() -> &'static [&'static str] {
    &HALA_CIRCUIT_PUBLIC_CAPABILITIES
}

pub fn hala_circuit_internal_validation_capability_ids() -> &'static [&'static str] {
    &HALA_CIRCUIT_INTERNAL_VALIDATION_CAPABILITIES
}

pub fn hala_circuit_capability_commitments() -> &'static [HalaCircuitCapabilityCommitment] {
    &HALA_CIRCUIT_CAPABILITY_COMMITMENTS
}

pub fn hala_circuit_runtime_alignment() -> &'static [&'static str] {
    &HALA_CIRCUIT_RUNTIME_ALIGNMENT
}

pub fn hala_circuit_integration_targets() -> &'static [&'static str] {
    &HALA_CIRCUIT_INTEGRATION_TARGETS
}

pub fn hala_circuit_reference_profiles() -> &'static [&'static str] {
    &HALA_CIRCUIT_REFERENCE_PROFILES
}

pub fn hala_circuit_asset_paths() -> &'static [&'static str] {
    &HALA_CIRCUIT_ASSET_PATHS
}

pub fn hala_circuit_hardware_evaluation_lanes() -> &'static [&'static str] {
    &HALA_CIRCUIT_HARDWARE_EVALUATION_LANES
}

pub fn hala_circuit_formal_objects() -> &'static [HalaCircuitFormalObject] {
    &HALA_CIRCUIT_FORMAL_OBJECTS
}

pub fn hala_circuit_formal_object_semantics() -> &'static [HalaCircuitFormalObjectSemantic] {
    &HALA_CIRCUIT_FORMAL_OBJECT_SEMANTICS
}

pub fn hala_circuit_parameter_semantics() -> &'static [HalaCircuitParameterSemantic] {
    &HALA_CIRCUIT_PARAMETER_SEMANTICS
}

pub fn hala_circuit_formal_asset_packs() -> &'static [HalaCircuitFormalAssetPack] {
    &HALA_CIRCUIT_FORMAL_ASSET_PACKS
}

pub fn hala_circuit_workflow_contracts() -> &'static [HalaCircuitWorkflowContract] {
    &HALA_CIRCUIT_WORKFLOWS
}

pub fn hala_circuit_acceptance_gates() -> &'static [HalaCircuitAcceptanceGate] {
    &HALA_CIRCUIT_ACCEPTANCE_GATES
}

pub fn hala_circuit_acceptance_cases() -> &'static [HalaCircuitAcceptanceCase] {
    &HALA_CIRCUIT_ACCEPTANCE_CASES
}

pub fn hala_circuit_template_assets() -> &'static [HalaCircuitTemplateAsset] {
    &HALA_CIRCUIT_TEMPLATE_ASSETS
}

pub fn hala_circuit_public_sample_packages() -> &'static [HalaCircuitPublicSamplePackage] {
    &HALA_CIRCUIT_PUBLIC_SAMPLE_PACKAGES
}

pub fn hala_circuit_workspace_routes() -> &'static [HalaCircuitWorkspaceRoute] {
    &HALA_CIRCUIT_WORKSPACE_ROUTES
}

pub fn hala_circuit_stage_deliverables() -> &'static [HalaCircuitStageDeliverable] {
    &HALA_CIRCUIT_STAGE_DELIVERABLES
}

pub fn hala_circuit_external_bridges() -> &'static [HalaCircuitExternalBridge] {
    &HALA_CIRCUIT_EXTERNAL_BRIDGES
}

pub fn hala_circuit_shared_foundation_alignment() -> &'static [HalaCircuitAlignmentEntry] {
    &HALA_CIRCUIT_SHARED_FOUNDATION_ALIGNMENT
}

pub fn hala_circuit_shared_foundation_reuse_points(
) -> &'static [HalaCircuitSharedFoundationReusePoint] {
    &HALA_CIRCUIT_SHARED_FOUNDATION_REUSE_POINTS
}

pub fn hala_circuit_reference_alignment() -> &'static [HalaCircuitAlignmentEntry] {
    &HALA_CIRCUIT_REFERENCE_ALIGNMENT
}

pub fn hala_circuit_external_bridge_policy() -> HalaCircuitExternalBridgePolicy {
    HALA_CIRCUIT_EXTERNAL_BRIDGE_POLICY
}

pub fn hala_circuit_hardware_promotion_evaluation() -> HalaCircuitHardwarePromotionEvaluation {
    HALA_CIRCUIT_HARDWARE_PROMOTION
}

pub fn hala_circuit_foundation_diagnostics() -> &'static [HalaCircuitDiagnosticRecord] {
    &HALA_CIRCUIT_FOUNDATION_DIAGNOSTICS
}

pub fn hala_circuit_acceptance_evaluation() -> HalaCircuitAcceptanceEvaluation {
    HALA_CIRCUIT_ACCEPTANCE_EVALUATION
}

pub fn hala_circuit_acceptance_metric(
    metric_id: &str,
) -> Option<&'static HalaCircuitAcceptanceMetric> {
    HALA_CIRCUIT_ACCEPTANCE_METRICS
        .iter()
        .find(|item| item.metric_id == metric_id)
}

pub fn hala_circuit_workspace_asset_inventory() -> &'static [HalaCircuitAssetInventoryEntry] {
    &HALA_CIRCUIT_WORKSPACE_ASSET_INVENTORY
}

pub fn hala_circuit_workspace_asset_inventory_entry(
    asset_path: &str,
) -> Option<&'static HalaCircuitAssetInventoryEntry> {
    HALA_CIRCUIT_WORKSPACE_ASSET_INVENTORY
        .iter()
        .find(|item| item.asset_path == asset_path)
}

pub fn hala_circuit_workspace_diagnostics() -> &'static [HalaCircuitDiagnosticRecord] {
    &HALA_CIRCUIT_WORKSPACE_DIAGNOSTICS
}

pub fn hala_circuit_formal_object(object_id: &str) -> Option<&'static HalaCircuitFormalObject> {
    HALA_CIRCUIT_FORMAL_OBJECTS
        .iter()
        .find(|item| item.object_id == object_id)
}

pub fn hala_circuit_formal_object_semantic(
    object_id: &str,
) -> Option<&'static HalaCircuitFormalObjectSemantic> {
    HALA_CIRCUIT_FORMAL_OBJECT_SEMANTICS
        .iter()
        .find(|item| item.object_id == object_id)
}

pub fn hala_circuit_parameter_semantic(
    family_id: &str,
) -> Option<&'static HalaCircuitParameterSemantic> {
    HALA_CIRCUIT_PARAMETER_SEMANTICS
        .iter()
        .find(|item| item.family_id == family_id)
}

pub fn hala_circuit_formal_asset_pack(
    pack_id: &str,
) -> Option<&'static HalaCircuitFormalAssetPack> {
    HALA_CIRCUIT_FORMAL_ASSET_PACKS
        .iter()
        .find(|item| item.pack_id == pack_id)
}

pub fn hala_circuit_workflow_contract(
    workflow_id: &str,
) -> Option<&'static HalaCircuitWorkflowContract> {
    HALA_CIRCUIT_WORKFLOWS
        .iter()
        .find(|item| item.workflow_id == workflow_id)
}

pub fn hala_circuit_capability_commitment(
    capability_id: &str,
) -> Option<&'static HalaCircuitCapabilityCommitment> {
    HALA_CIRCUIT_CAPABILITY_COMMITMENTS
        .iter()
        .find(|item| item.capability_id == capability_id)
}

pub fn hala_circuit_acceptance_gate(gate_id: &str) -> Option<&'static HalaCircuitAcceptanceGate> {
    HALA_CIRCUIT_ACCEPTANCE_GATES
        .iter()
        .find(|item| item.gate_id == gate_id)
}

pub fn hala_circuit_acceptance_case(case_id: &str) -> Option<&'static HalaCircuitAcceptanceCase> {
    HALA_CIRCUIT_ACCEPTANCE_CASES
        .iter()
        .find(|item| item.case_id == case_id)
}

pub fn hala_circuit_template_asset(template_id: &str) -> Option<&'static HalaCircuitTemplateAsset> {
    HALA_CIRCUIT_TEMPLATE_ASSETS
        .iter()
        .find(|item| item.template_id == template_id)
}

pub fn hala_circuit_public_sample_package(
    sample_id: &str,
) -> Option<&'static HalaCircuitPublicSamplePackage> {
    HALA_CIRCUIT_PUBLIC_SAMPLE_PACKAGES
        .iter()
        .find(|item| item.sample_id == sample_id)
}

pub fn hala_circuit_regression_sample_asset_path(bundle_name: &str) -> Option<&'static str> {
    HALA_CIRCUIT_PUBLIC_SAMPLE_PACKAGES
        .iter()
        .find(|item| item.bundle_name == bundle_name)
        .map(|item| item.asset_path)
}

pub fn hala_circuit_formal_asset_document_paths(
    bundle_name: &str,
) -> Option<[&'static str; 7]> {
    let sample_path = hala_circuit_regression_sample_asset_path(bundle_name)?;
    Some([
        HALA_CIRCUIT_FORMAL_ASSET_SHARED_PATHS[0],
        HALA_CIRCUIT_FORMAL_ASSET_SHARED_PATHS[1],
        HALA_CIRCUIT_FORMAL_ASSET_SHARED_PATHS[2],
        HALA_CIRCUIT_FORMAL_ASSET_SHARED_PATHS[3],
        HALA_CIRCUIT_FORMAL_ASSET_SHARED_PATHS[4],
        HALA_CIRCUIT_FORMAL_ASSET_SHARED_PATHS[5],
        sample_path,
    ])
}

pub fn hala_circuit_is_formal_asset_document_path(
    bundle_name: &str,
    asset_path: &str,
) -> bool {
    hala_circuit_formal_asset_document_paths(bundle_name)
        .map(|paths| paths.contains(&asset_path))
        .unwrap_or(false)
}

pub fn hala_circuit_load_formal_asset_document_at<P: AsRef<Path>>(
    root: P,
    bundle_name: &str,
    asset_path: &str,
) -> io::Result<HalaCircuitFormalAssetDocument> {
    if !hala_circuit_is_formal_asset_document_path(bundle_name, asset_path) {
        return Err(io::Error::new(
            ErrorKind::InvalidInput,
            format!(
                "asset path '{asset_path}' is not part of the formal asset document set for '{bundle_name}'"
            ),
        ));
    }

    let resolved_path = root.as_ref().join(asset_path);
    let document_text = fs::read_to_string(&resolved_path)?;
    Ok(HalaCircuitFormalAssetDocument {
        asset_path: asset_path.to_string(),
        resolved_path,
        document_text,
    })
}

pub fn hala_circuit_load_formal_asset_documents_at<P: AsRef<Path>>(
    root: P,
    bundle_name: &str,
) -> io::Result<Vec<HalaCircuitFormalAssetDocument>> {
    let Some(paths) = hala_circuit_formal_asset_document_paths(bundle_name) else {
        return Err(io::Error::new(
            ErrorKind::InvalidInput,
            format!("unknown formal asset regression sample '{bundle_name}'"),
        ));
    };

    paths
        .into_iter()
        .map(|asset_path| hala_circuit_load_formal_asset_document_at(&root, bundle_name, asset_path))
        .collect()
}

pub fn hala_circuit_workspace_route(route_id: &str) -> Option<&'static HalaCircuitWorkspaceRoute> {
    HALA_CIRCUIT_WORKSPACE_ROUTES
        .iter()
        .find(|item| item.route_id == route_id)
}

pub fn hala_circuit_stage_deliverable(
    deliverable_id: &str,
) -> Option<&'static HalaCircuitStageDeliverable> {
    HALA_CIRCUIT_STAGE_DELIVERABLES
        .iter()
        .find(|item| item.deliverable_id == deliverable_id)
}

pub fn hala_circuit_external_bridge(bridge_id: &str) -> Option<&'static HalaCircuitExternalBridge> {
    HALA_CIRCUIT_EXTERNAL_BRIDGES
        .iter()
        .find(|item| item.bridge_id == bridge_id)
}

pub fn hala_circuit_shared_foundation_reuse_point(
    reuse_id: &str,
) -> Option<&'static HalaCircuitSharedFoundationReusePoint> {
    HALA_CIRCUIT_SHARED_FOUNDATION_REUSE_POINTS
        .iter()
        .find(|item| item.reuse_id == reuse_id)
}

fn hala_circuit_default_project_root() -> PathBuf {
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("..").join("..");
    root.canonicalize().unwrap_or(root)
}

fn hala_circuit_normalize_asset_text(text: &str) -> String {
    text.replace("\r\n", "\n")
}

pub fn hala_circuit_verify_foundation_assets() -> HalaCircuitAssetSyncReport {
    hala_circuit_verify_foundation_assets_at(hala_circuit_default_project_root())
}

pub fn hala_circuit_verify_foundation_assets_at<P: AsRef<Path>>(
    root: P,
) -> HalaCircuitAssetSyncReport {
    let root_path = root.as_ref().to_path_buf();
    let mut missing_assets = Vec::new();
    let mut drifted_assets = Vec::new();
    let mut asset_statuses = Vec::with_capacity(HALA_CIRCUIT_FOUNDATION_ASSET_IDS.len());

    for asset_id in HALA_CIRCUIT_FOUNDATION_ASSET_IDS {
        let asset_path = hala_circuit_foundation_asset_path(asset_id)
            .expect("foundation asset id should resolve to a path");
        let expected_text = hala_circuit_foundation_asset_text(asset_id)
            .expect("foundation asset id should resolve to embedded text");
        let resolved_path = root_path.join(asset_path);
        let exists = resolved_path.is_file();
        let mut drift_fields = Vec::new();
        let mut in_sync = false;

        if !exists {
            missing_assets.push(asset_path);
            drift_fields.push("missing");
        } else {
            match fs::read_to_string(&resolved_path) {
                Ok(actual_text) => {
                    if hala_circuit_normalize_asset_text(&actual_text)
                        != hala_circuit_normalize_asset_text(expected_text)
                    {
                        drift_fields.push("document");
                    } else {
                        in_sync = true;
                    }
                }
                Err(_) => drift_fields.push("read_failed"),
            }
        }

        if !in_sync {
            drifted_assets.push(asset_path);
        }

        asset_statuses.push(HalaCircuitAssetStatus {
            asset_id,
            asset_path,
            resolved_path,
            exists,
            in_sync,
            drift_fields,
        });
    }

    let mut diagnostics = Vec::new();
    if !missing_assets.is_empty() {
        diagnostics.push(HalaCircuitAssetSyncDiagnostic {
            code: "HALA_CIRCUIT_RESOURCE_ASSETS_MISSING",
            severity: HalaCircuitDiagnosticSeverity::Warning,
            message:
                "one or more frozen schematic-modeling assets are missing from the foundation asset set",
        });
    }
    if !drifted_assets.is_empty() {
        diagnostics.push(HalaCircuitAssetSyncDiagnostic {
            code: "HALA_CIRCUIT_RESOURCE_ASSET_DRIFT",
            severity: HalaCircuitDiagnosticSeverity::Warning,
            message:
                "one or more frozen schematic-modeling assets have drifted away from the embedded foundation contract",
        });
    }
    if diagnostics.is_empty() {
        diagnostics.push(HalaCircuitAssetSyncDiagnostic {
            code: "HALA_CIRCUIT_RESOURCE_ASSETS_IN_SYNC",
            severity: HalaCircuitDiagnosticSeverity::Info,
            message: "all frozen schematic-modeling assets match the embedded foundation contract",
        });
    }

    HalaCircuitAssetSyncReport {
        root_path,
        checked_assets: asset_statuses.len(),
        in_sync: missing_assets.is_empty() && drifted_assets.is_empty(),
        missing_assets,
        drifted_assets,
        asset_statuses,
        diagnostics,
    }
}

pub struct Circuit {
    pub n_nodes: usize,
    resistors: Vec<(usize, usize, f64)>,
    capacitors: Vec<(usize, usize, f64)>,
    inductors: Vec<(usize, usize, f64)>,
    voltage_sources: Vec<(usize, usize, f64)>,
    current_sources: Vec<(usize, usize, f64)>,
}

pub struct DCResult {
    pub node_voltages: Vec<f64>,
    pub branch_currents: Vec<f64>,
}

impl Circuit {
    pub fn new(n_nodes: usize) -> Self {
        Circuit {
            n_nodes,
            resistors: Vec::new(),
            capacitors: Vec::new(),
            inductors: Vec::new(),
            voltage_sources: Vec::new(),
            current_sources: Vec::new(),
        }
    }
    pub fn add_resistor(&mut self, n1: usize, n2: usize, r: f64) {
        self.resistors.push((n1, n2, r));
    }
    pub fn add_capacitor(&mut self, n1: usize, n2: usize, c: f64) {
        self.capacitors.push((n1, n2, c));
    }
    pub fn add_inductor(&mut self, n1: usize, n2: usize, l: f64) {
        self.inductors.push((n1, n2, l));
    }
    pub fn add_voltage_source(&mut self, n_pos: usize, n_neg: usize, v: f64) {
        self.voltage_sources.push((n_pos, n_neg, v));
    }
    pub fn add_current_source(&mut self, n_pos: usize, n_neg: usize, i: f64) {
        self.current_sources.push((n_pos, n_neg, i));
    }

    pub fn dc_analysis(&self) -> Result<DCResult, &'static str> {
        let n = self.n_nodes; // node 0 = ground
        let nv = self.voltage_sources.len();
        let sz = (n - 1) + nv;
        let mut a = vec![vec![0.0; sz]; sz];
        let mut b = vec![0.0; sz];
        // Stamp resistors
        for &(n1, n2, r) in &self.resistors {
            let g = 1.0 / r;
            if n1 > 0 {
                a[n1 - 1][n1 - 1] += g;
            }
            if n2 > 0 {
                a[n2 - 1][n2 - 1] += g;
            }
            if n1 > 0 && n2 > 0 {
                a[n1 - 1][n2 - 1] -= g;
                a[n2 - 1][n1 - 1] -= g;
            }
        }
        // Stamp current sources
        for &(np, nn, i) in &self.current_sources {
            if np > 0 {
                b[np - 1] += i;
            }
            if nn > 0 {
                b[nn - 1] -= i;
            }
        }
        // Stamp voltage sources
        for (i, &(np, nn, v)) in self.voltage_sources.iter().enumerate() {
            let idx = n - 1 + i;
            if np > 0 {
                a[np - 1][idx] += 1.0;
                a[idx][np - 1] += 1.0;
            }
            if nn > 0 {
                a[nn - 1][idx] -= 1.0;
                a[idx][nn - 1] -= 1.0;
            }
            b[idx] = v;
        }
        let x = gauss_solve(&a, &b)?;
        let mut voltages = vec![0.0]; // node 0 = 0V
        voltages.extend_from_slice(&x[..n - 1]);
        let branch_currents = x[n - 1..].to_vec();
        Ok(DCResult {
            node_voltages: voltages,
            branch_currents,
        })
    }

    pub fn ac_analysis(&self, freq: f64) -> Result<Vec<(f64, f64)>, &'static str> {
        let w = 2.0 * PI * freq;
        let n = self.n_nodes;
        if n == 0 {
            return Ok(Vec::new());
        }
        let nv = self.voltage_sources.len();
        let nl = self.inductors.len();
        let sz = (n - 1) + nv + nl;
        if sz == 0 {
            return Ok(vec![(0.0, 0.0); n]);
        }
        let mut ar = vec![vec![0.0; sz]; sz];
        let mut ai = vec![vec![0.0; sz]; sz];
        let mut br = vec![0.0; sz];
        let bi = vec![0.0; sz];
        // Resistors
        for &(n1, n2, r) in &self.resistors {
            let g = 1.0 / r;
            if n1 > 0 {
                ar[n1 - 1][n1 - 1] += g;
            }
            if n2 > 0 {
                ar[n2 - 1][n2 - 1] += g;
            }
            if n1 > 0 && n2 > 0 {
                ar[n1 - 1][n2 - 1] -= g;
                ar[n2 - 1][n1 - 1] -= g;
            }
        }
        // Capacitors: Y = jwC
        for &(n1, n2, c) in &self.capacitors {
            let bc = w * c;
            if n1 > 0 {
                ai[n1 - 1][n1 - 1] += bc;
            }
            if n2 > 0 {
                ai[n2 - 1][n2 - 1] += bc;
            }
            if n1 > 0 && n2 > 0 {
                ai[n1 - 1][n2 - 1] -= bc;
                ai[n2 - 1][n1 - 1] -= bc;
            }
        }
        // Current sources
        for &(np, nn, i) in &self.current_sources {
            if np > 0 {
                br[np - 1] += i;
            }
            if nn > 0 {
                br[nn - 1] -= i;
            }
        }
        // Voltage sources
        for (i, &(np, nn, v)) in self.voltage_sources.iter().enumerate() {
            let idx = n - 1 + i;
            if np > 0 {
                ar[np - 1][idx] += 1.0;
                ar[idx][np - 1] += 1.0;
            }
            if nn > 0 {
                ar[nn - 1][idx] -= 1.0;
                ar[idx][nn - 1] -= 1.0;
            }
            br[idx] = v;
        }
        // Inductors use explicit branch-current unknowns in AC MNA.
        for (i, &(n1, n2, l)) in self.inductors.iter().enumerate() {
            let idx = n - 1 + nv + i;
            if n1 > 0 {
                ar[n1 - 1][idx] += 1.0;
                ar[idx][n1 - 1] += 1.0;
            }
            if n2 > 0 {
                ar[n2 - 1][idx] -= 1.0;
                ar[idx][n2 - 1] -= 1.0;
            }
            ai[idx][idx] -= w * l;
        }

        let solution = complex_gauss_solve(&ar, &ai, &br, &bi)?;
        let mut node_voltages = Vec::with_capacity(n);
        node_voltages.push((0.0, 0.0));
        for &(vr, vi) in solution.iter().take(n - 1) {
            node_voltages.push(((vr * vr + vi * vi).sqrt(), vi.atan2(vr).to_degrees()));
        }
        Ok(node_voltages)
    }
}

// ── Component helpers ──

pub fn series_resistance(resistors: &[f64]) -> f64 {
    resistors.iter().sum()
}
pub fn parallel_resistance(resistors: &[f64]) -> f64 {
    1.0 / resistors.iter().map(|r| 1.0 / r).sum::<f64>()
}
pub fn voltage_divider(vin: f64, r1: f64, r2: f64) -> f64 {
    vin * r2 / (r1 + r2)
}
pub fn current_divider(i_total: f64, r1: f64, r2: f64) -> f64 {
    i_total * r2 / (r1 + r2)
}
pub fn resonant_frequency(l: f64, c: f64) -> f64 {
    1.0 / (2.0 * PI * (l * c).sqrt())
}
pub fn impedance_rlc_series(r: f64, l: f64, c: f64, freq: f64) -> (f64, f64) {
    let w = 2.0 * PI * freq;
    let xl = w * l;
    let xc = 1.0 / (w * c);
    (r, xl - xc)
}
pub fn rc_time_constant(r: f64, c: f64) -> f64 {
    r * c
}
pub fn rl_time_constant(r: f64, l: f64) -> f64 {
    l / r
}
pub fn power_dissipated(v: f64, r: f64) -> f64 {
    v * v / r
}

fn gauss_solve(a: &[Vec<f64>], b: &[f64]) -> Result<Vec<f64>, &'static str> {
    let n = b.len();
    let mut aug: Vec<Vec<f64>> = a
        .iter()
        .enumerate()
        .map(|(i, row)| {
            let mut r = row.clone();
            r.push(b[i]);
            r
        })
        .collect();
    for col in 0..n {
        let max_row = (col..n)
            .max_by(|&i, &j| aug[i][col].abs().partial_cmp(&aug[j][col].abs()).unwrap())
            .unwrap();
        aug.swap(col, max_row);
        if aug[col][col].abs() < 1e-15 {
            return Err("Singular");
        }
        for row in (col + 1)..n {
            let f = aug[row][col] / aug[col][col];
            for j in col..=n {
                aug[row][j] -= f * aug[col][j];
            }
        }
    }
    let mut x = vec![0.0; n];
    for i in (0..n).rev() {
        x[i] = aug[i][n];
        for j in (i + 1)..n {
            x[i] -= aug[i][j] * x[j];
        }
        x[i] /= aug[i][i];
    }
    Ok(x)
}

fn complex_gauss_solve(
    ar: &[Vec<f64>],
    ai: &[Vec<f64>],
    br: &[f64],
    bi: &[f64],
) -> Result<Vec<(f64, f64)>, &'static str> {
    let n = br.len();
    let mut a = vec![vec![0.0; 2 * n]; 2 * n];
    let mut b = vec![0.0; 2 * n];

    for row in 0..n {
        b[row] = br[row];
        b[row + n] = bi[row];
        for col in 0..n {
            a[row][col] = ar[row][col];
            a[row][col + n] = -ai[row][col];
            a[row + n][col] = ai[row][col];
            a[row + n][col + n] = ar[row][col];
        }
    }

    let x = gauss_solve(&a, &b)?;
    Ok((0..n).map(|idx| (x[idx], x[idx + n])).collect())
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::Value;
    use std::env;
    use std::time::{SystemTime, UNIX_EPOCH};

    #[test]
    fn test_voltage_divider() {
        assert!((voltage_divider(10.0, 1000.0, 1000.0) - 5.0).abs() < 1e-10);
    }

    #[test]
    fn test_dc_analysis() {
        let mut c = Circuit::new(3);
        c.add_voltage_source(1, 0, 10.0);
        c.add_resistor(1, 2, 1000.0);
        c.add_resistor(2, 0, 1000.0);
        let r = c.dc_analysis().unwrap();
        assert!((r.node_voltages[2] - 5.0).abs() < 0.01);
    }

    #[test]
    fn test_ac_analysis_rc_lowpass_response() {
        let mut c = Circuit::new(3);
        c.add_voltage_source(1, 0, 1.0);
        c.add_resistor(1, 2, 1000.0);
        c.add_capacitor(2, 0, 1e-6);

        let cutoff = 1.0 / (2.0 * PI * 1000.0 * 1e-6);
        let r = c.ac_analysis(cutoff).unwrap();

        assert!((r[2].0 - (1.0 / 2.0_f64.sqrt())).abs() < 0.01);
        assert!((r[2].1 + 45.0).abs() < 1.0);
    }

    #[test]
    fn test_ac_analysis_rl_lowpass_response() {
        let mut c = Circuit::new(3);
        c.add_voltage_source(1, 0, 1.0);
        c.add_inductor(1, 2, 1e-3);
        c.add_resistor(2, 0, 1000.0);

        let cutoff = 1000.0 / (2.0 * PI * 1e-3);
        let r = c.ac_analysis(cutoff).unwrap();

        assert!((r[2].0 - (1.0 / 2.0_f64.sqrt())).abs() < 0.01);
        assert!((r[2].1 + 45.0).abs() < 1.0);
    }

    #[test]
    fn test_foundation_contract_surface() {
        let foundation = hala_circuit_foundation_contracts();
        let workspace = hala_circuit_foundation_workspace_entry();
        let hardware = hala_circuit_hardware_promotion_evaluation();

        assert_eq!(foundation.packet, HALA_CIRCUIT_FOUNDATION_PACKET_ID);
        assert_eq!(foundation.stage.as_str(), "foundation_frozen");
        assert_eq!(foundation.version_tag, HALA_CIRCUIT_FOUNDATION_VERSION_TAG);
        assert_eq!(
            foundation.workspace_entry_id,
            HALA_CIRCUIT_WORKSPACE_ENTRY_ID
        );
        assert_eq!(foundation.formal_objects.len(), 4);
        assert_eq!(foundation.formal_object_semantics.len(), 4);
        assert_eq!(foundation.parameter_semantics.len(), 8);
        assert_eq!(foundation.formal_asset_packs.len(), 3);
        assert_eq!(foundation.capability_commitments.len(), 17);
        assert_eq!(foundation.acceptance_cases.len(), 3);
        assert_eq!(foundation.acceptance_gates.len(), 7);
        assert_eq!(foundation.public_sample_packages.len(), 3);
        assert_eq!(foundation.workspace_routes.len(), 3);
        assert_eq!(foundation.stage_deliverables.len(), 7);
        assert_eq!(foundation.shared_foundation_reuse_points.len(), 5);
        assert_eq!(workspace.entry_id, HALA_CIRCUIT_WORKSPACE_ENTRY_ID);
        assert_eq!(workspace.route_contracts.len(), 3);
        assert_eq!(workspace.public_sample_packages.len(), 3);
        assert_eq!(hardware.profile_id, "hardware_promotion_evaluation");
        assert_eq!(hardware.stage.as_str(), "foundation_frozen");
        assert_eq!(hardware.promotion_lanes.len(), 3);
    }

    #[test]
    fn test_foundation_lookup_surface() {
        for asset_id in hala_circuit_foundation_asset_ids() {
            assert!(hala_circuit_foundation_asset_text(asset_id).is_some());
            assert!(hala_circuit_foundation_asset_path(asset_id).is_some());
        }

        assert!(hala_circuit_formal_object("schematic_object").is_some());
        let semantic = hala_circuit_formal_object_semantic("schematic_object")
            .expect("schematic semantics should be published");
        assert_eq!(
            semantic.schema_version,
            HALA_CIRCUIT_FORMAL_OBJECT_SCHEMA_TAG
        );
        assert!(semantic.payload_fields.contains(&"components"));
        assert!(semantic.runtime_alignment.contains(&"memory.object_pool"));
        assert_eq!(hala_circuit_parameter_semantics().len(), 8);
        let mosfet_semantic = hala_circuit_parameter_semantic("mosfet_model_value")
            .expect("mosfet parameter semantics should be published");
        assert_eq!(mosfet_semantic.component_kinds, &["mosfet"][..]);
        assert_eq!(
            mosfet_semantic.required_workflows,
            &[
                "device_and_netlist_asset_loading",
                "solver_strategy_and_operating_condition_configuration",
            ][..]
        );
        let generic_scalar = hala_circuit_parameter_semantic("generic_scalar_value")
            .expect("generic scalar parameter semantics should be published");
        assert_eq!(generic_scalar.parameter_keys, &["value"][..]);
        assert_eq!(
            generic_scalar.required_workflows,
            &["device_and_netlist_asset_loading"][..]
        );
        assert_eq!(hala_circuit_formal_asset_packs().len(), 3);
        let result_object_pack = hala_circuit_formal_asset_pack("circuit_result_object_package")
            .expect("result object formal asset pack should be published");
        assert_eq!(
            result_object_pack.asset_path,
            "circuit_result_object_package"
        );
        assert_eq!(
            result_object_pack.carrier_objects,
            &HALA_CIRCUIT_FROZEN_OBJECTS
        );
        assert_eq!(
            result_object_pack.contained_assets,
            &[
                "circuit_result_object_package/schematic_object",
                "netlist_solver_cache_package/connection_topology_table",
                "circuit_result_object_package/layout_record",
                "circuit_result_object_package/explanation_card",
            ][..]
        );
        let regression_pack =
            hala_circuit_formal_asset_pack("industry_case_regression_sample_package")
                .expect("regression sample formal asset pack should be published");
        assert_eq!(
            regression_pack.contained_assets,
            &HALA_CIRCUIT_ACCEPTANCE_EVIDENCE_ASSETS
        );
        assert_eq!(
            regression_pack.commitment,
            HalaCircuitCommitmentLevel::PublicMainline
        );
        assert_eq!(hala_circuit_capability_commitments().len(), 17);
        let formal_schematic_object = hala_circuit_capability_commitment("formal_schematic_object")
            .expect("formal schematic capability commitment should be published");
        assert_eq!(
            formal_schematic_object.commitment,
            HalaCircuitCommitmentLevel::PublicMainline
        );
        assert_eq!(
            formal_schematic_object.promotion_stage,
            HalaCircuitStage::FoundationFrozen
        );
        assert_eq!(
            formal_schematic_object.acceptance_evidence,
            &HALA_CIRCUIT_ACCEPTANCE_EVIDENCE_ASSETS
        );
        let ltspice_reference_lane =
            hala_circuit_capability_commitment("ltspice_workflow_reference_lane")
                .expect("LTspice reference lane capability commitment should be published");
        assert_eq!(
            ltspice_reference_lane.commitment,
            HalaCircuitCommitmentLevel::InternalValidation
        );
        assert_eq!(
            ltspice_reference_lane.promotion_stage,
            HalaCircuitStage::FirstUsableCapability
        );
        assert_eq!(
            ltspice_reference_lane.acceptance_evidence,
            &HALA_CIRCUIT_LTSPICE_REFERENCE_LANE_EVIDENCE
        );
        assert!(hala_circuit_workflow_contract(
            "solver_strategy_and_operating_condition_configuration"
        )
        .is_some());
        let solver_workflow = hala_circuit_workflow_contract(
            "solver_strategy_and_operating_condition_configuration",
        )
        .expect("solver workflow contract should be published");
        assert_eq!(
            solver_workflow.derived_outputs,
            &HALA_CIRCUIT_SOLVER_DERIVED_OUTPUTS
        );
        assert!(hala_circuit_acceptance_gate("formal_carrier_coverage").is_some());
        assert!(hala_circuit_acceptance_case("solver_condition_lc_startup_bundle").is_some());
        assert!(hala_circuit_template_asset("hardware_promotion_evaluation").is_some());
        assert!(hala_circuit_public_sample_package("teaching_voltage_divider_bundle").is_some());
        assert!(hala_circuit_workspace_route("circuit.schematic.project_space_entry").is_some());
        assert!(hala_circuit_external_bridge("pspice_capability_threshold").is_some());
        assert_eq!(hala_circuit_shared_foundation_reuse_points().len(), 5);
        let numeric_reuse =
            hala_circuit_shared_foundation_reuse_point("numeric_special_function_core_reuse")
                .expect("numeric core reuse point should be published");
        assert_eq!(
            numeric_reuse.foundation_owner,
            "numeric.special_function_core"
        );
        assert_eq!(numeric_reuse.alignment_key, "numeric_special_function_core");
        assert!(numeric_reuse
            .reusable_artifacts
            .contains(&"parameter_semantic_numeric_policy"));
        assert_eq!(
            numeric_reuse.consuming_workflows,
            &[
                "device_and_netlist_asset_loading",
                "solver_strategy_and_operating_condition_configuration",
            ][..]
        );
        let tensor_reuse =
            hala_circuit_shared_foundation_reuse_point("tensor_sparse_container_reuse")
                .expect("tensor sparse reuse point should be published");
        assert!(tensor_reuse
            .reusable_artifacts
            .contains(&"solver_condition_snapshot_asset"));
    }

    #[test]
    fn test_foundation_stage_deliverables_surface() {
        let foundation = hala_circuit_foundation_contracts();
        let deliverables = hala_circuit_stage_deliverables();

        assert_eq!(deliverables.len(), 7);
        assert_eq!(foundation.stage_deliverables.len(), 7);
        assert_eq!(foundation.stage_deliverables, deliverables);
        assert_eq!(foundation.diagnostics.len(), 2);
        assert_eq!(
            foundation.diagnostics[0].code,
            "HALA_CIRCUIT_FOUNDATION_FROZEN"
        );
        assert_eq!(
            foundation.diagnostics[1].severity,
            HalaCircuitDiagnosticSeverity::Warning
        );
    }

    #[test]
    fn test_foundation_stage_deliverable_lookups() {
        let diagnostics = hala_circuit_stage_deliverable("foundation_diagnostics_workspace_entry")
            .expect("diagnostics workspace entry deliverable should be published");
        assert_eq!(diagnostics.category, "diagnostics");
        assert_eq!(
            diagnostics.asset_path,
            "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json"
        );
        assert_eq!(diagnostics.stage, HalaCircuitStage::FoundationFrozen);
        assert_eq!(
            diagnostics.commitment,
            HalaCircuitCommitmentLevel::PublicMainline
        );
        assert_eq!(
            diagnostics.audience,
            &[
                "circuit_algorithm_engineer",
                "circuit_application_researcher",
            ][..]
        );

        let public_sample = hala_circuit_stage_deliverable("foundation_public_sample_bundle")
            .expect("public sample bundle deliverable should be published");
        assert_eq!(public_sample.category, "public_sample");
        assert_eq!(
            public_sample.asset_path,
            "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json"
        );
        assert_eq!(public_sample.stage, HalaCircuitStage::FoundationFrozen);
        assert_eq!(
            public_sample.commitment,
            HalaCircuitCommitmentLevel::PublicMainline
        );
        assert_eq!(
            public_sample.audience,
            &[
                "circuit_algorithm_engineer",
                "circuit_application_researcher",
            ][..]
        );

        let solver_snapshot =
            hala_circuit_stage_deliverable("foundation_solver_snapshot_output")
                .expect("solver snapshot deliverable should be published");
        assert_eq!(solver_snapshot.category, "functional");
        assert_eq!(
            solver_snapshot.asset_path,
            "netlist_solver_cache_package/solver_condition_snapshot"
        );
        assert_eq!(
            solver_snapshot.commitment,
            HalaCircuitCommitmentLevel::PublicMainline
        );

        assert!(hala_circuit_stage_deliverable("missing_deliverable").is_none());
    }

    #[test]
    fn test_workspace_diagnostics_and_acceptance_lookups() {
        let workspace = hala_circuit_foundation_workspace_entry();
        let evaluation = hala_circuit_acceptance_evaluation();
        let metric = hala_circuit_acceptance_metric("min_builtin_performance_score")
            .expect("performance metric should be published");
        let asset = hala_circuit_workspace_asset_inventory_entry(
            "rsrc/hala-circuit/templates/solver_condition_setup_contract.json",
        )
        .expect("workspace asset inventory entry should be published");

        assert_eq!(workspace.acceptance_evaluation, evaluation);
        assert_eq!(workspace.acceptance_evaluation.case_reports.len(), 3);
        assert!(workspace.acceptance_evaluation.passed);
        assert_eq!(metric.value, 0.9249999999999999);
        assert_eq!(
            workspace.asset_inventory.len(),
            HALA_CIRCUIT_FOUNDATION_ASSET_IDS.len()
        );
        assert_eq!(asset.size_bytes, 1051);
        assert_eq!(workspace.diagnostics.len(), 4);
        assert_eq!(
            workspace.diagnostics[2].code,
            "HALA_CIRCUIT_ACCEPTANCE_EVALUATED"
        );
        assert_eq!(
            workspace.diagnostics[3].code,
            "HALA_CIRCUIT_WORKSPACE_ENTRY_READY"
        );
        assert_eq!(
            hala_circuit_foundation_diagnostics()[1].code,
            "HALA_CIRCUIT_INTERNAL_LANES_NOT_PUBLIC"
        );
        assert_eq!(hala_circuit_workspace_diagnostics(), workspace.diagnostics);
    }

    #[test]
    fn test_foundation_asset_sync_report_surface() {
        let report = hala_circuit_verify_foundation_assets();

        assert!(report.in_sync);
        assert_eq!(
            report.checked_assets,
            HALA_CIRCUIT_FOUNDATION_ASSET_IDS.len()
        );
        assert!(report.missing_assets.is_empty());
        assert!(report.drifted_assets.is_empty());
        assert_eq!(
            report.asset_statuses.len(),
            HALA_CIRCUIT_FOUNDATION_ASSET_IDS.len()
        );
        assert_eq!(report.diagnostics.len(), 1);
        assert_eq!(
            report.diagnostics[0].code,
            "HALA_CIRCUIT_RESOURCE_ASSETS_IN_SYNC"
        );
        assert_eq!(
            report.diagnostics[0].severity.as_str(),
            HalaCircuitDiagnosticSeverity::Info.as_str()
        );

        let first = &report.asset_statuses[0];
        assert_eq!(first.asset_id, "foundation_packet");
        assert_eq!(
            first.asset_path,
            "rsrc/hala-circuit/assets/schematic_modeling_foundation_freeze.json"
        );
        assert!(first.exists);
        assert!(first.in_sync);
        assert!(first.drift_fields.is_empty());
    }

    #[test]
    fn test_foundation_asset_sync_report_detects_missing_root() {
        let missing_root = env::temp_dir().join(format!(
            "hala-circuit-missing-{}",
            SystemTime::now()
                .duration_since(UNIX_EPOCH)
                .expect("system time should be after UNIX_EPOCH")
                .as_nanos()
        ));
        let report = hala_circuit_verify_foundation_assets_at(&missing_root);

        assert!(!report.in_sync);
        assert_eq!(
            report.checked_assets,
            HALA_CIRCUIT_FOUNDATION_ASSET_IDS.len()
        );
        assert_eq!(
            report.missing_assets.len(),
            HALA_CIRCUIT_FOUNDATION_ASSET_IDS.len()
        );
        assert_eq!(
            report.drifted_assets.len(),
            HALA_CIRCUIT_FOUNDATION_ASSET_IDS.len()
        );
        assert!(report.asset_statuses.iter().all(|status| !status.exists));
        assert!(report
            .asset_statuses
            .iter()
            .all(|status| status.drift_fields == vec!["missing"]));
        assert_eq!(
            report.diagnostics[0].code,
            "HALA_CIRCUIT_RESOURCE_ASSETS_MISSING"
        );
        assert_eq!(
            report.diagnostics[1].code,
            "HALA_CIRCUIT_RESOURCE_ASSET_DRIFT"
        );
    }

    #[test]
    fn test_stage_deliverables_match_frozen_json_contract() {
        let foundation_packet: Value = serde_json::from_str(HALA_CIRCUIT_FOUNDATION_PACKET_JSON)
            .expect("foundation packet JSON should remain valid");
        let json_deliverables = foundation_packet["stage_deliverables"]
            .as_array()
            .expect("foundation packet should publish stage deliverables");

        assert_eq!(json_deliverables.len(), 7);

        for deliverable in hala_circuit_stage_deliverables() {
            let json_entry = json_deliverables
                .iter()
                .find(|item| item["deliverable_id"].as_str() == Some(deliverable.deliverable_id))
                .expect("Rust deliverable should exist in the frozen JSON contract");
            let json_audience: Vec<&str> = json_entry["audience"]
                .as_array()
                .expect("frozen JSON deliverable should publish an audience")
                .iter()
                .map(|value| {
                    value
                        .as_str()
                        .expect("frozen JSON audience entries should be strings")
                })
                .collect();

            assert_eq!(json_entry["category"].as_str(), Some(deliverable.category));
            assert_eq!(
                json_entry["asset_path"].as_str(),
                Some(deliverable.asset_path)
            );
            assert_eq!(
                json_entry["stage"].as_str(),
                Some(deliverable.stage.as_str())
            );
            assert_eq!(
                json_entry["commitment"].as_str(),
                Some(deliverable.commitment.as_str())
            );
            assert_eq!(json_audience.as_slice(), deliverable.audience);
        }
    }
}
