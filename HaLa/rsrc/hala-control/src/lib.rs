//! HaLa Control Systems — Transfer functions, state space, PID, frequency analysis

use std::fmt::Write as _;
use std::fs;
use std::io;
use std::path::{Path, PathBuf};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicFrozenAssetDescriptor {
    pub asset_id: &'static str,
    pub file_asset: &'static str,
}

pub const HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_JSON: &str =
    include_str!("../assets/classic_control_foundation_freeze.json");
pub const HALA_CONTROL_CLASSIC_DEFAULT_ACCEPTANCE_JSON: &str =
    include_str!("../assets/classic_control_default_acceptance.json");
pub const HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_JSON: &str =
    include_str!("../assets/classic_control_diagnostic_contract.json");
pub const HALA_CONTROL_CLASSIC_PERFORMANCE_PROFILE_JSON: &str =
    include_str!("../assets/classic_control_performance_profile.json");
pub const HALA_CONTROL_CLASSIC_TEACHING_TEMPLATE_JSON: &str =
    include_str!("../assets/classic_control_teaching_template.json");
pub const HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_TEMPLATE_JSON: &str =
    include_str!("../assets/classic_control_frequency_research_template.json");
pub const HALA_CONTROL_CLASSIC_TEACHING_CASE_PACKAGE_JSON: &str =
    include_str!("../assets/classic_control_teaching_case_package.json");
pub const HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_CASE_PACKAGE_JSON: &str =
    include_str!("../assets/classic_control_frequency_research_case_package.json");
pub const HALA_CONTROL_CLASSIC_RESULT_OBJECT_CASE_PACKAGE_JSON: &str =
    include_str!("../assets/classic_control_result_object_case_package.json");
pub const HALA_CONTROL_CLASSIC_TUNING_CACHE_CASE_PACKAGE_JSON: &str =
    include_str!("../assets/classic_control_tuning_cache_case_package.json");
pub const HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_JSON: &str =
    include_str!("../workspace-entry/classic_control_workspace_entry.json");
pub const HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_FILE_ASSET: &str =
    "rsrc/hala-control/assets/classic_control_foundation_freeze.json";
pub const HALA_CONTROL_CLASSIC_DEFAULT_ACCEPTANCE_FILE_ASSET: &str =
    "rsrc/hala-control/assets/classic_control_default_acceptance.json";
pub const HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_FILE_ASSET: &str =
    "rsrc/hala-control/assets/classic_control_diagnostic_contract.json";
pub const HALA_CONTROL_CLASSIC_PERFORMANCE_PROFILE_FILE_ASSET: &str =
    "rsrc/hala-control/assets/classic_control_performance_profile.json";
pub const HALA_CONTROL_CLASSIC_TEACHING_TEMPLATE_FILE_ASSET: &str =
    "rsrc/hala-control/assets/classic_control_teaching_template.json";
pub const HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_TEMPLATE_FILE_ASSET: &str =
    "rsrc/hala-control/assets/classic_control_frequency_research_template.json";
pub const HALA_CONTROL_CLASSIC_TEACHING_CASE_PACKAGE_FILE_ASSET: &str =
    "rsrc/hala-control/assets/classic_control_teaching_case_package.json";
pub const HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_CASE_PACKAGE_FILE_ASSET: &str =
    "rsrc/hala-control/assets/classic_control_frequency_research_case_package.json";
pub const HALA_CONTROL_CLASSIC_RESULT_OBJECT_CASE_PACKAGE_FILE_ASSET: &str =
    "rsrc/hala-control/assets/classic_control_result_object_case_package.json";
pub const HALA_CONTROL_CLASSIC_TUNING_CACHE_CASE_PACKAGE_FILE_ASSET: &str =
    "rsrc/hala-control/assets/classic_control_tuning_cache_case_package.json";
pub const HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_FILE_ASSET: &str =
    "rsrc/hala-control/workspace-entry/classic_control_workspace_entry.json";

pub const HALA_CONTROL_CLASSIC_FOUNDATION_PACKET: &str = "P15-CLASSIC-CONTROL-FOUNDATION-001";
pub const HALA_CONTROL_CLASSIC_OBJECT_VERSION_TAG: &str = "1.0.0";
pub const HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID: &str =
    "workspace_entry.classic_control_foundation";
pub const HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ASSET_PATH: &str =
    "rsrc/hala-control/workspace-entry/classic_control_workspace_entry.json";
pub const HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_ID: &str = "classic_control_diagnostic_tags";
pub const HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_VERSION: &str = "1.0.0";
pub const HALA_CONTROL_CLASSIC_PERFORMANCE_PROFILE_ID: &str = "classic_control_cpu_baseline";
pub const HALA_CONTROL_CLASSIC_PERFORMANCE_MEASUREMENT_POLICY: &str =
    "stable-package-build baseline on shared CPU path; AVX2, AVX-512, and CUDA remain internal validation lanes only";
pub const HALA_CONTROL_CLASSIC_FIRST_USABLE_TARGET_STAGE: &str = "first_usable_capability";
pub const HALA_CONTROL_CLASSIC_FIRST_USABLE_TARGET_STAGE_FOCUS: &str =
    "promote result-object and tuning-cache packages while retiring workflow-reference and legacy bridge lanes before first usable capability";

pub const HALA_CONTROL_CLASSIC_FROZEN_OBJECTS: [&str; 4] = [
    "control_object",
    "stability_margin_archive",
    "frequency_response_record",
    "explanation_report",
];

pub const HALA_CONTROL_CLASSIC_PUBLIC_CAPABILITIES: [&str; 19] = [
    "control_object",
    "stability_margin_archive",
    "frequency_response_record",
    "explanation_report",
    "control_identification_result_object_package",
    "tuning_closed_loop_cache_package",
    "bench_regression_sample_package",
    "classic_control_teaching_template",
    "classic_control_frequency_research_template",
    "workspace_scheduler_project_entry",
    "classic_control_foundation_workspace_entry",
    "classic_control_acceptance_evaluation",
    "classic_control_diagnostic_contract",
    "classic_control_validate_diagnostic_contract",
    "classic_control_shared_foundation_reuse_points",
    "classic_control_shared_foundation_reuse_point_find",
    "classic_control_reference_profiles",
    "classic_control_foundation_backflow_targets",
    "classic_control_foundation_freeze_ready",
];

pub const HALA_CONTROL_CLASSIC_INTERNAL_VALIDATION_CAPABILITIES: [&str; 7] = [
    "matlab_workflow_reference",
    "simulink_threshold_reference",
    "scilab_xcos_threshold_reference",
    "legacy_mat_csv_bridge_ingest",
    "avx2_frequency_discrete_batch_lane",
    "avx512_state_update_mpc_batch_lane",
    "cuda_identification_scan_lane",
];

pub const HALA_CONTROL_CLASSIC_REFERENCE_PROFILES: [&str; 3] = [
    "matlab_control_system_toolbox_workflow_reference",
    "simulink_control_design_threshold_reference",
    "scilab_xcos_result_interpretation_reference",
];

pub const HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS: [&str; 3] =
    ["desktop_workspace", "task_scheduler", "project_space"];

pub const HALA_CONTROL_CLASSIC_FOUNDATION_ASSET_NAMES: [&str; 11] = [
    "foundation_packet",
    "default_acceptance",
    "diagnostic_contract",
    "performance_profile",
    "teaching_template",
    "frequency_research_template",
    "workspace_entry",
    "teaching_case_package",
    "frequency_research_case_package",
    "result_object_case_package",
    "tuning_cache_case_package",
];

pub const HALA_CONTROL_CLASSIC_FROZEN_ASSET_DESCRIPTORS: [HalaControlClassicFrozenAssetDescriptor;
    11] = [
    HalaControlClassicFrozenAssetDescriptor {
        asset_id: "foundation_packet",
        file_asset: HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_FILE_ASSET,
    },
    HalaControlClassicFrozenAssetDescriptor {
        asset_id: "default_acceptance",
        file_asset: HALA_CONTROL_CLASSIC_DEFAULT_ACCEPTANCE_FILE_ASSET,
    },
    HalaControlClassicFrozenAssetDescriptor {
        asset_id: "diagnostic_contract",
        file_asset: HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_FILE_ASSET,
    },
    HalaControlClassicFrozenAssetDescriptor {
        asset_id: "performance_profile",
        file_asset: HALA_CONTROL_CLASSIC_PERFORMANCE_PROFILE_FILE_ASSET,
    },
    HalaControlClassicFrozenAssetDescriptor {
        asset_id: "teaching_template",
        file_asset: HALA_CONTROL_CLASSIC_TEACHING_TEMPLATE_FILE_ASSET,
    },
    HalaControlClassicFrozenAssetDescriptor {
        asset_id: "frequency_research_template",
        file_asset: HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_TEMPLATE_FILE_ASSET,
    },
    HalaControlClassicFrozenAssetDescriptor {
        asset_id: "workspace_entry",
        file_asset: HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_FILE_ASSET,
    },
    HalaControlClassicFrozenAssetDescriptor {
        asset_id: "teaching_case_package",
        file_asset: HALA_CONTROL_CLASSIC_TEACHING_CASE_PACKAGE_FILE_ASSET,
    },
    HalaControlClassicFrozenAssetDescriptor {
        asset_id: "frequency_research_case_package",
        file_asset: HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_CASE_PACKAGE_FILE_ASSET,
    },
    HalaControlClassicFrozenAssetDescriptor {
        asset_id: "result_object_case_package",
        file_asset: HALA_CONTROL_CLASSIC_RESULT_OBJECT_CASE_PACKAGE_FILE_ASSET,
    },
    HalaControlClassicFrozenAssetDescriptor {
        asset_id: "tuning_cache_case_package",
        file_asset: HALA_CONTROL_CLASSIC_TUNING_CACHE_CASE_PACKAGE_FILE_ASSET,
    },
];

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicWorkspaceRoute {
    pub route_id: &'static str,
    pub target: &'static str,
    pub project_space_family: &'static str,
    pub scheduler_lane: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicWorkspaceRouteContract {
    pub route_id: &'static str,
    pub display_name: &'static str,
    pub target: &'static str,
    pub package_kinds: &'static [&'static str],
    pub required_objects: &'static [&'static str],
    pub commitment: &'static str,
    pub project_space_family: &'static str,
    pub scheduler_lane: &'static str,
    pub public: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicDiagnosticRoute {
    pub route_id: &'static str,
    pub target: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicFormalObjectTagSet {
    pub object_id: &'static str,
    pub tags: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicDiagnosticContract {
    pub contract_id: &'static str,
    pub stage: &'static str,
    pub version: &'static str,
    pub shared_foundation_tags: &'static [&'static str],
    pub formal_object_tag_sets: &'static [HalaControlClassicFormalObjectTagSet],
    pub acceptance_notes: &'static [&'static str],
    pub workspace_entry_id: &'static str,
    pub workspace_entry_tags: &'static [&'static str],
    pub workspace_route_tags: &'static [&'static str],
    pub whole_machine_entry_targets: &'static [&'static str],
    pub workspace_entry_routes: &'static [HalaControlClassicDiagnosticRoute],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicWorkflowContract {
    pub workflow_id: &'static str,
    pub display_name: &'static str,
    pub required_objects: &'static [&'static str],
    pub outputs: &'static [&'static str],
    pub commitment: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaControlClassicAcceptanceGateSpec {
    pub gate_id: &'static str,
    pub dimension: &'static str,
    pub metric_id: &'static str,
    pub comparator: &'static str,
    pub threshold: f64,
    pub unit: &'static str,
    pub evidence_assets: &'static [&'static str],
    pub public_gate: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicAcceptanceCase {
    pub case_id: &'static str,
    pub stage: &'static str,
    pub package_kind: &'static str,
    pub scenario: &'static str,
    pub title: &'static str,
    pub description: &'static str,
    pub workflow_role: &'static str,
    pub template_id: &'static str,
    pub builder: &'static str,
    pub asset_path: &'static str,
    pub workflow_lanes: &'static [&'static str],
    pub gate_ids: &'static [&'static str],
    pub public_case: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicSharedFoundationReusePoint {
    pub reuse_id: &'static str,
    pub foundation_owner: &'static str,
    pub foundation_asset: &'static str,
    pub reuse_kind: &'static str,
    pub purpose: &'static str,
    pub required_objects: &'static [&'static str],
    pub workflow_lanes: &'static [&'static str],
    pub diagnostic_tags: &'static [&'static str],
    pub writeback_target: &'static str,
    pub commitment: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicTemplateAsset {
    pub template_id: &'static str,
    pub scenario: &'static str,
    pub workflow_id: &'static str,
    pub asset_path: &'static str,
    pub commitment: &'static str,
    pub reference_profile: &'static str,
    pub builder: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicPublicSamplePackage {
    pub sample_id: &'static str,
    pub title: &'static str,
    pub description: &'static str,
    pub workflow_role: &'static str,
    pub package_kind: &'static str,
    pub asset_path: &'static str,
    pub template_id: &'static str,
    pub scenario: &'static str,
    pub required_objects: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaControlClassicPerformanceBaselineCase {
    pub case_id: &'static str,
    pub package_id: &'static str,
    pub build_time_ms: f64,
    pub functional_completeness: f64,
    pub numeric_stability: f64,
    pub frequency_points: usize,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaControlClassicAcceptanceCaseReport {
    pub case: &'static HalaControlClassicAcceptanceCase,
    pub baseline_case: &'static HalaControlClassicPerformanceBaselineCase,
    pub template_asset_ready: bool,
    pub frozen_asset_ready: bool,
    pub public_sample_alignment: bool,
    pub workflow_coverage_ratio: f64,
    pub package_kind_match_ratio: f64,
    pub failing_gate_ids: Vec<&'static str>,
    pub passed: bool,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaControlClassicAcceptanceEvaluation {
    pub public_only: bool,
    pub case_reports: Vec<HalaControlClassicAcceptanceCaseReport>,
    pub minimum_functional_completeness: f64,
    pub minimum_numeric_stability: f64,
    pub maximum_build_time_ms: f64,
    pub workflow_coverage_ratio: f64,
    pub package_kind_coverage_ratio: f64,
    pub frozen_asset_ready_ratio: f64,
    pub public_case_pass_ratio: f64,
    pub failing_gate_ids: Vec<&'static str>,
    pub passed: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicStageDeliverable {
    pub deliverable_id: &'static str,
    pub category: &'static str,
    pub asset_path: &'static str,
    pub stage: &'static str,
    pub commitment: &'static str,
    pub audience: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicFormalObject {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub commitment: &'static str,
    pub required_by_workflows: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicFormalAssetPack {
    pub pack_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub commitment: &'static str,
    pub required_by_workflows: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicCapabilityCommitment {
    pub capability_id: &'static str,
    pub display_name: &'static str,
    pub covered_capabilities: &'static [&'static str],
    pub commitment: &'static str,
    pub current_stage: &'static str,
    pub mainline_decision_stage: &'static str,
    pub disposition: &'static str,
    pub served_workflows: &'static [&'static str],
    pub evidence_assets: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub summary: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicRelationshipContract {
    pub relationship_id: &'static str,
    pub counterpart_id: &'static str,
    pub relationship_type: &'static str,
    pub summary: &'static str,
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicDeliveryChecklistItem {
    pub delivery_id: &'static str,
    pub category: &'static str,
    pub commitment: &'static str,
    pub asset_paths: &'static [&'static str],
    pub acceptance_gates: &'static [&'static str],
    pub ready: bool,
    pub summary: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicUserRoleProfile {
    pub role_id: &'static str,
    pub display_name: &'static str,
    pub working_mode: &'static str,
    pub served_workflows: &'static [&'static str],
    pub required_capabilities: &'static [&'static str],
    pub evidence_assets: &'static [&'static str],
    pub summary: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicExternalBridgePolicy {
    pub temporary_bridge_scope: &'static str,
    pub replacement_plan: &'static str,
    pub exit_condition: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicExternalBridge {
    pub bridge_id: &'static str,
    pub upstream: &'static str,
    pub scope: &'static str,
    pub commitment: &'static str,
    pub replacement_plan: &'static str,
    pub exit_condition: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicPromotionRule {
    pub capability_id: &'static str,
    pub current_commitment: &'static str,
    pub target_commitment: &'static str,
    pub target_stage: &'static str,
    pub condition: &'static str,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaControlClassicCapabilityPromotionStatus {
    pub capability_id: &'static str,
    pub current_commitment: &'static str,
    pub target_commitment: &'static str,
    pub target_stage: &'static str,
    pub condition: &'static str,
    pub status: String,
    pub blocking_reasons: Vec<&'static str>,
    pub blocking_bridge_ids: Vec<&'static str>,
}

impl HalaControlClassicCapabilityPromotionStatus {
    pub fn ready(&self) -> bool {
        self.status == "ready_to_promote"
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaControlClassicReferenceAlignment {
    pub workflow_reference: &'static str,
    pub capability_thresholds: &'static [&'static str],
    pub implementation_policy: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaControlClassicFoundationManifest {
    pub packet_id: &'static str,
    pub stage: &'static str,
    pub version_semantics: &'static str,
    pub workspace_entry_id: &'static str,
    pub workspace_entry_asset_path: &'static str,
    pub asset_paths: &'static [&'static str],
    pub frozen_objects: &'static [&'static str],
    pub public_capabilities: &'static [&'static str],
    pub internal_validation_capabilities: &'static [&'static str],
    pub formal_objects: &'static [HalaControlClassicFormalObject],
    pub formal_asset_packs: &'static [HalaControlClassicFormalAssetPack],
    pub workflow_contracts: &'static [HalaControlClassicWorkflowContract],
    pub acceptance_gates: &'static [HalaControlClassicAcceptanceGateSpec],
    pub acceptance_cases: &'static [HalaControlClassicAcceptanceCase],
    pub template_assets: &'static [HalaControlClassicTemplateAsset],
    pub public_sample_packages: &'static [HalaControlClassicPublicSamplePackage],
    pub performance_baseline_cases: &'static [HalaControlClassicPerformanceBaselineCase],
    pub stage_deliverables: &'static [HalaControlClassicStageDeliverable],
    pub capability_commitments: &'static [HalaControlClassicCapabilityCommitment],
    pub relationship_contracts: &'static [HalaControlClassicRelationshipContract],
    pub delivery_checklist: &'static [HalaControlClassicDeliveryChecklistItem],
    pub user_role_profiles: &'static [HalaControlClassicUserRoleProfile],
    pub external_bridge_policy: &'static HalaControlClassicExternalBridgePolicy,
    pub external_bridges: &'static [HalaControlClassicExternalBridge],
    pub promotion_rules: &'static [HalaControlClassicPromotionRule],
    pub shared_foundation_reuse_points: &'static [HalaControlClassicSharedFoundationReusePoint],
    pub foundation_backflow_targets: &'static [&'static str],
    pub reference_profiles: &'static [&'static str],
    pub reference_alignment: HalaControlClassicReferenceAlignment,
    pub integration_targets: &'static [&'static str],
    pub hardware_evaluation_lanes: &'static [&'static str],
    pub workspace_route_contracts: &'static [HalaControlClassicWorkspaceRouteContract],
    pub diagnostic_contract: &'static HalaControlClassicDiagnosticContract,
    pub foundation_ready: bool,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaControlClassicFoundationWorkspaceEntry {
    pub entry_id: &'static str,
    pub workspace_entry_id: &'static str,
    pub asset_path: &'static str,
    pub foundation_packet_asset: &'static str,
    pub diagnostic_contract_asset: &'static str,
    pub acceptance_profile_asset: &'static str,
    pub performance_profile_asset: &'static str,
    pub integration_targets: &'static [&'static str],
    pub route_contracts: &'static [HalaControlClassicWorkspaceRouteContract],
    pub public_sample_packages: &'static [HalaControlClassicPublicSamplePackage],
    pub template_assets: &'static [HalaControlClassicTemplateAsset],
    pub acceptance_evaluation: HalaControlClassicAcceptanceEvaluation,
    pub acceptance_gate_ids: Vec<&'static str>,
    pub acceptance_case_ids: Vec<&'static str>,
    pub supported_package_kinds: Vec<&'static str>,
    pub ready: bool,
    pub status: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaControlClassicFirstUsableReadinessReport {
    pub packet_id: &'static str,
    pub current_stage: &'static str,
    pub target_stage: &'static str,
    pub target_stage_focus: &'static str,
    pub status: &'static str,
    pub foundation_ready: bool,
    pub acceptance_all_passed: bool,
    pub workflow_coverage_ratio: f64,
    pub package_kind_coverage_ratio: f64,
    pub frozen_asset_ready_ratio: f64,
    pub public_case_pass_ratio: f64,
    pub public_capability_count: usize,
    pub internal_validation_capability_count: usize,
    pub deliverable_count: usize,
    pub external_bridge_count: usize,
    pub integration_target_count: usize,
    pub reference_profile_count: usize,
    pub pending_promotion_capability_ids: Vec<&'static str>,
    pub blocking_bridge_ids: Vec<&'static str>,
    pub missing_delivery_categories: Vec<&'static str>,
    pub blocking_reasons: Vec<&'static str>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaControlClassicFoundationFreezeGateCheck {
    pub check_id: &'static str,
    pub passed: bool,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaControlClassicFoundationFreezeGateReport {
    pub packet_id: &'static str,
    pub stage: &'static str,
    pub status: &'static str,
    pub ready: bool,
    pub checks: Vec<HalaControlClassicFoundationFreezeGateCheck>,
    pub failed_check_ids: Vec<&'static str>,
    pub workflow_coverage_ratio: f64,
    pub package_kind_coverage_ratio: f64,
    pub frozen_asset_ready_ratio: f64,
    pub diagnostic_contract_ratio: f64,
    pub public_case_pass_ratio: f64,
    pub route_contract_ready_ratio: f64,
    pub checked_asset_count: usize,
    pub route_contract_count: usize,
    pub diagnostics: Vec<HalaControlClassicAssetSyncDiagnostic>,
}

impl HalaControlClassicFoundationFreezeGateReport {
    pub fn check_count(&self) -> usize {
        self.checks.len()
    }

    pub fn passed_check_count(&self) -> usize {
        self.checks.iter().filter(|check| check.passed).count()
    }

    pub fn failed_check_count(&self) -> usize {
        self.failed_check_ids.len()
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaControlClassicAssetSyncSeverity {
    Info,
    Warning,
}

impl HalaControlClassicAssetSyncSeverity {
    pub const fn as_str(self) -> &'static str {
        match self {
            Self::Info => "info",
            Self::Warning => "warning",
        }
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaControlClassicAssetSyncDiagnostic {
    pub code: &'static str,
    pub severity: HalaControlClassicAssetSyncSeverity,
    pub message: &'static str,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaControlClassicAssetStatus {
    pub asset_id: &'static str,
    pub asset_path: &'static str,
    pub resolved_path: PathBuf,
    pub exists: bool,
    pub in_sync: bool,
    pub drift_fields: Vec<&'static str>,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaControlClassicAssetSyncReport {
    pub root_path: PathBuf,
    pub checked_assets: usize,
    pub in_sync: bool,
    pub missing_assets: Vec<&'static str>,
    pub drifted_assets: Vec<&'static str>,
    pub asset_statuses: Vec<HalaControlClassicAssetStatus>,
    pub diagnostics: Vec<HalaControlClassicAssetSyncDiagnostic>,
}

pub const HALA_CONTROL_CLASSIC_WORKSPACE_ROUTES: [HalaControlClassicWorkspaceRoute; 3] = [
    HalaControlClassicWorkspaceRoute {
        route_id: "control.classic.desktop_workspace_entry",
        target: "desktop_workspace",
        project_space_family: "hala_control",
        scheduler_lane: "hala.control.classic.foundation",
    },
    HalaControlClassicWorkspaceRoute {
        route_id: "control.classic.task_scheduler_entry",
        target: "task_scheduler",
        project_space_family: "hala_control",
        scheduler_lane: "hala.control.classic.foundation",
    },
    HalaControlClassicWorkspaceRoute {
        route_id: "control.classic.project_space_entry",
        target: "project_space",
        project_space_family: "hala_control",
        scheduler_lane: "hala.control.classic.foundation",
    },
];

const HALA_CONTROL_CLASSIC_ROUTE_PACKAGE_KINDS: [&str; 3] = [
    "control_identification_result_object_package",
    "tuning_closed_loop_cache_package",
    "bench_regression_sample_package",
];

pub const HALA_CONTROL_CLASSIC_WORKSPACE_ROUTE_CONTRACTS:
    [HalaControlClassicWorkspaceRouteContract; 3] = [
    HalaControlClassicWorkspaceRouteContract {
        route_id: "control.classic.desktop_workspace_entry",
        display_name: "Desktop Workspace Entry",
        target: "desktop_workspace",
        package_kinds: &HALA_CONTROL_CLASSIC_ROUTE_PACKAGE_KINDS,
        required_objects: &HALA_CONTROL_CLASSIC_FROZEN_OBJECTS,
        commitment: "public_freeze",
        project_space_family: "hala_control",
        scheduler_lane: "hala.control.classic.foundation",
        public: true,
    },
    HalaControlClassicWorkspaceRouteContract {
        route_id: "control.classic.task_scheduler_entry",
        display_name: "Task Scheduler Entry",
        target: "task_scheduler",
        package_kinds: &HALA_CONTROL_CLASSIC_ROUTE_PACKAGE_KINDS,
        required_objects: &HALA_CONTROL_CLASSIC_FROZEN_OBJECTS,
        commitment: "public_freeze",
        project_space_family: "hala_control",
        scheduler_lane: "hala.control.classic.foundation",
        public: true,
    },
    HalaControlClassicWorkspaceRouteContract {
        route_id: "control.classic.project_space_entry",
        display_name: "Project Space Entry",
        target: "project_space",
        package_kinds: &HALA_CONTROL_CLASSIC_ROUTE_PACKAGE_KINDS,
        required_objects: &HALA_CONTROL_CLASSIC_FROZEN_OBJECTS,
        commitment: "public_freeze",
        project_space_family: "hala_control",
        scheduler_lane: "hala.control.classic.foundation",
        public: true,
    },
];

pub const HALA_CONTROL_CLASSIC_DIAGNOSTIC_ROUTES: [HalaControlClassicDiagnosticRoute; 3] = [
    HalaControlClassicDiagnosticRoute {
        route_id: "control.classic.desktop_workspace_entry",
        target: "desktop_workspace",
    },
    HalaControlClassicDiagnosticRoute {
        route_id: "control.classic.task_scheduler_entry",
        target: "task_scheduler",
    },
    HalaControlClassicDiagnosticRoute {
        route_id: "control.classic.project_space_entry",
        target: "project_space",
    },
];

const HALA_CONTROL_CLASSIC_DIAGNOSTIC_SHARED_FOUNDATION_TAGS: [&str; 5] = [
    "runtime_error_model_aligned",
    "diagnostic_labels_aligned",
    "allocator_object_pool_aligned",
    "array_container_reuse_target",
    "numeric_core_reuse_target",
];

const HALA_CONTROL_CLASSIC_CONTROL_OBJECT_TAGS: [&str; 4] = [
    "continuous_model",
    "discrete_model",
    "open_loop_stable",
    "open_loop_unstable",
];

const HALA_CONTROL_CLASSIC_FREQUENCY_RESPONSE_RECORD_TAGS: [&str; 6] = [
    "finite_frequency_grid",
    "non_finite_frequency_grid",
    "strictly_increasing_frequency_grid",
    "non_monotonic_frequency_grid",
    "finite_frequency_response",
    "non_finite_frequency_response",
];

const HALA_CONTROL_CLASSIC_STABILITY_MARGIN_ARCHIVE_TAGS: [&str; 6] = [
    "phase_crossing_detected",
    "gain_crossing_detected",
    "robust_margin_available",
    "phase_crossing_missing",
    "gain_crossing_missing",
    "robust_margin_missing",
];

const HALA_CONTROL_CLASSIC_EXPLANATION_REPORT_TAGS: [&str; 4] = [
    "dual_role_ready",
    "workflow_linked",
    "acceptance_pending",
    "acceptance_summarized",
];

pub const HALA_CONTROL_CLASSIC_FORMAL_OBJECT_TAG_SETS: [HalaControlClassicFormalObjectTagSet; 4] = [
    HalaControlClassicFormalObjectTagSet {
        object_id: "control_object",
        tags: &HALA_CONTROL_CLASSIC_CONTROL_OBJECT_TAGS,
    },
    HalaControlClassicFormalObjectTagSet {
        object_id: "frequency_response_record",
        tags: &HALA_CONTROL_CLASSIC_FREQUENCY_RESPONSE_RECORD_TAGS,
    },
    HalaControlClassicFormalObjectTagSet {
        object_id: "stability_margin_archive",
        tags: &HALA_CONTROL_CLASSIC_STABILITY_MARGIN_ARCHIVE_TAGS,
    },
    HalaControlClassicFormalObjectTagSet {
        object_id: "explanation_report",
        tags: &HALA_CONTROL_CLASSIC_EXPLANATION_REPORT_TAGS,
    },
];

const HALA_CONTROL_CLASSIC_DIAGNOSTIC_ACCEPTANCE_NOTES: [&str; 6] = [
    "frequency_grid_below_minimum_points",
    "formal_object_linkage_incomplete",
    "numeric_stability_gate_failed",
    "build_time_exceeds_budget",
    "phase_margin_below_target",
    "gain_margin_below_target",
];

const HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_TAGS: [&str; 3] = [
    "workspace_entry_ready",
    "scheduler_entry_ready",
    "project_entry_ready",
];

const HALA_CONTROL_CLASSIC_WORKSPACE_ROUTE_TAGS: [&str; 4] = [
    "desktop_workspace_route_ready",
    "task_scheduler_route_ready",
    "project_space_route_ready",
    "frozen_package_route_bound",
];

pub const HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT: HalaControlClassicDiagnosticContract =
    HalaControlClassicDiagnosticContract {
        contract_id: HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_ID,
        stage: "foundation_freeze",
        version: HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_VERSION,
        shared_foundation_tags: &HALA_CONTROL_CLASSIC_DIAGNOSTIC_SHARED_FOUNDATION_TAGS,
        formal_object_tag_sets: &HALA_CONTROL_CLASSIC_FORMAL_OBJECT_TAG_SETS,
        acceptance_notes: &HALA_CONTROL_CLASSIC_DIAGNOSTIC_ACCEPTANCE_NOTES,
        workspace_entry_id: HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID,
        workspace_entry_tags: &HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_TAGS,
        workspace_route_tags: &HALA_CONTROL_CLASSIC_WORKSPACE_ROUTE_TAGS,
        whole_machine_entry_targets: &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS,
        workspace_entry_routes: &HALA_CONTROL_CLASSIC_DIAGNOSTIC_ROUTES,
    };

const HALA_CONTROL_CLASSIC_WORKFLOW_OUTPUTS_RESULT_ONLY: [&str; 1] =
    ["control_identification_result_object_package"];
const HALA_CONTROL_CLASSIC_WORKFLOW_OUTPUTS_RESULT_AND_REGRESSION: [&str; 2] = [
    "control_identification_result_object_package",
    "bench_regression_sample_package",
];
const HALA_CONTROL_CLASSIC_WORKFLOW_OUTPUTS_TUNING_ONLY: [&str; 1] =
    ["tuning_closed_loop_cache_package"];
const HALA_CONTROL_CLASSIC_WORKFLOW_REQUIRED_IDENTIFICATION_PREP: [&str; 3] = [
    "control_object",
    "frequency_response_record",
    "explanation_report",
];

pub const HALA_CONTROL_CLASSIC_WORKFLOW_CONTRACTS: [HalaControlClassicWorkflowContract; 3] = [
    HalaControlClassicWorkflowContract {
        workflow_id: "control_object_model_boundary_confirm",
        display_name: "Control Object Modeling and Boundary Confirmation",
        required_objects: &HALA_CONTROL_CLASSIC_FROZEN_OBJECTS,
        outputs: &HALA_CONTROL_CLASSIC_WORKFLOW_OUTPUTS_RESULT_ONLY,
        commitment: "public_freeze",
    },
    HalaControlClassicWorkflowContract {
        workflow_id: "object_loading_identification_data_prepare",
        display_name: "Object Loading and Identification Data Preparation",
        required_objects: &HALA_CONTROL_CLASSIC_WORKFLOW_REQUIRED_IDENTIFICATION_PREP,
        outputs: &HALA_CONTROL_CLASSIC_WORKFLOW_OUTPUTS_RESULT_AND_REGRESSION,
        commitment: "public_freeze",
    },
    HalaControlClassicWorkflowContract {
        workflow_id: "controller_selection_tuning_config",
        display_name: "Controller Selection and Tuning Configuration",
        required_objects: &HALA_CONTROL_CLASSIC_FROZEN_OBJECTS,
        outputs: &HALA_CONTROL_CLASSIC_WORKFLOW_OUTPUTS_TUNING_ONLY,
        commitment: "public_freeze",
    },
];

const HALA_CONTROL_CLASSIC_GATE_EVIDENCE_FUNCTIONAL: [&str; 3] = [
    "control_identification_result_object_package/control_object",
    "control_identification_result_object_package/explanation_report",
    "tuning_closed_loop_cache_package",
];
const HALA_CONTROL_CLASSIC_GATE_EVIDENCE_PACKAGE_PATH: [&str; 3] = [
    "control_identification_result_object_package",
    "tuning_closed_loop_cache_package",
    "bench_regression_sample_package",
];
const HALA_CONTROL_CLASSIC_GATE_EVIDENCE_NUMERIC: [&str; 2] = [
    "control_identification_result_object_package/frequency_response_record",
    "control_identification_result_object_package/stability_margin_archive",
];
const HALA_CONTROL_CLASSIC_GATE_EVIDENCE_PERFORMANCE: [&str; 2] = [
    "control_identification_result_object_package",
    "bench_regression_sample_package",
];

pub const HALA_CONTROL_CLASSIC_ACCEPTANCE_GATES: [HalaControlClassicAcceptanceGateSpec; 4] = [
    HalaControlClassicAcceptanceGateSpec {
        gate_id: "classic_control_functional_completeness_gate",
        dimension: "functional_completeness",
        metric_id: "formal_object_linkage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &HALA_CONTROL_CLASSIC_GATE_EVIDENCE_FUNCTIONAL,
        public_gate: true,
    },
    HalaControlClassicAcceptanceGateSpec {
        gate_id: "classic_control_package_path_gate",
        dimension: "functional_completeness",
        metric_id: "package_kind_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &HALA_CONTROL_CLASSIC_GATE_EVIDENCE_PACKAGE_PATH,
        public_gate: false,
    },
    HalaControlClassicAcceptanceGateSpec {
        gate_id: "classic_control_numeric_stability_gate",
        dimension: "numeric_stability",
        metric_id: "finite_frequency_response_ratio",
        comparator: ">=",
        threshold: 0.99,
        unit: "ratio",
        evidence_assets: &HALA_CONTROL_CLASSIC_GATE_EVIDENCE_NUMERIC,
        public_gate: true,
    },
    HalaControlClassicAcceptanceGateSpec {
        gate_id: "classic_control_performance_ceiling_gate",
        dimension: "performance_ceiling",
        metric_id: "package_build_time_ms",
        comparator: "<=",
        threshold: 250.0,
        unit: "ms",
        evidence_assets: &HALA_CONTROL_CLASSIC_GATE_EVIDENCE_PERFORMANCE,
        public_gate: true,
    },
];

pub const HALA_CONTROL_CLASSIC_PUBLIC_ACCEPTANCE_GATES: [HalaControlClassicAcceptanceGateSpec; 3] = [
    HalaControlClassicAcceptanceGateSpec {
        gate_id: "classic_control_functional_completeness_gate",
        dimension: "functional_completeness",
        metric_id: "formal_object_linkage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &HALA_CONTROL_CLASSIC_GATE_EVIDENCE_FUNCTIONAL,
        public_gate: true,
    },
    HalaControlClassicAcceptanceGateSpec {
        gate_id: "classic_control_numeric_stability_gate",
        dimension: "numeric_stability",
        metric_id: "finite_frequency_response_ratio",
        comparator: ">=",
        threshold: 0.99,
        unit: "ratio",
        evidence_assets: &HALA_CONTROL_CLASSIC_GATE_EVIDENCE_NUMERIC,
        public_gate: true,
    },
    HalaControlClassicAcceptanceGateSpec {
        gate_id: "classic_control_performance_ceiling_gate",
        dimension: "performance_ceiling",
        metric_id: "package_build_time_ms",
        comparator: "<=",
        threshold: 250.0,
        unit: "ms",
        evidence_assets: &HALA_CONTROL_CLASSIC_GATE_EVIDENCE_PERFORMANCE,
        public_gate: true,
    },
];

const HALA_CONTROL_CLASSIC_ACCEPTANCE_GATE_IDS_ALL: [&str; 4] = [
    "classic_control_functional_completeness_gate",
    "classic_control_package_path_gate",
    "classic_control_numeric_stability_gate",
    "classic_control_performance_ceiling_gate",
];
const HALA_CONTROL_CLASSIC_CASE_WORKFLOW_LANES_TEACHING: [&str; 2] = [
    "control_object_model_boundary_confirm",
    "object_loading_identification_data_prepare",
];
const HALA_CONTROL_CLASSIC_CASE_WORKFLOW_LANES_FREQUENCY: [&str; 2] = [
    "object_loading_identification_data_prepare",
    "controller_selection_tuning_config",
];
const HALA_CONTROL_CLASSIC_CASE_WORKFLOW_LANES_TUNING_ONLY: [&str; 1] =
    ["controller_selection_tuning_config"];

pub const HALA_CONTROL_CLASSIC_ACCEPTANCE_CASES: [HalaControlClassicAcceptanceCase; 4] = [
    HalaControlClassicAcceptanceCase {
        case_id: "classic_control_teaching_case_v1",
        stage: "foundation_freeze",
        package_kind: "bench_regression_sample_package",
        scenario: "classic_control_teaching_example",
        title: "Classroom Servo Teaching Example",
        description: "Second-order servo teaching sample covering boundary confirmation, frequency-response interpretation, and stability-margin readout.",
        workflow_role: "teaching",
        template_id: "classic_control_teaching_template",
        builder: "make_teaching_example_package",
        asset_path: "rsrc/hala-control/assets/classic_control_teaching_case_package.json",
        workflow_lanes: &HALA_CONTROL_CLASSIC_CASE_WORKFLOW_LANES_TEACHING,
        gate_ids: &HALA_CONTROL_CLASSIC_ACCEPTANCE_GATE_IDS_ALL,
        public_case: true,
    },
    HalaControlClassicAcceptanceCase {
        case_id: "classic_control_frequency_research_case_v1",
        stage: "foundation_freeze",
        package_kind: "bench_regression_sample_package",
        scenario: "frequency_toolchain_research_reproduction",
        title: "Frequency Toolchain Research Reproduction",
        description: "Nonminimum-phase research reproduction sample used to validate frequency-span selection, margin interpretation, and report reproducibility.",
        workflow_role: "research_reproduction",
        template_id: "classic_control_frequency_research_template",
        builder: "make_frequency_research_package",
        asset_path: "rsrc/hala-control/assets/classic_control_frequency_research_case_package.json",
        workflow_lanes: &HALA_CONTROL_CLASSIC_CASE_WORKFLOW_LANES_FREQUENCY,
        gate_ids: &HALA_CONTROL_CLASSIC_ACCEPTANCE_GATE_IDS_ALL,
        public_case: true,
    },
    HalaControlClassicAcceptanceCase {
        case_id: "classic_control_result_object_case_v1",
        stage: "foundation_freeze",
        package_kind: "control_identification_result_object_package",
        scenario: "formal_result_object_path_freeze",
        title: "Formal Result Object Package Freeze Case",
        description: "Foundation-freeze result-object package used to lock modeling and identification handoff semantics on the formal package path.",
        workflow_role: "model_boundary_freeze",
        template_id: "classic_control_teaching_template",
        builder: "make_result_object_foundation_package",
        asset_path: "rsrc/hala-control/assets/classic_control_result_object_case_package.json",
        workflow_lanes: &HALA_CONTROL_CLASSIC_CASE_WORKFLOW_LANES_TEACHING,
        gate_ids: &HALA_CONTROL_CLASSIC_ACCEPTANCE_GATE_IDS_ALL,
        public_case: true,
    },
    HalaControlClassicAcceptanceCase {
        case_id: "classic_control_tuning_cache_case_v1",
        stage: "foundation_freeze",
        package_kind: "tuning_closed_loop_cache_package",
        scenario: "formal_tuning_cache_path_freeze",
        title: "Formal Tuning Cache Package Freeze Case",
        description: "Foundation-freeze tuning-cache package used to lock controller configuration and closed-loop snapshot semantics on the formal package path.",
        workflow_role: "tuning_freeze",
        template_id: "classic_control_teaching_template",
        builder: "make_tuning_cache_foundation_package",
        asset_path: "rsrc/hala-control/assets/classic_control_tuning_cache_case_package.json",
        workflow_lanes: &HALA_CONTROL_CLASSIC_CASE_WORKFLOW_LANES_TUNING_ONLY,
        gate_ids: &HALA_CONTROL_CLASSIC_ACCEPTANCE_GATE_IDS_ALL,
        public_case: true,
    },
];

pub const HALA_CONTROL_CLASSIC_PUBLIC_ACCEPTANCE_CASES:
    [HalaControlClassicAcceptanceCase; 4] = [
    HalaControlClassicAcceptanceCase {
        case_id: "classic_control_teaching_case_v1",
        stage: "foundation_freeze",
        package_kind: "bench_regression_sample_package",
        scenario: "classic_control_teaching_example",
        title: "Classroom Servo Teaching Example",
        description: "Second-order servo teaching sample covering boundary confirmation, frequency-response interpretation, and stability-margin readout.",
        workflow_role: "teaching",
        template_id: "classic_control_teaching_template",
        builder: "make_teaching_example_package",
        asset_path: "rsrc/hala-control/assets/classic_control_teaching_case_package.json",
        workflow_lanes: &HALA_CONTROL_CLASSIC_CASE_WORKFLOW_LANES_TEACHING,
        gate_ids: &HALA_CONTROL_CLASSIC_ACCEPTANCE_GATE_IDS_ALL,
        public_case: true,
    },
    HalaControlClassicAcceptanceCase {
        case_id: "classic_control_frequency_research_case_v1",
        stage: "foundation_freeze",
        package_kind: "bench_regression_sample_package",
        scenario: "frequency_toolchain_research_reproduction",
        title: "Frequency Toolchain Research Reproduction",
        description: "Nonminimum-phase research reproduction sample used to validate frequency-span selection, margin interpretation, and report reproducibility.",
        workflow_role: "research_reproduction",
        template_id: "classic_control_frequency_research_template",
        builder: "make_frequency_research_package",
        asset_path: "rsrc/hala-control/assets/classic_control_frequency_research_case_package.json",
        workflow_lanes: &HALA_CONTROL_CLASSIC_CASE_WORKFLOW_LANES_FREQUENCY,
        gate_ids: &HALA_CONTROL_CLASSIC_ACCEPTANCE_GATE_IDS_ALL,
        public_case: true,
    },
    HalaControlClassicAcceptanceCase {
        case_id: "classic_control_result_object_case_v1",
        stage: "foundation_freeze",
        package_kind: "control_identification_result_object_package",
        scenario: "formal_result_object_path_freeze",
        title: "Formal Result Object Package Freeze Case",
        description: "Foundation-freeze result-object package used to lock modeling and identification handoff semantics on the formal package path.",
        workflow_role: "model_boundary_freeze",
        template_id: "classic_control_teaching_template",
        builder: "make_result_object_foundation_package",
        asset_path: "rsrc/hala-control/assets/classic_control_result_object_case_package.json",
        workflow_lanes: &HALA_CONTROL_CLASSIC_CASE_WORKFLOW_LANES_TEACHING,
        gate_ids: &HALA_CONTROL_CLASSIC_ACCEPTANCE_GATE_IDS_ALL,
        public_case: true,
    },
    HalaControlClassicAcceptanceCase {
        case_id: "classic_control_tuning_cache_case_v1",
        stage: "foundation_freeze",
        package_kind: "tuning_closed_loop_cache_package",
        scenario: "controller_selection_tuning_configuration",
        title: "Controller Tuning Cache Example",
        description: "Closed-loop tuning cache sample covering controller selection, parameter freeze, and closed-loop snapshot reuse on the formal package path.",
        workflow_role: "tuning_configuration",
        template_id: "classic_control_teaching_template",
        builder: "make_tuning_cache_foundation_package",
        asset_path: "rsrc/hala-control/assets/classic_control_tuning_cache_case_package.json",
        workflow_lanes: &HALA_CONTROL_CLASSIC_CASE_WORKFLOW_LANES_TUNING_ONLY,
        gate_ids: &HALA_CONTROL_CLASSIC_ACCEPTANCE_GATE_IDS_ALL,
        public_case: true,
    },
];

const HALA_CONTROL_CLASSIC_REUSE_TAG_RUNTIME_ERROR: [&str; 1] = ["runtime_error_model_aligned"];
const HALA_CONTROL_CLASSIC_REUSE_TAG_DIAGNOSTIC_LABELS: [&str; 1] = ["diagnostic_labels_aligned"];
const HALA_CONTROL_CLASSIC_REUSE_TAG_ALLOCATOR: [&str; 1] = ["allocator_object_pool_aligned"];
const HALA_CONTROL_CLASSIC_REUSE_TAG_ARRAY_CONTAINER: [&str; 1] = ["array_container_reuse_target"];
const HALA_CONTROL_CLASSIC_REUSE_TAG_NUMERIC_CORE: [&str; 1] = ["numeric_core_reuse_target"];

pub const HALA_CONTROL_CLASSIC_FOUNDATION_BACKFLOW_TARGETS: [&str; 5] = [
    "document_02/unified_runtime_and_error_model/classic_control_error_model",
    "document_02/unified_runtime_and_error_model/classic_control_diagnostic_labels",
    "document_02/unified_memory_allocator_and_object_pool/classic_control_object_cache_reuse",
    "document_02/array_tensor_and_sparse_container/classic_control_frequency_grid_and_state_matrix_transport",
    "document_02/numeric_and_special_function_core/classic_control_frequency_margin_numeric_kernels",
];

pub const HALA_CONTROL_CLASSIC_SHARED_FOUNDATION_REUSE_POINTS:
    [HalaControlClassicSharedFoundationReusePoint; 5] = [
    HalaControlClassicSharedFoundationReusePoint {
        reuse_id: "shared_runtime_error_model",
        foundation_owner: "unified_runtime_and_error_model",
        foundation_asset: "runtime.error_model",
        reuse_kind: "error_model",
        purpose: "reuse the unified error model for control-object freezing, package validation, and workspace-entry publication instead of a private exception vocabulary",
        required_objects: &HALA_CONTROL_CLASSIC_FROZEN_OBJECTS,
        workflow_lanes: &[
            "control_object_model_boundary_confirm",
            "object_loading_identification_data_prepare",
            "controller_selection_tuning_config",
        ],
        diagnostic_tags: &HALA_CONTROL_CLASSIC_REUSE_TAG_RUNTIME_ERROR,
        writeback_target:
            "document_02/unified_runtime_and_error_model/classic_control_error_model",
        commitment: "public_freeze",
    },
    HalaControlClassicSharedFoundationReusePoint {
        reuse_id: "shared_runtime_diagnostic_labels",
        foundation_owner: "unified_runtime_and_error_model",
        foundation_asset: "runtime.diagnostic_labels",
        reuse_kind: "diagnostic_labels",
        purpose: "reuse the unified diagnostic taxonomy for frozen objects, acceptance gates, and explanation wording instead of a private label namespace",
        required_objects: &HALA_CONTROL_CLASSIC_FROZEN_OBJECTS,
        workflow_lanes: &[
            "control_object_model_boundary_confirm",
            "object_loading_identification_data_prepare",
            "controller_selection_tuning_config",
        ],
        diagnostic_tags: &HALA_CONTROL_CLASSIC_REUSE_TAG_DIAGNOSTIC_LABELS,
        writeback_target:
            "document_02/unified_runtime_and_error_model/classic_control_diagnostic_labels",
        commitment: "public_freeze",
    },
    HalaControlClassicSharedFoundationReusePoint {
        reuse_id: "shared_memory_object_pool",
        foundation_owner: "unified_memory_allocator_and_object_pool",
        foundation_asset: "memory.object_pool",
        reuse_kind: "allocation",
        purpose: "reuse the shared allocator and object-pool policy for frozen objects, frequency caches, and tuning package assembly instead of a private control cache model",
        required_objects: &[
            "control_object",
            "stability_margin_archive",
            "frequency_response_record",
        ],
        workflow_lanes: &[
            "control_object_model_boundary_confirm",
            "object_loading_identification_data_prepare",
            "controller_selection_tuning_config",
        ],
        diagnostic_tags: &HALA_CONTROL_CLASSIC_REUSE_TAG_ALLOCATOR,
        writeback_target:
            "document_02/unified_memory_allocator_and_object_pool/classic_control_object_cache_reuse",
        commitment: "public_freeze",
    },
    HalaControlClassicSharedFoundationReusePoint {
        reuse_id: "shared_array_tensor_sparse_container",
        foundation_owner: "array_tensor_and_sparse_container",
        foundation_asset: "array.tensor_sparse_container",
        reuse_kind: "container_transport",
        purpose: "reuse the shared array, tensor, and sparse-container contract for frequency grids, transfer-function coefficients, and state matrices transported through frozen packages",
        required_objects: &[
            "control_object",
            "stability_margin_archive",
            "frequency_response_record",
        ],
        workflow_lanes: &[
            "control_object_model_boundary_confirm",
            "object_loading_identification_data_prepare",
            "controller_selection_tuning_config",
        ],
        diagnostic_tags: &HALA_CONTROL_CLASSIC_REUSE_TAG_ARRAY_CONTAINER,
        writeback_target: "document_02/array_tensor_and_sparse_container/classic_control_frequency_grid_and_state_matrix_transport",
        commitment: "public_freeze",
    },
    HalaControlClassicSharedFoundationReusePoint {
        reuse_id: "shared_numeric_special_core",
        foundation_owner: "numeric_and_special_function_core",
        foundation_asset: "numeric.special_function_core",
        reuse_kind: "numeric_kernel",
        purpose: "reuse the shared numeric core for bode sampling, stability-margin extraction, and acceptance-threshold evaluation instead of a second control-specific numeric kernel",
        required_objects: &[
            "stability_margin_archive",
            "frequency_response_record",
            "explanation_report",
        ],
        workflow_lanes: &[
            "control_object_model_boundary_confirm",
            "object_loading_identification_data_prepare",
            "controller_selection_tuning_config",
        ],
        diagnostic_tags: &HALA_CONTROL_CLASSIC_REUSE_TAG_NUMERIC_CORE,
        writeback_target: "document_02/numeric_and_special_function_core/classic_control_frequency_margin_numeric_kernels",
        commitment: "public_freeze",
    },
];

pub const HALA_CONTROL_CLASSIC_TEMPLATE_ASSETS: [HalaControlClassicTemplateAsset; 2] = [
    HalaControlClassicTemplateAsset {
        template_id: "classic_control_teaching_template",
        scenario: "classic_control_teaching_example",
        workflow_id: "control_object_model_boundary_confirm",
        asset_path: "rsrc/hala-control/assets/classic_control_teaching_template.json",
        commitment: "public_freeze",
        reference_profile: "matlab_control_system_toolbox_workflow_reference",
        builder: "make_teaching_example_package",
    },
    HalaControlClassicTemplateAsset {
        template_id: "classic_control_frequency_research_template",
        scenario: "frequency_toolchain_research_reproduction",
        workflow_id: "object_loading_identification_data_prepare",
        asset_path: "rsrc/hala-control/assets/classic_control_frequency_research_template.json",
        commitment: "public_freeze",
        reference_profile: "simulink_control_design_threshold_reference",
        builder: "make_frequency_research_package",
    },
];

pub const HALA_CONTROL_CLASSIC_PUBLIC_SAMPLE_PACKAGES:
    [HalaControlClassicPublicSamplePackage; 4] = [
    HalaControlClassicPublicSamplePackage {
        sample_id: "classic_control_teaching_case_v1",
        title: "Classroom Servo Teaching Example",
        description: "Second-order servo teaching sample covering boundary confirmation, frequency-response interpretation, and stability-margin readout.",
        workflow_role: "teaching",
        package_kind: "bench_regression_sample_package",
        asset_path: "rsrc/hala-control/assets/classic_control_teaching_case_package.json",
        template_id: "classic_control_teaching_template",
        scenario: "classic_control_teaching_example",
        required_objects: &HALA_CONTROL_CLASSIC_FROZEN_OBJECTS,
        integration_targets: &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS,
    },
    HalaControlClassicPublicSamplePackage {
        sample_id: "classic_control_frequency_research_case_v1",
        title: "Frequency Toolchain Research Reproduction",
        description: "Nonminimum-phase research reproduction sample used to validate frequency-span selection, margin interpretation, and report reproducibility.",
        workflow_role: "research_reproduction",
        package_kind: "bench_regression_sample_package",
        asset_path: "rsrc/hala-control/assets/classic_control_frequency_research_case_package.json",
        template_id: "classic_control_frequency_research_template",
        scenario: "frequency_toolchain_research_reproduction",
        required_objects: &HALA_CONTROL_CLASSIC_FROZEN_OBJECTS,
        integration_targets: &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS,
    },
    HalaControlClassicPublicSamplePackage {
        sample_id: "classic_control_result_object_case_v1",
        title: "Formal Result Object Package Freeze Case",
        description: "Foundation-freeze result-object package used to lock modeling and identification handoff semantics on the formal package path.",
        workflow_role: "model_boundary_freeze",
        package_kind: "control_identification_result_object_package",
        asset_path: "rsrc/hala-control/assets/classic_control_result_object_case_package.json",
        template_id: "classic_control_teaching_template",
        scenario: "formal_result_object_path_freeze",
        required_objects: &HALA_CONTROL_CLASSIC_FROZEN_OBJECTS,
        integration_targets: &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS,
    },
    HalaControlClassicPublicSamplePackage {
        sample_id: "classic_control_tuning_cache_case_v1",
        title: "Controller Tuning Cache Example",
        description: "Closed-loop tuning cache sample covering controller selection, parameter freeze, and closed-loop snapshot reuse on the formal package path.",
        workflow_role: "tuning_configuration",
        package_kind: "tuning_closed_loop_cache_package",
        asset_path: "rsrc/hala-control/assets/classic_control_tuning_cache_case_package.json",
        template_id: "classic_control_teaching_template",
        scenario: "controller_selection_tuning_configuration",
        required_objects: &HALA_CONTROL_CLASSIC_FROZEN_OBJECTS,
        integration_targets: &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS,
    },
];

pub const HALA_CONTROL_CLASSIC_PERFORMANCE_BASELINE_CASES:
    [HalaControlClassicPerformanceBaselineCase; 4] = [
    HalaControlClassicPerformanceBaselineCase {
        case_id: "classic_control_teaching_case_v1",
        package_id: "55b3731abcef3c3a",
        build_time_ms: 7.21489999887126,
        functional_completeness: 1.0,
        numeric_stability: 1.0,
        frequency_points: 2000,
    },
    HalaControlClassicPerformanceBaselineCase {
        case_id: "classic_control_frequency_research_case_v1",
        package_id: "d724d71f0f4d5686",
        build_time_ms: 2.091999998810934,
        functional_completeness: 1.0,
        numeric_stability: 1.0,
        frequency_points: 2000,
    },
    HalaControlClassicPerformanceBaselineCase {
        case_id: "classic_control_result_object_case_v1",
        package_id: "e5da5ac95ab95965",
        build_time_ms: 1.6952999999375606,
        functional_completeness: 1.0,
        numeric_stability: 1.0,
        frequency_points: 512,
    },
    HalaControlClassicPerformanceBaselineCase {
        case_id: "classic_control_tuning_cache_case_v1",
        package_id: "8de75556231782c7",
        build_time_ms: 1.6827999997985899,
        functional_completeness: 1.0,
        numeric_stability: 1.0,
        frequency_points: 512,
    },
];

const HALA_CONTROL_CLASSIC_AUDIENCE_ALL_ROLES: [&str; 2] = [
    "control_system_algorithm_engineer",
    "control_system_application_researcher",
];
const HALA_CONTROL_CLASSIC_AUDIENCE_ALGORITHM_ONLY: [&str; 1] =
    ["control_system_algorithm_engineer"];

pub const HALA_CONTROL_CLASSIC_STAGE_DELIVERABLES: [HalaControlClassicStageDeliverable; 7] = [
    HalaControlClassicStageDeliverable {
        deliverable_id: "foundation_formal_objects",
        category: "function",
        asset_path: "control_identification_result_object_package",
        stage: "foundation_freeze",
        commitment: "public_freeze",
        audience: &HALA_CONTROL_CLASSIC_AUDIENCE_ALL_ROLES,
    },
    HalaControlClassicStageDeliverable {
        deliverable_id: "foundation_performance_profile",
        category: "performance",
        asset_path: "rsrc/hala-control/assets/classic_control_performance_profile.json",
        stage: "foundation_freeze",
        commitment: "public_freeze",
        audience: &HALA_CONTROL_CLASSIC_AUDIENCE_ALGORITHM_ONLY,
    },
    HalaControlClassicStageDeliverable {
        deliverable_id: "foundation_diagnostic_contract",
        category: "diagnostics",
        asset_path: "rsrc/hala-control/assets/classic_control_diagnostic_contract.json",
        stage: "foundation_freeze",
        commitment: "public_freeze",
        audience: &HALA_CONTROL_CLASSIC_AUDIENCE_ALL_ROLES,
    },
    HalaControlClassicStageDeliverable {
        deliverable_id: "foundation_reference_documentation",
        category: "documentation",
        asset_path: "rsrc/hala-control/assets/classic_control_foundation_freeze.json",
        stage: "foundation_freeze",
        commitment: "public_freeze",
        audience: &HALA_CONTROL_CLASSIC_AUDIENCE_ALL_ROLES,
    },
    HalaControlClassicStageDeliverable {
        deliverable_id: "foundation_template_assets",
        category: "templates",
        asset_path: "rsrc/hala-control/assets/classic_control_teaching_template.json",
        stage: "foundation_freeze",
        commitment: "public_freeze",
        audience: &HALA_CONTROL_CLASSIC_AUDIENCE_ALL_ROLES,
    },
    HalaControlClassicStageDeliverable {
        deliverable_id: "foundation_public_samples",
        category: "public_samples",
        asset_path: "rsrc/hala-control/assets/classic_control_teaching_case_package.json",
        stage: "foundation_freeze",
        commitment: "public_freeze",
        audience: &HALA_CONTROL_CLASSIC_AUDIENCE_ALL_ROLES,
    },
    HalaControlClassicStageDeliverable {
        deliverable_id: "foundation_workspace_entry",
        category: "integration",
        asset_path: HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ASSET_PATH,
        stage: "foundation_freeze",
        commitment: "public_freeze",
        audience: &HALA_CONTROL_CLASSIC_AUDIENCE_ALL_ROLES,
    },
];

pub const HALA_CONTROL_CLASSIC_ASSET_PATHS: [&str; 11] = [
    HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_FILE_ASSET,
    HALA_CONTROL_CLASSIC_DEFAULT_ACCEPTANCE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_TEACHING_TEMPLATE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_TEMPLATE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_PERFORMANCE_PROFILE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_FILE_ASSET,
    HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_FILE_ASSET,
    HALA_CONTROL_CLASSIC_TEACHING_CASE_PACKAGE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_CASE_PACKAGE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_RESULT_OBJECT_CASE_PACKAGE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_TUNING_CACHE_CASE_PACKAGE_FILE_ASSET,
];

pub const HALA_CONTROL_CLASSIC_HARDWARE_EVALUATION_LANES: [&str; 3] = [
    "avx2_frequency_discrete_batch_lane",
    "avx512_state_update_mpc_batch_lane",
    "cuda_identification_scan_lane",
];

const HALA_CONTROL_CLASSIC_REFERENCE_ALIGNMENT_THRESHOLDS: [&str; 2] =
    ["Simulink Control Design", "Scilab/Xcos"];

pub const HALA_CONTROL_CLASSIC_REFERENCE_ALIGNMENT: HalaControlClassicReferenceAlignment =
    HalaControlClassicReferenceAlignment {
        workflow_reference: "MATLAB Control System Toolbox",
        capability_thresholds: &HALA_CONTROL_CLASSIC_REFERENCE_ALIGNMENT_THRESHOLDS,
        implementation_policy: "self_developed_primary",
    };

const HALA_CONTROL_CLASSIC_REQUIRED_BY_ALL_WORKFLOWS: [&str; 3] = [
    "control_object_model_boundary_confirm",
    "object_loading_identification_data_prepare",
    "controller_selection_tuning_config",
];
const HALA_CONTROL_CLASSIC_REQUIRED_BY_MODEL_AND_TUNING: [&str; 2] = [
    "control_object_model_boundary_confirm",
    "controller_selection_tuning_config",
];
const HALA_CONTROL_CLASSIC_REQUIRED_BY_MODEL_AND_IDENTIFICATION: [&str; 2] = [
    "control_object_model_boundary_confirm",
    "object_loading_identification_data_prepare",
];
const HALA_CONTROL_CLASSIC_REQUIRED_BY_TUNING_ONLY: [&str; 1] =
    ["controller_selection_tuning_config"];

pub const HALA_CONTROL_CLASSIC_FORMAL_OBJECTS: [HalaControlClassicFormalObject; 4] = [
    HalaControlClassicFormalObject {
        object_id: "control_object",
        display_name: "Control Object",
        asset_path: "control_identification_result_object_package/control_object",
        commitment: "public_freeze",
        required_by_workflows: &HALA_CONTROL_CLASSIC_REQUIRED_BY_ALL_WORKFLOWS,
        integration_targets: &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS,
    },
    HalaControlClassicFormalObject {
        object_id: "stability_margin_archive",
        display_name: "Stability Margin Archive",
        asset_path: "control_identification_result_object_package/stability_margin_archive",
        commitment: "public_freeze",
        required_by_workflows: &HALA_CONTROL_CLASSIC_REQUIRED_BY_MODEL_AND_TUNING,
        integration_targets: &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS,
    },
    HalaControlClassicFormalObject {
        object_id: "frequency_response_record",
        display_name: "Frequency Response Record",
        asset_path: "control_identification_result_object_package/frequency_response_record",
        commitment: "public_freeze",
        required_by_workflows: &HALA_CONTROL_CLASSIC_REQUIRED_BY_ALL_WORKFLOWS,
        integration_targets: &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS,
    },
    HalaControlClassicFormalObject {
        object_id: "explanation_report",
        display_name: "Explanation Report",
        asset_path: "control_identification_result_object_package/explanation_report",
        commitment: "public_freeze",
        required_by_workflows: &HALA_CONTROL_CLASSIC_REQUIRED_BY_ALL_WORKFLOWS,
        integration_targets: &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS,
    },
];

pub const HALA_CONTROL_CLASSIC_FORMAL_ASSET_PACKS: [HalaControlClassicFormalAssetPack; 3] = [
    HalaControlClassicFormalAssetPack {
        pack_id: "control_identification_result_object_package",
        display_name: "Control and Identification Result Object Package",
        asset_path: "control_identification_result_object_package",
        commitment: "public_freeze",
        required_by_workflows: &HALA_CONTROL_CLASSIC_REQUIRED_BY_MODEL_AND_IDENTIFICATION,
        integration_targets: &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS,
    },
    HalaControlClassicFormalAssetPack {
        pack_id: "tuning_closed_loop_cache_package",
        display_name: "Tuning and Closed Loop Cache Package",
        asset_path: "tuning_closed_loop_cache_package",
        commitment: "public_freeze",
        required_by_workflows: &HALA_CONTROL_CLASSIC_REQUIRED_BY_TUNING_ONLY,
        integration_targets: &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS,
    },
    HalaControlClassicFormalAssetPack {
        pack_id: "bench_regression_sample_package",
        display_name: "Bench and Regression Sample Package",
        asset_path: "bench_regression_sample_package",
        commitment: "public_freeze",
        required_by_workflows: &HALA_CONTROL_CLASSIC_REQUIRED_BY_ALL_WORKFLOWS,
        integration_targets: &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS,
    },
];

const HALA_CONTROL_CLASSIC_COMMITMENT_COVERED_FROZEN_OBJECTS: [&str; 4] = [
    "control_object",
    "stability_margin_archive",
    "frequency_response_record",
    "explanation_report",
];
const HALA_CONTROL_CLASSIC_COMMITMENT_EVIDENCE_FROZEN_OBJECTS: [&str; 4] = [
    "control_identification_result_object_package/control_object",
    "control_identification_result_object_package/stability_margin_archive",
    "control_identification_result_object_package/frequency_response_record",
    "control_identification_result_object_package/explanation_report",
];
const HALA_CONTROL_CLASSIC_COMMITMENT_COVERED_FORMAL_PACKAGES: [&str; 3] = [
    "control_identification_result_object_package",
    "tuning_closed_loop_cache_package",
    "bench_regression_sample_package",
];
const HALA_CONTROL_CLASSIC_COMMITMENT_EVIDENCE_FORMAL_PACKAGES: [&str; 3] = [
    "control_identification_result_object_package",
    "tuning_closed_loop_cache_package",
    "bench_regression_sample_package",
];
const HALA_CONTROL_CLASSIC_COMMITMENT_COVERED_TEMPLATES_AND_ENTRY: [&str; 4] = [
    "classic_control_teaching_template",
    "classic_control_frequency_research_template",
    "workspace_scheduler_project_entry",
    "classic_control_foundation_workspace_entry",
];
const HALA_CONTROL_CLASSIC_COMMITMENT_EVIDENCE_TEMPLATES_AND_ENTRY: [&str; 3] = [
    HALA_CONTROL_CLASSIC_TEACHING_TEMPLATE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_TEMPLATE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_FILE_ASSET,
];
const HALA_CONTROL_CLASSIC_COMMITMENT_COVERED_ACCEPTANCE_AND_DIAGNOSTICS: [&str; 3] = [
    "classic_control_acceptance_evaluation",
    "classic_control_diagnostic_contract",
    "classic_control_validate_diagnostic_contract",
];
const HALA_CONTROL_CLASSIC_COMMITMENT_EVIDENCE_ACCEPTANCE_AND_DIAGNOSTICS: [&str; 3] = [
    HALA_CONTROL_CLASSIC_DEFAULT_ACCEPTANCE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_FILE_ASSET,
    HALA_CONTROL_CLASSIC_PERFORMANCE_PROFILE_FILE_ASSET,
];
const HALA_CONTROL_CLASSIC_COMMITMENT_COVERED_SHARED_FOUNDATION: [&str; 4] = [
    "classic_control_shared_foundation_reuse_points",
    "classic_control_shared_foundation_reuse_point_find",
    "classic_control_reference_profiles",
    "classic_control_foundation_backflow_targets",
];
const HALA_CONTROL_CLASSIC_COMMITMENT_COVERED_FREEZE_GATE: [&str; 1] =
    ["classic_control_foundation_freeze_ready"];
const HALA_CONTROL_CLASSIC_COMMITMENT_EVIDENCE_FREEZE_GATE: [&str; 5] = [
    HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_FILE_ASSET,
    HALA_CONTROL_CLASSIC_TEACHING_CASE_PACKAGE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_CASE_PACKAGE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_RESULT_OBJECT_CASE_PACKAGE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_TUNING_CACHE_CASE_PACKAGE_FILE_ASSET,
];
const HALA_CONTROL_CLASSIC_COMMITMENT_COVERED_WORKFLOW_REFERENCES: [&str; 4] = [
    "matlab_workflow_reference",
    "simulink_threshold_reference",
    "scilab_xcos_threshold_reference",
    "legacy_mat_csv_bridge_ingest",
];
const HALA_CONTROL_CLASSIC_COMMITMENT_EVIDENCE_WORKFLOW_REFERENCES: [&str; 3] = [
    HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_FILE_ASSET,
    HALA_CONTROL_CLASSIC_TEACHING_CASE_PACKAGE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_CASE_PACKAGE_FILE_ASSET,
];
const HALA_CONTROL_CLASSIC_COMMITMENT_EVIDENCE_ACCELERATION_LANES: [&str; 1] =
    [HALA_CONTROL_CLASSIC_PERFORMANCE_PROFILE_FILE_ASSET];

pub const HALA_CONTROL_CLASSIC_CAPABILITY_COMMITMENTS:
    [HalaControlClassicCapabilityCommitment; 8] = [
    HalaControlClassicCapabilityCommitment {
        capability_id: "frozen_object_carriers",
        display_name: "Frozen Object Carriers",
        covered_capabilities: &HALA_CONTROL_CLASSIC_COMMITMENT_COVERED_FROZEN_OBJECTS,
        commitment: "public_freeze",
        current_stage: "foundation_freeze",
        mainline_decision_stage: "first_usable_capability",
        disposition: "public_commitment",
        served_workflows: &HALA_CONTROL_CLASSIC_REQUIRED_BY_ALL_WORKFLOWS,
        evidence_assets: &HALA_CONTROL_CLASSIC_COMMITMENT_EVIDENCE_FROZEN_OBJECTS,
        integration_targets: &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS,
        summary: "Freeze the four formal objects as the only long-lived carriers for classic-control modeling, identification preparation, and tuning workflows.",
    },
    HalaControlClassicCapabilityCommitment {
        capability_id: "formal_asset_packages",
        display_name: "Formal Asset Packages",
        covered_capabilities: &HALA_CONTROL_CLASSIC_COMMITMENT_COVERED_FORMAL_PACKAGES,
        commitment: "public_freeze",
        current_stage: "foundation_freeze",
        mainline_decision_stage: "first_usable_capability",
        disposition: "public_commitment",
        served_workflows: &HALA_CONTROL_CLASSIC_REQUIRED_BY_ALL_WORKFLOWS,
        evidence_assets: &HALA_CONTROL_CLASSIC_COMMITMENT_EVIDENCE_FORMAL_PACKAGES,
        integration_targets: &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS,
        summary: "Promote result-object, tuning-cache, and regression-sample packages as the formal asset paths instead of temporary scripts.",
    },
    HalaControlClassicCapabilityCommitment {
        capability_id: "templates_and_whole_machine_entry",
        display_name: "Templates and Whole-Machine Entry",
        covered_capabilities: &HALA_CONTROL_CLASSIC_COMMITMENT_COVERED_TEMPLATES_AND_ENTRY,
        commitment: "public_freeze",
        current_stage: "foundation_freeze",
        mainline_decision_stage: "first_usable_capability",
        disposition: "public_commitment",
        served_workflows: &HALA_CONTROL_CLASSIC_REQUIRED_BY_ALL_WORKFLOWS,
        evidence_assets: &HALA_CONTROL_CLASSIC_COMMITMENT_EVIDENCE_TEMPLATES_AND_ENTRY,
        integration_targets: &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS,
        summary: "Freeze teaching/research templates and the unified workspace, scheduler, and project entry routes as the external workflow shell.",
    },
    HalaControlClassicCapabilityCommitment {
        capability_id: "acceptance_and_diagnostic_contracts",
        display_name: "Acceptance and Diagnostic Contracts",
        covered_capabilities: &HALA_CONTROL_CLASSIC_COMMITMENT_COVERED_ACCEPTANCE_AND_DIAGNOSTICS,
        commitment: "public_freeze",
        current_stage: "foundation_freeze",
        mainline_decision_stage: "first_usable_capability",
        disposition: "public_commitment",
        served_workflows: &HALA_CONTROL_CLASSIC_REQUIRED_BY_ALL_WORKFLOWS,
        evidence_assets: &HALA_CONTROL_CLASSIC_COMMITMENT_EVIDENCE_ACCEPTANCE_AND_DIAGNOSTICS,
        integration_targets: &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS,
        summary: "Freeze functional, numeric, and performance acceptance plus shared diagnostic tags as the only formal judgment contract.",
    },
    HalaControlClassicCapabilityCommitment {
        capability_id: "shared_foundation_writeback_contracts",
        display_name: "Shared-Foundation Writeback Contracts",
        covered_capabilities: &HALA_CONTROL_CLASSIC_COMMITMENT_COVERED_SHARED_FOUNDATION,
        commitment: "public_freeze",
        current_stage: "foundation_freeze",
        mainline_decision_stage: "cross_module_coordination",
        disposition: "public_commitment",
        served_workflows: &HALA_CONTROL_CLASSIC_REQUIRED_BY_ALL_WORKFLOWS,
        evidence_assets: &HALA_CONTROL_CLASSIC_FOUNDATION_BACKFLOW_TARGETS,
        integration_targets: &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS,
        summary: "Freeze reusable shared-foundation contracts and document-02 writeback targets before cross-module expansion.",
    },
    HalaControlClassicCapabilityCommitment {
        capability_id: "foundation_freeze_gate",
        display_name: "Foundation Freeze Gate",
        covered_capabilities: &HALA_CONTROL_CLASSIC_COMMITMENT_COVERED_FREEZE_GATE,
        commitment: "public_freeze",
        current_stage: "foundation_freeze",
        mainline_decision_stage: "foundation_freeze",
        disposition: "freeze_gate",
        served_workflows: &HALA_CONTROL_CLASSIC_REQUIRED_BY_ALL_WORKFLOWS,
        evidence_assets: &HALA_CONTROL_CLASSIC_COMMITMENT_EVIDENCE_FREEZE_GATE,
        integration_targets: &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS,
        summary: "Freeze readiness is only granted after objects, routes, acceptance samples, and shared-foundation writeback targets are all simultaneously valid.",
    },
    HalaControlClassicCapabilityCommitment {
        capability_id: "workflow_reference_and_bridge_lanes",
        display_name: "Workflow Reference and Bridge Lanes",
        covered_capabilities: &HALA_CONTROL_CLASSIC_COMMITMENT_COVERED_WORKFLOW_REFERENCES,
        commitment: "internal_validation",
        current_stage: "foundation_freeze",
        mainline_decision_stage: "first_usable_capability",
        disposition: "internal_validation_only",
        served_workflows: &HALA_CONTROL_CLASSIC_REQUIRED_BY_ALL_WORKFLOWS,
        evidence_assets: &HALA_CONTROL_CLASSIC_COMMITMENT_EVIDENCE_WORKFLOW_REFERENCES,
        integration_targets: &[],
        summary: "External workflow references and legacy one-way ingestion remain validation-only and must exit before first usable capability is declared.",
    },
    HalaControlClassicCapabilityCommitment {
        capability_id: "hardware_acceleration_validation_lanes",
        display_name: "Hardware Acceleration Validation Lanes",
        covered_capabilities: &HALA_CONTROL_CLASSIC_HARDWARE_EVALUATION_LANES,
        commitment: "internal_validation",
        current_stage: "foundation_freeze",
        mainline_decision_stage: "performance_closure",
        disposition: "internal_validation_only",
        served_workflows: &HALA_CONTROL_CLASSIC_CASE_WORKFLOW_LANES_FREQUENCY,
        evidence_assets: &HALA_CONTROL_CLASSIC_COMMITMENT_EVIDENCE_ACCELERATION_LANES,
        integration_targets: &[],
        summary: "AVX2, AVX-512, and CUDA paths remain internal until user-visible latency gains are proven during performance closure.",
    },
];

const HALA_CONTROL_CLASSIC_RELATIONSHIP_EVIDENCE_MODEL_BOUNDARY: [&str; 2] = [
    "control_identification_result_object_package",
    HALA_CONTROL_CLASSIC_TEACHING_CASE_PACKAGE_FILE_ASSET,
];
const HALA_CONTROL_CLASSIC_RELATIONSHIP_EVIDENCE_IDENTIFICATION_PREP: [&str; 3] = [
    "control_identification_result_object_package",
    "bench_regression_sample_package",
    HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_CASE_PACKAGE_FILE_ASSET,
];
const HALA_CONTROL_CLASSIC_RELATIONSHIP_EVIDENCE_TUNING_CONFIG: [&str; 2] = [
    "tuning_closed_loop_cache_package",
    "control_identification_result_object_package/stability_margin_archive",
];
const HALA_CONTROL_CLASSIC_RELATIONSHIP_EVIDENCE_MATLAB_REFERENCE: [&str; 2] = [
    HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_FILE_ASSET,
    HALA_CONTROL_CLASSIC_TEACHING_TEMPLATE_FILE_ASSET,
];
const HALA_CONTROL_CLASSIC_RELATIONSHIP_EVIDENCE_UNIFIED_RUNTIME: [&str; 3] = [
    "document_02/unified_runtime_and_error_model/classic_control_error_model",
    "document_02/unified_runtime_and_error_model/classic_control_diagnostic_labels",
    HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_FILE_ASSET,
];
const HALA_CONTROL_CLASSIC_RELATIONSHIP_EVIDENCE_UNIFIED_ALLOCATOR: [&str; 1] =
    ["document_02/unified_memory_allocator_and_object_pool/classic_control_object_cache_reuse"];
const HALA_CONTROL_CLASSIC_RELATIONSHIP_EVIDENCE_SHARED_CONTAINERS: [&str; 1] = [
    "document_02/array_tensor_and_sparse_container/classic_control_frequency_grid_and_state_matrix_transport",
];
const HALA_CONTROL_CLASSIC_RELATIONSHIP_EVIDENCE_NUMERIC_CORE: [&str; 2] = [
    "document_02/numeric_and_special_function_core/classic_control_frequency_margin_numeric_kernels",
    HALA_CONTROL_CLASSIC_PERFORMANCE_PROFILE_FILE_ASSET,
];
const HALA_CONTROL_CLASSIC_RELATIONSHIP_EVIDENCE_WHOLE_MACHINE_ENTRY: [&str; 2] = [
    HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_FILE_ASSET,
    HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_FILE_ASSET,
];

pub const HALA_CONTROL_CLASSIC_RELATIONSHIP_CONTRACTS:
    [HalaControlClassicRelationshipContract; 9] = [
    HalaControlClassicRelationshipContract {
        relationship_id: "classic_control_to_model_boundary_workflow",
        counterpart_id: "control_object_model_boundary_confirm",
        relationship_type: "workflow_service",
        summary: "Modeling and boundary confirmation must emit the frozen control object, frequency response record, stability margin archive, and explanation report together.",
        evidence_assets: &HALA_CONTROL_CLASSIC_RELATIONSHIP_EVIDENCE_MODEL_BOUNDARY,
    },
    HalaControlClassicRelationshipContract {
        relationship_id: "classic_control_to_identification_prep_workflow",
        counterpart_id: "object_loading_identification_data_prepare",
        relationship_type: "workflow_service",
        summary: "Identification preparation consumes the frozen control object and frequency assets and must keep them package-stable for regression and teaching reuse.",
        evidence_assets: &HALA_CONTROL_CLASSIC_RELATIONSHIP_EVIDENCE_IDENTIFICATION_PREP,
    },
    HalaControlClassicRelationshipContract {
        relationship_id: "classic_control_to_tuning_config_workflow",
        counterpart_id: "controller_selection_tuning_config",
        relationship_type: "workflow_service",
        summary: "Controller selection and tuning configuration must reuse frozen objects and margin records rather than private parameter staging.",
        evidence_assets: &HALA_CONTROL_CLASSIC_RELATIONSHIP_EVIDENCE_TUNING_CONFIG,
    },
    HalaControlClassicRelationshipContract {
        relationship_id: "classic_control_to_matlab_reference",
        counterpart_id: "MATLAB Control System Toolbox",
        relationship_type: "workflow_reference",
        summary: "MATLAB remains a workflow and migration reference only; public object packages, templates, and acceptance semantics stay hala-owned.",
        evidence_assets: &HALA_CONTROL_CLASSIC_RELATIONSHIP_EVIDENCE_MATLAB_REFERENCE,
    },
    HalaControlClassicRelationshipContract {
        relationship_id: "classic_control_to_unified_runtime",
        counterpart_id: "unified_runtime_and_error_model",
        relationship_type: "shared_foundation_dependency",
        summary: "Classic control must reuse the unified runtime error model and diagnostic labels instead of introducing a private exception vocabulary.",
        evidence_assets: &HALA_CONTROL_CLASSIC_RELATIONSHIP_EVIDENCE_UNIFIED_RUNTIME,
    },
    HalaControlClassicRelationshipContract {
        relationship_id: "classic_control_to_unified_allocator",
        counterpart_id: "unified_memory_allocator_and_object_pool",
        relationship_type: "shared_foundation_dependency",
        summary: "Object and cache lifetime must flow through the shared allocator and object pool, not a classic-control-private cache model.",
        evidence_assets: &HALA_CONTROL_CLASSIC_RELATIONSHIP_EVIDENCE_UNIFIED_ALLOCATOR,
    },
    HalaControlClassicRelationshipContract {
        relationship_id: "classic_control_to_shared_containers",
        counterpart_id: "array_tensor_and_sparse_container",
        relationship_type: "shared_foundation_dependency",
        summary: "Frequency grids, transfer coefficients, and state matrices must travel through shared array and sparse-container contracts.",
        evidence_assets: &HALA_CONTROL_CLASSIC_RELATIONSHIP_EVIDENCE_SHARED_CONTAINERS,
    },
    HalaControlClassicRelationshipContract {
        relationship_id: "classic_control_to_numeric_core",
        counterpart_id: "numeric_and_special_function_core",
        relationship_type: "shared_foundation_dependency",
        summary: "Bode sampling, margin extraction, and acceptance evaluation must remain aligned to the shared numeric core and special-function path.",
        evidence_assets: &HALA_CONTROL_CLASSIC_RELATIONSHIP_EVIDENCE_NUMERIC_CORE,
    },
    HalaControlClassicRelationshipContract {
        relationship_id: "classic_control_to_whole_machine_entry",
        counterpart_id: "whole_machine_shell_scheduler_project_space",
        relationship_type: "whole_machine_integration",
        summary: "Frozen classic-control packages are only valid when they enter the unified desktop workspace, task scheduler, and project-space routes together.",
        evidence_assets: &HALA_CONTROL_CLASSIC_RELATIONSHIP_EVIDENCE_WHOLE_MACHINE_ENTRY,
    },
];

const HALA_CONTROL_CLASSIC_DELIVERY_ASSETS_FUNCTION: [&str; 3] = [
    "control_identification_result_object_package",
    "tuning_closed_loop_cache_package",
    "bench_regression_sample_package",
];
const HALA_CONTROL_CLASSIC_DELIVERY_GATES_FUNCTION: [&str; 2] = [
    "classic_control_functional_completeness_gate",
    "classic_control_package_path_gate",
];
const HALA_CONTROL_CLASSIC_DELIVERY_ASSETS_PERFORMANCE: [&str; 1] =
    [HALA_CONTROL_CLASSIC_PERFORMANCE_PROFILE_FILE_ASSET];
const HALA_CONTROL_CLASSIC_DELIVERY_GATES_PERFORMANCE: [&str; 1] =
    ["classic_control_performance_ceiling_gate"];
const HALA_CONTROL_CLASSIC_DELIVERY_ASSETS_DIAGNOSTICS: [&str; 2] = [
    HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_FILE_ASSET,
    HALA_CONTROL_CLASSIC_DEFAULT_ACCEPTANCE_FILE_ASSET,
];
const HALA_CONTROL_CLASSIC_DELIVERY_GATES_DIAGNOSTICS: [&str; 4] = [
    "classic_control_functional_completeness_gate",
    "classic_control_package_path_gate",
    "classic_control_numeric_stability_gate",
    "classic_control_performance_ceiling_gate",
];
const HALA_CONTROL_CLASSIC_DELIVERY_ASSETS_DOCUMENTATION: [&str; 1] =
    [HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_FILE_ASSET];
const HALA_CONTROL_CLASSIC_DELIVERY_ASSETS_TEMPLATES: [&str; 2] = [
    HALA_CONTROL_CLASSIC_TEACHING_TEMPLATE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_TEMPLATE_FILE_ASSET,
];
const HALA_CONTROL_CLASSIC_DELIVERY_GATES_TEMPLATES: [&str; 1] =
    ["classic_control_numeric_stability_gate"];
const HALA_CONTROL_CLASSIC_DELIVERY_ASSETS_PUBLIC_SAMPLES: [&str; 3] = [
    HALA_CONTROL_CLASSIC_TEACHING_CASE_PACKAGE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_CASE_PACKAGE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_TUNING_CACHE_CASE_PACKAGE_FILE_ASSET,
];
const HALA_CONTROL_CLASSIC_DELIVERY_GATES_PUBLIC_SAMPLES: [&str; 3] = [
    "classic_control_functional_completeness_gate",
    "classic_control_numeric_stability_gate",
    "classic_control_performance_ceiling_gate",
];
const HALA_CONTROL_CLASSIC_DELIVERY_ASSETS_INTEGRATION: [&str; 1] =
    [HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_FILE_ASSET];
const HALA_CONTROL_CLASSIC_DELIVERY_GATES_INTEGRATION: [&str; 1] =
    ["classic_control_functional_completeness_gate"];

pub const HALA_CONTROL_CLASSIC_DELIVERY_CHECKLIST:
    [HalaControlClassicDeliveryChecklistItem; 7] = [
    HalaControlClassicDeliveryChecklistItem {
        delivery_id: "foundation_function_delivery",
        category: "function",
        commitment: "public_freeze",
        asset_paths: &HALA_CONTROL_CLASSIC_DELIVERY_ASSETS_FUNCTION,
        acceptance_gates: &HALA_CONTROL_CLASSIC_DELIVERY_GATES_FUNCTION,
        ready: true,
        summary: "Formal objects and package routes are frozen for the three primary classic-control workflows.",
    },
    HalaControlClassicDeliveryChecklistItem {
        delivery_id: "foundation_performance_delivery",
        category: "performance",
        commitment: "public_freeze",
        asset_paths: &HALA_CONTROL_CLASSIC_DELIVERY_ASSETS_PERFORMANCE,
        acceptance_gates: &HALA_CONTROL_CLASSIC_DELIVERY_GATES_PERFORMANCE,
        ready: true,
        summary: "CPU baseline performance is frozen and hardware promotion remains deferred to performance closure.",
    },
    HalaControlClassicDeliveryChecklistItem {
        delivery_id: "foundation_diagnostic_delivery",
        category: "diagnostics",
        commitment: "public_freeze",
        asset_paths: &HALA_CONTROL_CLASSIC_DELIVERY_ASSETS_DIAGNOSTICS,
        acceptance_gates: &HALA_CONTROL_CLASSIC_DELIVERY_GATES_DIAGNOSTICS,
        ready: true,
        summary: "Shared diagnostic tags and acceptance-note semantics are frozen as the only valid formal judgment vocabulary.",
    },
    HalaControlClassicDeliveryChecklistItem {
        delivery_id: "foundation_documentation_delivery",
        category: "documentation",
        commitment: "public_freeze",
        asset_paths: &HALA_CONTROL_CLASSIC_DELIVERY_ASSETS_DOCUMENTATION,
        acceptance_gates: &[],
        ready: true,
        summary: "Foundation documentation freezes object semantics, bridge policy, role support, and promotion timing in a single packet.",
    },
    HalaControlClassicDeliveryChecklistItem {
        delivery_id: "foundation_template_delivery",
        category: "templates",
        commitment: "public_freeze",
        asset_paths: &HALA_CONTROL_CLASSIC_DELIVERY_ASSETS_TEMPLATES,
        acceptance_gates: &HALA_CONTROL_CLASSIC_DELIVERY_GATES_TEMPLATES,
        ready: true,
        summary: "Teaching and research-reproduction templates are frozen as the official starting points for public scenarios.",
    },
    HalaControlClassicDeliveryChecklistItem {
        delivery_id: "foundation_public_samples_delivery",
        category: "public_samples",
        commitment: "public_freeze",
        asset_paths: &HALA_CONTROL_CLASSIC_DELIVERY_ASSETS_PUBLIC_SAMPLES,
        acceptance_gates: &HALA_CONTROL_CLASSIC_DELIVERY_GATES_PUBLIC_SAMPLES,
        ready: true,
        summary: "Frozen public samples demonstrate the teaching, research, and tuning workflows as long-term regression assets.",
    },
    HalaControlClassicDeliveryChecklistItem {
        delivery_id: "foundation_integration_delivery",
        category: "integration",
        commitment: "public_freeze",
        asset_paths: &HALA_CONTROL_CLASSIC_DELIVERY_ASSETS_INTEGRATION,
        acceptance_gates: &HALA_CONTROL_CLASSIC_DELIVERY_GATES_INTEGRATION,
        ready: true,
        summary: "Whole-machine workspace, scheduler, and project-space routes are frozen for every public package.",
    },
];

const HALA_CONTROL_CLASSIC_ROLE_REQUIRED_CAPABILITIES_ALGORITHM_ENGINEER: [&str; 7] = [
    "control_object",
    "stability_margin_archive",
    "frequency_response_record",
    "explanation_report",
    "classic_control_acceptance_evaluation",
    "classic_control_shared_foundation_reuse_points",
    "classic_control_foundation_backflow_targets",
];
const HALA_CONTROL_CLASSIC_ROLE_EVIDENCE_ALGORITHM_ENGINEER: [&str; 3] = [
    HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_FILE_ASSET,
    HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_FILE_ASSET,
    HALA_CONTROL_CLASSIC_PERFORMANCE_PROFILE_FILE_ASSET,
];
const HALA_CONTROL_CLASSIC_ROLE_REQUIRED_CAPABILITIES_APPLICATION_RESEARCHER: [&str; 6] = [
    "control_object",
    "frequency_response_record",
    "explanation_report",
    "classic_control_teaching_template",
    "classic_control_frequency_research_template",
    "classic_control_foundation_workspace_entry",
];
const HALA_CONTROL_CLASSIC_ROLE_EVIDENCE_APPLICATION_RESEARCHER: [&str; 4] = [
    HALA_CONTROL_CLASSIC_TEACHING_TEMPLATE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_TEMPLATE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_TEACHING_CASE_PACKAGE_FILE_ASSET,
    HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_FILE_ASSET,
];

pub const HALA_CONTROL_CLASSIC_USER_ROLE_PROFILES: [HalaControlClassicUserRoleProfile; 2] = [
    HalaControlClassicUserRoleProfile {
        role_id: "control_system_algorithm_engineer",
        display_name: "Control System Algorithm Engineer",
        working_mode: "full_stack_formal_workflow",
        served_workflows: &HALA_CONTROL_CLASSIC_REQUIRED_BY_ALL_WORKFLOWS,
        required_capabilities:
            &HALA_CONTROL_CLASSIC_ROLE_REQUIRED_CAPABILITIES_ALGORITHM_ENGINEER,
        evidence_assets: &HALA_CONTROL_CLASSIC_ROLE_EVIDENCE_ALGORITHM_ENGINEER,
        summary: "Supports full formal workflow authoring, acceptance review, and shared-foundation writeback without leaving the frozen object path.",
    },
    HalaControlClassicUserRoleProfile {
        role_id: "control_system_application_researcher",
        display_name: "Control System Application Researcher",
        working_mode: "workflow_oriented_consumer",
        served_workflows: &HALA_CONTROL_CLASSIC_REQUIRED_BY_ALL_WORKFLOWS,
        required_capabilities:
            &HALA_CONTROL_CLASSIC_ROLE_REQUIRED_CAPABILITIES_APPLICATION_RESEARCHER,
        evidence_assets: &HALA_CONTROL_CLASSIC_ROLE_EVIDENCE_APPLICATION_RESEARCHER,
        summary: "Supports teaching and research reproduction tasks through frozen templates and workspace entry without requiring allocator, runtime, or numeric-core internals.",
    },
];

pub const HALA_CONTROL_CLASSIC_EXTERNAL_BRIDGE_POLICY: HalaControlClassicExternalBridgePolicy =
    HalaControlClassicExternalBridgePolicy {
        temporary_bridge_scope: "external libraries and legacy formats remain limited to workflow comparison, threshold calibration, and one-way historical baseline ingestion during foundation_freeze",
        replacement_plan: "promote hala-owned result-object, tuning-cache, regression-sample, template, and workspace-entry assets before first_usable_capability; keep hardware acceleration lanes internal until performance_closure",
        exit_condition: "all public workflows, public samples, and whole-machine routes complete on hala-owned packages without MATLAB replay, legacy bridge scripts, or mandatory accelerated hardware",
    };

pub const HALA_CONTROL_CLASSIC_EXTERNAL_BRIDGES: [HalaControlClassicExternalBridge; 3] = [
    HalaControlClassicExternalBridge {
        bridge_id: "matlab_workflow_reference_bridge",
        upstream: "MATLAB Control System Toolbox",
        scope: "workflow comparison, migration wording, and acceptance-sample alignment only",
        commitment: "internal_validation",
        replacement_plan: "retain MATLAB as workflow and migration reference only while promoting hala-owned result-object, tuning-cache, and regression-sample packages before first_usable_capability",
        exit_condition: "all public workflows pass with hala-owned object packages, diagnostic tags, and scheduler entrypoints without MATLAB replay",
    },
    HalaControlClassicExternalBridge {
        bridge_id: "simulink_threshold_reference_bridge",
        upstream: "Simulink Control Design",
        scope: "capability thresholds, template wording, and result-interpretation calibration only",
        commitment: "internal_validation",
        replacement_plan: "freeze threshold wording inside hala control templates and reports during cross_module_coordination so interpretation no longer depends on external project replay",
        exit_condition: "frequency records, margin archives, and explanation reports express thresholds entirely through hala-owned assets",
    },
    HalaControlClassicExternalBridge {
        bridge_id: "legacy_mat_csv_format_bridge",
        upstream: "legacy_mat_csv_control_exports",
        scope: "one-way ingestion of historical teaching and regression baselines during foundation_freeze",
        commitment: "internal_validation",
        replacement_plan: "promote imported baselines into control_identification_result_object_package and bench_regression_sample_package before first_usable_capability",
        exit_condition: "formal object packs load all required teaching and research assets without ad-hoc bridge scripts",
    },
];

pub const HALA_CONTROL_CLASSIC_PROMOTION_RULES: [HalaControlClassicPromotionRule; 5] = [
    HalaControlClassicPromotionRule {
        capability_id: "control_identification_result_object_package",
        current_commitment: "public_freeze",
        target_commitment: "mainline_ready",
        target_stage: "first_usable_capability",
        condition: "the four frozen objects remain schema-stable and pass all acceptance gates inside desktop workspace, task scheduler, and project space",
    },
    HalaControlClassicPromotionRule {
        capability_id: "tuning_closed_loop_cache_package",
        current_commitment: "public_freeze",
        target_commitment: "mainline_ready",
        target_stage: "first_usable_capability",
        condition: "closed-loop cache paths reuse frozen control objects and no longer rely on private parameter staging or temporary bridge metadata",
    },
    HalaControlClassicPromotionRule {
        capability_id: "avx2_frequency_discrete_batch_lane",
        current_commitment: "internal_validation",
        target_commitment: "mainline_ready",
        target_stage: "performance_closure",
        condition: "batched frequency and discrete-control paths demonstrate user-visible latency reduction without changing frozen object semantics",
    },
    HalaControlClassicPromotionRule {
        capability_id: "avx512_state_update_mpc_batch_lane",
        current_commitment: "internal_validation",
        target_commitment: "mainline_ready",
        target_stage: "performance_closure",
        condition: "state-update and mpc batches prove sustained throughput improvement on supported hardware while preserving acceptance stability",
    },
    HalaControlClassicPromotionRule {
        capability_id: "cuda_identification_scan_lane",
        current_commitment: "internal_validation",
        target_commitment: "mainline_ready",
        target_stage: "performance_closure",
        condition: "gpu identification and parameter scans reduce user wait time and keep hala-owned package roundtrips as the primary workflow",
    },
];

fn hala_control_classic_asset_payload_by_id(asset_id: &str) -> Option<&'static str> {
    match asset_id {
        "foundation_packet" => Some(HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_JSON),
        "default_acceptance" => Some(HALA_CONTROL_CLASSIC_DEFAULT_ACCEPTANCE_JSON),
        "diagnostic_contract" => Some(HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_JSON),
        "performance_profile" => Some(HALA_CONTROL_CLASSIC_PERFORMANCE_PROFILE_JSON),
        "teaching_template" => Some(HALA_CONTROL_CLASSIC_TEACHING_TEMPLATE_JSON),
        "frequency_research_template" => {
            Some(HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_TEMPLATE_JSON)
        }
        "workspace_entry" => Some(HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_JSON),
        "teaching_case_package" => Some(HALA_CONTROL_CLASSIC_TEACHING_CASE_PACKAGE_JSON),
        "frequency_research_case_package" => {
            Some(HALA_CONTROL_CLASSIC_FREQUENCY_RESEARCH_CASE_PACKAGE_JSON)
        }
        "result_object_case_package" => Some(HALA_CONTROL_CLASSIC_RESULT_OBJECT_CASE_PACKAGE_JSON),
        "tuning_cache_case_package" => Some(HALA_CONTROL_CLASSIC_TUNING_CACHE_CASE_PACKAGE_JSON),
        _ => None,
    }
}

fn hala_control_classic_relative_file_asset_path(file_asset: &'static str) -> &'static str {
    file_asset
        .strip_prefix("rsrc/hala-control/")
        .unwrap_or(file_asset)
}

fn hala_control_classic_output_asset_root(root: Option<&Path>) -> PathBuf {
    match root {
        Some(path)
            if path.ends_with("hala-control")
                || path.join("assets").is_dir()
                || path.join("workspace-entry").is_dir() =>
        {
            path.to_path_buf()
        }
        Some(path) => path.join("rsrc").join("hala-control"),
        None => PathBuf::from(env!("CARGO_MANIFEST_DIR")),
    }
}

fn hala_control_classic_normalize_asset_text(text: &str) -> String {
    let mut normalized = String::with_capacity(text.len());
    let mut in_string = false;
    let mut escape = false;

    for ch in text.chars() {
        if in_string {
            normalized.push(ch);
            if escape {
                escape = false;
            } else if ch == '\\' {
                escape = true;
            } else if ch == '"' {
                in_string = false;
            }
            continue;
        }

        if ch.is_ascii_whitespace() {
            continue;
        }

        normalized.push(ch);
        if ch == '"' {
            in_string = true;
        }
    }

    normalized
}

pub fn hala_control_classic_foundation_asset_text(asset_id: &str) -> Option<&'static str> {
    hala_control_classic_asset_payload_by_id(asset_id)
}

pub fn hala_control_classic_foundation_asset_names() -> &'static [&'static str] {
    &HALA_CONTROL_CLASSIC_FOUNDATION_ASSET_NAMES
}

pub fn hala_control_classic_frozen_asset_descriptors(
) -> &'static [HalaControlClassicFrozenAssetDescriptor] {
    &HALA_CONTROL_CLASSIC_FROZEN_ASSET_DESCRIPTORS
}

pub fn hala_control_classic_frozen_asset_descriptor(
    name: &str,
) -> Option<&'static HalaControlClassicFrozenAssetDescriptor> {
    let key = name.trim();
    if key.is_empty() {
        return None;
    }

    HALA_CONTROL_CLASSIC_FROZEN_ASSET_DESCRIPTORS
        .iter()
        .find(|descriptor| {
            if descriptor.asset_id == key || descriptor.file_asset == key {
                return true;
            }
            Path::new(descriptor.file_asset)
                .file_name()
                .and_then(|item| item.to_str())
                == Some(key)
        })
}

pub fn hala_control_classic_frozen_asset(name: &str) -> Option<&'static str> {
    let descriptor = hala_control_classic_frozen_asset_descriptor(name)?;
    hala_control_classic_asset_payload_by_id(descriptor.asset_id)
}

pub fn hala_control_classic_foundation_asset_document_read<P: AsRef<Path>>(
    asset_reference: &str,
    root: P,
) -> io::Result<String> {
    let descriptor =
        hala_control_classic_frozen_asset_descriptor(asset_reference).ok_or_else(|| {
            io::Error::new(
                io::ErrorKind::NotFound,
                format!("unknown classic-control foundation asset document: {asset_reference}"),
            )
        })?;
    let resolved_path = hala_control_classic_output_asset_root(Some(root.as_ref())).join(
        hala_control_classic_relative_file_asset_path(descriptor.file_asset),
    );
    fs::read_to_string(resolved_path)
}

pub fn hala_control_classic_foundation_asset_status<P: AsRef<Path>>(
    asset_reference: &str,
    root: P,
) -> io::Result<Option<HalaControlClassicAssetStatus>> {
    let Some(descriptor) = hala_control_classic_frozen_asset_descriptor(asset_reference) else {
        return Ok(None);
    };

    let asset_root = hala_control_classic_output_asset_root(Some(root.as_ref()));
    let resolved_path = asset_root.join(hala_control_classic_relative_file_asset_path(
        descriptor.file_asset,
    ));
    let expected_text =
        hala_control_classic_asset_payload_by_id(descriptor.asset_id).ok_or_else(|| {
            io::Error::new(
                io::ErrorKind::InvalidData,
                format!(
                    "missing bundled classic-control asset payload: {}",
                    descriptor.asset_id
                ),
            )
        })?;
    let exists = resolved_path.is_file();
    let mut drift_fields = Vec::new();
    let mut in_sync = false;

    if !exists {
        drift_fields.push("missing");
    } else {
        match fs::read_to_string(&resolved_path) {
            Ok(actual_text) => {
                if hala_control_classic_normalize_asset_text(&actual_text)
                    != hala_control_classic_normalize_asset_text(expected_text)
                {
                    drift_fields.push("document");
                } else {
                    in_sync = true;
                }
            }
            Err(_) => drift_fields.push("read_failed"),
        }
    }

    Ok(Some(HalaControlClassicAssetStatus {
        asset_id: descriptor.asset_id,
        asset_path: descriptor.file_asset,
        resolved_path,
        exists,
        in_sync,
        drift_fields,
    }))
}

pub fn hala_control_classic_verify_foundation_assets() -> HalaControlClassicAssetSyncReport {
    hala_control_classic_verify_foundation_assets_at(Path::new(env!("CARGO_MANIFEST_DIR")))
}

pub fn hala_control_classic_verify_foundation_assets_at<P: AsRef<Path>>(
    root: P,
) -> HalaControlClassicAssetSyncReport {
    let asset_root = hala_control_classic_output_asset_root(Some(root.as_ref()));
    let mut missing_assets = Vec::new();
    let mut drifted_assets = Vec::new();
    let mut asset_statuses =
        Vec::with_capacity(HALA_CONTROL_CLASSIC_FROZEN_ASSET_DESCRIPTORS.len());

    for descriptor in HALA_CONTROL_CLASSIC_FROZEN_ASSET_DESCRIPTORS {
        let status = hala_control_classic_foundation_asset_status(descriptor.asset_id, &asset_root)
            .expect("classic-control foundation asset status should be readable")
            .expect("classic-control foundation asset id should resolve");
        if !status.exists {
            missing_assets.push(status.asset_path);
        }
        if !status.in_sync {
            drifted_assets.push(status.asset_path);
        }
        asset_statuses.push(status);
    }

    let mut diagnostics = Vec::new();
    if !missing_assets.is_empty() {
        diagnostics.push(HalaControlClassicAssetSyncDiagnostic {
            code: "HALA_CONTROL_RESOURCE_ASSETS_MISSING",
            severity: HalaControlClassicAssetSyncSeverity::Warning,
            message:
                "one or more classic-control foundation assets are missing from the selected root",
        });
    }
    if !drifted_assets.is_empty() {
        diagnostics.push(HalaControlClassicAssetSyncDiagnostic {
            code: "HALA_CONTROL_RESOURCE_ASSET_DRIFT",
            severity: HalaControlClassicAssetSyncSeverity::Warning,
            message: "one or more classic-control foundation assets have drifted from the frozen document contract",
        });
    }
    if diagnostics.is_empty() {
        diagnostics.push(HalaControlClassicAssetSyncDiagnostic {
            code: "HALA_CONTROL_RESOURCE_ASSETS_IN_SYNC",
            severity: HalaControlClassicAssetSyncSeverity::Info,
            message: "all classic-control foundation assets match the frozen document contract",
        });
    }

    HalaControlClassicAssetSyncReport {
        root_path: asset_root,
        checked_assets: asset_statuses.len(),
        in_sync: missing_assets.is_empty() && drifted_assets.is_empty(),
        missing_assets,
        drifted_assets,
        asset_statuses,
        diagnostics,
    }
}

pub fn hala_control_classic_foundation_asset_sync_report_validate(
    report: &HalaControlClassicAssetSyncReport,
) -> io::Result<()> {
    let expected_asset_count = HALA_CONTROL_CLASSIC_FROZEN_ASSET_DESCRIPTORS.len();
    let missing_from_statuses = report
        .asset_statuses
        .iter()
        .filter(|status| !status.exists)
        .count();
    let drifted_from_statuses = report
        .asset_statuses
        .iter()
        .filter(|status| !status.in_sync)
        .count();

    if report.checked_assets != expected_asset_count
        || report.asset_statuses.len() != expected_asset_count
        || report.checked_assets != report.asset_statuses.len()
        || report.missing_assets.len() > expected_asset_count
        || report.missing_assets.len() != missing_from_statuses
        || report.drifted_assets.len() > expected_asset_count
        || report.drifted_assets.len() != drifted_from_statuses
        || report.diagnostics.is_empty()
        || report.in_sync != (report.missing_assets.is_empty() && report.drifted_assets.is_empty())
    {
        return Err(io::Error::new(
            io::ErrorKind::InvalidInput,
            "classic control foundation asset sync report is internally inconsistent",
        ));
    }

    for status in &report.asset_statuses {
        if status.asset_id.is_empty()
            || status.asset_path.is_empty()
            || status.resolved_path.as_os_str().is_empty()
        {
            return Err(io::Error::new(
                io::ErrorKind::InvalidInput,
                "classic control foundation asset sync report contains an invalid asset status",
            ));
        }
        if status.in_sync {
            if !status.exists || !status.drift_fields.is_empty() {
                return Err(io::Error::new(
                    io::ErrorKind::InvalidInput,
                    "classic control foundation asset sync report marked an invalid asset as in sync",
                ));
            }
        } else if status.drift_fields.is_empty() {
            return Err(io::Error::new(
                io::ErrorKind::InvalidInput,
                "classic control foundation asset sync report lost drift metadata",
            ));
        }
    }

    Ok(())
}

pub fn hala_control_classic_foundation_asset_sync_report_format(
    report: &HalaControlClassicAssetSyncReport,
) -> io::Result<String> {
    hala_control_classic_foundation_asset_sync_report_validate(report)?;

    let mut out = String::new();
    writeln!(&mut out, "RootPath: {}", report.root_path.display())
        .expect("string write cannot fail");
    writeln!(&mut out, "CheckedAssets: {}", report.checked_assets)
        .expect("string write cannot fail");
    writeln!(
        &mut out,
        "InSync: {}",
        if report.in_sync { "yes" } else { "no" }
    )
    .expect("string write cannot fail");
    writeln!(&mut out, "MissingAssets: {}", report.missing_assets.len())
        .expect("string write cannot fail");
    writeln!(&mut out, "DriftedAssets: {}", report.drifted_assets.len())
        .expect("string write cannot fail");
    writeln!(&mut out, "Diagnostics: {}", report.diagnostics.len())
        .expect("string write cannot fail");

    for (index, asset_path) in report.missing_assets.iter().enumerate() {
        writeln!(&mut out, "Missing[{index}]: {asset_path}").expect("string write cannot fail");
    }
    for (index, asset_path) in report.drifted_assets.iter().enumerate() {
        writeln!(&mut out, "Drifted[{index}]: {asset_path}").expect("string write cannot fail");
    }
    for (index, status) in report.asset_statuses.iter().enumerate() {
        let drift = if status.drift_fields.is_empty() {
            "-".to_owned()
        } else {
            status.drift_fields.join(",")
        };
        writeln!(
            &mut out,
            "AssetStatus[{index}]: {} exists={} in_sync={} drift={drift}",
            status.asset_path,
            if status.exists { "yes" } else { "no" },
            if status.in_sync { "yes" } else { "no" },
        )
        .expect("string write cannot fail");
    }

    Ok(out)
}

pub fn hala_control_classic_write_foundation_asset_sync_report_document<P: AsRef<Path>>(
    report: &HalaControlClassicAssetSyncReport,
    output_path: P,
) -> io::Result<PathBuf> {
    hala_control_classic_write_text_document(
        &hala_control_classic_foundation_asset_sync_report_format(report)?,
        output_path,
    )
}

pub fn hala_control_classic_write_foundation_asset_document<P: AsRef<Path>>(
    asset_reference: &str,
    root: P,
) -> io::Result<PathBuf> {
    let descriptor =
        hala_control_classic_frozen_asset_descriptor(asset_reference).ok_or_else(|| {
            io::Error::new(
                io::ErrorKind::NotFound,
                format!("unknown classic-control foundation asset document: {asset_reference}"),
            )
        })?;
    let payload =
        hala_control_classic_asset_payload_by_id(descriptor.asset_id).ok_or_else(|| {
            io::Error::new(
                io::ErrorKind::InvalidData,
                format!(
                    "missing bundled classic-control asset payload: {}",
                    descriptor.asset_id
                ),
            )
        })?;
    let output_path = hala_control_classic_output_asset_root(Some(root.as_ref())).join(
        hala_control_classic_relative_file_asset_path(descriptor.file_asset),
    );
    if let Some(parent) = output_path.parent() {
        fs::create_dir_all(parent)?;
    }
    fs::write(&output_path, payload)?;
    Ok(output_path)
}

pub fn hala_control_classic_write_foundation_assets(
    root: Option<&Path>,
) -> io::Result<Vec<PathBuf>> {
    let asset_root = hala_control_classic_output_asset_root(root);
    let mut written = Vec::with_capacity(HALA_CONTROL_CLASSIC_FROZEN_ASSET_DESCRIPTORS.len());

    for descriptor in HALA_CONTROL_CLASSIC_FROZEN_ASSET_DESCRIPTORS {
        let payload =
            hala_control_classic_asset_payload_by_id(descriptor.asset_id).ok_or_else(|| {
                io::Error::new(
                    io::ErrorKind::InvalidData,
                    format!(
                        "missing bundled classic-control asset payload: {}",
                        descriptor.asset_id
                    ),
                )
            })?;
        let output_path = asset_root.join(hala_control_classic_relative_file_asset_path(
            descriptor.file_asset,
        ));
        if let Some(parent) = output_path.parent() {
            fs::create_dir_all(parent)?;
        }
        fs::write(&output_path, payload)?;
        written.push(output_path);
    }

    Ok(written)
}

pub fn hala_control_classic_public_capabilities() -> &'static [&'static str] {
    &HALA_CONTROL_CLASSIC_PUBLIC_CAPABILITIES
}

pub fn hala_control_classic_internal_validation_capabilities() -> &'static [&'static str] {
    &HALA_CONTROL_CLASSIC_INTERNAL_VALIDATION_CAPABILITIES
}

pub fn hala_control_classic_frozen_objects() -> &'static [&'static str] {
    &HALA_CONTROL_CLASSIC_FROZEN_OBJECTS
}

pub fn hala_control_classic_reference_profiles() -> &'static [&'static str] {
    &HALA_CONTROL_CLASSIC_REFERENCE_PROFILES
}

pub fn hala_control_classic_integration_targets() -> &'static [&'static str] {
    &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS
}

pub fn hala_control_classic_workspace_routes() -> &'static [HalaControlClassicWorkspaceRoute] {
    &HALA_CONTROL_CLASSIC_WORKSPACE_ROUTES
}

pub fn hala_control_classic_workspace_route_contracts(
) -> &'static [HalaControlClassicWorkspaceRouteContract] {
    &HALA_CONTROL_CLASSIC_WORKSPACE_ROUTE_CONTRACTS
}

pub fn hala_control_classic_workspace_entry_routes(
) -> &'static [HalaControlClassicWorkspaceRouteContract] {
    &HALA_CONTROL_CLASSIC_WORKSPACE_ROUTE_CONTRACTS
}

pub fn hala_control_classic_workspace_route_contract(
    route_id: &str,
) -> Option<&'static HalaControlClassicWorkspaceRouteContract> {
    HALA_CONTROL_CLASSIC_WORKSPACE_ROUTE_CONTRACTS
        .iter()
        .find(|route| route.route_id == route_id)
}

pub fn hala_control_classic_diagnostic_contract() -> &'static HalaControlClassicDiagnosticContract {
    &HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT
}

pub fn hala_control_classic_formal_object_tag_set(
    object_id: &str,
) -> Option<&'static HalaControlClassicFormalObjectTagSet> {
    HALA_CONTROL_CLASSIC_FORMAL_OBJECT_TAG_SETS
        .iter()
        .find(|tag_set| tag_set.object_id == object_id)
}

pub fn hala_control_classic_workflow_contracts() -> &'static [HalaControlClassicWorkflowContract] {
    &HALA_CONTROL_CLASSIC_WORKFLOW_CONTRACTS
}

pub fn hala_control_classic_workflow_contract(
    workflow_id: &str,
) -> Option<&'static HalaControlClassicWorkflowContract> {
    HALA_CONTROL_CLASSIC_WORKFLOW_CONTRACTS
        .iter()
        .find(|workflow| workflow.workflow_id == workflow_id)
}

pub fn hala_control_classic_acceptance_gates(
    public_only: bool,
) -> &'static [HalaControlClassicAcceptanceGateSpec] {
    if public_only {
        &HALA_CONTROL_CLASSIC_PUBLIC_ACCEPTANCE_GATES
    } else {
        &HALA_CONTROL_CLASSIC_ACCEPTANCE_GATES
    }
}

pub fn hala_control_classic_acceptance_gate(
    gate_id: &str,
) -> Option<&'static HalaControlClassicAcceptanceGateSpec> {
    HALA_CONTROL_CLASSIC_ACCEPTANCE_GATES
        .iter()
        .find(|gate| gate.gate_id == gate_id)
}

pub fn hala_control_classic_acceptance_cases(
    public_only: bool,
) -> &'static [HalaControlClassicAcceptanceCase] {
    if public_only {
        &HALA_CONTROL_CLASSIC_PUBLIC_ACCEPTANCE_CASES
    } else {
        &HALA_CONTROL_CLASSIC_ACCEPTANCE_CASES
    }
}

pub fn hala_control_classic_acceptance_case(
    case_id: &str,
) -> Option<&'static HalaControlClassicAcceptanceCase> {
    HALA_CONTROL_CLASSIC_ACCEPTANCE_CASES
        .iter()
        .find(|case| case.case_id == case_id)
}

pub fn hala_control_classic_shared_foundation_reuse_points(
) -> &'static [HalaControlClassicSharedFoundationReusePoint] {
    &HALA_CONTROL_CLASSIC_SHARED_FOUNDATION_REUSE_POINTS
}

pub fn hala_control_classic_shared_foundation_reuse_point(
    reuse_id: &str,
) -> Option<&'static HalaControlClassicSharedFoundationReusePoint> {
    HALA_CONTROL_CLASSIC_SHARED_FOUNDATION_REUSE_POINTS
        .iter()
        .find(|point| point.reuse_id == reuse_id)
}

pub fn hala_control_classic_shared_foundation_reuse_point_find(
    reuse_id: &str,
) -> Option<&'static HalaControlClassicSharedFoundationReusePoint> {
    hala_control_classic_shared_foundation_reuse_point(reuse_id)
}

pub fn hala_control_classic_template_assets() -> &'static [HalaControlClassicTemplateAsset] {
    &HALA_CONTROL_CLASSIC_TEMPLATE_ASSETS
}

pub fn hala_control_classic_template_asset(
    template_id: &str,
) -> Option<&'static HalaControlClassicTemplateAsset> {
    HALA_CONTROL_CLASSIC_TEMPLATE_ASSETS
        .iter()
        .find(|asset| asset.template_id == template_id)
}

pub fn hala_control_classic_public_sample_packages(
) -> &'static [HalaControlClassicPublicSamplePackage] {
    &HALA_CONTROL_CLASSIC_PUBLIC_SAMPLE_PACKAGES
}

pub fn hala_control_classic_public_sample_package(
    sample_id: &str,
) -> Option<&'static HalaControlClassicPublicSamplePackage> {
    HALA_CONTROL_CLASSIC_PUBLIC_SAMPLE_PACKAGES
        .iter()
        .find(|sample| sample.sample_id == sample_id)
}

pub fn hala_control_classic_performance_baseline_cases(
) -> &'static [HalaControlClassicPerformanceBaselineCase] {
    &HALA_CONTROL_CLASSIC_PERFORMANCE_BASELINE_CASES
}

pub fn hala_control_classic_performance_baseline_case(
    case_id: &str,
) -> Option<&'static HalaControlClassicPerformanceBaselineCase> {
    HALA_CONTROL_CLASSIC_PERFORMANCE_BASELINE_CASES
        .iter()
        .find(|case| case.case_id == case_id)
}

fn hala_control_classic_public_sample_matches_case(
    case: &HalaControlClassicAcceptanceCase,
    sample: &HalaControlClassicPublicSamplePackage,
) -> bool {
    sample.sample_id == case.case_id
        && sample.title == case.title
        && sample.description == case.description
        && sample.workflow_role == case.workflow_role
        && sample.package_kind == case.package_kind
        && sample.asset_path == case.asset_path
        && sample.template_id == case.template_id
        && sample.scenario == case.scenario
        && sample.required_objects == &HALA_CONTROL_CLASSIC_FROZEN_OBJECTS
        && sample.integration_targets == &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS
}

fn hala_control_classic_acceptance_case_workflow_coverage_ratio(
    case: &HalaControlClassicAcceptanceCase,
) -> f64 {
    if case.workflow_lanes.is_empty() {
        return 0.0;
    }
    let covered = case
        .workflow_lanes
        .iter()
        .filter(|workflow_id| hala_control_classic_workflow_contract(workflow_id).is_some())
        .count();
    covered as f64 / case.workflow_lanes.len() as f64
}

fn hala_control_classic_acceptance_case_template_asset_ready(
    case: &HalaControlClassicAcceptanceCase,
) -> bool {
    hala_control_classic_template_asset(case.template_id)
        .map(|template| hala_control_classic_frozen_asset(template.asset_path).is_some())
        .unwrap_or(false)
}

fn hala_control_classic_acceptance_case_frozen_asset_ready(
    case: &HalaControlClassicAcceptanceCase,
) -> bool {
    hala_control_classic_frozen_asset(case.asset_path).is_some()
}

fn hala_control_classic_acceptance_case_public_sample_alignment(
    case: &HalaControlClassicAcceptanceCase,
) -> bool {
    if !case.public_case {
        return true;
    }
    hala_control_classic_public_sample_package(case.case_id)
        .map(|sample| hala_control_classic_public_sample_matches_case(case, sample))
        .unwrap_or(false)
}

fn hala_control_classic_acceptance_case_package_kind_match_ratio(
    case: &HalaControlClassicAcceptanceCase,
) -> f64 {
    if !HALA_CONTROL_CLASSIC_ROUTE_PACKAGE_KINDS.contains(&case.package_kind) {
        return 0.0;
    }
    if !case.public_case {
        return 1.0;
    }
    hala_control_classic_public_sample_package(case.case_id)
        .map(|sample| {
            if sample.package_kind == case.package_kind {
                1.0
            } else {
                0.0
            }
        })
        .unwrap_or(0.0)
}

fn hala_control_classic_acceptance_metric_satisfies_gate(
    gate: &HalaControlClassicAcceptanceGateSpec,
    actual: f64,
) -> bool {
    match gate.comparator {
        ">=" => actual + 1e-12 >= gate.threshold,
        "<=" => actual <= gate.threshold + 1e-12,
        _ => false,
    }
}

fn hala_control_classic_acceptance_case_metric_value(
    report: &HalaControlClassicAcceptanceCaseReport,
    metric_id: &str,
) -> Option<f64> {
    match metric_id {
        "formal_object_linkage_ratio" => Some(report.baseline_case.functional_completeness),
        "package_kind_coverage_ratio" => Some(report.package_kind_match_ratio),
        "finite_frequency_response_ratio" => Some(report.baseline_case.numeric_stability),
        "package_build_time_ms" => Some(report.baseline_case.build_time_ms),
        _ => None,
    }
}

fn hala_control_classic_acceptance_evaluation_metric_value(
    evaluation: &HalaControlClassicAcceptanceEvaluation,
    metric_id: &str,
) -> Option<f64> {
    match metric_id {
        "formal_object_linkage_ratio" => Some(evaluation.minimum_functional_completeness),
        "package_kind_coverage_ratio" => Some(evaluation.package_kind_coverage_ratio),
        "finite_frequency_response_ratio" => Some(evaluation.minimum_numeric_stability),
        "package_build_time_ms" => Some(evaluation.maximum_build_time_ms),
        _ => None,
    }
}

pub fn hala_control_classic_acceptance_case_report(
    case_id: &str,
) -> Option<HalaControlClassicAcceptanceCaseReport> {
    let case = hala_control_classic_acceptance_case(case_id)?;
    let baseline_case = hala_control_classic_performance_baseline_case(case.case_id)?;
    let template_asset_ready = hala_control_classic_acceptance_case_template_asset_ready(case);
    let frozen_asset_ready = hala_control_classic_acceptance_case_frozen_asset_ready(case);
    let public_sample_alignment =
        hala_control_classic_acceptance_case_public_sample_alignment(case);
    let workflow_coverage_ratio =
        hala_control_classic_acceptance_case_workflow_coverage_ratio(case);
    let package_kind_match_ratio =
        hala_control_classic_acceptance_case_package_kind_match_ratio(case);
    let mut failing_gate_ids = Vec::new();
    let mut passed = template_asset_ready
        && frozen_asset_ready
        && public_sample_alignment
        && workflow_coverage_ratio >= 1.0
        && package_kind_match_ratio >= 1.0;

    let report = HalaControlClassicAcceptanceCaseReport {
        case,
        baseline_case,
        template_asset_ready,
        frozen_asset_ready,
        public_sample_alignment,
        workflow_coverage_ratio,
        package_kind_match_ratio,
        failing_gate_ids: Vec::new(),
        passed,
    };
    let mut report = report;

    for gate_id in case.gate_ids {
        let gate = hala_control_classic_acceptance_gate(gate_id)?;
        let actual = hala_control_classic_acceptance_case_metric_value(&report, gate.metric_id)?;
        if !hala_control_classic_acceptance_metric_satisfies_gate(gate, actual) {
            failing_gate_ids.push(gate.gate_id);
            passed = false;
        }
    }

    report.failing_gate_ids = failing_gate_ids;
    report.passed = passed;
    Some(report)
}

pub fn hala_control_classic_acceptance_case_reports(
    public_only: bool,
) -> Vec<HalaControlClassicAcceptanceCaseReport> {
    hala_control_classic_acceptance_cases(public_only)
        .iter()
        .filter_map(|case| hala_control_classic_acceptance_case_report(case.case_id))
        .collect()
}

pub fn hala_control_classic_acceptance_evaluation(
    public_only: bool,
) -> HalaControlClassicAcceptanceEvaluation {
    let case_reports = hala_control_classic_acceptance_case_reports(public_only);
    let minimum_functional_completeness = if case_reports.is_empty() {
        0.0
    } else {
        case_reports
            .iter()
            .map(|report| report.baseline_case.functional_completeness)
            .fold(f64::INFINITY, f64::min)
    };
    let minimum_numeric_stability = if case_reports.is_empty() {
        0.0
    } else {
        case_reports
            .iter()
            .map(|report| report.baseline_case.numeric_stability)
            .fold(f64::INFINITY, f64::min)
    };
    let maximum_build_time_ms = case_reports
        .iter()
        .map(|report| report.baseline_case.build_time_ms)
        .fold(0.0, f64::max);
    let covered_workflows: Vec<&'static str> = case_reports
        .iter()
        .filter(|report| report.workflow_coverage_ratio >= 1.0)
        .flat_map(|report| report.case.workflow_lanes.iter().copied())
        .fold(Vec::new(), |mut acc, workflow_id| {
            if !acc.contains(&workflow_id) {
                acc.push(workflow_id);
            }
            acc
        });
    let covered_package_kinds: Vec<&'static str> = case_reports
        .iter()
        .filter(|report| report.package_kind_match_ratio >= 1.0)
        .map(|report| report.case.package_kind)
        .fold(Vec::new(), |mut acc, package_kind| {
            if !acc.contains(&package_kind) {
                acc.push(package_kind);
            }
            acc
        });
    let workflow_coverage_ratio = if HALA_CONTROL_CLASSIC_WORKFLOW_CONTRACTS.is_empty() {
        1.0
    } else {
        covered_workflows.len() as f64 / HALA_CONTROL_CLASSIC_WORKFLOW_CONTRACTS.len() as f64
    };
    let package_kind_coverage_ratio = if HALA_CONTROL_CLASSIC_ROUTE_PACKAGE_KINDS.is_empty() {
        1.0
    } else {
        covered_package_kinds.len() as f64 / HALA_CONTROL_CLASSIC_ROUTE_PACKAGE_KINDS.len() as f64
    };
    let frozen_asset_ready_ratio = if case_reports.is_empty() {
        0.0
    } else {
        case_reports
            .iter()
            .filter(|report| report.frozen_asset_ready)
            .count() as f64
            / case_reports.len() as f64
    };
    let public_case_reports: Vec<&HalaControlClassicAcceptanceCaseReport> = case_reports
        .iter()
        .filter(|report| report.case.public_case)
        .collect();
    let public_case_pass_ratio = if public_case_reports.is_empty() {
        0.0
    } else {
        public_case_reports
            .iter()
            .filter(|report| report.passed)
            .count() as f64
            / public_case_reports.len() as f64
    };

    let mut evaluation = HalaControlClassicAcceptanceEvaluation {
        public_only,
        case_reports,
        minimum_functional_completeness,
        minimum_numeric_stability,
        maximum_build_time_ms,
        workflow_coverage_ratio,
        package_kind_coverage_ratio,
        frozen_asset_ready_ratio,
        public_case_pass_ratio,
        failing_gate_ids: Vec::new(),
        passed: true,
    };

    for gate in hala_control_classic_acceptance_gates(false) {
        match hala_control_classic_acceptance_evaluation_metric_value(&evaluation, gate.metric_id) {
            Some(actual) if hala_control_classic_acceptance_metric_satisfies_gate(gate, actual) => {
            }
            Some(_) | None => {
                evaluation.failing_gate_ids.push(gate.gate_id);
                evaluation.passed = false;
            }
        }
    }

    if evaluation.case_reports.iter().any(|report| !report.passed)
        || evaluation.workflow_coverage_ratio < 1.0
        || evaluation.package_kind_coverage_ratio < 1.0
        || evaluation.frozen_asset_ready_ratio < 1.0
    {
        evaluation.passed = false;
    }

    evaluation
}

pub fn hala_control_classic_acceptance_case_report_format(
    report: &HalaControlClassicAcceptanceCaseReport,
) -> String {
    let mut out = String::new();

    writeln!(&mut out, "AcceptanceCase: {}", report.case.case_id)
        .expect("string write cannot fail");
    writeln!(&mut out, "PackageKind: {}", report.case.package_kind)
        .expect("string write cannot fail");
    writeln!(&mut out, "PackageId: {}", report.baseline_case.package_id)
        .expect("string write cannot fail");
    writeln!(
        &mut out,
        "Public: {}",
        if report.case.public_case { "yes" } else { "no" }
    )
    .expect("string write cannot fail");
    writeln!(
        &mut out,
        "Passed: {}",
        if report.passed { "yes" } else { "no" }
    )
    .expect("string write cannot fail");
    writeln!(
        &mut out,
        "FunctionalCompleteness: {:.6}",
        report.baseline_case.functional_completeness
    )
    .expect("string write cannot fail");
    writeln!(
        &mut out,
        "NumericStability: {:.6}",
        report.baseline_case.numeric_stability
    )
    .expect("string write cannot fail");
    writeln!(
        &mut out,
        "BuildTimeMs: {:.6}",
        report.baseline_case.build_time_ms
    )
    .expect("string write cannot fail");
    writeln!(
        &mut out,
        "WorkflowCoverage: {:.6}",
        report.workflow_coverage_ratio
    )
    .expect("string write cannot fail");
    writeln!(
        &mut out,
        "PackageKindMatch: {:.6}",
        report.package_kind_match_ratio
    )
    .expect("string write cannot fail");
    writeln!(
        &mut out,
        "TemplateAssetReady: {}",
        if report.template_asset_ready { "yes" } else { "no" }
    )
    .expect("string write cannot fail");
    writeln!(
        &mut out,
        "FrozenAssetReady: {}",
        if report.frozen_asset_ready { "yes" } else { "no" }
    )
    .expect("string write cannot fail");
    writeln!(
        &mut out,
        "PublicSampleAlignment: {}",
        if report.public_sample_alignment {
            "yes"
        } else {
            "no"
        }
    )
    .expect("string write cannot fail");
    writeln!(&mut out, "FailingGates: {}", report.failing_gate_ids.len())
        .expect("string write cannot fail");

    for (index, gate_id) in report.failing_gate_ids.iter().enumerate() {
        writeln!(&mut out, "FailingGate[{index}]: {gate_id}")
            .expect("string write cannot fail");
    }

    out
}

pub fn hala_control_classic_write_acceptance_case_report_document<P: AsRef<Path>>(
    report: &HalaControlClassicAcceptanceCaseReport,
    output_path: P,
) -> io::Result<PathBuf> {
    hala_control_classic_write_text_document(
        &hala_control_classic_acceptance_case_report_format(report),
        output_path,
    )
}

pub fn hala_control_classic_acceptance_evaluation_format(
    evaluation: &HalaControlClassicAcceptanceEvaluation,
) -> String {
    let mut out = String::new();

    writeln!(
        &mut out,
        "PublicOnly: {}",
        if evaluation.public_only { "yes" } else { "no" }
    )
    .expect("string write cannot fail");
    writeln!(&mut out, "CaseReports: {}", evaluation.case_reports.len())
        .expect("string write cannot fail");
    writeln!(
        &mut out,
        "Passed: {}",
        if evaluation.passed { "yes" } else { "no" }
    )
    .expect("string write cannot fail");
    writeln!(
        &mut out,
        "MinFunctionalCompleteness: {:.6}",
        evaluation.minimum_functional_completeness
    )
    .expect("string write cannot fail");
    writeln!(
        &mut out,
        "MinNumericStability: {:.6}",
        evaluation.minimum_numeric_stability
    )
    .expect("string write cannot fail");
    writeln!(
        &mut out,
        "MaxBuildTimeMs: {:.6}",
        evaluation.maximum_build_time_ms
    )
    .expect("string write cannot fail");
    writeln!(
        &mut out,
        "WorkflowCoverage: {:.6}",
        evaluation.workflow_coverage_ratio
    )
    .expect("string write cannot fail");
    writeln!(
        &mut out,
        "PackageKindCoverage: {:.6}",
        evaluation.package_kind_coverage_ratio
    )
    .expect("string write cannot fail");
    writeln!(
        &mut out,
        "FrozenAssetReady: {:.6}",
        evaluation.frozen_asset_ready_ratio
    )
    .expect("string write cannot fail");
    writeln!(
        &mut out,
        "PublicCasePassRatio: {:.6}",
        evaluation.public_case_pass_ratio
    )
    .expect("string write cannot fail");
    writeln!(&mut out, "FailingGates: {}", evaluation.failing_gate_ids.len())
        .expect("string write cannot fail");

    for (index, gate_id) in evaluation.failing_gate_ids.iter().enumerate() {
        writeln!(&mut out, "FailingGate[{index}]: {gate_id}")
            .expect("string write cannot fail");
    }

    out
}

pub fn hala_control_classic_write_acceptance_evaluation_document<P: AsRef<Path>>(
    evaluation: &HalaControlClassicAcceptanceEvaluation,
    output_path: P,
) -> io::Result<PathBuf> {
    hala_control_classic_write_text_document(
        &hala_control_classic_acceptance_evaluation_format(evaluation),
        output_path,
    )
}

pub fn hala_control_classic_stage_deliverables() -> &'static [HalaControlClassicStageDeliverable] {
    &HALA_CONTROL_CLASSIC_STAGE_DELIVERABLES
}

pub fn hala_control_classic_stage_deliverable(
    deliverable_id: &str,
) -> Option<&'static HalaControlClassicStageDeliverable> {
    HALA_CONTROL_CLASSIC_STAGE_DELIVERABLES
        .iter()
        .find(|deliverable| deliverable.deliverable_id == deliverable_id)
}

pub fn hala_control_classic_asset_paths() -> &'static [&'static str] {
    &HALA_CONTROL_CLASSIC_ASSET_PATHS
}

pub fn hala_control_classic_formal_objects() -> &'static [HalaControlClassicFormalObject] {
    &HALA_CONTROL_CLASSIC_FORMAL_OBJECTS
}

pub fn hala_control_classic_formal_object(
    object_id: &str,
) -> Option<&'static HalaControlClassicFormalObject> {
    HALA_CONTROL_CLASSIC_FORMAL_OBJECTS
        .iter()
        .find(|object| object.object_id == object_id)
}

pub fn hala_control_classic_formal_asset_packs() -> &'static [HalaControlClassicFormalAssetPack] {
    &HALA_CONTROL_CLASSIC_FORMAL_ASSET_PACKS
}

pub fn hala_control_classic_formal_asset_pack(
    pack_id: &str,
) -> Option<&'static HalaControlClassicFormalAssetPack> {
    HALA_CONTROL_CLASSIC_FORMAL_ASSET_PACKS
        .iter()
        .find(|pack| pack.pack_id == pack_id)
}

pub fn hala_control_classic_capability_commitments(
) -> &'static [HalaControlClassicCapabilityCommitment] {
    &HALA_CONTROL_CLASSIC_CAPABILITY_COMMITMENTS
}

pub fn hala_control_classic_capability_commitment(
    capability_id: &str,
) -> Option<&'static HalaControlClassicCapabilityCommitment> {
    HALA_CONTROL_CLASSIC_CAPABILITY_COMMITMENTS
        .iter()
        .find(|commitment| commitment.capability_id == capability_id)
}

pub fn hala_control_classic_relationship_contracts(
) -> &'static [HalaControlClassicRelationshipContract] {
    &HALA_CONTROL_CLASSIC_RELATIONSHIP_CONTRACTS
}

pub fn hala_control_classic_relationship_contract(
    relationship_id: &str,
) -> Option<&'static HalaControlClassicRelationshipContract> {
    HALA_CONTROL_CLASSIC_RELATIONSHIP_CONTRACTS
        .iter()
        .find(|relationship| relationship.relationship_id == relationship_id)
}

pub fn hala_control_classic_delivery_checklist(
) -> &'static [HalaControlClassicDeliveryChecklistItem] {
    &HALA_CONTROL_CLASSIC_DELIVERY_CHECKLIST
}

pub fn hala_control_classic_delivery_checklist_item(
    delivery_id: &str,
) -> Option<&'static HalaControlClassicDeliveryChecklistItem> {
    HALA_CONTROL_CLASSIC_DELIVERY_CHECKLIST
        .iter()
        .find(|item| item.delivery_id == delivery_id)
}

pub fn hala_control_classic_user_role_profiles() -> &'static [HalaControlClassicUserRoleProfile] {
    &HALA_CONTROL_CLASSIC_USER_ROLE_PROFILES
}

pub fn hala_control_classic_user_role_profile(
    role_id: &str,
) -> Option<&'static HalaControlClassicUserRoleProfile> {
    HALA_CONTROL_CLASSIC_USER_ROLE_PROFILES
        .iter()
        .find(|profile| profile.role_id == role_id)
}

pub fn hala_control_classic_external_bridge_policy(
) -> &'static HalaControlClassicExternalBridgePolicy {
    &HALA_CONTROL_CLASSIC_EXTERNAL_BRIDGE_POLICY
}

pub fn hala_control_classic_external_bridges() -> &'static [HalaControlClassicExternalBridge] {
    &HALA_CONTROL_CLASSIC_EXTERNAL_BRIDGES
}

pub fn hala_control_classic_external_bridge(
    bridge_id: &str,
) -> Option<&'static HalaControlClassicExternalBridge> {
    HALA_CONTROL_CLASSIC_EXTERNAL_BRIDGES
        .iter()
        .find(|bridge| bridge.bridge_id == bridge_id)
}

pub fn hala_control_classic_promotion_rules() -> &'static [HalaControlClassicPromotionRule] {
    &HALA_CONTROL_CLASSIC_PROMOTION_RULES
}

pub fn hala_control_classic_promotion_rule(
    capability_id: &str,
) -> Option<&'static HalaControlClassicPromotionRule> {
    HALA_CONTROL_CLASSIC_PROMOTION_RULES
        .iter()
        .find(|rule| rule.capability_id == capability_id)
}

pub fn hala_control_classic_capability_promotion_statuses(
    target_stage: Option<&str>,
) -> Vec<HalaControlClassicCapabilityPromotionStatus> {
    let readiness = hala_control_classic_first_usable_readiness_report();

    HALA_CONTROL_CLASSIC_PROMOTION_RULES
        .iter()
        .filter(|rule| {
            target_stage
                .filter(|stage| !stage.is_empty())
                .map_or(true, |stage| rule.target_stage == stage)
        })
        .map(|rule| {
            let mut blocking_reasons = Vec::new();
            let mut blocking_bridge_ids = Vec::new();
            let status = if rule.target_stage == HALA_CONTROL_CLASSIC_FIRST_USABLE_TARGET_STAGE {
                if !readiness.foundation_ready {
                    blocking_reasons.push("foundation_freeze_gate");
                }
                if !readiness.acceptance_all_passed {
                    blocking_reasons.push("acceptance_evaluation");
                }
                if !readiness.blocking_bridge_ids.is_empty() {
                    blocking_reasons.push("blocking_bridges");
                    blocking_bridge_ids = readiness.blocking_bridge_ids.clone();
                }
                if blocking_reasons.is_empty() {
                    "ready_to_promote".to_string()
                } else {
                    "blocked".to_string()
                }
            } else {
                blocking_reasons.push("target_stage_deferred");
                format!("deferred_to_{}", rule.target_stage)
            };

            HalaControlClassicCapabilityPromotionStatus {
                capability_id: rule.capability_id,
                current_commitment: rule.current_commitment,
                target_commitment: rule.target_commitment,
                target_stage: rule.target_stage,
                condition: rule.condition,
                status,
                blocking_reasons,
                blocking_bridge_ids,
            }
        })
        .collect()
}

pub fn hala_control_classic_capability_promotion_status(
    capability_id: &str,
) -> Option<HalaControlClassicCapabilityPromotionStatus> {
    hala_control_classic_capability_promotion_statuses(None)
        .into_iter()
        .find(|status| status.capability_id == capability_id)
}

pub fn hala_control_classic_capability_promotion_status_format(
    status: &HalaControlClassicCapabilityPromotionStatus,
) -> String {
    let mut buffer = String::new();
    writeln!(&mut buffer, "CapabilityId: {}", status.capability_id)
        .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "CurrentCommitment: {}",
        status.current_commitment
    )
    .expect("string write cannot fail");
    writeln!(&mut buffer, "TargetCommitment: {}", status.target_commitment)
        .expect("string write cannot fail");
    writeln!(&mut buffer, "TargetStage: {}", status.target_stage)
        .expect("string write cannot fail");
    writeln!(&mut buffer, "Status: {}", status.status).expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "BlockingReasons: {}",
        status.blocking_reasons.len()
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "BlockingBridges: {}",
        status.blocking_bridge_ids.len()
    )
    .expect("string write cannot fail");
    writeln!(&mut buffer, "Condition: {}", status.condition)
        .expect("string write cannot fail");
    for (index, reason) in status.blocking_reasons.iter().enumerate() {
        writeln!(&mut buffer, "BlockingReason[{}]: {}", index, reason)
            .expect("string write cannot fail");
    }
    for (index, bridge_id) in status.blocking_bridge_ids.iter().enumerate() {
        writeln!(&mut buffer, "BlockingBridge[{}]: {}", index, bridge_id)
            .expect("string write cannot fail");
    }
    buffer
}

pub fn hala_control_classic_foundation_backflow_targets() -> &'static [&'static str] {
    &HALA_CONTROL_CLASSIC_FOUNDATION_BACKFLOW_TARGETS
}

pub fn hala_control_classic_reference_alignment() -> HalaControlClassicReferenceAlignment {
    HALA_CONTROL_CLASSIC_REFERENCE_ALIGNMENT
}

pub fn hala_control_classic_hardware_evaluation_lanes() -> &'static [&'static str] {
    &HALA_CONTROL_CLASSIC_HARDWARE_EVALUATION_LANES
}

pub fn hala_control_classic_workspace_entry_asset_path() -> &'static str {
    HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ASSET_PATH
}

fn hala_control_classic_workspace_entry_route_ready(
    route: &HalaControlClassicWorkspaceRouteContract,
) -> bool {
    route.public
        && !route.package_kinds.is_empty()
        && !route.project_space_family.is_empty()
        && !route.scheduler_lane.is_empty()
        && hala_control_classic_slice_contains(
            HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS.as_slice(),
            route.target,
        )
        && route.required_objects.iter().all(|object_id| {
            hala_control_classic_slice_contains(
                HALA_CONTROL_CLASSIC_FROZEN_OBJECTS.as_slice(),
                object_id,
            )
        })
        && HALA_CONTROL_CLASSIC_DIAGNOSTIC_ROUTES
            .iter()
            .any(|diagnostic_route| {
                diagnostic_route.route_id == route.route_id
                    && diagnostic_route.target == route.target
            })
        && HALA_CONTROL_CLASSIC_PUBLIC_SAMPLE_PACKAGES
            .iter()
            .all(|sample| {
                hala_control_classic_slice_contains(sample.integration_targets, route.target)
            })
}

pub fn hala_control_classic_foundation_workspace_entry(
) -> HalaControlClassicFoundationWorkspaceEntry {
    let acceptance_evaluation = hala_control_classic_acceptance_evaluation(false);
    let route_contracts = &HALA_CONTROL_CLASSIC_WORKSPACE_ROUTE_CONTRACTS;
    let routes_ready = route_contracts
        .iter()
        .all(hala_control_classic_workspace_entry_route_ready);
    let ready = acceptance_evaluation.passed && routes_ready && !route_contracts.is_empty();
    let acceptance_gate_ids = HALA_CONTROL_CLASSIC_ACCEPTANCE_GATES
        .iter()
        .map(|gate| gate.gate_id)
        .collect();
    let acceptance_case_ids = HALA_CONTROL_CLASSIC_PUBLIC_SAMPLE_PACKAGES
        .iter()
        .map(|sample| sample.sample_id)
        .collect();
    let mut supported_package_kinds: Vec<&'static str> = route_contracts
        .iter()
        .flat_map(|route| route.package_kinds.iter().copied())
        .collect();
    supported_package_kinds.sort_unstable();
    supported_package_kinds.dedup();

    HalaControlClassicFoundationWorkspaceEntry {
        entry_id: HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID,
        workspace_entry_id: HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID,
        asset_path: HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ASSET_PATH,
        foundation_packet_asset: HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_FILE_ASSET,
        diagnostic_contract_asset: HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_FILE_ASSET,
        acceptance_profile_asset: HALA_CONTROL_CLASSIC_DEFAULT_ACCEPTANCE_FILE_ASSET,
        performance_profile_asset: HALA_CONTROL_CLASSIC_PERFORMANCE_PROFILE_FILE_ASSET,
        integration_targets: &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS,
        route_contracts,
        public_sample_packages: &HALA_CONTROL_CLASSIC_PUBLIC_SAMPLE_PACKAGES,
        template_assets: &HALA_CONTROL_CLASSIC_TEMPLATE_ASSETS,
        acceptance_evaluation,
        acceptance_gate_ids,
        acceptance_case_ids,
        supported_package_kinds,
        ready,
        status: if ready { "ready" } else { "pending" },
    }
}

pub fn hala_control_classic_foundation_workspace_entry_format(
    entry: &HalaControlClassicFoundationWorkspaceEntry,
) -> String {
    let mut out = String::new();
    let _ = writeln!(&mut out, "WorkspaceEntry: {}", entry.workspace_entry_id);
    let _ = writeln!(&mut out, "AssetPath: {}", entry.asset_path);
    let _ = writeln!(
        &mut out,
        "FoundationPacketAsset: {}",
        entry.foundation_packet_asset
    );
    let _ = writeln!(
        &mut out,
        "DiagnosticContractAsset: {}",
        entry.diagnostic_contract_asset
    );
    let _ = writeln!(
        &mut out,
        "AcceptanceProfileAsset: {}",
        entry.acceptance_profile_asset
    );
    let _ = writeln!(
        &mut out,
        "PerformanceProfileAsset: {}",
        entry.performance_profile_asset
    );
    let _ = writeln!(&mut out, "Routes: {}", entry.route_contracts.len());
    let _ = writeln!(
        &mut out,
        "PublicSamples: {}",
        entry.public_sample_packages.len()
    );
    let _ = writeln!(&mut out, "Templates: {}", entry.template_assets.len());
    let _ = writeln!(
        &mut out,
        "AcceptancePassed: {}",
        if entry.acceptance_evaluation.passed {
            "yes"
        } else {
            "no"
        }
    );
    let _ = writeln!(
        &mut out,
        "Ready: {}",
        if entry.ready { "yes" } else { "no" }
    );
    let _ = writeln!(&mut out, "Status: {}", entry.status);
    out
}

fn hala_control_classic_write_text_document<P: AsRef<Path>>(
    rendered: &str,
    output_path: P,
) -> io::Result<PathBuf> {
    let output_path = output_path.as_ref();
    if let Some(parent) = output_path.parent() {
        fs::create_dir_all(parent)?;
    }
    fs::write(output_path, rendered)?;
    Ok(output_path.to_path_buf())
}

pub fn hala_control_classic_write_workspace_entry_document<P: AsRef<Path>>(
    entry: &HalaControlClassicFoundationWorkspaceEntry,
    output_path: P,
) -> io::Result<PathBuf> {
    hala_control_classic_write_text_document(
        &hala_control_classic_foundation_workspace_entry_format(entry),
        output_path,
    )
}

pub fn hala_control_classic_diagnostic_contract_id() -> &'static str {
    HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_ID
}

pub fn hala_control_classic_diagnostic_contract_version() -> &'static str {
    HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_VERSION
}

pub fn hala_control_classic_performance_profile_id() -> &'static str {
    HALA_CONTROL_CLASSIC_PERFORMANCE_PROFILE_ID
}

pub fn hala_control_classic_performance_measurement_policy() -> &'static str {
    HALA_CONTROL_CLASSIC_PERFORMANCE_MEASUREMENT_POLICY
}

pub fn hala_control_classic_foundation_manifest() -> HalaControlClassicFoundationManifest {
    HalaControlClassicFoundationManifest {
        packet_id: HALA_CONTROL_CLASSIC_FOUNDATION_PACKET,
        stage: "foundation_freeze",
        version_semantics: "classic_control.foundation.v1",
        workspace_entry_id: HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID,
        workspace_entry_asset_path: HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ASSET_PATH,
        asset_paths: &HALA_CONTROL_CLASSIC_ASSET_PATHS,
        frozen_objects: &HALA_CONTROL_CLASSIC_FROZEN_OBJECTS,
        public_capabilities: &HALA_CONTROL_CLASSIC_PUBLIC_CAPABILITIES,
        internal_validation_capabilities: &HALA_CONTROL_CLASSIC_INTERNAL_VALIDATION_CAPABILITIES,
        formal_objects: &HALA_CONTROL_CLASSIC_FORMAL_OBJECTS,
        formal_asset_packs: &HALA_CONTROL_CLASSIC_FORMAL_ASSET_PACKS,
        workflow_contracts: &HALA_CONTROL_CLASSIC_WORKFLOW_CONTRACTS,
        acceptance_gates: &HALA_CONTROL_CLASSIC_ACCEPTANCE_GATES,
        acceptance_cases: &HALA_CONTROL_CLASSIC_ACCEPTANCE_CASES,
        template_assets: &HALA_CONTROL_CLASSIC_TEMPLATE_ASSETS,
        public_sample_packages: &HALA_CONTROL_CLASSIC_PUBLIC_SAMPLE_PACKAGES,
        performance_baseline_cases: &HALA_CONTROL_CLASSIC_PERFORMANCE_BASELINE_CASES,
        stage_deliverables: &HALA_CONTROL_CLASSIC_STAGE_DELIVERABLES,
        capability_commitments: &HALA_CONTROL_CLASSIC_CAPABILITY_COMMITMENTS,
        relationship_contracts: &HALA_CONTROL_CLASSIC_RELATIONSHIP_CONTRACTS,
        delivery_checklist: &HALA_CONTROL_CLASSIC_DELIVERY_CHECKLIST,
        user_role_profiles: &HALA_CONTROL_CLASSIC_USER_ROLE_PROFILES,
        external_bridge_policy: &HALA_CONTROL_CLASSIC_EXTERNAL_BRIDGE_POLICY,
        external_bridges: &HALA_CONTROL_CLASSIC_EXTERNAL_BRIDGES,
        promotion_rules: &HALA_CONTROL_CLASSIC_PROMOTION_RULES,
        shared_foundation_reuse_points: &HALA_CONTROL_CLASSIC_SHARED_FOUNDATION_REUSE_POINTS,
        foundation_backflow_targets: &HALA_CONTROL_CLASSIC_FOUNDATION_BACKFLOW_TARGETS,
        reference_profiles: &HALA_CONTROL_CLASSIC_REFERENCE_PROFILES,
        reference_alignment: HALA_CONTROL_CLASSIC_REFERENCE_ALIGNMENT,
        integration_targets: &HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS,
        hardware_evaluation_lanes: &HALA_CONTROL_CLASSIC_HARDWARE_EVALUATION_LANES,
        workspace_route_contracts: &HALA_CONTROL_CLASSIC_WORKSPACE_ROUTE_CONTRACTS,
        diagnostic_contract: &HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT,
        foundation_ready: hala_control_classic_foundation_ready(),
    }
}

pub fn hala_control_classic_foundation_manifest_format(
    manifest: &HalaControlClassicFoundationManifest,
) -> String {
    let public_acceptance_gate_count = manifest
        .acceptance_gates
        .iter()
        .filter(|gate| gate.public_gate)
        .count();
    let public_acceptance_case_count = manifest
        .acceptance_cases
        .iter()
        .filter(|case| case.public_case)
        .count();
    let mut buffer = String::new();

    writeln!(&mut buffer, "FoundationPacket: {}", manifest.packet_id)
        .expect("string write cannot fail");
    writeln!(&mut buffer, "Stage: {}", manifest.stage).expect("string write cannot fail");
    writeln!(&mut buffer, "Version: {}", manifest.version_semantics)
        .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "WorkspaceEntry: {}",
        manifest.workspace_entry_id
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "WorkspaceAsset: {}",
        manifest.workspace_entry_asset_path
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "Ready: {}",
        if manifest.foundation_ready {
            "yes"
        } else {
            "no"
        }
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "FrozenObjects: {}",
        manifest.frozen_objects.len()
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "PublicCapabilities: {}",
        manifest.public_capabilities.len()
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "InternalValidationCapabilities: {}",
        manifest.internal_validation_capabilities.len()
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "FormalObjects: {}",
        manifest.formal_objects.len()
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "FormalAssetPacks: {}",
        manifest.formal_asset_packs.len()
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "Routes: {}",
        manifest.workspace_route_contracts.len()
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "ReferenceProfiles: {}",
        manifest.reference_profiles.len()
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "BackflowTargets: {}",
        manifest.foundation_backflow_targets.len()
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "WorkflowContracts: {}",
        manifest.workflow_contracts.len()
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "AcceptanceGates: {} (public={})",
        manifest.acceptance_gates.len(),
        public_acceptance_gate_count
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "AcceptanceCases: {} (public={})",
        manifest.acceptance_cases.len(),
        public_acceptance_case_count
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "ReusePoints: {}",
        manifest.shared_foundation_reuse_points.len()
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "TemplateAssets: {}",
        manifest.template_assets.len()
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "PublicSamples: {}",
        manifest.public_sample_packages.len()
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "PerformanceBaselines: {}",
        manifest.performance_baseline_cases.len()
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "StageDeliverables: {}",
        manifest.stage_deliverables.len()
    )
    .expect("string write cannot fail");
    writeln!(&mut buffer, "FrozenAssets: {}", manifest.asset_paths.len())
        .expect("string write cannot fail");

    buffer
}

pub fn hala_control_classic_write_foundation_manifest_document<P: AsRef<Path>>(
    manifest: &HalaControlClassicFoundationManifest,
    output_path: P,
) -> io::Result<PathBuf> {
    hala_control_classic_write_text_document(
        &hala_control_classic_foundation_manifest_format(manifest),
        output_path,
    )
}

pub fn hala_control_classic_foundation_packet() -> HalaControlClassicFoundationManifest {
    hala_control_classic_foundation_manifest()
}

fn hala_control_classic_slice_contains(items: &[&str], value: &str) -> bool {
    items.iter().any(|item| *item == value)
}

pub fn hala_control_classic_foundation_ready() -> bool {
    let workflow_ids_present = |workflow_ids: &[&str]| {
        workflow_ids
            .iter()
            .all(|workflow_id| hala_control_classic_workflow_contract(workflow_id).is_some())
    };
    let known_asset_path = |path: &str| {
        hala_control_classic_frozen_asset_descriptor(path).is_some()
            || HALA_CONTROL_CLASSIC_FORMAL_ASSET_PACKS
                .iter()
                .any(|pack| pack.asset_path == path)
            || HALA_CONTROL_CLASSIC_FORMAL_OBJECTS
                .iter()
                .any(|object| object.asset_path == path)
    };
    let route_contracts_ready =
        HALA_CONTROL_CLASSIC_WORKSPACE_ROUTE_CONTRACTS
            .iter()
            .all(|route| {
                route.public
                    && route.commitment == "public_freeze"
                    && route.package_kinds == HALA_CONTROL_CLASSIC_ROUTE_PACKAGE_KINDS.as_slice()
                    && route.required_objects == HALA_CONTROL_CLASSIC_FROZEN_OBJECTS.as_slice()
                    && hala_control_classic_slice_contains(
                        HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS.as_slice(),
                        route.target,
                    )
                    && HALA_CONTROL_CLASSIC_DIAGNOSTIC_ROUTES
                        .iter()
                        .any(|diagnostic_route| {
                            diagnostic_route.route_id == route.route_id
                                && diagnostic_route.target == route.target
                        })
            });
    let acceptance_catalog_ready = HALA_CONTROL_CLASSIC_ACCEPTANCE_CASES.iter().all(|case| {
        case.stage == "foundation_freeze"
            && case
                .gate_ids
                .iter()
                .all(|gate_id| hala_control_classic_acceptance_gate(gate_id).is_some())
            && case
                .workflow_lanes
                .iter()
                .all(|workflow_id| hala_control_classic_workflow_contract(workflow_id).is_some())
            && hala_control_classic_template_asset(case.template_id).is_some()
            && hala_control_classic_performance_baseline_case(case.case_id).is_some()
    });
    let public_samples_ready = HALA_CONTROL_CLASSIC_PUBLIC_SAMPLE_PACKAGES
        .iter()
        .all(|sample| {
            hala_control_classic_slice_contains(
                HALA_CONTROL_CLASSIC_ROUTE_PACKAGE_KINDS.as_slice(),
                sample.package_kind,
            ) && sample.required_objects == HALA_CONTROL_CLASSIC_FROZEN_OBJECTS.as_slice()
                && sample.integration_targets == HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS.as_slice()
                && hala_control_classic_template_asset(sample.template_id).is_some()
                && hala_control_classic_performance_baseline_case(sample.sample_id)
                    .is_some_and(|baseline| baseline.frequency_points >= 512)
        });
    let reuse_points_ready = HALA_CONTROL_CLASSIC_SHARED_FOUNDATION_REUSE_POINTS
        .iter()
        .all(|point| {
            point.commitment == "public_freeze"
                && point.workflow_lanes.iter().all(|workflow_id| {
                    hala_control_classic_workflow_contract(workflow_id).is_some()
                })
                && point.required_objects.iter().all(|object_id| {
                    hala_control_classic_slice_contains(
                        HALA_CONTROL_CLASSIC_FROZEN_OBJECTS.as_slice(),
                        object_id,
                    )
                })
                && hala_control_classic_slice_contains(
                    HALA_CONTROL_CLASSIC_FOUNDATION_BACKFLOW_TARGETS.as_slice(),
                    point.writeback_target,
                )
        });
    let stage_deliverables_ready =
        HALA_CONTROL_CLASSIC_STAGE_DELIVERABLES
            .iter()
            .all(|deliverable| {
                deliverable.stage == "foundation_freeze" && !deliverable.audience.is_empty()
            });
    let formal_objects_ready = HALA_CONTROL_CLASSIC_FORMAL_OBJECTS.iter().all(|object| {
        object.commitment == "public_freeze"
            && workflow_ids_present(object.required_by_workflows)
            && object.integration_targets.iter().all(|target| {
                hala_control_classic_slice_contains(
                    HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS.as_slice(),
                    target,
                )
            })
    });
    let formal_asset_packs_ready = HALA_CONTROL_CLASSIC_FORMAL_ASSET_PACKS.iter().all(|pack| {
        pack.commitment == "public_freeze"
            && workflow_ids_present(pack.required_by_workflows)
            && pack.integration_targets.iter().all(|target| {
                hala_control_classic_slice_contains(
                    HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS.as_slice(),
                    target,
                )
            })
    });
    let capability_commitments_ready =
        HALA_CONTROL_CLASSIC_CAPABILITY_COMMITMENTS
            .iter()
            .all(|commitment| {
                !commitment.covered_capabilities.is_empty()
                    && workflow_ids_present(commitment.served_workflows)
                    && !commitment.evidence_assets.is_empty()
                    && !commitment.summary.is_empty()
                    && commitment.integration_targets.iter().all(|target| {
                        hala_control_classic_slice_contains(
                            HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS.as_slice(),
                            target,
                        )
                    })
            });
    let relationship_contracts_ready =
        HALA_CONTROL_CLASSIC_RELATIONSHIP_CONTRACTS
            .iter()
            .all(|relationship| {
                !relationship.summary.is_empty() && !relationship.evidence_assets.is_empty()
            });
    let delivery_checklist_ready = HALA_CONTROL_CLASSIC_DELIVERY_CHECKLIST.iter().all(|item| {
        item.ready
            && item.asset_paths.iter().all(|path| known_asset_path(path))
            && item
                .acceptance_gates
                .iter()
                .all(|gate_id| hala_control_classic_acceptance_gate(gate_id).is_some())
    });
    let user_role_profiles_ready = HALA_CONTROL_CLASSIC_USER_ROLE_PROFILES
        .iter()
        .all(|profile| {
            workflow_ids_present(profile.served_workflows)
                && !profile.required_capabilities.is_empty()
                && !profile.evidence_assets.is_empty()
                && !profile.summary.is_empty()
        });
    let external_bridge_policy_ready = !HALA_CONTROL_CLASSIC_EXTERNAL_BRIDGE_POLICY
        .temporary_bridge_scope
        .is_empty()
        && !HALA_CONTROL_CLASSIC_EXTERNAL_BRIDGE_POLICY
            .replacement_plan
            .is_empty()
        && !HALA_CONTROL_CLASSIC_EXTERNAL_BRIDGE_POLICY
            .exit_condition
            .is_empty();
    let external_bridges_ready = HALA_CONTROL_CLASSIC_EXTERNAL_BRIDGES.iter().all(|bridge| {
        !bridge.scope.is_empty()
            && !bridge.replacement_plan.is_empty()
            && !bridge.exit_condition.is_empty()
    });
    let promotion_rules_ready = HALA_CONTROL_CLASSIC_PROMOTION_RULES.iter().all(|rule| {
        !rule.current_commitment.is_empty()
            && !rule.target_commitment.is_empty()
            && !rule.target_stage.is_empty()
            && !rule.condition.is_empty()
    });
    let asset_paths_ready = HALA_CONTROL_CLASSIC_ASSET_PATHS
        .iter()
        .all(|path| hala_control_classic_frozen_asset_descriptor(path).is_some());
    let hardware_lanes_ready = HALA_CONTROL_CLASSIC_HARDWARE_EVALUATION_LANES
        .iter()
        .all(|lane| {
            hala_control_classic_slice_contains(
                HALA_CONTROL_CLASSIC_INTERNAL_VALIDATION_CAPABILITIES.as_slice(),
                lane,
            )
        });

    !HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_JSON.is_empty()
        && !HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_JSON.is_empty()
        && !HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_JSON.is_empty()
        && !HALA_CONTROL_CLASSIC_PUBLIC_CAPABILITIES.is_empty()
        && !HALA_CONTROL_CLASSIC_INTERNAL_VALIDATION_CAPABILITIES.is_empty()
        && !HALA_CONTROL_CLASSIC_WORKSPACE_ROUTES.is_empty()
        && !HALA_CONTROL_CLASSIC_WORKSPACE_ROUTE_CONTRACTS.is_empty()
        && !HALA_CONTROL_CLASSIC_WORKFLOW_CONTRACTS.is_empty()
        && !HALA_CONTROL_CLASSIC_ACCEPTANCE_GATES.is_empty()
        && !HALA_CONTROL_CLASSIC_ACCEPTANCE_CASES.is_empty()
        && !HALA_CONTROL_CLASSIC_SHARED_FOUNDATION_REUSE_POINTS.is_empty()
        && !HALA_CONTROL_CLASSIC_TEMPLATE_ASSETS.is_empty()
        && !HALA_CONTROL_CLASSIC_PUBLIC_SAMPLE_PACKAGES.is_empty()
        && !HALA_CONTROL_CLASSIC_PERFORMANCE_BASELINE_CASES.is_empty()
        && !HALA_CONTROL_CLASSIC_STAGE_DELIVERABLES.is_empty()
        && !HALA_CONTROL_CLASSIC_FORMAL_OBJECTS.is_empty()
        && !HALA_CONTROL_CLASSIC_FORMAL_ASSET_PACKS.is_empty()
        && !HALA_CONTROL_CLASSIC_CAPABILITY_COMMITMENTS.is_empty()
        && !HALA_CONTROL_CLASSIC_RELATIONSHIP_CONTRACTS.is_empty()
        && !HALA_CONTROL_CLASSIC_DELIVERY_CHECKLIST.is_empty()
        && !HALA_CONTROL_CLASSIC_USER_ROLE_PROFILES.is_empty()
        && !HALA_CONTROL_CLASSIC_EXTERNAL_BRIDGES.is_empty()
        && !HALA_CONTROL_CLASSIC_PROMOTION_RULES.is_empty()
        && HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT.workspace_entry_id
            == HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID
        && HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ASSET_PATH
            == "rsrc/hala-control/workspace-entry/classic_control_workspace_entry.json"
        && HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT.whole_machine_entry_targets
            == HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS.as_slice()
        && hala_control_classic_foundation_asset_text("foundation_packet")
            .is_some_and(|text| text.contains(HALA_CONTROL_CLASSIC_FOUNDATION_PACKET))
        && hala_control_classic_foundation_asset_text("workspace_entry")
            .is_some_and(|text| text.contains(HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID))
        && route_contracts_ready
        && acceptance_catalog_ready
        && public_samples_ready
        && reuse_points_ready
        && stage_deliverables_ready
        && formal_objects_ready
        && formal_asset_packs_ready
        && capability_commitments_ready
        && relationship_contracts_ready
        && delivery_checklist_ready
        && user_role_profiles_ready
        && external_bridge_policy_ready
        && external_bridges_ready
        && promotion_rules_ready
        && asset_paths_ready
        && hardware_lanes_ready
}

fn hala_control_classic_diagnostic_contract_ready() -> bool {
    let contract = &HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT;
    contract.contract_id == HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_ID
        && contract.stage == "foundation_freeze"
        && contract.version == HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_VERSION
        && contract.workspace_entry_id == HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID
        && contract.whole_machine_entry_targets == HALA_CONTROL_CLASSIC_INTEGRATION_TARGETS
        && !contract.shared_foundation_tags.is_empty()
        && contract.formal_object_tag_sets.len() == HALA_CONTROL_CLASSIC_FROZEN_OBJECTS.len()
        && contract.workspace_entry_routes.len() == HALA_CONTROL_CLASSIC_WORKSPACE_ROUTE_CONTRACTS.len()
        && HALA_CONTROL_CLASSIC_WORKSPACE_ROUTE_CONTRACTS
            .iter()
            .all(|route| {
                contract.workspace_entry_routes.iter().any(|diagnostic_route| {
                    diagnostic_route.route_id == route.route_id
                        && diagnostic_route.target == route.target
                })
            })
}

fn hala_control_classic_foundation_freeze_gate_check(
    check_id: &'static str,
    passed: bool,
) -> HalaControlClassicFoundationFreezeGateCheck {
    HalaControlClassicFoundationFreezeGateCheck { check_id, passed }
}

pub fn hala_control_classic_foundation_freeze_gate_report(
) -> HalaControlClassicFoundationFreezeGateReport {
    let acceptance = hala_control_classic_acceptance_evaluation(false);
    let workspace_entry = hala_control_classic_foundation_workspace_entry();
    let asset_sync_report = hala_control_classic_verify_foundation_assets();
    let workspace_routes_ready = !HALA_CONTROL_CLASSIC_WORKSPACE_ROUTE_CONTRACTS.is_empty()
        && HALA_CONTROL_CLASSIC_WORKSPACE_ROUTE_CONTRACTS
            .iter()
            .all(hala_control_classic_workspace_entry_route_ready);
    let diagnostic_contract_ready = hala_control_classic_diagnostic_contract_ready();
    let asset_sync_ready = asset_sync_report.in_sync
        && asset_sync_report.checked_assets == HALA_CONTROL_CLASSIC_FROZEN_ASSET_DESCRIPTORS.len();

    let checks = vec![
        hala_control_classic_foundation_freeze_gate_check(
            "acceptance_evaluation",
            acceptance.passed,
        ),
        hala_control_classic_foundation_freeze_gate_check(
            "foundation_static_metadata",
            hala_control_classic_foundation_ready(),
        ),
        hala_control_classic_foundation_freeze_gate_check(
            "workspace_entry",
            workspace_entry.ready,
        ),
        hala_control_classic_foundation_freeze_gate_check(
            "workspace_routes",
            workspace_routes_ready,
        ),
        hala_control_classic_foundation_freeze_gate_check(
            "diagnostic_contract",
            diagnostic_contract_ready,
        ),
        hala_control_classic_foundation_freeze_gate_check("frozen_assets", asset_sync_ready),
    ];
    let failed_check_ids: Vec<&'static str> = checks
        .iter()
        .filter_map(|check| (!check.passed).then_some(check.check_id))
        .collect();
    let ready = failed_check_ids.is_empty();
    let mut diagnostics = asset_sync_report.diagnostics.clone();
    diagnostics.extend(checks.iter().map(|check| HalaControlClassicAssetSyncDiagnostic {
        code: "HALA_CONTROL_FOUNDATION_FREEZE_GATE_CHECK",
        severity: if check.passed {
            HalaControlClassicAssetSyncSeverity::Info
        } else {
            HalaControlClassicAssetSyncSeverity::Warning
        },
        message: if check.passed {
            "classic-control foundation freeze gate check passed"
        } else {
            "classic-control foundation freeze gate check failed"
        },
    }));
    diagnostics.push(HalaControlClassicAssetSyncDiagnostic {
        code: if ready {
            "HALA_CONTROL_FOUNDATION_FREEZE_GATE_READY"
        } else {
            "HALA_CONTROL_FOUNDATION_FREEZE_GATE_BLOCKED"
        },
        severity: if ready {
            HalaControlClassicAssetSyncSeverity::Info
        } else {
            HalaControlClassicAssetSyncSeverity::Warning
        },
        message: if ready {
            "classic-control foundation freeze gate is fully satisfied"
        } else {
            "classic-control foundation freeze gate is blocked by one or more checks"
        },
    });

    HalaControlClassicFoundationFreezeGateReport {
        packet_id: HALA_CONTROL_CLASSIC_FOUNDATION_PACKET,
        stage: "foundation_freeze",
        status: if ready { "ready" } else { "blocked" },
        ready,
        checks,
        failed_check_ids,
        workflow_coverage_ratio: acceptance.workflow_coverage_ratio,
        package_kind_coverage_ratio: acceptance.package_kind_coverage_ratio,
        frozen_asset_ready_ratio: if asset_sync_ready { 1.0 } else { 0.0 },
        diagnostic_contract_ratio: if diagnostic_contract_ready { 1.0 } else { 0.0 },
        public_case_pass_ratio: acceptance.public_case_pass_ratio,
        route_contract_ready_ratio: if workspace_routes_ready { 1.0 } else { 0.0 },
        checked_asset_count: asset_sync_report.checked_assets,
        route_contract_count: HALA_CONTROL_CLASSIC_WORKSPACE_ROUTE_CONTRACTS.len(),
        diagnostics,
    }
}

pub fn hala_control_classic_foundation_freeze_ready() -> bool {
    hala_control_classic_foundation_freeze_gate_report().ready
}

pub fn hala_control_classic_first_usable_readiness_report(
) -> HalaControlClassicFirstUsableReadinessReport {
    const REQUIRED_DELIVERY_CATEGORIES: [&str; 7] = [
        "function",
        "performance",
        "diagnostics",
        "documentation",
        "templates",
        "public_samples",
        "integration",
    ];

    let acceptance = hala_control_classic_acceptance_evaluation(false);
    let manifest = hala_control_classic_foundation_manifest();

    let mut pending_promotion_capability_ids = Vec::new();
    for rule in HALA_CONTROL_CLASSIC_PROMOTION_RULES.iter() {
        if !rule.capability_id.is_empty()
            && rule.target_commitment == "mainline_ready"
            && rule.target_stage == HALA_CONTROL_CLASSIC_FIRST_USABLE_TARGET_STAGE
            && !pending_promotion_capability_ids.contains(&rule.capability_id)
        {
            pending_promotion_capability_ids.push(rule.capability_id);
        }
    }

    let mut blocking_bridge_ids = Vec::new();
    for bridge in HALA_CONTROL_CLASSIC_EXTERNAL_BRIDGES.iter() {
        if !bridge.bridge_id.is_empty()
            && bridge
                .replacement_plan
                .contains(HALA_CONTROL_CLASSIC_FIRST_USABLE_TARGET_STAGE)
            && !blocking_bridge_ids.contains(&bridge.bridge_id)
        {
            blocking_bridge_ids.push(bridge.bridge_id);
        }
    }

    let mut missing_delivery_categories = Vec::new();
    for category in REQUIRED_DELIVERY_CATEGORIES {
        if !HALA_CONTROL_CLASSIC_DELIVERY_CHECKLIST
            .iter()
            .any(|item| item.ready && item.category == category)
        {
            missing_delivery_categories.push(category);
        }
    }

    let mut blocking_reasons = Vec::new();
    if !manifest.foundation_ready {
        blocking_reasons.push("foundation_freeze_gate");
    }
    if !acceptance.passed {
        blocking_reasons.push("acceptance_evaluation");
    }
    if pending_promotion_capability_ids.is_empty() {
        blocking_reasons.push("promotion_candidates");
    }
    if !missing_delivery_categories.is_empty() {
        blocking_reasons.push("delivery_checklist");
    }
    if !blocking_bridge_ids.is_empty() {
        blocking_reasons.push("blocking_bridges");
    }

    HalaControlClassicFirstUsableReadinessReport {
        packet_id: manifest.packet_id,
        current_stage: manifest.stage,
        target_stage: HALA_CONTROL_CLASSIC_FIRST_USABLE_TARGET_STAGE,
        target_stage_focus: HALA_CONTROL_CLASSIC_FIRST_USABLE_TARGET_STAGE_FOCUS,
        status: if blocking_reasons.is_empty() {
            "ready"
        } else {
            "blocked"
        },
        foundation_ready: manifest.foundation_ready,
        acceptance_all_passed: acceptance.passed,
        workflow_coverage_ratio: acceptance.workflow_coverage_ratio,
        package_kind_coverage_ratio: acceptance.package_kind_coverage_ratio,
        frozen_asset_ready_ratio: acceptance.frozen_asset_ready_ratio,
        public_case_pass_ratio: acceptance.public_case_pass_ratio,
        public_capability_count: manifest.public_capabilities.len(),
        internal_validation_capability_count: manifest.internal_validation_capabilities.len(),
        deliverable_count: manifest.stage_deliverables.len(),
        external_bridge_count: manifest.external_bridges.len(),
        integration_target_count: manifest.workspace_route_contracts.len(),
        reference_profile_count: manifest.reference_profiles.len(),
        pending_promotion_capability_ids,
        blocking_bridge_ids,
        missing_delivery_categories,
        blocking_reasons,
    }
}

pub fn hala_control_classic_first_usable_readiness_report_format(
    report: &HalaControlClassicFirstUsableReadinessReport,
) -> String {
    let mut buffer = String::new();
    writeln!(&mut buffer, "PacketId: {}", report.packet_id).expect("string write cannot fail");
    writeln!(&mut buffer, "CurrentStage: {}", report.current_stage)
        .expect("string write cannot fail");
    writeln!(&mut buffer, "TargetStage: {}", report.target_stage)
        .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "TargetStageFocus: {}",
        report.target_stage_focus
    )
    .expect("string write cannot fail");
    writeln!(&mut buffer, "Status: {}", report.status).expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "FoundationReady: {}",
        if report.foundation_ready { "yes" } else { "no" }
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "AcceptanceAllPassed: {}",
        if report.acceptance_all_passed {
            "yes"
        } else {
            "no"
        }
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "WorkflowCoverage: {:.6}",
        report.workflow_coverage_ratio
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "PackageKindCoverage: {:.6}",
        report.package_kind_coverage_ratio
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "FrozenAssetReady: {:.6}",
        report.frozen_asset_ready_ratio
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "PublicCasePassRatio: {:.6}",
        report.public_case_pass_ratio
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "PublicCapabilities: {}",
        report.public_capability_count
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "InternalValidationCapabilities: {}",
        report.internal_validation_capability_count
    )
    .expect("string write cannot fail");
    writeln!(&mut buffer, "Deliverables: {}", report.deliverable_count)
        .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "ExternalBridges: {}",
        report.external_bridge_count
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "IntegrationTargets: {}",
        report.integration_target_count
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "ReferenceProfiles: {}",
        report.reference_profile_count
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "PendingPromotions: {}",
        report.pending_promotion_capability_ids.len()
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "BlockingBridges: {}",
        report.blocking_bridge_ids.len()
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "MissingDeliveryCategories: {}",
        report.missing_delivery_categories.len()
    )
    .expect("string write cannot fail");
    writeln!(
        &mut buffer,
        "BlockingReasons: {}",
        report.blocking_reasons.len()
    )
    .expect("string write cannot fail");

    for (index, capability_id) in report.pending_promotion_capability_ids.iter().enumerate() {
        writeln!(&mut buffer, "PendingPromotion[{index}]: {capability_id}")
            .expect("string write cannot fail");
    }
    for (index, bridge_id) in report.blocking_bridge_ids.iter().enumerate() {
        writeln!(&mut buffer, "BlockingBridge[{index}]: {bridge_id}")
            .expect("string write cannot fail");
    }
    for (index, category) in report.missing_delivery_categories.iter().enumerate() {
        writeln!(&mut buffer, "MissingDeliveryCategory[{index}]: {category}")
            .expect("string write cannot fail");
    }
    for (index, reason) in report.blocking_reasons.iter().enumerate() {
        writeln!(&mut buffer, "BlockingReason[{index}]: {reason}")
            .expect("string write cannot fail");
    }

    buffer
}

pub fn hala_control_classic_write_first_usable_readiness_report_document<P: AsRef<Path>>(
    report: &HalaControlClassicFirstUsableReadinessReport,
    output_path: P,
) -> io::Result<PathBuf> {
    hala_control_classic_write_text_document(
        &hala_control_classic_first_usable_readiness_report_format(report),
        output_path,
    )
}

// ── Polynomial helpers ──

fn poly_mul(a: &[f64], b: &[f64]) -> Vec<f64> {
    if a.is_empty() || b.is_empty() {
        return Vec::new();
    }
    let mut r = vec![0.0; a.len() + b.len() - 1];
    for (i, &ai) in a.iter().enumerate() {
        for (j, &bj) in b.iter().enumerate() {
            r[i + j] += ai * bj;
        }
    }
    r
}

fn poly_add(a: &[f64], b: &[f64]) -> Vec<f64> {
    let n = a.len().max(b.len());
    let mut r = vec![0.0; n];
    for (i, &v) in a.iter().enumerate() {
        r[i] += v;
    }
    for (i, &v) in b.iter().enumerate() {
        r[i] += v;
    }
    r
}

fn poly_eval_complex(coeffs: &[f64], s_re: f64, s_im: f64) -> (f64, f64) {
    // coeffs[0]*s^(n-1) + ... + coeffs[n-1] (highest power first)
    let mut re = 0.0;
    let mut im = 0.0;
    for &c in coeffs {
        let new_re = re * s_re - im * s_im + c;
        let new_im = re * s_im + im * s_re;
        re = new_re;
        im = new_im;
    }
    (re, im)
}

// ── Transfer function ──

#[derive(Clone, Debug)]
pub struct TransferFunction {
    pub num: Vec<f64>,
    pub den: Vec<f64>,
}

impl TransferFunction {
    pub fn new(num: Vec<f64>, den: Vec<f64>) -> Self {
        TransferFunction { num, den }
    }

    pub fn eval_at(&self, s_re: f64, s_im: f64) -> (f64, f64) {
        let (nr, ni) = poly_eval_complex(&self.num, s_re, s_im);
        let (dr, di) = poly_eval_complex(&self.den, s_re, s_im);
        let denom = dr * dr + di * di;
        if denom < 1e-30 {
            return (f64::INFINITY, 0.0);
        }
        ((nr * dr + ni * di) / denom, (ni * dr - nr * di) / denom)
    }

    pub fn dc_gain(&self) -> f64 {
        let n = *self.num.last().unwrap_or(&0.0);
        let d = *self.den.last().unwrap_or(&1.0);
        if d.abs() < 1e-15 {
            f64::INFINITY
        } else {
            n / d
        }
    }

    pub fn series(&self, other: &TransferFunction) -> TransferFunction {
        TransferFunction {
            num: poly_mul(&self.num, &other.num),
            den: poly_mul(&self.den, &other.den),
        }
    }

    pub fn parallel(&self, other: &TransferFunction) -> TransferFunction {
        let num = poly_add(
            &poly_mul(&self.num, &other.den),
            &poly_mul(&other.num, &self.den),
        );
        let den = poly_mul(&self.den, &other.den);
        TransferFunction { num, den }
    }

    pub fn feedback(&self, sensor: &TransferFunction) -> TransferFunction {
        let num = poly_mul(&self.num, &sensor.den);
        let den = poly_add(
            &poly_mul(&self.den, &sensor.den),
            &poly_mul(&self.num, &sensor.num),
        );
        TransferFunction { num, den }
    }
}

// ── PID controller ──

pub struct PIDController {
    pub kp: f64,
    pub ki: f64,
    pub kd: f64,
    integral: f64,
    prev_error: f64,
    pub output_min: f64,
    pub output_max: f64,
}

impl PIDController {
    pub fn new(kp: f64, ki: f64, kd: f64) -> Self {
        PIDController {
            kp,
            ki,
            kd,
            integral: 0.0,
            prev_error: 0.0,
            output_min: f64::NEG_INFINITY,
            output_max: f64::INFINITY,
        }
    }
    pub fn update(&mut self, setpoint: f64, measurement: f64, dt: f64) -> f64 {
        let error = setpoint - measurement;
        self.integral += error * dt;
        let derivative = if dt > 0.0 {
            (error - self.prev_error) / dt
        } else {
            0.0
        };
        self.prev_error = error;
        let output = self.kp * error + self.ki * self.integral + self.kd * derivative;
        output.max(self.output_min).min(self.output_max)
    }
    pub fn reset(&mut self) {
        self.integral = 0.0;
        self.prev_error = 0.0;
    }
    pub fn ziegler_nichols(ku: f64, tu: f64) -> Self {
        PIDController::new(0.6 * ku, 1.2 * ku / tu, 0.075 * ku * tu)
    }
}

// ── State space ──

#[derive(Clone, Debug)]
pub struct StateSpace {
    pub a: Vec<Vec<f64>>,
    pub b: Vec<Vec<f64>>,
    pub c: Vec<Vec<f64>>,
    pub d: Vec<Vec<f64>>,
}

impl StateSpace {
    pub fn new(a: Vec<Vec<f64>>, b: Vec<Vec<f64>>, c: Vec<Vec<f64>>, d: Vec<Vec<f64>>) -> Self {
        StateSpace { a, b, c, d }
    }

    pub fn step_response(&self, t_final: f64, dt: f64) -> (Vec<f64>, Vec<Vec<f64>>) {
        let n = self.a.len();
        let m = self.b[0].len();
        let p = self.c.len();
        let mut x = vec![0.0; n];
        let u = vec![1.0; m]; // step input
        let mut times = Vec::new();
        let mut outputs = Vec::new();
        let mut t = 0.0;
        while t <= t_final {
            // y = Cx + Du
            let y: Vec<f64> = (0..p)
                .map(|i| {
                    (0..n).map(|j| self.c[i][j] * x[j]).sum::<f64>()
                        + (0..m).map(|j| self.d[i][j] * u[j]).sum::<f64>()
                })
                .collect();
            times.push(t);
            outputs.push(y);
            // dx = Ax + Bu
            let dx: Vec<f64> = (0..n)
                .map(|i| {
                    (0..n).map(|j| self.a[i][j] * x[j]).sum::<f64>()
                        + (0..m).map(|j| self.b[i][j] * u[j]).sum::<f64>()
                })
                .collect();
            for i in 0..n {
                x[i] += dx[i] * dt;
            }
            t += dt;
        }
        (times, outputs)
    }

    pub fn lsim(&self, u_seq: &[Vec<f64>], t: &[f64], x0: &[f64]) -> Vec<Vec<f64>> {
        let n = self.a.len();
        let p = self.c.len();
        let m = self.b[0].len();
        let mut x = x0.to_vec();
        let mut outputs = Vec::new();
        for (idx, ti) in t.iter().enumerate() {
            let u = &u_seq[idx.min(u_seq.len() - 1)];
            let y: Vec<f64> = (0..p)
                .map(|i| {
                    (0..n).map(|j| self.c[i][j] * x[j]).sum::<f64>()
                        + (0..m).map(|j| self.d[i][j] * u[j]).sum::<f64>()
                })
                .collect();
            outputs.push(y);
            let dt = if idx + 1 < t.len() {
                t[idx + 1] - ti
            } else {
                0.0
            };
            let dx: Vec<f64> = (0..n)
                .map(|i| {
                    (0..n).map(|j| self.a[i][j] * x[j]).sum::<f64>()
                        + (0..m).map(|j| self.b[i][j] * u[j]).sum::<f64>()
                })
                .collect();
            for i in 0..n {
                x[i] += dx[i] * dt;
            }
        }
        outputs
    }
}

// ── Frequency analysis ──

pub fn bode(
    tf: &TransferFunction,
    w_start: f64,
    w_end: f64,
    n_points: usize,
) -> (Vec<f64>, Vec<f64>, Vec<f64>) {
    let log_s = w_start.ln();
    let log_e = w_end.ln();
    let mut freqs = Vec::with_capacity(n_points);
    let mut mag_db = Vec::with_capacity(n_points);
    let mut phase_deg = Vec::with_capacity(n_points);
    for i in 0..n_points {
        let w = (log_s + (log_e - log_s) * i as f64 / (n_points - 1) as f64).exp();
        freqs.push(w);
        let (hr, hi) = tf.eval_at(0.0, w);
        let mag = (hr * hr + hi * hi).sqrt();
        mag_db.push(20.0 * mag.log10());
        phase_deg.push(hi.atan2(hr).to_degrees());
    }
    (freqs, mag_db, phase_deg)
}

pub fn nyquist(
    tf: &TransferFunction,
    w_start: f64,
    w_end: f64,
    n_points: usize,
) -> (Vec<f64>, Vec<f64>) {
    let log_s = w_start.ln();
    let log_e = w_end.ln();
    let mut re = Vec::with_capacity(n_points);
    let mut im = Vec::with_capacity(n_points);
    for i in 0..n_points {
        let w = (log_s + (log_e - log_s) * i as f64 / (n_points - 1) as f64).exp();
        let (hr, hi) = tf.eval_at(0.0, w);
        re.push(hr);
        im.push(hi);
    }
    (re, im)
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::fs;
    use std::time::{SystemTime, UNIX_EPOCH};

    fn hala_control_classic_indent_json_lines(text: &str) -> String {
        let mut out = String::with_capacity(text.len() + text.len() / 8);
        let mut at_line_start = true;

        for ch in text.chars() {
            if at_line_start {
                out.push(' ');
                out.push(' ');
                at_line_start = false;
            }
            out.push(ch);
            if ch == '\n' {
                at_line_start = true;
            }
        }

        if !out.ends_with('\n') {
            out.push('\n');
        }
        out
    }

    fn hala_control_classic_test_dir(label: &str) -> PathBuf {
        let unique = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .unwrap()
            .as_nanos();
        std::env::temp_dir().join(format!(
            "hala-control-{label}-{}-{}",
            std::process::id(),
            unique
        ))
    }

    #[test]
    fn test_pid() {
        let mut pid = PIDController::new(1.0, 0.1, 0.01);
        let out = pid.update(10.0, 0.0, 0.1);
        assert!(out > 0.0);
    }
    #[test]
    fn test_tf_dc_gain() {
        let tf = TransferFunction::new(vec![1.0], vec![1.0, 1.0]);
        assert!((tf.dc_gain() - 1.0).abs() < 1e-10);
    }

    #[test]
    fn test_classic_control_foundation_assets_are_embedded() {
        assert!(hala_control_classic_foundation_ready());
        assert_eq!(hala_control_classic_foundation_asset_names().len(), 11);
        assert_eq!(hala_control_classic_workspace_routes().len(), 3);
        assert!(
            hala_control_classic_foundation_asset_text("foundation_packet")
                .unwrap()
                .contains(HALA_CONTROL_CLASSIC_FOUNDATION_PACKET)
        );
        assert!(
            hala_control_classic_foundation_asset_text("workspace_entry")
                .unwrap()
                .contains(HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID)
        );
    }

    #[test]
    fn test_classic_control_frozen_asset_lookup_covers_ids_and_file_names() {
        let descriptor =
            hala_control_classic_frozen_asset_descriptor("classic_control_foundation_freeze.json")
                .unwrap();
        assert_eq!(descriptor.asset_id, "foundation_packet");
        assert_eq!(
            descriptor.file_asset,
            HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_FILE_ASSET
        );
        assert_eq!(
            hala_control_classic_frozen_asset_descriptors().len(),
            hala_control_classic_foundation_asset_names().len()
        );
        assert!(
            hala_control_classic_frozen_asset("classic_control_workspace_entry.json")
                .unwrap()
                .contains(HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID)
        );
        assert!(hala_control_classic_frozen_asset(
            HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_FILE_ASSET
        )
        .unwrap()
        .contains(HALA_CONTROL_CLASSIC_FOUNDATION_PACKET));
    }

    #[test]
    fn test_classic_control_governance_surface_is_queryable() {
        let formal_object = hala_control_classic_formal_object("explanation_report").unwrap();
        assert_eq!(
            hala_control_classic_formal_objects().len(),
            HALA_CONTROL_CLASSIC_FROZEN_OBJECTS.len()
        );
        assert_eq!(formal_object.display_name, "Explanation Report");
        assert_eq!(
            formal_object.asset_path,
            "control_identification_result_object_package/explanation_report"
        );

        let formal_pack =
            hala_control_classic_formal_asset_pack("tuning_closed_loop_cache_package").unwrap();
        assert_eq!(hala_control_classic_formal_asset_packs().len(), 3);
        assert_eq!(
            formal_pack.display_name,
            "Tuning and Closed Loop Cache Package"
        );
        assert_eq!(formal_pack.required_by_workflows.len(), 1);

        let commitment =
            hala_control_classic_capability_commitment("shared_foundation_writeback_contracts")
                .unwrap();
        assert_eq!(hala_control_classic_capability_commitments().len(), 8);
        assert_eq!(
            commitment.mainline_decision_stage,
            "cross_module_coordination"
        );
        assert_eq!(commitment.disposition, "public_commitment");
        assert_eq!(
            commitment.covered_capabilities[3],
            "classic_control_foundation_backflow_targets"
        );

        let relationship =
            hala_control_classic_relationship_contract("classic_control_to_unified_runtime")
                .unwrap();
        assert_eq!(hala_control_classic_relationship_contracts().len(), 9);
        assert_eq!(
            relationship.relationship_type,
            "shared_foundation_dependency"
        );
        assert_eq!(
            relationship.counterpart_id,
            "unified_runtime_and_error_model"
        );
        assert_eq!(relationship.evidence_assets.len(), 3);

        let delivery =
            hala_control_classic_delivery_checklist_item("foundation_documentation_delivery")
                .unwrap();
        assert_eq!(hala_control_classic_delivery_checklist().len(), 7);
        assert_eq!(delivery.category, "documentation");
        assert_eq!(delivery.asset_paths.len(), 1);
        assert!(delivery.ready);

        let role =
            hala_control_classic_user_role_profile("control_system_algorithm_engineer").unwrap();
        assert_eq!(hala_control_classic_user_role_profiles().len(), 2);
        assert_eq!(role.working_mode, "full_stack_formal_workflow");
        assert_eq!(role.required_capabilities.len(), 7);

        let bridge_policy = hala_control_classic_external_bridge_policy();
        assert!(bridge_policy
            .temporary_bridge_scope
            .contains("foundation_freeze"));
        assert!(bridge_policy
            .replacement_plan
            .contains("first_usable_capability"));
        assert!(bridge_policy
            .exit_condition
            .contains("legacy bridge scripts"));

        let bridge =
            hala_control_classic_external_bridge("matlab_workflow_reference_bridge").unwrap();
        assert_eq!(hala_control_classic_external_bridges().len(), 3);
        assert_eq!(bridge.commitment, "internal_validation");
        assert!(bridge.upstream.contains("MATLAB"));

        let promotion_rule =
            hala_control_classic_promotion_rule("cuda_identification_scan_lane").unwrap();
        assert_eq!(hala_control_classic_promotion_rules().len(), 5);
        assert_eq!(promotion_rule.target_stage, "performance_closure");
        assert!(promotion_rule.condition.contains("gpu identification"));

        let first_usable_statuses = hala_control_classic_capability_promotion_statuses(Some(
            HALA_CONTROL_CLASSIC_FIRST_USABLE_TARGET_STAGE,
        ));
        let all_statuses = hala_control_classic_capability_promotion_statuses(None);
        let result_status = first_usable_statuses
            .iter()
            .find(|status| {
                status.capability_id == "control_identification_result_object_package"
            })
            .unwrap();
        let tuning_status = first_usable_statuses
            .iter()
            .find(|status| status.capability_id == "tuning_closed_loop_cache_package")
            .unwrap();
        let hardware_status = hala_control_classic_capability_promotion_status(
            "cuda_identification_scan_lane",
        )
        .unwrap();
        let hardware_text =
            hala_control_classic_capability_promotion_status_format(&hardware_status);

        assert_eq!(first_usable_statuses.len(), 2);
        assert_eq!(all_statuses.len(), hala_control_classic_promotion_rules().len());
        assert!(!result_status.ready());
        assert_eq!(result_status.status, "blocked");
        assert_eq!(result_status.blocking_reasons, vec!["blocking_bridges"]);
        assert!(result_status
            .blocking_bridge_ids
            .contains(&"matlab_workflow_reference_bridge"));
        assert_eq!(tuning_status.target_commitment, "mainline_ready");
        assert!(tuning_status.condition.contains("closed-loop cache"));
        assert_eq!(hardware_status.status, "deferred_to_performance_closure");
        assert_eq!(
            hardware_status.blocking_reasons,
            vec!["target_stage_deferred"]
        );
        assert!(hardware_text.contains("CapabilityId: cuda_identification_scan_lane"));
        assert!(hardware_text.contains("Status: deferred_to_performance_closure"));
        assert!(hardware_text.contains("BlockingReason[0]: target_stage_deferred"));
    }

    #[test]
    fn test_classic_control_acceptance_reports_and_evaluation_are_queryable() {
        let public_report =
            hala_control_classic_acceptance_case_report("classic_control_teaching_case_v1")
                .unwrap();
        assert!(public_report.case.public_case);
        assert_eq!(public_report.baseline_case.package_id, "55b3731abcef3c3a");
        assert!(public_report.template_asset_ready);
        assert!(public_report.frozen_asset_ready);
        assert!(public_report.public_sample_alignment);
        assert!((public_report.workflow_coverage_ratio - 1.0).abs() <= 1e-12);
        assert!((public_report.package_kind_match_ratio - 1.0).abs() <= 1e-12);
        assert!(public_report.failing_gate_ids.is_empty());
        assert!(public_report.passed);

        let private_report =
            hala_control_classic_acceptance_case_report("classic_control_result_object_case_v1")
                .unwrap();
        assert!(private_report.case.public_case);
        assert_eq!(
            private_report.case.package_kind,
            "control_identification_result_object_package"
        );
        assert!(private_report.public_sample_alignment);
        assert!(private_report.passed);

        let all_reports = hala_control_classic_acceptance_case_reports(false);
        let public_reports = hala_control_classic_acceptance_case_reports(true);
        assert_eq!(all_reports.len(), 4);
        assert_eq!(public_reports.len(), 4);

        let evaluation = hala_control_classic_acceptance_evaluation(false);
        assert!(!evaluation.case_reports.is_empty());
        assert_eq!(evaluation.case_reports.len(), 4);
        assert!((evaluation.minimum_functional_completeness - 1.0).abs() <= 1e-12);
        assert!((evaluation.minimum_numeric_stability - 1.0).abs() <= 1e-12);
        assert!((evaluation.maximum_build_time_ms - 7.21489999887126).abs() <= 1e-12);
        assert!((evaluation.workflow_coverage_ratio - 1.0).abs() <= 1e-12);
        assert!((evaluation.package_kind_coverage_ratio - 1.0).abs() <= 1e-12);
        assert!((evaluation.frozen_asset_ready_ratio - 1.0).abs() <= 1e-12);
        assert!((evaluation.public_case_pass_ratio - 1.0).abs() <= 1e-12);
        assert!(evaluation.failing_gate_ids.is_empty());
        assert!(evaluation.passed);

        let public_only_evaluation = hala_control_classic_acceptance_evaluation(true);
        assert_eq!(public_only_evaluation.case_reports.len(), 4);
        assert!((public_only_evaluation.workflow_coverage_ratio - 1.0).abs() <= 1e-12);
        assert!((public_only_evaluation.package_kind_coverage_ratio - 1.0).abs() <= 1e-12);
        assert!((public_only_evaluation.public_case_pass_ratio - 1.0).abs() <= 1e-12);
        assert!(public_only_evaluation.failing_gate_ids.is_empty());
        assert!(public_only_evaluation.passed);
    }

    #[test]
    fn test_classic_control_foundation_manifest_is_consistent() {
        let manifest = hala_control_classic_foundation_manifest();
        let text = hala_control_classic_foundation_manifest_format(&manifest);
        let reference_alignment = hala_control_classic_reference_alignment();

        assert_eq!(manifest.packet_id, HALA_CONTROL_CLASSIC_FOUNDATION_PACKET);
        assert_eq!(manifest.stage, "foundation_freeze");
        assert_eq!(manifest.version_semantics, "classic_control.foundation.v1");
        assert_eq!(
            manifest.workspace_entry_id,
            HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID
        );
        assert_eq!(
            manifest.workspace_entry_asset_path,
            HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ASSET_PATH
        );
        assert_eq!(
            manifest.asset_paths.len(),
            hala_control_classic_asset_paths().len()
        );
        assert_eq!(
            manifest.formal_objects.len(),
            hala_control_classic_formal_objects().len()
        );
        assert_eq!(
            manifest.formal_asset_packs.len(),
            hala_control_classic_formal_asset_packs().len()
        );
        assert_eq!(
            manifest.capability_commitments.len(),
            hala_control_classic_capability_commitments().len()
        );
        assert_eq!(
            manifest.relationship_contracts.len(),
            hala_control_classic_relationship_contracts().len()
        );
        assert_eq!(
            manifest.delivery_checklist.len(),
            hala_control_classic_delivery_checklist().len()
        );
        assert_eq!(
            manifest.user_role_profiles.len(),
            hala_control_classic_user_role_profiles().len()
        );
        assert_eq!(
            manifest.external_bridges.len(),
            hala_control_classic_external_bridges().len()
        );
        assert_eq!(
            manifest.promotion_rules.len(),
            hala_control_classic_promotion_rules().len()
        );
        assert_eq!(
            manifest.workspace_route_contracts.len(),
            hala_control_classic_workspace_route_contracts().len()
        );
        assert_eq!(
            manifest.diagnostic_contract.contract_id,
            HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_ID
        );
        assert_eq!(
            manifest.reference_profiles,
            hala_control_classic_reference_profiles()
        );
        assert_eq!(
            manifest.hardware_evaluation_lanes,
            hala_control_classic_hardware_evaluation_lanes()
        );
        assert_eq!(
            reference_alignment.workflow_reference,
            "MATLAB Control System Toolbox"
        );
        assert_eq!(reference_alignment.capability_thresholds.len(), 2);
        assert_eq!(
            reference_alignment.implementation_policy,
            "self_developed_primary"
        );
        assert!(manifest.foundation_ready);
        assert!(text.contains("FoundationPacket: P15-CLASSIC-CONTROL-FOUNDATION-001"));
        assert!(text.contains("Stage: foundation_freeze"));
        assert!(text.contains("Ready: yes"));
        assert!(text.contains("AcceptanceGates: 4 (public=3)"));
        assert!(text.contains("AcceptanceCases: 4 (public=4)"));
        assert!(text.contains("FrozenAssets: 11"));
    }

    #[test]
    fn test_classic_control_foundation_workspace_entry_is_consistent() {
        let entry = hala_control_classic_foundation_workspace_entry();
        let text = hala_control_classic_foundation_workspace_entry_format(&entry);

        assert_eq!(entry.entry_id, HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID);
        assert_eq!(
            entry.workspace_entry_id,
            HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID
        );
        assert_eq!(
            entry.asset_path,
            HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ASSET_PATH
        );
        assert_eq!(
            entry.foundation_packet_asset,
            HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_FILE_ASSET
        );
        assert_eq!(
            entry.diagnostic_contract_asset,
            HALA_CONTROL_CLASSIC_DIAGNOSTIC_CONTRACT_FILE_ASSET
        );
        assert_eq!(
            entry.acceptance_profile_asset,
            HALA_CONTROL_CLASSIC_DEFAULT_ACCEPTANCE_FILE_ASSET
        );
        assert_eq!(
            entry.performance_profile_asset,
            HALA_CONTROL_CLASSIC_PERFORMANCE_PROFILE_FILE_ASSET
        );
        assert_eq!(
            entry.integration_targets,
            hala_control_classic_integration_targets()
        );
        assert_eq!(entry.route_contracts.len(), 3);
        assert_eq!(entry.public_sample_packages.len(), 4);
        assert_eq!(entry.template_assets.len(), 2);
        assert!(entry.acceptance_evaluation.passed);
        assert_eq!(
            entry.acceptance_gate_ids,
            vec![
                "classic_control_functional_completeness_gate",
                "classic_control_package_path_gate",
                "classic_control_numeric_stability_gate",
                "classic_control_performance_ceiling_gate",
            ]
        );
        assert_eq!(
            entry.acceptance_case_ids,
            vec![
                "classic_control_teaching_case_v1",
                "classic_control_frequency_research_case_v1",
                "classic_control_result_object_case_v1",
                "classic_control_tuning_cache_case_v1",
            ]
        );
        assert_eq!(
            entry.supported_package_kinds,
            vec![
                "bench_regression_sample_package",
                "control_identification_result_object_package",
                "tuning_closed_loop_cache_package",
            ]
        );
        assert!(entry.ready);
        assert_eq!(entry.status, "ready");

        assert!(text.contains("WorkspaceEntry: workspace_entry.classic_control_foundation"));
        assert!(text.contains("Routes: 3"));
        assert!(text.contains("PublicSamples: 4"));
        assert!(text.contains("Ready: yes"));
        assert!(text.contains("Status: ready"));
    }

    #[test]
    fn test_classic_control_foundation_first_usable_readiness_report_is_quantified() {
        let report = hala_control_classic_first_usable_readiness_report();
        let text = hala_control_classic_first_usable_readiness_report_format(&report);

        assert_eq!(report.packet_id, HALA_CONTROL_CLASSIC_FOUNDATION_PACKET);
        assert_eq!(report.current_stage, "foundation_freeze");
        assert_eq!(
            report.target_stage,
            HALA_CONTROL_CLASSIC_FIRST_USABLE_TARGET_STAGE
        );
        assert!(report.target_stage_focus.contains("tuning-cache"));
        assert_eq!(report.status, "blocked");
        assert!(report.foundation_ready);
        assert!(report.acceptance_all_passed);
        assert!((report.workflow_coverage_ratio - 1.0).abs() <= 1e-12);
        assert!((report.package_kind_coverage_ratio - 1.0).abs() <= 1e-12);
        assert!((report.frozen_asset_ready_ratio - 1.0).abs() <= 1e-12);
        assert!((report.public_case_pass_ratio - 1.0).abs() <= 1e-12);
        assert_eq!(
            report.public_capability_count,
            hala_control_classic_public_capabilities().len()
        );
        assert_eq!(
            report.internal_validation_capability_count,
            hala_control_classic_internal_validation_capabilities().len()
        );
        assert_eq!(
            report.deliverable_count,
            hala_control_classic_stage_deliverables().len()
        );
        assert_eq!(
            report.external_bridge_count,
            hala_control_classic_external_bridges().len()
        );
        assert_eq!(
            report.integration_target_count,
            hala_control_classic_workspace_route_contracts().len()
        );
        assert_eq!(
            report.reference_profile_count,
            hala_control_classic_reference_profiles().len()
        );
        assert_eq!(
            report.pending_promotion_capability_ids,
            vec![
                "control_identification_result_object_package",
                "tuning_closed_loop_cache_package",
            ]
        );
        assert_eq!(
            report.blocking_bridge_ids,
            vec![
                "matlab_workflow_reference_bridge",
                "legacy_mat_csv_format_bridge",
            ]
        );
        assert!(report.missing_delivery_categories.is_empty());
        assert_eq!(report.blocking_reasons, vec!["blocking_bridges"]);

        assert!(text.contains("Status: blocked"));
        assert!(text.contains("PendingPromotions: 2"));
        assert!(text.contains("BlockingBridge[0]: matlab_workflow_reference_bridge"));
        assert!(text.contains("BlockingReason[0]: blocking_bridges"));
    }

    #[test]
    fn test_classic_control_foundation_document_writers_materialize_text_outputs() {
        let temp_root = hala_control_classic_test_dir("foundation-documents");
        let workspace_output = temp_root
            .join("docs")
            .join("classic_control_workspace_entry.txt");
        let manifest_output = temp_root
            .join("docs")
            .join("classic_control_foundation_manifest.txt");
        let readiness_output = temp_root
            .join("docs")
            .join("classic_control_first_usable_readiness.txt");
        let acceptance_case_output = temp_root.join("docs").join("acceptance_case_report.txt");
        let acceptance_evaluation_output =
            temp_root.join("docs").join("acceptance_evaluation.txt");
        let asset_sync_output = temp_root.join("docs").join("foundation_asset_sync.txt");
        let entry = hala_control_classic_foundation_workspace_entry();
        let manifest = hala_control_classic_foundation_manifest();
        let report = hala_control_classic_first_usable_readiness_report();
        let acceptance_case =
            hala_control_classic_acceptance_case_report("classic_control_result_object_case_v1")
                .unwrap();
        let acceptance_evaluation = hala_control_classic_acceptance_evaluation(true);

        if temp_root.exists() {
            let _ = fs::remove_dir_all(&temp_root);
        }

        hala_control_classic_write_foundation_assets(Some(&temp_root)).unwrap();
        let asset_sync_report = hala_control_classic_verify_foundation_assets_at(&temp_root);
        let written_workspace =
            hala_control_classic_write_workspace_entry_document(&entry, &workspace_output).unwrap();
        let written_manifest =
            hala_control_classic_write_foundation_manifest_document(&manifest, &manifest_output)
                .unwrap();
        let written_readiness = hala_control_classic_write_first_usable_readiness_report_document(
            &report,
            &readiness_output,
        )
        .unwrap();
        let written_acceptance_case = hala_control_classic_write_acceptance_case_report_document(
            &acceptance_case,
            &acceptance_case_output,
        )
        .unwrap();
        let written_acceptance_evaluation =
            hala_control_classic_write_acceptance_evaluation_document(
                &acceptance_evaluation,
                &acceptance_evaluation_output,
            )
            .unwrap();
        let written_asset_sync = hala_control_classic_write_foundation_asset_sync_report_document(
            &asset_sync_report,
            &asset_sync_output,
        )
        .unwrap();

        assert_eq!(written_workspace, workspace_output);
        assert_eq!(written_manifest, manifest_output);
        assert_eq!(written_readiness, readiness_output);
        assert_eq!(written_acceptance_case, acceptance_case_output);
        assert_eq!(written_acceptance_evaluation, acceptance_evaluation_output);
        assert_eq!(written_asset_sync, asset_sync_output);
        assert_eq!(
            fs::read_to_string(&written_workspace).unwrap(),
            hala_control_classic_foundation_workspace_entry_format(&entry)
        );
        assert_eq!(
            fs::read_to_string(&written_manifest).unwrap(),
            hala_control_classic_foundation_manifest_format(&manifest)
        );
        assert_eq!(
            fs::read_to_string(&written_readiness).unwrap(),
            hala_control_classic_first_usable_readiness_report_format(&report)
        );
        assert_eq!(
            fs::read_to_string(&written_acceptance_case).unwrap(),
            hala_control_classic_acceptance_case_report_format(&acceptance_case)
        );
        assert_eq!(
            fs::read_to_string(&written_acceptance_evaluation).unwrap(),
            hala_control_classic_acceptance_evaluation_format(&acceptance_evaluation)
        );
        assert_eq!(
            fs::read_to_string(&written_asset_sync).unwrap(),
            hala_control_classic_foundation_asset_sync_report_format(&asset_sync_report).unwrap()
        );

        fs::remove_dir_all(&temp_root).unwrap();
    }

    #[test]
    fn test_classic_control_foundation_asset_document_write_read_and_status_stay_in_sync() {
        let temp_root = hala_control_classic_test_dir("foundation-asset-sync");
        let expected_root = temp_root.join("rsrc").join("hala-control");
        if temp_root.exists() {
            let _ = fs::remove_dir_all(&temp_root);
        }

        let foundation_written =
            hala_control_classic_write_foundation_asset_document("foundation_packet", &temp_root)
                .unwrap();
        let workspace_written =
            hala_control_classic_write_foundation_asset_document("workspace_entry", &expected_root)
                .unwrap();

        assert_eq!(
            foundation_written,
            expected_root
                .join("assets")
                .join("classic_control_foundation_freeze.json")
        );
        assert_eq!(
            workspace_written,
            expected_root
                .join("workspace-entry")
                .join("classic_control_workspace_entry.json")
        );
        assert!(hala_control_classic_foundation_asset_document_read(
            "foundation_packet",
            &temp_root
        )
        .unwrap()
        .contains(HALA_CONTROL_CLASSIC_FOUNDATION_PACKET));
        assert!(hala_control_classic_foundation_asset_document_read(
            "workspace_entry",
            &expected_root
        )
        .unwrap()
        .contains(HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID));

        let foundation_status =
            hala_control_classic_foundation_asset_status("foundation_packet", &temp_root)
                .unwrap()
                .unwrap();
        let workspace_status =
            hala_control_classic_foundation_asset_status("workspace_entry", &temp_root)
                .unwrap()
                .unwrap();
        assert!(foundation_status.exists);
        assert!(foundation_status.in_sync);
        assert!(foundation_status.drift_fields.is_empty());
        assert!(workspace_status.exists);
        assert!(workspace_status.in_sync);
        assert!(workspace_status.drift_fields.is_empty());

        let reformatted_foundation =
            hala_control_classic_indent_json_lines(HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_JSON);
        fs::write(&foundation_written, reformatted_foundation).unwrap();
        let reformatted_status =
            hala_control_classic_foundation_asset_status("foundation_packet", &temp_root)
                .unwrap()
                .unwrap();
        assert!(reformatted_status.exists);
        assert!(reformatted_status.in_sync);
        assert!(reformatted_status.drift_fields.is_empty());

        let missing_status =
            hala_control_classic_foundation_asset_status("default_acceptance", &temp_root)
                .unwrap()
                .unwrap();
        assert!(!missing_status.exists);
        assert!(!missing_status.in_sync);
        assert_eq!(missing_status.drift_fields, vec!["missing"]);

        fs::write(
            &foundation_written,
            "drifted classic-control foundation packet\n",
        )
        .unwrap();
        let drifted_status =
            hala_control_classic_foundation_asset_status("foundation_packet", &temp_root)
                .unwrap()
                .unwrap();
        assert!(drifted_status.exists);
        assert!(!drifted_status.in_sync);
        assert_eq!(drifted_status.drift_fields, vec!["document"]);

        assert_eq!(
            hala_control_classic_foundation_asset_status("missing_asset", &temp_root).unwrap(),
            None
        );
        let missing_read =
            hala_control_classic_foundation_asset_document_read("missing_asset", &temp_root)
                .unwrap_err();
        assert_eq!(missing_read.kind(), io::ErrorKind::NotFound);
        let missing_write =
            hala_control_classic_write_foundation_asset_document("missing_asset", &temp_root)
                .unwrap_err();
        assert_eq!(missing_write.kind(), io::ErrorKind::NotFound);

        let report = hala_control_classic_verify_foundation_assets_at(&temp_root);
        assert_eq!(
            report.checked_assets,
            hala_control_classic_frozen_asset_descriptors().len()
        );
        assert!(!report.in_sync);
        assert!(report
            .missing_assets
            .contains(&HALA_CONTROL_CLASSIC_DEFAULT_ACCEPTANCE_FILE_ASSET));
        assert!(report
            .drifted_assets
            .contains(&HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_FILE_ASSET));
        assert_eq!(report.asset_statuses.len(), report.checked_assets);
        hala_control_classic_foundation_asset_sync_report_validate(&report).unwrap();
        let formatted_report =
            hala_control_classic_foundation_asset_sync_report_format(&report).unwrap();
        assert!(formatted_report.contains("RootPath: "));
        assert!(formatted_report.contains("CheckedAssets: "));
        assert!(formatted_report.contains("InSync: no"));
        assert!(formatted_report.contains("Missing[0]: "));
        assert!(formatted_report.contains("Drifted[0]: "));
        assert!(formatted_report.contains("AssetStatus[0]: "));
        assert_eq!(
            report.diagnostics[0].severity.as_str(),
            HalaControlClassicAssetSyncSeverity::Warning.as_str()
        );

        let mut invalid_report = report.clone();
        invalid_report.checked_assets = 0;
        let invalid_error =
            hala_control_classic_foundation_asset_sync_report_validate(&invalid_report)
                .unwrap_err();
        assert_eq!(invalid_error.kind(), io::ErrorKind::InvalidInput);

        fs::remove_dir_all(&temp_root).unwrap();
    }

    #[test]
    fn test_classic_control_foundation_assets_can_be_materialized() {
        let temp_root = hala_control_classic_test_dir("foundation-assets");
        let expected_root = temp_root.join("rsrc").join("hala-control");
        if temp_root.exists() {
            let _ = fs::remove_dir_all(&temp_root);
        }

        let written = hala_control_classic_write_foundation_assets(Some(&temp_root)).unwrap();
        assert_eq!(
            written.len(),
            hala_control_classic_frozen_asset_descriptors().len()
        );

        let packet_path = expected_root
            .join("assets")
            .join("classic_control_foundation_freeze.json");
        let workspace_path = expected_root
            .join("workspace-entry")
            .join("classic_control_workspace_entry.json");
        assert!(packet_path.is_file());
        assert!(workspace_path.is_file());
        assert!(fs::read_to_string(&packet_path)
            .unwrap()
            .contains(HALA_CONTROL_CLASSIC_FOUNDATION_PACKET));
        assert!(fs::read_to_string(&workspace_path)
            .unwrap()
            .contains(HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID));
        let report = hala_control_classic_verify_foundation_assets_at(&temp_root);
        assert!(report.in_sync);
        assert_eq!(
            report.checked_assets,
            hala_control_classic_frozen_asset_descriptors().len()
        );
        assert_eq!(report.asset_statuses.len(), report.checked_assets);
        hala_control_classic_foundation_asset_sync_report_validate(&report).unwrap();
        let formatted_report =
            hala_control_classic_foundation_asset_sync_report_format(&report).unwrap();
        assert!(formatted_report.contains("InSync: yes"));
        assert!(formatted_report.contains("Diagnostics: 1"));
        assert_eq!(
            report.diagnostics[0].severity.as_str(),
            HalaControlClassicAssetSyncSeverity::Info.as_str()
        );

        fs::remove_dir_all(&temp_root).unwrap();
    }
}
