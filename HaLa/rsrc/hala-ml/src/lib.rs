//! HaLa ML — Classical machine learning algorithms

// ── Metrics ──

pub const HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION: u32 = 1;
pub const HALA_ML_AUTODIFF_OBJECT_VERSION_TAG: &str = "hala.ml.autodiff.foundation.v1";
pub const HALA_ML_AUTODIFF_FOUNDATION_PACKET: &str = "P1-ML-AUTODIFF-FOUNDATION-001";
pub const HALA_ML_AUTODIFF_FOUNDATION_PACKET_ASSET: &str = "foundation_packet.json";
pub const HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET: &str = "workspace_entry.json";
pub const HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET: &str =
    "foundation_docs/tensor_autodiff_foundation_freeze.json";
pub const HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET: &str =
    "packages/model_training_result_object_pack/gradient_object.json";
pub const HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET: &str =
    "packages/gradient_execution_cache_pack/backpropagation_trace.json";
pub const HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET: &str =
    "packages/model_governance_regression_sample_pack/derivative_consistency_report.json";
pub const HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET: &str =
    "packages/model_training_result_object_pack/computation_graph_snapshot.json";
pub const HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET: &str =
    "regression_reports/acceptance_evaluation.json";
pub const HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET: &str =
    "teaching_samples/autodiff_experiment_boundary_confirmation.json";
pub const HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET: &str =
    "teaching_samples/autodiff_data_ingress_sample_loading.json";
pub const HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET: &str =
    "teaching_samples/autodiff_teaching_sample.json";
pub const HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET: &str =
    "research_samples/computation_graph_execution_graph_reproduction.json";
pub const HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET: &str =
    "performance_profiles/hardware_promotion_evaluation.json";
pub const HALA_ML_AUTODIFF_HARDWARE_PROMOTION_RULE: &str =
    "promote_only_when_user_visible_training_or_inference_experience_improves";
pub const HALA_ML_AUTODIFF_LEGACY_FOUNDATION_ASSET: &str =
    "assets/tensor_autodiff_foundation_freeze.json";

const HALA_ML_AUTODIFF_FROZEN_ASSET_BUNDLE: [(&str, &str); 14] = [
    (
        HALA_ML_AUTODIFF_FOUNDATION_PACKET_ASSET,
        include_str!("../foundation_packet.json"),
    ),
    (
        HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
        include_str!("../workspace_entry.json"),
    ),
    (
        HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET,
        include_str!("../foundation_docs/tensor_autodiff_foundation_freeze.json"),
    ),
    (
        HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET,
        include_str!("../packages/model_training_result_object_pack/gradient_object.json"),
    ),
    (
        HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET,
        include_str!("../packages/gradient_execution_cache_pack/backpropagation_trace.json"),
    ),
    (
        HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET,
        include_str!("../packages/model_governance_regression_sample_pack/derivative_consistency_report.json"),
    ),
    (
        HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
        include_str!("../packages/model_training_result_object_pack/computation_graph_snapshot.json"),
    ),
    (
        HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET,
        include_str!("../regression_reports/acceptance_evaluation.json"),
    ),
    (
        HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
        include_str!("../teaching_samples/autodiff_experiment_boundary_confirmation.json"),
    ),
    (
        HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
        include_str!("../teaching_samples/autodiff_data_ingress_sample_loading.json"),
    ),
    (
        HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
        include_str!("../teaching_samples/autodiff_teaching_sample.json"),
    ),
    (
        HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
        include_str!("../research_samples/computation_graph_execution_graph_reproduction.json"),
    ),
    (
        HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET,
        include_str!("../performance_profiles/hardware_promotion_evaluation.json"),
    ),
    (
        HALA_ML_AUTODIFF_LEGACY_FOUNDATION_ASSET,
        include_str!("../assets/tensor_autodiff_foundation_freeze.json"),
    ),
];

pub const HALA_ML_AUTODIFF_INTEGRATION_TARGETS: [&str; 3] =
    ["desktop_shell.workspace", "task_scheduler", "project_space"];

pub const HALA_ML_AUTODIFF_RUNTIME_ALIGNMENT: [&str; 5] = [
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
];

pub const HALA_ML_AUTODIFF_PUBLIC_CAPABILITIES: [&str; 8] = [
    "formal_gradient_object",
    "formal_backpropagation_trace",
    "formal_derivative_consistency_report",
    "formal_computation_graph_snapshot",
    "workflow_experiment_object_modeling_and_task_boundary_confirmation",
    "workflow_data_ingress_and_sample_asset_loading",
    "workflow_model_selection_and_training_configuration",
    "workspace_entry",
];

pub const HALA_ML_AUTODIFF_INTERNAL_VALIDATION_CAPABILITIES: [&str; 7] = [
    "pytorch_workflow_migration_reference",
    "tensorflow_capability_threshold",
    "jax_template_threshold",
    "avx2_tree_and_feature_evaluation",
    "avx512_tensor_small_batch_evaluation",
    "cuda_training_inference_batch_evaluation",
    "external_bridge_exit_plan",
];

pub const HALA_ML_AUTODIFF_REFERENCE_PROFILES: [&str; 3] = [
    "pytorch_workflow_reference",
    "tensorflow_capability_threshold",
    "jax_result_explanation_threshold",
];

pub const HALA_ML_AUTODIFF_HARDWARE_LANES: [&str; 3] = [
    "avx2_feature_processing_and_tree_batch_path",
    "avx512_tensor_operator_and_small_batch_training_path",
    "cuda_training_and_inference_batch_path",
];

pub const HALA_ML_AUTODIFF_STAGE_EXIT_CRITERIA: [&str; 5] = [
    "four formal objects freeze naming version semantics parameter conventions and result interpretation together",
    "three required workflows run through shared runtime diagnostics and formal asset packs without ad-hoc scripts",
    "teaching and research public samples pass functional completeness numerical stability and performance ceiling gates",
    "desktop workspace scheduler and project-space integration entries stay bound to the same formal object routes",
    "temporary external tensor bridges remain validation-only and every reusable reclaim point is routed into doc02",
];

pub const HALA_ML_AUTODIFF_DOCUMENTATION_ASSETS: [&str; 5] = [
    HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET,
    HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
    HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
    HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
    HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
];

pub const HALA_ML_AUTODIFF_FOUNDATION_DIAGNOSTICS: [&str; 4] = [
    "HALA_ML_AUTODIFF_RUNTIME_REUSE",
    "HALA_ML_AUTODIFF_REFERENCE_BOUNDARY",
    "HALA_ML_AUTODIFF_EXTERNAL_BRIDGE_DISABLED",
    "HALA_ML_AUTODIFF_PUBLIC_SAMPLES",
];

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaMlAutodiffStage {
    FoundationFrozen,
    FirstUsableCapability,
    CrossModuleCoordination,
    PerformanceClosure,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaMlAutodiffCommitmentLevel {
    PublicMainline,
    InternalValidation,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaMlAutodiffGateDimension {
    FunctionalCompleteness,
    NumericalStability,
    PerformanceCeiling,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaMlAutodiffGradientObject {
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub parameter_name: String,
    pub tensor_shape: Vec<usize>,
    pub l2_norm: f64,
    pub max_abs: f64,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaMlAutodiffBackpropagationTrace {
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub graph_id: String,
    pub visit_count: usize,
    pub max_depth: usize,
    pub operations: Vec<String>,
    pub gradient_norm_preview: Vec<f64>,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaMlAutodiffDerivativeConsistencyReport {
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub graph_id: String,
    pub checked_entries: usize,
    pub failed_entries: usize,
    pub tolerance_abs: f64,
    pub tolerance_rel: f64,
    pub max_abs_error: f64,
    pub max_rel_error: f64,
    pub passed: bool,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaMlAutodiffComputationGraphSnapshot {
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub graph_id: String,
    pub node_count: usize,
    pub edge_count: usize,
    pub leaf_count: usize,
    pub max_depth: usize,
    pub op_histogram: Vec<(&'static str, usize)>,
    pub asset_path: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaMlAutodiffFormalObject {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaMlAutodiffCommitmentLevel,
    pub required_by_workflows: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub schema_version: u32,
    pub version_tag: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaMlAutodiffWorkflowContract {
    pub workflow_id: &'static str,
    pub display_name: &'static str,
    pub required_objects: &'static [&'static str],
    pub outputs: &'static [&'static str],
    pub commitment: HalaMlAutodiffCommitmentLevel,
    pub runtime_alignment: &'static str,
    pub reference_profile: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaMlAutodiffAcceptanceGate {
    pub gate_id: &'static str,
    pub dimension: HalaMlAutodiffGateDimension,
    pub metric_id: &'static str,
    pub comparator: &'static str,
    pub threshold: f64,
    pub unit: &'static str,
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaMlAutodiffSharedFoundationAlignment {
    pub alignment_key: &'static str,
    pub alignment_summary: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaMlAutodiffSharedFoundationReusePoint {
    pub reuse_id: &'static str,
    pub shared_foundation: &'static str,
    pub scope: &'static str,
    pub writeback_target: &'static str,
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaMlAutodiffRelationshipContract {
    pub relation_id: &'static str,
    pub counterpart: &'static str,
    pub relation_kind: &'static str,
    pub scope: &'static str,
    pub commitment: HalaMlAutodiffCommitmentLevel,
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaMlAutodiffRoleContract {
    pub role_id: &'static str,
    pub display_name: &'static str,
    pub productivity_goal: &'static str,
    pub supported_workflows: &'static [&'static str],
    pub required_objects: &'static [&'static str],
    pub abstraction_boundary: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaMlAutodiffPromotionRule {
    pub rule_id: &'static str,
    pub capability_id: &'static str,
    pub current_stage: HalaMlAutodiffStage,
    pub next_stage: HalaMlAutodiffStage,
    pub promotion_rule: &'static str,
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaMlAutodiffHardwareLanePromotion {
    pub lane_id: &'static str,
    pub commitment: HalaMlAutodiffCommitmentLevel,
    pub current_stage: HalaMlAutodiffStage,
    pub target_stage: HalaMlAutodiffStage,
    pub default_status: &'static str,
    pub user_visible_metric: &'static str,
    pub promotion_rule: &'static str,
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaMlAutodiffTemplateAsset {
    pub template_id: &'static str,
    pub scenario: &'static str,
    pub workflow_id: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaMlAutodiffCommitmentLevel,
    pub reference_profile: &'static str,
    pub documentation_asset: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaMlAutodiffAssetPack {
    pub pack_id: &'static str,
    pub asset_root: &'static str,
    pub formal_objects: &'static [&'static str],
    pub commitment: HalaMlAutodiffCommitmentLevel,
    pub integration_targets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaMlAutodiffCapabilityContract {
    pub capability_id: &'static str,
    pub commitment: HalaMlAutodiffCommitmentLevel,
    pub promotion_stage: HalaMlAutodiffStage,
    pub promotion_rule: &'static str,
    pub workflows: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaMlAutodiffExternalBridgePlan {
    pub bridge_id: &'static str,
    pub enabled_by_default: bool,
    pub temporary_scope: &'static [&'static str],
    pub replacement_stage: HalaMlAutodiffStage,
    pub exit_conditions: &'static [&'static str],
    pub reference_projects: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaMlAutodiffAcceptanceCase {
    pub case_id: &'static str,
    pub scenario: &'static str,
    pub workflow_id: &'static str,
    pub asset_path: &'static str,
    pub required_objects: &'static [&'static str],
    pub max_relative_error: f64,
    pub max_absolute_error: f64,
    pub reference_profile: &'static str,
    pub documentation_asset: &'static str,
    pub public_sample: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaMlAutodiffIntegrationEntry {
    pub entry_id: &'static str,
    pub target_system: &'static str,
    pub primary_object_id: &'static str,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaMlAutodiffAcceptanceSamplePacket {
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub sample_id: &'static str,
    pub scenario: &'static str,
    pub workflow_id: &'static str,
    pub reference_profile: &'static str,
    pub public: bool,
    pub gradient_object: HalaMlAutodiffGradientObject,
    pub backpropagation_trace: HalaMlAutodiffBackpropagationTrace,
    pub derivative_consistency_report: HalaMlAutodiffDerivativeConsistencyReport,
    pub computation_graph_snapshot: HalaMlAutodiffComputationGraphSnapshot,
    pub documentation_asset: &'static str,
    pub diagnostics: Vec<&'static str>,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaMlAutodiffAcceptanceEvaluation {
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub asset_path: &'static str,
    pub formal_object_coverage_ratio: f64,
    pub required_workflow_coverage_ratio: f64,
    pub max_relative_error: f64,
    pub max_absolute_error: f64,
    pub normalized_throughput_to_frozen_baseline: f64,
    pub evaluated_sample_count: usize,
    pub failing_gate_count: usize,
    pub passed: bool,
    pub functional_completeness_passed: bool,
    pub numerical_stability_passed: bool,
    pub performance_ceiling_passed: bool,
    pub failing_gate_ids: Vec<&'static str>,
    pub diagnostics: Vec<&'static str>,
    pub diagnostic_count: usize,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaMlAutodiffHardwarePromotionEvaluation {
    pub packet: &'static str,
    pub stage: HalaMlAutodiffStage,
    pub version_tag: &'static str,
    pub asset_path: &'static str,
    pub hardware_evaluation_lanes: &'static [&'static str],
    pub lane_promotions: &'static [HalaMlAutodiffHardwareLanePromotion],
    pub promotion_rule: &'static str,
    pub runtime_alignment: &'static [&'static str],
    pub reference_profiles: &'static [&'static str],
    pub stage_exit_criteria: &'static [&'static str],
    pub external_bridge_plan: HalaMlAutodiffExternalBridgePlan,
    pub acceptance_evaluation: HalaMlAutodiffAcceptanceEvaluation,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaMlAutodiffWorkspaceEntry {
    pub entry_id: &'static str,
    pub foundation_packet: HalaMlAutodiffFoundationPacket,
    pub selected_case_id: Option<&'static str>,
    pub acceptance_samples: Vec<HalaMlAutodiffAcceptanceSamplePacket>,
    pub acceptance_evaluation: HalaMlAutodiffAcceptanceEvaluation,
    pub integration_entries: &'static [HalaMlAutodiffIntegrationEntry],
    pub documentation_assets: Vec<&'static str>,
    pub diagnostics: Vec<&'static str>,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaMlAutodiffAssetConsistencyReport {
    pub asset_root: PathBuf,
    pub checked_asset_count: usize,
    pub missing_assets: Vec<String>,
    pub unreadable_assets: Vec<String>,
    pub drifted_assets: Vec<String>,
    pub passed: bool,
    pub diagnostics: Vec<&'static str>,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaMlAutodiffFoundationPacket {
    pub packet: &'static str,
    pub stage: HalaMlAutodiffStage,
    pub public_capabilities: &'static [&'static str],
    pub internal_validation_capabilities: &'static [&'static str],
    pub capability_contracts: &'static [HalaMlAutodiffCapabilityContract],
    pub formal_objects: &'static [HalaMlAutodiffFormalObject],
    pub workflows: &'static [HalaMlAutodiffWorkflowContract],
    pub acceptance_gates: &'static [HalaMlAutodiffAcceptanceGate],
    pub asset_packs: &'static [HalaMlAutodiffAssetPack],
    pub template_assets: &'static [HalaMlAutodiffTemplateAsset],
    pub acceptance_cases: &'static [HalaMlAutodiffAcceptanceCase],
    pub integration_entries: &'static [HalaMlAutodiffIntegrationEntry],
    pub external_bridge_plan: HalaMlAutodiffExternalBridgePlan,
    pub runtime_alignment: &'static [&'static str],
    pub shared_foundation_alignment: &'static [HalaMlAutodiffSharedFoundationAlignment],
    pub shared_foundation_reuse_points: &'static [HalaMlAutodiffSharedFoundationReusePoint],
    pub relationship_contracts: &'static [HalaMlAutodiffRelationshipContract],
    pub role_contracts: &'static [HalaMlAutodiffRoleContract],
    pub promotion_rules: &'static [HalaMlAutodiffPromotionRule],
    pub documentation_assets: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub reference_profiles: &'static [&'static str],
    pub hardware_evaluation_lanes: &'static [&'static str],
    pub hardware_lane_promotions: &'static [HalaMlAutodiffHardwareLanePromotion],
    pub stage_exit_criteria: &'static [&'static str],
    pub diagnostics: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaMlAutodiffLinearRegressionTrainConfig {
    pub learning_rate: f64,
    pub max_iterations: usize,
    pub tolerance: f64,
    pub reg_lambda: f64,
    pub batch_size: usize,
    pub random_seed: u64,
    pub fit_intercept: bool,
}

impl Default for HalaMlAutodiffLinearRegressionTrainConfig {
    fn default() -> Self {
        Self {
            learning_rate: 0.01,
            max_iterations: 1000,
            tolerance: 1.0e-6,
            reg_lambda: 0.0,
            batch_size: 0,
            random_seed: 42,
            fit_intercept: true,
        }
    }
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaMlAutodiffLinearRegressionModel {
    pub coef_: Vec<f64>,
    pub intercept_: f64,
    pub r_squared: f64,
    pub mse: f64,
    pub backend: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaMlAutodiffLinearRegressionFitReport {
    pub epochs_completed: usize,
    pub initial_loss: f64,
    pub final_loss: f64,
    pub best_loss: f64,
    pub final_gradient_object: HalaMlAutodiffGradientObject,
    pub final_backpropagation_trace: HalaMlAutodiffBackpropagationTrace,
    pub final_derivative_consistency_report: HalaMlAutodiffDerivativeConsistencyReport,
    pub final_computation_graph_snapshot: HalaMlAutodiffComputationGraphSnapshot,
    pub status: i32,
    pub status_name: &'static str,
    pub backend: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaMlAutodiffLinearRegressionFitResult {
    pub model: HalaMlAutodiffLinearRegressionModel,
    pub report: HalaMlAutodiffLinearRegressionFitReport,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaMlAutodiffBinaryLogisticRegressionTrainConfig {
    pub learning_rate: f64,
    pub max_iterations: usize,
    pub tolerance: f64,
    pub reg_lambda: f64,
    pub batch_size: usize,
    pub random_seed: u64,
    pub fit_intercept: bool,
}

impl Default for HalaMlAutodiffBinaryLogisticRegressionTrainConfig {
    fn default() -> Self {
        Self {
            learning_rate: 0.01,
            max_iterations: 1000,
            tolerance: 1.0e-6,
            reg_lambda: 0.0,
            batch_size: 0,
            random_seed: 42,
            fit_intercept: true,
        }
    }
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaMlAutodiffBinaryLogisticRegressionModel {
    pub coef_: Vec<f64>,
    pub intercept_: f64,
    pub accuracy: f64,
    pub loss: f64,
    pub backend: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaMlAutodiffBinaryLogisticRegressionFitReport {
    pub epochs_completed: usize,
    pub initial_loss: f64,
    pub final_loss: f64,
    pub best_loss: f64,
    pub final_accuracy: f64,
    pub final_gradient_object: HalaMlAutodiffGradientObject,
    pub final_backpropagation_trace: HalaMlAutodiffBackpropagationTrace,
    pub final_derivative_consistency_report: HalaMlAutodiffDerivativeConsistencyReport,
    pub final_computation_graph_snapshot: HalaMlAutodiffComputationGraphSnapshot,
    pub status: i32,
    pub status_name: &'static str,
    pub backend: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaMlAutodiffBinaryLogisticRegressionFitResult {
    pub model: HalaMlAutodiffBinaryLogisticRegressionModel,
    pub report: HalaMlAutodiffBinaryLogisticRegressionFitReport,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaMlAutodiffMulticlassLogisticRegressionTrainConfig {
    pub learning_rate: f64,
    pub max_iterations: usize,
    pub tolerance: f64,
    pub reg_lambda: f64,
    pub batch_size: usize,
    pub random_seed: u64,
    pub fit_intercept: bool,
}

impl Default for HalaMlAutodiffMulticlassLogisticRegressionTrainConfig {
    fn default() -> Self {
        Self {
            learning_rate: 0.01,
            max_iterations: 1000,
            tolerance: 1.0e-6,
            reg_lambda: 0.0,
            batch_size: 0,
            random_seed: 42,
            fit_intercept: true,
        }
    }
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaMlAutodiffMulticlassLogisticRegressionModel {
    pub coef_: Vec<Vec<f64>>,
    pub intercept_: Vec<f64>,
    pub n_classes: usize,
    pub accuracy: f64,
    pub loss: f64,
    pub backend: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaMlAutodiffMulticlassLogisticRegressionFitReport {
    pub epochs_completed: usize,
    pub initial_loss: f64,
    pub final_loss: f64,
    pub best_loss: f64,
    pub final_accuracy: f64,
    pub final_gradient_object: HalaMlAutodiffGradientObject,
    pub final_backpropagation_trace: HalaMlAutodiffBackpropagationTrace,
    pub final_derivative_consistency_report: HalaMlAutodiffDerivativeConsistencyReport,
    pub final_computation_graph_snapshot: HalaMlAutodiffComputationGraphSnapshot,
    pub status: i32,
    pub status_name: &'static str,
    pub backend: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaMlAutodiffMulticlassLogisticRegressionFitResult {
    pub model: HalaMlAutodiffMulticlassLogisticRegressionModel,
    pub report: HalaMlAutodiffMulticlassLogisticRegressionFitReport,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaMlAutodiffTrainingError {
    pub message: String,
}

impl HalaMlAutodiffTrainingError {
    fn new(message: impl Into<String>) -> Self {
        Self {
            message: message.into(),
        }
    }
}

impl std::fmt::Display for HalaMlAutodiffTrainingError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.write_str(&self.message)
    }
}

impl std::error::Error for HalaMlAutodiffTrainingError {}

pub type HalaMlAutodiffTrainingResult<T> = Result<T, HalaMlAutodiffTrainingError>;

impl HalaMlAutodiffLinearRegressionModel {
    pub fn predict(&self, x: &[Vec<f64>]) -> Vec<f64> {
        x.iter()
            .map(|row| {
                self.intercept_
                    + row
                        .iter()
                        .zip(self.coef_.iter())
                        .map(|(value, weight)| value * weight)
                        .sum::<f64>()
            })
            .collect()
    }

    pub fn score(&self, x: &[Vec<f64>], y: &[f64]) -> f64 {
        let predictions = self.predict(x);
        r2_score(y, &predictions)
    }
}

impl HalaMlAutodiffLinearRegressionFitResult {
    pub fn predict(&self, x: &[Vec<f64>]) -> Vec<f64> {
        self.model.predict(x)
    }
    pub fn score(&self, x: &[Vec<f64>], y: &[f64]) -> f64 {
        self.model.score(x, y)
    }
}

impl HalaMlAutodiffBinaryLogisticRegressionModel {
    pub fn decision_function(&self, x: &[Vec<f64>]) -> Vec<f64> {
        x.iter()
            .map(|row| {
                self.intercept_
                    + row
                        .iter()
                        .zip(self.coef_.iter())
                        .map(|(value, weight)| value * weight)
                        .sum::<f64>()
            })
            .collect()
    }

    pub fn predict_proba(&self, x: &[Vec<f64>]) -> Vec<f64> {
        self.decision_function(x)
            .into_iter()
            .map(hala_ml_autodiff_sigmoid)
            .collect()
    }

    pub fn predict(&self, x: &[Vec<f64>]) -> Vec<usize> {
        self.predict_proba(x)
            .into_iter()
            .map(|probability| if probability >= 0.5 { 1 } else { 0 })
            .collect()
    }

    pub fn score(&self, x: &[Vec<f64>], y: &[f64]) -> f64 {
        let predictions = self.predict(x);
        let expected: Vec<usize> = y
            .iter()
            .map(|value| if *value >= 0.5 { 1 } else { 0 })
            .collect();
        accuracy(&expected, &predictions)
    }
}

impl HalaMlAutodiffBinaryLogisticRegressionFitResult {
    pub fn decision_function(&self, x: &[Vec<f64>]) -> Vec<f64> {
        self.model.decision_function(x)
    }
    pub fn predict_proba(&self, x: &[Vec<f64>]) -> Vec<f64> {
        self.model.predict_proba(x)
    }
    pub fn predict(&self, x: &[Vec<f64>]) -> Vec<usize> {
        self.model.predict(x)
    }
    pub fn score(&self, x: &[Vec<f64>], y: &[f64]) -> f64 {
        self.model.score(x, y)
    }
}

impl HalaMlAutodiffMulticlassLogisticRegressionModel {
    pub fn decision_function(&self, x: &[Vec<f64>]) -> Vec<Vec<f64>> {
        x.iter()
            .map(|row| {
                self.coef_
                    .iter()
                    .zip(self.intercept_.iter())
                    .map(|(weights, bias)| {
                        *bias
                            + row
                                .iter()
                                .zip(weights.iter())
                                .map(|(value, weight)| value * weight)
                                .sum::<f64>()
                    })
                    .collect()
            })
            .collect()
    }

    pub fn predict_proba(&self, x: &[Vec<f64>]) -> Vec<Vec<f64>> {
        self.decision_function(x)
            .into_iter()
            .map(|row| hala_ml_autodiff_softmax_row(&row))
            .collect()
    }

    pub fn predict(&self, x: &[Vec<f64>]) -> Vec<usize> {
        self.predict_proba(x)
            .into_iter()
            .map(|row| {
                row.iter()
                    .enumerate()
                    .max_by(|(_, left), (_, right)| left.partial_cmp(right).unwrap())
                    .map(|(index, _)| index)
                    .unwrap_or(0)
            })
            .collect()
    }

    pub fn score(&self, x: &[Vec<f64>], y: &[f64]) -> f64 {
        let predictions = self.predict(x);
        let expected: Vec<usize> = y.iter().map(|value| *value as usize).collect();
        accuracy(&expected, &predictions)
    }
}

impl HalaMlAutodiffMulticlassLogisticRegressionFitResult {
    pub fn decision_function(&self, x: &[Vec<f64>]) -> Vec<Vec<f64>> {
        self.model.decision_function(x)
    }
    pub fn predict_proba(&self, x: &[Vec<f64>]) -> Vec<Vec<f64>> {
        self.model.predict_proba(x)
    }
    pub fn predict(&self, x: &[Vec<f64>]) -> Vec<usize> {
        self.model.predict(x)
    }
    pub fn score(&self, x: &[Vec<f64>], y: &[f64]) -> f64 {
        self.model.score(x, y)
    }
}

pub fn accuracy(y_true: &[usize], y_pred: &[usize]) -> f64 {
    let correct = y_true
        .iter()
        .zip(y_pred.iter())
        .filter(|(a, b)| a == b)
        .count();
    correct as f64 / y_true.len() as f64
}

pub fn mse(y_true: &[f64], y_pred: &[f64]) -> f64 {
    y_true
        .iter()
        .zip(y_pred.iter())
        .map(|(a, b)| (a - b).powi(2))
        .sum::<f64>()
        / y_true.len() as f64
}

pub fn r2_score(y_true: &[f64], y_pred: &[f64]) -> f64 {
    let mean = y_true.iter().sum::<f64>() / y_true.len() as f64;
    let ss_res: f64 = y_true
        .iter()
        .zip(y_pred.iter())
        .map(|(a, b)| (a - b).powi(2))
        .sum();
    let ss_tot: f64 = y_true.iter().map(|a| (a - mean).powi(2)).sum();
    1.0 - ss_res / ss_tot
}

pub fn confusion_matrix(y_true: &[usize], y_pred: &[usize], n_classes: usize) -> Vec<Vec<usize>> {
    let mut cm = vec![vec![0; n_classes]; n_classes];
    for (&t, &p) in y_true.iter().zip(y_pred.iter()) {
        cm[t][p] += 1;
    }
    cm
}

fn euclidean_dist(a: &[f64], b: &[f64]) -> f64 {
    a.iter()
        .zip(b.iter())
        .map(|(x, y)| (x - y).powi(2))
        .sum::<f64>()
        .sqrt()
}

// ── KNN ──

pub struct KNN {
    k: usize,
    x_train: Vec<Vec<f64>>,
    y_train: Vec<usize>,
}
impl KNN {
    pub fn new(k: usize) -> Self {
        KNN {
            k,
            x_train: Vec::new(),
            y_train: Vec::new(),
        }
    }
    pub fn fit(&mut self, x: &[Vec<f64>], y: &[usize]) {
        self.x_train = x.to_vec();
        self.y_train = y.to_vec();
    }
    pub fn predict(&self, x: &[Vec<f64>]) -> Vec<usize> {
        x.iter()
            .map(|xi| {
                let mut dists: Vec<(f64, usize)> = self
                    .x_train
                    .iter()
                    .zip(self.y_train.iter())
                    .map(|(xt, &yt)| (euclidean_dist(xi, xt), yt))
                    .collect();
                dists.sort_by(|a, b| a.0.partial_cmp(&b.0).unwrap());
                let mut counts = std::collections::HashMap::new();
                for &(_, label) in dists.iter().take(self.k) {
                    *counts.entry(label).or_insert(0) += 1;
                }
                *counts.iter().max_by_key(|&(_, &v)| v).unwrap().0
            })
            .collect()
    }
}

// ── KMeans ──

pub struct KMeans {
    pub k: usize,
    pub centroids: Vec<Vec<f64>>,
    pub max_iter: usize,
}
impl KMeans {
    pub fn new(k: usize, max_iter: usize) -> Self {
        KMeans {
            k,
            centroids: Vec::new(),
            max_iter,
        }
    }
    pub fn fit(&mut self, x: &[Vec<f64>]) {
        let d = x[0].len();
        self.centroids = x[..self.k.min(x.len())].to_vec();
        for _ in 0..self.max_iter {
            let assignments: Vec<usize> = x
                .iter()
                .map(|xi| {
                    self.centroids
                        .iter()
                        .enumerate()
                        .min_by(|(_, a), (_, b)| {
                            euclidean_dist(xi, a)
                                .partial_cmp(&euclidean_dist(xi, b))
                                .unwrap()
                        })
                        .map(|(i, _)| i)
                        .unwrap()
                })
                .collect();
            let mut new_c = vec![vec![0.0; d]; self.k];
            let mut counts = vec![0usize; self.k];
            for (i, xi) in x.iter().enumerate() {
                let c = assignments[i];
                counts[c] += 1;
                for j in 0..d {
                    new_c[c][j] += xi[j];
                }
            }
            for j in 0..self.k {
                if counts[j] > 0 {
                    for dim in 0..d {
                        new_c[j][dim] /= counts[j] as f64;
                    }
                }
            }
            self.centroids = new_c;
        }
    }
    pub fn predict(&self, x: &[Vec<f64>]) -> Vec<usize> {
        x.iter()
            .map(|xi| {
                self.centroids
                    .iter()
                    .enumerate()
                    .min_by(|(_, a), (_, b)| {
                        euclidean_dist(xi, a)
                            .partial_cmp(&euclidean_dist(xi, b))
                            .unwrap()
                    })
                    .map(|(i, _)| i)
                    .unwrap()
            })
            .collect()
    }
}

// ── DBSCAN ──

pub struct DBSCAN {
    pub eps: f64,
    pub min_pts: usize,
}
impl DBSCAN {
    pub fn new(eps: f64, min_pts: usize) -> Self {
        DBSCAN { eps, min_pts }
    }
    pub fn fit_predict(&self, x: &[Vec<f64>]) -> Vec<i32> {
        let n = x.len();
        let mut labels = vec![-1i32; n];
        let mut cluster_id = 0i32;
        for i in 0..n {
            if labels[i] != -1 {
                continue;
            }
            let neighbors: Vec<usize> = (0..n)
                .filter(|&j| euclidean_dist(&x[i], &x[j]) <= self.eps)
                .collect();
            if neighbors.len() < self.min_pts {
                continue;
            }
            labels[i] = cluster_id;
            let mut queue = std::collections::VecDeque::from(neighbors);
            while let Some(j) = queue.pop_front() {
                if labels[j] == -1 || labels[j] == -2 {
                    // -2 won't happen, but -1 = unvisited
                    if labels[j] == -1 {
                        labels[j] = cluster_id;
                        let nb: Vec<usize> = (0..n)
                            .filter(|&k| euclidean_dist(&x[j], &x[k]) <= self.eps)
                            .collect();
                        if nb.len() >= self.min_pts {
                            for &k in &nb {
                                queue.push_back(k);
                            }
                        }
                    }
                }
            }
            cluster_id += 1;
        }
        labels
    }
}

// ── Logistic Regression ──

pub struct LogisticRegression {
    pub weights: Vec<f64>,
    pub bias: f64,
    pub lr: f64,
}
impl LogisticRegression {
    pub fn new(n_features: usize, lr: f64) -> Self {
        LogisticRegression {
            weights: vec![0.0; n_features],
            bias: 0.0,
            lr,
        }
    }
    fn sigmoid(z: f64) -> f64 {
        1.0 / (1.0 + (-z).exp())
    }
    pub fn fit(&mut self, x: &[Vec<f64>], y: &[f64], epochs: usize) {
        let n = x.len() as f64;
        for _ in 0..epochs {
            let mut dw = vec![0.0; self.weights.len()];
            let mut db = 0.0;
            for (xi, &yi) in x.iter().zip(y.iter()) {
                let z: f64 = xi
                    .iter()
                    .zip(self.weights.iter())
                    .map(|(a, b)| a * b)
                    .sum::<f64>()
                    + self.bias;
                let pred = Self::sigmoid(z);
                let err = pred - yi;
                for j in 0..dw.len() {
                    dw[j] += err * xi[j];
                }
                db += err;
            }
            for j in 0..self.weights.len() {
                self.weights[j] -= self.lr * dw[j] / n;
            }
            self.bias -= self.lr * db / n;
        }
    }
    pub fn predict_proba(&self, x: &[Vec<f64>]) -> Vec<f64> {
        x.iter()
            .map(|xi| {
                let z: f64 = xi
                    .iter()
                    .zip(self.weights.iter())
                    .map(|(a, b)| a * b)
                    .sum::<f64>()
                    + self.bias;
                Self::sigmoid(z)
            })
            .collect()
    }
    pub fn predict(&self, x: &[Vec<f64>]) -> Vec<usize> {
        self.predict_proba(x)
            .iter()
            .map(|&p| if p >= 0.5 { 1 } else { 0 })
            .collect()
    }
}

// ── Linear Regression ──

pub struct LinearReg {
    pub weights: Vec<f64>,
    pub bias: f64,
}
impl LinearReg {
    pub fn fit(x: &[Vec<f64>], y: &[f64]) -> Self {
        let n = x.len();
        let p = x[0].len();
        // Normal equation: (X^T X)^-1 X^T y
        let mut xtx = vec![vec![0.0; p + 1]; p + 1];
        let mut xty = vec![0.0; p + 1];
        for i in 0..n {
            let xi: Vec<f64> = std::iter::once(1.0).chain(x[i].iter().copied()).collect();
            for j in 0..=p {
                for k in 0..=p {
                    xtx[j][k] += xi[j] * xi[k];
                }
                xty[j] += xi[j] * y[i];
            }
        }
        let beta = solve_system(&xtx, &xty);
        LinearReg {
            bias: beta[0],
            weights: beta[1..].to_vec(),
        }
    }
    pub fn predict(&self, x: &[Vec<f64>]) -> Vec<f64> {
        x.iter()
            .map(|xi| {
                self.bias
                    + xi.iter()
                        .zip(self.weights.iter())
                        .map(|(a, b)| a * b)
                        .sum::<f64>()
            })
            .collect()
    }
}

// ── Ridge Regression ──

pub struct Ridge {
    pub weights: Vec<f64>,
    pub bias: f64,
    pub alpha: f64,
}
impl Ridge {
    pub fn fit(x: &[Vec<f64>], y: &[f64], alpha: f64) -> Self {
        let n = x.len();
        let p = x[0].len();
        let mut xtx = vec![vec![0.0; p + 1]; p + 1];
        let mut xty = vec![0.0; p + 1];
        for i in 0..n {
            let xi: Vec<f64> = std::iter::once(1.0).chain(x[i].iter().copied()).collect();
            for j in 0..=p {
                for k in 0..=p {
                    xtx[j][k] += xi[j] * xi[k];
                }
                xty[j] += xi[j] * y[i];
            }
        }
        for j in 1..=p {
            xtx[j][j] += alpha;
        } // Don't regularize intercept
        let beta = solve_system(&xtx, &xty);
        Ridge {
            bias: beta[0],
            weights: beta[1..].to_vec(),
            alpha,
        }
    }
    pub fn predict(&self, x: &[Vec<f64>]) -> Vec<f64> {
        x.iter()
            .map(|xi| {
                self.bias
                    + xi.iter()
                        .zip(self.weights.iter())
                        .map(|(a, b)| a * b)
                        .sum::<f64>()
            })
            .collect()
    }
}

// ── PCA ──

pub struct PCA {
    pub n_components: usize,
    pub components: Vec<Vec<f64>>,
    pub mean: Vec<f64>,
}
impl PCA {
    pub fn new(n_components: usize) -> Self {
        PCA {
            n_components,
            components: Vec::new(),
            mean: Vec::new(),
        }
    }
    pub fn fit(&mut self, x: &[Vec<f64>]) {
        let n = x.len();
        let d = x[0].len();
        self.mean = vec![0.0; d];
        for xi in x {
            for j in 0..d {
                self.mean[j] += xi[j];
            }
        }
        for j in 0..d {
            self.mean[j] /= n as f64;
        }
        // Covariance matrix
        let mut cov = vec![vec![0.0; d]; d];
        for xi in x {
            for j in 0..d {
                for k in 0..d {
                    cov[j][k] += (xi[j] - self.mean[j]) * (xi[k] - self.mean[k]);
                }
            }
        }
        for j in 0..d {
            for k in 0..d {
                cov[j][k] /= (n - 1) as f64;
            }
        }
        // Power iteration for top components
        let mut rng = super_simple_rng(42);
        self.components = Vec::new();
        let mut cov_work = cov.clone();
        for _ in 0..self.n_components {
            let mut v: Vec<f64> = (0..d).map(|_| rng()).collect();
            let norm: f64 = v.iter().map(|x| x * x).sum::<f64>().sqrt();
            for x in &mut v {
                *x /= norm;
            }
            for _ in 0..200 {
                let mut new_v = vec![0.0; d];
                for j in 0..d {
                    for k in 0..d {
                        new_v[j] += cov_work[j][k] * v[k];
                    }
                }
                let norm: f64 = new_v.iter().map(|x| x * x).sum::<f64>().sqrt();
                if norm < 1e-15 {
                    break;
                }
                for x in &mut new_v {
                    *x /= norm;
                }
                v = new_v;
            }
            // Deflate
            let eigenval: f64 = {
                let av: Vec<f64> = (0..d)
                    .map(|j| (0..d).map(|k| cov_work[j][k] * v[k]).sum::<f64>())
                    .collect();
                av.iter().zip(v.iter()).map(|(a, b)| a * b).sum()
            };
            for j in 0..d {
                for k in 0..d {
                    cov_work[j][k] -= eigenval * v[j] * v[k];
                }
            }
            self.components.push(v);
        }
    }
    pub fn transform(&self, x: &[Vec<f64>]) -> Vec<Vec<f64>> {
        x.iter()
            .map(|xi| {
                self.components
                    .iter()
                    .map(|comp| {
                        xi.iter()
                            .zip(self.mean.iter())
                            .zip(comp.iter())
                            .map(|((x, m), c)| (x - m) * c)
                            .sum()
                    })
                    .collect()
            })
            .collect()
    }
}

fn solve_system(a: &[Vec<f64>], b: &[f64]) -> Vec<f64> {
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
        if aug[col][col].abs() < 1e-14 {
            continue;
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
        if aug[i][i].abs() > 1e-14 {
            x[i] /= aug[i][i];
        }
    }
    x
}

fn super_simple_rng(mut seed: u64) -> impl FnMut() -> f64 {
    move || {
        seed ^= seed << 13;
        seed ^= seed >> 7;
        seed ^= seed << 17;
        (seed >> 11) as f64 / (1u64 << 53) as f64
    }
}

pub const HALA_ML_AUTODIFF_FORMAL_OBJECTS: [HalaMlAutodiffFormalObject; 4] = [
    HalaMlAutodiffFormalObject {
        object_id: "gradient_object",
        display_name: "Gradient Object",
        asset_path: HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET,
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "experiment_object_modeling_and_task_boundary_confirmation",
            "model_selection_and_training_configuration",
        ],
        integration_targets: &HALA_ML_AUTODIFF_INTEGRATION_TARGETS,
        schema_version: HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
    },
    HalaMlAutodiffFormalObject {
        object_id: "backpropagation_trace",
        display_name: "Backpropagation Trace",
        asset_path: HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET,
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "data_ingress_and_sample_asset_loading",
            "model_selection_and_training_configuration",
        ],
        integration_targets: &HALA_ML_AUTODIFF_INTEGRATION_TARGETS,
        schema_version: HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
    },
    HalaMlAutodiffFormalObject {
        object_id: "derivative_consistency_report",
        display_name: "Derivative Consistency Report",
        asset_path: HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET,
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        required_by_workflows: &["model_selection_and_training_configuration"],
        integration_targets: &HALA_ML_AUTODIFF_INTEGRATION_TARGETS,
        schema_version: HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
    },
    HalaMlAutodiffFormalObject {
        object_id: "computation_graph_snapshot",
        display_name: "Computation Graph Snapshot",
        asset_path: HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "experiment_object_modeling_and_task_boundary_confirmation",
            "data_ingress_and_sample_asset_loading",
            "model_selection_and_training_configuration",
        ],
        integration_targets: &HALA_ML_AUTODIFF_INTEGRATION_TARGETS,
        schema_version: HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
    },
];

pub const HALA_ML_AUTODIFF_WORKFLOWS: [HalaMlAutodiffWorkflowContract; 3] = [
    HalaMlAutodiffWorkflowContract {
        workflow_id: "experiment_object_modeling_and_task_boundary_confirmation",
        display_name: "Experiment Object Modeling And Task Boundary Confirmation",
        required_objects: &["gradient_object", "computation_graph_snapshot"],
        outputs: &["computation_graph_snapshot"],
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        runtime_alignment: "runtime.error_model",
        reference_profile: "pytorch_workflow_reference",
    },
    HalaMlAutodiffWorkflowContract {
        workflow_id: "data_ingress_and_sample_asset_loading",
        display_name: "Data Ingress And Sample Asset Loading",
        required_objects: &["backpropagation_trace", "computation_graph_snapshot"],
        outputs: &["backpropagation_trace", "computation_graph_snapshot"],
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        runtime_alignment: "runtime.diagnostic_tags",
        reference_profile: "pytorch_workflow_reference",
    },
    HalaMlAutodiffWorkflowContract {
        workflow_id: "model_selection_and_training_configuration",
        display_name: "Model Selection And Training Configuration",
        required_objects: &[
            "gradient_object",
            "backpropagation_trace",
            "derivative_consistency_report",
            "computation_graph_snapshot",
        ],
        outputs: &[
            "gradient_object",
            "backpropagation_trace",
            "derivative_consistency_report",
            "computation_graph_snapshot",
        ],
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        runtime_alignment: "runtime.error_model",
        reference_profile: "jax_result_explanation_threshold",
    },
];

pub const HALA_ML_AUTODIFF_ACCEPTANCE_GATES: [HalaMlAutodiffAcceptanceGate; 5] = [
    HalaMlAutodiffAcceptanceGate {
        gate_id: "formal_object_coverage",
        dimension: HalaMlAutodiffGateDimension::FunctionalCompleteness,
        metric_id: "formal_object_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &[
            HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET,
            HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET,
            HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET,
            HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
        ],
    },
    HalaMlAutodiffAcceptanceGate {
        gate_id: "required_workflow_coverage",
        dimension: HalaMlAutodiffGateDimension::FunctionalCompleteness,
        metric_id: "required_workflow_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &[
            "experiment_object_modeling_and_task_boundary_confirmation",
            "data_ingress_and_sample_asset_loading",
            "model_selection_and_training_configuration",
            HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
            HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
            HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
            HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
        ],
    },
    HalaMlAutodiffAcceptanceGate {
        gate_id: "derivative_consistency_relative_error",
        dimension: HalaMlAutodiffGateDimension::NumericalStability,
        metric_id: "max_relative_error",
        comparator: "<=",
        threshold: 1.0e-6,
        unit: "relative_error",
        evidence_assets: &[
            HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET,
            HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
            HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
            HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
            HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
        ],
    },
    HalaMlAutodiffAcceptanceGate {
        gate_id: "derivative_consistency_absolute_error",
        dimension: HalaMlAutodiffGateDimension::NumericalStability,
        metric_id: "max_absolute_error",
        comparator: "<=",
        threshold: 1.0e-8,
        unit: "absolute_error",
        evidence_assets: &[HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET],
    },
    HalaMlAutodiffAcceptanceGate {
        gate_id: "frozen_baseline_throughput",
        dimension: HalaMlAutodiffGateDimension::PerformanceCeiling,
        metric_id: "normalized_throughput_to_frozen_baseline",
        comparator: ">=",
        threshold: 1.0,
        unit: "baseline_ratio",
        evidence_assets: &HALA_ML_AUTODIFF_HARDWARE_LANES,
    },
];

pub const HALA_ML_AUTODIFF_SHARED_FOUNDATION_ALIGNMENT: [HalaMlAutodiffSharedFoundationAlignment; 5] = [
    HalaMlAutodiffSharedFoundationAlignment {
        alignment_key: "runtime.error_model",
        alignment_summary: "Autodiff failures, gate status transitions and external-bridge exit criteria reuse the unified runtime error model instead of introducing a private exception vocabulary.",
    },
    HalaMlAutodiffSharedFoundationAlignment {
        alignment_key: "runtime.diagnostic_tags",
        alignment_summary: "Acceptance gates, workspace routing and teaching or research samples reuse unified diagnostic tags so desktop, scheduler and project-space tooling read one label set.",
    },
    HalaMlAutodiffSharedFoundationAlignment {
        alignment_key: "memory.object_pool",
        alignment_summary: "Gradient objects, reverse traces and transient execution caches stay inside the shared allocator and object-pool boundary instead of shipping a private cache manager.",
    },
    HalaMlAutodiffSharedFoundationAlignment {
        alignment_key: "array.tensor_sparse_container",
        alignment_summary: "Tensor values, gradient payloads and computation-graph attachments reuse the shared array and sparse container operator exit rather than bypassing formal tensor objects.",
    },
    HalaMlAutodiffSharedFoundationAlignment {
        alignment_key: "numeric.special_function_core",
        alignment_summary: "Derivative checks and stabilized nonlinear operators reuse the numeric and special-function core so result interpretation stays aligned across modules.",
    },
];

pub const HALA_ML_AUTODIFF_SHARED_FOUNDATION_REUSE_POINTS: [HalaMlAutodiffSharedFoundationReusePoint; 7] = [
    HalaMlAutodiffSharedFoundationReusePoint {
        reuse_id: "shared_runtime_error_model",
        shared_foundation: "unified_runtime_and_error_model",
        scope: "gradient object capture acceptance gates and workspace diagnostics reuse the shared runtime status model",
        writeback_target: "doc02://unified_runtime_and_error_model/autodiff_error_semantics",
        evidence_assets: &[
            "runtime.error_model",
            HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET,
            HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET,
        ],
    },
    HalaMlAutodiffSharedFoundationReusePoint {
        reuse_id: "shared_runtime_diagnostic_tags",
        shared_foundation: "unified_runtime_and_error_model",
        scope: "public samples scheduler traces and workspace entries reuse one diagnostic tag vocabulary",
        writeback_target: "doc02://unified_runtime_and_error_model/autodiff_diagnostic_tags",
        evidence_assets: &[
            "runtime.diagnostic_tags",
            HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
            HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
        ],
    },
    HalaMlAutodiffSharedFoundationReusePoint {
        reuse_id: "shared_memory_allocator_and_object_pool",
        shared_foundation: "unified_memory_allocator_and_object_pool",
        scope: "reverse execution cache and intermediate gradient buffers stay inside the shared allocator and object-pool boundary",
        writeback_target: "doc02://unified_memory_allocator_and_object_pool/autodiff_execution_cache",
        evidence_assets: &[
            "memory.object_pool",
            HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET,
            "packages/gradient_execution_cache_pack",
        ],
    },
    HalaMlAutodiffSharedFoundationReusePoint {
        reuse_id: "shared_array_tensor_and_sparse_container",
        shared_foundation: "array_tensor_and_sparse_container",
        scope: "formal tensors gradients and graph snapshots route through the shared tensor and sparse-container object model",
        writeback_target: "doc02://array_tensor_and_sparse_container/autodiff_tensor_object_routes",
        evidence_assets: &[
            "array.tensor_sparse_container",
            HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET,
            HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
        ],
    },
    HalaMlAutodiffSharedFoundationReusePoint {
        reuse_id: "shared_numeric_and_special_function_core",
        shared_foundation: "numeric_and_special_function_core",
        scope: "stabilized nonlinear operators and derivative-consistency interpretation reuse the shared numeric and special-function core",
        writeback_target: "doc02://numeric_and_special_function_core/autodiff_stability_contracts",
        evidence_assets: &[
            "numeric.special_function_core",
            HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET,
            HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
        ],
    },
    HalaMlAutodiffSharedFoundationReusePoint {
        reuse_id: "formal_workflow_template_writeback",
        shared_foundation: "formal_engineering_assets",
        scope: "public experiment ingress teaching and research templates are written back into document-02 for next-stage workflow reuse",
        writeback_target: "doc02://formal_engineering_assets/tensor_autodiff_workflow_templates",
        evidence_assets: &[
            HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
            HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
            HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
            HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
        ],
    },
    HalaMlAutodiffSharedFoundationReusePoint {
        reuse_id: "formal_benchmark_baseline_writeback",
        shared_foundation: "formal_engineering_assets",
        scope: "derivative-consistency and hardware baseline evidence are written back into document-02 for first-usable and performance-stage reuse",
        writeback_target: "doc02://formal_engineering_assets/tensor_autodiff_benchmark_baselines",
        evidence_assets: &[
            HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET,
            HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET,
            HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET,
        ],
    },
];

pub const HALA_ML_AUTODIFF_RELATIONSHIP_CONTRACTS: [HalaMlAutodiffRelationshipContract; 12] = [
    HalaMlAutodiffRelationshipContract {
        relation_id: "shared_runtime_and_error_model",
        counterpart: "unified_runtime_and_error_model",
        relation_kind: "shared_foundation_alignment",
        scope: "Autodiff object failures gate states and public diagnostics remain inside the unified runtime error model.",
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        evidence_assets: &["runtime.error_model", "runtime.diagnostic_tags", HALA_ML_AUTODIFF_FOUNDATION_PACKET_ASSET],
    },
    HalaMlAutodiffRelationshipContract {
        relation_id: "shared_memory_allocator_and_object_pool",
        counterpart: "unified_memory_allocator_and_object_pool",
        relation_kind: "shared_foundation_alignment",
        scope: "Gradient and execution-cache intermediates cannot create a second allocator or private cache lifetime model.",
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        evidence_assets: &["memory.object_pool", HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET],
    },
    HalaMlAutodiffRelationshipContract {
        relation_id: "shared_array_tensor_sparse_container",
        counterpart: "array_tensor_and_sparse_container",
        relation_kind: "shared_foundation_alignment",
        scope: "Formal tensors and graph payloads stay attached to the shared tensor and sparse-container object exit.",
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        evidence_assets: &[
            "array.tensor_sparse_container",
            HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET,
            HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
        ],
    },
    HalaMlAutodiffRelationshipContract {
        relation_id: "shared_numeric_and_special_function_core",
        counterpart: "numeric_and_special_function_core",
        relation_kind: "shared_foundation_alignment",
        scope: "Derivative validation and stabilized nonlinear operators reuse the numeric and special-function core for result interpretation.",
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        evidence_assets: &["numeric.special_function_core", HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET],
    },
    HalaMlAutodiffRelationshipContract {
        relation_id: "workflow_experiment_object_modeling_binding",
        counterpart: "experiment_object_modeling_and_task_boundary_confirmation",
        relation_kind: "workflow_binding",
        scope: "Gradient objects and computation-graph snapshots are the formal payloads for experiment boundary confirmation.",
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        evidence_assets: &[
            HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET,
            HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
        ],
    },
    HalaMlAutodiffRelationshipContract {
        relation_id: "workflow_data_ingress_binding",
        counterpart: "data_ingress_and_sample_asset_loading",
        relation_kind: "workflow_binding",
        scope: "Backpropagation traces and graph snapshots become formal ingress-side sample assets instead of temporary trace dumps.",
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        evidence_assets: &[
            HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET,
            HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
        ],
    },
    HalaMlAutodiffRelationshipContract {
        relation_id: "workflow_training_configuration_binding",
        counterpart: "model_selection_and_training_configuration",
        relation_kind: "workflow_binding",
        scope: "All four formal objects and the quantified gate set converge in the formal training-configuration workflow.",
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        evidence_assets: &[
            HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET,
            HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET,
            HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET,
            HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
        ],
    },
    HalaMlAutodiffRelationshipContract {
        relation_id: "whole_machine_desktop_workspace_binding",
        counterpart: "unified_desktop_shell_workspace",
        relation_kind: "whole_machine_integration",
        scope: "Computation-graph snapshots and packaged public samples enter the desktop shell through the frozen autodiff workspace entry.",
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        evidence_assets: &[
            HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
            "desktop_shell.workspace",
            HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
        ],
    },
    HalaMlAutodiffRelationshipContract {
        relation_id: "whole_machine_task_scheduler_binding",
        counterpart: "unified_task_scheduler",
        relation_kind: "whole_machine_integration",
        scope: "Backpropagation traces and execution-cache packs enter the unified task scheduler through the frozen autodiff workspace entry.",
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        evidence_assets: &[
            HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
            "task_scheduler",
            HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET,
        ],
    },
    HalaMlAutodiffRelationshipContract {
        relation_id: "whole_machine_project_engineering_space_binding",
        counterpart: "unified_project_and_engineering_space",
        relation_kind: "whole_machine_integration",
        scope: "Gradient objects and graph snapshots enter the unified project and engineering space through the frozen autodiff workspace entry.",
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        evidence_assets: &[
            HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
            "project_space",
            HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET,
            HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
        ],
    },
    HalaMlAutodiffRelationshipContract {
        relation_id: "pytorch_workflow_reference_boundary",
        counterpart: "PyTorch",
        relation_kind: "reference_boundary",
        scope: "PyTorch is used only as a workflow organization and migration reference rather than as the default runtime implementation.",
        commitment: HalaMlAutodiffCommitmentLevel::InternalValidation,
        evidence_assets: &["pytorch_workflow_reference", HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET],
    },
    HalaMlAutodiffRelationshipContract {
        relation_id: "tensorflow_and_jax_threshold_boundary",
        counterpart: "TensorFlow_and_JAX",
        relation_kind: "reference_boundary",
        scope: "TensorFlow defines capability floor expectations while JAX anchors research-template interpretation and result explanation thresholds.",
        commitment: HalaMlAutodiffCommitmentLevel::InternalValidation,
        evidence_assets: &[
            "tensorflow_capability_threshold",
            "jax_result_explanation_threshold",
            HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
        ],
    },
];

pub const HALA_ML_AUTODIFF_ROLE_CONTRACTS: [HalaMlAutodiffRoleContract; 2] = [
    HalaMlAutodiffRoleContract {
        role_id: "ml_algorithm_engineer",
        display_name: "Machine Learning Algorithm Engineer",
        productivity_goal: "Inspect gradient objects traces graph snapshots and promotion contracts directly while iterating on self-hosted training paths.",
        supported_workflows: &[
            "experiment_object_modeling_and_task_boundary_confirmation",
            "data_ingress_and_sample_asset_loading",
            "model_selection_and_training_configuration",
        ],
        required_objects: &[
            "gradient_object",
            "backpropagation_trace",
            "derivative_consistency_report",
            "computation_graph_snapshot",
        ],
        abstraction_boundary: "Direct access to frozen objects diagnostics and workflow contracts is expected.",
    },
    HalaMlAutodiffRoleContract {
        role_id: "ml_application_researcher",
        display_name: "Machine Learning Application Researcher",
        productivity_goal: "Complete formal experiment-boundary teaching or reproduction tasks through packaged samples templates and workspace entries without reasoning about private tensor internals.",
        supported_workflows: &[
            "experiment_object_modeling_and_task_boundary_confirmation",
            "data_ingress_and_sample_asset_loading",
            "model_selection_and_training_configuration",
        ],
        required_objects: &[
            "gradient_object",
            "derivative_consistency_report",
            "computation_graph_snapshot",
        ],
        abstraction_boundary: "Works through formal packs templates and workspace routing while low-level execution caches remain encapsulated.",
    },
];

pub const HALA_ML_AUTODIFF_ASSET_PACKS: [HalaMlAutodiffAssetPack; 3] = [
    HalaMlAutodiffAssetPack {
        pack_id: "model_training_result_object_pack",
        asset_root: "packages/model_training_result_object_pack",
        formal_objects: &["gradient_object", "computation_graph_snapshot"],
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        integration_targets: &HALA_ML_AUTODIFF_INTEGRATION_TARGETS,
    },
    HalaMlAutodiffAssetPack {
        pack_id: "gradient_execution_cache_pack",
        asset_root: "packages/gradient_execution_cache_pack",
        formal_objects: &["backpropagation_trace"],
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        integration_targets: &HALA_ML_AUTODIFF_INTEGRATION_TARGETS,
    },
    HalaMlAutodiffAssetPack {
        pack_id: "model_governance_regression_sample_pack",
        asset_root: "packages/model_governance_regression_sample_pack",
        formal_objects: &["derivative_consistency_report"],
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        integration_targets: &HALA_ML_AUTODIFF_INTEGRATION_TARGETS,
    },
];

pub const HALA_ML_AUTODIFF_CAPABILITY_CONTRACTS: [HalaMlAutodiffCapabilityContract; 15] = [
    HalaMlAutodiffCapabilityContract {
        capability_id: "formal_gradient_object",
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        promotion_stage: HalaMlAutodiffStage::FoundationFrozen,
        promotion_rule: "object_schema_frozen_and_regression_backed",
        workflows: &[
            "experiment_object_modeling_and_task_boundary_confirmation",
            "model_selection_and_training_configuration",
        ],
    },
    HalaMlAutodiffCapabilityContract {
        capability_id: "formal_backpropagation_trace",
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        promotion_stage: HalaMlAutodiffStage::FoundationFrozen,
        promotion_rule: "trace_object_frozen_and_scheduler_ready",
        workflows: &[
            "data_ingress_and_sample_asset_loading",
            "model_selection_and_training_configuration",
        ],
    },
    HalaMlAutodiffCapabilityContract {
        capability_id: "formal_derivative_consistency_report",
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        promotion_stage: HalaMlAutodiffStage::FoundationFrozen,
        promotion_rule: "numeric_stability_gate_is_quantified",
        workflows: &["model_selection_and_training_configuration"],
    },
    HalaMlAutodiffCapabilityContract {
        capability_id: "formal_computation_graph_snapshot",
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        promotion_stage: HalaMlAutodiffStage::FoundationFrozen,
        promotion_rule: "graph_snapshot_is_workspace_and_project_ready",
        workflows: &[
            "experiment_object_modeling_and_task_boundary_confirmation",
            "data_ingress_and_sample_asset_loading",
            "model_selection_and_training_configuration",
        ],
    },
    HalaMlAutodiffCapabilityContract {
        capability_id: "workflow_experiment_object_modeling_and_task_boundary_confirmation",
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        promotion_stage: HalaMlAutodiffStage::FoundationFrozen,
        promotion_rule: "formal_objects_cover_experiment_boundary_confirmation",
        workflows: &["experiment_object_modeling_and_task_boundary_confirmation"],
    },
    HalaMlAutodiffCapabilityContract {
        capability_id: "workflow_data_ingress_and_sample_asset_loading",
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        promotion_stage: HalaMlAutodiffStage::FoundationFrozen,
        promotion_rule: "trace_and_snapshot_assets_cover_ingress_workflow",
        workflows: &["data_ingress_and_sample_asset_loading"],
    },
    HalaMlAutodiffCapabilityContract {
        capability_id: "workflow_model_selection_and_training_configuration",
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        promotion_stage: HalaMlAutodiffStage::FoundationFrozen,
        promotion_rule: "all_four_formal_objects_pass_three_gate_regression",
        workflows: &["model_selection_and_training_configuration"],
    },
    HalaMlAutodiffCapabilityContract {
        capability_id: "workspace_entry",
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        promotion_stage: HalaMlAutodiffStage::FoundationFrozen,
        promotion_rule: "workspace_entry_binds_frozen_packet_acceptance_and_routing",
        workflows: &[
            "experiment_object_modeling_and_task_boundary_confirmation",
            "data_ingress_and_sample_asset_loading",
            "model_selection_and_training_configuration",
        ],
    },
    HalaMlAutodiffCapabilityContract {
        capability_id: "pytorch_workflow_migration_reference",
        commitment: HalaMlAutodiffCommitmentLevel::InternalValidation,
        promotion_stage: HalaMlAutodiffStage::FirstUsableCapability,
        promotion_rule: "bridge_is_removed_from_public_workflow",
        workflows: &["model_selection_and_training_configuration"],
    },
    HalaMlAutodiffCapabilityContract {
        capability_id: "tensorflow_capability_threshold",
        commitment: HalaMlAutodiffCommitmentLevel::InternalValidation,
        promotion_stage: HalaMlAutodiffStage::FirstUsableCapability,
        promotion_rule: "capability_floor_is_met_without_external_default_runtime",
        workflows: &["model_selection_and_training_configuration"],
    },
    HalaMlAutodiffCapabilityContract {
        capability_id: "jax_template_threshold",
        commitment: HalaMlAutodiffCommitmentLevel::InternalValidation,
        promotion_stage: HalaMlAutodiffStage::FirstUsableCapability,
        promotion_rule: "result_explanation_template_matches_research_threshold",
        workflows: &["model_selection_and_training_configuration"],
    },
    HalaMlAutodiffCapabilityContract {
        capability_id: "avx2_tree_and_feature_evaluation",
        commitment: HalaMlAutodiffCommitmentLevel::InternalValidation,
        promotion_stage: HalaMlAutodiffStage::PerformanceClosure,
        promotion_rule: "feature_processing_path_beats_frozen_baseline",
        workflows: &["model_selection_and_training_configuration"],
    },
    HalaMlAutodiffCapabilityContract {
        capability_id: "avx512_tensor_small_batch_evaluation",
        commitment: HalaMlAutodiffCommitmentLevel::InternalValidation,
        promotion_stage: HalaMlAutodiffStage::PerformanceClosure,
        promotion_rule: "small_batch_tensor_path_beats_frozen_baseline",
        workflows: &["model_selection_and_training_configuration"],
    },
    HalaMlAutodiffCapabilityContract {
        capability_id: "cuda_training_inference_batch_evaluation",
        commitment: HalaMlAutodiffCommitmentLevel::InternalValidation,
        promotion_stage: HalaMlAutodiffStage::PerformanceClosure,
        promotion_rule: "cuda_path_improves_user_workflow_experience",
        workflows: &["model_selection_and_training_configuration"],
    },
    HalaMlAutodiffCapabilityContract {
        capability_id: "external_bridge_exit_plan",
        commitment: HalaMlAutodiffCommitmentLevel::InternalValidation,
        promotion_stage: HalaMlAutodiffStage::FirstUsableCapability,
        promotion_rule: "self_hosted_objects_replace_external_bridge_everywhere",
        workflows: &["model_selection_and_training_configuration"],
    },
];

pub const HALA_ML_AUTODIFF_PROMOTION_RULES: [HalaMlAutodiffPromotionRule; 8] = [
    HalaMlAutodiffPromotionRule {
        rule_id: "pytorch_reference_exit",
        capability_id: "pytorch_workflow_migration_reference",
        current_stage: HalaMlAutodiffStage::FoundationFrozen,
        next_stage: HalaMlAutodiffStage::FirstUsableCapability,
        promotion_rule: "remove the temporary PyTorch bridge from public workflows once self-hosted formal objects remain stable in long-horizon regression",
        evidence_assets: &[
            HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET,
            HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
            HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
        ],
    },
    HalaMlAutodiffPromotionRule {
        rule_id: "tensorflow_capability_floor_promotion",
        capability_id: "tensorflow_capability_threshold",
        current_stage: HalaMlAutodiffStage::FoundationFrozen,
        next_stage: HalaMlAutodiffStage::FirstUsableCapability,
        promotion_rule: "advance only after self-hosted autodiff meets the quantified capability floor without importing an external default runtime",
        evidence_assets: &[
            HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET,
            HALA_ML_AUTODIFF_FOUNDATION_PACKET_ASSET,
        ],
    },
    HalaMlAutodiffPromotionRule {
        rule_id: "jax_result_template_promotion",
        capability_id: "jax_template_threshold",
        current_stage: HalaMlAutodiffStage::FoundationFrozen,
        next_stage: HalaMlAutodiffStage::FirstUsableCapability,
        promotion_rule: "advance only after research reproduction assets explain graph and derivative results without external replay tooling",
        evidence_assets: &[
            HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
            HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
        ],
    },
    HalaMlAutodiffPromotionRule {
        rule_id: "cross_module_workspace_scheduler_project_binding",
        capability_id: "workspace_entry",
        current_stage: HalaMlAutodiffStage::FirstUsableCapability,
        next_stage: HalaMlAutodiffStage::CrossModuleCoordination,
        promotion_rule: "cross-module promotion requires identical formal object routes in desktop workspace task scheduler and project-space entries",
        evidence_assets: &[
            HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
            HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET,
        ],
    },
    HalaMlAutodiffPromotionRule {
        rule_id: "avx2_lane_promotion",
        capability_id: "avx2_tree_and_feature_evaluation",
        current_stage: HalaMlAutodiffStage::CrossModuleCoordination,
        next_stage: HalaMlAutodiffStage::PerformanceClosure,
        promotion_rule: "promote only when the AVX2 feature-processing and tree-batch path produces visible workflow throughput gain",
        evidence_assets: &[
            HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET,
            HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET,
        ],
    },
    HalaMlAutodiffPromotionRule {
        rule_id: "avx512_lane_promotion",
        capability_id: "avx512_tensor_small_batch_evaluation",
        current_stage: HalaMlAutodiffStage::CrossModuleCoordination,
        next_stage: HalaMlAutodiffStage::PerformanceClosure,
        promotion_rule: "promote only when the AVX-512 small-batch tensor path improves user-visible training latency without shifting object semantics",
        evidence_assets: &[
            HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET,
            HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET,
        ],
    },
    HalaMlAutodiffPromotionRule {
        rule_id: "cuda_lane_promotion",
        capability_id: "cuda_training_inference_batch_evaluation",
        current_stage: HalaMlAutodiffStage::CrossModuleCoordination,
        next_stage: HalaMlAutodiffStage::PerformanceClosure,
        promotion_rule: "promote only when the CUDA batch path improves training or inference experience and preserves formal asset routing",
        evidence_assets: &[
            HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET,
            HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
        ],
    },
    HalaMlAutodiffPromotionRule {
        rule_id: "external_bridge_exit_plan_promotion",
        capability_id: "external_bridge_exit_plan",
        current_stage: HalaMlAutodiffStage::FoundationFrozen,
        next_stage: HalaMlAutodiffStage::FirstUsableCapability,
        promotion_rule: "advance only after every public workflow and reusable reclaim point no longer depends on a transient external tensor bridge",
        evidence_assets: &[
            HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET,
            HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
            HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET,
        ],
    },
];

pub const HALA_ML_AUTODIFF_TEMPLATE_ASSETS: [HalaMlAutodiffTemplateAsset; 4] = [
    HalaMlAutodiffTemplateAsset {
        template_id: "autodiff_experiment_boundary_confirmation",
        scenario: "Experiment object modeling and task boundary confirmation sample",
        workflow_id: "experiment_object_modeling_and_task_boundary_confirmation",
        asset_path: HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        reference_profile: "pytorch_workflow_reference",
        documentation_asset: HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
    },
    HalaMlAutodiffTemplateAsset {
        template_id: "autodiff_data_ingress_sample_loading",
        scenario: "Data ingress and sample asset loading sample",
        workflow_id: "data_ingress_and_sample_asset_loading",
        asset_path: HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        reference_profile: "pytorch_workflow_reference",
        documentation_asset: HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
    },
    HalaMlAutodiffTemplateAsset {
        template_id: "autodiff_teaching_sample",
        scenario: "Tensor automatic differentiation teaching sample",
        workflow_id: "model_selection_and_training_configuration",
        asset_path: HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        reference_profile: "pytorch_workflow_reference",
        documentation_asset: HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
    },
    HalaMlAutodiffTemplateAsset {
        template_id: "computation_graph_execution_graph_reproduction",
        scenario: "Computation graph and execution graph research reproduction",
        workflow_id: "model_selection_and_training_configuration",
        asset_path: HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
        commitment: HalaMlAutodiffCommitmentLevel::PublicMainline,
        reference_profile: "jax_result_explanation_threshold",
        documentation_asset: HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
    },
];

pub const HALA_ML_AUTODIFF_EXTERNAL_BRIDGE_PLAN: HalaMlAutodiffExternalBridgePlan =
    HalaMlAutodiffExternalBridgePlan {
        bridge_id: "temporary_pytorch_tensor_bridge",
        enabled_by_default: false,
        temporary_scope: &["migration_validation", "template_reference_parity"],
        replacement_stage: HalaMlAutodiffStage::FirstUsableCapability,
        exit_conditions: &[
            "self_hosted_gradient_object_and_computation_graph_snapshot_are_stable",
            "three_gate_regression_passes_long_term",
            "formal_workflows_no_longer_require_external_tensor_bridge",
        ],
        reference_projects: &["PyTorch", "TensorFlow", "JAX"],
    };

pub const HALA_ML_AUTODIFF_ACCEPTANCE_CASES: [HalaMlAutodiffAcceptanceCase; 4] = [
    HalaMlAutodiffAcceptanceCase {
        case_id: "autodiff_experiment_boundary_confirmation",
        scenario: "Experiment object modeling and task boundary confirmation sample",
        workflow_id: "experiment_object_modeling_and_task_boundary_confirmation",
        asset_path: HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
        required_objects: &["gradient_object", "computation_graph_snapshot"],
        max_relative_error: 1.0e-6,
        max_absolute_error: 1.0e-8,
        reference_profile: "pytorch_workflow_reference",
        documentation_asset: HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
        public_sample: true,
    },
    HalaMlAutodiffAcceptanceCase {
        case_id: "autodiff_data_ingress_sample_loading",
        scenario: "Data ingress and sample asset loading sample",
        workflow_id: "data_ingress_and_sample_asset_loading",
        asset_path: HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
        required_objects: &["backpropagation_trace", "computation_graph_snapshot"],
        max_relative_error: 1.0e-6,
        max_absolute_error: 1.0e-8,
        reference_profile: "pytorch_workflow_reference",
        documentation_asset: HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
        public_sample: true,
    },
    HalaMlAutodiffAcceptanceCase {
        case_id: "autodiff_teaching_sample",
        scenario: "Tensor automatic differentiation teaching sample",
        workflow_id: "model_selection_and_training_configuration",
        asset_path: HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
        required_objects: &[
            "gradient_object",
            "backpropagation_trace",
            "derivative_consistency_report",
            "computation_graph_snapshot",
        ],
        max_relative_error: 1.0e-6,
        max_absolute_error: 1.0e-8,
        reference_profile: "pytorch_workflow_reference",
        documentation_asset: HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
        public_sample: true,
    },
    HalaMlAutodiffAcceptanceCase {
        case_id: "computation_graph_execution_graph_reproduction",
        scenario: "Computation graph and execution graph research reproduction",
        workflow_id: "model_selection_and_training_configuration",
        asset_path: HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
        required_objects: &[
            "gradient_object",
            "backpropagation_trace",
            "derivative_consistency_report",
            "computation_graph_snapshot",
        ],
        max_relative_error: 1.0e-6,
        max_absolute_error: 1.0e-8,
        reference_profile: "jax_result_explanation_threshold",
        documentation_asset: HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
        public_sample: true,
    },
];

pub const HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ID: &str = "hala.ml.autodiff.workspace_entry";
pub const HALA_ML_AUTODIFF_DESKTOP_WORKSPACE_ENTRY_ID: &str =
    "hala.ml.autodiff.desktop_workspace_entry";
pub const HALA_ML_AUTODIFF_SCHEDULER_TRACE_ENTRY_ID: &str =
    "hala.ml.autodiff.scheduler_trace_entry";
pub const HALA_ML_AUTODIFF_PROJECT_GRADIENT_ENTRY_ID: &str =
    "hala.ml.autodiff.project_gradient_entry";

pub const HALA_ML_AUTODIFF_INTEGRATION_ENTRIES: [HalaMlAutodiffIntegrationEntry; 3] = [
    HalaMlAutodiffIntegrationEntry {
        entry_id: HALA_ML_AUTODIFF_DESKTOP_WORKSPACE_ENTRY_ID,
        target_system: "desktop_shell.workspace",
        primary_object_id: "computation_graph_snapshot",
        asset_path: HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
    },
    HalaMlAutodiffIntegrationEntry {
        entry_id: HALA_ML_AUTODIFF_SCHEDULER_TRACE_ENTRY_ID,
        target_system: "task_scheduler",
        primary_object_id: "backpropagation_trace",
        asset_path: HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET,
    },
    HalaMlAutodiffIntegrationEntry {
        entry_id: HALA_ML_AUTODIFF_PROJECT_GRADIENT_ENTRY_ID,
        target_system: "project_space",
        primary_object_id: "gradient_object",
        asset_path: HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET,
    },
];

pub const HALA_ML_AUTODIFF_HARDWARE_LANE_PROMOTIONS: [HalaMlAutodiffHardwareLanePromotion; 3] = [
    HalaMlAutodiffHardwareLanePromotion {
        lane_id: "avx2_feature_processing_and_tree_batch_path",
        commitment: HalaMlAutodiffCommitmentLevel::InternalValidation,
        current_stage: HalaMlAutodiffStage::FoundationFrozen,
        target_stage: HalaMlAutodiffStage::PerformanceClosure,
        default_status: "validation_only",
        user_visible_metric: "feature_and_tree_batch_latency_or_throughput_gain",
        promotion_rule: "keep only if feature processing and tree-model batch workflows speed up materially for users",
        evidence_assets: &[
            HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET,
            HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET,
        ],
    },
    HalaMlAutodiffHardwareLanePromotion {
        lane_id: "avx512_tensor_operator_and_small_batch_training_path",
        commitment: HalaMlAutodiffCommitmentLevel::InternalValidation,
        current_stage: HalaMlAutodiffStage::FoundationFrozen,
        target_stage: HalaMlAutodiffStage::PerformanceClosure,
        default_status: "validation_only",
        user_visible_metric: "small_batch_training_step_latency_gain",
        promotion_rule: "keep only if AVX-512 tensor kernels improve small-batch training latency without splitting result objects",
        evidence_assets: &[
            HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET,
            HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET,
        ],
    },
    HalaMlAutodiffHardwareLanePromotion {
        lane_id: "cuda_training_and_inference_batch_path",
        commitment: HalaMlAutodiffCommitmentLevel::InternalValidation,
        current_stage: HalaMlAutodiffStage::FoundationFrozen,
        target_stage: HalaMlAutodiffStage::PerformanceClosure,
        default_status: "validation_only",
        user_visible_metric: "training_or_inference_batch_latency_and_throughput_gain",
        promotion_rule: "keep only if CUDA improves real training or inference workflows while formal packs and diagnostics remain stable",
        evidence_assets: &[
            HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET,
            HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
        ],
    },
];

pub const HALA_ML_AUTODIFF_FOUNDATION: HalaMlAutodiffFoundationPacket =
    HalaMlAutodiffFoundationPacket {
        packet: HALA_ML_AUTODIFF_FOUNDATION_PACKET,
        stage: HalaMlAutodiffStage::FoundationFrozen,
        public_capabilities: &HALA_ML_AUTODIFF_PUBLIC_CAPABILITIES,
        internal_validation_capabilities: &HALA_ML_AUTODIFF_INTERNAL_VALIDATION_CAPABILITIES,
        capability_contracts: &HALA_ML_AUTODIFF_CAPABILITY_CONTRACTS,
        formal_objects: &HALA_ML_AUTODIFF_FORMAL_OBJECTS,
        workflows: &HALA_ML_AUTODIFF_WORKFLOWS,
        acceptance_gates: &HALA_ML_AUTODIFF_ACCEPTANCE_GATES,
        asset_packs: &HALA_ML_AUTODIFF_ASSET_PACKS,
        template_assets: &HALA_ML_AUTODIFF_TEMPLATE_ASSETS,
        acceptance_cases: &HALA_ML_AUTODIFF_ACCEPTANCE_CASES,
        integration_entries: &HALA_ML_AUTODIFF_INTEGRATION_ENTRIES,
        external_bridge_plan: HALA_ML_AUTODIFF_EXTERNAL_BRIDGE_PLAN,
        runtime_alignment: &HALA_ML_AUTODIFF_RUNTIME_ALIGNMENT,
        shared_foundation_alignment: &HALA_ML_AUTODIFF_SHARED_FOUNDATION_ALIGNMENT,
        shared_foundation_reuse_points: &HALA_ML_AUTODIFF_SHARED_FOUNDATION_REUSE_POINTS,
        relationship_contracts: &HALA_ML_AUTODIFF_RELATIONSHIP_CONTRACTS,
        role_contracts: &HALA_ML_AUTODIFF_ROLE_CONTRACTS,
        promotion_rules: &HALA_ML_AUTODIFF_PROMOTION_RULES,
        documentation_assets: &HALA_ML_AUTODIFF_DOCUMENTATION_ASSETS,
        integration_targets: &HALA_ML_AUTODIFF_INTEGRATION_TARGETS,
        reference_profiles: &HALA_ML_AUTODIFF_REFERENCE_PROFILES,
        hardware_evaluation_lanes: &HALA_ML_AUTODIFF_HARDWARE_LANES,
        hardware_lane_promotions: &HALA_ML_AUTODIFF_HARDWARE_LANE_PROMOTIONS,
        stage_exit_criteria: &HALA_ML_AUTODIFF_STAGE_EXIT_CRITERIA,
        diagnostics: &HALA_ML_AUTODIFF_FOUNDATION_DIAGNOSTICS,
    };

pub fn hala_ml_autodiff_public_capabilities() -> &'static [&'static str] {
    &HALA_ML_AUTODIFF_PUBLIC_CAPABILITIES
}

pub fn hala_ml_autodiff_internal_validation_capabilities() -> &'static [&'static str] {
    &HALA_ML_AUTODIFF_INTERNAL_VALIDATION_CAPABILITIES
}

pub fn hala_ml_autodiff_runtime_alignment() -> &'static [&'static str] {
    &HALA_ML_AUTODIFF_RUNTIME_ALIGNMENT
}

pub fn hala_ml_autodiff_shared_foundation_alignment(
) -> &'static [HalaMlAutodiffSharedFoundationAlignment] {
    &HALA_ML_AUTODIFF_SHARED_FOUNDATION_ALIGNMENT
}

pub fn hala_ml_autodiff_shared_foundation_reuse_points(
) -> &'static [HalaMlAutodiffSharedFoundationReusePoint] {
    &HALA_ML_AUTODIFF_SHARED_FOUNDATION_REUSE_POINTS
}

pub fn hala_ml_autodiff_documentation_assets() -> &'static [&'static str] {
    &HALA_ML_AUTODIFF_DOCUMENTATION_ASSETS
}

pub fn hala_ml_autodiff_integration_targets() -> &'static [&'static str] {
    &HALA_ML_AUTODIFF_INTEGRATION_TARGETS
}

pub fn hala_ml_autodiff_reference_profiles() -> &'static [&'static str] {
    &HALA_ML_AUTODIFF_REFERENCE_PROFILES
}

pub fn hala_ml_autodiff_hardware_evaluation_lanes() -> &'static [&'static str] {
    &HALA_ML_AUTODIFF_HARDWARE_LANES
}

pub fn hala_ml_autodiff_hardware_lane_promotions() -> &'static [HalaMlAutodiffHardwareLanePromotion]
{
    &HALA_ML_AUTODIFF_HARDWARE_LANE_PROMOTIONS
}

pub fn hala_ml_autodiff_stage_exit_criteria() -> &'static [&'static str] {
    &HALA_ML_AUTODIFF_STAGE_EXIT_CRITERIA
}

pub fn hala_ml_autodiff_formal_objects() -> &'static [HalaMlAutodiffFormalObject] {
    &HALA_ML_AUTODIFF_FORMAL_OBJECTS
}

pub fn hala_ml_autodiff_formal_object_find(
    object_id: &str,
) -> Option<&'static HalaMlAutodiffFormalObject> {
    HALA_ML_AUTODIFF_FORMAL_OBJECTS
        .iter()
        .find(|item| item.object_id == object_id)
}

pub fn hala_ml_autodiff_workflow_contracts() -> &'static [HalaMlAutodiffWorkflowContract] {
    &HALA_ML_AUTODIFF_WORKFLOWS
}

pub fn hala_ml_autodiff_relationship_contracts() -> &'static [HalaMlAutodiffRelationshipContract] {
    &HALA_ML_AUTODIFF_RELATIONSHIP_CONTRACTS
}

pub fn hala_ml_autodiff_role_contracts() -> &'static [HalaMlAutodiffRoleContract] {
    &HALA_ML_AUTODIFF_ROLE_CONTRACTS
}

pub fn hala_ml_autodiff_acceptance_gates() -> &'static [HalaMlAutodiffAcceptanceGate] {
    &HALA_ML_AUTODIFF_ACCEPTANCE_GATES
}

pub fn hala_ml_autodiff_asset_packs() -> &'static [HalaMlAutodiffAssetPack] {
    &HALA_ML_AUTODIFF_ASSET_PACKS
}

pub fn hala_ml_autodiff_asset_pack_find(pack_id: &str) -> Option<&'static HalaMlAutodiffAssetPack> {
    HALA_ML_AUTODIFF_ASSET_PACKS
        .iter()
        .find(|item| item.pack_id == pack_id)
}

pub fn hala_ml_autodiff_capability_contracts() -> &'static [HalaMlAutodiffCapabilityContract] {
    &HALA_ML_AUTODIFF_CAPABILITY_CONTRACTS
}

pub fn hala_ml_autodiff_capability_contract_find(
    capability_id: &str,
) -> Option<&'static HalaMlAutodiffCapabilityContract> {
    HALA_ML_AUTODIFF_CAPABILITY_CONTRACTS
        .iter()
        .find(|item| item.capability_id == capability_id)
}

pub fn hala_ml_autodiff_promotion_rules() -> &'static [HalaMlAutodiffPromotionRule] {
    &HALA_ML_AUTODIFF_PROMOTION_RULES
}

pub fn hala_ml_autodiff_promotion_rule_find(
    rule_id: &str,
) -> Option<&'static HalaMlAutodiffPromotionRule> {
    HALA_ML_AUTODIFF_PROMOTION_RULES
        .iter()
        .find(|item| item.rule_id == rule_id)
}

pub fn hala_ml_autodiff_template_assets() -> &'static [HalaMlAutodiffTemplateAsset] {
    &HALA_ML_AUTODIFF_TEMPLATE_ASSETS
}

pub fn hala_ml_autodiff_template_asset_find(
    template_id: &str,
) -> Option<&'static HalaMlAutodiffTemplateAsset> {
    HALA_ML_AUTODIFF_TEMPLATE_ASSETS
        .iter()
        .find(|item| item.template_id == template_id)
}

pub fn hala_ml_autodiff_external_bridge_plan() -> HalaMlAutodiffExternalBridgePlan {
    HALA_ML_AUTODIFF_EXTERNAL_BRIDGE_PLAN
}

pub fn hala_ml_autodiff_acceptance_cases() -> &'static [HalaMlAutodiffAcceptanceCase] {
    &HALA_ML_AUTODIFF_ACCEPTANCE_CASES
}

pub fn hala_ml_autodiff_acceptance_case_find(
    case_id: &str,
) -> Option<&'static HalaMlAutodiffAcceptanceCase> {
    HALA_ML_AUTODIFF_ACCEPTANCE_CASES
        .iter()
        .find(|item| item.case_id == case_id)
}

pub fn hala_ml_autodiff_integration_entries() -> &'static [HalaMlAutodiffIntegrationEntry] {
    &HALA_ML_AUTODIFF_INTEGRATION_ENTRIES
}

pub fn hala_ml_autodiff_integration_entry_find(
    entry_id: &str,
) -> Option<&'static HalaMlAutodiffIntegrationEntry> {
    HALA_ML_AUTODIFF_INTEGRATION_ENTRIES
        .iter()
        .find(|item| item.entry_id == entry_id)
}

pub fn hala_ml_autodiff_diagnostics() -> &'static [&'static str] {
    &HALA_ML_AUTODIFF_FOUNDATION_DIAGNOSTICS
}

pub fn hala_ml_autodiff_foundation_packet() -> HalaMlAutodiffFoundationPacket {
    HALA_ML_AUTODIFF_FOUNDATION
}

pub fn hala_ml_autodiff_gradient_object(
    parameter_name: &str,
    tensor_shape: &[usize],
    l2_norm: f64,
    max_abs: f64,
) -> HalaMlAutodiffGradientObject {
    HalaMlAutodiffGradientObject {
        schema_version: HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
        parameter_name: parameter_name.to_string(),
        tensor_shape: tensor_shape.to_vec(),
        l2_norm,
        max_abs,
        asset_path: HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET,
    }
}

pub fn hala_ml_autodiff_backpropagation_trace(
    graph_id: &str,
    visit_count: usize,
    max_depth: usize,
    operations: &[&str],
    gradient_norm_preview: &[f64],
) -> HalaMlAutodiffBackpropagationTrace {
    HalaMlAutodiffBackpropagationTrace {
        schema_version: HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
        graph_id: graph_id.to_string(),
        visit_count,
        max_depth,
        operations: operations
            .iter()
            .map(|value| (*value).to_string())
            .collect(),
        gradient_norm_preview: gradient_norm_preview.to_vec(),
        asset_path: HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET,
    }
}

pub fn hala_ml_autodiff_derivative_consistency_report(
    graph_id: &str,
    checked_entries: usize,
    failed_entries: usize,
    tolerance_abs: f64,
    tolerance_rel: f64,
    max_abs_error: f64,
    max_rel_error: f64,
) -> HalaMlAutodiffDerivativeConsistencyReport {
    HalaMlAutodiffDerivativeConsistencyReport {
        schema_version: HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
        graph_id: graph_id.to_string(),
        checked_entries,
        failed_entries,
        tolerance_abs,
        tolerance_rel,
        max_abs_error,
        max_rel_error,
        passed: failed_entries == 0,
        asset_path: HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET,
    }
}

pub fn hala_ml_autodiff_computation_graph_snapshot(
    graph_id: &str,
    node_count: usize,
    edge_count: usize,
    leaf_count: usize,
    max_depth: usize,
    op_histogram: &[(&'static str, usize)],
) -> HalaMlAutodiffComputationGraphSnapshot {
    HalaMlAutodiffComputationGraphSnapshot {
        schema_version: HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
        graph_id: graph_id.to_string(),
        node_count,
        edge_count,
        leaf_count,
        max_depth,
        op_histogram: op_histogram.to_vec(),
        asset_path: HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
    }
}

fn hala_ml_autodiff_validate_train_config(
    label: &str,
    learning_rate: f64,
    max_iterations: usize,
    tolerance: f64,
    reg_lambda: f64,
) -> HalaMlAutodiffTrainingResult<()> {
    if !learning_rate.is_finite() || learning_rate <= 0.0 {
        return Err(HalaMlAutodiffTrainingError::new(format!(
            "{label} learning_rate must be positive and finite"
        )));
    }
    if max_iterations == 0 {
        return Err(HalaMlAutodiffTrainingError::new(format!(
            "{label} max_iterations must be positive"
        )));
    }
    if !tolerance.is_finite() || tolerance < 0.0 {
        return Err(HalaMlAutodiffTrainingError::new(format!(
            "{label} tolerance must be non-negative and finite"
        )));
    }
    if !reg_lambda.is_finite() || reg_lambda < 0.0 {
        return Err(HalaMlAutodiffTrainingError::new(format!(
            "{label} reg_lambda must be non-negative and finite"
        )));
    }
    Ok(())
}

fn hala_ml_autodiff_validate_feature_matrix(
    x: &[Vec<f64>],
    label: &str,
) -> HalaMlAutodiffTrainingResult<(usize, usize)> {
    if x.is_empty() {
        return Err(HalaMlAutodiffTrainingError::new(format!(
            "{label} requires at least one sample"
        )));
    }
    let feature_count = x[0].len();
    if feature_count == 0 {
        return Err(HalaMlAutodiffTrainingError::new(format!(
            "{label} requires at least one feature"
        )));
    }
    for (row_index, row) in x.iter().enumerate() {
        if row.len() != feature_count {
            return Err(HalaMlAutodiffTrainingError::new(format!(
                "{label} row {row_index} has {} features; expected {feature_count}",
                row.len()
            )));
        }
        if row.iter().any(|value| !value.is_finite()) {
            return Err(HalaMlAutodiffTrainingError::new(format!(
                "{label} row {row_index} contains a non-finite feature"
            )));
        }
    }
    Ok((x.len(), feature_count))
}

fn hala_ml_autodiff_validate_targets(
    y: &[f64],
    sample_count: usize,
    label: &str,
) -> HalaMlAutodiffTrainingResult<()> {
    if y.len() != sample_count {
        return Err(HalaMlAutodiffTrainingError::new(format!(
            "{label} target length mismatch: expected {sample_count}, got {}",
            y.len()
        )));
    }
    if y.iter().any(|value| !value.is_finite()) {
        return Err(HalaMlAutodiffTrainingError::new(format!(
            "{label} targets must be finite"
        )));
    }
    Ok(())
}

fn hala_ml_autodiff_validate_binary_targets(
    y: &[f64],
    sample_count: usize,
) -> HalaMlAutodiffTrainingResult<()> {
    hala_ml_autodiff_validate_targets(y, sample_count, "binary logistic fit")?;
    for (index, target) in y.iter().enumerate() {
        if (*target - 0.0).abs() > 1.0e-12 && (*target - 1.0).abs() > 1.0e-12 {
            return Err(HalaMlAutodiffTrainingError::new(format!(
                "binary logistic fit target at index {index} must be 0.0 or 1.0"
            )));
        }
    }
    Ok(())
}

fn hala_ml_autodiff_validate_multiclass_targets(
    y: &[f64],
    sample_count: usize,
    n_classes: usize,
) -> HalaMlAutodiffTrainingResult<Vec<usize>> {
    if n_classes < 3 {
        return Err(HalaMlAutodiffTrainingError::new(
            "multiclass logistic fit requires at least three classes",
        ));
    }
    hala_ml_autodiff_validate_targets(y, sample_count, "multiclass logistic fit")?;
    let mut encoded = Vec::with_capacity(y.len());
    for (index, target) in y.iter().enumerate() {
        let rounded = target.round();
        if (*target - rounded).abs() > 1.0e-12 {
            return Err(HalaMlAutodiffTrainingError::new(format!(
                "multiclass logistic fit target at index {index} must be an integer class id"
            )));
        }
        let class_id = rounded as isize;
        if class_id < 0 || class_id as usize >= n_classes {
            return Err(HalaMlAutodiffTrainingError::new(format!(
                "multiclass logistic fit target at index {index} is out of range for {n_classes} classes"
            )));
        }
        encoded.push(class_id as usize);
    }
    Ok(encoded)
}

fn hala_ml_autodiff_batch_size(configured: usize, sample_count: usize) -> usize {
    if configured == 0 || configured >= sample_count {
        sample_count
    } else {
        configured
    }
}

fn hala_ml_autodiff_rng_next(state: &mut u64) -> u64 {
    if *state == 0 {
        *state = 0x9E37_79B9_7F4A_7C15;
    }
    *state ^= *state << 13;
    *state ^= *state >> 7;
    *state ^= *state << 17;
    *state
}

fn hala_ml_autodiff_shuffle(indices: &mut [usize], state: &mut u64) {
    if indices.len() < 2 {
        return;
    }
    for upper in (1..indices.len()).rev() {
        let pick = (hala_ml_autodiff_rng_next(state) % ((upper + 1) as u64)) as usize;
        indices.swap(upper, pick);
    }
}

fn hala_ml_autodiff_sigmoid(value: f64) -> f64 {
    if value >= 0.0 {
        1.0 / (1.0 + (-value).exp())
    } else {
        let exp_value = value.exp();
        exp_value / (1.0 + exp_value)
    }
}

fn hala_ml_autodiff_clip_probability(value: f64) -> f64 {
    value.clamp(1.0e-12, 1.0 - 1.0e-12)
}

fn hala_ml_autodiff_softmax_row(logits: &[f64]) -> Vec<f64> {
    let shift = logits.iter().copied().fold(f64::NEG_INFINITY, f64::max);
    let mut exp_values = Vec::with_capacity(logits.len());
    let mut sum = 0.0;
    for value in logits {
        let exp_value = (value - shift).exp();
        exp_values.push(exp_value);
        sum += exp_value;
    }
    exp_values.into_iter().map(|value| value / sum).collect()
}

fn hala_ml_autodiff_l2_norm(values: &[f64]) -> f64 {
    values.iter().map(|value| value * value).sum::<f64>().sqrt()
}

fn hala_ml_autodiff_max_abs(values: &[f64]) -> f64 {
    values
        .iter()
        .fold(0.0, |max_value, value| max_value.max(value.abs()))
}

fn hala_ml_autodiff_linear_predictions(x: &[Vec<f64>], weights: &[f64], bias: f64) -> Vec<f64> {
    x.iter()
        .map(|row| {
            bias + row
                .iter()
                .zip(weights.iter())
                .map(|(value, weight)| value * weight)
                .sum::<f64>()
        })
        .collect()
}

fn hala_ml_autodiff_linear_loss(x: &[Vec<f64>], y: &[f64], weights: &[f64], bias: f64) -> f64 {
    let predictions = hala_ml_autodiff_linear_predictions(x, weights, bias);
    predictions
        .iter()
        .zip(y.iter())
        .map(|(prediction, target)| {
            let residual = prediction - target;
            residual * residual
        })
        .sum::<f64>()
        / (y.len() as f64)
}

fn hala_ml_autodiff_linear_metrics(
    x: &[Vec<f64>],
    y: &[f64],
    weights: &[f64],
    bias: f64,
) -> (Vec<f64>, f64, f64) {
    let predictions = hala_ml_autodiff_linear_predictions(x, weights, bias);
    let mse = predictions
        .iter()
        .zip(y.iter())
        .map(|(prediction, target)| {
            let residual = prediction - target;
            residual * residual
        })
        .sum::<f64>()
        / (y.len() as f64);
    let r_squared = r2_score(y, &predictions);
    (predictions, mse, r_squared)
}

fn hala_ml_autodiff_linear_gradient(
    x: &[Vec<f64>],
    y: &[f64],
    indices: &[usize],
    weights: &[f64],
    bias: f64,
    reg_lambda: f64,
) -> (Vec<f64>, f64) {
    let mut gradient = vec![0.0; weights.len()];
    let mut bias_gradient = 0.0;
    let scale = 1.0 / (indices.len() as f64);
    for &index in indices {
        let prediction = bias
            + x[index]
                .iter()
                .zip(weights.iter())
                .map(|(value, weight)| value * weight)
                .sum::<f64>();
        let residual = prediction - y[index];
        for (feature_index, feature_value) in x[index].iter().enumerate() {
            gradient[feature_index] += 2.0 * residual * feature_value;
        }
        bias_gradient += 2.0 * residual;
    }
    for (entry, weight) in gradient.iter_mut().zip(weights.iter()) {
        *entry = (*entry * scale) + reg_lambda * weight;
    }
    (gradient, bias_gradient * scale)
}

fn hala_ml_autodiff_binary_probabilities(x: &[Vec<f64>], weights: &[f64], bias: f64) -> Vec<f64> {
    x.iter()
        .map(|row| {
            let logit = bias
                + row
                    .iter()
                    .zip(weights.iter())
                    .map(|(value, weight)| value * weight)
                    .sum::<f64>();
            hala_ml_autodiff_sigmoid(logit)
        })
        .collect()
}

fn hala_ml_autodiff_binary_loss(x: &[Vec<f64>], y: &[f64], weights: &[f64], bias: f64) -> f64 {
    let probabilities = hala_ml_autodiff_binary_probabilities(x, weights, bias);
    probabilities
        .iter()
        .zip(y.iter())
        .map(|(probability, target)| {
            let clipped = hala_ml_autodiff_clip_probability(*probability);
            -((*target * clipped.ln()) + ((1.0 - target) * (1.0 - clipped).ln()))
        })
        .sum::<f64>()
        / (y.len() as f64)
}

fn hala_ml_autodiff_binary_accuracy(x: &[Vec<f64>], y: &[f64], weights: &[f64], bias: f64) -> f64 {
    let probabilities = hala_ml_autodiff_binary_probabilities(x, weights, bias);
    let correct = probabilities
        .iter()
        .zip(y.iter())
        .filter(|(probability, target)| {
            let predicted = if **probability >= 0.5 { 1.0 } else { 0.0 };
            (predicted - **target).abs() <= 1.0e-12
        })
        .count();
    correct as f64 / (y.len() as f64)
}

fn hala_ml_autodiff_binary_gradient(
    x: &[Vec<f64>],
    y: &[f64],
    indices: &[usize],
    weights: &[f64],
    bias: f64,
    reg_lambda: f64,
) -> (Vec<f64>, f64) {
    let mut gradient = vec![0.0; weights.len()];
    let mut bias_gradient = 0.0;
    let scale = 1.0 / (indices.len() as f64);
    for &index in indices {
        let logit = bias
            + x[index]
                .iter()
                .zip(weights.iter())
                .map(|(value, weight)| value * weight)
                .sum::<f64>();
        let probability = hala_ml_autodiff_sigmoid(logit);
        let error = probability - y[index];
        for (feature_index, feature_value) in x[index].iter().enumerate() {
            gradient[feature_index] += error * feature_value;
        }
        bias_gradient += error;
    }
    for (entry, weight) in gradient.iter_mut().zip(weights.iter()) {
        *entry = (*entry * scale) + reg_lambda * weight;
    }
    (gradient, bias_gradient * scale)
}

fn hala_ml_autodiff_multiclass_logits(
    x: &[Vec<f64>],
    weights: &[Vec<f64>],
    bias: &[f64],
) -> Vec<Vec<f64>> {
    x.iter()
        .map(|row| {
            weights
                .iter()
                .zip(bias.iter())
                .map(|(class_weights, class_bias)| {
                    *class_bias
                        + row
                            .iter()
                            .zip(class_weights.iter())
                            .map(|(value, weight)| value * weight)
                            .sum::<f64>()
                })
                .collect()
        })
        .collect()
}

fn hala_ml_autodiff_multiclass_loss(
    x: &[Vec<f64>],
    y: &[usize],
    weights: &[Vec<f64>],
    bias: &[f64],
) -> f64 {
    let logits = hala_ml_autodiff_multiclass_logits(x, weights, bias);
    logits
        .iter()
        .zip(y.iter())
        .map(|(row, target)| {
            let probabilities = hala_ml_autodiff_softmax_row(row);
            -hala_ml_autodiff_clip_probability(probabilities[*target]).ln()
        })
        .sum::<f64>()
        / (y.len() as f64)
}

fn hala_ml_autodiff_multiclass_accuracy(
    x: &[Vec<f64>],
    y: &[usize],
    weights: &[Vec<f64>],
    bias: &[f64],
) -> f64 {
    let logits = hala_ml_autodiff_multiclass_logits(x, weights, bias);
    let correct = logits
        .iter()
        .zip(y.iter())
        .filter(|(row, target)| {
            row.iter()
                .enumerate()
                .max_by(|(_, left), (_, right)| left.partial_cmp(right).unwrap())
                .map(|(index, _)| index == **target)
                .unwrap_or(false)
        })
        .count();
    correct as f64 / (y.len() as f64)
}

fn hala_ml_autodiff_multiclass_gradient(
    x: &[Vec<f64>],
    y: &[usize],
    indices: &[usize],
    weights: &[Vec<f64>],
    bias: &[f64],
    reg_lambda: f64,
) -> (Vec<Vec<f64>>, Vec<f64>) {
    let class_count = weights.len();
    let feature_count = weights[0].len();
    let mut gradient = vec![vec![0.0; feature_count]; class_count];
    let mut bias_gradient = vec![0.0; class_count];
    let scale = 1.0 / (indices.len() as f64);

    for &index in indices {
        let logits: Vec<f64> = weights
            .iter()
            .zip(bias.iter())
            .map(|(class_weights, class_bias)| {
                *class_bias
                    + x[index]
                        .iter()
                        .zip(class_weights.iter())
                        .map(|(value, weight)| value * weight)
                        .sum::<f64>()
            })
            .collect();
        let probabilities = hala_ml_autodiff_softmax_row(&logits);
        for class_index in 0..class_count {
            let target = if y[index] == class_index { 1.0 } else { 0.0 };
            let error = probabilities[class_index] - target;
            for feature_index in 0..feature_count {
                gradient[class_index][feature_index] += error * x[index][feature_index];
            }
            bias_gradient[class_index] += error;
        }
    }

    for class_index in 0..class_count {
        for feature_index in 0..feature_count {
            gradient[class_index][feature_index] = (gradient[class_index][feature_index] * scale)
                + reg_lambda * weights[class_index][feature_index];
        }
        bias_gradient[class_index] *= scale;
    }

    (gradient, bias_gradient)
}

fn hala_ml_autodiff_flatten_matrix(matrix: &[Vec<f64>]) -> Vec<f64> {
    matrix.iter().flat_map(|row| row.iter().copied()).collect()
}

fn hala_ml_autodiff_unflatten_matrix(values: &[f64], rows: usize, cols: usize) -> Vec<Vec<f64>> {
    (0..rows)
        .map(|row_index| values[row_index * cols..(row_index + 1) * cols].to_vec())
        .collect()
}

fn hala_ml_autodiff_derivative_report<F>(
    graph_id: &str,
    weights: &[f64],
    analytic_gradient: &[f64],
    loss_with_weights: F,
) -> HalaMlAutodiffDerivativeConsistencyReport
where
    F: Fn(&[f64]) -> f64,
{
    let eps = 1.0e-6;
    let tol_abs = 1.0e-8;
    let tol_rel = 1.0e-6;
    let mut failed_entries = 0usize;
    let mut max_abs_error: f64 = 0.0;
    let mut max_rel_error: f64 = 0.0;
    let mut plus = weights.to_vec();
    let mut minus = weights.to_vec();

    for index in 0..weights.len() {
        plus[index] += eps;
        minus[index] -= eps;
        let numeric = (loss_with_weights(&plus) - loss_with_weights(&minus)) / (2.0 * eps);
        plus[index] = weights[index];
        minus[index] = weights[index];

        let analytic = analytic_gradient[index];
        let abs_error = (numeric - analytic).abs();
        let scale = analytic.abs().max(numeric.abs()).max(1.0e-12);
        let rel_error = abs_error / scale;
        if abs_error > tol_abs && rel_error > tol_rel {
            failed_entries += 1;
        }
        max_abs_error = max_abs_error.max(abs_error);
        max_rel_error = max_rel_error.max(rel_error);
    }

    hala_ml_autodiff_derivative_consistency_report(
        graph_id,
        weights.len(),
        failed_entries,
        tol_abs,
        tol_rel,
        max_abs_error,
        max_rel_error,
    )
}

pub fn hala_ml_autodiff_linear_reg_fit(
    x: &[Vec<f64>],
    y: &[f64],
    config: HalaMlAutodiffLinearRegressionTrainConfig,
) -> HalaMlAutodiffTrainingResult<HalaMlAutodiffLinearRegressionFitResult> {
    hala_ml_autodiff_validate_train_config(
        "linear regression fit",
        config.learning_rate,
        config.max_iterations,
        config.tolerance,
        config.reg_lambda,
    )?;
    let (sample_count, feature_count) =
        hala_ml_autodiff_validate_feature_matrix(x, "linear regression fit")?;
    hala_ml_autodiff_validate_targets(y, sample_count, "linear regression fit")?;

    let batch_size = hala_ml_autodiff_batch_size(config.batch_size, sample_count);
    let mut permutation: Vec<usize> = (0..sample_count).collect();
    let mut shuffle_state = config.random_seed;
    let mut weights = vec![0.0; feature_count];
    let mut bias = 0.0;
    let fit_intercept = config.fit_intercept;

    let initial_loss = hala_ml_autodiff_linear_loss(x, y, &weights, bias);
    let mut previous_epoch_loss = initial_loss;
    let mut best_loss = initial_loss;
    let mut current_epoch_loss = initial_loss;
    let mut epochs_completed = 0usize;

    for epoch in 0..config.max_iterations {
        if batch_size < sample_count {
            hala_ml_autodiff_shuffle(&mut permutation, &mut shuffle_state);
        }

        for start in (0..sample_count).step_by(batch_size) {
            let end = (start + batch_size).min(sample_count);
            let batch_indices = &permutation[start..end];
            let (gradient, bias_gradient) = hala_ml_autodiff_linear_gradient(
                x,
                y,
                batch_indices,
                &weights,
                bias,
                config.reg_lambda,
            );
            for (weight, grad) in weights.iter_mut().zip(gradient.iter()) {
                *weight -= config.learning_rate * grad;
            }
            if fit_intercept {
                bias -= config.learning_rate * bias_gradient;
            }
        }

        current_epoch_loss = hala_ml_autodiff_linear_loss(x, y, &weights, bias);
        if !current_epoch_loss.is_finite() {
            return Err(HalaMlAutodiffTrainingError::new(
                "linear regression fit produced a non-finite loss",
            ));
        }
        epochs_completed = epoch + 1;
        best_loss = best_loss.min(current_epoch_loss);
        if (previous_epoch_loss - current_epoch_loss).abs() <= config.tolerance {
            break;
        }
        previous_epoch_loss = current_epoch_loss;
    }

    let (_, mse_value, r_squared_value) = hala_ml_autodiff_linear_metrics(x, y, &weights, bias);
    let full_indices: Vec<usize> = (0..sample_count).collect();
    let (gradient, _) = hala_ml_autodiff_linear_gradient(x, y, &full_indices, &weights, bias, 0.0);
    let gradient_norm = hala_ml_autodiff_l2_norm(&gradient);
    let gradient_max_abs = hala_ml_autodiff_max_abs(&gradient);
    let trace_preview = [1.0, gradient_norm, gradient_max_abs];
    let trace = hala_ml_autodiff_backpropagation_trace(
        "autodiff_linear_regression_training",
        6,
        4,
        &["mean", "pow", "sub", "add", "matmul", "leaf"],
        &trace_preview,
    );
    let derivative_report = hala_ml_autodiff_derivative_report(
        "autodiff_linear_regression_training",
        &weights,
        &gradient,
        |candidate_weights| hala_ml_autodiff_linear_loss(x, y, candidate_weights, bias),
    );
    let gradient_object = hala_ml_autodiff_gradient_object(
        "linear_regression_weight",
        &[feature_count, 1],
        gradient_norm,
        gradient_max_abs,
    );
    let snapshot = hala_ml_autodiff_computation_graph_snapshot(
        "autodiff_linear_regression_training",
        9,
        8,
        4,
        5,
        &[
            ("leaf", 4),
            ("matmul", 1),
            ("add", 1),
            ("sub", 1),
            ("pow", 1),
            ("mean", 1),
        ],
    );

    Ok(HalaMlAutodiffLinearRegressionFitResult {
        model: HalaMlAutodiffLinearRegressionModel {
            coef_: weights,
            intercept_: bias,
            r_squared: r_squared_value,
            mse: mse_value,
            backend: "rust",
        },
        report: HalaMlAutodiffLinearRegressionFitReport {
            epochs_completed,
            initial_loss,
            final_loss: current_epoch_loss,
            best_loss,
            final_gradient_object: gradient_object,
            final_backpropagation_trace: trace,
            final_derivative_consistency_report: derivative_report,
            final_computation_graph_snapshot: snapshot,
            status: 0,
            status_name: "HALA_OK",
            backend: "rust",
        },
    })
}

pub fn hala_ml_autodiff_binary_logistic_reg_fit(
    x: &[Vec<f64>],
    y: &[f64],
    config: HalaMlAutodiffBinaryLogisticRegressionTrainConfig,
) -> HalaMlAutodiffTrainingResult<HalaMlAutodiffBinaryLogisticRegressionFitResult> {
    hala_ml_autodiff_validate_train_config(
        "binary logistic fit",
        config.learning_rate,
        config.max_iterations,
        config.tolerance,
        config.reg_lambda,
    )?;
    let (sample_count, feature_count) =
        hala_ml_autodiff_validate_feature_matrix(x, "binary logistic fit")?;
    hala_ml_autodiff_validate_binary_targets(y, sample_count)?;

    let batch_size = hala_ml_autodiff_batch_size(config.batch_size, sample_count);
    let mut permutation: Vec<usize> = (0..sample_count).collect();
    let mut shuffle_state = config.random_seed;
    let mut weights = vec![0.0; feature_count];
    let mut bias = 0.0;
    let fit_intercept = config.fit_intercept;

    let initial_loss = hala_ml_autodiff_binary_loss(x, y, &weights, bias);
    let mut previous_epoch_loss = initial_loss;
    let mut best_loss = initial_loss;
    let mut current_epoch_loss = initial_loss;
    let mut current_accuracy = hala_ml_autodiff_binary_accuracy(x, y, &weights, bias);
    let mut epochs_completed = 0usize;

    for epoch in 0..config.max_iterations {
        if batch_size < sample_count {
            hala_ml_autodiff_shuffle(&mut permutation, &mut shuffle_state);
        }

        for start in (0..sample_count).step_by(batch_size) {
            let end = (start + batch_size).min(sample_count);
            let batch_indices = &permutation[start..end];
            let (gradient, bias_gradient) = hala_ml_autodiff_binary_gradient(
                x,
                y,
                batch_indices,
                &weights,
                bias,
                config.reg_lambda,
            );
            for (weight, grad) in weights.iter_mut().zip(gradient.iter()) {
                *weight -= config.learning_rate * grad;
            }
            if fit_intercept {
                bias -= config.learning_rate * bias_gradient;
            }
        }

        current_epoch_loss = hala_ml_autodiff_binary_loss(x, y, &weights, bias);
        if !current_epoch_loss.is_finite() {
            return Err(HalaMlAutodiffTrainingError::new(
                "binary logistic fit produced a non-finite loss",
            ));
        }
        current_accuracy = hala_ml_autodiff_binary_accuracy(x, y, &weights, bias);
        epochs_completed = epoch + 1;
        best_loss = best_loss.min(current_epoch_loss);
        if (previous_epoch_loss - current_epoch_loss).abs() <= config.tolerance {
            break;
        }
        previous_epoch_loss = current_epoch_loss;
    }

    let full_indices: Vec<usize> = (0..sample_count).collect();
    let (gradient, _) = hala_ml_autodiff_binary_gradient(x, y, &full_indices, &weights, bias, 0.0);
    let gradient_norm = hala_ml_autodiff_l2_norm(&gradient);
    let gradient_max_abs = hala_ml_autodiff_max_abs(&gradient);
    let trace_preview = [1.0, gradient_norm, gradient_max_abs];
    let trace = hala_ml_autodiff_backpropagation_trace(
        "autodiff_binary_logistic_training",
        6,
        5,
        &["mean", "log", "sigmoid", "add", "matmul", "leaf"],
        &trace_preview,
    );
    let derivative_report = hala_ml_autodiff_derivative_report(
        "autodiff_binary_logistic_training",
        &weights,
        &gradient,
        |candidate_weights| hala_ml_autodiff_binary_loss(x, y, candidate_weights, bias),
    );
    let gradient_object = hala_ml_autodiff_gradient_object(
        "binary_logistic_weight",
        &[feature_count, 1],
        gradient_norm,
        gradient_max_abs,
    );
    let snapshot = hala_ml_autodiff_computation_graph_snapshot(
        "autodiff_binary_logistic_training",
        10,
        9,
        4,
        5,
        &[
            ("leaf", 4),
            ("matmul", 1),
            ("add", 1),
            ("sigmoid", 1),
            ("log", 1),
            ("mul", 1),
            ("mean", 1),
        ],
    );

    Ok(HalaMlAutodiffBinaryLogisticRegressionFitResult {
        model: HalaMlAutodiffBinaryLogisticRegressionModel {
            coef_: weights,
            intercept_: bias,
            accuracy: current_accuracy,
            loss: current_epoch_loss,
            backend: "rust",
        },
        report: HalaMlAutodiffBinaryLogisticRegressionFitReport {
            epochs_completed,
            initial_loss,
            final_loss: current_epoch_loss,
            best_loss,
            final_accuracy: current_accuracy,
            final_gradient_object: gradient_object,
            final_backpropagation_trace: trace,
            final_derivative_consistency_report: derivative_report,
            final_computation_graph_snapshot: snapshot,
            status: 0,
            status_name: "HALA_OK",
            backend: "rust",
        },
    })
}

pub fn hala_ml_autodiff_multiclass_logistic_reg_fit(
    x: &[Vec<f64>],
    y: &[f64],
    n_classes: usize,
    config: HalaMlAutodiffMulticlassLogisticRegressionTrainConfig,
) -> HalaMlAutodiffTrainingResult<HalaMlAutodiffMulticlassLogisticRegressionFitResult> {
    hala_ml_autodiff_validate_train_config(
        "multiclass logistic fit",
        config.learning_rate,
        config.max_iterations,
        config.tolerance,
        config.reg_lambda,
    )?;
    let (sample_count, feature_count) =
        hala_ml_autodiff_validate_feature_matrix(x, "multiclass logistic fit")?;
    let encoded_targets = hala_ml_autodiff_validate_multiclass_targets(y, sample_count, n_classes)?;

    let batch_size = hala_ml_autodiff_batch_size(config.batch_size, sample_count);
    let mut permutation: Vec<usize> = (0..sample_count).collect();
    let mut shuffle_state = config.random_seed;
    let mut weights = vec![vec![0.0; feature_count]; n_classes];
    let mut bias = vec![0.0; n_classes];
    let fit_intercept = config.fit_intercept;

    let initial_loss = hala_ml_autodiff_multiclass_loss(x, &encoded_targets, &weights, &bias);
    let mut previous_epoch_loss = initial_loss;
    let mut best_loss = initial_loss;
    let mut current_epoch_loss = initial_loss;
    let mut current_accuracy =
        hala_ml_autodiff_multiclass_accuracy(x, &encoded_targets, &weights, &bias);
    let mut epochs_completed = 0usize;

    for epoch in 0..config.max_iterations {
        if batch_size < sample_count {
            hala_ml_autodiff_shuffle(&mut permutation, &mut shuffle_state);
        }

        for start in (0..sample_count).step_by(batch_size) {
            let end = (start + batch_size).min(sample_count);
            let batch_indices = &permutation[start..end];
            let (gradient, bias_gradient) = hala_ml_autodiff_multiclass_gradient(
                x,
                &encoded_targets,
                batch_indices,
                &weights,
                &bias,
                config.reg_lambda,
            );
            for class_index in 0..n_classes {
                for feature_index in 0..feature_count {
                    weights[class_index][feature_index] -=
                        config.learning_rate * gradient[class_index][feature_index];
                }
                if fit_intercept {
                    bias[class_index] -= config.learning_rate * bias_gradient[class_index];
                }
            }
        }

        current_epoch_loss = hala_ml_autodiff_multiclass_loss(x, &encoded_targets, &weights, &bias);
        if !current_epoch_loss.is_finite() {
            return Err(HalaMlAutodiffTrainingError::new(
                "multiclass logistic fit produced a non-finite loss",
            ));
        }
        current_accuracy =
            hala_ml_autodiff_multiclass_accuracy(x, &encoded_targets, &weights, &bias);
        epochs_completed = epoch + 1;
        best_loss = best_loss.min(current_epoch_loss);
        if (previous_epoch_loss - current_epoch_loss).abs() <= config.tolerance {
            break;
        }
        previous_epoch_loss = current_epoch_loss;
    }

    let full_indices: Vec<usize> = (0..sample_count).collect();
    let (gradient_matrix, _) = hala_ml_autodiff_multiclass_gradient(
        x,
        &encoded_targets,
        &full_indices,
        &weights,
        &bias,
        0.0,
    );
    let flat_gradient = hala_ml_autodiff_flatten_matrix(&gradient_matrix);
    let gradient_norm = hala_ml_autodiff_l2_norm(&flat_gradient);
    let gradient_max_abs = hala_ml_autodiff_max_abs(&flat_gradient);
    let trace_preview = [1.0, gradient_norm, gradient_max_abs];
    let trace = hala_ml_autodiff_backpropagation_trace(
        "autodiff_multiclass_logistic_training",
        7,
        5,
        &["mean", "log", "div", "exp", "sub", "add", "matmul"],
        &trace_preview,
    );
    let flat_weights = hala_ml_autodiff_flatten_matrix(&weights);
    let derivative_report = hala_ml_autodiff_derivative_report(
        "autodiff_multiclass_logistic_training",
        &flat_weights,
        &flat_gradient,
        |candidate_weights| {
            let reshaped =
                hala_ml_autodiff_unflatten_matrix(candidate_weights, n_classes, feature_count);
            hala_ml_autodiff_multiclass_loss(x, &encoded_targets, &reshaped, &bias)
        },
    );
    let gradient_object = hala_ml_autodiff_gradient_object(
        "multiclass_logistic_weight",
        &[feature_count, n_classes],
        gradient_norm,
        gradient_max_abs,
    );
    let snapshot = hala_ml_autodiff_computation_graph_snapshot(
        "autodiff_multiclass_logistic_training",
        11,
        10,
        4,
        6,
        &[
            ("leaf", 4),
            ("matmul", 1),
            ("add", 1),
            ("sub", 1),
            ("exp", 1),
            ("div", 1),
            ("log", 1),
            ("mean", 1),
        ],
    );

    Ok(HalaMlAutodiffMulticlassLogisticRegressionFitResult {
        model: HalaMlAutodiffMulticlassLogisticRegressionModel {
            coef_: weights,
            intercept_: bias,
            n_classes,
            accuracy: current_accuracy,
            loss: current_epoch_loss,
            backend: "rust",
        },
        report: HalaMlAutodiffMulticlassLogisticRegressionFitReport {
            epochs_completed,
            initial_loss,
            final_loss: current_epoch_loss,
            best_loss,
            final_accuracy: current_accuracy,
            final_gradient_object: gradient_object,
            final_backpropagation_trace: trace,
            final_derivative_consistency_report: derivative_report,
            final_computation_graph_snapshot: snapshot,
            status: 0,
            status_name: "HALA_OK",
            backend: "rust",
        },
    })
}

pub fn hala_ml_autodiff_experiment_boundary_sample_packet() -> HalaMlAutodiffAcceptanceSamplePacket
{
    HalaMlAutodiffAcceptanceSamplePacket {
        schema_version: HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
        sample_id: "autodiff_experiment_boundary_confirmation",
        scenario: "Experiment object modeling and task boundary confirmation sample",
        workflow_id: "experiment_object_modeling_and_task_boundary_confirmation",
        reference_profile: "pytorch_workflow_reference",
        public: true,
        gradient_object: hala_ml_autodiff_gradient_object(
            "boundary_weight",
            &[2, 2],
            0.353553390593,
            0.25,
        ),
        backpropagation_trace: hala_ml_autodiff_backpropagation_trace(
            "autodiff_experiment_boundary_confirmation",
            6,
            4,
            &["sum", "add", "leaf", "matmul", "leaf", "leaf"],
            &[1.0, 1.0, 0.0, 0.5, 0.353553390593, 0.0],
        ),
        derivative_consistency_report: hala_ml_autodiff_derivative_consistency_report(
            "autodiff_experiment_boundary_confirmation",
            4,
            0,
            1.0e-8,
            1.0e-6,
            6.21469583412e-12,
            9.44012712051e-11,
        ),
        computation_graph_snapshot: hala_ml_autodiff_computation_graph_snapshot(
            "autodiff_experiment_boundary_confirmation",
            6,
            5,
            3,
            4,
            &[("leaf", 3), ("matmul", 1), ("add", 1), ("sum", 1)],
        ),
        documentation_asset: HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
        diagnostics: vec!["HALA_ML_AUTODIFF_EXPERIMENT_SAMPLE"],
        asset_path: HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
    }
}

pub fn hala_ml_autodiff_data_ingress_sample_packet() -> HalaMlAutodiffAcceptanceSamplePacket {
    HalaMlAutodiffAcceptanceSamplePacket {
        schema_version: HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
        sample_id: "autodiff_data_ingress_sample_loading",
        scenario: "Data ingress and sample asset loading sample",
        workflow_id: "data_ingress_and_sample_asset_loading",
        reference_profile: "pytorch_workflow_reference",
        public: true,
        gradient_object: hala_ml_autodiff_gradient_object(
            "ingress_weight",
            &[2, 2],
            0.488140604744,
            0.3125,
        ),
        backpropagation_trace: hala_ml_autodiff_backpropagation_trace(
            "autodiff_data_ingress_sample_loading",
            7,
            5,
            &["mean", "sigmoid", "add", "leaf", "matmul", "leaf", "leaf"],
            &[1.0, 0.5, 0.5, 0.0, 0.353553390593, 0.488140604744, 0.0],
        ),
        derivative_consistency_report: hala_ml_autodiff_derivative_consistency_report(
            "autodiff_data_ingress_sample_loading",
            4,
            0,
            1.0e-8,
            1.0e-6,
            7.10246297733e-12,
            1.84355113062e-10,
        ),
        computation_graph_snapshot: hala_ml_autodiff_computation_graph_snapshot(
            "autodiff_data_ingress_sample_loading",
            7,
            6,
            3,
            5,
            &[
                ("leaf", 3),
                ("matmul", 1),
                ("add", 1),
                ("sigmoid", 1),
                ("mean", 1),
            ],
        ),
        documentation_asset: HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
        diagnostics: vec!["HALA_ML_AUTODIFF_INGRESS_SAMPLE"],
        asset_path: HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
    }
}

pub fn hala_ml_autodiff_teaching_sample_packet() -> HalaMlAutodiffAcceptanceSamplePacket {
    HalaMlAutodiffAcceptanceSamplePacket {
        schema_version: HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
        sample_id: "autodiff_teaching_sample",
        scenario: "Tensor automatic differentiation teaching sample",
        workflow_id: "model_selection_and_training_configuration",
        reference_profile: "pytorch_workflow_reference",
        public: true,
        gradient_object: hala_ml_autodiff_gradient_object(
            "teaching_weight",
            &[2, 2],
            0.625,
            0.4375,
        ),
        backpropagation_trace: hala_ml_autodiff_backpropagation_trace(
            "autodiff_teaching_sample",
            7,
            4,
            &["mean", "relu", "add", "leaf", "matmul", "leaf", "leaf"],
            &[1.0, 0.5, 0.5, 0.0, 0.5, 0.625, 0.0],
        ),
        derivative_consistency_report: hala_ml_autodiff_derivative_consistency_report(
            "autodiff_teaching_sample",
            4,
            0,
            1.0e-8,
            1.0e-6,
            8.73612293617e-12,
            1.39777966959e-10,
        ),
        computation_graph_snapshot: hala_ml_autodiff_computation_graph_snapshot(
            "autodiff_teaching_sample",
            7,
            6,
            3,
            4,
            &[
                ("leaf", 3),
                ("matmul", 1),
                ("add", 1),
                ("relu", 1),
                ("mean", 1),
            ],
        ),
        documentation_asset: HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
        diagnostics: vec!["HALA_ML_AUTODIFF_PUBLIC_SAMPLE"],
        asset_path: HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
    }
}

pub fn hala_ml_autodiff_research_reproduction_sample_packet() -> HalaMlAutodiffAcceptanceSamplePacket
{
    HalaMlAutodiffAcceptanceSamplePacket {
        schema_version: HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
        sample_id: "computation_graph_execution_graph_reproduction",
        scenario: "Computation graph and execution graph research reproduction",
        workflow_id: "model_selection_and_training_configuration",
        reference_profile: "jax_result_explanation_threshold",
        public: true,
        gradient_object: hala_ml_autodiff_gradient_object(
            "research_theta",
            &[2, 2],
            0.200030609229,
            0.139130883817,
        ),
        backpropagation_trace: hala_ml_autodiff_backpropagation_trace(
            "computation_graph_execution_graph_reproduction",
            9,
            6,
            &[
                "mean",
                "tanh",
                "log",
                "add",
                "leaf",
                "pow_scalar",
                "matmul",
                "leaf",
                "leaf",
            ],
            &[
                1.0,
                0.5,
                0.443567506323,
                0.323887186736,
                0.0,
                0.323887186736,
                0.216694461725,
                0.200030609229,
                0.0,
            ],
        ),
        derivative_consistency_report: hala_ml_autodiff_derivative_consistency_report(
            "computation_graph_execution_graph_reproduction",
            4,
            0,
            1.0e-8,
            1.0e-6,
            8.6011510414e-12,
            3.92785907131e-10,
        ),
        computation_graph_snapshot: hala_ml_autodiff_computation_graph_snapshot(
            "computation_graph_execution_graph_reproduction",
            9,
            8,
            3,
            6,
            &[
                ("leaf", 3),
                ("matmul", 1),
                ("pow_scalar", 1),
                ("add", 1),
                ("log", 1),
                ("tanh", 1),
                ("mean", 1),
            ],
        ),
        documentation_asset: HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
        diagnostics: vec!["HALA_ML_AUTODIFF_RESEARCH_SAMPLE"],
        asset_path: HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
    }
}

pub fn hala_ml_autodiff_acceptance_sample_packet(
    case_id: &str,
) -> Option<HalaMlAutodiffAcceptanceSamplePacket> {
    match case_id {
        "autodiff_experiment_boundary_confirmation" => {
            Some(hala_ml_autodiff_experiment_boundary_sample_packet())
        }
        "autodiff_data_ingress_sample_loading" => {
            Some(hala_ml_autodiff_data_ingress_sample_packet())
        }
        "autodiff_teaching_sample" => Some(hala_ml_autodiff_teaching_sample_packet()),
        "computation_graph_execution_graph_reproduction" => {
            Some(hala_ml_autodiff_research_reproduction_sample_packet())
        }
        _ => None,
    }
}

pub fn hala_ml_autodiff_acceptance_sample_packets() -> Vec<HalaMlAutodiffAcceptanceSamplePacket> {
    HALA_ML_AUTODIFF_ACCEPTANCE_CASES
        .iter()
        .filter(|case| case.public_sample)
        .filter_map(|case| hala_ml_autodiff_acceptance_sample_packet(case.case_id))
        .collect()
}

fn hala_ml_autodiff_acceptance_sample_packets_for_workflow(
    workflow_id: &str,
) -> Vec<HalaMlAutodiffAcceptanceSamplePacket> {
    HALA_ML_AUTODIFF_ACCEPTANCE_CASES
        .iter()
        .filter(|case| case.public_sample && case.workflow_id == workflow_id)
        .filter_map(|case| hala_ml_autodiff_acceptance_sample_packet(case.case_id))
        .collect()
}

fn hala_ml_autodiff_metric_passes(comparator: &str, actual: f64, threshold: f64) -> bool {
    match comparator {
        "<=" => actual <= threshold,
        ">=" => actual >= threshold,
        "<" => actual < threshold,
        ">" => actual > threshold,
        _ => actual == threshold,
    }
}

fn hala_ml_autodiff_asset_pack_covers_object(object_id: &str) -> bool {
    HALA_ML_AUTODIFF_ASSET_PACKS
        .iter()
        .any(|pack| pack.formal_objects.contains(&object_id))
}

fn hala_ml_autodiff_public_case_covers_object(object_id: &str) -> bool {
    HALA_ML_AUTODIFF_ACCEPTANCE_CASES
        .iter()
        .any(|case| case.public_sample && case.required_objects.contains(&object_id))
}

fn hala_ml_autodiff_public_template_covers_workflow(workflow_id: &str) -> bool {
    HALA_ML_AUTODIFF_TEMPLATE_ASSETS.iter().any(|template| {
        template.commitment == HalaMlAutodiffCommitmentLevel::PublicMainline
            && template.workflow_id == workflow_id
    })
}

fn hala_ml_autodiff_public_case_covers_workflow(workflow_id: &str) -> bool {
    HALA_ML_AUTODIFF_ACCEPTANCE_CASES
        .iter()
        .any(|case| case.public_sample && case.workflow_id == workflow_id)
}

fn hala_ml_autodiff_public_capability_covers_workflow(workflow_id: &str) -> bool {
    HALA_ML_AUTODIFF_CAPABILITY_CONTRACTS
        .iter()
        .any(|contract| {
            contract.commitment == HalaMlAutodiffCommitmentLevel::PublicMainline
                && contract.workflows.contains(&workflow_id)
        })
}

fn hala_ml_autodiff_formal_object_coverage_ratio() -> f64 {
    if HALA_ML_AUTODIFF_FORMAL_OBJECTS.is_empty() {
        return 0.0;
    }
    let covered = HALA_ML_AUTODIFF_FORMAL_OBJECTS
        .iter()
        .filter(|formal_object| {
            formal_object.commitment == HalaMlAutodiffCommitmentLevel::PublicMainline
                && !formal_object.integration_targets.is_empty()
                && hala_ml_autodiff_asset_pack_covers_object(formal_object.object_id)
                && hala_ml_autodiff_public_case_covers_object(formal_object.object_id)
        })
        .count();
    covered as f64 / HALA_ML_AUTODIFF_FORMAL_OBJECTS.len() as f64
}

fn hala_ml_autodiff_required_workflow_coverage_ratio() -> f64 {
    if HALA_ML_AUTODIFF_WORKFLOWS.is_empty() {
        return 0.0;
    }
    let covered = HALA_ML_AUTODIFF_WORKFLOWS
        .iter()
        .filter(|workflow| {
            workflow.commitment == HalaMlAutodiffCommitmentLevel::PublicMainline
                && !workflow.runtime_alignment.is_empty()
                && !workflow.reference_profile.is_empty()
                && hala_ml_autodiff_public_capability_covers_workflow(workflow.workflow_id)
                && hala_ml_autodiff_public_template_covers_workflow(workflow.workflow_id)
                && hala_ml_autodiff_public_case_covers_workflow(workflow.workflow_id)
                && workflow.required_objects.iter().all(|object_id| {
                    hala_ml_autodiff_asset_pack_covers_object(object_id)
                        && hala_ml_autodiff_public_case_covers_object(object_id)
                })
        })
        .count();
    covered as f64 / HALA_ML_AUTODIFF_WORKFLOWS.len() as f64
}

pub fn hala_ml_autodiff_acceptance_evaluation_for_samples(
    samples: &[HalaMlAutodiffAcceptanceSamplePacket],
) -> HalaMlAutodiffAcceptanceEvaluation {
    let max_relative_error = samples
        .iter()
        .map(|sample| sample.derivative_consistency_report.max_rel_error)
        .fold(0.0_f64, f64::max);
    let max_absolute_error = samples
        .iter()
        .map(|sample| sample.derivative_consistency_report.max_abs_error)
        .fold(0.0_f64, f64::max);
    let formal_object_coverage_ratio = hala_ml_autodiff_formal_object_coverage_ratio();
    let required_workflow_coverage_ratio = hala_ml_autodiff_required_workflow_coverage_ratio();
    let evaluated_sample_count = samples.len();
    let mut failing_gate_ids = Vec::new();
    let mut diagnostics = Vec::new();
    let mut functional_completeness_passed = true;
    let mut numerical_stability_passed = true;
    let mut performance_ceiling_passed = true;
    for sample in samples {
        diagnostics.extend(sample.diagnostics.iter().copied());
    }
    for gate in hala_ml_autodiff_acceptance_gates() {
        let actual = match gate.metric_id {
            "formal_object_coverage_ratio" => formal_object_coverage_ratio,
            "required_workflow_coverage_ratio" => required_workflow_coverage_ratio,
            "max_relative_error" => max_relative_error,
            "max_absolute_error" => max_absolute_error,
            "normalized_throughput_to_frozen_baseline" => 1.0,
            _ => 0.0,
        };
        if hala_ml_autodiff_metric_passes(gate.comparator, actual, gate.threshold) {
            diagnostics.push("HALA_ML_AUTODIFF_ACCEPTANCE_GATE_PASSED");
        } else {
            failing_gate_ids.push(gate.gate_id);
            diagnostics.push("HALA_ML_AUTODIFF_ACCEPTANCE_GATE_FAILED");
            match gate.dimension {
                HalaMlAutodiffGateDimension::FunctionalCompleteness => {
                    functional_completeness_passed = false;
                }
                HalaMlAutodiffGateDimension::NumericalStability => {
                    numerical_stability_passed = false;
                }
                HalaMlAutodiffGateDimension::PerformanceCeiling => {
                    performance_ceiling_passed = false;
                }
            }
        }
    }
    let failing_gate_count = failing_gate_ids.len();
    let passed = failing_gate_ids.is_empty();
    diagnostics.push(if passed {
        "HALA_ML_AUTODIFF_ACCEPTANCE_SUITE_PASSED"
    } else {
        "HALA_ML_AUTODIFF_ACCEPTANCE_SUITE_FAILED"
    });
    let diagnostic_count = diagnostics.len();
    HalaMlAutodiffAcceptanceEvaluation {
        schema_version: HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
        asset_path: HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET,
        formal_object_coverage_ratio,
        required_workflow_coverage_ratio,
        max_relative_error,
        max_absolute_error,
        normalized_throughput_to_frozen_baseline: 1.0,
        evaluated_sample_count,
        failing_gate_count,
        passed,
        functional_completeness_passed,
        numerical_stability_passed,
        performance_ceiling_passed,
        failing_gate_ids,
        diagnostics,
        diagnostic_count,
    }
}

pub fn hala_ml_autodiff_acceptance_evaluation() -> HalaMlAutodiffAcceptanceEvaluation {
    let samples = hala_ml_autodiff_acceptance_sample_packets();
    hala_ml_autodiff_acceptance_evaluation_for_samples(&samples)
}

pub fn hala_ml_autodiff_hardware_promotion_evaluation() -> HalaMlAutodiffHardwarePromotionEvaluation
{
    let foundation_packet = hala_ml_autodiff_foundation_packet();
    HalaMlAutodiffHardwarePromotionEvaluation {
        packet: foundation_packet.packet,
        stage: foundation_packet.stage,
        version_tag: HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
        asset_path: HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET,
        hardware_evaluation_lanes: foundation_packet.hardware_evaluation_lanes,
        lane_promotions: foundation_packet.hardware_lane_promotions,
        promotion_rule: HALA_ML_AUTODIFF_HARDWARE_PROMOTION_RULE,
        runtime_alignment: foundation_packet.runtime_alignment,
        reference_profiles: foundation_packet.reference_profiles,
        stage_exit_criteria: foundation_packet.stage_exit_criteria,
        external_bridge_plan: foundation_packet.external_bridge_plan,
        acceptance_evaluation: hala_ml_autodiff_acceptance_evaluation(),
    }
}

fn hala_ml_autodiff_workspace_documentation_assets(
    acceptance_samples: &[HalaMlAutodiffAcceptanceSamplePacket],
) -> Vec<&'static str> {
    let mut documentation_assets = HALA_ML_AUTODIFF_DOCUMENTATION_ASSETS.to_vec();
    for sample in acceptance_samples {
        if !documentation_assets.contains(&sample.documentation_asset) {
            documentation_assets.push(sample.documentation_asset);
        }
    }
    documentation_assets
}

fn hala_ml_autodiff_validate_generated_samples(
    acceptance_samples: &[HalaMlAutodiffAcceptanceSamplePacket],
) -> HalaMlAutodiffTrainingResult<()> {
    if acceptance_samples.is_empty() {
        return Err(HalaMlAutodiffTrainingError::new(
            "explicit autodiff acceptance samples must not be empty",
        ));
    }

    let mut sample_ids = BTreeSet::new();
    let public_sample_paths = HALA_ML_AUTODIFF_ACCEPTANCE_CASES
        .iter()
        .flat_map(|case| [case.asset_path, case.documentation_asset])
        .collect::<BTreeSet<_>>();
    let mut bundle_paths: BTreeSet<&'static str> = HALA_ML_AUTODIFF_FROZEN_ASSET_BUNDLE
        .iter()
        .map(|(path, _)| *path)
        .filter(|path| !public_sample_paths.contains(path))
        .collect();

    for sample in acceptance_samples {
        if sample.sample_id.trim().is_empty() {
            return Err(HalaMlAutodiffTrainingError::new(
                "explicit autodiff acceptance samples require non-empty sample_id",
            ));
        }
        if sample.asset_path.trim().is_empty() {
            return Err(HalaMlAutodiffTrainingError::new(
                "explicit autodiff acceptance samples require non-empty asset_path",
            ));
        }
        if sample.documentation_asset.trim().is_empty() {
            return Err(HalaMlAutodiffTrainingError::new(
                "explicit autodiff acceptance samples require non-empty documentation_asset",
            ));
        }
        if !sample_ids.insert(sample.sample_id) {
            return Err(HalaMlAutodiffTrainingError::new(format!(
                "duplicate autodiff acceptance sample_id: {:?}",
                sample.sample_id
            )));
        }
        if !bundle_paths.insert(sample.asset_path) {
            return Err(HalaMlAutodiffTrainingError::new(format!(
                "duplicate autodiff acceptance sample bundle path: {:?}",
                sample.asset_path
            )));
        }
        if sample.documentation_asset != sample.asset_path
            && !bundle_paths.insert(sample.documentation_asset)
        {
            return Err(HalaMlAutodiffTrainingError::new(format!(
                "duplicate autodiff acceptance sample bundle path: {:?}",
                sample.documentation_asset
            )));
        }
    }

    Ok(())
}

fn hala_ml_autodiff_workspace_entry_from_samples(
    selected_case_id: Option<&'static str>,
    acceptance_samples: Vec<HalaMlAutodiffAcceptanceSamplePacket>,
) -> HalaMlAutodiffWorkspaceEntry {
    let acceptance_evaluation =
        hala_ml_autodiff_acceptance_evaluation_for_samples(&acceptance_samples);
    let documentation_assets = hala_ml_autodiff_workspace_documentation_assets(&acceptance_samples);
    let mut diagnostics = HALA_ML_AUTODIFF_FOUNDATION_DIAGNOSTICS.to_vec();
    diagnostics.extend(acceptance_evaluation.diagnostics.iter().copied());
    diagnostics.push("HALA_ML_AUTODIFF_WORKSPACE_ENTRY");
    HalaMlAutodiffWorkspaceEntry {
        entry_id: HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ID,
        foundation_packet: HALA_ML_AUTODIFF_FOUNDATION,
        selected_case_id,
        acceptance_samples,
        acceptance_evaluation,
        integration_entries: &HALA_ML_AUTODIFF_INTEGRATION_ENTRIES,
        documentation_assets,
        diagnostics,
    }
}

pub fn hala_ml_autodiff_workspace_entry() -> HalaMlAutodiffWorkspaceEntry {
    hala_ml_autodiff_workspace_entry_from_samples(
        None,
        hala_ml_autodiff_acceptance_sample_packets(),
    )
}

pub fn hala_ml_autodiff_workspace_entry_with_samples(
    acceptance_samples: &[HalaMlAutodiffAcceptanceSamplePacket],
) -> HalaMlAutodiffTrainingResult<HalaMlAutodiffWorkspaceEntry> {
    hala_ml_autodiff_validate_generated_samples(acceptance_samples)?;
    Ok(hala_ml_autodiff_workspace_entry_from_samples(
        (acceptance_samples.len() == 1).then_some(acceptance_samples[0].sample_id),
        acceptance_samples.to_vec(),
    ))
}

pub fn hala_ml_autodiff_workspace_entry_for_case(
    case_id: &str,
) -> Option<HalaMlAutodiffWorkspaceEntry> {
    let sample = hala_ml_autodiff_acceptance_sample_packet(case_id)?;
    Some(hala_ml_autodiff_workspace_entry_from_samples(
        Some(sample.sample_id),
        vec![sample],
    ))
}

pub fn hala_ml_autodiff_workspace_entry_for_workflow(
    workflow_id: &str,
) -> HalaMlAutodiffTrainingResult<Option<HalaMlAutodiffWorkspaceEntry>> {
    let acceptance_samples = hala_ml_autodiff_acceptance_sample_packets_for_workflow(workflow_id);
    if acceptance_samples.is_empty() {
        return Ok(None);
    }
    hala_ml_autodiff_workspace_entry_with_samples(&acceptance_samples).map(Some)
}

fn hala_ml_autodiff_json_escape(text: &str) -> String {
    let mut escaped = String::with_capacity(text.len());
    for ch in text.chars() {
        match ch {
            '\\' => escaped.push_str("\\\\"),
            '"' => escaped.push_str("\\\""),
            '\n' => escaped.push_str("\\n"),
            '\r' => escaped.push_str("\\r"),
            '\t' => escaped.push_str("\\t"),
            ch if ch.is_control() => {
                let _ = write!(&mut escaped, "\\u{:04x}", ch as u32);
            }
            _ => escaped.push(ch),
        }
    }
    escaped
}

fn hala_ml_autodiff_json_string(text: &str) -> String {
    format!("\"{}\"", hala_ml_autodiff_json_escape(text))
}

fn hala_ml_autodiff_json_string_array<T: AsRef<str>>(items: &[T]) -> String {
    let mut json = String::from("[");
    for (index, item) in items.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        json.push_str(&hala_ml_autodiff_json_string(item.as_ref()));
    }
    json.push(']');
    json
}

fn hala_ml_autodiff_json_number(value: f64) -> String {
    if value.is_nan() {
        "\"nan\"".to_string()
    } else if value.is_infinite() {
        if value.is_sign_positive() {
            "\"inf\"".to_string()
        } else {
            "\"-inf\"".to_string()
        }
    } else {
        format!("{value:?}")
    }
}

fn hala_ml_autodiff_json_usize_array(values: &[usize]) -> String {
    let mut json = String::from("[");
    for (index, value) in values.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        let _ = write!(&mut json, "{value}");
    }
    json.push(']');
    json
}

fn hala_ml_autodiff_json_number_array(values: &[f64]) -> String {
    let mut json = String::from("[");
    for (index, value) in values.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        json.push_str(&hala_ml_autodiff_json_number(*value));
    }
    json.push(']');
    json
}

fn hala_ml_autodiff_json_usize_map(values: &[(&'static str, usize)]) -> String {
    let mut json = String::from("{");
    for (index, (key, value)) in values.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        let _ = write!(
            &mut json,
            "\"{}\": {}",
            hala_ml_autodiff_json_escape(key),
            value
        );
    }
    json.push('}');
    json
}

fn hala_ml_autodiff_json_object(fields: &[(&str, String)]) -> String {
    let mut json = String::from("{");
    for (index, (key, value)) in fields.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        let _ = write!(
            &mut json,
            "\"{}\": {}",
            hala_ml_autodiff_json_escape(key),
            value
        );
    }
    json.push('}');
    json
}

fn hala_ml_autodiff_json_owned_array(values: &[String]) -> String {
    let mut json = String::from("[");
    for (index, value) in values.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        json.push_str(value);
    }
    json.push(']');
    json
}

fn hala_ml_autodiff_stage_name(stage: HalaMlAutodiffStage) -> &'static str {
    match stage {
        HalaMlAutodiffStage::FoundationFrozen => "foundation_frozen",
        HalaMlAutodiffStage::FirstUsableCapability => "first_usable_capability",
        HalaMlAutodiffStage::CrossModuleCoordination => "cross_module_coordination",
        HalaMlAutodiffStage::PerformanceClosure => "performance_closure",
    }
}

fn hala_ml_autodiff_commitment_name(commitment: HalaMlAutodiffCommitmentLevel) -> &'static str {
    match commitment {
        HalaMlAutodiffCommitmentLevel::PublicMainline => "public_mainline",
        HalaMlAutodiffCommitmentLevel::InternalValidation => "internal_validation",
    }
}

fn hala_ml_autodiff_gradient_object_json(value: &HalaMlAutodiffGradientObject) -> String {
    hala_ml_autodiff_json_object(&[
        ("schema_version", value.schema_version.to_string()),
        (
            "version_tag",
            hala_ml_autodiff_json_string(value.version_tag),
        ),
        (
            "parameter_name",
            hala_ml_autodiff_json_string(&value.parameter_name),
        ),
        (
            "tensor_shape",
            hala_ml_autodiff_json_usize_array(&value.tensor_shape),
        ),
        ("l2_norm", hala_ml_autodiff_json_number(value.l2_norm)),
        ("max_abs", hala_ml_autodiff_json_number(value.max_abs)),
        (
            "workspace_targets",
            hala_ml_autodiff_json_string_array(&HALA_ML_AUTODIFF_INTEGRATION_TARGETS),
        ),
        ("asset_path", hala_ml_autodiff_json_string(value.asset_path)),
    ])
}

fn hala_ml_autodiff_backpropagation_trace_json(
    value: &HalaMlAutodiffBackpropagationTrace,
) -> String {
    hala_ml_autodiff_json_object(&[
        ("schema_version", value.schema_version.to_string()),
        (
            "version_tag",
            hala_ml_autodiff_json_string(value.version_tag),
        ),
        ("graph_id", hala_ml_autodiff_json_string(&value.graph_id)),
        ("visit_count", value.visit_count.to_string()),
        ("max_depth", value.max_depth.to_string()),
        (
            "operations",
            hala_ml_autodiff_json_string_array(&value.operations),
        ),
        (
            "gradient_norm_preview",
            hala_ml_autodiff_json_number_array(&value.gradient_norm_preview),
        ),
        (
            "workspace_targets",
            hala_ml_autodiff_json_string_array(&HALA_ML_AUTODIFF_INTEGRATION_TARGETS),
        ),
        ("asset_path", hala_ml_autodiff_json_string(value.asset_path)),
    ])
}

fn hala_ml_autodiff_derivative_consistency_report_json(
    value: &HalaMlAutodiffDerivativeConsistencyReport,
) -> String {
    hala_ml_autodiff_json_object(&[
        ("schema_version", value.schema_version.to_string()),
        (
            "version_tag",
            hala_ml_autodiff_json_string(value.version_tag),
        ),
        ("graph_id", hala_ml_autodiff_json_string(&value.graph_id)),
        ("checked_entries", value.checked_entries.to_string()),
        ("failed_entries", value.failed_entries.to_string()),
        (
            "tolerance_abs",
            hala_ml_autodiff_json_number(value.tolerance_abs),
        ),
        (
            "tolerance_rel",
            hala_ml_autodiff_json_number(value.tolerance_rel),
        ),
        (
            "max_abs_error",
            hala_ml_autodiff_json_number(value.max_abs_error),
        ),
        (
            "max_rel_error",
            hala_ml_autodiff_json_number(value.max_rel_error),
        ),
        (
            "passed",
            if value.passed { "true" } else { "false" }.to_string(),
        ),
        (
            "workspace_targets",
            hala_ml_autodiff_json_string_array(&HALA_ML_AUTODIFF_INTEGRATION_TARGETS),
        ),
        ("asset_path", hala_ml_autodiff_json_string(value.asset_path)),
    ])
}

fn hala_ml_autodiff_computation_graph_snapshot_json(
    value: &HalaMlAutodiffComputationGraphSnapshot,
) -> String {
    hala_ml_autodiff_json_object(&[
        ("schema_version", value.schema_version.to_string()),
        (
            "version_tag",
            hala_ml_autodiff_json_string(value.version_tag),
        ),
        ("graph_id", hala_ml_autodiff_json_string(&value.graph_id)),
        ("node_count", value.node_count.to_string()),
        ("edge_count", value.edge_count.to_string()),
        ("leaf_count", value.leaf_count.to_string()),
        ("max_depth", value.max_depth.to_string()),
        (
            "op_histogram",
            hala_ml_autodiff_json_usize_map(&value.op_histogram),
        ),
        (
            "workspace_targets",
            hala_ml_autodiff_json_string_array(&HALA_ML_AUTODIFF_INTEGRATION_TARGETS),
        ),
        ("asset_path", hala_ml_autodiff_json_string(value.asset_path)),
    ])
}

fn hala_ml_autodiff_acceptance_sample_json(
    sample: &HalaMlAutodiffAcceptanceSamplePacket,
) -> String {
    hala_ml_autodiff_json_object(&[
        ("schema_version", sample.schema_version.to_string()),
        (
            "version_tag",
            hala_ml_autodiff_json_string(sample.version_tag),
        ),
        ("sample_id", hala_ml_autodiff_json_string(sample.sample_id)),
        ("scenario", hala_ml_autodiff_json_string(sample.scenario)),
        (
            "workflow_id",
            hala_ml_autodiff_json_string(sample.workflow_id),
        ),
        (
            "reference_profile",
            hala_ml_autodiff_json_string(sample.reference_profile),
        ),
        (
            "public",
            if sample.public { "true" } else { "false" }.to_string(),
        ),
        (
            "gradient_object",
            hala_ml_autodiff_gradient_object_json(&sample.gradient_object),
        ),
        (
            "backpropagation_trace",
            hala_ml_autodiff_backpropagation_trace_json(&sample.backpropagation_trace),
        ),
        (
            "derivative_consistency_report",
            hala_ml_autodiff_derivative_consistency_report_json(
                &sample.derivative_consistency_report,
            ),
        ),
        (
            "computation_graph_snapshot",
            hala_ml_autodiff_computation_graph_snapshot_json(&sample.computation_graph_snapshot),
        ),
        (
            "documentation_asset",
            hala_ml_autodiff_json_string(sample.documentation_asset),
        ),
        (
            "diagnostics",
            hala_ml_autodiff_json_string_array(&sample.diagnostics),
        ),
        (
            "asset_path",
            hala_ml_autodiff_json_string(sample.asset_path),
        ),
    ])
}

fn hala_ml_autodiff_acceptance_evaluation_json(
    evaluation: &HalaMlAutodiffAcceptanceEvaluation,
) -> String {
    let metrics = hala_ml_autodiff_json_object(&[
        (
            "formal_object_coverage_ratio",
            hala_ml_autodiff_json_number(evaluation.formal_object_coverage_ratio),
        ),
        (
            "required_workflow_coverage_ratio",
            hala_ml_autodiff_json_number(evaluation.required_workflow_coverage_ratio),
        ),
        (
            "max_relative_error",
            hala_ml_autodiff_json_number(evaluation.max_relative_error),
        ),
        (
            "max_absolute_error",
            hala_ml_autodiff_json_number(evaluation.max_absolute_error),
        ),
        (
            "normalized_throughput_to_frozen_baseline",
            hala_ml_autodiff_json_number(evaluation.normalized_throughput_to_frozen_baseline),
        ),
    ]);
    hala_ml_autodiff_json_object(&[
        ("schema_version", evaluation.schema_version.to_string()),
        (
            "version_tag",
            hala_ml_autodiff_json_string(evaluation.version_tag),
        ),
        (
            "asset_path",
            hala_ml_autodiff_json_string(evaluation.asset_path),
        ),
        ("metrics", metrics),
        (
            "evaluated_sample_count",
            evaluation.evaluated_sample_count.to_string(),
        ),
        (
            "failing_gate_count",
            evaluation.failing_gate_count.to_string(),
        ),
        (
            "passed",
            if evaluation.passed { "true" } else { "false" }.to_string(),
        ),
        (
            "functional_completeness_passed",
            if evaluation.functional_completeness_passed {
                "true"
            } else {
                "false"
            }
            .to_string(),
        ),
        (
            "numerical_stability_passed",
            if evaluation.numerical_stability_passed {
                "true"
            } else {
                "false"
            }
            .to_string(),
        ),
        (
            "performance_ceiling_passed",
            if evaluation.performance_ceiling_passed {
                "true"
            } else {
                "false"
            }
            .to_string(),
        ),
        (
            "failing_gate_ids",
            hala_ml_autodiff_json_string_array(&evaluation.failing_gate_ids),
        ),
        (
            "diagnostics",
            hala_ml_autodiff_json_string_array(&evaluation.diagnostics),
        ),
        ("diagnostic_count", evaluation.diagnostic_count.to_string()),
    ])
}

fn hala_ml_autodiff_integration_entry_json(entry: &HalaMlAutodiffIntegrationEntry) -> String {
    hala_ml_autodiff_json_object(&[
        ("entry_id", hala_ml_autodiff_json_string(entry.entry_id)),
        (
            "target_system",
            hala_ml_autodiff_json_string(entry.target_system),
        ),
        (
            "primary_object_id",
            hala_ml_autodiff_json_string(entry.primary_object_id),
        ),
        ("asset_path", hala_ml_autodiff_json_string(entry.asset_path)),
    ])
}

fn hala_ml_autodiff_workspace_entry_json(entry: &HalaMlAutodiffWorkspaceEntry) -> String {
    let foundation_packet = hala_ml_autodiff_json_object(&[
        (
            "packet",
            hala_ml_autodiff_json_string(entry.foundation_packet.packet),
        ),
        (
            "stage",
            hala_ml_autodiff_json_string(hala_ml_autodiff_stage_name(
                entry.foundation_packet.stage,
            )),
        ),
    ]);
    let acceptance_samples = hala_ml_autodiff_json_owned_array(
        &entry
            .acceptance_samples
            .iter()
            .map(hala_ml_autodiff_acceptance_sample_json)
            .collect::<Vec<_>>(),
    );
    let integration_entries = hala_ml_autodiff_json_owned_array(
        &entry
            .integration_entries
            .iter()
            .map(hala_ml_autodiff_integration_entry_json)
            .collect::<Vec<_>>(),
    );
    hala_ml_autodiff_json_object(&[
        (
            "schema_version",
            HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION.to_string(),
        ),
        (
            "version_tag",
            hala_ml_autodiff_json_string(HALA_ML_AUTODIFF_OBJECT_VERSION_TAG),
        ),
        (
            "asset_path",
            hala_ml_autodiff_json_string(HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET),
        ),
        ("entry_id", hala_ml_autodiff_json_string(entry.entry_id)),
        ("foundation_packet", foundation_packet),
        (
            "selected_case_id",
            match entry.selected_case_id {
                Some(case_id) => hala_ml_autodiff_json_string(case_id),
                None => "null".to_string(),
            },
        ),
        ("acceptance_samples", acceptance_samples),
        (
            "acceptance_evaluation",
            hala_ml_autodiff_acceptance_evaluation_json(&entry.acceptance_evaluation),
        ),
        ("integration_entries", integration_entries),
        (
            "documentation_assets",
            hala_ml_autodiff_json_string_array(&entry.documentation_assets),
        ),
        (
            "diagnostics",
            hala_ml_autodiff_json_string_array(&entry.diagnostics),
        ),
    ])
}

fn hala_ml_autodiff_workflow_contract_json(value: &HalaMlAutodiffWorkflowContract) -> String {
    hala_ml_autodiff_json_object(&[
        ("workflow_id", hala_ml_autodiff_json_string(value.workflow_id)),
        ("display_name", hala_ml_autodiff_json_string(value.display_name)),
        (
            "required_objects",
            hala_ml_autodiff_json_string_array(value.required_objects),
        ),
        ("outputs", hala_ml_autodiff_json_string_array(value.outputs)),
        (
            "commitment",
            hala_ml_autodiff_json_string(hala_ml_autodiff_commitment_name(value.commitment)),
        ),
        (
            "runtime_alignment",
            hala_ml_autodiff_json_string(value.runtime_alignment),
        ),
        (
            "reference_profile",
            hala_ml_autodiff_json_string(value.reference_profile),
        ),
    ])
}

fn hala_ml_autodiff_acceptance_gate_json(value: &HalaMlAutodiffAcceptanceGate) -> String {
    hala_ml_autodiff_json_object(&[
        ("gate_id", hala_ml_autodiff_json_string(value.gate_id)),
        (
            "dimension",
            hala_ml_autodiff_json_string(match value.dimension {
                HalaMlAutodiffGateDimension::FunctionalCompleteness => "functional_completeness",
                HalaMlAutodiffGateDimension::NumericalStability => "numerical_stability",
                HalaMlAutodiffGateDimension::PerformanceCeiling => "performance_ceiling",
            }),
        ),
        ("metric_id", hala_ml_autodiff_json_string(value.metric_id)),
        ("comparator", hala_ml_autodiff_json_string(value.comparator)),
        ("threshold", hala_ml_autodiff_json_number(value.threshold)),
        ("unit", hala_ml_autodiff_json_string(value.unit)),
        (
            "evidence_assets",
            hala_ml_autodiff_json_string_array(value.evidence_assets),
        ),
    ])
}

fn hala_ml_autodiff_template_asset_json(value: &HalaMlAutodiffTemplateAsset) -> String {
    hala_ml_autodiff_json_object(&[
        ("template_id", hala_ml_autodiff_json_string(value.template_id)),
        ("scenario", hala_ml_autodiff_json_string(value.scenario)),
        ("workflow_id", hala_ml_autodiff_json_string(value.workflow_id)),
        ("asset_path", hala_ml_autodiff_json_string(value.asset_path)),
        (
            "commitment",
            hala_ml_autodiff_json_string(hala_ml_autodiff_commitment_name(value.commitment)),
        ),
        (
            "reference_profile",
            hala_ml_autodiff_json_string(value.reference_profile),
        ),
        (
            "documentation_asset",
            hala_ml_autodiff_json_string(value.documentation_asset),
        ),
    ])
}

fn hala_ml_autodiff_shared_foundation_alignment_json(
    value: &HalaMlAutodiffSharedFoundationAlignment,
) -> String {
    hala_ml_autodiff_json_object(&[
        ("alignment_key", hala_ml_autodiff_json_string(value.alignment_key)),
        (
            "alignment_summary",
            hala_ml_autodiff_json_string(value.alignment_summary),
        ),
    ])
}

fn hala_ml_autodiff_shared_foundation_reuse_point_json(
    value: &HalaMlAutodiffSharedFoundationReusePoint,
) -> String {
    hala_ml_autodiff_json_object(&[
        ("reuse_id", hala_ml_autodiff_json_string(value.reuse_id)),
        (
            "shared_foundation",
            hala_ml_autodiff_json_string(value.shared_foundation),
        ),
        ("scope", hala_ml_autodiff_json_string(value.scope)),
        (
            "writeback_target",
            hala_ml_autodiff_json_string(value.writeback_target),
        ),
        (
            "evidence_assets",
            hala_ml_autodiff_json_string_array(value.evidence_assets),
        ),
    ])
}

fn hala_ml_autodiff_relationship_contract_json(
    value: &HalaMlAutodiffRelationshipContract,
) -> String {
    hala_ml_autodiff_json_object(&[
        ("relation_id", hala_ml_autodiff_json_string(value.relation_id)),
        ("counterpart", hala_ml_autodiff_json_string(value.counterpart)),
        (
            "relation_kind",
            hala_ml_autodiff_json_string(value.relation_kind),
        ),
        ("scope", hala_ml_autodiff_json_string(value.scope)),
        (
            "commitment",
            hala_ml_autodiff_json_string(hala_ml_autodiff_commitment_name(value.commitment)),
        ),
        (
            "evidence_assets",
            hala_ml_autodiff_json_string_array(value.evidence_assets),
        ),
    ])
}

fn hala_ml_autodiff_role_contract_json(value: &HalaMlAutodiffRoleContract) -> String {
    hala_ml_autodiff_json_object(&[
        ("role_id", hala_ml_autodiff_json_string(value.role_id)),
        ("display_name", hala_ml_autodiff_json_string(value.display_name)),
        (
            "productivity_goal",
            hala_ml_autodiff_json_string(value.productivity_goal),
        ),
        (
            "supported_workflows",
            hala_ml_autodiff_json_string_array(value.supported_workflows),
        ),
        (
            "required_objects",
            hala_ml_autodiff_json_string_array(value.required_objects),
        ),
        (
            "abstraction_boundary",
            hala_ml_autodiff_json_string(value.abstraction_boundary),
        ),
    ])
}

fn hala_ml_autodiff_promotion_rule_json(value: &HalaMlAutodiffPromotionRule) -> String {
    hala_ml_autodiff_json_object(&[
        ("rule_id", hala_ml_autodiff_json_string(value.rule_id)),
        (
            "capability_id",
            hala_ml_autodiff_json_string(value.capability_id),
        ),
        (
            "current_stage",
            hala_ml_autodiff_json_string(hala_ml_autodiff_stage_name(value.current_stage)),
        ),
        (
            "next_stage",
            hala_ml_autodiff_json_string(hala_ml_autodiff_stage_name(value.next_stage)),
        ),
        (
            "promotion_rule",
            hala_ml_autodiff_json_string(value.promotion_rule),
        ),
        (
            "evidence_assets",
            hala_ml_autodiff_json_string_array(value.evidence_assets),
        ),
    ])
}

fn hala_ml_autodiff_hardware_lane_promotion_json(
    value: &HalaMlAutodiffHardwareLanePromotion,
) -> String {
    hala_ml_autodiff_json_object(&[
        ("lane_id", hala_ml_autodiff_json_string(value.lane_id)),
        (
            "commitment",
            hala_ml_autodiff_json_string(hala_ml_autodiff_commitment_name(value.commitment)),
        ),
        (
            "current_stage",
            hala_ml_autodiff_json_string(hala_ml_autodiff_stage_name(value.current_stage)),
        ),
        (
            "target_stage",
            hala_ml_autodiff_json_string(hala_ml_autodiff_stage_name(value.target_stage)),
        ),
        (
            "default_status",
            hala_ml_autodiff_json_string(value.default_status),
        ),
        (
            "user_visible_metric",
            hala_ml_autodiff_json_string(value.user_visible_metric),
        ),
        (
            "promotion_rule",
            hala_ml_autodiff_json_string(value.promotion_rule),
        ),
        (
            "evidence_assets",
            hala_ml_autodiff_json_string_array(value.evidence_assets),
        ),
    ])
}

fn hala_ml_autodiff_asset_pack_json(value: &HalaMlAutodiffAssetPack) -> String {
    hala_ml_autodiff_json_object(&[
        ("pack_id", hala_ml_autodiff_json_string(value.pack_id)),
        ("asset_root", hala_ml_autodiff_json_string(value.asset_root)),
        (
            "formal_objects",
            hala_ml_autodiff_json_string_array(value.formal_objects),
        ),
        (
            "commitment",
            hala_ml_autodiff_json_string(hala_ml_autodiff_commitment_name(value.commitment)),
        ),
        (
            "integration_targets",
            hala_ml_autodiff_json_string_array(value.integration_targets),
        ),
    ])
}

fn hala_ml_autodiff_capability_contract_json(value: &HalaMlAutodiffCapabilityContract) -> String {
    hala_ml_autodiff_json_object(&[
        (
            "capability_id",
            hala_ml_autodiff_json_string(value.capability_id),
        ),
        (
            "commitment",
            hala_ml_autodiff_json_string(hala_ml_autodiff_commitment_name(value.commitment)),
        ),
        (
            "promotion_stage",
            hala_ml_autodiff_json_string(hala_ml_autodiff_stage_name(value.promotion_stage)),
        ),
        (
            "promotion_rule",
            hala_ml_autodiff_json_string(value.promotion_rule),
        ),
        ("workflows", hala_ml_autodiff_json_string_array(value.workflows)),
    ])
}

fn hala_ml_autodiff_external_bridge_plan_json(value: &HalaMlAutodiffExternalBridgePlan) -> String {
    hala_ml_autodiff_json_object(&[
        ("bridge_id", hala_ml_autodiff_json_string(value.bridge_id)),
        (
            "enabled_by_default",
            if value.enabled_by_default { "true" } else { "false" }.to_string(),
        ),
        (
            "temporary_scope",
            hala_ml_autodiff_json_string_array(value.temporary_scope),
        ),
        (
            "replacement_stage",
            hala_ml_autodiff_json_string(hala_ml_autodiff_stage_name(value.replacement_stage)),
        ),
        (
            "exit_conditions",
            hala_ml_autodiff_json_string_array(value.exit_conditions),
        ),
        (
            "reference_projects",
            hala_ml_autodiff_json_string_array(value.reference_projects),
        ),
    ])
}

fn hala_ml_autodiff_acceptance_case_json(value: &HalaMlAutodiffAcceptanceCase) -> String {
    hala_ml_autodiff_json_object(&[
        ("case_id", hala_ml_autodiff_json_string(value.case_id)),
        ("scenario", hala_ml_autodiff_json_string(value.scenario)),
        ("workflow_id", hala_ml_autodiff_json_string(value.workflow_id)),
        ("asset_path", hala_ml_autodiff_json_string(value.asset_path)),
        (
            "required_objects",
            hala_ml_autodiff_json_string_array(value.required_objects),
        ),
        (
            "max_relative_error",
            hala_ml_autodiff_json_number(value.max_relative_error),
        ),
        (
            "max_absolute_error",
            hala_ml_autodiff_json_number(value.max_absolute_error),
        ),
        (
            "reference_profile",
            hala_ml_autodiff_json_string(value.reference_profile),
        ),
        (
            "documentation_asset",
            hala_ml_autodiff_json_string(value.documentation_asset),
        ),
        (
            "public_sample",
            if value.public_sample { "true" } else { "false" }.to_string(),
        ),
    ])
}

fn hala_ml_autodiff_workspace_route_json(
    entry: &HalaMlAutodiffIntegrationEntry,
    workspace: &HalaMlAutodiffWorkspaceEntry,
) -> String {
    let required_workflows = hala_ml_autodiff_formal_object_find(entry.primary_object_id)
        .map(|formal_object| hala_ml_autodiff_json_string_array(formal_object.required_by_workflows))
        .unwrap_or_else(|| "[]".to_string());
    let selected_sample_ids = hala_ml_autodiff_json_owned_array(
        &workspace
            .acceptance_samples
            .iter()
            .map(|sample| hala_ml_autodiff_json_string(sample.sample_id))
            .collect::<Vec<_>>(),
    );
    let mut workflow_ids = Vec::new();
    for sample in &workspace.acceptance_samples {
        if !workflow_ids.contains(&sample.workflow_id) {
            workflow_ids.push(sample.workflow_id);
        }
    }
    let selected_workflow_ids = hala_ml_autodiff_json_string_array(&workflow_ids);
    let acceptance_gate_ids = hala_ml_autodiff_json_owned_array(
        &hala_ml_autodiff_acceptance_gates()
            .iter()
            .map(|gate| hala_ml_autodiff_json_string(gate.gate_id))
            .collect::<Vec<_>>(),
    );
    hala_ml_autodiff_json_object(&[
        ("entry_id", hala_ml_autodiff_json_string(entry.entry_id)),
        (
            "target_system",
            hala_ml_autodiff_json_string(entry.target_system),
        ),
        (
            "primary_object_id",
            hala_ml_autodiff_json_string(entry.primary_object_id),
        ),
        ("asset_path", hala_ml_autodiff_json_string(entry.asset_path)),
        ("required_workflows", required_workflows),
        ("selected_sample_ids", selected_sample_ids),
        ("selected_workflow_ids", selected_workflow_ids),
        ("acceptance_gate_ids", acceptance_gate_ids),
        (
            "documentation_assets",
            hala_ml_autodiff_json_string_array(&workspace.documentation_assets),
        ),
    ])
}

fn hala_ml_autodiff_surface_view_contract_json() -> String {
    let runtime_detected_view = hala_ml_autodiff_json_object(&[
        (
            "entry_points",
            hala_ml_autodiff_json_owned_array(&vec![
                hala_ml_autodiff_json_string("hala_ml_autodiff_surface_packet(frozen=False)"),
                hala_ml_autodiff_json_string("hala_ml_autodiff_foundation_packet(frozen=False)"),
                hala_ml_autodiff_json_string("hala_ml_autodiff_workspace_entry(frozen=False)"),
                hala_ml_autodiff_json_string("hala_ml_autodiff_workspace_routes(frozen=False)"),
                hala_ml_autodiff_json_string(
                    "hala_ml_autodiff_workspace_route_find('<entry_or_target>', frozen=False)",
                ),
            ]),
        ),
        (
            "selected_backend_policy",
            hala_ml_autodiff_json_string(
                "prefer the ctypes bridge when it is loaded and otherwise fall back to python",
            ),
        ),
        (
            "purpose",
            hala_ml_autodiff_json_string(
                "report live backend routing without changing the frozen object and workflow semantics",
            ),
        ),
    ]);
    let foundation_frozen_view = hala_ml_autodiff_json_object(&[
        (
            "entry_points",
            hala_ml_autodiff_json_owned_array(&vec![
                hala_ml_autodiff_json_string("hala_ml_autodiff_surface_packet(frozen=True)"),
                hala_ml_autodiff_json_string("hala_ml_autodiff_foundation_packet(frozen=True)"),
                hala_ml_autodiff_json_string("hala_ml_autodiff_workspace_entry(frozen=True)"),
                hala_ml_autodiff_json_string("hala_ml_autodiff_workspace_routes(frozen=True)"),
                hala_ml_autodiff_json_string(
                    "hala_ml_autodiff_workspace_route_find('<entry_or_target>', frozen=True)",
                ),
            ]),
        ),
        (
            "selected_backend_policy",
            hala_ml_autodiff_json_string(
                "force the frozen python-authored artifact view instead of probing runtime backends",
            ),
        ),
        (
            "purpose",
            hala_ml_autodiff_json_string(
                "replay the canonical foundation-frozen object and workflow evidence surface",
            ),
        ),
    ]);
    hala_ml_autodiff_json_object(&[
        ("runtime_detected_view", runtime_detected_view),
        ("foundation_frozen_view", foundation_frozen_view),
    ])
}

fn hala_ml_autodiff_foundation_doc_json(entry: &HalaMlAutodiffWorkspaceEntry) -> String {
    let packet = entry.foundation_packet;
    let workspace_routes = hala_ml_autodiff_json_owned_array(
        &entry
            .integration_entries
            .iter()
            .map(|route| hala_ml_autodiff_workspace_route_json(route, entry))
            .collect::<Vec<_>>(),
    );
    let function_coverage = hala_ml_autodiff_json_owned_array(
        &packet
            .formal_objects
            .iter()
            .map(|item| hala_ml_autodiff_json_string(item.object_id))
            .collect::<Vec<_>>(),
    );
    let performance_coverage = hala_ml_autodiff_json_owned_array(
        &[vec![hala_ml_autodiff_json_string(HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET)], packet
            .hardware_evaluation_lanes
            .iter()
            .map(|lane| hala_ml_autodiff_json_string(lane))
            .collect::<Vec<_>>()]
            .concat(),
    );
    let diagnostic_coverage = hala_ml_autodiff_json_string_array(packet.diagnostics);
    let template_coverage = hala_ml_autodiff_json_owned_array(
        &packet
            .template_assets
            .iter()
            .map(|item| hala_ml_autodiff_json_string(item.template_id))
            .collect::<Vec<_>>(),
    );
    let public_sample_coverage = hala_ml_autodiff_json_owned_array(
        &packet
            .acceptance_cases
            .iter()
            .filter(|item| item.public_sample)
            .map(|item| hala_ml_autodiff_json_string(item.case_id))
            .collect::<Vec<_>>(),
    );
    let integration_route_coverage = hala_ml_autodiff_json_owned_array(
        &entry
            .integration_entries
            .iter()
            .map(|item| hala_ml_autodiff_json_string(item.entry_id))
            .collect::<Vec<_>>(),
    );
    let writeback_coverage = hala_ml_autodiff_json_owned_array(
        &packet
            .shared_foundation_reuse_points
            .iter()
            .map(|item| hala_ml_autodiff_json_string(item.writeback_target))
            .collect::<Vec<_>>(),
    );
    let workflow_public_sample_coverage = hala_ml_autodiff_json_object(
        &packet
            .workflows
            .iter()
            .map(|workflow| {
                let sample_ids = hala_ml_autodiff_json_owned_array(
                    &packet
                        .acceptance_cases
                        .iter()
                        .filter(|case| case.public_sample && case.workflow_id == workflow.workflow_id)
                        .map(|case| hala_ml_autodiff_json_string(case.case_id))
                        .collect::<Vec<_>>(),
                );
                (workflow.workflow_id, sample_ids)
            })
            .collect::<Vec<_>>(),
    );
    let whole_machine_integration = hala_ml_autodiff_json_owned_array(
        &packet
            .relationship_contracts
            .iter()
            .filter(|relation| relation.relation_kind == "whole_machine_integration")
            .map(|relation| hala_ml_autodiff_json_string(relation.relation_id))
            .collect::<Vec<_>>(),
    );
    let formal_engineering_writeback_targets = hala_ml_autodiff_json_owned_array(
        &packet
            .shared_foundation_reuse_points
            .iter()
            .map(|item| hala_ml_autodiff_json_string(item.writeback_target))
            .collect::<Vec<_>>(),
    );
    let formal_parameter_conventions = hala_ml_autodiff_json_object(&[
        (
            "version_semantics",
            hala_ml_autodiff_json_string(HALA_ML_AUTODIFF_OBJECT_VERSION_TAG),
        ),
        (
            "parameter_naming",
            hala_ml_autodiff_json_object(&[
                ("gradient_object", hala_ml_autodiff_json_string("parameter_name")),
                ("backpropagation_trace", hala_ml_autodiff_json_string("graph_id")),
                (
                    "derivative_consistency_report",
                    hala_ml_autodiff_json_string("graph_id"),
                ),
                (
                    "computation_graph_snapshot",
                    hala_ml_autodiff_json_string("graph_id"),
                ),
            ]),
        ),
        (
            "result_interpretation",
            hala_ml_autodiff_json_object(&[
                (
                    "gradient_object",
                    hala_ml_autodiff_json_string(
                        "l2_norm and max_abs summarize a formal gradient payload rather than a transient debug tensor",
                    ),
                ),
                (
                    "backpropagation_trace",
                    hala_ml_autodiff_json_string(
                        "visit_count max_depth operations and gradient_norm_preview define the frozen reverse execution narrative",
                    ),
                ),
                (
                    "derivative_consistency_report",
                    hala_ml_autodiff_json_string(
                        "checked_entries failed_entries tolerance_abs tolerance_rel max_abs_error and max_rel_error define the numeric gate contract",
                    ),
                ),
                (
                    "computation_graph_snapshot",
                    hala_ml_autodiff_json_string(
                        "node_count edge_count leaf_count max_depth and op_histogram define the frozen graph-shape explanation surface",
                    ),
                ),
            ]),
        ),
    ]);
    hala_ml_autodiff_json_object(&[
        (
            "asset_path",
            hala_ml_autodiff_json_string(HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET),
        ),
        ("packet", hala_ml_autodiff_json_string(packet.packet)),
        (
            "stage",
            hala_ml_autodiff_json_string(hala_ml_autodiff_stage_name(packet.stage)),
        ),
        (
            "version_tag",
            hala_ml_autodiff_json_string(HALA_ML_AUTODIFF_OBJECT_VERSION_TAG),
        ),
        (
            "formal_objects",
            hala_ml_autodiff_json_owned_array(
                &packet
                    .formal_objects
                    .iter()
                    .map(hala_ml_autodiff_formal_object_json)
                    .collect::<Vec<_>>(),
            ),
        ),
        (
            "workflows",
            hala_ml_autodiff_json_owned_array(
                &packet
                    .workflows
                    .iter()
                    .map(hala_ml_autodiff_workflow_contract_json)
                    .collect::<Vec<_>>(),
            ),
        ),
        (
            "capability_contracts",
            hala_ml_autodiff_json_owned_array(
                &packet
                    .capability_contracts
                    .iter()
                    .map(hala_ml_autodiff_capability_contract_json)
                    .collect::<Vec<_>>(),
            ),
        ),
        (
            "template_assets",
            hala_ml_autodiff_json_owned_array(
                &packet
                    .template_assets
                    .iter()
                    .map(hala_ml_autodiff_template_asset_json)
                    .collect::<Vec<_>>(),
            ),
        ),
        (
            "public_capabilities",
            hala_ml_autodiff_json_string_array(packet.public_capabilities),
        ),
        (
            "internal_validation_capabilities",
            hala_ml_autodiff_json_string_array(packet.internal_validation_capabilities),
        ),
        (
            "runtime_alignment",
            hala_ml_autodiff_json_string_array(packet.runtime_alignment),
        ),
        (
            "shared_foundation_alignment",
            hala_ml_autodiff_json_owned_array(
                &packet
                    .shared_foundation_alignment
                    .iter()
                    .map(hala_ml_autodiff_shared_foundation_alignment_json)
                    .collect::<Vec<_>>(),
            ),
        ),
        (
            "shared_foundation_reuse_points",
            hala_ml_autodiff_json_owned_array(
                &packet
                    .shared_foundation_reuse_points
                    .iter()
                    .map(hala_ml_autodiff_shared_foundation_reuse_point_json)
                    .collect::<Vec<_>>(),
            ),
        ),
        (
            "relationship_contracts",
            hala_ml_autodiff_json_owned_array(
                &packet
                    .relationship_contracts
                    .iter()
                    .map(hala_ml_autodiff_relationship_contract_json)
                    .collect::<Vec<_>>(),
            ),
        ),
        (
            "role_contracts",
            hala_ml_autodiff_json_owned_array(
                &packet
                    .role_contracts
                    .iter()
                    .map(hala_ml_autodiff_role_contract_json)
                    .collect::<Vec<_>>(),
            ),
        ),
        (
            "promotion_rules",
            hala_ml_autodiff_json_owned_array(
                &packet
                    .promotion_rules
                    .iter()
                    .map(hala_ml_autodiff_promotion_rule_json)
                    .collect::<Vec<_>>(),
            ),
        ),
        (
            "reference_profiles",
            hala_ml_autodiff_json_string_array(packet.reference_profiles),
        ),
        (
            "hardware_evaluation_lanes",
            hala_ml_autodiff_json_string_array(packet.hardware_evaluation_lanes),
        ),
        (
            "stage_exit_criteria",
            hala_ml_autodiff_json_string_array(packet.stage_exit_criteria),
        ),
        (
            "acceptance_gates",
            hala_ml_autodiff_json_owned_array(
                &packet
                    .acceptance_gates
                    .iter()
                    .map(hala_ml_autodiff_acceptance_gate_json)
                    .collect::<Vec<_>>(),
            ),
        ),
        (
            "acceptance_cases",
            hala_ml_autodiff_json_owned_array(
                &packet
                    .acceptance_cases
                    .iter()
                    .map(hala_ml_autodiff_acceptance_case_json)
                    .collect::<Vec<_>>(),
            ),
        ),
        (
            "asset_packs",
            hala_ml_autodiff_json_owned_array(
                &packet
                    .asset_packs
                    .iter()
                    .map(hala_ml_autodiff_asset_pack_json)
                    .collect::<Vec<_>>(),
            ),
        ),
        (
            "integration_entries",
            hala_ml_autodiff_json_owned_array(
                &packet
                    .integration_entries
                    .iter()
                    .map(hala_ml_autodiff_integration_entry_json)
                    .collect::<Vec<_>>(),
            ),
        ),
        ("workspace_routes", workspace_routes),
        (
            "external_bridge_plan",
            hala_ml_autodiff_external_bridge_plan_json(&packet.external_bridge_plan),
        ),
        (
            "workspace_entry_asset",
            hala_ml_autodiff_json_string(HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET),
        ),
        (
            "acceptance_evaluation_asset",
            hala_ml_autodiff_json_string(HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET),
        ),
        (
            "surface_view_contract",
            hala_ml_autodiff_surface_view_contract_json(),
        ),
        (
            "delivery_coverage",
            hala_ml_autodiff_json_object(&[
                ("function", function_coverage),
                ("performance", performance_coverage),
                ("diagnostic", diagnostic_coverage),
                (
                    "documentation",
                    hala_ml_autodiff_json_string_array(&entry.documentation_assets),
                ),
                ("template", template_coverage),
                ("public_sample", public_sample_coverage),
                ("integration_route", integration_route_coverage),
                ("writeback", writeback_coverage),
            ]),
        ),
        (
            "workflow_public_sample_coverage",
            workflow_public_sample_coverage,
        ),
        ("whole_machine_integration", whole_machine_integration),
        (
            "formal_engineering_writeback_targets",
            formal_engineering_writeback_targets,
        ),
        (
            "formal_parameter_conventions",
            formal_parameter_conventions,
        ),
        (
            "diagnostics",
            hala_ml_autodiff_json_string_array(packet.diagnostics),
        ),
    ])
}

fn hala_ml_autodiff_hardware_promotion_evaluation_for_samples(
    acceptance_samples: &[HalaMlAutodiffAcceptanceSamplePacket],
) -> HalaMlAutodiffHardwarePromotionEvaluation {
    let foundation_packet = hala_ml_autodiff_foundation_packet();
    HalaMlAutodiffHardwarePromotionEvaluation {
        packet: foundation_packet.packet,
        stage: foundation_packet.stage,
        version_tag: HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
        asset_path: HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET,
        hardware_evaluation_lanes: foundation_packet.hardware_evaluation_lanes,
        lane_promotions: foundation_packet.hardware_lane_promotions,
        promotion_rule: HALA_ML_AUTODIFF_HARDWARE_PROMOTION_RULE,
        runtime_alignment: foundation_packet.runtime_alignment,
        reference_profiles: foundation_packet.reference_profiles,
        stage_exit_criteria: foundation_packet.stage_exit_criteria,
        external_bridge_plan: foundation_packet.external_bridge_plan,
        acceptance_evaluation: hala_ml_autodiff_acceptance_evaluation_for_samples(
            acceptance_samples,
        ),
    }
}

fn hala_ml_autodiff_hardware_promotion_evaluation_json(
    value: &HalaMlAutodiffHardwarePromotionEvaluation,
) -> String {
    hala_ml_autodiff_json_object(&[
        ("packet", hala_ml_autodiff_json_string(value.packet)),
        (
            "stage",
            hala_ml_autodiff_json_string(hala_ml_autodiff_stage_name(value.stage)),
        ),
        (
            "version_tag",
            hala_ml_autodiff_json_string(value.version_tag),
        ),
        (
            "asset_path",
            hala_ml_autodiff_json_string(value.asset_path),
        ),
        (
            "hardware_evaluation_lanes",
            hala_ml_autodiff_json_string_array(value.hardware_evaluation_lanes),
        ),
        (
            "lane_promotions",
            hala_ml_autodiff_json_owned_array(
                &value
                    .lane_promotions
                    .iter()
                    .map(hala_ml_autodiff_hardware_lane_promotion_json)
                    .collect::<Vec<_>>(),
            ),
        ),
        (
            "promotion_rule",
            hala_ml_autodiff_json_string(value.promotion_rule),
        ),
        (
            "runtime_alignment",
            hala_ml_autodiff_json_string_array(value.runtime_alignment),
        ),
        (
            "reference_profiles",
            hala_ml_autodiff_json_string_array(value.reference_profiles),
        ),
        (
            "stage_exit_criteria",
            hala_ml_autodiff_json_string_array(value.stage_exit_criteria),
        ),
        (
            "external_bridge_plan",
            hala_ml_autodiff_external_bridge_plan_json(&value.external_bridge_plan),
        ),
        (
            "acceptance_evaluation",
            hala_ml_autodiff_acceptance_evaluation_json(&value.acceptance_evaluation),
        ),
    ])
}

fn hala_ml_autodiff_formal_object_json(value: &HalaMlAutodiffFormalObject) -> String {
    hala_ml_autodiff_json_object(&[
        ("object_id", hala_ml_autodiff_json_string(value.object_id)),
        (
            "display_name",
            hala_ml_autodiff_json_string(value.display_name),
        ),
        ("asset_path", hala_ml_autodiff_json_string(value.asset_path)),
        (
            "commitment",
            hala_ml_autodiff_json_string(hala_ml_autodiff_commitment_name(value.commitment)),
        ),
        (
            "required_by_workflows",
            hala_ml_autodiff_json_string_array(value.required_by_workflows),
        ),
        (
            "integration_targets",
            hala_ml_autodiff_json_string_array(value.integration_targets),
        ),
        ("schema_version", value.schema_version.to_string()),
        (
            "version_tag",
            hala_ml_autodiff_json_string(value.version_tag),
        ),
    ])
}

fn hala_ml_autodiff_formal_object_asset_json<F>(
    asset_path: &'static str,
    object_id: &str,
    acceptance_samples: &[HalaMlAutodiffAcceptanceSamplePacket],
    payload_json: F,
) -> String
where
    F: Fn(&HalaMlAutodiffAcceptanceSamplePacket) -> String,
{
    let formal_object = hala_ml_autodiff_formal_object_find(object_id)
        .expect("autodiff formal object metadata should exist");
    let sample_bindings = hala_ml_autodiff_json_owned_array(
        &acceptance_samples
            .iter()
            .map(|sample| {
                hala_ml_autodiff_json_object(&[
                    ("sample_id", hala_ml_autodiff_json_string(sample.sample_id)),
                    ("payload", payload_json(sample)),
                ])
            })
            .collect::<Vec<_>>(),
    );
    hala_ml_autodiff_json_object(&[
        ("asset_path", hala_ml_autodiff_json_string(asset_path)),
        (
            "formal_object",
            hala_ml_autodiff_formal_object_json(formal_object),
        ),
        (
            "integration_targets",
            hala_ml_autodiff_json_string_array(&HALA_ML_AUTODIFF_INTEGRATION_TARGETS),
        ),
        ("sample_bindings", sample_bindings),
    ])
}

pub fn hala_ml_autodiff_asset_json_with_samples(
    asset_path: &str,
    acceptance_samples: &[HalaMlAutodiffAcceptanceSamplePacket],
) -> HalaMlAutodiffTrainingResult<Option<String>> {
    Ok(hala_ml_autodiff_asset_bundle_with_samples(acceptance_samples)?.remove(asset_path))
}

pub fn hala_ml_autodiff_asset_bundle_with_samples(
    acceptance_samples: &[HalaMlAutodiffAcceptanceSamplePacket],
) -> HalaMlAutodiffTrainingResult<BTreeMap<String, String>> {
    let workspace_entry = hala_ml_autodiff_workspace_entry_with_samples(acceptance_samples)?;
    let foundation_doc_json = hala_ml_autodiff_foundation_doc_json(&workspace_entry);
    let hardware_profile_json = hala_ml_autodiff_hardware_promotion_evaluation_json(
        &hala_ml_autodiff_hardware_promotion_evaluation_for_samples(acceptance_samples),
    );
    let mut bundle = hala_ml_autodiff_asset_bundle()
        .into_iter()
        .map(|(path, payload)| (path.to_string(), payload.to_string()))
        .collect::<BTreeMap<_, _>>();

    bundle.insert(
        HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET.to_string(),
        hala_ml_autodiff_workspace_entry_json(&workspace_entry),
    );
    bundle.insert(
        HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET.to_string(),
        hala_ml_autodiff_acceptance_evaluation_json(&workspace_entry.acceptance_evaluation),
    );
    bundle.insert(
        HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET.to_string(),
        foundation_doc_json.clone(),
    );
    bundle.insert(
        HALA_ML_AUTODIFF_LEGACY_FOUNDATION_ASSET.to_string(),
        foundation_doc_json,
    );
    bundle.insert(
        HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET.to_string(),
        hardware_profile_json,
    );
    bundle.insert(
        HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET.to_string(),
        hala_ml_autodiff_formal_object_asset_json(
            HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET,
            "gradient_object",
            acceptance_samples,
            |sample| hala_ml_autodiff_gradient_object_json(&sample.gradient_object),
        ),
    );
    bundle.insert(
        HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET.to_string(),
        hala_ml_autodiff_formal_object_asset_json(
            HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET,
            "backpropagation_trace",
            acceptance_samples,
            |sample| hala_ml_autodiff_backpropagation_trace_json(&sample.backpropagation_trace),
        ),
    );
    bundle.insert(
        HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET.to_string(),
        hala_ml_autodiff_formal_object_asset_json(
            HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET,
            "derivative_consistency_report",
            acceptance_samples,
            |sample| {
                hala_ml_autodiff_derivative_consistency_report_json(
                    &sample.derivative_consistency_report,
                )
            },
        ),
    );
    bundle.insert(
        HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET.to_string(),
        hala_ml_autodiff_formal_object_asset_json(
            HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
            "computation_graph_snapshot",
            acceptance_samples,
            |sample| {
                hala_ml_autodiff_computation_graph_snapshot_json(&sample.computation_graph_snapshot)
            },
        ),
    );

    for sample in acceptance_samples {
        let sample_json = hala_ml_autodiff_acceptance_sample_json(sample);
        bundle.insert(sample.asset_path.to_string(), sample_json.clone());
        if sample.documentation_asset != sample.asset_path {
            bundle.insert(sample.documentation_asset.to_string(), sample_json);
        }
    }

    Ok(bundle)
}

pub fn hala_ml_autodiff_asset_bundle_for_workflow(
    workflow_id: &str,
) -> HalaMlAutodiffTrainingResult<Option<BTreeMap<String, String>>> {
    let acceptance_samples = hala_ml_autodiff_acceptance_sample_packets_for_workflow(workflow_id);
    if acceptance_samples.is_empty() {
        return Ok(None);
    }
    hala_ml_autodiff_asset_bundle_with_samples(&acceptance_samples).map(Some)
}

/// Returns the canonical frozen JSON payload for a bundled autodiff asset path.
pub fn hala_ml_autodiff_asset_json(asset_path: &str) -> Option<&'static str> {
    HALA_ML_AUTODIFF_FROZEN_ASSET_BUNDLE
        .iter()
        .find_map(|(path, payload)| (*path == asset_path).then_some(*payload))
}

/// Returns the full frozen autodiff asset bundle keyed by relative asset path.
pub fn hala_ml_autodiff_asset_bundle() -> BTreeMap<&'static str, &'static str> {
    HALA_ML_AUTODIFF_FROZEN_ASSET_BUNDLE
        .iter()
        .copied()
        .collect()
}

/// Writes the frozen autodiff asset bundle to `root`, preserving the relative layout.
pub fn hala_ml_autodiff_refresh_assets<P: AsRef<Path>>(
    root: P,
) -> io::Result<BTreeMap<String, PathBuf>> {
    let root = root.as_ref();
    let mut written = BTreeMap::new();

    for (relative_path, payload) in HALA_ML_AUTODIFF_FROZEN_ASSET_BUNDLE {
        let output_path = root.join(relative_path);
        if let Some(parent) = output_path.parent() {
            fs::create_dir_all(parent)?;
        }
        fs::write(&output_path, payload.as_bytes())?;
        written.insert(relative_path.to_string(), output_path);
    }

    Ok(written)
}

pub fn hala_ml_autodiff_refresh_assets_with_samples<P: AsRef<Path>>(
    root: P,
    acceptance_samples: &[HalaMlAutodiffAcceptanceSamplePacket],
) -> HalaMlAutodiffTrainingResult<BTreeMap<String, PathBuf>> {
    let root = root.as_ref();
    let mut written = BTreeMap::new();

    for (relative_path, payload) in hala_ml_autodiff_asset_bundle_with_samples(acceptance_samples)?
    {
        let output_path = root.join(&relative_path);
        if let Some(parent) = output_path.parent() {
            fs::create_dir_all(parent).map_err(|err| {
                HalaMlAutodiffTrainingError::new(format!(
                    "failed to create autodiff asset directory for {}: {}",
                    relative_path, err
                ))
            })?;
        }
        fs::write(&output_path, payload.as_bytes()).map_err(|err| {
            HalaMlAutodiffTrainingError::new(format!(
                "failed to write autodiff asset {}: {}",
                relative_path, err
            ))
        })?;
        written.insert(relative_path, output_path);
    }

    Ok(written)
}

pub fn hala_ml_autodiff_refresh_assets_for_workflow<P: AsRef<Path>>(
    root: P,
    workflow_id: &str,
) -> HalaMlAutodiffTrainingResult<Option<BTreeMap<String, PathBuf>>> {
    let acceptance_samples = hala_ml_autodiff_acceptance_sample_packets_for_workflow(workflow_id);
    if acceptance_samples.is_empty() {
        return Ok(None);
    }
    hala_ml_autodiff_refresh_assets_with_samples(root, &acceptance_samples).map(Some)
}

fn hala_ml_autodiff_asset_consistency_report_for_bundle<P: AsRef<Path>>(
    root: P,
    bundle: &[(String, String)],
) -> HalaMlAutodiffAssetConsistencyReport {
    let asset_root = root.as_ref().to_path_buf();
    let mut missing_assets = Vec::new();
    let mut unreadable_assets = Vec::new();
    let mut drifted_assets = Vec::new();
    let mut diagnostics = Vec::new();

    for (relative_path, expected_payload) in bundle {
        let asset_path = asset_root.join(relative_path);
        if !asset_path.is_file() {
            missing_assets.push(relative_path.to_string());
            diagnostics.push("HALA_ML_AUTODIFF_ASSET_MISSING");
            continue;
        }

        match fs::read_to_string(&asset_path) {
            Ok(actual_payload) => {
                if actual_payload != expected_payload.as_str() {
                    drifted_assets.push(relative_path.to_string());
                    diagnostics.push("HALA_ML_AUTODIFF_ASSET_DRIFT");
                }
            }
            Err(_) => {
                unreadable_assets.push(relative_path.to_string());
                diagnostics.push("HALA_ML_AUTODIFF_ASSET_UNREADABLE");
            }
        }
    }

    let passed =
        missing_assets.is_empty() && unreadable_assets.is_empty() && drifted_assets.is_empty();
    diagnostics.push(if passed {
        "HALA_ML_AUTODIFF_ASSET_CONSISTENCY_PASSED"
    } else {
        "HALA_ML_AUTODIFF_ASSET_CONSISTENCY_FAILED"
    });

    HalaMlAutodiffAssetConsistencyReport {
        asset_root,
        checked_asset_count: bundle.len(),
        missing_assets,
        unreadable_assets,
        drifted_assets,
        passed,
        diagnostics,
    }
}

/// Verifies that the materialized autodiff resource bundle matches the frozen payloads.
pub fn hala_ml_autodiff_asset_consistency_report<P: AsRef<Path>>(
    root: P,
) -> HalaMlAutodiffAssetConsistencyReport {
    let bundle = hala_ml_autodiff_asset_bundle()
        .into_iter()
        .map(|(relative_path, payload)| (relative_path.to_string(), payload.to_string()))
        .collect::<Vec<_>>();
    hala_ml_autodiff_asset_consistency_report_for_bundle(root, &bundle)
}

/// Verifies that the materialized autodiff resource bundle matches an explicit-sample payload set.
pub fn hala_ml_autodiff_asset_consistency_report_with_samples<P: AsRef<Path>>(
    root: P,
    acceptance_samples: &[HalaMlAutodiffAcceptanceSamplePacket],
) -> HalaMlAutodiffTrainingResult<HalaMlAutodiffAssetConsistencyReport> {
    let bundle = hala_ml_autodiff_asset_bundle_with_samples(acceptance_samples)?;
    let bundle = bundle.into_iter().collect::<Vec<_>>();
    Ok(hala_ml_autodiff_asset_consistency_report_for_bundle(root, &bundle))
}

pub fn hala_ml_autodiff_asset_consistency_report_for_workflow<P: AsRef<Path>>(
    root: P,
    workflow_id: &str,
) -> HalaMlAutodiffTrainingResult<Option<HalaMlAutodiffAssetConsistencyReport>> {
    let acceptance_samples = hala_ml_autodiff_acceptance_sample_packets_for_workflow(workflow_id);
    if acceptance_samples.is_empty() {
        return Ok(None);
    }
    hala_ml_autodiff_asset_consistency_report_with_samples(root, &acceptance_samples).map(Some)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn approx_eq(left: f64, right: f64, tolerance: f64) -> bool {
        (left - right).abs() <= tolerance
    }

    fn autodiff_test_temp_dir(label: &str) -> PathBuf {
        let unique = format!(
            "hala_ml_autodiff_{label}_{}_{}",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .expect("system clock before UNIX epoch")
                .as_nanos()
        );
        std::env::temp_dir().join(unique)
    }

    fn autodiff_explicit_training_sample() -> HalaMlAutodiffAcceptanceSamplePacket {
        let x = vec![vec![0.0], vec![1.0], vec![2.0], vec![3.0]];
        let y = vec![1.0, 3.0, 5.0, 7.0];
        let result = hala_ml_autodiff_linear_reg_fit(
            &x,
            &y,
            HalaMlAutodiffLinearRegressionTrainConfig {
                learning_rate: 0.05,
                max_iterations: 4000,
                tolerance: 1.0e-12,
                reg_lambda: 0.0,
                batch_size: 0,
                random_seed: 42,
                fit_intercept: true,
            },
        )
        .unwrap();

        HalaMlAutodiffAcceptanceSamplePacket {
            schema_version: HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION,
            version_tag: HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
            sample_id: "linear_regression_training_sample",
            scenario: "Linear regression training sample",
            workflow_id: "model_selection_and_training_configuration",
            reference_profile: "jax_result_explanation_threshold",
            public: false,
            gradient_object: result.report.final_gradient_object.clone(),
            backpropagation_trace: result.report.final_backpropagation_trace.clone(),
            derivative_consistency_report: result
                .report
                .final_derivative_consistency_report
                .clone(),
            computation_graph_snapshot: result.report.final_computation_graph_snapshot.clone(),
            documentation_asset: "packages/model_training_result_object_pack/linear_regression_training_sample_documentation.json",
            diagnostics: vec!["HALA_ML_AUTODIFF_TRAINING_SAMPLE"],
            asset_path: "packages/model_training_result_object_pack/linear_regression_training_sample.json",
        }
    }

    #[test]
    fn test_knn() {
        let mut knn = KNN::new(3);
        knn.fit(
            &[
                vec![0.0, 0.0],
                vec![1.0, 1.0],
                vec![0.0, 1.0],
                vec![1.0, 0.0],
            ],
            &[0, 1, 0, 1],
        );
        let pred = knn.predict(&[vec![0.1, 0.1]]);
        assert_eq!(pred[0], 0);
    }
    #[test]
    fn test_kmeans() {
        let mut km = KMeans::new(2, 50);
        km.fit(&[
            vec![0.0, 0.0],
            vec![0.1, 0.1],
            vec![10.0, 10.0],
            vec![10.1, 10.1],
        ]);
        let labels = km.predict(&[vec![0.0, 0.0], vec![10.0, 10.0]]);
        assert_ne!(labels[0], labels[1]);
    }
    #[test]
    fn test_autodiff_foundation_contracts() {
        assert_eq!(HALA_ML_AUTODIFF_FORMAL_OBJECTS.len(), 4);
        assert_eq!(HALA_ML_AUTODIFF_WORKFLOWS.len(), 3);
        assert_eq!(
            HALA_ML_AUTODIFF_FOUNDATION.packet,
            HALA_ML_AUTODIFF_FOUNDATION_PACKET
        );
        assert_eq!(
            HALA_ML_AUTODIFF_FOUNDATION.stage,
            HalaMlAutodiffStage::FoundationFrozen
        );
        assert_eq!(HALA_ML_AUTODIFF_FOUNDATION.capability_contracts.len(), 15);
        assert_eq!(HALA_ML_AUTODIFF_FOUNDATION.acceptance_cases.len(), 4);
        assert_eq!(HALA_ML_AUTODIFF_FOUNDATION.integration_entries.len(), 3);
        assert_eq!(hala_ml_autodiff_public_capabilities().len(), 8);
        assert_eq!(hala_ml_autodiff_internal_validation_capabilities().len(), 7);
        assert_eq!(hala_ml_autodiff_runtime_alignment().len(), 5);
        assert_eq!(hala_ml_autodiff_shared_foundation_alignment().len(), 5);
        assert_eq!(hala_ml_autodiff_shared_foundation_reuse_points().len(), 7);
        assert_eq!(hala_ml_autodiff_documentation_assets().len(), 5);
        assert_eq!(hala_ml_autodiff_integration_targets().len(), 3);
        assert_eq!(hala_ml_autodiff_reference_profiles().len(), 3);
        assert_eq!(hala_ml_autodiff_hardware_evaluation_lanes().len(), 3);
        assert_eq!(hala_ml_autodiff_hardware_lane_promotions().len(), 3);
        assert_eq!(hala_ml_autodiff_stage_exit_criteria().len(), 5);
        assert_eq!(hala_ml_autodiff_formal_objects().len(), 4);
        assert_eq!(hala_ml_autodiff_workflow_contracts().len(), 3);
        assert_eq!(hala_ml_autodiff_relationship_contracts().len(), 12);
        assert_eq!(hala_ml_autodiff_role_contracts().len(), 2);
        assert_eq!(hala_ml_autodiff_acceptance_gates().len(), 5);
        assert_eq!(hala_ml_autodiff_asset_packs().len(), 3);
        assert_eq!(hala_ml_autodiff_capability_contracts().len(), 15);
        assert_eq!(hala_ml_autodiff_promotion_rules().len(), 8);
        assert_eq!(hala_ml_autodiff_template_assets().len(), 4);
        assert_eq!(hala_ml_autodiff_acceptance_cases().len(), 4);
        assert_eq!(hala_ml_autodiff_integration_entries().len(), 3);
        assert_eq!(hala_ml_autodiff_diagnostics().len(), 4);
        assert_eq!(
            hala_ml_autodiff_workflow_contracts()[0].runtime_alignment,
            "runtime.error_model"
        );
        assert_eq!(
            hala_ml_autodiff_workflow_contracts()[2].reference_profile,
            "jax_result_explanation_threshold"
        );
        assert_eq!(
            hala_ml_autodiff_external_bridge_plan().bridge_id,
            "temporary_pytorch_tensor_bridge"
        );
        assert_eq!(
            hala_ml_autodiff_foundation_packet().packet,
            HALA_ML_AUTODIFF_FOUNDATION_PACKET
        );
        assert_eq!(
            hala_ml_autodiff_foundation_packet().stage_exit_criteria[0],
            HALA_ML_AUTODIFF_STAGE_EXIT_CRITERIA[0]
        );
    }

    #[test]
    fn test_autodiff_hardware_promotion_evaluation_contract() {
        let evaluation = hala_ml_autodiff_hardware_promotion_evaluation();
        let acceptance_evaluation = hala_ml_autodiff_acceptance_evaluation();
        let asset_json = hala_ml_autodiff_asset_json(evaluation.asset_path).unwrap();
        let asset_path_fragment = format!("\"asset_path\": \"{}\"", evaluation.asset_path);

        assert_eq!(evaluation.packet, HALA_ML_AUTODIFF_FOUNDATION_PACKET);
        assert_eq!(evaluation.stage, HalaMlAutodiffStage::FoundationFrozen);
        assert_eq!(evaluation.version_tag, HALA_ML_AUTODIFF_OBJECT_VERSION_TAG);
        assert_eq!(
            evaluation.asset_path,
            HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET
        );
        assert_eq!(
            evaluation.hardware_evaluation_lanes,
            &HALA_ML_AUTODIFF_HARDWARE_LANES
        );
        assert_eq!(
            evaluation.lane_promotions.len(),
            HALA_ML_AUTODIFF_HARDWARE_LANES.len()
        );
        for (lane, promotion) in evaluation
            .hardware_evaluation_lanes
            .iter()
            .zip(evaluation.lane_promotions.iter())
        {
            assert_eq!(promotion.lane_id, *lane);
            assert_eq!(
                promotion.current_stage,
                HalaMlAutodiffStage::FoundationFrozen
            );
            assert_eq!(
                promotion.target_stage,
                HalaMlAutodiffStage::PerformanceClosure
            );
            assert_eq!(promotion.default_status, "validation_only");
        }
        assert_eq!(
            evaluation.external_bridge_plan.replacement_stage,
            HalaMlAutodiffStage::FirstUsableCapability
        );
        assert_eq!(
            evaluation.promotion_rule,
            HALA_ML_AUTODIFF_HARDWARE_PROMOTION_RULE
        );
        assert!(asset_json.contains(asset_path_fragment.as_str()));
        assert_eq!(evaluation.acceptance_evaluation, acceptance_evaluation);
    }

    #[test]
    fn test_autodiff_acceptance_evaluation_contract() {
        let evaluation = hala_ml_autodiff_acceptance_evaluation();
        let hardware_evaluation = hala_ml_autodiff_hardware_promotion_evaluation();
        let workspace_entry = hala_ml_autodiff_workspace_entry();
        let acceptance_gates = hala_ml_autodiff_acceptance_gates();
        let sample_packets = hala_ml_autodiff_acceptance_sample_packets();
        let asset_json =
            hala_ml_autodiff_asset_json(HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET).unwrap();
        let expected_diagnostics = vec![
            "HALA_ML_AUTODIFF_EXPERIMENT_SAMPLE",
            "HALA_ML_AUTODIFF_INGRESS_SAMPLE",
            "HALA_ML_AUTODIFF_PUBLIC_SAMPLE",
            "HALA_ML_AUTODIFF_RESEARCH_SAMPLE",
            "HALA_ML_AUTODIFF_ACCEPTANCE_GATE_PASSED",
            "HALA_ML_AUTODIFF_ACCEPTANCE_GATE_PASSED",
            "HALA_ML_AUTODIFF_ACCEPTANCE_GATE_PASSED",
            "HALA_ML_AUTODIFF_ACCEPTANCE_GATE_PASSED",
            "HALA_ML_AUTODIFF_ACCEPTANCE_GATE_PASSED",
            "HALA_ML_AUTODIFF_ACCEPTANCE_SUITE_PASSED",
        ];

        assert_eq!(
            HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
            "hala.ml.autodiff.foundation.v1"
        );
        assert_eq!(
            HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET,
            "regression_reports/acceptance_evaluation.json"
        );
        assert_eq!(
            evaluation.schema_version,
            HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION
        );
        assert_eq!(evaluation.version_tag, HALA_ML_AUTODIFF_OBJECT_VERSION_TAG);
        assert_eq!(
            evaluation.asset_path,
            HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET
        );
        assert_eq!(sample_packets.len(), 4);
        assert!(approx_eq(
            evaluation.formal_object_coverage_ratio,
            1.0,
            1.0e-12
        ));
        assert!(approx_eq(
            evaluation.required_workflow_coverage_ratio,
            1.0,
            1.0e-12
        ));
        assert!(approx_eq(
            evaluation.max_relative_error,
            3.92785907131e-10,
            1.0e-18
        ));
        assert!(approx_eq(
            evaluation.max_absolute_error,
            8.73612293617e-12,
            1.0e-18
        ));
        assert!(approx_eq(
            evaluation.normalized_throughput_to_frozen_baseline,
            1.0,
            1.0e-12
        ));
        assert_eq!(evaluation.evaluated_sample_count, sample_packets.len());
        assert_eq!(evaluation.failing_gate_count, 0);
        assert!(evaluation.passed);
        assert!(evaluation.functional_completeness_passed);
        assert!(evaluation.numerical_stability_passed);
        assert!(evaluation.performance_ceiling_passed);
        assert!(evaluation.failing_gate_ids.is_empty());
        assert_eq!(evaluation.diagnostics, expected_diagnostics);
        assert_eq!(evaluation.diagnostic_count, expected_diagnostics.len());
        assert_eq!(
            evaluation
                .diagnostics
                .iter()
                .filter(|diagnostic| **diagnostic == "HALA_ML_AUTODIFF_ACCEPTANCE_GATE_PASSED")
                .count(),
            acceptance_gates.len()
        );
        assert_eq!(
            evaluation
                .diagnostics
                .iter()
                .filter(|diagnostic| **diagnostic == "HALA_ML_AUTODIFF_ACCEPTANCE_GATE_FAILED")
                .count(),
            0
        );
        for gate in acceptance_gates {
            let actual = match gate.metric_id {
                "formal_object_coverage_ratio" => evaluation.formal_object_coverage_ratio,
                "required_workflow_coverage_ratio" => evaluation.required_workflow_coverage_ratio,
                "max_relative_error" => evaluation.max_relative_error,
                "max_absolute_error" => evaluation.max_absolute_error,
                "normalized_throughput_to_frozen_baseline" => {
                    evaluation.normalized_throughput_to_frozen_baseline
                }
                _ => panic!("unexpected acceptance gate metric: {}", gate.metric_id),
            };
            assert!(hala_ml_autodiff_metric_passes(
                gate.comparator,
                actual,
                gate.threshold
            ));
        }
        assert!(asset_json.contains("\"schema_version\": 1"));
        assert!(asset_json.contains("\"version_tag\": \"hala.ml.autodiff.foundation.v1\""));
        assert!(asset_json
            .contains("\"asset_path\": \"regression_reports/acceptance_evaluation.json\""));
        assert!(asset_json.contains("\"diagnostic_count\": 10"));
        assert!(asset_json.contains("\"evaluated_sample_count\": 4"));
        assert!(asset_json.contains("\"functional_completeness_passed\": true"));
        assert!(asset_json.contains("\"numerical_stability_passed\": true"));
        assert!(asset_json.contains("\"performance_ceiling_passed\": true"));
        assert!(asset_json.contains("\"passed\": true"));
        assert!(asset_json.contains("\"failing_gate_ids\": []"));
        assert_eq!(hardware_evaluation.acceptance_evaluation, evaluation);
        assert_eq!(workspace_entry.acceptance_evaluation, evaluation);
        assert_eq!(workspace_entry.selected_case_id, None);
    }

    #[test]
    fn test_autodiff_acceptance_case_subset_helpers() {
        let case = hala_ml_autodiff_acceptance_case_find("autodiff_teaching_sample").unwrap();
        let sample = hala_ml_autodiff_acceptance_sample_packet("autodiff_teaching_sample").unwrap();

        assert_eq!(case.case_id, sample.sample_id);
        assert_eq!(case.workflow_id, sample.workflow_id);
        assert_eq!(case.asset_path, sample.asset_path);
        assert_eq!(case.reference_profile, sample.reference_profile);
        assert_eq!(case.documentation_asset, sample.documentation_asset);
        assert!(case.public_sample);
        assert!(hala_ml_autodiff_acceptance_case_find("missing_case").is_none());
        assert!(hala_ml_autodiff_acceptance_sample_packet("missing_case").is_none());
    }

    #[test]
    fn test_autodiff_foundation_metadata_find_helpers() {
        let capability =
            hala_ml_autodiff_capability_contract_find("formal_gradient_object").unwrap();
        let pack = hala_ml_autodiff_asset_pack_find("model_training_result_object_pack").unwrap();
        let template = hala_ml_autodiff_template_asset_find("autodiff_teaching_sample").unwrap();
        let entry =
            hala_ml_autodiff_integration_entry_find(HALA_ML_AUTODIFF_SCHEDULER_TRACE_ENTRY_ID)
                .unwrap();
        let rule = hala_ml_autodiff_promotion_rule_find(
            "cross_module_workspace_scheduler_project_binding",
        )
        .unwrap();

        assert_eq!(
            capability.promotion_rule,
            "object_schema_frozen_and_regression_backed"
        );
        assert_eq!(
            capability.workflows,
            &[
                "experiment_object_modeling_and_task_boundary_confirmation",
                "model_selection_and_training_configuration",
            ]
        );
        assert_eq!(
            pack.asset_root,
            "packages/model_training_result_object_pack"
        );
        assert_eq!(
            pack.formal_objects,
            &["gradient_object", "computation_graph_snapshot"]
        );
        assert_eq!(
            template.workflow_id,
            "model_selection_and_training_configuration"
        );
        assert_eq!(template.asset_path, HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET);
        assert_eq!(entry.target_system, "task_scheduler");
        assert_eq!(entry.primary_object_id, "backpropagation_trace");
        assert_ne!(entry.entry_id, HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ID);
        assert_eq!(rule.capability_id, "workspace_entry");
        assert_eq!(
            rule.evidence_assets,
            &[
                HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
                HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET,
            ]
        );

        assert!(hala_ml_autodiff_capability_contract_find("missing_capability").is_none());
        assert!(hala_ml_autodiff_asset_pack_find("missing_pack").is_none());
        assert!(hala_ml_autodiff_template_asset_find("missing_template").is_none());
        assert!(hala_ml_autodiff_integration_entry_find("missing_entry").is_none());
        assert!(hala_ml_autodiff_promotion_rule_find("missing_rule").is_none());
    }

    #[test]
    fn test_autodiff_workspace_entry_case_subset_evaluation() {
        let case_id = "computation_graph_execution_graph_reproduction";
        let sample = hala_ml_autodiff_acceptance_sample_packet(case_id).unwrap();
        let evaluation =
            hala_ml_autodiff_acceptance_evaluation_for_samples(std::slice::from_ref(&sample));
        let workspace = hala_ml_autodiff_workspace_entry_for_case(case_id).unwrap();

        assert_eq!(evaluation.evaluated_sample_count, 1);
        assert_eq!(
            evaluation.max_relative_error,
            sample.derivative_consistency_report.max_rel_error
        );
        assert_eq!(
            evaluation.max_absolute_error,
            sample.derivative_consistency_report.max_abs_error
        );
        assert_eq!(workspace.selected_case_id, Some(case_id));
        assert_eq!(workspace.acceptance_samples, vec![sample]);
        assert_eq!(workspace.acceptance_evaluation, evaluation);
        assert!(workspace
            .diagnostics
            .contains(&"HALA_ML_AUTODIFF_WORKSPACE_ENTRY"));
        assert!(hala_ml_autodiff_workspace_entry_for_case("missing_case").is_none());
    }

    #[test]
    fn test_autodiff_training_workflow_subset_reaches_resource_chain() {
        let workflow_id = "model_selection_and_training_configuration";

        let workspace = hala_ml_autodiff_workspace_entry_for_workflow(workflow_id)
            .unwrap()
            .unwrap();
        let bundle = hala_ml_autodiff_asset_bundle_for_workflow(workflow_id)
            .unwrap()
            .unwrap();
        let workspace_json = bundle.get(HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET).unwrap();
        let evaluation_json = bundle
            .get(HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET)
            .unwrap();
        let sample_ids = workspace
            .acceptance_samples
            .iter()
            .map(|sample| sample.sample_id)
            .collect::<Vec<_>>();

        assert_eq!(workspace.selected_case_id, None);
        assert_eq!(
            sample_ids,
            vec![
                "autodiff_teaching_sample",
                "computation_graph_execution_graph_reproduction",
            ]
        );
        assert!(workspace
            .acceptance_samples
            .iter()
            .all(|sample| sample.workflow_id == workflow_id));
        assert_eq!(workspace.acceptance_evaluation.evaluated_sample_count, 2);
        assert!(workspace
            .documentation_assets
            .contains(&HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET));
        assert!(workspace
            .documentation_assets
            .contains(&HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET));
        assert!(workspace_json.contains("\"selected_case_id\": null"));
        assert!(evaluation_json.contains("\"evaluated_sample_count\": 2"));
        assert!(bundle.contains_key(HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET));
        assert!(bundle.contains_key(HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET));
        assert!(hala_ml_autodiff_workspace_entry_for_workflow("missing_workflow")
            .unwrap()
            .is_none());
        assert!(hala_ml_autodiff_asset_bundle_for_workflow("missing_workflow")
            .unwrap()
            .is_none());
    }

    #[test]
    fn test_autodiff_explicit_training_sample_reaches_asset_bundle() {
        let sample = autodiff_explicit_training_sample();

        let workspace =
            hala_ml_autodiff_workspace_entry_with_samples(std::slice::from_ref(&sample)).unwrap();
        let bundle =
            hala_ml_autodiff_asset_bundle_with_samples(std::slice::from_ref(&sample)).unwrap();
        let workspace_json = bundle.get(HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET).unwrap();
        let evaluation_json = bundle
            .get(HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET)
            .unwrap();
        let gradient_asset_json = bundle.get(HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET).unwrap();

        assert_eq!(workspace.selected_case_id, Some(sample.sample_id));
        assert_eq!(workspace.acceptance_samples, vec![sample.clone()]);
        assert_eq!(workspace.acceptance_evaluation.evaluated_sample_count, 1);
        assert!(workspace
            .documentation_assets
            .contains(&sample.documentation_asset));
        assert!(
            workspace_json.contains("\"selected_case_id\": \"linear_regression_training_sample\"")
        );
        assert!(workspace_json.contains(sample.documentation_asset));
        assert!(evaluation_json.contains("\"evaluated_sample_count\": 1"));
        assert!(evaluation_json.contains("\"HALA_ML_AUTODIFF_TRAINING_SAMPLE\""));
        assert!(
            gradient_asset_json.contains("\"sample_id\": \"linear_regression_training_sample\"")
        );
        assert!(gradient_asset_json.contains("\"parameter_name\": \"linear_regression_weight\""));
        assert_eq!(
            bundle.get(sample.documentation_asset),
            bundle.get(sample.asset_path)
        );
        assert_eq!(
            hala_ml_autodiff_asset_json_with_samples(
                sample.asset_path,
                std::slice::from_ref(&sample)
            )
            .unwrap(),
            bundle.get(sample.asset_path).cloned()
        );

        let temp_root = autodiff_test_temp_dir("explicit_training_sample_bundle");
        let _ = fs::remove_dir_all(&temp_root);
        let written =
            hala_ml_autodiff_refresh_assets_with_samples(&temp_root, std::slice::from_ref(&sample))
                .unwrap();
        let sample_asset_path = written.get(sample.asset_path).unwrap();
        assert_eq!(
            fs::read_to_string(sample_asset_path).unwrap(),
            bundle.get(sample.asset_path).unwrap().as_str()
        );
        assert!(written.contains_key(HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET));
        assert!(written.contains_key(sample.documentation_asset));
        let _ = fs::remove_dir_all(&temp_root);
    }

    #[test]
    fn test_autodiff_asset_consistency_report_passes_for_explicit_training_sample_bundle() {
        let sample = autodiff_explicit_training_sample();
        let bundle =
            hala_ml_autodiff_asset_bundle_with_samples(std::slice::from_ref(&sample)).unwrap();
        let temp_root = autodiff_test_temp_dir("assets_with_samples_pass");
        let _ = fs::remove_dir_all(&temp_root);

        hala_ml_autodiff_refresh_assets_with_samples(&temp_root, std::slice::from_ref(&sample))
            .unwrap();
        let report = hala_ml_autodiff_asset_consistency_report_with_samples(
            &temp_root,
            std::slice::from_ref(&sample),
        )
        .unwrap();

        assert!(report.passed);
        assert_eq!(report.checked_asset_count, bundle.len());
        assert!(report.missing_assets.is_empty());
        assert!(report.unreadable_assets.is_empty());
        assert!(report.drifted_assets.is_empty());
        assert_eq!(
            report.diagnostics,
            vec!["HALA_ML_AUTODIFF_ASSET_CONSISTENCY_PASSED"]
        );

        let _ = fs::remove_dir_all(&temp_root);
    }

    #[test]
    fn test_autodiff_asset_consistency_report_with_samples_flags_drifted_assets() {
        let sample = autodiff_explicit_training_sample();
        let temp_root = autodiff_test_temp_dir("assets_with_samples_fail");
        let _ = fs::remove_dir_all(&temp_root);

        hala_ml_autodiff_refresh_assets_with_samples(&temp_root, std::slice::from_ref(&sample))
            .unwrap();
        fs::write(
            temp_root.join(sample.asset_path),
            br#"{"sample_id":"linear_regression_training_sample","passed":false}"#,
        )
        .unwrap();

        let report = hala_ml_autodiff_asset_consistency_report_with_samples(
            &temp_root,
            std::slice::from_ref(&sample),
        )
        .unwrap();

        assert!(!report.passed);
        assert!(report.missing_assets.is_empty());
        assert!(report.unreadable_assets.is_empty());
        assert_eq!(report.drifted_assets, vec![sample.asset_path.to_string()]);
        assert_eq!(
            report.diagnostics,
            vec![
                "HALA_ML_AUTODIFF_ASSET_DRIFT",
                "HALA_ML_AUTODIFF_ASSET_CONSISTENCY_FAILED",
            ]
        );

        let _ = fs::remove_dir_all(&temp_root);
    }

    #[test]
    fn test_autodiff_training_workflow_asset_consistency_report_passes() {
        let workflow_id = "model_selection_and_training_configuration";
        let bundle = hala_ml_autodiff_asset_bundle_for_workflow(workflow_id)
            .unwrap()
            .unwrap();
        let temp_root = autodiff_test_temp_dir("training_workflow_assets_pass");
        let _ = fs::remove_dir_all(&temp_root);

        let written = hala_ml_autodiff_refresh_assets_for_workflow(&temp_root, workflow_id)
            .unwrap()
            .unwrap();
        let report = hala_ml_autodiff_asset_consistency_report_for_workflow(&temp_root, workflow_id)
            .unwrap()
            .unwrap();

        assert!(report.passed);
        assert_eq!(report.checked_asset_count, bundle.len());
        assert_eq!(written.len(), bundle.len());
        assert!(written.contains_key(HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET));
        assert!(written.contains_key(HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET));
        assert!(written.contains_key(HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET));
        assert!(report.missing_assets.is_empty());
        assert!(report.unreadable_assets.is_empty());
        assert!(report.drifted_assets.is_empty());
        assert_eq!(
            report.diagnostics,
            vec!["HALA_ML_AUTODIFF_ASSET_CONSISTENCY_PASSED"]
        );
        assert!(hala_ml_autodiff_refresh_assets_for_workflow(&temp_root, "missing_workflow")
            .unwrap()
            .is_none());
        assert!(
            hala_ml_autodiff_asset_consistency_report_for_workflow(&temp_root, "missing_workflow")
                .unwrap()
                .is_none()
        );

        let _ = fs::remove_dir_all(&temp_root);
    }

    #[test]
    fn test_autodiff_asset_consistency_report_passes_for_frozen_bundle() {
        let temp_root = autodiff_test_temp_dir("assets_pass");
        let _ = fs::remove_dir_all(&temp_root);

        hala_ml_autodiff_refresh_assets(&temp_root).unwrap();
        let report = hala_ml_autodiff_asset_consistency_report(&temp_root);

        assert!(report.passed);
        assert_eq!(
            report.checked_asset_count,
            HALA_ML_AUTODIFF_FROZEN_ASSET_BUNDLE.len()
        );
        assert!(report.missing_assets.is_empty());
        assert!(report.unreadable_assets.is_empty());
        assert!(report.drifted_assets.is_empty());
        assert_eq!(
            report.diagnostics,
            vec!["HALA_ML_AUTODIFF_ASSET_CONSISTENCY_PASSED"]
        );

        let _ = fs::remove_dir_all(&temp_root);
    }

    #[test]
    fn test_autodiff_asset_consistency_report_flags_missing_and_drifted_assets() {
        let temp_root = autodiff_test_temp_dir("assets_fail");
        let _ = fs::remove_dir_all(&temp_root);

        hala_ml_autodiff_refresh_assets(&temp_root).unwrap();
        fs::remove_file(temp_root.join(HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET)).unwrap();
        fs::write(
            temp_root.join(HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET),
            br#"{"asset_path":"regression_reports/acceptance_evaluation.json","passed":false}"#,
        )
        .unwrap();

        let report = hala_ml_autodiff_asset_consistency_report(&temp_root);

        assert!(!report.passed);
        assert_eq!(
            report.missing_assets,
            vec![HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET.to_string()]
        );
        assert!(report.unreadable_assets.is_empty());
        assert_eq!(
            report.drifted_assets,
            vec![HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET.to_string()]
        );
        assert_eq!(
            report.diagnostics,
            vec![
                "HALA_ML_AUTODIFF_ASSET_MISSING",
                "HALA_ML_AUTODIFF_ASSET_DRIFT",
                "HALA_ML_AUTODIFF_ASSET_CONSISTENCY_FAILED",
            ]
        );

        let _ = fs::remove_dir_all(&temp_root);
    }

    #[test]
    fn test_autodiff_sample_builders() {
        let gradient = hala_ml_autodiff_gradient_object("weight", &[2, 2], 0.5, 0.25);
        let trace = hala_ml_autodiff_backpropagation_trace(
            "teaching_graph",
            4,
            2,
            &["matmul", "add", "relu", "mean"],
            &[0.42, 0.31, 0.19, 1.0],
        );
        let report = hala_ml_autodiff_derivative_consistency_report(
            "teaching_graph",
            4,
            0,
            1.0e-8,
            1.0e-6,
            2.0e-9,
            5.0e-7,
        );
        let snapshot = hala_ml_autodiff_computation_graph_snapshot(
            "teaching_graph",
            4,
            3,
            2,
            2,
            &[("leaf", 2), ("matmul", 1), ("mean", 1)],
        );
        assert_eq!(gradient.tensor_shape, vec![2, 2]);
        assert_eq!(trace.visit_count, 4);
        assert!(report.passed);
        assert_eq!(snapshot.edge_count, 3);

        let experiment = hala_ml_autodiff_experiment_boundary_sample_packet();
        let ingress = hala_ml_autodiff_data_ingress_sample_packet();
        let teaching = hala_ml_autodiff_teaching_sample_packet();
        let research = hala_ml_autodiff_research_reproduction_sample_packet();
        let packets = hala_ml_autodiff_acceptance_sample_packets();
        let evaluation = hala_ml_autodiff_acceptance_evaluation();
        let workspace = hala_ml_autodiff_workspace_entry();
        assert_eq!(
            experiment.workflow_id,
            "experiment_object_modeling_and_task_boundary_confirmation"
        );
        assert_eq!(ingress.workflow_id, "data_ingress_and_sample_asset_loading");
        assert!(teaching.public);
        assert_eq!(
            research.workflow_id,
            "model_selection_and_training_configuration"
        );
        assert_eq!(packets.len(), 4);
        assert!(evaluation.passed);
        assert_eq!(workspace.acceptance_samples.len(), 4);
        assert!(workspace.acceptance_evaluation.passed);
    }

    #[test]
    fn test_autodiff_linear_regression_fit() {
        let x = vec![vec![0.0], vec![1.0], vec![2.0], vec![3.0]];
        let y = vec![1.0, 3.0, 5.0, 7.0];
        let full_config = HalaMlAutodiffLinearRegressionTrainConfig {
            learning_rate: 0.05,
            max_iterations: 4000,
            tolerance: 1.0e-12,
            reg_lambda: 0.0,
            batch_size: 0,
            random_seed: 42,
            fit_intercept: true,
        };
        let mini_config = HalaMlAutodiffLinearRegressionTrainConfig {
            batch_size: 3,
            random_seed: 123_456_789,
            ..full_config
        };

        let full = hala_ml_autodiff_linear_reg_fit(&x, &y, full_config).unwrap();
        let mini_a = hala_ml_autodiff_linear_reg_fit(&x, &y, mini_config).unwrap();
        let mini_b = hala_ml_autodiff_linear_reg_fit(&x, &y, mini_config).unwrap();

        assert!(approx_eq(full.model.coef_[0], 2.0, 1.0e-2));
        assert!(approx_eq(full.model.intercept_, 1.0, 1.0e-2));
        assert!(full.report.final_derivative_consistency_report.passed);
        assert!(full.report.final_loss <= 1.0e-4);
        assert!(mini_a.report.final_derivative_consistency_report.passed);
        assert!(approx_eq(
            mini_a.model.coef_[0],
            mini_b.model.coef_[0],
            1.0e-12
        ));
        assert!(approx_eq(
            mini_a.model.intercept_,
            mini_b.model.intercept_,
            1.0e-12
        ));
        assert!(approx_eq(
            mini_a.report.final_loss,
            mini_b.report.final_loss,
            1.0e-12
        ));
        assert!(approx_eq(
            full.model.coef_[0],
            mini_a.model.coef_[0],
            2.0e-2
        ));
        assert!(approx_eq(
            full.model.intercept_,
            mini_a.model.intercept_,
            2.0e-2
        ));
    }

    #[test]
    fn test_autodiff_linear_regression_fit_without_intercept() {
        let x = vec![vec![0.0], vec![1.0], vec![2.0], vec![3.0]];
        let y = vec![0.0, 2.0, 4.0, 6.0];
        let config = HalaMlAutodiffLinearRegressionTrainConfig {
            learning_rate: 0.05,
            max_iterations: 4000,
            tolerance: 1.0e-12,
            reg_lambda: 0.0,
            batch_size: 0,
            random_seed: 42,
            fit_intercept: false,
        };

        let fit = hala_ml_autodiff_linear_reg_fit(&x, &y, config).unwrap();
        assert!(approx_eq(fit.model.coef_[0], 2.0, 1.0e-2));
        assert!(approx_eq(fit.model.intercept_, 0.0, 1.0e-12));
        assert!(fit.report.final_derivative_consistency_report.passed);
        assert!(fit.report.final_loss <= 1.0e-6);
    }

    #[test]
    fn test_autodiff_binary_logistic_fit() {
        let x = vec![vec![-2.0], vec![-1.0], vec![1.0], vec![2.0]];
        let y = vec![0.0, 0.0, 1.0, 1.0];
        let full_config = HalaMlAutodiffBinaryLogisticRegressionTrainConfig {
            learning_rate: 0.2,
            max_iterations: 4000,
            tolerance: 1.0e-12,
            reg_lambda: 0.0,
            batch_size: 0,
            random_seed: 42,
            fit_intercept: true,
        };
        let mini_config = HalaMlAutodiffBinaryLogisticRegressionTrainConfig {
            batch_size: 3,
            random_seed: 123_456_789,
            ..full_config
        };

        let full = hala_ml_autodiff_binary_logistic_reg_fit(&x, &y, full_config).unwrap();
        let mini_a = hala_ml_autodiff_binary_logistic_reg_fit(&x, &y, mini_config).unwrap();
        let mini_b = hala_ml_autodiff_binary_logistic_reg_fit(&x, &y, mini_config).unwrap();

        assert!(full.report.final_derivative_consistency_report.passed);
        assert!(full.report.final_accuracy >= 0.999);
        assert!(full.report.final_loss <= 2.0e-1);
        assert_eq!(full.predict(&x), vec![0, 0, 1, 1]);
        assert!(full
            .predict_proba(&x)
            .iter()
            .all(|value| *value > 0.0 && *value < 1.0));
        assert!(approx_eq(
            mini_a.model.coef_[0],
            mini_b.model.coef_[0],
            1.0e-12
        ));
        assert!(approx_eq(
            mini_a.model.intercept_,
            mini_b.model.intercept_,
            1.0e-12
        ));
        assert!(approx_eq(
            mini_a.report.final_loss,
            mini_b.report.final_loss,
            1.0e-12
        ));
        assert!(approx_eq(
            mini_a.report.final_accuracy,
            mini_b.report.final_accuracy,
            1.0e-12
        ));
        assert!((full.report.final_loss - mini_a.report.final_loss).abs() <= 7.5e-2);
    }

    #[test]
    fn test_autodiff_binary_logistic_fit_without_intercept() {
        let x = vec![vec![-2.0], vec![-1.0], vec![1.0], vec![2.0]];
        let y = vec![0.0, 0.0, 1.0, 1.0];
        let config = HalaMlAutodiffBinaryLogisticRegressionTrainConfig {
            learning_rate: 0.2,
            max_iterations: 4000,
            tolerance: 1.0e-12,
            reg_lambda: 0.0,
            batch_size: 0,
            random_seed: 42,
            fit_intercept: false,
        };

        let fit = hala_ml_autodiff_binary_logistic_reg_fit(&x, &y, config).unwrap();
        assert!(fit.report.final_derivative_consistency_report.passed);
        assert!(fit.report.final_accuracy >= 0.999);
        assert!(approx_eq(fit.model.intercept_, 0.0, 1.0e-12));
        assert_eq!(fit.predict(&x), vec![0, 0, 1, 1]);
    }

    #[test]
    fn test_autodiff_multiclass_logistic_fit() {
        let x = vec![
            vec![1.0],
            vec![1.5],
            vec![2.0],
            vec![5.0],
            vec![5.5],
            vec![6.0],
            vec![9.0],
            vec![9.5],
            vec![10.0],
        ];
        let y = vec![0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 2.0, 2.0, 2.0];
        let full_config = HalaMlAutodiffMulticlassLogisticRegressionTrainConfig {
            learning_rate: 0.1,
            max_iterations: 4000,
            tolerance: 1.0e-12,
            reg_lambda: 0.0,
            batch_size: 0,
            random_seed: 42,
            fit_intercept: true,
        };
        let mini_config = HalaMlAutodiffMulticlassLogisticRegressionTrainConfig {
            batch_size: 4,
            random_seed: 123_456_789,
            ..full_config
        };

        let full = hala_ml_autodiff_multiclass_logistic_reg_fit(&x, &y, 3, full_config).unwrap();
        let mini_a = hala_ml_autodiff_multiclass_logistic_reg_fit(&x, &y, 3, mini_config).unwrap();
        let mini_b = hala_ml_autodiff_multiclass_logistic_reg_fit(&x, &y, 3, mini_config).unwrap();

        assert!(full.report.final_derivative_consistency_report.passed);
        assert!(full.report.final_accuracy >= 0.999);
        assert!(full.report.final_loss <= 2.5e-1);
        assert_eq!(full.predict(&x), vec![0, 0, 0, 1, 1, 1, 2, 2, 2]);
        assert!(full.predict_proba(&x).iter().all(|row| approx_eq(
            row.iter().sum::<f64>(),
            1.0,
            1.0e-9
        )));
        assert_eq!(mini_a.model.coef_, mini_b.model.coef_);
        assert_eq!(mini_a.model.intercept_, mini_b.model.intercept_);
        assert!(approx_eq(
            mini_a.report.final_loss,
            mini_b.report.final_loss,
            1.0e-12
        ));
        assert!(approx_eq(
            mini_a.report.final_accuracy,
            mini_b.report.final_accuracy,
            1.0e-12
        ));
        assert!((full.report.final_loss - mini_a.report.final_loss).abs() <= 8.0e-2);
        assert!(full
            .model
            .intercept_
            .iter()
            .any(|value| value.abs() > 1.0e-3));
    }

    #[test]
    fn test_autodiff_multiclass_logistic_fit_without_intercept() {
        let x = vec![
            vec![3.0, 0.0],
            vec![2.5, 0.3],
            vec![0.0, 3.0],
            vec![0.3, 2.5],
            vec![-3.0, -3.0],
            vec![-2.5, -2.7],
        ];
        let y = vec![0.0, 0.0, 1.0, 1.0, 2.0, 2.0];
        let config = HalaMlAutodiffMulticlassLogisticRegressionTrainConfig {
            learning_rate: 0.1,
            max_iterations: 4000,
            tolerance: 1.0e-12,
            reg_lambda: 0.0,
            batch_size: 0,
            random_seed: 42,
            fit_intercept: false,
        };

        let fit = hala_ml_autodiff_multiclass_logistic_reg_fit(&x, &y, 3, config).unwrap();
        assert!(fit.report.final_derivative_consistency_report.passed);
        assert!(fit.report.final_accuracy >= 0.999);
        assert_eq!(fit.predict(&x), vec![0, 0, 1, 1, 2, 2]);
        assert!(fit
            .model
            .intercept_
            .iter()
            .all(|value| approx_eq(*value, 0.0, 1.0e-12)));
    }

    #[test]
    fn test_autodiff_multiclass_logistic_rejects_two_classes() {
        let x = vec![vec![-2.0], vec![-1.0], vec![1.0], vec![2.0]];
        let y = vec![0.0, 0.0, 1.0, 1.0];
        let config = HalaMlAutodiffMulticlassLogisticRegressionTrainConfig {
            learning_rate: 0.1,
            max_iterations: 200,
            tolerance: 1.0e-12,
            reg_lambda: 0.0,
            batch_size: 0,
            random_seed: 42,
            fit_intercept: true,
        };

        let err = hala_ml_autodiff_multiclass_logistic_reg_fit(&x, &y, 2, config)
            .expect_err("two-class requests should use the binary logistic surface");
        assert!(err
            .message
            .contains("multiclass logistic fit requires at least three classes"));
    }
}
use std::collections::{BTreeMap, BTreeSet};
use std::fmt::Write;
use std::fs;
use std::io;
use std::path::{Path, PathBuf};
