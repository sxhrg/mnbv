//! HaLa Linear Algebra — Matrix decompositions, solvers, iterative methods

use std::collections::BTreeMap;
use std::f64;

pub const DENSE_LINALG_FOUNDATION_PACKET_JSON: &str =
    include_str!("../assets/dense_linalg_foundation_freeze.json");
pub const DENSE_LINALG_TASK_SHEET_JSONL: &str =
    include_str!("../assets/dense_linalg_task_sheet.jsonl");
pub const DENSE_LINALG_ACCEPTANCE_REPORT_JSON: &str =
    include_str!("../assets/dense_linalg_acceptance_report.json");
pub const DENSE_LINALG_FOUNDATION_READINESS_JSON: &str =
    include_str!("../assets/dense_linalg_foundation_readiness.json");
pub const DENSE_LINALG_WORKSPACE_ENTRY_JSON: &str =
    include_str!("../workspace-entry/dense_linalg_workspace_entry.json");

pub fn dense_linalg_foundation_packet_json() -> &'static str {
    DENSE_LINALG_FOUNDATION_PACKET_JSON
}

pub fn dense_linalg_task_sheet_jsonl() -> &'static str {
    DENSE_LINALG_TASK_SHEET_JSONL
}

pub fn dense_linalg_acceptance_report_json() -> &'static str {
    DENSE_LINALG_ACCEPTANCE_REPORT_JSON
}

pub fn dense_linalg_foundation_readiness_json() -> &'static str {
    DENSE_LINALG_FOUNDATION_READINESS_JSON
}

pub fn dense_linalg_workspace_entry_json() -> &'static str {
    DENSE_LINALG_WORKSPACE_ENTRY_JSON
}

pub fn dense_linalg_formal_object_ids() -> Vec<&'static str> {
    vec![
        "matrix_property_archive",
        "layout_descriptor",
        "workspace_budget_table",
        "result_validation_report",
    ]
}

pub fn dense_linalg_workflow_ids() -> Vec<&'static str> {
    vec![
        "matrix_tensor_object_modeling",
        "dense_sparse_preparation_loading",
        "decomposition_and_solver_strategy_configuration",
    ]
}

pub fn dense_linalg_template_asset_ids() -> Vec<&'static str> {
    vec![
        "dense_linalg_teaching_sample",
        "dense_linalg_decomposition_research_reproduction",
        "dense_linalg_loading_strategy_sample",
        "dense_linalg_hardware_promotion_evaluation",
    ]
}

pub fn dense_linalg_acceptance_case_ids() -> Vec<&'static str> {
    HALA_DENSE_LINALG_ACCEPTANCE_CASES
        .iter()
        .map(|item| item.case_id)
        .collect()
}

pub fn dense_linalg_regression_sample_ids() -> Vec<&'static str> {
    HALA_DENSE_LINALG_REGRESSION_SAMPLE_IDS.to_vec()
}

pub fn dense_linalg_task_ids() -> Vec<&'static str> {
    HALA_DENSE_LINALG_TASK_SHEET
        .iter()
        .map(|entry| entry.task_id)
        .collect()
}

pub fn dense_linalg_stage_deliverable_ids() -> Vec<&'static str> {
    vec![
        "foundation_freeze_manifest",
        "task_sheet_bundle",
        "result_object_package",
        "workflow_bundle_package",
        "workspace_cache_package",
        "acceptance_report_bundle",
        "foundation_readiness_bundle",
        "workspace_entry_bundle",
    ]
}

pub fn dense_linalg_public_capability_ids() -> Vec<&'static str> {
    HALA_DENSE_LINALG_PUBLIC_CAPABILITIES.to_vec()
}

pub fn dense_linalg_capability_contract_ids() -> Vec<&'static str> {
    HALA_DENSE_LINALG_CAPABILITY_CONTRACT_IDS.to_vec()
}

pub fn dense_linalg_shared_writeback_item_ids() -> Vec<&'static str> {
    HALA_DENSE_LINALG_SHARED_WRITEBACK_ITEM_IDS.to_vec()
}

pub const HALA_DENSE_LINALG_OBJECT_VERSION_TAG: &str = "dense-linalg.foundation.v1";
pub const HALA_DENSE_LINALG_FOUNDATION_PACKET: &str = "P1-LINALG-FOUNDATION-001";
pub const HALA_DENSE_LINALG_FOUNDATION_PACKET_ASSET: &str =
    "rsrc/hala-linalg/assets/dense_linalg_foundation_freeze.json";
pub const HALA_DENSE_LINALG_TASK_SHEET_ASSET: &str =
    "rsrc/hala-linalg/assets/dense_linalg_task_sheet.jsonl";
pub const HALA_DENSE_LINALG_ACCEPTANCE_REPORT_RESOURCE_ASSET: &str =
    "rsrc/hala-linalg/assets/dense_linalg_acceptance_report.json";
pub const HALA_DENSE_LINALG_FOUNDATION_READINESS_RESOURCE_ASSET: &str =
    "rsrc/hala-linalg/assets/dense_linalg_foundation_readiness.json";
pub const HALA_DENSE_LINALG_WORKSPACE_ENTRY_ID: &str = "workspace_entry.dense_linalg_core";
pub const HALA_DENSE_LINALG_WORKSPACE_ENTRY_ASSET: &str =
    "rsrc/hala-linalg/workspace-entry/dense_linalg_workspace_entry.json";
pub const HALA_DENSE_LINALG_WORKSPACE_ASSET_PATH: &str =
    "desktop_shell.workspace/dense_linalg_workspace_entry";
pub const HALA_DENSE_LINALG_ACCEPTANCE_REPORT_ASSET: &str =
    "sparse_tensor_regression_example_package/acceptance_report";
pub const HALA_DENSE_LINALG_FOUNDATION_READINESS_ASSET: &str =
    "foundation_readiness/dense_linalg_foundation_readiness";
pub const HALA_DENSE_LINALG_FOUNDATION_PACKET_JSON: &str = DENSE_LINALG_FOUNDATION_PACKET_JSON;
pub const HALA_DENSE_LINALG_TASK_SHEET_JSONL: &str = DENSE_LINALG_TASK_SHEET_JSONL;
pub const HALA_DENSE_LINALG_ACCEPTANCE_REPORT_JSON: &str = DENSE_LINALG_ACCEPTANCE_REPORT_JSON;
pub const HALA_DENSE_LINALG_FOUNDATION_READINESS_JSON: &str =
    DENSE_LINALG_FOUNDATION_READINESS_JSON;
pub const HALA_DENSE_LINALG_WORKSPACE_ENTRY_JSON: &str = DENSE_LINALG_WORKSPACE_ENTRY_JSON;
pub const HALA_DENSE_LINALG_MAX_PUBLIC_VALIDATION_RATIO: f64 = 3.0382669335548126e-7;
pub const HALA_DENSE_LINALG_MAX_PUBLIC_PEAK_WORKSPACE_BYTES: f64 = 912.0;
pub const HALA_DENSE_LINALG_MAX_PUBLIC_RECOMMENDED_WORKSPACE_BYTES: f64 = 592.0;

pub const HALA_DENSE_LINALG_FROZEN_OBJECTS: [&str; 4] = [
    "matrix_property_archive",
    "layout_descriptor",
    "workspace_budget_table",
    "result_validation_report",
];

pub const HALA_DENSE_LINALG_PUBLIC_CAPABILITIES: [&str; 36] = [
    "lu",
    "qr",
    "cholesky",
    "ldl",
    "svd",
    "solve",
    "lstsq",
    "det",
    "trace",
    "norm",
    "rank",
    "cond",
    "eigh",
    "matrix_property_archive",
    "layout_descriptor",
    "workspace_budget_table",
    "result_validation_report",
    "dense_linalg_formal_objects",
    "dense_linalg_workflow_contracts",
    "dense_linalg_acceptance_gates",
    "dense_linalg_template_assets",
    "dense_linalg_stage_deliverables",
    "dense_linalg_capability_contracts",
    "dense_linalg_shared_writeback_items",
    "dense_linalg_task_sheet",
    "dense_linalg_result_object_pack",
    "dense_linalg_workflow_bundle",
    "dense_linalg_modeling_workflow_bundle",
    "dense_linalg_loading_workflow_bundle",
    "dense_linalg_strategy_workflow_bundle",
    "dense_linalg_workspace_cache_pack",
    "dense_linalg_regression_sample_packs",
    "dense_linalg_acceptance_report",
    "dense_linalg_foundation_readiness",
    "dense_linalg_foundation_packet",
    "dense_linalg_workspace_entry",
];

pub const HALA_DENSE_LINALG_INTERNAL_VALIDATION_CAPABILITIES: [&str; 6] = [
    "native_general_eig_path",
    "native_symmetric_eigh_path",
    "avx2_small_matrix_lane",
    "avx512_dense_factor_lane",
    "cuda_tensor_contraction_lane",
    "dense_linalg_external_bridge_plans",
];

pub const HALA_DENSE_LINALG_REFERENCE_PROFILES: [&str; 2] = [
    "matlab_linear_algebra_workflow_reference",
    "eigen_blas_lapack_capability_threshold",
];

pub const HALA_DENSE_LINALG_RUNTIME_ALIGNMENT: [&str; 5] = [
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
];

pub const HALA_DENSE_LINALG_ASSET_PATHS: [&str; 5] = [
    "rsrc/hala-linalg/assets/dense_linalg_foundation_freeze.json",
    "rsrc/hala-linalg/assets/dense_linalg_task_sheet.jsonl",
    HALA_DENSE_LINALG_ACCEPTANCE_REPORT_RESOURCE_ASSET,
    HALA_DENSE_LINALG_FOUNDATION_READINESS_RESOURCE_ASSET,
    "rsrc/hala-linalg/workspace-entry/dense_linalg_workspace_entry.json",
];

pub const HALA_DENSE_LINALG_INTEGRATION_TARGETS: [&str; 3] = [
    "unified_desktop_shell_workspace",
    "unified_task_scheduler",
    "unified_project_engineering_space",
];

pub const HALA_DENSE_LINALG_HARDWARE_EVALUATION_LANES: [&str; 3] = [
    "avx2_small_matrix_lane",
    "avx512_dense_factor_lane",
    "cuda_tensor_contraction_lane",
];

pub const HALA_DENSE_LINALG_FORMAL_OBJECT_IDS: [&str; 4] = [
    "matrix_property_archive",
    "layout_descriptor",
    "workspace_budget_table",
    "result_validation_report",
];

pub const HALA_DENSE_LINALG_WORKFLOW_IDS: [&str; 3] = [
    "matrix_tensor_object_modeling",
    "dense_sparse_preparation_loading",
    "decomposition_and_solver_strategy_configuration",
];

pub const HALA_DENSE_LINALG_TEMPLATE_ASSET_IDS: [&str; 4] = [
    "dense_linalg_teaching_sample",
    "dense_linalg_decomposition_research_reproduction",
    "dense_linalg_loading_strategy_sample",
    "dense_linalg_hardware_promotion_evaluation",
];

pub const HALA_DENSE_LINALG_CAPABILITY_CONTRACT_IDS: [&str; 10] = [
    "matrix_property_archive",
    "layout_descriptor",
    "workspace_budget_table",
    "result_validation_report",
    "dense_linalg_workspace_entry",
    "native_symmetric_eigh_path",
    "native_general_eig_path",
    "avx2_small_matrix_lane",
    "avx512_dense_factor_lane",
    "cuda_tensor_contraction_lane",
];

pub const HALA_DENSE_LINALG_SHARED_WRITEBACK_ITEM_IDS: [&str; 4] = [
    "writeback.matrix_property_archive_contract",
    "writeback.layout_descriptor_and_sparse_materialization_diagnostics",
    "writeback.workspace_allocator_budget_templates",
    "writeback.validation_threshold_templates",
];

pub const HALA_DENSE_LINALG_ACCEPTANCE_CASE_IDS: [&str; 8] = [
    "dense_teaching_lu_3x3",
    "dense_research_qr_hilbert_4",
    "dense_research_cholesky_spd_4",
    "dense_research_ldl_indefinite_3",
    "dense_research_svd_rank_drop_4x3",
    "dense_research_eigh_symmetric_3",
    "dense_loading_solve_rhs_bundle",
    "dense_loading_lstsq_tall_bundle",
];

pub const HALA_DENSE_LINALG_REGRESSION_SAMPLE_IDS: [&str; 8] = [
    "dense_teaching_lu_3x3",
    "dense_research_qr_hilbert_4",
    "dense_research_cholesky_spd_4",
    "dense_research_ldl_indefinite_3",
    "dense_research_svd_rank_drop_4x3",
    "dense_research_eigh_symmetric_3",
    "dense_loading_solve_rhs_bundle",
    "dense_loading_lstsq_tall_bundle",
];

pub const HALA_DENSE_LINALG_TASK_IDS: [&str; 3] = [
    "task.dense_linalg.teaching.001",
    "task.dense_linalg.research.001",
    "task.dense_linalg.loading.001",
];

pub const HALA_DENSE_LINALG_ACCEPTANCE_GATE_IDS: [&str; 9] = [
    "public_entrypoint_coverage",
    "formal_object_coverage",
    "workflow_contract_coverage",
    "public_template_and_task_coverage",
    "public_task_sheet_coverage",
    "public_acceptance_case_pass",
    "validation_metric_ceiling",
    "workspace_budget_peak_bound",
    "workspace_budget_recommended_bound",
];

pub const HALA_DENSE_LINALG_SUPPORTED_PACKAGE_KINDS: [&str; 3] = [
    "linear_algebra_result_object_package/result_object_pack",
    "decomposition_workspace_cache_package/workspace_cache_pack",
    "sparse_tensor_regression_example_package/dense_linalg_sample_pack",
];

const HALA_DENSE_LINALG_ARTIFACT_FAMILY: &str = "dense_linalg";
const HALA_DENSE_LINALG_RESULT_OBJECT_PACKAGE_KIND: &str =
    "linear_algebra_result_object_package/result_object_pack";
const HALA_DENSE_LINALG_WORKSPACE_CACHE_PACKAGE_KIND: &str =
    "decomposition_workspace_cache_package/workspace_cache_pack";
const HALA_DENSE_LINALG_REGRESSION_SAMPLE_PACKAGE_KIND: &str =
    "sparse_tensor_regression_example_package/dense_linalg_sample_pack";
const HALA_DENSE_LINALG_RESULT_OBJECT_RECORD_KIND: &str = "dense_linalg_result_object_pack";
const HALA_DENSE_LINALG_WORKSPACE_CACHE_RECORD_KIND: &str = "dense_linalg_workspace_cache_pack";
const HALA_DENSE_LINALG_REGRESSION_SAMPLE_RECORD_KIND: &str = "dense_linalg_regression_sample_pack";

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaDenseLinalgStage {
    FoundationFreeze,
    FirstUsableCapability,
    CrossModuleCoordination,
    PerformanceClosure,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaDenseLinalgCommitmentLevel {
    PublicMainline,
    InternalValidation,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaDenseLinalgGateDimension {
    FunctionalCompleteness,
    NumericalStability,
    PerformanceCeiling,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaDenseLinalgFormalObject {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaDenseLinalgCommitmentLevel,
    pub required_by_workflows: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaDenseLinalgCapabilityContract {
    pub capability_id: &'static str,
    pub display_name: &'static str,
    pub commitment: HalaDenseLinalgCommitmentLevel,
    pub current_stage: &'static str,
    pub promotion_stage: &'static str,
    pub status: &'static str,
    pub workflow_lanes: &'static [&'static str],
    pub shared_foundation_dependencies: &'static [&'static str],
    pub whole_machine_entry_required: bool,
    pub notes: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaDenseLinalgWorkflowContract {
    pub workflow_id: &'static str,
    pub display_name: &'static str,
    pub status: &'static str,
    pub required_objects: &'static [&'static str],
    pub outputs: &'static [&'static str],
    pub entrypoints: &'static [&'static str],
    pub commitment: HalaDenseLinalgCommitmentLevel,
    pub reference_profile: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaDenseLinalgAcceptanceGate {
    pub gate_id: &'static str,
    pub dimension: HalaDenseLinalgGateDimension,
    pub metric_id: &'static str,
    pub comparator: &'static str,
    pub threshold: f64,
    pub unit: &'static str,
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaDenseLinalgTaskSheetEntry {
    pub task_id: &'static str,
    pub title: &'static str,
    pub scenario: &'static str,
    pub primary_role: &'static str,
    pub workflow_lanes: &'static [&'static str],
    pub operations: &'static [&'static str],
    pub asset_paths: &'static [&'static str],
    pub required_outputs: &'static [&'static str],
    pub acceptance_case_ids: &'static [&'static str],
    pub status: &'static str,
    pub public: bool,
    pub version_tag: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaDenseLinalgAcceptanceThreshold {
    pub metric_id: &'static str,
    pub threshold: f64,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaDenseLinalgAcceptanceCase {
    pub case_id: &'static str,
    pub stage: &'static str,
    pub scenario: &'static str,
    pub operation: &'static str,
    pub matrix: &'static [&'static [f64]],
    pub rhs: Option<&'static [f64]>,
    pub expected_tags: &'static [&'static str],
    pub thresholds: &'static [HalaDenseLinalgAcceptanceThreshold],
    pub workflow_lanes: &'static [&'static str],
    pub public: bool,
    pub matrix_input_kind: &'static str,
    pub rhs_input_kind: Option<&'static str>,
    pub reference_profile: Option<&'static str>,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaDenseLinalgAcceptanceCaseResult {
    pub case_id: &'static str,
    pub operation: &'static str,
    pub scenario: &'static str,
    pub workflow_lanes: &'static [&'static str],
    pub reference_profile: &'static str,
    pub public_case: bool,
    pub passed: bool,
    pub result_asset_path: &'static str,
    pub cache_asset_path: &'static str,
    pub regression_asset_path: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaDenseLinalgAcceptanceGateEvaluation {
    pub gate_id: &'static str,
    pub metric_id: &'static str,
    pub measured_value: f64,
    pub passed: bool,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaDenseLinalgAcceptanceReport {
    pub version_tag: &'static str,
    pub report_id: &'static str,
    pub case_results: &'static [HalaDenseLinalgAcceptanceCaseResult],
    pub gate_evaluations: &'static [HalaDenseLinalgAcceptanceGateEvaluation],
    pub public_case_count: usize,
    pub passed_case_count: usize,
    pub failed_case_ids: &'static [&'static str],
    pub passed: bool,
    pub public_entrypoint_coverage_ratio: f64,
    pub formal_object_coverage_ratio: f64,
    pub required_workflow_coverage_ratio: f64,
    pub public_template_example_ratio: f64,
    pub public_task_sheet_ratio: f64,
    pub public_acceptance_case_pass_ratio: f64,
    pub max_public_validation_ratio: f64,
    pub max_public_peak_workspace_bytes: f64,
    pub max_public_recommended_workspace_bytes: f64,
    pub asset_path: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaDenseLinalgTemplateAsset {
    pub template_id: &'static str,
    pub scenario: &'static str,
    pub workflow_id: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaDenseLinalgCommitmentLevel,
    pub reference_profile: &'static str,
    pub public_example: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaDenseLinalgStageDeliverable {
    pub deliverable_id: &'static str,
    pub deliverable_kind: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaDenseLinalgCommitmentLevel,
    pub stage: &'static str,
    pub summary: &'static str,
    pub workflow_bindings: &'static [&'static str],
    pub evidence_objects: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaDenseLinalgWorkspaceRoute {
    pub route_id: &'static str,
    pub target: &'static str,
    pub entry_target: &'static str,
    pub package_id: &'static str,
    pub required_objects: &'static [&'static str],
    pub diagnostic_tags: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaDenseLinalgExternalBridgePlan {
    pub bridge_id: &'static str,
    pub reference_project: &'static str,
    pub scope: &'static [&'static str],
    pub active_stage: &'static str,
    pub replacement_stage: &'static str,
    pub replacement_plan: &'static str,
    pub exit_condition: &'static str,
    pub commitment: HalaDenseLinalgCommitmentLevel,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaDenseLinalgExternalBridgePolicy {
    pub bridge_key: &'static str,
    pub policy: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaDenseLinalgRegressionSampleContract {
    pub sample_id: &'static str,
    pub operation: &'static str,
    pub scenario: &'static str,
    pub workflow_lanes: &'static [&'static str],
    pub reference_profile: &'static str,
    pub public_sample: bool,
    pub result_asset_path: &'static str,
    pub cache_asset_path: &'static str,
    pub regression_asset_path: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaDenseLinalgFormalObjectRecord {
    pub artifact_family: &'static str,
    pub artifact_kind: &'static str,
    pub version_tag: &'static str,
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaDenseLinalgCommitmentLevel,
    pub required_by_workflows: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaDenseLinalgPackageRecord {
    pub artifact_family: &'static str,
    pub artifact_kind: &'static str,
    pub version_tag: &'static str,
    pub sample_id: &'static str,
    pub package_id: &'static str,
    pub asset_path: &'static str,
    pub operation: &'static str,
    pub public_sample: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaDenseLinalgWorkspaceRoutePayload {
    pub sample_id: &'static str,
    pub route_id: &'static str,
    pub target: &'static str,
    pub entry_target: &'static str,
    pub package_id: &'static str,
    pub required_objects: &'static [&'static str],
    pub record: HalaDenseLinalgPackageRecord,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaDenseLinalgSharedWritebackItem {
    pub item_id: &'static str,
    pub item_kind: &'static str,
    pub destination_asset: &'static str,
    pub shared_foundation_area: &'static str,
    pub source_assets: &'static [&'static str],
    pub reused_by_workflows: &'static [&'static str],
    pub freeze_requirement: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaDenseLinalgWorkspaceEntry {
    pub version_tag: &'static str,
    pub entry_id: &'static str,
    pub foundation_packet: &'static str,
    pub foundation_packet_asset: &'static str,
    pub task_sheet_asset: &'static str,
    pub task_sheet: &'static [HalaDenseLinalgTaskSheetEntry],
    pub workspace_asset_path: &'static str,
    pub status: &'static str,
    pub ready: bool,
    pub route_count: usize,
    pub public_sample_count: usize,
    pub formal_object_ids: &'static [&'static str],
    pub capability_contract_ids: &'static [&'static str],
    pub shared_writeback_item_ids: &'static [&'static str],
    pub shared_writeback_items: &'static [HalaDenseLinalgSharedWritebackItem],
    pub regression_sample_ids: &'static [&'static str],
    pub task_ids: &'static [&'static str],
    pub acceptance_gate_ids: &'static [&'static str],
    pub acceptance_case_ids: &'static [&'static str],
    pub supported_package_kinds: &'static [&'static str],
    pub acceptance_report_asset: &'static str,
    pub foundation_readiness_asset: &'static str,
    pub integration_targets: &'static [&'static str],
    pub workspace_routes: &'static [HalaDenseLinalgWorkspaceRoute],
    pub resource_asset_path: &'static str,
    pub asset_path: &'static str,
}

fn dense_linalg_formal_object_record(
    object: &'static HalaDenseLinalgFormalObject,
) -> HalaDenseLinalgFormalObjectRecord {
    HalaDenseLinalgFormalObjectRecord {
        artifact_family: HALA_DENSE_LINALG_ARTIFACT_FAMILY,
        artifact_kind: object.object_id,
        version_tag: HALA_DENSE_LINALG_OBJECT_VERSION_TAG,
        object_id: object.object_id,
        display_name: object.display_name,
        asset_path: object.asset_path,
        commitment: object.commitment,
        required_by_workflows: object.required_by_workflows,
        integration_targets: object.integration_targets,
    }
}

fn dense_linalg_package_record(
    sample: &HalaDenseLinalgRegressionSampleContract,
    package_id: &'static str,
    artifact_kind: &'static str,
    asset_path: &'static str,
) -> HalaDenseLinalgPackageRecord {
    HalaDenseLinalgPackageRecord {
        artifact_family: HALA_DENSE_LINALG_ARTIFACT_FAMILY,
        artifact_kind,
        version_tag: HALA_DENSE_LINALG_OBJECT_VERSION_TAG,
        sample_id: sample.sample_id,
        package_id,
        asset_path,
        operation: sample.operation,
        public_sample: sample.public_sample,
    }
}

impl HalaDenseLinalgRegressionSampleContract {
    pub fn formal_object_records(&self) -> Vec<HalaDenseLinalgFormalObjectRecord> {
        HALA_DENSE_LINALG_FORMAL_OBJECT_IDS
            .iter()
            .filter_map(|object_id| hala_dense_linalg_formal_object(object_id))
            .map(dense_linalg_formal_object_record)
            .collect()
    }

    pub fn formal_object_record_map(
        &self,
    ) -> BTreeMap<&'static str, HalaDenseLinalgFormalObjectRecord> {
        self.formal_object_records()
            .into_iter()
            .map(|record| (record.object_id, record))
            .collect()
    }

    pub fn formal_object_record(
        &self,
        object_id: &str,
    ) -> Option<HalaDenseLinalgFormalObjectRecord> {
        self.formal_object_record_map().get(object_id).copied()
    }

    pub fn package_record_map(&self) -> BTreeMap<&'static str, HalaDenseLinalgPackageRecord> {
        let mut package_records = BTreeMap::new();
        package_records.insert(
            HALA_DENSE_LINALG_RESULT_OBJECT_PACKAGE_KIND,
            dense_linalg_package_record(
                self,
                HALA_DENSE_LINALG_RESULT_OBJECT_PACKAGE_KIND,
                HALA_DENSE_LINALG_RESULT_OBJECT_RECORD_KIND,
                self.result_asset_path,
            ),
        );
        package_records.insert(
            HALA_DENSE_LINALG_WORKSPACE_CACHE_PACKAGE_KIND,
            dense_linalg_package_record(
                self,
                HALA_DENSE_LINALG_WORKSPACE_CACHE_PACKAGE_KIND,
                HALA_DENSE_LINALG_WORKSPACE_CACHE_RECORD_KIND,
                self.cache_asset_path,
            ),
        );
        package_records.insert(
            HALA_DENSE_LINALG_REGRESSION_SAMPLE_PACKAGE_KIND,
            dense_linalg_package_record(
                self,
                HALA_DENSE_LINALG_REGRESSION_SAMPLE_PACKAGE_KIND,
                HALA_DENSE_LINALG_REGRESSION_SAMPLE_RECORD_KIND,
                self.regression_asset_path,
            ),
        );
        package_records
    }

    pub fn package_record(&self, package_id: &str) -> Option<HalaDenseLinalgPackageRecord> {
        self.package_record_map().get(package_id).copied()
    }
}

impl HalaDenseLinalgWorkspaceEntry {
    pub fn formal_object_record_map_for_sample(
        &self,
        sample_id: &str,
    ) -> BTreeMap<&'static str, HalaDenseLinalgFormalObjectRecord> {
        let Some(sample_pack) = hala_dense_linalg_regression_sample(sample_id) else {
            return BTreeMap::new();
        };

        let formal_records = sample_pack.formal_object_record_map();
        if self.formal_object_ids.is_empty() {
            return formal_records;
        }

        self.formal_object_ids
            .iter()
            .filter_map(|object_id| {
                formal_records
                    .get(object_id)
                    .copied()
                    .map(|record| (*object_id, record))
            })
            .collect()
    }

    pub fn formal_object_records_for_sample(
        &self,
        sample_id: &str,
    ) -> Vec<HalaDenseLinalgFormalObjectRecord> {
        let record_map = self.formal_object_record_map_for_sample(sample_id);
        if self.formal_object_ids.is_empty() {
            return record_map.values().copied().collect();
        }

        self.formal_object_ids
            .iter()
            .filter_map(|object_id| record_map.get(object_id).copied())
            .collect()
    }

    pub fn formal_object_record_for_sample(
        &self,
        sample_id: &str,
        object_id: &str,
    ) -> Option<HalaDenseLinalgFormalObjectRecord> {
        self.formal_object_record_map_for_sample(sample_id)
            .get(object_id)
            .copied()
    }

    pub fn package_record_map_for_sample(
        &self,
        sample_id: &str,
    ) -> BTreeMap<&'static str, HalaDenseLinalgPackageRecord> {
        let Some(sample_pack) = hala_dense_linalg_regression_sample(sample_id) else {
            return BTreeMap::new();
        };

        let package_records = sample_pack.package_record_map();
        if self.supported_package_kinds.is_empty() {
            return package_records;
        }

        self.supported_package_kinds
            .iter()
            .filter_map(|package_id| {
                package_records
                    .get(package_id)
                    .copied()
                    .map(|record| (*package_id, record))
            })
            .collect()
    }

    pub fn package_record_for_sample(
        &self,
        sample_id: &str,
        package_id: &str,
    ) -> Option<HalaDenseLinalgPackageRecord> {
        self.package_record_map_for_sample(sample_id)
            .get(package_id)
            .copied()
    }

    pub fn package_records_for_sample(&self, sample_id: &str) -> Vec<HalaDenseLinalgPackageRecord> {
        let record_map = self.package_record_map_for_sample(sample_id);
        if self.supported_package_kinds.is_empty() {
            return record_map.values().copied().collect();
        }

        self.supported_package_kinds
            .iter()
            .filter_map(|package_id| record_map.get(package_id).copied())
            .collect()
    }

    pub fn route_payloads_for_sample(
        &self,
        sample_id: &str,
    ) -> Vec<HalaDenseLinalgWorkspaceRoutePayload> {
        let payload_map = self.route_payload_map_for_sample(sample_id);
        self.workspace_routes
            .iter()
            .filter_map(|route| payload_map.get(route.route_id).copied())
            .collect()
    }

    pub fn route_payload_map_for_sample(
        &self,
        sample_id: &str,
    ) -> BTreeMap<&'static str, HalaDenseLinalgWorkspaceRoutePayload> {
        let Some(sample_pack) = hala_dense_linalg_regression_sample(sample_id) else {
            return BTreeMap::new();
        };

        let package_records = self.package_record_map_for_sample(sample_id);
        self.workspace_routes
            .iter()
            .filter_map(|route| {
                package_records
                    .get(route.package_id)
                    .copied()
                    .map(|record| {
                        (
                            route.route_id,
                            HalaDenseLinalgWorkspaceRoutePayload {
                                sample_id: sample_pack.sample_id,
                                route_id: route.route_id,
                                target: route.target,
                                entry_target: route.entry_target,
                                package_id: route.package_id,
                                required_objects: route.required_objects,
                                record,
                            },
                        )
                    })
            })
            .collect()
    }

    pub fn route_payload_for_sample(
        &self,
        sample_id: &str,
        route_id: &str,
    ) -> Option<HalaDenseLinalgWorkspaceRoutePayload> {
        let route_id = route_id.trim();
        if route_id.is_empty() {
            return None;
        }
        self.route_payload_map_for_sample(sample_id)
            .get(route_id)
            .copied()
    }

    pub fn route_payload_for_target(
        &self,
        sample_id: &str,
        target: &str,
    ) -> Option<HalaDenseLinalgWorkspaceRoutePayload> {
        let route = hala_dense_linalg_workspace_route_for_target(target)?;
        self.route_payload_for_sample(sample_id, route.route_id)
    }

    pub fn route_payload_for_package(
        &self,
        sample_id: &str,
        package_id: &str,
    ) -> Option<HalaDenseLinalgWorkspaceRoutePayload> {
        let route = hala_dense_linalg_workspace_route_for_package(package_id)?;
        self.route_payload_for_sample(sample_id, route.route_id)
    }
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaDenseLinalgFoundationReadiness {
    pub current_stage: HalaDenseLinalgStage,
    pub promotion_target: HalaDenseLinalgStage,
    pub public_entrypoint_coverage_ratio: f64,
    pub formal_object_coverage_ratio: f64,
    pub required_workflow_coverage_ratio: f64,
    pub public_template_example_ratio: f64,
    pub public_task_sheet_ratio: f64,
    pub bridge_exit_coverage_ratio: f64,
    pub public_acceptance_case_pass_ratio: f64,
    pub max_public_validation_ratio: f64,
    pub max_public_peak_workspace_bytes: f64,
    pub max_public_recommended_workspace_bytes: f64,
    pub blocking_items: &'static [&'static str],
    pub promotion_ready: bool,
    pub asset_path: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaDenseLinalgFoundationContracts {
    pub packet: &'static str,
    pub stage: HalaDenseLinalgStage,
    pub version_semantics: &'static str,
    pub frozen_objects: &'static [&'static str],
    pub public_capabilities: &'static [&'static str],
    pub internal_validation_capabilities: &'static [&'static str],
    pub runtime_alignment: &'static [&'static str],
    pub formal_objects: &'static [HalaDenseLinalgFormalObject],
    pub capability_contracts: &'static [HalaDenseLinalgCapabilityContract],
    pub workflows: &'static [HalaDenseLinalgWorkflowContract],
    pub acceptance_gates: &'static [HalaDenseLinalgAcceptanceGate],
    pub task_sheet: &'static [HalaDenseLinalgTaskSheetEntry],
    pub template_assets: &'static [HalaDenseLinalgTemplateAsset],
    pub stage_deliverables: &'static [HalaDenseLinalgStageDeliverable],
    pub shared_writeback_items: &'static [HalaDenseLinalgSharedWritebackItem],
    pub workspace_entry_id: &'static str,
    pub workspace_entry_asset: &'static str,
    pub workspace_routes: &'static [HalaDenseLinalgWorkspaceRoute],
    pub external_bridges: &'static [HalaDenseLinalgExternalBridgePlan],
    pub external_bridge_policy: &'static [HalaDenseLinalgExternalBridgePolicy],
    pub regression_samples: &'static [HalaDenseLinalgRegressionSampleContract],
    pub task_ids: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub reference_profiles: &'static [&'static str],
    pub asset_paths: &'static [&'static str],
    pub hardware_evaluation_lanes: &'static [&'static str],
}

pub const HALA_DENSE_LINALG_FORMAL_OBJECTS: [HalaDenseLinalgFormalObject; 4] = [
    HalaDenseLinalgFormalObject {
        object_id: "matrix_property_archive",
        display_name: "Matrix Property Archive",
        asset_path: "linear_algebra_result_object_package/matrix_property_archive",
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "matrix_tensor_object_modeling",
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        integration_targets: &HALA_DENSE_LINALG_INTEGRATION_TARGETS,
    },
    HalaDenseLinalgFormalObject {
        object_id: "layout_descriptor",
        display_name: "Layout Descriptor",
        asset_path: "linear_algebra_result_object_package/layout_descriptor",
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "matrix_tensor_object_modeling",
            "dense_sparse_preparation_loading",
        ],
        integration_targets: &HALA_DENSE_LINALG_INTEGRATION_TARGETS,
    },
    HalaDenseLinalgFormalObject {
        object_id: "workspace_budget_table",
        display_name: "Workspace Budget Table",
        asset_path: "decomposition_workspace_cache_package/workspace_budget_table",
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        integration_targets: &HALA_DENSE_LINALG_INTEGRATION_TARGETS,
    },
    HalaDenseLinalgFormalObject {
        object_id: "result_validation_report",
        display_name: "Result Validation Report",
        asset_path: "linear_algebra_result_object_package/result_validation_report",
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        required_by_workflows: &["decomposition_and_solver_strategy_configuration"],
        integration_targets: &HALA_DENSE_LINALG_INTEGRATION_TARGETS,
    },
];

pub const HALA_DENSE_LINALG_WORKFLOWS: [HalaDenseLinalgWorkflowContract; 3] = [
    HalaDenseLinalgWorkflowContract {
        workflow_id: "matrix_tensor_object_modeling",
        display_name: "Matrix And Tensor Object Modeling",
        status: "public",
        required_objects: &["matrix_property_archive", "layout_descriptor"],
        outputs: &[
            "matrix_property_archive",
            "layout_descriptor",
            "linear_algebra_result_object_package/result_object_pack",
        ],
        entrypoints: &[
            "matrix_property_archive",
            "layout_descriptor",
            "dense_linalg_result_object_pack",
        ],
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        reference_profile: "matlab_linear_algebra_workflow_reference",
    },
    HalaDenseLinalgWorkflowContract {
        workflow_id: "dense_sparse_preparation_loading",
        display_name: "Dense And Sparse Preparation Loading",
        status: "public",
        required_objects: &["layout_descriptor", "workspace_budget_table"],
        outputs: &[
            "layout_descriptor",
            "workspace_budget_table",
            "decomposition_workspace_cache_package/workspace_cache_pack",
        ],
        entrypoints: &[
            "layout_descriptor",
            "workspace_budget_table",
            "dense_linalg_workspace_cache_pack",
        ],
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        reference_profile: "matlab_linear_algebra_workflow_reference",
    },
    HalaDenseLinalgWorkflowContract {
        workflow_id: "decomposition_and_solver_strategy_configuration",
        display_name: "Decomposition And Solver Strategy Configuration",
        status: "public",
        required_objects: &[
            "matrix_property_archive",
            "workspace_budget_table",
            "result_validation_report",
        ],
        outputs: &[
            "linear_algebra_result_object_package/result_object_pack",
            "decomposition_workspace_cache_package/workspace_cache_pack",
            "sparse_tensor_regression_example_package/dense_linalg_sample_pack",
        ],
        entrypoints: &[
            "workspace_budget_table",
            "result_validation_report",
            "dense_linalg_acceptance_report",
            "dense_linalg_workspace_entry",
        ],
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        reference_profile: "eigen_blas_lapack_capability_threshold",
    },
];

pub const HALA_DENSE_LINALG_CAPABILITY_CONTRACTS: [HalaDenseLinalgCapabilityContract; 10] = [
    HalaDenseLinalgCapabilityContract {
        capability_id: "matrix_property_archive",
        display_name: "Matrix Property Archive",
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        current_stage: "foundation_freeze",
        promotion_stage: "foundation_freeze",
        status: "frozen_public_contract",
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        shared_foundation_dependencies: &[
            "runtime.error_model",
            "array.tensor_sparse_container",
        ],
        whole_machine_entry_required: true,
        notes: "Freeze matrix semantics before expanding decomposition coverage.",
    },
    HalaDenseLinalgCapabilityContract {
        capability_id: "layout_descriptor",
        display_name: "Layout Descriptor",
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        current_stage: "foundation_freeze",
        promotion_stage: "foundation_freeze",
        status: "frozen_public_contract",
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "dense_sparse_preparation_loading",
        ],
        shared_foundation_dependencies: &[
            "runtime.error_model",
            "array.tensor_sparse_container",
        ],
        whole_machine_entry_required: true,
        notes: "Use one frozen layout contract for dense, tensor, and sparse-materialized loading routes.",
    },
    HalaDenseLinalgCapabilityContract {
        capability_id: "workspace_budget_table",
        display_name: "Workspace Budget Table",
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        current_stage: "foundation_freeze",
        promotion_stage: "foundation_freeze",
        status: "frozen_public_contract",
        workflow_lanes: &[
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        shared_foundation_dependencies: &[
            "runtime.error_model",
            "memory.object_pool",
        ],
        whole_machine_entry_required: true,
        notes: "Budget semantics are frozen before any AVX2, AVX-512, or CUDA lane becomes a mainline promise.",
    },
    HalaDenseLinalgCapabilityContract {
        capability_id: "result_validation_report",
        display_name: "Result Validation Report",
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        current_stage: "foundation_freeze",
        promotion_stage: "foundation_freeze",
        status: "frozen_public_contract",
        workflow_lanes: &["decomposition_and_solver_strategy_configuration"],
        shared_foundation_dependencies: &[
            "runtime.error_model",
            "numeric.special_function_core",
        ],
        whole_machine_entry_required: true,
        notes: "One validation vocabulary is reused for dense kernels, bridge checks, and formal acceptance.",
    },
    HalaDenseLinalgCapabilityContract {
        capability_id: "dense_linalg_workspace_entry",
        display_name: "Dense Linalg Workspace Entry",
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        current_stage: "foundation_freeze",
        promotion_stage: "foundation_freeze",
        status: "frozen_public_contract",
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        shared_foundation_dependencies: &[
            "runtime.error_model",
            "memory.object_pool",
            "array.tensor_sparse_container",
        ],
        whole_machine_entry_required: true,
        notes: "Whole-machine entry must stay frozen so desktop, scheduler, and project routes do not drift.",
    },
    HalaDenseLinalgCapabilityContract {
        capability_id: "native_symmetric_eigh_path",
        display_name: "Native Symmetric Eigh Path",
        commitment: HalaDenseLinalgCommitmentLevel::InternalValidation,
        current_stage: "foundation_freeze",
        promotion_stage: "first_usable_capability",
        status: "internal_validation_only",
        workflow_lanes: &["decomposition_and_solver_strategy_configuration"],
        shared_foundation_dependencies: &[
            "runtime.error_model",
            "numeric.special_function_core",
        ],
        whole_machine_entry_required: false,
        notes: "Keep the symmetric-real native lane behind validation until it owns a frozen acceptance pack and result interpretation path.",
    },
    HalaDenseLinalgCapabilityContract {
        capability_id: "native_general_eig_path",
        display_name: "Native General Eig Path",
        commitment: HalaDenseLinalgCommitmentLevel::InternalValidation,
        current_stage: "foundation_freeze",
        promotion_stage: "cross_module_collaboration",
        status: "internal_validation_only",
        workflow_lanes: &["decomposition_and_solver_strategy_configuration"],
        shared_foundation_dependencies: &[
            "runtime.error_model",
            "numeric.special_function_core",
        ],
        whole_machine_entry_required: false,
        notes: "Do not promote nonsymmetric eig until contracts, diagnostics, and migration semantics are aligned with the shared runtime.",
    },
    HalaDenseLinalgCapabilityContract {
        capability_id: "avx2_small_matrix_lane",
        display_name: "AVX2 Small Matrix Lane",
        commitment: HalaDenseLinalgCommitmentLevel::InternalValidation,
        current_stage: "foundation_freeze",
        promotion_stage: "performance_closure",
        status: "internal_validation_only",
        workflow_lanes: &[
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        shared_foundation_dependencies: &[
            "memory.object_pool",
            "runtime.error_model",
        ],
        whole_machine_entry_required: false,
        notes: "Hardware lanes stay as evaluation assets until they beat the frozen user-facing budgets.",
    },
    HalaDenseLinalgCapabilityContract {
        capability_id: "avx512_dense_factor_lane",
        display_name: "AVX-512 Dense Factor Lane",
        commitment: HalaDenseLinalgCommitmentLevel::InternalValidation,
        current_stage: "foundation_freeze",
        promotion_stage: "performance_closure",
        status: "internal_validation_only",
        workflow_lanes: &["decomposition_and_solver_strategy_configuration"],
        shared_foundation_dependencies: &[
            "memory.object_pool",
            "runtime.error_model",
        ],
        whole_machine_entry_required: false,
        notes: "AVX-512 promotion requires stable wins on decomposition throughput without changing frozen result semantics.",
    },
    HalaDenseLinalgCapabilityContract {
        capability_id: "cuda_tensor_contraction_lane",
        display_name: "CUDA Tensor Contraction Lane",
        commitment: HalaDenseLinalgCommitmentLevel::InternalValidation,
        current_stage: "foundation_freeze",
        promotion_stage: "performance_closure",
        status: "internal_validation_only",
        workflow_lanes: &[
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        shared_foundation_dependencies: &[
            "memory.object_pool",
            "array.tensor_sparse_container",
            "runtime.error_model",
        ],
        whole_machine_entry_required: false,
        notes: "CUDA remains an evaluation lane until tensor contraction and sparse batch handling improve real workflow latency.",
    },
];

pub const HALA_DENSE_LINALG_ACCEPTANCE_GATES: [HalaDenseLinalgAcceptanceGate; 9] = [
    HalaDenseLinalgAcceptanceGate {
        gate_id: "public_entrypoint_coverage",
        dimension: HalaDenseLinalgGateDimension::FunctionalCompleteness,
        metric_id: "public_entrypoint_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &[
            "dense_linalg_formal_objects",
            "dense_linalg_workflow_contracts",
            "dense_linalg_foundation_readiness",
            "desktop_shell.workspace/dense_linalg_workspace_entry",
        ],
    },
    HalaDenseLinalgAcceptanceGate {
        gate_id: "formal_object_coverage",
        dimension: HalaDenseLinalgGateDimension::FunctionalCompleteness,
        metric_id: "formal_object_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &[
            "linear_algebra_result_object_package/matrix_property_archive",
            "linear_algebra_result_object_package/layout_descriptor",
            "decomposition_workspace_cache_package/workspace_budget_table",
            "linear_algebra_result_object_package/result_validation_report",
        ],
    },
    HalaDenseLinalgAcceptanceGate {
        gate_id: "workflow_contract_coverage",
        dimension: HalaDenseLinalgGateDimension::FunctionalCompleteness,
        metric_id: "required_workflow_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &[
            "matrix_tensor_object_modeling",
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
    },
    HalaDenseLinalgAcceptanceGate {
        gate_id: "public_template_and_task_coverage",
        dimension: HalaDenseLinalgGateDimension::FunctionalCompleteness,
        metric_id: "public_template_example_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &[
            "teaching_samples/dense_linalg_foundation_sample",
            "research_samples/decomposition_system_reproduction",
            "public_samples/loading_and_strategy_sample",
            "rsrc/hala-linalg/assets/dense_linalg_task_sheet.jsonl",
        ],
    },
    HalaDenseLinalgAcceptanceGate {
        gate_id: "public_task_sheet_coverage",
        dimension: HalaDenseLinalgGateDimension::FunctionalCompleteness,
        metric_id: "public_task_sheet_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &["rsrc/hala-linalg/assets/dense_linalg_task_sheet.jsonl"],
    },
    HalaDenseLinalgAcceptanceGate {
        gate_id: "public_acceptance_case_pass",
        dimension: HalaDenseLinalgGateDimension::NumericalStability,
        metric_id: "public_acceptance_case_pass_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &["sparse_tensor_regression_example_package/acceptance_report"],
    },
    HalaDenseLinalgAcceptanceGate {
        gate_id: "validation_metric_ceiling",
        dimension: HalaDenseLinalgGateDimension::NumericalStability,
        metric_id: "max_public_validation_ratio",
        comparator: "<=",
        threshold: 1.0,
        unit: "threshold_ratio",
        evidence_assets: &["linear_algebra_result_object_package/result_validation_report"],
    },
    HalaDenseLinalgAcceptanceGate {
        gate_id: "workspace_budget_peak_bound",
        dimension: HalaDenseLinalgGateDimension::PerformanceCeiling,
        metric_id: "max_public_peak_workspace_bytes",
        comparator: "<=",
        threshold: 262_144.0,
        unit: "bytes",
        evidence_assets: &[
            "decomposition_workspace_cache_package/workspace_cache_pack",
            "performance_profiles/hardware_promotion_evaluation",
        ],
    },
    HalaDenseLinalgAcceptanceGate {
        gate_id: "workspace_budget_recommended_bound",
        dimension: HalaDenseLinalgGateDimension::PerformanceCeiling,
        metric_id: "max_public_recommended_workspace_bytes",
        comparator: "<=",
        threshold: 131_072.0,
        unit: "bytes",
        evidence_assets: &[
            "decomposition_workspace_cache_package/workspace_cache_pack",
            "performance_profiles/hardware_promotion_evaluation",
            "foundation_readiness/dense_linalg_foundation_readiness",
        ],
    },
];

pub const HALA_DENSE_LINALG_TASK_SHEET: [HalaDenseLinalgTaskSheetEntry; 3] = [
    HalaDenseLinalgTaskSheetEntry {
        task_id: "task.dense_linalg.teaching.001",
        title: "Dense Linalg Teaching Sample",
        scenario: "dense_linalg_teaching_sample",
        primary_role: "linear_algebra_application_researcher",
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "decomposition_and_solver_strategy_configuration",
        ],
        operations: &["lu"],
        asset_paths: &[
            "teaching_samples/dense_linalg_foundation_sample",
            "linear_algebra_result_object_package/result_object_pack/dense_teaching_lu_3x3",
            "linear_algebra_result_object_package/workflow_bundle/dense_teaching_lu_3x3.matrix_tensor_object_modeling",
            "linear_algebra_result_object_package/workflow_bundle/dense_teaching_lu_3x3.decomposition_and_solver_strategy_configuration",
            "decomposition_workspace_cache_package/workspace_cache_pack/dense_teaching_lu_3x3",
        ],
        required_outputs: &[
            "matrix_property_archive",
            "layout_descriptor",
            "workspace_budget_table",
            "result_validation_report",
            "dense_linalg_result_object_pack",
            "dense_linalg_workflow_bundle",
        ],
        acceptance_case_ids: &["dense_teaching_lu_3x3"],
        status: "public",
        public: true,
        version_tag: "dense-linalg-task-sheet.v1",
    },
    HalaDenseLinalgTaskSheetEntry {
        task_id: "task.dense_linalg.research.001",
        title: "QR Cholesky LDL SVD Eigh Research Reproduction",
        scenario: "decomposition_system_reproduction",
        primary_role: "linear_algebra_domain_algorithm_engineer",
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "decomposition_and_solver_strategy_configuration",
        ],
        operations: &["qr", "cholesky", "ldl", "svd", "eigh"],
        asset_paths: &[
            "research_samples/decomposition_system_reproduction",
            "linear_algebra_result_object_package/workflow_bundle",
            "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_research_qr_hilbert_4",
            "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_research_cholesky_spd_4",
            "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_research_ldl_indefinite_3",
            "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_research_svd_rank_drop_4x3",
            "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_research_eigh_symmetric_3",
        ],
        required_outputs: &[
            "dense_linalg_result_object_pack",
            "dense_linalg_workflow_bundle",
            "dense_linalg_workspace_cache_pack",
            "dense_linalg_acceptance_report",
        ],
        acceptance_case_ids: &[
            "dense_research_qr_hilbert_4",
            "dense_research_cholesky_spd_4",
            "dense_research_ldl_indefinite_3",
            "dense_research_svd_rank_drop_4x3",
            "dense_research_eigh_symmetric_3",
        ],
        status: "public",
        public: true,
        version_tag: "dense-linalg-task-sheet.v3",
    },
    HalaDenseLinalgTaskSheetEntry {
        task_id: "task.dense_linalg.loading.001",
        title: "Dense Loading And Strategy Sample",
        scenario: "dense_sparse_loading_and_strategy_sample",
        primary_role: "linear_algebra_application_researcher",
        workflow_lanes: &[
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        operations: &["solve", "lstsq"],
        asset_paths: &[
            "public_samples/loading_and_strategy_sample",
            "linear_algebra_result_object_package/result_object_pack/dense_loading_solve_rhs_bundle",
            "linear_algebra_result_object_package/result_object_pack/dense_loading_lstsq_tall_bundle",
            "linear_algebra_result_object_package/workflow_bundle",
            "desktop_shell.workspace/dense_linalg_workspace_entry",
        ],
        required_outputs: &[
            "layout_descriptor",
            "workspace_budget_table",
            "dense_linalg_workflow_bundle",
            "dense_linalg_workspace_cache_pack",
            "dense_linalg_workspace_entry",
        ],
        acceptance_case_ids: &[
            "dense_loading_solve_rhs_bundle",
            "dense_loading_lstsq_tall_bundle",
        ],
        status: "public",
        public: true,
        version_tag: "dense-linalg-task-sheet.v2",
    },
];

pub const HALA_DENSE_LINALG_TEMPLATE_ASSETS: [HalaDenseLinalgTemplateAsset; 4] = [
    HalaDenseLinalgTemplateAsset {
        template_id: "dense_linalg_teaching_sample",
        scenario: "Dense linalg teaching sample",
        workflow_id: "matrix_tensor_object_modeling",
        asset_path: "teaching_samples/dense_linalg_foundation_sample",
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        reference_profile: "matlab_linear_algebra_workflow_reference",
        public_example: true,
    },
    HalaDenseLinalgTemplateAsset {
        template_id: "dense_linalg_decomposition_research_reproduction",
        scenario: "QR Cholesky LDL SVD Eigh research reproduction",
        workflow_id: "decomposition_and_solver_strategy_configuration",
        asset_path: "research_samples/decomposition_system_reproduction",
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        reference_profile: "eigen_blas_lapack_capability_threshold",
        public_example: true,
    },
    HalaDenseLinalgTemplateAsset {
        template_id: "dense_linalg_loading_strategy_sample",
        scenario: "Dense and sparse loading strategy sample",
        workflow_id: "dense_sparse_preparation_loading",
        asset_path: "public_samples/loading_and_strategy_sample",
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        reference_profile: "matlab_linear_algebra_workflow_reference",
        public_example: true,
    },
    HalaDenseLinalgTemplateAsset {
        template_id: "dense_linalg_hardware_promotion_evaluation",
        scenario: "AVX2 AVX512 CUDA promotion evaluation",
        workflow_id: "decomposition_and_solver_strategy_configuration",
        asset_path: "performance_profiles/hardware_promotion_evaluation",
        commitment: HalaDenseLinalgCommitmentLevel::InternalValidation,
        reference_profile: "eigen_blas_lapack_capability_threshold",
        public_example: false,
    },
];

pub const HALA_DENSE_LINALG_STAGE_DELIVERABLES: [HalaDenseLinalgStageDeliverable; 8] = [
    HalaDenseLinalgStageDeliverable {
        deliverable_id: "foundation_freeze_manifest",
        deliverable_kind: "documentation",
        asset_path: "rsrc/hala-linalg/assets/dense_linalg_foundation_freeze.json",
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        stage: "foundation_freeze",
        summary: "Freeze formal objects, workflow contracts, acceptance gates, template assets, and bridge boundaries.",
        workflow_bindings: &[
            "matrix_tensor_object_modeling",
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        evidence_objects: &HALA_DENSE_LINALG_FROZEN_OBJECTS,
    },
    HalaDenseLinalgStageDeliverable {
        deliverable_id: "task_sheet_bundle",
        deliverable_kind: "public_example",
        asset_path: "rsrc/hala-linalg/assets/dense_linalg_task_sheet.jsonl",
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        stage: "foundation_freeze",
        summary: "Freeze teaching, loading, and research task sheets for the two target user roles.",
        workflow_bindings: &[
            "matrix_tensor_object_modeling",
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        evidence_objects: &[
            "matrix_property_archive",
            "workspace_budget_table",
            "result_validation_report",
        ],
    },
    HalaDenseLinalgStageDeliverable {
        deliverable_id: "result_object_package",
        deliverable_kind: "result_package",
        asset_path: "linear_algebra_result_object_package/result_object_pack",
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        stage: "foundation_freeze",
        summary: "Freeze the formal result package that carries the four dense-linalg foundation objects.",
        workflow_bindings: &[
            "matrix_tensor_object_modeling",
            "decomposition_and_solver_strategy_configuration",
        ],
        evidence_objects: &HALA_DENSE_LINALG_FROZEN_OBJECTS,
    },
    HalaDenseLinalgStageDeliverable {
        deliverable_id: "workflow_bundle_package",
        deliverable_kind: "workflow_bundle",
        asset_path: "linear_algebra_result_object_package/workflow_bundle",
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        stage: "foundation_freeze",
        summary: "Freeze the formal workflow bundle routes that connect frozen dense-linalg objects to modeling, loading, and strategy execution.",
        workflow_bindings: &[
            "matrix_tensor_object_modeling",
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        evidence_objects: &HALA_DENSE_LINALG_FROZEN_OBJECTS,
    },
    HalaDenseLinalgStageDeliverable {
        deliverable_id: "workspace_cache_package",
        deliverable_kind: "cache_package",
        asset_path: "decomposition_workspace_cache_package/workspace_cache_pack",
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        stage: "foundation_freeze",
        summary: "Freeze the decomposition workspace cache package aligned to the shared allocator and object pool.",
        workflow_bindings: &[
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        evidence_objects: &[
            "layout_descriptor",
            "workspace_budget_table",
            "result_validation_report",
        ],
    },
    HalaDenseLinalgStageDeliverable {
        deliverable_id: "acceptance_report_bundle",
        deliverable_kind: "acceptance",
        asset_path: "sparse_tensor_regression_example_package/acceptance_report",
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        stage: "foundation_freeze",
        summary: "Freeze acceptance evidence spanning functionality, numerical stability, and performance ceilings.",
        workflow_bindings: &["decomposition_and_solver_strategy_configuration"],
        evidence_objects: &["workspace_budget_table", "result_validation_report"],
    },
    HalaDenseLinalgStageDeliverable {
        deliverable_id: "foundation_readiness_bundle",
        deliverable_kind: "stage_readiness",
        asset_path: "foundation_readiness/dense_linalg_foundation_readiness",
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        stage: "foundation_freeze",
        summary: "Freeze the promotion-readiness checklist that measures public entrypoints, bridge exit plans, and workspace budget ceilings before first usable capability promotion.",
        workflow_bindings: &[
            "matrix_tensor_object_modeling",
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        evidence_objects: &HALA_DENSE_LINALG_FROZEN_OBJECTS,
    },
    HalaDenseLinalgStageDeliverable {
        deliverable_id: "workspace_entry_bundle",
        deliverable_kind: "integration",
        asset_path: "desktop_shell.workspace/dense_linalg_workspace_entry",
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
        stage: "foundation_freeze",
        summary: "Freeze the whole-machine workspace entry that carries regression samples into desktop, scheduler, and project integration routes.",
        workflow_bindings: &[
            "matrix_tensor_object_modeling",
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        evidence_objects: &HALA_DENSE_LINALG_FROZEN_OBJECTS,
    },
];

pub const HALA_DENSE_LINALG_SHARED_WRITEBACK_ITEMS: [HalaDenseLinalgSharedWritebackItem; 4] = [
    HalaDenseLinalgSharedWritebackItem {
        item_id: "writeback.matrix_property_archive_contract",
        item_kind: "formal_object_contract",
        destination_asset: "02_shared_foundation/frozen_dense_matrix_contracts",
        shared_foundation_area: "array.tensor_sparse_container",
        source_assets: &[
            "linear_algebra_result_object_package/matrix_property_archive",
            "rsrc/hala-linalg/assets/dense_linalg_foundation_freeze.json",
        ],
        reused_by_workflows: &[
            "matrix_tensor_object_modeling",
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        freeze_requirement: "Any matrix property or tag reused across dense, sparse-materialized, and tensor modeling routes must be written back to 02 before capability expansion.",
    },
    HalaDenseLinalgSharedWritebackItem {
        item_id: "writeback.layout_descriptor_and_sparse_materialization_diagnostics",
        item_kind: "diagnostic_contract",
        destination_asset: "02_shared_foundation/layout_and_loading_diagnostics",
        shared_foundation_area: "runtime.error_model",
        source_assets: &[
            "linear_algebra_result_object_package/layout_descriptor",
            "public_samples/loading_and_strategy_sample",
        ],
        reused_by_workflows: &[
            "matrix_tensor_object_modeling",
            "dense_sparse_preparation_loading",
        ],
        freeze_requirement: "Sparse-to-dense loading diagnostics and layout descriptors must stay on the unified error model and cannot fork private dense-only tags.",
    },
    HalaDenseLinalgSharedWritebackItem {
        item_id: "writeback.workspace_allocator_budget_templates",
        item_kind: "workspace_template",
        destination_asset: "02_shared_foundation/workspace_allocator_budget_templates",
        shared_foundation_area: "memory.object_pool",
        source_assets: &[
            "decomposition_workspace_cache_package/workspace_budget_table",
            "decomposition_workspace_cache_package/workspace_cache_pack",
        ],
        reused_by_workflows: &[
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        freeze_requirement: "Reusable workspace groups and budget vocabulary must be shared with the allocator/object-pool baseline instead of staying private to dense linalg.",
    },
    HalaDenseLinalgSharedWritebackItem {
        item_id: "writeback.validation_threshold_templates",
        item_kind: "acceptance_template",
        destination_asset: "02_shared_foundation/result_validation_threshold_templates",
        shared_foundation_area: "runtime.error_model",
        source_assets: &[
            "linear_algebra_result_object_package/result_validation_report",
            "sparse_tensor_regression_example_package/acceptance_report",
        ],
        reused_by_workflows: &["decomposition_and_solver_strategy_configuration"],
        freeze_requirement: "Validation thresholds and diagnostic payloads that survive long-term regression must be promoted to the shared foundation template set.",
    },
];

pub const HALA_DENSE_LINALG_WORKSPACE_ROUTES: [HalaDenseLinalgWorkspaceRoute; 3] = [
    HalaDenseLinalgWorkspaceRoute {
        route_id: "dense_linalg.desktop_workspace_entry",
        target: "unified_desktop_shell_workspace",
        entry_target: "hala.workspace.dense_linalg",
        package_id: "linear_algebra_result_object_package/result_object_pack",
        required_objects: &HALA_DENSE_LINALG_FROZEN_OBJECTS,
        diagnostic_tags: &[
            "workspace_entry_ready",
            "formal_objects_frozen",
            "public_mainline",
        ],
    },
    HalaDenseLinalgWorkspaceRoute {
        route_id: "dense_linalg.task_scheduler_entry",
        target: "unified_task_scheduler",
        entry_target: "hala.scheduler.dense_linalg",
        package_id: "decomposition_workspace_cache_package/workspace_cache_pack",
        required_objects: &HALA_DENSE_LINALG_FROZEN_OBJECTS,
        diagnostic_tags: &[
            "scheduler_entry_ready",
            "formal_objects_frozen",
            "public_mainline",
        ],
    },
    HalaDenseLinalgWorkspaceRoute {
        route_id: "dense_linalg.project_space_entry",
        target: "unified_project_engineering_space",
        entry_target: "hala.project.dense_linalg",
        package_id: "sparse_tensor_regression_example_package/dense_linalg_sample_pack",
        required_objects: &HALA_DENSE_LINALG_FROZEN_OBJECTS,
        diagnostic_tags: &[
            "project_entry_ready",
            "public_sample_ready",
            "public_mainline",
        ],
    },
];

pub const HALA_DENSE_LINALG_EXTERNAL_BRIDGES: [HalaDenseLinalgExternalBridgePlan; 4] = [
    HalaDenseLinalgExternalBridgePlan {
        bridge_id: "matlab_linear_algebra_workflow_reference",
        reference_project: "MATLAB Linear Algebra",
        scope: &[
            "workflow organization",
            "acceptance threshold comparison",
            "migration explanation",
        ],
        active_stage: "foundation_freeze",
        replacement_stage: "first_usable_capability",
        replacement_plan: "retain MATLAB only as workflow-organization and migration reference while teaching, loading, and strategy workflows move to self-owned result packs, workspace cache packs, and workspace entry routes",
        exit_condition: "teaching sample, loading sample, and QR Cholesky LDL SVD Eigh research reproduction all run end-to-end with self-owned result packs and workspace entry",
        commitment: HalaDenseLinalgCommitmentLevel::PublicMainline,
    },
    HalaDenseLinalgExternalBridgePlan {
        bridge_id: "eigen_template_reference",
        reference_project: "Eigen",
        scope: &[
            "capability bar",
            "template reference",
            "result interpretation threshold",
        ],
        active_stage: "foundation_freeze",
        replacement_stage: "cross_module_collaboration",
        replacement_plan: "internalize kernel templates, decomposition object semantics, and validation interpretation until Eigen notes are no longer required outside capability benchmarking",
        exit_condition: "dense-linalg kernel templates, object semantics, and validation reports no longer depend on transient Eigen comparison notes",
        commitment: HalaDenseLinalgCommitmentLevel::InternalValidation,
    },
    HalaDenseLinalgExternalBridgePlan {
        bridge_id: "blas_lapack_result_interpretation_reference",
        reference_project: "BLAS LAPACK",
        scope: &[
            "capability bar",
            "result interpretation threshold",
            "workspace budgeting comparison",
        ],
        active_stage: "foundation_freeze",
        replacement_stage: "performance_closure",
        replacement_plan: "convert BLAS and LAPACK comparisons into self-owned workspace budget baselines and result-interpretation thresholds before closing the performance lane",
        exit_condition: "workspace budgets, validation metrics, and hardware promotion decisions are frozen with self-owned baselines and no temporary bridge clauses remain",
        commitment: HalaDenseLinalgCommitmentLevel::InternalValidation,
    },
    HalaDenseLinalgExternalBridgePlan {
        bridge_id: "numpy_runtime_fallback_bridge",
        reference_project: "NumPy Linear Algebra",
        scope: &[
            "temporary dense runtime fallback",
            "direct reference validation",
            "disabled native path continuity",
        ],
        active_stage: "foundation_freeze",
        replacement_stage: "cross_module_collaboration",
        replacement_plan: "restrict NumPy to parity validation and non-promoted fallback lanes while self-owned dense kernels take over the public mainline entrypoints and whole-machine workspace route",
        exit_condition: "public dense-linalg mainline entrypoints resolve through self-owned kernels or frozen internal reference wrappers and NumPy no longer owns the default control flow of the promoted runtime path",
        commitment: HalaDenseLinalgCommitmentLevel::InternalValidation,
    },
];

pub const HALA_DENSE_LINALG_EXTERNAL_BRIDGE_POLICY: [HalaDenseLinalgExternalBridgePolicy; 5] = [
    HalaDenseLinalgExternalBridgePolicy {
        bridge_key: "matlab_linear_algebra",
        policy: "workflow_reference_only",
    },
    HalaDenseLinalgExternalBridgePolicy {
        bridge_key: "eigen",
        policy: "capability_bar_and_template_reference_only",
    },
    HalaDenseLinalgExternalBridgePolicy {
        bridge_key: "numpy",
        policy: "temporary_runtime_fallback_and_validation_only",
    },
    HalaDenseLinalgExternalBridgePolicy {
        bridge_key: "blas",
        policy: "capability_bar_and_result_interpretation_reference_only",
    },
    HalaDenseLinalgExternalBridgePolicy {
        bridge_key: "lapack",
        policy: "capability_bar_and_result_interpretation_reference_only",
    },
];

pub const HALA_DENSE_LINALG_REGRESSION_SAMPLES: [HalaDenseLinalgRegressionSampleContract; 8] = [
    HalaDenseLinalgRegressionSampleContract {
        sample_id: "dense_teaching_lu_3x3",
        operation: "lu",
        scenario: "dense teaching sample for LU factorization",
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "decomposition_and_solver_strategy_configuration",
        ],
        reference_profile: "matlab_linear_algebra_workflow_reference",
        public_sample: true,
        result_asset_path: "linear_algebra_result_object_package/result_object_pack/dense_teaching_lu_3x3",
        cache_asset_path: "decomposition_workspace_cache_package/workspace_cache_pack/dense_teaching_lu_3x3",
        regression_asset_path: "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_teaching_lu_3x3",
    },
    HalaDenseLinalgRegressionSampleContract {
        sample_id: "dense_research_qr_hilbert_4",
        operation: "qr",
        scenario: "Hilbert QR stability regression for research reproduction",
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "decomposition_and_solver_strategy_configuration",
        ],
        reference_profile: "eigen_blas_lapack_capability_threshold",
        public_sample: true,
        result_asset_path: "linear_algebra_result_object_package/result_object_pack/dense_research_qr_hilbert_4",
        cache_asset_path: "decomposition_workspace_cache_package/workspace_cache_pack/dense_research_qr_hilbert_4",
        regression_asset_path: "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_research_qr_hilbert_4",
    },
    HalaDenseLinalgRegressionSampleContract {
        sample_id: "dense_research_cholesky_spd_4",
        operation: "cholesky",
        scenario: "SPD factorization baseline for Cholesky workflow",
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "decomposition_and_solver_strategy_configuration",
        ],
        reference_profile: "eigen_blas_lapack_capability_threshold",
        public_sample: true,
        result_asset_path: "linear_algebra_result_object_package/result_object_pack/dense_research_cholesky_spd_4",
        cache_asset_path: "decomposition_workspace_cache_package/workspace_cache_pack/dense_research_cholesky_spd_4",
        regression_asset_path: "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_research_cholesky_spd_4",
    },
    HalaDenseLinalgRegressionSampleContract {
        sample_id: "dense_research_ldl_indefinite_3",
        operation: "ldl",
        scenario: "symmetric-indefinite LDL regression sample for the promoted dense decomposition surface",
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "decomposition_and_solver_strategy_configuration",
        ],
        reference_profile: "eigen_blas_lapack_capability_threshold",
        public_sample: true,
        result_asset_path: "linear_algebra_result_object_package/result_object_pack/dense_research_ldl_indefinite_3",
        cache_asset_path: "decomposition_workspace_cache_package/workspace_cache_pack/dense_research_ldl_indefinite_3",
        regression_asset_path: "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_research_ldl_indefinite_3",
    },
    HalaDenseLinalgRegressionSampleContract {
        sample_id: "dense_research_svd_rank_drop_4x3",
        operation: "svd",
        scenario: "rank-deficient SVD regression sample",
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "decomposition_and_solver_strategy_configuration",
        ],
        reference_profile: "eigen_blas_lapack_capability_threshold",
        public_sample: true,
        result_asset_path: "linear_algebra_result_object_package/result_object_pack/dense_research_svd_rank_drop_4x3",
        cache_asset_path: "decomposition_workspace_cache_package/workspace_cache_pack/dense_research_svd_rank_drop_4x3",
        regression_asset_path: "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_research_svd_rank_drop_4x3",
    },
    HalaDenseLinalgRegressionSampleContract {
        sample_id: "dense_research_eigh_symmetric_3",
        operation: "eigh",
        scenario: "symmetric-real eigh regression sample for the promoted dense decomposition surface",
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "decomposition_and_solver_strategy_configuration",
        ],
        reference_profile: "eigen_blas_lapack_capability_threshold",
        public_sample: true,
        result_asset_path: "linear_algebra_result_object_package/result_object_pack/dense_research_eigh_symmetric_3",
        cache_asset_path: "decomposition_workspace_cache_package/workspace_cache_pack/dense_research_eigh_symmetric_3",
        regression_asset_path: "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_research_eigh_symmetric_3",
    },
    HalaDenseLinalgRegressionSampleContract {
        sample_id: "dense_loading_solve_rhs_bundle",
        operation: "solve",
        scenario: "dense solve sample shared with loading and strategy workflows",
        workflow_lanes: &[
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        reference_profile: "matlab_linear_algebra_workflow_reference",
        public_sample: true,
        result_asset_path: "linear_algebra_result_object_package/result_object_pack/dense_loading_solve_rhs_bundle",
        cache_asset_path: "decomposition_workspace_cache_package/workspace_cache_pack/dense_loading_solve_rhs_bundle",
        regression_asset_path: "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_loading_solve_rhs_bundle",
    },
    HalaDenseLinalgRegressionSampleContract {
        sample_id: "dense_loading_lstsq_tall_bundle",
        operation: "lstsq",
        scenario: "dense least-squares sample shared with loading and strategy workflows",
        workflow_lanes: &[
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        reference_profile: "matlab_linear_algebra_workflow_reference",
        public_sample: true,
        result_asset_path: "linear_algebra_result_object_package/result_object_pack/dense_loading_lstsq_tall_bundle",
        cache_asset_path: "decomposition_workspace_cache_package/workspace_cache_pack/dense_loading_lstsq_tall_bundle",
        regression_asset_path: "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_loading_lstsq_tall_bundle",
    },
];

pub const HALA_DENSE_LINALG_ACCEPTANCE_CASES: [HalaDenseLinalgAcceptanceCase; 8] = [
    HalaDenseLinalgAcceptanceCase {
        case_id: "dense_teaching_lu_3x3",
        stage: "foundation_freeze",
        scenario: "dense teaching sample for LU factorization",
        operation: "lu",
        matrix: &[&[2.0, 1.0, 1.0], &[4.0, -6.0, 0.0], &[-2.0, 7.0, 2.0]],
        rhs: None,
        expected_tags: &["square"],
        thresholds: &[HalaDenseLinalgAcceptanceThreshold {
            metric_id: "reconstruction_error",
            threshold: 1.0e-8,
        }],
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "decomposition_and_solver_strategy_configuration",
        ],
        public: true,
        matrix_input_kind: "dense",
        rhs_input_kind: None,
        reference_profile: Some("matlab_linear_algebra_workflow_reference"),
    },
    HalaDenseLinalgAcceptanceCase {
        case_id: "dense_research_qr_hilbert_4",
        stage: "foundation_freeze",
        scenario: "Hilbert QR stability regression for research reproduction",
        operation: "qr",
        matrix: &[
            &[1.0, 0.5, 0.3333333333333333, 0.25],
            &[0.5, 0.3333333333333333, 0.25, 0.2],
            &[0.3333333333333333, 0.25, 0.2, 0.1666666666666667],
            &[0.25, 0.2, 0.1666666666666667, 0.1428571428571429],
        ],
        rhs: None,
        expected_tags: &["square", "symmetric"],
        thresholds: &[
            HalaDenseLinalgAcceptanceThreshold {
                metric_id: "reconstruction_error",
                threshold: 1.0e-8,
            },
            HalaDenseLinalgAcceptanceThreshold {
                metric_id: "orthogonality_error",
                threshold: 1.0e-8,
            },
        ],
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "decomposition_and_solver_strategy_configuration",
        ],
        public: true,
        matrix_input_kind: "dense",
        rhs_input_kind: None,
        reference_profile: Some("eigen_blas_lapack_capability_threshold"),
    },
    HalaDenseLinalgAcceptanceCase {
        case_id: "dense_research_cholesky_spd_4",
        stage: "foundation_freeze",
        scenario: "SPD factorization baseline for Cholesky workflow",
        operation: "cholesky",
        matrix: &[
            &[4.0, 1.0, 0.0, 0.0],
            &[1.0, 4.0, 1.0, 0.0],
            &[0.0, 1.0, 4.0, 1.0],
            &[0.0, 0.0, 1.0, 3.0],
        ],
        rhs: None,
        expected_tags: &["square", "symmetric", "positive_definite"],
        thresholds: &[HalaDenseLinalgAcceptanceThreshold {
            metric_id: "reconstruction_error",
            threshold: 1.0e-8,
        }],
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "decomposition_and_solver_strategy_configuration",
        ],
        public: true,
        matrix_input_kind: "dense",
        rhs_input_kind: None,
        reference_profile: Some("eigen_blas_lapack_capability_threshold"),
    },
    HalaDenseLinalgAcceptanceCase {
        case_id: "dense_research_ldl_indefinite_3",
        stage: "foundation_freeze",
        scenario: "symmetric-indefinite LDL regression sample for the promoted dense decomposition surface",
        operation: "ldl",
        matrix: &[&[2.0, 1.0, 0.0], &[1.0, 0.0, 1.0], &[0.0, 1.0, 2.0]],
        rhs: None,
        expected_tags: &["square", "symmetric"],
        thresholds: &[
            HalaDenseLinalgAcceptanceThreshold {
                metric_id: "reconstruction_error",
                threshold: 1.0e-8,
            },
            HalaDenseLinalgAcceptanceThreshold {
                metric_id: "lower_unit_diagonal_error",
                threshold: 1.0e-10,
            },
            HalaDenseLinalgAcceptanceThreshold {
                metric_id: "triangular_error",
                threshold: 1.0e-10,
            },
        ],
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "decomposition_and_solver_strategy_configuration",
        ],
        public: true,
        matrix_input_kind: "dense",
        rhs_input_kind: None,
        reference_profile: Some("eigen_blas_lapack_capability_threshold"),
    },
    HalaDenseLinalgAcceptanceCase {
        case_id: "dense_research_svd_rank_drop_4x3",
        stage: "foundation_freeze",
        scenario: "rank-deficient SVD regression sample",
        operation: "svd",
        matrix: &[
            &[1.0, 2.0, 3.0],
            &[2.0, 4.0, 6.0],
            &[1.0, 1.0, 1.0],
            &[0.0, 1.0, 2.0],
        ],
        rhs: None,
        expected_tags: &["tall", "singular_or_rank_deficient"],
        thresholds: &[HalaDenseLinalgAcceptanceThreshold {
            metric_id: "reconstruction_error",
            threshold: 1.0e-8,
        }],
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "decomposition_and_solver_strategy_configuration",
        ],
        public: true,
        matrix_input_kind: "dense",
        rhs_input_kind: None,
        reference_profile: Some("eigen_blas_lapack_capability_threshold"),
    },
    HalaDenseLinalgAcceptanceCase {
        case_id: "dense_research_eigh_symmetric_3",
        stage: "foundation_freeze",
        scenario: "symmetric-real eigh regression sample for the promoted dense decomposition surface",
        operation: "eigh",
        matrix: &[&[4.0, 1.0, 0.5], &[1.0, 3.0, 0.25], &[0.5, 0.25, 2.0]],
        rhs: None,
        expected_tags: &["square", "symmetric", "positive_definite"],
        thresholds: &[
            HalaDenseLinalgAcceptanceThreshold {
                metric_id: "eigen_residual",
                threshold: 1.0e-8,
            },
            HalaDenseLinalgAcceptanceThreshold {
                metric_id: "vector_orthogonality_error",
                threshold: 1.0e-8,
            },
        ],
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "decomposition_and_solver_strategy_configuration",
        ],
        public: true,
        matrix_input_kind: "dense",
        rhs_input_kind: None,
        reference_profile: Some("eigen_blas_lapack_capability_threshold"),
    },
    HalaDenseLinalgAcceptanceCase {
        case_id: "dense_loading_solve_rhs_bundle",
        stage: "foundation_freeze",
        scenario: "dense solve sample shared with loading and strategy workflows",
        operation: "solve",
        matrix: &[&[3.0, 1.0], &[1.0, 2.0]],
        rhs: Some(&[9.0, 8.0]),
        expected_tags: &["square"],
        thresholds: &[HalaDenseLinalgAcceptanceThreshold {
            metric_id: "residual_norm",
            threshold: 1.0e-8,
        }],
        workflow_lanes: &[
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        public: true,
        matrix_input_kind: "dense",
        rhs_input_kind: None,
        reference_profile: Some("matlab_linear_algebra_workflow_reference"),
    },
    HalaDenseLinalgAcceptanceCase {
        case_id: "dense_loading_lstsq_tall_bundle",
        stage: "foundation_freeze",
        scenario: "sparse-materialized least-squares sample shared with loading and strategy workflows",
        operation: "lstsq",
        matrix: &[&[1.0, 0.0], &[1.0, 1.0], &[1.0, 2.0], &[1.0, 3.0]],
        rhs: Some(&[1.0, 3.0, 5.0, 7.0]),
        expected_tags: &["tall"],
        thresholds: &[HalaDenseLinalgAcceptanceThreshold {
            metric_id: "residual_norm",
            threshold: 1.0e-8,
        }],
        workflow_lanes: &[
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        public: true,
        matrix_input_kind: "sparse_csr_materialized",
        rhs_input_kind: None,
        reference_profile: Some("matlab_linear_algebra_workflow_reference"),
    },
];

pub const HALA_DENSE_LINALG_ACCEPTANCE_CASE_RESULTS: [HalaDenseLinalgAcceptanceCaseResult; 8] = [
    HalaDenseLinalgAcceptanceCaseResult {
        case_id: "dense_teaching_lu_3x3",
        operation: "lu",
        scenario: "dense teaching sample for LU factorization",
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "decomposition_and_solver_strategy_configuration",
        ],
        reference_profile: "matlab_linear_algebra_workflow_reference",
        public_case: true,
        passed: true,
        result_asset_path:
            "linear_algebra_result_object_package/result_object_pack/dense_teaching_lu_3x3",
        cache_asset_path:
            "decomposition_workspace_cache_package/workspace_cache_pack/dense_teaching_lu_3x3",
        regression_asset_path:
            "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_teaching_lu_3x3",
    },
    HalaDenseLinalgAcceptanceCaseResult {
        case_id: "dense_research_qr_hilbert_4",
        operation: "qr",
        scenario: "Hilbert QR stability regression for research reproduction",
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "decomposition_and_solver_strategy_configuration",
        ],
        reference_profile: "eigen_blas_lapack_capability_threshold",
        public_case: true,
        passed: true,
        result_asset_path:
            "linear_algebra_result_object_package/result_object_pack/dense_research_qr_hilbert_4",
        cache_asset_path:
            "decomposition_workspace_cache_package/workspace_cache_pack/dense_research_qr_hilbert_4",
        regression_asset_path:
            "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_research_qr_hilbert_4",
    },
    HalaDenseLinalgAcceptanceCaseResult {
        case_id: "dense_research_cholesky_spd_4",
        operation: "cholesky",
        scenario: "SPD factorization baseline for Cholesky workflow",
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "decomposition_and_solver_strategy_configuration",
        ],
        reference_profile: "eigen_blas_lapack_capability_threshold",
        public_case: true,
        passed: true,
        result_asset_path:
            "linear_algebra_result_object_package/result_object_pack/dense_research_cholesky_spd_4",
        cache_asset_path:
            "decomposition_workspace_cache_package/workspace_cache_pack/dense_research_cholesky_spd_4",
        regression_asset_path:
            "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_research_cholesky_spd_4",
    },
    HalaDenseLinalgAcceptanceCaseResult {
        case_id: "dense_research_ldl_indefinite_3",
        operation: "ldl",
        scenario: "symmetric-indefinite LDL regression sample for the promoted dense decomposition surface",
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "decomposition_and_solver_strategy_configuration",
        ],
        reference_profile: "eigen_blas_lapack_capability_threshold",
        public_case: true,
        passed: true,
        result_asset_path:
            "linear_algebra_result_object_package/result_object_pack/dense_research_ldl_indefinite_3",
        cache_asset_path:
            "decomposition_workspace_cache_package/workspace_cache_pack/dense_research_ldl_indefinite_3",
        regression_asset_path:
            "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_research_ldl_indefinite_3",
    },
    HalaDenseLinalgAcceptanceCaseResult {
        case_id: "dense_research_svd_rank_drop_4x3",
        operation: "svd",
        scenario: "rank-deficient SVD regression sample",
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "decomposition_and_solver_strategy_configuration",
        ],
        reference_profile: "eigen_blas_lapack_capability_threshold",
        public_case: true,
        passed: true,
        result_asset_path:
            "linear_algebra_result_object_package/result_object_pack/dense_research_svd_rank_drop_4x3",
        cache_asset_path:
            "decomposition_workspace_cache_package/workspace_cache_pack/dense_research_svd_rank_drop_4x3",
        regression_asset_path:
            "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_research_svd_rank_drop_4x3",
    },
    HalaDenseLinalgAcceptanceCaseResult {
        case_id: "dense_research_eigh_symmetric_3",
        operation: "eigh",
        scenario: "symmetric-real eigh regression sample for the promoted dense decomposition surface",
        workflow_lanes: &[
            "matrix_tensor_object_modeling",
            "decomposition_and_solver_strategy_configuration",
        ],
        reference_profile: "eigen_blas_lapack_capability_threshold",
        public_case: true,
        passed: true,
        result_asset_path:
            "linear_algebra_result_object_package/result_object_pack/dense_research_eigh_symmetric_3",
        cache_asset_path:
            "decomposition_workspace_cache_package/workspace_cache_pack/dense_research_eigh_symmetric_3",
        regression_asset_path:
            "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_research_eigh_symmetric_3",
    },
    HalaDenseLinalgAcceptanceCaseResult {
        case_id: "dense_loading_solve_rhs_bundle",
        operation: "solve",
        scenario: "dense solve sample shared with loading and strategy workflows",
        workflow_lanes: &[
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        reference_profile: "matlab_linear_algebra_workflow_reference",
        public_case: true,
        passed: true,
        result_asset_path:
            "linear_algebra_result_object_package/result_object_pack/dense_loading_solve_rhs_bundle",
        cache_asset_path:
            "decomposition_workspace_cache_package/workspace_cache_pack/dense_loading_solve_rhs_bundle",
        regression_asset_path:
            "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_loading_solve_rhs_bundle",
    },
    HalaDenseLinalgAcceptanceCaseResult {
        case_id: "dense_loading_lstsq_tall_bundle",
        operation: "lstsq",
        scenario: "dense least-squares sample shared with loading and strategy workflows",
        workflow_lanes: &[
            "dense_sparse_preparation_loading",
            "decomposition_and_solver_strategy_configuration",
        ],
        reference_profile: "matlab_linear_algebra_workflow_reference",
        public_case: true,
        passed: true,
        result_asset_path:
            "linear_algebra_result_object_package/result_object_pack/dense_loading_lstsq_tall_bundle",
        cache_asset_path:
            "decomposition_workspace_cache_package/workspace_cache_pack/dense_loading_lstsq_tall_bundle",
        regression_asset_path:
            "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_loading_lstsq_tall_bundle",
    },
];

pub const HALA_DENSE_LINALG_ACCEPTANCE_GATE_EVALUATIONS: [HalaDenseLinalgAcceptanceGateEvaluation;
    9] = [
    HalaDenseLinalgAcceptanceGateEvaluation {
        gate_id: "public_entrypoint_coverage",
        metric_id: "public_entrypoint_coverage_ratio",
        measured_value: 1.0,
        passed: true,
    },
    HalaDenseLinalgAcceptanceGateEvaluation {
        gate_id: "formal_object_coverage",
        metric_id: "formal_object_coverage_ratio",
        measured_value: 1.0,
        passed: true,
    },
    HalaDenseLinalgAcceptanceGateEvaluation {
        gate_id: "workflow_contract_coverage",
        metric_id: "required_workflow_coverage_ratio",
        measured_value: 1.0,
        passed: true,
    },
    HalaDenseLinalgAcceptanceGateEvaluation {
        gate_id: "public_template_and_task_coverage",
        metric_id: "public_template_example_ratio",
        measured_value: 1.0,
        passed: true,
    },
    HalaDenseLinalgAcceptanceGateEvaluation {
        gate_id: "public_task_sheet_coverage",
        metric_id: "public_task_sheet_ratio",
        measured_value: 1.0,
        passed: true,
    },
    HalaDenseLinalgAcceptanceGateEvaluation {
        gate_id: "public_acceptance_case_pass",
        metric_id: "public_acceptance_case_pass_ratio",
        measured_value: 1.0,
        passed: true,
    },
    HalaDenseLinalgAcceptanceGateEvaluation {
        gate_id: "validation_metric_ceiling",
        metric_id: "max_public_validation_ratio",
        measured_value: HALA_DENSE_LINALG_MAX_PUBLIC_VALIDATION_RATIO,
        passed: true,
    },
    HalaDenseLinalgAcceptanceGateEvaluation {
        gate_id: "workspace_budget_peak_bound",
        metric_id: "max_public_peak_workspace_bytes",
        measured_value: HALA_DENSE_LINALG_MAX_PUBLIC_PEAK_WORKSPACE_BYTES,
        passed: true,
    },
    HalaDenseLinalgAcceptanceGateEvaluation {
        gate_id: "workspace_budget_recommended_bound",
        metric_id: "max_public_recommended_workspace_bytes",
        measured_value: HALA_DENSE_LINALG_MAX_PUBLIC_RECOMMENDED_WORKSPACE_BYTES,
        passed: true,
    },
];

pub const HALA_DENSE_LINALG_FOUNDATION_CONTRACTS: HalaDenseLinalgFoundationContracts =
    HalaDenseLinalgFoundationContracts {
        packet: HALA_DENSE_LINALG_FOUNDATION_PACKET,
        stage: HalaDenseLinalgStage::FoundationFreeze,
        version_semantics: HALA_DENSE_LINALG_OBJECT_VERSION_TAG,
        frozen_objects: &HALA_DENSE_LINALG_FROZEN_OBJECTS,
        public_capabilities: &HALA_DENSE_LINALG_PUBLIC_CAPABILITIES,
        internal_validation_capabilities: &HALA_DENSE_LINALG_INTERNAL_VALIDATION_CAPABILITIES,
        runtime_alignment: &HALA_DENSE_LINALG_RUNTIME_ALIGNMENT,
        formal_objects: &HALA_DENSE_LINALG_FORMAL_OBJECTS,
        capability_contracts: &HALA_DENSE_LINALG_CAPABILITY_CONTRACTS,
        workflows: &HALA_DENSE_LINALG_WORKFLOWS,
        acceptance_gates: &HALA_DENSE_LINALG_ACCEPTANCE_GATES,
        task_sheet: &HALA_DENSE_LINALG_TASK_SHEET,
        template_assets: &HALA_DENSE_LINALG_TEMPLATE_ASSETS,
        stage_deliverables: &HALA_DENSE_LINALG_STAGE_DELIVERABLES,
        shared_writeback_items: &HALA_DENSE_LINALG_SHARED_WRITEBACK_ITEMS,
        workspace_entry_id: HALA_DENSE_LINALG_WORKSPACE_ENTRY_ID,
        workspace_entry_asset: HALA_DENSE_LINALG_WORKSPACE_ENTRY_ASSET,
        workspace_routes: &HALA_DENSE_LINALG_WORKSPACE_ROUTES,
        external_bridges: &HALA_DENSE_LINALG_EXTERNAL_BRIDGES,
        external_bridge_policy: &HALA_DENSE_LINALG_EXTERNAL_BRIDGE_POLICY,
        regression_samples: &HALA_DENSE_LINALG_REGRESSION_SAMPLES,
        task_ids: &HALA_DENSE_LINALG_TASK_IDS,
        integration_targets: &HALA_DENSE_LINALG_INTEGRATION_TARGETS,
        reference_profiles: &HALA_DENSE_LINALG_REFERENCE_PROFILES,
        asset_paths: &HALA_DENSE_LINALG_ASSET_PATHS,
        hardware_evaluation_lanes: &HALA_DENSE_LINALG_HARDWARE_EVALUATION_LANES,
    };

pub const HALA_DENSE_LINALG_FOUNDATION_READINESS: HalaDenseLinalgFoundationReadiness =
    HalaDenseLinalgFoundationReadiness {
        current_stage: HalaDenseLinalgStage::FoundationFreeze,
        promotion_target: HalaDenseLinalgStage::FirstUsableCapability,
        public_entrypoint_coverage_ratio: 1.0,
        formal_object_coverage_ratio: 1.0,
        required_workflow_coverage_ratio: 1.0,
        public_template_example_ratio: 1.0,
        public_task_sheet_ratio: 1.0,
        bridge_exit_coverage_ratio: 1.0,
        public_acceptance_case_pass_ratio: 1.0,
        max_public_validation_ratio: HALA_DENSE_LINALG_MAX_PUBLIC_VALIDATION_RATIO,
        max_public_peak_workspace_bytes: HALA_DENSE_LINALG_MAX_PUBLIC_PEAK_WORKSPACE_BYTES,
        max_public_recommended_workspace_bytes:
            HALA_DENSE_LINALG_MAX_PUBLIC_RECOMMENDED_WORKSPACE_BYTES,
        blocking_items: &[],
        promotion_ready: true,
        asset_path: "foundation_readiness/dense_linalg_foundation_readiness",
    };

pub const HALA_DENSE_LINALG_ACCEPTANCE_REPORT: HalaDenseLinalgAcceptanceReport =
    HalaDenseLinalgAcceptanceReport {
        version_tag: HALA_DENSE_LINALG_OBJECT_VERSION_TAG,
        report_id: "acceptance_report.dense_linalg_foundation",
        case_results: &HALA_DENSE_LINALG_ACCEPTANCE_CASE_RESULTS,
        gate_evaluations: &HALA_DENSE_LINALG_ACCEPTANCE_GATE_EVALUATIONS,
        public_case_count: 8,
        passed_case_count: 8,
        failed_case_ids: &[],
        passed: true,
        public_entrypoint_coverage_ratio: 1.0,
        formal_object_coverage_ratio: 1.0,
        required_workflow_coverage_ratio: 1.0,
        public_template_example_ratio: 1.0,
        public_task_sheet_ratio: 1.0,
        public_acceptance_case_pass_ratio: 1.0,
        max_public_validation_ratio: HALA_DENSE_LINALG_MAX_PUBLIC_VALIDATION_RATIO,
        max_public_peak_workspace_bytes: HALA_DENSE_LINALG_MAX_PUBLIC_PEAK_WORKSPACE_BYTES,
        max_public_recommended_workspace_bytes:
            HALA_DENSE_LINALG_MAX_PUBLIC_RECOMMENDED_WORKSPACE_BYTES,
        asset_path: HALA_DENSE_LINALG_ACCEPTANCE_REPORT_ASSET,
    };

pub fn hala_dense_linalg_foundation_json() -> &'static str {
    HALA_DENSE_LINALG_FOUNDATION_PACKET_JSON
}

pub fn hala_dense_linalg_task_sheet_jsonl() -> &'static str {
    HALA_DENSE_LINALG_TASK_SHEET_JSONL
}

pub fn hala_dense_linalg_acceptance_report_json() -> &'static str {
    HALA_DENSE_LINALG_ACCEPTANCE_REPORT_JSON
}

pub fn hala_dense_linalg_foundation_readiness_json() -> &'static str {
    HALA_DENSE_LINALG_FOUNDATION_READINESS_JSON
}

pub fn hala_dense_linalg_workspace_entry_json() -> &'static str {
    HALA_DENSE_LINALG_WORKSPACE_ENTRY_JSON
}

pub fn hala_dense_linalg_asset_names() -> &'static [&'static str] {
    &[
        "foundation_packet",
        "task_sheet",
        "acceptance_report",
        "foundation_readiness",
        "workspace_entry",
    ]
}

pub fn hala_dense_linalg_asset(name: &str) -> Option<&'static str> {
    match name {
        "foundation_packet" => Some(HALA_DENSE_LINALG_FOUNDATION_PACKET_JSON),
        "task_sheet" => Some(HALA_DENSE_LINALG_TASK_SHEET_JSONL),
        "acceptance_report" => Some(HALA_DENSE_LINALG_ACCEPTANCE_REPORT_JSON),
        "foundation_readiness" => Some(HALA_DENSE_LINALG_FOUNDATION_READINESS_JSON),
        "workspace_entry" => Some(HALA_DENSE_LINALG_WORKSPACE_ENTRY_JSON),
        _ => None,
    }
}

pub fn hala_dense_linalg_assets() -> BTreeMap<&'static str, &'static str> {
    let mut assets = BTreeMap::new();
    for name in hala_dense_linalg_asset_names() {
        if let Some(value) = hala_dense_linalg_asset(name) {
            assets.insert(*name, value);
        }
    }
    assets
}

pub fn hala_dense_linalg_foundation_contracts() -> &'static HalaDenseLinalgFoundationContracts {
    &HALA_DENSE_LINALG_FOUNDATION_CONTRACTS
}

pub fn hala_dense_linalg_foundation_readiness() -> &'static HalaDenseLinalgFoundationReadiness {
    &HALA_DENSE_LINALG_FOUNDATION_READINESS
}

pub fn hala_dense_linalg_public_capability_ids() -> &'static [&'static str] {
    &HALA_DENSE_LINALG_PUBLIC_CAPABILITIES
}

pub fn hala_dense_linalg_public_capabilities() -> &'static [&'static str] {
    hala_dense_linalg_public_capability_ids()
}

pub fn hala_dense_linalg_frozen_object_ids() -> &'static [&'static str] {
    &HALA_DENSE_LINALG_FROZEN_OBJECTS
}

pub fn hala_dense_linalg_internal_validation_capability_ids() -> &'static [&'static str] {
    &HALA_DENSE_LINALG_INTERNAL_VALIDATION_CAPABILITIES
}

pub fn hala_dense_linalg_internal_validation_capabilities() -> &'static [&'static str] {
    hala_dense_linalg_internal_validation_capability_ids()
}

pub fn hala_dense_linalg_runtime_alignment() -> &'static [&'static str] {
    &HALA_DENSE_LINALG_RUNTIME_ALIGNMENT
}

pub fn hala_dense_linalg_integration_targets() -> &'static [&'static str] {
    &HALA_DENSE_LINALG_INTEGRATION_TARGETS
}

pub fn hala_dense_linalg_reference_profiles() -> &'static [&'static str] {
    &HALA_DENSE_LINALG_REFERENCE_PROFILES
}

pub fn hala_dense_linalg_asset_paths() -> &'static [&'static str] {
    &HALA_DENSE_LINALG_ASSET_PATHS
}

pub fn hala_dense_linalg_hardware_evaluation_lanes() -> &'static [&'static str] {
    &HALA_DENSE_LINALG_HARDWARE_EVALUATION_LANES
}

pub fn hala_dense_linalg_formal_objects() -> &'static [HalaDenseLinalgFormalObject] {
    &HALA_DENSE_LINALG_FORMAL_OBJECTS
}

pub fn hala_dense_linalg_formal_object_ids() -> Vec<&'static str> {
    dense_linalg_formal_object_ids()
}

pub fn hala_dense_linalg_formal_object(
    object_id: &str,
) -> Option<&'static HalaDenseLinalgFormalObject> {
    HALA_DENSE_LINALG_FORMAL_OBJECTS
        .iter()
        .find(|item| item.object_id == object_id)
}

pub fn hala_dense_linalg_formal_objects_for_workflow_lane(
    workflow_lane: &str,
) -> Vec<&'static HalaDenseLinalgFormalObject> {
    let workflow_lane = workflow_lane.trim();
    if workflow_lane.is_empty() {
        return Vec::new();
    }
    HALA_DENSE_LINALG_FORMAL_OBJECTS
        .iter()
        .filter(|item| item.required_by_workflows.contains(&workflow_lane))
        .collect()
}

pub fn hala_dense_linalg_capability_contracts() -> &'static [HalaDenseLinalgCapabilityContract] {
    &HALA_DENSE_LINALG_CAPABILITY_CONTRACTS
}

pub fn hala_dense_linalg_capability_contract_ids() -> Vec<&'static str> {
    dense_linalg_capability_contract_ids()
}

pub fn hala_dense_linalg_capability_contract(
    capability_id: &str,
) -> Option<&'static HalaDenseLinalgCapabilityContract> {
    HALA_DENSE_LINALG_CAPABILITY_CONTRACTS
        .iter()
        .find(|item| item.capability_id == capability_id)
}

pub fn hala_dense_linalg_public_capability_contracts(
) -> Vec<&'static HalaDenseLinalgCapabilityContract> {
    let public_ids = hala_dense_linalg_public_capability_ids();
    HALA_DENSE_LINALG_CAPABILITY_CONTRACTS
        .iter()
        .filter(|item| {
            item.commitment == HalaDenseLinalgCommitmentLevel::PublicMainline
                || public_ids.contains(&item.capability_id)
        })
        .collect()
}

pub fn hala_dense_linalg_internal_validation_capability_contracts(
) -> Vec<&'static HalaDenseLinalgCapabilityContract> {
    let internal_ids = hala_dense_linalg_internal_validation_capability_ids();
    HALA_DENSE_LINALG_CAPABILITY_CONTRACTS
        .iter()
        .filter(|item| {
            item.commitment == HalaDenseLinalgCommitmentLevel::InternalValidation
                || internal_ids.contains(&item.capability_id)
        })
        .collect()
}

pub fn hala_dense_linalg_capability_contracts_for_promotion_stage(
    promotion_stage: &str,
) -> Vec<&'static HalaDenseLinalgCapabilityContract> {
    let promotion_stage = promotion_stage.trim();
    if promotion_stage.is_empty() {
        return Vec::new();
    }
    HALA_DENSE_LINALG_CAPABILITY_CONTRACTS
        .iter()
        .filter(|item| item.promotion_stage == promotion_stage)
        .collect()
}

pub fn hala_dense_linalg_capability_contracts_for_workflow_lane(
    workflow_lane: &str,
) -> Vec<&'static HalaDenseLinalgCapabilityContract> {
    let workflow_lane = workflow_lane.trim();
    if workflow_lane.is_empty() {
        return Vec::new();
    }
    HALA_DENSE_LINALG_CAPABILITY_CONTRACTS
        .iter()
        .filter(|item| item.workflow_lanes.contains(&workflow_lane))
        .collect()
}

pub fn hala_dense_linalg_capability_contracts_for_shared_foundation_dependency(
    shared_foundation_dependency: &str,
) -> Vec<&'static HalaDenseLinalgCapabilityContract> {
    let shared_foundation_dependency = shared_foundation_dependency.trim();
    if shared_foundation_dependency.is_empty() {
        return Vec::new();
    }
    HALA_DENSE_LINALG_CAPABILITY_CONTRACTS
        .iter()
        .filter(|item| {
            item.shared_foundation_dependencies
                .contains(&shared_foundation_dependency)
        })
        .collect()
}

pub fn hala_dense_linalg_whole_machine_entry_capability_contracts(
) -> Vec<&'static HalaDenseLinalgCapabilityContract> {
    HALA_DENSE_LINALG_CAPABILITY_CONTRACTS
        .iter()
        .filter(|item| item.whole_machine_entry_required)
        .collect()
}

pub fn hala_dense_linalg_workflow_contracts() -> &'static [HalaDenseLinalgWorkflowContract] {
    &HALA_DENSE_LINALG_WORKFLOWS
}

pub fn hala_dense_linalg_workflow_ids() -> Vec<&'static str> {
    dense_linalg_workflow_ids()
}

pub fn hala_dense_linalg_shared_writeback_items() -> &'static [HalaDenseLinalgSharedWritebackItem] {
    &HALA_DENSE_LINALG_SHARED_WRITEBACK_ITEMS
}

pub fn hala_dense_linalg_shared_writeback_item_ids() -> Vec<&'static str> {
    dense_linalg_shared_writeback_item_ids()
}

pub fn hala_dense_linalg_shared_writeback_item(
    item_id: &str,
) -> Option<&'static HalaDenseLinalgSharedWritebackItem> {
    let item_id = item_id.trim();
    if item_id.is_empty() {
        return None;
    }
    HALA_DENSE_LINALG_SHARED_WRITEBACK_ITEMS
        .iter()
        .find(|item| item.item_id == item_id)
}

pub fn hala_dense_linalg_shared_writeback_items_for_workflow_lane(
    workflow_lane: &str,
) -> Vec<&'static HalaDenseLinalgSharedWritebackItem> {
    let workflow_lane = workflow_lane.trim();
    if workflow_lane.is_empty() {
        return Vec::new();
    }
    HALA_DENSE_LINALG_SHARED_WRITEBACK_ITEMS
        .iter()
        .filter(|item| item.reused_by_workflows.contains(&workflow_lane))
        .collect()
}

pub fn hala_dense_linalg_shared_writeback_items_for_shared_foundation_area(
    shared_foundation_area: &str,
) -> Vec<&'static HalaDenseLinalgSharedWritebackItem> {
    let shared_foundation_area = shared_foundation_area.trim();
    if shared_foundation_area.is_empty() {
        return Vec::new();
    }
    HALA_DENSE_LINALG_SHARED_WRITEBACK_ITEMS
        .iter()
        .filter(|item| item.shared_foundation_area == shared_foundation_area)
        .collect()
}

pub fn hala_dense_linalg_workflow_contract(
    workflow_id: &str,
) -> Option<&'static HalaDenseLinalgWorkflowContract> {
    HALA_DENSE_LINALG_WORKFLOWS
        .iter()
        .find(|item| item.workflow_id == workflow_id)
}

pub fn hala_dense_linalg_workflow_contracts_for_formal_object(
    object_id: &str,
) -> Vec<&'static HalaDenseLinalgWorkflowContract> {
    let object_id = object_id.trim();
    if object_id.is_empty() {
        return Vec::new();
    }
    HALA_DENSE_LINALG_WORKFLOWS
        .iter()
        .filter(|item| item.required_objects.contains(&object_id))
        .collect()
}

pub fn hala_dense_linalg_acceptance_gates() -> &'static [HalaDenseLinalgAcceptanceGate] {
    &HALA_DENSE_LINALG_ACCEPTANCE_GATES
}

pub fn hala_dense_linalg_acceptance_gate(
    gate_id: &str,
) -> Option<&'static HalaDenseLinalgAcceptanceGate> {
    HALA_DENSE_LINALG_ACCEPTANCE_GATES
        .iter()
        .find(|item| item.gate_id == gate_id)
}

pub fn hala_dense_linalg_task_sheet() -> &'static [HalaDenseLinalgTaskSheetEntry] {
    &HALA_DENSE_LINALG_TASK_SHEET
}

pub fn hala_dense_linalg_task_ids() -> Vec<&'static str> {
    dense_linalg_task_ids()
}

pub fn hala_dense_linalg_task_sheet_entry(
    task_id: &str,
) -> Option<&'static HalaDenseLinalgTaskSheetEntry> {
    let task_id = task_id.trim();
    if task_id.is_empty() {
        return None;
    }
    HALA_DENSE_LINALG_TASK_SHEET
        .iter()
        .find(|entry| entry.task_id == task_id)
}

pub fn hala_dense_linalg_task_sheet_for_workflow_lane(
    workflow_lane: &str,
) -> Vec<&'static HalaDenseLinalgTaskSheetEntry> {
    let workflow_lane = workflow_lane.trim();
    if workflow_lane.is_empty() {
        return Vec::new();
    }
    HALA_DENSE_LINALG_TASK_SHEET
        .iter()
        .filter(|entry| entry.workflow_lanes.contains(&workflow_lane))
        .collect()
}

pub fn hala_dense_linalg_task_sheet_for_role(
    primary_role: &str,
) -> Vec<&'static HalaDenseLinalgTaskSheetEntry> {
    let primary_role = primary_role.trim();
    if primary_role.is_empty() {
        return Vec::new();
    }
    HALA_DENSE_LINALG_TASK_SHEET
        .iter()
        .filter(|entry| entry.primary_role == primary_role)
        .collect()
}

pub fn hala_dense_linalg_task_sheet_for_operation(
    operation: &str,
) -> Vec<&'static HalaDenseLinalgTaskSheetEntry> {
    let operation = operation.trim();
    if operation.is_empty() {
        return Vec::new();
    }
    let normalized_operation = operation.to_ascii_lowercase();
    HALA_DENSE_LINALG_TASK_SHEET
        .iter()
        .filter(|entry| {
            entry
                .operations
                .iter()
                .any(|item| item.eq_ignore_ascii_case(&normalized_operation))
        })
        .collect()
}

pub fn hala_dense_linalg_task_sheet_for_required_output(
    output_id: &str,
) -> Vec<&'static HalaDenseLinalgTaskSheetEntry> {
    let output_id = output_id.trim();
    if output_id.is_empty() {
        return Vec::new();
    }
    HALA_DENSE_LINALG_TASK_SHEET
        .iter()
        .filter(|entry| entry.required_outputs.contains(&output_id))
        .collect()
}

pub fn hala_dense_linalg_public_task_sheet() -> Vec<&'static HalaDenseLinalgTaskSheetEntry> {
    HALA_DENSE_LINALG_TASK_SHEET
        .iter()
        .filter(|entry| entry.public)
        .collect()
}

pub fn hala_dense_linalg_template_assets() -> &'static [HalaDenseLinalgTemplateAsset] {
    &HALA_DENSE_LINALG_TEMPLATE_ASSETS
}

pub fn hala_dense_linalg_template_asset_ids() -> Vec<&'static str> {
    dense_linalg_template_asset_ids()
}

pub fn hala_dense_linalg_template_asset(
    template_id: &str,
) -> Option<&'static HalaDenseLinalgTemplateAsset> {
    HALA_DENSE_LINALG_TEMPLATE_ASSETS
        .iter()
        .find(|item| item.template_id == template_id)
}

pub fn hala_dense_linalg_stage_deliverables() -> &'static [HalaDenseLinalgStageDeliverable] {
    &HALA_DENSE_LINALG_STAGE_DELIVERABLES
}

pub fn hala_dense_linalg_stage_deliverable(
    deliverable_id: &str,
) -> Option<&'static HalaDenseLinalgStageDeliverable> {
    HALA_DENSE_LINALG_STAGE_DELIVERABLES
        .iter()
        .find(|item| item.deliverable_id == deliverable_id)
}

pub fn hala_dense_linalg_workspace_routes() -> &'static [HalaDenseLinalgWorkspaceRoute] {
    &HALA_DENSE_LINALG_WORKSPACE_ROUTES
}

pub fn hala_dense_linalg_workspace_route(
    route_id: &str,
) -> Option<&'static HalaDenseLinalgWorkspaceRoute> {
    let route_id = route_id.trim();
    if route_id.is_empty() {
        return None;
    }
    HALA_DENSE_LINALG_WORKSPACE_ROUTES
        .iter()
        .find(|item| item.route_id == route_id)
}

pub fn hala_dense_linalg_workspace_route_for_target(
    target: &str,
) -> Option<&'static HalaDenseLinalgWorkspaceRoute> {
    let target = target.trim();
    if target.is_empty() {
        return None;
    }
    HALA_DENSE_LINALG_WORKSPACE_ROUTES
        .iter()
        .find(|item| item.target == target)
}

pub fn hala_dense_linalg_workspace_route_for_package(
    package_id: &str,
) -> Option<&'static HalaDenseLinalgWorkspaceRoute> {
    let package_id = package_id.trim();
    if package_id.is_empty() {
        return None;
    }
    HALA_DENSE_LINALG_WORKSPACE_ROUTES
        .iter()
        .find(|item| item.package_id == package_id)
}

pub fn hala_dense_linalg_workspace_routes_for_required_object(
    object_id: &str,
) -> Vec<&'static HalaDenseLinalgWorkspaceRoute> {
    let object_id = object_id.trim();
    if object_id.is_empty() {
        return Vec::new();
    }
    HALA_DENSE_LINALG_WORKSPACE_ROUTES
        .iter()
        .filter(|item| item.required_objects.contains(&object_id))
        .collect()
}

pub fn hala_dense_linalg_external_bridges() -> &'static [HalaDenseLinalgExternalBridgePlan] {
    &HALA_DENSE_LINALG_EXTERNAL_BRIDGES
}

pub fn hala_dense_linalg_external_bridge_policies() -> &'static [HalaDenseLinalgExternalBridgePolicy]
{
    &HALA_DENSE_LINALG_EXTERNAL_BRIDGE_POLICY
}

pub fn hala_dense_linalg_external_bridge_plans() -> &'static [HalaDenseLinalgExternalBridgePlan] {
    hala_dense_linalg_external_bridges()
}

pub fn hala_dense_linalg_external_bridge(
    bridge_id: &str,
) -> Option<&'static HalaDenseLinalgExternalBridgePlan> {
    HALA_DENSE_LINALG_EXTERNAL_BRIDGES
        .iter()
        .find(|item| item.bridge_id == bridge_id)
}

pub fn hala_dense_linalg_external_bridge_policy(
    bridge_key: &str,
) -> Option<&'static HalaDenseLinalgExternalBridgePolicy> {
    HALA_DENSE_LINALG_EXTERNAL_BRIDGE_POLICY
        .iter()
        .find(|item| item.bridge_key == bridge_key)
}

pub fn hala_dense_linalg_external_bridge_plan(
    bridge_id: &str,
) -> Option<&'static HalaDenseLinalgExternalBridgePlan> {
    hala_dense_linalg_external_bridge(bridge_id)
}

pub fn hala_dense_linalg_regression_samples() -> &'static [HalaDenseLinalgRegressionSampleContract]
{
    &HALA_DENSE_LINALG_REGRESSION_SAMPLES
}

pub fn hala_dense_linalg_regression_sample(
    sample_id: &str,
) -> Option<&'static HalaDenseLinalgRegressionSampleContract> {
    HALA_DENSE_LINALG_REGRESSION_SAMPLES
        .iter()
        .find(|item| item.sample_id == sample_id)
}

pub fn hala_dense_linalg_acceptance_case_results() -> &'static [HalaDenseLinalgAcceptanceCaseResult]
{
    &HALA_DENSE_LINALG_ACCEPTANCE_CASE_RESULTS
}

pub fn hala_dense_linalg_acceptance_cases() -> &'static [HalaDenseLinalgAcceptanceCase] {
    &HALA_DENSE_LINALG_ACCEPTANCE_CASES
}

pub fn hala_dense_linalg_acceptance_case_ids() -> Vec<&'static str> {
    dense_linalg_acceptance_case_ids()
}

pub fn hala_dense_linalg_acceptance_case(
    case_id: &str,
) -> Option<&'static HalaDenseLinalgAcceptanceCase> {
    let case_id = case_id.trim();
    if case_id.is_empty() {
        return None;
    }
    HALA_DENSE_LINALG_ACCEPTANCE_CASES
        .iter()
        .find(|item| item.case_id == case_id)
}

pub fn hala_dense_linalg_acceptance_case_result(
    case_id: &str,
) -> Option<&'static HalaDenseLinalgAcceptanceCaseResult> {
    HALA_DENSE_LINALG_ACCEPTANCE_CASE_RESULTS
        .iter()
        .find(|item| item.case_id == case_id)
}

pub fn hala_dense_linalg_regression_sample_ids() -> Vec<&'static str> {
    dense_linalg_regression_sample_ids()
}

pub fn hala_dense_linalg_public_regression_samples(
) -> Vec<&'static HalaDenseLinalgRegressionSampleContract> {
    HALA_DENSE_LINALG_REGRESSION_SAMPLES
        .iter()
        .filter(|item| item.public_sample)
        .collect()
}

pub fn hala_dense_linalg_regression_sample_formal_object_records(
    sample_id: &str,
) -> Vec<HalaDenseLinalgFormalObjectRecord> {
    let Some(sample_pack) = hala_dense_linalg_regression_sample(sample_id) else {
        return Vec::new();
    };
    sample_pack.formal_object_records()
}

pub fn hala_dense_linalg_regression_sample_formal_object_record(
    sample_id: &str,
    object_id: &str,
) -> Option<HalaDenseLinalgFormalObjectRecord> {
    let sample_pack = hala_dense_linalg_regression_sample(sample_id)?;
    sample_pack.formal_object_record(object_id)
}

pub fn hala_dense_linalg_regression_sample_package_record(
    sample_id: &str,
    package_id: &str,
) -> Option<HalaDenseLinalgPackageRecord> {
    let sample_pack = hala_dense_linalg_regression_sample(sample_id)?;
    sample_pack.package_record(package_id)
}

pub fn hala_dense_linalg_regression_sample_package_record_map(
    sample_id: &str,
) -> BTreeMap<&'static str, HalaDenseLinalgPackageRecord> {
    let Some(sample_pack) = hala_dense_linalg_regression_sample(sample_id) else {
        return BTreeMap::new();
    };
    sample_pack.package_record_map()
}

pub fn hala_dense_linalg_acceptance_report() -> &'static HalaDenseLinalgAcceptanceReport {
    &HALA_DENSE_LINALG_ACCEPTANCE_REPORT
}

pub fn hala_dense_linalg_stage_deliverable_ids() -> Vec<&'static str> {
    dense_linalg_stage_deliverable_ids()
}

pub fn hala_dense_linalg_workspace_entry() -> HalaDenseLinalgWorkspaceEntry {
    HalaDenseLinalgWorkspaceEntry {
        version_tag: HALA_DENSE_LINALG_OBJECT_VERSION_TAG,
        entry_id: HALA_DENSE_LINALG_WORKSPACE_ENTRY_ID,
        foundation_packet: HALA_DENSE_LINALG_FOUNDATION_PACKET,
        foundation_packet_asset: HALA_DENSE_LINALG_FOUNDATION_PACKET_ASSET,
        task_sheet_asset: HALA_DENSE_LINALG_TASK_SHEET_ASSET,
        task_sheet: &HALA_DENSE_LINALG_TASK_SHEET,
        workspace_asset_path: HALA_DENSE_LINALG_WORKSPACE_ASSET_PATH,
        status: "ready",
        ready: true,
        route_count: HALA_DENSE_LINALG_WORKSPACE_ROUTES.len(),
        public_sample_count: HALA_DENSE_LINALG_ACCEPTANCE_CASE_IDS.len(),
        formal_object_ids: &HALA_DENSE_LINALG_FORMAL_OBJECT_IDS,
        capability_contract_ids: &HALA_DENSE_LINALG_CAPABILITY_CONTRACT_IDS,
        shared_writeback_item_ids: &HALA_DENSE_LINALG_SHARED_WRITEBACK_ITEM_IDS,
        shared_writeback_items: &HALA_DENSE_LINALG_SHARED_WRITEBACK_ITEMS,
        regression_sample_ids: &HALA_DENSE_LINALG_REGRESSION_SAMPLE_IDS,
        task_ids: &HALA_DENSE_LINALG_TASK_IDS,
        acceptance_gate_ids: &HALA_DENSE_LINALG_ACCEPTANCE_GATE_IDS,
        acceptance_case_ids: &HALA_DENSE_LINALG_ACCEPTANCE_CASE_IDS,
        supported_package_kinds: &HALA_DENSE_LINALG_SUPPORTED_PACKAGE_KINDS,
        acceptance_report_asset: HALA_DENSE_LINALG_ACCEPTANCE_REPORT_ASSET,
        foundation_readiness_asset: HALA_DENSE_LINALG_FOUNDATION_READINESS_ASSET,
        integration_targets: &HALA_DENSE_LINALG_INTEGRATION_TARGETS,
        workspace_routes: &HALA_DENSE_LINALG_WORKSPACE_ROUTES,
        resource_asset_path: HALA_DENSE_LINALG_WORKSPACE_ENTRY_ASSET,
        asset_path: HALA_DENSE_LINALG_WORKSPACE_ASSET_PATH,
    }
}

pub fn hala_dense_linalg_workspace_entry_formal_object_records(
    sample_id: &str,
) -> Vec<HalaDenseLinalgFormalObjectRecord> {
    hala_dense_linalg_workspace_entry().formal_object_records_for_sample(sample_id)
}

pub fn hala_dense_linalg_workspace_entry_formal_object_record_map(
    sample_id: &str,
) -> BTreeMap<&'static str, HalaDenseLinalgFormalObjectRecord> {
    hala_dense_linalg_workspace_entry().formal_object_record_map_for_sample(sample_id)
}

pub fn hala_dense_linalg_workspace_entry_formal_object_record(
    sample_id: &str,
    object_id: &str,
) -> Option<HalaDenseLinalgFormalObjectRecord> {
    hala_dense_linalg_workspace_entry().formal_object_record_for_sample(sample_id, object_id)
}

pub fn hala_dense_linalg_workspace_entry_package_record(
    sample_id: &str,
    package_id: &str,
) -> Option<HalaDenseLinalgPackageRecord> {
    hala_dense_linalg_workspace_entry().package_record_for_sample(sample_id, package_id)
}

pub fn hala_dense_linalg_workspace_entry_package_record_map(
    sample_id: &str,
) -> BTreeMap<&'static str, HalaDenseLinalgPackageRecord> {
    hala_dense_linalg_workspace_entry().package_record_map_for_sample(sample_id)
}

pub fn hala_dense_linalg_workspace_entry_package_records(
    sample_id: &str,
) -> Vec<HalaDenseLinalgPackageRecord> {
    hala_dense_linalg_workspace_entry().package_records_for_sample(sample_id)
}

pub fn hala_dense_linalg_workspace_route_payloads_for_sample(
    sample_id: &str,
) -> Vec<HalaDenseLinalgWorkspaceRoutePayload> {
    hala_dense_linalg_workspace_entry().route_payloads_for_sample(sample_id)
}

pub fn hala_dense_linalg_workspace_route_payload_for_sample(
    sample_id: &str,
    route_id: &str,
) -> Option<HalaDenseLinalgWorkspaceRoutePayload> {
    hala_dense_linalg_workspace_entry().route_payload_for_sample(sample_id, route_id)
}

pub fn hala_dense_linalg_workspace_route_payload_for_target(
    sample_id: &str,
    target: &str,
) -> Option<HalaDenseLinalgWorkspaceRoutePayload> {
    hala_dense_linalg_workspace_entry().route_payload_for_target(sample_id, target)
}

pub fn hala_dense_linalg_workspace_route_payload_for_package(
    sample_id: &str,
    package_id: &str,
) -> Option<HalaDenseLinalgWorkspaceRoutePayload> {
    hala_dense_linalg_workspace_entry().route_payload_for_package(sample_id, package_id)
}

pub fn hala_dense_linalg_workspace_route_payload_map_for_sample(
    sample_id: &str,
) -> BTreeMap<&'static str, HalaDenseLinalgWorkspaceRoutePayload> {
    hala_dense_linalg_workspace_entry().route_payload_map_for_sample(sample_id)
}

pub fn dense_linalg_asset_names() -> &'static [&'static str] {
    hala_dense_linalg_asset_names()
}

pub fn dense_linalg_asset(name: &str) -> Option<&'static str> {
    hala_dense_linalg_asset(name)
}

pub fn dense_linalg_assets() -> BTreeMap<&'static str, &'static str> {
    hala_dense_linalg_assets()
}

pub fn dense_linalg_foundation_contracts() -> &'static HalaDenseLinalgFoundationContracts {
    hala_dense_linalg_foundation_contracts()
}

pub fn dense_linalg_foundation_readiness() -> &'static HalaDenseLinalgFoundationReadiness {
    hala_dense_linalg_foundation_readiness()
}

pub fn dense_linalg_frozen_object_ids() -> &'static [&'static str] {
    hala_dense_linalg_frozen_object_ids()
}

pub fn dense_linalg_public_capabilities() -> &'static [&'static str] {
    hala_dense_linalg_public_capability_ids()
}

pub fn dense_linalg_internal_validation_capabilities() -> &'static [&'static str] {
    hala_dense_linalg_internal_validation_capability_ids()
}

pub fn dense_linalg_runtime_alignment() -> &'static [&'static str] {
    hala_dense_linalg_runtime_alignment()
}

pub fn dense_linalg_integration_targets() -> &'static [&'static str] {
    hala_dense_linalg_integration_targets()
}

pub fn dense_linalg_reference_profiles() -> &'static [&'static str] {
    hala_dense_linalg_reference_profiles()
}

pub fn dense_linalg_asset_paths() -> &'static [&'static str] {
    hala_dense_linalg_asset_paths()
}

pub fn dense_linalg_hardware_evaluation_lanes() -> &'static [&'static str] {
    hala_dense_linalg_hardware_evaluation_lanes()
}

pub fn dense_linalg_formal_objects() -> &'static [HalaDenseLinalgFormalObject] {
    hala_dense_linalg_formal_objects()
}

pub fn dense_linalg_formal_object(object_id: &str) -> Option<&'static HalaDenseLinalgFormalObject> {
    hala_dense_linalg_formal_object(object_id)
}

pub fn dense_linalg_formal_objects_for_workflow_lane(
    workflow_lane: &str,
) -> Vec<&'static HalaDenseLinalgFormalObject> {
    hala_dense_linalg_formal_objects_for_workflow_lane(workflow_lane)
}

pub fn dense_linalg_capability_contracts() -> &'static [HalaDenseLinalgCapabilityContract] {
    hala_dense_linalg_capability_contracts()
}

pub fn dense_linalg_capability_contract(
    capability_id: &str,
) -> Option<&'static HalaDenseLinalgCapabilityContract> {
    hala_dense_linalg_capability_contract(capability_id)
}

pub fn dense_linalg_public_capability_contracts() -> Vec<&'static HalaDenseLinalgCapabilityContract>
{
    hala_dense_linalg_public_capability_contracts()
}

pub fn dense_linalg_internal_validation_capability_contracts(
) -> Vec<&'static HalaDenseLinalgCapabilityContract> {
    hala_dense_linalg_internal_validation_capability_contracts()
}

pub fn dense_linalg_capability_contracts_for_promotion_stage(
    promotion_stage: &str,
) -> Vec<&'static HalaDenseLinalgCapabilityContract> {
    hala_dense_linalg_capability_contracts_for_promotion_stage(promotion_stage)
}

pub fn dense_linalg_capability_contracts_for_workflow_lane(
    workflow_lane: &str,
) -> Vec<&'static HalaDenseLinalgCapabilityContract> {
    hala_dense_linalg_capability_contracts_for_workflow_lane(workflow_lane)
}

pub fn dense_linalg_capability_contracts_for_shared_foundation_dependency(
    shared_foundation_dependency: &str,
) -> Vec<&'static HalaDenseLinalgCapabilityContract> {
    hala_dense_linalg_capability_contracts_for_shared_foundation_dependency(
        shared_foundation_dependency,
    )
}

pub fn dense_linalg_whole_machine_entry_capability_contracts(
) -> Vec<&'static HalaDenseLinalgCapabilityContract> {
    hala_dense_linalg_whole_machine_entry_capability_contracts()
}

pub fn dense_linalg_workflow_contracts() -> &'static [HalaDenseLinalgWorkflowContract] {
    hala_dense_linalg_workflow_contracts()
}

pub fn dense_linalg_shared_writeback_items() -> &'static [HalaDenseLinalgSharedWritebackItem] {
    hala_dense_linalg_shared_writeback_items()
}

pub fn dense_linalg_shared_writeback_item(
    item_id: &str,
) -> Option<&'static HalaDenseLinalgSharedWritebackItem> {
    hala_dense_linalg_shared_writeback_item(item_id)
}

pub fn dense_linalg_shared_writeback_items_for_workflow_lane(
    workflow_lane: &str,
) -> Vec<&'static HalaDenseLinalgSharedWritebackItem> {
    hala_dense_linalg_shared_writeback_items_for_workflow_lane(workflow_lane)
}

pub fn dense_linalg_shared_writeback_items_for_shared_foundation_area(
    shared_foundation_area: &str,
) -> Vec<&'static HalaDenseLinalgSharedWritebackItem> {
    hala_dense_linalg_shared_writeback_items_for_shared_foundation_area(shared_foundation_area)
}

pub fn dense_linalg_workflow_contract(
    workflow_id: &str,
) -> Option<&'static HalaDenseLinalgWorkflowContract> {
    hala_dense_linalg_workflow_contract(workflow_id)
}

pub fn dense_linalg_workflow_contracts_for_formal_object(
    object_id: &str,
) -> Vec<&'static HalaDenseLinalgWorkflowContract> {
    hala_dense_linalg_workflow_contracts_for_formal_object(object_id)
}

pub fn dense_linalg_acceptance_gates() -> &'static [HalaDenseLinalgAcceptanceGate] {
    hala_dense_linalg_acceptance_gates()
}

pub fn dense_linalg_acceptance_gate(
    gate_id: &str,
) -> Option<&'static HalaDenseLinalgAcceptanceGate> {
    hala_dense_linalg_acceptance_gate(gate_id)
}

pub fn dense_linalg_task_sheet() -> &'static [HalaDenseLinalgTaskSheetEntry] {
    hala_dense_linalg_task_sheet()
}

pub fn dense_linalg_task_sheet_entry(
    task_id: &str,
) -> Option<&'static HalaDenseLinalgTaskSheetEntry> {
    hala_dense_linalg_task_sheet_entry(task_id)
}

pub fn dense_linalg_task_sheet_for_workflow_lane(
    workflow_lane: &str,
) -> Vec<&'static HalaDenseLinalgTaskSheetEntry> {
    hala_dense_linalg_task_sheet_for_workflow_lane(workflow_lane)
}

pub fn dense_linalg_task_sheet_for_role(
    primary_role: &str,
) -> Vec<&'static HalaDenseLinalgTaskSheetEntry> {
    hala_dense_linalg_task_sheet_for_role(primary_role)
}

pub fn dense_linalg_task_sheet_for_operation(
    operation: &str,
) -> Vec<&'static HalaDenseLinalgTaskSheetEntry> {
    hala_dense_linalg_task_sheet_for_operation(operation)
}

pub fn dense_linalg_task_sheet_for_required_output(
    output_id: &str,
) -> Vec<&'static HalaDenseLinalgTaskSheetEntry> {
    hala_dense_linalg_task_sheet_for_required_output(output_id)
}

pub fn dense_linalg_public_task_sheet() -> Vec<&'static HalaDenseLinalgTaskSheetEntry> {
    hala_dense_linalg_public_task_sheet()
}

pub fn dense_linalg_template_assets() -> &'static [HalaDenseLinalgTemplateAsset] {
    hala_dense_linalg_template_assets()
}

pub fn dense_linalg_template_asset(
    template_id: &str,
) -> Option<&'static HalaDenseLinalgTemplateAsset> {
    hala_dense_linalg_template_asset(template_id)
}

pub fn dense_linalg_stage_deliverables() -> &'static [HalaDenseLinalgStageDeliverable] {
    hala_dense_linalg_stage_deliverables()
}

pub fn dense_linalg_stage_deliverable(
    deliverable_id: &str,
) -> Option<&'static HalaDenseLinalgStageDeliverable> {
    hala_dense_linalg_stage_deliverable(deliverable_id)
}

pub fn dense_linalg_workspace_routes() -> &'static [HalaDenseLinalgWorkspaceRoute] {
    hala_dense_linalg_workspace_routes()
}

pub fn dense_linalg_workspace_route(
    route_id: &str,
) -> Option<&'static HalaDenseLinalgWorkspaceRoute> {
    hala_dense_linalg_workspace_route(route_id)
}

pub fn dense_linalg_workspace_route_for_target(
    target: &str,
) -> Option<&'static HalaDenseLinalgWorkspaceRoute> {
    hala_dense_linalg_workspace_route_for_target(target)
}

pub fn dense_linalg_workspace_route_for_package(
    package_id: &str,
) -> Option<&'static HalaDenseLinalgWorkspaceRoute> {
    hala_dense_linalg_workspace_route_for_package(package_id)
}

pub fn dense_linalg_workspace_routes_for_required_object(
    object_id: &str,
) -> Vec<&'static HalaDenseLinalgWorkspaceRoute> {
    hala_dense_linalg_workspace_routes_for_required_object(object_id)
}

pub fn dense_linalg_external_bridges() -> &'static [HalaDenseLinalgExternalBridgePlan] {
    hala_dense_linalg_external_bridges()
}

pub fn dense_linalg_external_bridge_policies() -> &'static [HalaDenseLinalgExternalBridgePolicy] {
    hala_dense_linalg_external_bridge_policies()
}

pub fn dense_linalg_external_bridge_plans() -> &'static [HalaDenseLinalgExternalBridgePlan] {
    hala_dense_linalg_external_bridge_plans()
}

pub fn dense_linalg_external_bridge(
    bridge_id: &str,
) -> Option<&'static HalaDenseLinalgExternalBridgePlan> {
    hala_dense_linalg_external_bridge(bridge_id)
}

pub fn dense_linalg_external_bridge_policy(
    bridge_key: &str,
) -> Option<&'static HalaDenseLinalgExternalBridgePolicy> {
    hala_dense_linalg_external_bridge_policy(bridge_key)
}

pub fn dense_linalg_external_bridge_plan(
    bridge_id: &str,
) -> Option<&'static HalaDenseLinalgExternalBridgePlan> {
    hala_dense_linalg_external_bridge_plan(bridge_id)
}

pub fn dense_linalg_regression_samples() -> &'static [HalaDenseLinalgRegressionSampleContract] {
    hala_dense_linalg_regression_samples()
}

pub fn dense_linalg_public_regression_samples(
) -> Vec<&'static HalaDenseLinalgRegressionSampleContract> {
    hala_dense_linalg_public_regression_samples()
}

pub fn dense_linalg_regression_sample(
    sample_id: &str,
) -> Option<&'static HalaDenseLinalgRegressionSampleContract> {
    hala_dense_linalg_regression_sample(sample_id)
}

pub fn dense_linalg_regression_sample_formal_object_records(
    sample_id: &str,
) -> Vec<HalaDenseLinalgFormalObjectRecord> {
    hala_dense_linalg_regression_sample_formal_object_records(sample_id)
}

pub fn dense_linalg_regression_sample_formal_object_record(
    sample_id: &str,
    object_id: &str,
) -> Option<HalaDenseLinalgFormalObjectRecord> {
    hala_dense_linalg_regression_sample_formal_object_record(sample_id, object_id)
}

pub fn dense_linalg_regression_sample_package_record(
    sample_id: &str,
    package_id: &str,
) -> Option<HalaDenseLinalgPackageRecord> {
    hala_dense_linalg_regression_sample_package_record(sample_id, package_id)
}

pub fn dense_linalg_regression_sample_package_record_map(
    sample_id: &str,
) -> BTreeMap<&'static str, HalaDenseLinalgPackageRecord> {
    hala_dense_linalg_regression_sample_package_record_map(sample_id)
}

pub fn dense_linalg_acceptance_case_results() -> &'static [HalaDenseLinalgAcceptanceCaseResult] {
    hala_dense_linalg_acceptance_case_results()
}

pub fn dense_linalg_acceptance_cases() -> &'static [HalaDenseLinalgAcceptanceCase] {
    hala_dense_linalg_acceptance_cases()
}

pub fn dense_linalg_acceptance_case(
    case_id: &str,
) -> Option<&'static HalaDenseLinalgAcceptanceCase> {
    hala_dense_linalg_acceptance_case(case_id)
}

pub fn dense_linalg_acceptance_case_result(
    case_id: &str,
) -> Option<&'static HalaDenseLinalgAcceptanceCaseResult> {
    hala_dense_linalg_acceptance_case_result(case_id)
}

pub fn dense_linalg_acceptance_report() -> &'static HalaDenseLinalgAcceptanceReport {
    hala_dense_linalg_acceptance_report()
}

pub fn dense_linalg_workspace_entry() -> HalaDenseLinalgWorkspaceEntry {
    hala_dense_linalg_workspace_entry()
}

pub fn dense_linalg_workspace_entry_formal_object_records(
    sample_id: &str,
) -> Vec<HalaDenseLinalgFormalObjectRecord> {
    hala_dense_linalg_workspace_entry_formal_object_records(sample_id)
}

pub fn dense_linalg_workspace_entry_formal_object_record_map(
    sample_id: &str,
) -> BTreeMap<&'static str, HalaDenseLinalgFormalObjectRecord> {
    hala_dense_linalg_workspace_entry_formal_object_record_map(sample_id)
}

pub fn dense_linalg_workspace_entry_formal_object_record(
    sample_id: &str,
    object_id: &str,
) -> Option<HalaDenseLinalgFormalObjectRecord> {
    hala_dense_linalg_workspace_entry_formal_object_record(sample_id, object_id)
}

pub fn dense_linalg_workspace_entry_package_record(
    sample_id: &str,
    package_id: &str,
) -> Option<HalaDenseLinalgPackageRecord> {
    hala_dense_linalg_workspace_entry_package_record(sample_id, package_id)
}

pub fn dense_linalg_workspace_entry_package_record_map(
    sample_id: &str,
) -> BTreeMap<&'static str, HalaDenseLinalgPackageRecord> {
    hala_dense_linalg_workspace_entry_package_record_map(sample_id)
}

pub fn dense_linalg_workspace_entry_package_records(
    sample_id: &str,
) -> Vec<HalaDenseLinalgPackageRecord> {
    hala_dense_linalg_workspace_entry_package_records(sample_id)
}

pub fn dense_linalg_workspace_route_payloads_for_sample(
    sample_id: &str,
) -> Vec<HalaDenseLinalgWorkspaceRoutePayload> {
    hala_dense_linalg_workspace_route_payloads_for_sample(sample_id)
}

pub fn dense_linalg_workspace_route_payload_for_sample(
    sample_id: &str,
    route_id: &str,
) -> Option<HalaDenseLinalgWorkspaceRoutePayload> {
    hala_dense_linalg_workspace_route_payload_for_sample(sample_id, route_id)
}

pub fn dense_linalg_workspace_route_payload_for_target(
    sample_id: &str,
    target: &str,
) -> Option<HalaDenseLinalgWorkspaceRoutePayload> {
    hala_dense_linalg_workspace_route_payload_for_target(sample_id, target)
}

pub fn dense_linalg_workspace_route_payload_for_package(
    sample_id: &str,
    package_id: &str,
) -> Option<HalaDenseLinalgWorkspaceRoutePayload> {
    hala_dense_linalg_workspace_route_payload_for_package(sample_id, package_id)
}

pub fn dense_linalg_workspace_route_payload_map_for_sample(
    sample_id: &str,
) -> BTreeMap<&'static str, HalaDenseLinalgWorkspaceRoutePayload> {
    hala_dense_linalg_workspace_route_payload_map_for_sample(sample_id)
}

/// LU decomposition result
pub struct LU {
    pub l: Vec<Vec<f64>>,
    pub u: Vec<Vec<f64>>,
    pub pivots: Vec<usize>,
}

/// QR decomposition result
pub struct QR {
    pub q: Vec<Vec<f64>>,
    pub r: Vec<Vec<f64>>,
}

/// LDL decomposition result
pub struct LDL {
    pub l: Vec<Vec<f64>>,
    pub d: Vec<f64>,
}

/// SVD result
pub struct SVD {
    pub u: Vec<Vec<f64>>,
    pub s: Vec<f64>,
    pub vt: Vec<Vec<f64>>,
}

// ── Matrix helpers ──

pub fn mat_new(rows: usize, cols: usize) -> Vec<Vec<f64>> {
    vec![vec![0.0; cols]; rows]
}

pub fn mat_eye(n: usize) -> Vec<Vec<f64>> {
    let mut m = mat_new(n, n);
    for i in 0..n {
        m[i][i] = 1.0;
    }
    m
}

pub fn mat_mul(a: &[Vec<f64>], b: &[Vec<f64>]) -> Vec<Vec<f64>> {
    let m = a.len();
    let n = b[0].len();
    let k = b.len();
    let mut c = mat_new(m, n);
    for i in 0..m {
        for j in 0..n {
            for p in 0..k {
                c[i][j] += a[i][p] * b[p][j];
            }
        }
    }
    c
}

pub fn mat_transpose(a: &[Vec<f64>]) -> Vec<Vec<f64>> {
    let m = a.len();
    let n = a[0].len();
    let mut t = mat_new(n, m);
    for i in 0..m {
        for j in 0..n {
            t[j][i] = a[i][j];
        }
    }
    t
}

pub fn vec_dot(a: &[f64], b: &[f64]) -> f64 {
    a.iter().zip(b.iter()).map(|(x, y)| x * y).sum()
}

pub fn vec_norm(a: &[f64]) -> f64 {
    a.iter().map(|x| x * x).sum::<f64>().sqrt()
}

// ── LU decomposition with partial pivoting ──

pub fn lu(a: &[Vec<f64>]) -> Result<LU, &'static str> {
    let n = a.len();
    if n == 0 || a[0].len() != n {
        return Err("Square matrix required");
    }
    let mut u: Vec<Vec<f64>> = a.to_vec();
    let mut l = mat_eye(n);
    let mut pivots: Vec<usize> = (0..n).collect();

    for col in 0..n {
        let max_row = (col..n)
            .max_by(|&i, &j| u[i][col].abs().partial_cmp(&u[j][col].abs()).unwrap())
            .unwrap();
        if u[max_row][col].abs() < 1e-14 {
            return Err("Singular matrix");
        }
        if max_row != col {
            u.swap(col, max_row);
            pivots.swap(col, max_row);
            for k in 0..col {
                l[col][k] = l[col][k];
                let tmp = l[col][k];
                l[col][k] = l[max_row][k];
                l[max_row][k] = tmp;
            }
        }
        for row in (col + 1)..n {
            let factor = u[row][col] / u[col][col];
            l[row][col] = factor;
            for j in col..n {
                u[row][j] -= factor * u[col][j];
            }
        }
    }
    Ok(LU { l, u, pivots })
}

// ── QR decomposition (Gram-Schmidt) ──

pub fn qr(a: &[Vec<f64>]) -> Result<QR, &'static str> {
    let m = a.len();
    if m == 0 {
        return Err("Empty matrix");
    }
    let n = a[0].len();
    let mut q = mat_new(m, n);
    let mut r = mat_new(n, n);

    for j in 0..n {
        let mut v: Vec<f64> = (0..m).map(|i| a[i][j]).collect();
        for i in 0..j {
            let qi: Vec<f64> = (0..m).map(|k| q[k][i]).collect();
            r[i][j] = vec_dot(&qi, &v);
            for k in 0..m {
                v[k] -= r[i][j] * qi[k];
            }
        }
        r[j][j] = vec_norm(&v);
        if r[j][j].abs() < 1e-14 {
            return Err("Rank deficient");
        }
        for k in 0..m {
            q[k][j] = v[k] / r[j][j];
        }
    }
    Ok(QR { q, r })
}

// ── Solve Ax = b ──

pub fn solve(a: &[Vec<f64>], b: &[f64]) -> Result<Vec<f64>, &'static str> {
    let n = a.len();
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
        if aug[col][col].abs() < 1e-14 {
            return Err("Singular matrix");
        }
        for row in (col + 1)..n {
            let factor = aug[row][col] / aug[col][col];
            for j in col..=n {
                aug[row][j] -= factor * aug[col][j];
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

// ── Determinant ──

pub fn det(a: &[Vec<f64>]) -> Result<f64, &'static str> {
    let n = a.len();
    let mut m: Vec<Vec<f64>> = a.to_vec();
    let mut d = 1.0;
    for col in 0..n {
        let max_row = (col..n)
            .max_by(|&i, &j| m[i][col].abs().partial_cmp(&m[j][col].abs()).unwrap())
            .unwrap();
        if max_row != col {
            m.swap(col, max_row);
            d = -d;
        }
        if m[col][col].abs() < 1e-15 {
            return Ok(0.0);
        }
        d *= m[col][col];
        for row in (col + 1)..n {
            let factor = m[row][col] / m[col][col];
            for j in col..n {
                m[row][j] -= factor * m[col][j];
            }
        }
    }
    Ok(d)
}

// ── Inverse ──

pub fn inv(a: &[Vec<f64>]) -> Result<Vec<Vec<f64>>, &'static str> {
    let n = a.len();
    let mut aug: Vec<Vec<f64>> = Vec::with_capacity(n);
    for i in 0..n {
        let mut r = a[i].clone();
        for j in 0..n {
            r.push(if i == j { 1.0 } else { 0.0 });
        }
        aug.push(r);
    }
    for col in 0..n {
        let max_row = (col..n)
            .max_by(|&i, &j| aug[i][col].abs().partial_cmp(&aug[j][col].abs()).unwrap())
            .unwrap();
        aug.swap(col, max_row);
        if aug[col][col].abs() < 1e-14 {
            return Err("Singular matrix");
        }
        let pivot = aug[col][col];
        for j in 0..2 * n {
            aug[col][j] /= pivot;
        }
        for row in 0..n {
            if row == col {
                continue;
            }
            let factor = aug[row][col];
            for j in 0..2 * n {
                aug[row][j] -= factor * aug[col][j];
            }
        }
    }
    Ok(aug.iter().map(|r| r[n..].to_vec()).collect())
}

// ── Trace ──

pub fn trace(a: &[Vec<f64>]) -> f64 {
    let n = a.len().min(a[0].len());
    (0..n).map(|i| a[i][i]).sum()
}

// ── Matrix norm ──

pub fn norm_frobenius(a: &[Vec<f64>]) -> f64 {
    a.iter()
        .flat_map(|r| r.iter())
        .map(|x| x * x)
        .sum::<f64>()
        .sqrt()
}

// ── Conjugate Gradient solver ──

pub fn cg_solve(
    a: &[Vec<f64>],
    b: &[f64],
    tol: f64,
    max_iter: usize,
) -> Result<Vec<f64>, &'static str> {
    let n = b.len();
    let mut x = vec![0.0; n];
    let mut r = b.to_vec();
    let mut p = r.clone();
    let mut rs_old: f64 = r.iter().map(|v| v * v).sum();

    for _ in 0..max_iter {
        let mut ap = vec![0.0; n];
        for i in 0..n {
            for j in 0..n {
                ap[i] += a[i][j] * p[j];
            }
        }
        let pap: f64 = p.iter().zip(ap.iter()).map(|(a, b)| a * b).sum();
        if pap.abs() < 1e-30 {
            break;
        }
        let alpha = rs_old / pap;
        for i in 0..n {
            x[i] += alpha * p[i];
            r[i] -= alpha * ap[i];
        }
        let rs_new: f64 = r.iter().map(|v| v * v).sum();
        if rs_new.sqrt() < tol {
            return Ok(x);
        }
        let beta = rs_new / rs_old;
        for i in 0..n {
            p[i] = r[i] + beta * p[i];
        }
        rs_old = rs_new;
    }
    Ok(x)
}

// ── GMRES ──

pub fn gmres(
    a: &[Vec<f64>],
    b: &[f64],
    tol: f64,
    max_iter: usize,
    restart: usize,
) -> Result<Vec<f64>, &'static str> {
    let n = b.len();
    let mut x = vec![0.0; n];

    for _ in 0..max_iter / restart.max(1) {
        let mut r = b.to_vec();
        for i in 0..n {
            for j in 0..n {
                r[i] -= a[i][j] * x[j];
            }
        }
        let beta = vec_norm(&r);
        if beta < tol {
            return Ok(x);
        }

        let m = restart.min(n);
        let mut v = vec![vec![0.0; n]; m + 1];
        for i in 0..n {
            v[0][i] = r[i] / beta;
        }
        let mut h = vec![vec![0.0; m]; m + 1];
        let mut g = vec![0.0; m + 1];
        g[0] = beta;
        let mut cs = vec![0.0; m];
        let mut sn = vec![0.0; m];

        let mut j = 0;
        while j < m {
            // w = A * v[j]
            let mut w = vec![0.0; n];
            for i in 0..n {
                for k in 0..n {
                    w[i] += a[i][k] * v[j][k];
                }
            }
            for i in 0..=j {
                h[i][j] = vec_dot(&w, &v[i]);
                for k in 0..n {
                    w[k] -= h[i][j] * v[i][k];
                }
            }
            h[j + 1][j] = vec_norm(&w);
            if h[j + 1][j].abs() < 1e-14 {
                break;
            }
            for k in 0..n {
                v[j + 1][k] = w[k] / h[j + 1][j];
            }

            // Apply previous Givens rotations
            for i in 0..j {
                let tmp = cs[i] * h[i][j] + sn[i] * h[i + 1][j];
                h[i + 1][j] = -sn[i] * h[i][j] + cs[i] * h[i + 1][j];
                h[i][j] = tmp;
            }
            let rr = (h[j][j] * h[j][j] + h[j + 1][j] * h[j + 1][j]).sqrt();
            cs[j] = h[j][j] / rr;
            sn[j] = h[j + 1][j] / rr;
            h[j][j] = rr;
            h[j + 1][j] = 0.0;
            let tmp = cs[j] * g[j];
            g[j + 1] = -sn[j] * g[j];
            g[j] = tmp;

            if g[j + 1].abs() < tol {
                j += 1;
                break;
            }
            j += 1;
        }

        // Back substitution
        let mut y = vec![0.0; j];
        for i in (0..j).rev() {
            y[i] = g[i];
            for k in (i + 1)..j {
                y[i] -= h[i][k] * y[k];
            }
            y[i] /= h[i][i];
        }
        for i in 0..n {
            for k in 0..j {
                x[i] += y[k] * v[k][i];
            }
        }
    }
    Ok(x)
}

// ── Kronecker product ──

pub fn kron(a: &[Vec<f64>], b: &[Vec<f64>]) -> Vec<Vec<f64>> {
    let (ma, na) = (a.len(), a[0].len());
    let (mb, nb) = (b.len(), b[0].len());
    let mut result = mat_new(ma * mb, na * nb);
    for i in 0..ma {
        for j in 0..na {
            for k in 0..mb {
                for l in 0..nb {
                    result[i * mb + k][j * nb + l] = a[i][j] * b[k][l];
                }
            }
        }
    }
    result
}

// ── Cholesky decomposition ──

pub fn cholesky(a: &[Vec<f64>]) -> Result<Vec<Vec<f64>>, &'static str> {
    let n = a.len();
    let mut l = mat_new(n, n);
    for i in 0..n {
        for j in 0..=i {
            let mut sum = 0.0;
            for k in 0..j {
                sum += l[i][k] * l[j][k];
            }
            if i == j {
                let val = a[i][i] - sum;
                if val <= 0.0 {
                    return Err("Not positive definite");
                }
                l[i][j] = val.sqrt();
            } else {
                l[i][j] = (a[i][j] - sum) / l[j][j];
            }
        }
    }
    Ok(l)
}

// ── Least squares ──

pub fn ldl(a: &[Vec<f64>]) -> Result<LDL, &'static str> {
    let n = a.len();
    if n == 0 || a[0].len() != n {
        return Err("Square matrix required");
    }

    for i in 0..n {
        for j in 0..n {
            if (a[i][j] - a[j][i]).abs() > 1e-12 {
                return Err("Symmetric matrix required");
            }
        }
    }

    let mut l = mat_eye(n);
    let mut d = vec![0.0; n];

    for j in 0..n {
        let mut dj = a[j][j];
        for k in 0..j {
            dj -= l[j][k] * l[j][k] * d[k];
        }
        if dj.abs() < 1e-14 {
            return Err("Zero or near-zero pivot");
        }
        d[j] = dj;

        for i in (j + 1)..n {
            let mut lij = a[i][j];
            for k in 0..j {
                lij -= l[i][k] * l[j][k] * d[k];
            }
            l[i][j] = lij / dj;
        }
    }

    Ok(LDL { l, d })
}

pub fn lstsq(a: &[Vec<f64>], b: &[f64]) -> Result<Vec<f64>, &'static str> {
    let at = mat_transpose(a);
    let ata = mat_mul(&at, a);
    let atb: Vec<f64> = (0..at.len()).map(|i| vec_dot(&at[i], b)).collect();
    solve(&ata, &atb)
}

// ── Eigenvalues (QR algorithm for symmetric matrices) ──

pub fn eig_symmetric(a: &[Vec<f64>], max_iter: usize) -> Vec<f64> {
    let n = a.len();
    let mut m: Vec<Vec<f64>> = a.to_vec();
    for _ in 0..max_iter {
        if let Ok(qr_result) = qr(&m) {
            m = mat_mul(&qr_result.r, &qr_result.q);
        } else {
            break;
        }
    }
    (0..n).map(|i| m[i][i]).collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_solve() {
        let a = vec![vec![2.0, 1.0], vec![1.0, 3.0]];
        let b = vec![5.0, 7.0];
        let x = solve(&a, &b).unwrap();
        assert!((x[0] - 1.6).abs() < 1e-10);
        assert!((x[1] - 1.8).abs() < 1e-10);
    }

    #[test]
    fn test_det() {
        let a = vec![vec![1.0, 2.0], vec![3.0, 4.0]];
        assert!((det(&a).unwrap() - (-2.0)).abs() < 1e-10);
    }

    #[test]
    fn test_cholesky() {
        let a = vec![vec![4.0, 2.0], vec![2.0, 3.0]];
        let l = cholesky(&a).unwrap();
        assert!((l[0][0] - 2.0).abs() < 1e-10);
    }

    #[test]
    fn test_ldl() {
        let a = vec![
            vec![2.0, 1.0, 0.0],
            vec![1.0, 0.0, 1.0],
            vec![0.0, 1.0, 2.0],
        ];
        let factor = ldl(&a).unwrap();
        assert_eq!(factor.d.len(), 3);
        assert!((factor.l[1][0] - 0.5).abs() < 1e-10);
        assert!((factor.d[1] + 0.5).abs() < 1e-10);
    }

    #[test]
    fn test_dense_linalg_shared_writeback_queries() {
        assert_eq!(
            hala_dense_linalg_shared_writeback_items(),
            &HALA_DENSE_LINALG_SHARED_WRITEBACK_ITEMS
        );
        assert_eq!(
            dense_linalg_shared_writeback_item_ids(),
            HALA_DENSE_LINALG_SHARED_WRITEBACK_ITEM_IDS
        );

        for item_id in HALA_DENSE_LINALG_SHARED_WRITEBACK_ITEM_IDS {
            let item = hala_dense_linalg_shared_writeback_item(item_id).unwrap();
            assert_eq!(dense_linalg_shared_writeback_item(item_id), Some(item));
            assert!(!item.item_kind.is_empty());
            assert!(!item.destination_asset.is_empty());
            assert!(!item.source_assets.is_empty());
            assert!(!item.reused_by_workflows.is_empty());
            assert!(!item.freeze_requirement.is_empty());
        }

        assert!(hala_dense_linalg_shared_writeback_item("missing.item").is_none());
        assert!(dense_linalg_shared_writeback_item("   ").is_none());

        let modeling = hala_dense_linalg_shared_writeback_items_for_workflow_lane(
            "matrix_tensor_object_modeling",
        );
        assert_eq!(modeling.len(), 2);
        assert!(modeling
            .iter()
            .any(|item| { item.item_id == "writeback.matrix_property_archive_contract" }));
        assert!(modeling.iter().any(|item| {
            item.item_id == "writeback.layout_descriptor_and_sparse_materialization_diagnostics"
        }));

        let loading = dense_linalg_shared_writeback_items_for_workflow_lane(
            "dense_sparse_preparation_loading",
        );
        assert_eq!(loading.len(), 3);
        assert!(loading
            .iter()
            .any(|item| { item.item_id == "writeback.workspace_allocator_budget_templates" }));

        let strategy = hala_dense_linalg_shared_writeback_items_for_workflow_lane(
            "decomposition_and_solver_strategy_configuration",
        );
        assert_eq!(strategy.len(), 3);
        assert!(strategy
            .iter()
            .any(|item| { item.item_id == "writeback.validation_threshold_templates" }));

        let runtime_error_model =
            hala_dense_linalg_shared_writeback_items_for_shared_foundation_area(
                "runtime.error_model",
            );
        assert_eq!(runtime_error_model.len(), 2);
        assert!(runtime_error_model
            .iter()
            .all(|item| { item.shared_foundation_area == "runtime.error_model" }));

        let allocator =
            dense_linalg_shared_writeback_items_for_shared_foundation_area("memory.object_pool");
        assert_eq!(allocator.len(), 1);
        assert_eq!(
            allocator[0].item_id,
            "writeback.workspace_allocator_budget_templates"
        );

        assert!(hala_dense_linalg_shared_writeback_items_for_workflow_lane("   ").is_empty());
        assert!(dense_linalg_shared_writeback_items_for_shared_foundation_area(" ").is_empty());
    }

    #[test]
    fn test_dense_linalg_task_sheet_queries() {
        assert_eq!(hala_dense_linalg_task_sheet().len(), 3);
        assert_eq!(dense_linalg_task_sheet(), &HALA_DENSE_LINALG_TASK_SHEET);
        assert_eq!(dense_linalg_task_ids(), HALA_DENSE_LINALG_TASK_IDS);

        for task_id in HALA_DENSE_LINALG_TASK_IDS {
            let entry = hala_dense_linalg_task_sheet_entry(task_id).unwrap();
            assert_eq!(dense_linalg_task_sheet_entry(task_id), Some(entry));
            assert_eq!(entry.status, "public");
            assert!(entry.public);
            assert!(!entry.operations.is_empty());
            assert!(!entry.asset_paths.is_empty());
            assert!(!entry.required_outputs.is_empty());
            assert!(!entry.acceptance_case_ids.is_empty());
        }

        assert!(hala_dense_linalg_task_sheet_entry("task.dense_linalg.missing").is_none());

        let modeling =
            hala_dense_linalg_task_sheet_for_workflow_lane("matrix_tensor_object_modeling");
        assert_eq!(modeling.len(), 2);
        assert!(modeling
            .iter()
            .any(|entry| entry.task_id == "task.dense_linalg.teaching.001"));
        assert!(modeling
            .iter()
            .any(|entry| entry.task_id == "task.dense_linalg.research.001"));

        let loading =
            hala_dense_linalg_task_sheet_for_workflow_lane("dense_sparse_preparation_loading");
        assert_eq!(loading.len(), 1);
        assert_eq!(loading[0].task_id, "task.dense_linalg.loading.001");

        let algorithm_engineer =
            hala_dense_linalg_task_sheet_for_role("linear_algebra_domain_algorithm_engineer");
        assert_eq!(algorithm_engineer.len(), 1);
        assert_eq!(
            algorithm_engineer[0].task_id,
            "task.dense_linalg.research.001"
        );

        let application_researcher =
            dense_linalg_task_sheet_for_role("linear_algebra_application_researcher");
        assert_eq!(application_researcher.len(), 2);
        assert!(application_researcher
            .iter()
            .any(|entry| entry.task_id == "task.dense_linalg.teaching.001"));
        assert!(application_researcher
            .iter()
            .any(|entry| entry.task_id == "task.dense_linalg.loading.001"));
        assert!(dense_linalg_task_sheet_for_role("missing.role").is_empty());
        assert!(hala_dense_linalg_task_sheet_for_role("  ").is_empty());

        let lu = hala_dense_linalg_task_sheet_for_operation("LU");
        assert_eq!(lu.len(), 1);
        assert_eq!(lu[0].task_id, "task.dense_linalg.teaching.001");

        let solve = dense_linalg_task_sheet_for_operation(" solve ");
        assert_eq!(solve.len(), 1);
        assert_eq!(solve[0].task_id, "task.dense_linalg.loading.001");

        let eigh = hala_dense_linalg_task_sheet_for_operation("eigh");
        assert_eq!(eigh.len(), 1);
        assert_eq!(eigh[0].task_id, "task.dense_linalg.research.001");

        assert!(dense_linalg_task_sheet_for_operation("missing.operation").is_empty());
        assert!(hala_dense_linalg_task_sheet_for_operation("  ").is_empty());

        let strategy = dense_linalg_task_sheet_for_workflow_lane(
            "decomposition_and_solver_strategy_configuration",
        );
        assert_eq!(strategy.len(), 3);
        assert!(strategy
            .iter()
            .any(|entry| entry.task_id == "task.dense_linalg.teaching.001"));
        assert!(strategy
            .iter()
            .any(|entry| entry.task_id == "task.dense_linalg.research.001"));
        assert!(strategy
            .iter()
            .any(|entry| entry.task_id == "task.dense_linalg.loading.001"));

        let public_entries = hala_dense_linalg_public_task_sheet();
        assert_eq!(public_entries.len(), 3);
        assert!(public_entries.iter().all(|entry| entry.public));
        assert_eq!(dense_linalg_public_task_sheet(), public_entries);
    }

    #[test]
    fn test_dense_linalg_foundation_contracts() {
        let contracts = hala_dense_linalg_foundation_contracts();
        let acceptance_report = hala_dense_linalg_acceptance_report();
        let readiness = hala_dense_linalg_foundation_readiness();
        let workspace = hala_dense_linalg_workspace_entry();
        let assets = hala_dense_linalg_assets();

        assert_eq!(contracts.packet, HALA_DENSE_LINALG_FOUNDATION_PACKET);
        assert_eq!(
            contracts.version_semantics,
            HALA_DENSE_LINALG_OBJECT_VERSION_TAG
        );
        assert_eq!(contracts.formal_objects.len(), 4);
        assert_eq!(contracts.workflows.len(), 3);
        assert_eq!(contracts.acceptance_gates.len(), 9);
        assert_eq!(contracts.task_sheet.len(), 3);
        assert_eq!(contracts.template_assets.len(), 4);
        assert_eq!(contracts.public_capabilities.len(), 36);
        assert_eq!(contracts.internal_validation_capabilities.len(), 6);
        assert_eq!(contracts.runtime_alignment.len(), 5);
        assert_eq!(contracts.stage_deliverables.len(), 8);
        assert_eq!(contracts.shared_writeback_items.len(), 4);
        assert_eq!(contracts.capability_contracts.len(), 10);
        assert_eq!(
            contracts.workspace_entry_id,
            HALA_DENSE_LINALG_WORKSPACE_ENTRY_ID
        );
        assert_eq!(
            contracts.workspace_entry_asset,
            HALA_DENSE_LINALG_WORKSPACE_ENTRY_ASSET
        );
        assert_eq!(contracts.workspace_routes.len(), 3);
        assert_eq!(contracts.external_bridges.len(), 4);
        assert_eq!(contracts.external_bridge_policy.len(), 5);
        assert_eq!(contracts.regression_samples.len(), 8);
        assert_eq!(contracts.task_ids.len(), 3);
        assert_eq!(
            contracts.external_bridge_policy,
            &HALA_DENSE_LINALG_EXTERNAL_BRIDGE_POLICY
        );
        assert_eq!(contracts.workflows[0].status, "public");
        assert!(contracts.workflows[0]
            .entrypoints
            .contains(&"dense_linalg_result_object_pack"));
        assert!(contracts.workflows[1]
            .entrypoints
            .contains(&"dense_linalg_workspace_cache_pack"));
        assert!(contracts.workflows[2]
            .entrypoints
            .contains(&"dense_linalg_workspace_entry"));
        assert!(!contracts.stage_deliverables[0].summary.is_empty());
        assert_eq!(workspace.entry_id, HALA_DENSE_LINALG_WORKSPACE_ENTRY_ID);
        assert_eq!(workspace.version_tag, HALA_DENSE_LINALG_OBJECT_VERSION_TAG);
        assert_eq!(
            workspace.foundation_packet,
            HALA_DENSE_LINALG_FOUNDATION_PACKET
        );
        assert_eq!(
            workspace.foundation_packet_asset,
            HALA_DENSE_LINALG_FOUNDATION_PACKET_ASSET
        );
        assert_eq!(
            workspace.task_sheet_asset,
            HALA_DENSE_LINALG_TASK_SHEET_ASSET
        );
        assert_eq!(workspace.task_sheet, &HALA_DENSE_LINALG_TASK_SHEET);
        assert_eq!(
            workspace.workspace_asset_path,
            HALA_DENSE_LINALG_WORKSPACE_ASSET_PATH
        );
        assert_eq!(workspace.status, "ready");
        assert!(workspace.ready);
        assert_eq!(
            workspace.route_count,
            HALA_DENSE_LINALG_WORKSPACE_ROUTES.len()
        );
        assert_eq!(
            workspace.public_sample_count,
            HALA_DENSE_LINALG_REGRESSION_SAMPLE_IDS.len()
        );
        assert_eq!(
            workspace.formal_object_ids,
            &HALA_DENSE_LINALG_FORMAL_OBJECT_IDS
        );
        assert_eq!(
            workspace.capability_contract_ids,
            &HALA_DENSE_LINALG_CAPABILITY_CONTRACT_IDS
        );
        assert_eq!(
            workspace.shared_writeback_item_ids,
            &HALA_DENSE_LINALG_SHARED_WRITEBACK_ITEM_IDS
        );
        assert_eq!(
            workspace.shared_writeback_items,
            &HALA_DENSE_LINALG_SHARED_WRITEBACK_ITEMS
        );
        assert_eq!(
            workspace.regression_sample_ids,
            &HALA_DENSE_LINALG_REGRESSION_SAMPLE_IDS
        );
        assert_eq!(workspace.task_ids.len(), 3);
        assert_eq!(workspace.task_sheet.len(), 3);
        assert_eq!(
            workspace.acceptance_gate_ids,
            &HALA_DENSE_LINALG_ACCEPTANCE_GATE_IDS
        );
        assert_eq!(
            workspace.acceptance_case_ids,
            &HALA_DENSE_LINALG_ACCEPTANCE_CASE_IDS
        );
        assert_eq!(
            workspace.supported_package_kinds,
            &HALA_DENSE_LINALG_SUPPORTED_PACKAGE_KINDS
        );
        assert_eq!(
            workspace.acceptance_report_asset,
            HALA_DENSE_LINALG_ACCEPTANCE_REPORT_ASSET
        );
        assert_eq!(
            workspace.foundation_readiness_asset,
            HALA_DENSE_LINALG_FOUNDATION_READINESS_ASSET
        );
        assert_eq!(
            workspace.integration_targets,
            &HALA_DENSE_LINALG_INTEGRATION_TARGETS
        );
        assert_eq!(workspace.workspace_routes.len(), 3);
        assert_eq!(
            workspace.supported_package_kinds.len(),
            workspace.workspace_routes.len()
        );
        assert!(workspace
            .supported_package_kinds
            .iter()
            .zip(workspace.workspace_routes.iter())
            .all(|(package_id, route)| package_id == &route.package_id));
        assert_eq!(
            workspace.workspace_routes[0].target,
            "unified_desktop_shell_workspace"
        );
        assert_eq!(
            workspace.resource_asset_path,
            HALA_DENSE_LINALG_WORKSPACE_ENTRY_ASSET
        );
        assert_eq!(workspace.asset_path, HALA_DENSE_LINALG_WORKSPACE_ASSET_PATH);
        assert_eq!(
            hala_dense_linalg_runtime_alignment(),
            &HALA_DENSE_LINALG_RUNTIME_ALIGNMENT
        );
        assert_eq!(
            hala_dense_linalg_reference_profiles(),
            &HALA_DENSE_LINALG_REFERENCE_PROFILES
        );
        assert_eq!(
            hala_dense_linalg_asset_paths(),
            &HALA_DENSE_LINALG_ASSET_PATHS
        );
        assert!(hala_dense_linalg_asset_paths()
            .contains(&HALA_DENSE_LINALG_FOUNDATION_READINESS_RESOURCE_ASSET));
        assert!(hala_dense_linalg_asset_paths().contains(&HALA_DENSE_LINALG_WORKSPACE_ENTRY_ASSET));
        assert_eq!(
            hala_dense_linalg_internal_validation_capability_ids(),
            &HALA_DENSE_LINALG_INTERNAL_VALIDATION_CAPABILITIES
        );
        assert_eq!(
            dense_linalg_integration_targets(),
            &HALA_DENSE_LINALG_INTEGRATION_TARGETS
        );
        assert_eq!(
            dense_linalg_hardware_evaluation_lanes(),
            &HALA_DENSE_LINALG_HARDWARE_EVALUATION_LANES
        );
        assert_eq!(
            hala_dense_linalg_formal_object("matrix_property_archive")
                .unwrap()
                .display_name,
            "Matrix Property Archive"
        );
        assert_eq!(
            hala_dense_linalg_formal_objects_for_workflow_lane("matrix_tensor_object_modeling")
                .iter()
                .map(|item| item.object_id)
                .collect::<Vec<_>>(),
            vec!["matrix_property_archive", "layout_descriptor"]
        );
        assert_eq!(
            hala_dense_linalg_capability_contract("dense_linalg_workspace_entry")
                .unwrap()
                .whole_machine_entry_required,
            true
        );
        assert_eq!(
            hala_dense_linalg_capability_contract("native_general_eig_path")
                .unwrap()
                .promotion_stage,
            "cross_module_collaboration"
        );
        let public_contracts = hala_dense_linalg_public_capability_contracts();
        assert_eq!(public_contracts.len(), 5);
        assert!(public_contracts
            .iter()
            .all(|item| item.commitment == HalaDenseLinalgCommitmentLevel::PublicMainline));
        let internal_contracts = hala_dense_linalg_internal_validation_capability_contracts();
        assert_eq!(internal_contracts.len(), 5);
        assert!(internal_contracts
            .iter()
            .all(|item| item.commitment == HalaDenseLinalgCommitmentLevel::InternalValidation));
        let foundation_promotion =
            dense_linalg_capability_contracts_for_promotion_stage("foundation_freeze");
        assert_eq!(foundation_promotion.len(), 5);
        assert!(foundation_promotion
            .iter()
            .any(|item| item.capability_id == "dense_linalg_workspace_entry"));
        let performance_promotion =
            hala_dense_linalg_capability_contracts_for_promotion_stage("performance_closure");
        assert_eq!(performance_promotion.len(), 3);
        assert!(performance_promotion
            .iter()
            .all(|item| item.promotion_stage == "performance_closure"));
        assert!(hala_dense_linalg_capability_contracts_for_promotion_stage("   ").is_empty());
        assert_eq!(
            hala_dense_linalg_workflow_contract("matrix_tensor_object_modeling")
                .unwrap()
                .reference_profile,
            "matlab_linear_algebra_workflow_reference"
        );
        assert_eq!(
            hala_dense_linalg_workflow_contracts_for_formal_object("result_validation_report")
                .iter()
                .map(|item| item.workflow_id)
                .collect::<Vec<_>>(),
            vec!["decomposition_and_solver_strategy_configuration"]
        );
        assert_eq!(
            hala_dense_linalg_acceptance_gate("public_acceptance_case_pass")
                .unwrap()
                .metric_id,
            "public_acceptance_case_pass_ratio"
        );
        assert_eq!(
            hala_dense_linalg_task_sheet_entry("task.dense_linalg.loading.001")
                .unwrap()
                .version_tag,
            "dense-linalg-task-sheet.v2"
        );
        assert_eq!(
            hala_dense_linalg_template_asset("dense_linalg_teaching_sample")
                .unwrap()
                .workflow_id,
            "matrix_tensor_object_modeling"
        );
        assert_eq!(
            hala_dense_linalg_stage_deliverable("workspace_entry_bundle")
                .unwrap()
                .asset_path,
            "desktop_shell.workspace/dense_linalg_workspace_entry"
        );
        assert_eq!(
            hala_dense_linalg_stage_deliverable("foundation_readiness_bundle")
                .unwrap()
                .asset_path,
            "foundation_readiness/dense_linalg_foundation_readiness"
        );
        assert_eq!(
            hala_dense_linalg_workspace_route("dense_linalg.task_scheduler_entry")
                .unwrap()
                .package_id,
            "decomposition_workspace_cache_package/workspace_cache_pack"
        );
        assert_eq!(
            hala_dense_linalg_workspace_route_for_target("unified_project_engineering_space")
                .unwrap()
                .route_id,
            "dense_linalg.project_space_entry"
        );
        assert_eq!(
            dense_linalg_workspace_route_for_package(
                "linear_algebra_result_object_package/result_object_pack"
            )
            .unwrap()
            .target,
            "unified_desktop_shell_workspace"
        );
        assert_eq!(
            hala_dense_linalg_workspace_routes_for_required_object("workspace_budget_table")
                .iter()
                .map(|item| item.route_id)
                .collect::<Vec<_>>(),
            vec![
                "dense_linalg.desktop_workspace_entry",
                "dense_linalg.task_scheduler_entry",
                "dense_linalg.project_space_entry"
            ]
        );
        assert_eq!(
            hala_dense_linalg_task_sheet_for_required_output("workspace_budget_table")
                .iter()
                .map(|item| item.task_id)
                .collect::<Vec<_>>(),
            vec![
                "task.dense_linalg.teaching.001",
                "task.dense_linalg.loading.001"
            ]
        );
        assert_eq!(
            hala_dense_linalg_external_bridge("matlab_linear_algebra_workflow_reference")
                .unwrap()
                .reference_project,
            "MATLAB Linear Algebra"
        );
        assert!(
            !hala_dense_linalg_external_bridge("numpy_runtime_fallback_bridge")
                .unwrap()
                .replacement_plan
                .is_empty()
        );
        assert_eq!(
            hala_dense_linalg_regression_sample("dense_teaching_lu_3x3")
                .unwrap()
                .operation,
            "lu"
        );
        assert_eq!(
            hala_dense_linalg_regression_sample("dense_research_eigh_symmetric_3")
                .unwrap()
                .operation,
            "eigh"
        );
        assert_eq!(
            hala_dense_linalg_regression_sample("dense_research_ldl_indefinite_3")
                .unwrap()
                .operation,
            "ldl"
        );
        assert_eq!(
            acceptance_report.version_tag,
            HALA_DENSE_LINALG_OBJECT_VERSION_TAG
        );
        assert_eq!(
            acceptance_report.report_id,
            "acceptance_report.dense_linalg_foundation"
        );
        assert_eq!(acceptance_report.case_results.len(), 8);
        assert_eq!(acceptance_report.gate_evaluations.len(), 9);
        assert_eq!(acceptance_report.public_case_count, 8);
        assert_eq!(acceptance_report.passed_case_count, 8);
        assert!(acceptance_report.failed_case_ids.is_empty());
        assert!(acceptance_report.passed);
        assert_eq!(
            acceptance_report.public_entrypoint_coverage_ratio,
            readiness.public_entrypoint_coverage_ratio
        );
        assert_eq!(
            acceptance_report.formal_object_coverage_ratio,
            readiness.formal_object_coverage_ratio
        );
        assert_eq!(
            acceptance_report.required_workflow_coverage_ratio,
            readiness.required_workflow_coverage_ratio
        );
        assert_eq!(
            acceptance_report.public_template_example_ratio,
            readiness.public_template_example_ratio
        );
        assert_eq!(
            acceptance_report.public_task_sheet_ratio,
            readiness.public_task_sheet_ratio
        );
        assert_eq!(
            acceptance_report.public_acceptance_case_pass_ratio,
            readiness.public_acceptance_case_pass_ratio
        );
        assert_eq!(
            acceptance_report.max_public_validation_ratio,
            readiness.max_public_validation_ratio
        );
        assert_eq!(
            acceptance_report.max_public_validation_ratio,
            HALA_DENSE_LINALG_MAX_PUBLIC_VALIDATION_RATIO
        );
        assert_eq!(
            acceptance_report.max_public_peak_workspace_bytes,
            readiness.max_public_peak_workspace_bytes
        );
        assert_eq!(
            acceptance_report.max_public_recommended_workspace_bytes,
            readiness.max_public_recommended_workspace_bytes
        );
        assert_eq!(
            acceptance_report.asset_path,
            HALA_DENSE_LINALG_ACCEPTANCE_REPORT_ASSET
        );
        assert!(acceptance_report
            .gate_evaluations
            .iter()
            .all(|item| item.passed));
        assert_eq!(
            acceptance_report.gate_evaluations[6].metric_id,
            "max_public_validation_ratio"
        );
        assert_eq!(
            acceptance_report.gate_evaluations[6].measured_value,
            readiness.max_public_validation_ratio
        );
        assert!(hala_dense_linalg_acceptance_report_json()
            .contains("\"max_public_validation_ratio\": 3.0382669335548126e-07"));
        assert!(hala_dense_linalg_foundation_readiness_json()
            .contains("\"max_public_validation_ratio\": 3.0382669335548126e-07"));
        assert_eq!(
            hala_dense_linalg_acceptance_case_result("dense_loading_lstsq_tall_bundle")
                .unwrap()
                .operation,
            "lstsq"
        );
        assert_eq!(
            hala_dense_linalg_acceptance_case_result("dense_loading_lstsq_tall_bundle")
                .unwrap()
                .reference_profile,
            "matlab_linear_algebra_workflow_reference"
        );
        let acceptance_cases = hala_dense_linalg_acceptance_cases();
        assert_eq!(acceptance_cases.len(), 8);
        assert_eq!(
            hala_dense_linalg_acceptance_case("dense_loading_lstsq_tall_bundle")
                .unwrap()
                .matrix_input_kind,
            "sparse_csr_materialized"
        );
        assert_eq!(
            hala_dense_linalg_acceptance_case("dense_loading_lstsq_tall_bundle")
                .unwrap()
                .rhs
                .unwrap(),
            &[1.0, 3.0, 5.0, 7.0]
        );
        assert_eq!(
            dense_linalg_acceptance_case("dense_research_ldl_indefinite_3")
                .unwrap()
                .thresholds
                .len(),
            3
        );
        assert_eq!(
            dense_linalg_acceptance_case("dense_research_eigh_symmetric_3")
                .unwrap()
                .reference_profile,
            Some("eigen_blas_lapack_capability_threshold")
        );
        assert!(hala_dense_linalg_acceptance_case("  ").is_none());
        assert!(dense_linalg_acceptance_case("missing.case").is_none());
        assert_eq!(
            hala_dense_linalg_acceptance_case_result("dense_research_qr_hilbert_4")
                .unwrap()
                .regression_asset_path,
            "sparse_tensor_regression_example_package/dense_linalg_sample_pack/dense_research_qr_hilbert_4"
        );
        assert!(contracts
            .public_capabilities
            .contains(&"dense_linalg_workflow_bundle"));
        assert!(contracts
            .public_capabilities
            .contains(&"dense_linalg_modeling_workflow_bundle"));
        assert!(contracts
            .public_capabilities
            .contains(&"dense_linalg_loading_workflow_bundle"));
        assert!(contracts
            .public_capabilities
            .contains(&"dense_linalg_strategy_workflow_bundle"));
        assert!(contracts
            .public_capabilities
            .contains(&"dense_linalg_acceptance_report"));
        assert!(contracts
            .public_capabilities
            .contains(&"dense_linalg_foundation_readiness"));
        assert!(contracts.public_capabilities.contains(&"ldl"));
        assert!(contracts.public_capabilities.contains(&"eigh"));
        assert!(workspace
            .regression_sample_ids
            .contains(&"dense_research_ldl_indefinite_3"));
        assert!(workspace
            .regression_sample_ids
            .contains(&"dense_research_eigh_symmetric_3"));
        assert_eq!(dense_linalg_acceptance_case_ids().len(), 8);
        assert!(dense_linalg_acceptance_case_ids().contains(&"dense_research_ldl_indefinite_3"));
        assert!(dense_linalg_acceptance_case_ids().contains(&"dense_research_eigh_symmetric_3"));
        assert_eq!(dense_linalg_stage_deliverable_ids().len(), 8);
        assert!(dense_linalg_stage_deliverable_ids().contains(&"workflow_bundle_package"));
        assert!(dense_linalg_stage_deliverable_ids().contains(&"foundation_readiness_bundle"));
        assert!(readiness.promotion_ready);
        assert_eq!(
            readiness.current_stage,
            HalaDenseLinalgStage::FoundationFreeze
        );
        assert_eq!(
            readiness.promotion_target,
            HalaDenseLinalgStage::FirstUsableCapability
        );
        assert_eq!(readiness.blocking_items.len(), 0);
        assert_eq!(
            readiness.asset_path,
            "foundation_readiness/dense_linalg_foundation_readiness"
        );
        assert!(hala_dense_linalg_foundation_json().contains("\"integration_targets\""));
        assert!(hala_dense_linalg_foundation_json().contains("\"external_bridge_policy\""));
        assert!(hala_dense_linalg_foundation_json().contains("\"workspace_entry_routes\""));
        assert!(hala_dense_linalg_task_sheet_jsonl().contains("\"task_id\""));
        assert!(hala_dense_linalg_acceptance_report_json().contains("\"report_id\""));
        assert!(hala_dense_linalg_acceptance_report_json().contains("\"gate_evaluations\""));
        assert!(hala_dense_linalg_foundation_readiness_json().contains("\"promotion_ready\""));
        assert!(hala_dense_linalg_workspace_entry_json().contains("\"workspace_routes\""));
        assert!(hala_dense_linalg_workspace_entry_json().contains("\"foundation_packet\""));
        assert!(hala_dense_linalg_workspace_entry_json().contains("\"acceptance_gate_ids\""));
        assert!(assets.contains_key("foundation_packet"));
        assert!(assets.contains_key("task_sheet"));
        assert!(assets.contains_key("acceptance_report"));
        assert!(assets.contains_key("foundation_readiness"));
        assert!(assets.contains_key("workspace_entry"));
    }

    #[test]
    fn test_dense_linalg_regression_sample_projection_helpers() {
        let workspace = hala_dense_linalg_workspace_entry();
        let sample_id = workspace.regression_sample_ids[0];
        let sample = hala_dense_linalg_regression_sample(sample_id).unwrap();

        let formal_object_records =
            hala_dense_linalg_regression_sample_formal_object_records(sample_id);
        assert_eq!(
            formal_object_records
                .iter()
                .map(|item| item.artifact_kind)
                .collect::<Vec<_>>(),
            vec![
                "matrix_property_archive",
                "layout_descriptor",
                "workspace_budget_table",
                "result_validation_report",
            ]
        );
        let matrix_archive_record = hala_dense_linalg_regression_sample_formal_object_record(
            sample_id,
            "matrix_property_archive",
        )
        .unwrap();
        assert_eq!(matrix_archive_record, formal_object_records[0]);
        assert_eq!(
            dense_linalg_regression_sample_formal_object_records(sample_id),
            formal_object_records
        );
        assert_eq!(
            dense_linalg_regression_sample_formal_object_record(
                sample_id,
                "matrix_property_archive"
            ),
            Some(matrix_archive_record)
        );
        assert!(hala_dense_linalg_regression_sample_formal_object_record(
            "missing.sample",
            "matrix_property_archive"
        )
        .is_none());
        assert!(hala_dense_linalg_regression_sample_formal_object_record(
            sample_id,
            "missing.object"
        )
        .is_none());
        assert!(
            hala_dense_linalg_regression_sample_formal_object_records("missing.sample").is_empty()
        );

        let package_records = hala_dense_linalg_regression_sample_package_record_map(sample_id);
        let result_record = hala_dense_linalg_regression_sample_package_record(
            sample_id,
            HALA_DENSE_LINALG_RESULT_OBJECT_PACKAGE_KIND,
        )
        .unwrap();
        let cache_record = hala_dense_linalg_regression_sample_package_record(
            sample_id,
            HALA_DENSE_LINALG_WORKSPACE_CACHE_PACKAGE_KIND,
        )
        .unwrap();
        let sample_record = hala_dense_linalg_regression_sample_package_record(
            sample_id,
            HALA_DENSE_LINALG_REGRESSION_SAMPLE_PACKAGE_KIND,
        )
        .unwrap();
        assert_eq!(
            package_records.len(),
            HALA_DENSE_LINALG_SUPPORTED_PACKAGE_KINDS.len()
        );
        assert_eq!(
            package_records
                .get(HALA_DENSE_LINALG_RESULT_OBJECT_PACKAGE_KIND)
                .copied(),
            Some(result_record)
        );
        assert_eq!(
            package_records
                .get(HALA_DENSE_LINALG_WORKSPACE_CACHE_PACKAGE_KIND)
                .copied(),
            Some(cache_record)
        );
        assert_eq!(
            package_records
                .get(HALA_DENSE_LINALG_REGRESSION_SAMPLE_PACKAGE_KIND)
                .copied(),
            Some(sample_record)
        );
        assert_eq!(
            result_record.artifact_kind,
            HALA_DENSE_LINALG_RESULT_OBJECT_RECORD_KIND
        );
        assert_eq!(
            cache_record.artifact_kind,
            HALA_DENSE_LINALG_WORKSPACE_CACHE_RECORD_KIND
        );
        assert_eq!(
            sample_record.artifact_kind,
            HALA_DENSE_LINALG_REGRESSION_SAMPLE_RECORD_KIND
        );
        assert_eq!(result_record.asset_path, sample.result_asset_path);
        assert_eq!(cache_record.asset_path, sample.cache_asset_path);
        assert_eq!(sample_record.asset_path, sample.regression_asset_path);
        assert_eq!(
            dense_linalg_regression_sample_package_record_map(sample_id),
            package_records
        );
        assert_eq!(
            dense_linalg_regression_sample_package_record(
                sample_id,
                HALA_DENSE_LINALG_RESULT_OBJECT_PACKAGE_KIND
            ),
            Some(result_record)
        );
        assert!(hala_dense_linalg_regression_sample_package_record(
            "missing.sample",
            HALA_DENSE_LINALG_RESULT_OBJECT_PACKAGE_KIND
        )
        .is_none());
        assert!(
            hala_dense_linalg_regression_sample_package_record(sample_id, "missing.package")
                .is_none()
        );
        assert!(
            hala_dense_linalg_regression_sample_package_record_map("missing.sample").is_empty()
        );
    }

    #[test]
    fn test_dense_linalg_workspace_projection_helpers() {
        let workspace = hala_dense_linalg_workspace_entry();
        let sample_id = workspace.regression_sample_ids[0];
        let sample = hala_dense_linalg_regression_sample(sample_id).unwrap();

        let entry_formal_records =
            hala_dense_linalg_workspace_entry_formal_object_records(sample_id);
        let entry_formal_record_map =
            hala_dense_linalg_workspace_entry_formal_object_record_map(sample_id);
        assert_eq!(
            entry_formal_records
                .iter()
                .map(|item| item.object_id)
                .collect::<Vec<_>>(),
            workspace.formal_object_ids.to_vec()
        );
        assert_eq!(
            entry_formal_record_map.len(),
            workspace.formal_object_ids.len()
        );
        let layout_record =
            hala_dense_linalg_workspace_entry_formal_object_record(sample_id, "layout_descriptor")
                .unwrap();
        assert_eq!(layout_record, entry_formal_records[1]);
        assert_eq!(
            entry_formal_record_map.get("layout_descriptor").copied(),
            Some(layout_record)
        );
        assert_eq!(
            dense_linalg_workspace_entry_formal_object_records(sample_id),
            entry_formal_records
        );
        assert_eq!(
            dense_linalg_workspace_entry_formal_object_record_map(sample_id),
            entry_formal_record_map
        );
        assert_eq!(
            dense_linalg_workspace_entry_formal_object_record(sample_id, "layout_descriptor"),
            Some(layout_record)
        );
        assert!(hala_dense_linalg_workspace_entry_formal_object_record(
            "missing.sample",
            "layout_descriptor"
        )
        .is_none());
        assert!(hala_dense_linalg_workspace_entry_formal_object_record(
            sample_id,
            "missing.object"
        )
        .is_none());
        assert!(
            hala_dense_linalg_workspace_entry_formal_object_records("missing.sample").is_empty()
        );
        assert!(
            hala_dense_linalg_workspace_entry_formal_object_record_map("missing.sample").is_empty()
        );

        let entry_package_records = hala_dense_linalg_workspace_entry_package_record_map(sample_id);
        let ordered_package_records = hala_dense_linalg_workspace_entry_package_records(sample_id);
        let result_record = hala_dense_linalg_workspace_entry_package_record(
            sample_id,
            HALA_DENSE_LINALG_RESULT_OBJECT_PACKAGE_KIND,
        )
        .unwrap();
        assert_eq!(
            entry_package_records.len(),
            workspace.supported_package_kinds.len()
        );
        assert_eq!(
            entry_package_records
                .get(HALA_DENSE_LINALG_RESULT_OBJECT_PACKAGE_KIND)
                .copied(),
            Some(result_record)
        );
        assert_eq!(result_record.asset_path, sample.result_asset_path);
        assert_eq!(
            dense_linalg_workspace_entry_package_record_map(sample_id),
            entry_package_records
        );
        assert_eq!(
            ordered_package_records
                .iter()
                .map(|item| item.package_id)
                .collect::<Vec<_>>(),
            workspace.supported_package_kinds.to_vec()
        );
        assert_eq!(
            dense_linalg_workspace_entry_package_records(sample_id),
            ordered_package_records
        );
        assert_eq!(
            dense_linalg_workspace_entry_package_record(
                sample_id,
                HALA_DENSE_LINALG_RESULT_OBJECT_PACKAGE_KIND
            ),
            Some(result_record)
        );
        assert_eq!(
            ordered_package_records[0].asset_path,
            sample.result_asset_path
        );
        assert_eq!(
            ordered_package_records[1].asset_path,
            sample.cache_asset_path
        );
        assert_eq!(
            ordered_package_records[2].asset_path,
            sample.regression_asset_path
        );
        assert!(hala_dense_linalg_workspace_entry_package_record(
            "missing.sample",
            HALA_DENSE_LINALG_RESULT_OBJECT_PACKAGE_KIND
        )
        .is_none());
        assert!(
            hala_dense_linalg_workspace_entry_package_record(sample_id, "missing.package")
                .is_none()
        );
        assert!(hala_dense_linalg_workspace_entry_package_record_map("missing.sample").is_empty());
        assert!(hala_dense_linalg_workspace_entry_package_records("missing.sample").is_empty());

        let route_payload_map = hala_dense_linalg_workspace_route_payload_map_for_sample(sample_id);
        assert_eq!(route_payload_map.len(), workspace.workspace_routes.len());
        let result_route_id = workspace.workspace_routes[0].route_id;
        let result_route_target = workspace.workspace_routes[0].target;
        let result_package_id = workspace.workspace_routes[0].package_id;
        let result_payload =
            hala_dense_linalg_workspace_route_payload_for_sample(sample_id, result_route_id)
                .unwrap();
        assert_eq!(
            route_payload_map.get(result_route_id).copied(),
            Some(result_payload)
        );
        assert_eq!(result_payload.record.asset_path, sample.result_asset_path);
        assert_eq!(
            dense_linalg_workspace_route_payload_map_for_sample(sample_id),
            route_payload_map
        );
        assert_eq!(
            dense_linalg_workspace_route_payload_for_sample(sample_id, result_route_id),
            Some(result_payload)
        );
        assert_eq!(
            hala_dense_linalg_workspace_route_payload_for_target(sample_id, result_route_target),
            Some(result_payload)
        );
        assert_eq!(
            hala_dense_linalg_workspace_route_payload_for_package(sample_id, result_package_id),
            Some(result_payload)
        );
        assert_eq!(
            dense_linalg_workspace_route_payload_for_target(sample_id, result_route_target),
            Some(result_payload)
        );
        assert_eq!(
            dense_linalg_workspace_route_payload_for_package(sample_id, result_package_id),
            Some(result_payload)
        );
        assert_eq!(
            hala_dense_linalg_workspace_route_payload_for_target(
                sample_id,
                "  unified_desktop_shell_workspace  "
            ),
            Some(result_payload)
        );
        assert_eq!(
            hala_dense_linalg_workspace_route_payload_for_package(
                sample_id,
                "  linear_algebra_result_object_package/result_object_pack  "
            ),
            Some(result_payload)
        );
        assert!(hala_dense_linalg_workspace_route_payload_for_sample(
            "missing.sample",
            result_route_id
        )
        .is_none());
        assert!(
            hala_dense_linalg_workspace_route_payload_for_sample(sample_id, "missing.route")
                .is_none()
        );
        assert!(
            hala_dense_linalg_workspace_route_payload_for_target(sample_id, "missing.target")
                .is_none()
        );
        assert!(
            hala_dense_linalg_workspace_route_payload_for_target("missing.sample", result_route_target)
                .is_none()
        );
        assert!(
            hala_dense_linalg_workspace_route_payload_for_package(sample_id, "missing.package")
                .is_none()
        );
        assert!(
            hala_dense_linalg_workspace_route_payload_for_package("missing.sample", result_package_id)
                .is_none()
        );
        assert!(
            hala_dense_linalg_workspace_route_payload_map_for_sample("missing.sample").is_empty()
        );

        let route_payloads = hala_dense_linalg_workspace_route_payloads_for_sample(sample_id);
        assert_eq!(
            route_payloads
                .iter()
                .map(|item| item.route_id)
                .collect::<Vec<_>>(),
            workspace
                .workspace_routes
                .iter()
                .map(|item| item.route_id)
                .collect::<Vec<_>>()
        );
        assert_eq!(
            route_payloads[0].record.asset_path,
            sample.result_asset_path
        );
        assert_eq!(route_payloads[1].record.asset_path, sample.cache_asset_path);
        assert_eq!(
            route_payloads[2].record.asset_path,
            sample.regression_asset_path
        );
        assert_eq!(
            dense_linalg_workspace_route_payloads_for_sample(sample_id),
            route_payloads
        );
        assert!(hala_dense_linalg_workspace_route_payloads_for_sample("missing.sample").is_empty());
        assert!(hala_dense_linalg_workspace_route("   ").is_none());
        assert!(hala_dense_linalg_workspace_route_for_target("   ").is_none());
        assert!(hala_dense_linalg_workspace_route_for_package("   ").is_none());
    }

    #[test]
    fn test_dense_linalg_hala_id_wrappers() {
        assert_eq!(
            hala_dense_linalg_public_capabilities(),
            hala_dense_linalg_public_capability_ids()
        );
        assert_eq!(
            hala_dense_linalg_internal_validation_capabilities(),
            hala_dense_linalg_internal_validation_capability_ids()
        );
        assert_eq!(
            hala_dense_linalg_formal_object_ids(),
            dense_linalg_formal_object_ids()
        );
        assert_eq!(
            hala_dense_linalg_workflow_ids(),
            dense_linalg_workflow_ids()
        );
        assert_eq!(
            hala_dense_linalg_capability_contract_ids(),
            dense_linalg_capability_contract_ids()
        );
        let modeling_lane = "matrix_tensor_object_modeling";
        let modeling_contracts =
            hala_dense_linalg_capability_contracts_for_workflow_lane(modeling_lane);
        assert_eq!(
            dense_linalg_capability_contracts_for_workflow_lane(modeling_lane),
            modeling_contracts
        );
        assert!(modeling_contracts
            .iter()
            .all(|item| item.workflow_lanes.contains(&modeling_lane)));
        assert!(modeling_contracts
            .iter()
            .any(|item| item.capability_id == "matrix_property_archive"));
        assert!(hala_dense_linalg_capability_contracts_for_workflow_lane("   ").is_empty());

        let runtime_dependency = "runtime.error_model";
        let runtime_dependency_contracts =
            hala_dense_linalg_capability_contracts_for_shared_foundation_dependency(
                runtime_dependency,
            );
        assert_eq!(
            dense_linalg_capability_contracts_for_shared_foundation_dependency(runtime_dependency),
            runtime_dependency_contracts
        );
        assert!(runtime_dependency_contracts.iter().all(|item| {
            item.shared_foundation_dependencies
                .contains(&runtime_dependency)
        }));
        assert!(runtime_dependency_contracts
            .iter()
            .any(|item| item.capability_id == "dense_linalg_workspace_entry"));
        assert!(
            hala_dense_linalg_capability_contracts_for_shared_foundation_dependency(
                "missing.dependency"
            )
            .is_empty()
        );

        let whole_machine_entry_contracts =
            hala_dense_linalg_whole_machine_entry_capability_contracts();
        assert_eq!(
            dense_linalg_whole_machine_entry_capability_contracts(),
            whole_machine_entry_contracts
        );
        assert!(whole_machine_entry_contracts
            .iter()
            .all(|item| item.whole_machine_entry_required));
        assert!(whole_machine_entry_contracts
            .iter()
            .any(|item| item.capability_id == "dense_linalg_workspace_entry"));
        assert_eq!(
            hala_dense_linalg_template_asset_ids(),
            dense_linalg_template_asset_ids()
        );
        assert_eq!(
            hala_dense_linalg_acceptance_case_ids(),
            dense_linalg_acceptance_case_ids()
        );
        assert_eq!(
            hala_dense_linalg_regression_sample_ids(),
            dense_linalg_regression_sample_ids()
        );
        assert_eq!(
            hala_dense_linalg_shared_writeback_item_ids(),
            dense_linalg_shared_writeback_item_ids()
        );
        assert_eq!(hala_dense_linalg_task_ids(), dense_linalg_task_ids());
        assert_eq!(
            hala_dense_linalg_external_bridge_plans(),
            hala_dense_linalg_external_bridges()
        );
        assert_eq!(
            hala_dense_linalg_external_bridge_policies(),
            &HALA_DENSE_LINALG_EXTERNAL_BRIDGE_POLICY
        );
        assert_eq!(
            dense_linalg_external_bridge_plans(),
            dense_linalg_external_bridges()
        );
        assert_eq!(
            dense_linalg_external_bridge_policies(),
            hala_dense_linalg_external_bridge_policies()
        );
        assert_eq!(
            hala_dense_linalg_external_bridge_plan("matlab_linear_algebra_workflow_reference"),
            hala_dense_linalg_external_bridge("matlab_linear_algebra_workflow_reference")
        );
        assert_eq!(
            dense_linalg_external_bridge_plan("numpy_runtime_fallback_bridge"),
            dense_linalg_external_bridge("numpy_runtime_fallback_bridge")
        );
        assert_eq!(
            hala_dense_linalg_external_bridge_policy("numpy")
                .unwrap()
                .policy,
            "temporary_runtime_fallback_and_validation_only"
        );
        assert_eq!(
            dense_linalg_external_bridge_policy("blas"),
            hala_dense_linalg_external_bridge_policy("blas")
        );
        let public_regression_samples = hala_dense_linalg_public_regression_samples();
        assert_eq!(
            public_regression_samples.len(),
            HALA_DENSE_LINALG_REGRESSION_SAMPLE_IDS.len()
        );
        assert!(public_regression_samples
            .iter()
            .all(|item| item.public_sample));
        assert_eq!(
            public_regression_samples
                .iter()
                .map(|item| item.sample_id)
                .collect::<Vec<_>>(),
            hala_dense_linalg_regression_sample_ids()
        );
        assert_eq!(
            dense_linalg_public_regression_samples(),
            public_regression_samples
        );
    }
}
